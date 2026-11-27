/*******************************************************************************
 * nn_postprocess.h
 *
 * History:
 *  2023/02/24  - [Yang Cao] created
 *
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

#ifndef _NN_POSTPROCESS_H_
#define _NN_POSTPROCESS_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef struct nn_postp_params_s {
	// Parameters for nn arm task initialization.
	const char *arm_nn_name;
	const char *lua_file_path;
	ea_tensor_t *input;
	vp_output_t *vp_output;
	run_mode_t mode;
	char *output_dir;
	char *extra_input;
	ea_roi_t roi;
	ea_display_t *display;
	int f_result;

	// Parameters for postprocessing process.
	int enable_pyramid_flag;
	int enable_fsync_flag;
	int img_src_id;

	// Labels for nn arm task
	nn_label_t *labels;
	int class_num;

	// Misc parameter
	int log_level;
} nn_postp_params_t;

typedef struct nn_postp_ctx_type_s {
	nn_arm_context_t nn_arm_ctx;
	nn_postp_params_t params;
} nn_postp_ctx_type_t;

nn_postp_ctx_type_t *nn_postp_init(nn_postp_params_t *params);
void nn_postp_deinit(nn_postp_ctx_type_t *ctx);
int nn_postp_process(nn_postp_ctx_type_t *ctx, vp_output_t *vp_output, ea_img_resource_data_t *img, ea_tensor_t *bgr);

#ifdef __cplusplus
}
#endif
#endif
