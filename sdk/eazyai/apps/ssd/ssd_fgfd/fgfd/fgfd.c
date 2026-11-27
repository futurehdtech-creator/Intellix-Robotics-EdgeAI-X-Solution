/*******************************************************************************
 * fgfd.c
 *
 * History:
 *    2020/08/05 - [Qiangqiang Zhang] created
 *
 * Copyright (c) 2020 Ambarella International LP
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
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include <eazyai.h>
#include "fgfd.h"

typedef struct fgfd_class_score_s {
	float background;
	float face;
} fgfd_class_score_t;

int fgfd_net_init(fgfd_net_ctx_t *fgfd_net_ctx, fgfd_net_params_t *params, fgfd_net_input_t *input)
{
	int rval = 0;
	ea_net_params_t net_param = {0};

	do {
		memset(fgfd_net_ctx, 0, sizeof(fgfd_net_ctx_t));

		fgfd_net_ctx->anchors_num = params->anchors_num;
		fgfd_net_ctx->keep_top_k = params->keep_top_k;
		fgfd_net_ctx->conf_threshold = params->conf_threshold;
		fgfd_net_ctx->nms_threshold = params->nms_threshold;

		net_param.priority = params->priority;
		net_param.print_time = params->debug_en;
		fgfd_net_ctx->net = ea_net_new(&net_param);
		if (fgfd_net_ctx->net == NULL) {
			printf("ea_net_new for fgfd failed! \n");
			rval = -1;
			break;
		}
		ea_net_config_input(fgfd_net_ctx->net, FGFD_INPUT_NAME);
		ea_net_config_output(fgfd_net_ctx->net, FGFD_OUTPUT_BOX);
		ea_net_config_output(fgfd_net_ctx->net, FGFD_OUTPUT_SCORE);
		if (ea_net_load(fgfd_net_ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/) < 0) {
			printf("ea_net_load for fgfd failed! \n");
			rval = -1;
			break;
		}

		input->rgb_tensor = ea_net_input(fgfd_net_ctx->net, FGFD_INPUT_NAME);
		fgfd_net_ctx->output_bbox_tensor = ea_net_output(fgfd_net_ctx->net, FGFD_OUTPUT_BOX);
		fgfd_net_ctx->output_score_tensor = ea_net_output(fgfd_net_ctx->net, FGFD_OUTPUT_SCORE);

		fgfd_net_ctx->face_index_array = (uint32_t *)malloc(params->anchors_num * sizeof(uint32_t));
		if (fgfd_net_ctx->face_index_array == NULL) {
			printf("[%s:%d]Error: failed to malloc face_index_array\n", __FILE__, __LINE__);
			rval = -1;
			break;
		}

		fgfd_net_ctx->score_sort_array = (float *)malloc(params->anchors_num * sizeof(float));
		if (fgfd_net_ctx->score_sort_array == NULL) {
			printf("[%s:%d]Error: failed to malloc score_array\n", __FILE__, __LINE__);
			rval = -1;
			break;
		}

		fgfd_net_ctx->bbox_sort_array = (bbox_param_t *)malloc(params->anchors_num * sizeof(bbox_param_t));
		if (fgfd_net_ctx->bbox_sort_array == NULL) {
			printf("[%s:%d]Error:failed to malloc bbox_sort_array\n", __FILE__, __LINE__);
			rval = -1;
			break;
		}

		fgfd_net_ctx->boxes_used_array = (uint32_t *)malloc(params->keep_top_k * sizeof(uint32_t));
		if (fgfd_net_ctx->boxes_used_array == NULL) {
			printf("[%s:%d]Error: failed to malloc boxes_used_array\n", __FILE__, __LINE__);
			rval = -1;
			break;
		}

	} while (0);

	if (rval < 0) {
		if (fgfd_net_ctx->boxes_used_array) {
			free(fgfd_net_ctx->boxes_used_array);
			fgfd_net_ctx->boxes_used_array = NULL;
		}

		if (fgfd_net_ctx->bbox_sort_array) {
			free(fgfd_net_ctx->bbox_sort_array);
			fgfd_net_ctx->bbox_sort_array = NULL;
		}

		if (fgfd_net_ctx->score_sort_array) {
			free(fgfd_net_ctx->score_sort_array);
			fgfd_net_ctx->score_sort_array = NULL;
		}

		if (fgfd_net_ctx->face_index_array) {
			free(fgfd_net_ctx->face_index_array);
			fgfd_net_ctx->face_index_array = NULL;
		}

		if (fgfd_net_ctx->net) {
			ea_net_free(fgfd_net_ctx->net);
			fgfd_net_ctx->net = NULL;
		}
	}

	return rval;
}

void fgfd_net_deinit(fgfd_net_ctx_t *fgfd_net_ctx)
{
	if (fgfd_net_ctx->boxes_used_array) {
		free(fgfd_net_ctx->boxes_used_array);
		fgfd_net_ctx->boxes_used_array = NULL;
	}

	if (fgfd_net_ctx->bbox_sort_array) {
		free(fgfd_net_ctx->bbox_sort_array);
		fgfd_net_ctx->bbox_sort_array = NULL;
	}

	if (fgfd_net_ctx->score_sort_array) {
		free(fgfd_net_ctx->score_sort_array);
		fgfd_net_ctx->score_sort_array = NULL;
	}

	if (fgfd_net_ctx->face_index_array) {
		free(fgfd_net_ctx->face_index_array);
		fgfd_net_ctx->face_index_array = NULL;
	}

	if (fgfd_net_ctx->net) {
		ea_net_free(fgfd_net_ctx->net);
		fgfd_net_ctx->net = NULL;
	}
}

int fgfd_net_vp_forward(fgfd_net_ctx_t *fgfd_net_ctx)
{
	int rval = 0;

	do {
		if (ea_net_forward(fgfd_net_ctx->net, 1/*batch*/) < 0) {
			printf("ea_net_forward for fgfd failed !\n");
			rval = -1;
			break;
		}
	} while (0);

	return rval;
}

static int fgfd_nms(bbox_param_t *bbox, float *score_arry, uint32_t box_num,
	float nms_threshold, uint32_t *boxes_used,
	bbox_param_t *bbox_result, float *score_result, uint32_t *det_num)
{
	bbox_param_t* bbox_iter = bbox_result;
	uint32_t i = 0, j = 0;
	int rval = 0;
	float h0 = 0.0f, w0 = 0.0f, h1 = 0.0f, w1 = 0.0f, area0 = 0.0f, area1 = 0.0f;
	float inner_left = 0.0f, inner_right = 0.0f, inner_down = 0.0f, inner_up = 0.0f;
	float inner_h = 0.0f, inner_w = 0.0f, inner_area = 0.0f;
	float score = 0.0f;

	do {
		for (i = 0; i < box_num; ++i) {
			if (boxes_used[i]) {
				continue;
			} else {
				memcpy(bbox_iter++, bbox + i, sizeof(bbox_param_t));
				*(score_result + 1) = score_arry[i];
				*det_num += 1;
			}
			boxes_used[i] = 1;
			h0 = bbox[i].y_max- bbox[i].y_min;
			w0 = bbox[i].x_max - bbox[i].x_min;
			area0 = h0 * w0;
			for (j = i + 1; j < box_num; ++j) {
				if (boxes_used[j]) {
					continue;
				}
				inner_left = bbox[i].x_min > bbox[j].x_min ? bbox[i].x_min : bbox[j].x_min;
				inner_down = bbox[i].y_min > bbox[j].y_min ? bbox[i].y_min : bbox[j].y_min;

				inner_right = bbox[i].x_max < bbox[j].x_max ? bbox[i].x_max : bbox[j].x_max;
				inner_up = bbox[i].y_max < bbox[j].y_max ? bbox[i].y_max : bbox[j].y_max;

				inner_h = inner_up - inner_down;
				inner_w = inner_right - inner_left;
				if (inner_h <= 0 || inner_w <= 0) {
					continue;
				}
				inner_area = inner_h * inner_w;
				h1 = bbox[j].y_max - bbox[j].y_min;
				w1 = bbox[j].x_max - bbox[j].x_min;
				area1 = h1 * w1;
				score = inner_area / (area0 + area1 - inner_area);
				if (score > nms_threshold) {
					boxes_used[j] = 1;
				}
			}
		}
	} while(0);

	return rval;
}

int fgfd_net_arm_post_process(fgfd_net_ctx_t *fgfd_net_ctx, fgfd_net_result_t *fgfd_net_result)
{
	int rval = 0;
	int i = 0, j = 0;
	int index = 0, face_num = 0;
	int sort_face_num = 0;
	uint32_t valid_face_num = 0;

	int anchors_num = fgfd_net_ctx->anchors_num;
	float conf_threshold = fgfd_net_ctx->conf_threshold;
	int keep_top_k = fgfd_net_ctx->keep_top_k;
	float nms_threshold = fgfd_net_ctx->nms_threshold;

	uint32_t *face_index_array = fgfd_net_ctx->face_index_array;
	float *score_sort_array = fgfd_net_ctx->score_sort_array;
	bbox_param_t *bbox_sort_array = fgfd_net_ctx->bbox_sort_array;
	uint32_t *boxes_used_array = fgfd_net_ctx->boxes_used_array;

	bbox_param_t *bbox_dram_addr = NULL;
	fgfd_class_score_t *score_dram_addr = NULL;

	float score_tmp = 0;
	bbox_param_t bbox_sort_temp;
	memset(&bbox_sort_temp, 0, sizeof(bbox_param_t));

	do {
		rval = ea_tensor_sync_cache(fgfd_net_ctx->output_bbox_tensor, EA_VP, EA_CPU);
		if (rval < 0) {
			printf("ea_tensor_sync_cache for fgfd failed !\n");
			rval = -1;
			break;
		}

		rval = ea_tensor_sync_cache(fgfd_net_ctx->output_score_tensor, EA_VP, EA_CPU);
		if (rval < 0) {
			printf("ea_tensor_sync_cache for fgfd failed !\n");
			rval = -1;
			break;
		}

		bbox_dram_addr = (bbox_param_t *)ea_tensor_data(fgfd_net_ctx->output_bbox_tensor);
		score_dram_addr = (fgfd_class_score_t *)ea_tensor_data(fgfd_net_ctx->output_score_tensor);

		face_num = 0;
		memset(face_index_array, 0, anchors_num * sizeof(uint32_t));
		for (index = 0; index < anchors_num; index++) {
			if (score_dram_addr[index].face > conf_threshold) {
				face_index_array[face_num] = index;
				face_num++;
			}
		}

		// sort bboxes with_scores
		memset(bbox_sort_array, 0, anchors_num * sizeof(bbox_param_t));
		memset(score_sort_array, 0, anchors_num * sizeof(float));
		for (i = 0; i < face_num; i++) {
			memcpy(&bbox_sort_array[i], &bbox_dram_addr[face_index_array[i]], sizeof(bbox_param_t));
			score_sort_array[i] = score_dram_addr[face_index_array[i]].face;
		}

		for (i = 0; i < face_num - 1; i++) {
			for (j = 0; j < face_num - 1 - i; j++) {
				if (score_sort_array[j] < score_sort_array[j + 1]) {
					score_tmp = score_sort_array[j];
					score_sort_array[j] = score_sort_array[j + 1];
					score_sort_array[j + 1] = score_tmp;

					memcpy(&bbox_sort_temp, &bbox_sort_array[j], sizeof(bbox_param_t));
					memcpy(&bbox_sort_array[j], &bbox_sort_array[j + 1], sizeof(bbox_param_t));
					memcpy(&bbox_sort_array[j + 1], &bbox_sort_temp, sizeof(bbox_param_t));
				}
			}
		}
		sort_face_num = face_num < keep_top_k ? face_num : keep_top_k;

		// nms
		valid_face_num = 0;
		memset(boxes_used_array, 0, keep_top_k * sizeof(uint32_t));
		if (fgfd_nms(bbox_sort_array, score_sort_array, sort_face_num, nms_threshold, boxes_used_array,
			fgfd_net_result->bbox, fgfd_net_result->score, &valid_face_num) < 0) {
			printf("[%s:%d]Error: fgfd_nms failed\n", __FILE__, __LINE__);
			rval = -1;
			break;
		}

		fgfd_net_result->det_num = valid_face_num;
	} while (0);

	return rval;
}


