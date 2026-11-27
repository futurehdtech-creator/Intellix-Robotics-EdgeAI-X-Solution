/*******************************************************************************
 * palm_detection.cpp
 *
 * History:
 *    2021/03/22  - [Junshuai ZHU] created
 *
 * Copyright (c) 2021 Ambarella International LP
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
#include <sys/time.h>
#include <time.h>
#include <eazyai.h>
#include <math.h>
#include <opencv2/opencv.hpp>
#include "utils.hpp"
#include "hand_landmark_common.h"
#include "palm_detection.hpp"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static void decode_boxes(palm_detection_ctx_t *palm_detection_ctx,
	const float* raw_boxes, const std::vector<palm_detect_anchor_t> &anchors,
	const float* detection_scores, const int* detection_classes,
	std::vector<palm_detection_t> &output_detections)
{
	int i = 0, box_offset = 0, kp_offset = 0;
	int num_coords = palm_detection_ctx->num_coords;
	float x_scale = palm_detection_ctx->x_scale;
	float y_scale = palm_detection_ctx->y_scale;
	float h_scale = palm_detection_ctx->h_scale;
	float w_scale = palm_detection_ctx->w_scale;
	float y_center = 0.0f, x_center = 0.0f, w = 0.0f, h = 0.0f;
	float keypoint_y = 0.0f, keypoint_x = 0.0f;
	palm_detection_t output_detection;

	output_detections.clear();
	for (i = 0; i < palm_detection_ctx->num_boxes; ++i) {
		if (detection_scores[i] < palm_detection_ctx->min_score_thresh) {
			continue;
		}
		box_offset = i * num_coords + palm_detection_ctx->box_coord_offset;
		if (palm_detection_ctx->reverse_output_order) {
			x_center = raw_boxes[box_offset];
			y_center = raw_boxes[box_offset + 1];
			w = raw_boxes[box_offset + 2];
			h = raw_boxes[box_offset + 3];
		} else {
			y_center = raw_boxes[box_offset];
			x_center = raw_boxes[box_offset + 1];
			h = raw_boxes[box_offset + 2];
			w = raw_boxes[box_offset + 3];
		}
		if (h < 0 || w < 0) {
			continue;
		}
		x_center = x_center / x_scale * anchors[i].w + anchors[i].x;
		y_center = y_center / y_scale * anchors[i].h + anchors[i].y;
		h = h / h_scale * anchors[i].h;
		w = w / w_scale * anchors[i].w;
		output_detection.ymin = y_center - h / 2.f;
		output_detection.xmin =x_center - w / 2.f;
		output_detection.h = h;
		output_detection.w = w;
		output_detection.label = detection_classes[i];
		output_detection.score = detection_scores[i];
		if (palm_detection_ctx->num_keypoints) {
			for (int k = 0; k < palm_detection_ctx->num_keypoints; ++k) {
				kp_offset = i * num_coords +
					palm_detection_ctx->keypoint_coord_offset + k * 2;
				if (palm_detection_ctx->reverse_output_order) {
					keypoint_x = raw_boxes[kp_offset];
					keypoint_y = raw_boxes[kp_offset + 1];
				} else {
					keypoint_y = raw_boxes[kp_offset];
					keypoint_x = raw_boxes[kp_offset + 1];
				}
				output_detection.keypoints[k].x =
					keypoint_x / x_scale * anchors[i].w + anchors[i].x;
				output_detection.keypoints[k].y =
					keypoint_y / y_scale * anchors[i].h + anchors[i].y;

			}
		}
		output_detections.push_back(output_detection);
	}

	return;
}

static bool SortBySecond (const std::pair<int, float>& indexed_score_0,
	const std::pair<int, float>& indexed_score_1)
{
	return (indexed_score_0.second > indexed_score_1.second);
}

static float calculate_iou(palm_detect_anchor_t *bbox_0, palm_detect_anchor_t *bbox_1)
{
	float area_inter = 0.0f, area_union = 0.0f;
	float x_inter_min = 0.0f, x_inter_max = 0.0f, y_inter_min = 0.0f, y_inter_max = 0.0f;
	float x_max_0 = bbox_0->x + bbox_0->w;
	float y_max_0 = bbox_0->y + bbox_0->h;
	float x_max_1 = bbox_1->x + bbox_1->w;
	float y_max_1 = bbox_1->y + bbox_1->h;
	float area_0 = bbox_0->w * bbox_0->h;
	float area_1 = bbox_1->w * bbox_1->h;

	if (x_max_0 < bbox_1->x || y_max_0 < bbox_1->y ||
		x_max_1 < bbox_0->x || y_max_1 < bbox_0->y) {
		x_inter_min = 0.0f;
		y_inter_min = 0.0f;
		x_inter_max = 0.0f;
		y_inter_max = 0.0f;
	} else {
		x_inter_min = std::max(bbox_0->x, bbox_1->x);
		y_inter_min = std::max(bbox_0->y, bbox_1->y);
		x_inter_max = std::min(x_max_0, x_max_1);
		y_inter_max = std::min(y_max_0, y_max_1);
	}
	area_inter = (y_inter_max - y_inter_min) * (x_inter_max - x_inter_min);
	area_union = area_0 + area_1 - area_inter;

	return ((area_union) > 0.0f ? area_inter / area_union : 0.0f);
}


static void NMS_weighted(palm_detection_ctx_t *palm_detection_ctx,
	std::vector<palm_detection_t> &input_detections,
	std::vector<palm_detection_t> &output_detections)
{
	int i = 0;
	unsigned long k = 0;
	std::vector<std::pair<int, float>> remain, input_sort, remain_save, candidates;
	palm_detect_anchor_t bbox_0;
	palm_detect_anchor_t bbox_1;
	palm_detection_t *detection;
	palm_detection_t output_detection;
	float iou = 0.0f, total_score = 0.0f;
	palm_keypoint_t keypoints[7];

	output_detections.clear();
	input_sort.clear();
	remain_save.clear();
	memset(keypoints, 0 , sizeof(keypoints));
	// Sort the idx by score
	for (k = 0; k < input_detections.size(); ++k) {
		if (input_detections[k].score > 0.0f) {
			input_sort.push_back(std::make_pair(k, input_detections[k].score));
		}
	}
	std::sort(input_sort.begin(), input_sort.end(), SortBySecond);
	remain_save = std::move(input_sort);
	while (!remain_save.empty()) {
		remain.clear();
		candidates.clear();
		bbox_0.x = input_detections[remain_save[0].first].xmin;
		bbox_0.y = input_detections[remain_save[0].first].ymin;
		bbox_0.w = input_detections[remain_save[0].first].w;
		bbox_0.h = input_detections[remain_save[0].first].h;
		for (const auto& rest_detection : remain_save) {
			bbox_1.x = input_detections[rest_detection.first].xmin;
			bbox_1.y = input_detections[rest_detection.first].ymin;
			bbox_1.w = input_detections[rest_detection.first].w;
			bbox_1.h = input_detections[rest_detection.first].h;
			iou = calculate_iou(&bbox_0, &bbox_1);
			if (iou > palm_detection_ctx->min_suppression_threshold) {
				candidates.push_back(rest_detection);
			} else {
				remain.push_back(rest_detection);
			}
		}
		total_score = 0.0f;
		memset(&output_detection, 0, sizeof(output_detection));
		// Calculate average bbox and keypoint weighted by score
		if (!candidates.empty()) {
			for (const auto& candidate : candidates) {
				total_score += candidate.second;
				detection = &input_detections[candidate.first];
				output_detection.xmin += detection->xmin * candidate.second;
				output_detection.ymin += detection->ymin * candidate.second;
				output_detection.w += detection->w * candidate.second;
				output_detection.h += detection->h * candidate.second;
				for (i = 0; i < palm_detection_ctx->num_keypoints; ++i) {
					output_detection.keypoints[i].x +=
						detection->keypoints[i].x * candidate.second;
					output_detection.keypoints[i].y +=
						detection->keypoints[i].y * candidate.second;
				}
			}
			output_detection.xmin /= total_score;
			output_detection.ymin /= total_score;
			output_detection.w /= total_score;
			output_detection.h /= total_score;
			for (i = 0; i < palm_detection_ctx->num_keypoints; ++i) {
				output_detection.keypoints[i].x /= total_score;
				output_detection.keypoints[i].y /= total_score;
			}
			output_detection.score = candidates[0].second;
			output_detection.label = input_detections[candidates[0].first].label;
			if (output_detections.size() > std::numeric_limits<uint32_t>::max()) {
				printf("output_detections.size() > std::numeric_limits<uint32_t>::max(), break!");
				break;
			}
			if ((uint32_t)output_detections.size() >= palm_detection_ctx->max_num_detections) {
				break;
			} else {
				output_detections.push_back(output_detection);
			}
		}
		// Breaks the loop if the size of indexed scores doesn't change after an iteration.
		if (remain_save.size() == remain.size()) {
			break;
		} else {
			remain_save = std::move(remain);
		}
	}

	return;
}

static void calculate_bbox(palm_detection_ctx_t *palm_detection_ctx,
	std::vector<palm_detect_anchor_t> &anchors, float *raw_bbox, float *raw_scores,
	std::vector<palm_detection_t> &filtered_boxes)
{
	int i = 0;
	float max_score = 0.0f;
	float score = 0.0f;
	int class_id = -1;
	float score_clipping_thresh = palm_detection_ctx->score_clipping_thresh;
	std::vector<palm_detection_t> decoded_boxes;
	std::vector<float> detection_scores(palm_detection_ctx->num_boxes);
	std::vector<int> detection_classes(palm_detection_ctx->num_boxes);

	do {
		filtered_boxes.clear();
		// Filter classes by scores.
		for (i = 0; i < palm_detection_ctx->num_boxes; ++i) {
			max_score = -std::numeric_limits<float>::max();
			// Find the top score for box i.
			for (int score_idx = 0; score_idx < palm_detection_ctx->num_classes; ++score_idx) {
				score = raw_scores[i * palm_detection_ctx->num_classes + score_idx];
				if (palm_detection_ctx->is_sigmoid_score) {
					score = score < -score_clipping_thresh ? -score_clipping_thresh : score;
					score = score > score_clipping_thresh ? score_clipping_thresh : score;
					score = 1.0f / (1.0f + std::exp(-score));
				}
				if (max_score < score) {
					max_score = score;
					class_id = score_idx;
				}
			}
			detection_scores[i] = max_score;
			detection_classes[i] = class_id;
		}
		decode_boxes(palm_detection_ctx, raw_bbox, anchors, detection_scores.data(),
			detection_classes.data(), decoded_boxes);
		NMS_weighted(palm_detection_ctx, decoded_boxes, filtered_boxes);
	} while (0);

	return;
}

static void coordinate_transform(palm_detection_ctx_t *palm_detection_ctx,
	std::vector<palm_detection_t> &input_detections,
	std::vector<palm_detection_t> &output_detections)
{
	float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
	float rotation = 0.0f;
	float shift_x = palm_detection_ctx->shift_x;
	float shift_y = palm_detection_ctx->shift_y;
	float width = 0.0f, height = 0.0f, x_center = 0.0f, y_center = 0.0f;
	float x_shift = 0.0f, y_shift = 0.0f, long_side = 0.0f;
	int img_height = ea_tensor_shape(palm_detection_ctx->input_tensor)[EA_H];
	int img_width = ea_tensor_shape(palm_detection_ctx->input_tensor)[EA_W];
	palm_detection_t output_detection;

	output_detections.clear();
	for (auto &input_detection : input_detections) {
		// Calculate the angle between vector <middle_finger, palm> and vertical axis
		x0 = input_detection.keypoints[palm_detection_ctx->start_idx].x * img_width;
		y0 = input_detection.keypoints[palm_detection_ctx->start_idx].y * img_height;
		x1 = input_detection.keypoints[palm_detection_ctx->end_idx].x * img_width;
		y1 = input_detection.keypoints[palm_detection_ctx->end_idx].y * img_height;
		rotation = NormalizeRadians(
			palm_detection_ctx->target_degree / 180.0f * PI - std::atan2(-(y1 - y0), x1 - x0));
		width = input_detection.w;
		height = input_detection.h;
		x_center = input_detection.xmin + input_detection.w / 2;
		y_center = input_detection.ymin + input_detection.h / 2;
		x_shift = (img_width * width * shift_x * std::cos(rotation) -
			img_height * height * shift_y * std::sin(rotation)) / img_width;
		y_shift = (img_width * width * shift_x * std::sin(rotation) +
			img_height * height * shift_y * std::cos(rotation)) / img_height;
		if (palm_detection_ctx->square_long) {
			long_side = std::max(width * img_width, height * img_height);
			width = long_side / img_width;
			height = long_side / img_height;
		}
		width *= palm_detection_ctx->bbox_scale_w;
		height *= palm_detection_ctx->bbox_scale_h;
		output_detection.score = input_detection.score;
		output_detection.label = input_detection.label;
		output_detection.w = width;
		output_detection.h = height;
		output_detection.rotation = rotation;
		output_detection.xmin = (x_center + x_shift - width / 2);
		output_detection.ymin = (y_center + y_shift - height / 2);
		memcpy(output_detection.keypoints, input_detection.keypoints,
			sizeof(input_detection.keypoints));
		clip_float_bbox(&output_detection.xmin, &output_detection.ymin,
			&output_detection.h, &output_detection.w);
		output_detections.push_back(output_detection);
	}

	return;
}

int gen_anchor_box(palm_detection_ctx_t *palm_detection_ctx,
	std::vector<palm_detect_anchor_t> &anchors)
{
	int rval = EA_SUCCESS;
	int *strides = palm_detection_ctx->strides;
	int layer_id = 0, last_same_stride_layer = 0;
	int feature_map_height = 0, feature_map_width = 0;
	int anchor_size = 0;
	int x = 0, y = 0, anchor_id = 0;
	palm_detect_anchor_t new_anchor;
	int network_input_h = ea_tensor_shape(palm_detection_ctx->input_tensor)[EA_H];
	int network_input_w = ea_tensor_shape(palm_detection_ctx->input_tensor)[EA_W];

	do {
		RVAL_ASSERT(palm_detection_ctx != NULL);
		RVAL_ASSERT(network_input_h > 0 && network_input_w > 0);
		while (layer_id < PALM_DETECTION_FEATUREMAP_LAYER_NUM) {
			// For same strides, merge the anchors in the same order.
			last_same_stride_layer = layer_id;
			while (last_same_stride_layer < PALM_DETECTION_FEATUREMAP_LAYER_NUM &&
				strides[last_same_stride_layer] == strides[layer_id]) {
				anchor_size += 2;
				++last_same_stride_layer;
			}
			feature_map_height = std::ceil(1.0f * network_input_h / strides[layer_id]);
			feature_map_width = std::ceil(1.0f * network_input_w / strides[layer_id]);
			for (y = 0; y < feature_map_height; ++y) {
				for (x = 0; x < feature_map_width; ++x) {
					for (anchor_id = 0; anchor_id < anchor_size; ++anchor_id) {
						new_anchor.x = (x + palm_detection_ctx->anchor_offset_x) *
							1.0f / feature_map_width;
						new_anchor.y = (y + palm_detection_ctx->anchor_offset_y) *
							1.0f / feature_map_height;
						new_anchor.w = 1.0f;
						new_anchor.h = 1.0f;
						anchors.push_back(new_anchor);
					}
				}
			}
			layer_id = last_same_stride_layer;
		}
	} while (0);

	return rval;
}

int palm_detection_init(palm_detection_ctx_t *palm_detection_ctx)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;

	do {
		memset(&net_param, 0, sizeof(net_param));
		net_param.priority = palm_detection_ctx->priority;
		palm_detection_ctx->net = ea_net_new(&net_param);
		RVAL_ASSERT(palm_detection_ctx->net != NULL);
		ea_net_config_input(palm_detection_ctx->net, palm_detection_ctx->input_tensor_name);
		ea_net_config_output(palm_detection_ctx->net, palm_detection_ctx->detection_name);
		ea_net_config_output(palm_detection_ctx->net, palm_detection_ctx->score_name);
		RVAL_OK(ea_net_load(palm_detection_ctx->net, EA_NET_LOAD_FILE,
			(void *)palm_detection_ctx->net_name, 1/*max_batch*/));
		palm_detection_ctx->input_tensor = ea_net_input(palm_detection_ctx->net,
			palm_detection_ctx->input_tensor_name);
		printf("[INFO] Palm detection input size: %ldx%ld\n",
			ea_tensor_shape(palm_detection_ctx->input_tensor)[EA_H],
			ea_tensor_shape(palm_detection_ctx->input_tensor)[EA_W]);
		palm_detection_ctx->detection = ea_net_output(palm_detection_ctx->net,
			palm_detection_ctx->detection_name);
		palm_detection_ctx->score = ea_net_output(palm_detection_ctx->net,
			palm_detection_ctx->score_name);
		if (ea_tensor_dtype(palm_detection_ctx->detection) != EA_F32 ||
			ea_tensor_dtype(palm_detection_ctx->score) != EA_F32) {
			printf("[Error] detection and score tensor should use float32 data format.\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

void palm_detection_deinit(palm_detection_ctx_t *palm_detection_ctx)
{
	if (palm_detection_ctx) {
		ea_net_free(palm_detection_ctx->net);
		palm_detection_ctx->net = NULL;
	}

	return;
}

int palm_detection_run(palm_detection_ctx_t *palm_detection_ctx,
	ea_tensor_t *img_tensor, std::vector<palm_detection_t> &output_detections)
{
	int rval = EA_SUCCESS;
	std::vector<palm_detection_t> filtered_boxes;
	unsigned long debug_time = 0;

	do {
		RVAL_ASSERT(palm_detection_ctx != NULL);
		RVAL_ASSERT(img_tensor != NULL);
		TIME_MEASURE_START(palm_detection_ctx->debug_en >= TIME_LEVEL);
		RVAL_OK(ea_cvt_color_resize(img_tensor, palm_detection_ctx->input_tensor,
			EA_COLOR_YUV2RGB_NV12, EA_VP));
		TIME_MEASURE_END("Detection ea_cvt_color_resize", palm_detection_ctx->debug_en >= TIME_LEVEL);

		TIME_MEASURE_START(palm_detection_ctx->debug_en >= TIME_LEVEL);
		RVAL_OK(ea_net_forward(palm_detection_ctx->net, 1));
		RVAL_OK(ea_tensor_sync_cache(palm_detection_ctx->detection, EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(palm_detection_ctx->score, EA_VP, EA_CPU));
		TIME_MEASURE_END("Detection network time", palm_detection_ctx->debug_en >= TIME_LEVEL);
		TIME_MEASURE_START(palm_detection_ctx->debug_en >= TIME_LEVEL);
		calculate_bbox(palm_detection_ctx, *(palm_detection_ctx->anchors),
			((float*)ea_tensor_data(palm_detection_ctx->detection)),
			((float*)ea_tensor_data(palm_detection_ctx->score)), filtered_boxes);
		coordinate_transform(palm_detection_ctx, filtered_boxes, output_detections);
		TIME_MEASURE_END("Detection ARM time", palm_detection_ctx->debug_en >= TIME_LEVEL);
	} while (0);

	return rval;
}
