/*******************************************************************************
 * nn_inference.c
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
 *
 *
 * Copyright (c) 2022 Ambarella International LP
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
#include <string.h>
#include <eazyai.h>

#include "nn_inference.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int nn_inference_init(nn_inference_t *nn, const nn_inference_params_t *params)
{
	int rval = EA_SUCCESS;
	int i = 0;
	ea_net_params_t net_param;
	do {
		RVAL_ASSERT(nn != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->model_path != NULL);
		EA_LOG_SET_LOCAL(params->log_level);
		memset(nn, 0, sizeof(nn_inference_t));
		memset(&net_param, 0, sizeof(net_param));
		net_param.ades_cmd_file = params->ades_cmd_file;
		net_param.acinf_gpu_id = params->acinf_gpu_id;
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = params->disable_output_fp16_2_fp32;
		net_param.nvp_affinity = params->nvp_id_map;
		net_param.priority = params->priority;
		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			net_param.verbose_print = 1;
		}
		nn->net = ea_net_new(&net_param);
		RVAL_ASSERT(nn->net != NULL);

		RVAL_OK(ea_net_load(nn->net, EA_NET_LOAD_FILE, (void *)params->model_path, params->batch));
		nn->batch = params->batch;

		nn->in_num = ea_net_input_num(nn->net);
		RVAL_ASSERT(nn->in_num <= NN_MAX_PORT_NUM);
		for (i = 0; i < nn->in_num; i++) {
			nn->in_info[i].name = ea_net_input_name(nn->net, i);
			nn->in_info[i].tensor = ea_net_input_by_index(nn->net, i);
		}
		EA_LOG_NOTICE("network input:\n");
		for (i = 0; i < nn->in_num; i++) {
			EA_LOG_NOTICE("%s\n", nn->in_info[i].name);
		}

		nn->out_num = ea_net_output_num(nn->net);
		RVAL_ASSERT(nn->out_num <= NN_MAX_PORT_NUM);
		for (i = 0; i < nn->out_num; i++) {
			nn->out_info[i].name = ea_net_output_name(nn->net, i);
			nn->out_info[i].tensor = ea_net_output_by_index(nn->net, i);
		}
		EA_LOG_NOTICE("network output:\n");
		for (i = 0; i < nn->out_num; i++) {
			EA_LOG_NOTICE("%s\n", nn->out_info[i].name);
		}

	} while (0);

	if (rval < 0) {
		if (nn) {
			if (nn->net) {
				ea_net_free(nn->net);
				nn->net = NULL;
			}
		}
	}

	EA_LOG_NOTICE("nn_inference_init\n");

	return rval;
}

void nn_inference_deinit(nn_inference_t *nn)
{
	if (nn) {
		if (nn->net) {
			ea_net_free(nn->net);
			nn->net = NULL;
		}
	}

	EA_LOG_NOTICE("nn_inference_deinit\n");
}

ea_tensor_t *nn_inference_input(nn_inference_t *nn, int index)
{
	return (nn->in_info[index].tensor);
}

int nn_inference_process(nn_inference_t *nn)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_OK(ea_net_forward(nn->net, nn->batch));
	} while (0);

	return rval;
}
