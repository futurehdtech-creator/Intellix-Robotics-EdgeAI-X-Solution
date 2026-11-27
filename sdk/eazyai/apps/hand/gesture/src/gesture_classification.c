/*******************************************************************************
 * gesture_classification.c
 *
 * History:
 *    2023/10/19  - [Qiangqiang Zhang] created
 *
 * Copyright (c) 2023 Ambarella International LP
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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <eazyai.h>
#include <math.h>
#include "gesture_classification.h"


EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static void get_max_value(float *array, int array_len, float *max_value, int *max_value_index)
{
	int i = 0;
	float max = 0.0f;
	int index = 0;

	max = array[0];
	for (i = 0; i < array_len; i++) {
		if (array[i] > max) {
			max = array[i];
			index = i;
		}
	}

	*max_value = max;
	*max_value_index = index;
}

static int softmax(float *array, int array_len)
{
	int rval = 0;
	int i = 0;
	double *buf = NULL;
	double sum = 0;

	do {
		buf = (double *)malloc(array_len * sizeof(double));
		RVAL_ASSERT(buf != NULL);
		memset(buf, 0, sizeof(double) * array_len);

		for (i = 0; i < array_len; i++) {
			buf[i] = exp(array[i]);
			sum = sum + buf[i];
		}

		for (i = 0; i < array_len; i++) {
			array[i] = (float)(buf[i] / sum);
		}
	} while (0);

	if (buf) {
		free(buf);
		buf = NULL;
	}

	return rval;
}

int gesture_class_init(gesture_class_ctx_t *gesture_class_ctx)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;

	do {
		RVAL_ASSERT(gesture_class_ctx != NULL);
		EA_LOG_SET_LOCAL(gesture_class_ctx->log_level);
		memset(&net_param, 0 , sizeof(net_param));

		gesture_class_ctx->net = ea_net_new(&net_param);
		RVAL_ASSERT(gesture_class_ctx->net != NULL);

		ea_net_config_input(gesture_class_ctx->net, gesture_class_ctx->input_tensor_name);
		ea_net_config_output(gesture_class_ctx->net, gesture_class_ctx->output_tensor_name);

		RVAL_OK(ea_net_load(gesture_class_ctx->net, EA_NET_LOAD_FILE,
			(void *)gesture_class_ctx->net_name, GESTURE_CLASS_MAX_INPUT_NUM/*max_batch*/));

		gesture_class_ctx->input_tensor = ea_net_input(gesture_class_ctx->net,
			gesture_class_ctx->input_tensor_name);
		gesture_class_ctx->output_tensor = ea_net_output(gesture_class_ctx->net,
			gesture_class_ctx->output_tensor_name);
		EA_LOG_NOTICE("gesture_class network input size: %ldx%ld\n",
			ea_tensor_shape(gesture_class_ctx->input_tensor)[EA_H],
			ea_tensor_shape(gesture_class_ctx->input_tensor)[EA_W]);
	} while (0);

	return rval;
}

void gesture_class_deinit(gesture_class_ctx_t *gesture_class_ctx)
{
	if (gesture_class_ctx) {
		if (gesture_class_ctx->net) {
			ea_net_free(gesture_class_ctx->net);
			gesture_class_ctx->net = NULL;
		}
	}
}

int gesture_class_run(gesture_class_ctx_t *gesture_class_ctx, ea_tensor_t *img_tensor,
	hand_det_result_t *det_result, gesture_class_result_t *gesture_class_result)
{
	int rval = EA_SUCCESS;
	int i = 0;
	int det_num = 0;
	unsigned long step_0 = 0;
	gesture_t result;
	float *output_address = NULL;
	float max_value = 0.0f;
	int max_value_index = 0;
	size_t bgr_shape[EA_DIM];
	ea_roi_t crop_pos[GESTURE_CLASS_MAX_INPUT_NUM];
	ea_tensor_t *input_tensor_array[GESTURE_CLASS_MAX_INPUT_NUM];
	ea_tensor_t *bgr_img_tensor = NULL;
	bbox_result_t *det_bbox = NULL;
	unsigned long s_time = 0;
	unsigned long start_time = 0;
	unsigned long inference_time = 0;
	unsigned long arm_time = 0;

	do {
		RVAL_ASSERT(gesture_class_ctx != NULL);
		RVAL_ASSERT(img_tensor != NULL);
		det_bbox = det_result->detections;
		start_time = ea_gettime_us();

		det_num = det_result->valid_det_count;
		if (det_num > GESTURE_CLASS_MAX_INPUT_NUM) {
			det_num = GESTURE_CLASS_MAX_INPUT_NUM;
			EA_LOG_NOTICE("Set det_num to [%d] for gesture_class_run !\n", GESTURE_CLASS_MAX_INPUT_NUM);
		}

		if (gesture_class_ctx->file_mode) {
			bgr_img_tensor = img_tensor;
		} else {
			bgr_shape[EA_N] = 1;
			bgr_shape[EA_C] = 3;
			bgr_shape[EA_H] = ea_tensor_shape(img_tensor)[EA_H];
			bgr_shape[EA_W] = ea_tensor_shape(img_tensor)[EA_W];
			bgr_img_tensor = ea_tensor_new(EA_U8, bgr_shape, 0);
			RVAL_OK(ea_cvt_color_resize(img_tensor, bgr_img_tensor, EA_COLOR_YUV2BGR_NV12, EA_VP));
		}

		for (i = 0; i < det_num; ++i) {
			crop_pos[i].x = (int)(det_bbox[i].x_start * 
				ea_tensor_shape(bgr_img_tensor)[EA_W]);
			crop_pos[i].y = (int)(det_bbox[i].y_start *
				ea_tensor_shape(bgr_img_tensor)[EA_H]);
			crop_pos[i].w = (int)((det_bbox[i].x_end - det_bbox[i].x_start) *
				ea_tensor_shape(bgr_img_tensor)[EA_W]);
			crop_pos[i].h = (int)((det_bbox[i].y_end - det_bbox[i].y_start) *
				ea_tensor_shape(bgr_img_tensor)[EA_H]);

			input_tensor_array[i] = ea_tensor_new_from_other_sub(gesture_class_ctx->input_tensor, i, i + 1);
		}

		// crop
		RVAL_OK(ea_crop_resize(&bgr_img_tensor, 1, input_tensor_array,
			det_num, crop_pos, EA_TENSOR_COLOR_MODE_BGR, EA_VP));

		s_time = ea_gettime_us();
		RVAL_OK(ea_net_forward(gesture_class_ctx->net, det_num));
		RVAL_OK(ea_tensor_sync_cache(gesture_class_ctx->output_tensor, EA_VP, EA_CPU));
		inference_time = ea_gettime_us() - s_time;

		RVAL_ASSERT(ea_tensor_shape(gesture_class_ctx->output_tensor)[EA_W] == GESTURE_CLASS_NUM);
		step_0 = ea_tensor_shape(gesture_class_ctx->output_tensor)[EA_C] *
			ea_tensor_shape(gesture_class_ctx->output_tensor)[EA_H] *
			ea_tensor_pitch(gesture_class_ctx->output_tensor);

		s_time = ea_gettime_us();
		memset(gesture_class_result, 0, sizeof(gesture_class_result_t));
		for (i = 0; i < det_num; ++i) {
			output_address = (float *)((unsigned long)ea_tensor_data(gesture_class_ctx->output_tensor) + i * step_0);
			RVAL_OK(softmax(output_address, GESTURE_CLASS_NUM));
			get_max_value(output_address, GESTURE_CLASS_NUM, &max_value, &max_value_index);

			EA_LOG_DEBUG("Det_num:%d, gesture_thres:%f, index:%d, score:%f, name:%s\n",
				det_num, gesture_class_ctx->score_threshold,
				max_value_index, max_value, gesture_class_str_list[max_value_index]);

			if (max_value > gesture_class_ctx->score_threshold) {
				result.index = max_value_index;
				result.score = max_value;
				snprintf(result.name, MAX_GESTURE_CLASS_STR_LEN, "%s", gesture_class_str_list[max_value_index]);
			} else {
				result.index = GESTURE_CLASS_UNKNOWN;
				result.score = max_value;
				snprintf(result.name, MAX_GESTURE_CLASS_STR_LEN, "%s", "Unknown");
			}

			memcpy(&gesture_class_result->gesture[i], &result, sizeof(gesture_t));
			gesture_class_result->num ++;
		}
		arm_time = ea_gettime_us() - s_time;

		for (i = 0; i < det_num; ++i) {
			ea_tensor_free(input_tensor_array[i]);
		}
		if (!gesture_class_ctx->file_mode) {
			if (bgr_img_tensor) {
				ea_tensor_free(bgr_img_tensor);
			}
		}

		EA_LOG_DEBUG("Gesture Total time: %ld us, Inference time: %ld us, ARM time: %ld us\n",
				ea_gettime_us() - start_time, inference_time, arm_time);
	} while (0);

	return rval;
}



