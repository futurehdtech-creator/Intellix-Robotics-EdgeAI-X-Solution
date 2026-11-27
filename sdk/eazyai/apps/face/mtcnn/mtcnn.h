/*******************************************************************************
 * mtcnn.h
 *
 * History:
 *  2020/08/06 - [Du You] create file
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

#ifndef _MTCNN_H_
#define _MTCNN_H_

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_PNET_NUM							16
#define MTCNN_MAX_OUT_NUM						100
#define MTCNN_PNET_INPUT_NAME					"data"
#define MTCNN_PNET_CLS_PROB_NAME				"prob1"
#define MTCNN_PNET_BBOX_PRED_NAME				"conv4-2"
#define MTCNN_RNET_INPUT_NAME					"data"
#define MTCNN_RNET_CLS_PROB_NAME				"prob1"
#define MTCNN_RNET_BBOX_PRED_NAME				"conv5-2"
#define MTCNN_ONET_INPUT_NAME					"data"
#define MTCNN_ONET_CLS_PROB_NAME				"prob1"
#define MTCNN_ONET_BBOX_PRED_NAME				"conv6-2"
#define MTCNN_ONET_LANDMARK_PRED_NAME			"conv6-3"

typedef struct ea_tensor_s ea_tensor_t;

struct mtcnn_s {
	int pnet_max_nms_out;
	int rnet_max_nms_out;
	float pnet_nms_threshold;
	float all_pnet_nms_threshold;
	float rnet_nms_threshold;
	float onet_nms_threshold;
	float pnet_score_threshold;
	float rnet_score_threshold;
	float onet_score_threshold;

	ea_tensor_t *img_tensor;
	ea_net_t *pnet[MAX_PNET_NUM];
	int pnet_valid_count;
	ea_tensor_t *pnet_input_tensor[MAX_PNET_NUM];
	ea_tensor_t *pnet_cls_prob_tensor[MAX_PNET_NUM];
	ea_tensor_t *pnet_bbox_pred_tensor[MAX_PNET_NUM];
	ea_net_t *rnet;
	ea_tensor_t *rnet_input_tensor;
	ea_tensor_t *rnet_cls_prob_tensor;
	ea_tensor_t *rnet_bbox_pred_tensor;
	ea_net_t *onet;
	ea_tensor_t *onet_input_tensor;
	ea_tensor_t *onet_cls_prob_tensor;
	ea_tensor_t *onet_bbox_pred_tensor;
	ea_tensor_t *onet_landmark_pred_tensor;

	float *pnet_bbox_x1y1x2y2score;
	int pnet_bbox_count;
	float *rnet_input_bbox_x1y1x2y2;
	float *rnet_bbox_x1y1x2y2score;
	int rnet_bbox_count;
	float *onet_input_bbox_x1y1x2y2;
	float *onet_bbox_x1y1x2y2score;
	int onet_bbox_count;
	float *onet_landmarks;
};
typedef struct mtcnn_s mtcnn_t;

typedef struct mtcnn_params_s {
	int log_level;
	const char *model_dir;
	int pnet_max_nms_out;
	int rnet_max_nms_out;
	float pnet_nms_threshold;
	float all_pnet_nms_threshold;
	float rnet_nms_threshold;
	float onet_nms_threshold;
	float pnet_score_threshold;
	float rnet_score_threshold;
	float onet_score_threshold;
	float fov_aspect_ratio;
	int image_width;
	int image_height;
} mtcnn_params_t;

int mtcnn_init(mtcnn_t *mtcnn, const mtcnn_params_t *params);
void mtcnn_deinit(mtcnn_t *mtcnn);
ea_tensor_t *mtcnn_input(mtcnn_t *mtcnn);
int mtcnn_update_input(mtcnn_t *mtcnn, ea_tensor_t *input);
int mtcnn_forward(mtcnn_t *mtcnn);	/*!< partly accelerated by VP */

typedef struct mtcnn_det_s {
	float score;
	float x_start;	/*!< normalized value */
	float y_start;
	float x_end;
	float y_end;
	float landmarks[5][2];
} mtcnn_det_t;

typedef struct  mtcnn_result_s {
	mtcnn_det_t detections[MTCNN_MAX_OUT_NUM];
	int valid_det_count;
} mtcnn_result_t;

int mtcnn_post_process(mtcnn_t *mtcnn, mtcnn_result_t *result);

#ifdef __cplusplus
}
#endif

#endif
