/*******************************************************************************
 * bevdet_draw.h
 *
 * History:
 *  2024/01/09  - [Qiangqiang Zhang] created
 *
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

#ifndef __BEVDET_DRAW_H__
#define __BEVDET_DRAW_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "bevdet_prepare_data.h"
#include "eazyai_inf.h"


typedef struct draw_params_s {
	int src_width;
	int src_height;
	int camera_num;

	float bbox_coder_post_center_range_x_min;
	float bbox_coder_post_center_range_y_min;
	float bbox_coder_post_center_range_z_min;
	float bbox_coder_post_center_range_x_max;
	float bbox_coder_post_center_range_y_max;
	float bbox_coder_post_center_range_z_max;

	int log_level;
} draw_params_t;

typedef struct bevdet_draw_info_s {
	// from input file
	uint8_t *imgs_for_show;
	float *cam2ego_trans;
	float *cam2ego_rots;
	float *camera2image;
	float *point_cloud;

	// add the final result
	int bevdet_det_num;
	ea_bevdet_box_t final_results[EA_BEVDET_MAX_DETECT_NUM];

	// time
	unsigned long inf_time;
	unsigned long postproc_time;

	// thread
	volatile int write_draw_buf_flag;
} bevdet_draw_info_t;


int init_vout_drawer(int frame_buffer_id, draw_params_t *draw_params, scene_data_info_t *prepare_data_info);

void deinit_vout_drawer(void);

void *draw_result_func(void *arg);

bevdet_draw_info_t *get_bevdet_draw_info(void);

pthread_mutex_t *get_draw_result_lock(void);

pthread_cond_t *get_read_draw_buf_cond(void);


#ifdef __cplusplus
}
#endif

#endif

