/*******************************************************************************
 * palm_detection.hpp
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

#ifndef __PALM_DETECTION_H__
#define __PALM_DETECTION_H__

#define PALM_DETECTION_FEATUREMAP_LAYER_NUM		(4)
#define PALM_DETECTION_MIN_SCORE_THRES			(0.6f)
#define PALM_DETECTION_MIN_SUPPRESSION_THRES	(0.2f)
#define PALM_DTECTION_ANCHOR_STRIDES			{8, 16 ,16, 16}
#define PALM_DETECTION_ANCHOR_OFFSET_X			(0.5f)
#define PALM_DETECTION_ANCHOR_OFFSET_Y			(0.5f)
#define PALM_DETECTION_NUM_CLASSES				(1)
#define PALM_DETECTION_NUM_BOXES				(896)
#define PALM_DETECTION_NUM_COORDS				(18)
#define PALM_DETECTION_BOX_COORD_OFFSET			(0)
#define PALM_DETECTION_KEYPOINT_COORD_OFFSET	(4)
#define PALM_DETECTION_IS_SIGMOID_SCORE			(1)
#define PALM_DETECTION_SCORE_CLIPPING_THRESH	(100.0f)
#define PALM_DETECTION_REVERSE_OUTPUT_ORDER		(1)
#define PALM_DETECTION_COORDINATE_SCALE			(128.0f)
#define PALM_DETECTION_NUM_KEYPOINTS	(7)
#define PALM_DETECTION_START_IDX		(0)
#define PALM_DETECTION_END_IDX			(2)
#define PALM_DETECTION_BBOX_SCALE_W		(2.6f)
#define PALM_DETECTION_BBOX_SCALE_H		(2.6f)
#define PALM_DETECTION_SHIFT_X			(0.0f)
#define PALM_DETECTION_SHIFT_Y			(-0.5f)
#define PALM_DETECTION_SQUARE_LONG		(1)
#define PALM_DETECTION_TARGET_DEGREE	(90)

typedef struct palm_detect_anchor_s {
	float x;
	float y;
	float w;
	float h;
} palm_detect_anchor_t;

typedef struct palm_keypoint_s {
	float x;
	float y;
} palm_keypoint_t;

typedef struct palm_detection_s {
	float xmin;
	float ymin;
	float w;
	float h;
	int label;
	int reserve;
	float score;
	float rotation;
	palm_keypoint_t keypoints[PALM_DETECTION_NUM_KEYPOINTS];
} palm_detection_t;

typedef struct palm_detection_ctx_s {
	// Anchor box generation param
	float anchor_offset_x;
	float anchor_offset_y;
	int strides[PALM_DETECTION_FEATUREMAP_LAYER_NUM];
	std::vector<palm_detect_anchor_t> *anchors;

	// Decode bbox
	int num_classes;
	int num_boxes;
	int num_coords;
	int box_coord_offset;
	int keypoint_coord_offset;
	int reverse_output_order;
	int num_keypoints;
	int is_sigmoid_score;
	float score_clipping_thresh;
	float min_score_thresh;
	float x_scale;
	float y_scale;
	float h_scale;
	float w_scale;

	// NMS
	uint32_t max_num_detections;
	float min_suppression_threshold;

	// Coordinate transform
	int target_degree;
	int square_long;
	int start_idx;
	int end_idx;
	float bbox_scale_w;
	float bbox_scale_h;
	float shift_x;
	float shift_y;

	// Network
	int priority;
	uint32_t debug_en;
	char *net_name;
	char *input_tensor_name;
	char *score_name;
	char *detection_name;
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *score;
	ea_tensor_t *detection;
} palm_detection_ctx_t;

int palm_detection_init(palm_detection_ctx_t *palm_detection_ctx);
void palm_detection_deinit(palm_detection_ctx_t *palm_detection_ctx);
int palm_detection_run(palm_detection_ctx_t *palm_detection_ctx,
	ea_tensor_t *img_tensor, std::vector<palm_detection_t> &output_detections);
int gen_anchor_box(palm_detection_ctx_t *palm_detection_ctx,
	std::vector<palm_detect_anchor_t> &anchors);


#endif

