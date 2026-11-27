/*******************************************************************************
 * ea_bevdet_inf.c
 *
 * History:
 *  2024/04/24  - [Qiangqiang Zhang] created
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


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "ea_bevdet_inf.h"
#include "bevdet_inf_cvflow.h"
#include "bevdet_inf_arm.h"


ea_bevdet_t *ea_bevdet_init(ea_bevdet_params_t *params)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	ea_bevdet_t *bevdet_ctx = NULL;

	do {
		EA_R_ASSERT(params != NULL);

		bevdet_ctx = (ea_bevdet_t *)malloc(sizeof(ea_bevdet_t));
		EA_R_ASSERT(bevdet_ctx != NULL);
		memset(bevdet_ctx, 0, sizeof(ea_bevdet_t));

		// common params
		bevdet_ctx->log_level = params->log_level;

		EA_R_OK(bevdet_inf_cvflow_init(bevdet_ctx, params));
		EA_R_OK(bevdet_inf_arm_init(bevdet_ctx, params));
	} while (0);

	if (rval < 0) {
		if (bevdet_ctx) {
			bevdet_inf_arm_deinit(bevdet_ctx);
			bevdet_inf_cvflow_deinit(bevdet_ctx);

			free(bevdet_ctx);
			bevdet_ctx = NULL;
		}
	}

	return bevdet_ctx;
}

void ea_bevdet_deinit(ea_bevdet_t *ctx)
{
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);

	if (ctx) {
		bevdet_inf_arm_deinit(ctx);
		bevdet_inf_cvflow_deinit(ctx);

		free(ctx);
		ctx = NULL;
	}

	EA_LOG_NOTICE("ea_bevdet_deinit\n");
}

int ea_bevdet_inf(ea_bevdet_t *ctx, ea_tensor_t *input_tensor, ea_bevdet_result_t *result)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);

	unsigned long cvflow_start_time = 0;
	unsigned long arm_start_time = 0;
	bevdet_inf_cvflow_result_t cvflow_result = {0};

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(ctx->log_level);

		cvflow_start_time = ea_gettime_us();
		EA_R_OK(bevdet_inf_cvflow_run(ctx, input_tensor, &cvflow_result));

		arm_start_time = ea_gettime_us();
		EA_R_OK(bevdet_inf_arm_run(ctx, &cvflow_result, result));

		result->inf_cvflow_time = arm_start_time - cvflow_start_time;
		result->inf_arm_time = ea_gettime_us() - arm_start_time;
	} while (0);

	return rval;
}

