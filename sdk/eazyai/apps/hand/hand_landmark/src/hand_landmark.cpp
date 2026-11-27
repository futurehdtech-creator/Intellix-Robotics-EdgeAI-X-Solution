/*******************************************************************************
 * hand_landmark.cpp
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
#include <eazyai.h>
#include <math.h>
#include <opencv2/opencv.hpp>
#include "utils.hpp"
#include "hand_landmark_common.h"
#include "hand_landmark.hpp"

#define INVERSED_AFFINE_MATRIX	(1) // Set 1 as opencv default affine warp mat is inversed

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int init_affine_warp(hand_landmark_ctx_t *hand_landmark_ctx)
{
	int rval = EA_SUCCESS;

	do {
		hand_landmark_ctx->params.color_mode = EA_TENSOR_COLOR_MODE_RGB;
		hand_landmark_ctx->params.warp_table_type = EA_WARP_TABLE_AFFINE;
		hand_landmark_ctx->params.inverse_mat = INVERSED_AFFINE_MATRIX;
		hand_landmark_ctx->params.src_height = ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_H];
		hand_landmark_ctx->params.src_width = ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_W];
		hand_landmark_ctx->params.dst_height = ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_H];
		hand_landmark_ctx->params.dst_width = ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_W];

		hand_landmark_ctx->ea_warp = ea_warp_new(&hand_landmark_ctx->params, EA_VP);
		EA_R_ASSERT(hand_landmark_ctx->ea_warp != NULL);
	} while (0);

	return rval;
}

static void deinit_affine_warp(hand_landmark_ctx_t *hand_landmark_ctx)
{
	ea_warp_free(hand_landmark_ctx->ea_warp);

	return;
}

int hand_mark_init(hand_landmark_ctx_t *hand_landmark_ctx)
{
	uint32_t i = 0;
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;
	size_t rgb_shape[EA_DIM];
	size_t crop_img_shape[EA_DIM];

	do {
		RVAL_ASSERT(hand_landmark_ctx != NULL);
		memset(&net_param, 0 , sizeof(net_param));
		net_param.priority = hand_landmark_ctx->priority;
		hand_landmark_ctx->net = ea_net_new(&net_param);
		RVAL_ASSERT(hand_landmark_ctx->net != NULL);
		ea_net_config_input(hand_landmark_ctx->net, hand_landmark_ctx->input_tensor_name);
		ea_net_config_output(hand_landmark_ctx->net, hand_landmark_ctx->landmark_name);
		ea_net_config_output(hand_landmark_ctx->net, hand_landmark_ctx->score_name);
		ea_net_config_output(hand_landmark_ctx->net, hand_landmark_ctx->label_name);
		RVAL_OK(ea_net_load(hand_landmark_ctx->net, EA_NET_LOAD_FILE,
			(void *)hand_landmark_ctx->net_name, hand_landmark_ctx->max_num_detections/*max_batch*/));
		hand_landmark_ctx->input_tensor = ea_net_input(hand_landmark_ctx->net,
			hand_landmark_ctx->input_tensor_name);
		printf("[INFO] Hand landmark input size: %ldx%ld\n",
			ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_H],
			ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_W]);
		hand_landmark_ctx->landmark = ea_net_output(hand_landmark_ctx->net,
			hand_landmark_ctx->landmark_name);
		hand_landmark_ctx->score = ea_net_output(hand_landmark_ctx->net,
			hand_landmark_ctx->score_name);
		hand_landmark_ctx->label = ea_net_output(hand_landmark_ctx->net,
			hand_landmark_ctx->label_name);
		if (ea_tensor_dtype(hand_landmark_ctx->landmark) != EA_F32 ||
			ea_tensor_dtype(hand_landmark_ctx->score) != EA_F32 ||
			ea_tensor_dtype(hand_landmark_ctx->label) != EA_F32) {
			printf("[Error] landmark, score, label tensor should use float32 data format.\n");
			rval = EA_FAIL;
			break;
		}
		rgb_shape[EA_N] = 1;
		rgb_shape[EA_C] = 3;
		rgb_shape[EA_H] = hand_landmark_ctx->image_input_h;
		rgb_shape[EA_W] = hand_landmark_ctx->image_input_w;
		hand_landmark_ctx->rgb_img = ea_tensor_new(EA_U8, rgb_shape, 0);
		crop_img_shape[0] = 1;
		crop_img_shape[1] = ea_tensor_shape(hand_landmark_ctx->input_tensor)[1];
		crop_img_shape[2] = ea_tensor_shape(hand_landmark_ctx->input_tensor)[2];
		crop_img_shape[3] = ea_tensor_shape(hand_landmark_ctx->input_tensor)[3];
		for (i = 0; i < hand_landmark_ctx->max_num_detections; ++i) {
			hand_landmark_ctx->crop_img[i] = ea_tensor_new(EA_U8, crop_img_shape, 0);
		}
		RVAL_OK(init_affine_warp(hand_landmark_ctx));
	} while (0);

	return rval;
}


void hand_landmark_deinit(hand_landmark_ctx_t *hand_landmark_ctx)
{
	uint32_t i = 0;
	if (hand_landmark_ctx) {
		ea_net_free(hand_landmark_ctx->net);
		hand_landmark_ctx->net = NULL;
		ea_tensor_free(hand_landmark_ctx->rgb_img);
		hand_landmark_ctx->rgb_img = NULL;
		for (i = 0; i < hand_landmark_ctx->max_num_detections; ++i) {
			ea_tensor_free(hand_landmark_ctx->crop_img[i]);
			hand_landmark_ctx->crop_img[i] = NULL;
		}
		deinit_affine_warp(hand_landmark_ctx);
	}

	return;
}

static void center_rotate_norm_coordinate(float *x_r, float *y_r,
	float x, float y, float rotation)
{
	// calculate angle between the giving keypoint and the center point
	float rad = std::sqrt(std::pow((x - 0.5f), 2) + std::pow((y - 0.5f), 2));
	float theta = NormalizeRadians(std::atan2(-(y - 0.5f), x - 0.5f));
	float new_theta = NormalizeRadians(theta - rotation);
	*x_r = 0.5f + std::cos(new_theta) * rad;
	*y_r = 0.5f - std::sin(new_theta) * rad;

	return;
}

static void decode_landmark(float *landmark_ptr, float *label,
	float rotation, uint32_t network_input_h, uint32_t network_input_w,
	hand_landmark_result_t *landmark)
{
	int i = 0;
	memset(landmark, 0, sizeof(hand_landmark_result_t));
	landmark->label = *label;
	for (i = 0; i < HAND_LANDMARK_KEYPOINT_NUM; ++i) {
		center_rotate_norm_coordinate(&landmark->keypoints[i].x,
			&landmark->keypoints[i].y,
			landmark_ptr[i * 3] / network_input_w,
			landmark_ptr[i * 3 + 1] / network_input_h,
			rotation);
		landmark->keypoints[i].z = landmark_ptr[i * 3 + 2];
	}

	return;
}

int hand_landmark_run(hand_landmark_ctx_t *hand_landmark_ctx,
	std::vector<palm_position_info_t> &detection_results,
	std::vector<hand_landmark_result_t> &landmarks)
{
	int rval = EA_SUCCESS;
	int j = 0;
	int det_num = 0;
	float score = 0.0f;
	unsigned long i = 0;
	unsigned long step_0 = 0;
	unsigned long step_1 = 0;
	unsigned long step_2 = 0;
	unsigned long debug_time = 0;
	hand_landmark_result_t landmark;
	ea_roi_t crop_pos[HAND_LANDMARK_MAX_NUM];
	cv::Point2f center(ea_tensor_shape(hand_landmark_ctx->input_tensor)[2] / 2,
		ea_tensor_shape(hand_landmark_ctx->input_tensor)[3] / 2);
	cv::Mat rotation_matrix;
	ea_tensor_t *single_tensor = NULL;

	do {
		RVAL_ASSERT(hand_landmark_ctx != NULL);
		RVAL_ASSERT(crop_pos != NULL);
		det_num = std::min((uint32_t)detection_results.size(), hand_landmark_ctx->max_num_detections);
		for (i = 0; i < (unsigned long)det_num; ++i) {
			crop_pos[i].x = (int)(detection_results[i].xmin *
				ea_tensor_shape(hand_landmark_ctx->rgb_img)[EA_W]);
			crop_pos[i].y = (int)(detection_results[i].ymin *
				ea_tensor_shape(hand_landmark_ctx->rgb_img)[EA_H]);
			crop_pos[i].w = (int)(detection_results[i].w *
				ea_tensor_shape(hand_landmark_ctx->rgb_img)[EA_W]);
			crop_pos[i].h = (int)(detection_results[i].h *
				ea_tensor_shape(hand_landmark_ctx->rgb_img)[EA_H]);
		}
		TIME_MEASURE_START(hand_landmark_ctx->debug_en >= TIME_LEVEL);
		RVAL_ASSERT(detection_results.size() < std::numeric_limits<int>::max());
		RVAL_OK(ea_crop_resize(&hand_landmark_ctx->rgb_img, 1, hand_landmark_ctx->crop_img,
			det_num, crop_pos, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
		if (hand_landmark_ctx->debug_en == DEBUG_LEVEL) {
			RVAL_OK(ea_tensor_sync_cache(hand_landmark_ctx->rgb_img, EA_VP, EA_CPU));
			RVAL_OK(ea_tensor_to_image(hand_landmark_ctx->rgb_img, EA_TENSOR_COLOR_MODE_RGB, "before_vproc_rgb.jpg"));
			for (i = 0; i < (unsigned long)det_num; ++i) {
				RVAL_OK(ea_tensor_sync_cache(hand_landmark_ctx->crop_img[i], EA_VP, EA_CPU));
				std::stringstream filename;
				filename << "before_vproc_rotation" << i << ".jpg";
				RVAL_OK(ea_tensor_to_image(hand_landmark_ctx->crop_img[i], EA_TENSOR_COLOR_MODE_RGB, filename.str().c_str()));
			}
		}
		step_0 = ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_C] *
			ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_H] *
			ea_tensor_pitch(hand_landmark_ctx->input_tensor);
		for (i = 0; i < (unsigned long)det_num; ++i) {
			cv::getRotationMatrix2D(center,
				detection_results[i].rotation * 180 / PI, 1).convertTo(rotation_matrix, CV_32FC3);
			EA_R_OK(ea_warp_set_warp_table_from_mat(hand_landmark_ctx->ea_warp,
				&hand_landmark_ctx->params, (float*)rotation_matrix.data));
			single_tensor = ea_tensor_new_from_other_sub(hand_landmark_ctx->input_tensor, i, i + 1);
			EA_R_OK(ea_warp_run(hand_landmark_ctx->ea_warp, hand_landmark_ctx->crop_img[i], single_tensor));
			if (hand_landmark_ctx->debug_en == DEBUG_LEVEL) {
				RVAL_OK(ea_tensor_sync_cache(hand_landmark_ctx->input_tensor, EA_VP, EA_CPU));
				std::stringstream filename;
				filename << "after_vproc_rotation" << i << ".jpg";
				RVAL_OK(ea_tensor_to_image(single_tensor, EA_TENSOR_COLOR_MODE_RGB, filename.str().c_str()));
			}
			ea_tensor_free(single_tensor);
			single_tensor = NULL;
		}
		RVAL_OK(ea_net_forward(hand_landmark_ctx->net, (int)det_num));
		RVAL_OK(ea_tensor_sync_cache(hand_landmark_ctx->landmark, EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(hand_landmark_ctx->score, EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(hand_landmark_ctx->label, EA_VP, EA_CPU));
		TIME_MEASURE_END("LANDMARK VP", hand_landmark_ctx->debug_en >= TIME_LEVEL);
		TIME_MEASURE_START(hand_landmark_ctx->debug_en >= TIME_LEVEL);
		step_0 = ea_tensor_shape(hand_landmark_ctx->score)[EA_C] *
			ea_tensor_shape(hand_landmark_ctx->score)[EA_H] *
			ea_tensor_pitch(hand_landmark_ctx->score);
		step_1 = ea_tensor_shape(hand_landmark_ctx->landmark)[EA_C] *
			ea_tensor_shape(hand_landmark_ctx->landmark)[EA_H] *
			ea_tensor_pitch(hand_landmark_ctx->landmark);
		step_2 = ea_tensor_shape(hand_landmark_ctx->label)[EA_C] *
			ea_tensor_shape(hand_landmark_ctx->label)[EA_H] *
			ea_tensor_pitch(hand_landmark_ctx->label);
		landmarks.clear();
		for (i = 0; i < detection_results.size(); ++i) {
			score = *((float*)((unsigned long)ea_tensor_data(hand_landmark_ctx->score) +
					i * step_0));
			if (score > hand_landmark_ctx->score_threshold) {
				decode_landmark(
					(float*)((unsigned long)ea_tensor_data(hand_landmark_ctx->landmark) +
					i * step_1),
					(float*)((unsigned long)ea_tensor_data(hand_landmark_ctx->label) +
					i * step_2),
					detection_results[i].rotation,
					ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_H],
					ea_tensor_shape(hand_landmark_ctx->input_tensor)[EA_W],
					&landmark);
				for (j = 0; j < HAND_LANDMARK_KEYPOINT_NUM; ++j) {
					landmark.keypoints[j].x = landmark.keypoints[j].x * detection_results[i].w
						+ detection_results[i].xmin;
					landmark.keypoints[j].y = landmark.keypoints[j].y * detection_results[i].h
						+ detection_results[i].ymin;
					landmark.keypoints[j].z = landmark.keypoints[j].z *
						detection_results[i].w;
				}
				landmark.score = score;
				landmarks.push_back(landmark);
			}
		}
		TIME_MEASURE_END("LANDMARK ARM", hand_landmark_ctx->debug_en >= TIME_LEVEL);
	} while (0);

	return rval;
}
