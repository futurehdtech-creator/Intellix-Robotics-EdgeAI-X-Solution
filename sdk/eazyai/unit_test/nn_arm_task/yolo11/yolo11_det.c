/*******************************************************************************
 * yolo11_det.c
 *
 * History:
 *  2024/12/24  - [Qiangqiang Zhang] created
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
#include "yolo11_det.h"

typedef struct yolo11_det_arm_cfg_s {
	float conf_threshold;
	int top_k;
	float nms_threshold;
	int class_num;
	int log_level;

	char output_box[MAX_STR_LEN];
} yolo11_det_arm_cfg_t;

typedef struct yolo11_det_ctx_s {
	yolo11_det_arm_cfg_t arm_cfg;

	void *postp_ctx;
	ea_postproc_input_t postp_input;

	nn_label_t *labels;
	uint32_t valid_num;
	ea_postproc_detection_bbox_t *result;
} yolo11_det_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);


static int init_yolo11_det_post_process(nn_arm_context_t *ctx)
{
	int rval = EA_SUCCESS;
	vp_output_t *vp_output = NULL;
	yolo11_det_ctx_t *yolo11_det_ctx = NULL;
	yolo11_det_arm_cfg_t *yolo11_det_arm_cfg = NULL;
	ea_tensor_t *output_box_tensor = NULL;
	ea_postproc_detection_config_t yolo11_det_postp_cfg = {0};
	ea_postproc_nn_input_info_t nn_input_info = {0};

	do {
		EA_R_ASSERT(ctx != NULL);
		yolo11_det_ctx = (yolo11_det_ctx_t *)ctx->nn_arm_config;
		EA_R_ASSERT(yolo11_det_ctx != NULL);
		yolo11_det_arm_cfg = &yolo11_det_ctx->arm_cfg;

		vp_output = (vp_output_t *)ctx->vp_output;
		EA_R_OK(get_tensor_by_name_from_output(vp_output, yolo11_det_arm_cfg->output_box, &output_box_tensor));

		// postp_input
		yolo11_det_ctx->postp_input.num = 1;
		yolo11_det_ctx->postp_input.p_tensor = \
			(ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t) * yolo11_det_ctx->postp_input.num);
		EA_R_ASSERT(yolo11_det_ctx->postp_input.p_tensor != NULL);
		memset(yolo11_det_ctx->postp_input.p_tensor, 0, sizeof(ea_postproc_tensor_t) * yolo11_det_ctx->postp_input.num);

		yolo11_det_ctx->postp_input.p_tensor[0].p_buffer = (uint8_t *)ea_tensor_data(output_box_tensor);
		yolo11_det_ctx->postp_input.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(output_box_tensor)[EA_N];
		yolo11_det_ctx->postp_input.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(output_box_tensor)[EA_C];
		yolo11_det_ctx->postp_input.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(output_box_tensor)[EA_H];
		yolo11_det_ctx->postp_input.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(output_box_tensor)[EA_W];
		yolo11_det_ctx->postp_input.p_tensor[0].pitch = ea_tensor_pitch(output_box_tensor);
		yolo11_det_ctx->postp_input.p_tensor[0].data_format = EA_P_F32;
		yolo11_det_ctx->postp_input.p_tensor[0].p_name = yolo11_det_arm_cfg->output_box;// only init

		// nn_orig_input
		yolo11_det_postp_cfg.nn_orig_input_info_num = 1;
		yolo11_det_postp_cfg.p_nn_orig_input_info = &nn_input_info;
		yolo11_det_postp_cfg.p_nn_orig_input_info->shape[EA_P_N] = ea_tensor_shape(ctx->input)[EA_N];
		yolo11_det_postp_cfg.p_nn_orig_input_info->shape[EA_P_C] = ea_tensor_shape(ctx->input)[EA_C];
		yolo11_det_postp_cfg.p_nn_orig_input_info->shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		yolo11_det_postp_cfg.p_nn_orig_input_info->shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];

		// yolo11_postp_cfg
		yolo11_det_postp_cfg.postp_input = yolo11_det_ctx->postp_input;
		yolo11_det_postp_cfg.conf_threshold = yolo11_det_arm_cfg->conf_threshold;
		yolo11_det_postp_cfg.nms_threshold = yolo11_det_arm_cfg->nms_threshold;
		yolo11_det_postp_cfg.topk = yolo11_det_arm_cfg->top_k;
		yolo11_det_postp_cfg.output_normalize = 1;
		yolo11_det_postp_cfg.class_num = yolo11_det_arm_cfg->class_num;
		yolo11_det_postp_cfg.log_level = yolo11_det_arm_cfg->log_level;

		// yolo11_det result
		yolo11_det_ctx->result = (ea_postproc_detection_bbox_t *)malloc(MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
		EA_R_ASSERT(yolo11_det_ctx->result != NULL);
		memset(yolo11_det_ctx->result, 0, MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));

		// libpostp_init
		yolo11_det_ctx->postp_ctx = ea_postp_yolo11_det_init(&yolo11_det_postp_cfg);
		EA_R_ASSERT(yolo11_det_ctx->postp_ctx != NULL);
	} while (0);

	if (rval < 0) {
		if (yolo11_det_ctx->postp_ctx) {
			ea_postp_yolo11_det_deinit(yolo11_det_ctx->postp_ctx);
			yolo11_det_ctx->postp_ctx = NULL;
		}

		if (yolo11_det_ctx->result) {
			free(yolo11_det_ctx->result);
			yolo11_det_ctx->result = NULL;
		}

		if (yolo11_det_ctx->postp_input.p_tensor) {
			free(yolo11_det_ctx->postp_input.p_tensor);
			yolo11_det_ctx->postp_input.p_tensor = NULL;
		}
	}

	return rval;
}

static void deinit_yolo11_det_post_process(nn_arm_context_t *ctx)
{
	yolo11_det_ctx_t *yolo11_det_ctx = NULL;

	if (ctx) {
		yolo11_det_ctx = (yolo11_det_ctx_t *)ctx->nn_arm_config;

		if (yolo11_det_ctx) {
			if (yolo11_det_ctx->postp_ctx) {
				ea_postp_yolo11_det_deinit(yolo11_det_ctx->postp_ctx);
				yolo11_det_ctx->postp_ctx = NULL;
			}

			if (yolo11_det_ctx->result) {
				free(yolo11_det_ctx->result);
				yolo11_det_ctx->result = NULL;
			}

			if (yolo11_det_ctx->postp_input.p_tensor) {
				free(yolo11_det_ctx->postp_input.p_tensor);
				yolo11_det_ctx->postp_input.p_tensor = NULL;
			}
		}
	}
}

int yolo11_det_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int ret_nnl_init = 0;
	int enable_log = 0;
	int class_num = 0;
	ea_tensor_t *output_box_tensor = NULL;
	yolo11_det_ctx_t *yolo11_det_ctx = NULL;
	yolo11_det_arm_cfg_t *yolo11_det_arm_cfg = NULL;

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

		yolo11_det_ctx = (yolo11_det_ctx_t *)malloc(sizeof(yolo11_det_ctx_t));
		EA_R_ASSERT(yolo11_det_ctx != NULL);
		memset(yolo11_det_ctx, 0, sizeof(yolo11_det_ctx_t));
		ctx->nn_arm_config = yolo11_det_ctx;
		yolo11_det_arm_cfg = &yolo11_det_ctx->arm_cfg;

		if (nnl_get_integer(L, "log_level", &(yolo11_det_arm_cfg->log_level), enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(yolo11_det_arm_cfg->log_level);

		if (nnl_get_float(L, "conf_threshold", &(yolo11_det_arm_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "top_k", (int *)&(yolo11_det_arm_cfg->top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "nms_threshold", &(yolo11_det_arm_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "class_num", (int *)&(yolo11_det_arm_cfg->class_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "output_0", yolo11_det_arm_cfg->output_box, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (ctx->label_count) {
			EA_R_OK(get_tensor_by_name_from_output(ctx->vp_output, yolo11_det_arm_cfg->output_box, &output_box_tensor));
			class_num = (int)ea_tensor_shape(output_box_tensor)[EA_W] - 4;
			if (ctx->label_count != class_num) {
				EA_LOG_ERROR("The label_count is [%d], but the class_num get from model is [%d] !\n", ctx->label_count, class_num);
				rval = EA_FAIL;
				break;
			}
		}

		// init libpostp
		EA_R_OK(init_yolo11_det_post_process(ctx));
	} while (0);

	if (rval < 0) {
		deinit_yolo11_det_post_process(ctx);

		if (yolo11_det_ctx) {
			free(yolo11_det_ctx);
			yolo11_det_ctx = NULL;
			ctx->nn_arm_config = NULL;
		}
	}

	// always do it
	if (ret_nnl_init >= 0) {
		nnl_deinit(L);
	}

	return rval;
}

void yolo11_det_arm_deinit(nn_arm_context_t *ctx)
{
	if (ctx) {
		deinit_yolo11_det_post_process(ctx);

		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
	}

	EA_LOG_NOTICE("yolo11_det_arm_deinit\n");
}

int yolo11_det_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	yolo11_det_ctx_t *yolo11_det_ctx = NULL;
	yolo11_det_arm_cfg_t *yolo11_det_arm_cfg = NULL;
	ea_tensor_t *output_box_tensor = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);
		(void)label_count;

		yolo11_det_ctx = (yolo11_det_ctx_t *)ctx->nn_arm_config;
		yolo11_det_arm_cfg = &yolo11_det_ctx->arm_cfg;

		// The case for changing the input address at runtime
		EA_R_OK(get_tensor_by_name_from_output(vp_output, yolo11_det_arm_cfg->output_box, &output_box_tensor));
		EA_R_OK(ea_tensor_sync_cache(output_box_tensor, EA_VP, EA_CPU));
		yolo11_det_ctx->postp_input.p_tensor[0].p_buffer = (uint8_t *)ea_tensor_data(output_box_tensor);

		EA_R_OK(ea_postp_yolo11_det(yolo11_det_ctx->postp_ctx, &yolo11_det_ctx->postp_input, MAX_OUT_NUM,
			yolo11_det_ctx->result, &yolo11_det_ctx->valid_num));
		yolo11_det_ctx->labels = labels;
	} while (0);

	return rval;
}

static int save_yolo11_det_result_to_txt(yolo11_det_ctx_t *yolo11_det_ctx, char *img_file_name, int f_result)
{
	int rval = EA_SUCCESS;
	int i = 0, valid_det_num = 0;
	char text[MAX_STR_LEN];
	size_t ret;
	ea_postproc_detection_bbox_t *yolo11_det_result = NULL;

	do {
		EA_R_ASSERT(yolo11_det_ctx != NULL);
		EA_R_ASSERT(img_file_name != NULL);
		EA_R_ASSERT(f_result > 0);

		yolo11_det_result = yolo11_det_ctx->result;
		valid_det_num = yolo11_det_ctx->valid_num;

		// file name
		memset(text, 0, MAX_STR_LEN);
		snprintf(text, MAX_STR_LEN, "===> Input file: %s\n", img_file_name);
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
				yolo11_det_result[i].id,
				yolo11_det_result[i].score,
				yolo11_det_result[i].box.x_start,
				yolo11_det_result[i].box.y_start,
				yolo11_det_result[i].box.x_end,
				yolo11_det_result[i].box.y_end);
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

static int draw_yolo11_det_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	char text[MAX_STR_LEN + 22];
	yolo11_det_ctx_t *yolo11_det_ctx = NULL;
	ea_postproc_detection_bbox_t *yolo11_det_result = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(tensor != NULL);

		yolo11_det_ctx = (yolo11_det_ctx_t *)ctx->nn_arm_config;
		yolo11_det_result = (ea_postproc_detection_bbox_t *)yolo11_det_ctx->result;

		memset(text, 0, (MAX_STR_LEN + 22) * sizeof(char));
		ea_display_obj_params(ctx->display)->obj_win_w = 1.0f;
		ea_display_obj_params(ctx->display)->obj_win_h = 1.0f;
		ea_display_obj_params(ctx->display)->border_thickness = 2;
		ea_display_obj_params(ctx->display)->font_size = 15;
		ea_display_obj_params(ctx->display)->text_color = EA_16_COLORS_WHITE;

		for (i = 0; i < yolo11_det_ctx->valid_num; i++) {
			ea_display_obj_params(ctx->display)->box_color = \
				(ea_16_colors_t)(yolo11_det_result[i].id % EA_16_COLORS_MAX_NUM);

			if (yolo11_det_ctx->labels) { // compatible without label_file
				snprintf(text, MAX_STR_LEN + 22, "%s score:%.2f",
					yolo11_det_ctx->labels[yolo11_det_result[i].id].label, yolo11_det_result[i].score);
			} else {
				snprintf(text, MAX_STR_LEN + 22, "%d score:%.2f", yolo11_det_result[i].id, yolo11_det_result[i].score);
			}

			ea_display_set_bbox(ctx->display, text,
				yolo11_det_result[i].box.x_start, yolo11_det_result[i].box.y_start,
				yolo11_det_result[i].box.x_end - yolo11_det_result[i].box.x_start,
				yolo11_det_result[i].box.y_end  - yolo11_det_result[i].box.y_start);
		}

		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			EA_R_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts));
		} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
			EA_R_OK(ea_display_refresh(ctx->display, (void *)tensor));
		} else {
			EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
		}
	} while (0);

	return rval;
}

int yolo11_det_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	yolo11_det_ctx_t *yolo11_det_ctx = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		yolo11_det_ctx = (yolo11_det_ctx_t *)ctx->nn_arm_config;

		EA_R_OK(draw_yolo11_det_result(ctx, tensor));

		// For file mode, it will save detection results to txt when result.txt is specified.
		if (ctx->in_mode == NN_ARM_RUN_FILE_MODE && ctx->f_result > 0) {
			EA_R_OK(save_yolo11_det_result_to_txt(yolo11_det_ctx, ctx->file_path, ctx->f_result));
		}
	} while (0);

	return rval;
}

