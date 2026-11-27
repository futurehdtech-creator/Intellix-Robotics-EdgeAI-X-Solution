/*******************************************************************************
 * mobilenetv2_nv12.c
 *
 * History:
 *  2020/07/30  - [Haopeng Wu] created
 *  2022/08/10  - [Wei Liu] modify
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <eazyai.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#include "nn_lua.h"
#include "nn_arm.h"
#include "nn_arm_show_result.h"
#include "mobilenetv2_nv12.h"

#define MOBILENETV2_NV12_MAX_NAME_LEN		256
#define MOBILENETV2_NV12_MAX_OUT_NUM		1 // top 1

typedef struct mobilenetv2_nv12_det_s {
	int id;
	float score;
	char label[MAX_STR_LEN];
} mobilenetv2_nv12_det_t;

typedef struct mobilenetv2_nv12_result_s {
	mobilenetv2_nv12_det_t detections[MOBILENETV2_NV12_MAX_OUT_NUM];
	int valid_det_count;
} mobilenetv2_nv12_result_local_t;

typedef struct nnl_mobilenetv2_nv12_arm_cfg_s {
	char output_name[MOBILENETV2_NV12_MAX_NAME_LEN];
	mobilenetv2_nv12_result_local_t *mobilenetv2_nv12_result;
} nnl_mobilenetv2_nv12_arm_cfg_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int mobilenetv2_nv12_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	detection_result_t *res = NULL;
	nnl_mobilenetv2_nv12_arm_cfg_t *mobilenetv2_nv12_cfg = NULL;
	mobilenetv2_nv12_result_local_t *mobilenetv2_nv12_result = NULL;
	int log_level = 0;
	int class_num = 0;

	do {
		RVAL_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);

		if (ctx->label_count) {
			class_num = (int) ea_tensor_shape(ctx->vp_output->out[0].out)[EA_W];
			EA_LOG_NOTICE("model class number: %d, label number:%d\n", class_num, ctx->label_count);
			if (ctx->label_count != class_num) {
				EA_LOG_ERROR("The label_count: *%d* dose not match the real network: *%d* !!!\n",
							ctx->label_count, class_num);
				rval = EA_FAIL;
				break;
			}
		}

		mobilenetv2_nv12_cfg = (nnl_mobilenetv2_nv12_arm_cfg_t *)malloc(sizeof(nnl_mobilenetv2_nv12_arm_cfg_t));
		mobilenetv2_nv12_result = (mobilenetv2_nv12_result_local_t *)malloc(sizeof(mobilenetv2_nv12_result_local_t));

		if (mobilenetv2_nv12_cfg == NULL) {
			EA_LOG_ERROR("create mobilenetv2_nv12_cfg failed\n");
			rval = EA_FAIL;
			break;
		}
		memset(mobilenetv2_nv12_cfg, 0, sizeof(nnl_mobilenetv2_nv12_arm_cfg_t));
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

		if (nnl_get_str(L, "mobilenetv2_nv12_out_node", mobilenetv2_nv12_cfg->output_name, enable_log)
			!= NNL_SUCCESS) {
			EA_LOG_ERROR("get mobilenetv2_nv12 out node name failed!\n");
			rval = EA_FAIL;
			break;
		}

		ctx->nn_arm_config = mobilenetv2_nv12_cfg;
		mobilenetv2_nv12_cfg->mobilenetv2_nv12_result = mobilenetv2_nv12_result;
		res = (detection_result_t *)malloc(sizeof(detection_result_t));
		RVAL_ASSERT(res != NULL);
		ctx->result = res;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("mobilenetv2_nv12 postprocess not support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}
	} while(0);

	if (rval < 0) {
		if (mobilenetv2_nv12_result) {
			free(mobilenetv2_nv12_result);
			mobilenetv2_nv12_result = NULL;
		}
		if (mobilenetv2_nv12_cfg) {
			free(mobilenetv2_nv12_cfg);
			mobilenetv2_nv12_cfg = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
		ctx->nn_arm_config = NULL;
	}

	nnl_deinit(L);
	EA_LOG_NOTICE("mobilenetv2_n12 init\n");
	return rval;
}

void mobilenetv2_nv12_arm_deinit(nn_arm_context_t *ctx)
{
	nnl_mobilenetv2_nv12_arm_cfg_t *mobilenetv2_nv12_cfg =
			(nnl_mobilenetv2_nv12_arm_cfg_t *)ctx->nn_arm_config;

	if(ctx) {
		if (mobilenetv2_nv12_cfg->mobilenetv2_nv12_result) {
			free(mobilenetv2_nv12_cfg->mobilenetv2_nv12_result);
			mobilenetv2_nv12_cfg->mobilenetv2_nv12_result = NULL;
		}
		if (mobilenetv2_nv12_cfg) {
			free(mobilenetv2_nv12_cfg);
			mobilenetv2_nv12_cfg = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}

	EA_LOG_NOTICE("mobilenetv2_n12 deinit\n");
}

int mobilenetv2_nv12_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output,
		nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS, class_num = 0;
	int i = 0, k = 0, n = 0;
	float score = 0.0f, *data = NULL;
	nnl_mobilenetv2_nv12_arm_cfg_t *mobilenetv2_nv12_cfg = NULL;
	mobilenetv2_nv12_result_local_t *mobilenetv2_nv12_result = NULL;
	float top_n_score[MOBILENETV2_NV12_MAX_OUT_NUM] = {0.0f};
	int top_n_id[MOBILENETV2_NV12_MAX_OUT_NUM] = {0};
	ea_tensor_t *out_tensor = NULL;
	detection_result_t *res = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		res = (detection_result_t *)ctx->result;
		mobilenetv2_nv12_cfg = (nnl_mobilenetv2_nv12_arm_cfg_t *)ctx->nn_arm_config;
		mobilenetv2_nv12_result = mobilenetv2_nv12_cfg->mobilenetv2_nv12_result;
		RVAL_ASSERT(mobilenetv2_nv12_cfg != NULL);
		RVAL_ASSERT(mobilenetv2_nv12_result != NULL);
		RVAL_OK(get_tensor_by_name_from_output(vp_output,
				mobilenetv2_nv12_cfg->output_name, &out_tensor));
		RVAL_OK(ea_tensor_sync_cache(out_tensor, EA_VP, EA_CPU));
		class_num = ea_tensor_shape(out_tensor)[3];
		data = (float *)ea_tensor_data(out_tensor);

		for (i = 0; i < MOBILENETV2_NV12_MAX_OUT_NUM; i++) {
			top_n_score[i] = 0.0f;
		}
		for (i = 0; i < MOBILENETV2_NV12_MAX_OUT_NUM; i++) {
			top_n_id[i] = -1;
		}

		EA_LOG_NOTICE("class num: %d\n", class_num);
		for (i = 0; i < class_num; i++) {
			score = data[i];
			for (k = 0; k < MOBILENETV2_NV12_MAX_OUT_NUM; k++) {
				if (top_n_score[k] < score) {
					for (n = MOBILENETV2_NV12_MAX_OUT_NUM - 1; n > k; n--) {
						top_n_score[n] = top_n_score[n - 1];
						top_n_id[n] = top_n_id[n - 1];
					}
					top_n_score[k] = score;
					top_n_id[k] = i;
					break;
				}
			}
		}

		mobilenetv2_nv12_result->valid_det_count = 0;
		for (i = 0; i < MOBILENETV2_NV12_MAX_OUT_NUM; i++) {
			if (top_n_id[i] >= 0 && top_n_id[i] < label_count) {
				mobilenetv2_nv12_result->detections[mobilenetv2_nv12_result->valid_det_count].score = top_n_score[i];
				memset(mobilenetv2_nv12_result->detections[mobilenetv2_nv12_result->valid_det_count].label, \
					0, sizeof(mobilenetv2_nv12_result->detections[mobilenetv2_nv12_result->valid_det_count].label));
				if (labels != NULL) {
					RVAL_ASSERT(top_n_id[i] < label_count);
					snprintf(mobilenetv2_nv12_result->detections[mobilenetv2_nv12_result->valid_det_count].label, \
						sizeof(mobilenetv2_nv12_result->detections[mobilenetv2_nv12_result->valid_det_count].label), \
						"%s", labels[top_n_id[i]].label);
				}
				mobilenetv2_nv12_result->detections[mobilenetv2_nv12_result->valid_det_count].id = top_n_id[i];
				mobilenetv2_nv12_result->valid_det_count++;
			}
		}

		res->valid_det_count = 0;
		for (i = 0; i < mobilenetv2_nv12_result->valid_det_count; i++) {
			if (strstr(mobilenetv2_nv12_result->detections[i].label, "invalid") == NULL) {
				snprintf(res->detections[res->valid_det_count].label,
					MAX_STR_LEN, "%.3f %s", mobilenetv2_nv12_result->detections[i].score,
					mobilenetv2_nv12_result->detections[i].label);
				res->detections[res->valid_det_count].id =
					mobilenetv2_nv12_result->detections[i].id;
				res->detections[res->valid_det_count].score =
					mobilenetv2_nv12_result->detections[i].score;
				res->detections[res->valid_det_count].x_start = 0.05;
				res->detections[res->valid_det_count].y_start = 0.2;
				res->detections[res->valid_det_count].x_end = 0.35;
				res->detections[res->valid_det_count].y_end = 0.3;
				res->valid_det_count++;
				if (res->valid_det_count >= MOBILENETV2_NV12_MAX_OUT_NUM) {
					break;
				}
			}
		}
	} while(0);

	return rval;
}

int mobilenetv2_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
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
