/*******************************************************************************
 * bytetrack.c
 *
 * History:
 *  2020/12/14  - [Du You] created
 *  2022/10/24  - [Qiangqiang Zhang] modified
 *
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
#include <math.h>
#include <float.h>

#include <signal.h>
#include <fcntl.h>

#include <eazyai.h>

#include "bytetrack_backbone.h"

#define SIGMOID(x)	(1.0 / (1.0 + exp(-(x))))

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int bytetrack_backbone_init(bytetrack_backbone_t *backbone_ctx, const bytetrack_backbone_params_t *params)
{
	int rval = 0;
	int i;
	int max_det_num;

	do {
		RVAL_ASSERT(backbone_ctx != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->model_path != NULL);
		RVAL_ASSERT(params->input_name != NULL);
		RVAL_ASSERT(params->output_name != NULL);
		EA_LOG_SET_LOCAL(params->log_level);

		memset(backbone_ctx, 0, sizeof(bytetrack_backbone_t));
		backbone_ctx->nms_threshold = params->nms_threshold;
		backbone_ctx->conf_threshold = params->conf_threshold;
		backbone_ctx->class_agnostic = params->class_agnostic;

		backbone_ctx->net = ea_net_new(NULL);
		RVAL_ASSERT(backbone_ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(backbone_ctx->net)->verbose_print = 1;
		}

		ea_net_config_input(backbone_ctx->net, params->input_name);
		ea_net_config_output(backbone_ctx->net, params->output_name);
		RVAL_OK(ea_net_load(backbone_ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/));
		backbone_ctx->input_tensor = ea_net_input(backbone_ctx->net, params->input_name);
		backbone_ctx->output_tensor = ea_net_output(backbone_ctx->net, params->output_name);

		backbone_ctx->strides[0] = BYTETRACK_BACKBONE_STRIDE_1;
		backbone_ctx->strides[1] = BYTETRACK_BACKBONE_STRIDE_2;
		backbone_ctx->strides[2] = BYTETRACK_BACKBONE_STRIDE_3;
		max_det_num = 0;
		for (i = 0; i < BYTETRACK_BACKBONE_STRIDE_NUM; i++) {
			backbone_ctx->hw[2 * i + 0] = ea_tensor_shape(backbone_ctx->input_tensor)[EA_H] / backbone_ctx->strides[i]; // height
			backbone_ctx->hw[2 * i + 1] = ea_tensor_shape(backbone_ctx->input_tensor)[EA_W] / backbone_ctx->strides[i]; // width
			max_det_num += backbone_ctx->hw[2 * i + 0] * backbone_ctx->hw[2 * i + 1];
		}
		RVAL_ASSERT(max_det_num == (int)ea_tensor_shape(backbone_ctx->output_tensor)[EA_H]);

		// only person
		backbone_ctx->valid_label_count = 1;
		snprintf(backbone_ctx->labels[0], sizeof(backbone_ctx->labels[0]), "%s", "person");
	} while (0);

	if (rval < 0) {
		if (backbone_ctx) {
			if (backbone_ctx->net) {
				ea_net_free(backbone_ctx->net);
				backbone_ctx->net = NULL;
			}
		}
	}

	return rval;
}

void bytetrack_backbone_deinit(bytetrack_backbone_t *backbone_ctx)
{
	if (backbone_ctx) {
		if (backbone_ctx->net) {
			ea_net_free(backbone_ctx->net);
			backbone_ctx->net = NULL;
		}
	}

	EA_LOG_NOTICE("bytetrack_backbone_deinit\n");
}

ea_tensor_t *bytetrack_backbone_input(bytetrack_backbone_t *backbone_ctx)
{
	return backbone_ctx->input_tensor;
}

int bytetrack_backbone_vp_forward(bytetrack_backbone_t *backbone_ctx)
{
	int rval = 0;

	do {
		RVAL_OK(ea_net_forward(backbone_ctx->net, 1/*batch*/));
	} while (0);

	return rval;
}

static int post_process_with_class_agnostic(bytetrack_backbone_t *backbone_ctx, bytetrack_backbone_result_t *result)
{
	int rval = 0;
	int class_num = ea_tensor_shape(backbone_ctx->output_tensor)[EA_W] - 5;
	int max_det_num = ea_tensor_shape(backbone_ctx->output_tensor)[EA_H];
	size_t pitch = ea_tensor_pitch(backbone_ctx->output_tensor);
	float *p_next_data = NULL;
	float *p_box = NULL;
	float obj_conf;
	float *p_class_conf = NULL;
	int height, width, stride;
	float class_conf;
	int class_pred;
	float *valid_x1y1x2y2score = NULL;
	int *valid_class_pred = NULL;
	int valid_count;
	float *nms_x1y1x2y2score = NULL;
	int *nms_class_pred = NULL;
	int nms_valid_count;
	int i, s, c, h, w;

	do {
		RVAL_OK(ea_tensor_sync_cache(backbone_ctx->output_tensor, EA_VP, EA_CPU));

		valid_x1y1x2y2score = (float *)malloc(max_det_num * 5 * sizeof(float));
		RVAL_ASSERT(valid_x1y1x2y2score != NULL);
		valid_class_pred = (int *)malloc(max_det_num * sizeof(int));
		RVAL_ASSERT(valid_class_pred != NULL);
		valid_count = 0;

		p_next_data = (float *)ea_tensor_data(backbone_ctx->output_tensor);
		for (s = 0; s < BYTETRACK_BACKBONE_STRIDE_NUM; s++) {
			stride = backbone_ctx->strides[s];
			height = backbone_ctx->hw[2 * s + 0];
			width = backbone_ctx->hw[2 * s + 1];
			for (h = 0; h < height; h++) {
				for (w = 0; w < width; w++) {
					p_box = p_next_data;
					obj_conf = p_next_data[4];
					if (obj_conf >= backbone_ctx->conf_threshold) {
						p_class_conf = p_next_data + 5;
						class_conf = p_class_conf[0];
						class_pred = 0;
						for (c = 1; c < class_num; c++) {
							if (class_conf < p_class_conf[c]) {
								class_conf = p_class_conf[c];
								class_pred = c;
							}
						}

						if (class_conf * obj_conf >= backbone_ctx->conf_threshold) {
							valid_class_pred[valid_count] = class_pred;
							valid_x1y1x2y2score[valid_count * 5 + 4] = class_conf * obj_conf;
							valid_x1y1x2y2score[valid_count * 5 + 0] = (p_box[0] + w) * stride;	// x center
							valid_x1y1x2y2score[valid_count * 5 + 1] = (p_box[1] + h) * stride;	// y center
							valid_x1y1x2y2score[valid_count * 5 + 2] = exp(p_box[2]) * stride;	// w
							valid_x1y1x2y2score[valid_count * 5 + 3] = exp(p_box[3]) * stride;	// h
							valid_x1y1x2y2score[valid_count * 5 + 0] -= valid_x1y1x2y2score[valid_count * 5 + 2] / 2.0;	// x start
							valid_x1y1x2y2score[valid_count * 5 + 1] -= valid_x1y1x2y2score[valid_count * 5 + 3] / 2.0;	// y start
							valid_x1y1x2y2score[valid_count * 5 + 2] += valid_x1y1x2y2score[valid_count * 5 + 0];		// x end
							valid_x1y1x2y2score[valid_count * 5 + 3] += valid_x1y1x2y2score[valid_count * 5 + 1];		// y end
							EA_LOG_DEBUG("x1y1x2y2: %f %f %f %f %f\n", valid_x1y1x2y2score[valid_count * 5 + 0],
								valid_x1y1x2y2score[valid_count * 5 + 1], valid_x1y1x2y2score[valid_count * 5 + 2],
								valid_x1y1x2y2score[valid_count * 5 + 3], valid_x1y1x2y2score[valid_count * 5 + 4]);
							valid_count++;
						}
					}

					p_next_data = (float *)((uint8_t *)p_next_data + pitch);
				}
			}
		}

		nms_x1y1x2y2score = (float *)malloc(valid_count * 5 * sizeof(float));
		RVAL_ASSERT(nms_x1y1x2y2score != NULL);
		nms_class_pred = (int *)malloc(valid_count * 5 * sizeof(int));
		nms_valid_count = 0;
		RVAL_OK(ea_nms(valid_x1y1x2y2score, valid_class_pred, sizeof(int), valid_count, backbone_ctx->nms_threshold, 0/*use_iou_min*/, 0/*tok_k*/,
				nms_x1y1x2y2score, nms_class_pred, &nms_valid_count));

		result->valid_det_count = 0;
		for (i = 0; i < nms_valid_count; i++) {
			result->detections[result->valid_det_count].id = nms_class_pred[i];
			result->detections[result->valid_det_count].score = nms_x1y1x2y2score[i * 5 + 4];

			result->detections[result->valid_det_count].x_start =
				nms_x1y1x2y2score[i * 5 + 0] / ea_tensor_shape(backbone_ctx->input_tensor)[EA_W];
			result->detections[result->valid_det_count].x_start = EA_MAX(0.0, result->detections[result->valid_det_count].x_start);
			result->detections[result->valid_det_count].x_start = EA_MIN(1.0, result->detections[result->valid_det_count].x_start);

			result->detections[result->valid_det_count].y_start =
				nms_x1y1x2y2score[i * 5 + 1] / ea_tensor_shape(backbone_ctx->input_tensor)[EA_H];
			result->detections[result->valid_det_count].y_start = EA_MAX(0.0, result->detections[result->valid_det_count].y_start);
			result->detections[result->valid_det_count].y_start = EA_MIN(1.0, result->detections[result->valid_det_count].y_start);

			result->detections[result->valid_det_count].x_end =
				nms_x1y1x2y2score[i * 5 + 2] / ea_tensor_shape(backbone_ctx->input_tensor)[EA_W];
			result->detections[result->valid_det_count].x_end =
				EA_MAX(result->detections[result->valid_det_count].x_start, result->detections[result->valid_det_count].x_end);
			result->detections[result->valid_det_count].x_end =
				EA_MIN(1.0, result->detections[result->valid_det_count].x_end);

			result->detections[result->valid_det_count].y_end =
				nms_x1y1x2y2score[i * 5 + 3] / ea_tensor_shape(backbone_ctx->input_tensor)[EA_H];
			result->detections[result->valid_det_count].y_end =
				EA_MAX(result->detections[result->valid_det_count].y_start, result->detections[result->valid_det_count].y_end);
			result->detections[result->valid_det_count].y_end =
				EA_MIN(1.0, result->detections[result->valid_det_count].y_end);

			snprintf(result->detections[result->valid_det_count].label, sizeof(result->detections[result->valid_det_count].label),
				"%s", backbone_ctx->labels[result->detections[result->valid_det_count].id]);
			EA_LOG_DEBUG("det index_%d: %f %f %f %f %f\n", i,
				nms_x1y1x2y2score[i * 5 + 0], nms_x1y1x2y2score[i * 5 + 1],
				nms_x1y1x2y2score[i * 5 + 2], nms_x1y1x2y2score[i * 5 + 3],
				nms_x1y1x2y2score[i * 5 + 4]);
			EA_LOG_DEBUG("det index_%d: %f %f %f %f %f\n", i,
				result->detections[result->valid_det_count].x_start, result->detections[result->valid_det_count].y_start,
				result->detections[result->valid_det_count].x_end, result->detections[result->valid_det_count].y_end,
				result->detections[result->valid_det_count].score);
			result->valid_det_count++;
			if (result->valid_det_count >= BYTETRACK_BACKBONE_MAX_OUT_NUM) {
				EA_LOG_NOTICE("It reaches max detection number %d. Please concider to increase BYTETRACK_BACKBONE_MAX_OUT_NUM\n", BYTETRACK_BACKBONE_MAX_OUT_NUM);
				break;
			}
		}
	} while (0);

	if (valid_x1y1x2y2score) {
		free(valid_x1y1x2y2score);
	}

	if (valid_class_pred) {
		free(valid_class_pred);
	}

	if (nms_x1y1x2y2score) {
		free(nms_x1y1x2y2score);
	}

	if (nms_class_pred) {
		free(nms_class_pred);
	}

	return rval;
}

static int post_process(bytetrack_backbone_t *backbone_ctx, bytetrack_backbone_result_t *result)
{
	int rval = 0;
	int class_num = ea_tensor_shape(backbone_ctx->output_tensor)[EA_W] - 5;
	int max_det_num = ea_tensor_shape(backbone_ctx->output_tensor)[EA_H];
	size_t pitch = ea_tensor_pitch(backbone_ctx->output_tensor);
	float *p_next_data = NULL;
	float *p_box = NULL;
	float obj_conf;
	float *p_class_conf = NULL;
	int height, width, stride;
	float class_conf;
	int class_pred;
	float **valid_x1y1x2y2score = NULL;
	int *valid_count = NULL;
	float *class_x1y1x2y2score = NULL;
	int class_valid_count;
	float **nms_x1y1x2y2score = NULL;
	int *nms_valid_count = NULL;
	int i, s, c, h, w;

	do {
		RVAL_OK(ea_tensor_sync_cache(backbone_ctx->output_tensor, EA_VP, EA_CPU));

		valid_x1y1x2y2score = (float **)malloc(class_num * sizeof(float *));
		RVAL_ASSERT(valid_x1y1x2y2score != NULL);
		valid_count = (int *)malloc(class_num * sizeof(int));
		RVAL_ASSERT(valid_count != NULL);
		memset(valid_count, 0, class_num * sizeof(int));
		for (c = 0; c < class_num; c++) {
			valid_x1y1x2y2score[c] = (float *)malloc(max_det_num * 5 * sizeof(float));
			RVAL_ASSERT(valid_x1y1x2y2score[c] != NULL);
		}
		RVAL_BREAK();

		p_next_data = (float *)ea_tensor_data(backbone_ctx->output_tensor);
		for (s = 0; s < BYTETRACK_BACKBONE_STRIDE_NUM; s++) {
			stride = backbone_ctx->strides[s];
			height = backbone_ctx->hw[2 * s + 0];
			width = backbone_ctx->hw[2 * s + 1];
			for (h = 0; h < height; h++) {
				for (w = 0; w < width; w++) {
					p_box = p_next_data;
					obj_conf = p_next_data[4];
					if (obj_conf >= backbone_ctx->conf_threshold) {
						p_class_conf = p_next_data + 5;
						class_conf = p_class_conf[0];
						class_pred = 0;
						for (c = 1; c < class_num; c++) {
							if (class_conf < p_class_conf[c]) {
								class_conf = p_class_conf[c];
								class_pred = c;
							}
						}

						if (class_conf * obj_conf >= backbone_ctx->conf_threshold) {
							class_x1y1x2y2score = valid_x1y1x2y2score[class_pred];
							class_valid_count = valid_count[class_pred];
							class_x1y1x2y2score[class_valid_count * 5 + 4] = class_conf * obj_conf;
							class_x1y1x2y2score[class_valid_count * 5 + 0] = (p_box[0] + w) * stride;	// x center
							class_x1y1x2y2score[class_valid_count * 5 + 1] = (p_box[1] + h) * stride;	// y center
							class_x1y1x2y2score[class_valid_count * 5 + 2] = exp(p_box[2]) * stride;	// w
							class_x1y1x2y2score[class_valid_count * 5 + 3] = exp(p_box[3]) * stride;	// h
							class_x1y1x2y2score[class_valid_count * 5 + 0] -= class_x1y1x2y2score[class_valid_count * 5 + 2] / 2.0;	// x start
							class_x1y1x2y2score[class_valid_count * 5 + 1] -= class_x1y1x2y2score[class_valid_count * 5 + 3] / 2.0;	// y start
							class_x1y1x2y2score[class_valid_count * 5 + 2] += class_x1y1x2y2score[class_valid_count * 5 + 0];		// x end
							class_x1y1x2y2score[class_valid_count * 5 + 3] += class_x1y1x2y2score[class_valid_count * 5 + 1];		// y end
							EA_LOG_DEBUG("x1y1x2y2: %f %f %f %f %f\n", class_x1y1x2y2score[class_valid_count * 5 + 0],
								class_x1y1x2y2score[class_valid_count * 5 + 1], class_x1y1x2y2score[class_valid_count * 5 + 2],
								class_x1y1x2y2score[class_valid_count * 5 + 3], class_x1y1x2y2score[class_valid_count * 5 + 4]);
							valid_count[class_pred]++;
						}
					}

					p_next_data = (float *)((uint8_t *)p_next_data + pitch);
				}
			}
		}

		nms_x1y1x2y2score = (float **)malloc(class_num * sizeof(float *));
		RVAL_ASSERT(nms_x1y1x2y2score != NULL);
		nms_valid_count = (int *)malloc(class_num * sizeof(int));
		RVAL_ASSERT(nms_valid_count != NULL);
		memset(nms_valid_count, 0, class_num * sizeof(int));
		for (c = 0; c < class_num; c++) {
			nms_x1y1x2y2score[c] = (float *)malloc(valid_count[c] * 5 * sizeof(float));
			RVAL_ASSERT(nms_x1y1x2y2score[c] != NULL);
		}
		RVAL_BREAK();

		for (c = 0; c < class_num; c++) {
			RVAL_OK(ea_nms(valid_x1y1x2y2score[c], NULL, 0, valid_count[c], backbone_ctx->nms_threshold, 0/*use_iou_min*/, 0/*tok_k*/,
				nms_x1y1x2y2score[c], NULL, &nms_valid_count[c]));
		}
		RVAL_BREAK();

		result->valid_det_count = 0;
		for (c = 0; c < class_num; c++) {
			for (i = 0; i < nms_valid_count[c]; i++) {
				result->detections[result->valid_det_count].id = c;
				result->detections[result->valid_det_count].score = nms_x1y1x2y2score[c][i * 5 + 4];

				result->detections[result->valid_det_count].x_start =
					nms_x1y1x2y2score[c][i * 5 + 0] / ea_tensor_shape(backbone_ctx->input_tensor)[EA_W];
				result->detections[result->valid_det_count].x_start = EA_MAX(0.0, result->detections[result->valid_det_count].x_start);
				result->detections[result->valid_det_count].x_start = EA_MIN(1.0, result->detections[result->valid_det_count].x_start);

				result->detections[result->valid_det_count].y_start =
					nms_x1y1x2y2score[c][i * 5 + 1] / ea_tensor_shape(backbone_ctx->input_tensor)[EA_H];
				result->detections[result->valid_det_count].y_start = EA_MAX(0.0, result->detections[result->valid_det_count].y_start);
				result->detections[result->valid_det_count].y_start = EA_MIN(1.0, result->detections[result->valid_det_count].y_start);

				result->detections[result->valid_det_count].x_end =
					nms_x1y1x2y2score[c][i * 5 + 2] / ea_tensor_shape(backbone_ctx->input_tensor)[EA_W];
				result->detections[result->valid_det_count].x_end =
					EA_MAX(result->detections[result->valid_det_count].x_start, result->detections[result->valid_det_count].x_end);
				result->detections[result->valid_det_count].x_end =
					EA_MIN(1.0, result->detections[result->valid_det_count].x_end);

				result->detections[result->valid_det_count].y_end =
					nms_x1y1x2y2score[c][i * 5 + 3] / ea_tensor_shape(backbone_ctx->input_tensor)[EA_H];
				result->detections[result->valid_det_count].y_end =
					EA_MAX(result->detections[result->valid_det_count].y_start, result->detections[result->valid_det_count].y_end);
				result->detections[result->valid_det_count].y_end =
					EA_MIN(1.0, result->detections[result->valid_det_count].y_end);

				snprintf(result->detections[result->valid_det_count].label, sizeof(result->detections[result->valid_det_count].label),
					"%s", backbone_ctx->labels[result->detections[result->valid_det_count].id]);
				EA_LOG_DEBUG("det index_%d: %f %f %f %f %f\n", i,
					nms_x1y1x2y2score[c][i * 5 + 0], nms_x1y1x2y2score[c][i * 5 + 1],
					nms_x1y1x2y2score[c][i * 5 + 2], nms_x1y1x2y2score[c][i * 5 + 3],
					nms_x1y1x2y2score[c][i * 5 + 4]);
				EA_LOG_DEBUG("det index_%d: %f %f %f %f %f\n", i,
					result->detections[result->valid_det_count].x_start, result->detections[result->valid_det_count].y_start,
					result->detections[result->valid_det_count].x_end, result->detections[result->valid_det_count].y_end,
					result->detections[result->valid_det_count].score);
				result->valid_det_count++;
				if (result->valid_det_count >= BYTETRACK_BACKBONE_MAX_OUT_NUM) {
					break;
				}
			}

			if (result->valid_det_count >= BYTETRACK_BACKBONE_MAX_OUT_NUM) {
				EA_LOG_NOTICE("It reaches max detection number %d. Please concider to increase BYTETRACK_BACKBONE_MAX_OUT_NUM\n", BYTETRACK_BACKBONE_MAX_OUT_NUM);
				break;
			}
		}
	} while (0);

	if (valid_x1y1x2y2score) {
		for (c = 0; c < class_num; c++) {
			free(valid_x1y1x2y2score[c]);
		}

		free(valid_x1y1x2y2score);
	}

	if (valid_count) {
		free(valid_count);
	}

	if (nms_x1y1x2y2score) {
		for (c = 0; c < class_num; c++) {
			free(nms_x1y1x2y2score[c]);
		}

		free(nms_x1y1x2y2score);
	}

	if (nms_valid_count) {
		free(nms_valid_count);
	}

	return rval;
}

int bytetrack_backbone_arm_post_process(bytetrack_backbone_t *backbone_ctx, bytetrack_backbone_result_t *result)
{
	int rval = 0;

	do {
		if (backbone_ctx->class_agnostic) {
			RVAL_OK(post_process_with_class_agnostic(backbone_ctx, result));
		} else {
			RVAL_OK(post_process(backbone_ctx, result));
		}
	} while (0);

	return rval;
}

