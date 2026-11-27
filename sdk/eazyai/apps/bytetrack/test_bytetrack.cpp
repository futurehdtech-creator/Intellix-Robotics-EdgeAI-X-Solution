/*******************************************************************************
 * test_bytetrack.cpp
 *
 * History:
 *  2020/12/14  - [Du You] created
 *  2022/10/24  - [Qiangqiang Zhang] modified
 *
 *
 * Copyright (c) 2022 Ambarella International LP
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


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <wchar.h>

#include <signal.h>
#include <unistd.h>
#include <getopt.h>
#include <linux/fb.h>
#include <fcntl.h>
#include <dirent.h>
#include <pthread.h>

#include <eazyai.h>
#include "bytetrack_backbone.h"
#include "mot.h"
#include "retinaface.h"


#ifndef MAX_PATH_STRLEN
#define MAX_PATH_STRLEN					256
#endif
#define MAX_LABEL_LEN					128
#define MAX_VBBOX_NUM					200
#define MAX_OVERTIME_US					(20 * 1000 * 1000)    // 20s

#define BYTETRACK_INPUT_NAME			"images"
#define BYTETRACK_OUTPUT_NAME			"output"
#define BYTETRACK_DET_RESULT_FILE_NAME	"result.txt"
#define BYTETRACK_MODEL_NAME_PREFIX		"bytetrack_cavalry"


#define CHECK_BBOX_VALUE(value) do { \
	if (value < 0) { \
		value = 0; \
	} \
	if (value > 1) { \
		value = 1; \
	} \
} while(0)

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
};

enum {
	RUN_MODE_LIVE,
	RUN_MODE_FILE,
};

typedef struct bbox_expand_ratio_s {
	float x_start;
	float y_start;
	float x_end;
	float y_end;
} bbox_expand_ratio_t;

typedef struct bbox_s {
	unsigned long time_us;
	int used_flag;
	int id;
	float x_start; // normalized value
	float y_start;
	float x_end;
	float y_end;

	// FD
	retinaface_result_t retinaface_result;
	float center_deviation[RETINAFACE_MAX_OUT_NUM];
} bbox_t;

typedef struct ibbox_result_s {
	bbox_t bbox[MAX_VBBOX_NUM];
	int count;
} ibbox_result_t;

typedef struct vbbox_result_s {
	int num;	/*!< number of valid bounding boxes */
	uint32_t dsp_pts;	/*!< dsp pts to do frame sync */
	bbox_t bbox[MAX_VBBOX_NUM];
} vbbox_result_t;

typedef struct bytetrack_params_s {
	int run_mode;
	char input_dir[MAX_PATH_STRLEN];
	char output_dir[MAX_PATH_STRLEN];
	const char *input_node;
	const char *output_node;
	int log_level;
	int draw_mode;
	int canvas_id;
	int stream_id;
	float det_threshold;
	float nms_threshold;
	int class_agnostic;
	int measure_time;
	int use_pyramid;
	int pyramid[2];	// chan_id, pyramid_layer_index(index for bytetrack)

	int draw_vbbox;

	int disable_display;
	int enable_fd;
	int enable_debug;

	float iou_threshold;
	float crop_ratio;
	bbox_expand_ratio_t ebbox_ratio;

	// For FD result
	float retinaface_conf_threshold;
	bbox_expand_ratio_t fd_bbox_ratio;

	int mot_image_width;
	int mot_image_height;
	int embedding_reliable_use_iou;
	float embedding_reliable_distance;
	float embedding_cosine_distance;
	int overlap_reliable_use_iou;
	float overlap_reliable_distance;
	float overlap_iou_distance;
	int confirming_use_iou;
	float confirming_distance;
	float duplicate_iou_distance;
	int max_lost_age;
	float fuse_lambda;
	int use_match_priority;
	int merge_match_priority;
	int match_priority_thresh;
	float delta_time;
	int use_smooth_feature;
	int feature_buffer_size;
	float smooth_alpha;
	int tentative_thresh;
	int mot_verbose;
} bytetrack_params_t;

typedef struct bytetrack_ctx_s {
	int used_num;
	int sig_flag;
	int loop_count;
	uint32_t dsp_pts;
	int client_fd;

	ea_img_resource_t *img_resource;
	/* The tensor comes from the input source for bytetrack function and FD function */
	ea_tensor_t *img_tensor;
	ea_display_t *display;
	FILE *result_file;

	ibbox_result_t ibbox_result;
	vbbox_result_t vbbox_result;

	bytetrack_backbone_t backbone;
	bytetrack_backbone_result_t backbone_result;
	mot_t mot;
	mot_result_t mot_result;
	retinaface_t retinaface;
} bytetrack_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static bytetrack_ctx_t bytetrack_ctx;

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_INPUT_NODE,
	OPTION_OUTPUT_NODE,
	OPTION_MOT_IMAGE_WIDTH,
	OPTION_MOT_IMAGE_HEIGHT,
	OPTION_EMBEDDING_RELIABLE_USE_IOU,
	OPTION_EMBEDDING_RELIABLE_DISTANCE,
	OPTION_EMBEDDING_COSINE_DISTANCE,
	OPTION_OVERLAP_RELIABLE_USE_IOU,
	OPTION_OVERLAP_RELIABLE_DISTANCE,
	OPTION_OVERLAP_IOU_DISTANCE,
	OPTION_CONFIRMING_USE_IOU,
	OPTION_CONFIRMING_DISTANCE,
	OPTION_DUPLICATE_IOU_DISTANCE,
	OPTION_MAX_LOST_AGE,
	OPTION_FUSE_LAMBDA,
	OPTION_USE_MATCH_PRIORITY,
	OPTION_MERGE_MATCH_PRIORITY,
	OPTION_MATCH_PRIORITY_THRESH,
	OPTION_DELTA_TIME,
	OPTION_USE_SMOOTH_FEATURE,
	OPTION_FEATURE_BUFFER_SIZE,
	OPTION_SMOOTH_ALPHA,
	OPTION_TENTATIVE_THRESH,
	OPTION_MOT_VERBOSE,
	OPTION_CROP_RATIO,
	OPTION_ENABLE_FD,
};

static struct option long_options[] = {
	{"run_mode", HAS_ARG, 0, 'm'},
	{"input_dir", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"draw_mode", HAS_ARG, 0, 'd'},
	{"canvas_id", HAS_ARG, 0, 'b'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"pyramid", HAS_ARG, 0, 'k'},
	{"det_threshold", HAS_ARG, 0, 'f'},
	{"nms_threshold", HAS_ARG, 0, 'n'},
	{"class_agnostic", HAS_ARG, 0, 'c'},
	{"measure_time", HAS_ARG, 0, 't'},
	{"ebbox_ratio", HAS_ARG, 0, 'r'},
	{"iou_threshold", HAS_ARG, 0, 'h'},
	{"crop_ratio", HAS_ARG, 0, OPTION_CROP_RATIO},
	{"draw_vbbox", HAS_ARG, 0, 'u'},
	{"fd_bbox_ratio", HAS_ARG, 0, 'x'},
	{"retinaface_conf_threshold", HAS_ARG, 0, 'j'},
	{"disable_display", HAS_ARG, 0, 'a'},
	{"enable_fd", HAS_ARG, 0, OPTION_ENABLE_FD},
	{"enable_debug", HAS_ARG, 0, 'g'},
	{"input_node", HAS_ARG, 0, OPTION_INPUT_NODE},
	{"output_node", HAS_ARG, 0, OPTION_OUTPUT_NODE},

	{"mot_w", HAS_ARG, 0, OPTION_MOT_IMAGE_WIDTH},
	{"mot_h", HAS_ARG, 0, OPTION_MOT_IMAGE_HEIGHT},
	{"embedding_reliable_use_iou", HAS_ARG, 0, OPTION_EMBEDDING_RELIABLE_USE_IOU},
	{"embedding_reliable_distance", HAS_ARG, 0, OPTION_EMBEDDING_RELIABLE_DISTANCE},
	{"embedding_cosine_distance", HAS_ARG, 0, OPTION_EMBEDDING_COSINE_DISTANCE},
	{"overlap_reliable_use_iou", HAS_ARG, 0, OPTION_OVERLAP_RELIABLE_USE_IOU},
	{"overlap_reliable_distance", HAS_ARG, 0, OPTION_OVERLAP_RELIABLE_DISTANCE},
	{"overlap_iou_distance", HAS_ARG, 0, OPTION_OVERLAP_IOU_DISTANCE},
	{"confirming_use_iou", HAS_ARG, 0, OPTION_CONFIRMING_USE_IOU},
	{"confirming_distance", HAS_ARG, 0, OPTION_CONFIRMING_DISTANCE},
	{"duplicate_iou_distance", HAS_ARG, 0, OPTION_DUPLICATE_IOU_DISTANCE},
	{"max_lost_age", HAS_ARG, 0, OPTION_MAX_LOST_AGE},
	{"fuse_lambda", HAS_ARG, 0, OPTION_FUSE_LAMBDA},
	{"use_match_priority", HAS_ARG, 0, OPTION_USE_MATCH_PRIORITY},
	{"merge_match_priority", HAS_ARG, 0, OPTION_MERGE_MATCH_PRIORITY},
	{"match_priority_thresh", HAS_ARG, 0, OPTION_MATCH_PRIORITY_THRESH},
	{"delta_time", HAS_ARG, 0, OPTION_DELTA_TIME},
	{"use_smooth_feature", HAS_ARG, 0, OPTION_USE_SMOOTH_FEATURE},
	{"feature_buffer_size", HAS_ARG, 0, OPTION_FEATURE_BUFFER_SIZE},
	{"smooth_alpha", HAS_ARG, 0, OPTION_SMOOTH_ALPHA},
	{"tentative_thresh", HAS_ARG, 0, OPTION_TENTATIVE_THRESH},
	{"mot_verbose", HAS_ARG, 0, OPTION_MOT_VERBOSE},
	{0, 0, 0, 0}
};

static const char *short_options = "m:i:o:l:d:b:s:k:f:n:c:t:r:h:u:x:j:a:g:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\t\trun mode 0=live, 1=file."},
	{"", "\t\t\tpath to folder containing JEPG images."},
	{"", "\t\t\tpath to folder saving output files."},
	{"", "\t\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\t\tdraw mode, 0=draw on VOUT, 1=draw on stream."},
	{"", "\t\t\tYUV canvas ID."},
	{"", "\t\t\tstream ID to draw."},
	{"", "\t\t\tpyramid configuration in order of chan_id, pyramid_layer_index. e.g. 0,1"},
	{"", "\t\tdetection threshold."},
	{"", "\t\tnms threshold."},
	{"", "\t\tuse class agnostic or not, 0=class sepecified, 1=class agnostic."},
	{"", "\t\tmeasure time."},
	{"", "\t\tExpansion rate relative to w or h. e.g.(x_start,x_end,y_start,y_end): -0.02,0.02,-0.02,0.02"},
	{"", "\t\tThe iou_threshold for vbbox."},
	{"", "\t\t\tThe crop_ratio(W/H) for vbbox."},
	{"", "\t\t\tDraw vbbox. Default is enable."},
	{"", "\t\tExpansion rate(relative to w or h) of FD's bbox. e.g.(x_start,x_end,y_start,y_end): -0.03,0.01,-0.03,0.01"},
	{"", "\tThe retinaface_conf_threshold for FD."},
	{"", "\t\tDisable drawing results. Default is enable."},
	{"", "\t\t\tEnable FD. Default is disable."},
	{"", "\t\tEnable debug."},
	{"", "\t\t\tinput node name."},
	{"", "\t\toutput node name."},

	{"", "\t\t\tmot image width. default is 1920."},
	{"", "\t\t\tmot image height. default is 1080."},
	{"", "\tembedding reliable use iou."},
	{"", "embedding reliable distance."},
	{"", "\tembedding cosine distance."},
	{"", "\toverlap reliable use iou."},
	{"", "\toverlap reliable distance."},
	{"", "\toverlap iou distance."},
	{"", "\t\tconfirming use iou."},
	{"", "\tconfirming distance."},
	{"", "\tduplicate iou distance."},
	{"", "\t\tmax lost age."},
	{"", "\t\tfuse lambda."},
	{"", "\t\tuse match priority."},
	{"", "\tmerge match priority."},
	{"", "\tmatch priority thresh."},
	{"", "\t\t\tdelta time."},
	{"", "\t\tuse smooth feature."},
	{"", "\tfeature buffer size."},
	{"", "\t\tsmooth alpha."},
	{"", "\t\ttentative threshold."},
	{"", "\t\tmot verbose."},
};

static void usage(void)
{
	printf("test_bytetrack usage:\n");
	for (size_t i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; i++) {
		if (isalpha(long_options[i].val)) {
			printf("-%c ", long_options[i].val);
		} else {
			printf("   ");
		}
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0)
			printf(" [%s]", hint[i].arg);
		printf("\t%s\n", hint[i].str);
	}

	printf("\nExample:\n"
		   "[Live Mode]\n"
		   "    test_bytetrack -b 1 -d 1 -s 0 -u 1 -i in/ -o out/ --mot_w 1920 --mot_h 1080\n"
		   "[File Mode]\n"
		   "    test_bytetrack -m 1 -u 1 -t 0 -i in/ -o out/ --mot_w 1920 --mot_h 1080\n"
	);
}

static int parse_param(int argc, char **argv, bytetrack_params_t *params)
{
	int rval = 0;
	int ch;
	int option_index = 0;
	int value;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
			case 'm':
				params->run_mode = atoi(optarg);
				if (params->run_mode != RUN_MODE_LIVE
					&& params->run_mode != RUN_MODE_FILE) {
					printf("run_mode is wrong, %s\n", optarg);
					return -1;
				}
				break;
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("input_dir is empty\n");
					rval = -1;
					break;
				}

				if (value >= MAX_PATH_STRLEN) {
					printf("input_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->input_dir, sizeof(params->input_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->input_dir, "/", MAX_PATH_STRLEN - strlen(params->input_dir) - 1);
				}
				break;
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					printf("output_dir is empty\n");
					rval = -1;
					break;
				}

				if (value >= MAX_PATH_STRLEN) {
					printf("output_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->output_dir, sizeof(params->output_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->output_dir, "/", MAX_PATH_STRLEN - strlen(params->output_dir)- 1);
				}
				break;
			case 'l':
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log level is wrong, %d\n", params->log_level);
					return -1;
				}
				break;
			case 'd':
				params->draw_mode = atoi(optarg);
				if (params->draw_mode < 0) {
					printf("draw mode is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'b':
				params->canvas_id = atoi(optarg);
				if (params->canvas_id < 0) {
					printf("YUV canvas id is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 's':
				params->stream_id = atoi(optarg);
				if (params->stream_id < 0) {
					printf("stream id is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'k':
				value = sscanf(optarg, "%d,%d",
					&params->pyramid[0], &params->pyramid[1]);
				if (value != 2) {
					printf("IAV pyramid configuration is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				params->use_pyramid = 1;
				break;
			case 'f':
				value = sscanf(optarg, "%f",
					&params->det_threshold);
				if (value != 1) {
					printf("det_threshold is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'n':
				value = sscanf(optarg, "%f",
					&params->nms_threshold);
				if (value != 1) {
					printf("nms_threshold is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'c':
				params->class_agnostic = atoi(optarg);
				if (params->class_agnostic != 0
					&& params->class_agnostic != 1) {
					printf("class_agnostic[%d] is wrong\n", params->class_agnostic);
					rval = -1;
					break;
				}
				break;
			case 't':
				params->measure_time = atoi(optarg);
				if (params->measure_time != 0 && params->measure_time != 1) {
					printf("measure_time is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'r':
				value = sscanf(optarg, "%f,%f,%f,%f",
					&params->ebbox_ratio.x_start, &params->ebbox_ratio.x_end,
					&params->ebbox_ratio.y_start, &params->ebbox_ratio.y_end);
				break;
			case 'h':
				params->iou_threshold = atof(optarg);
				if (params->iou_threshold < 0) {
					printf("iou_threshold is wrong, %f\n", params->iou_threshold);
					rval = -1;
					break;
				}
				break;
			case OPTION_CROP_RATIO:
				params->crop_ratio = atof(optarg);
				if (params->crop_ratio < 0) {
					printf("crop_ratio is wrong, %f\n", params->crop_ratio);
					rval = -1;
					break;
				}
				break;
			case 'u':
				params->draw_vbbox = atoi(optarg);
				if (params->draw_vbbox != 0 && params->draw_vbbox != 1) {
					printf("draw_vbbox is wrong, %d\n", params->draw_vbbox);
					rval = -1;
					break;
				}
				break;
			case 'x':
				value = sscanf(optarg, "%f,%f,%f,%f",
					&params->fd_bbox_ratio.x_start, &params->fd_bbox_ratio.x_end,
					&params->fd_bbox_ratio.y_start, &params->fd_bbox_ratio.y_end);
				break;
			case 'j':
				params->retinaface_conf_threshold = atof(optarg);
				if (params->retinaface_conf_threshold < 0) {
					printf("retinaface_conf_threshold is wrong, %f\n", params->retinaface_conf_threshold);
					rval = -1;
					break;
				}
				break;
			case 'a':
				params->disable_display = atoi(optarg);
				if (params->disable_display != 0 && params->disable_display != 1) {
					printf("disable_display is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_ENABLE_FD:
				params->enable_fd = atoi(optarg);
				if (params->enable_fd != 0 && params->enable_fd != 1) {
					printf("enable_fd is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'g':
				params->enable_debug = atoi(optarg);
				if (params->enable_debug != 0 && params->enable_debug != 1) {
					printf("enable_debug is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_INPUT_NODE:
				value = strlen(optarg);
				if (value == 0) {
					printf("input node name is empty\n");
					rval = -1;
					break;
				}
				params->input_node = optarg;
				break;
			case OPTION_OUTPUT_NODE:
				value = strlen(optarg);
				if (value == 0) {
					printf("input node name is empty\n");
					rval = -1;
					break;
				}
				params->output_node = optarg;
				break;
			case OPTION_MOT_IMAGE_WIDTH:
				params->mot_image_width = atoi(optarg);
				if (params->mot_image_width <= 0) {
					printf("mot_image_width is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_MOT_IMAGE_HEIGHT:
				params->mot_image_height = atoi(optarg);
				if (params->mot_image_height <= 0) {
					printf("mot_image_height is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_EMBEDDING_RELIABLE_USE_IOU:
				params->embedding_reliable_use_iou = atoi(optarg);
				if (params->embedding_reliable_use_iou != 0
					&& params->embedding_reliable_use_iou != 1) {
					printf("embedding_reliable_use_iou is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_EMBEDDING_RELIABLE_DISTANCE:
				value = sscanf(optarg, "%f",
					&params->embedding_reliable_distance);
				if (value != 1) {
					printf("embedding_reliable_distance is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_EMBEDDING_COSINE_DISTANCE:
				value = sscanf(optarg, "%f",
					&params->embedding_cosine_distance);
				if (value != 1) {
					printf("embedding_cosine_distance is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_OVERLAP_RELIABLE_USE_IOU:
				params->overlap_reliable_use_iou = atoi(optarg);
				if (params->overlap_reliable_use_iou != 0
					&& params->overlap_reliable_use_iou != 1) {
					printf("overlap_reliable_use_iou is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_OVERLAP_RELIABLE_DISTANCE:
				value = sscanf(optarg, "%f",
					&params->overlap_reliable_distance);
				if (value != 1) {
					printf("overlap_reliable_distance is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_OVERLAP_IOU_DISTANCE:
				value = sscanf(optarg, "%f",
					&params->overlap_iou_distance);
				if (value != 1) {
					printf("overlap_iou_distance is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_CONFIRMING_USE_IOU:
				params->confirming_use_iou = atoi(optarg);
				if (params->confirming_use_iou != 0
					&& params->confirming_use_iou != 1) {
					printf("confirming_use_iou is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_CONFIRMING_DISTANCE:
				value = sscanf(optarg, "%f",
					&params->confirming_distance);
				if (value != 1) {
					printf("confirming_distance is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_DUPLICATE_IOU_DISTANCE:
				value = sscanf(optarg, "%f",
					&params->duplicate_iou_distance);
				if (value != 1) {
					printf("duplicate_iou_distance is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_MAX_LOST_AGE:
				params->max_lost_age = atoi(optarg);
				if (params->max_lost_age <= 0) {
					printf("max_lost_age is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_FUSE_LAMBDA:
				value = sscanf(optarg, "%f",
					&params->fuse_lambda);
				if (value != 1) {
					printf("fuse_lambda is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_USE_MATCH_PRIORITY:
				params->use_match_priority = atoi(optarg);
				if (params->use_match_priority != 0
					&& params->use_match_priority != 1) {
					printf("use_match_priority is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_MERGE_MATCH_PRIORITY:
				params->merge_match_priority = atoi(optarg);
				if (params->merge_match_priority != 0
					&& params->merge_match_priority != 1) {
					printf("merge_match_priority is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_MATCH_PRIORITY_THRESH:
				params->match_priority_thresh = atoi(optarg);
				if (params->match_priority_thresh <= 0) {
					printf("match_priority_thresh is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_DELTA_TIME:
				value = sscanf(optarg, "%f",
					&params->delta_time);
				if (value != 1) {
					printf("delta_time is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_USE_SMOOTH_FEATURE:
				params->use_smooth_feature = atoi(optarg);
				if (params->use_smooth_feature != 0
					&& params->use_smooth_feature != 1) {
					printf("use_smooth_feature is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_FEATURE_BUFFER_SIZE:
				params->feature_buffer_size = atoi(optarg);
				if (params->feature_buffer_size <= 0) {
					printf("feature_buffer_size is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_SMOOTH_ALPHA:
				value = sscanf(optarg, "%f",
					&params->smooth_alpha);
				if (value != 1) {
					printf("smooth_alpha is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_TENTATIVE_THRESH:
				params->tentative_thresh = atoi(optarg);
				if (params->tentative_thresh <= 0) {
					printf("mot_image_width is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case OPTION_MOT_VERBOSE:
				params->mot_verbose = atoi(optarg);
				if (params->mot_verbose != 0
					&& params->mot_verbose != 1) {
					printf("mot_verbose is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			default:
				printf("unknown option found: %d, %c\n", ch, ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, bytetrack_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(bytetrack_params_t));

	params->input_node = BYTETRACK_INPUT_NAME;
	params->output_node = BYTETRACK_OUTPUT_NAME;
	params->run_mode = RUN_MODE_LIVE;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->draw_mode = 0;
	params->canvas_id = 1;
	params->stream_id = 0;
	params->use_pyramid = 0;
	params->pyramid[0] = 0;
	params->pyramid[1] = 0;
	params->det_threshold = 0.4f;
	params->nms_threshold = 0.45f;
	params->class_agnostic = 0;
	params->measure_time = 1;

	params->draw_vbbox = 1;
	params->iou_threshold = 0.6f;
	params->crop_ratio = 0.8f; // W/H

	params->ebbox_ratio.x_start = -0.02f;
	params->ebbox_ratio.x_end = 0.02f;
	params->ebbox_ratio.y_start = -0.07f;
	params->ebbox_ratio.y_end = 0.02f;

	// For FD
	params->enable_fd = 0;
	params->retinaface_conf_threshold = 0.7f;
	params->fd_bbox_ratio.x_start = -0.2f;
	params->fd_bbox_ratio.x_end = 0.2f;
	params->fd_bbox_ratio.y_start = -0.4f;
	params->fd_bbox_ratio.y_end = 0.3f;

	params->disable_display = 0;
	params->enable_debug = 0;

	params->mot_image_width = 1920;
	params->mot_image_height = 1080;
	params->embedding_reliable_use_iou = 0;
	params->embedding_reliable_distance = -0.2f;
	params->embedding_cosine_distance = 0.45f;
	params->overlap_reliable_use_iou = 1;
	params->overlap_reliable_distance = -0.3f;
	params->overlap_iou_distance = 0.5f;
	params->confirming_use_iou = 1;
	params->confirming_distance = 0.8f;
	params->duplicate_iou_distance = 0.1f;
	params->max_lost_age = 100;
	params->fuse_lambda = 0;
	params->use_match_priority = 0;
	params->merge_match_priority = 0;
	params->match_priority_thresh = 6;
	params->delta_time = 2;
	params->use_smooth_feature = 1;
	params->feature_buffer_size = 20;
	params->smooth_alpha = 0.5f;
	params->tentative_thresh = 10;
	params->mot_verbose = 0;

	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			rval = parse_param(argc, argv, params);
			if (rval < 0) {
				break;
			}
		}

		EA_LOG_SET_LOCAL(params->log_level);

		EA_LOG_NOTICE("live parameters:\n");
		EA_LOG_NOTICE("\trun_mode: %d (0=live, 1=file)\n", params->run_mode);
		EA_LOG_NOTICE("\tinput_dir path: %s\n", params->input_dir);
		EA_LOG_NOTICE("\toutput_dir path: %s\n", params->output_dir);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\tdraw mode: %d (0=VOUT, 1=stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tYUV canvas ID: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tstream ID: %d\n", params->stream_id);
		EA_LOG_NOTICE("\tIAV pyramid: %s. chan_id:%d, index:%d\n", params->use_pyramid == 0 ? "not use" : "use",
			params->pyramid[0], params->pyramid[1]);
		EA_LOG_NOTICE("\tdet_threshold: %f\n", params->det_threshold);
		EA_LOG_NOTICE("\tnms_threshold: %f\n", params->nms_threshold);
		EA_LOG_NOTICE("\tclass_agnostic: %d\n", params->class_agnostic);
		EA_LOG_NOTICE("\tmeasure time: %d\n", params->measure_time);
		EA_LOG_NOTICE("\tinput_node: %s\n", params->input_node);
		EA_LOG_NOTICE("\toutput_node: %s\n", params->output_node);

		EA_LOG_NOTICE("\tebbox_ratio.x_start: %f\n", params->ebbox_ratio.x_start);
		EA_LOG_NOTICE("\tebbox_ratio.x_end: %f\n", params->ebbox_ratio.x_end);
		EA_LOG_NOTICE("\tebbox_ratio.y_start: %f\n", params->ebbox_ratio.y_start);
		EA_LOG_NOTICE("\tebbox_ratio.y_end: %f\n", params->ebbox_ratio.y_end);

		EA_LOG_NOTICE("\tfd enable_fd: %d\n", params->enable_fd);
		if (params->enable_fd) {
			EA_LOG_NOTICE("\tfd retinaface_conf_threshold: %f\n", params->retinaface_conf_threshold);
			EA_LOG_NOTICE("\tfd_bbox_ratio.x_start: %f\n", params->fd_bbox_ratio.x_start);
			EA_LOG_NOTICE("\tfd_bbox_ratio.x_end: %f\n", params->fd_bbox_ratio.x_end);
			EA_LOG_NOTICE("\tfd_bbox_ratio.y_start: %f\n", params->fd_bbox_ratio.y_start);
			EA_LOG_NOTICE("\tfd_bbox_ratio.y_end: %f\n", params->fd_bbox_ratio.y_end);
		}

		EA_LOG_NOTICE("\tdraw_ibbox: %d\n", params->draw_vbbox);
		EA_LOG_NOTICE("\tiou_threshold: %f\n", params->iou_threshold);
		EA_LOG_NOTICE("\tcrop_ratio(W/H): %f\n", params->crop_ratio);

		EA_LOG_NOTICE("\tdisable_display: %d\n", params->disable_display);
		EA_LOG_NOTICE("\tenable_debug: %d\n", params->enable_debug);

		EA_LOG_NOTICE("\tmot_image_width: %d\n", params->mot_image_width);
		EA_LOG_NOTICE("\tmot_image_height: %d\n", params->mot_image_height);
		EA_LOG_NOTICE("\tembedding_reliable_use_iou: %d\n", params->embedding_reliable_use_iou);
		EA_LOG_NOTICE("\tembedding_reliable_distance: %f\n", params->embedding_reliable_distance);
		EA_LOG_NOTICE("\tembedding_cosine_distance: %f\n", params->embedding_cosine_distance);
		EA_LOG_NOTICE("\toverlap_reliable_use_iou: %d\n", params->overlap_reliable_use_iou);
		EA_LOG_NOTICE("\toverlap_reliable_distance: %f\n", params->overlap_reliable_distance);
		EA_LOG_NOTICE("\toverlap_iou_distance: %f\n", params->overlap_iou_distance);
		EA_LOG_NOTICE("\tconfirming_use_iou: %d\n", params->confirming_use_iou);
		EA_LOG_NOTICE("\tconfirming_distance: %f\n", params->confirming_distance);
		EA_LOG_NOTICE("\tduplicate_iou_distance: %f\n", params->duplicate_iou_distance);
		EA_LOG_NOTICE("\tmax_lost_age: %d\n", params->max_lost_age);
		EA_LOG_NOTICE("\tfuse_lambda: %f\n", params->fuse_lambda);
		EA_LOG_NOTICE("\tuse_match_priority: %d\n", params->use_match_priority);
		EA_LOG_NOTICE("\tmerge_match_priority: %d\n", params->merge_match_priority);
		EA_LOG_NOTICE("\tmatch_priority_thresh: %d\n", params->match_priority_thresh);
		EA_LOG_NOTICE("\tdelta_time: %f\n", params->delta_time);
		EA_LOG_NOTICE("\tuse_smooth_feature: %d\n", params->use_smooth_feature);
		EA_LOG_NOTICE("\tfeature_buffer_size: %d\n", params->feature_buffer_size);
		EA_LOG_NOTICE("\tsmooth_alpha: %f\n", params->smooth_alpha);
		EA_LOG_NOTICE("\ttentative_thresh: %d\n", params->tentative_thresh);
		EA_LOG_NOTICE("\tmot_verbose: %d\n", params->mot_verbose);

		if ((strlen(params->input_dir) == 0) || (strlen(params->output_dir) == 0)) {
			EA_LOG_ERROR("input/output dir should not be empty\n");
			rval = -1;
			break;
		}
	} while (0);

	return rval;
}

static int find_matched_file(const char *path, const char *prefix, char *file_path, int file_path_max_len)
{
	int rval = 0;
	DIR *dir;
	struct dirent *ent;
	int num = 0;

	do {
		dir = opendir(path);
		if (dir == NULL) {
			EA_LOG_ERROR("Opendir %s failed \n", path);
			rval = -1;
			break;
		}

		while ((ent = readdir(dir)) != NULL) {
			if (ent->d_type == DT_REG && !strncmp(prefix, ent->d_name, strlen(prefix))) {
				num ++;

				// absolute path, max ent->d_name is 255
				if (!strncmp(&path[strlen(path) - 1], "/", 1))  {
					snprintf(file_path, file_path_max_len, "%s%s", path, ent->d_name);
				} else {
					snprintf(file_path, file_path_max_len, "%s/%s", path, ent->d_name);
				}
			}
		}
		rval = num;
	} while (0);

	if (dir != NULL) {
		closedir(dir);
	}

	return rval;
}

static int cv_env_init(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int rval = 0;
	int features = 0;

	do {
		features = EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;

		if (params->run_mode == RUN_MODE_LIVE) {
			features |= EA_ENV_ENABLE_IAV;
		}

		if (!params->disable_display) {
			if (params->run_mode == RUN_MODE_LIVE) {
				if (params->draw_mode == DRAW_MODE_VOUT) {
					features |= EA_ENV_ENABLE_OSD_VOUT;
				} else {
					features |= EA_ENV_ENABLE_OSD_STREAM;
				}
			}
		}

		RVAL_OK(ea_env_open(features));

		if (params->run_mode == RUN_MODE_FILE) {
			ea_utils_env_callbacks_register();
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			if (params->use_pyramid) {
				bytetrack_ctx->img_resource = ea_img_resource_new(EA_PYRAMID, (void *)(unsigned long)params->pyramid[0]); // chan_id
			} else {
				bytetrack_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
			}
		} else {
			bytetrack_ctx->img_resource = ea_img_resource_new(EA_JPEG_FOLDER, (void *)params->input_dir);
		}
		RVAL_ASSERT(bytetrack_ctx->img_resource != NULL);

		if (!params->disable_display) {
			if (params->run_mode == RUN_MODE_LIVE) {
				if (params->draw_mode == DRAW_MODE_VOUT) {
					bytetrack_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
				} else {
					bytetrack_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
				}
			} else {
				bytetrack_ctx->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_BBOX_TEXTBOX, (void *)params->output_dir);
			}
			RVAL_ASSERT(bytetrack_ctx->display != NULL);
		}

	} while(0);

	if (rval < 0) {
		if (bytetrack_ctx->display) {
			ea_display_free(bytetrack_ctx->display);
			bytetrack_ctx->display = NULL;
		}

		if (bytetrack_ctx->img_resource) {
			ea_img_resource_free(bytetrack_ctx->img_resource);
			bytetrack_ctx->img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	if (bytetrack_ctx->display) {
		ea_display_free(bytetrack_ctx->display);
		bytetrack_ctx->display = NULL;
	}

	if (bytetrack_ctx->img_resource) {
		ea_img_resource_free(bytetrack_ctx->img_resource);
		bytetrack_ctx->img_resource = NULL;
	}
	(void)params;
	ea_env_close();
}

static void clean_overtime_bbox(bytetrack_ctx_t *bytetrack_ctx)
{
	int i = 0;
	ibbox_result_t *ibbox_result = &bytetrack_ctx->ibbox_result;

	EA_LOG_NOTICE("Start to clean overtime_bbox\n");
	for (i = 0; i < MAX_VBBOX_NUM; i++) {
		if ((ibbox_result->bbox[i].used_flag == 1)
			&& (ea_gettime_us() - ibbox_result->bbox[i].time_us > MAX_OVERTIME_US)) {
			memset(&ibbox_result->bbox[i], 0, sizeof(bbox_t));
			bytetrack_ctx->used_num --;
		}
	}
}

static void crop_bbox(bytetrack_params_t *params, bbox_t *bbox)
{
	float w = 0.0f;
	float h = 0.0f;

	// crop
	w = (bbox->x_end - bbox->x_start) * params->mot_image_width;
	h = (bbox->y_end - bbox->y_start) * params->mot_image_height;

	if ((w / h) < params->crop_ratio) {
		h = (w / params->crop_ratio);
		bbox->y_end = bbox->y_start + (h / params->mot_image_height);
		CHECK_BBOX_VALUE(bbox->y_end);
	}

	EA_LOG_DEBUG("[crop:ID:%d] x_start:%f, x_end:%f, y_start:%f, y_end:%f\n",
		bbox->id, bbox->x_start, bbox->x_end, bbox->y_start, bbox->y_end);
}

static void expand_bbox(bytetrack_params_t *params, bbox_t *bbox)
{
	float w = 0.0f;
	float h = 0.0f;

	// expand
	w = bbox->x_end - bbox->x_start;
	h = bbox->y_end - bbox->y_start;

	bbox->x_start = bbox->x_start + w * params->ebbox_ratio.x_start;
	CHECK_BBOX_VALUE(bbox->x_start);

	bbox->x_end = bbox->x_end + w * params->ebbox_ratio.x_end;
	CHECK_BBOX_VALUE(bbox->x_end);

	bbox->y_start = bbox->y_start + h * params->ebbox_ratio.y_start;
	CHECK_BBOX_VALUE(bbox->y_start);

	bbox->y_end = bbox->y_end  + h * params->ebbox_ratio.y_end;
	CHECK_BBOX_VALUE(bbox->y_end);

	EA_LOG_DEBUG("[expand:ID:%d] x_start:%f, x_end:%f, y_start:%f, y_end:%f\n",
		bbox->id, bbox->x_start, bbox->x_end, bbox->y_start, bbox->y_end);
}

static int get_vbbox_by_iou(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int rval = 0;
	int i = 0;
	int j = 0;
	int track_id = 0;
	int unused_index = -1;
	int index = -1;
	mot_result_t *result = &bytetrack_ctx->mot_result;
	ibbox_result_t *ibbox_result = &bytetrack_ctx->ibbox_result;
	vbbox_result_t *vbbox_result = &bytetrack_ctx->vbbox_result;
	bbox_t bbox;
	float max_x;
	float max_y;
	float min_x;
	float min_y;
	float iou_width;
	float iou_height;
	float iou_area;
	float iou_ratio_old_base;
	float iou_ratio_new_base;
	float old_bbox_area;
	float new_bbox_area;

	do {
		if (bytetrack_ctx->used_num + result->valid_track_count >= MAX_VBBOX_NUM) {
			clean_overtime_bbox(bytetrack_ctx);

			if (bytetrack_ctx->used_num + result->valid_track_count >= MAX_VBBOX_NUM) {
				EA_LOG_ERROR("After clean, used_num[%d] + valid_track_count[%d] are still greater than MAX_VBBOX_NUM[%d]\n",
					bytetrack_ctx->used_num, result->valid_track_count, MAX_VBBOX_NUM);
				rval = EA_FAIL;
				break;
			}
		}

		if (result->valid_track_count > MAX_VBBOX_NUM) {
			EA_LOG_ERROR("%d objects are detected, please consider increasing MAX_VBBOX_NUM:%d to store them !\n",
				result->valid_track_count, MAX_VBBOX_NUM);
			rval = EA_FAIL;
			break;
		}

		memset(&bbox, 0, sizeof(bbox));
		memset(vbbox_result, 0, sizeof(vbbox_result_t));

		vbbox_result->num = result->valid_track_count;
		vbbox_result->dsp_pts = bytetrack_ctx->dsp_pts;

		// crop bbox(if W/H < crop_ratio)  --> Check IOU --> expand
		for (i = 0; i < result->valid_track_count; i ++) {
			EA_LOG_DEBUG("[org:ID:%d] x_start:%f, x_end:%f, y_start:%f, y_end:%f\n",
				result->tracks[i].track_id,
				result->tracks[i].x_start, result->tracks[i].x_end,
				result->tracks[i].y_start, result->tracks[i].y_end);

			track_id = result->tracks[i].track_id;

			bbox.id = result->tracks[i].track_id;
			bbox.x_start = result->tracks[i].x_start;
			bbox.x_end = result->tracks[i].x_end;
			bbox.y_start = result->tracks[i].y_start;
			bbox.y_end = result->tracks[i].y_end;

			// crop
			crop_bbox(params, &bbox);

			// get used and unused index
			index = -1;
			unused_index = -1;
			for (j = 0; j < MAX_VBBOX_NUM; j++) {
				if (ibbox_result->bbox[j].used_flag == 1 && ibbox_result->bbox[j].id == track_id) {
					index = j;
					break;
				}

				// Save the index of the first unused buffer
				if (ibbox_result->bbox[j].used_flag == 0 && unused_index == -1) {
					unused_index = j;
				}
			}

			// no free and no match
			if (-1 == unused_index && -1 == index) {
				EA_LOG_ERROR("All buffer[%d] are used !\n", MAX_VBBOX_NUM);
				rval = EA_FAIL;
				break;
			}

			if (index >= 0) {
				// IOU
				max_x = EA_MAX(bbox.x_start, ibbox_result->bbox[index].x_start);
				max_y = EA_MAX(bbox.y_start, ibbox_result->bbox[index].y_start);
				min_x = EA_MIN(bbox.x_end, ibbox_result->bbox[index].x_end);
				min_y = EA_MIN(bbox.y_end, ibbox_result->bbox[index].y_end);

				iou_width = ((min_x - max_x) > 0) ? (min_x - max_x) : 0;
				iou_height = ((min_y - max_y) > 0) ? (min_y - max_y) : 0;
				iou_area = iou_width * iou_height;

				old_bbox_area = \
					(ibbox_result->bbox[index].x_end - ibbox_result->bbox[index].x_start) * \
					(ibbox_result->bbox[index].y_end - ibbox_result->bbox[index].y_start);
				RVAL_ASSERT(old_bbox_area > 0);

				new_bbox_area = \
					(bbox.x_end - bbox.x_start) * \
					(bbox.y_end - bbox.y_start);
				RVAL_ASSERT(new_bbox_area > 0);

				iou_ratio_old_base = iou_area / old_bbox_area;
				iou_ratio_new_base = iou_area / new_bbox_area;

				// Stand --> sit down || Stand --> Spread arms || sit down --> Stand
				if ((iou_ratio_old_base < params->iou_threshold)
					|| (iou_ratio_new_base < params->iou_threshold)
					|| (bbox.y_start < ibbox_result->bbox[index].y_start)) {
					// expand
					expand_bbox(params, &bbox);

					ibbox_result->bbox[index].x_start = bbox.x_start;
					ibbox_result->bbox[index].x_end = bbox.x_end;
					ibbox_result->bbox[index].y_start = bbox.y_start;
					ibbox_result->bbox[index].y_end = bbox.y_end;
				}

				ibbox_result->bbox[index].time_us = ea_gettime_us();

				// update vbbox
				vbbox_result->bbox[i].id = track_id;
				vbbox_result->bbox[i].x_start = ibbox_result->bbox[index].x_start;
				vbbox_result->bbox[i].x_end = ibbox_result->bbox[index].x_end;
				vbbox_result->bbox[i].y_start = ibbox_result->bbox[index].y_start;
				vbbox_result->bbox[i].y_end = ibbox_result->bbox[index].y_end;
			}
			else {
				// expand
				expand_bbox(params, &bbox);

				ibbox_result->bbox[unused_index].x_start = bbox.x_start;
				ibbox_result->bbox[unused_index].x_end = bbox.x_end;
				ibbox_result->bbox[unused_index].y_start = bbox.y_start;
				ibbox_result->bbox[unused_index].y_end = bbox.y_end;

				ibbox_result->bbox[unused_index].used_flag = 1;
				ibbox_result->bbox[unused_index].id = track_id;
				ibbox_result->bbox[unused_index].time_us = ea_gettime_us();
				bytetrack_ctx->used_num ++;

				// update vbbox
				vbbox_result->bbox[i].id = track_id;
				vbbox_result->bbox[i].x_start = ibbox_result->bbox[unused_index].x_start;
				vbbox_result->bbox[i].x_end = ibbox_result->bbox[unused_index].x_end;
				vbbox_result->bbox[i].y_start = ibbox_result->bbox[unused_index].y_start;
				vbbox_result->bbox[i].y_end = ibbox_result->bbox[unused_index].y_end;
			}

			EA_LOG_DEBUG("[IOU:ID:%d] x_start:%f, x_end:%f, y_start:%f, y_end:%f\n",
				vbbox_result->bbox[i].id,
				vbbox_result->bbox[i].x_start, vbbox_result->bbox[i].x_end,
				vbbox_result->bbox[i].y_start, vbbox_result->bbox[i].y_end);
		}
	} while(0);

	return rval;
}

static void print_results_info(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int i = 0, j = 0, k = 0;
	vbbox_result_t *vbbox_result = &bytetrack_ctx->vbbox_result;

	printf("==================================================================================\n");

	printf("[bytetrack_backbone] det_count: %d\n", bytetrack_ctx->backbone_result.valid_det_count);
	for (i = 0; i < bytetrack_ctx->backbone_result.valid_det_count; i++) {
		printf("[bytetrack_backbone] det_count:%d, "
			"det[%d]_[score:%f, id:%d, x_start:%f, x_end:%f, y_start:%f, y_end:%f]\n",
			bytetrack_ctx->backbone_result.valid_det_count,
			i, bytetrack_ctx->backbone_result.detections[i].score,
			bytetrack_ctx->backbone_result.detections[i].id,
			bytetrack_ctx->backbone_result.detections[i].x_start,
			bytetrack_ctx->backbone_result.detections[i].x_end,
			bytetrack_ctx->backbone_result.detections[i].y_start,
			bytetrack_ctx->backbone_result.detections[i].y_end);
	}
	printf("\n");

	printf("[mot_result] valid_track_count: %d\n", bytetrack_ctx->mot_result.valid_track_count);
	for (i = 0; i < bytetrack_ctx->mot_result.valid_track_count; i++) {
		printf("[mot_result] valid_track_count:%d, id:%d, x_start:%f, x_end:%f, y_start:%f, y_end:%f\n",
			bytetrack_ctx->mot_result.valid_track_count,
			bytetrack_ctx->mot_result.tracks[i].track_id,
			bytetrack_ctx->mot_result.tracks[i].x_start, bytetrack_ctx->mot_result.tracks[i].x_end,
			bytetrack_ctx->mot_result.tracks[i].y_start, bytetrack_ctx->mot_result.tracks[i].y_end);
	}
	printf("\n");

	printf("[vbbox result]enable draw_vbbox: %d, num: %d \n", params->draw_vbbox, vbbox_result->num);
	for (i = 0; i < vbbox_result->num; i++) {
		printf("[pts:%u, num:%d, id:%d], x_start:%f, x_end:%f, y_start:%f, y_end:%f\n",
			vbbox_result->dsp_pts,
			vbbox_result->num, vbbox_result->bbox[i].id,
			vbbox_result->bbox[i].x_start, vbbox_result->bbox[i].x_end,
			vbbox_result->bbox[i].y_start, vbbox_result->bbox[i].y_end);
	}
	printf("\n");

	if (params->enable_fd) {
		printf("[fd_result]:\n");
		for (i = 0; i < vbbox_result->num; i++) {
			printf("vbbox_id: %d, fd num: %d \n", bytetrack_ctx->vbbox_result.bbox[i].id,
				vbbox_result->bbox[i].retinaface_result.valid_det_count);
			for (j = 0; j < vbbox_result->bbox[i].retinaface_result.valid_det_count; j++) {
				printf("\t (x_start:%f, y_start:%f, x_end:%f, y_end:%f, score:%f)\n",
					vbbox_result->bbox[i].retinaface_result.detections[j].x_start,
					vbbox_result->bbox[i].retinaface_result.detections[j].y_start,
					vbbox_result->bbox[i].retinaface_result.detections[j].x_end,
					vbbox_result->bbox[i].retinaface_result.detections[j].y_end,
					vbbox_result->bbox[i].retinaface_result.detections[j].score);

				printf("\t\t landmarks: ");
				for (k = 0; k < 5; k++) {
					printf(" (%f, %f), ",
						vbbox_result->bbox[i].retinaface_result.detections[j].landmarks[k][0],
						vbbox_result->bbox[i].retinaface_result.detections[j].landmarks[k][1]);
				}
				printf("\n");
			}
		}
		printf("\n");
	}
}

static int get_vbbox(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int rval = 0;
	int i = 0;
	unsigned long get_vbbox_time = 0;
	vbbox_result_t *vbbox_result = &bytetrack_ctx->vbbox_result;
	memset(vbbox_result, 0, sizeof(vbbox_result_t));

	do {
		get_vbbox_time = ea_gettime_us();
		if (params->draw_vbbox) {
			RVAL_OK(get_vbbox_by_iou(bytetrack_ctx, params));
		} else {
			vbbox_result->num = bytetrack_ctx->mot_result.valid_track_count;
			for (i = 0; i < bytetrack_ctx->mot_result.valid_track_count; i++) {
				vbbox_result->bbox[i].id = bytetrack_ctx->mot_result.tracks[i].track_id;
				vbbox_result->bbox[i].x_start = bytetrack_ctx->mot_result.tracks[i].x_start;
				vbbox_result->bbox[i].y_start = bytetrack_ctx->mot_result.tracks[i].y_start;
				vbbox_result->bbox[i].x_end = bytetrack_ctx->mot_result.tracks[i].x_end;
				vbbox_result->bbox[i].y_end = bytetrack_ctx->mot_result.tracks[i].y_end;
			}
		}
		EA_LOG_DEBUG("get_vbbox time: %ld us\n", ea_gettime_us() - get_vbbox_time);

		EA_LOG_NOTICE("vbbox: %d\n", vbbox_result->num);
	} while (0);

	return rval;
}

static int draw_result(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params,
	const ea_tensor_t *tensor, uint32_t dsp_pts)
{
	int rval = 0;
	char text[MAX_LABEL_LEN];
	int i = 0;
	int j = 0;
	int k = 0;
	vbbox_result_t *vbbox_result = &bytetrack_ctx->vbbox_result;

	do {
		memset(text, 0, MAX_LABEL_LEN);
		ea_display_obj_params(bytetrack_ctx->display)->obj_win_w = 1.0f;
		ea_display_obj_params(bytetrack_ctx->display)->obj_win_h = 1.0f;
		ea_display_obj_params(bytetrack_ctx->display)->border_thickness = 2;
		ea_display_obj_params(bytetrack_ctx->display)->font_size = 15;
		ea_display_obj_params(bytetrack_ctx->display)->text_color = EA_16_COLORS_WHITE;

		for (i = 0; i < bytetrack_ctx->vbbox_result.num; i++) {
			// FD result
			if (params->enable_fd) {
				for (j = 0; j < vbbox_result->bbox[i].retinaface_result.valid_det_count; j++) {
					snprintf(text, MAX_LABEL_LEN, "score:%.2f, dis:%.2f",
						vbbox_result->bbox[i].retinaface_result.detections[j].score,
						vbbox_result->bbox[i].center_deviation[j]);

					ea_display_obj_params(bytetrack_ctx->display)->box_color = EA_16_COLORS_YELLOW;

					ea_display_set_bbox(bytetrack_ctx->display, text,
						vbbox_result->bbox[i].retinaface_result.detections[j].x_start,
						vbbox_result->bbox[i].retinaface_result.detections[j].y_start,
						vbbox_result->bbox[i].retinaface_result.detections[j].x_end
						- vbbox_result->bbox[i].retinaface_result.detections[j].x_start,
						vbbox_result->bbox[i].retinaface_result.detections[j].y_end
						- vbbox_result->bbox[i].retinaface_result.detections[j].y_start);

					// landmark (left eye, right eye, nose, mouth left, mouth right)
					ea_display_obj_params(bytetrack_ctx->display)->box_color = EA_16_COLORS_BLUE;
					ea_display_obj_params(bytetrack_ctx->display)->border_thickness = -1;
					EA_LOG_DEBUG("ID:%d, landmark: ", bytetrack_ctx->vbbox_result.bbox[i].id);
					for (k = 0; k < 5; k++) {
						ea_display_set_bbox(bytetrack_ctx->display, NULL,
							vbbox_result->bbox[i].retinaface_result.detections[j].landmarks[k][0]
							- (1 / ea_display_obj_params(bytetrack_ctx->display)->dis_win_w),
							vbbox_result->bbox[i].retinaface_result.detections[j].landmarks[k][1]
							- (1 / ea_display_obj_params(bytetrack_ctx->display)->dis_win_h),
							3 / ea_display_obj_params(bytetrack_ctx->display)->dis_win_w,
							3 / ea_display_obj_params(bytetrack_ctx->display)->dis_win_h);
						EA_LOG_DEBUG(" [%f %f], ",
							vbbox_result->bbox[i].retinaface_result.detections[j].landmarks[k][0],
							vbbox_result->bbox[i].retinaface_result.detections[j].landmarks[k][1]);
					}
					ea_display_obj_params(bytetrack_ctx->display)->border_thickness = 2;
					EA_LOG_DEBUG("\n");
				}
			}

			// vbbox
			snprintf(text, MAX_LABEL_LEN, "%d", bytetrack_ctx->vbbox_result.bbox[i].id);

			ea_display_obj_params(bytetrack_ctx->display)->box_color = \
				(ea_16_colors_t)(bytetrack_ctx->vbbox_result.bbox[i].id % EA_16_COLORS_MAX_NUM);

			ea_display_set_textbox(bytetrack_ctx->display, text,
				bytetrack_ctx->vbbox_result.bbox[i].x_start, bytetrack_ctx->vbbox_result.bbox[i].y_start,
				bytetrack_ctx->vbbox_result.bbox[i].x_end - bytetrack_ctx->vbbox_result.bbox[i].x_start,
				bytetrack_ctx->vbbox_result.bbox[i].y_end - bytetrack_ctx->vbbox_result.bbox[i].y_start);
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			ea_display_refresh(bytetrack_ctx->display, (void *)(unsigned long)dsp_pts);
		} else {
			ea_display_refresh(bytetrack_ctx->display, (void *)tensor/*tensor*/);
		}
	} while (0);

	return rval;
}

static void save_result(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int i = 0, j = 0;

	fprintf(bytetrack_ctx->result_file, "The vbbox_result count is %d, enable draw_vbbox:%d \n",
		bytetrack_ctx->vbbox_result.num, params->draw_vbbox);

	if (bytetrack_ctx->vbbox_result.num > 0) {
		for (i = 0; i < bytetrack_ctx->vbbox_result.num; i++) {
			fprintf(bytetrack_ctx->result_file, "[ByteTrack] x_start:%f, y_start:%f, x_end:%f, y_end:%f id:%d\n",
				bytetrack_ctx->vbbox_result.bbox[i].x_start,
				bytetrack_ctx->vbbox_result.bbox[i].y_start,
				bytetrack_ctx->vbbox_result.bbox[i].x_end,
				bytetrack_ctx->vbbox_result.bbox[i].y_end,
				bytetrack_ctx->vbbox_result.bbox[i].id);

			// FD
			if (params->enable_fd) {
				fprintf(bytetrack_ctx->result_file, "   [FD] num:%d\n",
					bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.valid_det_count);
				for (j = 0; j < bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.valid_det_count; j++) {
					fprintf(bytetrack_ctx->result_file,
						"     score:%f, distance:%f, (x_start:%f, y_start:%f, x_end:%f, y_end:%f)\n",
						bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].score,
						bytetrack_ctx->vbbox_result.bbox[i].center_deviation[j],
						bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].x_start,
						bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].y_start,
						bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].x_end,
						bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].y_end);
				}
			}
		}

		fprintf(bytetrack_ctx->result_file, "\n");
	}
}

static int print_result(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int rval = EA_SUCCESS;
	int i = 0, j = 0;

	do {
		if (bytetrack_ctx->vbbox_result.num >= 0) {
			printf("\n===========================================================================\n");

			printf("vbbox_result count is %d, enable draw_vbbox: %d \n", bytetrack_ctx->vbbox_result.num, params->draw_vbbox);
			for (i = 0; i < bytetrack_ctx->vbbox_result.num; i++) {
				printf("[ByteTrack] x_start:%f, y_start:%f, x_end:%f, y_end:%f, track_id:%d\n",
					bytetrack_ctx->vbbox_result.bbox[i].x_start,
					bytetrack_ctx->vbbox_result.bbox[i].y_start,
					bytetrack_ctx->vbbox_result.bbox[i].x_end,
					bytetrack_ctx->vbbox_result.bbox[i].y_end,
					bytetrack_ctx->vbbox_result.bbox[i].id);

				// FD
				if (params->enable_fd) {
					printf("   [FD] num:%d\n", bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.valid_det_count);
					for (j = 0; j < bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.valid_det_count; j++) {
						printf("     score:%f, distance:%f, (x_start:%f, y_start:%f, x_end:%f, y_end:%f)\n",
							bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].score,
							bytetrack_ctx->vbbox_result.bbox[i].center_deviation[j],
							bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].x_start,
							bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].y_start,
							bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].x_end,
							bytetrack_ctx->vbbox_result.bbox[i].retinaface_result.detections[j].y_end);
					}
				}
			}
			printf("===========================================================================\n");
		} else {
			EA_LOG_ERROR("vbbox_result count[%d] is wrong\n", bytetrack_ctx->vbbox_result.num);
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

static float calc_center_deviation(float (*landmarks)[2])
{
	float nose = 0.0f;
	float eye_center = 0.0f, eye_half_len = 0.0f;
	float mouth_center = 0.0f, mouth_half_len = 0.0f;
	float center_deviation = 0.0f, eye_deviation = 0.0f, mouth_deviation = 0.0f;

	// left eye, right eye, nose, mouth left, mouth right.
	// For the x direction, the deviation of the nose from the center of the eyes and mouth
	nose = landmarks[2][0];
	eye_center = (landmarks[0][0] + landmarks[1][0]) / 2;
	eye_half_len = (abs(landmarks[0][0] - landmarks[1][0])) / 2;
	mouth_center = (landmarks[3][0] + landmarks[4][0]) / 2;
	mouth_half_len = (abs(landmarks[3][0] - landmarks[4][0])) / 2;

	eye_deviation = EA_MIN(abs(nose - eye_center) / eye_half_len, 1.0f);
	mouth_deviation = EA_MIN(abs(nose - mouth_center) / mouth_half_len, 1.0f);
	center_deviation =  (eye_deviation + mouth_deviation) / 2;

	return center_deviation;
}

static int bytetrack_init(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int rval = 0;
	int num = 0;
	char result_path[MAX_PATH_STRLEN];
	char model_path[MAX_PATH_STRLEN + 256]; // max input_dir is MAX_PATH_STRLEN, max ent->d_name is 255, and "/"
	bytetrack_backbone_params_t backbone_params;
	mot_params_t mot_params;
	retinaface_params_t retinaface_params;
	char retinaface_model_path[MAX_PATH_STRLEN];

	do {
		RVAL_OK(cv_env_init(bytetrack_ctx, params));

		// bytetrack backbone
		memset(model_path, 0, MAX_PATH_STRLEN);  // absolute path
		num = find_matched_file(params->input_dir, BYTETRACK_MODEL_NAME_PREFIX, model_path, sizeof(model_path));
		if (num != 1) {
			EA_LOG_ERROR("Find [%d]bytetrack model[%s*.bin] in [%s] ! \n", num, BYTETRACK_MODEL_NAME_PREFIX, params->input_dir);
			rval = -1;
			break;
		}
		EA_LOG_NOTICE("The bytetrack model path is: [%s]\n", model_path);

		memset(&backbone_params, 0, sizeof(bytetrack_backbone_params_t));
		backbone_params.log_level = params->log_level;
		backbone_params.model_path = model_path;
		backbone_params.input_name = params->input_node;
		backbone_params.output_name = params->output_node;
		backbone_params.conf_threshold = params->det_threshold;
		backbone_params.nms_threshold = params->nms_threshold;
		backbone_params.class_agnostic = params->class_agnostic;
		RVAL_OK(bytetrack_backbone_init(&bytetrack_ctx->backbone, &backbone_params));

		// MOT
		memset(&mot_params, 0, sizeof(mot_params_t));
		mot_params.log_level = params->log_level;
		mot_params.measure_time = params->measure_time;
		mot_params.image_width = params->mot_image_width;
		mot_params.image_height = params->mot_image_height;
		mot_params.embedding_reliable_use_iou = params->embedding_reliable_use_iou;
		mot_params.embedding_reliable_distance = params->embedding_reliable_distance;
		mot_params.embedding_cosine_distance = params->embedding_cosine_distance;
		mot_params.overlap_reliable_use_iou = params->overlap_reliable_use_iou;
		mot_params.overlap_reliable_distance = params->overlap_reliable_distance;
		mot_params.overlap_iou_distance = params->overlap_iou_distance;
		mot_params.confirming_use_iou = params->confirming_use_iou;
		mot_params.confirming_distance = params->confirming_distance;
		mot_params.duplicate_iou_distance = params->duplicate_iou_distance;
		mot_params.max_lost_age = params->max_lost_age;
		mot_params.fuse_lambda = params->fuse_lambda;
		mot_params.use_match_priority = params->use_match_priority;
		mot_params.merge_match_priority = params->merge_match_priority;
		mot_params.match_priority_thresh = params->match_priority_thresh;
		mot_params.dt = params->delta_time;
		mot_params.use_smooth_feature = params->use_smooth_feature;
		mot_params.feature_buffer_size = params->feature_buffer_size;
		mot_params.smooth_alpha = params->smooth_alpha;
		mot_params.tentative_thresh = params->tentative_thresh;
		mot_params.verbose = params->mot_verbose;
		EA_LOG_NOTICE("MOT: image_width:%d, image_height:%d\n", mot_params.image_width, mot_params.image_height);
		RVAL_OK(mot_init(&bytetrack_ctx->mot, &mot_params));

		// For FD
		if (params->enable_fd) {
			memset(&retinaface_params, 0, sizeof(retinaface_params_t));
			memset(retinaface_model_path, 0, MAX_PATH_STRLEN);

			retinaface_params.log_level = params->log_level;
			snprintf(retinaface_model_path, sizeof(retinaface_model_path), "%s", params->input_dir);
			strncat(retinaface_model_path, RETINAFACE_MODEL_FILE_NAME, MAX_PATH_STRLEN - strlen(retinaface_model_path) - 1);
			EA_LOG_NOTICE("The retinaface model path is: [%s]\n", retinaface_model_path);
			retinaface_params.model_path = retinaface_model_path;
			retinaface_params.input_name = RETINAFACE_INPUT_NAME;
			retinaface_params.prob_s8 = RETINAFACE_CLS_PROB_STRIDE8_NAME;
			retinaface_params.bbox_s8 = RETINAFACE_BBOX_PRED_STRIDE8_NAME;
			retinaface_params.landmark_s8 = RETINAFACE_LANDMARK_PRED_STRIDE8_NAME;
			retinaface_params.prob_s16 = RETINAFACE_CLS_PROB_STRIDE16_NAME;
			retinaface_params.bbox_s16 = RETINAFACE_BBOX_PRED_STRIDE16_NAME;
			retinaface_params.landmark_s16 = RETINAFACE_LANDMARK_PRED_STRIDE16_NAME;
			retinaface_params.prob_s32 = RETINAFACE_CLS_PROB_STRIDE32_NAME;
			retinaface_params.bbox_s32 = RETINAFACE_BBOX_PRED_STRIDE32_NAME;
			retinaface_params.landmark_s32 = RETINAFACE_LANDMARK_PRED_STRIDE32_NAME;

			retinaface_params.conf_threshold = params->retinaface_conf_threshold;
			retinaface_params.nms_threshold = 0.4;
			RVAL_OK(retinaface_init(&bytetrack_ctx->retinaface, &retinaface_params));
		}

		if (params->run_mode == RUN_MODE_FILE) {
			memset(result_path, 0, sizeof(result_path));
			snprintf(result_path, sizeof(result_path), "%s", params->output_dir);
			strncat(result_path, BYTETRACK_DET_RESULT_FILE_NAME, MAX_PATH_STRLEN - strlen(result_path) - 1);
			bytetrack_ctx->result_file = fopen(result_path, "w");
			if (bytetrack_ctx->result_file == NULL) {
				EA_LOG_ERROR("fopen() failed on %s\n", result_path);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static void bytetrack_deinit(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	if (bytetrack_ctx->result_file) {
		fclose(bytetrack_ctx->result_file);
	}

	if (params->enable_fd) {
		retinaface_deinit(&bytetrack_ctx->retinaface);
	}
	mot_deinit(&bytetrack_ctx->mot);
	bytetrack_backbone_deinit(&bytetrack_ctx->backbone);
	cv_env_deinit(bytetrack_ctx, params);

	EA_LOG_NOTICE("bytetrack_deinit\n");
}

static int start_run_fd(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int rval = EA_SUCCESS;
	int i = 0;
	int j = 0;
	int k = 0;
	int img_w = 0;
	int img_h = 0;
	int roi_x = 0;
	int roi_y = 0;
	int roi_w = 0;
	int roi_h = 0;
	float w = 0.0f;
	float h = 0.0f;
	size_t shape[4];
	ea_tensor_t *rgb_tensor = NULL;
	ea_tensor_t *retinaface_input_tensor = NULL;
	ea_roi_t fd_input_roi;
	retinaface_result_t *retinaface_result = NULL;
	unsigned long start_time = 0;

	do {
		RVAL_ASSERT(bytetrack_ctx->img_tensor != NULL);
		img_w = ea_tensor_shape(bytetrack_ctx->img_tensor)[3];
		img_h = ea_tensor_shape(bytetrack_ctx->img_tensor)[2];

		// convert org_image to rgb
		shape[0] = 1;
		shape[1] = 3;
		shape[2] = ea_tensor_shape(bytetrack_ctx->img_tensor)[2];
		shape[3] = ea_tensor_shape(bytetrack_ctx->img_tensor)[3];
		rgb_tensor = ea_tensor_new(EA_U8, shape, 0);
		if (params->run_mode == RUN_MODE_LIVE) {
			RVAL_OK(ea_cvt_color_resize(bytetrack_ctx->img_tensor, rgb_tensor, EA_COLOR_YUV2RGB_NV12, EA_VP));
		} else {
			RVAL_OK(ea_cvt_color_resize(bytetrack_ctx->img_tensor, rgb_tensor, EA_COLOR_BGR2RGB, EA_VP));
		}

		RVAL_ASSERT(bytetrack_ctx->vbbox_result.num >= 0);
		for (i = 0; i < bytetrack_ctx->vbbox_result.num; i++) {
			roi_x = bytetrack_ctx->vbbox_result.bbox[i].x_start * img_w;
			roi_y = bytetrack_ctx->vbbox_result.bbox[i].y_start * img_h;
			roi_w = (bytetrack_ctx->vbbox_result.bbox[i].x_end - bytetrack_ctx->vbbox_result.bbox[i].x_start) * img_w;
			roi_h = (bytetrack_ctx->vbbox_result.bbox[i].y_end - bytetrack_ctx->vbbox_result.bbox[i].y_start) * img_h;
			EA_LOG_DEBUG("roi_x:%d, roi_y:%d, roi_w:%d, roi_h:%d\n", roi_x, roi_y, roi_w, roi_h);

			// Start FD
			// Note: Set roi_w x roi_w as input
			memset(&fd_input_roi, 0, sizeof(ea_roi_t));
			fd_input_roi.x = roi_x;    // roi_w x roi_h as input
			fd_input_roi.y = roi_y;
			fd_input_roi.w = roi_w;
			fd_input_roi.h = roi_h;

			retinaface_input_tensor = retinaface_input(&bytetrack_ctx->retinaface);
			RVAL_OK(ea_crop_resize(&rgb_tensor, 1, &retinaface_input_tensor, 1, &fd_input_roi,
				EA_TENSOR_COLOR_MODE_RGB, EA_VP));

			retinaface_result = &bytetrack_ctx->vbbox_result.bbox[i].retinaface_result;
			memset(retinaface_result, 0, sizeof(retinaface_result_t));
			memset(bytetrack_ctx->vbbox_result.bbox[i].center_deviation, 0, sizeof(float) * RETINAFACE_MAX_OUT_NUM);

			if (params->measure_time) {
				start_time = ea_gettime_us();
			}

			RVAL_OK(retinaface_vp_forward(&bytetrack_ctx->retinaface));
			RVAL_OK(retinaface_arm_post_process(&bytetrack_ctx->retinaface, retinaface_result));

			if (params->measure_time) {
				EA_LOG_NOTICE("\t obj_id: %d, fd num: %d, time: %10ld us \n",
					bytetrack_ctx->vbbox_result.bbox[i].id, retinaface_result->valid_det_count,
					ea_gettime_us() - start_time);
			}
			// End FD

			// Convert to the original coordinates
			for (j = 0; j < retinaface_result->valid_det_count; j++) {
				retinaface_result->detections[j].x_start =
					(retinaface_result->detections[j].x_start * fd_input_roi.w + roi_x) / img_w;
				retinaface_result->detections[j].y_start =
					(retinaface_result->detections[j].y_start * fd_input_roi.h + roi_y) / img_h;
				retinaface_result->detections[j].x_end =
					(retinaface_result->detections[j].x_end * fd_input_roi.w + roi_x) / img_w;
				retinaface_result->detections[j].y_end =
					(retinaface_result->detections[j].y_end * fd_input_roi.h + roi_y) / img_h;

				// Expand FD result
				w = retinaface_result->detections[j].x_end - retinaface_result->detections[j].x_start;
				h = retinaface_result->detections[j].y_end - retinaface_result->detections[j].y_start;
				retinaface_result->detections[j].x_start =
					retinaface_result->detections[j].x_start + w * params->fd_bbox_ratio.x_start;
				CHECK_BBOX_VALUE(retinaface_result->detections[j].x_start);
				retinaface_result->detections[j].x_end =
					retinaface_result->detections[j].x_end + w * params->fd_bbox_ratio.x_end;
				CHECK_BBOX_VALUE(retinaface_result->detections[j].x_end);
				retinaface_result->detections[j].y_start =
					retinaface_result->detections[j].y_start + h * params->fd_bbox_ratio.y_start;
				CHECK_BBOX_VALUE(retinaface_result->detections[j].y_start);
				retinaface_result->detections[j].y_end =
					retinaface_result->detections[j].y_end + h * params->fd_bbox_ratio.y_end;
				CHECK_BBOX_VALUE(retinaface_result->detections[j].y_end);

				// left eye, right eye, nose, mouth left, mouth right
				for (k = 0; k < 5; k++) {
					retinaface_result->detections[j].landmarks[k][0] =
						(retinaface_result->detections[j].landmarks[k][0] * fd_input_roi.w + roi_x) / img_w;
					retinaface_result->detections[j].landmarks[k][1] =
						(retinaface_result->detections[j].landmarks[k][1] * fd_input_roi.h + roi_y) / img_h;
				}

				// save center_deviation
				bytetrack_ctx->vbbox_result.bbox[i].center_deviation[j] =
					calc_center_deviation(retinaface_result->detections[j].landmarks);
				if (params->measure_time) {
					EA_LOG_NOTICE("\t     score: %f, center_deviation: %f\n",
						retinaface_result->detections[j].score,
						bytetrack_ctx->vbbox_result.bbox[i].center_deviation[j]);
				}
			}
		}

		RVAL_BREAK();
	} while (0);

	if (rgb_tensor) {
		ea_tensor_free(rgb_tensor);
	}

	return rval;
}

static int bytetrack_run_loop(bytetrack_ctx_t *bytetrack_ctx, bytetrack_params_t *params)
{
	int rval = 0;
	int i;
	mot_input_t mot_input;
	ea_img_resource_data_t data;
	ea_tensor_t *input = NULL;

	unsigned long start_time = 0;
	unsigned long mot_start_time = 0;
	unsigned long draw_start_time = 0;
	unsigned long loop_time = 0;

	do {
		memset(&data, 0, sizeof(ea_img_resource_data_t));
		RVAL_OK(ea_img_resource_hold_data(bytetrack_ctx->img_resource, &data));

		if (params->measure_time) {
			start_time = ea_gettime_us();
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			if (params->use_pyramid) {
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[params->pyramid[1]], bytetrack_backbone_input(&bytetrack_ctx->backbone), EA_COLOR_YUV2RGB_NV12, EA_VP));
			} else {
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], bytetrack_backbone_input(&bytetrack_ctx->backbone), EA_COLOR_YUV2RGB_NV12, EA_VP));
			}
		} else {
			if (data.tensor_group == NULL) {
				EA_LOG_NOTICE("All files are handled\n");
				break;
			}

			input = bytetrack_backbone_input(&bytetrack_ctx->backbone);
			RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], input, EA_COLOR_BGR2RGB, EA_VP));
		}

		if (params->use_pyramid) {
			bytetrack_ctx->img_tensor = data.tensor_group[params->pyramid[1]];
		} else {
			bytetrack_ctx->img_tensor = data.tensor_group[0];
		}
		bytetrack_ctx->dsp_pts = data.dsp_pts;

#if 0 //save image data in tensor to JPEG file for debug
		ea_utils_env_callbacks_register();
		RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[params->pyramid[1]], EA_TENSOR_COLOR_MODE_YUV_NV12, "/root/src.jpg"));
		RVAL_OK(ea_tensor_to_jpeg(bytetrack_backbone_input(&bytetrack_ctx->backbone), EA_TENSOR_COLOR_MODE_RGB, "/root/input.jpg"));
#endif
		RVAL_OK(bytetrack_backbone_vp_forward(&bytetrack_ctx->backbone));
		RVAL_OK(bytetrack_backbone_arm_post_process(&bytetrack_ctx->backbone, &bytetrack_ctx->backbone_result));

		if (params->measure_time) {
			mot_start_time = ea_gettime_us();
			EA_LOG_NOTICE("backbone: %10ld us\n", ea_gettime_us() - start_time);
		}

		memset(&mot_input, 0, sizeof(mot_input_t));
		mot_input.valid_det_count = bytetrack_ctx->backbone_result.valid_det_count;
		for (i = 0; i < bytetrack_ctx->backbone_result.valid_det_count; i++) {
			EA_LOG_DEBUG("bytetrack_backbone det_count:%d, det[%d]_score:%f\n", bytetrack_ctx->backbone_result.valid_det_count,
				i, bytetrack_ctx->backbone_result.detections[i].score);

			RVAL_ASSERT(bytetrack_ctx->backbone_result.detections[i].id == 0); // only person
			mot_input.detections[i].class_id = bytetrack_ctx->backbone_result.detections[i].id;
			mot_input.detections[i].score = bytetrack_ctx->backbone_result.detections[i].score;
			mot_input.detections[i].x_start = bytetrack_ctx->backbone_result.detections[i].x_start;
			mot_input.detections[i].x_end = bytetrack_ctx->backbone_result.detections[i].x_end;
			mot_input.detections[i].y_start = bytetrack_ctx->backbone_result.detections[i].y_start;
			mot_input.detections[i].y_end = bytetrack_ctx->backbone_result.detections[i].y_end;
			//memcpy(mot_input.detections[i].reid, bytetrack_ctx->backbone_result.detections[i].reid, sizeof(mot_input.detections[i]));
			// Just for demo
			mot_input.detections[i].reid[0] = 1;
#if 0 // for debug use
			FILE *f = fopen("/sdcard/mmcblk1/fairmot/out/reid.bin", "w");
			fwrite(mot_input.detections[i].reid, sizeof(float), MOT_REID_DIM, f);
			fclose(f);
#endif
		}

		RVAL_OK(mot_process(&bytetrack_ctx->mot, &mot_input, &bytetrack_ctx->mot_result));

		if (params->measure_time) {
			EA_LOG_NOTICE("mot: %10ld us\n", ea_gettime_us() - mot_start_time);
		}

		// get vbbox, it is mot_result if disable draw_vbbox
		RVAL_OK(get_vbbox(bytetrack_ctx, params));

		// For FD
		if (params->enable_fd) {
			RVAL_OK(start_run_fd(bytetrack_ctx, params));
		}

		// for debug
		if (params->enable_debug) {
			print_results_info(bytetrack_ctx, params);
		}

		if (!params->disable_display) {
			if (params->measure_time) {
				draw_start_time = ea_gettime_us();
			}

			if (params->use_pyramid) {
				RVAL_OK(draw_result(bytetrack_ctx, params, data.tensor_group[params->pyramid[1]], bytetrack_ctx->dsp_pts));
			} else {
				RVAL_OK(draw_result(bytetrack_ctx, params, data.tensor_group[0], bytetrack_ctx->dsp_pts));
			}

			if (params->measure_time) {
				EA_LOG_NOTICE("draw_time: %10ld us\n", ea_gettime_us() - draw_start_time);
			}
		}

		if (params->run_mode == RUN_MODE_FILE) {
			print_result(bytetrack_ctx, params);
			save_result(bytetrack_ctx, params);
		}

		// measure_time
		bytetrack_ctx->loop_count ++;
		if (params->measure_time) {
			loop_time = ea_gettime_us() - start_time;
			EA_LOG_NOTICE("+++ loop time: %10ld us, dsp_pts: %u, loop_count: %d\n\n",
				loop_time, bytetrack_ctx->dsp_pts, bytetrack_ctx->loop_count);
		}

		ea_img_resource_drop_data(bytetrack_ctx->img_resource, &data);
	} while (bytetrack_ctx->sig_flag == 0);

	EA_LOG_NOTICE("ByteTrack stops after %d loops\n", bytetrack_ctx->loop_count);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	bytetrack_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;
	bytetrack_params_t params;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&bytetrack_ctx, 0, sizeof(bytetrack_ctx_t));
	memset(&params, 0, sizeof(bytetrack_params_t));

	do {
		rval = init_param(argc, argv, &params);
		if (rval < 0) {
			break;
		}

		RVAL_OK(bytetrack_init(&bytetrack_ctx, &params));
		RVAL_OK(bytetrack_run_loop(&bytetrack_ctx, &params));
	} while (0);

	bytetrack_deinit(&bytetrack_ctx, &params);

	return rval;
}

