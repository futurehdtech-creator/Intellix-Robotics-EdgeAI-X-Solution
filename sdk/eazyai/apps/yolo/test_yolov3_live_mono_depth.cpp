/*******************************************************************************
 * test_yolov3_live_mono_depth.cpp
 *
 * History:
 *  2021/06/24  - [Yang Cao] created
 *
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <getopt.h>
#include <opencv2/opencv.hpp>

#include "eazyai.h"
#include "yolo.h"
#include "lib_mono_depth.h"

#define MAX_BACKGROUND_CLUT_NUM (255)
#define MAX_PATH_STRLEN (256)

#define DEFAULT_PIP_H (270)
#define DEFAULT_PIP_W (480)

#define DEF_W (2592)
#define DEF_H (1944)
#define DEF_FLOCAL (0.0072)
#define MAX_FOCAL (10000)
#define MAX_W_H (10000)
#define PIXEL_SIZE (1.62)
#define MAX_UNIT_SIZE (10000)
#define UM_TO_METER (1000000)
#define MAX_DIST_COEFF (100)
#define MAX_QUEUE_NUM (10)
#define DEF_QUEUE_NUM (3)
#define MAX_PITCH (180)
#define UINT16_MAX_VALUE ((1 << 16) - 1)
#define CLUT_TRANSPARENT_ALPHA (0)
#define CLUT_NON_TRANSPARENT_ALPHA (255)
#define U8_BYTE_NUM (1)
#define DEFAULT_OVERLAY_POINT_RAD (2)
#define DEFAULT_TRANSPARENCY (210)
#define DEFAULT_OVERLAY_BBOX_WIDTH (2)
#define MAX_HEIGHT (6)

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
};

typedef struct color_element_s {
	u8 r;
	u8 g;
	u8 b;
	u8 reserve;
} color_element_t;

enum avaliable_color_list {
	COLOR_RED = 0,
	COLOR_LIME = 1,
	COLOR_BLUE = 2,
	COLOR_MAGENTA = 3,
	COLOR_SPRING_GREEN = 4,
	COLOR_MEDIUM_SLATE_BLUE = 5,
	COLOR_YELLOW = 6,
	COLOR_DARK_ORANGE = 7,
	COLOR_CYAN = 8,
	COLOR_GREEN = 9,
	COLOR_BLUE_VIOLET = 10,
	COLOR_VIOLET = 11,
	COLOR_DEEP_PINK = 12,
	COLOR_NAVY = 13,
	COLOR_MAROON = 14,
	COLOR_PURPLE = 15,
	COLOR_SALMON = 16,
	COLOR_OLIVE = 17,
	COLOR_MOCCASIN = 18,
	COLOR_TEAL = 19,
	COLOR_GRAY = 20,
	COLOR_WHITE = 21,
	COLOR_BLACK = 22,
	AVALIABLE_COLOR_NUM
};

enum item_color {
	BACKGROUND,
	BBOX,
	PIP_KEY_POINT,
	CLUT_NUM
};

static color_element_t avaliable_colors[AVALIABLE_COLOR_NUM] = {
	[COLOR_RED] = {.r = 255, .g = 0, .b = 0, .reserve = 0},
	[COLOR_LIME] = {.r = 0, .g = 0, .b = 255, .reserve = 0},
	[COLOR_BLUE] = {.r = 0, .g = 255, .b = 255, .reserve = 0},
	[COLOR_MAGENTA] = {.r = 255, .g = 0, .b = 255, .reserve = 0},
	[COLOR_SPRING_GREEN] = {.r = 0, .g = 255, .b = 127, .reserve = 0},
	[COLOR_MEDIUM_SLATE_BLUE] = {.r = 127, .g = 127, .b = 255, .reserve = 0},
	[COLOR_YELLOW] = {.r = 255, .g = 255, .b = 0, .reserve = 0},
	[COLOR_DARK_ORANGE] = {.r = 255, .g = 127, .b = 0, .reserve = 0},
	[COLOR_CYAN] = {.r = 0, .g = 255, .b = 255, .reserve = 0},
	[COLOR_GREEN] = {.r = 0, .g = 127, .b = 0, .reserve = 0},
	[COLOR_BLUE_VIOLET] = {.r = 127, .g = 0, .b = 255, .reserve = 0},
	[COLOR_VIOLET] = {.r = 255, .g = 127, .b = 255, .reserve = 0},
	[COLOR_DEEP_PINK] = {.r = 255, .g = 0, .b = 127, .reserve = 0},
	[COLOR_NAVY] = {.r = 0, .g = 0, .b = 127, .reserve = 0},
	[COLOR_MAROON] = {.r = 127, .g = 0, .b = 0, .reserve = 0},
	[COLOR_PURPLE] = {.r = 127, .g = 0, .b = 127, .reserve = 0},
	[COLOR_SALMON] = {.r = 255, .g = 127, .b = 127, .reserve = 0},
	[COLOR_OLIVE] = {.r = 127, .g = 127, .b = 0, .reserve = 0},
	[COLOR_MOCCASIN] = {.r = 255, .g = 255, .b = 180, .reserve = 0},
	[COLOR_TEAL] = {.r = 0, .g = 127, .b = 127, .reserve = 0},
	[COLOR_GRAY] = {.r = 127, .g = 127, .b = 127, .reserve = 0},
	[COLOR_WHITE] = {.r = 255, .g = 255, .b = 255, .reserve = 0},
	[COLOR_BLACK] = {.r = 0, .g = 0, .b = 0, .reserve = 0},
};

static color_element_t item_color_clut[CLUT_NUM] = {
	[BACKGROUND] = avaliable_colors[COLOR_WHITE],
	[BBOX] = avaliable_colors[COLOR_WHITE],
	[PIP_KEY_POINT] = avaliable_colors[COLOR_RED]
};

typedef struct live_params_s {
	char model_path[MAX_PATH_STRLEN + 1];
	char label_path[MAX_PATH_STRLEN + 1];
	const char *input_name;
	const char *output_name[YOLO_FEATURE_MAP_NUM];
	char anchor_path[MAX_PATH_STRLEN + 1];
	int output_number;
	uint32_t width;
	uint32_t height;
	float conf_threshold;
	float nms_threshold;
	uint32_t class_num;
	int tiny_enable;
	int yolov5_enable;
	uint32_t canvas_id;
	int log_level;
	int rgb_type;
	int stream_id;
	int draw_mode;
	int pip_h;
	int pip_w;
	int pip_boarder;
	uint8_t mask_transparency;
	mono_param_ctx_t *mono_param_ctx;
} live_params_t;

typedef struct live_picture_s {
	cv::Mat draw_mat;
	cv::Mat idx_pip_g;
	cv::Mat mask_g;
} live_picture_t;

typedef struct live_ctx_s {
	int sig_flag;
	ea_img_resource_t *img_resource;
	uint32_t dsp_pts;
	yolo_ctx_t *yolo_ctx;
	yolo_result_t net_result;
	ea_display_t *display;
	live_picture_t *picture;
} live_ctx_t;

#define NO_ARG 0
#define HAS_ARG 1
enum numeric_short_options {
	INPUT,
	OUTPUT,
	IMAGE_WIDTH,
	IMAGE_HEIGHT,
	TINY_ENABLE,
	YOLOV5_ENABLE,
	DRAW_MODE,
	STREAM_ID,
	SPECIFY_UNIT_SIZE,
	SPECIFY_PHYSIC_W,
	SPECIFY_FX,
	SPECIFY_FY,
	SPECIFY_CX,
	SPECIFY_CY,
	SPECIFY_K1,
	SPECIFY_K2,
	SPECIFY_K3,
	SPECIFY_P1,
	SPECIFY_P2,
	SPECIFY_USE_CALIB,
	SPECIFY_USE_AVG ,
	SPECIFY_USE_QUEUE_NUM,
	SPECIFY_RES,
	SPECIFY_FOCAL_LENGHT,
	PIP_H,
	PIP_W,
	SPECIFY_USE_PHYSIC,
	SPECIFY_PITCH,
	SPECIFY_OPTICAL_HEIGHT,
	SPECIFY_USE_BOX,
	SPECIFY_WIDTH,
	SPECIFY_HEIGHT
};

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
EA_MEASURE_TIME_DECLARE();
static live_ctx_t live_ctx;

#define LINE_NUM (4)

static void gen_pip_img(cv::Mat &img)
{
	int i = 0, j = 0, c = 0;
	int height = img.rows;
	int width = img.cols;
	int chan = 3;
	int step_r = (int)((float)(height) / ((float)LINE_NUM + 0.5f));
	int line_thickness = width >> 8;
	int r = height;
	int brightness = 128;
	cv::Point line_start(0, 0);
	cv::Point line_end(width, 0);

	for (i = 0; i < img.rows; ++i) {
		for (j = 0; j < img.cols; ++j) {
			for (c = 0; c < chan; ++c) {
				*(img.ptr<uint8_t>(i, j) + c) = brightness;
			}
		}
	}

	for (i = 0; i <= LINE_NUM; ++i) {
		line_start.y = r;
		line_end.y = r;
		cv::line(img, line_start, line_end, cv::Scalar(100, 255, 100),
			line_thickness); //cv::LINE_AA
		line_start.y -= line_thickness * 4;
		cv::putText(img, " " + std::to_string(i * 2) + "m",
			line_start, cv::FONT_HERSHEY_SIMPLEX , 0.9f,
			cv::Scalar(100, 255, 100), std::max(1, line_thickness));
		r -= step_r;
	}
	line_start.x = width / 2;
	line_end.x = width / 2;
	line_start.y = 0;
	line_end.y = 0;
	for (i = 0; i < (int)(height / line_thickness); ++i) {
		line_start.y += line_thickness << 1;
		line_end.y = line_start.y + (line_thickness >> 1);
		if (i % 2 == 0) {
			cv::line(img, line_start, line_end, cv::Scalar(100, 255, 100),
				std::max(1, line_thickness));
		}
	}

	return;
}

static int get_element_idx(ea_display_rgba_t *bgra, ea_display_rgba_t *clut,
	uint16_t count, uint8_t *element_idx)
{
	uint8_t i;
	int existed_flag = 0;

	for (i = 0; i < count; ++i) {
		existed_flag = (bgra->b == clut->b) &&
			(bgra->g == clut->g) &&
			(bgra->r == clut->r);
		if (existed_flag) {
			break;
		} else {
			++clut;
		}
	}

	if (existed_flag) {
		*element_idx = i;
	} else {
		*element_idx = count;
		clut->b = bgra->b;
		clut->g = bgra->g;
		clut->r = bgra->r;
		clut->a = bgra->a;
	}

	return existed_flag;
}

static int gen_color_table(cv::Mat &img, ea_display_rgba_t *clut,
	cv::Mat &idx, uint8_t max_color_num, uint16_t offset, uint16_t *count,
	uint8_t alpha)
{
	int i, j;
	int rval = EA_SUCCESS;
	int chans = img.channels();
	int cols = img.cols;
	int rows = img.rows;
	uint8_t *img_ptr = NULL;
	uint8_t *idx_ptr = NULL;
	ea_display_rgba_t bgra;
	int existed_flag = 0;
	uint8_t element_idx = 0;
	ea_display_rgba_t *clut_offset = clut + offset;
	uint8_t max_color_num_offset = max_color_num - offset;

	do {
		printf("[INFO] Background img info: cols %u, rows %u, chans %u\n",
			cols, rows, chans);
		RVAL_ASSERT(chans == 3);
		RVAL_ASSERT(count);
		RVAL_ASSERT(offset < MAX_BACKGROUND_CLUT_NUM);
		*count = 0;
		for (i = 0; i < rows; ++i) {
			img_ptr = img.ptr<uint8_t>(i);
			idx_ptr = idx.ptr<uint8_t>(i);
			for (j = 0; j < cols; ++j) {
				bgra.b = *(img_ptr++);
				bgra.g = *(img_ptr++);
				bgra.r = *(img_ptr++);
				bgra.a = alpha;
				existed_flag = get_element_idx(&bgra, clut_offset, *count, &element_idx);
				if (!existed_flag) {
					++*count;
				}
				*(idx_ptr++) = element_idx + offset;
				if (*count >= max_color_num_offset - 1) {
					break;
				}
			}
			if (*count >= max_color_num_offset - 1) {
				printf("Image color num should be smaller than %d\n", max_color_num_offset - 1);
				rval = EA_FAIL;
				break;
			}
		}
	} while (0);
	printf("[INFO] Found color number: [%u]\n", *count);

	return rval;
}

static void reconstruct_background_img(ea_display_rgba_t *clut, cv::Mat &idx)
{
	int i, j;
	uint8_t *img_ptr = NULL;
	uint8_t *idx_ptr = NULL;
	uint8_t idx_num = 0;
	int cols = idx.cols;
	int rows = idx.rows;
	cv::Mat img(rows, cols, CV_8UC(3));

	for (i = 0; i < rows; ++i) {
		img_ptr = img.ptr<uint8_t>(i);
		idx_ptr = idx.ptr<uint8_t>(i);
		for (j = 0; j < cols; ++j) {
			idx_num = *idx_ptr - CLUT_NUM;
			*(img_ptr++) = clut[idx_num].b;
			*(img_ptr++) = clut[idx_num].g;
			*(img_ptr++) = clut[idx_num].r;
			idx_ptr++;
		}
	}
	cv::imwrite("img_reconstruct.jpg", img);

	return;
}

static int init_color_table(live_ctx_t *live_ctx, live_params_t *param,
	ea_display_rgba_t *colors_table, int color_num, uint8_t mask_transparency)
{
	int i, chan = 3, rval = EA_SUCCESS;
	cv::Mat bg_img, pip_img;
	ea_display_obj_params_t *display_params = NULL;
	uint16_t pip_color_num = 0;
	uint32_t boarder = param->pip_boarder;

	do {
		RVAL_ASSERT(color_num <= MAX_BACKGROUND_CLUT_NUM);
		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);

		/* Init color and alpha table */
		for (i = BACKGROUND; i < CLUT_NUM; ++i) {
			colors_table[i].r = item_color_clut[i].r;
			colors_table[i].g = item_color_clut[i].g;
			colors_table[i].b = item_color_clut[i].b;
			colors_table[i].a = CLUT_TRANSPARENT_ALPHA;
		}
		colors_table[BBOX].a = CLUT_NON_TRANSPARENT_ALPHA;
		colors_table[PIP_KEY_POINT].a = CLUT_NON_TRANSPARENT_ALPHA;

		pip_img = cv::Mat::zeros(param->pip_h, param->pip_w, CV_8UC(chan));
		gen_pip_img(pip_img);
		cv::Mat idx(pip_img.rows, pip_img.cols, CV_8UC(1)), idx_resize;
		RVAL_OK(gen_color_table(pip_img, colors_table, idx,
			MAX_BACKGROUND_CLUT_NUM, CLUT_NUM, &pip_color_num, mask_transparency));
			RVAL_ASSERT(live_ctx->display != NULL);
		display_params = ea_display_obj_params(live_ctx->display);
		cv::resize(idx, idx_resize, cv::Size(param->pip_w,
			param->pip_h), 0, 0, cv::INTER_NEAREST);
			cv::copyMakeBorder(idx_resize, live_ctx->picture->idx_pip_g, boarder,
			display_params->dis_win_h - param->pip_h - boarder, boarder,
			display_params->dis_win_w - param->pip_w - boarder,
			cv::BORDER_CONSTANT, 0);
		if (param->log_level == EA_LOG_LEVEL_DEBUG) {
			reconstruct_background_img(colors_table + CLUT_NUM, live_ctx->picture->idx_pip_g);
		}
		cv::Mat zeros = cv::Mat::zeros(param->pip_h, param->pip_w, CV_8UC1);
		cv::copyMakeBorder(zeros, live_ctx->picture->mask_g, boarder,
			display_params->dis_win_h - param->pip_h - boarder, boarder,
			display_params->dis_win_w - param->pip_w - boarder,
			cv::BORDER_CONSTANT, 1);

	} while (0);

	return rval;
}

static int cv_env_init(live_ctx_t *live_ctx, live_params_t *params)
{
	int rval = 0;
	int env_ret = -1;
	int features = 0;
	ea_display_rgba_t colors_table[MAX_BACKGROUND_CLUT_NUM];

	int clut_color_num = MAX_BACKGROUND_CLUT_NUM;

	do {
		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;
		if (params->draw_mode == DRAW_MODE_VOUT) {
			features |= EA_ENV_ENABLE_OSD_VOUT;
		} else {
			features |= EA_ENV_ENABLE_OSD_STREAM;
		}

		RVAL_OK(ea_env_open(features));

		live_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		RVAL_ASSERT(live_ctx->img_resource != NULL);
		if (params->draw_mode == DRAW_MODE_VOUT) {
			live_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_256_COLORS, NULL);
		} else {
			live_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_256_COLORS, NULL);
		}
		RVAL_ASSERT(live_ctx->display != NULL);
		RVAL_OK(init_color_table(live_ctx, params, colors_table, clut_color_num, params->mask_transparency));
		RVAL_OK(ea_display_set_256_colors_table(live_ctx->display, colors_table, clut_color_num));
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
	ea_display_free(live_ctx->display);
	live_ctx->display = NULL;
	ea_img_resource_free(live_ctx->img_resource);
	live_ctx->img_resource = NULL;
	ea_env_close();
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch,
	int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	live_ctx_t *live_ctx = (live_ctx_t *)arg;
	cv::Mat src_img = live_ctx->picture->draw_mat;
	cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);

	do {
		RVAL_ASSERT(live_ctx != NULL);
		RVAL_ASSERT(rotate_type == 0);
		RVAL_ASSERT(src_img.cols * src_img.rows * src_img.elemSize() ==
			(long unsigned int)(h * w * U8_BYTE_NUM));
		cv::resize(live_ctx->picture->draw_mat, dst_img, cv::Size(w,h), 0, 0, cv::INTER_NEAREST);

	} while (0);

	return rval;
}

static void cover_pip(live_ctx_t *live_ctx,
	cv::Mat &input, cv::Mat &output)
{
	cv::Mat mask, mix;
	cv::multiply(input, live_ctx->picture->mask_g, mix, 1, CV_8UC1);
	cv::add(live_ctx->picture->idx_pip_g, mix, output);

	return;
}

static struct option long_options[] = {
	{"cavalry-bin", HAS_ARG, 0, 'b'},
	{"in", HAS_ARG, 0, INPUT},
	{"out", HAS_ARG, 0, OUTPUT},
	{"source-id", HAS_ARG, 0, 'i'},
	{"rgb-type", HAS_ARG, 0, 't'},
	{"conf_threshold", HAS_ARG, 0, 'f'},
	{"width", HAS_ARG, 0, IMAGE_WIDTH},
	{"heigth", HAS_ARG, 0, IMAGE_HEIGHT},
	{"class", HAS_ARG, 0, 'c'},
	{"nms_threshold", HAS_ARG, 0, 'n'},
	{"label_file", HAS_ARG, 0, 'l'},
	{"anchors", HAS_ARG, 0, 'a'},
	{"tiny", NO_ARG, 0, TINY_ENABLE},
	{"yolov5", NO_ARG, 0, YOLOV5_ENABLE},
	{"verbose", HAS_ARG, 0, 'v'},
	{"help", NO_ARG, 0, 'h'},
	{"draw_mode", HAS_ARG, 0, DRAW_MODE},
	{"stream_id", HAS_ARG, 0, STREAM_ID},
	{"unit-size",HAS_ARG, 0, SPECIFY_UNIT_SIZE},
	{"physic-width",HAS_ARG, 0, SPECIFY_PHYSIC_W},
	{"fx", HAS_ARG, 0, SPECIFY_FX},
	{"fy", HAS_ARG, 0, SPECIFY_FY},
	{"cx", HAS_ARG, 0, SPECIFY_CX},
	{"cy", HAS_ARG, 0, SPECIFY_CY},
	{"k1", HAS_ARG, 0, SPECIFY_K1},
	{"k2", HAS_ARG, 0, SPECIFY_K2},
	{"k3", HAS_ARG, 0, SPECIFY_K3},
	{"p1", HAS_ARG, 0, SPECIFY_P1},
	{"p2", HAS_ARG, 0, SPECIFY_P2},
	{"use-calib", NO_ARG, 0, SPECIFY_USE_CALIB},
	{"use-avg", NO_ARG, 0, SPECIFY_USE_AVG },
	{"queue-num", HAS_ARG, 0, SPECIFY_USE_QUEUE_NUM},
	{"res", HAS_ARG, 0, SPECIFY_RES},
	{"focal-lenght", HAS_ARG, 0, SPECIFY_FOCAL_LENGHT},
	{"pip_h", HAS_ARG, 0, PIP_H},
	{"pip_w", HAS_ARG, 0, PIP_W},
	{"physic", NO_ARG, 0, SPECIFY_USE_PHYSIC},
	{"pitch", HAS_ARG, 0, SPECIFY_PITCH},
	{"optical-height", HAS_ARG, 0, SPECIFY_OPTICAL_HEIGHT},
	{"use-box",	NO_ARG, 0, SPECIFY_USE_BOX},
	{"mono-width", HAS_ARG, 0, SPECIFY_WIDTH},
	{"mono-height", HAS_ARG, 0, SPECIFY_HEIGHT},
	{0, 0, 0, 0},
};

static const char *short_options = "b:i:t:f:c:n:l:a:v:h";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "network binary, generated by cavalry_gen"},
	{"", "\t\tinput port name, initial network input, specify after network"},
	{"", "\toutput port name, \n\t\t\tfor multi output network, output order is command order, "
		"specify after network"},
	{"", "\tset live input data source canvas id, "},
	{"", "\toutput data color space type, 0=RGB, 1=BGR, default is RGB"},
	{"", "object confidence threshold"},
	{"", "\tnetwork input width"},
	{"", "\tnetwork input height"},
	{"", "\tclass number"},
	{"", "nms threshold"},
	{"", "\tlabel file default=COCO dataset"},
	{"", "\tanchor file"},
	{"", "\trun tiny yolov3"},
	{"", "\trun yolov5 layer"},
	{"", "\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\tprint help info"},
	{"", "\tdraw mode, 0=draw on VOUT, 1=draw on stream."},
	{"", "\tstream ID to draw."},

	// Mono depth param
	{"", "\tspeicify unit size"},
	{"", "speicify physic width"},
	{"", "\t\tspecify x focal"},
	{"", "\t\tspecify y focal"},
	{"", "\t\tspecify x center"},
	{"", "\t\tspecify y center"},
	{"", "\t\tspecify distort k1 coefficient"},
	{"", "\t\tspecify distort k2 coefficient"},
	{"", "\t\tspecify distort k3 coefficient"},
	{"", "\t\tspecify distort p1 coefficient"},
	{"", "\t\tspecify distort p2 coefficient"},
	{"", "\tspecify to use calibration parameters"},
	{"", "\tspecify to use average depth info"},
	{"", "\tspecify queue number"},
	{"", "\tspeicify res"},
	{"", "speicify focal length"},
	{"", "\tThe height of the PIP, default is 270."},
	{"", "\tThe height of the PIP, default is 480."},
	{"", "\tspecify to use physic parameter"},
	{"", "\tspecify pitch"},
	{"", "specify optical center height"},
	{"", "\tspecify to use bbox"},
	{"", "\tspecify mono depth width, should be max width of sensor resolution"},
	{"", "specify mono depth height, should be max height of sensor resolution"},
};

static void usage(void)
{
	printf("test_yolov3_live_mono_depth usage:\n");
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
}

static int parse_param(int argc, char **argv, live_params_t *params)
{
	int ch = 0;
	int value = 0;
	float fvalue = 0.0;
	int option_index = 0;
	int rval = 0;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
				case 'b':
					value = strlen(optarg);
					if (value >= MAX_PATH_STRLEN) {
						printf("Filename [%s] is too long [%u] (>%u).\n", optarg, value, MAX_PATH_STRLEN);
						return -1;
					}
					snprintf(params->model_path, MAX_PATH_STRLEN, "%s", optarg);
					printf("Cavalry Bin: [%s]\n", params->model_path);
					break;
				case INPUT:
					value = strlen(optarg);
					if (value > MAX_PATH_STRLEN) {
						printf("io pair [%s] is too long [%u] (>%u).\n",
								optarg,
								value,
								MAX_PATH_STRLEN);
						return -1;
					}
					params->input_name = optarg;
					printf("[%s] input name: %s\n", __FUNCTION__, params->input_name);
					break;
				case OUTPUT:
					params->output_name[params->output_number] = optarg;
					params->output_number++;
					break;
				case 'i':
					params->canvas_id = atoi(optarg);
					printf("Input canvas id = %d\n", params->canvas_id);
					break;
				case 't':
					params->rgb_type = atoi(optarg);
					printf("RGB data color space type = %d\n", params->rgb_type);
					break;
				case 'h':
					usage();
					return -1;
					break;
				case 'f':
					params->conf_threshold = atof(optarg);
					break;
				case IMAGE_WIDTH:
					value = atoi(optarg);
					if (value <= 0) {
						printf("width should be bigger than 0\n");
						return -1;
					}
					params->width = value;
					break;
				case IMAGE_HEIGHT:
					value = atoi(optarg);
					if (value <= 0) {
						printf("height should be bigger than 0\n");
						return -1;
					}
					params->height = value;
					break;
				case 'c':
					value = atoi(optarg);
					if (value <= 0) {
						printf("num_classes should be bigger than 0\n");
						return -1;
					}
					params->class_num = value;
					break;
				case 'n':
					fvalue = atof(optarg);
					if (fvalue < 0 || fvalue > 1) {
						printf("invalid iteration number [%f], should be within [0, 1]\n",
								fvalue);
						return -1;
					}
					params->nms_threshold = fvalue;
					break;
				case 'a':
					value = strlen(optarg);
					if (value >= MAX_PATH_STRLEN) {
						printf("file name length [%d] should not bigger than [%d]\n",
							value, MAX_PATH_STRLEN);
						return -1;
					}
					snprintf(params->anchor_path, MAX_PATH_STRLEN, "%s", optarg);
					break;
				case 'l':
					value = strlen(optarg);
					if (value >= MAX_PATH_STRLEN) {
						printf("file name length [%d] should not bigger than [%d]\n",
							value, MAX_PATH_STRLEN);
						return -1;
					}
					snprintf(params->label_path, MAX_PATH_STRLEN, "%s", optarg);
					break;
				case TINY_ENABLE:
					params->tiny_enable = 1;
					break;
				case YOLOV5_ENABLE:
					params->yolov5_enable = 1;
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
					params->stream_id = atoi(optarg);
					if (params->stream_id < 0) {
						printf("stream ID is wrong, %d\n", params->stream_id);
						rval = -1;
						break;
					}
					break;
				case SPECIFY_FOCAL_LENGHT:
					fvalue = atof(optarg);
					if (fvalue > MAX_FOCAL || fvalue < 0.0f) {
						printf("focal length [%f] must be [0~%d].\n", fvalue,
							MAX_FOCAL);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->config.focal_length = fvalue;
					break;
				case SPECIFY_PHYSIC_W:
					fvalue = atof(optarg);
					if (fvalue > MAX_W_H || fvalue < 0.0f) {
						printf("physic width [%f] must be [0~%d].\n", fvalue,
							MAX_W_H);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->config.phy_w = fvalue;
					break;
				case SPECIFY_UNIT_SIZE:
					fvalue = atof(optarg);
					if (fvalue > MAX_UNIT_SIZE || fvalue < 0.0f) {
						printf("unit size [%f] must be [0~%d].\n", fvalue,
							MAX_UNIT_SIZE);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->config.unit_pixel_w = fvalue / UM_TO_METER;
					break;
				case SPECIFY_RES:
					fvalue = atof(optarg);
					if (fvalue > MAX_UNIT_SIZE || fvalue < 0.0f) {
						printf("res [%f] must be [0~%d].\n", fvalue,
							MAX_UNIT_SIZE);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->config.res = fvalue;
					break;
				case SPECIFY_FX:
					fvalue = atof(optarg);
					if (fvalue > MAX_FOCAL || fvalue < 0.0f) {
						printf("fx should be [0~%d]\n", MAX_FOCAL);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.cali[0] = fvalue;
					break;
				case SPECIFY_FY:
					fvalue = atof(optarg);
					if (fvalue > MAX_FOCAL || fvalue < 0.0f) {
						printf("fy should be [0~%d]\n", MAX_FOCAL);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.cali[4] = fvalue;
					break;
				case SPECIFY_CX:
					fvalue = atof(optarg);
					if (fvalue > MAX_FOCAL || fvalue < 0.0f) {
						printf("cx should be [0~%d]\n", MAX_W_H);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.cali[2] = fvalue;
					break;
				case SPECIFY_CY:
					fvalue = atof(optarg);
					if (fvalue > MAX_FOCAL || fvalue < 0.0f) {
						printf("cy should be [0~%d]\n", MAX_W_H);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.cali[5] = fvalue;
					break;
				case SPECIFY_K1:
					fvalue = atof(optarg);
					if (fvalue > MAX_DIST_COEFF || fvalue < -MAX_DIST_COEFF) {
						printf("k1 should be [%d~%d]\n", -MAX_DIST_COEFF, MAX_DIST_COEFF);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.distort[0] = fvalue;
					break;
				case SPECIFY_K2:
					fvalue = atof(optarg);
					if (fvalue > MAX_DIST_COEFF || fvalue < -MAX_DIST_COEFF) {
						printf("k2 should be [%d~%d]\n", -MAX_DIST_COEFF, MAX_DIST_COEFF);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.distort[1] = fvalue;
					break;
				case SPECIFY_K3:
					fvalue = atof(optarg);
					if (fvalue > MAX_DIST_COEFF || fvalue < -MAX_DIST_COEFF) {
						printf("k3 should be [%d~%d]\n", -MAX_DIST_COEFF, MAX_DIST_COEFF);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.distort[4] = fvalue;
					break;
				case SPECIFY_P1:
					fvalue = atof(optarg);
					if (fvalue > MAX_DIST_COEFF || fvalue < -MAX_DIST_COEFF) {
						printf("p1 should be [%d~%d]\n", -MAX_DIST_COEFF, MAX_DIST_COEFF);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.distort[2] = fvalue;
					break;
				case SPECIFY_P2:
					fvalue = atof(optarg);
					if (fvalue > MAX_DIST_COEFF || fvalue < -MAX_DIST_COEFF) {
						printf("p2 should be [%d~%d]\n", -MAX_DIST_COEFF, MAX_DIST_COEFF);
						rval = EA_FAIL;
						break;
					}
					params->mono_param_ctx->calib.distort[3] = fvalue;
					break;
				case SPECIFY_USE_CALIB:
					params->mono_param_ctx->use_calib = 1;
					break;
				case SPECIFY_USE_AVG :
					params->mono_param_ctx->use_average = 1;
					break;
				case SPECIFY_USE_QUEUE_NUM:
					value = atoi(optarg);
					if (value > MAX_QUEUE_NUM || value < 0) {
						printf("queue number [%d] must be [0~%d].\n", value,
							MAX_QUEUE_NUM);
						rval = -1;
						break;
					}
					params->mono_param_ctx->queue_num = value;
					break;
				case PIP_H:
					value = atoi(optarg);
					if (value < 0 || value > UINT16_MAX_VALUE) {
						printf("pip height [%d] should not be [0 ~ %d].\n", value, UINT16_MAX_VALUE);
						rval = EA_FAIL;
						break;
					}
					params->pip_h = (uint16_t)value;
					printf("pip_h = %d.\n", params->pip_h);
					break;
				case PIP_W:
					value = atoi(optarg);
					if (value < 0 || value > UINT16_MAX_VALUE) {
						printf("pip width [%d] should not be [0 ~ %d].\n", value, UINT16_MAX_VALUE);
						rval = EA_FAIL;
						break;
					}
					params->pip_w = (uint16_t)value;
					printf("pip_w= %d.\n", params->pip_w);
					break;
				case SPECIFY_USE_PHYSIC :
					params->mono_param_ctx->phsic = 1;
					break;
				case SPECIFY_PITCH:
					fvalue = atof(optarg);
					if (fvalue > MAX_PITCH || fvalue < 0) {
						printf("pitch should be [0~%d]\n", MAX_PITCH);
						rval = -1;
						break;
					}
					params->mono_param_ctx->calib.pitch = fvalue / 180 * CV_PI;
					break;
				case SPECIFY_OPTICAL_HEIGHT:
					fvalue = atof(optarg);
					if (fvalue > MAX_HEIGHT || fvalue < 0.0) {
						printf("optical height should be [0~%d]\n", MAX_HEIGHT);
						rval = -1;
						break;
					}
					params->mono_param_ctx->calib.optical_height = fvalue;
					break;
				case SPECIFY_USE_BOX:
					params->mono_param_ctx->use_box = 1;
					break;
				case SPECIFY_WIDTH:
					value = atoi(optarg);
					if (value > MAX_W_H || value < 0) {
						printf("width [%d] must be [0~%d].\n", value,
						MAX_W_H);
						rval = -1;
						break;
					}
					params->mono_param_ctx->config.width = value;
					break;
				case SPECIFY_HEIGHT:
					value = atoi(optarg);
					if (value > MAX_W_H || value < 0) {
						printf("height [%d] must be [0~%d].\n", value,
						MAX_W_H);
						rval = -1;
						break;
					}
					params->mono_param_ctx->config.height = value;
					break;
				default:
					printf("unknown option found: -%c!\n\n", ch);
					return -1;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, live_params_t *params)
{
	int rval = 0;
	int i = 0;
	params->canvas_id = 1;
	params->draw_mode = 0;
	params->stream_id = 0;
	params->conf_threshold = 0.2;
	params->nms_threshold = 0.3;
	params->class_num = 80;
	params->rgb_type = 0;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	memset(params->model_path, 0, MAX_PATH_STRLEN + 1);
	memset(params->label_path, 0, MAX_PATH_STRLEN + 1);
	memset(params->anchor_path, 0, MAX_PATH_STRLEN + 1);
	params->input_name = NULL;
	memset(params->output_name, 0, YOLO_FEATURE_MAP_NUM * sizeof(const char *));
	params->output_number = 0;
	params->width = 320;
	params->height = 320;
	params->tiny_enable = 0;
	params->yolov5_enable = 0;

	params->mono_param_ctx->use_box = 0;
	params->mono_param_ctx->use_average = 0;
	params->mono_param_ctx->phsic = 0;
	params->mono_param_ctx->use_average = 0;
	params->mono_param_ctx->use_calib = 0;
	params->mono_param_ctx->queue_num = DEF_QUEUE_NUM;
	params->mono_param_ctx->config.phy_w = 0.20;
	params->mono_param_ctx->config.phy_h = 0.27;
	params->mono_param_ctx->config.unit_pixel_w = PIXEL_SIZE / UM_TO_METER;
	params->mono_param_ctx->config.unit_pixel_h = PIXEL_SIZE / UM_TO_METER;
	params->mono_param_ctx->config.focal_length = DEF_FLOCAL;
	params->mono_param_ctx->config.width = DEF_W;
	params->mono_param_ctx->config.height = DEF_H;
	params->mono_param_ctx->config.res = 0.05;
	params->mono_param_ctx->config.side_range[0] = -4;
	params->mono_param_ctx->config.side_range[1] = 4;
	params->mono_param_ctx->config.fwd_range[0] = 0;
	params->mono_param_ctx->config.fwd_range[1] = 8;
	params->mono_param_ctx->calib.cali[0] = 1527.742021292788;
	params->mono_param_ctx->calib.cali[1] = 0;
	params->mono_param_ctx->calib.cali[2] = 1300.883874735837;
	params->mono_param_ctx->calib.cali[3] = 0;
	params->mono_param_ctx->calib.cali[4] = 1527.742021292788;
	params->mono_param_ctx->calib.cali[5] = 978.6760892457319;
	params->mono_param_ctx->calib.cali[6] = 0;
	params->mono_param_ctx->calib.cali[7] = 0;
	params->mono_param_ctx->calib.cali[8] = 1;
	params->mono_param_ctx->calib.distort[0] = 1.013359606524313;
	params->mono_param_ctx->calib.distort[1] = 0.1964799853345652;
	params->mono_param_ctx->calib.distort[2] = 0.0003538211143725023;
	params->mono_param_ctx->calib.distort[3] = 0.0004431375338169209;
	params->mono_param_ctx->calib.distort[4] = 0.003325027975740482;
	params->mono_param_ctx->calib.distort[5] = 0;
	params->mono_param_ctx->calib.distort[6] = 0;
	params->mono_param_ctx->calib.distort[7] = 0;
	params->pip_h = DEFAULT_PIP_H;
	params->pip_w = DEFAULT_PIP_W;
	params->pip_boarder = 50;
	params->mask_transparency = DEFAULT_TRANSPARENCY;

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
		EA_LOG_NOTICE("\tcavalry bin: %s\n", params->model_path);
		EA_LOG_NOTICE("\tinput name: %s\n", params->input_name);
		EA_LOG_NOTICE("\toutput name: ");
		for (i = 0; i < params->output_number; i++) {
			EA_LOG_NOTICE("%s \n", params->output_name[i]);
		}

		EA_LOG_NOTICE("\tcanvas id: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\rgb_type: %d (0=rgb, 1=bgr)\n", params->rgb_type);
		EA_LOG_NOTICE("\timage width: %d\n", params->width);
		EA_LOG_NOTICE("\timage height: %d\n", params->height);
		EA_LOG_NOTICE("\tconf_threshold: %f\n", params->conf_threshold);
		EA_LOG_NOTICE("\tnms_threshold: %f\n", params->nms_threshold);
		EA_LOG_NOTICE("\tlabel file: %s\n", params->label_path);
		EA_LOG_NOTICE("\tclass_num: %d\n", params->class_num);
		EA_LOG_NOTICE("\tanchor file: %s\n", params->anchor_path);
		EA_LOG_NOTICE("\tdraw mode: %d (0=VOUT, 1=stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tstream ID: %d\n", params->stream_id);
	} while (0);

	return rval;
}

static int live_init(live_ctx_t *live_ctx, live_params_t *params)
{
	int rval = 0;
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

		net_params.topk = 200;
		net_params.conf_threshold = params->conf_threshold;
		net_params.nms_threshold = params->nms_threshold;
		net_params.class_num = params->class_num;
		net_params.use_multi_cls = 0;
		net_params.use_exp = 1;

		live_ctx->yolo_ctx = (yolo_ctx_t *)yolo_init(&net_params);
		EA_R_ASSERT(live_ctx->yolo_ctx != NULL);
	} while (0);

	return rval;
}

static void live_deinit(live_ctx_t *live_ctx, live_params_t *params)
{
	yolo_deinit(live_ctx->yolo_ctx);
	cv_env_deinit(live_ctx);
	(void)params;
	EA_LOG_NOTICE("live_deinit\n");
}

static int mono_depth_process(live_ctx_t *live_ctx, ea_tensor_t **img_tensors, live_params_t *params)
{
	mono_depth_out_t mono_depth_out;
	box_t mono_depth_box;
	void *p_ctx = NULL;
	int rval = 0;
	ea_display_obj_params_t *display_params = NULL;
	cv::Mat idx_cropped, idx_pad, idx_bg, idx_pip;
	int display_h;
	int display_w;
	float x = 0.0;
	yolo_result_t *net_result = NULL;

	do {
		(void)img_tensors;
		display_params = ea_display_obj_params(live_ctx->display);
		display_h = (int)display_params->dis_win_h;
		display_w = (int)display_params->dis_win_w;
		idx_cropped = cv::Mat::zeros(display_h, display_w, CV_8UC1);
		cv::resize(idx_cropped, idx_pad, cv::Size(display_w, display_h), 0, 0, cv::INTER_NEAREST);
		idx_bg = idx_pad;
		cover_pip(live_ctx, idx_bg, idx_pip);
		if (params->log_level == EA_LOG_LEVEL_DEBUG) {
			printf("mono depth param pitch: %f, optical_height: %f\n", params->mono_param_ctx->calib.pitch, params->mono_param_ctx->calib.optical_height);
		}

		net_result = &live_ctx->net_result;
		for (int i = 0; i < net_result->valid_det_count; i++) {
			if (strcmp(net_result->bbox[i].label, "person") == 0) {
				p_ctx = amba_mono_depth_create(params->mono_param_ctx);
				if (params->mono_param_ctx->use_box) {
					mono_depth_box.offset_x =
						(uint16_t)(net_result->bbox[i].x_min * params->mono_param_ctx->config.width);
					mono_depth_box.offset_y =
						(uint16_t)(net_result->bbox[i].y_min * params->mono_param_ctx->config.height);
					mono_depth_box.rect_w =
						(uint16_t)((net_result->bbox[i].x_max - net_result->bbox[i].x_min) *
							params->mono_param_ctx->config.width);
					mono_depth_box.rect_h =
						(uint16_t)((net_result->bbox[i].y_max - net_result->bbox[i].y_min) *
							params->mono_param_ctx->config.height);

					if (params->log_level == EA_LOG_LEVEL_DEBUG) {
						printf("mono w_h(%d, %d) persion box(%f, %f, %f ,%f)\n",
							params->mono_param_ctx->config.width,
							params->mono_param_ctx->config.height,
							net_result->bbox[i].x_min, net_result->bbox[i].y_min,
							net_result->bbox[i].x_max, net_result->bbox[i].y_max);
					}
				} else {
					mono_depth_box.offset_x = (uint16_t)(((net_result->bbox[i].x_max + net_result->bbox[i].x_min) / 2.0) *
						params->mono_param_ctx->config.width);
					mono_depth_box.offset_y = (uint16_t)(net_result->bbox[i].y_max *
						params->mono_param_ctx->config.height);
					mono_depth_box.rect_w = 0;
					mono_depth_box.rect_h = 0;

					if (params->log_level == EA_LOG_LEVEL_DEBUG) {
						printf("mono w_h(%d, %d) persion point(%u, %u, %f ,%f)\n",
							params->mono_param_ctx->config.width,
							params->mono_param_ctx->config.height,
							(uint16_t)(((net_result->bbox[i].x_max + net_result->bbox[i].x_min) / 2.0) *
								params->mono_param_ctx->config.width),
							(uint16_t)(net_result->bbox[i].y_max * params->mono_param_ctx->config.height), 0.0, 0.0);
					}
				}

				RVAL_OK(amba_mono_depth_proc(p_ctx, &mono_depth_box, &mono_depth_out));
				if (params->log_level == EA_LOG_LEVEL_DEBUG) {
					printf("(%f, %f), x %f, y %f, z %f\n", mono_depth_out.coor.x, mono_depth_out.coor.y, mono_depth_out.cp.x,
						mono_depth_out.cp.y, mono_depth_out.cp.z);
				}
				amba_mono_depth_destroy(p_ctx);
				p_ctx = NULL;

				x = mono_depth_out.coor.x;
				cv::Point pos(x * params->pip_w + params->pip_boarder, params->pip_h - (params->pip_h * mono_depth_out.cp.x / 8.5) + params->pip_boarder);
				if (!(pos.x == params->pip_w + params->pip_boarder &&
					pos.y == params->pip_boarder)) {
					cv::circle(idx_pip, pos,
					DEFAULT_OVERLAY_POINT_RAD << 2,
					PIP_KEY_POINT, -1);
				}
				if (params->log_level == EA_LOG_LEVEL_DEBUG) {
					cv::rectangle(idx_pip, cv::Point(net_result->bbox[i].x_min * idx_pip.cols, net_result->bbox[i].y_min * idx_pip.rows),
						cv::Point(net_result->bbox[i].x_max * idx_pip.cols, net_result->bbox[i].y_max * idx_pip.rows), BBOX,
						DEFAULT_OVERLAY_BBOX_WIDTH, 1, 0);
				}
			}
		}

		live_ctx->picture->draw_mat = idx_pip;
		RVAL_OK(ea_display_set_256_colors_image_with_cb(live_ctx->display,
			&draw_256_colors_image, live_ctx));
		ea_display_refresh(live_ctx->display, 0);
	} while (0);

	return rval;
}

static int live_run_loop(live_ctx_t *live_ctx, live_params_t *params)
{
	int rval = 0;
	ea_calc_fps_ctx_t calc_fps_ctx;
	float fps;
	ea_img_resource_data_t data;

	memset(&calc_fps_ctx, 0, sizeof(ea_calc_fps_ctx_t));
	calc_fps_ctx.count_period = 100;

	do {
		RVAL_OK(ea_img_resource_hold_data(live_ctx->img_resource, &data));

		live_ctx->dsp_pts = data.dsp_pts;

		EA_MEASURE_TIME_START();
		RVAL_ASSERT(data.tensor_group != NULL);
		RVAL_ASSERT(data.tensor_num >= 1);
		if (params->rgb_type == 0) {
			RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], yolo_input(live_ctx->yolo_ctx), EA_COLOR_YUV2RGB_NV12, EA_VP));
		} else {
			RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], yolo_input(live_ctx->yolo_ctx), EA_COLOR_YUV2BGR_NV12, EA_VP));
		}

		RVAL_OK(yolo_vp_forward(live_ctx->yolo_ctx));
		RVAL_OK(yolo_arm_postproc(live_ctx->yolo_ctx, &live_ctx->net_result));

		EA_MEASURE_TIME_END("process time: ");
		fps = ea_calc_fps(&calc_fps_ctx);
		if (fps > 0) {
			EA_LOG_NOTICE("fps %.1f\n", fps);
		}

		mono_depth_process(live_ctx, &data.tensor_group[0], params);
		ea_img_resource_drop_data(live_ctx->img_resource, &data);

		if (live_ctx->sig_flag) {
			break;
		}
	} while (1);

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
	mono_param_ctx_t mono_param_ctx;
	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);
	live_picture_t picture;
	memset(&live_ctx, 0, sizeof(live_ctx_t));
	memset(&mono_param_ctx, 0, sizeof(mono_param_ctx_t));

	do {
		live_ctx.picture = &picture;
		params.mono_param_ctx = &mono_param_ctx;
		rval = init_param(argc, argv, &params);
		if (rval < 0) {
			break;
		}

		RVAL_OK(live_init(&live_ctx, &params));
		RVAL_OK(live_run_loop(&live_ctx, &params));

	} while (0);
	live_deinit(&live_ctx, &params);
	return rval;
}
