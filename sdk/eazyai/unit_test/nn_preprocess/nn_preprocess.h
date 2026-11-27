/*******************************************************************************
 * nn_preprocess.h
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

#ifndef _NN_PREPROCESS_H_
#define _NN_PREPROCESS_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef enum nn_prep_type_e {
	NN_PREP_YUV2RGB_NV12 = 0,
	NN_PREP_YUV2BGR_NV12,
	NN_PREP_YUV2GRAY_NV12,
	NN_PREP_YUV2YUV_NV12,
	NN_PREP_BGR2BGR,
	NN_PREP_BGR2GRAY,
	NN_PREP_BGR2RGB,
	NN_PREP_RGB2BGR,
	NN_PREP_RGB2GRAY,
	NN_PREP_RGB2RGB,
	NN_PREP_CROP_RGB,
	NN_PREP_CROP_BGR,
	NN_PREP_CROP_GRAY,
} nn_prep_type_t;

typedef struct nn_prep_params_s {
	ea_device_t device[NN_MAX_PORT_NUM];
	nn_img_color_format_t in_color_format[NN_MAX_PORT_NUM];
	nn_img_color_format_t out_color_format[NN_MAX_PORT_NUM];
	char port_name[NN_MAX_PORT_NUM][MAX_STR_LEN + 1];
	ea_roi_t roi[NN_MAX_PORT_NUM];
	int multi_in_num;
	int log_level;
} nn_prep_params_t;

typedef struct nn_prep_ctx_type_s {
	nn_prep_params_t params;
} nn_prep_ctx_t;

nn_prep_ctx_t *nn_prep_init(nn_prep_params_t *params);
int nn_prep_process(nn_prep_ctx_t *ctx, ea_tensor_t *src, ea_tensor_t **dst, nn_prep_type_t prep_type, int index);
void nn_prep_deinit(nn_prep_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif
