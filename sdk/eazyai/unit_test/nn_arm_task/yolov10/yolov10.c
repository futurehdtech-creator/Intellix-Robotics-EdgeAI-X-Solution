/*******************************************************************************
 * yolov10.c
 *
 * History:
 *  2024/05/27  - [Qiangqiang Zhang] created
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
#include "yolov10.h"


typedef struct yolov10_arm_cfg_s {
	float conf_threshold;
	int class_num;
	int top_k;
	int log_level;
	char output[MAX_STR_LEN];
} yolov10_arm_cfg_t;

typedef struct yolov10_ctx_s {
	yolov10_arm_cfg_t arm_cfg;

	void *postp_ctx;
	ea_postproc_input_t postp_input;

	nn_label_t *labels;
	uint32_t valid_num;
	ea_postproc_detection_bbox_t *result;
} yolov10_ctx_t;


EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);


static int init_yolov10_post_process(nn_arm_context_t *ctx)
{
	int rval = EA_SUCCESS;

	yolov10_arm_cfg_t *yolov10_cfg = NULL;
	yolov10_ctx_t *yolov10_ctx = NULL;
	vp_output_t *vp_output = NULL;
	ea_tensor_t *cvflow_output_tensor = NULL;
	ea_postproc_detection_config_t yolov10_postp_cfg = {0};
	ea_postproc_nn_input_info_t nn_input_info = {0};

	do {
		EA_R_ASSERT(ctx != NULL);
		yolov10_ctx = (yolov10_ctx_t *)ctx->nn_arm_config;
		yolov10_cfg = &yolov10_ctx->arm_cfg;

		// yolov10 result
		yolov10_ctx->result = (ea_postproc_detection_bbox_t *)malloc(MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
		EA_R_ASSERT(yolov10_ctx->result != NULL);
		memset(yolov10_ctx->result, 0, MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));

		vp_output = (vp_output_t *)ctx->vp_output;
		EA_R_OK(get_tensor_by_name_from_output(vp_output, yolov10_cfg->output, &cvflow_output_tensor));

		// postp_input
		yolov10_ctx->postp_input.num = 1;
		yolov10_ctx->postp_input.p_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t));
		EA_R_ASSERT(yolov10_ctx->postp_input.p_tensor != NULL);
		memset(yolov10_ctx->postp_input.p_tensor, 0, sizeof(ea_postproc_tensor_t));
		yolov10_ctx->postp_input.p_tensor->p_buffer = (uint8_t *)ea_tensor_data(cvflow_output_tensor);
		yolov10_ctx->postp_input.p_tensor->shape[EA_P_N] = ea_tensor_shape(cvflow_output_tensor)[EA_N];
		yolov10_ctx->postp_input.p_tensor->shape[EA_P_C] = ea_tensor_shape(cvflow_output_tensor)[EA_C];
		yolov10_ctx->postp_input.p_tensor->shape[EA_P_H] = ea_tensor_shape(cvflow_output_tensor)[EA_H];
		yolov10_ctx->postp_input.p_tensor->shape[EA_P_W] = ea_tensor_shape(cvflow_output_tensor)[EA_W];
		yolov10_ctx->postp_input.p_tensor->pitch = ea_tensor_pitch(cvflow_output_tensor);
		yolov10_ctx->postp_input.p_tensor->data_format = EA_P_F32;
		yolov10_ctx->postp_input.p_tensor->p_name = yolov10_cfg->output;

		// yolov10_postp_cfg
		yolov10_postp_cfg.postp_input = yolov10_ctx->postp_input;
		yolov10_postp_cfg.conf_threshold = yolov10_cfg->conf_threshold;
		yolov10_postp_cfg.class_num = yolov10_cfg->class_num;
		yolov10_postp_cfg.topk = yolov10_cfg->top_k;
		yolov10_postp_cfg.output_normalize = 1;
		yolov10_postp_cfg.log_level = yolov10_cfg->log_level;

		yolov10_postp_cfg.p_nn_orig_input_info = &nn_input_info;
		yolov10_postp_cfg.nn_orig_input_info_num = 1;
		yolov10_postp_cfg.p_nn_orig_input_info->shape[EA_P_N] = ea_tensor_shape(ctx->input)[EA_N];
		yolov10_postp_cfg.p_nn_orig_input_info->shape[EA_P_C] = ea_tensor_shape(ctx->input)[EA_C];
		yolov10_postp_cfg.p_nn_orig_input_info->shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		yolov10_postp_cfg.p_nn_orig_input_info->shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];

		yolov10_ctx->postp_ctx = ea_postp_yolov10_init(&yolov10_postp_cfg);
		EA_R_ASSERT(yolov10_ctx->postp_ctx != NULL);
	} while (0);

	if (rval < 0) {
		if (yolov10_ctx->postp_ctx) {
			ea_postp_yolov10_deinit(yolov10_ctx->postp_ctx);
			yolov10_ctx->postp_ctx = NULL;
		}

		if (yolov10_ctx->postp_input.p_tensor) {
			free(yolov10_ctx->postp_input.p_tensor);
			yolov10_ctx->postp_input.p_tensor = NULL;
		}

		if (yolov10_ctx->result) {
			free(yolov10_ctx->result);
			yolov10_ctx->result = NULL;
		}
	}

	return rval;
}

static void deinit_yolov10_post_process(nn_arm_context_t *ctx)
{
	yolov10_ctx_t *yolov10_ctx = NULL;

	if (ctx) {
		yolov10_ctx = (yolov10_ctx_t *)ctx->nn_arm_config;
		if (yolov10_ctx) {
			if (yolov10_ctx->postp_ctx) {
				ea_postp_yolov10_deinit(yolov10_ctx->postp_ctx);
				yolov10_ctx->postp_ctx = NULL;
			}

			if (yolov10_ctx->postp_input.p_tensor) {
				free(yolov10_ctx->postp_input.p_tensor);
				yolov10_ctx->postp_input.p_tensor = NULL;
			}

			if (yolov10_ctx->result) {
				free(yolov10_ctx->result);
				yolov10_ctx->result = NULL;
			}
		}
	}
}

int yolov10_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int ret_nnl_init = 0;
	int ret_post_init = EA_FAIL;
	int enable_log = 0;
	int log_level = 0;
	yolov10_ctx_t *yolov10_ctx = NULL;
	yolov10_arm_cfg_t *yolov10_cfg = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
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

		yolov10_ctx = (yolov10_ctx_t *)malloc(sizeof(yolov10_ctx_t));
		EA_R_ASSERT(yolov10_ctx != NULL);
		memset(yolov10_ctx, 0, sizeof(yolov10_ctx_t));
		ctx->nn_arm_config = yolov10_ctx;
		yolov10_cfg = &yolov10_ctx->arm_cfg;

		if (nnl_get_integer(L, "log_level", &log_level, enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(log_level);
		yolov10_cfg->log_level = log_level;

		if (nnl_get_float(L, "conf_threshold", &(yolov10_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "top_k", (int *)&(yolov10_cfg->top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "class_num", (int *)&(yolov10_cfg->class_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ctx->label_count) {
			EA_R_ASSERT(ctx->label_count == yolov10_cfg->class_num);
		}

		if (nnl_get_str(L, "output", yolov10_cfg->output, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_NOTICE("For yolov10, output_name:%s, class_num:%d, top_k: %d, conf_threshold:%f, log_level:%d \n",
			yolov10_cfg->output, yolov10_cfg->class_num, yolov10_cfg->top_k, yolov10_cfg->conf_threshold,
			yolov10_cfg->log_level);

		ret_post_init = init_yolov10_post_process(ctx);
		EA_R_ASSERT(ret_post_init == EA_SUCCESS);
	} while (0);

	if (rval < 0) {
		if (ret_post_init == EA_SUCCESS) {
			deinit_yolov10_post_process(ctx);
		}

		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
	}

	// always do it
	if (ret_nnl_init >= 0) {
		nnl_deinit(L);
	}

	return rval;
}

void yolov10_arm_deinit(nn_arm_context_t *ctx)
{
	if (ctx) {
		deinit_yolov10_post_process(ctx);

		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
	}

	EA_LOG_NOTICE("yolov10_arm_deinit\n");
}

int yolov10_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;

	yolov10_ctx_t *yolov10_ctx = NULL;
	yolov10_arm_cfg_t *yolov10_cfg = NULL;
	ea_tensor_t *cvflow_output_tensor = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);
		(void)label_count;

		yolov10_ctx = (yolov10_ctx_t *)ctx->nn_arm_config;
		yolov10_cfg = &yolov10_ctx->arm_cfg;

		// The case for changing the input address at runtime
		EA_R_OK(get_tensor_by_name_from_output(vp_output, yolov10_cfg->output, &cvflow_output_tensor));
		EA_R_OK(ea_tensor_sync_cache(cvflow_output_tensor, EA_VP, EA_CPU));
		yolov10_ctx->postp_input.p_tensor->p_buffer = (uint8_t *)ea_tensor_data(cvflow_output_tensor);

		EA_R_OK(ea_postp_yolov10(yolov10_ctx->postp_ctx, &yolov10_ctx->postp_input, MAX_OUT_NUM,
			yolov10_ctx->result, &yolov10_ctx->valid_num));
		yolov10_ctx->labels = labels;
	} while (0);

	return rval;
}

static int draw_yolov10_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	int i = 0, valid_det_num = 0;
	char text[MAX_STR_LEN + 22];
	yolov10_ctx_t *yolov10_ctx = NULL;
	ea_postproc_detection_bbox_t *yolov10_result = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		yolov10_ctx = (yolov10_ctx_t *)ctx->nn_arm_config;
		yolov10_result = yolov10_ctx->result;
		valid_det_num = yolov10_ctx->valid_num;

		memset(text, 0, (MAX_STR_LEN + 22) * sizeof(char));
		ea_display_obj_params(ctx->display)->obj_win_w = 1.0f;
		ea_display_obj_params(ctx->display)->obj_win_h = 1.0f;
		ea_display_obj_params(ctx->display)->border_thickness = 2;
		ea_display_obj_params(ctx->display)->font_size = 15;
		ea_display_obj_params(ctx->display)->text_color = EA_16_COLORS_WHITE;

		EA_LOG_DEBUG("For yolov10, valid_det_count:%d \n", valid_det_num);
		for (i = 0; i < valid_det_num; i++) {
			if (yolov10_ctx->labels) { // compatible without label_file
				snprintf(text, MAX_STR_LEN + 22, "%s score:%.2f",
					yolov10_ctx->labels[yolov10_result[i].id].label, yolov10_result[i].score);
			} else {
				snprintf(text, MAX_STR_LEN + 22, "%d score:%.2f", yolov10_result[i].id, yolov10_result[i].score);
			}

			ea_display_obj_params(ctx->display)->box_color = (ea_16_colors_t)(yolov10_result[i].id % EA_16_COLORS_MAX_NUM);

			ea_display_set_textbox(ctx->display, text,
				yolov10_result[i].box.x_start,
				yolov10_result[i].box.y_start,
				yolov10_result[i].box.x_end - yolov10_result[i].box.x_start,
				yolov10_result[i].box.y_end - yolov10_result[i].box.y_start);

			EA_LOG_DEBUG("\t id:%d, score:%f, x1y1x2y2:[%f,%f,%f,%f] \n",
				yolov10_result[i].id, yolov10_result[i].score,
				yolov10_result[i].box.x_start, yolov10_result[i].box.y_start,
				yolov10_result[i].box.x_end, yolov10_result[i].box.y_end);
		}

		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts);
		} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
			ea_display_refresh(ctx->display, (void *)tensor);
		} else {
			EA_LOG_ERROR("nn arm task doesn't support run_mode[%d]\n", ctx->in_mode);
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

static int save_yolov10_result_to_txt(yolov10_ctx_t *yolov10_ctx, char *img_file_name, int f_result)
{
	int rval = EA_SUCCESS;
	int i = 0, valid_det_num = 0;;
	char text[MAX_STR_LEN];
	size_t ret;
	ea_postproc_detection_bbox_t *yolov10_result = NULL;

	do {
		EA_R_ASSERT(yolov10_ctx != NULL);
		EA_R_ASSERT(img_file_name != NULL);
		EA_R_ASSERT(f_result > 0);

		yolov10_result = yolov10_ctx->result;
		valid_det_num = yolov10_ctx->valid_num;

		// file name
		memset(text, 0, MAX_STR_LEN);
		snprintf(text, MAX_STR_LEN, "%s\n", img_file_name);
		ret = write(f_result, text, strlen(text));
		if (ret != strlen(text)) {
			EA_LOG_ERROR("save img_file_name to txt file error.\n");
			rval = EA_FAIL;
			break;
		}

		// det_num
		memset(text, 0, MAX_STR_LEN);
		snprintf(text, MAX_STR_LEN, "valid_det_count: %d\n", valid_det_num);
		ret = write(f_result, text, strlen(text));
		if (ret != strlen(text)) {
			EA_LOG_ERROR("save det_num to txt file error.\n");
			rval = EA_FAIL;
			break;
		}

		// detected object
		for (i = 0; i < valid_det_num; i++) {
			memset(text, 0, MAX_STR_LEN);
			snprintf(text, MAX_STR_LEN,
				"id: %d, score: %f, x_min: %f, y_min: %f, x_max: %f, y_max: %f\n",
				yolov10_result[i].id,
				yolov10_result[i].score,
				yolov10_result[i].box.x_start,
				yolov10_result[i].box.y_start,
				yolov10_result[i].box.x_end,
				yolov10_result[i].box.y_end);
			ret = write(f_result, text, strlen(text));
			if (ret != strlen(text)) {
				EA_LOG_ERROR("save bbox to txt file error.\n");
				rval = EA_FAIL;
				break;
			}
		}

		// Add line_break
		ret = write(f_result, "\n", 1);
		if (ret != 1) {
			EA_LOG_ERROR("save line_break to txt file error.\n");
			rval = EA_FAIL;
			break;
		}

		fsync(f_result);
	} while (0);

	return rval;
}

int yolov10_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	yolov10_ctx_t *yolov10_ctx = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		yolov10_ctx = (yolov10_ctx_t *)ctx->nn_arm_config;

		EA_R_OK(draw_yolov10_result(ctx, tensor));

		// For file mode, it will save detection results to txt when result.txt is specified.
		if (ctx->in_mode == NN_ARM_RUN_FILE_MODE && ctx->f_result > 0) {
			EA_R_OK(save_yolov10_result_to_txt(yolov10_ctx, ctx->file_path, ctx->f_result));
		}
	} while (0);

	return rval;
}

