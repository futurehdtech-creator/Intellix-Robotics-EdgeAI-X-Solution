/*******************************************************************************
 * bytetrack_backbone.h
 *
 * History:
 *  2020/12/14  - [Du You] created
 *  2022/10/24  - [Qiangqiang Zhang] modified
 *
 *
 * Copyright (c) 2022 Ambarella International LP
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


#ifndef _BYTETRACK_BACKBONE_H_
#define _BYTETRACK_BACKBONE_H_

#ifdef __cplusplus
extern "C" {
#endif

#define BYTETRACK_BACKBONE_MAX_LABEL_NUM	80
#define BYTETRACK_BACKBONE_MAX_LABEL_LEN	32
#define BYTETRACK_BACKBONE_MAX_OUT_NUM		200

#define BYTETRACK_BACKBONE_STRIDE_NUM	3
#define BYTETRACK_BACKBONE_STRIDE_1		8
#define BYTETRACK_BACKBONE_STRIDE_2		16
#define BYTETRACK_BACKBONE_STRIDE_3		32

typedef struct ea_tensor_s ea_tensor_t;

typedef struct bytetrack_backbone_s {
	char labels[BYTETRACK_BACKBONE_MAX_LABEL_NUM][BYTETRACK_BACKBONE_MAX_LABEL_LEN];
	int valid_label_count;
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *output_tensor;
	float nms_threshold;
	float conf_threshold;
	int class_agnostic;

	int strides[BYTETRACK_BACKBONE_STRIDE_NUM];
	int hw[BYTETRACK_BACKBONE_STRIDE_NUM * 2];
} bytetrack_backbone_t;

typedef struct bytetrack_backbone_params_s {
	int log_level;

	const char *model_path;
	const char *input_name;
	const char *output_name;

	float conf_threshold;	/*!< the threshold for filter_bboxes */
	float nms_threshold;	/*!< the threshold for nms */
	int class_agnostic;		/*!< use multi class or best class in post process. 0=multi class, 1=best class */
} bytetrack_backbone_params_t;

int bytetrack_backbone_init(bytetrack_backbone_t *bytetrack_backbone, const bytetrack_backbone_params_t *params);
void bytetrack_backbone_deinit(bytetrack_backbone_t *bytetrack_backbone);
ea_tensor_t *bytetrack_backbone_input(bytetrack_backbone_t *bytetrack_backbone);
int bytetrack_backbone_vp_forward(bytetrack_backbone_t *bytetrack_backbone);

typedef struct bytetrack_backbone_det_s {
	float score;
	int id;
	char label[BYTETRACK_BACKBONE_MAX_LABEL_LEN];
	float x_start; // normalized value
	float y_start;
	float x_end;
	float y_end;
} bytetrack_backbone_det_t;

typedef struct  bytetrack_backbone_result_s {
	bytetrack_backbone_det_t detections[BYTETRACK_BACKBONE_MAX_OUT_NUM];
	int valid_det_count;
} bytetrack_backbone_result_t;

int bytetrack_backbone_arm_post_process(bytetrack_backbone_t *bytetrack_backbone, bytetrack_backbone_result_t *result);

#ifdef __cplusplus
}
#endif

#endif

