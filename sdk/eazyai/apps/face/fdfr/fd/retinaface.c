/*******************************************************************************
 * retinaface.c
 *
 * History:
 *  2020/07/17  - [Du You] created
 *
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <signal.h>
#include <fcntl.h>

#include <eazyai.h>

#include "retinaface.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static float const retinaface_strides[RETINAFACE_STRIDE_NUM] = {
	32, 16, 8
};

static float const retinaface_anchors[RETINAFACE_STRIDE_NUM][RETINAFACE_ANCHOR_NUM][4] = {
	{	/*!< stride 32 */
		{-248., -248.,  263.,  263.},
		{-120., -120.,  135.,  135.}
	},
	{	/*!< stride 16 */
		{-56., -56.,  71.,  71.},
		{-24., -24.,  39.,  39.}
	},
	{	/*!< stride 8 */
		{-8., -8., 23., 23.},
		{0.,  0., 15., 15.}
	}
};

int retinaface_init(retinaface_t *retinaface, const retinaface_params_t *params)
{
	int rval = 0;

	do {
		RVAL_ASSERT(retinaface != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->model_path != NULL);
		EA_LOG_SET_LOCAL(params->log_level);
		memset(retinaface, 0, sizeof(retinaface_t));
		retinaface->nms_threshold = params->nms_threshold;
		retinaface->conf_threshold = params->conf_threshold;

		retinaface->net = ea_net_new(NULL);
		RVAL_ASSERT(retinaface->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(retinaface->net)->verbose_print = 1;
		}

		ea_net_config_input(retinaface->net, params->input_name);
		ea_net_config_output(retinaface->net, params->prob_s32);
		ea_net_config_output(retinaface->net, params->bbox_s32);
		ea_net_config_output(retinaface->net, params->landmark_s32);
		ea_net_config_output(retinaface->net, params->prob_s16);
		ea_net_config_output(retinaface->net, params->bbox_s16);
		ea_net_config_output(retinaface->net, params->landmark_s16);
		ea_net_config_output(retinaface->net, params->prob_s8);
		ea_net_config_output(retinaface->net, params->bbox_s8);
		ea_net_config_output(retinaface->net, params->landmark_s8);
		RVAL_OK(ea_net_load(retinaface->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/));

		retinaface->input_tensor = ea_net_input(retinaface->net, RETINAFACE_INPUT_NAME);
		retinaface->cls_prob_tensor[0] = ea_net_output(retinaface->net, RETINAFACE_CLS_PROB_STRIDE32_NAME);
		retinaface->bbox_pred_tensor[0] = ea_net_output(retinaface->net, RETINAFACE_BBOX_PRED_STRIDE32_NAME);
		retinaface->landmark_pred_tensor[0] = ea_net_output(retinaface->net, RETINAFACE_LANDMARK_PRED_STRIDE32_NAME);
		retinaface->cls_prob_tensor[1] = ea_net_output(retinaface->net, RETINAFACE_CLS_PROB_STRIDE16_NAME);
		retinaface->bbox_pred_tensor[1] = ea_net_output(retinaface->net, RETINAFACE_BBOX_PRED_STRIDE16_NAME);
		retinaface->landmark_pred_tensor[1] = ea_net_output(retinaface->net, RETINAFACE_LANDMARK_PRED_STRIDE16_NAME);
		retinaface->cls_prob_tensor[2] = ea_net_output(retinaface->net, RETINAFACE_CLS_PROB_STRIDE8_NAME);
		retinaface->bbox_pred_tensor[2] = ea_net_output(retinaface->net, RETINAFACE_BBOX_PRED_STRIDE8_NAME);
		retinaface->landmark_pred_tensor[2] = ea_net_output(retinaface->net, RETINAFACE_LANDMARK_PRED_STRIDE8_NAME);
	} while (0);

	if (rval < 0) {
		if (retinaface) {
			if (retinaface->net) {
				ea_net_free(retinaface->net);
				retinaface->net = NULL;
			}
		}
	}

	return rval;
}

void retinaface_deinit(retinaface_t *retinaface)
{
	if (retinaface) {
		if (retinaface->net) {
			ea_net_free(retinaface->net);
			retinaface->net = NULL;
		}
	}

	EA_LOG_NOTICE("retinaface_deinit\n");
}

ea_tensor_t *retinaface_input(retinaface_t *retinaface)
{
	return retinaface->input_tensor;
}

int retinaface_vp_forward(retinaface_t *retinaface)
{
	int rval = 0;

	do {
		RVAL_OK(ea_net_forward(retinaface->net, 1/*batch*/));
	} while (0);

	return rval;
}

int retinaface_arm_post_process(retinaface_t *retinaface, retinaface_result_t *result)
{
	int rval = 0;
	int height[RETINAFACE_STRIDE_NUM * RETINAFACE_ANCHOR_NUM];
	int width[RETINAFACE_STRIDE_NUM * RETINAFACE_ANCHOR_NUM];
	float *cls_prob[RETINAFACE_STRIDE_NUM * RETINAFACE_ANCHOR_NUM] = {NULL};
	float *bbox_pred[RETINAFACE_STRIDE_NUM * RETINAFACE_ANCHOR_NUM] = {NULL};
	float *landmark_pred[RETINAFACE_STRIDE_NUM * RETINAFACE_ANCHOR_NUM] = {NULL};
	float *bbox_and_score = NULL;
	float *landmarks = NULL;
	float *nms_bbox_and_score = NULL;
	float *nms_landmarks = NULL;
	int valid_det_num = 0;
	int nms_valid_det_num = 0;
	int max_det_num = 0;
	int i, s, a, h, w, n;
	size_t pitch;
	float score;
	float anchor_x1, anchor_y1, anchor_x2, anchor_y2, anchor_w, anchor_h, anchor_cx, anchor_cy;
	float dx, dy, dw, dh;
	float pred_cx, pred_cy, pred_w, pred_h;
	uint8_t *src = NULL;
	float input_h = ea_tensor_shape(ea_net_input(retinaface->net, RETINAFACE_INPUT_NAME))[2];
	float input_w = ea_tensor_shape(ea_net_input(retinaface->net, RETINAFACE_INPUT_NAME))[3];
	int k;
	float area1, area2;
	retinaface_det_t detection;

	do {
		for (s = 0; s < RETINAFACE_STRIDE_NUM; s++) {
			for (a = 0; a < RETINAFACE_ANCHOR_NUM; a++) {
				i = s * RETINAFACE_ANCHOR_NUM + a;
				height[i] = ea_tensor_shape(retinaface->cls_prob_tensor[s])[2];
				width[i] = ea_tensor_shape(retinaface->cls_prob_tensor[s])[3];
				max_det_num += height[i] * width[i];
			}
		}

		for (i = 0; i < RETINAFACE_STRIDE_NUM * RETINAFACE_ANCHOR_NUM; i++) {
			cls_prob[i] = (float *)malloc(height[i] * width[i] * sizeof(float));
			RVAL_ASSERT(cls_prob[i] != NULL);
			bbox_pred[i] = (float *)malloc(height[i] * width[i] * sizeof(float) * 4);
			RVAL_ASSERT(bbox_pred[i] != NULL);
			landmark_pred[i] = (float *)malloc(height[i] * width[i] * sizeof(float) * 10);
			RVAL_ASSERT(landmark_pred[i] != NULL);
		}

		RVAL_BREAK();

		bbox_and_score = (float *)malloc(max_det_num * 5 * sizeof(float));
		RVAL_ASSERT(bbox_and_score != NULL);
		landmarks = (float *)malloc(max_det_num * 10 * sizeof(float));
		RVAL_ASSERT(landmarks != NULL);
		nms_bbox_and_score = (float *)malloc(max_det_num * 5 * sizeof(float));
		RVAL_ASSERT(bbox_and_score != NULL);
		nms_landmarks = (float *)malloc(max_det_num * 10 * sizeof(float));
		RVAL_ASSERT(landmarks != NULL);

		for (s = 0; s < RETINAFACE_STRIDE_NUM; s++) {
			for (a = 0; a < RETINAFACE_ANCHOR_NUM; a++) {
				pitch = ea_tensor_pitch(retinaface->cls_prob_tensor[s]);
				i = s * RETINAFACE_ANCHOR_NUM + a;
				RVAL_OK(ea_tensor_sync_cache(retinaface->cls_prob_tensor[s], EA_VP, EA_CPU));
				src = (uint8_t *)ea_tensor_data(retinaface->cls_prob_tensor[s])
					+ pitch * height[i]
					* (RETINAFACE_ANCHOR_NUM + a);
				for (h = 0; h < height[i]; h++) {
					memcpy(&cls_prob[i][h * width[i]],
						&src[h * pitch],
						width[i] * sizeof(float));
				}
			}

			RVAL_BREAK();
		}

		RVAL_BREAK();

		for (s = 0; s < RETINAFACE_STRIDE_NUM; s++) {
			for (a = 0; a < RETINAFACE_ANCHOR_NUM; a++) {
				pitch = ea_tensor_pitch(retinaface->bbox_pred_tensor[s]);
				i = s * RETINAFACE_ANCHOR_NUM + a;
				RVAL_OK(ea_tensor_sync_cache(retinaface->bbox_pred_tensor[s], EA_VP, EA_CPU));
				src = (uint8_t *)ea_tensor_data(retinaface->bbox_pred_tensor[s])
					+ height[i] * pitch * 4 * a;
				for (n = 0; n < 4; n++) {
					for (h = 0; h < height[i]; h++) {
						memcpy(&bbox_pred[i][height[i] * width[i] * n + h * width[i]],
							&src[height[i] * pitch * n + h * pitch],
							width[i] * sizeof(float));
					}
				}
			}

			RVAL_BREAK();
		}

		RVAL_BREAK();

		for (s = 0; s < RETINAFACE_STRIDE_NUM; s++) {
			for (a = 0; a < RETINAFACE_ANCHOR_NUM; a++) {
				pitch = ea_tensor_pitch(retinaface->landmark_pred_tensor[s]);
				i = s * RETINAFACE_ANCHOR_NUM + a;
				RVAL_OK(ea_tensor_sync_cache(retinaface->landmark_pred_tensor[s], EA_VP, EA_CPU));
				src = (uint8_t *)ea_tensor_data(retinaface->landmark_pred_tensor[s])
					+ height[i] * pitch * 10 * a;
				for (n = 0; n < 10; n++) {
					for (h = 0; h < height[i]; h++) {
						memcpy(&landmark_pred[i][height[i] * width[i] * n + h * width[i]],
							&src[height[i] * pitch * n + h * pitch],
							width[i] * sizeof(float));
					}
				}
			}

			RVAL_BREAK();
		}

		RVAL_BREAK();

		for (i = 0; i < RETINAFACE_STRIDE_NUM * RETINAFACE_ANCHOR_NUM; i++) {
			for (h = 0; h < height[i]; h++) {
				for (w = 0; w < width[i]; w++) {
					score = cls_prob[i][h * width[i] + w];
					if (score > retinaface->conf_threshold) {
						s = i / RETINAFACE_ANCHOR_NUM;
						a = i % RETINAFACE_ANCHOR_NUM;
						anchor_x1 = retinaface_anchors[s][a][0] + retinaface_strides[s] * w;
						anchor_y1 = retinaface_anchors[s][a][1] + retinaface_strides[s] * h;
						anchor_x2 = retinaface_anchors[s][a][2] + retinaface_strides[s] * w;
						anchor_y2 = retinaface_anchors[s][a][3] + retinaface_strides[s] * h;
						anchor_w = anchor_x2 - anchor_x1 + 1.0;
						anchor_h = anchor_y2 - anchor_y1 + 1.0;
						anchor_cx = anchor_x1 + 0.5 * (anchor_w - 1.0);
						anchor_cy = anchor_y1 + 0.5 * (anchor_h - 1.0);
						dx = bbox_pred[i][h * width[i] + w];
						dy = bbox_pred[i][height[i] * width[i] + h * width[i] + w];
						dw = bbox_pred[i][height[i] * width[i] * 2 + h * width[i] + w];
						dh = bbox_pred[i][height[i] * width[i] * 3 + h * width[i] + w];
						pred_cx = dx * anchor_w + anchor_cx;
						pred_cy = dy * anchor_h + anchor_cy;
						pred_w = exp(dw) * anchor_w;
						pred_h = exp(dh) * anchor_h;
						bbox_and_score[valid_det_num * 5] = EA_MAX(EA_MIN(pred_cx - 0.5 * (pred_w - 1.0), input_w - 1.0), 0.0);
						bbox_and_score[valid_det_num * 5 + 1] = EA_MAX(EA_MIN(pred_cy - 0.5 * (pred_h - 1.0), input_h - 1.0), 0.0);
						bbox_and_score[valid_det_num * 5 + 2] = EA_MAX(EA_MIN(pred_cx + 0.5 * (pred_w - 1.0), input_w - 1.0), 0.0);
						bbox_and_score[valid_det_num * 5 + 3] = EA_MAX(EA_MIN(pred_cy + 0.5 * (pred_h - 1.0), input_h - 1.0), 0.0);
						bbox_and_score[valid_det_num * 5 + 4] = score;
						for (n = 0; n < 5; n++) {
							landmarks[valid_det_num * 10 + 2 * n] =
								EA_MAX(EA_MIN(landmark_pred[i][height[i] * width[i] * 2 * n + h * width[i] + w] * anchor_w + anchor_cx, input_w), 0.0);
							landmarks[valid_det_num * 10 + 2 * n + 1] =
								EA_MAX(EA_MIN(landmark_pred[i][height[i] * width[i] * (2 * n + 1) + h * width[i] + w] * anchor_h + anchor_cy, input_h), 0.0);
						}

						valid_det_num++;
					}
				}
			}
		}

		RVAL_OK(ea_nms(bbox_and_score, landmarks, sizeof(float) * 10, valid_det_num, retinaface->nms_threshold, 0/*use_iou_min*/, 0, /*top_k*/
			nms_bbox_and_score, nms_landmarks, &nms_valid_det_num));

		result->valid_det_count = 0;
		for (i = 0; i < nms_valid_det_num && i < RETINAFACE_MAX_OUT_NUM; i++) {
			result->detections[result->valid_det_count].score = nms_bbox_and_score[i * 5 + 4];
			result->detections[result->valid_det_count].x_start = nms_bbox_and_score[i * 5] / input_w;
			result->detections[result->valid_det_count].y_start = nms_bbox_and_score[i * 5 + 1] / input_h;
			result->detections[result->valid_det_count].x_end = nms_bbox_and_score[i * 5 + 2] / input_w;
			result->detections[result->valid_det_count].y_end = nms_bbox_and_score[i * 5 + 3] / input_h;
			for (n = 0; n < 5; n++) {
				result->detections[result->valid_det_count].landmarks[n][0] = nms_landmarks[i * 10 + 2 * n] / input_w;
				result->detections[result->valid_det_count].landmarks[n][1] = nms_landmarks[i * 10 + 2 * n + 1] / input_h;
			}

			result->valid_det_count++;
		}

		// sort by area
		for (i = 0; i < result->valid_det_count - 1; i++) {
			area1 = (result->detections[i].x_end - result->detections[i].x_start) *
				(result->detections[i].y_end - result->detections[i].y_start);
			for (k = i + 1; k < result->valid_det_count; k++) {
				area2 = (result->detections[k].x_end - result->detections[k].x_start) *
					(result->detections[k].y_end - result->detections[k].y_start);
				if (area1 < area2) {
					memcpy(&detection, &result->detections[i], sizeof(retinaface_det_t));
					memcpy(&result->detections[i], &result->detections[k], sizeof(retinaface_det_t));
					memcpy(&result->detections[k], &detection, sizeof(retinaface_det_t));
					area1 = (result->detections[i].x_end - result->detections[i].x_start) *
						(result->detections[i].y_end - result->detections[i].y_start);
				}
			}
		}
	} while (0);

	for (i = 0; i < RETINAFACE_STRIDE_NUM * RETINAFACE_ANCHOR_NUM; i++) {
		if (cls_prob[i]) {
			free(cls_prob[i]);
		}

		if (bbox_pred[i]) {
			free(bbox_pred[i]);
		}

		if (landmark_pred[i]) {
			free(landmark_pred[i]);
		}
	}

	if (bbox_and_score) {
		free(bbox_and_score);
	}

	if (landmarks) {
		free(landmarks);
	}

	if (nms_bbox_and_score) {
		free(nms_bbox_and_score);
	}

	if (nms_landmarks) {
		free(nms_landmarks);
	}

	return rval;
}
