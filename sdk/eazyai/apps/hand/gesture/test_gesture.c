/*******************************************************************************
 * test_gesture.c
 *
 * History:
 *    2023/10/23  - [Qiangqiang Zhang] created
 *
 * Copyright (c) 2023 Ambarella International LP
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
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <time.h>
#include <signal.h>
#include <stdint.h>
#include <eazyai.h>
#include <iav_ioctl.h>
#include <math.h>
#include "hand_detection.h"
#include "gesture_classification.h"


#define FILENAME_LENGTH				(256)
#define NETWORK_NUM					(2)
#define TIME_MEASURE_LOOPS			(100)
#define IO_NAME_MAX_LEN				(512)
#define DEFAULT_DETECTION_PYD_IDX	(1)
#define DEFAULT_GESTURE_PYD_IDX		(2)

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
	DRAW_MODE_FILE,
};

#define DEFAULT_DRAW_MODE		(DRAW_MODE_STREAM)
#ifndef MAX_IO_NUM
#define MAX_IO_NUM				(128)
#endif

#define CHECK_BBOX_VALUE(value) do { \
	if (value < 0) { \
		value = 0; \
	} \
	if (value > 1.0f) { \
		value = 1.0f; \
	} \
} while(0)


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

typedef struct bbox_expand_ratio_s {
	float x_start;
	float y_start;
	float x_end;
	float y_end;
} bbox_expand_ratio_t;

typedef struct global_param_s {
	uint32_t channel_id;
	uint32_t stream_id;
	uint32_t log_level;
	uint32_t detection_pyd_idx;
	uint32_t gesture_pyd_idx;
	uint32_t parser_max_det;
	int draw_mode;
	int max_det_idx;
	bbox_expand_ratio_t expand_ratio;
	char input_dir[FILENAME_LENGTH];
	char output_dir[FILENAME_LENGTH];

	float display_w;
	float display_h;
	ea_display_t *display;

	net_match_t net_pair[NETWORK_NUM];
	ea_img_resource_t *img_resource;

	// run time control
	hand_det_ctx_t *hand_detection_ctx_p;
	gesture_class_ctx_t *gesture_class_ctx_p;
} global_param_t;

volatile int run_flag = 1;

#define NO_ARG 0
#define HAS_ARG 1
enum numeric_short_options {
	INPUT,
	OUTPUT,
	INPUT_DIR,
	OUTPUT_DIR,
	HAND_DETECT_THRESHOLD,
	HAND_DETECT_NMS_THRESHOLD,
};

static struct option long_options[] = {
	{"cavalry_bin", HAS_ARG, 0, 'b'},
	{"in", HAS_ARG, 0, INPUT},
	{"out", HAS_ARG, 0, OUTPUT},

	{"in_dir", HAS_ARG, 0, INPUT_DIR},
	{"out_dir", HAS_ARG, 0, OUTPUT_DIR},

	{"channel_id", HAS_ARG, 0, 'i'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"detect_id", HAS_ARG, 0, 'D'},
	{"gesture_id", HAS_ARG, 0, 'G'},

	{"det_thres", HAS_ARG, 0, HAND_DETECT_THRESHOLD},
	{"nms_thres", HAS_ARG, 0, HAND_DETECT_NMS_THRESHOLD},
	{"gesture_thres", HAS_ARG, 0, 'g'},
	{"parser_max_det", HAS_ARG, 0, 'p'},
	{"expand_ratio", HAS_ARG, 0, 'r'},

	{"draw_mode", HAS_ARG, 0, 'm'},
	{"log_level", HAS_ARG, 0, 'd'},

	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0},
};

static const char *short_options = "b:i:s:D:G:g:p:r:m:d:h";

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

	{"", "\tThe path to folder containing JEPG images."},
	{"", "\tThe path to folder saving output files."},

	// Data source, destination
	{"", "\tSet live input channel id, [0~4]"},
	{"", "\tSet live overlay display stream id, [0~8]"},
	{"", "\tSet detection network source pyramid buffer layer id, [0~5]. Default 1."},
	{"", "\tSet gesture network source pyramid buffer layer id, [0~5]. Default 2."},

	// Post-proc param
	{"", "\tDetection score threshold setting"},
	{"", "\tNMS IOU filtering thresh"},
	{"", "Gesture score threshold, default is 0.7"},
	{"", "Only parser the detection results of the largest area"},
	{"", "Expansion rate(relative to w or h) of bbox. e.g.(x_start,x_end,y_start,y_end): -0.2,0.2,-0.3,0.2"},

	// Draw OSD params
	{"", "\tSet result showing method, 0: VOUT, 1: Stream, 2: File, default is 1"},

	{"", "\tSet the log level."},

	{"", "\tPrint help info"},
};

static void usage(void)
{
	int i = 0;

	printf("\ntest_gesture usage:\n");
	for (i = 0; i < (int)(sizeof(long_options) / sizeof(long_options[0])) - 1; ++i) {
		if (isalpha(long_options[i].val))
			printf("-%c ", long_options[i].val);
		else
			printf("   ");
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0)
			printf(" [%s]", hint[i].arg);
		printf("\t%s\n", hint[i].str);
	}
	printf("\nExample:\n"
		"\ttest_gesture -b yolov5_hand_detection.bin --in images"
		" --out /model.11/Conv_output_0 --out /model.16/Conv_output_0 --out /model.21/Conv_output_0 "
		" -b gesture_cavalry.bin --in input --out output \n"
		);

	return;
}

static int set_io_pair(char *in_opt, uint32_t count, port_name_t *io_port)
{
	int rval = EA_SUCCESS;
	size_t len;

	do {
		if (count >= MAX_IO_NUM) {
			printf("IO pair number [%u] exceeds max IO number limits [%u].\n",
				count, MAX_IO_NUM);
			rval = EA_FAIL;
			break;
		}

		len = strlen(in_opt);
		if (len >= sizeof(io_port[count].name)) {
			printf("io port name [%s] is too long, max[%lu]\n", in_opt, sizeof(io_port[count].name));
			rval = EA_FAIL;
			break;
		}
		memcpy(io_port[count].name, in_opt, len);
		io_port[count].name[len] = 0;
	} while (0);

	return rval;
}

static int parse_param(int argc, char **argv, global_param_t *G_param)
{
	uint32_t net_idx = 0;
	uint32_t net_idx_save = 0;
	uint32_t in_idx = 0;
	uint32_t out_idx = 0;

	int ch = 0;
	int rval = EA_SUCCESS;
	int value = 0;
	float fvalue = 0.00f;
	int option_index = 0;
	char opt_buf[IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH];

	opterr = 0;
	while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
		case 'b':
			value = strlen(optarg);
			if (value >= FILENAME_LENGTH) {
				EA_LOG_ERROR("Filename [%s] is too long [%u] (>%u).\n",
					optarg, value, FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			net_idx = net_idx_save;
			if (net_idx >= NETWORK_NUM) {
				EA_LOG_ERROR("Too many cavalry bins, should only take [%d].\n", NETWORK_NUM);
				rval = EA_FAIL;
				break;
			}
			snprintf(G_param->net_pair[net_idx].net_name, sizeof(G_param->net_pair[net_idx].net_name), "%s", optarg);
			EA_LOG_NOTICE("Cavalry Bin: [%u][%s]\n", net_idx, G_param->net_pair[net_idx].net_name);
			++net_idx_save;
			break;
		case INPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				EA_LOG_ERROR("io pair [%s] is too long [%u] (>%u).\n",
					optarg, value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			EA_LOG_NOTICE("INPUT: [%s]\n", opt_buf);
			in_idx = G_param->net_pair[net_idx].in_num;
			if (set_io_pair(opt_buf, in_idx,
				(port_name_t *)&G_param->net_pair[net_idx].in_port) < 0) {
				EA_LOG_ERROR("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = EA_FAIL;
				break;
			}
			G_param->net_pair[net_idx].in_num++;
			if (G_param->net_pair[net_idx].in_num > 1) {
				EA_LOG_ERROR("Only support 1 image input, current input = %d \n",
					G_param->net_pair[net_idx].in_num);
				rval = EA_FAIL;
				break;
			}
			break;
		case OUTPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				EA_LOG_ERROR("io pair [%s] is too long [%u] (>%u).\n",
					optarg,	value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			EA_LOG_NOTICE("OUTPUT: [%s]\n", opt_buf);
			out_idx = G_param->net_pair[net_idx].out_num;
			if (set_io_pair(opt_buf, out_idx,
				(port_name_t *)&G_param->net_pair[net_idx].out_port) < 0) {
				EA_LOG_ERROR("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = EA_FAIL;
				break;
			}
			G_param->net_pair[net_idx].out_num++;
			break;
		case INPUT_DIR:
			value = strlen(optarg);
			if (value == 0) {
				printf("input_dir is empty\n");
				rval = -1;
				break;
			}
			if (value >= FILENAME_LENGTH) {
				printf("input_dir should be no more than %d characters\n", FILENAME_LENGTH);
				rval = -1;
				break;
			}
			snprintf(G_param->input_dir, FILENAME_LENGTH, "%s", optarg);
			if (optarg[value - 1] != '/') {
				strncat(G_param->input_dir, "/", FILENAME_LENGTH - strlen(G_param->input_dir) - 1);
			}
			break;
		case OUTPUT_DIR:
			value = strlen(optarg);
			if (value == 0) {
				printf("output_dir is empty\n");
				rval = -1;
				break;
			}
			if (value >= FILENAME_LENGTH) {
				printf("output_dir should be no more than %d characters\n", FILENAME_LENGTH);
				rval = -1;
				break;
			}
			snprintf(G_param->output_dir, FILENAME_LENGTH, "%s", optarg);
			if (optarg[value - 1] != '/') {
				strncat(G_param->output_dir, "/", FILENAME_LENGTH - strlen(G_param->output_dir) - 1);
			}
			break;
		case 'i':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_CHANNEL_NUM) {
				EA_LOG_ERROR("channel id[%d] should be [0~%d).\n", value, IAV_MAX_CHANNEL_NUM);
				rval = EA_FAIL;
				break;
			}
			G_param->channel_id = (uint8_t)value;
			EA_LOG_NOTICE("Input channel id = %d\n", G_param->channel_id);
			break;
		case 's':
			value = atoi(optarg);
			if (value > IAV_STREAM_MAX_NUM_ALL || value < 0) {
				EA_LOG_ERROR("stream_id[%d] should be [0~%d).\n", value, IAV_STREAM_MAX_NUM_ALL);
				rval = EA_FAIL;
				break;
			}
			G_param->stream_id = value;
			EA_LOG_NOTICE("Input stream_id = %c \n", G_param->stream_id);
			break;
		case 'D':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_PYRAMID_LAYERS) {
				EA_LOG_ERROR("Detection source pyramid layer index[%d] should be [0~%d).\n",
					value, IAV_MAX_PYRAMID_LAYERS);
				rval = -1;
				break;
			}
			G_param->detection_pyd_idx= (uint8_t)value;
			EA_LOG_NOTICE("Detection source pyramid layer index = %d.\n", G_param->detection_pyd_idx);
			break;
		case 'G':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_PYRAMID_LAYERS) {
				EA_LOG_ERROR("gesture source pyramid layer index[%d] should be [0~%d).\n",
					value, IAV_MAX_PYRAMID_LAYERS);
				rval = -1;
				break;
			}
			G_param->gesture_pyd_idx= (uint8_t)value;
			EA_LOG_NOTICE("gesture source pyramid layer index = %d.\n", G_param->gesture_pyd_idx);
			break;
		case HAND_DETECT_THRESHOLD:
			fvalue = atof(optarg);
			G_param->hand_detection_ctx_p->conf_threshold = fvalue;
			break;
		case HAND_DETECT_NMS_THRESHOLD:
			fvalue = atof(optarg);
			G_param->hand_detection_ctx_p->nms_threshold = fvalue;
			break;
		case 'g':
			fvalue = atof(optarg);
			G_param->gesture_class_ctx_p->score_threshold = fvalue;
			EA_LOG_NOTICE("gesture score_threshold is %f \n", G_param->gesture_class_ctx_p->score_threshold);
			break;
		case 'p':
			G_param->parser_max_det = !!atoi(optarg);
			EA_LOG_NOTICE("%s parser_max_detection result.\n", G_param->parser_max_det? "Enable": "Disable");
			break;
		case 'r':
			value = sscanf(optarg, "%f,%f,%f,%f",
				&G_param->expand_ratio.x_start, &G_param->expand_ratio.x_end,
				&G_param->expand_ratio.y_start, &G_param->expand_ratio.y_end);
			break;
		case 'm':
			G_param->draw_mode = atoi(optarg);
			if (G_param->draw_mode < DRAW_MODE_VOUT || G_param->draw_mode > DRAW_MODE_FILE) {
				EA_LOG_ERROR("Draw mode[%d] is error !\n", G_param->draw_mode);
			}
			EA_LOG_NOTICE("Draw mode is %d.\n", G_param->draw_mode);
			break;
		case 'd':
			value = atoi(optarg);
			if (value < EA_LOG_LEVEL_NONE || value > EA_LOG_LEVEL_VERBOSE) {
				EA_LOG_ERROR("The log level[%d] is error.\n", value);
				rval = EA_FAIL;
				break;
			}
			G_param->log_level = value;
			EA_LOG_NOTICE("The log level is %d.\n", G_param->log_level);
			break;
		case 'h':
			usage();
			rval = EA_FAIL;
			break;
		default:
			EA_LOG_ERROR("unknown option found: %c\n", ch);
			rval = EA_FAIL;
		}
	}

	return rval;
}

static int init_param(int argc, char **argv, global_param_t *G_param)
{
	int rval = 0;

	// set default params
	G_param->channel_id = 0;
	G_param->stream_id = 0;
	G_param->draw_mode = DRAW_MODE_STREAM;
	G_param->log_level = EA_LOG_LEVEL_NOTICE;
	G_param->detection_pyd_idx = DEFAULT_DETECTION_PYD_IDX;
	G_param->gesture_pyd_idx = DEFAULT_GESTURE_PYD_IDX;
	G_param->parser_max_det = 0; // Only parser the det results of the largest area if set it to 1
	G_param->expand_ratio.x_start = -0.2f;
	G_param->expand_ratio.x_end = 0.2f;
	G_param->expand_ratio.y_start = -0.3f;
	G_param->expand_ratio.y_end = 0.3f;

	G_param->hand_detection_ctx_p->use_multi_cls = 0;
	G_param->hand_detection_ctx_p->top_k = 200;
	G_param->hand_detection_ctx_p->conf_threshold = 0.6f;
	G_param->hand_detection_ctx_p->nms_threshold = 0.3f;
	G_param->hand_detection_ctx_p->log_level = EA_LOG_LEVEL_NOTICE;

	G_param->gesture_class_ctx_p->score_threshold = 0.7f;
	G_param->gesture_class_ctx_p->log_level = EA_LOG_LEVEL_NOTICE;


	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			rval = parse_param(argc, argv, G_param);
			if (rval < 0) {
				break;
			}
		}

		EA_LOG_SET_LOCAL(G_param->log_level);

		if (G_param->draw_mode != DRAW_MODE_VOUT && G_param->draw_mode != DRAW_MODE_STREAM) {
			if (strlen(G_param->input_dir) == 0 || strlen(G_param->output_dir) == 0) {
				EA_LOG_ERROR("input_dir/output_dir should not be empty in file mode !\n");
				rval = -1;
				break;
			}
		}

		EA_LOG_NOTICE("Live parameters:\n");
		EA_LOG_NOTICE("\tDraw_mode: %d (0=vout, 1=stream, 2=file)\n", G_param->draw_mode);
		if (G_param->draw_mode != DRAW_MODE_VOUT && G_param->draw_mode != DRAW_MODE_STREAM) {
			EA_LOG_NOTICE("\tinput_dir path: %s\n", G_param->input_dir);
			EA_LOG_NOTICE("\toutput_dir path: %s\n", G_param->output_dir);
		}
		EA_LOG_NOTICE("\tHand det pyramid idx: %d.\n", G_param->detection_pyd_idx);
		EA_LOG_NOTICE("\tGesture pyramid idx: %d.\n", G_param->gesture_pyd_idx);
		EA_LOG_NOTICE("\tchannel ID: %d\n", G_param->channel_id);
		EA_LOG_NOTICE("\tstream ID: %d\n", G_param->stream_id);
		EA_LOG_NOTICE("\t%s only parser the max result for gesture.\n", G_param->parser_max_det ? "Enable" : "Disable");
		EA_LOG_NOTICE("\tExpand ratio: x_start,x_end,y_start,y_end:(%f,%f,%f,%f).\n",
			G_param->expand_ratio.x_start, G_param->expand_ratio.x_end, G_param->expand_ratio.y_start, G_param->expand_ratio.y_end);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", G_param->log_level);
	} while (0);

	return rval;
}


static int init_hand_detection(global_param_t *G_param, hand_det_ctx_t *hand_det_ctx)
{
	int rval = EA_SUCCESS;

	do {
		hand_det_ctx->model_path = G_param->net_pair[0].net_name;

		hand_det_ctx->input_name = G_param->net_pair[0].in_port[0].name;
		hand_det_ctx->feature_map_32 = G_param->net_pair[0].out_port[0].name;
		hand_det_ctx->feature_map_16 = G_param->net_pair[0].out_port[1].name;
		hand_det_ctx->feature_map_8 = G_param->net_pair[0].out_port[2].name;
		hand_det_ctx->log_level = G_param->log_level;
		if (G_param->draw_mode == DRAW_MODE_FILE) {
			hand_det_ctx->file_mode = 1;
		}

		EA_LOG_NOTICE("\tFor hand_detection, model_path: %s\n", hand_det_ctx->model_path);
		EA_LOG_NOTICE("\tFor hand_detection, input_name: %s\n", hand_det_ctx->input_name);
		EA_LOG_NOTICE("\tFor hand_detection, feature_map_32: %s\n", hand_det_ctx->feature_map_32);
		EA_LOG_NOTICE("\tFor hand_detection, feature_map_16: %s\n", hand_det_ctx->feature_map_16);
		EA_LOG_NOTICE("\tFor hand_detection, feature_map_8: %s\n", hand_det_ctx->feature_map_8);
		EA_LOG_NOTICE("\tFor hand_detection, det_threshold: %f\n", hand_det_ctx->conf_threshold);
		EA_LOG_NOTICE("\tFor hand_detection, nms_threshold: %f\n", hand_det_ctx->nms_threshold);
		EA_LOG_NOTICE("\tFor hand_detection, top_k: %d\n", hand_det_ctx->top_k);
		EA_LOG_NOTICE("\tFor hand_detection, use_multi_cls: %d\n", hand_det_ctx->use_multi_cls);
		EA_LOG_NOTICE("\tFor hand_detection, file_mode: %d\n", hand_det_ctx->file_mode);
		EA_LOG_NOTICE("\tFor hand_detection, log_level: %d\n", hand_det_ctx->log_level);

		RVAL_OK(hand_det_init(hand_det_ctx));
	} while (0);

	return rval;
}

static void deinit_hand_detection(hand_det_ctx_t *hand_det_ctx)
{
	hand_det_deinit(hand_det_ctx);
}

int init_gesture_class(global_param_t *G_param, gesture_class_ctx_t *gesture_class_ctx)
{
	int rval = EA_SUCCESS;

	do {
		gesture_class_ctx->net_name = G_param->net_pair[1].net_name;
		gesture_class_ctx->input_tensor_name = G_param->net_pair[1].in_port[0].name;
		gesture_class_ctx->output_tensor_name = G_param->net_pair[1].out_port[0].name;
		gesture_class_ctx->score_threshold = G_param->gesture_class_ctx_p->score_threshold;
		gesture_class_ctx->log_level = G_param->log_level;
		if (G_param->draw_mode == DRAW_MODE_FILE) {
			gesture_class_ctx->file_mode = 1;
		}

		EA_LOG_NOTICE("\tFor gesture_class, model_path: %s\n", gesture_class_ctx->net_name);
		EA_LOG_NOTICE("\tFor gesture_class, input_name: %s\n", gesture_class_ctx->input_tensor_name);
		EA_LOG_NOTICE("\tFor gesture_class, output_name: %s\n", gesture_class_ctx->output_tensor_name);
		EA_LOG_NOTICE("\tFor gesture_class, score_threshold: %f\n", gesture_class_ctx->score_threshold);
		EA_LOG_NOTICE("\tFor gesture_class, file_mode: %d\n", gesture_class_ctx->file_mode);
		EA_LOG_NOTICE("\tFor gesture_class, log_level: %d\n", gesture_class_ctx->log_level);

		RVAL_OK(gesture_class_init(gesture_class_ctx));
	} while (0);

	return rval;
}

void deinit_gesture_class(gesture_class_ctx_t *gesture_class_ctx)
{
	gesture_class_deinit(gesture_class_ctx);
}

static int cv_env_init(global_param_t *G_param)
{
	int rval = 0;
	int ret = 0;
	int features = 0;

	do {
		features = EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;

		if (G_param->draw_mode == DRAW_MODE_VOUT || G_param->draw_mode == DRAW_MODE_STREAM) {
			features |= EA_ENV_ENABLE_IAV;
		}

		if (G_param->draw_mode == DRAW_MODE_VOUT) {
			features |= EA_ENV_ENABLE_OSD_VOUT;
		} else if (G_param->draw_mode == DRAW_MODE_STREAM) {
			features |= EA_ENV_ENABLE_OSD_STREAM;
		}

		ret = ea_env_open(features);
		RVAL_ASSERT(ret == EA_SUCCESS);

		if (G_param->draw_mode == DRAW_MODE_FILE) {
			ea_utils_env_callbacks_register();
		}

		if (G_param->draw_mode == DRAW_MODE_VOUT || G_param->draw_mode == DRAW_MODE_STREAM) {
			// from pyramid
			G_param->img_resource = ea_img_resource_new(EA_PYRAMID, (void *)(unsigned long)G_param->channel_id); // chan_id
		} else {
			G_param->img_resource = ea_img_resource_new(EA_JPEG_FOLDER, (void *)G_param->input_dir);
		}
		RVAL_ASSERT(G_param->img_resource != NULL);

		if (G_param->draw_mode == DRAW_MODE_VOUT) {
			G_param->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
		} else if (G_param->draw_mode == DRAW_MODE_STREAM) {
			G_param->display = ea_display_new(EA_DISPLAY_STREAM, G_param->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
		} else {
			G_param->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_BBOX_TEXTBOX, (void *)G_param->output_dir);
		}
		RVAL_ASSERT(G_param->display != NULL);
		G_param->display_w = ea_display_obj_params(G_param->display)->dis_win_w;
		G_param->display_h = ea_display_obj_params(G_param->display)->dis_win_h;
	} while(0);

	if (rval < 0) {
		if (G_param->display) {
			ea_display_free(G_param->display);
			G_param->display = NULL;
		}

		if (G_param->img_resource) {
			ea_img_resource_free(G_param->img_resource);
			G_param->img_resource = NULL;
		}

		if (ret == EA_SUCCESS) {
			ea_env_close();
		}
	}

	return rval;
}

static void cv_env_deinit(global_param_t *G_param)
{
	if (G_param->display) {
		ea_display_free(G_param->display);
		G_param->display = NULL;
	}

	if (G_param->img_resource) {
		ea_img_resource_free(G_param->img_resource);
		G_param->img_resource = NULL;
	}

	ea_env_close();
}

static int env_init(global_param_t *G_param)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_OK(cv_env_init(G_param));

		RVAL_OK(init_hand_detection(G_param, G_param->hand_detection_ctx_p));

		RVAL_OK(init_gesture_class(G_param, G_param->gesture_class_ctx_p));
	} while(0);

	return rval;
}

static void env_deinit(global_param_t *G_param)
{
	deinit_gesture_class(G_param->gesture_class_ctx_p);

	deinit_hand_detection(G_param->hand_detection_ctx_p);

	cv_env_deinit(G_param);
}

static int get_max_det_result_idx(hand_det_result_t *result, int *max_idx)
{
	int rval = 0;
	int i = 0;
	int det_num = 0;
	float area = 0.0f;
	int index = 0;
	bbox_result_t *bbox_result = result->detections;

	do {
		det_num = result->valid_det_count;
		RVAL_ASSERT(det_num > 0);

		area = (bbox_result[0].x_end - bbox_result[0].x_start) * (bbox_result[0].y_end - bbox_result[0].y_start);
		for (i = 0; i < det_num; i++) {
			if ((bbox_result[i].x_end - bbox_result[i].x_start) * (bbox_result[i].y_end - bbox_result[i].y_start) > area) {
				area = (bbox_result[i].x_end - bbox_result[i].x_start) * (bbox_result[i].y_end - bbox_result[i].y_start);
				index = i;
			}
		}
		*max_idx = index;
	} while (0);

	return rval;
}

static int expand_det_result_bbox(hand_det_result_t *result, global_param_t *G_param)
{
	int rval = 0;
	int i = 0;
	int det_num = 0;
	float w = 0.0f;
	float h = 0.0f;
	bbox_result_t *bbox_result = result->detections;

	do {
		det_num = result->valid_det_count;
		RVAL_ASSERT(det_num > 0);

		for (i = 0; i < det_num; i++) {
			w = bbox_result[i].x_end - bbox_result[i].x_start;
			h = bbox_result[i].y_end - bbox_result[i].y_start;
			bbox_result[i].x_start = bbox_result[i].x_start + w * G_param->expand_ratio.x_start;
			bbox_result[i].x_end = bbox_result[i].x_end + w * G_param->expand_ratio.x_end;
			bbox_result[i].y_start = bbox_result[i].y_start + h * G_param->expand_ratio.y_start;
			bbox_result[i].y_end = bbox_result[i].y_end + h * G_param->expand_ratio.y_end;

			CHECK_BBOX_VALUE(bbox_result[i].x_start);
			CHECK_BBOX_VALUE(bbox_result[i].x_end);
			CHECK_BBOX_VALUE(bbox_result[i].y_start);
			CHECK_BBOX_VALUE(bbox_result[i].y_end);
		}

	} while (0);

	return rval;
}

static int draw_result(global_param_t *G_param, hand_det_result_t *det_result,
	gesture_class_result_t *gesture_class_result)
{
	int rval = 0;
	int text_len = HAND_DET_MAX_STR_LEN + MAX_GESTURE_CLASS_STR_LEN + 32;  // hand: score, gesture: score
	char text[text_len];
	int i = 0;
	int draw_num = 0;
	unsigned long start_time = ea_gettime_us();

	do {
		RVAL_ASSERT(det_result->valid_det_count == gesture_class_result->num);
		RVAL_ASSERT(gesture_class_result->num <= GESTURE_CLASS_MAX_INPUT_NUM);
		draw_num = gesture_class_result->num ;

		memset(text, 0, text_len);
		ea_display_obj_params(G_param->display)->obj_win_w = 1.0f;
		ea_display_obj_params(G_param->display)->obj_win_h = 1.0f;
		ea_display_obj_params(G_param->display)->border_thickness = 5;
		ea_display_obj_params(G_param->display)->font_size = 30;
		ea_display_obj_params(G_param->display)->text_color = EA_16_COLORS_WHITE;

		for (i = 0; i < draw_num; i++) {
			snprintf(text, text_len, "%s: %.2f, %s: %.2f",
				det_result->detections[i].label, det_result->detections[i].score,
				gesture_class_result->gesture[i].name, gesture_class_result->gesture[i].score);

			ea_display_obj_params(G_param->display)->box_color = \
				(ea_16_colors_t)(gesture_class_result->gesture[i].index % EA_16_COLORS_MAX_NUM);

			ea_display_set_textbox(G_param->display, text,
				det_result->detections[i].x_start, det_result->detections[i].y_start,
				det_result->detections[i].x_end - det_result->detections[i].x_start,
				det_result->detections[i].y_end - det_result->detections[i].y_start);
		}
	} while (0);

	EA_LOG_DEBUG("Gesture draw_result time: %ld us\n", ea_gettime_us() - start_time);

	return rval;
}

static int start_run(global_param_t *G_param)
{
	int rval = EA_SUCCESS;
	int det_num = 0;
	hand_det_ctx_t *hand_detection_ctx = G_param->hand_detection_ctx_p;
	gesture_class_ctx_t *gesture_class_ctx = G_param->gesture_class_ctx_p;

	ea_tensor_t *img_tensor = NULL;
	ea_img_resource_data_t data;
	hand_det_result_t detection_results;
	hand_det_result_t max_detection_results;
	hand_det_result_t *det_results_p = NULL;
	gesture_class_result_t gesture_class_result;
	uint32_t dsp_pts = 0;

	// Time measurement
	unsigned long start_time = 0;
	double sum_time = 0.0f;
	uint32_t loop_count = 0;

	while (run_flag) {
		memset(&data, 0, sizeof(data));
		RVAL_OK(ea_img_resource_hold_data(G_param->img_resource, &data));
		dsp_pts = data.dsp_pts;

		start_time = ea_gettime_us();

		if (G_param->draw_mode == DRAW_MODE_VOUT || G_param->draw_mode == DRAW_MODE_STREAM) {
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			img_tensor = data.tensor_group[G_param->detection_pyd_idx];
		} else {
			if (data.tensor_group == NULL) {
				EA_LOG_NOTICE("All files are handled\n");
				break;
			}

			img_tensor = data.tensor_group[0];
		}
		EA_LOG_DEBUG("For hand_det input img: %ldx%ld\n",
			ea_tensor_shape(img_tensor)[EA_W], ea_tensor_shape(img_tensor)[EA_H]);

		// detect plam
		memset(&detection_results, 0, sizeof(hand_det_result_t));
		hand_det_run(hand_detection_ctx, img_tensor, &detection_results);

		// gesture
		det_num = detection_results.valid_det_count;
		if (det_num > 0) {
			if (G_param->draw_mode == DRAW_MODE_VOUT || G_param->draw_mode == DRAW_MODE_STREAM) {
				img_tensor = data.tensor_group[G_param->gesture_pyd_idx];
			} else {
				img_tensor = data.tensor_group[0];
			}
			EA_LOG_DEBUG("For gesture_class input img: %ldx%ld\n",
				ea_tensor_shape(img_tensor)[EA_W], ea_tensor_shape(img_tensor)[EA_H]);

			if (G_param->parser_max_det) {
				RVAL_OK(get_max_det_result_idx(&detection_results, &G_param->max_det_idx));

				memset(&max_detection_results, 0, sizeof(hand_det_result_t));
				max_detection_results.valid_det_count = 1;
				memcpy(&max_detection_results.detections[0], &detection_results.detections[G_param->max_det_idx],
						sizeof(bbox_result_t));
				expand_det_result_bbox(&max_detection_results, G_param);

				det_results_p = &max_detection_results;
			} else {
				expand_det_result_bbox(&detection_results, G_param);
				det_results_p = &detection_results;
			}

			memset(&gesture_class_result, 0, sizeof(gesture_class_result_t));
			RVAL_OK(gesture_class_run(gesture_class_ctx, img_tensor, det_results_p, &gesture_class_result));
			RVAL_OK(draw_result(G_param, det_results_p, &gesture_class_result));
		}

		if (G_param->draw_mode == DRAW_MODE_VOUT || G_param->draw_mode == DRAW_MODE_STREAM) {
			ea_display_refresh(G_param->display, (void *)(unsigned long)dsp_pts);
		} else {
			ea_display_refresh(G_param->display, (void *)data.tensor_group[0]/*tensor*/);
		}

		RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, &data));

		EA_LOG_DEBUG("### Detect Network total time: %f ms\n", (ea_gettime_us() - start_time) / 1000.0f);
		sum_time += (ea_gettime_us() - start_time);
		++loop_count;
		if (loop_count == TIME_MEASURE_LOOPS) {
			EA_LOG_NOTICE("### Network average time [per %d loops]: %f ms\n",
				TIME_MEASURE_LOOPS, sum_time / (1000 * TIME_MEASURE_LOOPS));
			sum_time = 0.0f;
			loop_count = 0;
		}
	};

	return rval;
}

static void sigstop(int signal_number)
{
	run_flag = 0;
	(void)signal_number;
	printf("sigstop msg, exit gesture live mode\n");

	return;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;
	global_param_t G_param;
	hand_det_ctx_t hand_detection_ctx;
	gesture_class_ctx_t gesture_class_ctx;

	signal(SIGINT, sigstop);
	signal(SIGQUIT, sigstop);
	signal(SIGTERM, sigstop);

	do {
		memset(&G_param, 0, sizeof(global_param_t));
		memset(&hand_detection_ctx, 0, sizeof(hand_det_ctx_t));
		memset(&gesture_class_ctx, 0, sizeof(gesture_class_ctx_t));
		G_param.hand_detection_ctx_p = &hand_detection_ctx;
		G_param.gesture_class_ctx_p = &gesture_class_ctx;

		rval = init_param(argc, argv, &G_param);
		if (rval < 0) {
			break;
		}

		RVAL_OK(env_init(&G_param));
		RVAL_OK(start_run(&G_param));
	} while (0);

	env_deinit(&G_param);
	printf("All Quit.\n");

	return 0;
}


