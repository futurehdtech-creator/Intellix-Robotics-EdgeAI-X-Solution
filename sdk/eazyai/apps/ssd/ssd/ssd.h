/*******************************************************************************
 * ssd.h
 *
 * History:
 *  2020/07/28 - [Qiangqiang Zhang] create file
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

#ifndef __SSD_H__
#define __SSD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "eazyai.h"
#include "eazyai_postprocess.h"

#define IN
#define OUT
#define SSD_NET_MAX_LABEL_NUM		(128)
#define SSD_NET_MAX_LABEL_LEN		(64)
#define SSD_NET_MAX_DET_NUM			(128)

typedef struct ssd_net_params_s {
	const char *model_path;
	const char *priorbox_path;
	const char *label_path;
	const char *input_name;
	const char *output_loc;
	const char *output_conf;

	// net
	int abort_if_preempted;
	uint32_t priority; /* The range is from 0 to 31. 0:lowest(default), 31:highest */
	uint32_t nnctrl_print_time;

	// postproc
	float conf_threshold;
	uint32_t nms_top_k;  // Specify num to run NMS
	uint32_t keep_top_k;
	float nms_threshold;
	uint32_t background_label_id;
	uint32_t class_num;
	uint32_t unnormalized;
	uint32_t thread_num;
	// EA_P_BOX_CXCYWH  --> [Xcenter, Ycenter, Width, Height]
	// EA_P_BOX_XYXY  --> [Xmin, Ymin, Xmax, Ymax]
	// EA_P_BOX_YXYX  --> [Ymin, Xmin, Ymax, Xmax]
	ea_postproc_box_coord_type_t box_coord_type;
	ea_postp_ssd_priorbox_format_t priorbox_scale_factors;

	uint32_t debug_en;
} ssd_net_params_t;

typedef struct ssd_net_ctx_s {
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *output_loc_tensor;
	ea_tensor_t *output_conf_tensor;
	char labels[SSD_NET_MAX_LABEL_NUM][SSD_NET_MAX_LABEL_LEN];

	void *postp_ctx;
	uint32_t thread_num;
	ea_postp_ssd_priorbox_format_t priorbox_scale_factors;
	ea_postproc_input_t postp_input;
	ea_postproc_detection_bbox_t postp_result[SSD_NET_MAX_DET_NUM];

	uint32_t debug_en;
} ssd_net_ctx_t;

typedef struct bbox_result_s {
	int id;
	float score;
	float x_min;
	float y_min;
	float x_max;
	float y_max;
	char label[SSD_NET_MAX_LABEL_LEN];
} bbox_result_t;

typedef struct ssd_net_final_result_s {
	bbox_result_t bbox[SSD_NET_MAX_DET_NUM];
	int valid_det_count;
} ssd_net_final_result_t;


void *ssd_net_init(ssd_net_params_t *params);

void ssd_net_deinit(ssd_net_ctx_t *ssd_net_ctx);

int ssd_net_run_vp_forward(ssd_net_ctx_t *ssd_net_ctx);

int ssd_net_run_arm_postproc(IN ssd_net_ctx_t *ssd_net_ctx, IN uint8_t *loc_dram_addr,
	IN uint8_t *conf_dram_addr, OUT ssd_net_final_result_t *ssd_net_result);

#ifdef __cplusplus
}
#endif

#endif

