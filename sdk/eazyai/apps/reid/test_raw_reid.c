/*******************************************************************************
 * test_raw_reid.c
 *
 * History:
 *  2024/01/10  - [Sikun Liu] created
 *
 *
 * Copyright (C) 2024 Ambarella International LP
 *
 * This file and its contents ("Software") are protected by intellectual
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

#include "core/ea_log.h"
#include "core/ea_tensor.h"
#include "utils/ea_display.h"
#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <signal.h>
#include <string.h>
#include <getopt.h>

#include <eazyai.h>
#include "reid_yolov3.h"
#include "reid.h"
#include "data_base.h"

#define DEFAULT_ITERATIONS (-1)
#define MAX_STR_LEN (256)
#define DEFAULT_SIMILARITY_THRESHOLD (0.5f)
#define DEFAULT_YOLO_DETECT_THRESHOLD (0.6f)
#define DEFAULT_DATABASE_PATH "./database"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

enum {
	OPTION_VOUT_ID,
	OPTION_STREAM_ID,
	OPTION_DRAW_MODE,
	OPTION_YOLO_MODEL_PATH,
	OPTION_REID_MODEL_PATH,
	OPTION_DATABASE_PATH,
	OPTION_SIMILARITY_THRESHOLD,
	OPTION_YOLO_DETECT_THRESHOLD
};

typedef struct reid_params_s {
	int canvas_id;
	int vout_id;
	int stream_id;
	int draw_mode;
	int person_pic_resize_pattern;
	const char *yolo_model_path;
	const char *reid_model_path;
	const char *database_path;
	float similarity_threshold;
	float yolo_detect_threshold;
	int measure_time;
	int log_level;
	int iterations;
} reid_params_t;

typedef struct reid_ctx_s {
	int sig_flag;
	uint32_t dsp_pts;
	int iterations;
	ea_img_resource_t *img_resource;
	ea_display_t *display;
	yolov3_t yolov3_ctx;
	reid_backbone_t reid_backbone_ctx;
	database_t database;
	boxes_result_t boxes;
} reid_ctx_t;

static reid_params_t reid_params;
static reid_ctx_t reid_ctx;

#define MEASURE_TIME_ON (1)
#define MEASURE_TIME_OFF (0)
#define DRAW_VOUT (0)
#define DRAW_STREAM (1)
#define	NO_ARG	(0)
#define	HAS_ARG	(1)
#define USE_RESIZE (0)
#define USE_CROP (1)

static struct option long_options[] = {
	{"canvas_id", HAS_ARG, 0, 'c'},
	{"vout_id", HAS_ARG, 0, OPTION_VOUT_ID},
	{"stream_id", HAS_ARG, 0, OPTION_STREAM_ID},
	{"draw_mode", HAS_ARG, 0, OPTION_DRAW_MODE},
	{"person_resize_pattern", HAS_ARG, 0, 'r'},
	{"model_yolo_path", HAS_ARG, 0, OPTION_YOLO_MODEL_PATH},
	{"model_reid_path", HAS_ARG, 0, OPTION_REID_MODEL_PATH},
	{"database_path", HAS_ARG, 0, OPTION_DATABASE_PATH},
	{"similarity_threshold", HAS_ARG, 0, OPTION_SIMILARITY_THRESHOLD},
	{"yolo_detect_threshold", HAS_ARG, 0, OPTION_YOLO_DETECT_THRESHOLD},
	{"measure_time", NO_ARG, 0, 'm'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"iter", HAS_ARG, 0, 't'},
	{0, 0, 0, 0}
};

static const char *short_options = "c:l:t:m:r:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tSpecify the YUV canvas ID."},
	{"", "\t\tSpecify the VOUT Id for display."},
	{"", "\t\tSpecify the stream Id for display."},
	{"", "\t\tSpecify the draw mode for display(0:vout 1:stream)."},
	{"", "\tSpecify the person resize pattern(0:resize 1:crop)."},
	{"", "\tSpecify the path of yolo model."},
	{"", "\tSpecify the path of reid model."},
	{"", "\tSpecify the path of database."},
	{"", "Specify the threshold of reid similarity."},
	{"", "Specify the threshold of yolo detect."},
	{"", "\tMeasure the time cost."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\tSpecify the number of iteration."}
};

static void usage(void)
{
	printf("test_reid usage:\n");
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
			"test_reid --model_yolo_path cv22_cavalry2.2.8.4_yolov3_fastest_xl.bin --model_reid_path cv22_reidlite_96x48.bin --database_path ./data_base --similarity_threshold 0.5 --yolo_detect_threshold 0.6 -c 0 --stream_id 0 --draw_mode 1\n");
}

static int parse_param(int argc, char **argv, reid_params_t *params)
{
	int rval = EA_SUCCESS;
	int ch = 0;
	int option_index = 0;
	int value = 0;
	float value_f = 0.0;
	char *str_temp = NULL;

	do {
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
			case 'c':
				value = atoi(optarg);
				if (value < 0) {
					printf("The ID of canvas should be more than or equal to 0.\n");
					rval = -1;
					break;
				}
				params->canvas_id = value;
				break;
			case OPTION_VOUT_ID:
				value = atoi(optarg);
				if (value < 0) {
					printf("The ID of VOUT should be >= 0.\n");
					rval = -1;
					break;
				}
				params->vout_id = value;
				break;
			case OPTION_STREAM_ID:
				value = atoi(optarg);
				if (value < 0) {
					printf("The ID of stream should be >= 0.\n");
					rval = -1;
					break;
				}
				params->stream_id = value;
				break;
			case OPTION_DRAW_MODE:
				value = atoi(optarg);
				if ((value != 0) && (value != 1)) {
					printf("The draw mode should be 0 or 1.\n");
					rval = -1;
					break;
				}
				params->draw_mode = value;
				break;
			case 'r':
				value = atoi(optarg);
				if ((value != 0) && (value != 1)) {
					printf("The person resize pattern should be 0 or 1.\n");
					rval = -1;
					break;
				}
				params->person_pic_resize_pattern = value;
				break;
			case OPTION_YOLO_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("The path of yolo model is empty.\n");
					rval = -1;
					break;
				}
				str_temp = (char *)malloc(value + 1);
				strncpy(str_temp, optarg, value);
				str_temp[value] = '\0';
				params->yolo_model_path = str_temp;
				break;
			case OPTION_REID_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("The path of reid model is empty.\n");
					rval = -1;
					break;
				}
				str_temp = (char *)malloc(value + 1);
				strncpy(str_temp, optarg, value);
				str_temp[value] = '\0';
				params->reid_model_path = str_temp;
				break;
			case OPTION_DATABASE_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("The path of database is empty.\n");
					rval = -1;
					break;
				}
				str_temp = (char *)malloc(value + 1);
				strncpy(str_temp, optarg, value);
				str_temp[value] = '\0';
				params->database_path = str_temp;
				break;
			case OPTION_SIMILARITY_THRESHOLD:
				value_f = atof(optarg);
				if (value_f < 0.0 || value_f > 1.0) {
					printf("The value of similarity threshold is wrong, the range is between 0.0 to 1.0.\n");
					rval = -1;
					break;
				}
				params->similarity_threshold = value_f;
				break;
			case OPTION_YOLO_DETECT_THRESHOLD:
				value_f = atof(optarg);
				if (value_f < 0.0 || value_f > 1.0) {
					printf("The value of yolo detect threshold is wrong, the range is between 0.0 to 1.0.\n");
					rval = -1;
					break;
				}
				params->yolo_detect_threshold = value_f;
				break;
			case 'm':
				params->measure_time = MEASURE_TIME_ON;
				break;
			case 'l':
				value = atoi(optarg);
				if (value < 0 || value > 4) {
					printf("The value of log level is error, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose.\n");
					rval = -1;
					break;
				}
				params->log_level = value;
				break;
			case 't':
				value = atoi(optarg);
				if (value < 0) {
					printf("The number of iteration should be greater than 0.\n");
					rval = -1;
					break;
				}
				params->iterations = value;
				break;
			default:
				printf("Unknown option found: %c\n", ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, reid_params_t *params)
{
	int rval = EA_SUCCESS;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->canvas_id = 0;
	params->vout_id = 1;
	params->stream_id = 0;
	params->draw_mode = DRAW_VOUT;
	params->person_pic_resize_pattern = USE_RESIZE;
	params->iterations = DEFAULT_ITERATIONS;
	params->database_path = DEFAULT_DATABASE_PATH;
	params->similarity_threshold = DEFAULT_SIMILARITY_THRESHOLD;
	params->similarity_threshold = DEFAULT_YOLO_DETECT_THRESHOLD;
	params->measure_time = MEASURE_TIME_OFF;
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
		EA_LOG_NOTICE("\tYUV canvas ID: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tVOUT ID: %d\n", params->vout_id);
		EA_LOG_NOTICE("\tStream ID: %d\n", params->stream_id);
		if (params->draw_mode == DRAW_VOUT) {
			EA_LOG_NOTICE("\tDraw mode: vout\n");
		} else if (params->draw_mode == DRAW_STREAM) {
			EA_LOG_NOTICE("\tDraw mode: stream\n");
		}
		if (params->person_pic_resize_pattern == USE_RESIZE) {
			EA_LOG_NOTICE("\tperson pic resize pattern: resize\n");
		} else if (params->person_pic_resize_pattern == USE_CROP) {
			EA_LOG_NOTICE("\tperson pic resize pattern: crop\n");
		}
		EA_LOG_NOTICE("\tThe path of yolo model : %s\n", params->yolo_model_path);
		EA_LOG_NOTICE("\tThe path of reid model : %s\n", params->reid_model_path);
		EA_LOG_NOTICE("\tThe path of database : %s\n", params->database_path);
		EA_LOG_NOTICE("\tThe threshold of reid similarity: %f\n", params->similarity_threshold);
		EA_LOG_NOTICE("\tThe threshold of yolo detect: %f\n", params->yolo_detect_threshold);
		if (params->measure_time == MEASURE_TIME_ON) {
			EA_LOG_NOTICE("\tMeasure time on\n");
		} else {
			EA_LOG_NOTICE("\tMeasure time off\n");
		}
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\titerations: %d \n", params->iterations);
	} while (0);

	return rval;
}

static void __sig_stop(int a)
{
	(void)a;
	reid_ctx.sig_flag = 1;
}

static int cv_env_init(reid_ctx_t *ctx, reid_params_t *params)
{
	int rval = EA_SUCCESS;
	int features = 0;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(params != NULL);

		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_NNCTRL;

		if (params->draw_mode == DRAW_VOUT) {
			features |= EA_ENV_ENABLE_OSD_VOUT;
		} else if (params->draw_mode == DRAW_STREAM) {
			features |= EA_ENV_ENABLE_OSD_STREAM;
		} else {
			EA_LOG_ERROR("please check your input, set draw_mode to DRAW_VOUT(0) or DRAW_STREAM(1)\n");
			rval = EA_FAIL;
			break;
		}
		RVAL_OK(ea_env_open(features));

		ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		RVAL_ASSERT(ctx->img_resource != NULL);

		if (params->draw_mode == DRAW_VOUT) {
			ctx->display = ea_display_new(EA_DISPLAY_VOUT, params->vout_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
		} else if (params->draw_mode == DRAW_STREAM) {
			ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
		} else {
			EA_LOG_ERROR("please check your input, set draw_mode to DRAW_VOUT(0) or DRAW_STREAM(1)\n");
			rval = EA_FAIL;
			break;
		}
		RVAL_ASSERT(ctx->display != NULL);

	} while(0);

	if (rval < 0) {
		if (ctx->display) {
			ea_display_free(ctx->display);
			ctx->display = NULL;
		}

		if (ctx->img_resource) {
			ea_img_resource_free(ctx->img_resource);
			ctx->img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(reid_ctx_t *ctx)
{
	if (ctx->display) {
		ea_display_free(ctx->display);
		ctx->display = NULL;
	}
	if (ctx->img_resource) {
		ea_img_resource_free(ctx->img_resource);
		ctx->img_resource = NULL;
	}
	ea_env_close();
}

static int live_init(reid_ctx_t *ctx, reid_params_t *params)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_OK(cv_env_init(ctx, params));
		ctx->iterations = 0;
		RVAL_OK(yolov3_person_init(&ctx->yolov3_ctx, params->yolo_model_path, params->yolo_detect_threshold, params->log_level));
		RVAL_OK(reid_init(&ctx->reid_backbone_ctx, params->reid_model_path, params->log_level));
		RVAL_OK(database_init(&ctx->database, params->database_path, &ctx->reid_backbone_ctx));
		EA_LOG_DEBUG("live init success! \n");
	} while(0);

	return rval;
}

static void live_deinit(reid_ctx_t *ctx, reid_params_t *params)
{
	if (ctx) {
		yolov3_person_deinit(&ctx->yolov3_ctx);
		reid_deinit(&ctx->reid_backbone_ctx);
		database_deinit(&ctx->database);
		cv_env_deinit(ctx);
	}
	if (params){
		if (params->yolo_model_path){
			free((char *)params->yolo_model_path);
			params->yolo_model_path = NULL;
		}
		if (params->reid_model_path){
			free((char *)params->reid_model_path);
			params->reid_model_path = NULL;
		}
		if (params->database_path){
			free((char *)params->database_path);
			params->database_path = NULL;
		}
	}
	EA_LOG_NOTICE("reid_deinit\n");
}

static int draw_result(reid_ctx_t *reid_ctx, reid_params_t *reid_params,
const ea_tensor_t *tensor, uint32_t dsp_pts, int record_process)
{
	int rval = EA_SUCCESS;
	int i =0;
	boxes_result_t *boxes = NULL;
	float x, y, w, h;
	float x_min, x_max, y_min, y_max;
	float reid_threshold = 0.0;
	do {
		RVAL_ASSERT(reid_ctx != NULL);
		boxes = &reid_ctx->boxes;
		reid_threshold = reid_params->similarity_threshold;
		ea_display_obj_params(reid_ctx->display)->obj_win_w = 1.0f;
		ea_display_obj_params(reid_ctx->display)->obj_win_h = 1.0f;
		ea_display_obj_params(reid_ctx->display)->border_thickness = 2;
		ea_display_obj_params(reid_ctx->display)->font_size = 15;
		for (i = 0; i < boxes->box_num; ++i){
			if (boxes->boxes[i].valid == 0) {
				continue;	//skip nms filtered box and none match person box
			}
			x_min = boxes->boxes[i].x_min;
			x_max = boxes->boxes[i].x_max;
			y_max = boxes->boxes[i].y_max;
			y_min = boxes->boxes[i].y_min;
			w = x_max - x_min;
			h = y_max - y_min;
			if (record_process == REID_RECORD_ON) {
				ea_display_obj_params(reid_ctx->display)->text_color = EA_16_COLORS_BLACK;
				ea_display_obj_params(reid_ctx->display)->box_color = EA_16_COLORS_BLACK;
				RVAL_OK(ea_display_set_bbox(reid_ctx->display, "unknow", x_min, y_min, w, h));
			} else {
				if (boxes->boxes[i].score_reid < reid_threshold) {
					ea_display_obj_params(reid_ctx->display)->text_color = EA_16_COLORS_BLACK;
					ea_display_obj_params(reid_ctx->display)->box_color = EA_16_COLORS_BLACK;
					RVAL_OK(ea_display_set_bbox(reid_ctx->display, "unknow", x_min, y_min, w, h));
				} else {
					ea_display_obj_params(reid_ctx->display)->text_color = boxes->boxes[i].box_color;
					ea_display_obj_params(reid_ctx->display)->box_color = boxes->boxes[i].box_color;
					RVAL_OK(ea_display_set_bbox(reid_ctx->display, boxes->boxes[i].label, x_min, y_min, w, h));
				}
			}
		}
		RVAL_OK(ea_display_refresh(reid_ctx->display, (void *)(unsigned long)dsp_pts));
	} while (0);

	return rval;
}

static int check_size(int in_size, int min, int max)
{
	return in_size < min ? min : (in_size > max ? max : in_size);
}

static int live_run_loop(reid_ctx_t *ctx, reid_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_img_resource_data_t data;
	ea_tensor_t *input = NULL;
	ea_roi_t person_roi;
	ea_tensor_t *person_pic = NULL;
	int i = 0;
	box_result_t *box = NULL;
	int center_x = 0, center_y = 0;
	int detect_num = 0;
	int img_height = 0, img_width = 0;
	unsigned long start_time = 0, end_time = 0;
	unsigned long yolo_start_time = 0, yolo_end_time = 0;
	unsigned long reid_model_start_time = 0, reid_model_end_time = 0;
	unsigned long reid_match_start_time = 0, reid_match_end_time = 0;
	do {
		RVAL_OK(ea_img_resource_hold_data(ctx->img_resource, &data));
		img_height = ea_tensor_shape(data.tensor_group[0])[2];
		img_width = ea_tensor_shape(data.tensor_group[0])[3];
		input = yolov3_input(&ctx->yolov3_ctx);
		RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], input, EA_COLOR_YUV2RGB_NV12, EA_VP));

#if 0 //save image data in tensor to JPEG file for debug
		ea_utils_env_callbacks_register();
		//RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[params->pyramid[1]], EA_TENSOR_COLOR_MODE_YUV_NV12, "/root/src.jpg"));
		RVAL_OK(ea_tensor_to_jpeg(yolov3_input(&ctx->yolov3_ctx), EA_TENSOR_COLOR_MODE_RGB, "input.jpg"));
#endif
		if (params->measure_time == MEASURE_TIME_ON) {
			start_time = ea_gettime_us();
			yolo_start_time = ea_gettime_us();
		}
		RVAL_OK(yolov3_vp_forward(&ctx->yolov3_ctx));
		RVAL_OK(yolov3_arm_post_process(&ctx->yolov3_ctx, &ctx->boxes));
		if (params->measure_time == MEASURE_TIME_ON) {
			yolo_end_time = ea_gettime_us();
			EA_LOG_NOTICE("yolo detect takes time:%ldus\n", yolo_end_time - yolo_start_time);
		}
		box = ctx->boxes.boxes;
		detect_num = 0;
		for (i = 0; i < ctx->boxes.box_num; ++i) {
			if (box[i].valid != 1) {
				continue;
			}
			++detect_num;
			person_roi.x = (int)(box[i].x_min * img_width);
			person_roi.y = (int)(box[i].y_min * img_height);
			person_roi.w = (int)((box[i].x_max - box[i].x_min) * img_width);
			person_roi.h = (int)((box[i].y_max - box[i].y_min) * img_height);
			center_x = person_roi.x + (person_roi.w / 2);
			center_y = person_roi.y + (person_roi.h / 2);
			if (params->person_pic_resize_pattern == USE_CROP) {
				if ((person_roi.h / person_roi.w) >= 2) {
					//slim box,expand in w
					person_roi.w = person_roi.h / 2;
				} else {
					//wide box,expand in h
					person_roi.h = person_roi.w * 2;
				}
			}
			person_roi.x = center_x - (person_roi.w / 2);
			person_roi.y = center_y - (person_roi.h / 2);

			person_roi.x -= person_roi.x % 2;
			person_roi.x = check_size(person_roi.x, 0, img_width-1);
			person_roi.y -= person_roi.y % 2;
			person_roi.y = check_size(person_roi.y, 0, img_height-1);
			person_roi.w += person_roi.w % 2;
			person_roi.w = check_size(person_roi.w, 0, img_width-person_roi.x);
			person_roi.h += person_roi.h % 2;
			person_roi.h = check_size(person_roi.h, 0, img_height-person_roi.y);
			box[i].x_min = (float)person_roi.x / img_width;
			box[i].x_max = (float)(person_roi.x + person_roi.w) / img_width;
			box[i].y_min = (float)person_roi.y / img_height;
			box[i].y_max = (float)(person_roi.y + person_roi.h) / img_height;
			person_pic = ea_tensor_new_from_other_roi(data.tensor_group[0], 0, 0, &person_roi);
			RVAL_ASSERT(person_pic != NULL);
			RVAL_OK(ea_cvt_color_resize(person_pic, ctx->reid_backbone_ctx.input_tensor, EA_COLOR_YUV2RGB_NV12, EA_VP));
#if 0 //save image data in tensor to JPEG file for debug
			ea_utils_env_callbacks_register();
			RVAL_OK(ea_tensor_to_jpeg(reid_input(&ctx->reid_backbone_ctx), EA_TENSOR_COLOR_MODE_RGB, "input.jpg"));
#endif
			if (params->measure_time == MEASURE_TIME_ON) {
				reid_model_start_time = ea_gettime_us();
			}
			RVAL_OK(reid_vp_forward(&ctx->reid_backbone_ctx));
			RVAL_OK(reid_get_feature_data(&ctx->reid_backbone_ctx, ctx->reid_backbone_ctx.out_feature));
			if (params->measure_time == MEASURE_TIME_ON) {
				reid_model_end_time = ea_gettime_us();
				EA_LOG_NOTICE("Reid backbone takes time:%ldus\n", reid_model_end_time - reid_model_start_time);
				reid_match_start_time = ea_gettime_us();
			}
			RVAL_OK(match_person(&ctx->database, ctx->reid_backbone_ctx.out_feature, ctx->boxes.boxes[i].label, &ctx->boxes.boxes[i].score_reid, &ctx->boxes.boxes[i].box_color));
			if (params->measure_time == MEASURE_TIME_ON) {
				reid_match_end_time = ea_gettime_us();
				EA_LOG_NOTICE("Reid match takes time:%ldus\n", reid_match_end_time - reid_match_start_time);
			}
			if (person_pic) {
				ea_tensor_free(person_pic);
				person_pic = NULL;
			}
		}
		if (params->measure_time == MEASURE_TIME_ON) {
			end_time = ea_gettime_us();
			EA_LOG_NOTICE("One frame takes time:%ldus\n", end_time - start_time);
		}
		ctx->dsp_pts = data.dsp_pts;
		RVAL_OK(draw_result(ctx, params, data.tensor_group[0], ctx->dsp_pts, ctx->database.record_process));

		ea_img_resource_drop_data(ctx->img_resource, &data);

		if((++ctx->iterations) == params->iterations){
			break;
		}
		RVAL_OK(loop_person_database_record(&ctx->reid_backbone_ctx, detect_num, &ctx->database));
		if (ctx->sig_flag == 1) {
			break;
		}
	} while (1);
	EA_LOG_NOTICE("Reid stops after %d loops\n", ctx->iterations);

	return rval;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;

	signal(SIGINT, __sig_stop);
	signal(SIGQUIT, __sig_stop);
	signal(SIGTERM, __sig_stop);

	do {
		rval = init_param(argc, argv, &reid_params);
		if (rval < 0) {
			break;
		}

		RVAL_OK(live_init(&reid_ctx, &reid_params));
		RVAL_OK(live_run_loop(&reid_ctx, &reid_params));
	} while (0);

	live_deinit(&reid_ctx, &reid_params);

	return rval;
}
