/*******************************************************************************
 * nn_postprocess.c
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
#include "nn_common.h"
#include "nn_postprocess.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int nn_postp_process(nn_postp_ctx_type_t *ctx, vp_output_t *vp_output, ea_img_resource_data_t *img, ea_tensor_t *bgr)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(img != NULL);
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(ctx != NULL);
		ctx->nn_arm_ctx.file_path = img->file_path;
		ctx->nn_arm_ctx.mono_pts = img->mono_pts;

		if (ctx->params.mode == RUN_MODE_LIVE) {
			if (ctx->params.enable_pyramid_flag == 1) {
				ctx->nn_arm_ctx.cur_me0_tensor = NULL;
				ctx->nn_arm_ctx.cur_me1_tensor = NULL;
			} else {
				ctx->nn_arm_ctx.cur_me0_tensor = img->tensor_group[1];
				ctx->nn_arm_ctx.cur_me1_tensor = img->tensor_group[2];
			}

			if (ctx->params.enable_fsync_flag == 0) {
				ctx->nn_arm_ctx.dsp_pts = 0;
			} else {
				ctx->nn_arm_ctx.dsp_pts = img->dsp_pts;
			}
			ctx->nn_arm_ctx.bgr = bgr;
		} else if (ctx->params.mode == RUN_MODE_FILE) {
			ctx->nn_arm_ctx.bgr = img->tensor_group[0];
		} else {
			EA_LOG_ERROR("postprocess cannot support %d mode.\n", ctx->params.mode);
			rval = EA_FAIL;
		}
		RVAL_BREAK();
		RVAL_OK(ctx->nn_arm_ctx.arm_task->nn_arm_post_process(&ctx->nn_arm_ctx,
			vp_output, ctx->params.labels, ctx->params.class_num));
	} while (0);

	return rval;
}

nn_postp_ctx_type_t *nn_postp_init(nn_postp_params_t *params)
{
	int rval = EA_SUCCESS;
	nn_postp_ctx_type_t *ctx = NULL;

	do {
		RVAL_ASSERT(params != NULL);
		EA_LOG_SET_LOCAL(params->log_level);
		ctx = (nn_postp_ctx_type_t *)malloc(sizeof(*ctx));
		RVAL_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(*ctx));
		memcpy(&ctx->params, params, sizeof(*params));

		ctx->nn_arm_ctx.arm_task = nn_arm_task_get(params->arm_nn_name);
		if (ctx->nn_arm_ctx.arm_task == NULL) {
			EA_LOG_ERROR("cannot find %s post-processing.\n", params->arm_nn_name);
			rval = -1;
			break;
		}

		ctx->nn_arm_ctx.input = params->input;
		ctx->nn_arm_ctx.in_mode = params->mode;
		ctx->nn_arm_ctx.output_dir = params->output_dir;
		ctx->nn_arm_ctx.extra_input = params->extra_input;
		ctx->nn_arm_ctx.vp_output = params->vp_output;
		ctx->nn_arm_ctx.display = params->display;
		ctx->nn_arm_ctx.roi = &(ctx->params.roi);
		ctx->nn_arm_ctx.f_result = params->f_result;
		ctx->nn_arm_ctx.label_count = params->class_num;
		RVAL_ASSERT(ctx->nn_arm_ctx.arm_task->nn_arm_init != NULL)
		RVAL_OK(ctx->nn_arm_ctx.arm_task->nn_arm_init(&ctx->nn_arm_ctx,
			params->lua_file_path));
	} while (0);

	if (rval < 0) {
		if (ctx) {
			nn_postp_deinit(ctx);
			ctx = NULL;
		}
	}

	return ctx;
}

void nn_postp_deinit(nn_postp_ctx_type_t *ctx)
{
	if (ctx != NULL) {
		if (ctx->nn_arm_ctx.arm_task != NULL) {
			if (ctx->nn_arm_ctx.arm_task->nn_arm_deinit != NULL) {
				ctx->nn_arm_ctx.arm_task->nn_arm_deinit(&ctx->nn_arm_ctx);
			}
		}

		free(ctx);
	}
}
