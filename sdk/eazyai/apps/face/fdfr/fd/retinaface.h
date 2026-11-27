/*******************************************************************************
 * retinaface.h
 *
 * History:
 *  2020/07/17 - [Du You] create file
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

#ifndef _RETINAFACE_H_
#define _RETINAFACE_H_

#ifdef __cplusplus
extern "C" {
#endif

#define RETINAFACE_MAX_OUT_NUM					100
#define RETINAFACE_MODEL_FILE_NAME				"onnx_retinaface_cavalry.bin"
#define RETINAFACE_INPUT_NAME					"data"
#define RETINAFACE_CLS_PROB_STRIDE32_NAME		"face_rpn_cls_prob_reshape_stride32"
#define RETINAFACE_BBOX_PRED_STRIDE32_NAME		"face_rpn_bbox_pred_stride32"
#define RETINAFACE_LANDMARK_PRED_STRIDE32_NAME	"face_rpn_landmark_pred_stride32"
#define RETINAFACE_CLS_PROB_STRIDE16_NAME		"face_rpn_cls_prob_reshape_stride16"
#define RETINAFACE_BBOX_PRED_STRIDE16_NAME		"face_rpn_bbox_pred_stride16"
#define RETINAFACE_LANDMARK_PRED_STRIDE16_NAME	"face_rpn_landmark_pred_stride16"
#define RETINAFACE_CLS_PROB_STRIDE8_NAME		"face_rpn_cls_prob_reshape_stride8"
#define RETINAFACE_BBOX_PRED_STRIDE8_NAME		"face_rpn_bbox_pred_stride8"
#define RETINAFACE_LANDMARK_PRED_STRIDE8_NAME	"face_rpn_landmark_pred_stride8"

#define RETINAFACE_STRIDE_NUM					3
#define RETINAFACE_ANCHOR_NUM					2

typedef struct ea_tensor_s ea_tensor_t;

struct retinaface_s {
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *cls_prob_tensor[RETINAFACE_STRIDE_NUM];
	ea_tensor_t *bbox_pred_tensor[RETINAFACE_STRIDE_NUM];
	ea_tensor_t *landmark_pred_tensor[RETINAFACE_STRIDE_NUM];
	float nms_threshold;
	float conf_threshold;
};
typedef struct retinaface_s retinaface_t;

typedef struct retinaface_params_s {
	int log_level;
	const char *model_path;
	const char *input_name;
	const char *prob_s8;
	const char *bbox_s8;
	const char *landmark_s8;
	const char *prob_s16;
	const char *bbox_s16;
	const char *landmark_s16;
	const char *prob_s32;
	const char *bbox_s32;
	const char *landmark_s32;
	float conf_threshold;	/*!< the threshold for detections */
	float nms_threshold;	/*!< the threshold for nms */
} retinaface_params_t;

int retinaface_init(retinaface_t *retinaface, const retinaface_params_t *params);
void retinaface_deinit(retinaface_t *retinaface);
ea_tensor_t *retinaface_input(retinaface_t *retinaface);
int retinaface_vp_forward(retinaface_t *retinaface);	/*!< accelerated by VP */

typedef struct retinaface_det_s {
	float score;
	float x_start;	/*!< normalized value */
	float y_start;
	float x_end;
	float y_end;
	float landmarks[5][2];
} retinaface_det_t;

typedef struct  retinaface_result_s {
	retinaface_det_t detections[RETINAFACE_MAX_OUT_NUM];
	int valid_det_count;
} retinaface_result_t;

int retinaface_arm_post_process(retinaface_t *retinaface, retinaface_result_t *result);

#ifdef __cplusplus
}
#endif

#endif
