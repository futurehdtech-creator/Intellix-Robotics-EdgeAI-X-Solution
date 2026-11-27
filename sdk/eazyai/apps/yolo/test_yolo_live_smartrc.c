/*******************************************************************************
 * test_yolo_live_smartrc.c
 *
 * History:
 *  2023/03/13  - [Yingjie Xue] created
 *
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <getopt.h>
#include <sys/wait.h>

#include <eazyai.h>
#include "yolo.h"
#include "lib_smartrc_client_api.h"

#define MAX_PATH_STRLEN            (256)
#define MAX_NAME_STRLEN            (256)
#define HIGH_RESOLUTION_BEGIN      (800)
#define MAX_STREAM_MAP_NUM         (13)
#define MAX_SRC_CLASS_IDX_NUMBER   (4)

#define YOLOV3_FASTEST_XL_SEND_MSG          (14)   //Yolov3 fastest_xl person label
#define YOLOV3_FASTEST_XL_INPUT_NAME        "data"
#define YOLOV3_FASTEST_XL_FEATURE_MAP_8     "layer115-conv"   // for small objects
#define YOLOV3_FASTEST_XL_FEATURE_MAP_16    "layer125-conv"   // for big objects

#define NO_ARG 0
#define HAS_ARG 1

enum {
	DRAW_MODE_VOUT = 0,
	DRAW_MODE_STREAM,
};

enum {
	ENABLE_TINY_YOLOV3 = 0,
	ENABLE_YOLOV3,
	ENABLE_YOLOV5,
};

typedef struct live_params_s {
	char model_path[MAX_PATH_STRLEN];
	char label_path[MAX_PATH_STRLEN];
	char input_name[MAX_NAME_STRLEN];
	char output_name[YOLO_FEATURE_MAP_NUM][MAX_NAME_STRLEN];
	char anchor_path[MAX_PATH_STRLEN];
	int32_t src_class_idx[MAX_SRC_CLASS_IDX_NUMBER];

	int output_number;
	uint32_t width;
	uint32_t height;
	float conf_threshold;
	float nms_threshold;
	uint32_t top_k;
	uint32_t use_multi_cls;
	uint32_t use_exp;
	int32_t class_num;
	uint32_t canvas_id;
	uint32_t stream_map;
	int class_idx_number;
	int yolo_type;
	int log_level;
	int rgb_type;
	int stream_id;
	int enable_draw;
	int draw_mode;
	int enable_debug;
} live_params_t;

typedef struct live_ctx_s {
	yolo_ctx_t *yolo_ctx;
	yolo_result_t net_result;
	ea_img_resource_t *img_resource;
	ea_display_t *display;
	int sig_flag;
	uint32_t dsp_pts;
} live_ctx_t;

enum numeric_short_options {
	INPUT = 0,
	OUTPUT,
	IMAGE_WIDTH,
	IMAGE_HEIGHT,
	DRAW_MODE,
	STREAM_ID,
	TOP_K,
	USE_MULTI_CLS,
	DISABLE_EXP,
};

EA_LOG_DEFINE_LOCAL_IN_FILE(EA_LOG_LEVEL_NOTICE);

static live_ctx_t live_ctx;
static int client_id = -1;

static struct option long_options[] = {
	{"cavalry-bin", HAS_ARG, 0, 'b'},
	{"in", HAS_ARG, 0, INPUT},
	{"out", HAS_ARG, 0, OUTPUT},
	{"canvas_id", HAS_ARG, 0, 'i'},
	{"rgb_type", HAS_ARG, 0, 'r'},
	{"conf_threshold", HAS_ARG, 0, 'f'},
	{"width", HAS_ARG, 0, IMAGE_WIDTH},
	{"height", HAS_ARG, 0, IMAGE_HEIGHT},
	{"class_num", HAS_ARG, 0, 'c'},
	{"src_class_idx", HAS_ARG, 0, 's'},
	{"nms_threshold", HAS_ARG, 0, 'n'},
	{"top_k", HAS_ARG, 0, TOP_K},
	{"enable_multi_cls", NO_ARG, 0, USE_MULTI_CLS},
	{"disable_exp", NO_ARG, 0, DISABLE_EXP},
	{"label_file", HAS_ARG, 0, 'l'},
	{"anchors", HAS_ARG, 0, 'a'},
	{"yolo_type", HAS_ARG, 0, 't'},
	{"verbose", HAS_ARG, 0, 'v'},
	{"draw_mode", HAS_ARG, 0, DRAW_MODE},
	{"stream_id", HAS_ARG, 0, STREAM_ID},
	{"stream_map", HAS_ARG, 0, 'm'},
	{"enable_draw", NO_ARG, 0, 'd'},
	{"enable_debug", NO_ARG, 0, 'e'},
	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0},
};

static const char *short_options = "b:i:r:f:c:s:n:l:a:t:v:m:deh";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\tNetwork binary, generated by cavalry_gen"},
	{"", "\t\t\tInput port name, initial network input, specify after network"},
	{"", "\t\tOutput port name, for multi output network, output order is command order"},
	{"", "\t\tSet live input data source canvas id"},
	{"", "\t\tOutput data color space type, 0=RGB, 1=BGR, default is RGB"},
	{"", "\tObject confidence threshold"},
	{"", "\t\tNetwork input width"},
	{"", "\t\tNetwork input height"},
	{"", "\t\tClass number"},
	{"", "\tSpecify the class of yolo outputs to do SRC control, up to 4 are supported, default is person(14)"},
	{"", "\tNms threshold"},
	{"", "\t\tTop k on each class during NMS filtering"},
	{"", "\tDisable: use the best class for one object; Enable: use multi classes for one object, default is disable"},
	{"", "\tIf enable, the bbox position is calculated using exponential function(exp), otherwise, use square(pow)."
							"Normally yolov3 need to enable this flag, while v5/v7 disable it. Default is disable."},
	{"", "\t\tLabel file"},
	{"", "\t\tAnchor file"},
	{"", "\t\tYolo type: 0=Tiny Yolov3, 1=Yolov3, 2=Yolov5, default is 0"},
	{"", "\t\tLog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose"},
	{"", "\t\tDraw mode, 0=Draw on VOUT, 1=Draw on Stream"},
	{"", "\t\tStream ID to draw"},
	{"", "\t\tApply stream map"},
	{"", "\tEnable_draw on VOUT and Stream to debug"},
	{"", "\tDebug info for yolo configuration and result"},
	{"", "\t\tPrint help info"},
};

static void usage(void)
{
	printf("\ntest_yolo_live_smartrc usage:\n");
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
		   "	test_yolo_live_smartrc -b yolov3_fastest_xl.bin -l live_voc_labels.txt -a live_tiny_anchors.txt -s 14 (send 1 label)\n"
		   "	test_yolo_live_smartrc -b yolov3_fastest_xl.bin -l live_voc_labels.txt -a live_tiny_anchors.txt -s 14 -s 4 (send 2 labels)\n"
	);
}

static void print_amba_yolo_config(yolo_params_t *net_params)
{
	printf("******************************\n");
	printf("Ambarella yolo config\n");
	printf("******************************\n");
	printf("Topk:\t\t%d\n", net_params->topk);
	printf("Confidence threshold:\t%.2f\n", net_params->conf_threshold);
	printf("NMS threshold:\t\t%.2f\n", net_params->nms_threshold);
	printf("Number of classes:\t%d\n", net_params->class_num);
	printf("use_multi_cls:\t\t%d\n", net_params->use_multi_cls);
	printf("use_exp:\t%d\n", net_params->use_exp);
	printf("******************************\n");
}

static void print_amba_yolo_results(live_ctx_t *live_ctx)
{
	int i = 0;
	printf("*******************************\n");
	printf("Ambarella yolo detection results\n");
	printf("*******************************\n");
	printf("Total %d detected objects\n", live_ctx->net_result.valid_det_count);

	if (live_ctx->net_result.valid_det_count > 0) {
		printf("-----------------------------------------------------------------------\n");
		printf("#\tlabel\tmin(x, y)\t\tmax(x, y)\t\tscore\n");
		printf("-----------------------------------------------------------------------\n");
		for (i = 0; i < live_ctx->net_result.valid_det_count; i++) {
			printf("%d\t%d\t(%3.0f, %3.0f)\t\t(%3.0f, %3.0f)\t\t%.5f\n",
			i+1, live_ctx->net_result.bbox[i].id,
			live_ctx->net_result.bbox[i].x_min, live_ctx->net_result.bbox[i].y_min,
			live_ctx->net_result.bbox[i].x_max, live_ctx->net_result.bbox[i].y_max,
			live_ctx->net_result.bbox[i].score);
		}
	}
	printf("-----------------------------------------------------------------------\n\n");
}

static int parse_param(int argc, char **argv, live_params_t *params)
{
	int rval = 0;
	int ch = 0;
	int value = 0;
	float fvalue = 0;
	int option_index = 0;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
			case 'b':
				value = strlen(optarg);
				if (value >= MAX_PATH_STRLEN) {
					printf("Filename [%s] is too long [%u] (>%u).\n", optarg, value, MAX_PATH_STRLEN);
					rval = -1;
					break;
				}
				snprintf(params->model_path, MAX_PATH_STRLEN, "%s", optarg);
				printf("Cavalry Bin: [%s]\n", params->model_path);
				break;
			case INPUT:
				value = strlen(optarg);
				if (value >= MAX_NAME_STRLEN) {
					printf("input name [%s] is too long [%u] (>%u).\n", optarg, value, MAX_NAME_STRLEN);
					rval = -1;
					break;
				}
				snprintf(params->input_name, MAX_NAME_STRLEN, "%s", optarg);
				break;
			case OUTPUT:
				value = strlen(optarg);
				if (value >= MAX_NAME_STRLEN) {
					printf("output name [%s] is too long [%u] (>%u).\n", optarg, value, MAX_NAME_STRLEN);
					rval = -1;
					break;
				}
				snprintf(params->output_name[params->output_number], MAX_NAME_STRLEN, "%s", optarg);
				params->output_number++;
				break;
			case 'i':
				value = atoi(optarg);
				if (value < 0) {
					printf("canvas_id [%d] cannot be less than 0.\n", value);
					rval =  -1;
					break;
				}
				params->canvas_id = value;
				printf("Input canvas id = %d\n", params->canvas_id);
				break;
			case 'r':
				value = atoi(optarg);
				if (value != 0 && value != 1) {
					printf("RGB_type [%d] should be 0 or 1.\n", value);
					rval = -1;
					break;
				}
				params->rgb_type = value;
				printf("RGB data color space type = %d\n", params->rgb_type);
				break;
			case 'f':
				fvalue = atof(optarg);
				if (fvalue < 0 || fvalue > 1) {
					printf("Conf_threshold [%f] should be within [0, 1].\n", fvalue);
					rval = -1;
					break;
				}
				params->conf_threshold = fvalue;
				break;
			case IMAGE_WIDTH:
				value = atoi(optarg);
				if (value <= 0) {
					printf("width should be bigger than 0\n");
					rval = -1;
					break;
				}
				params->width = value;
				break;
			case IMAGE_HEIGHT:
				value = atoi(optarg);
				if (value <= 0) {
					printf("height should be bigger than 0\n");
					rval = -1;
					break;
				}
				params->height = value;
				break;
			case 'c':
				value = atoi(optarg);
				if (value <= 0) {
					printf("num_classes should be bigger than 0\n");
					rval = -1;
					break;
				}
				params->class_num = value;
				break;
			case 's':
				value = atoi(optarg);
				if (value < 0) {
					printf("src_class_idx should be >= 0\n");
				}
				params->src_class_idx[params->class_idx_number] = value;
				params->class_idx_number++;
				if (params->class_idx_number > MAX_SRC_CLASS_IDX_NUMBER) {
					printf("class_idx_number should be <= %d\n", MAX_SRC_CLASS_IDX_NUMBER);
				}
				break;
			case 'n':
				fvalue = atof(optarg);
				if (fvalue < 0 || fvalue > 1) {
					printf("invalid nms_threshold [%f], should be within [0, 1]\n", fvalue);
					rval = -1;
					break;
				}
				params->nms_threshold = fvalue;
				break;
			case 'l':
				value = strlen(optarg);
				if (value >= MAX_PATH_STRLEN) {
					printf("label_path length [%d] is too long > %d\n", value, MAX_PATH_STRLEN);
					rval = -1;
					break;
				}
				snprintf(params->label_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'a':
				value = strlen(optarg);
				if (value >= MAX_PATH_STRLEN) {
					printf("anchor_path length [%d] should be less than [%d]\n", value, MAX_PATH_STRLEN);
					rval = -1;
					break;
				}
				snprintf(params->anchor_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 't':
				value = atoi(optarg);
				if (value == ENABLE_TINY_YOLOV3) {
					params->yolo_type = value;
				} else if (value == ENABLE_YOLOV3) {
					params->yolo_type = value;
				} else if (value == ENABLE_YOLOV5) {
					params->yolo_type = value;
				} else {
					printf("yolo type input error: %d\n", params->yolo_type);
					rval = -1;
					break;
				}
				break;
			case 'v':
				value = atoi(optarg);
				params->log_level = value;
				break;
			case DRAW_MODE:
				value = atoi(optarg);
				if (value < 0) {
					printf("draw mode is wrong, %d\n", value);
					rval = -1;
					break;
				}
				params->draw_mode = value;
				break;
			case STREAM_ID:
				value = atoi(optarg);
				if (value < 0) {
					printf("stream ID is wrong, %d\n", value);
					rval = -1;
					break;
				}
				params->stream_id = value;
				break;

			case TOP_K:
				value = atoi(optarg);
				if (value <= 0) {
					printf("Top-k is wrong, %d, it should be > 0\n", value);
					rval = -1;
					break;
				}
				params->top_k = value;
				break;
			case USE_MULTI_CLS:
				params->use_multi_cls = 1;
				break;
			case DISABLE_EXP:
				params->use_exp = 0;
				break;
			case 'm':
				value = atoi(optarg);
				if (value < 0 || value >= MAX_STREAM_MAP_NUM) {
					printf("stream map out of range\n");
					rval = -1;
					break;
				}
				params->stream_map = value;
				break;
			case 'd':
				params->enable_draw = 1;
				break;
			case 'e':
				params->enable_debug = 1;
				break;
			case 'h':
				usage();
				break;
			default:
				printf("unknown option found: -%c!\n\n", ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, live_params_t *params)
{
	int rval = 0;
	int i = 0;

	memset(params, 0, sizeof(live_params_t));

	params->canvas_id = 1;
	params->stream_id = 0;
	params->conf_threshold = 0.8;
	params->nms_threshold = 0.3;
	params->class_num = 20;
	params->rgb_type = 0;
	params->width = 320;
	params->height = 320;
	params->draw_mode = DRAW_MODE_VOUT;
	params->stream_id = 0;
	params->enable_draw = 0;
	params->enable_debug = 0;
	params->stream_map = 0x1;
	params->yolo_type = 0;
	params->top_k = 200;
	params->use_exp = 1;
	params->use_multi_cls = 0;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	snprintf(params->input_name, MAX_NAME_STRLEN, "%s", YOLOV3_FASTEST_XL_INPUT_NAME);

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

		if (strlen(params->label_path) == 0) {
			rval = -1;
			EA_LOG_ERROR("Please specify label_path !\n");
			break;
		}
		if (strlen(params->anchor_path) == 0) {
			rval = -1;
			EA_LOG_ERROR("Please specify anchor_path !\n");
			break;
		}

		if (params->output_number > 2 && params->yolo_type == 0) {
			rval = -1;
			EA_LOG_ERROR("The output quantity of the model is greater than 2, and users need to disable tiny!\n");
			break;
		}

		if (params->class_idx_number == 0) {
			params->class_idx_number = 1;
			params->src_class_idx[0] = YOLOV3_FASTEST_XL_SEND_MSG;
		}

		for (int i = 0; i < params->class_idx_number; i++) {
			if (params->src_class_idx[i] < 0 || params->src_class_idx[i] >= params->class_num) {
				rval = -1;
				EA_LOG_ERROR("Only support class index from 0 to %d\n", params->class_num);
				break;
			}
		}

		// output_name is not specified, set the default value for yolov3_fastest_xl
		if (params->output_number == 0) {
			params->output_number = 2;
			snprintf(params->output_name[0], MAX_NAME_STRLEN, "%s", YOLOV3_FASTEST_XL_FEATURE_MAP_8);
			snprintf(params->output_name[1], MAX_NAME_STRLEN, "%s", YOLOV3_FASTEST_XL_FEATURE_MAP_16);
		}

		EA_LOG_NOTICE("live parameters:\n");
		EA_LOG_NOTICE("\tcavalry bin: %s\n", params->model_path);
		EA_LOG_NOTICE("\tinput name: %s\n", params->input_name);

		EA_LOG_NOTICE("\toutput number: %d\n", params->output_number);
		EA_LOG_NOTICE("\toutput name: \n");
		for (i = 0; i < params->output_number; i++) {
			EA_LOG_NOTICE("\t\t%s \n", params->output_name[i]);
		}

		EA_LOG_NOTICE("\tcanvas id: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\trgb_type: %d (0=rgb, 1=bgr)\n", params->rgb_type);
		EA_LOG_NOTICE("\tconf_threshold: %f\n", params->conf_threshold);
		EA_LOG_NOTICE("\tinput width: %d\n", params->width);
		EA_LOG_NOTICE("\tinput height: %d\n", params->height);
		EA_LOG_NOTICE("\tclass_num: %d\n", params->class_num);
		EA_LOG_NOTICE("\tsrc_class_idx: \n");
		for (i = 0; i < params->class_idx_number; i++) {
			EA_LOG_NOTICE("\t\t%d \n", params->src_class_idx[i]);
		}
		EA_LOG_NOTICE("\tnms_threshold: %f\n", params->nms_threshold);
		EA_LOG_NOTICE("\ttop_k: %d\n", params->top_k);
		EA_LOG_NOTICE("\tmulti classes for one object: %s\n", (params->use_multi_cls == 1 ? "[Enable]" : "[Disable]"));
		EA_LOG_NOTICE("\texp calculation box position: %s\n", (params->use_exp == 1 ? "[Enable]" : "[Disable]"));
		EA_LOG_NOTICE("\tlabel file: %s\n", params->label_path);
		EA_LOG_NOTICE("\tanchor file: %s\n", params->anchor_path);
		EA_LOG_NOTICE("\tenable_tiny: %d\n", !(params->yolo_type));
		EA_LOG_NOTICE("\tenable_yolov5: %d\n", (params->yolo_type >> 1));
		EA_LOG_NOTICE("\tenable_debug: %d\n", params->enable_debug);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\tdraw mode: %d (0=VOUT, 1=Stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tstream ID: %d\n", params->stream_id);
		EA_LOG_NOTICE("\tstream map: %d\n", params->stream_map);
		EA_LOG_NOTICE("\tenable_draw: %d\n", params->enable_draw);
	} while (0);

	return rval;
}

static int cv_env_init(live_ctx_t *live_ctx, live_params_t *params)
{
	int rval = 0;
	int env_ret = -1;
	int features = 0;

	do {
		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;

		if ((params->enable_draw)) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				features |= EA_ENV_ENABLE_OSD_VOUT;
			} else {
				features |= EA_ENV_ENABLE_OSD_STREAM;
			}
		}

		env_ret = ea_env_open(features);
		RVAL_ASSERT(env_ret >= 0);

		live_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		RVAL_ASSERT(live_ctx->img_resource != NULL);

		if ((params->enable_draw)) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				live_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			} else {
				live_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			}
			RVAL_ASSERT(live_ctx->display != NULL);
		}
	} while(0);

	if (rval < 0) {
		if (live_ctx->display) {
			ea_display_free(live_ctx->display);
			live_ctx->display = NULL;
		}

		if (live_ctx->img_resource) {
			ea_img_resource_free(live_ctx->img_resource);
			live_ctx->img_resource = NULL;
		}

		if (env_ret >= 0) {
			ea_env_close();
		}
	}

	return rval;
}

static void cv_env_deinit(live_ctx_t *live_ctx)
{
	if (live_ctx->display) {
		ea_display_free(live_ctx->display);
		live_ctx->display = NULL;
	}

	if (live_ctx->img_resource) {
		ea_img_resource_free(live_ctx->img_resource);
		live_ctx->img_resource = NULL;
	}

	ea_env_close();
}

static int live_init(live_ctx_t *live_ctx, live_params_t *params)
{
	int rval = 0;
	int skt_ret = 0;
	int i = 0;
	yolo_params_t net_params;

	do {
		RVAL_OK(cv_env_init(live_ctx, params));

		memset(&net_params, 0, sizeof(yolo_params_t));

		net_params.log_level = params->log_level;
		net_params.model_path = params->model_path;
		net_params.label_path = params->label_path;
		net_params.anchor_path = params->anchor_path;

		net_params.input_name = params->input_name;
		net_params.feature_number = params->output_number;
		for (i = 0; i < params->output_number; i++) {
			net_params.feature_map_names[i] = params->output_name[i];
		}

		net_params.topk = params->top_k;
		net_params.conf_threshold = params->conf_threshold;
		net_params.nms_threshold = params->nms_threshold;
		net_params.class_num = params->class_num;
		net_params.use_multi_cls = params->use_multi_cls;
		net_params.use_exp = params->use_exp;

		if (params->enable_debug) {
			print_amba_yolo_config(&net_params);
		}

		skt_ret = smartrc_client_init(&client_id);
		if (skt_ret == SMARTRC_CLIENT_ESYS) {
			printf("Smartrc client init failed.\n");
			rval = -1;
			break;
		}

		if (client_id < 0) {
			printf("Invalid Smartrc client ID.\n");
			rval = -1;
			break;
		}

		live_ctx->yolo_ctx = yolo_init(&net_params);
		EA_R_ASSERT(live_ctx->yolo_ctx != NULL);
	} while (0);

	return rval;
}

static void live_deinit(live_ctx_t *live_ctx, live_params_t *params)
{
	(void)params;
	if (live_ctx->yolo_ctx) {
		yolo_deinit(live_ctx->yolo_ctx);
	}
	cv_env_deinit(live_ctx);
	if (smartrc_client_deinit(client_id) == SMARTRC_CLIENT_EINVAL) {
		printf("Client deinit failed, invalid client %d.\n", client_id);
	}
	EA_LOG_NOTICE("live_deinit\n");
}

static int draw_yolov3_detection_bbox_textbox(live_ctx_t *live_ctx)
{
	int rval = 0, i = 0;
	char text[MAX_NAME_STRLEN];
	bbox_result_t *objects = NULL;
	int valid_det_count = 0;

	do {
		RVAL_ASSERT(live_ctx != NULL);

		if (live_ctx->display != NULL) {
			ea_display_obj_params(live_ctx->display)->obj_win_w = 1.0;
			ea_display_obj_params(live_ctx->display)->obj_win_h = 1.0;
			if (ea_display_obj_params(live_ctx->display)->dis_win_w < HIGH_RESOLUTION_BEGIN) {
				ea_display_obj_params(live_ctx->display)->border_thickness = 2;
				ea_display_obj_params(live_ctx->display)->font_size = 18;
			} else {
				ea_display_obj_params(live_ctx->display)->border_thickness = 5;
				ea_display_obj_params(live_ctx->display)->font_size = 32;
			}

			ea_display_obj_params(live_ctx->display)->text_color = EA_16_COLORS_WHITE;

			objects = live_ctx->net_result.bbox;
			valid_det_count = live_ctx->net_result.valid_det_count;
			for (i = 0; i < valid_det_count; i++) {
				snprintf(text, MAX_NAME_STRLEN, "%.3f %s", objects[i].score, objects[i].label);
				ea_display_obj_params(live_ctx->display)->box_color = (ea_16_colors_t)(objects[i].id % EA_16_COLORS_MAX_NUM);
				ea_display_set_bbox(live_ctx->display, text,
					objects[i].x_min,
					objects[i].y_min,
					objects[i].x_max - objects[i].x_min,
					objects[i].y_max - objects[i].y_min);
			}

			ea_display_refresh(live_ctx->display, (void *)(unsigned long)live_ctx->dsp_pts);
		}
	} while (0);

	return rval;
}

static int live_run_loop(live_ctx_t *live_ctx, live_params_t *params)
{
	int rval = 0;
	uint64_t loop_count = 0;
	ea_img_resource_data_t data;
	unsigned long start_time = 0;
	unsigned long draw_start_time = 0;
	unsigned long net_arm_start_time = 0;
	cv_outputs_desc_t cv_outputs_desc;
	cv_bbox_info_t bbox[MAX_BBOX_NUM] = {0};

	do {
		memset(&data, 0, sizeof(ea_img_resource_data_t));
		RVAL_OK(ea_img_resource_hold_data(live_ctx->img_resource, &data));

		live_ctx->dsp_pts = data.dsp_pts;

		RVAL_ASSERT(data.tensor_group != NULL);
		RVAL_ASSERT(data.tensor_num >= 1);

		start_time = ea_gettime_us();

		if (params->rgb_type == 0) {
			RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], yolo_input(live_ctx->yolo_ctx), EA_COLOR_YUV2RGB_NV12, EA_VP));
		} else {
			RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], yolo_input(live_ctx->yolo_ctx), EA_COLOR_YUV2BGR_NV12, EA_VP));
		}

#if 0	/*save image data in tensor to jpg file for debug*/
		printf("img w:%d, h:%d\n", ea_tensor_shape(data.tensor_group[0])[EA_W], ea_tensor_shape(data.tensor_group[0])[EA_H]);
		ea_utils_env_callbacks_register();
		RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[0], EA_TENSOR_COLOR_MODE_YUV_NV12, "src.jpg"));
		RVAL_OK(ea_tensor_to_jpeg(yolov3_input(live_ctx->yolo_ctx), EA_TENSOR_COLOR_MODE_RGB, "input.jpg"));
#endif
		RVAL_OK(yolo_vp_forward(live_ctx->yolo_ctx));

		net_arm_start_time = ea_gettime_us();
		RVAL_OK(yolo_arm_postproc(live_ctx->yolo_ctx, &live_ctx->net_result));
		EA_LOG_NOTICE("network process time: %10ld us, network postprocess time: %10ld us\n",
			net_arm_start_time - start_time, ea_gettime_us() - net_arm_start_time);

		if (params->enable_debug) {
			print_amba_yolo_results(live_ctx);
		}

		/*send result to smartrc_pa by socket*/
		int det_num = 0;
		for (int i = 0; i < live_ctx->net_result.valid_det_count; i++) {
			if (live_ctx->net_result.bbox[i].id >= params->class_num) {
				printf("Invalid label detected!\n");
				rval = -1;
				break;
			}
			for (int j = 0; j < params->class_idx_number; j++) {
				if (live_ctx->net_result.bbox[i].id == params->src_class_idx[j]) {
					bbox[det_num].roi_idx = 0;
					bbox[det_num].x_min = live_ctx->net_result.bbox[i].x_min;
					bbox[det_num].y_min = live_ctx->net_result.bbox[i].y_min;
					bbox[det_num].x_max = live_ctx->net_result.bbox[i].x_max;
					bbox[det_num].y_max = live_ctx->net_result.bbox[i].y_max;
					det_num++;
					break;
				}
			}
			if (det_num >= MAX_BBOX_NUM) {
				break;
			}
		}
		if (rval < 0) {
			break;
		}

		if (det_num) {
			memset(&cv_outputs_desc, 0, sizeof(cv_outputs_desc_t));
			cv_outputs_desc.type = OUTPUT_BBOX;
			cv_outputs_desc.num = det_num;
			cv_outputs_desc.dsp_pts = live_ctx->dsp_pts;
			cv_outputs_desc.apply_stream_map = params->stream_map;
			rval = smartrc_client_update_bbox(client_id, &cv_outputs_desc, &bbox[0]);
			switch (rval) {
			case SMARTRC_CLIENT_EINVAL:
				EA_LOG_ERROR("Update CV outputs failed, invalid content.\n");
				break;
			case SMARTRC_CLIENT_ECOMM:
				EA_LOG_ERROR("Update CV outputs failed, communication err.\n");
				break;
			case SMARTRC_CLIENT_ESYS:
				EA_LOG_ERROR("Update CV outputs failed, memory err.\n");
				break;
			case SMARTRC_CLIENT_SUCCESS:
				EA_LOG_NOTICE("The SMARTRC client successfully updated the cv output dsp_pts: %u.\n", cv_outputs_desc.dsp_pts);
				break;
			default:
				EA_LOG_ERROR("Invalid return value %d when update bbox to SRC.\n", rval);
				break;
			}
			if (rval < 0) {
				break;
			}
		}

		/*The client chooses to display the results in HDMI or stream.*/
		if ((params->enable_draw)) {
			draw_start_time = ea_gettime_us();
			RVAL_OK(draw_yolov3_detection_bbox_textbox(live_ctx));
			EA_LOG_NOTICE("run draw bbox time: %10ld us\n", ea_gettime_us() - draw_start_time);
		}

		loop_count++;
		EA_LOG_NOTICE("########## loop time: %10ld us,  dsp_pts: %u,  loop_count: %ld\n\n",
				ea_gettime_us() - start_time, live_ctx->dsp_pts, loop_count);

		ea_img_resource_drop_data(live_ctx->img_resource, &data);
	} while (live_ctx->sig_flag == 0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	live_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;
	live_params_t params;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&live_ctx, 0, sizeof(live_ctx_t));

	do {
		RVAL_OK(init_param(argc, argv, &params));
		RVAL_OK(live_init(&live_ctx, &params));
		RVAL_OK(live_run_loop(&live_ctx, &params));
	} while (0);

	live_deinit(&live_ctx, &params);

	return rval;
}
