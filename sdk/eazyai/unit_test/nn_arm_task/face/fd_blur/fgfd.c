/*******************************************************************************
 * fgfd.c
 *
 * History:
 *    2022/05/10 - [Yang Cao] created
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
#include "fgfd.h"

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct nnl_fgfd_arm_cfg_s {
	char output_bbox_name[MAX_STR_LEN];
	char output_score_name[MAX_STR_LEN];
	int anchors_num;
	int keep_top_k;
	float conf_threshold;
	float nms_threshold;
	int blur_strength;
	int blur_is_blocky;
} nnl_fgfd_arm_cfg_t;

typedef struct fgfd_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_postproc_detection_bbox_t *bbox;
	void *fgfd_postproc_ctx;
	nnl_fgfd_arm_cfg_t *arm_cfg;
} fgfd_ctx_t;

int fgfd_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	fgfd_net_result_t *res = NULL;
	nnl_fgfd_arm_cfg_t *fgfd_cfg = NULL;
	ea_postproc_detection_config_t postp_cfg;
	ea_postproc_nn_input_info_t nn_input_info;
	fgfd_ctx_t *fgfd_ctx = NULL;
	int log_level;
	int i = 0;

	do {
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		RVAL_ASSERT(ctx != NULL);
		fgfd_cfg = (nnl_fgfd_arm_cfg_t *)malloc(sizeof(nnl_fgfd_arm_cfg_t));
		RVAL_ASSERT(fgfd_cfg != NULL);
		memset(fgfd_cfg, 0, sizeof(nnl_fgfd_arm_cfg_t));

		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua file param is NULL!\n");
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

		if (nnl_get_integer(L, "anchor_num", (int *)&(fgfd_cfg->anchors_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "keep_top_k", (int *)&(fgfd_cfg->keep_top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "blur_strength", (int *)&(fgfd_cfg->blur_strength), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "blur_is_blocky", (int *)&(fgfd_cfg->blur_is_blocky), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "conf_threshold", &(fgfd_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((fgfd_cfg->conf_threshold < EPSILON) || ((fgfd_cfg->conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				fgfd_cfg->conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_threshold", &(fgfd_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((fgfd_cfg->nms_threshold < EPSILON) || ((fgfd_cfg->nms_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("nms_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				fgfd_cfg->nms_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "bbox_name", &(fgfd_cfg->output_bbox_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "score_name", &(fgfd_cfg->output_score_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		res = (fgfd_net_result_t *)malloc(sizeof(fgfd_net_result_t));
		RVAL_ASSERT(res != NULL);
		memset(res, 0, sizeof(fgfd_net_result_t));
		res->bbox = (bbox_param_t *)malloc(fgfd_cfg->keep_top_k * sizeof(bbox_param_t));
		RVAL_ASSERT(res->bbox != NULL);
		memset(res->bbox, 0, fgfd_cfg->keep_top_k * sizeof(bbox_param_t));
		res->score = (float *)malloc(fgfd_cfg->keep_top_k * sizeof(float));
		RVAL_ASSERT(res->score != NULL);
		memset(res->score, 0, fgfd_cfg->keep_top_k * sizeof(float));
		ctx->result = res;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("fgfd postprocess doesn't support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}

		fgfd_ctx = (fgfd_ctx_t *)malloc(sizeof(fgfd_ctx_t));
		EA_R_ASSERT(fgfd_ctx != NULL);
		memset(fgfd_ctx, 0, sizeof(fgfd_ctx_t));
		fgfd_ctx->postproc_input.num = ctx->vp_output->out_num;
		fgfd_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(ctx->vp_output->out_num * sizeof(ea_postproc_tensor_t));
		memset(fgfd_ctx->postproc_input.p_tensor, 0, ctx->vp_output->out_num * sizeof(ea_postproc_tensor_t));
		for (i = 0; i < ctx->vp_output->out_num; i++) {
			fgfd_ctx->postproc_input.p_tensor[i].data_format = EA_P_F32;
			fgfd_ctx->postproc_input.p_tensor[i].pitch = ea_tensor_pitch(ctx->vp_output->out[i].out);
			fgfd_ctx->postproc_input.p_tensor[i].shape[EA_P_N] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_N];
			fgfd_ctx->postproc_input.p_tensor[i].shape[EA_P_C] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_C];
			fgfd_ctx->postproc_input.p_tensor[i].shape[EA_P_H] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_H];
			fgfd_ctx->postproc_input.p_tensor[i].shape[EA_P_W] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_W];
		}

		fgfd_ctx->bbox = (ea_postproc_detection_bbox_t *)malloc(sizeof(ea_postproc_detection_bbox_t) * MAX_OUT_NUM);
		RVAL_ASSERT(fgfd_ctx->bbox != NULL);
		memset(fgfd_ctx->bbox, 0, sizeof(ea_postproc_detection_bbox_t) * MAX_OUT_NUM);

		memset(&postp_cfg, 0, sizeof(ea_postproc_detection_config_t));
		postp_cfg.postp_input = fgfd_ctx->postproc_input;
		postp_cfg.conf_threshold = fgfd_cfg->conf_threshold;
		postp_cfg.nms_threshold = fgfd_cfg->nms_threshold;
		postp_cfg.output_normalize = 1;
		memset(&nn_input_info, 0, sizeof(nn_input_info));
		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_N] = ea_tensor_shape(ctx->input)[EA_N];
		nn_input_info.shape[EA_P_C] = ea_tensor_shape(ctx->input)[EA_C];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		postp_cfg.p_nn_orig_input_info = &nn_input_info;
		postp_cfg.nn_orig_input_info_num = 1;

		fgfd_ctx->fgfd_postproc_ctx = ea_postp_fgfd_init(&postp_cfg, fgfd_cfg->anchors_num);
		RVAL_ASSERT(fgfd_ctx->fgfd_postproc_ctx != NULL);
		fgfd_ctx->arm_cfg = fgfd_cfg;
		ctx->nn_arm_config = fgfd_ctx;
	} while (0);

	if (rval < 0) {
		if (fgfd_ctx) {
			if (fgfd_ctx->fgfd_postproc_ctx) {
				ea_postp_fgfd_deinit(fgfd_ctx->fgfd_postproc_ctx);
				fgfd_ctx->fgfd_postproc_ctx = NULL;
			}
			free(fgfd_ctx);
			fgfd_ctx = NULL;
		}
		if (fgfd_cfg) {
			free(fgfd_cfg);
			fgfd_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;

		if (ctx->result) {
			res = (fgfd_net_result_t *)ctx->result;
			if (res->bbox) {
				free(res->bbox);
				res->bbox = NULL;
			}
			if (res->score) {
				free(res->score);
				res->score = NULL;
			}
			free(ctx->result);
			ctx->result = NULL;
		}
	}
	nnl_deinit(L);
	return rval;
}

void fgfd_arm_deinit(nn_arm_context_t *ctx)
{
	fgfd_ctx_t *fgfd_ctx = NULL;
	fgfd_net_result_t *res = NULL;

	if (ctx) {
		fgfd_ctx = (fgfd_ctx_t *)ctx->nn_arm_config;
		if (fgfd_ctx) {
			if (fgfd_ctx->fgfd_postproc_ctx) {
				ea_postp_fgfd_deinit(fgfd_ctx->fgfd_postproc_ctx);
				fgfd_ctx->fgfd_postproc_ctx = NULL;
			}
			free(fgfd_ctx);
			fgfd_ctx = NULL;
		}

		if (ctx->result) {
			res = (fgfd_net_result_t *)ctx->result;
			if (res->bbox) {
				free(res->bbox);
				res->bbox = NULL;
			}
			if (res->score) {
				free(res->score);
				res->score = NULL;
			}
			free(ctx->result);
			ctx->result = NULL;
		}
	}
}

int fgfd_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	int i = 0;
	fgfd_net_result_t *res = NULL;
	fgfd_ctx_t *fgfd_ctx = NULL;
	uint32_t valid_num;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		(void)labels;
		(void)label_count;
		res = (fgfd_net_result_t *)ctx->result;
		fgfd_ctx = (fgfd_ctx_t *)ctx->nn_arm_config;

		for (i = 0; i < vp_output->out_num; i++) {
			ea_tensor_sync_cache(vp_output->out[i].out, EA_VP, EA_CPU);
			fgfd_ctx->postproc_input.p_tensor[i].p_buffer = ea_tensor_data(vp_output->out[i].out);
		}

		EA_R_OK(ea_postp_fgfd(fgfd_ctx->fgfd_postproc_ctx, &fgfd_ctx->postproc_input,
			fgfd_ctx->arm_cfg->keep_top_k, fgfd_ctx->bbox, &valid_num));

		memset(res->bbox, 0, fgfd_ctx->arm_cfg->keep_top_k * sizeof(bbox_param_t));
		res->det_num = valid_num;
		for (i = 0; i < res->det_num; i++) {
			res->bbox[i].x_min = fgfd_ctx->bbox[i].box.x_start;
			res->bbox[i].x_max = fgfd_ctx->bbox[i].box.x_end;
			res->bbox[i].y_min = fgfd_ctx->bbox[i].box.y_start;
			res->bbox[i].y_max = fgfd_ctx->bbox[i].box.y_end;
		}

		EA_LOG_NOTICE("FGFD det_num: %d \n", res->det_num);
		for (i = 0; i < res->det_num; i++) {
			EA_LOG_NOTICE("x_start:%f, y_start:%f, x_end:%f, y_end:%f \n",
				res->bbox[i].x_min, res->bbox[i].y_min,
				res->bbox[i].x_max, res->bbox[i].y_max);
		}
	} while (0);

	return rval;
}

static int fgfd_draw_detections(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	int i;
	float x, y, width, height;
	int max_num_blur_area;
	fgfd_ctx_t *fgfd_ctx;
	nnl_fgfd_arm_cfg_t *fgfd_cfg = NULL;
	fgfd_net_result_t *res = NULL;
	const ea_env_properties_t *env_prop = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		res = (fgfd_net_result_t *)ctx->result;
		fgfd_ctx = (fgfd_ctx_t *)ctx->nn_arm_config;
		fgfd_cfg = (nnl_fgfd_arm_cfg_t *)fgfd_ctx->arm_cfg;
		if (ctx->display != NULL) {
			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
				env_prop = ea_env_properties();
				if (env_prop->stream.dsp_blur_enabled_bitmap > 0) {
					max_num_blur_area = ea_display_obj_params(ctx->display)->max_num_blur_area;
					res->det_num  = res->det_num > max_num_blur_area ?
						max_num_blur_area : res->det_num;
				}
			}
			ea_display_obj_params(ctx->display)->obj_win_w = 1.0;
			ea_display_obj_params(ctx->display)->obj_win_h = 1.0;
			ea_display_obj_params(ctx->display)->blur_strength = fgfd_cfg->blur_strength;

			for (i = 0; i < res->det_num; i++) {
				x = res->bbox[i].x_min > 0.0f ? res->bbox[i].x_min : 0.0f;
				y = res->bbox[i].y_min > 0.0f ? res->bbox[i].y_min : 0.0f;
				width = (res->bbox[i].x_max - x) > 0.0f ? (res->bbox[i].x_max - x) : 0.0f;
				height = (res->bbox[i].y_max - y) > 0.0f ? (res->bbox[i].y_max - y) : 0.0f;
				width = (x + width) > 1.0f ? (1.0f - x) : width;
				height = (y + height) > 1.0f ? (1.0f - y) : height;
				if (width > 0.0f && height > 0.0f) {
					ea_display_set_bbox(ctx->display, NULL, x, y, width, height);
				}
			}
			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
				EA_R_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts));
			} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
				EA_R_OK(ea_display_refresh(ctx->display, (void *)tensor));
			} else {
				EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
			}
		}

	} while (0);

	return rval;
}

int fgfd_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	detection_result_t results;
	int i;
	int rval = EA_SUCCESS;
	fgfd_net_result_t *res = NULL;

	do {
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			RVAL_OK(fgfd_draw_detections(ctx, tensor));
		} else {
			RVAL_OK(fgfd_draw_detections(ctx, tensor));

			//This will save detection results to txt file which is set by user in file mode.
			if (ctx->in_mode == NN_ARM_RUN_FILE_MODE && ctx->f_result > 0) {
				res = (fgfd_net_result_t *)ctx->result;
				memset(&results, 0, sizeof(results));
				for (i = 0; i < res->det_num && i < MAX_OUT_NUM; i++) {
					results.detections[i].x_start = res->bbox[i].x_min;
					results.detections[i].y_start = res->bbox[i].y_min;
					results.detections[i].x_end = res->bbox[i].x_max;
					results.detections[i].y_end = res->bbox[i].y_max;
				}
				results.valid_det_count = res->det_num;
				save_bbox_to_txt(&results, ctx->file_path, ctx->f_result);
			}
		}
	} while (0);

	return rval;
}
