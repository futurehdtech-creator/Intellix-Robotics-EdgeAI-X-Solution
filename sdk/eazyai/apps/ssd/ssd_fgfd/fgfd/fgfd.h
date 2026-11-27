/*******************************************************************************
 * fgfd.h
 *
 * History:
 *  2020/08/05 - [Qiangqiang Zhang] create file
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

#ifndef __FGFD_H__
#define __FGFD_H__

#ifdef __cplusplus
extern "C" {
#endif

#define FGFD_INPUT_NAME			"input"
#define FGFD_OUTPUT_BOX			"boxes"
#define FGFD_OUTPUT_SCORE		"scores"
#define DEFAULT_KEEP_TOP_K		300

typedef struct bbox_param_s {
	float x_min;
	float y_min;
	float x_max;
	float y_max;
} bbox_param_t;

typedef struct fgfd_net_params_s {
	char *model_path;
	int anchors_num;
	int keep_top_k;
	float conf_threshold;
	float nms_threshold;
	uint32_t priority; /* The range is from 0 to 31. 0:lowest(default), 31:highest */
	uint32_t debug_en;
} fgfd_net_params_t;

typedef struct ea_tensor_s ea_tensor_t;
typedef struct fgfd_net_input_s {
	ea_tensor_t *rgb_tensor;
} fgfd_net_input_t;

typedef struct fgfd_net_result_s {
	bbox_param_t *bbox;
	float *score;
	int det_num;
} fgfd_net_result_t;

typedef struct fgfd_net_ctx_s {
	ea_net_t *net;
	ea_tensor_t *output_bbox_tensor;
	ea_tensor_t *output_score_tensor;

	uint32_t *face_index_array;
	float *score_sort_array;
	bbox_param_t *bbox_sort_array;
	uint32_t *boxes_used_array;

	int anchors_num;
	int keep_top_k;
	float conf_threshold;
	float nms_threshold;
} fgfd_net_ctx_t;

int fgfd_net_init(fgfd_net_ctx_t *fgfd_net_ctx, fgfd_net_params_t *params, fgfd_net_input_t *input);

void fgfd_net_deinit(fgfd_net_ctx_t *fgfd_net_ctx);

int fgfd_net_vp_forward(fgfd_net_ctx_t *fgfd_net_ctx);

int fgfd_net_arm_post_process(fgfd_net_ctx_t *fgfd_net_ctx, fgfd_net_result_t *fgfd_net_result);

#ifdef __cplusplus
}
#endif

#endif

