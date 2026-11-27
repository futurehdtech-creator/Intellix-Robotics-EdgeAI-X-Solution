/*******************************************************************************
 * robust_video_matting.c
 *
 * History:
 *  2020/09/28  - [Du You] created
 *
 *
 * Copyright (c) 2020 Ambarella International LP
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

#include <signal.h>
#include <fcntl.h>

#include <eazyai.h>

#include "robust_video_matting.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int robust_video_matting_init(robust_video_matting_t *robust_video_matting, const robust_video_matting_params_t *params)
{
	int rval = 0;
	ea_net_config_output_params_t config_output_params;
	ea_tensor_t *recurrent_output_tensor = NULL;
	int i;

	do {
		RVAL_OK(robust_video_matting != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->model_path != NULL);
		EA_LOG_SET_LOCAL(params->log_level);

		memset(robust_video_matting, 0, sizeof(robust_video_matting_t));
		robust_video_matting->net = ea_net_new(NULL);
		RVAL_ASSERT(robust_video_matting->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(robust_video_matting->net)->verbose_print = 1;
		}

		ea_net_config_input(robust_video_matting->net, params->src_name);
		ea_net_config_output(robust_video_matting->net, params->alpha_name);
		robust_video_matting->alpha_name = params->alpha_name;
		memset(&config_output_params, 0, sizeof(ea_net_config_output_params_t));
		config_output_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
		for (i = 0; i < ROBUST_VIDEO_MATTING_RECURRENT_PORT_NUM; i++) {
			ea_net_config_input(robust_video_matting->net, params->recurrent_input_names[i]);
			ea_net_config_output_ext(robust_video_matting->net, params->recurrent_output_names[i], &config_output_params);
		}

		RVAL_OK(ea_net_load(robust_video_matting->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/));
		robust_video_matting->src_tensor = ea_net_input(robust_video_matting->net, params->src_name);
		RVAL_ASSERT(robust_video_matting->src_tensor != NULL);
		robust_video_matting->alpha_tensor = ea_net_output(robust_video_matting->net, params->alpha_name);
		RVAL_ASSERT(robust_video_matting->alpha_tensor != NULL);
		for (i = 0; i < ROBUST_VIDEO_MATTING_RECURRENT_PORT_NUM; i++) {
			recurrent_output_tensor = ea_net_output(robust_video_matting->net, params->recurrent_output_names[i]);
			RVAL_ASSERT(recurrent_output_tensor != NULL);
			memset(ea_tensor_data(recurrent_output_tensor), 0, ea_tensor_size(recurrent_output_tensor));
			ea_tensor_sync_cache(recurrent_output_tensor, EA_CPU, EA_VP);
			RVAL_OK(ea_net_update_input(robust_video_matting->net, params->recurrent_input_names[i], recurrent_output_tensor));
		}
		RVAL_BREAK();
	} while (0);

	if (rval < 0) {
		if (robust_video_matting) {
			if (robust_video_matting->net) {
				ea_net_free(robust_video_matting->net);
				robust_video_matting->net = NULL;
			}
		}
	}

	return rval;
}

void robust_video_matting_deinit(robust_video_matting_t *robust_video_matting)
{
	if (robust_video_matting) {
		if (robust_video_matting->net) {
			ea_net_free(robust_video_matting->net);
			robust_video_matting->net = NULL;
		}
	}

	EA_LOG_NOTICE("robust_video_matting_deinit\n");
}

ea_tensor_t *robust_video_matting_input(robust_video_matting_t *robust_video_matting)
{
	return robust_video_matting->src_tensor;
}

ea_tensor_t *robust_video_matting_output_alpha(robust_video_matting_t *robust_video_matting)
{
	return robust_video_matting->alpha_tensor;
}

int robust_video_matting_update_output_alpha(robust_video_matting_t *robust_video_matting, ea_tensor_t *output)
{
	int rval = 0;

	do {
		RVAL_OK(ea_net_update_output(robust_video_matting->net, robust_video_matting->alpha_name, output));
	} while (0);

	return rval;
}

int robust_video_matting_vp_forward(robust_video_matting_t *robust_video_matting)
{
	int rval = 0;

	do {
		RVAL_OK(ea_net_forward(robust_video_matting->net, 1/*batch*/));
	} while (0);

	return rval;
}
