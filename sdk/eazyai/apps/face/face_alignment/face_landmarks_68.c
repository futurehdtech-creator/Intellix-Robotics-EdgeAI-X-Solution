/*******************************************************************************
 * face_landmarks_68.c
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

#include "face_landmarks_68.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int face_landmarks_68_init(face_landmarks_68_t *face_landmarks_68, const face_landmarks_68_params_t *params)
{
	int rval = 0;

	do {
		RVAL_ASSERT(face_landmarks_68 != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->model_path != NULL);
		EA_LOG_SET_LOCAL(params->log_level);
		memset(face_landmarks_68, 0, sizeof(face_landmarks_68_t));
		RVAL_ASSERT(params->max_batch_num < FACE_LANDMARKS_68_MAX_OUT_NUM);
		face_landmarks_68->max_batch_num = params->max_batch_num;

		face_landmarks_68->net = ea_net_new(NULL);
		RVAL_ASSERT(face_landmarks_68->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(face_landmarks_68->net)->verbose_print = 1;
		}

		ea_net_config_input(face_landmarks_68->net, FACE_LANDMARKS_68_INPUT_NAME);
		ea_net_config_output(face_landmarks_68->net, FACE_LANDMARKS_68_OUTPUT_NAME);
		RVAL_OK(ea_net_load(face_landmarks_68->net, EA_NET_LOAD_FILE, (void *)params->model_path, params->max_batch_num));

		face_landmarks_68->input_tensor = ea_net_input(face_landmarks_68->net, FACE_LANDMARKS_68_INPUT_NAME);
		face_landmarks_68->output_tensor = ea_net_output(face_landmarks_68->net, FACE_LANDMARKS_68_OUTPUT_NAME);
	} while (0);

	if (rval < 0) {
		if (face_landmarks_68) {
			if (face_landmarks_68->net) {
				ea_net_free(face_landmarks_68->net);
				face_landmarks_68->net = NULL;
			}
		}
	}

	return rval;
}

void face_landmarks_68_deinit(face_landmarks_68_t *face_landmarks_68)
{
	if (face_landmarks_68) {
		if (face_landmarks_68->net) {
			ea_net_free(face_landmarks_68->net);
			face_landmarks_68->net = NULL;
		}
	}

	EA_LOG_NOTICE("face_landmarks_68_deinit\n");
}

ea_tensor_t *face_landmarks_68_input(face_landmarks_68_t *face_landmarks_68)
{
	return face_landmarks_68->input_tensor;
}

int face_landmarks_68_vp_forward(face_landmarks_68_t *face_landmarks_68, int batch_num)
{
	int rval = 0;

	do {
		RVAL_ASSERT(batch_num <= face_landmarks_68->max_batch_num);
		face_landmarks_68->batch_num = batch_num;
		RVAL_OK(ea_net_forward(face_landmarks_68->net, batch_num));
	} while (0);

	return rval;
}

int face_landmarks_68_arm_post_process(face_landmarks_68_t *face_landmarks_68, face_landmarks_68_result_t *result)
{
	int rval = 0;
	int i;
	ea_tensor_t *tensor = face_landmarks_68->output_tensor;

	do {
		result->valid_count = face_landmarks_68->batch_num;
		for (i = 0; i < face_landmarks_68->batch_num; i++) {
			RVAL_OK(ea_tensor_sync_cache(tensor, EA_VP, EA_CPU));
			memcpy(result->landmarks[i],
				(uint8_t *)ea_tensor_data(tensor) +
				i * ea_tensor_shape(tensor)[1] * ea_tensor_shape(tensor)[2] * ea_tensor_pitch(tensor),
				sizeof(result->landmarks[0]));
		}

		RVAL_BREAK();
	} while (0);

	return rval;
}
