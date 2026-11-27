/*******************************************************************************
 * hand_landmark.hpp
 *
 * History:
 *    2021/03/31  - [Junshuai ZHU] created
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

#ifndef __HAND_LANDMARK_H__
#define __HAND_LANDMARK_H__

#define HAND_LANDMARK_MAX_NUM			(10lu)
#define HAND_LANDMARK_EDGE_POINT_NUM	(2)
#define HAND_LANDMARK_EDGE_NUM			(21)
#define HAND_LANDMARK_ROTATION_MATRIX_SIZE	(6)
#define HAND_LANDMARK_DEFAULT_SCORE_THRES	(0.9f)

enum hand_landmark_keypoint {
	WRIST,
	THUMB_CMC,
	THUMB_MCP,
	THUMB_IP,
	THUMB_TIP,
	INDEX_FINGER_MCP,
	INDEX_FINGER_PIP,
	INDEX_FINGER_DIP,
	INDEX_FINGER_TIP,
	MIDDLE_FINGER_MCP,
	MIDDLE_FINGER_PIP,
	MIDDLE_FINGER_DIP,
	MIDDLE_FINGER_TIP,
	RING_FINGER_MCP,
	RING_FINGER_PIP,
	RING_FINGER_DIP,
	RING_FINGER_TIP,
	PINKY_MCP,
	PINKY_PIP,
	PINKY_DIP,
	PINKY_TIP,
	HAND_LANDMARK_KEYPOINT_NUM
};

typedef struct hand_landmark_keypoint_s {
	float x;
	float y;
	float z;
	float reserve;
} hand_landmark_keypoint_t;

typedef struct hand_landmark_result_s {
	float score;
	float label;
	hand_landmark_keypoint_t keypoints[HAND_LANDMARK_KEYPOINT_NUM];
} hand_landmark_result_t;

typedef struct palm_position_info_s {
	float xmin;
	float ymin;
	float w;
	float h;
	float rotation;
	float reserve;
} palm_position_info_t;

typedef struct hand_landmark_ctx_s {
	// Controls
	uint32_t debug_en;
	uint32_t max_num_detections;
	uint32_t image_input_h;
	uint32_t image_input_w;
	int priority;
	float score_threshold;

	// Preprocess
	ea_tensor_t *rgb_img;
	ea_tensor_t *crop_img[HAND_LANDMARK_MAX_NUM];
	ea_warp_params_t params;
	ea_warp_t *ea_warp;

	// Network
	char *net_name;
	char *input_tensor_name;
	char *landmark_name;
	char *score_name;
	char *label_name;
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *landmark;
	ea_tensor_t *score;
	ea_tensor_t *label;
} hand_landmark_ctx_t;

int hand_mark_init(hand_landmark_ctx_t *hand_landmark_ctx);
void hand_landmark_deinit(hand_landmark_ctx_t *hand_landmark_ctx);
int hand_landmark_run(hand_landmark_ctx_t *hand_landmark_ctx,
	std::vector<palm_position_info_t> &detection_results,
	std::vector<hand_landmark_result_t> &landmarks);

#endif

