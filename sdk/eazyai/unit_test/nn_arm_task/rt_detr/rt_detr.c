/*******************************************************************************
 * rt_detr.c
 *
 * History:
 *  2024/08/08  - [Sikun Liu] created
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
#include "rt_detr.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

typedef struct nnl_rt_detr_arm_cfg_s {
	int batch;
	int channel;
	int height;
	int width;

	float conf_threshold;
	char class_output_name[MAX_STR_LEN];
	char box_position_output_name[MAX_STR_LEN];
} nnl_rt_detr_arm_cfg_t;

typedef struct rt_detr_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_postproc_input_map_t *postp_input_map;
	ea_tensor_t *output_tensor_class;
	ea_tensor_t *output_tensor_box;
	void *rt_detr_postproc_ctx;
	nnl_rt_detr_arm_cfg_t *arm_cfg;
	ea_postproc_detection_bbox_t *bbox;
	ea_postproc_nn_input_info_t nn_input_info;
} rt_detr_ctx_t;

static int get_rt_detr_postp_input_tensor_idx(ea_postproc_input_map_t *postp_input_map,
	ea_postproc_rt_detr_input_type_t input_type, uint32_t *input_index)
{
	int rval = EA_SUCCESS;
	int i = 0, find_flag = 0;

	do {
		for (i = 0; i < EA_P_RT_DETR_INPUT_NUM; i++) {
			if (input_type == postp_input_map[i].type) {
				*input_index = postp_input_map[i].index;
				find_flag = 1;
				break;
			}
		}

		if (find_flag == 0) {
			EA_LOG_ERROR("Unknown input_type in rt_detr !\n");
		}
	} while (0);

	return rval;
}

static int init_rt_detr_post_process(nn_arm_context_t *ctx, rt_detr_ctx_t *rt_detr_ctx,
	ea_postproc_detection_config_t *postproc_cfg)
{
	int rval = EA_SUCCESS;
	nnl_rt_detr_arm_cfg_t *rt_detr_cfg = rt_detr_ctx->arm_cfg;
	ea_postproc_input_map_t *postp_input_map = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(rt_detr_cfg != NULL);
		EA_R_ASSERT(postproc_cfg != NULL);
		postp_input_map = rt_detr_ctx->postp_input_map;
		EA_R_ASSERT(postp_input_map != NULL);

		memset(&rt_detr_ctx->nn_input_info, 0, sizeof(ea_postproc_nn_input_info_t));
		rt_detr_ctx->nn_input_info.p_in_port_name = rt_detr_cfg->class_output_name;
		rt_detr_ctx->nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		rt_detr_ctx->nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];

		postproc_cfg->p_nn_orig_input_info = &rt_detr_ctx->nn_input_info;
		postproc_cfg->nn_orig_input_info_num = 1;

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, rt_detr_cfg->class_output_name, &rt_detr_ctx->output_tensor_class));
		postp_input_map[0].type = EA_P_RT_DETR_INPUT_CLASS;  // From libpostprocess
		postp_input_map[0].index = EA_P_RT_DETR_INPUT_CLASS; // Users can customize it
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[0].index].p_name = rt_detr_cfg->class_output_name;
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[0].index].data_format = EA_P_F32;
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[0].index].pitch = ea_tensor_pitch(rt_detr_ctx->output_tensor_class);
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[0].index].shape[EA_P_N] = ea_tensor_shape(rt_detr_ctx->output_tensor_class)[EA_N];
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[0].index].shape[EA_P_C] = ea_tensor_shape(rt_detr_ctx->output_tensor_class)[EA_C];
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[0].index].shape[EA_P_H] = ea_tensor_shape(rt_detr_ctx->output_tensor_class)[EA_H];
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[0].index].shape[EA_P_W] = ea_tensor_shape(rt_detr_ctx->output_tensor_class)[EA_W];

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, rt_detr_cfg->box_position_output_name, &rt_detr_ctx->output_tensor_box));
		postp_input_map[1].type = EA_P_RT_DETR_INPUT_BOX;  // From libpostprocess
		postp_input_map[1].index = EA_P_RT_DETR_INPUT_BOX; // Users can customize it
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[1].index].p_name = rt_detr_cfg->box_position_output_name;
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[1].index].data_format = EA_P_F32;
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[1].index].pitch = ea_tensor_pitch(rt_detr_ctx->output_tensor_box);
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[1].index].shape[EA_P_N] = ea_tensor_shape(rt_detr_ctx->output_tensor_box)[EA_N];
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[1].index].shape[EA_P_C] = ea_tensor_shape(rt_detr_ctx->output_tensor_box)[EA_C];
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[1].index].shape[EA_P_H] = ea_tensor_shape(rt_detr_ctx->output_tensor_box)[EA_H];
		rt_detr_ctx->postproc_input.p_tensor[postp_input_map[1].index].shape[EA_P_W] = ea_tensor_shape(rt_detr_ctx->output_tensor_box)[EA_W];
		postproc_cfg->postp_input = rt_detr_ctx->postproc_input;
		rt_detr_ctx->rt_detr_postproc_ctx = ea_postp_rt_detr_init(postproc_cfg, postp_input_map);
		RVAL_ASSERT(rt_detr_ctx->rt_detr_postproc_ctx != NULL);
	} while (0);

	return rval;
}

int rt_detr_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	rt_detr_result_t *res = NULL;
	int log_level = 0;
	nnl_rt_detr_arm_cfg_t *rt_detr_cfg = NULL;
	rt_detr_ctx_t *rt_detr_ctx = NULL;
	int class_num = 0;

	do {
		RVAL_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);

		rt_detr_cfg = (nnl_rt_detr_arm_cfg_t *)malloc(sizeof(nnl_rt_detr_arm_cfg_t));
		if (rt_detr_cfg == NULL) {
			EA_LOG_ERROR("create rt_detr_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		rt_detr_ctx = (rt_detr_ctx_t *)malloc(sizeof(rt_detr_ctx_t));
		if (rt_detr_ctx == NULL) {
			EA_LOG_ERROR("create rt_detr_ctx failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(rt_detr_ctx, 0, sizeof(rt_detr_ctx_t));
		rt_detr_ctx->arm_cfg = rt_detr_cfg;
		ctx->nn_arm_config = rt_detr_ctx;

		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua_file param is NULL!\n");
			rval = EA_FAIL;
			break;
		}
		res = (rt_detr_result_t *)malloc(sizeof(rt_detr_result_t));
		RVAL_ASSERT(res != NULL);
		ctx->result = res;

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

		if (nnl_get_float(L, "conf_threshold", &(rt_detr_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((rt_detr_cfg->conf_threshold < EPSILON) || ((rt_detr_cfg->conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				rt_detr_cfg->conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "class_output_name", &(rt_detr_cfg->class_output_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "box_position_output_name", &(rt_detr_cfg->box_position_output_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		ea_postproc_detection_config_t rt_detr_postproc_cfg;
		memset(&rt_detr_postproc_cfg, 0, sizeof(ea_postproc_detection_config_t));
		rt_detr_postproc_cfg.conf_threshold = rt_detr_cfg->conf_threshold;

		rt_detr_ctx->postp_input_map = (ea_postproc_input_map_t *)malloc(sizeof(ea_postproc_input_map_t) * EA_P_RT_DETR_INPUT_NUM);
		EA_R_ASSERT(rt_detr_ctx->postp_input_map != NULL);
		memset(rt_detr_ctx->postp_input_map, 0, sizeof(ea_postproc_input_map_t) * EA_P_RT_DETR_INPUT_NUM);
		rt_detr_ctx->postproc_input.num = EA_P_RT_DETR_INPUT_NUM;
		rt_detr_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t) * EA_P_RT_DETR_INPUT_NUM);
		EA_R_ASSERT(rt_detr_ctx->postproc_input.p_tensor != NULL);
		memset(rt_detr_ctx->postproc_input.p_tensor, 0, sizeof(ea_postproc_tensor_t) * EA_P_RT_DETR_INPUT_NUM);

		EA_R_OK(init_rt_detr_post_process(ctx, rt_detr_ctx, &rt_detr_postproc_cfg));

		rt_detr_ctx->bbox = (ea_postproc_detection_bbox_t *)malloc(MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
		memset(rt_detr_ctx->bbox, 0, MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));

		ctx->nn_arm_config = rt_detr_ctx;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("rt_detr postprocess not support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}

		if (ctx->label_count) {
			class_num = (int)ea_tensor_shape(rt_detr_ctx->output_tensor_class)[EA_W];
			EA_LOG_NOTICE("model class number: %d, label number:%d\n", class_num, ctx->label_count);
			if (ctx->label_count != class_num) {
				EA_LOG_ERROR("The label_count: *%d* dose not match the real network: *%d* !!!\n",
							ctx->label_count, class_num);
				rval = EA_FAIL;
				break;
			}
		}

	} while (0);
	if (rval < 0) {
		if (rt_detr_ctx != NULL) {
			if (rt_detr_ctx->rt_detr_postproc_ctx) {
				ea_postp_rt_detr_deinit(rt_detr_ctx->rt_detr_postproc_ctx);
				rt_detr_ctx->rt_detr_postproc_ctx = NULL;
			}
			if (rt_detr_ctx->postproc_input.p_tensor) {
				free(rt_detr_ctx->postproc_input.p_tensor);
				rt_detr_ctx->postproc_input.p_tensor = NULL;
			}
			if (rt_detr_ctx->postp_input_map) {
				free(rt_detr_ctx->postp_input_map);
				rt_detr_ctx->postp_input_map = NULL;
			}
			if (rt_detr_ctx->bbox) {
				free(rt_detr_ctx->bbox);
				rt_detr_ctx->bbox = NULL;
			}
			if (rt_detr_ctx->arm_cfg) {
				free(rt_detr_ctx->arm_cfg);
				rt_detr_ctx->arm_cfg = NULL;
			}
			free(rt_detr_ctx);
			rt_detr_ctx = NULL;
			ctx->nn_arm_config = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}
	nnl_deinit(L);

	return rval;
}

void rt_detr_arm_deinit(nn_arm_context_t *ctx)
{
	rt_detr_ctx_t *rt_detr_ctx = NULL;
	if (ctx) {
		rt_detr_ctx = (rt_detr_ctx_t *)ctx->nn_arm_config;
		if (rt_detr_ctx != NULL) {
			if (rt_detr_ctx->rt_detr_postproc_ctx) {
				ea_postp_rt_detr_deinit(rt_detr_ctx->rt_detr_postproc_ctx);
				rt_detr_ctx->rt_detr_postproc_ctx = NULL;
			}
			if (rt_detr_ctx->postproc_input.p_tensor) {
				free(rt_detr_ctx->postproc_input.p_tensor);
				rt_detr_ctx->postproc_input.p_tensor = NULL;
			}
			if (rt_detr_ctx->postp_input_map) {
				free(rt_detr_ctx->postp_input_map);
				rt_detr_ctx->postp_input_map = NULL;
			}
			if (rt_detr_ctx->bbox) {
				free(rt_detr_ctx->bbox);
				rt_detr_ctx->bbox = NULL;
			}
			if (rt_detr_ctx->arm_cfg) {
				free(rt_detr_ctx->arm_cfg);
				rt_detr_ctx->arm_cfg = NULL;
			}
			free(rt_detr_ctx);
			rt_detr_ctx = NULL;
			ctx->nn_arm_config = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}

	EA_LOG_NOTICE("rt_detr_arm_deinit\n");
}

static int postprocess_for_rt_detr(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count, rt_detr_ctx_t *rt_detr_ctx)
{
	int rval = 0;
	int i = 0;
	int valid_box_num = 0;
	unsigned int input_index = 0;
	uint8_t *output_addr = NULL;
	nnl_rt_detr_arm_cfg_t *rt_detr_cfg = (nnl_rt_detr_arm_cfg_t *)rt_detr_ctx->arm_cfg;
	rt_detr_result_t *rt_detr_result = (rt_detr_result_t *)ctx->result;
	ea_postproc_input_map_t *postp_input_map = NULL;

	do {
		postp_input_map = rt_detr_ctx->postp_input_map;
		EA_R_ASSERT(postp_input_map != NULL);
		RVAL_OK(get_tensor_by_name_from_output(vp_output, rt_detr_cfg->class_output_name, &rt_detr_ctx->output_tensor_class));
		ea_tensor_sync_cache(rt_detr_ctx->output_tensor_class, EA_VP, EA_CPU);
		output_addr = (uint8_t *)ea_tensor_data(rt_detr_ctx->output_tensor_class);
		EA_R_OK(get_rt_detr_postp_input_tensor_idx(postp_input_map, EA_P_RT_DETR_INPUT_CLASS, &input_index));
		rt_detr_ctx->postproc_input.p_tensor[input_index].p_buffer = output_addr;

		RVAL_OK(get_tensor_by_name_from_output(vp_output, rt_detr_cfg->box_position_output_name, &rt_detr_ctx->output_tensor_box));
		ea_tensor_sync_cache(rt_detr_ctx->output_tensor_box, EA_VP, EA_CPU);
		output_addr = (uint8_t *)ea_tensor_data(rt_detr_ctx->output_tensor_box);
		EA_R_OK(get_rt_detr_postp_input_tensor_idx(postp_input_map, EA_P_RT_DETR_INPUT_BOX, &input_index));
		rt_detr_ctx->postproc_input.p_tensor[input_index].p_buffer = output_addr;

		(void)label_count;//unused

		RVAL_OK(ea_postp_rt_detr(rt_detr_ctx->rt_detr_postproc_ctx, &rt_detr_ctx->postproc_input, MAX_OUT_NUM, rt_detr_ctx->bbox, &valid_box_num));

		// get rt_detr_result
		memset(rt_detr_result, 0, sizeof(rt_detr_result_t));
		rt_detr_result->valid_det_count = 0;

		for (i = 0; i < valid_box_num; i++) {
			rt_detr_result->detections[i].id = rt_detr_ctx->bbox[i].id;// class_id
			rt_detr_result->detections[i].x_start = rt_detr_ctx->bbox[i].box.x_start;
			rt_detr_result->detections[i].y_start = rt_detr_ctx->bbox[i].box.y_start;
			rt_detr_result->detections[i].x_end = rt_detr_ctx->bbox[i].box.x_end;
			rt_detr_result->detections[i].y_end = rt_detr_ctx->bbox[i].box.y_end;
			rt_detr_result->detections[i].score = rt_detr_ctx->bbox[i].score; // score
			if (labels) {  // compatible without label_file
				snprintf(rt_detr_result->detections[i].label, MAX_STR_LEN, "%s", labels[rt_detr_ctx->bbox[i].id].label);
			}
		}
		rt_detr_result->valid_det_count = valid_box_num;
	} while (0);

	return rval;
}

int rt_detr_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	rt_detr_ctx_t *rt_detr_ctx = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);
		(void)label_count;
		rt_detr_ctx = (rt_detr_ctx_t *)ctx->nn_arm_config;
		EA_R_ASSERT(rt_detr_ctx != NULL);
		EA_R_OK(postprocess_for_rt_detr(ctx, vp_output, labels, label_count, rt_detr_ctx));
	} while (0);

	return rval;
}

int rt_detr_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	do {
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			RVAL_OK(draw_detection_bbox_textbox(ctx, tensor));
		} else {
			RVAL_OK(draw_detection_bbox_textbox(ctx, tensor));

			//This will save detection results to txt file which is set by user in file mode.
			if (ctx->f_result > 0) {
				save_bbox_to_txt((rt_detr_result_t *)ctx->result, ctx->file_path, ctx->f_result);
			}

		}
	} while (0);

	return rval;
}