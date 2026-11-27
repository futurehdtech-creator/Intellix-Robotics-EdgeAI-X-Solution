/*******************************************************************************
 * retinaface.c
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
#include "nn_arm_common_private.h"
#include "retinaface.h"

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct nnl_retinaface_arm_cfg_s {
	char prob_s8[MAX_STR_LEN];
	char bbox_s8[MAX_STR_LEN];
	char landmark_s8[MAX_STR_LEN];
	char prob_s16[MAX_STR_LEN];
	char bbox_s16[MAX_STR_LEN];
	char landmark_s16[MAX_STR_LEN];
	char prob_s32[MAX_STR_LEN];
	char bbox_s32[MAX_STR_LEN];
	char landmark_s32[MAX_STR_LEN];
	float conf_threshold;
	float nms_threshold;
	int enable_blur;
	float blur_conf_threshold;
	ea_tensor_t *idle_efm_yuv_tensor;
} nnl_retinaface_arm_cfg_t;

typedef struct retinaface_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_postproc_detection_bbox_t *bbox;
	void *retinaface_postproc_ctx;
	nnl_retinaface_arm_cfg_t *arm_cfg;
} retinaface_ctx_t;

static float retinaface_anchors[RETINAFACE_STRIDE_NUM][RETINAFACE_ANCHOR_NUM][4] = {
	{	/*!< stride 32 */
		{-248., -248.,  263.,  263.},
		{-120., -120.,  135.,  135.}
	},
	{	/*!< stride 16 */
		{-56., -56.,  71.,  71.},
		{-24., -24.,  39.,  39.}
	},
	{	/*!< stride 8 */
		{-8., -8., 23., 23.},
		{0.,  0., 15., 15.}
	}
};

int retinaface_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	detection_result_with_landmark_t *res = NULL;
	int log_level;
	nnl_retinaface_arm_cfg_t *retinaface_cfg = NULL;
	size_t shape[EA_DIM];
	int h;
	uint8_t *tensor_data = NULL;
	ea_postproc_detection_config_t postp_cfg;
	ea_postproc_nn_input_info_t nn_input_info;
	retinaface_ctx_t *retinaface_ctx = NULL;
	int i;
	ea_postproc_tensor_t *anchor_tensor = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		retinaface_cfg = (nnl_retinaface_arm_cfg_t *)malloc(sizeof(nnl_retinaface_arm_cfg_t));
		if (retinaface_cfg == NULL) {
			EA_LOG_ERROR("create retinaface_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(retinaface_cfg, 0, sizeof(nnl_retinaface_arm_cfg_t));
		ctx->nn_arm_config = retinaface_cfg;
		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua_file param is NULL!\n");
			rval = EA_FAIL;
			break;
		}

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

		if (nnl_get_float(L, "conf_threshold", &(retinaface_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "enable_blur", (int *)&(retinaface_cfg->enable_blur), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		retinaface_cfg->enable_blur = !!retinaface_cfg->enable_blur;

		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			if (ea_display_obj_params(ctx->display)->is_efm) {
				RVAL_ASSERT(ea_display_obj_params(ctx->display)->efm_chroma_format == 1);	// only use YUV420 in this demo
				shape[EA_N] = 1;
				shape[EA_C] = 1;
				shape[EA_H] = ea_display_obj_params(ctx->display)->efm_src_h * 3 / 2;	// save NV12 Y and UV together
				shape[EA_W] = ea_display_obj_params(ctx->display)->efm_src_w;
				retinaface_cfg->idle_efm_yuv_tensor = ea_tensor_new(EA_U8, shape, 0);
				RVAL_ASSERT(retinaface_cfg->idle_efm_yuv_tensor != NULL);
				tensor_data = (uint8_t *)ea_tensor_data(retinaface_cfg->idle_efm_yuv_tensor);
				memset(tensor_data, 128, ea_tensor_size(retinaface_cfg->idle_efm_yuv_tensor));
				for (h = 0; h < ea_display_obj_params(ctx->display)->efm_src_h; h++) {
					memset(tensor_data, h % 256, ea_display_obj_params(ctx->display)->efm_src_w);
					tensor_data += ea_tensor_pitch(retinaface_cfg->idle_efm_yuv_tensor);
				}

				RVAL_OK(ea_tensor_sync_cache(retinaface_cfg->idle_efm_yuv_tensor, EA_CPU, EA_DSP));
			}
		}

		if (nnl_get_float(L, "blur_conf_threshold", &(retinaface_cfg->blur_conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if ((retinaface_cfg->blur_conf_threshold < EPSILON) || ((retinaface_cfg->blur_conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("blur_conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				retinaface_cfg->blur_conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if ((retinaface_cfg->conf_threshold < EPSILON) || ((retinaface_cfg->conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				retinaface_cfg->conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_threshold", &(retinaface_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((retinaface_cfg->nms_threshold < EPSILON) || ((retinaface_cfg->nms_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("nms_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				retinaface_cfg->nms_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "prob_s8", &(retinaface_cfg->prob_s8[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "prob_s16", &(retinaface_cfg->prob_s16[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "prob_s32", &(retinaface_cfg->prob_s32[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "bbox_s8", &(retinaface_cfg->bbox_s8[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "bbox_s16", &(retinaface_cfg->bbox_s16[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "bbox_s32", &(retinaface_cfg->bbox_s32[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "landmark_s8", &(retinaface_cfg->landmark_s8[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "landmark_s16", &(retinaface_cfg->landmark_s16[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "landmark_s32", &(retinaface_cfg->landmark_s32[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		res = (detection_result_with_landmark_t *)malloc(sizeof(detection_result_with_landmark_t));
		RVAL_ASSERT(res != NULL);
		ctx->result = res;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("retinaface postprocess doesn't support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}

		retinaface_ctx = (retinaface_ctx_t *)malloc(sizeof(retinaface_ctx_t));
		RVAL_ASSERT(retinaface_ctx != NULL);
		memset(retinaface_ctx, 0, sizeof(retinaface_ctx_t));
		retinaface_ctx->bbox = (ea_postproc_detection_bbox_t *)malloc(sizeof(ea_postproc_detection_bbox_t) * MAX_OUT_NUM);
		RVAL_ASSERT(retinaface_ctx->bbox != NULL);
		memset(retinaface_ctx->bbox, 0, sizeof(ea_postproc_detection_bbox_t) * MAX_OUT_NUM);
		for (i = 0; i < MAX_OUT_NUM; i++) {
			retinaface_ctx->bbox[i].point_num = 5;
			retinaface_ctx->bbox[i].p_point = (ea_postproc_point_t *)malloc(5 * sizeof(ea_postproc_point_t));
			RVAL_ASSERT(retinaface_ctx->bbox[i].p_point != NULL);
			memset(retinaface_ctx->bbox[i].p_point, 0, 5 * sizeof(ea_postproc_point_t));
		}

		retinaface_ctx->postproc_input.num = ctx->vp_output->out_num;
		retinaface_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(ctx->vp_output->out_num * sizeof(ea_postproc_tensor_t));
		RVAL_ASSERT(retinaface_ctx->postproc_input.p_tensor != NULL);

		memset(retinaface_ctx->postproc_input.p_tensor, 0, ctx->vp_output->out_num * sizeof(ea_postproc_tensor_t));
		for (i = 0; i < ctx->vp_output->out_num; i++) {
			retinaface_ctx->postproc_input.p_tensor[i].data_format = EA_P_F32;
			retinaface_ctx->postproc_input.p_tensor[i].pitch = ea_tensor_pitch(ctx->vp_output->out[i].out);
			retinaface_ctx->postproc_input.p_tensor[i].shape[EA_P_N] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_N];
			retinaface_ctx->postproc_input.p_tensor[i].shape[EA_P_C] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_C];
			retinaface_ctx->postproc_input.p_tensor[i].shape[EA_P_H] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_H];
			retinaface_ctx->postproc_input.p_tensor[i].shape[EA_P_W] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_W];
		}

		memset(&postp_cfg, 0, sizeof(ea_postproc_detection_config_t));
		postp_cfg.postp_input = retinaface_ctx->postproc_input;
		postp_cfg.conf_threshold = retinaface_cfg->conf_threshold;
		postp_cfg.nms_threshold = retinaface_cfg->nms_threshold;
		postp_cfg.output_normalize = 1;
		memset(&nn_input_info, 0, sizeof(nn_input_info));
		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_N] = ea_tensor_shape(ctx->input)[EA_N];
		nn_input_info.shape[EA_P_C] = ea_tensor_shape(ctx->input)[EA_C];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		postp_cfg.p_nn_orig_input_info = &nn_input_info;
		postp_cfg.nn_orig_input_info_num = 1;
		anchor_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t));
		memset(anchor_tensor, 0, sizeof(ea_postproc_tensor_t));
		anchor_tensor->data_format = EA_P_F32;
		anchor_tensor->p_buffer = retinaface_anchors;
		anchor_tensor->shape[EA_P_N] = 1;
		anchor_tensor->shape[EA_P_C] = 3;
		anchor_tensor->shape[EA_P_H] = 2;
		anchor_tensor->shape[EA_P_W] = 4;
		postp_cfg.p_extra_data = anchor_tensor;
		retinaface_ctx->retinaface_postproc_ctx = ea_postp_retinaface_init(&postp_cfg);
		RVAL_ASSERT(retinaface_ctx->retinaface_postproc_ctx != NULL);
		retinaface_ctx->arm_cfg = retinaface_cfg;
		ctx->nn_arm_config = retinaface_ctx;
		free(anchor_tensor);
	} while (0);
	if (rval < 0) {
		if (retinaface_ctx != NULL) {
			if (retinaface_ctx->bbox != NULL) {
				for (i = 0; i < MAX_OUT_NUM; i++) {
					free(retinaface_ctx->bbox[i].p_point);
					retinaface_ctx->bbox[i].p_point = NULL;
				}
				free(retinaface_ctx->bbox);
			}
			if (retinaface_ctx->postproc_input.p_tensor != NULL) {
				free(retinaface_ctx->postproc_input.p_tensor);
			}
			if (retinaface_ctx->retinaface_postproc_ctx != NULL) {
				ea_postp_retinaface_deinit(retinaface_ctx->retinaface_postproc_ctx);
			}

			free(retinaface_ctx);
			retinaface_ctx = NULL;
		}
		if (retinaface_cfg) {
			if (retinaface_cfg->idle_efm_yuv_tensor) {
				ea_tensor_free(retinaface_cfg->idle_efm_yuv_tensor);
				retinaface_cfg->idle_efm_yuv_tensor = NULL;
			}
			free(retinaface_cfg);
			retinaface_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
		if (anchor_tensor != NULL) {
			free(anchor_tensor);
		}
	}
	nnl_deinit(L);
	EA_LOG_NOTICE("retinaface init\n");
	return rval;
}

void retinaface_arm_deinit(nn_arm_context_t *ctx)
{
	nnl_retinaface_arm_cfg_t *retinaface_cfg = NULL;
	retinaface_ctx_t *retinaface_ctx = NULL;
	int i = 0;

	if (ctx) {
		if (ctx->nn_arm_config) {
			retinaface_ctx = (retinaface_ctx_t *)ctx->nn_arm_config;
			retinaface_cfg = (nnl_retinaface_arm_cfg_t *)retinaface_ctx->arm_cfg;
			if (retinaface_cfg != NULL) {
				if (retinaface_cfg->idle_efm_yuv_tensor) {
					ea_tensor_free(retinaface_cfg->idle_efm_yuv_tensor);
					retinaface_cfg->idle_efm_yuv_tensor = NULL;
				}
				free(retinaface_cfg);
			}
			if (retinaface_ctx->bbox != NULL) {
				for (i = 0; i < MAX_OUT_NUM; i++) {
					free(retinaface_ctx->bbox[i].p_point);
					retinaface_ctx->bbox[i].p_point = NULL;
				}
				free(retinaface_ctx->bbox);
			}
			if (retinaface_ctx->postproc_input.p_tensor != NULL) {
				free(retinaface_ctx->postproc_input.p_tensor);
			}
			if (retinaface_ctx->retinaface_postproc_ctx != NULL) {
				ea_postp_retinaface_deinit(retinaface_ctx->retinaface_postproc_ctx);
			}
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}

	EA_LOG_NOTICE("retinaface_deinit\n");
}

int retinaface_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	int i, n;
	int k;
	float area1, area2;
	nnl_retinaface_arm_cfg_t *retinaface_cfg = NULL;
	detection_result_with_landmark_t *res = NULL;
	bbox_result_with_landmark_t detection;
	retinaface_ctx_t *retinaface_ctx = NULL;
	uint32_t valid_num;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		RVAL_ASSERT(ctx->input != NULL);
		(void)labels;
		(void)label_count;
		res = (detection_result_with_landmark_t *)ctx->result;
		retinaface_ctx = (retinaface_ctx_t *)ctx->nn_arm_config;
		retinaface_cfg = (nnl_retinaface_arm_cfg_t *)retinaface_ctx->arm_cfg;
		RVAL_ASSERT(retinaface_cfg != NULL);

		for (i = 0; i < vp_output->out_num; i++) {
			ea_tensor_sync_cache(vp_output->out[i].out, EA_VP, EA_CPU);
			retinaface_ctx->postproc_input.p_tensor[i].p_buffer = ea_tensor_data(vp_output->out[i].out);
		}

		RVAL_OK(ea_postp_retinaface(retinaface_ctx->retinaface_postproc_ctx,
			&retinaface_ctx->postproc_input, MAX_OUT_NUM, retinaface_ctx->bbox, &valid_num));
		res->valid_det_count = EA_P_MIN(valid_num, MAX_OUT_NUM);
		for (i = 0; i < res->valid_det_count; i++) {
			res->detections[i].score = retinaface_ctx->bbox[i].score;
			res->detections[i].x_start = retinaface_ctx->bbox[i].box.x_start;
			res->detections[i].y_start = retinaface_ctx->bbox[i].box.y_start;
			res->detections[i].x_end = retinaface_ctx->bbox[i].box.x_end;
			res->detections[i].y_end = retinaface_ctx->bbox[i].box.y_end;
			for (n = 0; n < 5; n++) {
				res->detections[i].landmarks[n][0] = retinaface_ctx->bbox[i].p_point[n].x;
				res->detections[i].landmarks[n][1] = retinaface_ctx->bbox[i].p_point[n].y;
			}
		}
		// sort by area
		for (i = 0; i < res->valid_det_count - 1; i++) {
			area1 = (res->detections[i].x_end - res->detections[i].x_start) *
				(res->detections[i].y_end - res->detections[i].y_start);
			for (k = i + 1; k < res->valid_det_count; k++) {
				area2 = (res->detections[k].x_end - res->detections[k].x_start) *
					(res->detections[k].y_end - res->detections[k].y_start);
				if (area1 < area2) {
					memcpy(&detection, &res->detections[i], sizeof(bbox_result_with_landmark_t));
					memcpy(&res->detections[i], &res->detections[k], sizeof(bbox_result_with_landmark_t));
					memcpy(&res->detections[k], &detection, sizeof(bbox_result_with_landmark_t));
					area1 = (res->detections[i].x_end - res->detections[i].x_start) *
						(res->detections[i].y_end - res->detections[i].y_start);
				}
			}
		}
	} while (0);

	return rval;
}

int retinaface_draw_detection(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = 0;
	char text[MAX_LABEL_LEN];
	float landmark_rect_x, landmark_rect_y, landmark_rect_w, landmark_rect_h;
	int i, k;
	int bbox_thickness, landmark_size;
	detection_result_with_landmark_t *res = NULL;
	nnl_retinaface_arm_cfg_t *retinaface_cfg = NULL;
	ea_display_efm_frame_t efm_frame;
	ea_tensor_t *uv_tensor = NULL;
	ea_display_refresh_frame_t refresh_frame;
	retinaface_ctx_t *retinaface_ctx = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		res = (detection_result_with_landmark_t *)ctx->result;
		RVAL_ASSERT(res != NULL);
		retinaface_ctx = (retinaface_ctx_t *)ctx->nn_arm_config;
		retinaface_cfg = (nnl_retinaface_arm_cfg_t *)retinaface_ctx->arm_cfg;
		RVAL_ASSERT(retinaface_cfg != NULL);
		if (ctx->display != NULL) {
			if (ea_display_obj_params(ctx->display)->dis_win_w < HIGH_RESOLUTION_BEGIN) {
				bbox_thickness = 2;
				landmark_size = bbox_thickness * 2;
			} else {
				bbox_thickness = 4;
				landmark_size = bbox_thickness * 2;
			}

			ea_display_obj_params(ctx->display)->obj_win_w = 1.0;
			ea_display_obj_params(ctx->display)->obj_win_h = 1.0;
			landmark_rect_w = landmark_size / ea_display_obj_params(ctx->display)->dis_win_w;
			landmark_rect_h = landmark_size / ea_display_obj_params(ctx->display)->dis_win_h;

			ea_display_obj_params(ctx->display)->font_size = 24;
			ea_display_obj_params(ctx->display)->text_color = EA_16_COLORS_WHITE;
			for (i = 0; i < res->valid_det_count; i++) {
				if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
					if (retinaface_cfg->enable_blur) {
						if (res->detections[i].score > retinaface_cfg->blur_conf_threshold) {
							ea_display_obj_params(ctx->display)->blur_strength =
									ea_display_obj_params(ctx->display)->max_blur_strength;
							if (res->detections[i].x_start > 0.5) {
								ea_display_obj_params(ctx->display)->blur_is_blocky = 1;
							} else {
								ea_display_obj_params(ctx->display)->blur_is_blocky = 0;
							}
						} else {
							ea_display_obj_params(ctx->display)->blur_strength = -1;
						}
					}
				}

				snprintf(text, MAX_LABEL_LEN, "%.3f", res->detections[i].score);
				ea_display_obj_params(ctx->display)->box_color = EA_16_COLORS_BLUE;
				ea_display_obj_params(ctx->display)->box_background_transparency = 0;
				ea_display_obj_params(ctx->display)->border_thickness = bbox_thickness;
				ea_display_set_bbox(ctx->display, text,
					res->detections[i].x_start, res->detections[i].y_start,
					res->detections[i].x_end - res->detections[i].x_start,
					res->detections[i].y_end - res->detections[i].y_start);

				if (retinaface_cfg->enable_blur == 0) {
					ea_display_obj_params(ctx->display)->border_thickness = landmark_size / 2;
					for (k = 0; k < 5; k++) {
						ea_display_obj_params(ctx->display)->box_color = (ea_16_colors_t)(EA_16_COLORS_GREEN + k);
						ea_display_obj_params(ctx->display)->box_background_transparency = 255;
						landmark_rect_x = EA_P_MAX(res->detections[i].landmarks[k][0] - landmark_rect_w / 2.0, 0.0);
						landmark_rect_y = EA_P_MAX(res->detections[i].landmarks[k][1] - landmark_rect_h / 2.0, 0.0);
						landmark_rect_w = EA_P_MIN(landmark_rect_w, 1.0);
						landmark_rect_h = EA_P_MIN(landmark_rect_h, 1.0);
						if (landmark_rect_x + landmark_rect_w > 1.0 || landmark_rect_y + landmark_rect_h > 1.0) {
							continue;
						}

						ea_display_set_bbox(ctx->display, "", landmark_rect_x, landmark_rect_y,
							landmark_rect_w, landmark_rect_h);
					}
				}
			}

			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
				if (ea_display_obj_params(ctx->display)->is_efm &&
					ctx->cur_me1_tensor &&
					ctx->cur_me0_tensor) {
					RVAL_ASSERT((int)ea_tensor_shape(tensor)[EA_W] == ea_display_obj_params(ctx->display)->efm_src_w);
					RVAL_ASSERT((int)ea_tensor_shape(tensor)[EA_H] == ea_display_obj_params(ctx->display)->efm_src_h);
					memset(&efm_frame, 0, sizeof(efm_frame));
					efm_frame.mono_pts = ctx->mono_pts;
					if (res->valid_det_count) { // feed object image when there are detections
						efm_frame.y_phys_addr = ea_tensor_phys(tensor);
						efm_frame.y_width = ea_tensor_shape(tensor)[EA_W];
						efm_frame.y_height = ea_tensor_shape(tensor)[EA_H];
						efm_frame.y_pitch = ea_tensor_pitch(tensor);
						uv_tensor = ea_tensor_related(tensor);
						RVAL_ASSERT(uv_tensor != NULL);
						RVAL_ASSERT(ea_tensor_shape(uv_tensor)[EA_W] == ea_tensor_shape(tensor)[EA_W]);
						RVAL_ASSERT(ea_tensor_shape(uv_tensor)[EA_H] == ea_tensor_shape(tensor)[EA_H] / 2);	// should be NV12 to match YUV420
						efm_frame.uv_phys_addr = ea_tensor_phys(uv_tensor);
						efm_frame.uv_width = ea_tensor_shape(uv_tensor)[EA_W];
						efm_frame.uv_height = ea_tensor_shape(uv_tensor)[EA_H];
						efm_frame.uv_pitch = ea_tensor_pitch(uv_tensor);
						if (retinaface_cfg->enable_blur) {				// DSP blur needs feed ME0
							efm_frame.me0_phys_addr = ea_tensor_phys(ctx->cur_me0_tensor);
							efm_frame.me0_width = ea_tensor_shape(ctx->cur_me0_tensor)[EA_W];
							efm_frame.me0_height = ea_tensor_shape(ctx->cur_me0_tensor)[EA_H];
							efm_frame.me0_pitch = ea_tensor_pitch(ctx->cur_me0_tensor);
						}

						if (ea_display_obj_params(ctx->display)->stream_type == 1 ||
							ea_display_obj_params(ctx->display)->stream_type == 3) {	// H264 and H265 need feed ME1
							efm_frame.me1_phys_addr = ea_tensor_phys(ctx->cur_me1_tensor);
							efm_frame.me1_width = ea_tensor_shape(ctx->cur_me1_tensor)[EA_W];
							efm_frame.me1_height = ea_tensor_shape(ctx->cur_me1_tensor)[EA_H];
							efm_frame.me1_pitch = ea_tensor_pitch(ctx->cur_me1_tensor);
						}
					} else { // feed idle image when there are no detections
						efm_frame.y_phys_addr = ea_tensor_phys(retinaface_cfg->idle_efm_yuv_tensor);
						efm_frame.y_width = ea_tensor_shape(retinaface_cfg->idle_efm_yuv_tensor)[EA_W];
						efm_frame.y_height = ea_tensor_shape(retinaface_cfg->idle_efm_yuv_tensor)[EA_H] * 2 / 3;
						efm_frame.y_pitch = ea_tensor_pitch(retinaface_cfg->idle_efm_yuv_tensor);
						efm_frame.uv_phys_addr = ea_tensor_phys(retinaface_cfg->idle_efm_yuv_tensor) + efm_frame.y_height * efm_frame.y_pitch;
						efm_frame.uv_width = ea_tensor_shape(retinaface_cfg->idle_efm_yuv_tensor)[EA_W];
						efm_frame.uv_height = ea_tensor_shape(retinaface_cfg->idle_efm_yuv_tensor)[EA_H] / 3;
						efm_frame.uv_pitch = ea_tensor_pitch(retinaface_cfg->idle_efm_yuv_tensor);
					}
					memset(&refresh_frame, 0, sizeof(ea_display_refresh_frame_t));
					refresh_frame.efm = &efm_frame;
					ea_display_refresh(ctx->display, (void *)&refresh_frame);
				} else {
					ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts);
				}
			} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
				ea_display_refresh(ctx->display, (void *)tensor);
			} else {
				EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
			}
		}
	} while (0);

	return rval;
}

static void save_detection_results_to_txt(detection_result_with_landmark_t *res,
	char *test_file_name, int f_result, int landmark_count)
{
	char result[MAX_STR_LEN] = {0};
	int i, k;
	size_t ret;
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
			"score: %f, x_min: %f, y_min: %f, x_max: %f, y_max: %f",
			res->detections[i].score,
			res->detections[i].x_start,
			res->detections[i].y_start,
			res->detections[i].x_end,
			res->detections[i].y_end);
		ret = write(f_result, result, strlen(result));
		if (ret != strlen(result)) {
			EA_LOG_ERROR("save result to txt file error.\n");
		}
		for (k = 0; k < landmark_count; k++) {
			memset(result, 0, MAX_STR_LEN);
			snprintf(result, MAX_STR_LEN,
				", landmark_%d_x: %f, landmark_%d_y: %f", k, res->detections[i].landmarks[k][0],
				k, res->detections[i].landmarks[k][1]);
			ret = write(f_result, result, strlen(result));
			if (ret != strlen(result)) {
				EA_LOG_ERROR("save result to txt file error.\n");
			}
		}
		ret = write(f_result, "\n", 1);
		if (ret != 1) {
			EA_LOG_ERROR("save result to txt file error.\n");
		}
	}
}

int retinaface_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;

	do {
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			RVAL_OK(retinaface_draw_detection(ctx, tensor));
		} else {
			RVAL_OK(retinaface_draw_detection(ctx, tensor));

			//This will save detection results to txt file which is set by user in file mode.
			if (ctx->f_result > 0) {
				save_detection_results_to_txt((detection_result_with_landmark_t *)ctx->result,
					ctx->file_path, ctx->f_result, 5);
			}
		}
	} while (0);

	return rval;
}

