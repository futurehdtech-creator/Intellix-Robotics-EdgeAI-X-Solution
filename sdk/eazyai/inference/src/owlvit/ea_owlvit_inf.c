/*******************************************************************************
 * ea_owlvit_inf.c
 *
 * History:
 *  2024/04/29  - [Ying-Jie Xue] created
 *  2025/06/25  - [Ying-Jie Xue] modified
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

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

ea_owlvit_image_enc_t *ea_owlvit_image_enc_init(ea_owlvit_image_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;
	ea_owlvit_image_enc_t *ctx = NULL;
	int output_count = 0;
	const char *input_name = NULL;
	const char *output_name = NULL;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_owlvit_image_enc_t *)malloc(sizeof(ea_owlvit_image_enc_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_owlvit_image_enc_t));
		ctx->in_info = (ea_owlvit_port_msg_t *)malloc(sizeof(ea_owlvit_port_msg_t));
		EA_R_ASSERT(ctx->in_info != NULL);
		memset(ctx->in_info, 0, sizeof(ea_owlvit_port_msg_t));
		if (!params->disable_bbox_graph) {
			output_count = 2;
		} else {
			output_count = 1;
		}
		ctx->out_info = (ea_owlvit_port_msg_t *)malloc(output_count * sizeof(ea_owlvit_port_msg_t));
		EA_R_ASSERT(ctx->out_info != NULL);
		memset(ctx->out_info, 0, output_count * sizeof(ea_owlvit_port_msg_t));

		memset(&net_param, 0, sizeof(net_param));
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;

		ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(ctx->net)->verbose_print = 1;
		}

		EA_R_OK(ea_net_config_input(ctx->net, params->pixel_in_name));
		EA_R_OK(ea_net_config_output(ctx->net, params->embeds_out_name));
		if (!params->disable_bbox_graph) {
			EA_R_OK(ea_net_config_output(ctx->net, params->boxes_out_name));
		}

		EA_R_OK(ea_net_load(ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, params->max_batch_num));

		ea_tensor_t *input_tensor = ea_net_input_by_index(ctx->net, 0);
		EA_R_ASSERT(input_tensor != NULL);
		input_name = ea_net_input_name(ctx->net, 0);
		EA_R_ASSERT(input_name != NULL);

		strncpy(ctx->in_info->name, input_name, sizeof(ctx->in_info->name) - 1);
		ctx->in_info->name[sizeof(ctx->in_info->name) - 1] = '\0';
		ctx->in_info->dtype = ea_tensor_dtype(input_tensor);

		const ea_data_format_t *image_data_format = ea_tensor_data_format(input_tensor);
		EA_R_ASSERT(image_data_format != NULL);
		ctx->in_info->data_format = *image_data_format;

		const size_t *image_shape = ea_tensor_shape(input_tensor);
		EA_R_ASSERT(image_shape != NULL);
		memcpy(ctx->in_info->shape, image_shape, sizeof(ctx->in_info->shape));
		ctx->in_info->pitch = ea_tensor_pitch(input_tensor);

		EA_LOG_DEBUG("network input:\n\t%s\n", input_name);

		output_count = ea_net_output_num(ctx->net);
		for (int i = 0; i < output_count; i++) {
			ea_tensor_t *output_tensor = ea_net_output_by_index(ctx->net, i);
			EA_R_ASSERT(output_tensor != NULL);
			output_name = ea_net_output_name(ctx->net, i);
			EA_R_ASSERT(output_name != NULL);

			strncpy(ctx->out_info[i].name, output_name, sizeof(ctx->out_info[i].name) - 1);
			ctx->out_info[i].name[sizeof(ctx->out_info[i].name) - 1] = '\0';
			ctx->out_info[i].dtype = ea_tensor_dtype(output_tensor);

			const ea_data_format_t *features_data_format = ea_tensor_data_format(output_tensor);
			EA_R_ASSERT(features_data_format != NULL);
			ctx->out_info[i].data_format = *features_data_format;

			const size_t *output_shape = ea_tensor_shape(output_tensor);
			EA_R_ASSERT(output_shape != NULL);
			memcpy(ctx->out_info[i].shape, output_shape, sizeof(ctx->out_info[i].shape));
			ctx->out_info[i].pitch = ea_tensor_pitch(output_tensor);

			EA_LOG_DEBUG("network output:\n\t%s\n", output_name);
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

	return ctx;
}

int ea_owlvit_image_enc_inf(ea_owlvit_image_enc_t *ctx, ea_owlvit_port_t *input, ea_owlvit_port_t *output, uint32_t batch_num)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(input != NULL);
		EA_R_ASSERT(output != NULL);

		for (int i = 0; i < ea_net_input_num(ctx->net); i++) {
			EA_R_OK(ea_net_update_input(ctx->net, input[i].port_name, input[i].port));
		}
		EA_R_BREAK();
		for (int i = 0; i < ea_net_output_num(ctx->net); i++) {
			EA_R_OK(ea_net_update_output(ctx->net, output[i].port_name, output[i].port));
		}
		EA_R_BREAK();

		EA_R_OK(ea_net_forward(ctx->net, batch_num));
		ctx->inf_vp_time = ea_net_params(ctx->net)->vp_time_us / batch_num;
	} while (0);

	return rval;
}

void ea_owlvit_image_enc_deinit(ea_owlvit_image_enc_t *ctx)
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

	EA_LOG_NOTICE("owlvit_image_encoder_deinit\n");
}

static int ea_owlvit_tensor_fp32_to_fp16(ea_tensor_t *tensor, ea_tensor_t *f16_tensor)
{
	int rval = EA_SUCCESS;
	const size_t *shape = NULL;
	float *f32_data = NULL;
	__fp16 *f16_data = NULL;
	size_t total_elements = 0;
	size_t i = 0;

	do {
		EA_R_ASSERT(tensor != NULL);
		EA_R_ASSERT(f16_tensor != NULL);
		EA_R_ASSERT(ea_tensor_dtype(tensor) == EA_F32);
		EA_R_ASSERT(ea_tensor_dtype(f16_tensor) == EA_F16);
		EA_R_ASSERT(memcmp(ea_tensor_shape(tensor), ea_tensor_shape(f16_tensor), sizeof(size_t) * EA_DIM) == 0);

		shape = ea_tensor_shape(tensor);
		f32_data = (float *)ea_tensor_data_for_read(tensor, EA_CPU);
		f16_data = (__fp16 *)ea_tensor_data_for_write(f16_tensor, EA_CPU);

		total_elements = shape[EA_N] * shape[EA_C] * shape[EA_H] * shape[EA_W];

		for (i = 0; i < total_elements; i++) {
			f16_data[i] = (__fp16)f32_data[i];
		}
	} while (0);

	return rval;
}

static int ea_gather(__fp16 *src, uint16_t *indices, __fp16 *dst, int element_size, int index_count, int dim)
{
	int rval = EA_SUCCESS;
	uint16_t index = 0;
	const size_t dim_size = dim * sizeof(__fp16);

	do {
		if (src == NULL || indices == NULL || dst == NULL || element_size <= 0 || index_count <= 0 || dim <= 0) {
			EA_LOG_ERROR("Invalid input parameters\n");
			rval = -1;
			break;
		}

		const uint16_t max_index = (uint16_t)element_size;

		for (int i = 0; i < index_count; i++) {
			index = indices[i];

			if (index >= max_index) {
				EA_LOG_ERROR("Index out of bounds: %d\n", index);
				rval = -1;
				break;
			}

			memcpy(dst + i * dim, src + index * dim, dim_size);
		}
	} while (0);

	return rval;
}

ea_owlvit_text_enc_t *ea_owlvit_text_enc_init(ea_owlvit_text_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;
	ea_tensor_t *token_embedded_fp32 = NULL;
	ea_owlvit_text_enc_t *ctx = NULL;
	int i = 0, in_num = 0;
	const char *input_name = NULL;
	const char *output_name = NULL;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_owlvit_text_enc_t *)malloc(sizeof(ea_owlvit_text_enc_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_owlvit_text_enc_t));
		ctx->in_info = (ea_owlvit_port_msg_t *)malloc(sizeof(ea_owlvit_port_msg_t));
		EA_R_ASSERT(ctx->in_info != NULL);
		memset(ctx->in_info, 0, sizeof(ea_owlvit_port_msg_t));
		ctx->out_info = (ea_owlvit_port_msg_t *)malloc(sizeof(ea_owlvit_port_msg_t));
		EA_R_ASSERT(ctx->out_info != NULL);
		memset(ctx->out_info, 0, sizeof(ea_owlvit_port_msg_t));

		memset(&net_param, 0, sizeof(net_param));
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
		ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(ctx->net)->verbose_print = 1;
		}

		EA_R_OK(ea_net_config_input(ctx->net, params->token_in_name));
		EA_R_OK(ea_net_config_input(ctx->net, params->att_mask_in_name));
		EA_R_OK(ea_net_config_input(ctx->net, params->token_embed_in_name));
		EA_R_OK(ea_net_config_output(ctx->net, params->text_features_out_name));

		EA_R_OK(ea_net_load(ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, params->max_batch_num));
		ctx->att_mask_in_tensor = ea_net_input(ctx->net, params->att_mask_in_name);
		EA_R_ASSERT(ctx->att_mask_in_tensor != NULL);
		ctx->token_embed_in_tensor = ea_net_input(ctx->net, params->token_embed_in_name);
		EA_R_ASSERT(ctx->token_embed_in_tensor != NULL);

		const size_t gather_shape[EA_DIM] = {1, 1, EA_OWLVIT_TEXT_EMBEDDING_HEIGHT, ea_tensor_shape(ctx->token_embed_in_tensor)[EA_W]};
		token_embedded_fp32 = ea_tensor_new_from_file(EA_F32, gather_shape, params->token_embed_weight_path);
		EA_R_ASSERT(token_embedded_fp32 != NULL);
		ctx->token_embed_weight = ea_tensor_new(EA_F16, gather_shape, 0);
		EA_R_ASSERT(ctx->token_embed_weight != NULL);
		EA_R_OK(ea_owlvit_tensor_fp32_to_fp16(token_embedded_fp32, ctx->token_embed_weight));
		ea_tensor_free(token_embedded_fp32);
		token_embedded_fp32 = NULL;

		in_num = ea_net_input_num(ctx->net);
		EA_R_ASSERT(in_num == 3);
		EA_LOG_DEBUG("network input:\n");

		for (i = 0; i < in_num; i++) {
			ea_tensor_t *tmp_tensor = ea_net_input_by_index(ctx->net, i);
			EA_R_ASSERT(tmp_tensor != NULL);
			input_name = ea_net_input_name(ctx->net, i);
			EA_R_ASSERT(input_name != NULL);

			if (strcmp(input_name, params->token_in_name) == 0) {
				strncpy(ctx->in_info->name, input_name, sizeof(ctx->in_info->name) - 1);
				ctx->in_info->name[sizeof(ctx->in_info->name) - 1] = '\0';
				ctx->in_info->dtype = ea_tensor_dtype(tmp_tensor);

				const ea_data_format_t *image_data_format = ea_tensor_data_format(tmp_tensor);
				ctx->in_info->data_format = *image_data_format;

				const size_t *shape = ea_tensor_shape(tmp_tensor);
				ctx->in_info->shape[EA_N] = shape[EA_N];
				ctx->in_info->shape[EA_C] = shape[EA_C];
				ctx->in_info->shape[EA_H] = shape[EA_H];
				ctx->in_info->shape[EA_W] = shape[EA_W];
				ctx->in_info->pitch = ea_tensor_pitch(tmp_tensor);

				EA_LOG_DEBUG("\t%s\n", input_name);
				break;
			}
		}
		EA_R_BREAK();

		ea_tensor_t *features = ea_net_output_by_index(ctx->net, 0);
		EA_R_ASSERT(features != NULL);
		output_name = ea_net_output_name(ctx->net, 0);
		EA_R_ASSERT(output_name != NULL);

		strncpy(ctx->out_info->name, output_name, sizeof(ctx->out_info->name) - 1);
		ctx->out_info->name[sizeof(ctx->out_info->name) - 1] = '\0';
		ctx->out_info->dtype = ea_tensor_dtype(features);

		const ea_data_format_t *output_data_format = ea_tensor_data_format(features);
		ctx->out_info->data_format = *output_data_format;

		const size_t *output_shape = ea_tensor_shape(features);
		ctx->out_info->shape[EA_N] = output_shape[EA_N];
		ctx->out_info->shape[EA_C] = output_shape[EA_C];
		ctx->out_info->shape[EA_H] = output_shape[EA_H];
		ctx->out_info->shape[EA_W] = output_shape[EA_W];
		ctx->out_info->pitch = ea_tensor_pitch(features);

		EA_LOG_DEBUG("network output:\n");
		EA_LOG_DEBUG("\t%s\n", output_name);
	} while (0);

	if (rval < 0) {
		if (ctx != NULL) {
			if (ctx->net != NULL) {
				ea_net_free(ctx->net);
				ctx->net = NULL;
			}
			if (ctx->token_embed_weight != NULL) {
				ea_tensor_free(ctx->token_embed_weight);
				ctx->token_embed_weight = NULL;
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

		if (token_embedded_fp32 != NULL) {
			ea_tensor_free(token_embedded_fp32);
			token_embedded_fp32 = NULL;
		}
	}

	return ctx;
}

int ea_owlvit_text_enc_inf(ea_owlvit_text_enc_t *ctx, ea_owlvit_port_t *input, ea_owlvit_port_t *output, uint32_t batch_num)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0, j = 0;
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

		token_embed_data = (__fp16 *)ea_tensor_data(ctx->token_embed_weight);
		EA_R_ASSERT(token_embed_data != NULL);

		EA_R_OK(ea_net_update_input(ctx->net, input->port_name, input->port));
		EA_R_OK(ea_net_update_output(ctx->net, output->port_name, output->port));


		for (i = 0; i < batch_num; i++) {
			tmp_token_tensor = ea_tensor_new_from_other_sub(input->port, i, i+1);
			EA_R_ASSERT(tmp_token_tensor != NULL);
			token_data = (uint16_t *)ea_tensor_data(tmp_token_tensor);
			EA_R_ASSERT(token_data != NULL);

			tmp_att_mask_tensor = ea_tensor_new_from_other_sub(ctx->att_mask_in_tensor, i, i+1);
			EA_R_ASSERT(tmp_att_mask_tensor != NULL);
			text_mask = (uint16_t *)ea_tensor_data(tmp_att_mask_tensor);
			EA_R_ASSERT(text_mask != NULL);

			const uint32_t mask_width = (uint32_t)ea_tensor_shape(tmp_att_mask_tensor)[EA_W];
			for (j = 0; j < mask_width; j++) {
				text_mask[j] = (token_data[j] > 0) ? 1 : 0;
			}

			tmp_gather_tensor = ea_tensor_new_from_other_sub(ctx->token_embed_in_tensor, i, i+1);
			EA_R_ASSERT(tmp_gather_tensor != NULL);
			gather_data = (__fp16 *)ea_tensor_data(tmp_gather_tensor);
			EA_R_ASSERT(gather_data != NULL);

			const uint32_t token_width = (uint32_t)ea_tensor_shape(tmp_token_tensor)[EA_W];
			const uint32_t gather_width = (uint32_t)ea_tensor_shape(tmp_gather_tensor)[EA_W];
			EA_R_OK(ea_gather(token_embed_data, token_data, gather_data,
							 EA_OWLVIT_TEXT_EMBEDDING_HEIGHT, token_width, gather_width));

			ea_tensor_free(tmp_token_tensor);
			tmp_token_tensor = NULL;
			ea_tensor_free(tmp_gather_tensor);
			tmp_gather_tensor = NULL;
		}
		EA_R_BREAK();

		EA_R_OK(ea_tensor_sync_cache(ctx->token_embed_in_tensor, EA_CPU, EA_VP));
		EA_R_OK(ea_tensor_sync_cache(ctx->att_mask_in_tensor, EA_CPU, EA_VP));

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
	}

	return rval;
}

void ea_owlvit_text_enc_deinit(ea_owlvit_text_enc_t *ctx)
{
	if (ctx != NULL) {
		if (ctx->net != NULL) {
			ea_net_free(ctx->net);
			ctx->net = NULL;
		}
		if (ctx->token_embed_weight != NULL) {
			ea_tensor_free(ctx->token_embed_weight);
			ctx->token_embed_weight = NULL;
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

	EA_LOG_NOTICE("owlvit_text_encoder_deinit\n");
}

ea_owlvit_nms_t *ea_owlvit_nms_init(ea_owlvit_nms_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_net_params_t net_param;
	ea_owlvit_nms_t *ctx = NULL;
	const char *input_name = NULL;
	const char *output_name = NULL;
	const ea_data_format_t *data_format = NULL;
	int input_count = 0, output_count = 0;

	do {
		EA_R_ASSERT(params != NULL);
		EA_R_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		ctx = (ea_owlvit_nms_t *)malloc(sizeof(ea_owlvit_nms_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_owlvit_nms_t));

		ctx->in_info = (ea_owlvit_port_msg_t *)malloc(3 * sizeof(ea_owlvit_port_msg_t));
		EA_R_ASSERT(ctx->in_info != NULL);
		memset(ctx->in_info, 0, 3 * sizeof(ea_owlvit_port_msg_t));
		if (params->enable_bbox_graph) {
			output_count = 2;
		} else {
			output_count = 1;
		}
		ctx->out_info = (ea_owlvit_port_msg_t *)malloc(output_count * sizeof(ea_owlvit_port_msg_t));
		EA_R_ASSERT(ctx->out_info != NULL);
		memset(ctx->out_info, 0, output_count * sizeof(ea_owlvit_port_msg_t));

		memset(&net_param, 0, sizeof(net_param));
		if (params->enable_bbox_graph) {
			net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
		} else {
			net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 0;
		}

		ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(ctx->net)->verbose_print = 1;
		}

		EA_R_OK(ea_net_config_input(ctx->net, params->image_embeds_in_name));
		EA_R_OK(ea_net_config_input(ctx->net, params->token_in_name));
		EA_R_OK(ea_net_config_input(ctx->net, params->text_features_in_name));
		EA_R_OK(ea_net_config_output(ctx->net, params->logits_out_name));

		if (params->enable_bbox_graph) {
			EA_R_OK(ea_net_config_output(ctx->net, params->boxes_out_name));
		}

		EA_R_OK(ea_net_load(ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1));

		input_count = ea_net_input_num(ctx->net);
		EA_R_ASSERT(input_count == 3);

		EA_LOG_DEBUG("network input:\n");
		for (int i = 0; i < input_count; i++) {
			ea_tensor_t *tmp_tensor = ea_net_input_by_index(ctx->net, i);
			EA_R_ASSERT(tmp_tensor != NULL);
			input_name = ea_net_input_name(ctx->net, i);
			EA_R_ASSERT(input_name != NULL);

			strncpy(ctx->in_info[i].name, input_name, sizeof(ctx->in_info[i].name) - 1);
			ctx->in_info[i].name[sizeof(ctx->in_info[i].name) - 1] = '\0';

			ctx->in_info[i].dtype = ea_tensor_dtype(tmp_tensor);
			data_format = ea_tensor_data_format(tmp_tensor);
			EA_R_ASSERT(data_format != NULL);
			ctx->in_info[i].data_format = *data_format;

			const size_t *shape = ea_tensor_shape(tmp_tensor);
			EA_R_ASSERT(shape != NULL);
			memcpy(ctx->in_info[i].shape, shape, 4 * sizeof(size_t));
			ctx->in_info[i].pitch = ea_tensor_pitch(tmp_tensor);

			EA_LOG_DEBUG("\t%s\n", input_name);
		}
		EA_R_BREAK();

		output_count = ea_net_output_num(ctx->net);
		EA_LOG_DEBUG("network output:\n");
		for (int i = 0; i < output_count; i++) {
			ea_tensor_t *output_tensor = ea_net_output_by_index(ctx->net, i);
			EA_R_ASSERT(output_tensor != NULL);
			output_name = ea_net_output_name(ctx->net, i);
			EA_R_ASSERT(output_name != NULL);

			strncpy(ctx->out_info[i].name, output_name, sizeof(ctx->out_info[i].name) - 1);
			ctx->out_info[i].name[sizeof(ctx->out_info[i].name) - 1] = '\0';

			ctx->out_info[i].dtype = ea_tensor_dtype(output_tensor);
			data_format = ea_tensor_data_format(output_tensor);
			EA_R_ASSERT(data_format != NULL);
			memcpy(&ctx->out_info[i].data_format, data_format, sizeof(ea_data_format_t));

			const size_t *shape = ea_tensor_shape(output_tensor);
			EA_R_ASSERT(shape != NULL);
			memcpy(ctx->out_info[i].shape, shape, 4 * sizeof(size_t));
			ctx->out_info[i].pitch = ea_tensor_pitch(output_tensor);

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

	return ctx;
}

int ea_owlvit_nms_inf(ea_owlvit_nms_t *ctx, ea_owlvit_port_t *input, ea_owlvit_port_t *output)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(input != NULL);
		EA_R_ASSERT(output != NULL);

		for (int i = 0; i < ea_net_input_num(ctx->net); i++) {
			EA_R_OK(ea_net_update_input(ctx->net, input[i].port_name, input[i].port));
		}
		EA_R_BREAK();
		for (int i = 0; i < ea_net_output_num(ctx->net); i++) {
			EA_R_OK(ea_net_update_output(ctx->net, output[i].port_name, output[i].port));
		}
		EA_R_BREAK();

		EA_R_OK(ea_net_forward(ctx->net, 1 /*batch*/));
		ctx->inf_vp_time = ea_net_params(ctx->net)->vp_time_us;
	} while (0);

	return rval;
}

void ea_owlvit_nms_deinit(ea_owlvit_nms_t *ctx)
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

	EA_LOG_NOTICE("owlvit_nms_deinit\n");
}
