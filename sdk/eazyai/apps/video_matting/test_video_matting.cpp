/*******************************************************************************
 * test_video_matting.cpp
 *
 * History:
 *  2020/09/28  - [Du You] created
 *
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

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
#include <opencv2/opencv.hpp>

#include "robust_video_matting.h"

#define MAX_PATH_STRLEN						256
#define BLEND_MODE_IMAGE_BG_ALPHA_THRESH	32
#define BG_R								120
#define BG_G								255
#define BG_B								155
#define THREAD_DATA_QUEUE_SIZE				2

#define ROBUST_VIDEO_MATTING_SRC_NAME					"src"
#define ROBUST_VIDEO_MATTING_ALPHA_NAME					"pha"
#define ROBUST_VIDEO_MATTING_RECURRENT_INPUT_1_NAME		"r1i"
#define ROBUST_VIDEO_MATTING_RECURRENT_INPUT_2_NAME		"r2i"
#define ROBUST_VIDEO_MATTING_RECURRENT_INPUT_3_NAME		"r3i"
#define ROBUST_VIDEO_MATTING_RECURRENT_INPUT_4_NAME		"r4i"
#define ROBUST_VIDEO_MATTING_RECURRENT_OUTPUT_1_NAME	"r1o"
#define ROBUST_VIDEO_MATTING_RECURRENT_OUTPUT_2_NAME	"r2o"
#define ROBUST_VIDEO_MATTING_RECURRENT_OUTPUT_3_NAME	"r3o"
#define ROBUST_VIDEO_MATTING_RECURRENT_OUTPUT_4_NAME	"r4o"

#define ROBUST_VIDEO_MATTING_MODEL_FILE_NAME			"cavalry_robust_video_matting.bin"
#define BACKGROUND_IMAGE_FILE_NAME						"background.jpg"

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
};

enum {
	RUN_MODE_LIVE,
	RUN_MODE_FILE,
};

enum {
	BLEND_MODE_GREEN_BG,
	BLEND_MODE_HALF_GREEN_BG,
	BLEND_MODE_MOVING_GREEN_BG,
	BLEND_MODE_GREEN_FG,
	BLEND_MODE_HALF_GREEN_FG,
	BLEND_MODE_HALF_GREEN_FG_BG,
	BLEND_MODE_IMAGE_BG,
	BLEND_MODE_NUM,
};

typedef struct live_params_s {
	int run_mode;
	int blend_mode;
	char input_dir[MAX_PATH_STRLEN + 1];
	char output_dir[MAX_PATH_STRLEN + 1];
	const char *model_path; // absolute path
	const char *bg_path;	// absolute path
	const char *src;
	const char *alpha;
	const char *r1i;
	const char *r2i;
	const char *r3i;
	const char *r4i;
	const char *r1o;
	const char *r2o;
	const char *r3o;
	const char *r4o;
	int log_level;
	int draw_mode;
	int canvas_id;
	int stream_id;
	int use_pyramid;
	int pyramid[2];
	int alpha_thresh;
	int bg_r;
	int bg_g;
	int bg_b;
} live_params_t;

typedef struct thread_data_s {
	ea_tensor_t *alpha_output;
	ea_img_resource_data_t img_data;
} thread_data_t;

typedef struct live_ctx_s {
	int sig_flag;
	live_params_t params;
	ea_img_resource_t *img_resource;
	robust_video_matting_t robust_video_matting;
	ea_display_t *display;
	ea_color_table_image_t *color_table_image;
	ea_queue_t *thread_data_queue;
	thread_data_t thread_data_group[THREAD_DATA_QUEUE_SIZE];
	pthread_t tidp;
	thread_data_t *cur_thread_data;
	int thread_stop_flag;
	int tick;
	int step;
} live_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static live_ctx_t live_ctx;

static int init_color_table(live_ctx_t *live_ctx)
{
	int rval = EA_SUCCESS;
	live_params_t *params = &live_ctx->params;
	ea_display_rgba_t colors_table[256];
	uint8_t *rgb_table = NULL;
	int i;

	do {
		memset(colors_table, 0, sizeof(ea_display_rgba_t) * 256);

		if (params->blend_mode == BLEND_MODE_IMAGE_BG) {
			rgb_table = ea_color_table_image_rgb_color_table(live_ctx->color_table_image);
			// color table for image
			colors_table[0].a = 0;
			for (i = 1; i < 256; i++) {
				colors_table[i].r = rgb_table[3 * (i - 1) + 0];
				colors_table[i].g = rgb_table[3 * (i - 1) + 1];
				colors_table[i].b = rgb_table[3 * (i - 1) + 2];
				// ROBUST_VIDEO_MATTING outputs 0 for totally non-transperent, which is oppsite to overlay color table
				colors_table[i].a = 255;
			}
		} else {
			for (i = 0; i < 256; i++) {
				colors_table[i].r = params->bg_r;
				colors_table[i].g = params->bg_g;
				colors_table[i].b = params->bg_b;
				// ROBUST_VIDEO_MATTING outputs 255 for totally transperent, which is oppsite to overlay color table
				colors_table[i].a = 255 - i;
			}
		}

		RVAL_OK(ea_display_set_256_colors_table(live_ctx->display, colors_table, 256));
	} while (0);

	return rval;
}

static int cv_env_init(live_ctx_t *live_ctx)
{
	int rval = 0;
	int features = 0;
	live_params_t *params = &live_ctx->params;

	do {
		features = EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;
		if (params->run_mode == RUN_MODE_LIVE) {
			features |= EA_ENV_ENABLE_IAV;
			if (params->draw_mode == DRAW_MODE_VOUT) {
				features |= EA_ENV_ENABLE_OSD_VOUT;
			} else {
				features |= EA_ENV_ENABLE_OSD_STREAM;
			}
		}

		RVAL_OK(ea_env_open(features));

		if (params->run_mode == RUN_MODE_FILE) {
			ea_utils_env_callbacks_register();
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			if (params->use_pyramid) {
				live_ctx->img_resource = ea_img_resource_new(EA_PYRAMID, (void *)(unsigned long)params->pyramid[0]);
			} else {
				live_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
			}
		} else {
			live_ctx->img_resource = ea_img_resource_new(EA_JPEG_FOLDER, (void *)params->input_dir);
		}

		RVAL_ASSERT(live_ctx->img_resource != NULL);

		if (params->run_mode == RUN_MODE_LIVE) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				live_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_256_COLORS, NULL);
			} else {
				live_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_256_COLORS, NULL);
			}
		} else {
			live_ctx->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_256_COLORS, (void *)params->output_dir);
		}

		RVAL_ASSERT(live_ctx->display != NULL);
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

static int draw_blend(live_ctx_t *live_ctx, cv::Mat alpha_img, cv::Mat draw_img)
{
	int rval = 0;
	live_params_t *params = &live_ctx->params;

	int h;

	do {
		switch (params->blend_mode) {
		case BLEND_MODE_GREEN_BG:
			if (alpha_img.size() == draw_img.size()) {
				alpha_img.copyTo(draw_img);
			} else {
				cv::resize(alpha_img, draw_img, draw_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}

			break;
		case BLEND_MODE_HALF_GREEN_BG:
			if (alpha_img.size() == draw_img.size()) {
				alpha_img.copyTo(draw_img);
			} else {
				cv::resize(alpha_img, draw_img, draw_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}

			for (h = 0; h < draw_img.rows; h++) {
				memset(draw_img.data + h * draw_img.step + draw_img.cols / 2, 255, draw_img.cols - draw_img.cols / 2);
			}

			break;
		case BLEND_MODE_MOVING_GREEN_BG:
			if (alpha_img.size() == draw_img.size()) {
				alpha_img.copyTo(draw_img);
			} else {
				cv::resize(alpha_img, draw_img, draw_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}

			live_ctx->tick += live_ctx->step;
			if (live_ctx->tick >= draw_img.cols) {
				live_ctx->tick =  draw_img.cols - 1;
			} else if (live_ctx->tick < 0) {
				live_ctx->tick = 0;
			}

			for (h = 0; h < draw_img.rows; h++) {
				memset(draw_img.data + h * draw_img.step + live_ctx->tick, 255, draw_img.cols - live_ctx->tick);
			}

			if (live_ctx->tick == 0 || live_ctx->tick == draw_img.cols - 1) {
				live_ctx->step = -live_ctx->step;
			}

			break;
		case BLEND_MODE_GREEN_FG:
			if (alpha_img.size() == draw_img.size()) {
				cv::subtract(255, alpha_img, draw_img);
			} else {
				cv::Mat temp;
				cv::subtract(255, alpha_img, temp);
				cv::resize(temp, draw_img, draw_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}

			break;
		case BLEND_MODE_HALF_GREEN_FG:
			if (alpha_img.size() == draw_img.size()) {
				cv::subtract(255, alpha_img, draw_img);
			} else {
				cv::Mat temp;
				cv::subtract(255, alpha_img, temp);
				cv::resize(temp, draw_img, draw_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}

			for (h = 0; h < draw_img.rows; h++) {
				memset(draw_img.data + h * draw_img.step + draw_img.cols / 2, 255, draw_img.cols - draw_img.cols / 2);
			}

			break;
		case BLEND_MODE_HALF_GREEN_FG_BG:
			if (alpha_img.size() == draw_img.size()) {
				alpha_img(cv::Rect(0, 0, alpha_img.cols / 2, alpha_img.rows)).copyTo(
					draw_img(cv::Rect(0, 0, alpha_img.cols / 2, alpha_img.rows)));
				cv::subtract(255, alpha_img(cv::Rect(alpha_img.cols / 2, 0, alpha_img.cols - alpha_img.cols / 2, alpha_img.rows)),
					draw_img(cv::Rect(alpha_img.cols / 2, 0, alpha_img.cols - alpha_img.cols / 2, alpha_img.rows)));
			} else {
				cv::Mat temp(alpha_img.size(), CV_8UC1);
				alpha_img(cv::Rect(0, 0, alpha_img.cols / 2, alpha_img.rows)).copyTo(
					temp(cv::Rect(0, 0, alpha_img.cols / 2, alpha_img.rows)));
				cv::subtract(255, alpha_img(cv::Rect(alpha_img.cols / 2, 0, alpha_img.cols - alpha_img.cols / 2, alpha_img.rows)),
					temp(cv::Rect(alpha_img.cols / 2, 0, alpha_img.cols - alpha_img.cols / 2, alpha_img.rows)));
				cv::resize(temp, draw_img, draw_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}
			break;
		case BLEND_MODE_IMAGE_BG:
			{
				cv::Mat img(ea_color_table_image_height(live_ctx->color_table_image), ea_color_table_image_width(live_ctx->color_table_image),
					CV_8UC1, ea_color_table_image_pixel_data(live_ctx->color_table_image));
				cv::Mat bg_img(draw_img.rows, draw_img.cols, CV_8UC1);
				if (ea_color_table_image_height(live_ctx->color_table_image) != draw_img.rows || ea_color_table_image_width(live_ctx->color_table_image) != draw_img.cols) {
					cv::resize(img, bg_img, bg_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
				} else {
					bg_img = img;
				}

				cv::Mat mask;
				cv::threshold(alpha_img, mask, params->alpha_thresh, 1, cv::THRESH_BINARY_INV);
				if (alpha_img.size() == draw_img.size()) {
					cv::multiply(bg_img, mask, draw_img);
				} else {
					cv::Mat temp(draw_img.size(), CV_8UC1);
					cv::resize(mask, temp, temp.size(), 0.0, 0.0, cv::INTER_NEAREST);
					cv::multiply(bg_img, temp, draw_img);
				}
			}
			break;
		default :
			break;
		}
	} while (0);

	return rval;
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = 0;
	live_ctx_t *live_ctx = (live_ctx_t *)arg;
	ea_tensor_t *alpha_output = NULL;
	EA_MEASURE_TIME_DECLARE();

	do {
		EA_MEASURE_TIME_START();
		RVAL_ASSERT(live_ctx != NULL);
		RVAL_ASSERT(rotate_type == 0);

		alpha_output = live_ctx->cur_thread_data->alpha_output;
		ea_tensor_sync_cache(alpha_output, EA_VP, EA_CPU);
		cv::Mat alpha_img(ea_tensor_shape(alpha_output)[EA_H], ea_tensor_shape(alpha_output)[EA_W],
			CV_8UC1, ea_tensor_data(alpha_output), ea_tensor_pitch(alpha_output));
		cv::Mat draw_img(h, w, CV_8UC1, buffer, pitch);

		draw_blend(live_ctx, alpha_img, draw_img);
		EA_MEASURE_TIME_END("draw:");
	} while (0);

	return rval;
}

static void *draw_thread_func(void *arg)
{
	int rval = 0;
	live_ctx_t *live_ctx = (live_ctx_t *)arg;
	live_params_t *params = &live_ctx->params;

	do {
		live_ctx->cur_thread_data = (thread_data_t *)ea_queue_de(live_ctx->thread_data_queue);
		RVAL_ASSERT(live_ctx->cur_thread_data != NULL);
		if (live_ctx->cur_thread_data->img_data.tensor_group == NULL) {
			RVAL_OK(ea_queue_release_carrier(live_ctx->thread_data_queue, live_ctx->cur_thread_data));
			break;
		}

		RVAL_OK(ea_display_set_256_colors_image_with_cb(live_ctx->display, &draw_256_colors_image, live_ctx));

		if (params->run_mode == RUN_MODE_LIVE) {
			ea_display_refresh(live_ctx->display,
				(void *)(unsigned long)live_ctx->cur_thread_data->img_data.dsp_pts/*dsp_pts*/);
		} else {
			ea_display_refresh(live_ctx->display,
				(void *)live_ctx->cur_thread_data->img_data.tensor_group[0]/*tensor*/);
		}

		ea_img_resource_drop_data(live_ctx->img_resource, &live_ctx->cur_thread_data->img_data);

		RVAL_OK(ea_queue_release_carrier(live_ctx->thread_data_queue, live_ctx->cur_thread_data));
	} while (live_ctx->thread_stop_flag == 0);

	return (void *)(unsigned long)rval;;
}

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_MODEL_PATH,
	OPTION_BG_PATH,
	OPTION_INPUT_SRC,
	OPTION_INPUT_R1I,
	OPTION_INPUT_R2I,
	OPTION_INPUT_R3I,
	OPTION_INPUT_R4I,
	OPTION_OUTPUT_ALPHA,
	OPTION_OUTPUT_R1O,
	OPTION_OUTPUT_R2O,
	OPTION_OUTPUT_R3O,
	OPTION_OUTPUT_R4O,
	OPTION_BLEND_MODE,
	OPTION_ALPHA_THRESH,
	OPTION_BG_RGB,
};

static struct option long_options[] = {
	{"run_mode", HAS_ARG, 0, 'm'},
	{"input_dir", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"draw_mode", HAS_ARG, 0, 'a'},
	{"canvas_id", HAS_ARG, 0, 'b'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"use_pyramid", HAS_ARG, 0, 'k'},
	{"model_path", HAS_ARG, 0, OPTION_MODEL_PATH},
	{"bg_path", HAS_ARG, 0, OPTION_BG_PATH},
	{"input_src", HAS_ARG, 0, OPTION_INPUT_SRC},
	{"input_r1i", HAS_ARG, 0, OPTION_INPUT_R1I},
	{"input_r2i", HAS_ARG, 0, OPTION_INPUT_R2I},
	{"input_r3i", HAS_ARG, 0, OPTION_INPUT_R3I},
	{"input_r4i", HAS_ARG, 0, OPTION_INPUT_R4I},
	{"output_alpha", HAS_ARG, 0, OPTION_OUTPUT_ALPHA},
	{"output_r1o", HAS_ARG, 0, OPTION_OUTPUT_R1O},
	{"output_r2o", HAS_ARG, 0, OPTION_OUTPUT_R2O},
	{"output_r3o", HAS_ARG, 0, OPTION_OUTPUT_R3O},
	{"output_r4o", HAS_ARG, 0, OPTION_OUTPUT_R4O},
	{"blend_mode", HAS_ARG, 0, OPTION_BLEND_MODE},
	{"alpha_thresh", HAS_ARG, 0, OPTION_ALPHA_THRESH},
	{"bg_rgb", HAS_ARG, 0, OPTION_BG_RGB},
	{0, 0, 0, 0}
};

static const char *short_options = "m:i:o:l:a:b:s:k:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\trun mode 0=live, 1=file."},
	{"", "\t\tpath to folder containing model cavalry binary, label file, anchor file and JEPG images."},
	{"", "\t\tpath to folder saving output files."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\tdraw mode, 0=draw on VOUT, 1=draw on stream."},
	{"", "\t\tYUV canvas ID."},
	{"", "\t\tstream ID to draw."},
	{"", "\tpyramid parameters, in order of channel_id,pyramid_det_layer."},
	{"", "\t\tpath of model file."},
	{"", "\t\tpath of 256-color bmp file for background."},
	{"", "\t\tinput src name."},
	{"", "\t\trecurrent input 1 name."},
	{"", "\t\trecurrent input 2 name."},
	{"", "\t\trecurrent input 3 name."},
	{"", "\t\trecurrent input 4 name."},
	{"", "\talpha output name."},
	{"", "\t\trecurrent output 1 name."},
	{"", "\t\trecurrent output 2 name."},
	{"", "\t\trecurrent output 3 name."},
	{"", "\t\trecurrent output 4 name."},
	{"", "\t\tblend mode 0=green bg, 1=half green bg, 2=moving green bg, 3=green fg, 4=half green fg, 5=half green fg bg, 6=image bg."},
	{"", "\talpha thresh (make the values above transparent) for image background blend mode."},
	{"", "\t\tbackground rgb in order of r,g,b."},
};

static void usage(void)
{
	printf("test_video_matting usage:\n");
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
				if (params->run_mode != RUN_MODE_LIVE && params->run_mode != RUN_MODE_FILE) {
					printf("run_mode is wrong, %d\n", params->run_mode);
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

				if (value > MAX_PATH_STRLEN) {
					printf("input_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->input_dir, sizeof(params->input_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->input_dir, "/", MAX_PATH_STRLEN - strlen(params->input_dir));
				}
				break;
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					printf("output_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("output_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->output_dir, sizeof(params->output_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->output_dir, "/", MAX_PATH_STRLEN - strlen(params->output_dir));
				}
				break;
			case 'l':
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log level is wrong, %d\n", params->log_level);
					return -1;
				}
				break;
			case 'a':
				params->draw_mode = atoi(optarg);
				if (params->draw_mode < 0) {
					printf("draw mode is wrong, %d\n", params->draw_mode);
					rval = -1;
					break;
				}
				break;
			case 'b':
				params->canvas_id = atoi(optarg);
				if (params->canvas_id < 0) {
					printf("YUV canvas ID is wrong, %d\n", params->canvas_id);
					rval = -1;
					break;
				}
				break;
			case 's':
				params->stream_id = atoi(optarg);
				if (params->stream_id < 0) {
					printf("stream ID is wrong, %d\n", params->stream_id);
					rval = -1;
					break;
				}
				break;
			case 'k':
				value = sscanf(optarg, "%d,%d",
					&params->pyramid[0], &params->pyramid[1]);
				if (value != 2) {
					printf("pyramid parameters are wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				params->use_pyramid = 1;
				break;
			case OPTION_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("model_path is empty\n");
					rval = -1;
					break;
				}

				params->model_path = optarg;
				break;
			case OPTION_BG_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("bg_path is empty\n");
					rval = -1;
					break;
				}

				params->bg_path = optarg;
				break;
			case OPTION_INPUT_SRC:
				value = strlen(optarg);
				if (value == 0) {
					printf("input_src is empty\n");
					rval = -1;
					break;
				}

				params->src = optarg;
				break;
			case OPTION_INPUT_R1I:
				value = strlen(optarg);
				if (value == 0) {
					printf("input_r1i is empty\n");
					rval = -1;
					break;
				}

				params->r1i = optarg;
				break;
			case OPTION_INPUT_R2I:
				value = strlen(optarg);
				if (value == 0) {
					printf("input_r2i is empty\n");
					rval = -1;
					break;
				}

				params->r2i = optarg;
				break;
			case OPTION_INPUT_R3I:
				value = strlen(optarg);
				if (value == 0) {
					printf("input_r3i is empty\n");
					rval = -1;
					break;
				}

				params->r3i = optarg;
				break;
			case OPTION_INPUT_R4I:
				value = strlen(optarg);
				if (value == 0) {
					printf("input_r4i is empty\n");
					rval = -1;
					break;
				}

				params->r4i = optarg;
				break;
			case OPTION_OUTPUT_ALPHA:
				value = strlen(optarg);
				if (value == 0) {
					printf("output_alpha is empty\n");
					rval = -1;
					break;
				}

				params->alpha = optarg;
				break;
			case OPTION_OUTPUT_R1O:
				value = strlen(optarg);
				if (value == 0) {
					printf("output_r1o is empty\n");
					rval = -1;
					break;
				}

				params->r1o = optarg;
				break;
			case OPTION_OUTPUT_R2O:
				value = strlen(optarg);
				if (value == 0) {
					printf("output_r2o is empty\n");
					rval = -1;
					break;
				}

				params->r2o = optarg;
				break;
			case OPTION_OUTPUT_R3O:
				value = strlen(optarg);
				if (value == 0) {
					printf("output_r3o is empty\n");
					rval = -1;
					break;
				}

				params->r3o = optarg;
				break;
			case OPTION_OUTPUT_R4O:
				value = strlen(optarg);
				if (value == 0) {
					printf("output_4oi is empty\n");
					rval = -1;
					break;
				}

				params->r4o = optarg;
				break;
			case OPTION_BLEND_MODE:
				params->blend_mode = atoi(optarg);
				if (params->blend_mode < 0 || params->blend_mode >= BLEND_MODE_NUM) {
					printf("blend_mode is wrong, %d\n", params->blend_mode);
					rval = -1;
					break;
				}
				break;
			case OPTION_ALPHA_THRESH:
				params->alpha_thresh = atoi(optarg);
				if (params->alpha_thresh < 0 || params->blend_mode > 255) {
					printf("alpha_thresh is wrong, %d\n", params->alpha_thresh);
					rval = -1;
					break;
				}
				break;
			case OPTION_BG_RGB:
				value = sscanf(optarg, "%d,%d,%d",
					&params->bg_r, &params->bg_g, &params->bg_b);
				if (value != 3) {
					printf("bg_rgb parameters are wrong, %s\n", optarg);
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

static int init_param(int argc, char **argv, live_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(live_params_t));

	params->run_mode = RUN_MODE_LIVE;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->draw_mode = 0;
	params->canvas_id = 0;
	params->stream_id = 0;
	params->alpha_thresh = BLEND_MODE_IMAGE_BG_ALPHA_THRESH;
	params->bg_r = BG_R;
	params->bg_g = BG_G;
	params->bg_b = BG_B;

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
		EA_LOG_NOTICE("\tuse pyramid: %d, channel_id: %d, pyramid_det_layer: %d\n",
			params->use_pyramid, params->pyramid[0], params->pyramid[1]);
		EA_LOG_NOTICE("\tmodel_path: %s\n", params->model_path);
		EA_LOG_NOTICE("\tbg_path: %s\n", params->bg_path);
		EA_LOG_NOTICE("\tinput_src: %s\n", params->src);
		EA_LOG_NOTICE("\tinput_r1i: %s\n", params->r1i);
		EA_LOG_NOTICE("\tinput_r2i: %s\n", params->r2i);
		EA_LOG_NOTICE("\tinput_r3i: %s\n", params->r3i);
		EA_LOG_NOTICE("\tinput_r4i: %s\n", params->r4i);
		EA_LOG_NOTICE("\toutput_r1o: %s\n", params->r1o);
		EA_LOG_NOTICE("\toutput_r2o: %s\n", params->r2o);
		EA_LOG_NOTICE("\toutput_r3o: %s\n", params->r3o);
		EA_LOG_NOTICE("\toutput_r4o: %s\n", params->r4o);
		EA_LOG_NOTICE("\tblend_mode: %d\n", params->blend_mode);
		EA_LOG_NOTICE("\talpha_thresh: %d\n", params->alpha_thresh);
		EA_LOG_NOTICE("\tbg_rgb: %d,%d,%d\n", params->bg_r, params->bg_g, params->bg_b);

		if (strlen(params->input_dir) == 0) {
			if (params->model_path == NULL) {
				EA_LOG_ERROR("input dir should not be empty when model path is not set\n");
				rval = -1;
				break;
			}

			if (params->blend_mode == BLEND_MODE_IMAGE_BG && params->bg_path == NULL) {
				EA_LOG_ERROR("input dir should not be empty when blend_mode is %d and bg_path is not set\n", BLEND_MODE_IMAGE_BG);
				rval = -1;
				break;
			}
		}

		if (params->run_mode == RUN_MODE_FILE && strlen(params->output_dir) == 0) {
			EA_LOG_ERROR("output dir should not be empty in run mode 1\n");
			rval = -1;
			break;
		}
	} while (0);

	return rval;
}

static int live_init(live_ctx_t *live_ctx)
{
	int rval = 0;
	live_params_t *params = &live_ctx->params;
	robust_video_matting_params_t net_params;
	char model_path[MAX_PATH_STRLEN + 1] = {0};
	char bg_path[MAX_PATH_STRLEN + 1] = {0};
	const char *image_file_path;
	ea_tensor_t *alpha_output = NULL;
	int i;

	do {
		RVAL_OK(cv_env_init(live_ctx));

		memset(&net_params, 0, sizeof(robust_video_matting_params_t));
		net_params.log_level = params->log_level;
		snprintf(model_path, sizeof(model_path), "%s", params->input_dir);
		strncat(model_path, ROBUST_VIDEO_MATTING_MODEL_FILE_NAME, MAX_PATH_STRLEN - strlen(model_path));
		if (params->model_path == NULL) {
			net_params.model_path = model_path;
		} else {
			net_params.model_path = params->model_path;
		}

		if (params->blend_mode == BLEND_MODE_IMAGE_BG) {
			if (params->bg_path == NULL) {
				snprintf(bg_path, sizeof(bg_path), "%s", params->input_dir);
				strncat(bg_path, BACKGROUND_IMAGE_FILE_NAME, MAX_PATH_STRLEN - strlen(bg_path));
				image_file_path = bg_path;
			} else {
				image_file_path = params->bg_path;
			}

			live_ctx->color_table_image = ea_color_table_image_create(image_file_path,
				ea_display_obj_params(live_ctx->display)->dis_win_w,
				ea_display_obj_params(live_ctx->display)->dis_win_h,
				1, 255);
			RVAL_ASSERT(live_ctx->color_table_image != NULL);
		}

		if (params->src == NULL) {
			net_params.src_name = ROBUST_VIDEO_MATTING_SRC_NAME;
		} else {
			net_params.src_name = params->src;
		}

		if (params->r1i == NULL) {
			net_params.recurrent_input_names[0] = ROBUST_VIDEO_MATTING_RECURRENT_INPUT_1_NAME;
		} else {
			net_params.recurrent_input_names[0] = params->r1i;
		}

		if (params->r2i == NULL) {
			net_params.recurrent_input_names[1] = ROBUST_VIDEO_MATTING_RECURRENT_INPUT_2_NAME;
		} else {
			net_params.recurrent_input_names[1] = params->r2i;
		}

		if (params->r3i == NULL) {
			net_params.recurrent_input_names[2] = ROBUST_VIDEO_MATTING_RECURRENT_INPUT_3_NAME;
		} else {
			net_params.recurrent_input_names[2] = params->r3i;
		}

		if (params->r4i == NULL) {
			net_params.recurrent_input_names[3] = ROBUST_VIDEO_MATTING_RECURRENT_INPUT_4_NAME;
		} else {
			net_params.recurrent_input_names[3] = params->r4i;
		}

		if (params->alpha == NULL) {
			net_params.alpha_name = ROBUST_VIDEO_MATTING_ALPHA_NAME;
		} else {
			net_params.alpha_name = params->alpha;
		}

		if (params->r1o == NULL) {
			net_params.recurrent_output_names[0] = ROBUST_VIDEO_MATTING_RECURRENT_OUTPUT_1_NAME;
		} else {
			net_params.recurrent_output_names[0] = params->r1o;
		}

		if (params->r2o == NULL) {
			net_params.recurrent_output_names[1] = ROBUST_VIDEO_MATTING_RECURRENT_OUTPUT_2_NAME;
		} else {
			net_params.recurrent_output_names[1] = params->r2o;
		}

		if (params->r3o == NULL) {
			net_params.recurrent_output_names[2] = ROBUST_VIDEO_MATTING_RECURRENT_OUTPUT_3_NAME;
		} else {
			net_params.recurrent_output_names[2] = params->r3o;
		}

		if (params->r4o == NULL) {
			net_params.recurrent_output_names[3] = ROBUST_VIDEO_MATTING_RECURRENT_OUTPUT_4_NAME;
		} else {
			net_params.recurrent_output_names[3] = params->r4o;
		}

		RVAL_OK(init_color_table(live_ctx));
		RVAL_OK(robust_video_matting_init(&live_ctx->robust_video_matting, &net_params));

		live_ctx->thread_data_queue = ea_queue_new();
		RVAL_ASSERT(live_ctx->thread_data_queue != NULL);
		alpha_output = robust_video_matting_output_alpha(&live_ctx->robust_video_matting);
		for (i = 0; i < THREAD_DATA_QUEUE_SIZE; i++) {
			live_ctx->thread_data_group[i].alpha_output = ea_tensor_new(ea_tensor_dtype(alpha_output), ea_tensor_shape(alpha_output), 0);
			RVAL_ASSERT(live_ctx->thread_data_group[i].alpha_output != NULL);
			RVAL_OK(ea_queue_add_carrier(live_ctx->thread_data_queue, &live_ctx->thread_data_group[i]));
		}
		RVAL_BREAK();

		live_ctx->tick = 0;
		live_ctx->step = 20;
		RVAL_OK(pthread_create(&live_ctx->tidp, NULL, draw_thread_func, live_ctx));
	} while (0);

	return rval;
}

static void live_deinit(live_ctx_t *live_ctx)
{
	int i;

	if (live_ctx->color_table_image) {
		ea_color_table_image_free(live_ctx->color_table_image);
		live_ctx->color_table_image = NULL;
	}

	if (live_ctx->thread_data_queue) {
		ea_queue_free(live_ctx->thread_data_queue);
		live_ctx->thread_data_queue = NULL;
	}

	for (i = 0; i < THREAD_DATA_QUEUE_SIZE; i++) {
		if (live_ctx->thread_data_group[i].alpha_output) {
			ea_tensor_free(live_ctx->thread_data_group[i].alpha_output);
			live_ctx->thread_data_group[i].alpha_output = NULL;
		}

		if (live_ctx->thread_data_group[i].img_data.tensor_group) {
			ea_img_resource_drop_data(live_ctx->img_resource,
				&live_ctx->thread_data_group[i].img_data);
		}
	}

	robust_video_matting_deinit(&live_ctx->robust_video_matting);
	cv_env_deinit(live_ctx);
	EA_LOG_NOTICE("live_deinit\n");
}

static int live_run_loop(live_ctx_t *live_ctx)
{
	int rval = 0;
	live_params_t *params = &live_ctx->params;
	ea_calc_fps_ctx_t calc_fps_ctx;
	float fps;
	ea_img_resource_data_t data;
	thread_data_t *thread_data = NULL;
	EA_MEASURE_TIME_DECLARE();

	memset(&calc_fps_ctx, 0, sizeof(ea_calc_fps_ctx_t));
	calc_fps_ctx.count_period = 100;

	do {
		RVAL_OK(ea_img_resource_hold_data(live_ctx->img_resource, &data));

		EA_MEASURE_TIME_START();
		if (params->run_mode == RUN_MODE_LIVE) {
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			if (params->use_pyramid) {
				RVAL_ASSERT(data.tensor_group[params->pyramid[1]] != NULL);
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[params->pyramid[1]], robust_video_matting_input(&live_ctx->robust_video_matting), EA_COLOR_YUV2RGB_NV12, EA_VP));
			} else {
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], robust_video_matting_input(&live_ctx->robust_video_matting), EA_COLOR_YUV2RGB_NV12, EA_VP));
			}
		} else {
			if (data.tensor_group == NULL) {
				EA_LOG_NOTICE("All files are handled\n");
				break;
			}

			RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], robust_video_matting_input(&live_ctx->robust_video_matting), EA_COLOR_BGR2RGB, EA_VP));
		}
#if 0	// save image data in tensor to JPEG file for debug
		RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[0], EA_TENSOR_COLOR_MODE_YUV_NV12, "/sdcard/mmcblk1/video_matting/out/src.jpg"));
		RVAL_OK(ea_tensor_to_jpeg(robust_video_matting_input(&live_ctx->robust_video_matting), EA_TENSOR_COLOR_MODE_RGB, "/sdcard/mmcblk1/video_matting/out/input.jpg"));
#endif

		thread_data = (thread_data_t *)ea_queue_request_carrier(live_ctx->thread_data_queue);
		RVAL_ASSERT(thread_data != NULL);
		{
			EA_MEASURE_TIME_DECLARE();
			EA_MEASURE_TIME_START();
			RVAL_OK(robust_video_matting_update_output_alpha(&live_ctx->robust_video_matting, thread_data->alpha_output));
			RVAL_OK(robust_video_matting_vp_forward(&live_ctx->robust_video_matting));
			EA_MEASURE_TIME_END("net:");
		}
		thread_data->img_data = data;
		RVAL_OK(ea_queue_en(live_ctx->thread_data_queue, thread_data));

		fps = ea_calc_fps(&calc_fps_ctx);
		if (fps > 0) {
			EA_LOG_NOTICE("fps %.1f\n", fps);
		}

		EA_MEASURE_TIME_END("process time:");

		if (live_ctx->sig_flag) {
			break;
		}
	} while (1);

	live_ctx->thread_stop_flag = 1;
	thread_data = (thread_data_t *)ea_queue_request_carrier(live_ctx->thread_data_queue);
	ea_queue_en(live_ctx->thread_data_queue, thread_data);
	pthread_join(live_ctx->tidp, NULL);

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

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&live_ctx, 0, sizeof(live_ctx_t));

	do {
		rval = init_param(argc, argv, &live_ctx.params);
		if (rval < 0) {
			break;
		}

		RVAL_OK(live_init(&live_ctx));
		RVAL_OK(live_run_loop(&live_ctx));
	} while (0);

	live_deinit(&live_ctx);

	return rval;
}
