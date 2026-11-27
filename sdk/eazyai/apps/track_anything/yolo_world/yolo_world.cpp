/*******************************************************************************
 * yolo_world.cpp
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

#include <cstring>
#include <fstream>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <eazyai_io.h>
#include <eazyai_inf.h>
#include "yolo_world.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int vocab_to_token_init(yolo_world_ctx_t *ctx)
{
	int rval = 0;
	int idx = 0;
	std::string s;
	std::ifstream infile;

	do {
		std::string tokenize(ctx->clip_text_enc_vocab_path);
		EA_LOG_DEBUG("Vocab path: %s\n", tokenize.c_str());

		infile.open(tokenize.data());
		if (!infile.good()) {
			EA_LOG_ERROR("Failed to open file.\n");
			rval = -1;
			break;
		}

		while (getline(infile, s)) {
			ctx->bpe.count++;
		}
		EA_LOG_DEBUG("The numbers of vocab root words: %d\n", ctx->bpe.count);

		ctx->bpe.bpe = (ea_io_clip_token_id_t *)malloc(ctx->bpe.count * sizeof(ea_io_clip_token_id_t));

		infile.clear();
		infile.seekg(0, std::ios::beg); // Move the file location pointer to the begining of the file.

		while (getline(infile, s)) {
			ctx->bpe.bpe[idx].token = (char *)malloc((s.length() + 1) * sizeof(char));
			std::strncpy(ctx->bpe.bpe[idx].token, s.c_str(), s.size());
			ctx->bpe.bpe[idx].token_id = idx;
			idx++;
		}
		infile.close();
		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			for (int j = 0; j < ctx->bpe.count; j++) {
				printf("root: %s, token_id: %d, root length: %ld\n",
						ctx->bpe.bpe[j].token, ctx->bpe.bpe[j].token_id, strlen(ctx->bpe.bpe[j].token));
			}
		}
	} while (0);

	if (rval < 0) {
		if (ctx) {
			if (ctx->bpe.bpe) {
				for (int i = 0; i < ctx->bpe.count; i++) {
					free(ctx->bpe.bpe[i].token);
					ctx->bpe.bpe[i].token = NULL;
				}
				free(ctx->bpe.bpe);
				ctx->bpe.bpe = NULL;
			}
		}
	}

	return rval;
}

static void vocab_to_token_deinit(yolo_world_ctx_t *ctx)
{
	int i = 0;

	if (ctx->bpe.bpe) {
		for (i = 0; i < ctx->bpe.count; i++) {
			free(ctx->bpe.bpe[i].token);
			ctx->bpe.bpe[i].token = NULL;
		}
		free(ctx->bpe.bpe);
		ctx->bpe.bpe = NULL;
	}
}

int yolo_world_text_encoder_init(yolo_world_ctx_t *ctx)
{
	int rval = 0;
	yolo_world_params_t *params = &ctx->params;
	ea_clip_text_params_t clip_text_enc_params;

	do {
		snprintf(ctx->clip_text_enc_vocab_path, MAX_PATH_STRLEN, "%s", params->clip_text_enc_vocab_path);
		RVAL_OK(vocab_to_token_init(ctx));

		memset(&clip_text_enc_params, 0, sizeof(ea_clip_text_params_t));
		clip_text_enc_params.log_level = params->log_level;
		clip_text_enc_params.model_path = params->clip_text_enc_model_path;
		clip_text_enc_params.token_embedded_weight_path = params->clip_text_enc_embedded_weight_path;
		clip_text_enc_params.max_batch_num = ctx->label_num;
		clip_text_enc_params.disable_output_fp16_2_fp32 = 1;
		ctx->clip_text_enc = ea_clip_text_enc_init(&clip_text_enc_params);
		EA_R_ASSERT(ctx->clip_text_enc != NULL);

		//CLIP text input info
		ctx->clip_text_in = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(ctx->clip_text_in != NULL);
		memset(ctx->clip_text_in, 0, sizeof(ea_clip_port_t));
		snprintf(ctx->clip_text_in->port_name, 128, "%s", ctx->clip_text_enc->in_info->name);
		ctx->clip_text_in->port = ea_tensor_new(ctx->clip_text_enc->in_info->dtype,
								ctx->clip_text_enc->in_info->shape,
								ctx->clip_text_enc->in_info->pitch);
		EA_R_ASSERT(ctx->clip_text_in->port != NULL);
		ea_tensor_set_data_format(ctx->clip_text_in->port, &ctx->clip_text_enc->in_info->data_format);

		//CLIP text output info
		ctx->clip_text_out = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(ctx->clip_text_out != NULL);
		memset(ctx->clip_text_out, 0, sizeof(ea_clip_port_t));
		snprintf(ctx->clip_text_out->port_name, 128, "%s", ctx->clip_text_enc->out_info->name);
		ctx->clip_text_out->port = ea_tensor_new(ctx->clip_text_enc->out_info->dtype,
								ctx->clip_text_enc->out_info->shape,
								ctx->clip_text_enc->out_info->pitch);

		EA_R_ASSERT(ctx->clip_text_out->port != NULL);
	} while (0);

	if (rval < 0) {
		yolo_world_text_encoder_deinit(ctx);
	}

	return rval;
}

int yolo_world_text_encoder_vp_forward(yolo_world_ctx_t *ctx, int batch_num)
{
	int rval = 0;
	do {
		RVAL_OK(ea_clip_text_enc_inf(ctx->clip_text_enc, ctx->clip_text_in,
			ctx->clip_text_out, batch_num));
	} while(0);
	return rval;
}

void yolo_world_text_encoder_deinit(yolo_world_ctx_t *ctx)
{
	if (ctx) {
		if (ctx->clip_text_in != NULL) {
			if (ctx->clip_text_in->port != NULL) {
				ea_tensor_free(ctx->clip_text_in->port);
				ctx->clip_text_in->port = NULL;
			}
			free(ctx->clip_text_in);
			ctx->clip_text_in = NULL;
		}
		if (ctx->clip_text_out != NULL) {
			if (ctx->clip_text_out->port != NULL) {
				ea_tensor_free(ctx->clip_text_out->port);
				ctx->clip_text_out->port = NULL;
			}
			free(ctx->clip_text_out);
			ctx->clip_text_out = NULL;
		}
		ea_clip_text_enc_deinit(ctx->clip_text_enc);
		vocab_to_token_deinit(ctx);
	}
}

int yolo_world_backbone_init(yolo_world_ctx_t *ctx)
{
	int rval = 0;
	yolo_world_params_t *params = &ctx->params;
	ea_yolo_world_params_t yolo_world_params;

	do {
		memset(&yolo_world_params, 0, sizeof(ea_yolo_world_params_t));
		yolo_world_params.model_path = params->yolo_world_model_path;
		yolo_world_params.text_feature_in_name = YOLO_WORLD_TEXT_FEATURE_IN_NAME;
		yolo_world_params.image_in_name = YOLO_WORLD_IMAGE_IN_NAME;
		yolo_world_params.boxes_scores_out_name = YOLO_WORLD_BBOXES_SCORES_NAME;
		yolo_world_params.nvp_affinity = params->nvp_affinity;
		yolo_world_params.log_level = params->log_level;
		yolo_world_params.max_batch_num = 1;

		yolo_world_params.conf_threshold = params->conf_threshold;
		yolo_world_params.nms_threshold = params->nms_threshold;
		yolo_world_params.label_num = ctx->label_num;
		yolo_world_params.top_k =  params->top_k;

		ctx->yolo_world = ea_yolo_world_init(&yolo_world_params);
		EA_R_ASSERT(ctx->yolo_world != NULL);

		ctx->text_feature_in = (ea_yolo_world_port_t *)malloc(sizeof(ea_yolo_world_port_t));
		EA_R_ASSERT(ctx->text_feature_in != NULL);
		memset(ctx->text_feature_in, 0, sizeof(ea_yolo_world_port_t));
		snprintf(ctx->text_feature_in->port_name, MAX_PORT_STRLEN, "%s", ctx->yolo_world->text_feature_port_info->name);
		ctx->text_feature_in->port = ea_tensor_new(ctx->yolo_world->text_feature_port_info->dtype,
							ctx->yolo_world->text_feature_port_info->shape,
							ctx->yolo_world->text_feature_port_info->pitch);
		EA_R_ASSERT(ctx->text_feature_in->port != NULL);
		ea_tensor_set_data_format(ctx->text_feature_in->port, &ctx->yolo_world->text_feature_port_info->data_format);

		ctx->image_in = (ea_yolo_world_port_t *)malloc(sizeof(ea_yolo_world_port_t));
		EA_R_ASSERT(ctx->image_in != NULL);
		memset(ctx->image_in, 0, sizeof(ea_yolo_world_port_t));
		snprintf(ctx->image_in->port_name, MAX_PORT_STRLEN, "%s", ctx->yolo_world->image_port_info->name);
		ctx->image_in->port = ea_tensor_new(ctx->yolo_world->image_port_info->dtype,
							ctx->yolo_world->image_port_info->shape,
							ctx->yolo_world->image_port_info->pitch);
		EA_R_ASSERT(ctx->image_in->port != NULL);
		ea_tensor_set_data_format(ctx->image_in->port, &ctx->yolo_world->image_port_info->data_format);
	} while (0);

	if (rval < 0) {
		yolo_world_backbone_deinit(ctx);
	}

	return rval;
}

void yolo_world_backbone_deinit(yolo_world_ctx_t *ctx)
{
	if (ctx) {
		if (ctx->text_feature_in != NULL) {
			if (ctx->text_feature_in->port != NULL) {
				ea_tensor_free(ctx->text_feature_in->port);
				ctx->text_feature_in->port = NULL;
			}
			free(ctx->text_feature_in);
			ctx->text_feature_in = NULL;
		}
		if (ctx->image_in != NULL) {
			if (ctx->image_in->port != NULL) {
				ea_tensor_free(ctx->image_in->port);
				ctx->image_in->port = NULL;
			}
			free(ctx->image_in);
			ctx->image_in = NULL;
		}
		ea_yolo_world_deinit(ctx->yolo_world);
	}
}

int yolo_world_backbone_vp_forward(yolo_world_ctx_t *ctx, int batch_num)
{
	int rval = 0;
	do {
		RVAL_OK(ea_yolo_world_inf(ctx->yolo_world,
			ctx->text_feature_in, ctx->image_in, &ctx->result, batch_num));
	} while(0);
	return rval;
}
