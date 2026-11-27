/*******************************************************************************
 * nn_arm_show_result.cpp
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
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
#include <unistd.h>
#include <eazyai.h>
#include <string.h>
#include <opencv2/opencv.hpp>
#include "nn_arm.h"
#include "nn_arm_show_result.h"

#ifndef max
#define max(a,b) (((a) > (b)) ? (a) : (b))
#define min(a,b) (((a) < (b)) ? (a) : (b))
#endif

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = 0;
	segment_result_t *result = NULL;
	ea_tensor_t *output = NULL;

	do {
		result = (segment_result_t *)arg;
		RVAL_ASSERT(result != NULL);
		output = result->output_tensor;
		RVAL_ASSERT(output != NULL);
		RVAL_ASSERT(rotate_type == 0);
		cv::Mat src_img(ea_tensor_shape(output)[EA_H], ea_tensor_shape(output)[EA_W], CV_8UC1, ea_tensor_data(output), ea_tensor_pitch(output));
		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);
		cv::resize(src_img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

void save_bbox_to_txt(detection_result_t *res,
	char *test_file_name, int f_result)
{
	char result[MAX_STR_LEN] = {0};
	size_t ret;
	int i;
	if (res->valid_det_count > 0) {
		memset(result, 0, MAX_STR_LEN);
		snprintf(result, MAX_STR_LEN, "%s\n", test_file_name);
		ret = write(f_result, result, strlen(result));
		if (ret != strlen(result)) {
			EA_LOG_ERROR("save result to txt file error.\n");
		}
	}
	for (i = 0; i < res->valid_det_count; i++) {
		memset(result, 0, MAX_STR_LEN);
		snprintf(result, MAX_STR_LEN,
			"id: %d, score: %f, x_min: %f, y_min: %f, x_max: %f, y_max: %f",
			res->detections[i].id,
			res->detections[i].score,
			res->detections[i].x_start,
			res->detections[i].y_start,
			res->detections[i].x_end,
			res->detections[i].y_end);
		ret = write(f_result, result, strlen(result));
		if (ret != strlen(result)) {
			EA_LOG_ERROR("save result to txt file error.\n");
		}
		ret = write(f_result, "\n", 1);
		if (ret != 1) {
			EA_LOG_ERROR("save result to txt file error.\n");
		}
	}
}

int draw_detection_bbox_textbox(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = 0;
	char text[MAX_LABEL_LEN];
	int i;
	detection_result_t *res = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		res = (detection_result_t *)ctx->result;
		if (ctx->display != NULL) {
			ea_display_obj_params(ctx->display)->obj_win_w = 1.0;
			ea_display_obj_params(ctx->display)->obj_win_h = 1.0;
			if (ea_display_obj_params(ctx->display)->dis_win_w < HIGH_RESOLUTION_BEGIN) {
				ea_display_obj_params(ctx->display)->border_thickness = 2;
				ea_display_obj_params(ctx->display)->font_size = 18;
			} else {
				ea_display_obj_params(ctx->display)->border_thickness = 5;
				ea_display_obj_params(ctx->display)->font_size = 32;
			}

			ea_display_obj_params(ctx->display)->text_color = EA_16_COLORS_WHITE;

			RVAL_ASSERT(res != NULL);
			if (ctx->roi != NULL && ctx->roi->x >= 0 && ctx->roi->y >= 0 && ctx->roi->w > 0 && ctx->roi->h > 0) {
				ea_display_obj_params(ctx->display)->obj_win_w = 720.0;
				ea_display_obj_params(ctx->display)->obj_win_h = 480.0;
				snprintf(text, MAX_LABEL_LEN, "%s","");
				ea_display_obj_params(ctx->display)->box_color = EA_16_COLORS_WHITE;
				ea_display_set_bbox(ctx->display, text,
					ctx->roi->x,
					ctx->roi->y,
					ctx->roi->w,
					ctx->roi->h);
				for (i = 0; i < res->valid_det_count; i++) {
					snprintf(text, MAX_LABEL_LEN, "%s", res->detections[i].label);
					ea_display_obj_params(ctx->display)->box_color = (ea_16_colors_t)(res->detections[i].id % EA_16_COLORS_MAX_NUM);
					ea_display_set_bbox(
							ctx->display, text,
						res->detections[i].x_start * (ctx->roi->w) + (float)(ctx->roi->x),
						res->detections[i].y_start * (ctx->roi->h) + (float)(ctx->roi->y),
						res->detections[i].x_end * (ctx->roi->w) - res->detections[i].x_start * (ctx->roi->w),
						res->detections[i].y_end * (ctx->roi->h) - res->detections[i].y_start * (ctx->roi->h));
				}
			} else {
				for (i = 0; i < res->valid_det_count; i++) {
					snprintf(text, MAX_LABEL_LEN, "%s",
					res->detections[i].label);
					ea_display_obj_params(ctx->display)->box_color =
					(ea_16_colors_t)(res->detections[i].id % EA_16_COLORS_MAX_NUM);
					ea_display_set_bbox(ctx->display, text,
						res->detections[i].x_start,
						res->detections[i].y_start,
						res->detections[i].x_end - res->detections[i].x_start,
						res->detections[i].y_end - res->detections[i].y_start);
				}
			}

			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
				ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts);
			} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
				ea_display_refresh(ctx->display, (void *)tensor);
			} else {
				EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
			}
		}
	} while (0);

	return rval;
}

int init_color_table(ea_display_rgba_t *colors_table, int color_num)
{
	int rval = EA_SUCCESS;
	int ind[MAX_COLOR_NUM];
	int i, shift;

	do {
		RVAL_ASSERT(color_num <= MAX_COLOR_NUM);

		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);
		for (i = 0; i < color_num; i++) {
			ind[i] = i;
		}

		// init color_num color and alpha table
		for (shift = 7; shift >= 0; shift--) {
			for (i = 0; i < color_num; i++) {
				colors_table[i].r |= ((ind[i] >> 0) & 1) << shift;
				colors_table[i].g |= ((ind[i] >> 1) & 1) << shift;
				colors_table[i].b |= ((ind[i] >> 2) & 1) << shift;
				colors_table[i].a = SEGMENTATION_MAP_TRANSPARENCY;
			}

			for (i = 0; i < color_num; i++) {
				ind[i] >>= 3;
			}
		}
	} while (0);

	return rval;
}

int draw_detection_img(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = 0;

	do {
		RVAL_ASSERT(ctx != NULL);
		if (ctx->display != NULL) {
			RVAL_OK(ea_display_set_256_colors_image_with_cb(ctx->display, &draw_256_colors_image, ctx->result));
			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
				ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts);
			} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
				ea_display_refresh(ctx->display, (void *)tensor);
			} else {
				EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
			}
		}
	} while (0);

	return rval;
}

int get_tensor_by_name_from_output(vp_output_t *vp_output, char *name, ea_tensor_t **tensor)
{
	int rval = EA_SUCCESS;
	int i;

	do {
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(name != NULL);
		RVAL_ASSERT(tensor != NULL);
		*tensor = NULL;
		for (i = 0; i < vp_output->out_num; i++) {
			if (!strcmp(name, vp_output->out[i].tensor_name)) {
				*tensor = vp_output->out[i].out;
			}
		}
		if (*tensor == NULL) {
			rval = EA_FAIL;
		}
	} while (0);

	return rval;
}
