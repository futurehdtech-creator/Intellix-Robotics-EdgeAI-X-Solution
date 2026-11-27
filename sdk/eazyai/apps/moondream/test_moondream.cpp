/*******************************************************************************
 * test_moondream.cpp
 *
 * History:
 *  2025/02/25 - [Du You] created
 *  2025/04/17 - [Du You] modified
 *
 * Copyright (c) 2025 Ambarella International LP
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
#include <ctype.h>

#include <signal.h>
#include <unistd.h>
#include <getopt.h>

#include <string>
#include <iostream>
#include <fstream>

#include <opencv2/opencv.hpp>

#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>
#include <moondream.h>

#define MAX_PATH_STRLEN			256
#define MAX_LABEL_LEN			128

#define RVAL_QUIT				255

#define RESET   "\033[0m"
#define BLACK   "\033[30m"      /* Black */
#define RED     "\033[31m"      /* Red */
#define GREEN   "\033[32m"      /* Green */
#define YELLOW  "\033[33m"      /* Yellow */
#define BLUE    "\033[34m"      /* Blue */
#define MAGENTA "\033[35m"      /* Magenta */
#define CYAN    "\033[36m"      /* Cyan */
#define WHITE   "\033[37m"      /* White */

enum {
	RUN_MODE_LIVE,
	RUN_MODE_FILE,
};

enum {
	DETECTION_OBJECT,
	DETECTION_POINT,
	DETECTION_GAZE,
	DETECTION_CLEAR,
};

typedef struct app_params_s {
	int run_mode;
	int canvas_id;
	int stream_id;
	int always_capture;
	int max_objects;
	char cavalry_binary_dir[MAX_PATH_STRLEN + 2];
	char tensor_dir[MAX_PATH_STRLEN + 2];
	const char *tokenizer_json_path;
	const char *image_dir;
	char output_dir[MAX_PATH_STRLEN + 2];
	int log_level;
} app_params_t;

typedef struct app_ctx_s {
	int sig_flag;
	app_params_t params;
	moondream_t *model;
	ea_img_resource_t *img_resource;
	ea_display_t *display;

	const moondream_detections_t *detections;
	int detection_type;

	bool has_captured;
	size_t filled_token_count;
} app_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static app_ctx_t app_ctx;

static int draw_detection_object(cv::Mat &image, const moondream_detection_t *detection, int index,
	int bbox_color, int text_color, int text_bg_color, int text_border_color)
{
	int rval = 0;
	enum {
		TOP_LEFT = 0,
		BOTTOM_RIGHT = 1,
		POINT_NUM,
	};
    const int font_face = cv::FONT_HERSHEY_SIMPLEX;
    const int text_thickness = 2;
	const int text_border_thickness = 1;
	const int bbox_thickness = 3;
	const int text_region_height = 30;
	cv::Point2f textbox_top_left;
	cv::Point2f textbox_bottom_right;
	std::string label;
	int width = image.cols;
	int height = image.rows;

	do {
		EA_R_ASSERT(detection->point_num == 2);
		cv::rectangle(image, cv::Point2i(detection->points[TOP_LEFT].x * width, detection->points[TOP_LEFT].y * height),
			cv::Point2i(detection->points[BOTTOM_RIGHT].x * width, detection->points[BOTTOM_RIGHT].y * height), cv::Scalar(bbox_color), bbox_thickness);

		if (detection->label == NULL || strlen(detection->label) == 0) {
			label = std::to_string(index + 1);
		} else {
			label = std::string(detection->label);
		}

		int inner_height = std::max(0, text_region_height - 2 * text_border_thickness);
		float font_scale = cv::getFontScaleFromHeight(font_face, inner_height, text_thickness) * 0.8;
		int baseline = 0;
		cv::Size text_size = cv::getTextSize(label, font_face, font_scale, text_thickness, &baseline);
		textbox_top_left.x = detection->points[TOP_LEFT].x * width;
		if (text_size.height > detection->points[TOP_LEFT].y * height) {
			textbox_top_left.y = detection->points[TOP_LEFT].y * height;
		} else {
			textbox_top_left.y = detection->points[TOP_LEFT].y * height - text_region_height;
		}

		textbox_bottom_right.x = textbox_top_left.x + text_size.width + 2 * text_border_thickness;
		textbox_bottom_right.y = textbox_top_left.y + text_region_height;

		cv::rectangle(image, cv::Point2i(textbox_top_left.x, textbox_top_left.y),
			cv::Point2i(textbox_bottom_right.x, textbox_bottom_right.y), cv::Scalar(text_bg_color), cv::FILLED);
		cv::rectangle(image, cv::Point2i(textbox_top_left.x, textbox_top_left.y),
			cv::Point2i(textbox_bottom_right.x, textbox_bottom_right.y), cv::Scalar(text_border_color), text_border_thickness);
		cv::putText(image, label, cv::Point2i(textbox_top_left.x + text_border_thickness, textbox_bottom_right.y - text_border_thickness - baseline / 2),
			font_face, font_scale, cv::Scalar(text_color), text_thickness);
	} while (0);

	return rval;
}

static int draw_detection_point(cv::Mat &image, const moondream_detection_t *detection, int index,
	int point_color, int point_bg_color, int text_color, int text_bg_color, int text_border_color)
{
	int rval = 0;
    const int font_face = cv::FONT_HERSHEY_SIMPLEX;
    const int text_thickness = 2;
	const int text_border_thickness = 1;
	const int radius = 3;
	const int bg_radius = 6;
	const int text_region_height = 30;
	cv::Point2f textbox_top_left;
	cv::Point2f textbox_bottom_right;
	std::string label;
	int width = image.cols;
	int height = image.rows;

	do {
		EA_R_ASSERT(detection->point_num == 1);
		cv::circle(image, cv::Point2i(detection->points[0].x * width, detection->points[0].y * height),
			bg_radius, cv::Scalar(point_bg_color), -1);
		cv::circle(image, cv::Point2i(detection->points[0].x * width, detection->points[0].y * height),
			radius, cv::Scalar(point_color), -1);

		if (detection->label == NULL || strlen(detection->label) == 0) {
			label = std::to_string(index + 1);
		} else {
			label = std::string(detection->label);
		}

		int inner_height = std::max(0, text_region_height - 2 * text_border_thickness);
		float font_scale = cv::getFontScaleFromHeight(font_face, inner_height, text_thickness) * 0.8;
		int baseline = 0;
		cv::Size text_size = cv::getTextSize(label, font_face, font_scale, text_thickness, &baseline);
		textbox_top_left.x = detection->points[0].x * width + bg_radius;
		textbox_top_left.y = detection->points[0].y * height - bg_radius;

		textbox_bottom_right.x = textbox_top_left.x + text_size.width + 2 * text_border_thickness;
		textbox_bottom_right.y = textbox_top_left.y + text_region_height;

		cv::rectangle(image, cv::Point2i(textbox_top_left.x, textbox_top_left.y),
			cv::Point2i(textbox_bottom_right.x, textbox_bottom_right.y), cv::Scalar(text_bg_color), cv::FILLED);
		cv::rectangle(image, cv::Point2i(textbox_top_left.x, textbox_top_left.y),
			cv::Point2i(textbox_bottom_right.x, textbox_bottom_right.y), cv::Scalar(text_border_color), text_border_thickness);
		cv::putText(image, label, cv::Point2i(textbox_top_left.x + text_border_thickness, textbox_bottom_right.y - text_border_thickness - baseline / 2),
			font_face, font_scale, cv::Scalar(text_color), text_thickness);
	} while (0);

	return rval;
}

int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = 0;
	app_ctx_t *app_ctx = (app_ctx_t *)arg;
	const moondream_detections_t *detections = app_ctx->detections;
	int detection_type = app_ctx->detection_type;

	cv::Mat image(h, w, CV_8UC1, buffer, pitch);
	int text_color = 31;
	int text_bg_color = 47;
	int point_color = 191;
	int point_bg_color = 239;
	int text_border_color = 31;
	int bbox_color = 47;
	int gaze_color = 31;

	do {
		RVAL_ASSERT(app_ctx != NULL);
		RVAL_ASSERT(rotate_type == 0);
		memset(buffer, 0, h * pitch);

		switch (detection_type) {
		case DETECTION_OBJECT:
			EA_R_ASSERT(detections != NULL);
			for (int i = 0; i < detections->detection_num; ++i) {
				EA_R_OK(draw_detection_object(image, &detections->detections[i], i,
					bbox_color, text_color, text_bg_color, text_border_color));
			}
			break;
		case DETECTION_POINT:
			EA_R_ASSERT(detections != NULL);
			for (int i = 0; i < detections->detection_num; ++i) {
				EA_R_OK(draw_detection_point(image, &detections->detections[i], i,
					point_color, point_bg_color, text_color, text_bg_color, text_border_color));
			}
			break;
		case DETECTION_GAZE:
			// TODO
			(void)gaze_color;
			break;
		default :
			break;
		}
		EA_R_BREAK();
	} while (0);

	return rval;
}

static int set_256_colors_table(ea_display_t *display)
{
	const int color_num = 16;
	const int alpha_num = 16;
	const ea_display_rgba_t default_16_rgb_colors[] = {
		{000, 255, 255, 255},	/*!< Aqua, rgb(0,255,255). */
		{000, 000, 000, 255},	/*!< Black, rgb(0,0,0). */
		{144, 210, 216, 255},	/*!< Blue, rgb(144,210,216). */
		{255, 000, 255, 255},	/*!< Fuchsia, rgb(255,0,255). */
		{128, 128, 128, 255},	/*!< Gray, rgb(128,128,128). */
		{000, 128, 000, 255},	/*!< Green, rgb(0,128,0). */
		{000, 255, 000, 255},	/*!< Lime, rgb(0,255,0). */
		{128, 000, 000, 255},	/*!< Maroon, rgb(128,0,0). */
		{000, 000, 128, 255},	/*!< Navy, rgb(0,0,128). */
		{128, 128, 000, 255},	/*!< Olive, rgb(128,128,0). */
		{128, 000, 128, 255},	/*!< Purple, rgb(128,0,128). */
		{255, 000, 000, 255},	/*!< Red, rgb(255, 0, 0). */
		{192, 192, 192, 255},	/*!< Silver, rgb(192,192,192). */
		{000, 128, 128, 255},	/*!< Teal, rgb(0,128,128). */
		{255, 255, 255, 255},	/*!< White, rgb(255,255,255). */
		{255, 255, 000, 255},	/*!< Yellow, rgb(255,255,0). */
	};
	ea_display_rgba_t rgba_table[256];
	int i, k;

	for (i = 0; i < color_num; i++) {
		rgba_table[i * alpha_num].r = default_16_rgb_colors[i].r;
		rgba_table[i * alpha_num].g = default_16_rgb_colors[i].g;
		rgba_table[i * alpha_num].b = default_16_rgb_colors[i].b;
		rgba_table[i * alpha_num].a = 0;
		rgba_table[i * alpha_num + alpha_num - 1].r = default_16_rgb_colors[i].r;
		rgba_table[i * alpha_num + alpha_num - 1].g = default_16_rgb_colors[i].g;
		rgba_table[i * alpha_num + alpha_num - 1].b = default_16_rgb_colors[i].b;
		rgba_table[i * alpha_num + alpha_num - 1].a = 255;
		for (k = 1; k < alpha_num - 1; k++) {
			rgba_table[i * alpha_num + k].r = default_16_rgb_colors[i].r;
			rgba_table[i * alpha_num + k].g = default_16_rgb_colors[i].g;
			rgba_table[i * alpha_num + k].b = default_16_rgb_colors[i].b;
			rgba_table[i * alpha_num + k].a = k * 255 / alpha_num;
		}
	}

	return ea_display_set_256_colors_table(display, rgba_table, 256);
}

static int draw_detection(app_ctx_t *app_ctx, const ea_tensor_t *tensor, const char *file_name,
	const moondream_detections_t *detections, int detection_type)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;

	do {
		app_ctx->detections = detections;
		app_ctx->detection_type = detection_type;
		RVAL_OK(ea_display_set_256_colors_image_with_cb(app_ctx->display, &draw_256_colors_image, app_ctx));
		if (params->run_mode == RUN_MODE_LIVE) {
			ea_display_refresh(app_ctx->display, (void *)(unsigned long)0/*dsp_pts*/);
		} else {
			ea_display_obj_params(app_ctx->display)->src_img_path = (char *)file_name;
			ea_display_refresh(app_ctx->display, (void *)tensor/*tensor*/);
		}
	} while (0);

	return rval;
}

static int cv_env_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	int features = 0;
	app_params_t *params = &app_ctx->params;

	do {
		features = EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;
		if (params->run_mode == RUN_MODE_LIVE) {
			features |= EA_ENV_ENABLE_OSD_STREAM;
		}

		EA_R_OK(ea_env_open(features));
		EA_R_OK(ea_utils_env_callbacks_register());

		if (params->run_mode == RUN_MODE_LIVE) {
			app_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
			EA_R_ASSERT(app_ctx->img_resource != NULL);
		} else {
			app_ctx->img_resource = ea_img_resource_new(EA_IMAGE_FOLDER, (void *)params->image_dir);
			EA_R_ASSERT(app_ctx->img_resource != NULL);
			EA_R_OK(ea_img_resource_set_file_ext(app_ctx->img_resource, ""));
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			app_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_256_COLORS, NULL);
		} else {
			app_ctx->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_256_COLORS, (void *)params->output_dir);
		}

		RVAL_ASSERT(app_ctx->display != NULL);
		EA_R_OK(set_256_colors_table(app_ctx->display));
	} while(0);

	if (rval < 0) {
		if (app_ctx->img_resource) {
			ea_img_resource_free(app_ctx->img_resource);
			app_ctx->img_resource = NULL;
		}

		if (app_ctx->display) {
			ea_display_free(app_ctx->display);
			app_ctx->display = NULL;
		}

		ea_env_close();
	}

	return rval;
}

static void cv_env_deinit(app_ctx_t *app_ctx)
{
	if (app_ctx->img_resource) {
		ea_img_resource_free(app_ctx->img_resource);
		app_ctx->img_resource = NULL;
	}

	if (app_ctx->display) {
		ea_display_free(app_ctx->display);
		app_ctx->display = NULL;
	}

	ea_env_close();
}

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_RUN_MODE,
	OPTION_CAVALRY_BINARY_DIR,
	OPTION_TENSOR_DIR,
	OPTION_TOKENIZER_JSON_PATH,
	OPTION_IMAGE_DIR,
	OPTION_OUTPUT_DIR,
	OPTION_LOG_LEVEL,
	OPTION_CANVAS_ID,
	OPTION_STREAM_ID,
	OPTION_ALWAYS_CAPTURE,
	OPTION_MAX_OBJECTS,
};

static struct option long_options[] = {
	{"run_mode", HAS_ARG, 0, OPTION_RUN_MODE},
	{"cavalry_binary_dir", HAS_ARG, 0, OPTION_CAVALRY_BINARY_DIR},
	{"tensor_dir", HAS_ARG, 0, OPTION_TENSOR_DIR},
	{"tokenizer_json_path", HAS_ARG, 0, OPTION_TOKENIZER_JSON_PATH},
	{"image_dir", HAS_ARG, 0, OPTION_IMAGE_DIR},
	{"output_dir", HAS_ARG, 0, OPTION_OUTPUT_DIR},
	{"log_level", HAS_ARG, 0, OPTION_LOG_LEVEL},
	{"canvas_id", HAS_ARG, 0, OPTION_CANVAS_ID},
	{"stream_id", HAS_ARG, 0, OPTION_STREAM_ID},
	{"always_capture", HAS_ARG, 0, OPTION_ALWAYS_CAPTURE},
	{"max_objects", HAS_ARG, 0, OPTION_MAX_OBJECTS},
	{0, 0, 0, 0}
};

static const char *short_options = "";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\trun mode 0=live, 1=file."},
	{"", "\tdirectory containing the cavalry binary files of decoder layers, lm head."},
	{"", "\t\tdirectory containing the binary files of tensors."},
	{"", "path of the tokenizer json file."},
	{"", "\t\tdirectory of image files."},
	{"", "\t\tdirectory to save output files."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\tcanvas ID."},
	{"", "\t\tstream ID."},
	{"", "\tcapture new image for every function."},
	{"", "\tmax number of objects to detect."},
};

static void usage(void)
{
	printf("test_moondream:\n");
	for (size_t i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; ++i) {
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
}

static int parse_param(int argc, char **argv, app_params_t *params)
{
	int rval = 0;
	int ch;
	int option_index = 0;
	int value;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
			case OPTION_RUN_MODE:
				params->run_mode = atoi(optarg);
				if (params->run_mode != RUN_MODE_LIVE && params->run_mode != RUN_MODE_FILE) {
					printf("run_mode is wrong, %d\n", params->run_mode);
					return -1;
				}
				break;
			case OPTION_CAVALRY_BINARY_DIR:
				value = strlen(optarg);
				if (value == 0) {
					printf("cavalry_binary_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("cavalry_binary_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->cavalry_binary_dir, sizeof(params->cavalry_binary_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->cavalry_binary_dir, "/", MAX_PATH_STRLEN - strlen(params->cavalry_binary_dir));
				}
				break;
			case OPTION_TENSOR_DIR:
				value = strlen(optarg);
				if (value == 0) {
					printf("tensor_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("tensor_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->tensor_dir, sizeof(params->tensor_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->tensor_dir, "/", MAX_PATH_STRLEN - strlen(params->tensor_dir));
				}
				break;
			case OPTION_TOKENIZER_JSON_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("tokenizer_json_path is empty\n");
					rval = -1;
					break;
				}

				params->tokenizer_json_path = optarg;
				break;
			case OPTION_IMAGE_DIR:
				value = strlen(optarg);
				if (value == 0) {
					printf("image_dir is empty\n");
					rval = -1;
					break;
				}

				params->image_dir = optarg;
				break;
			case OPTION_OUTPUT_DIR:
				value = strlen(optarg);
				if (value == 0) {
					printf("output_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN - 1) {
					printf("output_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN - 1, optarg);
					rval = -1;
					break;
				}

				snprintf(params->output_dir, sizeof(params->output_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->output_dir, "/", MAX_PATH_STRLEN - strlen(params->output_dir));
				}
				break;
			case OPTION_LOG_LEVEL:
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log_level is wrong, %d\n", params->log_level);
					return -1;
				}
				break;
			case OPTION_CANVAS_ID:
				params->canvas_id = atoi(optarg);
				if (params->canvas_id < 0) {
					printf("canvas ID is wrong, %d\n", params->canvas_id);
					rval = -1;
					break;
				}
				break;
			case OPTION_STREAM_ID:
				params->stream_id = atoi(optarg);
				if (params->stream_id < 0) {
					printf("stream ID is wrong, %d\n", params->stream_id);
					rval = -1;
					break;
				}
				break;
			case OPTION_ALWAYS_CAPTURE:
				params->always_capture = atoi(optarg);
				if (params->always_capture < 0) {
					printf("always_capture is wrong, %d\n", params->always_capture);
					rval = -1;
					break;
				}
				break;
			case OPTION_MAX_OBJECTS:
				params->max_objects = atoi(optarg);
				if (params->max_objects < 0) {
					printf("max_objects is wrong, %d\n", params->max_objects);
					rval = -1;
					break;
				}
				break;
			default:
				printf("unknown option found: %c\n", ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, app_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(app_params_t));

	params->tokenizer_json_path = "";
	params->image_dir = "";
	params->log_level = EA_LOG_LEVEL_ERROR;
	params->canvas_id = 1;
	params->max_objects = 50;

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
		EA_LOG_SET_GLOBAL(params->log_level);

		EA_LOG_NOTICE("parameters:\n");
		EA_LOG_NOTICE("\trun_mode: %d\n", params->run_mode);
		EA_LOG_NOTICE("\tcavalry_binary_dir: %s\n", params->cavalry_binary_dir);
		EA_LOG_NOTICE("\ttensor_dir: %s\n", params->tensor_dir);
		EA_LOG_NOTICE("\ttokenizer_json_path: %s\n", params->tokenizer_json_path);
		EA_LOG_NOTICE("\timage_dir: %s\n", params->image_dir);
		EA_LOG_NOTICE("\toutput_dir: %s\n", params->output_dir);
		EA_LOG_NOTICE("\tlog_level: %d\n", params->log_level);
		EA_LOG_NOTICE("\tcanvas_id: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tstream_id: %d\n", params->stream_id);
		EA_LOG_NOTICE("\talways_capture: %d\n", params->always_capture);
		EA_LOG_NOTICE("\tmax_objects: %d\n", params->max_objects);

		EA_R_ASSERT(strlen(params->cavalry_binary_dir) > 0);
		EA_R_ASSERT(strlen(params->tensor_dir) > 0);
		EA_R_ASSERT(strlen(params->tokenizer_json_path) > 0);
		if (params->run_mode == RUN_MODE_FILE) {
			EA_R_ASSERT(strlen(params->image_dir) > 0);
			EA_R_ASSERT(strlen(params->output_dir) > 0);
		}
	} while (0);

	return rval;
}

static int app_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	moondream_params_t moondream_params;

	do {
		EA_R_OK(cv_env_init(app_ctx));

		printf("loading...\n");
		memset(&moondream_params, 0, sizeof(moondream_params_t));
		moondream_params.dir_cavalry_binary = params->cavalry_binary_dir;
		moondream_params.dir_tensor = params->tensor_dir;
		moondream_params.path_tokenizer_json = params->tokenizer_json_path;
		app_ctx->model = moondream_new(&moondream_params);
		EA_R_ASSERT(app_ctx->model != NULL);
		printf("load time %.2f\n", moondream_performance(app_ctx->model)->load_time_us / 1000000.0f);
	} while (0);

	if (rval < 0) {
		if (app_ctx->model) {
			moondream_free(app_ctx->model);
			app_ctx->model = NULL;
		}

		cv_env_deinit(app_ctx);
	}

	return rval;
}

static void app_deinit(app_ctx_t *app_ctx)
{
	if (app_ctx->model) {
		moondream_free(app_ctx->model);
		app_ctx->model = NULL;
	}

	cv_env_deinit(app_ctx);

	memset(app_ctx, 0, sizeof(app_ctx_t));
	EA_LOG_NOTICE("app_deinit\n");
}


static std::string base_name(std::string const &path, std::string const &delims = "/\\")
{
	return path.substr(path.find_last_of(delims) + 1);
}

static std::string remove_extension(std::string const &filename)
{
	std::string::size_type const p(filename.find_last_of('.'));
	return p > 0 && p != std::string::npos ? filename.substr(0, p) : filename;
}

static void show_performance(app_ctx_t *app_ctx)
{
	const moondream_performance_t *performance = moondream_performance(app_ctx->model);
	float image_embedding_time = performance->image_encoder_time_us / 1000000.0f;
	float prefill_time = performance->prefill_time_us / 1000000.0f;
	float decode_time = performance->decode_time_us / 1000000.0f;

	printf("[PERF] Image %.2f s; "
		"Input %.2f s, %.2f token/s; "
		"Output %.2f s, %.2f token/s\n",
		image_embedding_time,
		prefill_time, performance->prefill_token_num / prefill_time,
		decode_time, performance->decode_token_num / decode_time);
}

static int caption(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data,
	const std::string &task, moondream_caption_type_t caption_type)
{
	int rval = 0;
	const char *next_text = NULL;
	std::string text_answer;
	(void)data;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
		}

		if (txt_file.is_open()) {
			txt_file << task << std::endl;
		}

		std::cout << task << ":";
		fflush(stdout);

		EA_R_OK(moondream_caption(app_ctx->model, caption_type));

		std::cout << GREEN;
		do {
			next_text = moondream_text_output(app_ctx->model);
			if (next_text) {
				std::cout << next_text;
				fflush(stdout);
				text_answer += next_text;
			}
		} while (next_text);
		std::cout << RESET << std::endl;

		if (txt_file.is_open()) {
			txt_file << text_answer << std::endl << std::endl;
		}

		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], data.file_path, NULL, DETECTION_CLEAR));
	} while (0);

	return rval;
}

static int caption_short(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data,
	const std::string &task)
{
	return caption(app_ctx, txt_file, data, task, MOONDREAM_CAPTION_SHORT);
}

static int caption_normal(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data,
	const std::string &task)
{
	return caption(app_ctx, txt_file, data, task, MOONDREAM_CAPTION_NORMAL);
}

static int caption_long(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data,
	const std::string &task)
{
	return caption(app_ctx, txt_file, data, task, MOONDREAM_CAPTION_LONG);
}

static int visual_query(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data,
	const std::string &task)
{
	int rval = 0;
	std::string user_input;
	const char *next_text = NULL;
	std::string text_answer;
	int continue_chat = 0;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
		}

		if (txt_file.is_open()) {
			txt_file << task << std::endl;
		}

		std::cout << "[INFO] Type in 'q' to exit the chat." << std::endl;
		do {
			std::cout << "Question: ";
			std::cout << RED;
			std::getline(std::cin, user_input);
			std::cout << RESET;
			if (user_input == "q" || user_input == "quit") {
				break;
			}

			std::cout << "Answer:" << std::endl;
			fflush(stdout);

			EA_R_OK(moondream_visual_query(app_ctx->model, user_input.c_str(), continue_chat));
			continue_chat = 1;

			std::cout << GREEN;
			text_answer.clear();
			do {
				next_text = moondream_text_output(app_ctx->model);
				if (next_text) {
					std::cout << next_text;
					fflush(stdout);
					text_answer += next_text;
				}
			} while (next_text);
			std::cout << RESET << std::endl;

			std::cout << "[INFO] "
				<< moondream_remaining_positions(app_ctx->model)
				<< " tokens left." << std::endl;

			if (txt_file.is_open()) {
				txt_file << user_input << std::endl << text_answer << std::endl << std::endl;
			}
		} while (1);
		EA_R_BREAK();

		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], data.file_path, NULL, DETECTION_CLEAR));
	} while (0);

	return rval;
}

static int visual_query_without_continue_chat(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data,
	const std::string &task)
{
	int rval = 0;
	std::string user_input;
	const char *next_text = NULL;
	std::string text_answer;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
		}

		if (txt_file.is_open()) {
			txt_file << task << std::endl;
		}

		std::cout << "[INFO] Type in 'q' to exit the chat." << std::endl;
		do {
			std::cout << "Question: ";
			std::cout << RED;
			std::getline(std::cin, user_input);
			std::cout << RESET;
			if (user_input == "q" || user_input == "quit") {
				break;
			}

			std::cout << "Answer:" << std::endl;
			fflush(stdout);

			EA_R_OK(moondream_visual_query(app_ctx->model, user_input.c_str(), 0));

			std::cout << GREEN;
			text_answer.clear();
			do {
				next_text = moondream_text_output(app_ctx->model);
				if (next_text) {
					std::cout << next_text;
					fflush(stdout);
					text_answer += next_text;
				}
			} while (next_text);
			std::cout << RESET << std::endl;

			std::cout << "[INFO] "
				<< moondream_remaining_positions(app_ctx->model)
				<< " tokens left." << std::endl;

			if (txt_file.is_open()) {
				txt_file << user_input << std::endl << text_answer << std::endl << std::endl;
			}
		} while (1);
		EA_R_BREAK();

		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], data.file_path, NULL, DETECTION_CLEAR));
	} while (0);

	return rval;
}

static int detect_object(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data,
	const std::string &task)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	std::string file_name;
	std::string user_input;
	const moondream_detections_t *detections = NULL;

	do {
		if (txt_file.is_open()) {
			txt_file << task << std::endl;
		}

		std::cout << "input object name: ";
		std::cout << RED;
		std::getline(std::cin, user_input);
		std::cout << RESET;

		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
			file_name = task + " " + user_input + " " + base_name(data.file_path);
		} else {
			file_name = "";
		}

		detections = moondream_detect_object(app_ctx->model, user_input.c_str(), params->max_objects);

		std::cout << RED << user_input << ": " << detections->detection_num << RESET << std::endl;
		if (txt_file.is_open()) {
			txt_file << user_input << std::endl
				<< detections->detection_num << std::endl << std::endl;
		}

		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], file_name.c_str(), detections, DETECTION_OBJECT));
		std::cout << GREEN << "OBJECT DRAWN" << RESET << std::endl;
	} while (0);

	return rval;
}


static int detect_point(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data,
	const std::string &task)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	std::string file_name;
	std::string user_input;
	const moondream_detections_t *detections = NULL;

	do {
		if (txt_file.is_open()) {
			txt_file << task << std::endl;
		}

		std::cout << "input object name: ";
		std::cout << RED;
		std::getline(std::cin, user_input);
		std::cout << RESET;

		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
			file_name = task + " " + user_input + " " + base_name(data.file_path);
		} else {
			file_name = "";
		}

		detections = moondream_detect_point(app_ctx->model, user_input.c_str(), params->max_objects);

		std::cout << RED << user_input << ": " << detections->detection_num << RESET << std::endl;
		if (txt_file.is_open()) {
			txt_file << user_input << std::endl
				<< detections->detection_num << std::endl << std::endl;
		}

		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], file_name.c_str(), detections, DETECTION_POINT));
		std::cout << GREEN << "POINT DRAWN" << RESET << std::endl;
	} while (0);

	return rval;
}

struct menu_item_s {
	std::string task;
	int (*action)(app_ctx_t *app_ctx,
		std::ofstream &txt_file, ea_img_resource_data_t &data,
		const std::string &task);
};

static std::vector<struct menu_item_s> s_menu = {
	{"CAPTION SHORT", caption_short},   // "\n\nShort caption:"
	{"CAPTION NORMAL", caption_normal}, // "\n\nCaption:"
	{"CAPTION LONG", caption_long},     // "\n\nLong caption:"
	{"VISUAL QUERY", visual_query},     // "\n\nQuestion:{prompt}\n\nAnswer:"
	{"VISUAL QUERY ONCE", visual_query_without_continue_chat},
	{"DETECT OBJECT", detect_object},
	{"DETECT POINT", detect_point},
};

static void show_all_functions()
{
	std::cout << CYAN << "All functions:" << std::endl;
	for (size_t i = 0; i < s_menu.size(); ++i) {
		std::cout << (i + 1) << ". " << s_menu[i].task << std::endl;
	}
	std::cout << RESET;
}

static void show_ui_prompt(app_ctx_t *app_ctx)
{
	app_params_t *params = &app_ctx->params;

	if (params->always_capture) {
		std::cout << "===============================================" << std::endl;
		std::cout << "1~" << s_menu.size() << "(func id) a(all func) q(quit): ";
	} else {
		std::cout << "==============================================================" << std::endl;
		std::cout << "1~" << s_menu.size() << "(func id) c(capture new) a(all func) q(quit): ";
	}
}

static int hold_data(app_ctx_t *app_ctx, std::ofstream &txt_file, ea_img_resource_data_t &data)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	std::string file_name;

	do {
		RVAL_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
		if (params->run_mode == RUN_MODE_FILE) {
			if (data.tensor_group == NULL) {
				printf("All files are handled.\n");
				rval = -1;
				break;
			}
		} else {
			std::cout << BLUE << "New image is captured." << RESET << std::endl;
		}

		if (params->run_mode == RUN_MODE_FILE) {
			EA_R_OK(ea_cvt_color_resize(data.tensor_group[0], moondream_image_tensor(app_ctx->model), EA_COLOR_BGR2RGB, EA_VP));
		} else {
			EA_R_OK(ea_cvt_color_resize(data.tensor_group[0], moondream_image_tensor(app_ctx->model), EA_COLOR_YUV2RGB_NV12, EA_VP));
		}

		printf("prefilling image...\n");
		EA_R_OK(moondream_encode_image(app_ctx->model));
		show_performance(app_ctx);

		if (params->run_mode == RUN_MODE_FILE) {
			file_name = remove_extension(base_name(std::string(data.file_path)));
			file_name = std::string(params->output_dir) + file_name + ".txt";
			if (txt_file.is_open()) {
				txt_file.close();
			}

			txt_file.open(file_name, std::ios_base::out);
			EA_R_ASSERT(txt_file.is_open());
		}
	} while (0);

	return rval;
}

static void drop_data(app_ctx_t *app_ctx, ea_img_resource_data_t &data)
{
	ea_img_resource_drop_data(app_ctx->img_resource, &data);
}

static int select_menu(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_img_resource_data_t data;
	std::ofstream txt_file;
	std::string input;
	size_t select = 0;

	do {
		if (hold_data(app_ctx, txt_file, data) < 0) {
			break;
		}

		EA_R_OK(s_menu[0].action(app_ctx, txt_file, data, s_menu[0].task));

		do {
			show_ui_prompt(app_ctx);
			std::getline(std::cin, input);
			if (input == "a" || input == "A") {
				show_all_functions();
			} else if (input == "c" || input == "C") {
				break;
			} else if (input == "q" || input == "quit") {
				rval = RVAL_QUIT;
			} else {
				try {
					select = std::stoi(input);
					if (select < 1 || select > s_menu.size()) {
						std::cout << "wrong input" << std::endl;
					} else {
						EA_R_OK(s_menu[select - 1].action(app_ctx, txt_file, data,
							s_menu[select - 1].task));
						show_performance(app_ctx);
					}
				} catch (...) {
					std::cout << "wrong input" << std::endl;
				}
			}

			if (rval < 0 || rval == RVAL_QUIT) {
				break;
			}
		} while (1);

		drop_data(app_ctx, data);

		if (rval < 0 || rval == RVAL_QUIT) {
			break;
		}

		if (app_ctx->sig_flag) {
			break;
		}
	} while (1);

	return rval;
}

static int select_menu_always_capture(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_img_resource_data_t data;
	std::ofstream txt_file;
	std::string input;
	size_t select = 0;
	int data_hold = 0;

	do {
		show_ui_prompt(app_ctx);
		std::getline(std::cin, input);
		if (input == "a" || input == "A") {
			show_all_functions();
		} else if (input == "q" || input == "quit") {
			rval = RVAL_QUIT;
		} else {
			try {
				select = std::stoi(input);
				if (select < 1 || select > s_menu.size()) {
					std::cout << "wrong input" << std::endl;
				} else {
					if (hold_data(app_ctx, txt_file, data) < 0) {
						break;
					}

					data_hold = 1;
					EA_R_OK(s_menu[select - 1].action(app_ctx, txt_file, data,
						s_menu[select - 1].task));
					show_performance(app_ctx);

					drop_data(app_ctx, data);
					data_hold = 0;
				}
			} catch (...) {
				std::cout << "wrong input" << std::endl;
			}
		}

		if (data_hold) {
			drop_data(app_ctx, data);
			data_hold = 0;
		}

		if (rval < 0 || rval == RVAL_QUIT) {
			break;
		}

		if (app_ctx->sig_flag) {
			break;
		}
	} while (1);

	return rval;
}

static int app_run_loop(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;

	do {
		show_all_functions();
		if (params->always_capture) {
			EA_R_OK(select_menu_always_capture(app_ctx));
		} else {
			EA_R_OK(select_menu(app_ctx));
		}
	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	app_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&app_ctx, 0, sizeof(app_ctx_t));

	do {
		rval = init_param(argc, argv, &app_ctx.params);
		if (rval < 0) {
			break;
		}

		EA_R_OK(app_init(&app_ctx));
		EA_R_OK(app_run_loop(&app_ctx));
		app_deinit(&app_ctx);
	} while (0);

	if (rval < 0) {
		app_deinit(&app_ctx);
	}

	return rval;
}
