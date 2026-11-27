/*******************************************************************************
 * ea_semantic_seg_inf.c
 *
 * History:
 *  2024/11/25  - [Qiangqiang Zhang] created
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

#include "ea_semantic_seg_inf.h"


#ifndef ASSERT_STRING_IS_NOT_NULL
#define ASSERT_STRING_IS_NOT_NULL(string) \
	if ((string == NULL) || (strlen(string) == 0)) { \
		rval = EA_FAIL; \
		EA_LOG_ERROR("%s is null !\n", #string); \
		break; \
	}
#endif

ea_semantic_seg_t *ea_semantic_seg_init(ea_semantic_seg_params_t *params)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);

	ea_semantic_seg_t *semantic_seg_ctx = NULL;
	ea_net_params_t net_param;
	ea_tensor_t *input_tensor = NULL;
	ea_tensor_t *output_tensor = NULL;

	do {
		EA_R_ASSERT(params != NULL);

		// malloc ctx
		semantic_seg_ctx = (ea_semantic_seg_t *)malloc(sizeof(ea_semantic_seg_t));
		EA_R_ASSERT(semantic_seg_ctx != NULL);
		memset(semantic_seg_ctx, 0, sizeof(ea_semantic_seg_t));

		// common params
		semantic_seg_ctx->log_level = params->log_level;
		EA_LOG_SET_LOCAL(semantic_seg_ctx->log_level);

		// init network
		memset(&net_param, 0, sizeof(net_param));
		if (semantic_seg_ctx->log_level == EA_LOG_LEVEL_VERBOSE) {
			net_param.verbose_print = 1;
		}
		semantic_seg_ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(semantic_seg_ctx->net != NULL);

		ASSERT_STRING_IS_NOT_NULL(params->input_name);
		ASSERT_STRING_IS_NOT_NULL(params->output_name);
		ea_net_config_input(semantic_seg_ctx->net, params->input_name);
		ea_net_config_output(semantic_seg_ctx->net, params->output_name);

		ASSERT_STRING_IS_NOT_NULL(params->model_path);
		EA_R_OK(ea_net_load(semantic_seg_ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/));

		input_tensor = ea_net_input(semantic_seg_ctx->net, params->input_name);
		output_tensor = ea_net_output(semantic_seg_ctx->net, params->output_name);
		EA_R_ASSERT(input_tensor != NULL);
		EA_R_ASSERT(output_tensor != NULL);

		// For port info
		/* input */
		snprintf(semantic_seg_ctx->input_info.name, EA_SEMANTIC_SEG_MAX_STR_LEN, "%s", params->input_name);
		semantic_seg_ctx->input_info.data_type = ea_tensor_dtype(input_tensor); // EA_U8, convenient to ea_tensor_new()
		memcpy(&semantic_seg_ctx->input_info.data_format, ea_tensor_data_format(input_tensor),
			sizeof(semantic_seg_ctx->input_info.data_format));  // such as: 0,0,0,0, for EA_OTHER_xx
		memcpy(semantic_seg_ctx->input_info.shape, ea_tensor_shape(input_tensor), EA_DIM * sizeof(size_t));
		semantic_seg_ctx->input_info.pitch = ea_tensor_pitch(input_tensor);
		/* output */
		snprintf(semantic_seg_ctx->output_info.name, EA_SEMANTIC_SEG_MAX_STR_LEN, "%s", params->output_name);
		semantic_seg_ctx->output_info.data_type = ea_tensor_dtype(output_tensor); // EA_U8, convenient to ea_tensor_new()
		memcpy(&semantic_seg_ctx->output_info.data_format, ea_tensor_data_format(output_tensor),
			sizeof(semantic_seg_ctx->output_info.data_format));  // such as: 0,0,0,0, for EA_OTHER_xx
		memcpy(semantic_seg_ctx->output_info.shape, ea_tensor_shape(output_tensor), EA_DIM * sizeof(size_t));
		semantic_seg_ctx->output_info.pitch = ea_tensor_pitch(output_tensor);

		EA_LOG_NOTICE("For semantic_seg_inf, input: [shape: %ldx%ldx%ldx%ld, pitch: %ld, data_type:%d], "
					"output: [shape: %ldx%ldx%ldx%ld, pitch: %ld, data_type:%d] \n",
			ea_tensor_shape(input_tensor)[EA_N], ea_tensor_shape(input_tensor)[EA_C],
			ea_tensor_shape(input_tensor)[EA_H], ea_tensor_shape(input_tensor)[EA_W],
			ea_tensor_pitch(input_tensor), ea_tensor_dtype(input_tensor),
			ea_tensor_shape(output_tensor)[EA_N], ea_tensor_shape(output_tensor)[EA_C],
			ea_tensor_shape(output_tensor)[EA_H], ea_tensor_shape(output_tensor)[EA_W],
			ea_tensor_pitch(output_tensor), ea_tensor_dtype(output_tensor)
		);
	} while (0);

	if (rval < 0) {
		if (semantic_seg_ctx) {
			if (semantic_seg_ctx->net) {
				ea_net_free(semantic_seg_ctx->net);
				semantic_seg_ctx->net = NULL;
			}

			free(semantic_seg_ctx);
			semantic_seg_ctx = NULL;
		}
	}

	return semantic_seg_ctx;
}

void ea_semantic_seg_deinit(ea_semantic_seg_t *semantic_seg_ctx)
{
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);

	if (semantic_seg_ctx) {
		if (semantic_seg_ctx->net) {
			ea_net_free(semantic_seg_ctx->net);
			semantic_seg_ctx->net = NULL;
		}

		free(semantic_seg_ctx);
		semantic_seg_ctx = NULL;
	}

	EA_LOG_NOTICE("ea_semantic_seg_deinit\n");
}

int ea_semantic_seg_inf(ea_semantic_seg_t *semantic_seg_ctx, ea_tensor_t *input_tensor, ea_tensor_t *output_tensor)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	unsigned long cvflow_start_time = 0;

	do {
		EA_R_ASSERT(semantic_seg_ctx != NULL);
		EA_R_ASSERT(input_tensor != NULL);
		EA_R_ASSERT(output_tensor != NULL);
		EA_LOG_SET_LOCAL(semantic_seg_ctx->log_level);

		if (semantic_seg_ctx->log_level >= EA_LOG_LEVEL_DEBUG) {
			cvflow_start_time = ea_gettime_us();
		}

		EA_R_OK(ea_net_update_input(semantic_seg_ctx->net, semantic_seg_ctx->input_info.name, input_tensor));
		EA_R_OK(ea_net_update_output(semantic_seg_ctx->net, semantic_seg_ctx->output_info.name, output_tensor));

		EA_R_OK(ea_net_forward(semantic_seg_ctx->net, 1/*batch*/));

		EA_R_OK(ea_tensor_sync_cache(output_tensor, EA_VP, EA_CPU));

		if (semantic_seg_ctx->log_level >= EA_LOG_LEVEL_DEBUG) {
			printf("For semantic_seg_inf, CVFlow time: %ld us \n", ea_gettime_us() - cvflow_start_time);
		}
	} while (0);

	return rval;
}

