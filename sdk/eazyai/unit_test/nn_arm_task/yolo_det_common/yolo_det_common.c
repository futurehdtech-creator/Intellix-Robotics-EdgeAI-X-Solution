/*******************************************************************************
 * yolo_det_common.c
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
#include "yolo_det_common.h"

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

#define YOLO_TINY_FEATURE_MAP_NUM		(2)
#define YOLO_COMMON_ANCHOR_BOX_NUM		(18)
#define YOLO_TINY_COMMON_ANCHOR_BOX_NUM	(12)
#define MAX_DETECTION_NUM				(256)

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct nnl_yolo_arm_nms_cfg_s {
	void *det_ctx;
} nnl_yolo_arm_nms_cfg_t;

void yolo_det_common_arm_deinit(nn_arm_context_t *ctx)
{

	nnl_yolo_arm_nms_cfg_t *yolo_cfg = NULL;

	if (ctx) {
		if (ctx->nn_arm_config) {
			yolo_cfg = (nnl_yolo_arm_nms_cfg_t *)ctx->nn_arm_config;
			ea_postp_yolo_det_common_deinit(yolo_cfg->det_ctx);
			yolo_cfg->det_ctx = NULL;
			ctx->nn_arm_config = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}

	EA_LOG_NOTICE("yolo_det_common_arm_deinit\n");
}

int yolo_det_common_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	lua_State *L = NULL;
	int enable_log = 0;
	detection_result_t *res = NULL;
	int log_level = 0;
	nnl_yolo_arm_nms_cfg_t *yolo_cfg = NULL;
	ea_postproc_detection_config_t config;
	ea_postproc_tensor_t anchor;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		memset(&config, 0, sizeof(config));

		yolo_cfg = (nnl_yolo_arm_nms_cfg_t *)malloc(sizeof(nnl_yolo_arm_nms_cfg_t));
		if (yolo_cfg == NULL) {
			EA_LOG_ERROR("create yolo_det_common failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(yolo_cfg, 0, sizeof(nnl_yolo_arm_nms_cfg_t));
		ctx->nn_arm_config = yolo_cfg;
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

		if (nnl_get_integer(L, "use_multi_cls", (int*)&(config.use_multi_cls), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "class_num", (int*)&(config.class_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ctx->label_count) {
			EA_LOG_NOTICE("class number from lua file: %d, label number from label file:%d\n", config.class_num, ctx->label_count);
			if (ctx->label_count != (int)config.class_num) {
				EA_LOG_ERROR("Label number not match *%d* vs *%d* !!!\n", config.class_num, ctx->label_count);
				rval = EA_FAIL;
				break;
			}
		}

		if (nnl_get_integer(L, "use_multi_cls", (int*)&(config.use_multi_cls), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "top_k", (int*)&(config.topk), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "conf_threshold", &(config.conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((config.conf_threshold < EPSILON) || ((config.conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				config.conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_threshold", &(config.nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((config.nms_threshold < EPSILON) || ((config.nms_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("nms_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				config.nms_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "use_exp", (int *)&(config.use_exp), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		config.output_normalize = 1;
		config.nn_orig_input_info_num = 1;
		config.p_nn_orig_input_info = (ea_postproc_nn_input_info_t*)malloc(config.nn_orig_input_info_num * sizeof(ea_postproc_nn_input_info_t));
		EA_R_ASSERT(config.p_nn_orig_input_info != NULL);
		memset(config.p_nn_orig_input_info, 0, config.nn_orig_input_info_num * sizeof(ea_postproc_nn_input_info_t));
		config.p_nn_orig_input_info->p_in_port_name = NULL;	// Not necessary
		config.p_nn_orig_input_info->shape[EA_N] = ea_tensor_shape(ctx->input)[EA_N];
		config.p_nn_orig_input_info->shape[EA_C] = ea_tensor_shape(ctx->input)[EA_C];
		config.p_nn_orig_input_info->shape[EA_H] = ea_tensor_shape(ctx->input)[EA_H];
		config.p_nn_orig_input_info->shape[EA_W] = ea_tensor_shape(ctx->input)[EA_W];

		config.postp_input.num = ctx->vp_output->out_num;
		config.postp_input.p_tensor =
			(ea_postproc_tensor_t *)malloc(config.postp_input.num * sizeof(ea_postproc_tensor_t));
		EA_R_ASSERT(config.postp_input.p_tensor != NULL);
		memset(config.postp_input.p_tensor, 0, config.postp_input.num * sizeof(ea_postproc_tensor_t));
		for (i = 0; i < config.postp_input.num; ++i) {
			config.postp_input.p_tensor[i].data_format = EA_P_F32;
			config.postp_input.p_tensor[i].shape[EA_N] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_N];
			config.postp_input.p_tensor[i].shape[EA_C] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_C];
			config.postp_input.p_tensor[i].shape[EA_H] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_H];
			config.postp_input.p_tensor[i].shape[EA_W] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_W];
			config.postp_input.p_tensor[i].pitch = ea_tensor_pitch(ctx->vp_output->out[i].out);
			config.postp_input.p_tensor[i].p_buffer = NULL;	// Not necessary in init stage.
			config.postp_input.p_tensor[i].p_name = ctx->vp_output->out[i].tensor_name;
		}
		memset(&anchor, 0, sizeof(anchor));
		anchor.shape[EA_N] = 1;
		anchor.shape[EA_C] = 1;
		anchor.shape[EA_H] = 1;
		anchor.shape[EA_W] = config.postp_input.num == YOLO_TINY_FEATURE_MAP_NUM ? YOLO_TINY_COMMON_ANCHOR_BOX_NUM : YOLO_COMMON_ANCHOR_BOX_NUM;
		anchor.pitch = anchor.shape[EA_W];
		anchor.data_format = EA_P_F32;
		anchor.p_name = NULL;	// Not necessary
		anchor.p_buffer = (float *)malloc(anchor.shape[EA_W] * sizeof(float));
		EA_R_ASSERT(anchor.p_buffer != NULL);
		memset(anchor.p_buffer, 0, anchor.shape[EA_W] * sizeof(float));
		if (nnl_get_arrary_float(L, "anchors_value", anchor.shape[EA_W],
			(float *)anchor.p_buffer, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		config.p_extra_data = &anchor;

		yolo_cfg->det_ctx = ea_postp_yolo_det_common_init(&config);
		EA_R_ASSERT(yolo_cfg->det_ctx != NULL);

		free(anchor.p_buffer);
		anchor.p_buffer = NULL;
		free(config.p_nn_orig_input_info);
		config.p_nn_orig_input_info = NULL;
		free(config.postp_input.p_tensor);
		config.postp_input.p_tensor = NULL;
		res = (detection_result_t *)malloc(sizeof(detection_result_t));
		EA_R_ASSERT(res != NULL);
		ctx->result = res;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("yolo_det_common postprocess not support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);
	if (rval < 0) {
		if (anchor.p_buffer) {
			free(anchor.p_buffer);
			anchor.p_buffer = NULL;
		}
		if (config.p_nn_orig_input_info) {
			free(config.p_nn_orig_input_info);
			config.p_nn_orig_input_info = NULL;
		}
		if (config.postp_input.p_tensor) {
			free(config.postp_input.p_tensor);
			config.postp_input.p_tensor = NULL;
		}
		if (ctx) {
			yolo_det_common_arm_deinit(ctx);
		}
		if (yolo_cfg) {
			free(yolo_cfg);
			yolo_cfg = NULL;
		}
	}
	nnl_deinit(L);

	return rval;
}

int yolo_det_common_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	nnl_yolo_arm_nms_cfg_t *yolo_cfg = NULL;
	detection_result_t *res = NULL;
	ea_postproc_input_t postp_input;
	uint32_t det_num = MAX_DETECTION_NUM;
	uint32_t output_det_num = 0;
	ea_postproc_detection_bbox_t *output = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);
		EA_R_ASSERT(ctx->result != NULL);
		res = (detection_result_t *)ctx->result;
		yolo_cfg =(nnl_yolo_arm_nms_cfg_t *)ctx->nn_arm_config;
		EA_R_ASSERT(yolo_cfg != NULL);
		memset(&postp_input, 0, sizeof(postp_input));
		postp_input.num = vp_output->out_num;
		postp_input.p_tensor =
			(ea_postproc_tensor_t *)malloc(postp_input.num * sizeof(ea_postproc_tensor_t));
		EA_R_ASSERT(postp_input.p_tensor != NULL);
		memset(postp_input.p_tensor, 0, postp_input.num * sizeof(ea_postproc_tensor_t));
		for (i = 0; i < postp_input.num; ++i) {
			postp_input.p_tensor[i].data_format = EA_P_F32;
			postp_input.p_tensor[i].shape[EA_N] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_N];
			postp_input.p_tensor[i].shape[EA_C] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_C];
			postp_input.p_tensor[i].shape[EA_H] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_H];
			postp_input.p_tensor[i].shape[EA_W] = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_W];
			postp_input.p_tensor[i].pitch = ea_tensor_pitch(ctx->vp_output->out[i].out);
			ea_tensor_sync_cache(ctx->vp_output->out[i].out, EA_VP, EA_CPU);
			postp_input.p_tensor[i].p_buffer = ea_tensor_data(ctx->vp_output->out[i].out);
			postp_input.p_tensor[i].p_name = ctx->vp_output->out[i].tensor_name;
		}
		output = (ea_postproc_detection_bbox_t*)malloc(det_num * sizeof(ea_postproc_detection_bbox_t));
		EA_R_ASSERT(output != NULL);
		memset(output, 0, det_num * sizeof(ea_postproc_detection_bbox_t));
		EA_R_OK(ea_postp_yolo_det_common(yolo_cfg->det_ctx,
			&postp_input, det_num, output, &output_det_num));
		res->valid_det_count = output_det_num;
		for (i = 0; i < output_det_num; i++) {
			res->detections[i].x_start = output[i].box.x_start;
			res->detections[i].x_end = output[i].box.x_end;
			res->detections[i].y_start = output[i].box.y_start;
			res->detections[i].y_end = output[i].box.y_end;
			res->detections[i].id = output[i].id;
			res->detections[i].score = output[i].score;
			memset(res->detections[i].label, 0, sizeof(res->detections[i].label));
			if (labels != NULL) {
				EA_R_ASSERT(res->detections[i].id < label_count);
				strncpy(res->detections[i].label,
					labels[res->detections[i].id].label,
					sizeof(res->detections[i].label));
			}
			EA_LOG_DEBUG("[NN_ARM] id %u, score %f, xs %f ys%f xe%f ye%f\n",
				res->detections[i].id,
				res->detections[i].score,
				res->detections[i].x_start, res->detections[i].y_start,
				res->detections[i].x_end, res->detections[i].y_end);
		}

		free(postp_input.p_tensor);
		postp_input.p_tensor = NULL;
		free(output);
		output = NULL;
	} while (0);

	return rval;
}

int yolo_det_common_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	do {
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			EA_R_OK(draw_detection_bbox_textbox(ctx, tensor));
		} else {
			EA_R_OK(draw_detection_bbox_textbox(ctx, tensor));

			//This will save detection results to txt file which is set by user in file mode.
			if (ctx->f_result > 0) {
				save_bbox_to_txt((detection_result_t *)ctx->result, ctx->file_path, ctx->f_result);
			}

		}
	} while (0);

	return rval;
}

