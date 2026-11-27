/*******************************************************************************
 * reid.c
 *
 * History:
 *  2024/01/24  - [Sikun Liu] created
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

#include <eazyai.h>
#include "core/ea_log.h"
#include "core/ea_net.h"
#include "core/ea_tensor.h"

#include "reid.h"

#define REID_MODEL_INPUT_NAME "input"
#define REID_MODEL_OUTPUT_NAME "output"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int reid_init(reid_backbone_t *reid_backbone_ctx, const char *model_path, int log_level)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(reid_backbone_ctx != NULL);
		RVAL_ASSERT(model_path != NULL);
		EA_LOG_SET_LOCAL(log_level);
		memset(reid_backbone_ctx, 0, sizeof(reid_backbone_t));

		reid_backbone_ctx->net = ea_net_new(NULL);
		RVAL_ASSERT(reid_backbone_ctx->net != NULL);
		if (log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(reid_backbone_ctx->net)->verbose_print = 1;
		}

		RVAL_OK(ea_net_config_input(reid_backbone_ctx->net, REID_MODEL_INPUT_NAME));
		RVAL_OK(ea_net_config_output(reid_backbone_ctx->net, REID_MODEL_OUTPUT_NAME));
		RVAL_OK(ea_net_load(reid_backbone_ctx->net, EA_NET_LOAD_FILE, (void *)model_path, 1/*max_batch*/));
		RVAL_BREAK();
		reid_backbone_ctx->input_tensor = ea_net_input(reid_backbone_ctx->net, REID_MODEL_INPUT_NAME);
		reid_backbone_ctx->output_tensor = ea_net_output(reid_backbone_ctx->net, REID_MODEL_OUTPUT_NAME);
		RVAL_ASSERT(reid_backbone_ctx->input_tensor != NULL);
		RVAL_ASSERT(reid_backbone_ctx->output_tensor != NULL);

		reid_backbone_ctx->input_height = ea_tensor_shape(reid_backbone_ctx->input_tensor)[2];
		reid_backbone_ctx->input_width = ea_tensor_shape(reid_backbone_ctx->input_tensor)[3];
		reid_backbone_ctx->output_dim = ea_tensor_shape(reid_backbone_ctx->output_tensor)[1];
		if (reid_backbone_ctx->output_dim != REID_FEATURE_SIZE) {
			EA_LOG_ERROR("reid feature size error!\n");
			rval = EA_FAIL;
		}
	} while (0);

	if (rval < 0) {
		if (reid_backbone_ctx->net) {
			ea_net_free(reid_backbone_ctx->net);
			reid_backbone_ctx->net = NULL;
		}
	}

	return rval;
}

void reid_deinit(reid_backbone_t *reid_backbone_ctx)
{
	if (reid_backbone_ctx->net != NULL) {
		ea_net_free(reid_backbone_ctx->net);
		reid_backbone_ctx->net = NULL;
	}

	EA_LOG_NOTICE("reid deinit\n");
}

int reid_vp_forward(reid_backbone_t *reid_backbone_ctx)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_OK(ea_net_forward(reid_backbone_ctx->net, 1/*batch*/));
	} while (0);

	return rval;
}

ea_tensor_t *reid_input(reid_backbone_t *reid_backbone_ctx)
{
	return reid_backbone_ctx->input_tensor;
}

int reid_get_feature_data(reid_backbone_t *reid_backbone_ctx, float *data)
{
	int rval = EA_SUCCESS;
	float *tensor_data = NULL;
	int i = 0;
	float norm = 0.0;
	int pitch = 0;
	do {
		RVAL_ASSERT(data);
		RVAL_ASSERT(reid_backbone_ctx);
		ea_tensor_sync_cache(reid_backbone_ctx->output_tensor, EA_VP, EA_CPU);
		tensor_data = (float *)ea_tensor_data_for_read(reid_backbone_ctx->output_tensor, EA_CPU);
		pitch = ea_tensor_pitch(reid_backbone_ctx->output_tensor) / sizeof(float);
		RVAL_ASSERT(tensor_data);
		for (i = 0; i < REID_FEATURE_SIZE; ++i) {
			norm += tensor_data[i*pitch]*tensor_data[i*pitch];
		}

		norm = sqrt(norm);
		for (i = 0; i < REID_FEATURE_SIZE; ++i) {
			data[i] = tensor_data[i*pitch] / (norm + FLT_MIN);
		}
	} while (0);

	return rval;
}