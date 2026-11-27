/*******************************************************************************
 * hand_detection.c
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
#include <float.h>
#include <eazyai.h>
#include <math.h>
#include "hand_detection.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define YOLOV5_MIN_WH					(2)
#define YOLOV5_MAX_WH					(4096)

#define SIGMOID(x)	(1.0f / (1.0f + exp(-(x))))
#ifndef EPSILON
#define EPSILON (1e-6)
#endif

#ifndef max
#define max(a,b) (((a) > (b)) ? (a) : (b))
#define min(a,b) (((a) < (b)) ? (a) : (b))
#endif


static float anchors_array[YOLO_ANCHOR_NUM] = \
	{116, 90, 156, 198, 373, 326, 30, 61, 62, 45, 59, 119, 10, 13, 16, 30, 33, 23};


static char hand_det_labels[HAND_DET_CLASS_NUM][HAND_DET_MAX_STR_LEN] = {"hand",};


int hand_det_init(hand_det_ctx_t *hand_det_ctx)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;

	do {
		RVAL_ASSERT(hand_det_ctx != NULL);
		EA_LOG_SET_LOCAL(hand_det_ctx->log_level);
		memset(&net_param, 0 , sizeof(net_param));
		if (hand_det_ctx->log_level == EA_LOG_LEVEL_VERBOSE) {
			net_param.verbose_print = 1;
		}

		hand_det_ctx->net = ea_net_new(&net_param);
		RVAL_ASSERT(hand_det_ctx->net != NULL);

		ea_net_config_input(hand_det_ctx->net, hand_det_ctx->input_name);
		ea_net_config_output(hand_det_ctx->net, hand_det_ctx->feature_map_32);
		ea_net_config_output(hand_det_ctx->net, hand_det_ctx->feature_map_16);
		ea_net_config_output(hand_det_ctx->net, hand_det_ctx->feature_map_8);

		RVAL_OK(ea_net_load(hand_det_ctx->net, EA_NET_LOAD_FILE, (void *)hand_det_ctx->model_path, 1/*max_batch*/));

		hand_det_ctx->input_tensor = ea_net_input(hand_det_ctx->net, hand_det_ctx->input_name);
		hand_det_ctx->output_tensor[0] = ea_net_output(hand_det_ctx->net, hand_det_ctx->feature_map_32);
		hand_det_ctx->output_tensor[1] = ea_net_output(hand_det_ctx->net, hand_det_ctx->feature_map_16);
		hand_det_ctx->output_tensor[2] = ea_net_output(hand_det_ctx->net, hand_det_ctx->feature_map_8);
		EA_LOG_NOTICE("hand_det network input size: %ldx%ld \n",
			ea_tensor_shape(hand_det_ctx->input_tensor)[EA_H],
			ea_tensor_shape(hand_det_ctx->input_tensor)[EA_W]);

		hand_det_ctx->anchors = anchors_array;
	} while (0);

	return rval;
}

void hand_det_deinit(hand_det_ctx_t *hand_det_ctx)
{
	if (hand_det_ctx) {
		if (hand_det_ctx->net) {
			ea_net_free(hand_det_ctx->net);
			hand_det_ctx->net = NULL;
		}
	}
}

static int yolov5_arm_post_process(hand_det_ctx_t *hand_det_ctx, hand_det_result_t *result)
{
	int rval = EA_SUCCESS;
	int class_num = 0;
	int height[YOLO_FEATURE_MAP_NUM];
	int width[YOLO_FEATURE_MAP_NUM];
	int max_det_num_in_class = 0;
	uint8_t *feature_map_data;
	uint8_t *feature_map_data_in_anchor;
	uint8_t *x_data, *y_data, *w_data, *h_data, *box_conf_data, *cls_conf_data;
	uint8_t *x_data_w, *y_data_w, *w_data_w, *h_data_w, *box_conf_data_w, *cls_conf_data_w;
	const size_t *shape;
	size_t pitch;
	int stride_w, stride_h;
	float xywhscore[5];
	float cls_conf;
	float **x1y1x2y2score_in_class = NULL;
	int *valid_count_in_class = NULL;
	float **nms_x1y1x2y2score_in_class = NULL;
	int *nms_valid_count_in_class = NULL;
	int i, m, a, c, h, w;
	int best_cls;
	float best_cls_conf;
	int anchor_group_num = 0;
	float *yolov5_anchors = NULL;
	ea_tensor_t *out_tensors[YOLO_FEATURE_MAP_NUM];
	hand_det_result_t yolov5_result;
	int vp_output_num = 0;

	do {
		RVAL_ASSERT(hand_det_ctx != NULL);
		RVAL_ASSERT(result != NULL);
		memset(&yolov5_result, 0, sizeof(hand_det_result_t));

		vp_output_num = ea_net_output_num(hand_det_ctx->net);
		RVAL_ASSERT(vp_output_num == YOLO_FEATURE_MAP_NUM);

		anchor_group_num = YOLO_ANCHOR_NUM / YOLO_FEATURE_MAP_NUM >> 1;
		out_tensors[0] = hand_det_ctx->output_tensor[0];  // feature_map_32
		out_tensors[1] = hand_det_ctx->output_tensor[1];  // feature_map_16
		out_tensors[2] = hand_det_ctx->output_tensor[2];  // feature_map_8
		class_num = ea_tensor_shape(out_tensors[0])[EA_C] / anchor_group_num - 5;

		for (m = 0; m < vp_output_num; m++) {
			height[m] = ea_tensor_shape(out_tensors[m])[EA_H];
			width[m] = ea_tensor_shape(out_tensors[m])[EA_W];
			max_det_num_in_class += height[m] * width[m] * anchor_group_num;
		}
		RVAL_BREAK();

		x1y1x2y2score_in_class = (float **)malloc(class_num * sizeof(float *));
		RVAL_ASSERT(x1y1x2y2score_in_class != NULL);
		for (c = 0; c < class_num; c++) {
			x1y1x2y2score_in_class[c] = (float *)malloc(max_det_num_in_class * 5 * sizeof(float));
			RVAL_ASSERT(x1y1x2y2score_in_class[c] != NULL);
		}

		RVAL_BREAK();

		valid_count_in_class = (int *)malloc(class_num * sizeof(int));
		RVAL_ASSERT(valid_count_in_class != NULL);
		memset(valid_count_in_class, 0, class_num * sizeof(int));
		for (m = 0; m < YOLO_FEATURE_MAP_NUM; m++) {
			yolov5_anchors = hand_det_ctx->anchors + m * (anchor_group_num << 1);
			feature_map_data = (uint8_t *)ea_tensor_data(out_tensors[m]);
			shape = ea_tensor_shape(out_tensors[m]);
			pitch = ea_tensor_pitch(out_tensors[m]);
			stride_w = ea_tensor_shape(hand_det_ctx->input_tensor)[EA_W] / shape[EA_W];
			stride_h = ea_tensor_shape(hand_det_ctx->input_tensor)[EA_H] / shape[EA_H];
			for (a = 0; a < anchor_group_num; a++) {
				feature_map_data_in_anchor = feature_map_data + shape[EA_H] * pitch * (class_num + 5) * a;
				x_data = feature_map_data_in_anchor;
				y_data = x_data + shape[EA_H] * pitch;
				w_data = y_data + shape[EA_H] * pitch;
				h_data = w_data + shape[EA_H] * pitch;
				box_conf_data = h_data + shape[EA_H] * pitch;
				if (hand_det_ctx->use_multi_cls) {
					for (c = 0; c < class_num; c++) {
						cls_conf_data = box_conf_data + shape[EA_H] * pitch + c * shape[EA_H] * pitch;
						for (h = 0; h < height[m]; h++) {
							x_data_w = x_data + h * pitch;
							y_data_w = y_data + h * pitch;
							w_data_w = w_data + h * pitch;
							h_data_w = h_data + h * pitch;
							x_data_w = x_data + h * pitch;
							box_conf_data_w = box_conf_data + h * pitch;
							cls_conf_data_w = cls_conf_data + h * pitch;
							for (w = 0; w < width[m]; w++) {
								xywhscore[4] = ((float *)box_conf_data_w)[w];
								xywhscore[4] = SIGMOID(xywhscore[4]);
								if (xywhscore[4] > hand_det_ctx->conf_threshold) {
									xywhscore[2] = ((float *)w_data_w)[w];
									xywhscore[2] = SIGMOID(xywhscore[2]);
									xywhscore[2] = pow(xywhscore[2] * 2.0, 2.0) * yolov5_anchors[a * 2];
									if (xywhscore[2] > YOLOV5_MIN_WH && xywhscore[2] < YOLOV5_MAX_WH) {
										xywhscore[3] = ((float *)h_data_w)[w];
										xywhscore[3] = SIGMOID(xywhscore[3]);
										xywhscore[3] = pow(xywhscore[3] * 2.0, 2.0) * yolov5_anchors[a * 2 + 1];
										if (xywhscore[3] > YOLOV5_MIN_WH && xywhscore[3] < YOLOV5_MAX_WH) {
											cls_conf = ((float *)cls_conf_data_w)[w];
											cls_conf = SIGMOID(cls_conf);

											xywhscore[4] = xywhscore[4] * cls_conf;
											if (xywhscore[4] > hand_det_ctx->conf_threshold) {
												xywhscore[0] = ((float *)x_data_w)[w];
												xywhscore[0] = SIGMOID(xywhscore[0]);
												xywhscore[0] = (xywhscore[0] * 2.0 - 0.5 + w) * stride_w;

												xywhscore[1] = ((float *)y_data_w)[w];
												xywhscore[1] = SIGMOID(xywhscore[1]);
												xywhscore[1] = (xywhscore[1] * 2.0 - 0.5 + h) * stride_h;
												x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 0] = xywhscore[0] - xywhscore[2] / 2.0;
												x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 1] = xywhscore[1] - xywhscore[3] / 2.0;
												x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 2] = xywhscore[0] + xywhscore[2] / 2.0;
												x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 3] = xywhscore[1] + xywhscore[3] / 2.0;
												x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 4] = xywhscore[4];
												valid_count_in_class[c]++;
												EA_LOG_DEBUG("%f %f %f %f %f\n", xywhscore[0], xywhscore[1], xywhscore[2], xywhscore[3], xywhscore[4]);
											}
										}
									}
								}
							}
						}
					}
				} else {
					for (h = 0; h < height[m]; h++) {
						x_data_w = x_data + h * pitch;
						y_data_w = y_data + h * pitch;
						w_data_w = w_data + h * pitch;
						h_data_w = h_data + h * pitch;
						x_data_w = x_data + h * pitch;
						box_conf_data_w = box_conf_data + h * pitch;
						for (w = 0; w < width[m]; w++) {
							xywhscore[4] = ((float *)box_conf_data_w)[w];
							xywhscore[4] = SIGMOID(xywhscore[4]);
							if (xywhscore[4] > hand_det_ctx->conf_threshold) {
								xywhscore[2] = ((float *)w_data_w)[w];
								xywhscore[2] = SIGMOID(xywhscore[2]);
								xywhscore[2] = pow(xywhscore[2] * 2.0, 2.0) * yolov5_anchors[a * 2];
								if (xywhscore[2] > YOLOV5_MIN_WH && xywhscore[2] < YOLOV5_MAX_WH) {
									xywhscore[3] = ((float *)h_data_w)[w];
									xywhscore[3] = SIGMOID(xywhscore[3]);
									xywhscore[3] = pow(xywhscore[3] * 2.0, 2.0) * yolov5_anchors[a * 2 + 1];
									if (xywhscore[3] > YOLOV5_MIN_WH && xywhscore[3] < YOLOV5_MAX_WH) {
										best_cls = 0;
										best_cls_conf = -FLT_MAX;
										for (c = 0; c < class_num; c++) {
											cls_conf_data = box_conf_data + shape[EA_H] * pitch + c * shape[EA_H] * pitch;
											cls_conf_data_w = cls_conf_data + h * pitch;
											cls_conf = ((float *)cls_conf_data_w)[w];
											if (best_cls_conf < cls_conf) {
												best_cls_conf = cls_conf;
												best_cls = c;
											}
										}

										c = best_cls;
										cls_conf = best_cls_conf;
										cls_conf = SIGMOID(cls_conf);

										xywhscore[4] = xywhscore[4] * cls_conf;
	#if 0	// the post process in python code doesn't have the following check on conf_threshold check.
										if (xywhscore[4] > yolov5->conf_threshold) {
	#endif
											xywhscore[0] = ((float *)x_data_w)[w];
											xywhscore[0] = SIGMOID(xywhscore[0]);
											xywhscore[0] = (xywhscore[0] * 2.0 - 0.5 + w) * stride_w;

											xywhscore[1] = ((float *)y_data_w)[w];
											xywhscore[1] = SIGMOID(xywhscore[1]);
											xywhscore[1] = (xywhscore[1] * 2.0 - 0.5 + h) * stride_h;
											x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 0] = xywhscore[0] - xywhscore[2] / 2.0;
											x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 1] = xywhscore[1] - xywhscore[3] / 2.0;
											x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 2] = xywhscore[0] + xywhscore[2] / 2.0;
											x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 3] = xywhscore[1] + xywhscore[3] / 2.0;
											x1y1x2y2score_in_class[c][valid_count_in_class[c] * 5 + 4] = xywhscore[4];
											valid_count_in_class[c]++;
											EA_LOG_DEBUG("%f %f %f %f %f\n", xywhscore[0], xywhscore[1], xywhscore[2], xywhscore[3], xywhscore[4]);
	#if 0
										}
	#endif
									}
								}
							}
						}
					}
				}
			}
		}

		nms_x1y1x2y2score_in_class = (float **)malloc(class_num * sizeof(float *));
		RVAL_ASSERT(nms_x1y1x2y2score_in_class != NULL);
		for (c = 0; c < class_num; c++) {
			nms_x1y1x2y2score_in_class[c] = (float *)malloc(valid_count_in_class[c] * 5 * sizeof(float));
			RVAL_ASSERT(nms_x1y1x2y2score_in_class[c] != NULL);
		}

		RVAL_BREAK();

		nms_valid_count_in_class = (int *)malloc(class_num * sizeof(int));
		RVAL_ASSERT(valid_count_in_class != NULL);

		for (c = 0; c < class_num; c++) {
			RVAL_OK(ea_nms(x1y1x2y2score_in_class[c], NULL, 0, valid_count_in_class[c],
				hand_det_ctx->nms_threshold, 0, hand_det_ctx->top_k,
				nms_x1y1x2y2score_in_class[c], NULL, &nms_valid_count_in_class[c]));
		}

		RVAL_BREAK();

		yolov5_result.valid_det_count = 0;
		for (c = 0; c < class_num; c++) {
			for (i = 0; i < nms_valid_count_in_class[c]; i++) {
				if (nms_x1y1x2y2score_in_class[c][i * 5 + 4] > hand_det_ctx->conf_threshold) {
					yolov5_result.detections[yolov5_result.valid_det_count].id = c;
					yolov5_result.detections[yolov5_result.valid_det_count].score = nms_x1y1x2y2score_in_class[c][i * 5 + 4];

					yolov5_result.detections[yolov5_result.valid_det_count].x_start =
						nms_x1y1x2y2score_in_class[c][i * 5 + 0] / ea_tensor_shape(hand_det_ctx->input_tensor)[EA_W];
					yolov5_result.detections[yolov5_result.valid_det_count].x_start = max(0.0, yolov5_result.detections[yolov5_result.valid_det_count].x_start);
					yolov5_result.detections[yolov5_result.valid_det_count].x_start = min(1.0, yolov5_result.detections[yolov5_result.valid_det_count].x_start);

					yolov5_result.detections[yolov5_result.valid_det_count].y_start =
						nms_x1y1x2y2score_in_class[c][i * 5 + 1] / ea_tensor_shape(hand_det_ctx->input_tensor)[EA_H];
					yolov5_result.detections[yolov5_result.valid_det_count].y_start = max(0.0, yolov5_result.detections[yolov5_result.valid_det_count].y_start);
					yolov5_result.detections[yolov5_result.valid_det_count].y_start = min(1.0, yolov5_result.detections[yolov5_result.valid_det_count].y_start);

					yolov5_result.detections[yolov5_result.valid_det_count].x_end =
						nms_x1y1x2y2score_in_class[c][i * 5 + 2] / ea_tensor_shape(hand_det_ctx->input_tensor)[EA_W];
					yolov5_result.detections[yolov5_result.valid_det_count].x_end =
						max(yolov5_result.detections[yolov5_result.valid_det_count].x_start, yolov5_result.detections[yolov5_result.valid_det_count].x_end);
					yolov5_result.detections[yolov5_result.valid_det_count].x_end =
						min(1.0, yolov5_result.detections[yolov5_result.valid_det_count].x_end);

					yolov5_result.detections[yolov5_result.valid_det_count].y_end =
						nms_x1y1x2y2score_in_class[c][i * 5 + 3] / ea_tensor_shape(hand_det_ctx->input_tensor)[EA_H];
					yolov5_result.detections[yolov5_result.valid_det_count].y_end =
						max(yolov5_result.detections[yolov5_result.valid_det_count].y_start, yolov5_result.detections[yolov5_result.valid_det_count].y_end);
					yolov5_result.detections[yolov5_result.valid_det_count].y_end =
						min(1.0, yolov5_result.detections[yolov5_result.valid_det_count].y_end);
					memset(yolov5_result.detections[yolov5_result.valid_det_count].label, 0,
						sizeof(yolov5_result.detections[yolov5_result.valid_det_count].label));
					//if (hand_det_labels != NULL) {
					RVAL_ASSERT(yolov5_result.detections[yolov5_result.valid_det_count].id < HAND_DET_CLASS_NUM);
					strncpy(yolov5_result.detections[yolov5_result.valid_det_count].label, hand_det_labels[yolov5_result.detections[yolov5_result.valid_det_count].id],
						sizeof(yolov5_result.detections[yolov5_result.valid_det_count].label));
					//}
					EA_LOG_DEBUG("%f %f %f %f %f\n",
						nms_x1y1x2y2score_in_class[c][i * 5 + 0], nms_x1y1x2y2score_in_class[c][i * 5 + 1],
						nms_x1y1x2y2score_in_class[c][i * 5 + 2], nms_x1y1x2y2score_in_class[c][i * 5 + 3],
						nms_x1y1x2y2score_in_class[c][i * 5 + 4]);
					EA_LOG_DEBUG("%f %f %f %f %f\n",
						yolov5_result.detections[yolov5_result.valid_det_count].x_start, yolov5_result.detections[yolov5_result.valid_det_count].y_start,
						yolov5_result.detections[yolov5_result.valid_det_count].x_end, yolov5_result.detections[yolov5_result.valid_det_count].y_end,
						yolov5_result.detections[yolov5_result.valid_det_count].score);
					yolov5_result.valid_det_count++;
					if (yolov5_result.valid_det_count >= HAND_DET_MAX_OUT_NUM) {
						break;
					}
				}
			}

			if (yolov5_result.valid_det_count >= HAND_DET_MAX_OUT_NUM) {
				break;
			}
		}

		result->valid_det_count = 0;
		for (i = 0; i < yolov5_result.valid_det_count; i++) {
			if (strstr(yolov5_result.detections[i].label, "invalid") == NULL) {
				snprintf(result->detections[result->valid_det_count].label,
					HAND_DET_MAX_STR_LEN, "%s",
					yolov5_result.detections[i].label);
				result->detections[result->valid_det_count].x_start =
					yolov5_result.detections[i].x_start;
				result->detections[result->valid_det_count].y_start =
					yolov5_result.detections[i].y_start;
				result->detections[result->valid_det_count].x_end =
					yolov5_result.detections[i].x_end;
				result->detections[result->valid_det_count].y_end =
					yolov5_result.detections[i].y_end;
				result->detections[result->valid_det_count].id = yolov5_result.detections[i].id;
				result->detections[result->valid_det_count].score =
					yolov5_result.detections[i].score;
				result->valid_det_count++;
				if (result->valid_det_count >= HAND_DET_MAX_OUT_NUM) {
					break;
				}
			}
		}
	} while (0);

	if (x1y1x2y2score_in_class) {
		for (c = 0; c < class_num; c++) {
			if (x1y1x2y2score_in_class[c]) {
				free(x1y1x2y2score_in_class[c]);
			}
		}

		free(x1y1x2y2score_in_class);
	}

	if (valid_count_in_class) {
		free(valid_count_in_class);
	}

	if (nms_x1y1x2y2score_in_class) {
		for (c = 0; c < class_num; c++) {
			if (nms_x1y1x2y2score_in_class[c]) {
				free(nms_x1y1x2y2score_in_class[c]);
			}
		}

		free(nms_x1y1x2y2score_in_class);
	}

	if (nms_valid_count_in_class) {
		free(nms_valid_count_in_class);
	}

	return rval;
}

int hand_det_run(hand_det_ctx_t *hand_det_ctx, ea_tensor_t *img_tensor, hand_det_result_t *result)
{
	int rval = 0;
	int i = 0;
	unsigned long start_time = 0;
	unsigned long inf_start_time = 0;
	unsigned long arm_start_time = 0;
	unsigned long inference_time = 0;
	unsigned long arm_time = 0;

	do {
		start_time = ea_gettime_us();

		if (hand_det_ctx->file_mode) {
			RVAL_OK(ea_cvt_color_resize(img_tensor, hand_det_ctx->input_tensor, EA_COLOR_BGR2RGB, EA_VP));
		} else {
			RVAL_OK(ea_cvt_color_resize(img_tensor, hand_det_ctx->input_tensor, EA_COLOR_YUV2RGB_NV12, EA_VP));
		}

		inf_start_time = ea_gettime_us();
		RVAL_OK(ea_net_forward(hand_det_ctx->net, 1));
		for (i = 0; i < YOLO_FEATURE_MAP_NUM; i++) {
			RVAL_OK(ea_tensor_sync_cache(hand_det_ctx->output_tensor[i], EA_VP, EA_CPU));
		}
		inference_time = ea_gettime_us() - inf_start_time;

		arm_start_time = ea_gettime_us();
		RVAL_OK(yolov5_arm_post_process(hand_det_ctx, result));
		arm_time = ea_gettime_us() - arm_start_time;

		EA_LOG_DEBUG("For hand_det, Total time: %ld us, Inference time: %ld us, ARM time: %ld us\n",
			ea_gettime_us() - start_time, inference_time, arm_time);
	} while (0);

	return rval;
}

