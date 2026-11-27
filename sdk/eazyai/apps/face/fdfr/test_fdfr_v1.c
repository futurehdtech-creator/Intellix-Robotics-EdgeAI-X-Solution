/*******************************************************************************
 * test_fdfr_live_v1.c
 *
 * History:
 *  2020/08/24  - [Du You] created
 *
 *
 * Copyright (C) 2020 Ambarella International LP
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

#include <signal.h>
#include <unistd.h>
#include <linux/fb.h>
#include <getopt.h>
#include <fcntl.h>
#include <dirent.h>
#include <pthread.h>

#include <eazyai.h>
#include <mtcnn.h>

#include "calc.h"
#include "mfn_face_db.h"
#include "fixed_binary_db.h"
#include "mobilefacenets.h"
#include "face_database.h"

#define MAX_PATH_STRLEN			256
#define MAX_LABEL_LEN				128
#define FDFR_DET_RESULT_FILE_NAME	"result.txt"
#define HIGH_RESOLUTION_BEGIN		800
#define ENABLE_DSP_BLUR_OPAQUE	0

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
	DRAW_MODE_STREAM_DSP_BLUR,
};

enum {
	RUN_MODE_LIVE,
	RUN_MODE_FILE,
};

typedef struct drawing_content_s {
	mtcnn_det_t detections[MOBILEFACENETS_MAX_OUT_NUM];
	int valid_det_count;
	char names[MOBILEFACENETS_MAX_OUT_NUM][D_MFN_FACE_NAME_LEN];
	float similarity[MOBILEFACENETS_MAX_OUT_NUM];
	uint32_t dsp_pts;
} drawing_content_t;

typedef struct fdfr_params_s {
	char input_dir[MAX_PATH_STRLEN + 1];
	char output_dir[MAX_PATH_STRLEN + 1];
	int max_loop_count;
	int log_level;
	int run_mode;
	int draw_mode;
	int canvas_id;
	int stream_id;

	int max_faces;
	float thresholds[2];
	int use_pyramid;
	int pyramid[3];	// chan_id, pyramid_det_layer(index for detection), pyramid_rec_layer(index for recognition)

	int measure_time[2];
} fdfr_params_t;

typedef struct fdfr_ctx_s {
	fdfr_params_t params;

	int sig_flag;
	int loop_count;
	int run_mode;

	ea_img_resource_t *img_resource;

	mtcnn_t mtcnn;
	mobilefacenets_t mobilefacenets;

	ea_display_t *display;

	FILE *result_file;

	// mtcnn pipeline out
	int fd_stop_flag;
	pthread_t fd_tidp;
	pthread_mutex_t fd_result_mutex;
	pthread_cond_t fd_result_cond;
	int fd_result_flag;
	ea_img_resource_data_t img_data;
	mtcnn_result_t mtcnn_result;

	drawing_content_t drawing_content;
	ea_tensor_t *fr_tensor;
	mobilefacenets_result_t mobilefacenets_result;
} fdfr_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static fdfr_ctx_t fdfr_ctx;

static int cv_env_init(fdfr_ctx_t *fdfr_ctx)
{
	int rval = 0;
	int features = 0;
	fdfr_params_t *params = &fdfr_ctx->params;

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
				fdfr_ctx->img_resource = ea_img_resource_new(EA_PYRAMID, (void *)(unsigned long)params->pyramid[0]);
			} else {
				fdfr_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
			}
		} else {
			fdfr_ctx->img_resource = ea_img_resource_new(EA_JPEG_FOLDER, (void *)params->input_dir);
		}

		RVAL_ASSERT(fdfr_ctx->img_resource != NULL);

		if (params->run_mode == RUN_MODE_LIVE) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				fdfr_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			} else {
				fdfr_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			}
		} else {
			fdfr_ctx->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_BBOX_TEXTBOX, (void *)params->output_dir);
		}

		RVAL_ASSERT(fdfr_ctx->display != NULL);
	} while(0);

	if (rval < 0) {
		if (fdfr_ctx->display) {
			ea_display_free(fdfr_ctx->display);
			fdfr_ctx->display = NULL;
		}

		if (fdfr_ctx->img_resource) {
			ea_img_resource_free(fdfr_ctx->img_resource);
			fdfr_ctx->img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(fdfr_ctx_t *fdfr_ctx)
{
	ea_display_free(fdfr_ctx->display);
	fdfr_ctx->display = NULL;
	ea_img_resource_free(fdfr_ctx->img_resource);
	fdfr_ctx->img_resource = NULL;
	ea_env_close();
}

#ifndef max
#define max(a,b) (((a) > (b)) ? (a) : (b))
#define min(a,b) (((a) < (b)) ? (a) : (b))
#endif

static int draw_detection(fdfr_ctx_t *fdfr_ctx, const ea_tensor_t *tensor)
{
	int rval = 0;
	fdfr_params_t *params = &fdfr_ctx->params;
	char text[MAX_LABEL_LEN + 1] = {0};
	float landmark_rect_x, landmark_rect_y, landmark_rect_w, landmark_rect_h;
	int i, k;
	float bbox_thickness, landmark_size;

	if (ea_display_obj_params(fdfr_ctx->display)->dis_win_w < HIGH_RESOLUTION_BEGIN) {
		bbox_thickness = 2;
		landmark_size = bbox_thickness * 2;
	} else {
		bbox_thickness = 4;
		landmark_size = bbox_thickness * 2;
	}

	ea_display_obj_params(fdfr_ctx->display)->border_thickness = bbox_thickness;
	landmark_rect_w = landmark_size / ea_display_obj_params(fdfr_ctx->display)->dis_win_w;
	landmark_rect_h = landmark_size / ea_display_obj_params(fdfr_ctx->display)->dis_win_h;

	ea_display_obj_params(fdfr_ctx->display)->obj_win_w = 1.0;
	ea_display_obj_params(fdfr_ctx->display)->obj_win_h = 1.0;
	if (params->run_mode == RUN_MODE_LIVE) {
		if (params->draw_mode == DRAW_MODE_STREAM_DSP_BLUR) {
			ea_display_obj_params(fdfr_ctx->display)->blur_strength = 2; // <=MAX_BLUR_STRENGTH in iav_ioctl.h
		}
	}

	ea_display_obj_params(fdfr_ctx->display)->font_size = 32;
	ea_display_obj_params(fdfr_ctx->display)->text_color = EA_16_COLORS_WHITE;
	do {
		for (i = 0; i < fdfr_ctx->drawing_content.valid_det_count; i++) {
			if (strlen(fdfr_ctx->drawing_content.names[i])) {
				snprintf(text, MAX_LABEL_LEN, "%s %.3f", fdfr_ctx->drawing_content.names[i],
					fdfr_ctx->drawing_content.similarity[i]);
				ea_display_obj_params(fdfr_ctx->display)->box_color = EA_16_COLORS_LIME;
			} else {
				text[0] = 0;
				ea_display_obj_params(fdfr_ctx->display)->box_color = EA_16_COLORS_YELLOW;
			}

			ea_display_obj_params(fdfr_ctx->display)->box_background_transparency = 0;
			ea_display_set_bbox(fdfr_ctx->display, text,
				fdfr_ctx->drawing_content.detections[i].x_start, fdfr_ctx->drawing_content.detections[i].y_start,
				fdfr_ctx->drawing_content.detections[i].x_end - fdfr_ctx->drawing_content.detections[i].x_start,
				fdfr_ctx->drawing_content.detections[i].y_end - fdfr_ctx->drawing_content.detections[i].y_start);

			if (params->run_mode == RUN_MODE_LIVE && params->draw_mode == DRAW_MODE_STREAM_DSP_BLUR) {
				;
			} else {
				for (k = 0; k < 5; k++) {
					ea_display_obj_params(fdfr_ctx->display)->box_color = EA_16_COLORS_GREEN + (ea_16_colors_t)k;
					ea_display_obj_params(fdfr_ctx->display)->box_background_transparency = 255;
					landmark_rect_x = max(fdfr_ctx->drawing_content.detections[i].landmarks[k][0] - landmark_rect_w / 2.0, 0.0);
					landmark_rect_y = max(fdfr_ctx->drawing_content.detections[i].landmarks[k][1] - landmark_rect_h / 2.0, 0.0);
					landmark_rect_w = min(landmark_rect_w, 1.0);
					landmark_rect_h = min(landmark_rect_h, 1.0);
					if (landmark_rect_x + landmark_rect_w > 1.0 || landmark_rect_y + landmark_rect_h > 1.0) {
						continue;
					}

					ea_display_set_bbox(fdfr_ctx->display, "", landmark_rect_x, landmark_rect_y,
						landmark_rect_w, landmark_rect_h);
				}
			}
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			ea_display_refresh(fdfr_ctx->display, (void *)(unsigned long)fdfr_ctx->drawing_content.dsp_pts);
		} else {
			ea_display_refresh(fdfr_ctx->display, (void *)tensor/*tensor*/);
		}
	} while (0);

	return rval;
}

static void *fd_thread_func(void *arg)
{
	int rval = 0;
	fdfr_ctx_t *ctx = (fdfr_ctx_t *)arg;
	fdfr_params_t *params = &ctx->params;
	ea_img_resource_data_t data;
	EA_MEASURE_TIME_DECLARE();

	do {
		RVAL_OK(ea_img_resource_hold_data(ctx->img_resource, &data));
		if (params->measure_time[0]) {
			EA_MEASURE_TIME_START();
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			if (params->use_pyramid) {
				RVAL_ASSERT(data.tensor_group[params->pyramid[1]] != NULL);
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[params->pyramid[1]], mtcnn_input(&ctx->mtcnn), EA_COLOR_YUV2RGB_NV12, EA_VP));
			} else {
				RVAL_ASSERT(data.tensor_group[0] != NULL);
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], mtcnn_input(&ctx->mtcnn), EA_COLOR_YUV2RGB_NV12, EA_VP));
			}
		} else {
			if (data.tensor_group != NULL) {
				RVAL_ASSERT(data.tensor_group[0] != NULL);
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], mtcnn_input(&ctx->mtcnn), EA_COLOR_BGR2RGB, EA_VP));
			}
		}

#if 0 // save jpg images to debug
		static int index = 0;
		char path[128];
		snprintf(path, 128, "/root/out/fd_%03d.jpg", index);
		ea_tensor_to_jpeg(mtcnn_input(&ctx->mtcnn), EA_TENSOR_COLOR_MODE_RGB, path);
		index++;
#endif

		if (data.tensor_group) {
			RVAL_OK(mtcnn_forward(&ctx->mtcnn));
		} else {
			usleep(1000 * 10);
		}

		if (params->measure_time[0]) {
			EA_MEASURE_TIME_END("fd: ");
		}

		RVAL_OK(pthread_mutex_lock(&ctx->fd_result_mutex));
		while (ctx->fd_result_flag != 0) {
			RVAL_OK(pthread_cond_wait(&ctx->fd_result_cond, &ctx->fd_result_mutex));
		}

		RVAL_BREAK();
		if (data.tensor_group) {
			RVAL_OK(mtcnn_post_process(&ctx->mtcnn, &ctx->mtcnn_result));
		} else {
			ctx->mtcnn_result.valid_det_count = 0;
		}

		ctx->img_data = data;
		ctx->fd_result_flag = 1;
		RVAL_OK(pthread_cond_signal(&ctx->fd_result_cond));
		RVAL_OK(pthread_mutex_unlock(&ctx->fd_result_mutex));
	} while (ctx->fd_stop_flag == 0);

	return (void *)(unsigned long)rval;
}

static int pipe_data(fdfr_ctx_t *fdfr_ctx, uint32_t *det_num)
{
	int rval = 0;
	fdfr_params_t *params = &fdfr_ctx->params;
	size_t shape[4];
	ea_tensor_t *fr_tensor;
	int batch_num;
	float landmarks[5 * 2];
	const char *name;
	float similarity;
	int i, k, p;
	TUI8 * output_addr;
	img_tool_similarity_transform_t tranform;
	TFloat fixed_dim[5 * 2] = {
		30.2946, 51.6963,
		65.5318, 51.6963,
		48.0252, 71.7366,
		33.5493, 92.3655,
		62.7299, 92.3655};
	EA_MEASURE_TIME_DECLARE();

	do {
		if (params->measure_time[1]) {
			EA_MEASURE_TIME_START();
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			if (params->use_pyramid) {
				RVAL_ASSERT(fdfr_ctx->img_data.tensor_group[params->pyramid[2]] != NULL);
				if (fdfr_ctx->fr_tensor == NULL) {
					shape[0] = 1;
					shape[1] = 3;
					shape[2] = ea_tensor_shape(fdfr_ctx->img_data.tensor_group[params->pyramid[2]])[2];
					shape[3] = ea_tensor_shape(fdfr_ctx->img_data.tensor_group[params->pyramid[2]])[3];
					fdfr_ctx->fr_tensor = ea_tensor_new(EA_U8, shape, 0);
					RVAL_ASSERT(fdfr_ctx->fr_tensor != NULL);
				}

				RVAL_OK(ea_cvt_color_resize(fdfr_ctx->img_data.tensor_group[params->pyramid[2]], fdfr_ctx->fr_tensor, EA_COLOR_YUV2BGR_NV12, EA_VP));
			} else {
				RVAL_ASSERT(fdfr_ctx->img_data.tensor_group[0] != NULL);
				if (fdfr_ctx->fr_tensor == NULL) {
					shape[0] = 1;
					shape[1] = 3;
					shape[2] = ea_tensor_shape(fdfr_ctx->img_data.tensor_group[0])[2];
					shape[3] = ea_tensor_shape(fdfr_ctx->img_data.tensor_group[0])[3];
					fdfr_ctx->fr_tensor = ea_tensor_new(EA_U8, shape, 0);
					RVAL_ASSERT(fdfr_ctx->fr_tensor != NULL);
				}

				RVAL_OK(ea_cvt_color_resize(fdfr_ctx->img_data.tensor_group[0], fdfr_ctx->fr_tensor, EA_COLOR_YUV2BGR_NV12, EA_VP));
			}

			fr_tensor = fdfr_ctx->fr_tensor;
		} else {
			if (fdfr_ctx->img_data.tensor_group == NULL) {
				EA_LOG_NOTICE("All files are handled\n");
				fdfr_ctx->sig_flag = 1;
				break;
			}

			RVAL_ASSERT(fdfr_ctx->img_data.tensor_group[0] != NULL);
			fr_tensor = fdfr_ctx->img_data.tensor_group[0];
		}

		EA_LOG_NOTICE("det: %d\n", fdfr_ctx->mtcnn_result.valid_det_count);
		batch_num = min(params->max_faces, fdfr_ctx->mtcnn_result.valid_det_count);
		*det_num = batch_num;

		memset(&fdfr_ctx->drawing_content, 0, sizeof(drawing_content_t));
		memcpy(fdfr_ctx->drawing_content.detections, fdfr_ctx->mtcnn_result.detections,
			batch_num * sizeof(mtcnn_det_t));
		fdfr_ctx->drawing_content.dsp_pts = fdfr_ctx->img_data.dsp_pts;
		fdfr_ctx->drawing_content.valid_det_count = batch_num;
		if (batch_num == 0) {
			break;
		}

		RVAL_OK(ea_tensor_sync_cache(fr_tensor, EA_VP, EA_CPU));
		for (i = 0; i < batch_num; i++) {
			EA_LOG_DEBUG("score %d: %f\n", i, fdfr_ctx->mtcnn_result.detections[i].score);
			if (params->log_level >= EA_LOG_LEVEL_DEBUG) {
				printf("landmarks in observer view (left eye, right eye, nose, mouth left, mouth right)\n");
				for (k = 0; k < 5; k++) {
					printf("%f ", fdfr_ctx->mtcnn_result.detections[i].landmarks[k][0]);
					printf("%f\n", fdfr_ctx->mtcnn_result.detections[i].landmarks[k][1]);
				}
			}

			p = 0;
			for (k = 0; k < 5; k++) {
				landmarks[p++] = fdfr_ctx->mtcnn_result.detections[i].landmarks[k][0] * ea_tensor_shape(fr_tensor)[3];
				landmarks[p++] = fdfr_ctx->mtcnn_result.detections[i].landmarks[k][1] * ea_tensor_shape(fr_tensor)[2];
			}

			// affine
			img_tool_setup_similarity_transform_5(&tranform, landmarks, fixed_dim);
			output_addr = (uint8_t *)ea_tensor_data(mobilefacenets_input(&fdfr_ctx->mobilefacenets))
				+ i * ea_tensor_shape(mobilefacenets_input(&fdfr_ctx->mobilefacenets))[1]
				* ea_tensor_shape(mobilefacenets_input(&fdfr_ctx->mobilefacenets))[2]
				* ea_tensor_pitch(mobilefacenets_input(&fdfr_ctx->mobilefacenets));

			img_tool_similarity_transform_u8(&tranform,
				(TUI8 *)ea_tensor_data(fr_tensor), output_addr,
				ea_tensor_shape(fr_tensor)[3], ea_tensor_shape(fr_tensor)[2],
				ea_tensor_shape(mobilefacenets_input(&fdfr_ctx->mobilefacenets))[3], ea_tensor_shape(mobilefacenets_input(&fdfr_ctx->mobilefacenets))[2],
				ea_tensor_pitch(fr_tensor), ea_tensor_pitch(mobilefacenets_input(&fdfr_ctx->mobilefacenets)));
		}

		RVAL_OK(ea_tensor_sync_cache(mobilefacenets_input(&fdfr_ctx->mobilefacenets), EA_CPU, EA_VP));

		RVAL_OK(mobilefacenets_vp_forward(&fdfr_ctx->mobilefacenets, batch_num));
		RVAL_OK(mobilefacenets_arm_post_process(&fdfr_ctx->mobilefacenets, &fdfr_ctx->mobilefacenets_result));

		for (i = 0; i < fdfr_ctx->mobilefacenets_result.valid_count; i++) {
			name = face_database_check(fdfr_ctx->mobilefacenets_result.feature_vectors[i], &similarity);
			if (name && similarity > params->thresholds[1]) {
				memset(fdfr_ctx->drawing_content.names[i], 0, sizeof(fdfr_ctx->drawing_content.names[i]));
				snprintf(fdfr_ctx->drawing_content.names[i], sizeof(fdfr_ctx->drawing_content.names[i]), "%s", name);
				fdfr_ctx->drawing_content.similarity[i] = similarity;
				EA_LOG_NOTICE("++++++++++ %s %f\n", name, similarity);
			}
		}

		RVAL_OK(face_database_record(fdfr_ctx->mobilefacenets_result.feature_vectors, fdfr_ctx->mobilefacenets_result.valid_count));

		if (params->measure_time[1]) {
			EA_MEASURE_TIME_END("fr: ");
		}
	} while (0);

	return rval;
}

static int save_result(fdfr_ctx_t *fdfr_ctx)
{
	int rval = 0;
	int i;

	if (fdfr_ctx->drawing_content.valid_det_count > 0) {
		for (i = 0; i < fdfr_ctx->drawing_content.valid_det_count; i++) {
			fprintf(fdfr_ctx->result_file, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f \n",
				fdfr_ctx->drawing_content.detections[i].score,
				fdfr_ctx->drawing_content.detections[i].x_start,
				fdfr_ctx->drawing_content.detections[i].y_start,
				fdfr_ctx->drawing_content.detections[i].x_end,
				fdfr_ctx->drawing_content.detections[i].y_end,
				fdfr_ctx->drawing_content.detections[i].landmarks[0][0],
				fdfr_ctx->drawing_content.detections[i].landmarks[0][1],
				fdfr_ctx->drawing_content.detections[i].landmarks[1][0],
				fdfr_ctx->drawing_content.detections[i].landmarks[1][1],
				fdfr_ctx->drawing_content.detections[i].landmarks[2][0],
				fdfr_ctx->drawing_content.detections[i].landmarks[2][1],
				fdfr_ctx->drawing_content.detections[i].landmarks[3][0],
				fdfr_ctx->drawing_content.detections[i].landmarks[3][1],
				fdfr_ctx->drawing_content.detections[i].landmarks[4][0],
				fdfr_ctx->drawing_content.detections[i].landmarks[4][1]);
		}

		fprintf(fdfr_ctx->result_file, "\n");
	}

	return rval;
}

#define	NO_ARG	0
#define	HAS_ARG	1

static struct option long_options[] = {
	{"input_dir", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"loop_count", HAS_ARG, 0, 'n'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"run_mode", HAS_ARG, 0, 'm'},
	{"draw_mode", HAS_ARG, 0, 'a'},
	{"canvas_id", HAS_ARG, 0, 'b'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"max_faces", HAS_ARG, 0, 'e'},
	{"thresholds", HAS_ARG, 0, 'f'},
	{"pyramid", HAS_ARG, 0, 'k'},
	{"measure_time", HAS_ARG, 0, 't'},
	{0, 0, 0, 0}
};

static const char *short_options = "i:o:n:l:m:a:b:s:e:f:k:t:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tpath to folder containing model binaries(pnet*.bin, rnet.bin, onet.bin, mfacenet.bin), database binary(database.bin), etc."},
	{"", "\t\tpath to folder which will save generated binaries."},
	{"", "\t\tloop count to run. -1 means endless loop."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\trun mode, 0=live, 1=capture(save rgb(or bgr) data to binary file), 2=file(use rgb(or bgr) data from binary file)."},
	{"", "\t\tdraw mode, 0=draw on frame buffer, 1=draw on stream overlay, 2=draw on frame buffer with half screen."},
	{"", "\t\tYUV canvas ID."},
	{"", "\t\tstream ID to draw."},
	{"", "\t\tMobileFaceNets's max_batch_num."},
	{"", "\t\tThresholds in order of FD, FR. e.g. 0.8,0.8"},
	{"", "\t\tIAV pyramid configuration in order of chan_id, pyramid_det_layer(index for detection), pyramid_rec_layer(index for recognition). e.g. 0,1,0"},
	{"", "\t\tmeasure time flag in order of fd,fr. e.g. 0,1"},
};

static void usage(void)
{
	printf("test_fdfr_live_v1 usage:\n");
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

static int parse_param(int argc, char **argv, fdfr_params_t *params)
{
	int rval = 0;
	int ch;
	int option_index = 0;
	int value;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("input dir path is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN - 1) {
					printf("input dir path should be no more than %d characters, %s\n", MAX_PATH_STRLEN - 1, optarg);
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
					printf("output dir path is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN - 1) {
					printf("output dir path should be no more than %d characters, %s\n", MAX_PATH_STRLEN - 1, optarg);
					rval = -1;
					break;
				}

				snprintf(params->output_dir, sizeof(params->output_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->output_dir, "/", MAX_PATH_STRLEN - strlen(params->output_dir));
				}
				break;
			case 'n':
				params->max_loop_count = atoi(optarg);
				break;
			case 'l':
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log level is wrong, %d\n", params->log_level);
					return -1;
				}
				break;
			case 'm':
				params->run_mode = atoi(optarg);
				if (params->run_mode < 0) {
					printf("run mode is wrong, %d\n", params->run_mode);
					rval = -1;
					break;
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
			case 'e':
				params->max_faces = atoi(optarg);
				if (params->max_faces < 0) {
					printf("max faces values is wrong, %d\n", params->max_faces);
					rval = -1;
					break;
				}
				break;
			case 'f':
				value = sscanf(optarg, "%f,%f",
					&params->thresholds[0], &params->thresholds[1]);
				if (value != 2) {
					printf("Thresholds values are wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'k':
				value = sscanf(optarg, "%d,%d,%d",
					&params->pyramid[0], &params->pyramid[1], &params->pyramid[2]);
				if (value != 3) {
					printf("IAV pyramid configuration is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				params->use_pyramid = 1;
				break;
			case 't':
				value = sscanf(optarg, "%d,%d",
					&params->measure_time[0], &params->measure_time[1]);
				if (value != 2) {
					printf("measure time flags are wrong, %s\n", optarg);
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

static int init_param(int argc, char **argv, fdfr_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(fdfr_params_t));

	params->input_dir[0] = '\0';
	params->output_dir[0] = '\0';
	params->max_loop_count = -1;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->run_mode = 0;
	params->draw_mode = 0;
	params->canvas_id = 1;
	params->stream_id = 0;
	params->max_faces = 4;
	params->thresholds[0] = 0.8;
	params->thresholds[1] = 0.7;
	params->use_pyramid = 0;
	params->pyramid[0] = 0;
	params->pyramid[1] = 0;
	params->pyramid[2] = 0;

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

		EA_LOG_NOTICE("FDFR parameters:\n");
		EA_LOG_NOTICE("\tinput dir: %s\n", params->input_dir);
		EA_LOG_NOTICE("\toutput dir: %s\n", params->output_dir);
		EA_LOG_NOTICE("\tloop count to run: %d\n", params->max_loop_count);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\trun mode: %d (0=live, 1=file)\n", params->run_mode);
		EA_LOG_NOTICE("\tdraw mode: %d (0=fb, 1=overlay, 2=DSP blur)\n", params->draw_mode);
		EA_LOG_NOTICE("\tYUV canvas ID: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tstream ID: %d\n", params->stream_id);
		EA_LOG_NOTICE("\tmax faces: %d\n", params->max_faces);
		EA_LOG_NOTICE("\tthresholds: %f,%f\n",
			params->thresholds[0], params->thresholds[1]);
		EA_LOG_NOTICE("\tIAV pyramid: %s %d,%d,%d\n", params->use_pyramid == 0 ? "not use" : "use",
			params->pyramid[0], params->pyramid[1], params->pyramid[2]);

		if (strlen(params->input_dir) == 0) {
			EA_LOG_ERROR("input dir should not be empty\n");
			rval = -1;
			break;
		}

		if (params->run_mode == RUN_MODE_FILE && strlen(params->output_dir) == 0) {
			EA_LOG_ERROR("output dir should not be empty in run mode 1\n");
			rval = -1;
			break;
		}
	} while (0);

	return rval;
}

static int fdfr_init(fdfr_ctx_t *fdfr_ctx)
{
	int rval = 0;
	fdfr_params_t *params = &fdfr_ctx->params;
	mtcnn_params_t mtcnn_params;
	mobilefacenets_params_t mobilefacenets_params;
	char mobilefacenets_model_path[MAX_PATH_STRLEN + 1] = {0};
	char result_path[MAX_PATH_STRLEN + 1] = {0};
	ea_img_resource_data_t data;

	do {
		RVAL_OK(cv_env_init(fdfr_ctx));
		RVAL_OK(face_database_init(params->input_dir, params->log_level));

		memset(&mtcnn_params, 0, sizeof(mtcnn_params_t));
		mtcnn_params.log_level = params->log_level;
		mtcnn_params.model_dir = params->input_dir;

		mtcnn_params.pnet_max_nms_out = params->max_faces * 10;
		mtcnn_params.rnet_max_nms_out = params->max_faces * 5;
		mtcnn_params.pnet_nms_threshold = 0.5;
		mtcnn_params.all_pnet_nms_threshold = 0.7;
		mtcnn_params.rnet_nms_threshold = 0.7;
		mtcnn_params.onet_nms_threshold = 0.7;
		mtcnn_params.pnet_score_threshold = 0.6;
		mtcnn_params.rnet_score_threshold = 0.7;
		mtcnn_params.onet_score_threshold = params->thresholds[0];
		if (params->run_mode == RUN_MODE_LIVE) {
			RVAL_OK(ea_img_resource_hold_data(fdfr_ctx->img_resource, &data));
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			if (params->use_pyramid) {
				RVAL_ASSERT(data.tensor_group[params->pyramid[1]] != NULL);
				mtcnn_params.image_width = ea_tensor_shape(data.tensor_group[params->pyramid[1]])[EA_W];
				mtcnn_params.image_height = ea_tensor_shape(data.tensor_group[params->pyramid[1]])[EA_H];
			} else {
				RVAL_ASSERT(data.tensor_group[0] != NULL);
				mtcnn_params.image_width = ea_tensor_shape(data.tensor_group[0])[EA_W];
				mtcnn_params.image_height = ea_tensor_shape(data.tensor_group[0])[EA_H];
			}
		} else {
			mtcnn_params.image_width = 1920;
			mtcnn_params.image_height = 1080;
		}
		RVAL_OK(mtcnn_init(&fdfr_ctx->mtcnn, &mtcnn_params));

		memset(&mobilefacenets_params, 0, sizeof(mobilefacenets_params_t));
		mobilefacenets_params.log_level = params->log_level;
		snprintf(mobilefacenets_model_path, sizeof(mobilefacenets_model_path), "%s", params->input_dir);
		strncat(mobilefacenets_model_path, MOBILEFACENETS_MODEL_BINARY_NAME, MAX_PATH_STRLEN - strlen(mobilefacenets_model_path));
		mobilefacenets_params.model_path = mobilefacenets_model_path;

		mobilefacenets_params.max_batch_num = params->max_faces;
		RVAL_OK(mobilefacenets_init(&fdfr_ctx->mobilefacenets, &mobilefacenets_params));

		if (params->run_mode == RUN_MODE_FILE) {
			snprintf(result_path, sizeof(result_path), "%s", params->output_dir);
			strncat(result_path, FDFR_DET_RESULT_FILE_NAME, MAX_PATH_STRLEN - strlen(result_path));
			fdfr_ctx->result_file = fopen(result_path, "w");
			if (fdfr_ctx->result_file == NULL) {
				EA_LOG_ERROR("fopen() failed on %s\n", result_path);
				rval = -1;
				break;
			}
		}

		RVAL_OK(pthread_mutex_init(&fdfr_ctx->fd_result_mutex, NULL));
		RVAL_OK(pthread_cond_init(&fdfr_ctx->fd_result_cond, NULL));
		RVAL_OK(pthread_create(&fdfr_ctx->fd_tidp, NULL, fd_thread_func, fdfr_ctx));
	} while (0);

	return rval;
}

static void fdfr_deinit(fdfr_ctx_t *fdfr_ctx)
{
	pthread_mutex_destroy(&fdfr_ctx->fd_result_mutex);
	pthread_cond_destroy(&fdfr_ctx->fd_result_cond);

	ea_tensor_free(fdfr_ctx->fr_tensor);
	if (fdfr_ctx->result_file) {
		fclose(fdfr_ctx->result_file);
	}

	mobilefacenets_deinit(&fdfr_ctx->mobilefacenets);
	mtcnn_deinit(&fdfr_ctx->mtcnn);
	face_database_deinit();
	cv_env_deinit(fdfr_ctx);

	EA_LOG_NOTICE("fdfr_deinit\n");
}

static int fdfr_run_loop(fdfr_ctx_t *fdfr_ctx)
{
	int rval = 0;
	fdfr_params_t *params = &fdfr_ctx->params;
	ea_calc_fps_ctx_t calc_fps_ctx;
	float fps;
	uint32_t det_num;

	memset(&calc_fps_ctx, 0, sizeof(ea_calc_fps_ctx_t));
	calc_fps_ctx.count_period = 100;

	do {
		RVAL_OK(pthread_mutex_lock(&fdfr_ctx->fd_result_mutex));
		while (fdfr_ctx->fd_result_flag == 0) {
			RVAL_OK(pthread_cond_wait(&fdfr_ctx->fd_result_cond, &fdfr_ctx->fd_result_mutex));
		}

		RVAL_BREAK();

		RVAL_OK(pipe_data(fdfr_ctx, &det_num));
		if (fdfr_ctx->sig_flag) {
			break;
		}

		fps = ea_calc_fps(&calc_fps_ctx);
		if (fps > 0) {
			EA_LOG_NOTICE("fps %.1f\n", fps);
		}

		if (params->run_mode == RUN_MODE_LIVE && params->use_pyramid) {
			draw_detection(fdfr_ctx, fdfr_ctx->img_data.tensor_group[params->pyramid[1]]);
		} else {
			draw_detection(fdfr_ctx, fdfr_ctx->img_data.tensor_group[0]);
		}

		if (params->run_mode == RUN_MODE_FILE) {
			save_result(fdfr_ctx);
		}

		ea_img_resource_drop_data(fdfr_ctx->img_resource, &fdfr_ctx->img_data);

		fdfr_ctx->loop_count++;
		if (((params->max_loop_count > 0 && fdfr_ctx->loop_count >= params->max_loop_count)
			|| fdfr_ctx->sig_flag)) {
			break;
		}

		fdfr_ctx->fd_result_flag = 0;
		RVAL_OK(pthread_cond_signal(&fdfr_ctx->fd_result_cond));
		RVAL_OK(pthread_mutex_unlock(&fdfr_ctx->fd_result_mutex));
	} while (1);

	fdfr_ctx->fd_stop_flag = 1;
	fdfr_ctx->fd_result_flag = 0;
	pthread_cond_signal(&fdfr_ctx->fd_result_cond);
	pthread_mutex_unlock(&fdfr_ctx->fd_result_mutex);
	pthread_join(fdfr_ctx->fd_tidp, NULL);
	EA_LOG_NOTICE("FDFR stops after %d loops\n", fdfr_ctx->loop_count);

	return rval;
}

static void __sig_stop(int a)
{
	(void)a;
	fdfr_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, __sig_stop);
	signal(SIGQUIT, __sig_stop);
	signal(SIGTERM, __sig_stop);

	memset(&fdfr_ctx, 0, sizeof(fdfr_ctx_t));

	do {
		rval = init_param(argc, argv, &fdfr_ctx.params);
		if (rval < 0) {
			break;
		}

		RVAL_OK(fdfr_init(&fdfr_ctx));
		RVAL_OK(fdfr_run_loop(&fdfr_ctx));
	} while (0);

	fdfr_deinit(&fdfr_ctx);

	return rval;
}
