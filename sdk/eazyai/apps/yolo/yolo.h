/*******************************************************************************
 * yolo.h
 *
 * History:
 *  2021/03/16 - [Yang Cao] create file
 *  2024/09/23 - [Qiangqiang Zhang] Modified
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

#ifndef _YOLO_H_
#define _YOLO_H_

#ifdef __cplusplus
extern "C" {
#endif


#define YOLO_MAX_LABEL_NUM           (183)
#define YOLO_MAX_LABEL_LEN           (48)
#define YOLO_ANCHOR_NUM              (18)
#define TINY_YOLO_ANCHOR_NUM         (12)
#define YOLO_FEATURE_MAP_NUM         (3)
#define TINY_YOLO_FEATURE_MAP_NUM    (2)
#define MAX_DETECTION_NUM            (256)

typedef struct yolo_params_s {
	int log_level;
	char *model_path;
	char *label_path;
	char *anchor_path;
	const char *input_name;
	int feature_number;
	const char *feature_map_names[YOLO_FEATURE_MAP_NUM];

	int topk;
	float conf_threshold;
	float nms_threshold;
	uint32_t class_num;
	uint32_t use_multi_cls;
	uint32_t use_exp;
} yolo_params_t;

typedef struct ea_tensor_s ea_tensor_t;
typedef struct ea_postproc_input_s ea_postproc_input_t;

typedef struct yolo_ctx_s {
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *feature_map_tensors[YOLO_FEATURE_MAP_NUM];
	void *postp_ctx;
	void *postp_result;
	ea_postproc_input_t *postp_input;
	char labels[YOLO_MAX_LABEL_NUM][YOLO_MAX_LABEL_LEN];
} yolo_ctx_t;

typedef struct bbox_result_s {
	int id;
	float score;
	float x_min;
	float y_min;
	float x_max;
	float y_max;
	char label[YOLO_MAX_LABEL_LEN];
} bbox_result_t;

typedef struct yolo_result_s {
	bbox_result_t bbox[MAX_DETECTION_NUM];
	int valid_det_count;
} yolo_result_t;


void *yolo_init(const yolo_params_t *params);
void yolo_deinit(yolo_ctx_t *yolo_ctx);

ea_tensor_t *yolo_input(yolo_ctx_t *yolo_ctx);
int yolo_vp_forward(yolo_ctx_t *yolo_ctx);
int yolo_arm_postproc(yolo_ctx_t *yolo_ctx, yolo_result_t *result);

#ifdef __cplusplus
}
#endif

#endif
