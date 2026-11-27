/*******************************************************************************
 * test_florence2.cpp
 *
 * History:
 *  2024/10/29 - [Du You] created
 *  2025/03/19 - [Du You] modified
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
#include <text_generation.h>
#include <postproc_florence2.h>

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

#define FLORENCE2_ENCODER_TOKEN_BOS "<s>"
#define FLORENCE2_ENCODER_TOKEN_EOS "</s>"

enum {
	RUN_MODE_LIVE,
	RUN_MODE_FILE,
};

enum {
	REGION_BBOX,
	REGION_OCR,
	REGION_POLYGON,
	REGION_BBOX_OR_POLYGON,
	REGION_CLEAR,
};

typedef struct app_params_s {
	int run_mode;
	int canvas_id;
	int stream_id;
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
	text_generation_t *text_generation;
	postproc_florence2_t *postproc;
	ea_img_resource_t *img_resource;
	ea_display_t *display;

	const postproc_florence2_regions_t *regions;
	int region_type;

	bool has_captured;
} app_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static app_ctx_t app_ctx;

int draw_region_ocr(cv::Mat &image, const postproc_florence2_region_t *region,
	int color, int bg_color, int border_color)
{
	int rval = 0;
	enum {
		TOP_LEFT = 0,
		TOP_RIGHT = 1,
		BOTTOM_RIGHT = 2,
		BOTTOM_LEFT = 3,
		POINT_NUM,
	};
    const int font_face = cv::FONT_HERSHEY_SIMPLEX;
    const int text_thickness = 2;
	const int border_thickness = 1;
	cv::Point2f dst_points[POINT_NUM];
	cv::Point2f src_points[POINT_NUM];

	do {
		EA_R_ASSERT(region->point_num == 4);

		dst_points[TOP_LEFT] = cv::Point2f(region->points[TOP_LEFT].x, region->points[TOP_LEFT].y);
		dst_points[TOP_RIGHT] = cv::Point2f(region->points[TOP_RIGHT].x, region->points[TOP_RIGHT].y);
		dst_points[BOTTOM_RIGHT] = cv::Point2f(region->points[BOTTOM_RIGHT].x, region->points[BOTTOM_RIGHT].y);
		dst_points[BOTTOM_LEFT] = cv::Point2f(region->points[BOTTOM_LEFT].x, region->points[BOTTOM_LEFT].y);
		int region_width = (int)cv::norm(dst_points[BOTTOM_RIGHT] - dst_points[BOTTOM_LEFT]);
		int region_height = (int)cv::norm(dst_points[BOTTOM_RIGHT] - dst_points[TOP_RIGHT]);
		int inner_height = std::max(0, region_height - 2 * border_thickness);
		float font_scale = cv::getFontScaleFromHeight(font_face, inner_height, text_thickness) * 0.8;
		int baseline = 0;
		cv::Size text_size = cv::getTextSize(std::string(region->label), font_face, font_scale, text_thickness, &baseline);
		if (text_size.width > region_width) { // adjust font_scale to adapt region width
			font_scale *= (float)region_width / text_size.width;
			text_size = cv::getTextSize(std::string(region->label), font_face, font_scale, text_thickness, &baseline);
		}

		int image_width = std::max(region_width, text_size.width);
		int image_height = region_height;

		cv::Mat text_image = cv::Mat::zeros(image_height, image_width, CV_8UC1);
		cv::rectangle(text_image, cv::Point2i(0, 0), cv::Point2i(region_width, region_height), cv::Scalar(bg_color), cv::FILLED);
		cv::rectangle(text_image, cv::Point2i(0, 0), cv::Point2i(image_width, image_height), cv::Scalar(border_color), border_thickness);
		cv::putText(text_image, std::string(region->label), cv::Point2i(border_thickness, image_height - border_thickness - baseline / 2),
			font_face, font_scale, cv::Scalar(color), text_thickness);

		src_points[BOTTOM_LEFT] = cv::Point2f(0, region_height);
		src_points[TOP_LEFT] = src_points[BOTTOM_LEFT] + cv::Point2f(0, -region_height);
		src_points[TOP_RIGHT] = src_points[BOTTOM_LEFT] + cv::Point2f(region_width, -region_height);
		src_points[BOTTOM_RIGHT] = src_points[BOTTOM_LEFT] + cv::Point2f(region_width, 0);
		cv::Mat transform = cv::getAffineTransform(src_points, dst_points);

		cv::warpAffine(text_image, image, transform, image.size(), cv::INTER_NEAREST , cv::BORDER_TRANSPARENT);
	} while (0);

	return rval;
}

static int draw_region_bbox(cv::Mat &image, const postproc_florence2_region_t *region, int index,
	int bbox_color, int text_color, int text_bg_color, int text_border_color)
{
	int rval = 0;
	enum {
		TOP_LEFT = 0,
		TOP_RIGHT = 1,
		BOTTOM_RIGHT = 2,
		BOTTOM_LEFT = 3,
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

	do {
		EA_R_ASSERT(region->point_num == 4);
		cv::rectangle(image, cv::Point2i(region->points[TOP_LEFT].x, region->points[TOP_LEFT].y),
			cv::Point2i(region->points[BOTTOM_RIGHT].x, region->points[BOTTOM_RIGHT].y), cv::Scalar(bbox_color), bbox_thickness);

		if (region->label == NULL || strlen(region->label) == 0) {
			label = std::to_string(index + 1);
		} else {
			label = std::string(region->label);
		}

		int inner_height = std::max(0, text_region_height - 2 * text_border_thickness);
		float font_scale = cv::getFontScaleFromHeight(font_face, inner_height, text_thickness) * 0.8;
		int baseline = 0;
		cv::Size text_size = cv::getTextSize(label, font_face, font_scale, text_thickness, &baseline);
		textbox_top_left.x = region->points[TOP_LEFT].x;
		if (text_size.height > region->points[TOP_LEFT].y) {
			textbox_top_left.y = region->points[TOP_LEFT].y;
		} else {
			textbox_top_left.y = region->points[TOP_LEFT].y - text_region_height;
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

static int draw_region_polygon(cv::Mat &image, const postproc_florence2_region_t *region,
	int color, int bg_color)
{
	int rval = 0;
	const int thickness = 3;
	std::vector<cv::Point2i> points;

	do {
		for (int i = 0; i < region->point_num; ++i) {
			points.push_back({(int)region->points[i].x, (int)region->points[i].y});
		}

		cv::fillPoly(image, points, cv::Scalar(bg_color));
		cv::polylines(image, points, true, color, thickness);
	} while (0);

	return rval;
}

int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = 0;
	app_ctx_t *app_ctx = (app_ctx_t *)arg;
	const postproc_florence2_regions_t *regions = app_ctx->regions;
	int region_type = app_ctx->region_type;

	cv::Mat image(h, w, CV_8UC1, buffer, pitch);
	int text_color = 31;
	int text_bg_color = 47;
	int ocr_text_bg_color = 42;
	int text_border_color = 31;
	int bbox_color = 47;
	int polygon_color = 31;
	int polygon_bg_color = 46;

	do {
		RVAL_ASSERT(app_ctx != NULL);
		RVAL_ASSERT(rotate_type == 0);
		memset(buffer, 0, h * pitch);

		switch (region_type) {
		case REGION_BBOX:
			for (int i = 0; i < regions->region_num; ++i) {
				EA_R_OK(draw_region_bbox(image, &regions->regions[i], i,
					bbox_color, text_color, text_bg_color, text_border_color));
			}
			break;
		case REGION_OCR:
			for (int i = 0; i < regions->region_num; ++i) {
				EA_R_OK(draw_region_ocr(image, &regions->regions[i],
					text_color, ocr_text_bg_color, text_border_color));
			}
			break;
		case REGION_POLYGON:
			for (int i = 0; i < regions->region_num; ++i) {
				EA_R_OK(draw_region_polygon(image, &regions->regions[i],
					polygon_color, polygon_bg_color));
			}
			break;
		case REGION_BBOX_OR_POLYGON:
			for (int i = 0; i < regions->region_num; ++i) {
				if (regions->regions[i].point_num == 4) {
					EA_R_OK(draw_region_bbox(image, &regions->regions[i], i,
						bbox_color, text_color, text_bg_color, text_border_color));
				} else {
					EA_R_OK(draw_region_polygon(image, &regions->regions[i],
						polygon_color, polygon_bg_color));
				}
			}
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
		{240, 135, 132, 255},	/*!< Red, rgb(240,135,132). */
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
	const postproc_florence2_regions_t *regions, int region_type)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;

	do {
		app_ctx->regions = regions;
		app_ctx->region_type = region_type;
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
};

static void usage(void)
{
	printf("test_florence2:\n");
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
	text_generation_params_t text_generation_params;
	postproc_florence2_params_t postproc_params;
	const size_t *shape = NULL;

	do {
		EA_R_OK(cv_env_init(app_ctx));

		printf("loading...\n");
		memset(&text_generation_params, 0, sizeof(text_generation_params_t));
		text_generation_params.dir_cavalry_binary = params->cavalry_binary_dir;
		text_generation_params.dir_tensor = params->tensor_dir;
		text_generation_params.path_tokenizer_json = params->tokenizer_json_path;
		text_generation_params.token_bos = FLORENCE2_ENCODER_TOKEN_BOS;
		text_generation_params.token_eos = FLORENCE2_ENCODER_TOKEN_EOS;
		app_ctx->text_generation = text_generation_new(&text_generation_params);
		EA_R_ASSERT(app_ctx->text_generation != NULL);
		printf("load time %.2f\n", text_generation_performance(app_ctx->text_generation)->load_time_us / 1000000.0f);

		shape = ea_tensor_shape(text_generation_image_tensor(app_ctx->text_generation));
		memset(&postproc_params, 0, sizeof(postproc_florence2_params_t));
		postproc_params.bins_width = 1000 * shape[EA_W] / 768;
		postproc_params.bins_height = 1000 * shape[EA_H] / 768;
		app_ctx->postproc = postproc_florence2_new(&postproc_params);
		EA_R_ASSERT(app_ctx->postproc != NULL);
	} while (0);

	if (rval < 0) {
		if (app_ctx->text_generation) {
			text_generation_free(app_ctx->text_generation);
			app_ctx->text_generation = NULL;
		}

		if (app_ctx->postproc) {
			postproc_florence2_free(app_ctx->postproc);
			app_ctx->postproc = NULL;
		}

		cv_env_deinit(app_ctx);
	}

	return rval;
}

static void app_deinit(app_ctx_t *app_ctx)
{
	if (app_ctx->text_generation) {
		text_generation_free(app_ctx->text_generation);
		app_ctx->text_generation = NULL;
	}

	if (app_ctx->postproc) {
		postproc_florence2_free(app_ctx->postproc);
		app_ctx->postproc = NULL;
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

static std::string format_prompt(const std::string &chat_template, const std::string &prompt)
{
	size_t prompt_placeholder_len = strlen("{input}");
	std::size_t prompt_pos = chat_template.find("{input}");
	std::string chat_msg = chat_template;

	return chat_msg.replace(prompt_pos, prompt_placeholder_len, prompt);
}

static std::string get_user_input(app_ctx_t *app_ctx, const std::string &task, const std::string &prompt)
{
	std::string text;
	std::string input;
	int select = 0;
	const postproc_florence2_regions_t *regions = app_ctx->regions;

	if (prompt.find("{input}") != std::string::npos) {
		std::cout << "<" << task << ">: " << prompt << std::endl;
		if (prompt.find("region {input}") != std::string::npos) {
			if (regions != NULL && regions->region_num > 0) {
				while (1) {
					std::cout << "input (region id 1~" << regions->region_num << "): ";
					std::getline(std::cin, input);
					try {
						select = std::stoi(input);
						if (select < 1 || select > regions->region_num) {
							std::cout << "wrong input" << std::endl;
							continue;
						}

						input = regions->regions[select - 1].region_text;
						break;
					} catch (...) {
						std::cout << "wrong input" << std::endl;
					}
				}
			} else {
				std::cout << "no region detected, please type in the region text: ";
			}
		} else {
			std::cout << "input: ";
			std::getline(std::cin, input);
		}

		text = format_prompt(prompt, input);
	} else {
		text = prompt;
	}

	return FLORENCE2_ENCODER_TOKEN_BOS + text + FLORENCE2_ENCODER_TOKEN_EOS;
}

static void show_performance(app_ctx_t *app_ctx)
{
	const text_generation_performance_t *performance = text_generation_performance(app_ctx->text_generation);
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

static int new_generate_text(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data, int allow_empty_phrase,
	const std::string &task, const std::string &prompt)
{
	int rval = 0;
	text_generation_encoder_fill_params_t fill_params;
	const char *next_text = NULL;
	std::string text_answer;
	(void)data;
	(void)allow_empty_phrase;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
		}

		std::string input = get_user_input(app_ctx, task, prompt);

		memset(&fill_params, 0, sizeof(text_generation_encoder_fill_params_t));
		fill_params.prompt = input.c_str();
		fill_params.media_update_bitmap = TEXT_GENERATION_MEDIA_TYPE_IMAGE;
		fill_params.max_new_tokens = 0;
		EA_R_OK(text_generation_encoder_fill(app_ctx->text_generation, &fill_params));

		do {
			next_text = text_generation_decoder_text_output(app_ctx->text_generation);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		std::cout << RED << input << RESET << std::endl;
		std::cout << GREEN << text_answer << RESET << std::endl;
		if (txt_file.is_open()) {
			txt_file << "<" << task << ">: "  << input << std::endl << text_answer << std::endl << std::endl;
		}

		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], data.file_path, NULL, REGION_CLEAR));
	} while (0);

	return rval;
}

static int continue_generate_text(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data, int allow_empty_phrase,
	const std::string &task, const std::string &prompt)
{
	int rval = 0;
	text_generation_encoder_fill_params_t fill_params;
	const char *next_text = NULL;
	std::string text_answer;
	(void)data;
	(void)allow_empty_phrase;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
		}

		std::string input = get_user_input(app_ctx, task, prompt);

		memset(&fill_params, 0, sizeof(text_generation_encoder_fill_params_t));
		fill_params.prompt = input.c_str();
		fill_params.media_update_bitmap = 0;
		fill_params.max_new_tokens = 0;
		EA_R_OK(text_generation_encoder_fill(app_ctx->text_generation, &fill_params));

		do {
			next_text = text_generation_decoder_text_output(app_ctx->text_generation);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		std::cout << RED << input << RESET << std::endl;
		std::cout << GREEN << text_answer << RESET << std::endl;
		if (txt_file.is_open()) {
			txt_file << "<" << task << ">: "  << input << std::endl << text_answer << std::endl << std::endl;
		}

		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], data.file_path, NULL, REGION_CLEAR));
	} while (0);

	return rval;
}

static int continue_generate_bboxes(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data, int allow_empty_phrase,
	const std::string &task, const std::string &prompt)
{
	int rval = 0;
	text_generation_encoder_fill_params_t fill_params;
	const char *next_text = NULL;
	std::string text_answer;
	std::string file_name;
	const size_t *shape = NULL;
	size_t image_width;
	size_t image_height;
	app_params_t *params = &app_ctx->params;
	const postproc_florence2_regions_t *regions = NULL;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
			file_name = task + "_" + base_name(data.file_path);
		} else {
			file_name = "";
		}

		std::string input = get_user_input(app_ctx, task, prompt);

		memset(&fill_params, 0, sizeof(text_generation_encoder_fill_params_t));
		fill_params.prompt = input.c_str();
		fill_params.media_update_bitmap = 0;
		fill_params.max_new_tokens = 0;
		EA_R_OK(text_generation_encoder_fill(app_ctx->text_generation, &fill_params));

		do {
			next_text = text_generation_decoder_text_output(app_ctx->text_generation);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		std::cout << RED << input << RESET << std::endl;
#if 0 // for debug
		std::cout << GREEN << text_answer << RESET << std::endl;
#endif
		if (txt_file.is_open()) {
			txt_file << "<" << task << ">: "  << input << std::endl << text_answer << std::endl << std::endl;
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			image_width = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_w);
			image_height = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_h);
		} else {
			shape = ea_tensor_shape(data.tensor_group[0]);
			image_width = shape[EA_W];
			image_height = shape[EA_H];
		}

		regions = postproc_florence2_parse_bboxes(app_ctx->postproc, text_answer.c_str(), image_width, image_height, allow_empty_phrase);
		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], file_name.c_str(), regions, REGION_BBOX));
		std::cout << GREEN << "BBOX DRAWN" << RESET << std::endl;
	} while (0);

	return rval;
}

static int continue_generate_ocr(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data, int allow_empty_phrase,
	const std::string &task, const std::string &prompt)
{
	int rval = 0;
	text_generation_encoder_fill_params_t fill_params;
	const char *next_text = NULL;
	std::string text_answer;
	std::string file_name;
	const size_t *shape = NULL;
	size_t image_width;
	size_t image_height;
	app_params_t *params = &app_ctx->params;
	const postproc_florence2_regions_t *regions = NULL;
	(void)allow_empty_phrase;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
			file_name = task + "_" + base_name(data.file_path);
		} else {
			file_name = "";
		}

		std::string input = get_user_input(app_ctx, task, prompt);

		memset(&fill_params, 0, sizeof(text_generation_encoder_fill_params_t));
		fill_params.prompt = input.c_str();
		fill_params.media_update_bitmap = 0;
		fill_params.max_new_tokens = 0;
		EA_R_OK(text_generation_encoder_fill(app_ctx->text_generation, &fill_params));

		do {
			next_text = text_generation_decoder_text_output(app_ctx->text_generation);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		std::cout << RED << input << RESET << std::endl;
#if 0 // for debug
		std::cout << GREEN << text_answer << RESET << std::endl;
#endif
		if (txt_file.is_open()) {
			txt_file << "<" << task << ">: "  << input << std::endl << text_answer << std::endl << std::endl;
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			image_width = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_w);
			image_height = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_h);
		} else {
			shape = ea_tensor_shape(data.tensor_group[0]);
			image_width = shape[EA_W];
			image_height = shape[EA_H];
		}

		regions = postproc_florence2_parse_ocr(app_ctx->postproc, text_answer.c_str(), image_width, image_height);
		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], file_name.c_str(), regions, REGION_OCR));
		std::cout << GREEN << "OCR DRAWN" << RESET << std::endl;
	} while (0);

	return rval;
}

static int continue_generate_polygons(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data, int allow_empty_phrase,
	const std::string &task, const std::string &prompt)
{
	int rval = 0;
	text_generation_encoder_fill_params_t fill_params;
	const char *next_text = NULL;
	std::string text_answer;
	std::string file_name;
	const size_t *shape = NULL;
	size_t image_width;
	size_t image_height;
	app_params_t *params = &app_ctx->params;
	const postproc_florence2_regions_t *regions = NULL;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
			file_name = task + "_" + base_name(data.file_path);
		} else {
			file_name = "";
		}

		std::string input = get_user_input(app_ctx, task, prompt);

		memset(&fill_params, 0, sizeof(text_generation_encoder_fill_params_t));
		fill_params.prompt = input.c_str();
		fill_params.media_update_bitmap = 0;
		fill_params.max_new_tokens = 0;
		EA_R_OK(text_generation_encoder_fill(app_ctx->text_generation, &fill_params));

		do {
			next_text = text_generation_decoder_text_output(app_ctx->text_generation);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		std::cout << RED << input << RESET << std::endl;
#if 0 // for debug
		std::cout << GREEN << text_answer << RESET << std::endl;
#endif
		if (txt_file.is_open()) {
			txt_file << "<" << task << ">: "  << input << std::endl << text_answer << std::endl << std::endl;
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			image_width = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_w);
			image_height = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_h);
		} else {
			shape = ea_tensor_shape(data.tensor_group[0]);
			image_width = shape[EA_W];
			image_height = shape[EA_H];
		}

		regions = postproc_florence2_parse_polygons(app_ctx->postproc, text_answer.c_str(), image_width, image_height, allow_empty_phrase);
		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], file_name.c_str(), regions, REGION_POLYGON));
		std::cout << GREEN<< "POLYGON DRAWN" << RESET << std::endl;
	} while (0);

	return rval;
}

static int continue_generate_bboxes_or_polygons(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data, int allow_empty_phrase,
	const std::string &task, const std::string &prompt)
{
	int rval = 0;
	text_generation_encoder_fill_params_t fill_params;
	const char *next_text = NULL;
	std::string text_answer;
	std::string file_name;
	const size_t *shape = NULL;
	size_t image_width;
	size_t image_height;
	app_params_t *params = &app_ctx->params;
	const postproc_florence2_regions_t *regions = NULL;
	(void)allow_empty_phrase;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
			file_name = task + "_" + base_name(data.file_path);
		} else {
			file_name = "";
		}

		std::string input = get_user_input(app_ctx, task, prompt);

		memset(&fill_params, 0, sizeof(text_generation_encoder_fill_params_t));
		fill_params.prompt = input.c_str();
		fill_params.media_update_bitmap = 0;
		fill_params.max_new_tokens = 0;
		EA_R_OK(text_generation_encoder_fill(app_ctx->text_generation, &fill_params));

		do {
			next_text = text_generation_decoder_text_output(app_ctx->text_generation);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		std::cout << RED << input << RESET << std::endl;
#if 0 // for debug
		std::cout << GREEN << text_answer << RESET << std::endl;
#endif
		if (txt_file.is_open()) {
			txt_file << "<" << task << ">: "  << input << std::endl << text_answer << std::endl << std::endl;
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			image_width = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_w);
			image_height = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_h);
		} else {
			shape = ea_tensor_shape(data.tensor_group[0]);
			image_width = shape[EA_W];
			image_height = shape[EA_H];
		}

		regions = postproc_florence2_parse_bboxes_or_polygons(app_ctx->postproc, text_answer.c_str(), image_width, image_height);
		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], file_name.c_str(), regions, REGION_BBOX_OR_POLYGON));
		std::cout << GREEN << "BBOX / POLYGON DRAWN" << RESET << std::endl;
	} while (0);

	return rval;
}

static int continue_generate_phrase_grounding(app_ctx_t *app_ctx,
	std::ofstream &txt_file, ea_img_resource_data_t &data, int allow_empty_phrase,
	const std::string &task, const std::string &prompt)
{
	int rval = 0;
	text_generation_encoder_fill_params_t fill_params;
	const char *next_text = NULL;
	std::string text_answer;
	std::string file_name;
	const size_t *shape = NULL;
	size_t image_width;
	size_t image_height;
	app_params_t *params = &app_ctx->params;
	const postproc_florence2_regions_t *regions = NULL;
	(void)allow_empty_phrase;

	do {
		if (data.file_path) {
			std::cout << BLUE << data.file_path << RESET << std::endl;
			file_name = task + "_" + base_name(data.file_path);
		} else {
			file_name = "";
		}

		std::string input = get_user_input(app_ctx, task, prompt);

		memset(&fill_params, 0, sizeof(text_generation_encoder_fill_params_t));
		fill_params.prompt = input.c_str();
		fill_params.media_update_bitmap = 0;
		fill_params.max_new_tokens = 0;
		EA_R_OK(text_generation_encoder_fill(app_ctx->text_generation, &fill_params));

		do {
			next_text = text_generation_decoder_text_output(app_ctx->text_generation);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		std::cout << RED << input << RESET << std::endl;
#if 0 // for debug
		std::cout << GREEN << text_answer << RESET << std::endl;
#endif
		if (txt_file.is_open()) {
			txt_file << "<" << task << ">: "  << input << std::endl << text_answer << std::endl << std::endl;
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			image_width = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_w);
			image_height = (size_t)(ea_display_obj_params(app_ctx->display)->dis_win_h);
		} else {
			shape = ea_tensor_shape(data.tensor_group[0]);
			image_width = shape[EA_W];
			image_height = shape[EA_H];
		}

		regions = postproc_florence2_parse_phrase_grounding(app_ctx->postproc, text_answer.c_str(), image_width, image_height);
		EA_R_OK(draw_detection(app_ctx, data.tensor_group[0], file_name.c_str(), regions, REGION_BBOX));
		std::cout << GREEN << "BBOX DRAWN" << RESET << std::endl;
	} while (0);

	return rval;
}

struct menu_item_s {
	std::string task;
	std::string prompt;
	int allow_empty_phrase;
	int (*action)(app_ctx_t *app_ctx,
		std::ofstream &txt_file, ea_img_resource_data_t &data, int allow_empty_phrase,
		const std::string &task, const std::string &prompt);
};

static std::vector<struct menu_item_s> s_menu = {
	{"CAPTION", "What does the image describe?", 0, new_generate_text},
	{"DETAILED_CAPTION", "Describe in detail what is shown in the image.", 0, continue_generate_text},
	{"MORE_DETAILED_CAPTION", "Describe with a paragraph what is shown in the image.", 0, continue_generate_text},
	{"OD", "Locate the objects with category name in the image.", 0, continue_generate_bboxes},
	{"DENSE_REGION_CAPTION", "Locate the objects in the image, with their descriptions.", 0, continue_generate_bboxes},
	{"REGION_PROPOSAL", "Locate the region proposals in the image.", 1, continue_generate_bboxes},
	{"OCR", "What is the text in the image?", 0, continue_generate_text},
	{"OCR_WITH_REGION", "What is the text in the image, with regions?", 0, continue_generate_ocr},
	{"CAPTION_TO_PHRASE_GROUNDING", "Locate the phrases in the caption: {input}", 0, continue_generate_phrase_grounding},
	{"REFERRING_EXPRESSION_SEGMENTATION", "Locate {input} in the image with mask", 1, continue_generate_polygons},
	{"OPEN_VOCABULARY_DETECTION", "Locate {input} in the image.", 0, continue_generate_bboxes_or_polygons},
	{"REGION_TO_SEGMENTATION", "What is the polygon mask of region {input}", 1, continue_generate_polygons},
	{"REGION_TO_CATEGORY", "What is the region {input}?", 0, continue_generate_text},
	{"REGION_TO_DESCRIPTION", "What does the region {input} describe?", 0, continue_generate_text},
	{"REGION_TO_OCR", "What text is in the region {input}?", 0, continue_generate_text},
};

static void show_all_functions()
{
	std::cout << CYAN << "All functions:" << std::endl;
	for (size_t i = 0; i < s_menu.size(); ++i) {
		std::cout << (i + 1) << ". " << "<" << s_menu[i].task << ">: " << s_menu[i].prompt << std::endl;
	}
	std::cout << RESET;
}

static void show_key_functions()
{
	const std::vector<int> key_function_ids = {5, 8, 9, 10, 12};

	std::cout << CYAN << "Key Functions:" << std::endl;
	for (size_t i = 0; i < key_function_ids.size(); ++i) {
		std::cout << key_function_ids[i] << ". "
			<< "<" << s_menu[key_function_ids[i] - 1].task << ">: "
			<< s_menu[key_function_ids[i] - 1].prompt << std::endl;
	}
	std::cout << RESET;
}

static void show_ui_prompt()
{
	std::cout << "==============================================================" << std::endl;
	std::cout << "1~" << s_menu.size() << "(func id) c(capture new) k(key func) a(all func) q(quit): ";
}

static int select_menu(app_ctx_t *app_ctx, std::ofstream &txt_file, ea_img_resource_data_t &data)
{
	int rval = 0;
	std::string input;
	size_t select = 0;

	do {
		EA_R_OK(s_menu[0].action(app_ctx, txt_file, data,
			s_menu[0].allow_empty_phrase,
			s_menu[0].task, s_menu[0].prompt));

		do {
			show_ui_prompt();
			std::getline(std::cin, input);
			if (input == "k" || input == "K") {
				show_key_functions();
			} else if (input == "a" || input == "A") {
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
						if (s_menu[select - 1].prompt.find("region {input}") != std::string::npos) {
							EA_R_OK(s_menu[5].action(app_ctx, txt_file, data,
								s_menu[5].allow_empty_phrase,
								s_menu[5].task, s_menu[5].prompt));
						}

						EA_R_OK(s_menu[select - 1].action(app_ctx, txt_file, data,
							s_menu[select - 1].allow_empty_phrase,
							s_menu[select - 1].task, s_menu[select - 1].prompt));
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
	} while (0);

	return rval;
}

static int app_run_loop(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	ea_img_resource_data_t data;
	std::string file_name;

	do {
		show_all_functions();

		do {
			RVAL_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
			if (params->run_mode == RUN_MODE_FILE) {
				if (data.tensor_group == NULL) {
					printf("All files are handled.\n");
					break;
				}
			} else {
				std::cout << BLUE << "New image is captured." << RESET << std::endl;
			}

			if (params->run_mode == RUN_MODE_FILE) {
				EA_R_OK(ea_cvt_color_resize(data.tensor_group[0], text_generation_image_tensor(app_ctx->text_generation), EA_COLOR_BGR2RGB, EA_VP));
			} else {
				EA_R_OK(ea_cvt_color_resize(data.tensor_group[0], text_generation_image_tensor(app_ctx->text_generation), EA_COLOR_YUV2RGB_NV12, EA_VP));
			}

			std::ofstream txt_file;
			if (params->run_mode == RUN_MODE_FILE) {
				file_name = remove_extension(base_name(std::string(data.file_path)));
				file_name = std::string(params->output_dir) + file_name + ".txt";
				if (txt_file.is_open()) {
					txt_file.close();
				}

				txt_file.open(file_name, std::ios_base::out);
				EA_R_ASSERT(txt_file.is_open());
			}

			rval = select_menu(app_ctx, txt_file, data);
			if (rval < 0 || rval == RVAL_QUIT) {
				break;
			}

			ea_img_resource_drop_data(app_ctx->img_resource, &data);

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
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
