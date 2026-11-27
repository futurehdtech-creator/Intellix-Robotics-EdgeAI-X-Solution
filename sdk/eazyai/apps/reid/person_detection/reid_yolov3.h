/*******************************************************************************
 * reid_yolov3.h
 *
 * History:
 *  2022/05/10 - [Yang Cao] create file
 *  2024/01/10  - [Sikun Liu] modified
 *
 * Copyright (c) 2024 Ambarella International LP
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

#ifndef _REID_YOLOV3_H_
#define _REID_YOLOV3_H_

#include <eazyai.h>
#ifdef __cplusplus
extern "C" {
#endif

#define MAX_BOX_NUM (1000)
#define MAX_LABEL_LEN (32)

typedef struct dproc_box_result_s {
	char label[MAX_LABEL_LEN];
	int valid;
	float score;
	float score_reid;
	float x_min;
	float y_min;
	float x_max;
	float y_max;
	ea_16_colors_t box_color;
} box_result_t;

typedef struct yolov3_results_s {
	int box_num;
	box_result_t boxes[MAX_BOX_NUM];
} boxes_result_t;

typedef struct yolov3_s {
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *feature_map_16;
	ea_tensor_t *feature_map_8;
	int input_width;
	int input_height;
	float conf_threshold;
} yolov3_t;

int yolov3_person_init(yolov3_t *yolov3_ctx, const char *model_path, const float conf_threshold, int log_level);
int yolov3_vp_forward(yolov3_t *yolov3_ctx);
ea_tensor_t *yolov3_input(yolov3_t *yolov3_ctx);
int yolov3_arm_post_process(yolov3_t *yolov3_ctx, boxes_result_t *results);
void yolov3_person_deinit(yolov3_t *yolov3_ctx);

#ifdef __cplusplus
}
#endif

#endif
