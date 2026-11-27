/*******************************************************************************
 * hand_detection.h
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


#ifndef _HAND_DET_H_
#define _HAND_DET_H_

#ifdef __cplusplus
extern "C" {
#endif

#define HAND_DET_MAX_STR_LEN		(256)
#define HAND_DET_MAX_OUT_NUM		(10)
#define HAND_DET_CLASS_NUM			(1)   // only for hand
#define YOLO_FEATURE_MAP_NUM		(3)   // for yolov5
#define YOLO_ANCHOR_NUM				(18)


typedef struct bbox_result_s {
	float score;
	int id;
	char label[HAND_DET_MAX_STR_LEN];
	float x_start;
	float y_start;
	float x_end;
	float y_end;
} bbox_result_t;

typedef struct hand_det_result_s {
	bbox_result_t detections[HAND_DET_MAX_OUT_NUM];
	int valid_det_count;
} hand_det_result_t;

typedef struct hand_det_ctx_s {
	uint32_t log_level;
	uint32_t use_multi_cls;
	uint32_t top_k;
	float conf_threshold;
	float nms_threshold;
	int file_mode;  //0 or 1

	char *model_path;
	char *input_name;
	char *feature_map_32;
	char *feature_map_16;
	char *feature_map_8;

	uint32_t anchor_num;
	float *anchors;

	// Preprocess
	ea_tensor_t *rgb_img;

	// Network
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *output_tensor[YOLO_FEATURE_MAP_NUM];
} hand_det_ctx_t;


int hand_det_init(hand_det_ctx_t *hand_det_ctx);
void hand_det_deinit(hand_det_ctx_t *hand_det_ctx);
int hand_det_run(hand_det_ctx_t *hand_det_ctx, ea_tensor_t *img_tensor, hand_det_result_t *result);


#ifdef __cplusplus
}
#endif

#endif

