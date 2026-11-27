/*******************************************************************************
 * test_hand_landmark.cpp
 *
 * History:
 *    2021/02/19  - [Junshuai ZHU] created
 *
 * Copyright (c) 2021 Ambarella International LP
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
#include <sys/time.h>
#include <sys/syscall.h>
#include <time.h>
#include <signal.h>
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
#include <iav_ioctl.h>
#include <eazyai.h>
#include <math.h>
#include <opencv2/opencv.hpp>
#include "vproc.h"
#include "utils.hpp"
#include "hand_landmark_common.h"
#include "state_buffer.h"
#include "palm_detection.hpp"
#include "hand_landmark.hpp"
#include "overlay_tool.hpp"

#define FILENAME_LENGTH				(256)
#define HAND_LANDMARK_NET_NUM		(2)
#define DEFAULT_STATE_BUF_NUM		(3)
#define DEFAULT_STREAM_ID			(0)
#define DEFAULT_CHANNEL_ID			(0)
#define TIME_MEASURE_LOOPS			(100)
#define IO_NAME_MAX_LEN				(512)
#define DEFAULT_DETECTION_PYD_IDX	(2)
#define DEFAULT_LANDMARK_PYD_IDX	(0)
#define DEFAULT_PALM_DETECTION_NUM	(2)

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
};

#define DEFAULT_DRAW_MODE		(DRAW_MODE_STREAM)
#ifndef MAX_IO_NUM
#define MAX_IO_NUM				(128)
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
	uint32_t channel_id;
	uint32_t stream_id;
	uint32_t draw_mode; /* 0: Stream; 1: VOUT */
	uint32_t debug_en; /* 0: disable; 1: time measure,2: log; 3: run once & save picture */
	uint32_t is_inited;
	uint32_t state_buf_num;
	uint32_t max_num_detections;
	uint32_t detection_pyd_idx;
	uint32_t landmark_pyd_idx;
	float pose_score_threshold;
	float seg_score_threshold;
	float nms_radius;
	uint8_t detection_priority;
	uint8_t landmark_priority;

	net_match_t net_pair[HAND_LANDMARK_NET_NUM];
	ea_img_resource_t *img_resource;
	draw_landmark_param_t *draw_param;

	// run time control
	palm_detection_ctx_t *palm_detection_ctx_p;
	hand_landmark_ctx_t *hand_landmark_ctx_p;
	state_buffer_param_t ssd_result_buf;
	pthread_mutex_t access_buffer_mutex;
	sem_t sem_readable_buf;
} global_control_param_t;

cv::Mat draw_mat;
volatile int run_flag = 1;

#define NO_ARG 0
#define HAS_ARG 1
enum numeric_short_options {
	INPUT,
	OUTPUT,
	HAND_LANDMARK_THRESHOLD,
	PALM_DETECT_THRESHOLD,
	PALM_DETECT_MIN_SUPPRESSION_THRESHOLD,
	STATE_BUFFER_NUM,
	DETECTION_PRIORITY,
	LANDMARK_PRIORITY
};

static struct option long_options[] = {
	{"cavalry_bin", HAS_ARG, 0, 'b'},
	{"in", HAS_ARG, 0, INPUT},
	{"out", HAS_ARG, 0, OUTPUT},

	{"channel_id", HAS_ARG, 0, 'i'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"detect_id", HAS_ARG, 0, 'D'},
	{"landmark_id", HAS_ARG, 0, 'L'},
	{"det_thres", HAS_ARG, 0, PALM_DETECT_THRESHOLD},
	{"max_num_detections", HAS_ARG, 0, 'n'},
	{"pose_thres", HAS_ARG, 0, HAND_LANDMARK_THRESHOLD},
	{"nms_thres", HAS_ARG, 0, PALM_DETECT_MIN_SUPPRESSION_THRESHOLD},
	{"state_buf_num", HAS_ARG, 0, STATE_BUFFER_NUM},
	{"draw_mode", HAS_ARG, 0, 'm'},
	{"mask_trans", HAS_ARG, 0, 'T'},
	{"text_ratio", HAS_ARG, 0, 't'},
	{"kp_ratio", HAS_ARG, 0, 'k'},
	{"x_offset", HAS_ARG, 0, 'x'},
	{"y_offset", HAS_ARG, 0, 'y'},
	{"detection_priority", HAS_ARG, 0, DETECTION_PRIORITY},
	{"landmark_priority", HAS_ARG, 0, LANDMARK_PRIORITY},
	{"debug_info", HAS_ARG, 0, 'd'},

	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0},
};

static const char *short_options = "b:i:s:m:x:y:n:T:t:k:d:D:L:h";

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

	// Data source, destination
	{"", "\tSet live input channel id, [0~4]"},
	{"", "\tSet live overlay display stream id, [0~8]"},
	{"", "\tSet detection network source pyramid buffer layer id, [0~5]. Default 2."},
	{"", "\tSet landmark network source pyramid buffer layer id, [0~5]. Default 0."},

	// Post-proc param
	{"", "\tDetection score threshold setting, default is 0.6"},
	{"", "Detect maximum num of pose, default is 5"},
	{"", "\tPose score threshold, default is 0.9"},
	{"", "\tNMS IOU filtering thresh, default is 0.2"},
	{"", "The number of state buffer, the default number is 3."
		" When number is 1, it means serial processing."},

	// Draw OSD params
	{"", "\tSet result showing method, 0: VOUT, 1: Stream, default is 1"},
	{"", "\tOSD tranparency, default is 210"},
	{"", "\tSet the text scale ratio, default is 2.0"},
	{"", "\tSet the keypoint scale ratio, default is 1.0"},
	{"", "\tSet the text x offset, default is 200"},
	{"", "\tSet the text y offset, default is 100"},

	{"", "\tThe priority for palm detection thread. Default 0. The larger the number the higher the priority."},
	{"", "\tThe priority for hand landmark thread. Default 1. The larger the number the higher the priority."},

	{"", "\tDebug info configuration and result."
		" 0: disable; 1: print time, 2: log; 3: run once & save picture"},
	{"", "\tPrint help info"},
};

static void usage(void)
{
	int i = 0;

	printf("test_hand_landmark usage:\n");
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
		"test_hand_landmark  -b tf_palm_detection_cavalry.bin "
		" --in input --out regressors --out classificators "
		" -b tf_hand_landmark_cavalry.bin  --in input_1 "
		" --out Identity --out Identity_1 --out Identity_2\n"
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

static int init_param(global_control_param_t *G_param, int argc, char **argv)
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

	G_param->channel_id = DEFAULT_CHANNEL_ID;
	G_param->stream_id = DEFAULT_STREAM_ID;
	G_param->draw_mode = DEFAULT_DRAW_MODE;
	G_param->state_buf_num = DEFAULT_STATE_BUF_NUM;
	G_param->debug_en = NONE_LEVEL;
	G_param->max_num_detections = DEFAULT_PALM_DETECTION_NUM;
	G_param->palm_detection_ctx_p->min_score_thresh = PALM_DETECTION_MIN_SCORE_THRES;
	G_param->palm_detection_ctx_p->min_suppression_threshold = PALM_DETECTION_MIN_SUPPRESSION_THRES;
	G_param->hand_landmark_ctx_p->score_threshold = HAND_LANDMARK_DEFAULT_SCORE_THRES;
	G_param->draw_param->overlay_x_offset = DEFAULT_OVERLAY_X_OFFSET;
	G_param->draw_param->overlay_y_offset = DEFAULT_OVERLAY_Y_OFFSET;
	G_param->draw_param->overlay_text_scale_ratio = DEFAULT_OVERLAY_TEXT_SCALE;
	G_param->draw_param->overlay_kp_scale = DEFAULT_KEYPOINT_SCALE_RATIO;
	G_param->draw_param->overlay_transparency = DEFAULT_OVERLAY_TRANSPARENCY;
	G_param->detection_pyd_idx = DEFAULT_DETECTION_PYD_IDX;
	G_param->landmark_pyd_idx = DEFAULT_LANDMARK_PYD_IDX;
	G_param->detection_priority = 0;
	G_param->landmark_priority = 1;

	opterr = 0;
	while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
		case 'b':
			value = strlen(optarg);
			if (value >= FILENAME_LENGTH) {
				printf("Filename [%s] is too long [%u] (>%u).\n",
					optarg, value, FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			net_idx = net_idx_save;
			if (net_idx >= HAND_LANDMARK_NET_NUM) {
				printf("Too many cavalry bins, should only take [%d].\n", HAND_LANDMARK_NET_NUM);
				rval = EA_FAIL;
				break;
			}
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
				rval = EA_FAIL;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			printf("INPUT: [%s]\n", opt_buf);
			in_idx = G_param->net_pair[net_idx].in_num;
			if (set_io_pair(opt_buf, in_idx,
				(port_name_t *)&G_param->net_pair[net_idx].in_port) < 0) {
				printf("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = EA_FAIL;
				break;
			}
			G_param->net_pair[net_idx].in_num++;
			if (G_param->net_pair[net_idx].in_num > 1) {
				printf("Only support 1 image input, current input = %d \n",
					G_param->net_pair[net_idx].in_num);
				rval = EA_FAIL;
				break;
			}
			break;
		case OUTPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				printf("io pair [%s] is too long [%u] (>%u).\n",
					optarg,	value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			printf("OUTPUT: [%s]\n", opt_buf);
			out_idx = G_param->net_pair[net_idx].out_num;
			if (set_io_pair(opt_buf, out_idx,
				(port_name_t *)&G_param->net_pair[net_idx].out_port) < 0) {
				printf("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = EA_FAIL;
				break;
			}
			G_param->net_pair[net_idx].out_num++;
			break;
		case 'i':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_CHANNEL_NUM) {
				printf("channel id[%d] should be [0~%d).\n", value, IAV_MAX_CHANNEL_NUM);
				rval = EA_FAIL;
				break;
			}
			G_param->channel_id = (uint8_t)value;
			printf("Input channel id = %d\n", G_param->channel_id);
			break;
		case 's':
			value = atoi(optarg);
			if (value > IAV_STREAM_MAX_NUM_ALL || value < 0) {
				printf("stream_id[%d] should be [0~%d).\n", value, IAV_STREAM_MAX_NUM_ALL);
				rval = EA_FAIL;
				break;
			}
			G_param->stream_id = value;
			printf("Input stream_id = %c \n", G_param->stream_id);
			break;
		case 'm':
			G_param->draw_mode = !!atoi(optarg);
			printf("Draw mode is %d.\n", G_param->draw_mode);
			break;
		case STATE_BUFFER_NUM:
			value = atoi(optarg);
			if (value < 1) {
				printf("the state_buf_num should not be smaller than 1\n");
				rval = EA_FAIL;
				break;
			}
			G_param->state_buf_num = value;
			break;
		case HAND_LANDMARK_THRESHOLD:
			fvalue = atof(optarg);
			G_param->hand_landmark_ctx_p->score_threshold = fvalue;
			break;
		case PALM_DETECT_THRESHOLD:
			fvalue = atof(optarg);
			G_param->palm_detection_ctx_p->min_score_thresh = fvalue;
			break;
		case PALM_DETECT_MIN_SUPPRESSION_THRESHOLD:
			fvalue = atof(optarg);
			G_param->palm_detection_ctx_p->min_suppression_threshold = fvalue;
			break;
		case 'x':
			value = atoi(optarg);
			if (value < 0) {
				printf("invalid y offset [%d], should be positive\n", value);
				rval = EA_FAIL;
				break;
			}
			G_param->draw_param->overlay_x_offset = value;
			printf("The overlay_x_offset is %u\n", G_param->draw_param->overlay_x_offset);
			break;
		case 'y':
			value = atoi(optarg);
			if (value < 0) {
				printf("invalid y offset [%d], should be positive\n", value);
				rval = EA_FAIL;
				break;
			}
			G_param->draw_param->overlay_y_offset = value;
			printf("The overlay_y_offset is %u\n", G_param->draw_param->overlay_y_offset);
			break;
		case 'n':
			value = atoi(optarg);
			if (value < 0) {
				printf("max_num_detections [%d], should not be negative\n", value);
				rval = EA_FAIL;
				break;
			}
			if ((unsigned long)value > HAND_LANDMARK_MAX_NUM) {
				printf("max_num_detections [%d], should be [0 ~%ld]\n", value, HAND_LANDMARK_MAX_NUM);
				rval = EA_FAIL;
				break;
			}
			if ((unsigned long)value > MAX_DRAW_HAND_DETECTION_NUM) {
				printf("max_num_detections [%d], should [0 ~%ld]\n", value, MAX_DRAW_HAND_DETECTION_NUM);
				rval = EA_FAIL;
				break;
			}
			G_param->max_num_detections= value;
			printf("Detect max_num_detections is %u\n", G_param->max_num_detections);
			break;
		case 'T':
			value = atoi(optarg);
			if (value < 0 || value > MAX_OVERLAY_TRANS) {
				printf("invalid mask transparency [%d], should be [0 ~ %d]\n",
					value, MAX_OVERLAY_TRANS);
				rval = EA_FAIL;
				break;
			}
			G_param->draw_param->overlay_transparency = value;
			printf("The osd_transparency is %d\n", G_param->draw_param->overlay_transparency);
			break;
		case 'D':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_PYRAMID_LAYERS) {
				printf("Detection source pyramid layer index[%d] should be [0~%d).\n",
					value, IAV_MAX_PYRAMID_LAYERS);
				rval = -1;
				break;
			}
			G_param->detection_pyd_idx= (uint8_t)value;
			printf("Detection source pyramid layer index = %d.\n", G_param->detection_pyd_idx);
			break;
		case 'L':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_PYRAMID_LAYERS) {
				printf("Landmark source pyramid layer index[%d] should be [0~%d).\n",
					value, IAV_MAX_PYRAMID_LAYERS);
				rval = -1;
				break;
			}
			G_param->landmark_pyd_idx= (uint8_t)value;
			printf("Landmark source pyramid layer index = %d.\n", G_param->landmark_pyd_idx);
			break;
		case 't':
			fvalue = atof(optarg);
			if (fvalue < 0) {
				printf("invalid text scale ratio [%f], should be positive\n", fvalue);
				rval = EA_FAIL;
				break;
			}
			G_param->draw_param->overlay_text_scale_ratio = fvalue;
			printf("The overlay_text_scale_ratio is %f\n", G_param->draw_param->overlay_text_scale_ratio);
			break;
		case 'k':
			fvalue = atof(optarg);
			if (fvalue < 0) {
				printf("invalid keypoint scale ratio [%f], should be positive\n", fvalue);
				rval = EA_FAIL;
				break;
			}
			G_param->draw_param->overlay_kp_scale = fvalue;
			printf("The overlay_kp_scale is %f\n", G_param->draw_param->overlay_kp_scale);
			break;
		case 'd':
			value = atoi(optarg);
			if (value < 0 || value > DEBUG_LEVEL) {
				printf("Debug level(%d) should in range [0~%d].\n", value, DEBUG_LEVEL);
				rval = EA_FAIL;
				break;
			}
			G_param->debug_en = value;
			if (G_param->debug_en >= TIME_LEVEL) {
				printf("[WARNING] In time measure debug mode." \
					"User should observe these time log flood in telnet terminal only!\n");
			}
			break;
		case DETECTION_PRIORITY:
			value = atoi(optarg);
			if (value < 0) {
				printf("Detection priority [%d] should be positive.\n", value);
				rval = -1;
				break;
			}
			G_param->detection_priority = (uint8_t)value;
			printf("Palm detection priority = %u.\n", G_param->detection_priority);
			break;
		case LANDMARK_PRIORITY:
			value = atoi(optarg);
			if (value < 0) {
				printf("Landmark priority [%d] should be positive.\n", value);
				rval = -1;
				break;
			}
			G_param->landmark_priority = (uint8_t)value;
			printf("Hand landmark priority = %u.\n", G_param->landmark_priority);
			break;
		case 'h':
			usage();
			rval = EA_FAIL;
			break;
		default:
			printf("unknown option found: %c\n", ch);
			rval = EA_FAIL;
		}
		if (rval < 0) {
			printf("init_param error.");
			break;
		}
	}

	return rval;
}

static void add_detection_to_display(std::vector<palm_detection_t> &detections,
	draw_landmark_param_t *draw_param, uint32_t dsp_pts)
{
	unsigned long i = 0;
	pthread_mutex_lock(&draw_param->draw_mutex);
	draw_param->palm_num = std::min(MAX_DRAW_HAND_DETECTION_NUM, detections.size());
	draw_param->dsp_pts = dsp_pts;
	for (i = 0; i < draw_param->palm_num; ++i) {
		draw_param->palm_detection_result[i].xmin = detections[i].xmin;
		draw_param->palm_detection_result[i].ymin = detections[i].ymin;
		draw_param->palm_detection_result[i].h = detections[i].h;
		draw_param->palm_detection_result[i].w = detections[i].w;
	}
	pthread_mutex_unlock(&draw_param->draw_mutex);

	return;
}

static void add_landmarks_to_display(std::vector<hand_landmark_result_t> &landmarks,
	draw_landmark_param_t *draw_param)
{
	unsigned long i = 0;
	int j = 0;
	hand_landmark_result_t *draw_landmark = draw_param->hand_landmark_result;

	pthread_mutex_lock(&draw_param->draw_mutex);
	for (i = 0; i < draw_param->landmark_num; ++i) {
		draw_landmark[i].label = landmarks[i].label;
		draw_landmark[i].score = landmarks[i].score;
		for (j = 0; j < HAND_LANDMARK_KEYPOINT_NUM; ++j) {
			draw_landmark[i].keypoints[j].x = landmarks[i].keypoints[j].x * draw_param->display_w;
			draw_landmark[i].keypoints[j].y = landmarks[i].keypoints[j].y * draw_param->display_h;
			draw_landmark[i].keypoints[j].z = landmarks[i].keypoints[j].z;
		}
	}
	pthread_mutex_unlock(&draw_param->draw_mutex);

	return;
}

static int landmark_critical_resource(std::vector<palm_position_info_t> &detection_results,
	state_buffer_t *mid_buf, global_control_param_t *G_param)
{
	int rval = 0;
	uint32_t i = 0, detection_num = 0;
	palm_position_info_t detection_result;

	do {
		detection_results.clear();
		RVAL_OK(read_state_buffer(mid_buf, &G_param->ssd_result_buf,
			&G_param->access_buffer_mutex, &G_param->sem_readable_buf));
		detection_num = mid_buf->object_num;
		RVAL_ASSERT(detection_num <= G_param->max_num_detections);
		for (i = 0; i < detection_num; ++i) {
			detection_result.xmin = mid_buf->bbox_param[i].norm_min_x;
			detection_result.ymin = mid_buf->bbox_param[i].norm_min_y;
			detection_result.w = mid_buf->bbox_param[i].norm_max_x -
				mid_buf->bbox_param[i].norm_min_x;
			detection_result.h = mid_buf->bbox_param[i].norm_max_y -
				mid_buf->bbox_param[i].norm_min_y;
			detection_result.rotation = mid_buf->bbox_param[i].rotation;
			detection_results.push_back(detection_result);
		}
		if (G_param->debug_en >= INFO_LEVEL) {
			printf("\n--------------------------------------------------\n");
			printf("Landmark got bboxes:\n");
			for (i = 0; i < detection_num; ++i) {
				printf("%d\t(%4f, %4f)\t\t(w %4f, h %4f)\n", i,
					detection_results[i].xmin, detection_results[i].ymin,
					detection_results[i].w, detection_results[i].h);
			}
			printf("----------------------------------------------------\n\n");
		}
	} while (0);

	return rval;
}

static void *start_hand_landmark(void* thread_param)
{
	global_control_param_t *G_param = (global_control_param_t*)thread_param;
	hand_landmark_ctx_t *hand_landmark_ctx = G_param->hand_landmark_ctx_p;
	cv::Mat draw_mat = *(G_param->draw_param->draw_mat_p);

	int rval = EA_SUCCESS;
	ea_img_resource_data_t *data = NULL;
	ea_tensor_t *img_tensor = NULL;

	// Landmark calculation
	state_buffer_t *mid_buf;
	std::vector<hand_landmark_result_t> landmarks;
	std::vector<palm_position_info_t> detection_results;

	// Time measurement
	unsigned long start_time = 0;
	double sum_time = 0.0f;
	uint32_t loop_count = 1;
	ea_env_vproc_tid_attr_t attr;
	int tid = syscall(SYS_gettid);

	do {
		memset(&attr, 0, sizeof(attr));
		attr.priority = G_param->landmark_priority;
		RVAL_OK(ea_env_set_vproc_tid_attr(tid, &attr));

		RVAL_OK(alloc_single_state_buffer(&G_param->ssd_result_buf, &mid_buf));
		do {
			RVAL_OK(landmark_critical_resource(detection_results, mid_buf, G_param));
			start_time = ea_gettime_us();
			data = (ea_img_resource_data_t *)mid_buf->img_resource_addr;
			RVAL_ASSERT(data->tensor_group != NULL);
			RVAL_ASSERT(data->tensor_num >= 1);
			if (detection_results.size() == 0) {
				RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, data));
				G_param->draw_param->landmark_num = 0;
				display_refresh(G_param->draw_param);
				continue;
			}
			img_tensor = data->tensor_group[G_param->landmark_pyd_idx];
			RVAL_OK(ea_cvt_color_resize(img_tensor, hand_landmark_ctx->rgb_img,
				EA_COLOR_YUV2RGB_NV12, EA_VP));
			RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, data));
			RVAL_OK(hand_landmark_run(hand_landmark_ctx, detection_results, landmarks));
			G_param->draw_param->landmark_num = std::min(HAND_LANDMARK_MAX_NUM, landmarks.size());
			add_landmarks_to_display(landmarks, G_param->draw_param);
			display_refresh(G_param->draw_param);

			if (G_param->debug_en >= TIME_LEVEL) {
				printf("Landmark Network total time %f ms\n", (ea_gettime_us() - start_time) / 1000.0f);
			}
			sum_time += (ea_gettime_us() - start_time);
			++loop_count;
			if (loop_count == TIME_MEASURE_LOOPS) {
				printf("Landmark Network average time [per %d loops]: %f ms\n",
					TIME_MEASURE_LOOPS, sum_time / (1000 * TIME_MEASURE_LOOPS));
				sum_time = 0.0f;
				loop_count = 1;
			}
			if (G_param->debug_en == DEBUG_LEVEL) {
				run_flag = 0;
			}
		} while (run_flag);
		if (rval < 0) {
			break;
		}
	} while (0);
	do {
		run_flag = 0;
		free_single_state_buffer(mid_buf);
		printf("Landmark thread quit.\n");
	} while (0);

	return NULL;
}

static int detection_critical_resource(
	std::vector<palm_detection_t> &detection_results,
	ea_img_resource_data_t* imgs_data_addr,
	state_buffer_t *mid_buf, global_control_param_t *G_param)
{
	unsigned long i = 0;
	int rval = 0;
	ea_img_resource_data_t covered_imgs_addr;
	uint8_t buffer_covered = 0;

	do {
		for (i = 0; i < detection_results.size(); ++i) {
			mid_buf->bbox_param[i].norm_max_x =
				detection_results[i].xmin + detection_results[i].w;
			mid_buf->bbox_param[i].norm_max_y =
				detection_results[i].ymin + detection_results[i].h;
			mid_buf->bbox_param[i].norm_min_x =
				detection_results[i].xmin;
			mid_buf->bbox_param[i].norm_min_y =
				detection_results[i].ymin;
			mid_buf->bbox_param[i].rotation =
				detection_results[i].rotation;
		}
		RVAL_ASSERT(detection_results.size() < std::numeric_limits<uint32_t>::max());
		mid_buf->object_num = (uint32_t)detection_results.size();
		memcpy(mid_buf->img_resource_addr, imgs_data_addr,
			G_param->ssd_result_buf.img_resource_len);
		RVAL_OK(write_state_buffer(&G_param->ssd_result_buf, mid_buf,
			&G_param->access_buffer_mutex, &G_param->sem_readable_buf,
			(void*)&covered_imgs_addr, &buffer_covered));
		if (buffer_covered) {
			RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, &covered_imgs_addr));
		}
		if (G_param->debug_en >= INFO_LEVEL) {
			printf("\n--------------------------------------------------\n");
			printf("Detection sent bboxes:\n");
			for (i = 0; i < detection_results.size(); ++i) {
				printf("%ld\t(%4f, %4f)\t\t(w %4f, h %4f)\n", i,
					detection_results[i].xmin, detection_results[i].ymin,
					detection_results[i].w, detection_results[i].h);
			}
			printf("----------------------------------------------------\n\n");
		}

	} while (0);

	return rval;
}

static void get_scaled_bbox_param(global_control_param_t *G_param,
	std::vector<palm_detection_t> &detection_results)
{
	unsigned long i = 0;
	float x_center = 0.0f, y_center = 0.0f;
	int long_edge = 0.0f;
	palm_detection_ctx_t *palm_detection_ctx = G_param->palm_detection_ctx_p;
	float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
	float target_h = G_param->draw_param->display_h;
	float target_w = G_param->draw_param->display_w;

	if (palm_detection_ctx->square_long) {
		for (i = 0; i < detection_results.size(); ++i) {
			x_center = detection_results[i].xmin + detection_results[i].w / 2;
			y_center = detection_results[i].ymin + detection_results[i].h / 2;
			long_edge = (int)std::max(detection_results[i].w * target_w,
				detection_results[i].h * target_h);
			detection_results[i].w = (float)long_edge / (float)target_w;
			detection_results[i].h = (float)long_edge / (float)target_h;
			detection_results[i].xmin = x_center - detection_results[i].w / 2;
			detection_results[i].ymin = y_center - detection_results[i].h / 2;
			clip_float_bbox(&detection_results[i].xmin, &detection_results[i].ymin,
			&detection_results[i].h, &detection_results[i].w);
			x0 = detection_results[i].keypoints[palm_detection_ctx->start_idx].x * target_w;
			y0 = detection_results[i].keypoints[palm_detection_ctx->start_idx].y * target_h;
			x1 = detection_results[i].keypoints[palm_detection_ctx->end_idx].x * target_w;
			y1 = detection_results[i].keypoints[palm_detection_ctx->end_idx].y * target_h;
			detection_results[i].rotation = NormalizeRadians(
				palm_detection_ctx->target_degree / 180.0f * PI - std::atan2(-(y1 - y0), x1 - x0));
		}
	}

	return;
}

static void *start_hand_detection(void *thread_param)
{
	global_control_param_t *G_param = (global_control_param_t*)thread_param;
	palm_detection_ctx_t *palm_detection_ctx = G_param->palm_detection_ctx_p;
	cv::Mat draw_mat = *(G_param->draw_param->draw_mat_p);
	int rval = EA_SUCCESS;
	ea_tensor_t *img_tensor = NULL;
	ea_img_resource_data_t data;
	state_buffer_t *mid_buf;
	std::vector<palm_detection_t> detection_results;
	uint32_t dsp_pts = 0;
	ea_env_vproc_tid_attr_t attr;
	int tid = syscall(SYS_gettid);

	// Time measurement
	unsigned long start_time = 0;
	double sum_time = 0.0f;
	uint32_t loop_count = 1;

	do {
		memset(&attr, 0, sizeof(attr));
		attr.priority = G_param->detection_priority;
		RVAL_OK(ea_env_set_vproc_tid_attr(tid, &attr));
		memset(&data, 0, sizeof(data));
		RVAL_OK(alloc_single_state_buffer(&G_param->ssd_result_buf, &mid_buf));
		std::vector<palm_detect_anchor_t> anchors;
		RVAL_OK(gen_anchor_box(palm_detection_ctx, anchors));
		palm_detection_ctx->anchors = &anchors;
		do {
			RVAL_OK(ea_img_resource_hold_data(G_param->img_resource, &data));
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			img_tensor = data.tensor_group[G_param->detection_pyd_idx];
			dsp_pts = data.dsp_pts;
			start_time = ea_gettime_us();
			SAVE_TENSOR_IN_DEBUG_MODE("detection_input.jpg",
				img_tensor, G_param->debug_en);
			if (G_param->debug_en == DEBUG_LEVEL) {
				RVAL_OK(ea_tensor_to_image(img_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, "detection_input.jpg"));
			}

			palm_detection_run(palm_detection_ctx, img_tensor, detection_results);
			get_scaled_bbox_param(G_param, detection_results);
			detection_critical_resource(detection_results, &data, mid_buf, G_param);
			add_detection_to_display(detection_results, G_param->draw_param, dsp_pts);
			display_refresh(G_param->draw_param);

			if (G_param->debug_en >= TIME_LEVEL) {
				printf("Detect Network total time %f ms\n", (ea_gettime_us() - start_time) / 1000.0f);
			}
			sum_time += (ea_gettime_us() - start_time);
			++loop_count;
			if (loop_count == TIME_MEASURE_LOOPS) {
				printf("Detect Network average time [per %d loops]: %f ms\n",
					TIME_MEASURE_LOOPS, sum_time / (1000 * TIME_MEASURE_LOOPS));
				sum_time = 0.0f;
				loop_count = 1;
			}
			if (G_param->debug_en == DEBUG_LEVEL) {
				run_flag = 0;
			}
		} while (run_flag);
		if (rval < 0) {
			break;
		}
	} while (0);
	do {
		run_flag = 0;
		free_single_state_buffer(mid_buf);
		printf("Detection thread quit.\n");
	} while (0);

	return NULL;
}

static int start_all(global_control_param_t *G_param)
{
	int rval = 0;
	pthread_t detection_pthread_id = 0;
	pthread_t landmark_pthread_id = 0;

	do {
		rval = pthread_create(&detection_pthread_id, NULL, start_hand_detection, (void*)G_param);
		RVAL_ASSERT(rval == 0);
		rval = pthread_create(&landmark_pthread_id, NULL, start_hand_landmark, (void*)G_param);
		RVAL_ASSERT(rval == 0);
	} while (0);

	if (landmark_pthread_id > 0) {
		pthread_join(landmark_pthread_id, NULL);
	}
	if (detection_pthread_id > 0) {
		pthread_join(detection_pthread_id, NULL);
	}

	return rval;
}


static void sigstop(int signal_number)
{
	run_flag = 0;
	(void)signal_number;
	printf("sigstop msg, exit hand landmark live mode\n");

	return;
}

int init_hand_landmark(global_control_param_t *G_param, hand_landmark_ctx_t *hand_landmark_ctx)
{
	int rval = EA_SUCCESS;
	ea_img_resource_data_t data;

	do {
		hand_landmark_ctx->net_name = G_param->net_pair[1].net_name;
		hand_landmark_ctx->input_tensor_name = G_param->net_pair[1].in_port[0].name;
		hand_landmark_ctx->landmark_name = G_param->net_pair[1].out_port[0].name;
		hand_landmark_ctx->score_name = G_param->net_pair[1].out_port[1].name;
		hand_landmark_ctx->label_name = G_param->net_pair[1].out_port[2].name;
		hand_landmark_ctx->max_num_detections = G_param->max_num_detections;
		memset(&data, 0, sizeof(data));
		RVAL_ASSERT(G_param->img_resource != NULL);
		RVAL_OK(ea_img_resource_hold_data(G_param->img_resource, &data));
		RVAL_ASSERT(data.tensor_group != NULL);
		RVAL_ASSERT(data.tensor_num >= 1);
		hand_landmark_ctx->image_input_h =
			ea_tensor_shape(data.tensor_group[G_param->landmark_pyd_idx])[EA_H];
		hand_landmark_ctx->image_input_w =
			ea_tensor_shape(data.tensor_group[G_param->landmark_pyd_idx])[EA_W];
		printf("[INFO] Hand landmark input buffer size: %ux%u\n",
			hand_landmark_ctx->image_input_w, hand_landmark_ctx->image_input_h);
		RVAL_OK(ea_img_resource_drop_data(G_param->img_resource, &data));
		hand_landmark_ctx->priority = G_param->landmark_priority;
		hand_landmark_ctx->debug_en = G_param->debug_en;
		RVAL_OK(hand_mark_init(hand_landmark_ctx));
	} while (0);

	return rval;
}

void deinit_hand_landmark(hand_landmark_ctx_t *hand_landmark_ctx)
{
	hand_landmark_deinit(hand_landmark_ctx);

	return;
}

static int init_palm_detection(global_control_param_t *G_param,
	palm_detection_ctx_t *palm_detection_ctx)
{
	int rval = EA_SUCCESS;
	int strides[PALM_DETECTION_FEATUREMAP_LAYER_NUM] = PALM_DTECTION_ANCHOR_STRIDES;

	do {
		palm_detection_ctx->net_name = G_param->net_pair[0].net_name;
		palm_detection_ctx->input_tensor_name = G_param->net_pair[0].in_port[0].name;
		palm_detection_ctx->detection_name = G_param->net_pair[0].out_port[0].name;
		palm_detection_ctx->score_name = G_param->net_pair[0].out_port[1].name;
		palm_detection_ctx->anchor_offset_x = PALM_DETECTION_ANCHOR_OFFSET_X;
		palm_detection_ctx->anchor_offset_y = PALM_DETECTION_ANCHOR_OFFSET_Y;
		memcpy(palm_detection_ctx->strides, strides, sizeof(palm_detection_ctx->strides));
		palm_detection_ctx->num_classes = PALM_DETECTION_NUM_CLASSES;
		palm_detection_ctx->num_boxes = PALM_DETECTION_NUM_BOXES;
		palm_detection_ctx->num_coords = PALM_DETECTION_NUM_COORDS;
		palm_detection_ctx->box_coord_offset = PALM_DETECTION_BOX_COORD_OFFSET;
		palm_detection_ctx->keypoint_coord_offset = PALM_DETECTION_KEYPOINT_COORD_OFFSET;
		palm_detection_ctx->is_sigmoid_score = PALM_DETECTION_IS_SIGMOID_SCORE;
		palm_detection_ctx->score_clipping_thresh = PALM_DETECTION_SCORE_CLIPPING_THRESH;
		palm_detection_ctx->reverse_output_order = PALM_DETECTION_REVERSE_OUTPUT_ORDER;
		palm_detection_ctx->x_scale = PALM_DETECTION_COORDINATE_SCALE;
		palm_detection_ctx->y_scale = PALM_DETECTION_COORDINATE_SCALE;
		palm_detection_ctx->h_scale = PALM_DETECTION_COORDINATE_SCALE;
		palm_detection_ctx->w_scale = PALM_DETECTION_COORDINATE_SCALE;
		palm_detection_ctx->num_keypoints = PALM_DETECTION_NUM_KEYPOINTS;
		palm_detection_ctx->start_idx = PALM_DETECTION_START_IDX;
		palm_detection_ctx->end_idx = PALM_DETECTION_END_IDX;
		palm_detection_ctx->bbox_scale_w = PALM_DETECTION_BBOX_SCALE_W;
		palm_detection_ctx->bbox_scale_h = PALM_DETECTION_BBOX_SCALE_H;
		palm_detection_ctx->shift_x = PALM_DETECTION_SHIFT_X;
		palm_detection_ctx->shift_y = PALM_DETECTION_SHIFT_Y;
		palm_detection_ctx->square_long = PALM_DETECTION_SQUARE_LONG;
		palm_detection_ctx->target_degree = PALM_DETECTION_TARGET_DEGREE;
		palm_detection_ctx->priority = G_param->detection_priority;
		G_param->palm_detection_ctx_p->max_num_detections = G_param->max_num_detections;
		palm_detection_ctx->debug_en = G_param->debug_en;
		RVAL_OK(palm_detection_init(palm_detection_ctx));
	} while (0);

	return rval;
}

static void deinit_palm_detection(palm_detection_ctx_t *palm_detection_ctx)
{
	palm_detection_deinit(palm_detection_ctx);
	printf("deinit_palm_detection\n");

	return;
}

static int env_init(global_control_param_t *G_param)
{
	int rval = EA_SUCCESS;
	int features = 0;
	int display_id = 0;
	ea_display_type_t display_type = EA_DISPLAY_STREAM;

	do {
		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;
		if (G_param->draw_mode == DRAW_MODE_VOUT) {
			features |= EA_ENV_ENABLE_OSD_VOUT;
			display_type = EA_DISPLAY_VOUT;
			display_id = EA_DISPLAY_ANALOG_VOUT;
		} else if (G_param->draw_mode == DRAW_MODE_STREAM) {
			features |= EA_ENV_ENABLE_OSD_STREAM;
			display_type = EA_DISPLAY_STREAM;
			display_id = G_param->stream_id;
		} else {
			printf("Draw mode should be 0 (VOUT) | 1 (Stream)\n");
			rval = EA_FAIL;
			break;
		}
		RVAL_OK(ea_env_open(features));
		EA_R_OK(ea_utils_env_callbacks_register());
		init_display_task(G_param->draw_param, display_type, display_id, &run_flag);
		G_param->img_resource = ea_img_resource_new(EA_PYRAMID,
			(void *)(unsigned long)G_param->channel_id);
		RVAL_ASSERT(G_param->img_resource != NULL);
		RVAL_OK(init_state_buffer_param(&G_param->ssd_result_buf,
			G_param->state_buf_num, (uint16_t)sizeof(ea_img_resource_data_t),
			G_param->max_num_detections, (G_param->debug_en >= INFO_LEVEL)));
		RVAL_OK(init_palm_detection(G_param, G_param->palm_detection_ctx_p));
		RVAL_OK(init_hand_landmark(G_param, G_param->hand_landmark_ctx_p));
		pthread_mutex_init(&G_param->access_buffer_mutex, NULL);
		sem_init(&G_param->sem_readable_buf, 0, 0);
		G_param->is_inited = 1;
	} while(0);

	return rval;
}

static void env_deinit(global_control_param_t *G_param)
{
	if (G_param) {
		if (G_param->is_inited) {
			deinit_display_task(G_param->draw_param);
			ea_img_resource_free(G_param->img_resource);
			G_param->img_resource = NULL;
			deinit_palm_detection(G_param->palm_detection_ctx_p);
			deinit_hand_landmark(G_param->hand_landmark_ctx_p);
			deinit_state_buffer_param(&G_param->ssd_result_buf);
			pthread_mutex_destroy(&G_param->access_buffer_mutex);
			sem_destroy(&G_param->sem_readable_buf);
			ea_env_close();
		}
	}

	return;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;
	global_control_param_t G_param;
	hand_landmark_ctx_t hand_landmark_ctx;
	palm_detection_ctx_t palm_detection_ctx;
	draw_landmark_param_t draw_param;

	signal(SIGINT, sigstop);
	signal(SIGQUIT, sigstop);
	signal(SIGTERM, sigstop);

	do {
		if (argc < 2) {
			usage();
			break;
		}
		memset(&G_param, 0, sizeof(global_control_param_t));
		memset(&hand_landmark_ctx, 0, sizeof(hand_landmark_ctx_t));
		memset(&palm_detection_ctx, 0, sizeof(palm_detection_ctx));
		memset(&draw_param, 0, sizeof(draw_param));
		G_param.hand_landmark_ctx_p = &hand_landmark_ctx;
		G_param.palm_detection_ctx_p = &palm_detection_ctx;
		G_param.draw_param = &draw_param;
		RVAL_OK(init_param(&G_param, argc, argv));
		RVAL_OK(env_init(&G_param));
		RVAL_OK(start_all(&G_param));
	} while (0);
	env_deinit(&G_param);
	printf("All Quit.\n");

	return 0;
}
