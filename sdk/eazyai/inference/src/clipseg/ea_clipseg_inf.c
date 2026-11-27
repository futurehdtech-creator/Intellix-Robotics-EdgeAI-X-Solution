/*******************************************************************************
 * ea_clipseg_inf.c
 *
 * History:
 *  2024/10/24  - [Ying-Jie Xue] created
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


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <eazyai.h>
#include <eazyai_inf.h>


#define CLIPSEG_IMAGE_IN_NUM       (1)
#define CLIPSEG_IMAGE_OUT_NUM      (3)
#define CLIPSEG_DECODER_IN_NUM     (4)
#define CLIPSEG_DECODER_OUT_NUM    (1)

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

ea_clipseg_image_enc_t *ea_clipseg_image_enc_init(const ea_clipseg_image_params_t *params)
{
	int rval = EA_SUCCESS;
	int i = 0, in_num = 0, out_num = 0;
	ea_net_params_t net_param;
	const char *input_name = NULL;
	const char *output_name = NULL;
	ea_clipseg_image_enc_t *ctx = NULL;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_clipseg_image_enc_t *)malloc(sizeof(ea_clipseg_image_enc_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_clipseg_image_enc_t));
		ctx->in_info = (ea_clipseg_port_msg_t *)malloc(sizeof(ea_clipseg_port_msg_t));
		EA_R_ASSERT(ctx->in_info != NULL);
		memset(ctx->in_info, 0, sizeof(ea_clipseg_port_msg_t));
		ctx->out_info = (ea_clipseg_port_msg_t *)malloc(3 * sizeof(ea_clipseg_port_msg_t));
		EA_R_ASSERT(ctx->out_info != NULL);
		memset(ctx->out_info, 0, 3 * sizeof(ea_clipseg_port_msg_t));

		memset(&net_param, 0, sizeof(net_param));
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = params->disable_output_fp16_2_fp32;
		if (ea_env_arch() == EA_ENV_ARCH_N1) {
			if (params->nvp_affinity) {
				EA_LOG_NOTICE("The following are the specified states of NVPs:\n\t\tNVP0[%s], NVP1[%s], NVP2[%s], NVP3[%s], NVP4[%s], NVP5[%s]\n",
					(params->nvp_affinity & (0x1) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x2) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x4) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x8) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x10) ? "Enable": "Disable"),
					(params->nvp_affinity & (0x20) ? "Enable": "Disable"));
			} else {
				EA_LOG_NOTICE("NVPs will be randomly activated based on actual status\n");
			}
		}
		net_param.nvp_affinity = params->nvp_affinity;

		ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(ctx->net)->verbose_print = 1;
		}

		EA_R_OK(ea_net_load(ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, params->max_batch_num));
		in_num = ea_net_input_num(ctx->net);
		EA_R_ASSERT(in_num == CLIPSEG_IMAGE_IN_NUM);

		EA_LOG_DEBUG("network input:\n");
		ea_tensor_t *input = ea_net_input_by_index(ctx->net, 0);
		EA_R_ASSERT(input != NULL);
		input_name = ea_net_input_name(ctx->net, 0);
		EA_R_ASSERT(input_name != NULL);

		snprintf(ctx->in_info->name, 128, "%s", input_name);
		ctx->in_info->dtype = ea_tensor_dtype(input);
		const ea_data_format_t *image_data_format = ea_tensor_data_format(input);
		ctx->in_info->data_format.sign = image_data_format->sign;
		ctx->in_info->data_format.datasize = image_data_format->datasize;
		ctx->in_info->data_format.exp_offset = image_data_format->exp_offset;
		ctx->in_info->data_format.exp_bits = image_data_format->exp_bits;
		ctx->in_info->shape[EA_N] = ea_tensor_shape(input)[EA_N];
		ctx->in_info->shape[EA_C] = ea_tensor_shape(input)[EA_C];
		ctx->in_info->shape[EA_H] = ea_tensor_shape(input)[EA_H];
		ctx->in_info->shape[EA_W] = ea_tensor_shape(input)[EA_W];
		ctx->in_info->pitch = ea_tensor_pitch(input);
		EA_LOG_DEBUG("\t%s\n", input_name);

		out_num = ea_net_output_num(ctx->net);
		EA_R_ASSERT(out_num == CLIPSEG_IMAGE_OUT_NUM);
		EA_LOG_DEBUG("network output:\n");
		for (i = 0; i < out_num; i++) {
			ea_tensor_t *output = ea_net_output_by_index(ctx->net, i);
			EA_R_ASSERT(output != NULL);
			output_name = ea_net_output_name(ctx->net, i);
			EA_R_ASSERT(output_name != NULL);

			snprintf(ctx->out_info[i].name, 128, "%s", output_name);
			ctx->out_info[i].dtype = ea_tensor_dtype(output);
			const ea_data_format_t *image_data_format = ea_tensor_data_format(output);
			ctx->out_info[i].data_format.sign = image_data_format->sign;
			ctx->out_info[i].data_format.datasize = image_data_format->datasize;
			ctx->out_info[i].data_format.exp_offset = image_data_format->exp_offset;
			ctx->out_info[i].data_format.exp_bits = image_data_format->exp_bits;
			ctx->out_info[i].shape[EA_N] = ea_tensor_shape(output)[EA_N];
			ctx->out_info[i].shape[EA_C] = ea_tensor_shape(output)[EA_C];
			ctx->out_info[i].shape[EA_H] = ea_tensor_shape(output)[EA_H];
			ctx->out_info[i].shape[EA_W] = ea_tensor_shape(output)[EA_W];
			ctx->out_info[i].pitch = ea_tensor_pitch(output);
			EA_LOG_DEBUG("\t%s\n", output_name);
		}
	} while (0);

	if (rval < 0) {
		if (ctx != NULL) {
			if (ctx->net != NULL) {
				ea_net_free(ctx->net);
				ctx->net = NULL;
			}
			if (ctx->in_info != NULL) {
				free(ctx->in_info);
				ctx->in_info = NULL;
			}
			if (ctx->out_info != NULL) {
				free(ctx->out_info);
				ctx->out_info = NULL;
			}
			free(ctx);
			ctx = NULL;
		}
	}

	EA_LOG_NOTICE("clipseg_image_segment_init\n");

	return ctx;
}

int ea_clipseg_image_enc_inf(ea_clipseg_image_enc_t *ctx, ea_clipseg_port_t *input, ea_clipseg_port_t *output, uint32_t batch_num)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(input != NULL);
		EA_R_ASSERT(output != NULL);

		for (int i = 0; i < ea_net_input_num(ctx->net); i++) {
			EA_R_OK(ea_net_update_input(ctx->net, input[i].port_name, input[i].port));
		}

		for (int i = 0; i < ea_net_output_num(ctx->net); i++) {
			EA_R_OK(ea_net_update_output(ctx->net, output[i].port_name, output[i].port));
		}

		EA_R_OK(ea_net_forward(ctx->net, batch_num));
		ctx->inf_vp_time = ea_net_params(ctx->net)->vp_time_us / batch_num;
	} while (0);

	return rval;
}

void ea_clipseg_image_enc_deinit(ea_clipseg_image_enc_t *ctx)
{
	if (ctx != NULL) {
		if (ctx->net != NULL) {
			ea_net_free(ctx->net);
			ctx->net = NULL;
		}
		if (ctx->in_info != NULL) {
			free(ctx->in_info);
			ctx->in_info = NULL;
		}
		if (ctx->out_info != NULL) {
			free(ctx->out_info);
			ctx->out_info = NULL;
		}
		free(ctx);
		ctx = NULL;
	}

	EA_LOG_NOTICE("clipseg_image_segment_deinit\n");
}

ea_clipseg_decoder_t *ea_clipseg_decoder_init(ea_clipseg_decoder_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;
	ea_clipseg_decoder_t *ctx = NULL;
	int i = 0, in_num = 0;
	const char *input_name = NULL;
	const char *output_name = NULL;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_clipseg_decoder_t *)malloc(sizeof(ea_clipseg_decoder_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_clipseg_decoder_t));
		ctx->in_info = (ea_clipseg_port_msg_t *)malloc(4 * sizeof(ea_clipseg_port_msg_t));
		EA_R_ASSERT(ctx->in_info != NULL);
		memset(ctx->in_info, 0, 4 * sizeof(ea_clipseg_port_msg_t));
		ctx->out_info = (ea_clipseg_port_msg_t *)malloc(sizeof(ea_clipseg_port_msg_t));
		EA_R_ASSERT(ctx->out_info != NULL);
		memset(ctx->out_info, 0, sizeof(ea_clipseg_port_msg_t));

		memset(&net_param, 0, sizeof(net_param));
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = params->disable_output_fp16_2_fp32;;
		ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(ctx->net)->verbose_print = 1;
		}

		EA_R_OK(ea_net_load(ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, params->max_batch_num));

		in_num = ea_net_input_num(ctx->net);
		EA_R_ASSERT(in_num == CLIPSEG_DECODER_IN_NUM);

		EA_LOG_DEBUG("network input:\n");
		for (i = 0; i < in_num; i++) {
			ea_tensor_t *tmp_tensor = ea_net_input_by_index(ctx->net, i);
			EA_R_ASSERT(tmp_tensor != NULL);
			input_name = ea_net_input_name(ctx->net, i);
			EA_R_ASSERT(input_name != NULL);

			snprintf(ctx->in_info[i].name, 128, "%s", input_name);
			ctx->in_info[i].dtype = ea_tensor_dtype(tmp_tensor);
			const ea_data_format_t *image_data_format = ea_tensor_data_format(tmp_tensor);
			ctx->in_info[i].data_format.sign = image_data_format->sign;
			ctx->in_info[i].data_format.datasize = image_data_format->datasize;
			ctx->in_info[i].data_format.exp_offset = image_data_format->exp_offset;
			ctx->in_info[i].data_format.exp_bits = image_data_format->exp_bits;
			ctx->in_info[i].shape[EA_N] = ea_tensor_shape(tmp_tensor)[EA_N];
			ctx->in_info[i].shape[EA_C] = ea_tensor_shape(tmp_tensor)[EA_C];
			ctx->in_info[i].shape[EA_H] = ea_tensor_shape(tmp_tensor)[EA_H];
			ctx->in_info[i].shape[EA_W] = ea_tensor_shape(tmp_tensor)[EA_W];
			ctx->in_info[i].pitch = ea_tensor_pitch(tmp_tensor);

			EA_LOG_DEBUG("\t%s\n", input_name);
		}

		ea_tensor_t *logits = ea_net_output_by_index(ctx->net, 0);
		EA_R_ASSERT(logits != NULL);
		output_name = ea_net_output_name(ctx->net, 0);
		EA_R_ASSERT(output_name != NULL);

		snprintf(ctx->out_info->name, 128, "%s", output_name);
		ctx->out_info->dtype = ea_tensor_dtype(logits);
		const ea_data_format_t *image_data_format = ea_tensor_data_format(logits);
		ctx->out_info->data_format.sign = image_data_format->sign;
		ctx->out_info->data_format.datasize = image_data_format->datasize;
		ctx->out_info->data_format.exp_offset = image_data_format->exp_offset;
		ctx->out_info->data_format.exp_bits = image_data_format->exp_bits;
		ctx->out_info->shape[EA_N] = ea_tensor_shape(logits)[EA_N];
		ctx->out_info->shape[EA_C] = ea_tensor_shape(logits)[EA_C];
		ctx->out_info->shape[EA_H] = ea_tensor_shape(logits)[EA_H];
		ctx->out_info->shape[EA_W] = ea_tensor_shape(logits)[EA_W];
		ctx->out_info->pitch = ea_tensor_pitch(logits);

		EA_LOG_DEBUG("network output:\n");
		EA_LOG_DEBUG("\t%s\n", output_name);
	} while (0);

	if (rval < 0) {
		if (ctx != NULL) {
			if (ctx->net != NULL) {
				ea_net_free(ctx->net);
				ctx->net = NULL;
			}
			if (ctx->in_info != NULL) {
				free(ctx->in_info);
				ctx->in_info = NULL;
			}
			if (ctx->out_info != NULL) {
				free(ctx->out_info);
				ctx->out_info = NULL;
			}
			free(ctx);
			ctx	= NULL;
		}
	}

	EA_LOG_NOTICE("clipseg_decoder_init\n");

	return ctx;
}

int ea_clipseg_decoder_inf(ea_clipseg_decoder_t *ctx, ea_clipseg_port_t *input, ea_clipseg_port_t *output, uint32_t batch_num)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(input != NULL);
		EA_R_ASSERT(output != NULL);

		for (int i = 0; i < ea_net_input_num(ctx->net); i++) {
			if (strcmp(input[i].port_name, ea_net_input_name(ctx->net, 0)) == 0) {
				EA_R_OK(ea_net_update_input(ctx->net, input[i].port_name, input[i].port));
			} else if (strcmp(input[i].port_name, ea_net_input_name(ctx->net, 0)) == 1) {
				EA_R_OK(ea_net_update_input(ctx->net, input[i].port_name, input[i].port));
			} else if (strcmp(input[i].port_name, ea_net_input_name(ctx->net, 0)) == 2) {
				EA_R_OK(ea_net_update_input(ctx->net, input[i].port_name, input[i].port));
			} else {
				EA_R_OK(ea_net_update_input(ctx->net, input[i].port_name, input[i].port));
			}
		}
		for (int i = 0; i < ea_net_output_num(ctx->net); i++) {
			EA_R_OK(ea_net_update_output(ctx->net, output[i].port_name, output[i].port));
		}

		EA_R_OK(ea_net_forward(ctx->net, batch_num));
		ctx->inf_vp_time = ea_net_params(ctx->net)->vp_time_us / batch_num;
	} while (0);

	return rval;
}

void ea_clipseg_decoder_deinit(ea_clipseg_decoder_t *ctx)
{
	if (ctx != NULL) {
		if (ctx->net != NULL) {
			ea_net_free(ctx->net);
			ctx->net = NULL;
		}
		if (ctx->in_info != NULL) {
			free(ctx->in_info);
			ctx->in_info = NULL;
		}
		if (ctx->out_info != NULL) {
			free(ctx->out_info);
			ctx->out_info = NULL;
		}
		free(ctx);
		ctx	= NULL;
	}

	EA_LOG_NOTICE("clipseg_decoder_deinit\n");
}
