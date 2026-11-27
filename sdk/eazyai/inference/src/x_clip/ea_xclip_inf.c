/*******************************************************************************
 * ea_xclip_inf.c
 *
 * History:
 *  2025/03/10  - [Ying-Jie Xue] created
 *
 *
 * Copyright (c) 2025 Ambarella International LP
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


#define XCLIP_VIDEO_IN_NUM      (1)
#define XCLIP_VIDEO_OUT_NUM     (2)
#define XCLIP_TEXT_IN_NUM       (2)
#define XCLIP_TEXT_OUT_NUM      (1)
#define XCLIP_POST_IN_NUM       (3)
#define XCLIP_POST_OUT_NUM      (1)
#define XCLIP_TEXT_EMBEDDING_HEIGHT   (49408)

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

ea_xclip_video_enc_t *ea_xclip_video_enc_init(const ea_xclip_video_params_t *params)
{
	int rval = EA_SUCCESS;
	int i = 0, in_num = 0, out_num = 0;
	ea_net_params_t net_param;
	const char *input_name = NULL;
	const char *output_name = NULL;
	ea_xclip_video_enc_t *ctx = NULL;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_xclip_video_enc_t *)malloc(sizeof(ea_xclip_video_enc_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_xclip_video_enc_t));
		ctx->in_info = (ea_xclip_port_msg_t *)malloc(sizeof(ea_xclip_port_msg_t) * XCLIP_VIDEO_IN_NUM);
		EA_R_ASSERT(ctx->in_info != NULL);
		memset(ctx->in_info, 0, sizeof(ea_xclip_port_msg_t));
		ctx->out_info = (ea_xclip_port_msg_t *)malloc(sizeof(ea_xclip_port_msg_t) * XCLIP_VIDEO_OUT_NUM);
		EA_R_ASSERT(ctx->out_info != NULL);
		memset(ctx->out_info, 0, sizeof(ea_xclip_port_msg_t));

		memset(&net_param, 0, sizeof(net_param));
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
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
		EA_R_ASSERT(in_num == XCLIP_VIDEO_IN_NUM);
		EA_LOG_NOTICE("XCLIP video encoder network input:\n");
		for (i = 0; i < in_num; i++) {
			ea_tensor_t *image = ea_net_input_by_index(ctx->net, i);
			EA_R_ASSERT(image != NULL);
			input_name = ea_net_input_name(ctx->net, i);
			EA_R_ASSERT(input_name != NULL);

			snprintf(ctx->in_info[i].name, 128, "%s", input_name);
			ctx->in_info[i].dtype = ea_tensor_dtype(image);
			const ea_data_format_t *image_data_format = ea_tensor_data_format(image);
			EA_R_ASSERT(image_data_format != NULL);
			ctx->in_info[i].data_format.sign = image_data_format->sign;
			ctx->in_info[i].data_format.datasize = image_data_format->datasize;
			ctx->in_info[i].data_format.exp_offset = image_data_format->exp_offset;
			ctx->in_info[i].data_format.exp_bits = image_data_format->exp_bits;
			ctx->in_info[i].shape[EA_N] = ea_tensor_shape(image)[EA_N];
			ctx->in_info[i].shape[EA_C] = ea_tensor_shape(image)[EA_C];
			ctx->in_info[i].shape[EA_H] = ea_tensor_shape(image)[EA_H];
			ctx->in_info[i].shape[EA_W] = ea_tensor_shape(image)[EA_W];
			ctx->in_info[i].pitch = ea_tensor_pitch(image);

			EA_LOG_NOTICE("\t%s\n", input_name);
		}

		out_num = ea_net_output_num(ctx->net);
		EA_R_ASSERT(out_num == XCLIP_VIDEO_OUT_NUM);
		EA_LOG_NOTICE("XCLIP video encoder network output:\n");
		for (i = 0; i < out_num; i++) {
			ea_tensor_t *features = ea_net_output_by_index(ctx->net, i);
			EA_R_ASSERT(features != NULL);
			output_name = ea_net_output_name(ctx->net, i);
			EA_R_ASSERT(output_name != NULL);

			snprintf(ctx->out_info[i].name, 128, "%s", output_name);
			ctx->out_info[i].dtype = ea_tensor_dtype(features);
			const ea_data_format_t *image_data_format = ea_tensor_data_format(features);
			EA_R_ASSERT(image_data_format != NULL);
			ctx->out_info[i].data_format.sign = image_data_format->sign;
			ctx->out_info[i].data_format.datasize = image_data_format->datasize;
			ctx->out_info[i].data_format.exp_offset = image_data_format->exp_offset;
			ctx->out_info[i].data_format.exp_bits = image_data_format->exp_bits;
			ctx->out_info[i].shape[EA_N] = ea_tensor_shape(features)[EA_N];
			ctx->out_info[i].shape[EA_C] = ea_tensor_shape(features)[EA_C];
			ctx->out_info[i].shape[EA_H] = ea_tensor_shape(features)[EA_H];
			ctx->out_info[i].shape[EA_W] = ea_tensor_shape(features)[EA_W];
			ctx->out_info[i].pitch = ea_tensor_pitch(features);

			EA_LOG_NOTICE("\t%s\n", output_name);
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

	EA_LOG_NOTICE("xclip_video_encoder_init\n");

	return ctx;
}

int ea_xclip_video_enc_inf(ea_xclip_video_enc_t *ctx, ea_xclip_port_t *input, ea_xclip_port_t *output, uint32_t batch_num)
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
		ctx->inf_vp_time = ea_net_params(ctx->net)->vp_time_us / batch_num;;
	} while (0);

	return rval;
}

void ea_xclip_video_enc_deinit(ea_xclip_video_enc_t *ctx)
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

	EA_LOG_NOTICE("xclip_video_encoder_deinit\n");
}

static int ea_xclip_tensor_fp32_to_fp16(ea_tensor_t *tensor, ea_tensor_t *f16_tensor)
{
	int rval = 0;
	const size_t *shape = NULL;
	uint32_t *u32_data = NULL;
	__fp16 *f16_data = NULL;
	size_t i, k;

	do {
		EA_R_ASSERT(tensor != NULL);
		EA_R_ASSERT(f16_tensor != NULL);
		EA_R_ASSERT(ea_tensor_dtype(tensor) == EA_F32);
		EA_R_ASSERT(ea_tensor_dtype(f16_tensor) == EA_F16);
		EA_R_ASSERT(memcmp(ea_tensor_shape(tensor), ea_tensor_shape(f16_tensor), sizeof(size_t) * EA_DIM) == 0);

		shape = ea_tensor_shape(tensor);
		u32_data = (uint32_t *)ea_tensor_data_for_read(tensor, EA_CPU);
		f16_data = (__fp16 *)ea_tensor_data_for_write(f16_tensor, EA_CPU);
		for (i = 0; i < shape[EA_N] * shape[EA_C] * shape[EA_H]; i++) {
			for (k = 0; k < shape[EA_W]; k++) {
				f16_data[k] = *(_Float32 *)(u32_data + k);
			}

			u32_data = (uint32_t *)((uint8_t *)u32_data + ea_tensor_pitch(tensor));
			f16_data = (__fp16 *)((uint8_t *)f16_data + ea_tensor_pitch(f16_tensor));
		}
	} while (0);

	return rval;
}

static int ea_gather(__fp16 *src, uint16_t *indices, __fp16 *dst, int element_size, int index_count, int dim)
{
	int rval = EA_SUCCESS;
	uint16_t index = 0;

	do {
		for (int i = 0; i < index_count; i++) {
			index = indices[i];

			if (index >= (uint16_t)element_size) {
				EA_LOG_ERROR("Index out of bounds: %d\n", index);
				rval = -1;
				break;
			}

			memcpy(dst + i * dim, src + index * dim, dim * sizeof(__fp16));
		}
	} while (0);

	return rval;
}

ea_xclip_text_enc_t *ea_xclip_text_enc_init(const ea_xclip_text_params_t *params)
{
	int rval = EA_SUCCESS;
	int i = 0, in_num = 0, out_num = 0;
	ea_net_params_t net_param;
	const char *input_name = NULL;
	const char *output_name = NULL;
	ea_tensor_t *tmp_tensor = NULL;
	ea_tensor_t *token_embedded = NULL;
	const size_t *shape = NULL;
	ea_xclip_text_enc_t *ctx = NULL;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_xclip_text_enc_t *)malloc(sizeof(ea_xclip_text_enc_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_xclip_text_enc_t));
		ctx->in_info = (ea_xclip_port_msg_t *)malloc(sizeof(ea_xclip_port_msg_t));
		EA_R_ASSERT(ctx->in_info != NULL);
		memset(ctx->in_info, 0, sizeof(ea_xclip_port_msg_t));
		ctx->out_info = (ea_xclip_port_msg_t *)malloc(sizeof(ea_xclip_port_msg_t) * XCLIP_TEXT_OUT_NUM);
		EA_R_ASSERT(ctx->out_info != NULL);
		memset(ctx->out_info, 0, sizeof(ea_xclip_port_msg_t) * XCLIP_TEXT_OUT_NUM);

		memset(&net_param, 0, sizeof(net_param));
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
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
		EA_R_ASSERT(in_num == XCLIP_TEXT_IN_NUM);
		EA_LOG_NOTICE("XCLIP text encoder network input:\n");
		for (i = 0; i < in_num; i++) {
			tmp_tensor = ea_net_input_by_index(ctx->net, i);
			EA_R_ASSERT(tmp_tensor != NULL);
			shape = ea_tensor_shape(tmp_tensor);
			EA_R_ASSERT(shape != NULL);
			if (((shape[EA_N] / (size_t)params->max_batch_num) == shape[EA_C]) && (shape[EA_C] == shape[EA_H]))  {
				input_name = ea_net_input_name(ctx->net, i);
				EA_R_ASSERT(input_name != NULL);

				snprintf(ctx->in_info->name, 128, "%s", input_name);
				ctx->in_info->dtype = ea_tensor_dtype(tmp_tensor);
				const ea_data_format_t *data_format = ea_tensor_data_format(tmp_tensor);
				EA_R_ASSERT(data_format != NULL);
				ctx->in_info->data_format.sign = data_format->sign;
				ctx->in_info->data_format.datasize = data_format->datasize;
				ctx->in_info->data_format.exp_offset = data_format->exp_offset;
				ctx->in_info->data_format.exp_bits = data_format->exp_bits;
				ctx->in_info->shape[EA_N] = ea_tensor_shape(tmp_tensor)[EA_N];
				ctx->in_info->shape[EA_C] = ea_tensor_shape(tmp_tensor)[EA_C];
				ctx->in_info->shape[EA_H] = ea_tensor_shape(tmp_tensor)[EA_H];
				ctx->in_info->shape[EA_W] = ea_tensor_shape(tmp_tensor)[EA_W];
				ctx->in_info->pitch = ea_tensor_pitch(tmp_tensor);

				EA_LOG_NOTICE("\t%s\n", input_name);
				ctx->att_mask = tmp_tensor;
			} else {
				ctx->token_embedded = tmp_tensor;
				EA_R_ASSERT(ctx->token_embedded != NULL);
			}
		}

		out_num = ea_net_output_num(ctx->net);
		EA_R_ASSERT(out_num == XCLIP_TEXT_OUT_NUM);
		EA_LOG_NOTICE("XCLIP text encoder network output:\n");
		for (i = 0; i < out_num; i++) {
			ea_tensor_t *features = ea_net_output_by_index(ctx->net, 0);
			EA_R_ASSERT(features != NULL);
			output_name = ea_net_output_name(ctx->net, 0);
			EA_R_ASSERT(output_name != NULL);

			snprintf(ctx->out_info[i].name, 128, "%s", output_name);
			ctx->out_info[i].dtype = ea_tensor_dtype(features);
			const ea_data_format_t *data_format = ea_tensor_data_format(features);
			EA_R_ASSERT(data_format != NULL);
			ctx->out_info[i].data_format.sign = data_format->sign;
			ctx->out_info[i].data_format.datasize = data_format->datasize;
			ctx->out_info[i].data_format.exp_offset = data_format->exp_offset;
			ctx->out_info[i].data_format.exp_bits = data_format->exp_bits;
			ctx->out_info[i].shape[EA_N] = ea_tensor_shape(features)[EA_N];
			ctx->out_info[i].shape[EA_C] = ea_tensor_shape(features)[EA_C];
			ctx->out_info[i].shape[EA_H] = ea_tensor_shape(features)[EA_H];
			ctx->out_info[i].shape[EA_W] = ea_tensor_shape(features)[EA_W];
			ctx->out_info[i].pitch = ea_tensor_pitch(features);

			EA_LOG_NOTICE("\t%s\n", output_name);
		}

		if (ctx->token_embedded != NULL) {
			const size_t gather_shape[EA_DIM] = {1, 1, XCLIP_TEXT_EMBEDDING_HEIGHT, ea_tensor_shape(ctx->token_embedded)[EA_W]};
			token_embedded = ea_tensor_new_from_file(EA_F32, gather_shape, params->token_embedded_weight_path);
			EA_R_ASSERT(token_embedded != NULL);
			if (params->token_embedded_weight_dtype == EA_F32) {
				ctx->token_embedded_weight = ea_tensor_new(EA_F16, gather_shape, 0);
				EA_R_ASSERT(ctx->token_embedded_weight != NULL);
				EA_R_OK(ea_xclip_tensor_fp32_to_fp16(token_embedded, ctx->token_embedded_weight));
			} else if (params->token_embedded_weight_dtype == EA_F16) {
				ctx->token_embedded_weight = ea_tensor_new_from_file(EA_F16, gather_shape, params->token_embedded_weight_path);
			} else {
				EA_LOG_ERROR("Unsupported token_embedded_weight_dtype: %d\n", params->token_embedded_weight_dtype);
				rval = -1;
				break;
			}

			if (token_embedded != NULL) {
				ea_tensor_free(token_embedded);
				token_embedded = NULL;
			}
		}
	} while (0);

	if (rval < 0) {
		if (ctx != NULL) {
			if (ctx->net != NULL) {
				ea_net_free(ctx->net);
				ctx->net = NULL;
				ctx->token_embedded = NULL;
			}
			if (ctx->token_embedded_weight != NULL) {
				ea_tensor_free(ctx->token_embedded_weight);
				ctx->token_embedded_weight = NULL;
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

		if (token_embedded != NULL) {
			ea_tensor_free(token_embedded);
			token_embedded = NULL;
		}
	}

	EA_LOG_NOTICE("xclip_text_encoder_init\n");

	return ctx;
}

int ea_xclip_text_enc_inf(ea_xclip_text_enc_t *ctx, ea_xclip_port_t *input, ea_xclip_port_t *output, uint32_t batch_num)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0, j = 0, first_seq = 0;
	uint16_t *token_data = NULL;
	__fp16 *gather_data = NULL;
	__fp16 *token_embed_data = NULL;
	ea_tensor_t *tmp_token_tensor = NULL;
	ea_tensor_t *tmp_gather_tensor = NULL;
	uint16_t *text_mask = NULL;
	ea_tensor_t *tmp_att_mask_tensor = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(input != NULL);
		EA_R_ASSERT(output != NULL);

		for (int i = 0; i < ea_net_output_num(ctx->net); i++) {
			EA_R_OK(ea_net_update_output(ctx->net, output[i].port_name, output[i].port));
		}

		token_embed_data = (__fp16 *)ea_tensor_data(ctx->token_embedded_weight);
		EA_R_ASSERT(token_embed_data != NULL);
		for (i = 0; i < batch_num; i++) {
			first_seq = 1;
			tmp_token_tensor = ea_tensor_new_from_other_sub(input->port, i, i+1);
			EA_R_ASSERT(tmp_token_tensor != NULL);
			token_data = (uint16_t *)ea_tensor_data(tmp_token_tensor);
			EA_R_ASSERT(token_data != NULL);

			tmp_att_mask_tensor = ea_tensor_new_from_other_sub(ctx->att_mask, i, i+1);
			EA_R_ASSERT(tmp_att_mask_tensor != NULL);
			text_mask = (uint16_t *)ea_tensor_data(tmp_att_mask_tensor);
			EA_R_ASSERT(text_mask != NULL);

			for (j = 0; j < (uint32_t)ea_tensor_shape(tmp_att_mask_tensor)[EA_W]; j++) {
				if (token_data[j] > 0 && token_data[j] != 40497) {
					text_mask[j] = 1;
				} else {
					if (token_data[j] == 40497 && first_seq == 1) {
						text_mask[j] = 1;
						first_seq = 0;
					}
					text_mask[j] = 0;
				}
			}

			tmp_gather_tensor = ea_tensor_new_from_other_sub(ctx->token_embedded, i, i+1);
			EA_R_ASSERT(tmp_gather_tensor != NULL);
			gather_data = (__fp16 *)ea_tensor_data(tmp_gather_tensor);
			EA_R_ASSERT(gather_data != NULL);
			EA_R_OK(ea_gather(token_embed_data, token_data, gather_data, XCLIP_TEXT_EMBEDDING_HEIGHT,
					ea_tensor_shape(tmp_token_tensor)[EA_W], ea_tensor_shape(tmp_gather_tensor)[EA_W]));
			if (tmp_token_tensor != NULL) {
				ea_tensor_free(tmp_token_tensor);
				tmp_token_tensor = NULL;
			}
			if (tmp_gather_tensor != NULL) {
				ea_tensor_free(tmp_gather_tensor);
				tmp_gather_tensor = NULL;
			}
			if (tmp_att_mask_tensor != NULL) {
				ea_tensor_free(tmp_att_mask_tensor);
				tmp_att_mask_tensor = NULL;
			}
		}
		EA_R_BREAK();
		EA_R_OK(ea_tensor_sync_cache(ctx->token_embedded, EA_CPU, EA_VP));
		EA_R_OK(ea_tensor_sync_cache(ctx->att_mask, EA_CPU, EA_VP));

		EA_R_OK(ea_net_forward(ctx->net, batch_num));
		ctx->inf_vp_time = ea_net_params(ctx->net)->vp_time_us / batch_num;
	} while (0);

	if (rval < 0) {
		if (tmp_token_tensor != NULL) {
			ea_tensor_free(tmp_token_tensor);
			tmp_token_tensor = NULL;
		}
		if (tmp_gather_tensor != NULL) {
			ea_tensor_free(tmp_gather_tensor);
			tmp_gather_tensor = NULL;
		}
		if (tmp_att_mask_tensor != NULL) {
			ea_tensor_free(tmp_att_mask_tensor);
			tmp_att_mask_tensor = NULL;
		}
	}

	return rval;
}

void ea_xclip_text_enc_deinit(ea_xclip_text_enc_t *ctx)
{
	if (ctx != NULL) {
		if (ctx->net != NULL) {
			ea_net_free(ctx->net);
			ctx->net = NULL;
			ctx->token_embedded = NULL;
		}
		if (ctx->token_embedded_weight != NULL) {
			ea_tensor_free(ctx->token_embedded_weight);
			ctx->token_embedded_weight = NULL;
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

	EA_LOG_NOTICE("xclip_text_encoder_deinit\n");
}

ea_xclip_post_enc_t *ea_xclip_post_init(ea_xclip_post_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;
	ea_xclip_post_enc_t *ctx = NULL;
	int i = 0, in_num = 0, out_num = 0;
	const char *input_name = NULL;
	const char *output_name = NULL;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_xclip_post_enc_t *)malloc(sizeof(ea_xclip_post_enc_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_xclip_post_enc_t));
		ctx->in_info = (ea_xclip_port_msg_t *)malloc(XCLIP_POST_IN_NUM * sizeof(ea_xclip_port_msg_t));
		EA_R_ASSERT(ctx->in_info != NULL);
		memset(ctx->in_info, 0, 3 * sizeof(ea_xclip_port_msg_t));
		ctx->out_info = (ea_xclip_port_msg_t *)malloc(XCLIP_POST_OUT_NUM * sizeof(ea_xclip_port_msg_t));
		EA_R_ASSERT(ctx->out_info != NULL);
		memset(ctx->out_info, 0, sizeof(ea_xclip_port_msg_t));

		memset(&net_param, 0, sizeof(net_param));
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 0;
		ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(ctx->net)->verbose_print = 1;
		}

		EA_R_OK(ea_net_load(ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1));

		in_num = ea_net_input_num(ctx->net);
		EA_R_ASSERT(in_num == XCLIP_POST_IN_NUM);
		EA_LOG_NOTICE("XCLIP post network input:\n");
		for (i = 0; i < in_num; i++) {
			ea_tensor_t *tmp_tensor = ea_net_input_by_index(ctx->net, i);
			EA_R_ASSERT(tmp_tensor != NULL);
			input_name = ea_net_input_name(ctx->net, i);
			EA_R_ASSERT(input_name != NULL);

			snprintf(ctx->in_info[i].name, 128, "%s", input_name);
			ctx->in_info[i].dtype = ea_tensor_dtype(tmp_tensor);
			const ea_data_format_t *data_format = ea_tensor_data_format(tmp_tensor);
			ctx->in_info[i].data_format.sign = data_format->sign;
			ctx->in_info[i].data_format.datasize = data_format->datasize;
			ctx->in_info[i].data_format.exp_offset = data_format->exp_offset;
			ctx->in_info[i].data_format.exp_bits = data_format->exp_bits;
			ctx->in_info[i].shape[EA_N] = ea_tensor_shape(tmp_tensor)[EA_N];
			ctx->in_info[i].shape[EA_C] = ea_tensor_shape(tmp_tensor)[EA_C];
			ctx->in_info[i].shape[EA_H] = ea_tensor_shape(tmp_tensor)[EA_H];
			ctx->in_info[i].shape[EA_W] = ea_tensor_shape(tmp_tensor)[EA_W];
			ctx->in_info[i].pitch = ea_tensor_pitch(tmp_tensor);

			EA_LOG_NOTICE("\t%s\n", input_name);
		}

		out_num = ea_net_output_num(ctx->net);
		EA_R_ASSERT(out_num == XCLIP_POST_OUT_NUM);
		EA_LOG_NOTICE("XCLIP post network output:\n");
		for (i = 0; i < out_num; i++) {
			ea_tensor_t *logits = ea_net_output_by_index(ctx->net, i);
			EA_R_ASSERT(logits != NULL);
			output_name = ea_net_output_name(ctx->net, i);
			EA_R_ASSERT(output_name != NULL);

			snprintf(ctx->out_info[i].name, 128, "%s", output_name);
			ctx->out_info[i].dtype = ea_tensor_dtype(logits);
			const ea_data_format_t *data_format = ea_tensor_data_format(logits);
			ctx->out_info[i].data_format.sign = data_format->sign;
			ctx->out_info[i].data_format.datasize = data_format->datasize;
			ctx->out_info[i].data_format.exp_offset = data_format->exp_offset;
			ctx->out_info[i].data_format.exp_bits = data_format->exp_bits;
			ctx->out_info[i].shape[EA_N] = ea_tensor_shape(logits)[EA_N];
			ctx->out_info[i].shape[EA_C] = ea_tensor_shape(logits)[EA_C];
			ctx->out_info[i].shape[EA_H] = ea_tensor_shape(logits)[EA_H];
			ctx->out_info[i].shape[EA_W] = ea_tensor_shape(logits)[EA_W];
			ctx->out_info[i].pitch = ea_tensor_pitch(logits);

			EA_LOG_NOTICE("\t%s\n", output_name);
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

	EA_LOG_NOTICE("xclip_post_init\n");

	return ctx;
}

int ea_xclip_post_inf(ea_xclip_post_enc_t *ctx, ea_xclip_port_t *input, ea_xclip_port_t *output)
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

		EA_R_OK(ea_net_forward(ctx->net, 1 /*batch*/));
		ctx->inf_vp_time = ea_net_params(ctx->net)->vp_time_us;
	} while (0);

	return rval;
}

void ea_xclip_post_deinit(ea_xclip_post_enc_t *ctx)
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

	EA_LOG_NOTICE("xclip_post_deinit\n");
}
