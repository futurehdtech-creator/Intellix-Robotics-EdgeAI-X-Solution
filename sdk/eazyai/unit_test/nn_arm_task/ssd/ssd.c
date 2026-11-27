/*******************************************************************************
 * ssd.c
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
 *  2024/07/30  - [Wei Liu] modified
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
#include "ssd.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

typedef struct nnl_ssd_arm_cfg_s {
	char priorbox_path[MAX_STR_LEN + 1];
	uint32_t class_num;
	uint32_t background_label_id;
	uint32_t nms_top_k;
	float nms_threshold;
	uint32_t keep_top_k;
	float conf_threshold;
	uint32_t unnormalized;
	uint32_t swap_bbox;
	uint32_t priorbox_coord_type;
	uint32_t thread_num;
	char output_loc_name[MAX_STR_LEN];
	char output_conf_name[MAX_STR_LEN];
	int debug_en;
} nnl_ssd_arm_cfg_t;

typedef struct ssd_postp_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_postproc_nn_input_info_t nn_input_info;
	ea_tensor_t *out_loc;
	ea_tensor_t *out_score;
	ea_postp_ssd_priorbox_format_t priorbox_scale_factors;
	void *postproc_ctx;
	nnl_ssd_arm_cfg_t *arm_cfg;
	ea_postproc_detection_bbox_t *ssd_result;
	uint32_t keep_top_k;
	uint32_t thread_num;
} ssd_ctx_t;

static int get_byte_num_from_bin(const char* filename, uint32_t *byte_num)
{
	FILE* fp = NULL;
	int rval = EA_SUCCESS, num = 0;

	do {
		fp = fopen(filename, "rb");
		if (fp == NULL) {
			EA_LOG_ERROR("get_byte_num_from_bin fopen error !\n");
			rval = EA_FAIL;
			break;
		}

		if (fseek(fp, 0, SEEK_END) != 0) {
			EA_LOG_ERROR("get_byte_num_from_bin fseek error !\n");
			rval = EA_FAIL;
			break;
		}

		num = ftell(fp);
		if (num < 0) {
			EA_LOG_ERROR("get_byte_num_from_bin ftell error !\n");
			rval = EA_FAIL;
			break;
		}

		*byte_num = num;
	} while (0);

	if (fp != NULL) {
		fclose(fp);
		fp = NULL;
	}

	return rval;
}

static int get_float_from_bin(const char* filename, uint32_t byte_num, float* buffer)
{
	FILE* fp = NULL;
	int rval = EA_SUCCESS;
	uint32_t read_num = 0;

	do {
		fp = fopen(filename, "rb");
		if (fp == NULL) {
			EA_LOG_ERROR("get_float_from_bin fopen error !\n");
			rval = EA_FAIL;
			break;
		}

		read_num = fread(buffer, 1, byte_num, fp);
		if (read_num != byte_num) {
			EA_LOG_ERROR("get_float_from_bin fread error !\n");
			rval = EA_FAIL;
			break;
		}

	} while (0);

	if (fp != NULL) {
		fclose(fp);
		fp = NULL;
	}

	return rval;
}

static int init_ssd_post_process(nn_arm_context_t *ctx, ssd_ctx_t *ssd_ctx,
	ea_postproc_detection_config_t *postproc_cfg)
{
	int rval = EA_SUCCESS;
	nnl_ssd_arm_cfg_t *ssd_cfg = (nnl_ssd_arm_cfg_t *)ssd_ctx->arm_cfg;

	// priorbox related
	uint32_t byte_num = 0;
	ea_postproc_tensor_t *priorbox = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(ssd_cfg != NULL);
		EA_R_ASSERT(postproc_cfg != NULL);

		// nn_input_info
		ssd_ctx->nn_input_info.p_in_port_name = NULL;
		ssd_ctx->nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		ssd_ctx->nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		postproc_cfg->p_nn_orig_input_info = &ssd_ctx->nn_input_info;
		postproc_cfg->nn_orig_input_info_num = 1;

		// Inputs
		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, ssd_cfg->output_loc_name, &ssd_ctx->out_loc));
		RVAL_OK(ea_tensor_sync_cache(ssd_ctx->out_loc, EA_VP, EA_CPU));
		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, ssd_cfg->output_conf_name, &ssd_ctx->out_score));
		RVAL_OK(ea_tensor_sync_cache(ssd_ctx->out_score, EA_VP, EA_CPU));
		ssd_ctx->postproc_input.num = ctx->vp_output->out_num;
		ssd_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t) * ssd_ctx->postproc_input.num);
		memset(ssd_ctx->postproc_input.p_tensor, 0, sizeof(ea_postproc_tensor_t) * ssd_ctx->postproc_input.num);
		ssd_ctx->postproc_input.p_tensor[0].p_name = ssd_cfg->output_loc_name;
		ssd_ctx->postproc_input.p_tensor[0].data_format = EA_P_F32;
		ssd_ctx->postproc_input.p_tensor[0].pitch = ea_tensor_pitch(ssd_ctx->out_loc);
		ssd_ctx->postproc_input.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(ssd_ctx->out_loc)[EA_N];
		ssd_ctx->postproc_input.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(ssd_ctx->out_loc)[EA_C];
		ssd_ctx->postproc_input.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(ssd_ctx->out_loc)[EA_H];
		ssd_ctx->postproc_input.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(ssd_ctx->out_loc)[EA_W];
		ssd_ctx->postproc_input.p_tensor[1].p_name = ssd_cfg->output_conf_name;
		ssd_ctx->postproc_input.p_tensor[1].data_format = EA_P_F32;
		ssd_ctx->postproc_input.p_tensor[1].pitch = ea_tensor_pitch(ssd_ctx->out_score);
		ssd_ctx->postproc_input.p_tensor[1].shape[EA_P_N] = ea_tensor_shape(ssd_ctx->out_score)[EA_N];
		ssd_ctx->postproc_input.p_tensor[1].shape[EA_P_C] = ea_tensor_shape(ssd_ctx->out_score)[EA_C];
		ssd_ctx->postproc_input.p_tensor[1].shape[EA_P_H] = ea_tensor_shape(ssd_ctx->out_score)[EA_H];
		ssd_ctx->postproc_input.p_tensor[1].shape[EA_P_W] = ea_tensor_shape(ssd_ctx->out_score)[EA_W];
		postproc_cfg->postp_input = ssd_ctx->postproc_input;

		// Priorbox
		priorbox = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t));
		memset(priorbox, 0, sizeof(ea_postproc_tensor_t));
		if (get_byte_num_from_bin(ssd_cfg->priorbox_path, &byte_num) < 0) {
			EA_LOG_ERROR("get_byte_num from priorbox error!\n");
			rval = EA_FAIL;
			break;
		}

		priorbox->p_buffer = (float *)malloc(byte_num);
		memset(priorbox->p_buffer, 0, byte_num);
		priorbox->p_name = NULL;
		priorbox->data_format = EA_P_F32;
		priorbox->pitch = byte_num;
		priorbox->shape[EA_P_N] = 1;
		priorbox->shape[EA_P_C] = 1;
		priorbox->shape[EA_P_H] = 1;
		priorbox->shape[EA_P_W] = byte_num / sizeof(float);

		if (get_float_from_bin(ssd_cfg->priorbox_path, byte_num, (float *)priorbox->p_buffer) < 0) {
			EA_LOG_ERROR("fail to get_float from priorbox_path[%s] !\n", ssd_cfg->priorbox_path);
			rval = EA_FAIL;
			break;
		}
		postproc_cfg->p_extra_data = priorbox;

		ssd_ctx->postproc_ctx = ea_postp_ssd_init(postproc_cfg);
		RVAL_ASSERT(ssd_ctx->postproc_ctx != NULL);
		ssd_ctx->ssd_result = (ea_postproc_detection_bbox_t *)malloc(
			sizeof(ea_postproc_detection_bbox_t) * MAX_OUT_NUM);
		ctx->result = (detection_result_t *)malloc(sizeof(detection_result_t));
		if (ctx->result == NULL) {
			EA_LOG_ERROR("malloc detection_result failed!");
			rval = EA_FAIL;
			break;
		}
		memset(ctx->result, 0, sizeof(detection_result_t));
		ctx->nn_arm_config = ssd_ctx;
	} while (0);

	if (rval < 0) {
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
		if (priorbox) {
			free(priorbox);
			priorbox = NULL;
		}
		if (ssd_ctx->postproc_ctx != NULL) {
			ea_postp_ssd_deinit(ssd_ctx->postproc_ctx);
			ssd_ctx->postproc_ctx = NULL;
		}
		if (ssd_ctx->ssd_result) {
			free(ssd_ctx->ssd_result);
			ssd_ctx->ssd_result = NULL;
		}

		if (ssd_ctx->postproc_input.p_tensor) {
			free(ssd_ctx->postproc_input.p_tensor);
			ssd_ctx->postproc_input.p_tensor = NULL;
		}
	}

	return rval;
}

static void deinit_ssd_post_process(nn_arm_context_t *ctx, ssd_ctx_t *ssd_ctx)
{
	if (ctx->result) {
		free(ctx->result);
		ctx->result = NULL;
	}
	if (ssd_ctx != NULL) {
		if (ssd_ctx->postproc_ctx != NULL) {
			ea_postp_ssd_deinit(ssd_ctx->postproc_ctx);
			ssd_ctx->postproc_ctx = NULL;
		}
		if (ssd_ctx->ssd_result) {
			free(ssd_ctx->ssd_result);
			ssd_ctx->ssd_result = NULL;
		}
		if (ssd_ctx->postproc_input.p_tensor) {
			free(ssd_ctx->postproc_input.p_tensor);
			ssd_ctx->postproc_input.p_tensor = NULL;
		}
	}
}

#define SCALE_FACTORS_NUM 4
int ssd_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	int scale[SCALE_FACTORS_NUM];
	lua_State *L = NULL;
	int enable_log = 0;
	nnl_ssd_arm_cfg_t *ssd_cfg = NULL;
	ea_postproc_detection_config_t postproc_cfg;
	ssd_ctx_t *ssd_ctx = NULL;
	int log_level;

	do {
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		RVAL_ASSERT(ctx != NULL);
		ssd_ctx = (ssd_ctx_t *)malloc(sizeof(ssd_ctx_t));
		EA_R_ASSERT(ssd_ctx != NULL) ;
		memset(ssd_ctx, 0, sizeof(ssd_ctx_t));

		memset(&postproc_cfg, 0, sizeof(ea_postproc_detection_config_t));
		ssd_cfg = (nnl_ssd_arm_cfg_t *)malloc(sizeof(nnl_ssd_arm_cfg_t));
		EA_R_ASSERT(ssd_cfg != NULL);
		memset(ssd_cfg, 0, sizeof(nnl_ssd_arm_cfg_t));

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

		RVAL_ASSERT(ctx->extra_input != NULL);
		snprintf(ssd_cfg->priorbox_path, MAX_STR_LEN, "%s", ctx->extra_input);

		if (nnl_get_integer(L, "ssd_debug", (int *)&ssd_cfg->debug_en, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "conf_threshold", &(ssd_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if ((ssd_cfg->conf_threshold < EPSILON) || ((ssd_cfg->conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				ssd_cfg->conf_threshold);
			rval = EA_FAIL;
			break;
		}
		postproc_cfg.conf_threshold = ssd_cfg->conf_threshold;

		if (nnl_get_float(L, "nms_threshold", &(ssd_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((ssd_cfg->nms_threshold < EPSILON) || ((ssd_cfg->nms_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("nms_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				ssd_cfg->nms_threshold);
			rval = EA_FAIL;
			break;
		}
		postproc_cfg.nms_threshold = ssd_cfg->nms_threshold;

		if (nnl_get_integer(L, "keep_top_k", (int *)&(ssd_cfg->keep_top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		postproc_cfg.topk = ssd_cfg->keep_top_k;
		if (nnl_get_integer(L, "nms_top_k", (int *)&(ssd_cfg->nms_top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		postproc_cfg.nms_topk = ssd_cfg->nms_top_k;
		if (nnl_get_integer(L, "background_label_id", (int *)&(ssd_cfg->background_label_id), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		postproc_cfg.background_label_id = ssd_cfg->background_label_id;
		if (nnl_get_integer(L, "unnormalized", (int *)&(ssd_cfg->unnormalized), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		postproc_cfg.output_normalize = !(ssd_cfg->unnormalized);

		if (nnl_get_integer(L, "swap_bbox", (int *)&(ssd_cfg->swap_bbox), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "priorbox_format", (int *)&(ssd_cfg->priorbox_coord_type), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ssd_cfg->priorbox_coord_type == 0 && ssd_cfg->swap_bbox == 0) {
			postproc_cfg.box_coord_type = EA_P_BOX_XYXY;
		}
		if (ssd_cfg->priorbox_coord_type == 1 && ssd_cfg->swap_bbox == 0) {
			postproc_cfg.box_coord_type = EA_P_BOX_CXCYWH;
		}
		if (ssd_cfg->priorbox_coord_type == 0 && ssd_cfg->swap_bbox == 1) {
			postproc_cfg.box_coord_type = EA_P_BOX_YXYX;
		}

		if (nnl_get_integer(L, "num_class", (int *)&(ssd_cfg->class_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		postproc_cfg.class_num = ssd_cfg->class_num;
		if (nnl_get_arrary_integer(L, "priorbox_scale_factors", SCALE_FACTORS_NUM,
			scale, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (scale[0] == 0 || scale[1]  == 0 || scale[2] == 0 || scale[3] == 0) {
			ssd_ctx->priorbox_scale_factors.center_x = 0.0f;
			ssd_ctx->priorbox_scale_factors.center_y = 0.0f;
			ssd_ctx->priorbox_scale_factors.w = 0.0f;
			ssd_ctx->priorbox_scale_factors.h = 0.0f;
			EA_LOG_NOTICE("!!! Caffe networks are using implicit priorbox_scale_factors included in pirorbox tensor.\n");
		} else {
			ssd_ctx->priorbox_scale_factors.center_x = (float)1 / scale[0];
			ssd_ctx->priorbox_scale_factors.center_y = (float)1 / scale[1];
			ssd_ctx->priorbox_scale_factors.w = (float)1 / scale[2];
			ssd_ctx->priorbox_scale_factors.h = (float)1 / scale[3];
			EA_LOG_NOTICE("!!! priorbox_scale_factors is valid for TF&ONNX networks.\n");
		}

		if (nnl_get_integer(L, "thread_num", (int *)&(ssd_cfg->thread_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		ssd_ctx->thread_num = ssd_cfg->thread_num;
		if (nnl_get_str(L, "output_loc_name", &(ssd_cfg->output_loc_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "output_score_name", &(ssd_cfg->output_conf_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("ssd postprocess doesn't support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}

		if (ctx->label_count) {
			EA_LOG_NOTICE("model class number: %d, label number:%d\n", ssd_cfg->class_num, ctx->label_count);
			if (ctx->label_count != ssd_cfg->class_num) {
				EA_LOG_ERROR("The label_count: *%d* dose not match the real network: *%d* !!!\n",
							ctx->label_count, ssd_cfg->class_num);
				rval = EA_FAIL;
				break;
			}
		}

		ssd_ctx->arm_cfg = ssd_cfg;
		EA_R_OK(init_ssd_post_process(ctx, ssd_ctx, &postproc_cfg));
	} while (0);

	if (rval < 0) {
		if (ssd_ctx != NULL) {
			deinit_ssd_post_process(ctx, ssd_ctx);
		}
 		if (ssd_cfg) {
			free(ssd_cfg);
			ssd_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
	}
	nnl_deinit(L);

	return rval;
}

void ssd_arm_deinit(nn_arm_context_t *ctx)
{
	ssd_ctx_t *ssd_ctx = NULL;
	if (ctx) {
		ssd_ctx = (ssd_ctx_t *)ctx->nn_arm_config;
		if (ssd_ctx != NULL) {
			deinit_ssd_post_process(ctx, ssd_ctx);
			if (ssd_ctx->arm_cfg) {
				free(ssd_ctx->arm_cfg);
			}

			free(ssd_ctx);
		}
	}
}

static int postprocess_for_ssd(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, ssd_ctx_t *ssd_ctx)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	uint8_t *out_loc_addr = NULL;
	uint8_t *out_score_addr = NULL;
	uint32_t ssd_det_num = 0;
	uint32_t valid_det_count = 0;

	nnl_ssd_arm_cfg_t *ssd_cfg = (nnl_ssd_arm_cfg_t *)ssd_ctx->arm_cfg;
	ssd_result_t *ssd_result = (ssd_result_t *)ctx->result;
	ea_postproc_detection_bbox_t *detection_result = NULL;

	do {
		RVAL_OK(get_tensor_by_name_from_output(vp_output, ssd_cfg->output_loc_name, &ssd_ctx->out_loc));
		RVAL_OK(ea_tensor_sync_cache(ssd_ctx->out_loc, EA_VP, EA_CPU));
		RVAL_OK(get_tensor_by_name_from_output(vp_output, ssd_cfg->output_conf_name, &ssd_ctx->out_score));
		RVAL_OK(ea_tensor_sync_cache(ssd_ctx->out_score, EA_VP, EA_CPU));

		out_loc_addr = (uint8_t *)ea_tensor_data(ssd_ctx->out_loc);
		out_score_addr = (uint8_t *)ea_tensor_data(ssd_ctx->out_score);
		ssd_ctx->postproc_input.p_tensor[0].p_buffer = out_loc_addr;
		ssd_ctx->postproc_input.p_tensor[1].p_buffer = out_score_addr;

		RVAL_OK(ea_postp_ssd(ssd_ctx->postproc_ctx, &ssd_ctx->postproc_input,
			MAX_OUT_NUM, ssd_ctx->thread_num, &ssd_ctx->priorbox_scale_factors, ssd_ctx->ssd_result, &ssd_det_num));

		memset(ssd_result, 0, sizeof(ssd_result_t));

		ssd_result->valid_det_count = 0;
		detection_result = ssd_ctx->ssd_result;

		valid_det_count = 0;
		for (i = 0; i < ssd_det_num; i++) {
			ssd_result->detections[valid_det_count].x_start = detection_result[i].box.x_start;
			ssd_result->detections[valid_det_count].y_start = detection_result[i].box.y_start;
			ssd_result->detections[valid_det_count].x_end = detection_result[i].box.x_end;
			ssd_result->detections[valid_det_count].y_end = detection_result[i].box.y_end;
			ssd_result->detections[valid_det_count].id = detection_result[i].id;
			ssd_result->detections[valid_det_count].score = detection_result[i].score;

			if (labels) {
				snprintf(ssd_result->detections[valid_det_count].label,
					MAX_STR_LEN + 7, "%s", labels[detection_result[i].id].label);
			}
			valid_det_count++;
		}
		ssd_result->valid_det_count = valid_det_count;

	} while(0);

	return rval;
}

int ssd_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	ssd_ctx_t *ssd_ctx = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);
		(void)label_count;
		ssd_ctx = (ssd_ctx_t *)ctx->nn_arm_config;
		EA_R_ASSERT(ssd_ctx != NULL);
		EA_R_OK(postprocess_for_ssd(ctx, vp_output, labels, ssd_ctx));
	} while (0);

	return rval;
}

int ssd_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	do {
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			RVAL_OK(draw_detection_bbox_textbox(ctx, tensor));
		} else {
			RVAL_OK(draw_detection_bbox_textbox(ctx, tensor));

			//This will save detection results to txt file which is set by user in file mode.
			if (ctx->f_result > 0) {
				save_bbox_to_txt((detection_result_t *)ctx->result, ctx->file_path, ctx->f_result);
			}
		}
	} while (0);

	return rval;
}
