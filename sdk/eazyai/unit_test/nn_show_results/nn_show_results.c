/*******************************************************************************
 * nn_show_results.c
 *
 * History:
 *  2023/02/24  - [Yang Cao] created
 *
 *
 * Copyright (c) 2023 Ambarella International LP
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
#include <pthread.h>

#include <eazyai.h>

#include "nn_arm.h"
#include "nn_show_results.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

ea_display_t *nn_show_results_init(nn_show_results_params_t *params)
{
	ea_display_params_t display_params = {0};
	ea_display_t *display = NULL;

	do {
		if (params == NULL) {
			EA_LOG_ERROR("nn show init failed because the pointer of parameters is NULL.\n");
			break;
		}
		if (params->out_type_map & NN_OUT_DST_VOUT) {
			display = ea_display_new(EA_DISPLAY_VOUT,
				params->vout_id, params->draw_mode, NULL);
		} else if (params->out_type_map & NN_OUT_DST_STREAM) {
			display_params.overlay_buffer_offset =
				params->overlay_buffer_offset;
			display = ea_display_new(EA_DISPLAY_STREAM,
				params->stream_id, params->draw_mode, &display_params);
		} else if (params->out_type_map & NN_OUT_DST_JPEG) {
			ea_utils_env_callbacks_register();

			if ((params->output_dir == NULL) ||
					(strlen(params->output_dir) == 0)) {
				EA_LOG_ERROR("For png or jpg files as input images, please set folder path by option --output_dir to store result images.\n");
				break;
			}
			display = ea_display_new(EA_DISPLAY_JPEG,
				EA_TENSOR_COLOR_MODE_BGR, params->draw_mode,
				(void *)params->output_dir);
		} else {
			EA_LOG_NOTICE("Ignore saving | showing results. Support VOUT|STREAM|JPEG|PNG input only.\n");
		}
	} while (0);

	return display;
}

void nn_show_results_process(nn_arm_context_t *ctx, ea_img_resource_data_t *img, int id)
{
	if (ctx->arm_task->nn_arm_show_result) {
		ctx->arm_task->nn_arm_show_result(ctx,
			img->tensor_group[id]);
	}
}

void nn_show_results_deinit(ea_display_t *display)
{
	if (display != NULL) {
		ea_display_free(display);
	}
}
