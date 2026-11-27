/*******************************************************************************
 * ea_yolo_world_inf.c
 *
 * History:
 *  2024/07/09  - [Haopeng Wu] created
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


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <eazyai.h>
#include <eazyai_inf.h>

#define EA_YOLO_WORLD_BBOXES_SCORES_LOCAL_NUMBER	(4)

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

ea_yolo_world_t *ea_yolo_world_init(const ea_yolo_world_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;
	ea_yolo_world_t *ctx = NULL;
	ea_tensor_t *text_feature_in_tensor = NULL;
	ea_tensor_t *image_in_tensor = NULL;
	ea_tensor_t *boxes_scores_out_tensor = NULL;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);
		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_yolo_world_t *)malloc(sizeof(ea_yolo_world_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_yolo_world_t));
		ctx->text_feature_port_info = (ea_yolo_world_port_msg_t *)malloc(sizeof(ea_yolo_world_port_msg_t));
		EA_R_ASSERT(ctx->text_feature_port_info != NULL);
		memset(ctx->text_feature_port_info, 0, sizeof(ea_yolo_world_port_msg_t));
		ctx->image_port_info = (ea_yolo_world_port_msg_t *)malloc(sizeof(ea_yolo_world_port_msg_t));
		EA_R_ASSERT(ctx->image_port_info != NULL);
		memset(ctx->image_port_info, 0, sizeof(ea_yolo_world_port_msg_t));
		ctx->boxes_scores_port_info = (ea_yolo_world_port_msg_t *)malloc(sizeof(ea_yolo_world_port_msg_t));
		EA_R_ASSERT(ctx->boxes_scores_port_info != NULL);
		memset(ctx->boxes_scores_port_info, 0, sizeof(ea_yolo_world_port_msg_t));
		memset(&net_param, 0, sizeof(net_param));

		if (ea_env_arch() == EA_ENV_ARCH_N1) {
			if (params->nvp_affinity) {
				EA_LOG_NOTICE("The following are the specified states of NVPs:\n\t\tNVP0[%s], NVP1[%s], NVP2[%s], NVP3[%s], NVP4[%s], NVP5[%s]\n",
					(params->nvp_affinity & (0x1) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x2) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x4) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x8) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x10) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x20) ? "Enable": "Disable"));
			} else {
				EA_LOG_NOTICE("NVPs will be randomly activated based on actual status\n");
			}
		}
		net_param.nvp_affinity = params->nvp_affinity;
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
		ctx->label_num = params->label_num;
		ctx->top_k = params->top_k;
		ctx->conf_threshold = params->conf_threshold;
		ctx->nms_threshold = params->nms_threshold;

		ctx->net = ea_net_new(&net_param);
		RVAL_ASSERT(ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(ctx->net)->verbose_print = 1;
		}

		RVAL_OK(ea_net_config_input(ctx->net, params->text_feature_in_name));
		RVAL_OK(ea_net_config_input(ctx->net, params->image_in_name));
		RVAL_OK(ea_net_config_output(ctx->net, params->boxes_scores_out_name));

		RVAL_OK(ea_net_load(ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, params->max_batch_num));
		text_feature_in_tensor = ea_net_input(ctx->net, params->text_feature_in_name);
		EA_R_ASSERT(text_feature_in_tensor != NULL);
		image_in_tensor = ea_net_input(ctx->net, params->image_in_name);
		EA_R_ASSERT(image_in_tensor != NULL);

		snprintf(ctx->text_feature_port_info->name, 128, "%s", params->text_feature_in_name);
		ctx->text_feature_port_info->dtype = ea_tensor_dtype(text_feature_in_tensor);
		ctx->text_feature_port_info->data_format.sign = ea_tensor_data_format(text_feature_in_tensor)->sign;
		ctx->text_feature_port_info->data_format.datasize = ea_tensor_data_format(text_feature_in_tensor)->datasize;
		ctx->text_feature_port_info->data_format.exp_offset = ea_tensor_data_format(text_feature_in_tensor)->exp_offset;
		ctx->text_feature_port_info->data_format.exp_bits = ea_tensor_data_format(text_feature_in_tensor)->exp_bits;
		ctx->text_feature_port_info->shape[EA_N] = ea_tensor_shape(text_feature_in_tensor)[EA_N];
		ctx->text_feature_port_info->shape[EA_C] = ea_tensor_shape(text_feature_in_tensor)[EA_C];
		ctx->text_feature_port_info->shape[EA_H] = ea_tensor_shape(text_feature_in_tensor)[EA_H];
		ctx->text_feature_port_info->shape[EA_W] = ea_tensor_shape(text_feature_in_tensor)[EA_W];
		ctx->text_feature_port_info->pitch = ea_tensor_pitch(text_feature_in_tensor);

		snprintf(ctx->image_port_info->name, 128, "%s", params->image_in_name);
		ctx->image_port_info->dtype = ea_tensor_dtype(image_in_tensor);
		ctx->image_port_info->data_format.sign = ea_tensor_data_format(image_in_tensor)->sign;
		ctx->image_port_info->data_format.datasize = ea_tensor_data_format(image_in_tensor)->datasize;
		ctx->image_port_info->data_format.exp_offset = ea_tensor_data_format(image_in_tensor)->exp_offset;
		ctx->image_port_info->data_format.exp_bits = ea_tensor_data_format(image_in_tensor)->exp_bits;
		ctx->image_port_info->shape[EA_N] = ea_tensor_shape(image_in_tensor)[EA_N];
		ctx->image_port_info->shape[EA_C] = ea_tensor_shape(image_in_tensor)[EA_C];
		ctx->image_port_info->shape[EA_H] = ea_tensor_shape(image_in_tensor)[EA_H];
		ctx->image_port_info->shape[EA_W] = ea_tensor_shape(image_in_tensor)[EA_W];
		ctx->image_port_info->pitch = ea_tensor_pitch(image_in_tensor);

		EA_LOG_DEBUG("network input:\n");
		EA_LOG_DEBUG("\t%s\n", ctx->text_feature_port_info->name);
		EA_LOG_DEBUG("\t%s\n", ctx->image_port_info->name);

		boxes_scores_out_tensor = ea_net_output(ctx->net, params->boxes_scores_out_name);
		EA_R_ASSERT(boxes_scores_out_tensor != NULL);

		snprintf(ctx->boxes_scores_port_info->name, 128, "%s", params->boxes_scores_out_name);
		ctx->boxes_scores_port_info->dtype = ea_tensor_dtype(boxes_scores_out_tensor);
		ctx->boxes_scores_port_info->data_format.sign = ea_tensor_data_format(boxes_scores_out_tensor)->sign;
		ctx->boxes_scores_port_info->data_format.datasize = ea_tensor_data_format(boxes_scores_out_tensor)->datasize;
		ctx->boxes_scores_port_info->data_format.exp_offset = ea_tensor_data_format(boxes_scores_out_tensor)->exp_offset;
		ctx->boxes_scores_port_info->data_format.exp_bits = ea_tensor_data_format(boxes_scores_out_tensor)->exp_bits;
		ctx->boxes_scores_port_info->shape[EA_N] = ea_tensor_shape(boxes_scores_out_tensor)[EA_N];
		ctx->boxes_scores_port_info->shape[EA_C] = ea_tensor_shape(boxes_scores_out_tensor)[EA_C];
		ctx->boxes_scores_port_info->shape[EA_H] = ea_tensor_shape(boxes_scores_out_tensor)[EA_H];
		ctx->boxes_scores_port_info->shape[EA_W] = ea_tensor_shape(boxes_scores_out_tensor)[EA_W];
		ctx->boxes_scores_port_info->pitch = ea_tensor_pitch(boxes_scores_out_tensor);

		EA_R_ASSERT(ctx->label_num == (int)ea_tensor_shape(boxes_scores_out_tensor)[EA_W] - EA_YOLO_WORLD_BBOXES_SCORES_LOCAL_NUMBER);

		EA_LOG_DEBUG("network output:\n");
		EA_LOG_DEBUG("\t%s\n", ctx->boxes_scores_port_info->name);
	} while (0);

	if (rval < 0) {
		if (ctx) {
			if (ctx->net != NULL) {
				ea_net_free(ctx->net);
				ctx->net = NULL;
			}
			if (ctx->text_feature_port_info != NULL) {
				free(ctx->text_feature_port_info);
				ctx->text_feature_port_info = NULL;
			}
			if (ctx->image_port_info != NULL) {
				free(ctx->image_port_info);
				ctx->image_port_info = NULL;
			}
			if (ctx->boxes_scores_port_info != NULL) {
				free(ctx->boxes_scores_port_info);
				ctx->boxes_scores_port_info = NULL;
			}
			free(ctx);
			ctx = NULL;
		}
	}
	EA_LOG_NOTICE("ea_yolo_world_init\n");

	return ctx;
}

static int get_max_score(__fp16 *score_array, int array_size,
	float *max_score, int *max_score_index)
{
	int rval = 0;
	int i = 0, index = 0;
	float largest = 0.0f;

	do {
		EA_R_ASSERT(score_array != NULL);
		EA_R_ASSERT(array_size > 0);

		index = 0;
		largest = score_array[0];
		for (i = 1; i < array_size; i ++) {
			if (largest < score_array[i]) {
				largest = score_array[i];
				index = i;
			}
		}

		*max_score = largest;
		*max_score_index = index;
	} while (0);

	return rval;
}

static int ea_yolo_world_postprocess(ea_yolo_world_det_result_t *det_result, ea_yolo_world_port_msg_t *image_port_info, ea_tensor_t *boxes_scores_output,
	float conf_threshold, float nms_threshold, int top_k)
{
	int rval = 0;
	int class_num;
	int box_num;
	int valid_box_num = 0;
	float *x1y1x2y2score = NULL;
	float *valid_x1y1x2y2score = NULL;
	int *index_array = NULL;
	int *valid_index = NULL;
	float max_score = 0.0f;
	int max_score_index = 0;
	int num;
	int i;
	uint64_t output_bboxes_scores_pitch = 0;
	uint8_t *output_bboxes_scores_addr = NULL;
	__fp16 *float_line_addr = NULL;

	do {
		box_num = (int)ea_tensor_shape(boxes_scores_output)[EA_H];
		class_num = (int)ea_tensor_shape(boxes_scores_output)[EA_W] - EA_YOLO_WORLD_BBOXES_SCORES_LOCAL_NUMBER;

		// x1, y1, x2, y2, score
		x1y1x2y2score = NULL;
		x1y1x2y2score = (float *)malloc(box_num * sizeof(float) * 5);
		RVAL_ASSERT(x1y1x2y2score != NULL);
		memset(x1y1x2y2score, 0, box_num * sizeof(float) * 5);
		// max_score_index, box_index in all_bbox
		index_array = (int *)malloc(box_num * sizeof(int) * 2);
		RVAL_ASSERT(index_array != NULL);
		memset(index_array, 0, box_num * sizeof(int) * 2);

		// the result after EA_NMS
		valid_x1y1x2y2score = (float *)malloc(top_k * sizeof(float) * 5);
		RVAL_ASSERT(valid_x1y1x2y2score != NULL);
		memset(valid_x1y1x2y2score, 0, top_k * sizeof(float) * 5);

		valid_index = (int *)malloc(top_k * sizeof(int) * 2);
		RVAL_ASSERT(valid_index != NULL);
		memset(valid_index, 0, top_k * sizeof(int) * 2);

		RVAL_OK(ea_tensor_sync_cache(boxes_scores_output, EA_VP, EA_CPU));
		output_bboxes_scores_addr = (uint8_t *)ea_tensor_data(boxes_scores_output);
		output_bboxes_scores_pitch = ea_tensor_pitch(boxes_scores_output);
		num = 0;
		memset(x1y1x2y2score, 0, box_num * sizeof(float) * 5);
		memset(index_array, 0, box_num * sizeof(int) * 2);
		for (i = 0; i < box_num; i++) {
			RVAL_OK(get_max_score((__fp16 *)(output_bboxes_scores_addr + output_bboxes_scores_pitch * i) + EA_YOLO_WORLD_BBOXES_SCORES_LOCAL_NUMBER,
				class_num, &max_score, &max_score_index));
			if (max_score > conf_threshold) {
				float_line_addr = (__fp16 *)(output_bboxes_scores_addr + output_bboxes_scores_pitch * i);
				//x start
				x1y1x2y2score[num * 5 + 0] = *(float_line_addr + 0);
				//y start
				x1y1x2y2score[num * 5 + 1] = *(float_line_addr + 1);
				//x end
				x1y1x2y2score[num * 5 + 2] = *(float_line_addr + 2);
				//y end
				x1y1x2y2score[num * 5 + 3] = *(float_line_addr + 3);
				x1y1x2y2score[num * 5 + 4] = max_score;
				index_array[num * 2 + 0] = max_score_index;
				index_array[num * 2 + 1] = i;
				num ++;
			}
		}

		// NMS
		memset(valid_x1y1x2y2score, 0, top_k * sizeof(float) * 5);
		memset(valid_index, 0, top_k * sizeof(int) * 2);
		EA_R_OK(ea_nms(x1y1x2y2score, index_array, sizeof(int) * 2, num,
			nms_threshold, 0/*use_iou_min*/, top_k,
			valid_x1y1x2y2score, valid_index, &valid_box_num));
		EA_LOG_DEBUG("valid_box_num:%d, threshold:%f, nms_threshold:%f, top_k:%d, class_num:%d \n",
			valid_box_num, conf_threshold, nms_threshold, top_k, class_num);

		memset(det_result->detections, 0, EA_YOLO_WORLD_MAX_OUT_NUM * sizeof(ea_yolo_world_bbox_result_t));
		det_result->valid_det_count = EA_MIN(valid_box_num, EA_YOLO_WORLD_MAX_OUT_NUM);
		for (i = 0; i < det_result->valid_det_count; i++) {
			det_result->detections[i].id = valid_index[i * 2 + 0];
			det_result->detections[i].x_start = valid_x1y1x2y2score[i * 5 + 0] / image_port_info->shape[EA_W];
			det_result->detections[i].y_start = valid_x1y1x2y2score[i * 5 + 1] / image_port_info->shape[EA_H];
			det_result->detections[i].x_end = valid_x1y1x2y2score[i * 5 + 2] / image_port_info->shape[EA_W];
			det_result->detections[i].y_end = valid_x1y1x2y2score[i * 5 + 3] / image_port_info->shape[EA_H];
			det_result->detections[i].score = valid_x1y1x2y2score[i * 5 + 4];
			EA_LOG_DEBUG("bbox_index:%d, valid_det_count:%d, id:%d, x1:%f, y1:%f, x2:%f, y2:%f, score:%f\n",
				valid_index[i * 2 + 1], det_result->valid_det_count, det_result->detections[i].id,
				det_result->detections[i].x_start, det_result->detections[i].y_start,
				det_result->detections[i].x_end, det_result->detections[i].y_end,
				det_result->detections[i].score);
		}
	} while (0);

	if (valid_index) {
		free(valid_index);
		valid_index = NULL;
	}
	if (valid_x1y1x2y2score) {
		free(valid_x1y1x2y2score);
		valid_x1y1x2y2score = NULL;
	}
	if (index_array) {
		free(index_array);
		index_array = NULL;
	}
	if (x1y1x2y2score) {
		free(x1y1x2y2score);
		x1y1x2y2score = NULL;
	}

	return rval;
}

int ea_yolo_world_inf(ea_yolo_world_t *ctx, ea_yolo_world_port_t *text_feature_input, ea_yolo_world_port_t *image_input,
	ea_yolo_world_det_result_t *det_result, uint32_t batch_num)
{
	int rval = 0;
	ea_tensor_t *boxes_scores_out_tensor;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(text_feature_input != NULL);
		RVAL_ASSERT(image_input != NULL);

		RVAL_OK(ea_net_update_input(ctx->net, text_feature_input->port_name, text_feature_input->port));
		RVAL_OK(ea_net_update_input(ctx->net, image_input->port_name, image_input->port));
		boxes_scores_out_tensor = ea_net_output_by_index(ctx->net, 0);

		RVAL_OK(ea_net_forward(ctx->net, batch_num));
		ctx->inf_vp_time = ea_net_params(ctx->net)->vp_time_us / batch_num;

		RVAL_OK(ea_yolo_world_postprocess(det_result, ctx->image_port_info, boxes_scores_out_tensor, ctx->conf_threshold,
			ctx->nms_threshold, ctx->top_k));
	} while (0);

	return rval;
}

void ea_yolo_world_deinit(ea_yolo_world_t *ctx)
{
	if (ctx != NULL) {
		if (ctx->net != NULL) {
			ea_net_free(ctx->net);
			ctx->net = NULL;
		}
		if (ctx->text_feature_port_info != NULL) {
			free(ctx->text_feature_port_info);
			ctx->text_feature_port_info = NULL;
		}
		if (ctx->image_port_info != NULL) {
			free(ctx->image_port_info);
			ctx->image_port_info = NULL;
		}
		if (ctx->boxes_scores_port_info != NULL) {
			free(ctx->boxes_scores_port_info);
			ctx->boxes_scores_port_info = NULL;
		}
		free(ctx);
		ctx = NULL;
	}

	EA_LOG_NOTICE("ea_yolo_world_deinit\n");
}
