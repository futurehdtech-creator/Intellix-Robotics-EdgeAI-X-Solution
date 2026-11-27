/*******************************************************************************
 * ea_openvoice_inf.c
 *
 * History:
 *  2025/02/10  - [Yang Cao] created
 *
 *
 * Copyright (c) 2025 Ambarella International LP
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

#include <ea_openvoice_inf.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

struct ea_openvoice_tts_s {
    ea_net_t *net0;
    ea_net_t *net1;
    ea_tensor_t *net0_input_tensor[EA_OPENVOICE_TTS_MODEL0_INPUT_NUM];
    ea_tensor_t *net0_output_tensor[EA_OPENVOICE_TTS_MODEL0_OUTPUT_NUM];
    ea_tensor_t *net1_input_tensor[EA_OPENVOICE_TTS_MODEL1_INPUT_NUM];
    ea_tensor_t *net1_output_tensor;
    char net0_input_name[EA_OPENVOICE_TTS_MODEL0_INPUT_NUM][EA_OPENVOICE_MAX_STR_LEN + 1];
    char net0_output_name[EA_OPENVOICE_TTS_MODEL0_OUTPUT_NUM][EA_OPENVOICE_MAX_STR_LEN + 1];
    char net1_input_name[EA_OPENVOICE_TTS_MODEL1_INPUT_NUM][EA_OPENVOICE_MAX_STR_LEN + 1];
    char net1_output_name[EA_OPENVOICE_MAX_STR_LEN + 1];
    __fp16 *path;
    __fp16 *tmp_path;
    int path_size;
    uint32_t max_tokens_num;
    uint32_t max_compressed_audio_length;
};

static ea_openvoice_tts_t *ea_openvoice_tts_inter_init(
        ea_openvoice_tts_params_t *params)
{
    int rval = 0;
    ea_openvoice_tts_t *tts = NULL;
    ea_net_params_t net_params;
    size_t i, j;
    int8_t *data = NULL;
    const size_t *shape = NULL;
    __fp16 *randn = NULL;
    size_t pitch = 0;

    do {
        RVAL_ASSERT(params != NULL);
        RVAL_ASSERT(params->model0_path != NULL);

        tts = (ea_openvoice_tts_t *)
            malloc(sizeof(ea_openvoice_tts_t));
        RVAL_ASSERT(tts != NULL);
        memset(tts, 0, sizeof(ea_openvoice_tts_t));
        memset(&net_params, 0, sizeof(ea_net_params_t));
        net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
        tts->net0 = ea_net_new(&net_params);
        RVAL_ASSERT(tts->net0 != NULL);
        tts->net1 = ea_net_new(NULL);
        RVAL_ASSERT(tts->net1 != NULL);

        for (i = 0; i < EA_OPENVOICE_TTS_MODEL0_INPUT_NUM; i++) {
            RVAL_ASSERT(params->model0_input_name[i] != NULL);
            snprintf(tts->net0_input_name[i], EA_OPENVOICE_MAX_STR_LEN, "%s",
                    params->model0_input_name[i]);
            RVAL_OK(ea_net_config_input(tts->net0, params->model0_input_name[i]));
        }
        RVAL_BREAK();
        for (i = 0; i < EA_OPENVOICE_TTS_MODEL0_OUTPUT_NUM; i++) {
            RVAL_ASSERT(params->model0_output_name[i] != NULL);
            snprintf(tts->net0_output_name[i], EA_OPENVOICE_MAX_STR_LEN, "%s",
                    params->model0_output_name[i]);
            RVAL_OK(ea_net_config_output(tts->net0, params->model0_output_name[i]));
        }
        RVAL_BREAK();
        RVAL_OK(ea_net_load(tts->net0, EA_NET_LOAD_FILE, (void *)params->model0_path, 1));

        for (i = 0; i < EA_OPENVOICE_TTS_MODEL0_INPUT_NUM; i++) {
            tts->net0_input_tensor[i] = ea_net_input(tts->net0, params->model0_input_name[i]);
            RVAL_ASSERT(tts->net0_input_tensor[i] != NULL);
        }
        RVAL_BREAK();
        for (i = 0; i < EA_OPENVOICE_TTS_MODEL0_OUTPUT_NUM; i++) {
            tts->net0_output_tensor[i] = ea_net_output(tts->net0, params->model0_output_name[i]);
            RVAL_ASSERT(tts->net0_output_tensor[i] != NULL);
        }
        RVAL_BREAK();

        for (i = 0; i < EA_OPENVOICE_TTS_MODEL1_INPUT_NUM; i++) {
            RVAL_ASSERT(params->model1_input_name[i] != NULL);
            RVAL_OK(ea_net_config_input(tts->net1, params->model1_input_name[i]));
            snprintf(tts->net1_input_name[i], EA_OPENVOICE_MAX_STR_LEN, "%s",
                    params->model1_input_name[i]);
        }
        RVAL_BREAK();
        RVAL_ASSERT(params->model1_output_name != NULL);
        RVAL_OK(ea_net_config_output(tts->net1, params->model1_output_name));
        RVAL_OK(ea_net_load(tts->net1, EA_NET_LOAD_FILE,
                    (void *)params->model1_path, 1));
        for (i = 0; i < EA_OPENVOICE_TTS_MODEL1_INPUT_NUM; i++) {
            tts->net1_input_tensor[i] = ea_net_input(tts->net1, params->model1_input_name[i]);
            RVAL_ASSERT(tts->net1_input_tensor[i] != NULL);
        }
        RVAL_BREAK();
        tts->net1_output_tensor = ea_net_output(tts->net1, params->model1_output_name);
        RVAL_ASSERT(tts->net1_output_tensor != NULL);
        snprintf(tts->net1_output_name, EA_OPENVOICE_MAX_STR_LEN, "%s",
                params->model1_output_name);
        RVAL_OK(ea_net_update_input(tts->net1, tts->net1_input_name[6],tts->net0_output_tensor[0]));
        RVAL_OK(ea_net_update_input(tts->net1, tts->net1_input_name[7],tts->net0_output_tensor[1]));
        tts->net1_input_tensor[6] = ea_net_input(tts->net1, tts->net1_input_name[6]);
        tts->net1_input_tensor[7] = ea_net_input(tts->net1, tts->net1_input_name[7]);
        shape = ea_tensor_shape(tts->net1_input_tensor[8]);
        data = (int8_t *)ea_tensor_data(tts->net1_input_tensor[8]);
        pitch = ea_tensor_pitch(tts->net1_input_tensor[8]);
        for (i = 0; i < shape[EA_H]; i++) {
            randn = (__fp16 *)(data + i * pitch);
            for (j = 0; j < shape[EA_W]; j++) {
                randn[j] = (__fp16)((double)rand() / (RAND_MAX+1.0));
            }
        }
        ea_tensor_sync_cache(tts->net1_input_tensor[8], EA_CPU, EA_VP);
    } while (0);

    if (rval < 0) {
        if (tts != NULL) {
            if (tts->net0 != NULL) {
                ea_net_free(tts->net0);
                tts->net0 = NULL;
            }
            if (tts->net1 != NULL) {
                ea_net_free(tts->net1);
                tts->net1 = NULL;
            }
            free(tts);
            tts = NULL;
        }
    }

    return tts;
}

static int ea_openvoice_generate_attn(ea_openvoice_tts_t *tts, uint32_t x_length, uint32_t y_length)
{
    int rval = 0;
    uint8_t *attn = NULL;
    __fp16 *ptr = NULL;
    const size_t *shape = NULL;
    uint32_t pitch = 0;
    __fp16 *w_ceil = NULL;
    __fp16 sum = 0;
    uint32_t i, j;

    do {
        RVAL_OK(ea_tensor_sync_cache(tts->net0_output_tensor[2], EA_VP, EA_CPU));
        w_ceil = (__fp16 *)ea_tensor_data(tts->net0_output_tensor[2]);
        shape = ea_tensor_shape(tts->net0_output_tensor[2]);
        for (i = 0; i < shape[EA_W]; i++) {
            sum += w_ceil[i];
            w_ceil[i] = sum;
        }
        memset(tts->tmp_path, 0, tts->path_size);
        for (i = 0; i < tts->max_tokens_num; i++) {
            for (j = 0; j < y_length; j++) {
                if (j < w_ceil[i]) {
                    tts->tmp_path[i * y_length + j] = 1;
                }
            }
        }
        for (i = tts->max_tokens_num - 1; i > 0; i--) {
            for (j = 0; j < y_length; j++) {
                tts->tmp_path[i * y_length + j] -=
                    tts->tmp_path[(i-1)*y_length + j];
            }
        }

        memset(tts->path, 0, tts->path_size);
        for (i = 0; i < y_length; i++) {
            for (j = 0; j < shape[EA_W]; j++) {
                if (j < x_length) {
                    *(tts->path + i * tts->max_tokens_num+ j) = 1;
                }
            }
        }

        attn = (uint8_t *)ea_tensor_data(tts->net1_input_tensor[1]);
        shape = ea_tensor_shape(tts->net1_input_tensor[1]);
        pitch = ea_tensor_pitch(tts->net1_input_tensor[1]);
        memset(attn, 0, ea_tensor_size(tts->net1_input_tensor[1]));
        for (i = 0; i < y_length; i++) {
            ptr = (__fp16 *)(attn + i * pitch);
            for (j = 0; j < x_length; j++) {
                *(ptr + j) = *(tts->path + i * tts->max_tokens_num+ j) * tts->tmp_path[j * y_length + i];
            }
        }

        RVAL_OK(ea_tensor_sync_cache(tts->net1_input_tensor[1], EA_CPU, EA_VP));
    } while (0);

    return rval;
}

static int ea_openvoice_tts_process(ea_openvoice_tts_t *tts, uint32_t x_length, uint32_t *audio_len)
{
    int rval = 0;
    uint32_t length;
    __fp16 *p_y_mask = NULL;
    uint32_t index[4] = {8, 64, 128, 256};
    __fp16 *p_res_mask[4];
    size_t size = 0;
    uint32_t i, j;
    const size_t *shape = NULL;
    __fp16 *w_ceil = NULL;
    __fp16 w_ceil_sum = 0;

    do {
        RVAL_OK(ea_net_forward(tts->net0, 1));

        ea_tensor_sync_cache(tts->net0_output_tensor[2], EA_VP, EA_CPU);
        w_ceil = (__fp16 *)ea_tensor_data(tts->net0_output_tensor[2]);
        shape = ea_tensor_shape(tts->net0_output_tensor[2]);
        for (i = 0; i < shape[EA_W]; i++) {
            w_ceil_sum += w_ceil[i];
        }

        length = (uint32_t)w_ceil_sum;
        if (length > tts->max_compressed_audio_length) {
            EA_LOG_ERROR("Compressed audio length is %d. \
                    Text is too long, please split into multi small parts to generate audio.\n", length);
            rval = -1;
            break;
        }

        *audio_len = length;

        p_y_mask = (__fp16 *)ea_tensor_data(tts->net1_input_tensor[0]);
        size = ea_tensor_size(tts->net1_input_tensor[0]);
        memset(p_y_mask, 0, size);
        for (i = 0; i < length; i++) {
            *(p_y_mask + i) = 1;
        }
        ea_tensor_sync_cache(tts->net1_input_tensor[0], EA_CPU, EA_VP);
        for (i = 0; i < 4; i++) {
            p_res_mask[i] = (__fp16 *)ea_tensor_data(tts->net1_input_tensor[2 + i]);
            size = ea_tensor_size(tts->net1_input_tensor[2 + i]);
            memset(p_res_mask[i], 0, size);
            for (j = 0; j < length * index[i]; j++) {
                *(p_res_mask[i] + j) = 1;
            }
            ea_tensor_sync_cache(tts->net1_input_tensor[2 + i], EA_CPU, EA_VP);
        }
        ea_net_update_input(tts->net1, tts->net1_input_name[9], tts->net0_input_tensor[2]);
        tts->net1_input_tensor[9] = ea_net_input(tts->net1, tts->net1_input_name[9]);

        RVAL_OK(ea_openvoice_generate_attn(tts, x_length, length));

        RVAL_OK(ea_net_forward(tts->net1, 1));
    } while (0);

    return rval;
}

ea_openvoice_tts_ctx_t *ea_openvoice_tts_init(ea_openvoice_tts_params_t *params)
{
    int rval = 0;
    ea_openvoice_tts_ctx_t *ctx = NULL;
    const size_t *shape = NULL;
    const ea_data_format_t *audio_data_format = NULL;
    int i;

    do {
        RVAL_ASSERT(params != NULL);
        ctx = (ea_openvoice_tts_ctx_t *)malloc(sizeof(ea_openvoice_tts_ctx_t));
        RVAL_ASSERT(ctx != NULL);
        memset(ctx, 0, sizeof(ea_openvoice_tts_ctx_t));
        ctx->tts = ea_openvoice_tts_inter_init(params);
        RVAL_ASSERT(ctx->tts != NULL);
        for (i = 0; i < EA_OPENVOICE_TTS_MODEL0_INPUT_NUM; i++) {
            ctx->input_info[i].name = ctx->tts->net0_input_name[i];
            shape = ea_tensor_shape(ctx->tts->net0_input_tensor[i]);
            ctx->input_info[i].shape[EA_N] = shape[EA_N];
            ctx->input_info[i].shape[EA_C] = shape[EA_C];
            ctx->input_info[i].shape[EA_H] = shape[EA_H];
            ctx->input_info[i].shape[EA_W] = shape[EA_W];
            ctx->input_info[i].dtype = ea_tensor_dtype(ctx->tts->net0_input_tensor[i]);
            audio_data_format = ea_tensor_data_format(ctx->tts->net0_input_tensor[i]);
            ctx->input_info[i].data_format.sign = audio_data_format->sign;
            ctx->input_info[i].data_format.datasize = audio_data_format->datasize;
            ctx->input_info[i].data_format.exp_offset = audio_data_format->exp_offset;
            ctx->input_info[i].data_format.exp_bits = audio_data_format->exp_bits;
            ctx->input_info[i].pitch =
                ea_tensor_pitch(ctx->tts->net0_input_tensor[i]);
        }
        RVAL_BREAK();
        ctx->output_info.name = ctx->tts->net1_output_name;
        shape = ea_tensor_shape(ctx->tts->net1_output_tensor);
        ctx->output_info.shape[EA_N] = shape[EA_N];
        ctx->output_info.shape[EA_C] = shape[EA_C];
        ctx->output_info.shape[EA_H] = shape[EA_H];
        ctx->output_info.shape[EA_W] = shape[EA_W];
        ctx->output_info.dtype = ea_tensor_dtype(ctx->tts->net1_output_tensor);
        audio_data_format = ea_tensor_data_format(ctx->tts->net1_output_tensor);
        ctx->output_info.data_format.sign = audio_data_format->sign;
        ctx->output_info.data_format.datasize = audio_data_format->datasize;
        ctx->output_info.data_format.exp_offset = audio_data_format->exp_offset;
        ctx->output_info.data_format.exp_bits = audio_data_format->exp_bits;
        ctx->output_info.pitch =
            ea_tensor_pitch(ctx->tts->net1_output_tensor);
        EA_LOG_SET_LOCAL(params->log_level);
        shape = ea_tensor_shape(ctx->tts->net0_input_tensor[0]);
        ctx->tts->max_tokens_num = shape[EA_W];
        shape = ea_tensor_shape(ctx->tts->net1_input_tensor[0]);
        ctx->tts->max_compressed_audio_length = shape[EA_W];

        ctx->tts->path_size = sizeof(__fp16) * ctx->tts->max_compressed_audio_length * ctx->tts->max_tokens_num;
        ctx->tts->path = (__fp16 *)malloc(ctx->tts->path_size);
        RVAL_ASSERT(ctx->tts->path != NULL);
        ctx->tts->tmp_path = (__fp16 *)malloc(ctx->tts->path_size);
        RVAL_ASSERT(ctx->tts->tmp_path != NULL);
    } while (0);

    if (rval < 0) {
        if (ctx != NULL) {
            if (ctx->tts != NULL) {
                if (ctx->tts->path != NULL) {
                    free(ctx->tts->path);
                    ctx->tts->path = NULL;
                }
                if (ctx->tts->tmp_path != NULL) {
                    free(ctx->tts->tmp_path);
                    ctx->tts->tmp_path = NULL;
                }
            }

            ea_openvoice_tts_deinit(ctx);
            free(ctx);
            ctx = NULL;
        }
    }

    return ctx;
}

int ea_openvoice_tts_inf(ea_openvoice_tts_ctx_t *ctx, ea_tensor_t *tokens, ea_tensor_t *mask, int valid_len,
        ea_tensor_t *embed, ea_tensor_t *randn, ea_tensor_t *audio, uint32_t *audio_len)
{
    int rval = 0;
    ea_tensor_t *input_tensor = NULL;
    ea_tensor_t *input_mask = NULL;
    ea_tensor_t *sdp_randn = NULL;
    ea_tensor_t *output_tensor = NULL;
    ea_tensor_t *speaker_embed = NULL;

    do {
        RVAL_ASSERT(ctx != NULL);
        RVAL_ASSERT(tokens != NULL);
        RVAL_ASSERT(mask != NULL);
        RVAL_ASSERT(embed != NULL);
        RVAL_ASSERT(randn != NULL);

        input_tensor = ea_tensor_new_from_other(tokens, 0);
        RVAL_ASSERT(input_tensor != NULL);
        input_mask= ea_tensor_new_from_other(mask, 0);
        RVAL_ASSERT(input_mask!= NULL);
        speaker_embed = ea_tensor_new_from_other(embed, 0);
        RVAL_ASSERT(embed != NULL);
        sdp_randn = ea_tensor_new_from_other(randn, 0);
        RVAL_ASSERT(sdp_randn != NULL);
        output_tensor = ea_tensor_new_from_other(audio, 0);
        RVAL_ASSERT(output_tensor != NULL);

        RVAL_OK(ea_tensor_sync_cache(input_tensor, EA_CPU, EA_VP));
        RVAL_OK(ea_net_update_input(ctx->tts->net0,
                    ctx->tts->net0_input_name[0], input_tensor));
        RVAL_OK(ea_tensor_sync_cache(input_mask, EA_CPU, EA_VP));
        RVAL_OK(ea_net_update_input(ctx->tts->net0,
                    ctx->tts->net0_input_name[1], input_mask));
        RVAL_OK(ea_tensor_sync_cache(speaker_embed, EA_CPU, EA_VP));
        RVAL_OK(ea_net_update_input(ctx->tts->net0,
                    ctx->tts->net0_input_name[2], speaker_embed));
        ctx->tts->net0_input_tensor[2] = ea_net_input(ctx->tts->net0, ctx->tts->net0_input_name[2]);
        RVAL_OK(ea_tensor_sync_cache(sdp_randn, EA_CPU, EA_VP));
        RVAL_OK(ea_net_update_input(ctx->tts->net0,
                    ctx->tts->net0_input_name[3], sdp_randn));
        RVAL_OK(ea_net_update_output(ctx->tts->net1,
                    ctx->tts->net1_output_name, output_tensor));
        RVAL_OK(ea_openvoice_tts_process(ctx->tts, valid_len, audio_len));
    } while (0);

    if (input_tensor != NULL) {
        ea_tensor_free(input_tensor);
    }
    if (input_tensor != NULL) {
        ea_tensor_free(input_mask);
    }
    if (input_tensor != NULL) {
        ea_tensor_free(speaker_embed);
    }
    if (input_tensor != NULL) {
        ea_tensor_free(sdp_randn);
    }
    if (input_tensor != NULL) {
        ea_tensor_free(output_tensor);
    }

    return rval;
}

void ea_openvoice_tts_deinit(ea_openvoice_tts_ctx_t *ctx)
{
    if (ctx != NULL) {
        if (ctx->tts != NULL) {
            if (ctx->tts->path != NULL) {
                free(ctx->tts->path);
                ctx->tts->path = NULL;
            }
            if (ctx->tts->tmp_path != NULL) {
                free(ctx->tts->tmp_path);
                ctx->tts->tmp_path = NULL;
            }
            if (ctx->tts->net0!= NULL) {
                ea_net_free(ctx->tts->net0);
                ctx->tts->net0 = NULL;
            }
            if (ctx->tts->net1 != NULL) {
                ea_net_free(ctx->tts->net1);
                ctx->tts->net1 = NULL;
            }
            free(ctx->tts);
            ctx->tts = NULL;
        }
        free(ctx);
    }
}

