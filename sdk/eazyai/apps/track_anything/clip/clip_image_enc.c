/*******************************************************************************
 * clip_image_enc.c
 *
 * History:
 *  2024/10/24 - [Wei Liu] create file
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <eazyai.h>
#include <eazyai_inf.h>
#include "clip_image_enc.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int clip_image_encoder_init(clip_image_enc_ctx_t *ctx)
{
	int rval = 0;
	clip_image_enc_params_t *params = &ctx->params;
	ea_clip_image_params_t clip_image_enc_params;
	uint8_t *data = NULL;

	do {
		memset(&clip_image_enc_params, 0, sizeof(ea_clip_image_params_t));
		clip_image_enc_params.log_level = params->log_level;
		clip_image_enc_params.model_path = params->clip_image_enc_model_path;
		clip_image_enc_params.max_batch_num = params->max_batch_num; // batch for image encoder
		clip_image_enc_params.disable_output_fp16_2_fp32 = 0; // output dataformat is fp32
		ctx->clip_image_enc = ea_clip_image_enc_init(&clip_image_enc_params);
		EA_R_ASSERT(ctx->clip_image_enc != NULL);

		//clip image input info
		ctx->clip_image_in = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(ctx->clip_image_in != NULL);
		memset(ctx->clip_image_in, 0, sizeof(ea_clip_port_t));
		snprintf(ctx->clip_image_in->port_name, MAX_PORT_STRLEN, "%s", ctx->clip_image_enc->in_info->name);
		ctx->clip_image_in->port = ea_tensor_new(ctx->clip_image_enc->in_info->dtype,
								ctx->clip_image_enc->in_info->shape,
								ctx->clip_image_enc->in_info->pitch);
		EA_R_ASSERT(ctx->clip_image_in->port != NULL);
		ea_tensor_set_data_format(ctx->clip_image_in->port, &ctx->clip_image_enc->in_info->data_format);

		data = (uint8_t *)ea_tensor_data_for_write(ctx->clip_image_in->port, EA_CPU);
		memset(data, 0, sizeof(uint8_t) * ctx->clip_image_enc->in_info->shape[EA_N]*
			ctx->clip_image_enc->in_info->shape[EA_C]*
			ctx->clip_image_enc->in_info->shape[EA_H]*
			ctx->clip_image_enc->in_info->pitch);

		//clip image output info
		ctx->clip_image_out = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(ctx->clip_image_out != NULL);
		memset(ctx->clip_image_out, 0, sizeof(ea_clip_port_t));
		snprintf(ctx->clip_image_out->port_name, MAX_PORT_STRLEN, "%s", ctx->clip_image_enc->out_info->name);
		ctx->clip_image_out->port = ea_tensor_new(ctx->clip_image_enc->out_info->dtype,
								ctx->clip_image_enc->out_info->shape,
								ctx->clip_image_enc->out_info->pitch);
		EA_R_ASSERT(ctx->clip_image_out->port != NULL);

		// clip out_feature_len
		EA_R_ASSERT(ctx->clip_image_enc->out_info->shape[EA_C] == ctx->clip_image_enc->out_info->shape[EA_H] == 1);
		ctx->valid_feature_len = ctx->clip_image_enc->out_info->shape[EA_W];
	} while (0);

	if (rval < 0) {
		clip_image_encoder_deinit(ctx);
	}

	return rval;
}

int clip_image_encoder_vp_forward(clip_image_enc_ctx_t *ctx, int batch_num)
{
	int rval = 0;
	do {
		EA_R_OK(ea_clip_image_enc_inf(ctx->clip_image_enc, ctx->clip_image_in, ctx->clip_image_out, batch_num));
	} while (0);

	return rval;
}

void clip_image_encoder_deinit(clip_image_enc_ctx_t *ctx)
{
	if (ctx) {
		if (ctx->clip_image_in != NULL) {
			if (ctx->clip_image_in->port != NULL) {
				ea_tensor_free(ctx->clip_image_in->port);
				ctx->clip_image_in->port = NULL;
			}
			free(ctx->clip_image_in);
			ctx->clip_image_in = NULL;
		}

		if (ctx->clip_image_out != NULL) {
			if (ctx->clip_image_out->port != NULL) {
				ea_tensor_free(ctx->clip_image_out->port);
				ctx->clip_image_out->port = NULL;
			}
			free(ctx->clip_image_out);
			ctx->clip_image_out = NULL;
		}
		ea_clip_image_enc_deinit(ctx->clip_image_enc);
	}
}
