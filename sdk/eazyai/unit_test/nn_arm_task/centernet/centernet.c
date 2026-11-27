/*******************************************************************************
 * centernet.c
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
 *  2024/08/05  - [Du You] modified
 *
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

#include "centernet.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define CENTERNET_OUTPUT_NUM 4
#ifndef EPSILON
#define EPSILON (1e-6)
#endif

typedef struct nnl_centernet_nn_arm_cfg_s {
	int log_level;
	char output_names[CENTERNET_OUTPUT_NUM][MAX_STR_LEN]; // in order of hm, hmax, wh and reg

	float conf_threshold;
	int top_k;
	float nms_threshold;

	ea_postproc_input_t postproc_input;
	ea_postproc_detection_bbox_t *bbox;
	void *postproc_ctx;
} nnl_centernet_nn_arm_cfg_t;

static int init_centernet_post_process(nn_arm_context_t *ctx, nnl_centernet_nn_arm_cfg_t *centernet_cfg)
{
	int rval = EA_SUCCESS;
	ea_postproc_nn_input_info_t nn_input_info;
	ea_postproc_detection_config_t postproc_cfg;
	ea_tensor_t *output_tensor = NULL;
	int i;

	do {
		memset(&nn_input_info, 0, sizeof(ea_postproc_nn_input_info_t));
		memset(&postproc_cfg, 0, sizeof(ea_postproc_detection_config_t));

		centernet_cfg->postproc_input.num = CENTERNET_OUTPUT_NUM;
		centernet_cfg->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t) * CENTERNET_OUTPUT_NUM);
		memset(centernet_cfg->postproc_input.p_tensor, 0, sizeof(ea_postproc_tensor_t) * CENTERNET_OUTPUT_NUM);
		for (i = 0; i < CENTERNET_OUTPUT_NUM; ++i) {
			EA_R_OK(get_tensor_by_name_from_output(ctx->vp_output, centernet_cfg->output_names[i], &output_tensor));
			centernet_cfg->postproc_input.p_tensor[i].p_name = centernet_cfg->output_names[i];
			centernet_cfg->postproc_input.p_tensor[i].data_format = EA_P_F32;
			centernet_cfg->postproc_input.p_tensor[i].pitch = ea_tensor_pitch(output_tensor);
			centernet_cfg->postproc_input.p_tensor[i].shape[EA_P_N] = ea_tensor_shape(output_tensor)[EA_N];
			centernet_cfg->postproc_input.p_tensor[i].shape[EA_P_C] = ea_tensor_shape(output_tensor)[EA_C];
			centernet_cfg->postproc_input.p_tensor[i].shape[EA_P_H] = ea_tensor_shape(output_tensor)[EA_H];
			centernet_cfg->postproc_input.p_tensor[i].shape[EA_P_W] = ea_tensor_shape(output_tensor)[EA_W];
		}
		EA_R_BREAK();

		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		postproc_cfg.p_nn_orig_input_info = &nn_input_info;
		postproc_cfg.nn_orig_input_info_num = 1;

		postproc_cfg.postp_input = centernet_cfg->postproc_input;

		postproc_cfg.conf_threshold = centernet_cfg->conf_threshold;
		postproc_cfg.nms_threshold = centernet_cfg->nms_threshold;
		postproc_cfg.topk = centernet_cfg->top_k;
		postproc_cfg.output_normalize = 1;

		centernet_cfg->postproc_ctx = ea_postp_centernet_init(&postproc_cfg);
		EA_R_ASSERT(centernet_cfg->postproc_ctx != NULL);

		centernet_cfg->bbox = (ea_postproc_detection_bbox_t *)malloc(MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
		memset(centernet_cfg->bbox, 0, MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
	} while (0);

	if (rval < 0) {
		if (centernet_cfg->postproc_input.p_tensor) {
			free(centernet_cfg->postproc_input.p_tensor);
			centernet_cfg->postproc_input.p_tensor = NULL;
		}

		if (centernet_cfg->postproc_ctx) {
			ea_postp_centernet_deinit(centernet_cfg->postproc_ctx);
			centernet_cfg->postproc_ctx = NULL;
		}

		if (centernet_cfg->bbox) {
			free(centernet_cfg->bbox);
			centernet_cfg->bbox = NULL;
		}
	}

	return rval;
}

int centernet_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	detection_result_t *res = NULL;
	int class_num = 0;
	int tensor_name_len = 0;
	int i = 0;
	nnl_centernet_nn_arm_cfg_t *centernet_cfg = NULL;

	do {
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		EA_R_ASSERT(ctx != NULL);
		centernet_cfg = (nnl_centernet_nn_arm_cfg_t *)malloc(sizeof(nnl_centernet_nn_arm_cfg_t));
		if (centernet_cfg == NULL) {
			EA_LOG_ERROR("create centernet_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(centernet_cfg, 0, sizeof(nnl_centernet_nn_arm_cfg_t));

		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua_file param is NULL!\n");
			rval = EA_FAIL;
			break;
		}

		if (nnl_init(&L, lua_file) < 0) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "log_level", (int *)&(centernet_cfg->log_level), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(centernet_cfg->log_level);

		if (nnl_get_float(L, "conf_threshold", &(centernet_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((centernet_cfg->conf_threshold < EPSILON) || ((centernet_cfg->conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				centernet_cfg->conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "top_k", (int *)&(centernet_cfg->top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_threshold", &(centernet_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((centernet_cfg->nms_threshold < EPSILON) || ((centernet_cfg->nms_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("nms_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				centernet_cfg->nms_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "hm_name", &(centernet_cfg->output_names[0][0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "hmax_name", &(centernet_cfg->output_names[1][0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "wh_name", &(centernet_cfg->output_names[2][0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "reg_name", &(centernet_cfg->output_names[3][0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (ctx->label_count) {
			for (i = 0; i < ctx->vp_output->out_num; i++) {
				tensor_name_len = sizeof(&(centernet_cfg->output_names[1][0]));
				if (strncmp(ctx->vp_output->out[i].tensor_name, &(centernet_cfg->output_names[1][0]), tensor_name_len) == 0) {
					class_num = ea_tensor_shape(ctx->vp_output->out[i].out)[EA_C];
					EA_LOG_NOTICE("model class number: %d, label number:%d\n", class_num, ctx->label_count);
					break;
				}
			}
			if (ctx->label_count != class_num) {
				EA_LOG_ERROR("The label_count: *%d* dose not match the real network: *%d* !!!\n",
							ctx->label_count, class_num);
				rval = EA_FAIL;
				break;
			}
		}

		EA_R_OK(init_centernet_post_process(ctx, centernet_cfg));

		ctx->nn_arm_config = centernet_cfg;

		res = (detection_result_t *)malloc(sizeof(detection_result_t));
		EA_R_ASSERT(res != NULL);
		ctx->result = res;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("centernet postprocess doesn't support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);
	if (rval < 0) {
		if (centernet_cfg) {
			if (centernet_cfg->postproc_input.p_tensor) {
				free(centernet_cfg->postproc_input.p_tensor);
				centernet_cfg->postproc_input.p_tensor = NULL;
			}

			if (centernet_cfg->postproc_ctx) {
				ea_postp_centernet_deinit(centernet_cfg->postproc_ctx);
				centernet_cfg->postproc_ctx = NULL;
			}

			if (centernet_cfg->bbox) {
				free(centernet_cfg->bbox);
				centernet_cfg->bbox = NULL;
			}

			free(centernet_cfg);
		}

		ctx->nn_arm_config = NULL;

		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}

	nnl_deinit(L);
	EA_LOG_NOTICE("centernet init\n");

	return rval;
}

void centernet_arm_deinit(nn_arm_context_t *ctx)
{
	nnl_centernet_nn_arm_cfg_t *centernet_cfg = NULL;

	if (ctx) {
		centernet_cfg = (nnl_centernet_nn_arm_cfg_t *)ctx->nn_arm_config;
		if (centernet_cfg) {
			if (centernet_cfg->postproc_input.p_tensor) {
				free(centernet_cfg->postproc_input.p_tensor);
				centernet_cfg->postproc_input.p_tensor = NULL;
			}

			if (centernet_cfg->postproc_ctx) {
				ea_postp_centernet_deinit(centernet_cfg->postproc_ctx);
				centernet_cfg->postproc_ctx = NULL;
			}

			if (centernet_cfg->bbox) {
				free(centernet_cfg->bbox);
				centernet_cfg->bbox = NULL;
			}

			free(centernet_cfg);
		}

		ctx->nn_arm_config = NULL;

		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}

	EA_LOG_NOTICE("centernet_deinit\n");
}

static int do_centernet_post_process(centernet_result_t *centernet_result, vp_output_t *vp_output,
	nn_label_t *labels, int label_count, nnl_centernet_nn_arm_cfg_t *centernet_cfg)
{
	int rval = 0;
	ea_tensor_t *output_tensor = NULL;
	uint32_t i;
	uint32_t valid_num = 0;

	do {
		for (i = 0; i < CENTERNET_OUTPUT_NUM; ++i) {
			RVAL_OK(get_tensor_by_name_from_output(vp_output, centernet_cfg->output_names[i], &output_tensor));
			ea_tensor_sync_cache(output_tensor, EA_VP, EA_CPU);
			centernet_cfg->postproc_input.p_tensor[i].p_buffer = ea_tensor_data(output_tensor);
		}
		EA_R_BREAK();

		RVAL_OK(ea_postp_centernet(centernet_cfg->postproc_ctx, &centernet_cfg->postproc_input,
			MAX_OUT_NUM, centernet_cfg->bbox, &valid_num));

		memset(centernet_result, 0, sizeof(centernet_result_t));

		centernet_result->valid_det_count = valid_num;
		for (i = 0; i < valid_num; i++) {
			centernet_result->detections[i].id = centernet_cfg->bbox[i].id;// class_id
			centernet_result->detections[i].x_start = centernet_cfg->bbox[i].box.x_start;
			centernet_result->detections[i].y_start = centernet_cfg->bbox[i].box.y_start;
			centernet_result->detections[i].x_end = centernet_cfg->bbox[i].box.x_end;
			centernet_result->detections[i].y_end = centernet_cfg->bbox[i].box.y_end;
			centernet_result->detections[i].score = centernet_cfg->bbox[i].score; // score
			if (labels) {  // compatible without label_file
				EA_R_ASSERT(centernet_result->detections[i].id < label_count);
				snprintf(centernet_result->detections[i].label, MAX_STR_LEN, "%s", labels[centernet_result->detections[i].id].label);
			}
		}
		EA_R_BREAK();
	} while (0);

	return rval;
}

int centernet_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	nnl_centernet_nn_arm_cfg_t *centernet_cfg = NULL;
	centernet_result_t *centernet_result = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);

		centernet_cfg = (nnl_centernet_nn_arm_cfg_t *)ctx->nn_arm_config;
		EA_R_ASSERT(centernet_cfg != NULL);
		centernet_result = (centernet_result_t *)ctx->result;
		EA_R_ASSERT(centernet_result != NULL);
		EA_R_OK(do_centernet_post_process(centernet_result, vp_output, labels, label_count, centernet_cfg));
	} while (0);

	return rval;
}

int centernet_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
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
