/*******************************************************************************
 * bisenet.c
 *
 * History:
 *  2019/04/01  - [Monica Yang] created
 *  2022/08/10  - [Qiangqiang Zhang] modified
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
#include <opencv2/opencv.hpp>

#include <eazyai.h>
#include "nn_lua.h"
#include "nn_arm.h"
#include "nn_arm_result.h"

#include "bisenet.h"

#define BISENET_MAP_USED_CLUT_NUM (4)
#define BISENET_MAX_NAME_LEN (256)
typedef struct bisenet_arm_cfg_s {
	char output_class[BISENET_MAX_NAME_LEN];
	int img_w;
	int img_h;
	int roi_x;
	int roi_y;
	int roi_w;
	int roi_h;
} bisenet_arm_cfg_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int init_color_table_for_bisenet(ea_display_rgba_t *colors_table, int color_num)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(colors_table != NULL);
		RVAL_ASSERT(color_num <= MAX_COLOR_NUM);

		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);

		/* specify color for BiseNet segmentation */
		/* class #1, CUSTOM_LIGHT_GREEN, freespace */
		colors_table[1].r = 0;
		colors_table[1].g = 255;
		colors_table[1].b = 16;
		colors_table[1].a = 96;

		/* class #2, YELLOW, lanemark */
		colors_table[2].r = 255;
		colors_table[2].g = 255;
		colors_table[2].b = 0;
		colors_table[2].a = 176;

		/* class #3, BLUE, curb */
		colors_table[3].r = 0;
		colors_table[3].g = 0;
		colors_table[3].b = 255;
		colors_table[3].a = 96;
	} while (0);

	return rval;
}

static int draw_segmentation_map(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	bisenet_result_t *bisenet_result = NULL;
	bisenet_arm_cfg_t *bisenet_cfg = NULL;
	int rect_x = 0;
	int rect_y = 0;
	int rect_w = 0;
	int rect_h = 0;
	nn_arm_context_t *ctx = NULL;

	do {
		RVAL_ASSERT(buffer != NULL);
		RVAL_ASSERT(arg != NULL);
		RVAL_ASSERT(rotate_type == 0);

		ctx = (nn_arm_context_t *)arg;
		bisenet_result = (bisenet_result_t *)ctx->result;;
		bisenet_cfg = (bisenet_arm_cfg_t *)ctx->nn_arm_config;

		if ((bisenet_cfg->roi_w != 0) && (bisenet_cfg->roi_h != 0)) {
			rect_x = bisenet_cfg->roi_x * w / bisenet_cfg->img_w;
			rect_y = bisenet_cfg->roi_y * h / bisenet_cfg->img_h;
			rect_w = bisenet_cfg->roi_w * w / bisenet_cfg->img_w;
			rect_h = bisenet_cfg->roi_h * h / bisenet_cfg->img_h;
		} else {
			rect_x = 0;
			rect_y = 0;
			rect_w = w;
			rect_h = h;
		}

		EA_LOG_DEBUG("[Original img_input: %d x %d, ROI:%d, %d, %d, %d], "
			"[display_buffer: w:%d, h:%d, pitch:%d, Rect: %d, %d, %d, %d], "
			"[output_w:%ld, output_h:%ld, output_size:%lu] \n",
			bisenet_cfg->img_w, bisenet_cfg->img_h,
			bisenet_cfg->roi_x, bisenet_cfg->roi_y, bisenet_cfg->roi_w, bisenet_cfg->roi_h,
			w, h, pitch, rect_x, rect_y, rect_w, rect_h,
			ea_tensor_shape(bisenet_result->output)[EA_W], ea_tensor_shape(bisenet_result->output)[EA_H],
			ea_tensor_size(bisenet_result->output));

		RVAL_OK(ea_tensor_sync_cache(bisenet_result->output, EA_VP, EA_CPU));
		cv::Mat src_img(ea_tensor_shape(bisenet_result->output)[EA_H], ea_tensor_shape(bisenet_result->output)[EA_W], CV_8UC1,
						ea_tensor_data(bisenet_result->output), ea_tensor_pitch(bisenet_result->output));
		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);

		cv::Rect dst_rect(rect_x, rect_y, rect_w, rect_h);
		cv::Mat dst_roi(dst_img, dst_rect);

		cv::resize(src_img, dst_roi, dst_roi.size(), 0.0, 0.0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

static int get_tensor_by_name_from_output(vp_output_t *vp_output, char *name, ea_tensor_t **tensor)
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

int bisenet_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int ret_nnl_init = 0;
	int enable_log = 0;
	int log_level = 0;
	bisenet_arm_cfg_t *bisenet_cfg = NULL;
	bisenet_result_t *bisenet_result = NULL;
	ea_display_rgba_t colors_table[BISENET_MAP_USED_CLUT_NUM];

	do {
		RVAL_ASSERT(ctx != NULL);
		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua_file param is NULL!\n");
			rval = EA_FAIL;
			break;
		}

		ret_nnl_init = nnl_init(&L, lua_file);
		if (ret_nnl_init < 0) {
			EA_LOG_ERROR("nnl_init failed!\n");
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "log_level", &log_level, enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(log_level);

		bisenet_cfg = (bisenet_arm_cfg_t *)malloc(sizeof(bisenet_arm_cfg_t));
		if (bisenet_cfg == NULL) {
			EA_LOG_ERROR("create bisenet_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(bisenet_cfg, 0, sizeof(bisenet_arm_cfg_t));
		ctx->nn_arm_config = bisenet_cfg;

		bisenet_result = (bisenet_result_t *)malloc(sizeof(bisenet_result_t));
		if (bisenet_result == NULL) {
			EA_LOG_ERROR("create bisenet_result failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(bisenet_result, 0, sizeof(bisenet_result_t));
		ctx->result = bisenet_result;

		if (nnl_get_str(L, "output_class", bisenet_cfg->output_class, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		RVAL_OK(init_color_table_for_bisenet(colors_table, BISENET_MAP_USED_CLUT_NUM));
		if (ctx->display != NULL) {
			RVAL_OK(ea_display_set_256_colors_table(ctx->display, colors_table, BISENET_MAP_USED_CLUT_NUM));
		}
	} while (0);

	if (rval < 0) {
		if (bisenet_result) {
			free(bisenet_result);
			bisenet_result = NULL;
		}
		ctx->result = NULL;
		if (bisenet_cfg) {
			free(bisenet_cfg);
			bisenet_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
	}
	if (ret_nnl_init >= 0) {
		nnl_deinit(L);
	}

	return rval;
}

void bisenet_arm_deinit(nn_arm_context_t *ctx)
{
	if (ctx) {
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}

		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
	}

	EA_LOG_NOTICE("bisenet_arm_deinit\n");
}

int bisenet_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	bisenet_arm_cfg_t *bisenet_cfg = NULL;
	bisenet_result_t *bisenet_result = NULL;
	ea_tensor_t *out_class = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		(void)labels;
		(void)label_count;
		bisenet_cfg = (bisenet_arm_cfg_t *)ctx->nn_arm_config;
		RVAL_OK(get_tensor_by_name_from_output(vp_output, bisenet_cfg->output_class, &out_class));
		bisenet_result = (bisenet_result_t *)ctx->result;
		bisenet_result->output = out_class;
	} while (0);

	return rval;
}

int draw_detection_segmentation_map(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	bisenet_arm_cfg_t *bisenet_cfg = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(tensor != NULL);
		bisenet_cfg = (bisenet_arm_cfg_t *)ctx->nn_arm_config;

		bisenet_cfg->img_w = ea_tensor_shape(tensor)[EA_W];
		bisenet_cfg->img_h = ea_tensor_shape(tensor)[EA_H];
		EA_LOG_DEBUG("Original input is %d x %d, network input is %ld x %ld.\n",
			bisenet_cfg->img_w, bisenet_cfg->img_h,
			ea_tensor_shape(ctx->input)[EA_W], ea_tensor_shape(ctx->input)[EA_H]);

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			bisenet_cfg->roi_x = ctx->roi->x;
			bisenet_cfg->roi_y = ctx->roi->y;
			bisenet_cfg->roi_w = ctx->roi->w;
			bisenet_cfg->roi_h = ctx->roi->h;
			EA_LOG_DEBUG("[roi_x:%d, roi_y:%d, roi_w:%d, roi_h:%d]\n", ctx->roi->x, ctx->roi->y, ctx->roi->w, ctx->roi->h);

			if ((ctx->roi->w == 0) || (ctx->roi->h == 0)) {
				EA_LOG_ERROR("For bisenet, roi_w[%d] and roi_h[%d] cannot be 0 !\n", ctx->roi->w, ctx->roi->h);
				rval = EA_FAIL;
				break;
			}
		} else {
			bisenet_cfg->roi_x = 0;
			bisenet_cfg->roi_y = 0;
			bisenet_cfg->roi_w = 0;
			bisenet_cfg->roi_h = 0;
			EA_LOG_DEBUG("Disable ROI, and use the entire image as input to the network !\n");
		}
		if (ctx->display != NULL) {
			RVAL_OK(ea_display_set_256_colors_image_with_cb(ctx->display, &draw_segmentation_map, ctx));

			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {  // from IAV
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


