/*******************************************************************************
 * lffd.c
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
 *  2024/08/08  - [Sikun Liu] modified
 *
 * Copyright (C) 2024 Ambarella International LP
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

#include "nn_arm_common_private.h"
#include "lffd.h"

#define BLOB_DATA(a, K, H, W, n, k, h, w) (a)[(( (n) * (K) + (k) ) * (H) + (h) ) * (W) + (w)]
#define DIM2_DATA(a, W, h, w) (a)[(h) * (W) + (w)]
#define DIM1_DATA(a, i) (a)[(i)]

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct nnl_lffd_arm_cfg_s {
	char prob_s4[MAX_STR_LEN];
	char bbox_s4[MAX_STR_LEN];
	char prob_s8[MAX_STR_LEN];
	char bbox_s8[MAX_STR_LEN];
	char prob_s16[MAX_STR_LEN];
	char bbox_s16[MAX_STR_LEN];
	char prob_s32[MAX_STR_LEN];
	char bbox_s32[MAX_STR_LEN];
	float score_threshold;
	float nms_threshold;
} nnl_lffd_arm_cfg_t;

typedef struct lffd_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_postproc_detection_bbox_t *bbox;
	void *lffd_postproc_ctx;
	nnl_lffd_arm_cfg_t *arm_cfg;

	int dis_win_h;
	int dis_win_w;
} lffd_ctx_t;

int lffd_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	int enable_log = 0;
	lua_State *L = NULL;
	nnl_lffd_arm_cfg_t *lffd_cfg = NULL;
	int log_level;
	lffd_ctx_t *lffd_ctx = NULL;
	ea_postproc_detection_config_t postp_cfg;
	ea_postproc_nn_input_info_t nn_input_info;

	int i = 0;
	do {
		RVAL_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		lffd_cfg = (nnl_lffd_arm_cfg_t *)malloc(sizeof(nnl_lffd_arm_cfg_t));
		if (lffd_cfg == NULL) {
			EA_LOG_ERROR("create lffd_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(lffd_cfg, 0, sizeof(nnl_lffd_arm_cfg_t));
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

		if (nnl_get_float(L, "score_threshold", &(lffd_cfg->score_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((lffd_cfg->score_threshold < EPSILON) || ((lffd_cfg->score_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("score_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				lffd_cfg->score_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_threshold", &(lffd_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((lffd_cfg->nms_threshold < EPSILON) || ((lffd_cfg->nms_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("nms_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				lffd_cfg->nms_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "prob_s8", &(lffd_cfg->prob_s8[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "prob_s4", &(lffd_cfg->prob_s4[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "prob_s16", &(lffd_cfg->prob_s16[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "prob_s32", &(lffd_cfg->prob_s32[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "bbox_s8", &(lffd_cfg->bbox_s8[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "bbox_s16", &(lffd_cfg->bbox_s16[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "bbox_s32", &(lffd_cfg->bbox_s32[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "bbox_s4", &(lffd_cfg->bbox_s4[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		lffd_net_result_t *res = (lffd_net_result_t *)malloc(sizeof(lffd_net_result_t));
		RVAL_ASSERT(res != NULL);
		ctx->result = res;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("lffd postprocess doesn't support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}

		lffd_ctx = (lffd_ctx_t *)malloc(sizeof(lffd_ctx_t));
		RVAL_ASSERT(lffd_ctx != NULL);
		memset(lffd_ctx, 0, sizeof(lffd_ctx_t));
		lffd_ctx->arm_cfg = lffd_cfg;
		lffd_ctx->bbox = (ea_postproc_detection_bbox_t *)malloc(sizeof(ea_postproc_detection_bbox_t) * MAX_LFFD_OUTPUT);
		RVAL_ASSERT(lffd_ctx->bbox != NULL);
		memset(lffd_ctx->bbox, 0, sizeof(ea_postproc_detection_bbox_t) * MAX_LFFD_OUTPUT);

		lffd_ctx->postproc_input.num = ctx->vp_output->out_num;
		lffd_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(ctx->vp_output->out_num * sizeof(ea_postproc_tensor_t));
		RVAL_ASSERT(lffd_ctx->postproc_input.p_tensor != NULL);

		memset(lffd_ctx->postproc_input.p_tensor, 0, ctx->vp_output->out_num * sizeof(ea_postproc_tensor_t));
		for (i = 0; i < ctx->vp_output->out_num; i++) {
			lffd_ctx->postproc_input.p_tensor[i].data_format = EA_P_F32;
			lffd_ctx->postproc_input.p_tensor[i].pitch = ea_tensor_pitch(ctx->vp_output->out[i].out);
			lffd_ctx->postproc_input.p_tensor[i].shape[EA_P_N] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_N];
			lffd_ctx->postproc_input.p_tensor[i].shape[EA_P_C] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_C];
			lffd_ctx->postproc_input.p_tensor[i].shape[EA_P_H] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_H];
			lffd_ctx->postproc_input.p_tensor[i].shape[EA_P_W] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_W];
		}
		lffd_ctx->postproc_input.num = ctx->vp_output->out_num;

		memset(&postp_cfg, 0, sizeof(ea_postproc_detection_config_t));
		postp_cfg.postp_input = lffd_ctx->postproc_input;
		postp_cfg.conf_threshold = lffd_cfg->score_threshold;
		postp_cfg.nms_threshold = lffd_cfg->nms_threshold;
		postp_cfg.topk = MAX_LFFD_OUTPUT;
		memset(&nn_input_info, 0, sizeof(nn_input_info));
		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_N] = ea_tensor_shape(ctx->input)[EA_N];
		nn_input_info.shape[EA_P_C] = ea_tensor_shape(ctx->input)[EA_C];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		postp_cfg.p_nn_orig_input_info = &nn_input_info;
		postp_cfg.nn_orig_input_info_num = 1;
		postp_cfg.postp_input = lffd_ctx->postproc_input;

		lffd_ctx->lffd_postproc_ctx = ea_postp_lffd_init(&postp_cfg);
		RVAL_ASSERT(lffd_ctx->lffd_postproc_ctx != NULL);
		lffd_ctx->arm_cfg = lffd_cfg;
		ctx->nn_arm_config = lffd_ctx;

	} while (0);

	if (rval < 0) {
		if (lffd_ctx) {
			if (lffd_ctx->lffd_postproc_ctx) {
				ea_postp_lffd_deinit(lffd_ctx->lffd_postproc_ctx);
				lffd_ctx->lffd_postproc_ctx = NULL;
			}
			if (lffd_ctx->bbox) {
				free(lffd_ctx->bbox);
				lffd_ctx->bbox = NULL;
			}
			if (lffd_ctx->postproc_input.p_tensor) {
				free(lffd_ctx->postproc_input.p_tensor);
				lffd_ctx->postproc_input.p_tensor = NULL;
			}
			if (lffd_ctx->arm_cfg) {
				free(lffd_ctx->arm_cfg);
				lffd_ctx->arm_cfg = NULL;
			}
			free (lffd_ctx);
			ctx->nn_arm_config = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}
	nnl_deinit(L);
	EA_LOG_NOTICE("lffd init\n");
	return rval;
}

void lffd_arm_deinit(nn_arm_context_t *ctx)
{
	lffd_ctx_t *lffd_ctx = NULL;
	if (ctx) {
		lffd_ctx = (lffd_ctx_t *)ctx->nn_arm_config;
		if (lffd_ctx) {
			if (lffd_ctx->lffd_postproc_ctx) {
				ea_postp_lffd_deinit(lffd_ctx->lffd_postproc_ctx);
				lffd_ctx->lffd_postproc_ctx = NULL;
			}
			if (lffd_ctx->bbox) {
				free(lffd_ctx->bbox);
				lffd_ctx->bbox = NULL;
			}
			if (lffd_ctx->postproc_input.p_tensor) {
				free(lffd_ctx->postproc_input.p_tensor);
				lffd_ctx->postproc_input.p_tensor = NULL;
			}
			if (lffd_ctx->arm_cfg) {
				free(lffd_ctx->arm_cfg);
				lffd_ctx->arm_cfg = NULL;
			}
			free(lffd_ctx);
			ctx->nn_arm_config = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}
	EA_LOG_NOTICE("lffd_net_deinit\n");
}

int lffd_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	lffd_ctx_t *lffd_ctx = NULL;
	lffd_net_result_t *res = NULL;
	int i = 0;
	uint32_t valid_num = 0;
	int rval = 0;
	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		(void)labels;
		(void)label_count;
		res = (lffd_net_result_t *)ctx->result;
		lffd_ctx = (lffd_ctx_t *)ctx->nn_arm_config;
		RVAL_ASSERT(lffd_ctx != NULL);

		if (ctx->display != NULL) {
			lffd_ctx->dis_win_h = ea_display_obj_params(ctx->display)->dis_win_h;
			lffd_ctx->dis_win_w = ea_display_obj_params(ctx->display)->dis_win_w;
		} else {
			lffd_ctx->dis_win_h = ea_tensor_shape(ctx->input)[EA_H];
			lffd_ctx->dis_win_w = ea_tensor_shape(ctx->input)[EA_W];
		}

		for (i = 0; i < vp_output->out_num; i++) {
			ea_tensor_sync_cache(vp_output->out[i].out, EA_VP, EA_CPU);
			lffd_ctx->postproc_input.p_tensor[i].p_buffer = ea_tensor_data(vp_output->out[i].out);
		}

		RVAL_OK(ea_postp_lffd(lffd_ctx->lffd_postproc_ctx,
			&lffd_ctx->postproc_input, MAX_LFFD_OUTPUT, lffd_ctx->bbox, &valid_num));
		res->valid_position_count = EA_P_MIN(valid_num, MAX_LFFD_OUTPUT);
		for (i = 0; i < res->valid_position_count; i++) {
			res->positions[i].score = lffd_ctx->bbox[i].score;
			res->positions[i].bbox_start_x = lffd_ctx->bbox[i].box.x_start * lffd_ctx->dis_win_w;
			res->positions[i].bbox_start_y = lffd_ctx->bbox[i].box.y_start * lffd_ctx->dis_win_h;
			res->positions[i].bbox_end_x = lffd_ctx->bbox[i].box.x_end * lffd_ctx->dis_win_w;
			res->positions[i].bbox_end_y = lffd_ctx->bbox[i].box.y_end * lffd_ctx->dis_win_h;
		}
	} while (0);

	return rval;
}

static int lffd_draw_detections(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	float x, y, width, height;
	lffd_net_result_t *res = NULL;
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		res = (lffd_net_result_t *)ctx->result;
		if (ctx->display != NULL) {
			ea_display_obj_params(ctx->display)->obj_win_w = ea_display_obj_params(ctx->display)->dis_win_w;
			ea_display_obj_params(ctx->display)->obj_win_h = ea_display_obj_params(ctx->display)->dis_win_h;

			for (int i = 0; i < res->valid_position_count; i++) {
				x = res->positions[i].bbox_start_x;
				y = res->positions[i].bbox_start_y;
				width = res->positions[i].bbox_end_x -
					res->positions[i].bbox_start_x;
				height = res->positions[i].bbox_end_y -
					res->positions[i].bbox_start_y;
				ea_display_set_bbox(ctx->display, NULL, x, y, width, height);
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

int lffd_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	lffd_net_result_t *res = NULL;
	int rval = EA_SUCCESS;
	detection_result_t results;
	int i = 0;

	do {
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			RVAL_OK(lffd_draw_detections(ctx, tensor));
		} else {
			RVAL_OK(lffd_draw_detections(ctx, tensor));

			//This will save detection results to txt file which is set by user in file mode.
			if (ctx->f_result > 0) {
				memset(&results, 0, sizeof(results));
				res = (lffd_net_result_t *)ctx->result;
				for (i = 0; i < res->valid_position_count && i < MAX_LFFD_OUTPUT; i++) {
					results.detections[i].x_start = res->positions[i].bbox_start_x;
					results.detections[i].y_start = res->positions[i].bbox_start_y;
					results.detections[i].x_end = res->positions[i].bbox_end_x;
					results.detections[i].y_end = res->positions[i].bbox_end_y;
					results.detections[i].score = res->positions[i].score;
				}
				results.valid_det_count = res->valid_position_count;
				save_bbox_to_txt(&results, ctx->file_path, ctx->f_result);
			}
		}
	} while (0);

	return rval;
}
