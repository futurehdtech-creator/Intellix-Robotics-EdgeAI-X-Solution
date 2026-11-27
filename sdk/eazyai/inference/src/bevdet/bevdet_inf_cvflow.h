/*******************************************************************************
 * bevdet_inf_cvflow.h
 *
 * History:
 *    2024/01/09  - [Qiangqiang Zhang] created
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


#ifndef __BEVDET_INF_CVFLOW_H__
#define __BEVDET_INF_CVFLOW_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "ea_bevdet_inf.h"


typedef struct bevdet_inf_cvflow_result_s {
	// The results follow the order of (reg_x, reg_y, height, dim, rot, vel, score, class) * task_num.
	ea_tensor_t **output_tensor;
} bevdet_inf_cvflow_result_t;


int bevdet_inf_cvflow_init(ea_bevdet_t *bevdet_inf_ctx, ea_bevdet_params_t *bevdet_inf_params);
void bevdet_inf_cvflow_deinit(ea_bevdet_t *bevdet_inf_ctx);
int bevdet_inf_cvflow_run(ea_bevdet_t *bevdet_inf_ctx,
	ea_tensor_t *input_tensor, bevdet_inf_cvflow_result_t *bevdet_cvflow_result);

#ifdef __cplusplus
}
#endif

#endif

