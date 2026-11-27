/*******************************************************************************
 * hfnet_cfg.cpp
 *
 * History:
 *  2021/12/17  - [Du You] created
 *  2022/08/08  - [Ying-Jie Xue] modify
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

#include <opencv2/opencv.hpp>

#include "nn_arm_common_private.h"
#include "hfnet.h"

#define KEY_POINT_COLOR_R		0
#define KEY_POINT_COLOR_G		255
#define KEY_POINT_COLOR_B		0
#define TRACKING_COLOR_R		0
#define TRACKING_COLOR_G		0
#define TRACKING_COLOR_B		255
#define KEY_POINT_RADIUS		6

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

enum {
	BG_COLOR_INDEX = 0,
	KEY_POINT_COLOR_INDEX = 1,
	TRACKING_COLOR_INDEX = 2,
	USED_COLOR_NUMS,
};

typedef struct hfnet_arm_cfg_s {
	char output_det_node[MAX_STR_LEN];
	char output_desc_node[MAX_STR_LEN];
	int top_k;
	size_t in_height;
	size_t in_width;

	float conf_threshold;
	float nms_dist_threshold;
	float nms_border;
} hfnet_arm_cfg_t;

typedef struct hfnet_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_tensor_t *output_det;
	ea_tensor_t *output_desc;
	ea_postproc_detection_bbox_t *points;
	void *hfnet_postproc_ctx;

	hfnet_arm_cfg_t *arm_cfg;
} hfnet_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static void init_color_table(ea_display_rgba_t *colors_table)
{
	colors_table[BG_COLOR_INDEX].r = 0;
	colors_table[BG_COLOR_INDEX].g = 0;
	colors_table[BG_COLOR_INDEX].b = 0;
	colors_table[BG_COLOR_INDEX].a = 0;
	colors_table[KEY_POINT_COLOR_INDEX].r = KEY_POINT_COLOR_R;
	colors_table[KEY_POINT_COLOR_INDEX].g = KEY_POINT_COLOR_G;
	colors_table[KEY_POINT_COLOR_INDEX].b = KEY_POINT_COLOR_B;
	colors_table[KEY_POINT_COLOR_INDEX].a = 255;
	colors_table[TRACKING_COLOR_INDEX].r = TRACKING_COLOR_R;
	colors_table[TRACKING_COLOR_INDEX].g = TRACKING_COLOR_G;
	colors_table[TRACKING_COLOR_INDEX].b = TRACKING_COLOR_B;
	colors_table[TRACKING_COLOR_INDEX].a = 255;
}

static int init_hfnet_post_process(nn_arm_context_t *ctx, hfnet_ctx_t *hfnet_ctx)
{
	int rval = EA_SUCCESS;
	hfnet_arm_cfg_t *hfnet_cfg = (hfnet_arm_cfg_t *)hfnet_ctx->arm_cfg;
	ea_postproc_nn_input_info_t nn_input_info;
	ea_postproc_detection_config_t postproc_cfg;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(hfnet_ctx != NULL);

		memset(&postproc_cfg, 0, sizeof(ea_postproc_detection_config_t));
		postproc_cfg.conf_threshold = hfnet_cfg->conf_threshold;
		postproc_cfg.nms_threshold = hfnet_cfg->nms_dist_threshold;
		postproc_cfg.topk = hfnet_cfg->top_k;
		postproc_cfg.output_normalize = 0;

		memset(&nn_input_info, 0, sizeof(ea_postproc_nn_input_info_t));
		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		hfnet_cfg->in_height = ea_tensor_shape(ctx->input)[EA_H];
		hfnet_cfg->in_width = ea_tensor_shape(ctx->input)[EA_W];

		postproc_cfg.p_nn_orig_input_info = &nn_input_info;
		postproc_cfg.nn_orig_input_info_num = 1;

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, hfnet_cfg->output_det_node, &hfnet_ctx->output_det));
		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, hfnet_cfg->output_desc_node, &hfnet_ctx->output_desc));

		hfnet_ctx->postproc_input.num = 2;
		hfnet_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(hfnet_ctx->postproc_input.num * sizeof(ea_postproc_tensor_t));
		memset(hfnet_ctx->postproc_input.p_tensor, 0, sizeof(ea_postproc_tensor_t));

		if ((ea_tensor_shape(hfnet_ctx->output_det)[EA_H] == nn_input_info.shape[EA_P_H])
			&& (nn_input_info.shape[EA_P_W] == ea_tensor_shape(hfnet_ctx->output_det)[EA_W])) {
			hfnet_ctx->postproc_input.p_tensor[0].p_name = hfnet_cfg->output_det_node;
			hfnet_ctx->postproc_input.p_tensor[0].data_format = EA_P_F32;
			hfnet_ctx->postproc_input.p_tensor[0].pitch = ea_tensor_pitch(hfnet_ctx->output_det);
			hfnet_ctx->postproc_input.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(hfnet_ctx->output_det)[EA_N];
			hfnet_ctx->postproc_input.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(hfnet_ctx->output_det)[EA_C];
			hfnet_ctx->postproc_input.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(hfnet_ctx->output_det)[EA_H];
			hfnet_ctx->postproc_input.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(hfnet_ctx->output_det)[EA_W];
			hfnet_ctx->postproc_input.p_tensor[1].p_name = hfnet_cfg->output_desc_node;
			hfnet_ctx->postproc_input.p_tensor[1].data_format = EA_P_F32;
			hfnet_ctx->postproc_input.p_tensor[1].pitch = ea_tensor_pitch(hfnet_ctx->output_desc);
			hfnet_ctx->postproc_input.p_tensor[1].shape[EA_P_N] = ea_tensor_shape(hfnet_ctx->output_desc)[EA_N];
			hfnet_ctx->postproc_input.p_tensor[1].shape[EA_P_C] = ea_tensor_shape(hfnet_ctx->output_desc)[EA_C];
			hfnet_ctx->postproc_input.p_tensor[1].shape[EA_P_H] = ea_tensor_shape(hfnet_ctx->output_desc)[EA_H];
			hfnet_ctx->postproc_input.p_tensor[1].shape[EA_P_W] = ea_tensor_shape(hfnet_ctx->output_desc)[EA_W];
		} else if ((ea_tensor_shape(hfnet_ctx->output_desc)[EA_H] == nn_input_info.shape[EA_P_H])
			&& (nn_input_info.shape[EA_P_W] == ea_tensor_shape(hfnet_ctx->output_desc)[EA_W])) {
			hfnet_ctx->postproc_input.p_tensor[0].p_name = hfnet_cfg->output_desc_node;
			hfnet_ctx->postproc_input.p_tensor[0].data_format = EA_P_F32;
			hfnet_ctx->postproc_input.p_tensor[0].pitch = ea_tensor_pitch(hfnet_ctx->output_desc);
			hfnet_ctx->postproc_input.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(hfnet_ctx->output_desc)[EA_N];
			hfnet_ctx->postproc_input.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(hfnet_ctx->output_desc)[EA_C];
			hfnet_ctx->postproc_input.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(hfnet_ctx->output_desc)[EA_H];
			hfnet_ctx->postproc_input.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(hfnet_ctx->output_desc)[EA_W];
			hfnet_ctx->postproc_input.p_tensor[1].p_name = hfnet_cfg->output_det_node;
			hfnet_ctx->postproc_input.p_tensor[1].data_format = EA_P_F32;
			hfnet_ctx->postproc_input.p_tensor[1].pitch = ea_tensor_pitch(hfnet_ctx->output_det);
			hfnet_ctx->postproc_input.p_tensor[1].shape[EA_P_N] = ea_tensor_shape(hfnet_ctx->output_det)[EA_N];
			hfnet_ctx->postproc_input.p_tensor[1].shape[EA_P_C] = ea_tensor_shape(hfnet_ctx->output_det)[EA_C];
			hfnet_ctx->postproc_input.p_tensor[1].shape[EA_P_H] = ea_tensor_shape(hfnet_ctx->output_det)[EA_H];
			hfnet_ctx->postproc_input.p_tensor[1].shape[EA_P_W] = ea_tensor_shape(hfnet_ctx->output_det)[EA_W];
		} else {
			EA_LOG_ERROR("HFNet post-processing input tensor dimension error, please check if it is transposed or reshaped.\n");
			EA_LOG_NOTICE("If using the HFNet post-processing function, the description value tensor dimension should be transposed to 0,2,3,1.\n");
			rval = EA_FAIL;
			break;
		}

		postproc_cfg.postp_input = hfnet_ctx->postproc_input;

		hfnet_ctx->hfnet_postproc_ctx = ea_postp_hfnet_init(&postproc_cfg);
		RVAL_ASSERT(hfnet_ctx->hfnet_postproc_ctx != NULL);
		hfnet_ctx->points = (ea_postproc_detection_bbox_t *)malloc(sizeof(ea_postproc_detection_bbox_t));
		RVAL_ASSERT(hfnet_ctx->points != NULL);
		memset(hfnet_ctx->points, 0, sizeof(ea_postproc_detection_bbox_t));
		hfnet_ctx->points->p_point = (ea_postproc_point_t *)malloc(hfnet_cfg->top_k * sizeof(ea_postproc_point_t));
		RVAL_ASSERT(hfnet_ctx->points->p_point != NULL);
		memset(hfnet_ctx->points->p_point, 0, hfnet_cfg->top_k * sizeof(ea_postproc_point_t));
		for (int i = 0; i < hfnet_cfg->top_k; i++) {
			hfnet_ctx->points->p_point[i].p_desc_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t));
			RVAL_ASSERT(hfnet_ctx->points->p_point[i].p_desc_tensor != NULL);
			memset(hfnet_ctx->points->p_point[i].p_desc_tensor, 0, sizeof(ea_postproc_tensor_t));
			hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer = (float *)malloc(HFNET_DESCRIPTOR_SIZE * sizeof(float));
			RVAL_ASSERT(hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer != NULL);
			memset(hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer, 0, HFNET_DESCRIPTOR_SIZE * sizeof(float));
		}

		ctx->result = (hfnet_result_t *)malloc(sizeof(hfnet_result_t));
		RVAL_ASSERT(ctx->result != NULL);
		memset(ctx->result, 0, sizeof(hfnet_result_t));

		ctx->nn_arm_config = hfnet_ctx;
	} while (0);

	if (rval < 0) {
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
		if (hfnet_ctx->points) {
			if (hfnet_ctx->points->p_point) {
				for (int i = 0; i < hfnet_cfg->top_k; i++) {
					if (hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer) {
						free(hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer);
						hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer = NULL;
					}
					if (hfnet_ctx->points->p_point[i].p_desc_tensor) {
						free(hfnet_ctx->points->p_point[i].p_desc_tensor);
						hfnet_ctx->points->p_point[i].p_desc_tensor = NULL;
					}
				}
				free(hfnet_ctx->points->p_point);
				hfnet_ctx->points->p_point = NULL;
			}
			free(hfnet_ctx->points);
			hfnet_ctx->points = NULL;
		}
		if (hfnet_ctx->hfnet_postproc_ctx != NULL) {
			ea_postp_hfnet_deinit(hfnet_ctx->hfnet_postproc_ctx);
			hfnet_ctx->hfnet_postproc_ctx = NULL;
		}

		if (hfnet_ctx->postproc_input.p_tensor != NULL) {
			free(hfnet_ctx->postproc_input.p_tensor);
			hfnet_ctx->postproc_input.p_tensor = NULL;
		}
	}

	return rval;
}

static void deinit_hfnet_post_process(nn_arm_context_t *ctx, hfnet_ctx_t *hfnet_ctx)
{
	if (ctx->result) {
		free(ctx->result);
		ctx->result = NULL;
	}
	if (hfnet_ctx != NULL) {
		if (hfnet_ctx->points) {
			if (hfnet_ctx->points->p_point) {
				for (int i = 0; i < hfnet_ctx->arm_cfg->top_k; i++) {
					if (hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer) {
						free(hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer);
						hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer = NULL;
					}
					if (hfnet_ctx->points->p_point[i].p_desc_tensor) {
						free(hfnet_ctx->points->p_point[i].p_desc_tensor);
						hfnet_ctx->points->p_point[i].p_desc_tensor = NULL;
					}
				}
				free(hfnet_ctx->points->p_point);
				hfnet_ctx->points->p_point = NULL;
			}
			free(hfnet_ctx->points);
			hfnet_ctx->points = NULL;
		}
		if (hfnet_ctx->hfnet_postproc_ctx != NULL) {
			ea_postp_hfnet_deinit(hfnet_ctx->hfnet_postproc_ctx);
			hfnet_ctx->hfnet_postproc_ctx = NULL;
		}
		if (hfnet_ctx->postproc_input.p_tensor != NULL) {
			free(hfnet_ctx->postproc_input.p_tensor);
			hfnet_ctx->postproc_input.p_tensor = NULL;
		}
	}
}

int hfnet_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	int log_level = 0;
	ea_display_rgba_t colors_table[256];
	hfnet_arm_cfg_t *hfnet_cfg = NULL;
	hfnet_ctx_t *hfnet_ctx = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(lua_file != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);

		hfnet_cfg = (hfnet_arm_cfg_t *)malloc(sizeof(hfnet_arm_cfg_t));
		RVAL_ASSERT(hfnet_cfg != NULL);
		memset(hfnet_cfg, 0, sizeof(hfnet_arm_cfg_t));

		if (nnl_init(&L, lua_file) < 0) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "log_level", (int *)&log_level, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		EA_LOG_SET_LOCAL(log_level);

		if (nnl_get_integer(L, "top_k", (int *)&(hfnet_cfg->top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "conf_threshold", &(hfnet_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if ((hfnet_cfg->conf_threshold < EPSILON) || ((hfnet_cfg->conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n", hfnet_cfg->conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_dist_threshold", &(hfnet_cfg->nms_dist_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_border", &(hfnet_cfg->nms_border), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "output_det_node", &(hfnet_cfg->output_det_node[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "output_desc_node", &(hfnet_cfg->output_desc_node[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		init_color_table(colors_table);
		if (ctx->display != NULL) {
			RVAL_OK(ea_display_set_256_colors_table(ctx->display, colors_table, USED_COLOR_NUMS));
		}

		hfnet_ctx = (hfnet_ctx_t *)malloc(sizeof(hfnet_ctx_t));
		EA_R_ASSERT(hfnet_ctx);
		memset(hfnet_ctx, 0, sizeof(hfnet_ctx_t));
		hfnet_ctx->arm_cfg = hfnet_cfg;
		EA_R_OK(init_hfnet_post_process(ctx, hfnet_ctx));
		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("hfnet postprocess doesn't support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);

	if (rval < 0) {
		if (hfnet_ctx != NULL) {
			deinit_hfnet_post_process(ctx, hfnet_ctx);
			if (hfnet_ctx != NULL) {
				free(hfnet_ctx);
				hfnet_ctx = NULL;
			}
		}
		if (hfnet_cfg) {
			free(hfnet_cfg);
			hfnet_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
	}

	nnl_deinit(L);

	EA_LOG_NOTICE("hfnet init\n");

	return rval;
}

void hfnet_arm_deinit(nn_arm_context_t *ctx)
{
	hfnet_ctx_t *hfnet_ctx = NULL;
	if (ctx) {
		hfnet_ctx = (hfnet_ctx_t *)ctx->nn_arm_config;
		if (hfnet_ctx != NULL) {
			deinit_hfnet_post_process(ctx, hfnet_ctx);
			if (hfnet_ctx->arm_cfg) {
				free(hfnet_ctx->arm_cfg);
				hfnet_ctx->arm_cfg = NULL;
			}
		}
		free(hfnet_ctx);
		hfnet_ctx = NULL;
	}

	EA_LOG_NOTICE("hfnet deinit\n");
}

int hfnet_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	hfnet_result_t *hfnet_result = NULL;
	hfnet_ctx_t *hfnet_ctx = NULL;
	hfnet_arm_cfg_t *hfnet_cfg = NULL;
	uint8_t *output_det_data = NULL;
	uint8_t *output_desc_data = NULL;
	int allocated_det_num = 0;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		(void)labels;
		(void)label_count;
		hfnet_ctx = (hfnet_ctx_t *)ctx->nn_arm_config;
		hfnet_result = (hfnet_result_t *)ctx->result;
		hfnet_cfg = (hfnet_arm_cfg_t *)hfnet_ctx->arm_cfg;

		RVAL_OK(get_tensor_by_name_from_output(vp_output, hfnet_cfg->output_det_node, &hfnet_ctx->output_det));
		RVAL_OK(get_tensor_by_name_from_output(vp_output, hfnet_cfg->output_desc_node, &hfnet_ctx->output_desc));
		RVAL_OK(ea_tensor_sync_cache(hfnet_ctx->output_det, EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(hfnet_ctx->output_desc, EA_VP, EA_CPU));

		if ((ea_tensor_shape(hfnet_ctx->output_det)[EA_H] == hfnet_cfg->in_height)
			&& (hfnet_cfg->in_width == ea_tensor_shape(hfnet_ctx->output_det)[EA_W])) {
				output_det_data = (uint8_t *)ea_tensor_data(hfnet_ctx->output_det);
				output_desc_data = (uint8_t *)ea_tensor_data(hfnet_ctx->output_desc);
				hfnet_result->output_tensor = hfnet_ctx->output_det;
		} else if ((ea_tensor_shape(hfnet_ctx->output_desc)[EA_H] == hfnet_cfg->in_height)
			&& (hfnet_cfg->in_width == ea_tensor_shape(hfnet_ctx->output_desc)[EA_W])) {
				output_det_data = (uint8_t *)ea_tensor_data(hfnet_ctx->output_desc);
				output_desc_data = (uint8_t *)ea_tensor_data(hfnet_ctx->output_det);
				hfnet_result->output_tensor = hfnet_ctx->output_desc;
		} else {
			EA_LOG_ERROR("HFNet post-processing input tensor dimension error, please check if it is transposed or reshaped.\n");
			EA_LOG_NOTICE("If using the HFNet post-processing function, the description value tensor dimension should be transposed to 0,2,3,1.\n");
			rval = EA_FAIL;
			break;
		}

		hfnet_ctx->postproc_input.p_tensor[0].p_buffer = output_det_data;
		hfnet_ctx->postproc_input.p_tensor[1].p_buffer = output_desc_data;
		RVAL_OK(ea_postp_hfnet(hfnet_ctx->hfnet_postproc_ctx, &hfnet_ctx->postproc_input, hfnet_cfg->nms_border, hfnet_ctx->points))

		hfnet_result->det_num = hfnet_ctx->points->point_num;
		if (hfnet_result->detections) {
			if (hfnet_result->det_num > allocated_det_num) {
				free(hfnet_result->detections);
				hfnet_result->detections =
					(hfnet_det_t *)malloc(hfnet_result->det_num * sizeof(hfnet_det_t));
				RVAL_ASSERT(hfnet_result->detections != NULL);
				memset(hfnet_result->detections, 0, hfnet_result->det_num * sizeof(hfnet_det_t));
				allocated_det_num = hfnet_result->det_num;
			}
		} else {
			hfnet_result->detections =
				(hfnet_det_t *)malloc(hfnet_result->det_num * sizeof(hfnet_det_t));
			RVAL_ASSERT(hfnet_result->detections != NULL);
			memset(hfnet_result->detections, 0, hfnet_result->det_num * sizeof(hfnet_det_t));
			allocated_det_num = hfnet_result->det_num;
		}

		for (int i = 0; i < hfnet_result->det_num; i++) {
			hfnet_result->detections[i].x = hfnet_ctx->points->p_point[i].x;
			hfnet_result->detections[i].y = hfnet_ctx->points->p_point[i].y;
			memcpy(hfnet_result->detections[i].descriptor,
				hfnet_ctx->points->p_point[i].p_desc_tensor->p_buffer, sizeof(hfnet_result->detections[i].descriptor));
		}
	} while (0);

	if (rval < 0) {
		if (hfnet_result->detections) {
			free(hfnet_result->detections);
			hfnet_result->detections = NULL;
		}
	}

	return rval;
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	int i = 0;
	const size_t *shape = NULL;
	hfnet_result_t *result = NULL;
	ea_tensor_t *output = NULL;

	do {
		RVAL_ASSERT(buffer != NULL);
		RVAL_ASSERT(arg != NULL);
		cv::Mat draw_img(h, w, CV_8UC1, buffer, pitch);
		memset(buffer, 0, h * pitch);
		result = (hfnet_result_t *)arg;
		RVAL_ASSERT(result != NULL);
		output = result->output_tensor;
		RVAL_ASSERT(output != NULL);
		RVAL_ASSERT(rotate_type == 0);
		shape = ea_tensor_shape(output);
		for (i = 0; i < result->det_num; i++) {
			cv::Point pt(result->detections[i].x * (float)w / shape[EA_W],
				result->detections[i].y * (float)h / shape[EA_H]);
			cv::circle(draw_img, pt, KEY_POINT_RADIUS, KEY_POINT_COLOR_INDEX, -1);
		}
	} while (0);

	return rval;
}

int hfnet_draw_show_detection(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	hfnet_result_t *hfnet_result = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(tensor != NULL);
		hfnet_result = (hfnet_result_t *)ctx->result;
		if (ctx->display != NULL) {
			ea_display_set_256_colors_image_with_cb(ctx->display, &draw_256_colors_image, hfnet_result);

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
