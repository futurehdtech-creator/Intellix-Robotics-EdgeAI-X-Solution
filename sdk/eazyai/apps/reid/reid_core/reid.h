/*******************************************************************************
 * reid.h
 *
 * History:
 *  2024/01/24 - [Sikun Liu] create file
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

#ifndef _REID_H_
#define _REID_H_

#include <eazyai.h>

#ifdef __cplusplus
extern "C" {
#endif

#define REID_FEATURE_SIZE (768)

typedef struct reid_backbone_s {
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *output_tensor;
	float out_feature[REID_FEATURE_SIZE];
	int input_width;
	int input_height;
	int output_dim;
} reid_backbone_t;

int reid_init(reid_backbone_t *reid_backbone_ctx, const char *model_path, int log_level);
int reid_vp_forward(reid_backbone_t *reid_backbone_ctx);
int reid_get_feature_data(reid_backbone_t *reid_backbone_ctx, float *data);
ea_tensor_t *reid_input(reid_backbone_t *reid_backbone_ctx);
void reid_deinit(reid_backbone_t *reid_backbone_ctx);

#ifdef __cplusplus
}
#endif

#endif