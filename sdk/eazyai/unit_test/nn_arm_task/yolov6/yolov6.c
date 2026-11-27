/*******************************************************************************
 * yolov6.c
 *
 * History:
 *  2024/03/27  - [Qiangqiang Zhang] created
 *
 * Copyright (c) 2024 Ambarella International LP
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

#include "yolov6.h"

typedef struct yolov6_arm_cfg_s {
	float conf_threshold;
	int top_k;
	float nms_threshold;
	int class_num;
	int disable_fsync;
	int log_level;

	char output[MAX_STR_LEN];
} yolov6_arm_cfg_t;

typedef struct yolov6_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_tensor_t *output_tensor;
	ea_postproc_detection_bbox_t *bbox;
	void *yolov6_postproc_ctx;
	yolov6_arm_cfg_t *arm_cfg;
} yolov6_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int init_yolov6_post_process(nn_arm_context_t *ctx, yolov6_ctx_t *yolov6_ctx)
{
	int rval = EA_SUCCESS;
	yolov6_arm_cfg_t *yolov6_cfg = (yolov6_arm_cfg_t *)yolov6_ctx->arm_cfg;
	ea_postproc_nn_input_info_t nn_input_info;
	ea_postproc_detection_config_t postproc_cfg;
	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(yolov6_cfg != NULL);

		memset(&postproc_cfg, 0, sizeof(ea_postproc_detection_config_t));
		postproc_cfg.conf_threshold = yolov6_cfg->conf_threshold;
		postproc_cfg.nms_threshold = yolov6_cfg->nms_threshold;
		postproc_cfg.topk = yolov6_cfg->top_k;
		postproc_cfg.output_normalize = 1;
		postproc_cfg.class_num = yolov6_cfg->class_num;
		postproc_cfg.log_level = yolov6_cfg->log_level;

		memset(&nn_input_info, 0, sizeof(ea_postproc_nn_input_info_t));
		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];

		postproc_cfg.p_nn_orig_input_info = &nn_input_info;
		postproc_cfg.nn_orig_input_info_num = 1;

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, yolov6_cfg->output, &yolov6_ctx->output_tensor));
		yolov6_ctx->postproc_input.num = 1;
		yolov6_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t));
		memset(yolov6_ctx->postproc_input.p_tensor, 0, sizeof(ea_postproc_tensor_t));
		yolov6_ctx->postproc_input.p_tensor->p_name = yolov6_cfg->output;
		yolov6_ctx->postproc_input.p_tensor->data_format = EA_P_F32;
		yolov6_ctx->postproc_input.p_tensor->pitch = ea_tensor_pitch(yolov6_ctx->output_tensor);
		yolov6_ctx->postproc_input.p_tensor->shape[EA_P_N] = ea_tensor_shape(yolov6_ctx->output_tensor)[EA_N];
		yolov6_ctx->postproc_input.p_tensor->shape[EA_P_C] = ea_tensor_shape(yolov6_ctx->output_tensor)[EA_C];
		yolov6_ctx->postproc_input.p_tensor->shape[EA_P_H] = ea_tensor_shape(yolov6_ctx->output_tensor)[EA_H];
		yolov6_ctx->postproc_input.p_tensor->shape[EA_P_W] = ea_tensor_shape(yolov6_ctx->output_tensor)[EA_W];
		postproc_cfg.postp_input = yolov6_ctx->postproc_input;
		yolov6_ctx->yolov6_postproc_ctx = ea_postp_yolov6_init(&postproc_cfg);
		RVAL_ASSERT(yolov6_ctx->yolov6_postproc_ctx != NULL);
		yolov6_ctx->bbox = (ea_postproc_detection_bbox_t *)malloc(MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
		memset(yolov6_ctx->bbox, 0, MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));

		// result
		ctx->result = (yolov6_result_t *)malloc(sizeof(yolov6_result_t));
		if (ctx->result == NULL) {
			EA_LOG_ERROR("malloc yolov6_result failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(ctx->result, 0, sizeof(yolov6_result_t));
		ctx->nn_arm_config = yolov6_ctx;
	} while (0);

	if (rval < 0) {
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
		if (yolov6_ctx->bbox != NULL) {
			free(yolov6_ctx->bbox);
			yolov6_ctx->bbox = NULL;
		}
		if (yolov6_ctx->yolov6_postproc_ctx != NULL) {
			ea_postp_yolov6_deinit(yolov6_ctx->yolov6_postproc_ctx);
			yolov6_ctx->yolov6_postproc_ctx = NULL;
		}
		if (yolov6_ctx->postproc_input.p_tensor != NULL) {
			free(yolov6_ctx->postproc_input.p_tensor);
			yolov6_ctx->postproc_input.p_tensor = NULL;
		}
	}

	return rval;
}

static void deinit_yolov6_post_process(nn_arm_context_t *ctx, yolov6_ctx_t *yolov6_ctx)
{
	if (ctx->result) {
		free(ctx->result);
		ctx->result = NULL;
	}
	if (yolov6_ctx != NULL) {
		if (yolov6_ctx->yolov6_postproc_ctx != NULL) {
			ea_postp_yolov6_deinit(yolov6_ctx->yolov6_postproc_ctx);
			yolov6_ctx->yolov6_postproc_ctx = NULL;
		}
		if (yolov6_ctx->postproc_input.p_tensor != NULL) {
			free(yolov6_ctx->postproc_input.p_tensor);
			yolov6_ctx->postproc_input.p_tensor = NULL;
		}
		if (yolov6_ctx->bbox != NULL) {
			free(yolov6_ctx->bbox);
			yolov6_ctx->bbox = NULL;
		}
	}
}

int yolov6_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int ret_nnl_init = 0;
	int enable_log = 0;
	int log_level = 0;
	int class_num = 0;
	yolov6_arm_cfg_t *yolov6_cfg = NULL;
	yolov6_ctx_t *yolov6_ctx = NULL;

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

		yolov6_cfg = (yolov6_arm_cfg_t *)malloc(sizeof(yolov6_arm_cfg_t));
		if (yolov6_cfg == NULL) {
			EA_LOG_ERROR("create yolov6_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(yolov6_cfg, 0, sizeof(yolov6_arm_cfg_t));

		yolov6_cfg->log_level = log_level;

		if (nnl_get_integer(L, "disable_fsync", (int *)&(yolov6_cfg->disable_fsync), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "conf_threshold", &(yolov6_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "top_k", (int *)&(yolov6_cfg->top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "nms_threshold", &(yolov6_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "class_num", (int *)&(yolov6_cfg->class_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "output", yolov6_cfg->output, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		EA_LOG_NOTICE("For yolov6, output:%s, class_num:%d, conf_threshold:%f, nms_threshold:%f, top_k:%d, "
			"log_level:%d, disable_fsync:%d\n",
			yolov6_cfg->output, yolov6_cfg->class_num, yolov6_cfg->conf_threshold, yolov6_cfg->nms_threshold,
			yolov6_cfg->top_k, yolov6_cfg->log_level, yolov6_cfg->disable_fsync);

		if (ctx->label_count) {
			class_num = (int)ea_tensor_shape(ctx->vp_output->out[0].out)[EA_W] - 5;
			EA_LOG_NOTICE("model class number: %d, label number:%d\n", class_num, ctx->label_count);
			if (ctx->label_count != class_num) {
				EA_LOG_ERROR("The label_count: *%d* dose not match the real network: *%d* !!!\n",
							ctx->label_count, class_num);
				rval = EA_FAIL;
				break;
			}
		}
		yolov6_ctx = (yolov6_ctx_t *)malloc(sizeof(yolov6_ctx_t));
		EA_R_ASSERT(yolov6_ctx != NULL);
		memset(yolov6_ctx, 0, sizeof(yolov6_ctx_t));
		yolov6_ctx->arm_cfg = yolov6_cfg;
		EA_R_OK(init_yolov6_post_process(ctx, yolov6_ctx));
	} while (0);

	if (rval < 0) {
		if (yolov6_ctx != NULL) {
			deinit_yolov6_post_process(ctx, yolov6_ctx);

			if (yolov6_ctx != NULL) {
				free(yolov6_ctx);
				yolov6_ctx = NULL;
			}
		}

		if (yolov6_cfg) {
			free(yolov6_cfg);
			yolov6_cfg = NULL;

		}

		ctx->nn_arm_config = NULL;
	}

	// always do it
	if (ret_nnl_init >= 0) {
		nnl_deinit(L);
	}

	return rval;
}

void yolov6_arm_deinit(nn_arm_context_t *ctx)
{
	yolov6_ctx_t *yolov6_ctx = NULL;
	if (ctx) {
		yolov6_ctx = (yolov6_ctx_t *)ctx->nn_arm_config;
		if (yolov6_ctx != NULL) {
			deinit_yolov6_post_process(ctx, yolov6_ctx);

			if (yolov6_ctx->arm_cfg) {
				free(yolov6_ctx->arm_cfg);
			}
			free(yolov6_ctx);
		}
	}

	EA_LOG_NOTICE("yolov6_arm_deinit\n");
}

static int postprocess_for_yolov6(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, yolov6_ctx_t *yolov6_ctx)
{
	int rval = 0;
	uint32_t i = 0;

	uint8_t *output_addr = NULL;

	yolov6_arm_cfg_t *yolov6_cfg = (yolov6_arm_cfg_t *)yolov6_ctx->arm_cfg;
	yolov6_result_t *yolov6_result = (yolov6_result_t *)ctx->result;
	uint32_t valid_num = 0;

	do {
		RVAL_OK(get_tensor_by_name_from_output(vp_output, yolov6_cfg->output, &yolov6_ctx->output_tensor));
		ea_tensor_sync_cache(yolov6_ctx->output_tensor, EA_VP, EA_CPU);

		output_addr = (uint8_t *)ea_tensor_data(yolov6_ctx->output_tensor);
		yolov6_ctx->postproc_input.p_tensor->p_buffer = output_addr;
		RVAL_OK(ea_postp_yolov6(yolov6_ctx->yolov6_postproc_ctx, &yolov6_ctx->postproc_input,
			MAX_OUT_NUM, yolov6_ctx->bbox, &valid_num));

		// get yolov6_result
		memset(yolov6_result, 0, sizeof(yolov6_result_t));

		yolov6_result->valid_det_count = 0;

		for (i = 0; i < valid_num; i++) {
			yolov6_result->detections[i].id = yolov6_ctx->bbox[i].id;// class_id
			yolov6_result->detections[i].x_start = yolov6_ctx->bbox[i].box.x_start;
			yolov6_result->detections[i].y_start = yolov6_ctx->bbox[i].box.y_start;
			yolov6_result->detections[i].x_end = yolov6_ctx->bbox[i].box.x_end;
			yolov6_result->detections[i].y_end = yolov6_ctx->bbox[i].box.y_end;
			yolov6_result->detections[i].score = yolov6_ctx->bbox[i].score; // score
			if (labels) {  // compatible without label_file
				snprintf(yolov6_result->detections[i].label, MAX_STR_LEN, "%s", labels[yolov6_ctx->bbox[i].id].label);
			}
		}
		yolov6_result->valid_det_count = valid_num;
	} while (0);

	return rval;
}

int yolov6_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	yolov6_ctx_t *yolov6_ctx = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);
		(void)label_count;
		yolov6_ctx = (yolov6_ctx_t *)ctx->nn_arm_config;
		EA_R_ASSERT(yolov6_ctx != NULL);
		EA_R_OK(postprocess_for_yolov6(ctx, vp_output, labels, yolov6_ctx));
	} while (0);

	return rval;
}

static int draw_det_result(nn_arm_context_t *ctx)
{
	int rval = 0;
	int i = 0;
	char text[MAX_STR_LEN + 22];
	yolov6_result_t *yolov6_result = (yolov6_result_t *)ctx->result;

	do {
		memset(text, 0, (MAX_STR_LEN + 22) * sizeof(char));
		ea_display_obj_params(ctx->display)->obj_win_w = 1.0f;
		ea_display_obj_params(ctx->display)->obj_win_h = 1.0f;
		ea_display_obj_params(ctx->display)->border_thickness = 2;
		ea_display_obj_params(ctx->display)->font_size = 15;
		ea_display_obj_params(ctx->display)->text_color = EA_16_COLORS_WHITE;

		for (i = 0; i < yolov6_result->valid_det_count; i++) {
			snprintf(text, MAX_STR_LEN + 22, "%s score:%.2f",
				yolov6_result->detections[i].label,
				yolov6_result->detections[i].score);

			ea_display_obj_params(ctx->display)->box_color = \
				(ea_16_colors_t)(yolov6_result->detections[i].id % EA_16_COLORS_MAX_NUM);

			ea_display_set_textbox(ctx->display, text,
				yolov6_result->detections[i].x_start,
				yolov6_result->detections[i].y_start,
				yolov6_result->detections[i].x_end - yolov6_result->detections[i].x_start,
				yolov6_result->detections[i].y_end  - yolov6_result->detections[i].y_start);
		}
	} while (0);

	return rval;
}

int yolov6_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	yolov6_arm_cfg_t *yolov6_cfg = NULL;
	yolov6_ctx_t *yolov6_ctx = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		yolov6_ctx = (yolov6_ctx_t *)ctx->nn_arm_config;
		yolov6_cfg = (yolov6_arm_cfg_t *)yolov6_ctx->arm_cfg;

		RVAL_OK(draw_det_result(ctx));

		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			if (yolov6_cfg->disable_fsync) {
				RVAL_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)0));
			} else {
				RVAL_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts));
			}
		} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
			RVAL_OK(ea_display_refresh(ctx->display, (void *)tensor));
		} else {
			EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
		}

	} while (0);

	return rval;
}

