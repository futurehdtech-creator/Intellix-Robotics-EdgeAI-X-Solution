/*******************************************************************************
 * robust_video_matting.h
 *
 * History:
 *  2020/09/28 - [Du You] create file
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

#ifndef _ROBUST_VIDEO_MATTING_H_
#define _ROBUST_VIDEO_MATTING_H_

#ifdef __cplusplus
extern "C" {
#endif

#define ROBUST_VIDEO_MATTING_RECURRENT_PORT_NUM	4

typedef struct ea_tensor_s ea_tensor_t;

struct robust_video_matting_s {
	ea_net_t *net;
	ea_tensor_t *src_tensor;
	ea_tensor_t *alpha_tensor;
	ea_tensor_t *recurrent_input_tensors[ROBUST_VIDEO_MATTING_RECURRENT_PORT_NUM];
	ea_tensor_t *recurrent_output_tensors[ROBUST_VIDEO_MATTING_RECURRENT_PORT_NUM];
	const char *alpha_name;
};
typedef struct robust_video_matting_s robust_video_matting_t;

typedef struct robust_video_matting_params_s {
	int log_level;

	const char *model_path;
	const char *label_path;
	const char *src_name;
	const char *alpha_name;
	const char *recurrent_input_names[ROBUST_VIDEO_MATTING_RECURRENT_PORT_NUM];
	const char *recurrent_output_names[ROBUST_VIDEO_MATTING_RECURRENT_PORT_NUM];
} robust_video_matting_params_t;

int robust_video_matting_init(robust_video_matting_t *robust_video_matting, const robust_video_matting_params_t *params);
void robust_video_matting_deinit(robust_video_matting_t *robust_video_matting);
ea_tensor_t *robust_video_matting_input(robust_video_matting_t *robust_video_matting);
ea_tensor_t *robust_video_matting_output_alpha(robust_video_matting_t *robust_video_matting);
int robust_video_matting_update_output_alpha(robust_video_matting_t *robust_video_matting, ea_tensor_t *output);
int robust_video_matting_vp_forward(robust_video_matting_t *robust_video_matting);

#ifdef __cplusplus
}
#endif

#endif
