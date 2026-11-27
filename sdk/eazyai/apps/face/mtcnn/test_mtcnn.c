/*******************************************************************************
 * test_mtcnn.c
 *
 * History:
 *  2020/07/20  - [Du You] created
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

#include "mtcnn.h"

#define MAX_PATH_STRLEN	256
#define MAX_LABEL_LEN		128

#define RETINAFACE_DET_RESULT_FILE_NAME	"result.txt"
#define ENABLE_DSP_BLUR_OPAQUE		0
#define DRAW_SCORE_TEXT_ON_DISPLAY	0
#define HIGH_RESOLUTION_BEGIN		800

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
};

enum {
	RUN_MODE_LIVE,
	RUN_MODE_FILE,
};

typedef struct live_params_s {
	int run_mode;
	char input_dir[MAX_PATH_STRLEN + 1];
	char output_dir[MAX_PATH_STRLEN + 1];
	int log_level;
	int draw_mode;
	int canvas_id;
	int stream_id;
	int use_pyramid;
	int pyramid[2];
	int pipe_max[2];
	float fd_thres[7];
} live_params_t;

typedef struct live_ctx_s {
	int sig_flag;

	ea_img_resource_t *img_resource;
	uint32_t dsp_pts;
	ea_tensor_t *cur_img_tensor;
	mtcnn_t mtcnn;
	mtcnn_result_t net_result;
	ea_display_t *display;

	FILE *result_file;
} live_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
EA_MEASURE_TIME_DECLARE();
static live_ctx_t live_ctx;

static int cv_env_init(live_ctx_t *live_ctx, live_params_t *params)
{
	int rval = 0;
	int features;

	do {
		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;
		if (params->run_mode == RUN_MODE_LIVE) {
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
				live_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			} else {
				live_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			}
		} else {
			live_ctx->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_BBOX_TEXTBOX, (void *)params->output_dir);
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

static void cv_env_deinit(live_ctx_t *live_ctx, live_params_t *params)
{
	(void)params;
	ea_display_free(live_ctx->display);
	live_ctx->display = NULL;
	ea_img_resource_free(live_ctx->img_resource);
	live_ctx->img_resource = NULL;
	ea_env_close();
}

#ifndef max
#define max(a,b) (((a) > (b)) ? (a) : (b))
#define min(a,b) (((a) < (b)) ? (a) : (b))
#endif

static int draw_detection(live_ctx_t *live_ctx, live_params_t *params, const ea_tensor_t *tensor)
{
	int rval = 0;
	char text[MAX_LABEL_LEN + 1] = {0};
	float landmark_rect_x, landmark_rect_y, landmark_rect_w, landmark_rect_h;
	int i, k;
	int bbox_thickness, landmark_size;

	if (ea_display_obj_params(live_ctx->display)->dis_win_w < HIGH_RESOLUTION_BEGIN) {
		bbox_thickness = 2;
		landmark_size = 2;
	} else {
		bbox_thickness = 4;
		landmark_size = 4;
	}

	ea_display_obj_params(live_ctx->display)->obj_win_w = 1.0;
	ea_display_obj_params(live_ctx->display)->obj_win_h = 1.0;
	landmark_rect_w = landmark_size / ea_display_obj_params(live_ctx->display)->dis_win_w;
	landmark_rect_h = landmark_size / ea_display_obj_params(live_ctx->display)->dis_win_h;

	ea_display_obj_params(live_ctx->display)->font_size = 24;
	ea_display_obj_params(live_ctx->display)->text_color = EA_16_COLORS_WHITE;

	do {
		for (i = 0; i < live_ctx->net_result.valid_det_count; i++) {
#if DRAW_SCORE_TEXT_ON_DISPLAY
			snprintf(text, MAX_LABEL_LEN, "%.3f", live_ctx->net_result.detections[i].score);
#else
			text[0] = 0;
#endif
			ea_display_obj_params(live_ctx->display)->box_color = EA_16_COLORS_BLUE;
			ea_display_obj_params(live_ctx->display)->box_background_transparency = 0;
			ea_display_obj_params(live_ctx->display)->border_thickness = bbox_thickness;
			ea_display_set_bbox(live_ctx->display, text,
				live_ctx->net_result.detections[i].x_start, live_ctx->net_result.detections[i].y_start,
				live_ctx->net_result.detections[i].x_end - live_ctx->net_result.detections[i].x_start,
				live_ctx->net_result.detections[i].y_end - live_ctx->net_result.detections[i].y_start);

			ea_display_obj_params(live_ctx->display)->border_thickness = landmark_size / 2;
			for (k = 0; k < 5; k++) {
				ea_display_obj_params(live_ctx->display)->box_color = EA_16_COLORS_GREEN + (ea_16_colors_t)k;
				ea_display_obj_params(live_ctx->display)->box_background_transparency = 255;
				landmark_rect_x = max(live_ctx->net_result.detections[i].landmarks[k][0] - landmark_rect_w / 2.0, 0.0);
				landmark_rect_y = max(live_ctx->net_result.detections[i].landmarks[k][1] - landmark_rect_h / 2.0, 0.0);
				landmark_rect_w = min(landmark_rect_w, 2.0);
				landmark_rect_h = min(landmark_rect_h, 2.0);
				if (landmark_rect_x + landmark_rect_w > 1.0 || landmark_rect_y + landmark_rect_h > 1.0) {
					continue;
				}

				ea_display_set_bbox(live_ctx->display, "", landmark_rect_x, landmark_rect_y,
					landmark_rect_w, landmark_rect_h);
			}
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			ea_display_refresh(live_ctx->display, (void *)(unsigned long)live_ctx->dsp_pts);
		} else {
			ea_display_refresh(live_ctx->display, (void *)tensor/*tensor*/);
		}
	} while (0);

	return rval;
}

static int save_result(live_ctx_t *live_ctx)
{
	int rval = 0;
	int i;

	if (live_ctx->net_result.valid_det_count > 0) {
		for (i = 0; i < live_ctx->net_result.valid_det_count; i++) {
			fprintf(live_ctx->result_file, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f \n",
				live_ctx->net_result.detections[i].score,
				live_ctx->net_result.detections[i].x_start,
				live_ctx->net_result.detections[i].y_start,
				live_ctx->net_result.detections[i].x_end,
				live_ctx->net_result.detections[i].y_end,
				live_ctx->net_result.detections[i].landmarks[0][0],
				live_ctx->net_result.detections[i].landmarks[0][1],
				live_ctx->net_result.detections[i].landmarks[1][0],
				live_ctx->net_result.detections[i].landmarks[1][1],
				live_ctx->net_result.detections[i].landmarks[2][0],
				live_ctx->net_result.detections[i].landmarks[2][1],
				live_ctx->net_result.detections[i].landmarks[3][0],
				live_ctx->net_result.detections[i].landmarks[3][1],
				live_ctx->net_result.detections[i].landmarks[4][0],
				live_ctx->net_result.detections[i].landmarks[4][1]);
		}

		fprintf(live_ctx->result_file, "\n");
	}

	return rval;
}

#define	NO_ARG	0
#define	HAS_ARG	1

static struct option long_options[] = {
	{"run_mode", HAS_ARG, 0, 'm'},
	{"input_dir", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"draw_mode", HAS_ARG, 0, 'a'},
	{"canvas_id", HAS_ARG, 0, 'b'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"use_pyramid", HAS_ARG, 0, 'k'},
	{"pipe_max", HAS_ARG, 0, 'e'},
	{"fd_thres", HAS_ARG, 0, 'f'},
	{0, 0, 0, 0}
};

static const char *short_options = "m:i:o:l:a:b:s:k:e:f:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\trun mode 0=live, 1=file."},
	{"", "\t\tpath to folder containing model cavalry binary, label file, anchor file and JEPG images."},
	{"", "\t\tpath to folder saving output files."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\tdraw mode, 0=draw on VOUT, 1=draw on stream, 2=draw on stream with DSP blur."},
	{"", "\t\tYUV canvas ID."},
	{"", "\t\tstream ID to draw."},
	{"", "\tpyramid parameters, in order of channel_id,pyramid_det_layer."},
	{"", "\t\tmax numbers in order of pnet_max_nms_out, rnet_max_nms_out. e.g. 120,60"},
	{"", "\t\tFD threshold values in order of pnet_nms_threshold, all_pnet_nms_threshold, rnet_nms_threshold, onet_nms_threshold,"\
		"pnet_score_threshold, rnet_score_threshold, onet_score_threshold. eg. 0.5,0.7,0.7,0.7,0.6,0.7,0.7"},
};

static void usage(void)
{
	printf("test_mtcnn usage:\n");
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
			case 'e':
				value = sscanf(optarg, "%d,%d",
					&params->pipe_max[0], &params->pipe_max[1]);
				if (value != 2) {
					printf("max number values are wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'f':
				value = sscanf(optarg, "%f,%f,%f,%f,%f,%f,%f",
					&params->fd_thres[0], &params->fd_thres[1], &params->fd_thres[2], &params->fd_thres[3],
					&params->fd_thres[4], &params->fd_thres[5], &params->fd_thres[6]);
				if (value != 7) {
					printf("FD threshold values are wrong, %s\n", optarg);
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
	params->canvas_id = 1;
	params->stream_id = 0;
	params->pipe_max[0] = 120;
	params->pipe_max[1] = 60;
	params->fd_thres[0] = 0.5;
	params->fd_thres[1] = 0.7;
	params->fd_thres[2] = 0.7;
	params->fd_thres[3] = 0.7;
	params->fd_thres[4] = 0.6;
	params->fd_thres[5] = 0.7;
	params->fd_thres[6] = 0.7;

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
		EA_LOG_NOTICE("\tdraw mode: %d (0=VOUT, 1=stream, 2=DSP blur)\n", params->draw_mode);
		EA_LOG_NOTICE("\tYUV canvas ID: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tstream ID: %d\n", params->stream_id);
		EA_LOG_NOTICE("\tuse pyramid: %d, channel_id: %d, pyramid_det_layer: %d\n",
			params->use_pyramid, params->pyramid[0], params->pyramid[1]);
		EA_LOG_NOTICE("\tpnet max nms out: %d\n", params->pipe_max[0]);
		EA_LOG_NOTICE("\trnet max nms out: %d\n", params->pipe_max[1]);
		EA_LOG_NOTICE("\tpnet nms threshold: %f\n", params->fd_thres[0]);
		EA_LOG_NOTICE("\tall pnet nms threshold: %f\n", params->fd_thres[1]);
		EA_LOG_NOTICE("\trnet nms threshold: %f\n", params->fd_thres[2]);
		EA_LOG_NOTICE("\tonet nms threshold: %f\n", params->fd_thres[3]);
		EA_LOG_NOTICE("\tpnet score threshold: %f\n", params->fd_thres[4]);
		EA_LOG_NOTICE("\trnet score threshold: %f\n", params->fd_thres[5]);
		EA_LOG_NOTICE("\tonet score threshold: %f\n", params->fd_thres[6]);

		if (params->run_mode == RUN_MODE_FILE && strlen(params->output_dir) == 0) {
			EA_LOG_ERROR("output dir should not be empty in run mode 1\n");
			rval = -1;
			break;
		}
	} while (0);

	return rval;
}

static int live_init(live_ctx_t *live_ctx, live_params_t *params)
{
	int rval = 0;
	mtcnn_params_t net_params;
	char result_path[MAX_PATH_STRLEN + 1] = {0};
	ea_img_resource_data_t data;

	do {
		RVAL_OK(cv_env_init(live_ctx, params));

		memset(&net_params, 0, sizeof(mtcnn_params_t));
		net_params.log_level = params->log_level;
		net_params.model_dir = params->input_dir;

		net_params.pnet_max_nms_out = params->pipe_max[0];
		net_params.rnet_max_nms_out = params->pipe_max[1];
		net_params.pnet_nms_threshold = params->fd_thres[0];
		net_params.all_pnet_nms_threshold = params->fd_thres[1];
		net_params.rnet_nms_threshold = params->fd_thres[2];
		net_params.onet_nms_threshold = params->fd_thres[3];
		net_params.pnet_score_threshold = params->fd_thres[4];
		net_params.rnet_score_threshold = params->fd_thres[5];
		net_params.onet_score_threshold = params->fd_thres[6];
		if (params->run_mode == RUN_MODE_LIVE) {
			RVAL_OK(ea_img_resource_hold_data(live_ctx->img_resource, &data));
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			if (params->use_pyramid) {
				RVAL_ASSERT(data.tensor_group[params->pyramid[1]] != NULL);
				net_params.image_width = ea_tensor_shape(data.tensor_group[params->pyramid[1]])[EA_W];
				net_params.image_height = ea_tensor_shape(data.tensor_group[params->pyramid[1]])[EA_H];
			} else {
				RVAL_ASSERT(data.tensor_group[0] != NULL);
				net_params.image_width = ea_tensor_shape(data.tensor_group[0])[EA_W];
				net_params.image_height = ea_tensor_shape(data.tensor_group[0])[EA_H];
			}
		} else {
			net_params.image_width = 1920;
			net_params.image_height = 1080;
		}
		RVAL_OK(mtcnn_init(&live_ctx->mtcnn, &net_params));

		if (params->run_mode == RUN_MODE_FILE) {
			snprintf(result_path, sizeof(result_path), "%s", params->output_dir);
			strncat(result_path, RETINAFACE_DET_RESULT_FILE_NAME, MAX_PATH_STRLEN - strlen(result_path));
			live_ctx->result_file = fopen(result_path, "w");
			if (live_ctx->result_file == NULL) {
				EA_LOG_ERROR("fopen() failed on %s\n", result_path);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static void live_deinit(live_ctx_t *live_ctx, live_params_t *params)
{
	if (live_ctx->result_file) {
		fclose(live_ctx->result_file);
	}

	mtcnn_deinit(&live_ctx->mtcnn);
	cv_env_deinit(live_ctx, params);
	EA_LOG_NOTICE("live_deinit\n");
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
		if (params->run_mode == RUN_MODE_LIVE) {
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			if (params->use_pyramid) {
				RVAL_ASSERT(data.tensor_group[params->pyramid[1]] != NULL);
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[params->pyramid[1]], mtcnn_input(&live_ctx->mtcnn), EA_COLOR_YUV2RGB_NV12, EA_VP));
			} else {
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], mtcnn_input(&live_ctx->mtcnn), EA_COLOR_YUV2RGB_NV12, EA_VP));
			}
		} else {
			if (data.tensor_group == NULL) {
				EA_LOG_NOTICE("All files are handled\n");
				break;
			}
			RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], mtcnn_input(&live_ctx->mtcnn), EA_COLOR_BGR2RGB, EA_VP));
		}
#if 0	// save image data in tensor to JPEG file for debug
		RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[0], EA_TENSOR_COLOR_MODE_YUV_NV12, "/sdcard/mtcnn/out/src.jpg"));
		RVAL_OK(ea_tensor_to_jpeg(mtcnn_input(live_ctx->mtcnn), EA_TENSOR_COLOR_MODE_BGR, "/sdcard/mtcnn/out/input.jpg"));
#endif
		RVAL_OK(mtcnn_forward(&live_ctx->mtcnn));
		RVAL_OK(mtcnn_post_process(&live_ctx->mtcnn, &live_ctx->net_result));

		EA_MEASURE_TIME_END("process time: ");
		fps = ea_calc_fps(&calc_fps_ctx);
		if (fps > 0) {
			EA_LOG_NOTICE("fps %.1f\n", fps);
		}

		if (params->run_mode == RUN_MODE_LIVE && params->use_pyramid) {
			draw_detection(live_ctx, params, data.tensor_group[params->pyramid[1]]);
		} else {
			draw_detection(live_ctx, params, data.tensor_group[0]);
		}

		if (params->run_mode == RUN_MODE_FILE) {
			save_result(live_ctx);
		}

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

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&live_ctx, 0, sizeof(live_ctx_t));

	do {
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
