/*******************************************************************************
 * test_eazyai.h
 *
 * History:
 *  2023/11/14  - [Yang Cao] created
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

#ifndef __TEST_EAYZAI_H
#define __TEST_EAYZAI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "utils/ea_stats.h"

typedef struct test_eazyai_ctx_s {
	nn_in_context_type_t *in_ctx;
	nn_prep_ctx_t *preproc_ctx;
	nn_inference_t nn_inf;
	nn_postp_ctx_type_t *postproc_ctx;
	ea_display_t *display;

	int sig_flag;
	unsigned int seq;
	int in_single_raw_file;

	vp_output_t *vp_output;

	ea_tensor_t *yuv_tensor;
	int y_id;
	int uv_id;

	int f_result;

	/* EA Stats context */
	ea_stats_context_t *ea_stats_ctx;
	ea_stats_t ea_stats_result;

} test_eazyai_ctx_t;

int cv_env_init(test_eazyai_params_t *params);
void cv_env_deinit();

int in_file_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
    nn_in_file_params_t *in_params);
void in_file_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);
int in_live_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
    nn_in_live_params_t *in_params);
void in_live_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);

int preprocess_file_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
    nn_prep_params_t *preproc_params, nn_in_file_params_t *in_params);
void preprocess_file_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);
int preprocess_live_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
    nn_prep_params_t *preproc_params);
void preprocess_live_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);

int inference_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
    nn_inference_params_t *nn_inference_params);
void inference_deinit(test_eazyai_ctx_t *ctx);

int postprocess_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
    nn_postp_params_t *postproc_params, nn_prep_params_t *preproc_params);
void postprocess_deinit(test_eazyai_ctx_t *ctx);

int show_result_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
    nn_show_results_params_t *show_result_params);
void show_result_deinit(test_eazyai_ctx_t *ctx);



int test_eazyai_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);
int test_eazyai_run_loop(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);
int test_eazyai_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);

/* EA Stats functions */
int test_eazyai_start_stats(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);
int test_eazyai_stop_stats(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params);

#ifdef __cplusplus
}
#endif
#endif // __TEST_EAYZAI_H
