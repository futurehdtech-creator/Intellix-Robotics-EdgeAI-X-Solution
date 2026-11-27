/*******************************************************************************
 * bodypix.h
 *
 * History:
 *    2020/12/09  - [Junshuai ZHU] created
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

#ifndef __BODYPIX_HPP__
#define __BODYPIX_HPP__

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_POSE_NUM			(20)
#define MAX_NMS_RADIUS			(100.0f)
#define MAX_REFINE_STEPS		(100)
#define MIN_POSE_SCORE_THRES	(0.0f)
#define MAX_POSE_SCORE_THRES	(1.0f)
#define MIN_SEG_SCORE_THRES		(-10.0f)
#define MAX_SEG_SCORE_THRES		(10.0f)
#define EDGE_POINT_NUM			(2)

enum bodypix_keypoint {
  Nose,
  LeftEye,
  RightEye,
  LeftEar,
  RightEar,
  LeftShoulder,
  RightShoulder,
  LeftElbow,
  RightElbow,
  LeftWrist,
  RightWrist,
  LeftHip,
  RightHip,
  LeftKnee,
  RightKnee,
  LeftAnkle,
  RightAnkle,
  KEYPOINT_NUM
};

#define POSE_LINE_NUM ((KEYPOINT_NUM) - 1)
#define DRAW_POSE_LINE_NUM (18)

#ifndef IS_ODD
#define IS_ODD(x) ((x) % 2 == 1)
#endif

#define BODYPIX_CAL_OUTPUT_DIM(x, stride) ((((x) - (IS_ODD(x))) / stride) + (IS_ODD(x)))
#define BODYPIX_CAL_RESIZE_OUTPUT_DIM(x) ((x) - (IS_ODD(x)))
#define PCH_SIZE_IS_NOT_ONE(x) (((x)[EA_N]) * ((x)[EA_C]) * ((x)[EA_H]) != 1)

typedef struct backbone_ctx_s {
	char *net_name;
	char *input_tensor_name;
	char *part_seg_name;
	char *person_seg_name;
	char *kp_heatmap_name;
	char *short_offset_name;
	char *mid_offset_fw_name;
	char *mid_offset_bw_name;

	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *part_seg;
	ea_tensor_t *person_seg;
	ea_tensor_t *kp_heatmap;
	ea_tensor_t *short_offset;
	ea_tensor_t *mid_offset_fw;
	ea_tensor_t *mid_offset_bw;
} backbone_ctx_t;

typedef struct segpost_ctx_s {
	char *net_name;
	char *input_tensor_name;
	char *argmax_name;

	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *argmax;
} segpost_ctx_t;

typedef struct bodypix_ctx_s {
	uint8_t debug_en;
	uint8_t pose_enable;
	uint8_t part_enable;
	uint8_t stride;
	uint32_t pose_max_num;
	uint32_t input_h;
	uint32_t input_w;
	uint32_t output_h;
	uint32_t output_w;
	uint32_t output_resize_h;
	uint32_t output_resize_w;
	uint32_t refine_steps;
	float pose_score_threshold;
	float seg_score_threshold;
	float nms_radius;
	backbone_ctx_t backbone_ctx;
	segpost_ctx_t segpost_ctx;
} bodypix_ctx_t;

typedef struct bodypix_result_s {
	void *person_seg_addr;
	void *part_seg_addr;
	void *kp_heatmap_addr;
	void *short_offset_addr;
	void *mid_offset_addr;
} bodypix_result_t;

typedef struct keypoint_score_s {
	bodypix_point_t keypoint[KEYPOINT_NUM];
	float score;
	uint32_t reserve;
} keypoint_score_t;

const int edge_list[DRAW_POSE_LINE_NUM][EDGE_POINT_NUM] ={
	{Nose, LeftEye},
	{LeftEye, LeftEar},
	{Nose, RightEye},
	{RightEye, RightEar},
	{Nose, LeftShoulder},
	{LeftShoulder, LeftElbow},
	{LeftElbow, LeftWrist},
	{LeftShoulder, LeftHip},
	{LeftHip, LeftKnee},
	{LeftKnee, LeftAnkle},
	{Nose, RightShoulder},
	{RightShoulder, RightElbow},
	{RightElbow, RightWrist},
	{RightShoulder, RightHip},
	{RightHip, RightKnee},
	{RightKnee, RightAnkle},
	{LeftShoulder, RightShoulder},
	{LeftHip, RightHip},
};

int bodypix_init(bodypix_ctx_t *bodypix_ctx);
void bodypix_deinit(bodypix_ctx_t *bodypix_ctx);
int run_bodypix_arm_post_process(bodypix_ctx_t *bodypix_ctx,
	bodypix_result_t *result_buffer, void* clut_idx, int *pose_num,
	keypoint_score_t *keypoint_score);
int run_bodypix_vp_forward(bodypix_ctx_t *bodypix_ctx);

#ifdef __cplusplus
}
#endif

#endif

