/*******************************************************************************
 * mobilefacenets.c
 *
 * History:
 *  2020/07/23  - [Du You] created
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

#include <signal.h>
#include <fcntl.h>

#include <eazyai.h>

#include "mobilefacenets.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int mobilefacenets_init(mobilefacenets_t *mobilefacenets, const mobilefacenets_params_t *params)
{
	int rval = 0;

	do {
		RVAL_ASSERT(mobilefacenets != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->model_path != NULL);
		EA_LOG_SET_LOCAL(params->log_level);
		memset(mobilefacenets, 0, sizeof(mobilefacenets_t));
		RVAL_ASSERT(params->max_batch_num < MOBILEFACENETS_MAX_OUT_NUM);
		mobilefacenets->max_batch_num = params->max_batch_num;

		mobilefacenets->net = ea_net_new(NULL);
		RVAL_ASSERT(mobilefacenets->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(mobilefacenets->net)->verbose_print = 1;
		}

		ea_net_config_input(mobilefacenets->net, MOBILEFACENETS_INPUT_NAME);
		ea_net_config_output(mobilefacenets->net, MOBILEFACENETS_OUTPUT_NAME);
		RVAL_OK(ea_net_load(mobilefacenets->net, EA_NET_LOAD_FILE, (void *)params->model_path, params->max_batch_num));

		mobilefacenets->input_tensor = ea_net_input(mobilefacenets->net, MOBILEFACENETS_INPUT_NAME);
		mobilefacenets->feature_vectors_tensor = ea_net_output(mobilefacenets->net, MOBILEFACENETS_OUTPUT_NAME);
	} while (0);

	if (rval < 0) {
		if (mobilefacenets) {
			if (mobilefacenets->net) {
				ea_net_free(mobilefacenets->net);
				mobilefacenets->net = NULL;
			}
		}
	}

	return rval;
}

void mobilefacenets_deinit(mobilefacenets_t *mobilefacenets)
{
	if (mobilefacenets) {
		if (mobilefacenets->net) {
			ea_net_free(mobilefacenets->net);
			mobilefacenets->net = NULL;
		}
	}

	EA_LOG_NOTICE("mobilefacenets_deinit\n");
}

ea_tensor_t *mobilefacenets_input(mobilefacenets_t *mobilefacenets)
{
	return mobilefacenets->input_tensor;
}

int mobilefacenets_vp_forward(mobilefacenets_t *mobilefacenets, int batch_num)
{
	int rval = 0;

	do {
		RVAL_ASSERT(batch_num <= mobilefacenets->max_batch_num);
		mobilefacenets->batch_num = batch_num;
		RVAL_OK(ea_net_forward(mobilefacenets->net, batch_num));
	} while (0);

	return rval;
}

int mobilefacenets_arm_post_process(mobilefacenets_t *mobilefacenets, mobilefacenets_result_t *result)
{
	int rval = 0;
	int i;
	ea_tensor_t *tensor = mobilefacenets->feature_vectors_tensor;

	do {
		result->valid_count = mobilefacenets->batch_num;
		RVAL_OK(ea_tensor_sync_cache(tensor, EA_VP, EA_CPU));
		for (i = 0; i < mobilefacenets->batch_num; i++) {
			memcpy(result->feature_vectors[i],
				(uint8_t *)ea_tensor_data(tensor) +
				i * ea_tensor_shape(tensor)[1] * ea_tensor_shape(tensor)[2] * ea_tensor_pitch(tensor),
				sizeof(result->feature_vectors[0]));
		}
	} while (0);

	return rval;
}
