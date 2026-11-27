/*******************************************************************************
 * test_ssd_lpr.c
 *
 * History:
 *    2020/03/31  - [Junshuai ZHU] created
 *
 * Copyright (c) 2020 Ambarella International LP
 *
 * This file and its contents ( "Software" ) are protected by intellectual
 * property rights including, without limitation, U.S. and/or foreign
 * copyrights. This Software is also the confidential and proprietary
 * information of Ambarella International LP and its licensors. You may not use, reproduce,
 * disclose, distribute, modify, or otherwise prepare derivative works of this
 * Software or any portion thereof except pursuant to a signed license agreement
 * or nondisclosure agreement with Ambarella International LP or its authorized affiliates.
 * In the absence of such an agreement, you agree to promptly notify and return
 * this Software to Ambarella International LP.
 *
 * This file includes sample code and is only for internal testing and evaluation.  If you
 * distribute this sample code (whether in source, object, or binary code form), it will be
 * without any warranty or indemnity protection from Ambarella International LP or its affiliates.
 *
 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF NON-INFRINGEMENT,
 * MERCHANTABILITY, AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL AMBARELLA INTERNATIONAL LP OR ITS AFFILIATES BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; COMPUTER FAILURE OR MALFUNCTION; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 *
******************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <sched.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <signal.h>
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
#include <iav_ioctl.h>
#include <eazyai.h>
#include <opencv2/opencv.hpp>
#include <sys/syscall.h>
#include "utils.hpp"
#include "ssd_lpr_common.h"
#include "state_buffer.h"
#include "ssd.h"
#include "overlay_tool.h"
#include "lpr.hpp"

#define FILENAME_LENGTH				(256)
#define MAX_NET_NUM					(16)
#define DEFAULT_STATE_BUF_NUM		(3)
#define DEFAULT_STREAM_ID			(0)
#define DEFAULT_CHANNEL_ID			(0)
#define DEFAULT_SSD_LAYER_ID		(1)
#define DEFAULT_LPR_LAYER_ID		(0)
#define DEFAULT_RGB_TYPE			(1) /* 0: RGB, 1:BGR */
#define DEFAULT_SSD_CLASS_NUM		(2) /* For license and background */
#define DEFAULT_BACKGROUND_ID		(0)
#define DEFAULT_KEEP_TOP_K			(50)
#define DEFAULT_NMS_TOP_K			(100)
#define DEFAULT_NMS_THRES			(0.45f)
#define DEFAULT_SSD_CONF_THRES		(0.3f)
#define DEFAULT_LPR_CONF_THRES		(0.9f)
#define DRAW_LICNESE_UPSCALE_W		(0.2f)
#define DRAW_LICNESE_UPSCALE_H		(1.0f)
#define CHINESE_LICENSE_STR_LEN		(9)
#define TIME_MEASURE_LOOPS			(100)
#define IO_NAME_MAX_LEN				(512)
#ifndef MAX_IO_NUM
#define MAX_IO_NUM					(128)
#endif

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

// Network input port name
typedef struct port_name_s {
	char name[IO_NAME_MAX_LEN];
} port_name_t;

// Network IO port setup
typedef struct net_match_s {
	char net_name[FILENAME_LENGTH];
	uint32_t in_num;
	uint32_t out_num;
	port_name_t in_port[MAX_IO_NUM];
	port_name_t out_port[MAX_IO_NUM];
} net_match_t;

typedef struct global_control_param_s {
	// cmd line param
	uint8_t channel_id;
	uint8_t stream_id;
	uint8_t ssd_pyd_idx;
	uint8_t lpr_pyd_idx;
	uint32_t num_classes;
	uint32_t state_buf_num;
	uint32_t background_label_id;
	uint32_t keep_top_k;
	uint32_t nms_top_k;
	float nms_threshold;
	float conf_threshold;
	float recg_threshold;
	float overlay_text_width_ratio;
	float overlay_x_offset;
	uint16_t overlay_highlight_sec;
	uint16_t overlay_clear_sec;
	uint32_t verbose; /* network print time */
	uint32_t debug_en; /* 0: disable; 1: time measure,2: log; 3: run once & save picture */
	uint32_t rgb_type; /* 0: RGB; 1: BGR */
	uint32_t draw_plate_num;
	uint32_t abort_if_preempted;
	uint8_t ssd_priority;
	uint8_t lpr_priority;
	char priorbox_file[FILENAME_LENGTH];
	net_match_t net_pair[MAX_NET_NUM];
	ea_img_resource_t *img_resource;

	// run time control
	state_buffer_param_t ssd_result_buf;
	pthread_mutex_t access_buffer_mutex;
	sem_t sem_readable_buf;
	pthread_mutex_t vp_access_lock;
} global_control_param_t;

typedef struct SSD_ctx_s {
	ssd_net_ctx_t *ssd_net_ctx;
} SSD_ctx_t;

typedef struct lpr_thread_params_s {
	uint16_t width;
	uint16_t height;
	uint16_t pitch;
	uint16_t reserved;
	global_control_param_t *G_param;
} ssd_lpr_thread_params_t;

enum network_idx {
	SSD_IDX = 0,
	LPR_IDX = 1,
	LPHM_IDX = 2,
	NETWORK_NUM
};

volatile int run_flag = 1;

#define NO_ARG 0
#define HAS_ARG 1
enum numeric_short_options {
	INPUT,
	OUTPUT,
	NO_MEM,
	DUMP_MODE,
	CLASS_NUM,
	BACKGROUND_ID,
	KEEP_TOP_K,
	NMS_TOP_K,
	NMS_THRESHOLD,
	PRI_THRESHOLD,
	RECG_THRESHLD,
	PRIORBOX,
	CIRCULAR_BUFFER_NUM,
	SSD_PRIORITY,
	LPR_PRIORITY
};

static struct option long_options[] = {
	{"cavalry_bin", HAS_ARG, 0, 'b'},
	{"in", HAS_ARG, 0, INPUT},
	{"out", HAS_ARG, 0, OUTPUT},

	{"channel_id", HAS_ARG, 0, 'i'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"rgb_type", HAS_ARG, 0, 't'},
	{"ssd_pyd_id", HAS_ARG, 0, 'S'},
	{"lpr_pyd_id", HAS_ARG, 0, 'L'},

	{"class", HAS_ARG, 0, CLASS_NUM},
	{"background_id", HAS_ARG, 0, BACKGROUND_ID},
	{"top_k", HAS_ARG, 0, KEEP_TOP_K},
	{"nms_top_k", HAS_ARG, 0, NMS_TOP_K},
	{"nms_threshold", HAS_ARG, 0, NMS_THRESHOLD},
	{"pri_threshold", HAS_ARG, 0, PRI_THRESHOLD},
	{"recg_threshold", HAS_ARG, 0, RECG_THRESHLD},
	{"priorbox", HAS_ARG, 0, PRIORBOX},
	{"state_buf_num", HAS_ARG, 0, CIRCULAR_BUFFER_NUM},
	{"overlay_offset", HAS_ARG, 0, 'o'},
	{"hightlight_sec", HAS_ARG, 0, 'f'},
	{"clear_sec", HAS_ARG, 0, 'g'},
	{"text_ratio", HAS_ARG, 0, 'T'},
	{"plate_num", HAS_ARG, 0, 'N'},
	{"abort_if_preempted", HAS_ARG, 0, 'A'},
	{"ssd_priority", HAS_ARG, 0, SSD_PRIORITY},
	{"lpr_priority", HAS_ARG, 0, LPR_PRIORITY},
	{"debug_info", HAS_ARG, 0, 'd'},
	{"verbose", NO_ARG, 0, 'v'},

	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0},
};

static const char *short_options = "b:i:t:nd:o:f:g:T:S:L:s:N:A:vh";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	// Baisc info of network
	{"", "Network binary, generated by cavalry_gen"},
	{"", "\t\tInput port name, initial network input, specify after network"},
	{"", "\tOutput port name, \n\t\t\tfor multi output network,"
		"output order is command order, specify after network"},

	// Input data pre-process by Vporc library
	{"", "\tSet live input channel id, [0~4]"},
	{"", "\tSet live overlay display stream id, [0~8]"},
	{"", "\tYUB2RGB output data color space type, 0=RGB, 1=BGR, default is BGR"},
	{"", "\tPyramid layer index for SSD, default is 1"},
	{"", "\tPyramid layer index for LPR, default is 0"},

	// SSD Params for ARM layer
	{"", "\tClass number, for example, 2 classes for license and background"},
	{"", "Background label id, most is 0"},
	{"", "\tThe types num kept in detection result"},
	{"", "\tThe top types num will be checked for top_k"},
	{"", "Nms threshold for top_k, default is 0.45"},
	{"", "Priorbox threshold setting (0 ~ 1), default is 0.3"},
	{"", "License recognition threshold setting (0 ~ 1), default is 0.90"},
	{"", "\tPriorbox file path, generated by CV offline tool"},
	{"", "The number of circular_buffer, the default number is 2."
		"When number is 1, it means serial processing."},

	// Draw overlay params
	{"", "Draw overlay x axis start position, default is 0"},
	{"", "Overlay highlighted seconds for the new license plate, default is 5"},
	{"", "After these seconds, license overlay will be cleaned, default is 30"},
	{"", "\tSet the overlay text background length ratio, default is 1.0"},
	{"", "\tThe num of plates drawn on overlay, default is 8"},
	{"", "\tAbort the network if interrupted, default is on"},
	{"", "\tThe priority for SSD thread. Default 0. The larger the number the higher the priority."},
	{"", "\tThe priority for LPR thread. Default 1. The larger the number the higher the priority."},
	{"", "\tAbort the network if interrupted, default is on"},

	{"", "\tDebug info for ssd configuration and result."
		" 0: disable; 1: print time, 2: log; 3: run once & save picture"},
	{"", "\tPrint nnctrl verbose information."},
	{"", "\tPrint help info"},
};

static void usage(void)
{
	int i = 0;

	printf("test_ssd_lpr usage:\n");
	for (i = 0; i < (int)(sizeof(long_options) / sizeof(long_options[0])) - 1; i++) {
		if (isalpha(long_options[i].val))
			printf("-%c ", long_options[i].val);
		else
			printf("   ");
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0)
			printf(" [%s]", hint[i].arg);
		printf("\t%s\n", hint[i].str);
	}
	printf("\nNote:\n"
			"The cavalry.bin should be given in the order of SSD, LPR, LPHM.\n");
	printf("\nExample:\n"
		"  eazyai_video.sh --vin lt6911 --hdmi 1080p --stream_A 1080p --reallocate_mem overlay,0x04009000 "
		"--enc_dummy_latency 5 --pyramid_input_buf_id 0 --pyramid_manual_map 0x03 --pyramid_scale_type 2 "
		"--pyramid_item_num 8 --pyramid_layer_1_rescale_size 640x480"
		"\n\n  test_ssd_lpr -b mobilenetv1_ssd_cavalry.bin --in data --out mbox_loc --out mbox_conf_flatten "
		"--class 2 --background_id 0 --top_k 50 --nms_top_k 100 --nms_threshold 0.45 --pri_threshold 0.3 "
		"--priorbox lpr_priorbox_fp32.bin -i 0 "
		"-b segfree_inception_cavalry.bin --in data --out prob -b LPHM_cavalry.bin --in data --out dense\n"
		);

	return;
}

static int set_io_pair(char *in_opt, uint32_t count, port_name_t *io_port)
{
	int rval = 0;
	size_t len;

	do {
		if (count >= MAX_IO_NUM) {
			printf("IO pair number [%u] exceeds max IO number limits [%u].\n", count, MAX_IO_NUM);
			rval = -1;
			break;
		}

		len = strlen(in_opt);
		if (len >= sizeof(io_port[count].name)) {
			printf("io port name [%s] is too long, max[%lu]\n", in_opt, sizeof(io_port[count].name));
			rval = -1;
			break;
		}
		memcpy(io_port[count].name, in_opt, len);
		io_port[count].name[len] = 0;
	} while (0);

	return rval;
}

static int init_param(global_control_param_t *G_param, int argc, char **argv)
{
	uint32_t net_idx = 0;
	uint32_t net_idx_save = 0;
	uint32_t in_idx = 0;
	uint32_t out_idx = 0;

	int ch = 0;
	int rval = 0;
	int value = 0;
	float fvalue = 0.00f;
	int option_index = 0;
	char opt_buf[IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH];

	G_param->channel_id = DEFAULT_CHANNEL_ID;
	G_param->stream_id = DEFAULT_STREAM_ID;
	G_param->ssd_pyd_idx= DEFAULT_SSD_LAYER_ID;
	G_param->lpr_pyd_idx= DEFAULT_LPR_LAYER_ID;
	G_param->rgb_type = DEFAULT_RGB_TYPE;
	G_param->state_buf_num = DEFAULT_STATE_BUF_NUM;
	G_param->num_classes = DEFAULT_SSD_CLASS_NUM;
	G_param->background_label_id = DEFAULT_BACKGROUND_ID;
	G_param->keep_top_k = DEFAULT_KEEP_TOP_K;
	G_param->nms_top_k = DEFAULT_NMS_TOP_K;
	G_param->nms_threshold = DEFAULT_NMS_THRES;
	G_param->conf_threshold = DEFAULT_SSD_CONF_THRES;
	G_param->recg_threshold = DEFAULT_LPR_CONF_THRES;
	G_param->overlay_x_offset = DEFAULT_X_OFFSET;
	G_param->overlay_highlight_sec = DEFAULT_HIGHLIGHT_SEC;
	G_param->overlay_clear_sec = DEFAULT_CLEAR_SEC;
	G_param->overlay_text_width_ratio = DEFAULT_WIDTH_RATIO;
	G_param->draw_plate_num = DEFAULT_OVERLAY_LICENSE_NUM;
	G_param->ssd_priority = 0;
	G_param->lpr_priority = 1;
	G_param->debug_en = 0;
	G_param->abort_if_preempted = 1;
	G_param->verbose = 0;

	opterr = 0;
	while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
		case 'b':
			value = strlen(optarg);
			if (value >= FILENAME_LENGTH) {
				printf("Filename [%s] is too long [%u] (>%u).\n",
					optarg, value, FILENAME_LENGTH);
				rval = -1;
				break;
			}
			net_idx = net_idx_save;
			snprintf(G_param->net_pair[net_idx].net_name, sizeof(G_param->net_pair[net_idx].net_name), "%s", optarg);
			printf("Cavalry Bin: [%u][%s]\n", net_idx, G_param->net_pair[net_idx].net_name);
			++net_idx_save;
			break;
		case INPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				printf("io pair [%s] is too long [%u] (>%u).\n",
					optarg,	value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = -1;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			printf("INPUT: [%s]\n", opt_buf);
			in_idx = G_param->net_pair[net_idx].in_num;
			if (set_io_pair(opt_buf, in_idx,
				(port_name_t*)&G_param->net_pair[net_idx].in_port) < 0) {
				printf("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = -1;
				break;
			}
			G_param->net_pair[net_idx].in_num++;
			if (G_param->net_pair[net_idx].in_num > 1) {
				printf("Only support 1 image input, current input = %d \n",
					G_param->net_pair[net_idx].in_num);
				rval = -1;
				break;
			}
			break;
		case OUTPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				printf("io pair [%s] is too long [%u] (>%u).\n",
					optarg,	value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = -1;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			printf("OUTPUT: [%s]\n", opt_buf);
			out_idx = G_param->net_pair[net_idx].out_num;
			if (set_io_pair(opt_buf, out_idx,
				(port_name_t*)&G_param->net_pair[net_idx].out_port) < 0) {
				printf("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = -1;
				break;
			}
			G_param->net_pair[net_idx].out_num++;
			break;
		case 'i':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_CHANNEL_NUM) {
				printf("channel id[%d] should be [0~%d).\n", value, IAV_MAX_CHANNEL_NUM);
				rval = -1;
				break;
			}
			G_param->channel_id = (uint8_t)value;
			printf("Input channel id = %d\n", G_param->channel_id);
			break;
		case 's':
			value = atoi(optarg);
			if (value > IAV_STREAM_MAX_NUM_ALL || value < 0) {
				printf("stream_id[%d] should be [0~%d).\n", value, IAV_STREAM_MAX_NUM_ALL);
				rval = -1;
				break;
			}
			G_param->stream_id = value;
			printf("Input stream_id = %c \n", G_param->stream_id);
			break;
		case 'S':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_PYRAMID_LAYERS) {
				printf("SSD pyramid layer index[%d] should be [0~%d).\n", value, IAV_MAX_PYRAMID_LAYERS);
				rval = -1;
				break;
			}
			G_param->ssd_pyd_idx = (uint8_t)value;
			printf("SSD pyramid layer index = %d.\n", G_param->ssd_pyd_idx);
			break;
		case 'L':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_PYRAMID_LAYERS) {
				printf("LPR pyramid layer index[%d] should be [0~%d).\n", value, IAV_MAX_PYRAMID_LAYERS);
				rval = -1;
				break;
			}
			G_param->lpr_pyd_idx = (uint8_t)value;
			printf("LPR pyramid layer index = %d.\n", G_param->lpr_pyd_idx);
			break;
		case 'N':
			value = atoi(optarg);
			if (value < 0 || value > MAX_OVERLAY_PLATE_NUM) {
				printf("draw plate num[%d] should be [0~%d].\n", value, MAX_OVERLAY_PLATE_NUM);
				rval = -1;
				break;
			}
			G_param->draw_plate_num = (uint8_t)value;
			printf("draw plate num = %d.\n", G_param->draw_plate_num);
			break;
		case 't':
			G_param->rgb_type = !!atoi(optarg);
			printf("RGB data color space type = %d.\n", G_param->rgb_type);
			break;
		case SSD_PRIORITY:
			value = atoi(optarg);
			if (value < 0) {
				printf("SSD priority [%d] should be positive.\n", value);
				rval = -1;
				break;
			}
			G_param->ssd_priority = (uint8_t)value;
			printf("SSD priority = %u.\n", G_param->ssd_priority);
			break;
		case LPR_PRIORITY:
			value = atoi(optarg);
			if (value < 0) {
				printf("LPR priority [%d] should be positive.\n", value);
				rval = -1;
				break;
			}
			G_param->lpr_priority = (uint8_t)value;
			printf("LPR priority = %u.\n", G_param->lpr_priority);
			break;
		case CIRCULAR_BUFFER_NUM:
			value = atoi(optarg);
			if (value < 1) {
				printf("the circular_buffer_number should not be smaller than 1\n");
				rval = -1;
				break;
			}
			G_param->state_buf_num = value;
			break;
		case CLASS_NUM:
			value = atoi(optarg);
			if (value <= 0) {
				printf("num_classes should be bigger than 0\n");
				rval = -1;
				break;
			}
			G_param->num_classes = value;
			break;
		case BACKGROUND_ID:
			value = atoi(optarg);
			if (value < 0) {
				printf("background_label_id should not be smaller than 0\n");
				rval = -1;
				break;
			}
			G_param->background_label_id = value;
			break;
		case KEEP_TOP_K:
			value = atoi(optarg);
			if (value <= 0) {
				printf("keep_top_k should be bigger than 0\n");
				rval = -1;
				break;
			}
			G_param->keep_top_k = value;
			break;
		case NMS_TOP_K:
			value = atoi(optarg);
			if (value <= 0) {
				printf("nms_top_k should be bigger than 0\n");
				rval = -1;
				break;
			}
			G_param->nms_top_k = value;
			break;
		case NMS_THRESHOLD:
			fvalue = atof(optarg);
			if (fvalue < 0 || fvalue > 1.0f) {
				printf("invalid iteration number [%f], should be within [0, 1]\n",
					fvalue);
				rval = -1;
				break;
			}
			G_param->nms_threshold = fvalue;
			break;
		case PRI_THRESHOLD:
			fvalue = atof(optarg);
			if (fvalue < 0 || fvalue > 1.0f) {
				printf("invalid iteration number [%f], should be within [0, 1]\n",
					fvalue);
				rval = -1;
				break;
			}
			G_param->conf_threshold = fvalue;
			break;
		case RECG_THRESHLD:
			fvalue = atof(optarg);
			if (fvalue < 0 || fvalue > 1.0f) {
				printf("invalid iteration number [%f], should be within [0, 1]\n",
					fvalue);
				rval = -1;
				break;
			}
			G_param->recg_threshold = fvalue;
			break;
		case PRIORBOX:
			value = strlen(optarg);
			if (value >= FILENAME_LENGTH) {
				printf("file name length [%d] should be smaller than [%d]\n",
					value, FILENAME_LENGTH);
				rval = -1;
				break;
			}
			snprintf(G_param->priorbox_file, sizeof(G_param->priorbox_file), "%s", optarg);
			break;
		case 'o':
			fvalue = atof(optarg);
			if (fvalue < 0 || fvalue > 1) {
				printf("invalid x offset [%f], should be [0 ~ 1]\n", fvalue);
				rval = -1;
				break;
			}
			G_param->overlay_x_offset = fvalue;
			printf("The overlay_x_offset is %f\n",
				G_param->overlay_x_offset);
			break;
		case 'f':
			value = atoi(optarg);
			if (value < 0) {
				printf("invalid highlight second [%d], should not be negative\n",
					value);
				rval = -1;
				break;
			}
			G_param->overlay_highlight_sec= value;
			printf("The overlay highlight second is %d\n",
				G_param->overlay_highlight_sec);
			break;
		case 'g':
			value = atoi(optarg);
			if (value < 0) {
				printf("invalid clear overlay second num [%d], should not be negative\n", value);
				rval = -1;
				break;
			}
			G_param->overlay_clear_sec = value;
			printf("The clear overlay second num is %d\n",
				G_param->overlay_clear_sec);
			break;
		case 'T':
			fvalue = atof(optarg);
			if (fvalue < 0 || fvalue > 1.0f) {
				printf("invalid width ratio [%f], should be [0.0 ~ 1.0]\n", fvalue);
				rval = -1;
				break;
			}
			G_param->overlay_text_width_ratio = fvalue;
			printf("The overlay_text_width_ratio is %f\n",
				G_param->overlay_text_width_ratio);
			break;
		case 'd':
			value = atoi(optarg);
			if (value < 0 || value > DEBUG_LEVEL) {
				printf("Debug level(%d) should in range [0~%d].\n", value, DEBUG_LEVEL);
				rval = -1;
				break;
			}
			G_param->debug_en = value;
			if (G_param->debug_en >= TIME_LEVEL) {
				printf("[WARNING] In time measure debug mode." \
					"User should observe these time log flood in telnet terminal only!\n");
			}
			break;
		case 'A':
			value = atoi(optarg);
			G_param->abort_if_preempted = !!value;
			break;
		case 'v':
			G_param->verbose = 1;
			break;
		case 'h':
			usage();
			rval = -1;
			break;
		default:
			printf("unknown option found: %c\n", ch);
			rval = -1;
		}
		if (rval < 0) {
			printf("init_param error.");
			break;
		}
	}

	return rval;
}

static void upscale_normalized_rectangle(float x_min, float y_min,
	float x_max, float y_max, float w_ratio, float h_ratio,
	bbox_param_t *bbox_scaled)
{
	float obj_h = y_max - y_min;
	float obj_w = x_max - x_min;

	bbox_scaled->norm_min_x = max(0.0f, (x_min - obj_w * w_ratio / 2));
	bbox_scaled->norm_min_y = max(0.0f, (y_min - obj_h * h_ratio / 2));
	bbox_scaled->norm_max_x = min(1.0f, x_min + obj_w * (1.0f + w_ratio / 2));
	bbox_scaled->norm_max_y = min(1.0f, y_min + obj_h * (1.0f + h_ratio / 2));

	return;
}

static void draw_overlay_preprocess(draw_plate_list_t *draw_plate_list,
	license_list_t *license_result, bbox_param_t *bbox_param, global_control_param_t *G_param)
{
	uint32_t i = 0;
	int draw_num = 0;
	bbox_param_t scaled_bbox_draw[MAX_DETECTED_LICENSE_NUM];
	license_plate_t *plates = draw_plate_list->license_plate;
	license_info_t *license_info = license_result->license_info;

	license_result->license_num = min(license_result->license_num, MAX_OVERLAY_PLATE_NUM);
	for (i = 0; i < license_result->license_num; ++i) {
		if (license_info[i].conf > G_param->recg_threshold &&
			strlen(license_info[i].text) == CHINESE_LICENSE_STR_LEN) {
			upscale_normalized_rectangle(bbox_param[i].norm_min_x, bbox_param[i].norm_min_y,
			bbox_param[i].norm_max_x, bbox_param[i].norm_max_y,
				DRAW_LICNESE_UPSCALE_W, DRAW_LICNESE_UPSCALE_H, &scaled_bbox_draw[i]);
			plates[draw_num].bbox.norm_min_x = scaled_bbox_draw[i].norm_min_x;
			plates[draw_num].bbox.norm_min_y = scaled_bbox_draw[i].norm_min_y;
			plates[draw_num].bbox.norm_max_x = scaled_bbox_draw[i].norm_max_x;
			plates[draw_num].bbox.norm_max_y = scaled_bbox_draw[i].norm_max_y;
			plates[draw_num].conf = license_info[i].conf;
			memset(plates[draw_num].text, 0, sizeof(plates[draw_num].text));
			snprintf(plates[draw_num].text, sizeof(plates[draw_num].text), "%s", license_info[i].text);
			plates[draw_num].text[sizeof(plates[draw_num].text) - 1] = '\0';
			++draw_num;
			if (G_param->debug_en >= INFO_LEVEL) {
				printf("Drawed license: %s, conf: %f\n",
					license_info[i].text, license_info[i].conf);
			}
		}
	}
	draw_plate_list->license_num = draw_num;

	return;
}

static int lpr_critical_resource(uint16_t *license_num, bbox_param_t *bbox_param,
	state_buffer_t *ssd_mid_buf, global_control_param_t *G_param)
{
	int i, rval = 0;

	do {
		RVAL_OK(read_state_buffer(ssd_mid_buf, &G_param->ssd_result_buf,
			&G_param->access_buffer_mutex, &G_param->sem_readable_buf));
		*license_num = ssd_mid_buf->object_num;
		if (*license_num > MAX_DETECTED_LICENSE_NUM) {
			printf("ERROR: license_num[%d] > MAX_DETECTED_LICENSE_NUM[%d].\n",
				*license_num, MAX_DETECTED_LICENSE_NUM);
			rval = -1;
			break;
		}
		for (i = 0; i < *license_num; ++i) {
			bbox_param[i].norm_min_x = ssd_mid_buf->bbox_param[i].norm_min_x;
			bbox_param[i].norm_min_y = ssd_mid_buf->bbox_param[i].norm_min_y;
			bbox_param[i].norm_max_x = ssd_mid_buf->bbox_param[i].norm_max_x;
			bbox_param[i].norm_max_y = ssd_mid_buf->bbox_param[i].norm_max_y;
		}
		if (G_param->debug_en >= INFO_LEVEL) {
			printf("\n-----------------------------------------------------------------------\n");
			printf("LPR got bboxes:\n");
			for (i = 0; i < *license_num; ++i) {
				printf("%d\t(%4f, %4f)\t\t(%4f, %4f)\n", i,
					bbox_param[i].norm_min_x, bbox_param[i].norm_min_y,
					bbox_param[i].norm_max_x, bbox_param[i].norm_max_y);
			}
			printf("-----------------------------------------------------------------------\n\n");
		}
	} while (0);

	return rval;
}

static int init_LPR(LPR_ctx_t *LPR_ctx, global_control_param_t *G_param)
{
	int rval = 0;
	do {
		LPR_ctx->LPHM_net_ctx.input_name = G_param->net_pair[LPHM_IDX].in_port[0].name;
		LPR_ctx->LPHM_net_ctx.output_name = G_param->net_pair[LPHM_IDX].out_port[0].name;
		LPR_ctx->LPHM_net_ctx.net_name = G_param->net_pair[LPHM_IDX].net_name;
		LPR_ctx->LPHM_net_ctx.net_verbose = G_param->verbose;
		LPR_ctx->LPHM_net_ctx.net_param.priority = LPR_PRIORITY;
		LPR_ctx->LPR_net_ctx.input_name = G_param->net_pair[LPR_IDX].in_port[0].name;
		LPR_ctx->LPR_net_ctx.output_name = G_param->net_pair[LPR_IDX].out_port[0].name;
		LPR_ctx->LPR_net_ctx.net_name = G_param->net_pair[LPR_IDX].net_name;
		LPR_ctx->LPR_net_ctx.net_verbose = G_param->verbose;
		LPR_ctx->LPR_net_ctx.net_param.priority = G_param->lpr_priority;
		LPR_ctx->debug_en = G_param->debug_en;
		RVAL_OK(LPR_init(LPR_ctx));

	} while (0);

	return rval;
}

static void deinit_LPR(LPR_ctx_t *LPR_ctx)
{
	LPR_deinit(LPR_ctx);
	EA_LOG_NOTICE("LPR_deinit.\n");

	return;
}

static void *run_lpr_pthread(void *lpr_param_thread)
{
	int rval;
	ssd_lpr_thread_params_t *lpr_param =
		(ssd_lpr_thread_params_t*)lpr_param_thread;
	global_control_param_t *G_param = lpr_param->G_param;
	LPR_ctx_t LPR_ctx;
	ea_env_vproc_tid_attr_t attr;
	int tid = syscall(SYS_gettid);

	// Detection result param
	bbox_param_t bbox_param[MAX_DETECTED_LICENSE_NUM];
	draw_plate_list_t draw_plate_list;
	uint16_t license_num = 0;
	license_list_t license_result;
	state_buffer_t *ssd_mid_buf;
	ea_img_resource_data_t * data = NULL;
	ea_tensor_t *img_tensor = NULL;

	// Time mesurement
	uint64_t start_time = 0;
	uint64_t debug_time = 0;
	float sum_time = 0.0f;
	float average_license_num = 0.0f;
	uint32_t loop_count = 1;
	uint32_t debug_en = G_param->debug_en;

	do {
		memset(&draw_plate_list, 0, sizeof(draw_plate_list));
		memset(&bbox_param, 0, sizeof(bbox_param));
		memset(&attr, 0, sizeof(attr));

		attr.priority = G_param->lpr_priority;
		RVAL_OK(ea_env_set_vproc_tid_attr(tid, &attr));

		LPR_ctx.img_h = lpr_param->height;
		LPR_ctx.img_w = lpr_param->width;
		RVAL_OK(init_LPR(&LPR_ctx, G_param));
		RVAL_OK(alloc_single_state_buffer(&G_param->ssd_result_buf, &ssd_mid_buf));

		while (run_flag) {
			RVAL_OK(lpr_critical_resource(&license_num, bbox_param,
				ssd_mid_buf, G_param));
			start_time = gettimeus();
			data = (ea_img_resource_data_t *)ssd_mid_buf->img_resource_addr;
			if (license_num == 0) {
				RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, data));
				continue;
			}
			img_tensor = data->tensor_group[G_param->lpr_pyd_idx];

			if (G_param->abort_if_preempted) {
				pthread_mutex_lock(&G_param->vp_access_lock);
			}
			RVAL_OK(LPR_run_vp_preprocess(&LPR_ctx, img_tensor, license_num, (void*)bbox_param));
			if (G_param->abort_if_preempted) {
				pthread_mutex_unlock(&G_param->vp_access_lock); // unlock to let SSD run during LPR ARM time
			}

			RVAL_OK(LPR_run_arm_preprocess(&LPR_ctx, license_num));
			if (G_param->abort_if_preempted) {
				pthread_mutex_lock(&G_param->vp_access_lock);
			}
			RVAL_OK(LPR_run_vp_recognition(&LPR_ctx, license_num, &license_result));
			draw_overlay_preprocess(&draw_plate_list, &license_result,
				bbox_param, G_param);
			TIME_MEASURE_START(debug_en);
			RVAL_OK(set_overlay_image(img_tensor, &draw_plate_list));
			TIME_MEASURE_END("[LPR] LPR draw overlay time", debug_en);
			if (G_param->abort_if_preempted) {
				pthread_mutex_unlock(&G_param->vp_access_lock);
			}

			RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, data));
			sum_time += (gettimeus() - start_time);
			++loop_count;
			average_license_num += license_num;
			if (loop_count == TIME_MEASURE_LOOPS) {
				printf("[%d loops] LPR average time license_num[%f]: %f ms, per license %f ms\n",
					TIME_MEASURE_LOOPS, average_license_num / TIME_MEASURE_LOOPS,
					sum_time / (1000 * TIME_MEASURE_LOOPS),
					((average_license_num > 0.0f) ? (sum_time / (1000 * average_license_num)) : 0.0f));
				sum_time = 0;
				loop_count = 1;
				average_license_num = license_num;
			}
			if (debug_en == DEBUG_LEVEL) {
				run_flag = 0;
				printf("In debug mode, stop after one loop!\n");
			}
		}
	} while (0);
	do {
		run_flag = 0;
		free_single_state_buffer(ssd_mid_buf);
		deinit_LPR(&LPR_ctx);
		printf("LPR thread quit.\n");
	} while (0);

	return NULL;
}

static int ssd_critical_resource(
	ssd_net_final_result_t *ssd_result,
	ea_img_resource_data_t* imgs_data_addr, int ssd_result_num,
	state_buffer_t *ssd_mid_buf, global_control_param_t *G_param)
{
	int i, rval = 0;
	ea_img_resource_data_t covered_imgs_addr;
	uint8_t buffer_covered = 0;

	do {
		ssd_result_num = min(MAX_DETECTED_LICENSE_NUM, ssd_result_num);
		for (i = 0; i < ssd_result_num; i++) {
			ssd_mid_buf->bbox_param[i].norm_max_x =
				ssd_result->bbox[i].x_max;
			ssd_mid_buf->bbox_param[i].norm_max_y =
				ssd_result->bbox[i].y_max;
			ssd_mid_buf->bbox_param[i].norm_min_x =
				ssd_result->bbox[i].x_min;
			ssd_mid_buf->bbox_param[i].norm_min_y =
				ssd_result->bbox[i].y_min;
		}
		ssd_mid_buf->object_num = ssd_result_num;
		memcpy(ssd_mid_buf->img_resource_addr, imgs_data_addr,
			G_param->ssd_result_buf.img_resource_len);
		RVAL_OK(write_state_buffer(&G_param->ssd_result_buf, ssd_mid_buf,
			&G_param->access_buffer_mutex, &G_param->sem_readable_buf,
			(void*)&covered_imgs_addr, &buffer_covered));
		if (buffer_covered) {
			RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, &covered_imgs_addr));
		}
	} while (0);

	return rval;
}

static int init_ssd(SSD_ctx_t *SSD_ctx, global_control_param_t *G_param)
{
	int rval = 0;
	ssd_net_params_t ssd_net_params;

	do {
		memset(&ssd_net_params, 0, sizeof(ssd_net_params));

		// set params for ssd_net
		ssd_net_params.model_path = G_param->net_pair[SSD_IDX].net_name;
		ssd_net_params.priorbox_path = G_param->priorbox_file;
		ssd_net_params.label_path = NULL; // it is needed if change class, ignore it to avoid blocking usage
		ssd_net_params.input_name = G_param->net_pair[SSD_IDX].in_port[0].name;
		ssd_net_params.output_loc = G_param->net_pair[SSD_IDX].out_port[0].name;
		ssd_net_params.output_conf = G_param->net_pair[SSD_IDX].out_port[1].name;

		ssd_net_params.abort_if_preempted = G_param->abort_if_preempted;
		ssd_net_params.priority = G_param->ssd_priority;
		ssd_net_params.nnctrl_print_time = (G_param->verbose);

		ssd_net_params.conf_threshold = G_param->conf_threshold;
		ssd_net_params.nms_top_k = G_param->nms_top_k;
		ssd_net_params.keep_top_k = G_param->keep_top_k;
		ssd_net_params.nms_threshold = G_param->nms_threshold;
		ssd_net_params.background_label_id = G_param->background_label_id;
		ssd_net_params.class_num = G_param->num_classes;
		ssd_net_params.unnormalized = 0;
		ssd_net_params.thread_num = 2;

		// EA_P_BOX_CXCYWH  --> [Xcenter, Ycenter, Width, Height]
		// EA_P_BOX_XYXY  --> [Xmin, Ymin, Xmax, Ymax]
		// EA_P_BOX_YXYX  --> [Ymin, Xmin, Ymax, Xmax]
		ssd_net_params.box_coord_type = EA_P_BOX_XYXY; // caffe: [Xmin, Ymin, Xmax, Ymax]
		ssd_net_params.priorbox_scale_factors.center_x = 0; // caffe: {0, 0, 0, 0}
		ssd_net_params.priorbox_scale_factors.center_y = 0; // caffe: {0, 0, 0, 0}
		ssd_net_params.priorbox_scale_factors.w = 0; // caffe: {0, 0, 0, 0}
		ssd_net_params.priorbox_scale_factors.h = 0; // caffe: {0, 0, 0, 0}

		ssd_net_params.debug_en = (G_param->debug_en >= INFO_LEVEL);

		// ssd_net_init()
		SSD_ctx->ssd_net_ctx = (ssd_net_ctx_t *)ssd_net_init(&ssd_net_params);
		EA_R_ASSERT(SSD_ctx->ssd_net_ctx != NULL);
	} while (0);

	return rval;
}

static void deinit_ssd(SSD_ctx_t *SSD_ctx)
{
	ssd_net_deinit(SSD_ctx->ssd_net_ctx);
	EA_LOG_NOTICE("deinit_ssd\n");
}

static void wait_vp_available(pthread_mutex_t *vp_access_lock)
{
	pthread_mutex_lock(vp_access_lock);
	pthread_mutex_unlock(vp_access_lock);

	return;
}

static void *run_ssd_pthread(void *ssd_thread_params)
{
	int rval = 0;
	uint32_t i = 0;
	ssd_lpr_thread_params_t *ssd_param =
		(ssd_lpr_thread_params_t*)ssd_thread_params;
	global_control_param_t *G_param = ssd_param->G_param;
	ea_env_vproc_tid_attr_t attr;
	int tid = syscall(SYS_gettid);

	// SSD param
	SSD_ctx_t SSD_ctx;
	int ssd_result_num = 0;
	bbox_param_t scaled_license_plate;
	state_buffer_t *ssd_mid_buf;
	ssd_net_final_result_t ssd_net_result;
	bbox_list_t bbox_list;

	// image related
	ea_tensor_t *img_tensor = NULL;
	ea_img_resource_data_t data;
	uint32_t dsp_pts;

	// Time measurement
	uint64_t start_time = 0;
	uint64_t debug_time = 0;
	float sum_time = 0.0f;
	uint32_t loop_count = 1;
	uint32_t debug_en = G_param->debug_en;

	do {
		memset(&ssd_net_result, 0, sizeof(ssd_net_result));
		memset(&data, 0, sizeof(data));
		memset(&SSD_ctx, 0, sizeof(SSD_ctx_t));
		memset(&scaled_license_plate, 0, sizeof(scaled_license_plate));
		memset(&attr, 0, sizeof(attr));

		attr.priority = G_param->ssd_priority;
		RVAL_OK(ea_env_set_vproc_tid_attr(tid, &attr));

		RVAL_OK(init_ssd(&SSD_ctx, G_param));
		RVAL_OK(alloc_single_state_buffer(&G_param->ssd_result_buf, &ssd_mid_buf));

		while (run_flag) {
			RVAL_OK(ea_img_resource_hold_data(G_param->img_resource, &data));
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			img_tensor = data.tensor_group[G_param->ssd_pyd_idx];
			dsp_pts = data.dsp_pts;
			SAVE_TENSOR_IN_DEBUG_MODE("SSD_pyd.jpg", img_tensor, debug_en);

			start_time = gettimeus();

			TIME_MEASURE_START(debug_en);
			RVAL_OK(ea_cvt_color_resize(img_tensor, SSD_ctx.ssd_net_ctx->input_tensor,
				EA_COLOR_YUV2BGR_NV12, EA_VP));
			TIME_MEASURE_END("[SSD] preprocess time", debug_en);

			TIME_MEASURE_START(debug_en);
			if (G_param->abort_if_preempted) {
				wait_vp_available(&G_param->vp_access_lock);
			}
			rval = ssd_net_run_vp_forward(SSD_ctx.ssd_net_ctx);
			if (rval < 0) {
				if (rval == -EAGAIN) {
					do {
						if (G_param->abort_if_preempted) {
							wait_vp_available(&G_param->vp_access_lock);
						}
						rval = ea_net_resume(SSD_ctx.ssd_net_ctx->net);
						if (rval == -EINTR) {
							printf("SSD network interrupt by signal in resume\n");
							break;
						}
					} while (rval == -EAGAIN);
				} else if (rval == -EINTR) {
					printf("SSD network interrupt by signal in run\n");
					break;
				} else {
					printf("ssd_net_run_vp_forward failed, ret: %d\n", rval);
					rval = -1;
					break;
				}
			}

			ea_tensor_sync_cache(SSD_ctx.ssd_net_ctx->output_loc_tensor, EA_VP, EA_CPU);
			ea_tensor_sync_cache(SSD_ctx.ssd_net_ctx->output_conf_tensor, EA_VP, EA_CPU);
			TIME_MEASURE_END("[SSD] network time", debug_en);

			TIME_MEASURE_START(debug_en);
			memset(&ssd_net_result, 0, sizeof(ssd_net_result));
			RVAL_OK(ssd_net_run_arm_postproc(SSD_ctx.ssd_net_ctx,
				(uint8_t *)ea_tensor_data(SSD_ctx.ssd_net_ctx->output_loc_tensor),
				(uint8_t *)ea_tensor_data(SSD_ctx.ssd_net_ctx->output_conf_tensor),
				&ssd_net_result));
			TIME_MEASURE_END("[SSD] ARM postprocess time", debug_en);

			TIME_MEASURE_START(debug_en);
			ssd_result_num = min(ssd_net_result.valid_det_count, MAX_DETECTED_LICENSE_NUM);
			bbox_list.bbox_num = min(ssd_result_num, MAX_OVERLAY_PLATE_NUM);
			ssd_critical_resource(&ssd_net_result, &data,
				bbox_list.bbox_num, ssd_mid_buf, G_param);

			for (i = 0; i < bbox_list.bbox_num; ++i) {
				upscale_normalized_rectangle(ssd_net_result.bbox[i].x_min,
				ssd_net_result.bbox[i].y_min,
				ssd_net_result.bbox[i].x_max,
				ssd_net_result.bbox[i].y_max,
				DRAW_LICNESE_UPSCALE_W, DRAW_LICNESE_UPSCALE_H, &scaled_license_plate);
				bbox_list.bbox[i].norm_min_x = scaled_license_plate.norm_min_x;
				bbox_list.bbox[i].norm_min_y = scaled_license_plate.norm_min_y;
				bbox_list.bbox[i].norm_max_x = scaled_license_plate.norm_max_x;
				bbox_list.bbox[i].norm_max_y = scaled_license_plate.norm_max_y;
			}
			RVAL_OK(set_overlay_bbox(&bbox_list));
			RVAL_OK(show_overlay(dsp_pts));
			TIME_MEASURE_END("[SSD] post-process time", debug_en);

			sum_time += (gettimeus() - start_time);
			++loop_count;
			if (loop_count == TIME_MEASURE_LOOPS) {
				printf("SSD average time [per %d loops]: %f ms\n",
					TIME_MEASURE_LOOPS, sum_time / (1000 * TIME_MEASURE_LOOPS));
				sum_time = 0;
				loop_count = 1;
			}
		}
	} while (0);
	do {
		run_flag = 0;
		deinit_ssd(&SSD_ctx);
		free_single_state_buffer(ssd_mid_buf);
		printf("SSD thread quit.\n");
	} while (0);

	return NULL;
}

static int start_ssd_lpr(global_control_param_t *G_param)
{
	int rval = 0;
	pthread_t ssd_pthread_id = 0;
	pthread_t lpr_pthread_id = 0;
	ssd_lpr_thread_params_t lpr_thread_params;
	ssd_lpr_thread_params_t ssd_thread_params;

	ea_tensor_t *img_tensor = NULL;
	ea_img_resource_data_t data;

	do {
		memset(&lpr_thread_params, 0 , sizeof(lpr_thread_params));
		memset(&data, 0, sizeof(data));
		RVAL_OK(ea_img_resource_hold_data(G_param->img_resource, &data));
		RVAL_ASSERT(data.tensor_group != NULL);
		RVAL_ASSERT(data.tensor_num >= 1);
		img_tensor = data.tensor_group[G_param->lpr_pyd_idx];
		lpr_thread_params.height = ea_tensor_shape(img_tensor)[2];
		lpr_thread_params.width = ea_tensor_shape(img_tensor)[3];
		lpr_thread_params.pitch = ea_tensor_pitch(img_tensor);
		lpr_thread_params.G_param = G_param;
		img_tensor = data.tensor_group[G_param->ssd_pyd_idx];
		ssd_thread_params.height = ea_tensor_shape(img_tensor)[2];
		ssd_thread_params.width = ea_tensor_shape(img_tensor)[3];
		ssd_thread_params.pitch = ea_tensor_pitch(img_tensor);
		ssd_thread_params.G_param = G_param;
		RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, &data));
		rval = pthread_create(&ssd_pthread_id, NULL, run_ssd_pthread, (void*)&ssd_thread_params);
		RVAL_ASSERT(rval == 0);
		rval = pthread_create(&lpr_pthread_id, NULL, run_lpr_pthread, (void*)&lpr_thread_params);
		RVAL_ASSERT(rval == 0);
	} while (0);

	if (lpr_pthread_id > 0) {
		pthread_join(lpr_pthread_id, NULL);
	}
	if (ssd_pthread_id > 0) {
		pthread_join(ssd_pthread_id, NULL);
	}
	printf("Main thread quit.\n");

	return rval;
}

static void sigstop(int signal_number)
{
	(void)signal_number;
	run_flag = 0;
	printf("sigstop msg, exit live mode\n");

	return;
}

static int env_init(global_control_param_t *G_param)
{
	int rval = 0;;

	do {
		RVAL_OK(ea_env_open(EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL
			| EA_ENV_ENABLE_OSD_STREAM));
		EA_R_OK(ea_utils_env_callbacks_register());
		G_param->img_resource = ea_img_resource_new(EA_PYRAMID,
			(void *)(unsigned long)G_param->channel_id);
		RVAL_ASSERT(G_param->img_resource != NULL);
		RVAL_OK(init_overlay_tool(G_param->stream_id,
			G_param->overlay_x_offset, G_param->overlay_highlight_sec,
			G_param->overlay_clear_sec, G_param->overlay_text_width_ratio,
			G_param->draw_plate_num, G_param->debug_en));
		RVAL_OK(init_state_buffer_param(&G_param->ssd_result_buf,
			G_param->state_buf_num, (uint16_t)sizeof(ea_img_resource_data_t),
			MAX_DETECTED_LICENSE_NUM, (G_param->debug_en >= INFO_LEVEL)));
		pthread_mutex_init(&G_param->access_buffer_mutex, NULL);
		if (G_param->abort_if_preempted) {
			pthread_mutex_init(&G_param->vp_access_lock, NULL);
		}
		sem_init(&G_param->sem_readable_buf, 0, 0);
	} while(0);

	return rval;
}

static void env_deinit(global_control_param_t *G_param)
{
	pthread_mutex_destroy(&G_param->access_buffer_mutex);
	if (G_param->abort_if_preempted) {
		pthread_mutex_destroy(&G_param->vp_access_lock);
	}
	sem_destroy(&G_param->sem_readable_buf);
	deinit_state_buffer_param(&G_param->ssd_result_buf);
	deinit_overlay_tool();
	ea_img_resource_free(G_param->img_resource);
	G_param->img_resource = NULL;
	ea_env_close();

	return;
}

int main(int argc, char **argv)
{
	int rval = 0;
	global_control_param_t G_param;

	signal(SIGINT, sigstop);
	signal(SIGQUIT, sigstop);
	signal(SIGTERM, sigstop);

	do {
		memset(&G_param, 0, sizeof(global_control_param_t));
		if (argc < 2) {
			usage();
			rval = -1;
			break;
		}
		RVAL_OK(init_param(&G_param, argc, argv));
		RVAL_OK(env_init(&G_param));
		RVAL_OK(start_ssd_lpr(&G_param));
	} while (0);
	env_deinit(&G_param);
	printf("All Quit.\n");

	return rval;
}


