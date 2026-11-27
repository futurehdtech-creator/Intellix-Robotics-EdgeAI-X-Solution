/*******************************************************************************
 * classification.c
 *
 * History:
 *  2024/03/06  - [Yang Cao] created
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
#include "nn_arm_common_private.h"

#include "classification.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct classification_arm_cfg_s {
    int topk;
} classification_arm_cfg_t;

int classification_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
    int rval = 0;
    classification_arm_cfg_t *cfg = NULL;
	lua_State *L = NULL;

    do {
        RVAL_ASSERT(ctx != NULL);
        cfg = (classification_arm_cfg_t *)malloc(sizeof(classification_arm_cfg_t));
        RVAL_ASSERT(cfg != NULL);
        cfg->topk = 5;
        if (lua_file != NULL) {
            if (nnl_init(&L, lua_file) < 0) {
                rval = EA_FAIL;
                break;
            }

            if (nnl_get_integer(L, "topk", (int *)&cfg->topk, 0)
                != NNL_SUCCESS) {
                rval = EA_FAIL;
                break;
            }
            nnl_deinit(L);
        }
        ctx->nn_arm_config = cfg;
        ctx->result =
            (ea_postproc_classification_out_t *)malloc(sizeof(ea_postproc_classification_out_t) * cfg->topk);
        RVAL_ASSERT(ctx->result != NULL);
    } while (0);

    if (rval < 0) {
        if (ctx->result != NULL) {
            free(ctx->result);
            ctx->result = NULL;
        }
        if (cfg != NULL) {
            free(cfg);
        }
        ctx->nn_arm_config = NULL;
    }

    return rval;
}

int classification_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
    int rval = 0;
    ea_tensor_t *out = NULL;
    const size_t *shape = NULL;
    int k;
    classification_arm_cfg_t *cfg = NULL;
    ea_postproc_classification_out_t *result;
    ea_postproc_tensor_t postproc_tensor;
    ea_postproc_input_t postproc_input;

    do {
        RVAL_ASSERT(ctx != NULL);
        cfg = (classification_arm_cfg_t *)ctx->nn_arm_config;
        RVAL_ASSERT(cfg != NULL);
        RVAL_ASSERT(vp_output != NULL);
        RVAL_ASSERT(vp_output->out_num == 1);
        out = vp_output->out[0].out;
        RVAL_ASSERT(out != NULL);
        shape = ea_tensor_shape(out);
        memset(&postproc_tensor, 0, sizeof(ea_postproc_tensor_t));
        postproc_tensor.shape[EA_P_N] = shape[EA_N];
        postproc_tensor.shape[EA_P_C] = shape[EA_C];
        postproc_tensor.shape[EA_P_H] = shape[EA_H];
        postproc_tensor.shape[EA_P_W] = shape[EA_W];
        postproc_tensor.pitch = ea_tensor_pitch(out);

        ea_tensor_sync_cache(out, EA_VP, EA_CPU);
        postproc_tensor.p_buffer = ea_tensor_data(out);
        postproc_tensor.data_format = EA_P_F32;
        postproc_input.num = 1;
        postproc_input.p_tensor = &postproc_tensor;

        result = (ea_postproc_classification_out_t *)ctx->result;
        ea_postp_classification(&postproc_input, cfg->topk, result);

        printf("classification top %d result:\n", cfg->topk);
        if (labels != NULL) {
            RVAL_ASSERT(label_count == (int)shape[EA_W]);
            printf("\tid\tlabel\tscore\n");
            for (k = 0; k < cfg->topk; k++) {
                printf("\t%d\t%s\t%f\n", result[k].id, labels[result[k].id].label, result[k].score);
            }
        } else {
            printf("\tid\tscore\n");
            for (k = 0; k < cfg->topk; k++) {
                printf("\t%d\t%f\n", result[k].id, result[k].score);
            }
        }
    } while (0);

    return rval;
}

void classification_arm_deinit(nn_arm_context_t *ctx)
{
    if (ctx != NULL) {
        if (ctx->nn_arm_config != NULL) {
            free(ctx->nn_arm_config);
        }
        if (ctx->result != NULL) {
            free(ctx->result);
        }
    }
}
