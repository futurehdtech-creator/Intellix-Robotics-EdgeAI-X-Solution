/*******************************************************************************
 * yolox.c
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
#include "yolox.h"

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct nnl_yolox_arm_cfg_s {
	char output_name[MAX_STR_LEN];
	float nms_threshold;
	float conf_threshold;
	int class_agnostic;
} nnl_yolox_arm_cfg_t;

typedef struct yolox_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_tensor_t *output_tensor;
	ea_postproc_detection_bbox_t *bbox;
	void *yolox_postproc_ctx;
	nnl_yolox_arm_cfg_t *arm_cfg;
} yolox_ctx_t;

int yolox_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	yolox_result_t *res = NULL;
	int log_level;
	int class_num = 0;
	nnl_yolox_arm_cfg_t *yolox_cfg = NULL;
	ea_postproc_detection_config_t postp_cfg;
	ea_postproc_nn_input_info_t nn_input_info;
	yolox_ctx_t *yolox_ctx = NULL;

	do {
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		RVAL_ASSERT(ctx != NULL);

		if (ctx->label_count) {
			class_num = (int) ea_tensor_shape(ctx->vp_output->out[0].out)[EA_W] - 5;
			EA_LOG_NOTICE("model class number: %d, label number:%d\n", class_num, ctx->label_count);
			if (ctx->label_count != class_num) {
				EA_LOG_ERROR("The label_count: *%d* dose not match the real network: *%d* !!!\n",
							ctx->label_count, class_num);
				rval = EA_FAIL;
				break;
			}
		}

		yolox_cfg = (nnl_yolox_arm_cfg_t *)malloc(sizeof(nnl_yolox_arm_cfg_t));
		if (yolox_cfg == NULL) {
			EA_LOG_ERROR("create yolox_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(yolox_cfg, 0, sizeof(nnl_yolox_arm_cfg_t));
		ctx->nn_arm_config = yolox_cfg;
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

		if (nnl_get_float(L, "conf_threshold", &(yolox_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((yolox_cfg->conf_threshold < EPSILON) || ((yolox_cfg->conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				yolox_cfg->conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_threshold", &(yolox_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((yolox_cfg->nms_threshold < EPSILON) || ((yolox_cfg->nms_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("nms_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				yolox_cfg->nms_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "class_agnostic", &(yolox_cfg->class_agnostic), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "output_name", &(yolox_cfg->output_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		res = (yolox_result_t *)malloc(sizeof(yolox_result_t));
		RVAL_ASSERT(res != NULL);
		ctx->result = res;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("yolox postprocess doesn't support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}

		yolox_ctx = (yolox_ctx_t *)malloc(sizeof(yolox_ctx_t));
		EA_R_ASSERT(yolox_ctx != NULL);
		memset(yolox_ctx, 0, sizeof(yolox_ctx_t));

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, yolox_cfg->output_name, &yolox_ctx->output_tensor));
		yolox_ctx->postproc_input.num = 1;
		yolox_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t));
		memset(yolox_ctx->postproc_input.p_tensor, 0, sizeof(ea_postproc_tensor_t));
		yolox_ctx->postproc_input.p_tensor->p_name = yolox_cfg->output_name;
		yolox_ctx->postproc_input.p_tensor->data_format = EA_P_F32;
		yolox_ctx->postproc_input.p_tensor->pitch = ea_tensor_pitch(yolox_ctx->output_tensor);
		yolox_ctx->postproc_input.p_tensor->shape[EA_P_N] = ea_tensor_shape(yolox_ctx->output_tensor)[EA_N];
		yolox_ctx->postproc_input.p_tensor->shape[EA_P_C] = ea_tensor_shape(yolox_ctx->output_tensor)[EA_C];
		yolox_ctx->postproc_input.p_tensor->shape[EA_P_H] = ea_tensor_shape(yolox_ctx->output_tensor)[EA_H];
		yolox_ctx->postproc_input.p_tensor->shape[EA_P_W] = ea_tensor_shape(yolox_ctx->output_tensor)[EA_W];

		yolox_ctx->bbox = (ea_postproc_detection_bbox_t *)malloc(sizeof(ea_postproc_detection_bbox_t) * MAX_OUT_NUM);
		RVAL_ASSERT(yolox_ctx->bbox != NULL);
		memset(yolox_ctx->bbox, 0, sizeof(ea_postproc_detection_bbox_t) * MAX_OUT_NUM);

		memset(&postp_cfg, 0, sizeof(ea_postproc_detection_config_t));
		postp_cfg.postp_input = yolox_ctx->postproc_input;
		postp_cfg.conf_threshold = yolox_cfg->conf_threshold;
		postp_cfg.nms_threshold = yolox_cfg->nms_threshold;
		postp_cfg.output_normalize = 1;
		memset(&nn_input_info, 0, sizeof(nn_input_info));
		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_N] = ea_tensor_shape(ctx->input)[EA_N];
		nn_input_info.shape[EA_P_C] = ea_tensor_shape(ctx->input)[EA_C];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		postp_cfg.p_nn_orig_input_info = &nn_input_info;
		postp_cfg.nn_orig_input_info_num = 1;

		yolox_ctx->yolox_postproc_ctx = ea_postp_yolox_init(&postp_cfg, yolox_cfg->class_agnostic);
		RVAL_ASSERT(yolox_ctx->yolox_postproc_ctx != NULL);
		yolox_ctx->arm_cfg = yolox_cfg;
		ctx->nn_arm_config = yolox_ctx;
	} while (0);
	if (rval < 0) {
		if (yolox_ctx != NULL) {
			if (yolox_ctx->yolox_postproc_ctx != NULL) {
				ea_postp_yolox_deinit(yolox_ctx->yolox_postproc_ctx);
				yolox_ctx->yolox_postproc_ctx = NULL;
			}
			free(yolox_ctx);
			yolox_ctx = NULL;
		}

		if (yolox_cfg) {
			free(yolox_cfg);
			yolox_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;

		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}
	nnl_deinit(L);
	return rval;
}

void yolox_arm_deinit(nn_arm_context_t *ctx)
{
	yolox_ctx_t *yolox_ctx = NULL;
	if (ctx) {
		yolox_ctx = (yolox_ctx_t *)ctx->nn_arm_config;
		if (yolox_ctx != NULL) {
			if (yolox_ctx->yolox_postproc_ctx != NULL) {
				ea_postp_yolox_deinit(yolox_ctx->yolox_postproc_ctx);
				yolox_ctx->yolox_postproc_ctx = NULL;
			}
			if (ctx->nn_arm_config) {
				free(ctx->nn_arm_config);
				ctx->nn_arm_config = NULL;
			}
			if (ctx->result) {
				free(ctx->result);
				ctx->result = NULL;
			}
		}
	}

	EA_LOG_NOTICE("yolox_deinit\n");
}

int yolox_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	int i = 0;
	yolox_result_t *res = NULL;
	yolox_ctx_t *yolox_ctx = NULL;
	uint32_t valid_num;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		res = (yolox_result_t *)ctx->result;
		yolox_ctx = (yolox_ctx_t *)ctx->nn_arm_config;

		// suspect
		for (i = 0; i < vp_output->out_num; i++) {
			ea_tensor_sync_cache(vp_output->out[i].out, EA_VP, EA_CPU);
			yolox_ctx->postproc_input.p_tensor[i].p_buffer = ea_tensor_data(vp_output->out[i].out);
		}

		EA_R_OK(ea_postp_yolox(yolox_ctx->yolox_postproc_ctx, &yolox_ctx->postproc_input,
			MAX_OUT_NUM, yolox_ctx->bbox, &valid_num));

		memset(res, 0, sizeof(yolox_result_t));
		res->valid_det_count = valid_num;
		for (i = 0; i < res->valid_det_count; i++) {
			res->detections[i].x_start = yolox_ctx->bbox[i].box.x_start;
			res->detections[i].x_end = yolox_ctx->bbox[i].box.x_end;
			res->detections[i].y_start = yolox_ctx->bbox[i].box.y_start;
			res->detections[i].y_end = yolox_ctx->bbox[i].box.y_end;
			res->detections[i].id = yolox_ctx->bbox[i].id;
			res->detections[i].score = yolox_ctx->bbox[i].score;
			memset(res->detections[i].label, 0, sizeof(res->detections[i].label));
			if (labels != NULL) {
				EA_R_ASSERT(res->detections[i].id < label_count);
				strncpy(res->detections[i].label,
					labels[res->detections[i].id].label,
					sizeof(res->detections[i].label));
			}
		}

		EA_LOG_NOTICE("YOLOX det_num: %d \n", res->valid_det_count);
		for (i = 0; i < res->valid_det_count; i++) {
			EA_LOG_DEBUG("  label:%s, score:%f, x_start:%f, y_start:%f, x_end:%f, y_end:%f \n",
				res->detections[i].label, res->detections[i].score,
				res->detections[i].x_start, res->detections[i].y_start,
				res->detections[i].x_end, res->detections[i].y_end);
		}
	} while (0);

	return rval;
}

int yolox_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	do {
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			RVAL_OK(draw_detection_bbox_textbox(ctx, tensor));
		} else {
			RVAL_OK(draw_detection_bbox_textbox(ctx, tensor));

			//This will save detection results to txt file which is set by user in file mode.
			if (ctx->f_result > 0) {
				save_bbox_to_txt((yolox_result_t *)ctx->result, ctx->file_path, ctx->f_result);
			}

		}
	} while (0);

	return rval;
}