/*******************************************************************************
 * whisper.cpp
 *
 * History:
 *  2024/04/22  - [Yang Cao] created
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <omp.h>

#include <vector>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <thread>
#include <algorithm>
#include <sys/time.h>
#include <map>
#include <sstream>
#include <arm_neon.h>

#include <eazyai.h>

#include <ea_whisper_inf.h>

typedef struct ea_whisper_decoder_attn_qkv_s {
    ea_net_t *net;
    ea_tensor_t *input_tensor;
    ea_tensor_t *output_tensor;
} ea_whisper_decoder_attn_qkv_t;

typedef struct ea_whisper_decoder_attn_block_s {
    ea_net_t *net;
    ea_tensor_t *input_tensor[4];
    ea_tensor_t *output_tensor;
} ea_whisper_decoder_attn_block_t;

typedef struct ea_whisper_decoder_backbone_s {
    ea_net_t *net;
    ea_tensor_t *input_tensor;
    ea_tensor_t *output_tensor;
} ea_whisper_decoder_backbone_t;

typedef struct ea_whisper_decoder_tokens_s {
    int *tokens;
    int tokens_num;
} ea_whisper_decoder_tokens_t;

struct ea_whisper_encoder_s {
    ea_net_t *net;
    ea_tensor_t *input_tensor;
    ea_tensor_t *output_tensor[2];
} ;

struct ea_whisper_decoder_s {
    ea_whisper_decoder_attn_qkv_t *attn_qkv_net[EA_WHISPER_MAX_ATTN_LAYER_NUM];
    ea_whisper_decoder_attn_block_t *attn_block_net[EA_WHISPER_MAX_ATTN_LAYER_NUM];
    ea_whisper_decoder_backbone_t *backbone_net;

    float *kv_cache[EA_WHISPER_MAX_ATTN_LAYER_NUM * 2];
    float *pre_kv_cache[EA_WHISPER_MAX_ATTN_LAYER_NUM * 2];

    ea_whisper_decoder_tokens_t *tokens_sequence;
    ea_whisper_decoder_tokens_t *pre_tokens_sequence;

    float *sum_logprobs;

    ea_tensor_t *logits[EA_WHISPER_MAX_BEAM_SIZE];

    ea_whisper_decoder_tokens_t *finished_sequence;
    float *finished_sequence_score;
    int finished_sequence_num;

    ea_whisper_decoder_params_t params;
    float *whisper_token_embedding;
    float *whisper_position_embedding;
    float *whisper_mask;
    int complete;
    int result_id;
    float scale;
    ea_whisper_encoder_t *encoder;
    float no_speech_logprobs;
    float *avg_logprobs;
    double total_decoder_time;
    uint32_t tokens_num;
    int *start_tokens;
    int start_tokens_num;
    uint8_t is_multilingual;
    int no_timestamps_token;
    int timestamp_begin_token;
    int *suppress_tokens;
    int suppress_tokens_num;
    int eot_token;
    int blank_token;
    int no_speech_token;
    int sot_index;
    unsigned short **embedding;
};

struct ea_whisper_score_and_index_s {
    float score;
    int token_id;
    int id;
};

struct language_to_id_s {
    const char *language;
    int id;
};

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int suppress_tokens[] = {
    1, 2, 7, 8, 9, 10, 14, 25, 26, 27, 28, 29, 31, 58, 59,
    60, 61, 62, 63, 90, 91, 92, 93, 359, 503, 522, 542, 873,
    893, 902, 918, 922, 931, 1350, 1853, 1982, 2460, 2627, 3246,
    3253, 3268, 3536, 3846, 3961, 4183, 4667, 6585, 6647, 7273, 9061,
    9383, 10428, 10929, 11938, 12033, 12331, 12562, 13793, 14157, 14635,
    15265, 15618, 16553, 16604, 18362, 18956, 20075, 21675, 22520, 26130,
    26161, 26435, 28279, 29464, 31650, 32302, 32470, 36865, 42863, 47425,
    49870, 50254, 50258, 50358, 50359, 50360, 50361, 50362
};

static int suppress_tokens_en[] = {
    1, 2, 7, 8, 9, 10, 14, 25, 26, 27, 28, 29, 31, 58, 59, 60, 61, 62, 63, 90, 91, 92, 93, 357, 366, 438,
    532, 685, 705, 796, 930, 1058, 1220, 1267, 1279, 1303, 1343, 1377, 1391, 1635, 1782, 1875,
    2162, 2361, 2488, 3467, 4008, 4211, 4600, 4808, 5299, 5855, 6329, 7203, 9609, 9959, 10563,
    10786, 11420, 11709, 11907, 13163, 13697, 13700, 14808, 15306, 16410, 16791, 17992, 19203,
    19510, 20724, 22305, 22935, 27007, 30109, 30420, 33409, 34949, 40283, 40493, 40549, 47282,
    49146, 50257, 50357, 50358, 50359, 50360, 50361
};

static int zh_cn_init_tokens[] = {50361, 220, 3588, 4438, 1541, 29993, 19550, 21596, 1546, 34592, 7626, 1543};

static struct language_to_id_s language_to_id[] = {
    {"english", 50259},
    {"chinese", 50260},
};

static ea_whisper_encoder_t * ea_whisper_encoder_init(ea_whisper_encoder_params_t *params)
{
    int rval = 0;
    ea_whisper_encoder_t *encoder = nullptr;
    ea_net_params_t net_params;

    do {
        RVAL_ASSERT(params != nullptr);
        RVAL_ASSERT(params->model_path != nullptr);
        RVAL_ASSERT(params->input_name != nullptr);
        RVAL_ASSERT(params->output_name != nullptr);

        encoder = (ea_whisper_encoder_t *)malloc(sizeof(ea_whisper_encoder_t));
        RVAL_ASSERT(encoder != nullptr);

        memset(encoder, 0, sizeof(ea_whisper_encoder_t));
        memset(&net_params, 0, sizeof(ea_net_params_t));
        net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
        encoder->net = ea_net_new(&net_params);
        RVAL_ASSERT(encoder->net != nullptr);

        RVAL_OK(ea_net_config_input(encoder->net, params->input_name));
        RVAL_OK(ea_net_config_output(encoder->net, params->output_name[0]));
        RVAL_OK(ea_net_config_output(encoder->net, params->output_name[1]));
        RVAL_OK(ea_net_load(encoder->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1));
        encoder->input_tensor = ea_net_input(encoder->net, params->input_name);
        RVAL_ASSERT(encoder->input_tensor != nullptr);
        encoder->output_tensor[0] = ea_net_output(encoder->net, params->output_name[0]);
        RVAL_ASSERT(encoder->output_tensor[0] != nullptr);
        encoder->output_tensor[1] = ea_net_output(encoder->net, params->output_name[1]);
        RVAL_ASSERT(encoder->output_tensor[1] != nullptr);
    } while (0);

    if (rval < 0) {
        if (encoder != NULL) {
            if (encoder->net != nullptr) {
                ea_net_free(encoder->net);
                encoder->net = nullptr;
            }
            free(encoder);
            encoder = nullptr;
        }
    }

    return encoder;
}

static int ea_whisper_encoder_process(ea_whisper_encoder_t *encoder)
{
    int rval = 0;

    do {
        RVAL_OK(ea_net_forward(encoder->net, 1));
    } while (0);

    return rval;
}

static void ea_whisper_encoder_deinit(ea_whisper_encoder_t *encoder)
{
    if (encoder != NULL) {
        if (encoder->net != NULL) {
            ea_net_free(encoder->net);
            encoder->net = NULL;
        }
        free(encoder);
    }
}

static void ea_whisper_dft(ea_whisper_ctx_t *ctx, float *in, float *out, int len)
{
    int i, j;
    float real;
    float image;
    int index;
    int step = EA_WHISPER_N_FFT / len;

    for (i = 0; i < len; i++) {
        real = 0.0f;
        image = 0.0f;
        for (j = 0; j < len; j++) {
            index = (i * j * step) % EA_WHISPER_N_FFT;
            real += in[j] * ctx->cos_values[index];
            image -= in[j] * ctx->sin_values[index];
        }
        out[2 * i] = real;
        out[2 * i + 1] = image;
    }
}

static void ea_whisper_fft(ea_whisper_ctx_t *ctx, float *in, float *out, int len)
{
    float *real;
    float *image;
    float *real_fft;
    float *image_fft;
    int index;
    int i, k;
    if (len == 1) {
        out[0] = in[0];
        out[1] = 0;
    } else if (len % 2 == 1) {
        ea_whisper_dft(ctx, in, out, len);
    } else {
        real = (float *)malloc(sizeof(float) * len / 2);
        image = (float *)malloc(sizeof(float) * len / 2);
        for (i = 0; i < len / 2; i++) {
            real[i] = in[i * 2];
            image[i] = in[i * 2 + 1];
        }

        real_fft = (float *)malloc(sizeof(float) * len);
        memset(real_fft, 0, sizeof(float) * len);
        image_fft = (float *)malloc(sizeof(float) * len);
        memset(image_fft, 0, sizeof(float) * len);

        ea_whisper_fft(ctx, real, real_fft, len / 2);
        ea_whisper_fft(ctx, image, image_fft, len / 2);

        for (k = 0; k < len / 2; k++) {
            index = k * EA_WHISPER_N_FFT / len;
            out[2 * k] = real_fft[2 * k] + ctx->cos_values[index] * image_fft[2 * k] + ctx->sin_values[index] * image_fft[2 * k + 1];
            out[2 * k + 1] = real_fft[2 * k + 1]  + ctx->cos_values[index] * image_fft[2 * k + 1] - ctx->sin_values[index] * image_fft[2 * k];
            out[2 * (k + len / 2)] = real_fft[2 * k] - ctx->cos_values[index] * image_fft[2 * k] - ctx->sin_values[index] * image_fft[2 * k + 1];
            out[2 * (k + len / 2) + 1] =
                real_fft[2 * k + 1] - ctx->cos_values[index] * image_fft[2 * k + 1] + ctx->sin_values[index] * image_fft[2 * k];
        }
        free(real);
        free(image);
        free(real_fft);
        free(image_fft);
    }
}

static int ea_whisper_log_mel_spectrogram(ea_whisper_ctx_t *ctx, float *pcm_pad, int pcm_len)
{
    int rval = 0;
    float *fft_in = NULL;
    float *fft_out = NULL;
    int n_fft;
    int num;
    double sum = 0.0;
    int i, j, k;
    int offset, min_len;
    do {
        fft_in = (float *)malloc(sizeof(float) * EA_WHISPER_N_FFT);
        RVAL_ASSERT(fft_in != NULL);
        memset(fft_in, 0, sizeof(float) * EA_WHISPER_N_FFT);
        fft_out = (float *)malloc(sizeof(float) * EA_WHISPER_N_FFT * 2);
        RVAL_ASSERT(fft_out != NULL);
        memset(fft_out, 0, sizeof(float) * EA_WHISPER_N_FFT * 2);
        n_fft = 1 + (EA_WHISPER_N_FFT / 2);
        num = pcm_len / EA_WHISPER_HOP_LENGTH + 1 > ctx->n_len ? ctx->n_len : pcm_len / EA_WHISPER_HOP_LENGTH + 1;

        for (i = 0; i < num; i++) {
            offset = i * EA_WHISPER_HOP_LENGTH;
            min_len = pcm_len - offset > EA_WHISPER_N_FFT ? EA_WHISPER_N_FFT : pcm_len - offset;

            memset(fft_in, 0, sizeof(float) * EA_WHISPER_N_FFT);
            for (j = 0; j < min_len; j++) {
                fft_in[j] = ctx->hanning_data[j] * pcm_pad[offset + j];
            }

            ea_whisper_fft(ctx, fft_in, fft_out, EA_WHISPER_N_FFT);

            for (j = 0; j < EA_WHISPER_N_FFT; j++) {
                fft_out[j] = fft_out[2 * j] * fft_out[2 * j] + fft_out[2 * j + 1] * fft_out[2 * j + 1];
            }

            for (j = 0; j < ctx->n_mel; j++) {
                sum = 0.0;
                for (k = 0; k < n_fft - 3; k+=4) {
                    sum += fft_out[k] * ctx->mel_filter_data[j * n_fft + k] +
                            fft_out[k + 1] * ctx->mel_filter_data[j * n_fft + k + 1] +
                            fft_out[k + 2] * ctx->mel_filter_data[j * n_fft + k + 2] +
                            fft_out[k + 3] * ctx->mel_filter_data[j * n_fft + k + 3];
                }
                for (; k < n_fft; k++) {
                    sum += fft_out[k] * ctx->mel_filter_data[j * n_fft + k];
                }
                if (sum > 1e-10) {
                    sum = log10(sum);
                } else {
                    sum = log10(1e-10);
                }
                ctx->log_mel_data[j * ctx->n_len + i] = sum;
            }
        }

        sum = log10(1e-10);
        for (j = 0; j < ctx->n_mel; j++) {
            for (; i < ctx->n_len; i++) {
                ctx->log_mel_data[j * ctx->n_len + i] = sum;
            }
        }
    } while (0);
    if (fft_in != NULL) {
        free(fft_in);
    }
    if (fft_out != NULL) {
        free(fft_out);
    }

    return rval;
}

static int ea_whisper_log_mel(ea_whisper_ctx_t *ctx, float *pcm, int len)
{
    int rval = 0;

    float *pcm_pad = NULL;
    int pcm_pad_len = 0;
    double max_value = -1e20;
    int i;

    do {
        if (ctx->log_mel_data != NULL) {
            free(ctx->log_mel_data);
            ctx->log_mel_data = NULL;
        }

        pcm_pad_len = len + EA_WHISPER_SAMPLE_RATE * 30 + EA_WHISPER_N_FFT;
        pcm_pad = (float *)malloc(pcm_pad_len * sizeof(float));
        RVAL_ASSERT(pcm_pad != NULL);

        memset(pcm_pad, 0, pcm_pad_len * sizeof(float));
        memcpy(pcm_pad + EA_WHISPER_N_FFT / 2, pcm, len * sizeof(float));
        for (i = EA_WHISPER_N_FFT / 2; i > 0; i--) {
            pcm_pad[EA_WHISPER_N_FFT / 2 - i] = pcm[i];
        }

        ctx->n_len = (pcm_pad_len - EA_WHISPER_N_FFT) / EA_WHISPER_HOP_LENGTH;
        ctx->n_len_org = 1 + (len - EA_WHISPER_N_FFT / 2) / EA_WHISPER_HOP_LENGTH;

        ctx->log_mel_data = (float *)malloc(ctx->n_mel * ctx->n_len * sizeof(float));
        RVAL_ASSERT(ctx->log_mel_data != NULL);
        memset(ctx->log_mel_data, 0, ctx->n_mel * ctx->n_len * sizeof(float));

        ea_whisper_log_mel_spectrogram(ctx, pcm_pad, len+ EA_WHISPER_N_FFT / 2);

        for (i = 0; i < ctx->n_mel * ctx->n_len; i++) {
            if (ctx->log_mel_data[i] > max_value) {
                max_value = ctx->log_mel_data[i];
            }
        }

        max_value -= 8.0;
        #pragma omp parallel for num_threads(EA_WHISPER_THREAD_NUM)
        for (i = 0; i < ctx->n_mel * ctx->n_len; i++) {
            if (ctx->log_mel_data[i] < max_value) {
                ctx->log_mel_data[i] = max_value;
            }
            ctx->log_mel_data[i] = (ctx->log_mel_data[i] + 4.0) / 4.0;
        }
    } while (0);

    if (pcm_pad != NULL) {
        free(pcm_pad);
    }

    return rval;
}

static ea_whisper_decoder_attn_qkv_t *ea_whisper_decoder_attn_qkv_init(ea_whisper_decoder_params_t *params, int i)
{
    int rval = 0;

    ea_whisper_decoder_attn_qkv_t *attn_qkv = NULL;
    ea_net_params_t net_params;

    do {
        attn_qkv = (ea_whisper_decoder_attn_qkv_t *)malloc(sizeof(ea_whisper_decoder_attn_qkv_t));
        RVAL_ASSERT(attn_qkv != NULL);
        memset(&net_params, 0, sizeof(ea_net_params_t));
        attn_qkv->net = ea_net_new(&net_params);
        RVAL_ASSERT(attn_qkv->net != NULL);

        RVAL_OK(ea_net_config_input(attn_qkv->net, params->attn_qkv_input_name));
        RVAL_OK(ea_net_config_output(attn_qkv->net, params->attn_qkv_output_name));
        RVAL_OK(ea_net_load(attn_qkv->net, EA_NET_LOAD_FILE, (void *)params->model_qkv_path[i], 1));

        attn_qkv->input_tensor = ea_net_input(attn_qkv->net, params->attn_qkv_input_name);
        RVAL_ASSERT(attn_qkv->input_tensor != NULL);
        attn_qkv->output_tensor = ea_net_output(attn_qkv->net, params->attn_qkv_output_name);
        RVAL_ASSERT(attn_qkv->output_tensor != NULL);
    } while(0);

    if (rval < 0) {
        if (attn_qkv != NULL) {
            if (attn_qkv->net != NULL) {
                ea_net_free(attn_qkv->net);
                attn_qkv->net = NULL;
            }
            free(attn_qkv);
            attn_qkv = NULL;
        }
    }

    return attn_qkv;
}

static void ea_whisper_decoder_attn_qkv_deinit(ea_whisper_decoder_attn_qkv_t *attn_qkv)
{
    if (attn_qkv != NULL) {
        if (attn_qkv->net != NULL) {
            ea_net_free(attn_qkv->net);
            attn_qkv->net = NULL;
        }
        free(attn_qkv);
    }
}

static ea_whisper_decoder_attn_block_t *ea_whisper_decoder_attn_block_init(ea_whisper_decoder_params_t *params, int i)
{
    int rval = 0;

    ea_whisper_decoder_attn_block_t *attn_block = NULL;
    ea_net_params_t net_params;

    do {
        attn_block = (ea_whisper_decoder_attn_block_t *)malloc(sizeof(ea_whisper_decoder_params_t));
        RVAL_ASSERT(attn_block != NULL);
        memset(&net_params, 0, sizeof(ea_net_params_t));
        net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
        attn_block->net = ea_net_new(&net_params);
        RVAL_ASSERT(attn_block->net != NULL);

        RVAL_OK(ea_net_config_input(attn_block->net, params->attn_block_input_name[0]));
        RVAL_OK(ea_net_config_input(attn_block->net, params->attn_block_input_name[1]));
        RVAL_OK(ea_net_config_input(attn_block->net, params->attn_block_input_name[2]));
        RVAL_OK(ea_net_config_input(attn_block->net, params->attn_block_input_name[3]));

        RVAL_OK(ea_net_config_output(attn_block->net, params->attn_block_output_name));
        RVAL_OK(ea_net_load(attn_block->net, EA_NET_LOAD_FILE, (void *)params->model_block_path[i], 1));

        attn_block->input_tensor[0] = ea_net_input(attn_block->net, params->attn_block_input_name[0]);
        RVAL_ASSERT(attn_block->input_tensor[0] != NULL);
        attn_block->input_tensor[1] = ea_net_input(attn_block->net, params->attn_block_input_name[1]);
        RVAL_ASSERT(attn_block->input_tensor[1] != NULL);
        attn_block->input_tensor[2] = ea_net_input(attn_block->net, params->attn_block_input_name[2]);
        RVAL_ASSERT(attn_block->input_tensor[2] != NULL);
        attn_block->input_tensor[3] = ea_net_input(attn_block->net, params->attn_block_input_name[3]);
        RVAL_ASSERT(attn_block->input_tensor[3] != NULL);

        attn_block->output_tensor = ea_net_output(attn_block->net, params->attn_block_output_name);
        RVAL_ASSERT(attn_block->output_tensor != NULL);

    } while(0);

    if (rval < 0) {
        if (attn_block != NULL) {
            if (attn_block->net != NULL) {
                ea_net_free(attn_block->net);
                attn_block->net = NULL;
            }
            free(attn_block);
            attn_block = NULL;
        }
    }

    return attn_block;
}

static void ea_whisper_decoder_attn_block_deinit(ea_whisper_decoder_attn_block_t *attn_block)
{
    if (attn_block != NULL) {
        if (attn_block->net != NULL) {
            ea_net_free(attn_block->net);
            attn_block->net = NULL;
        }
        free(attn_block);
    }
}

static ea_whisper_decoder_backbone_t *ea_whisper_decoder_backbone_init(ea_whisper_decoder_params_t *params)
{
    int rval = 0;

    ea_whisper_decoder_backbone_t *backbone = NULL;
    ea_net_params_t net_params;

    do {
        backbone = (ea_whisper_decoder_backbone_t *)malloc(sizeof(ea_whisper_decoder_backbone_t));
        RVAL_ASSERT(backbone != NULL);
        memset(&net_params, 0, sizeof(ea_net_params_t));
        backbone->net = ea_net_new(&net_params);
        RVAL_ASSERT(backbone->net != NULL);

        RVAL_OK(ea_net_config_input(backbone->net, params->decoder_backbone_input_name));
        RVAL_OK(ea_net_config_output(backbone->net, params->decoder_backbone_output_name));
        RVAL_OK(ea_net_load(backbone->net, EA_NET_LOAD_FILE, (void *)params->model_backbone_path, 1));

        backbone->input_tensor = ea_net_input(backbone->net, params->decoder_backbone_input_name);
        RVAL_ASSERT(backbone->input_tensor != NULL);

        backbone->output_tensor = ea_net_output(backbone->net, params->decoder_backbone_output_name);
        RVAL_ASSERT(backbone->output_tensor != NULL);

    } while(0);

    if (rval < 0) {
        if (backbone != NULL) {
            if (backbone->net != NULL) {
                ea_net_free(backbone->net);
                backbone->net = NULL;
            }
            free(backbone);
            backbone = NULL;
        }
    }

    return backbone;
}

static void ea_whisper_decoder_backbone_deinit(ea_whisper_decoder_backbone_t *backbone)
{
    if (backbone != NULL) {
        if (backbone->net != NULL) {
            ea_net_free(backbone->net);
            backbone->net = NULL;
        }
        free(backbone);
    }
}

static void ea_whisper_fp32_to_fp16(float *src, __fp16 *dst, int num)
{
    int i;
    float32x4_t _a1;
    float32x4_t _a2;
    float16x4_t _b1;
    float16x4_t _b2;
    float16x8_t _b3;
    float tmp[4];

    for (i = 0; i + 7 < num; i+=8) {
        _a1 = vld1q_f32(src + i);
        _a2 = vld1q_f32(src + i + 4);

        _b1 = vcvt_f16_f32(_a1);
        _b2 = vcvt_f16_f32(_a2);
        _b3 = vcombine_f16(_b1, _b2);
        vst1q_f16(dst + i, _b3);
    }
    for (; i + 3 < num; i+=4) {
       _a1 = vld1q_f32(src + i);
       _b1 = vcvt_f16_f32(_a1);
       *(dst+i) = vget_lane_f16(_b1, 0);
       *(dst+i+1) = vget_lane_f16(_b1, 1);
       *(dst+i+2) = vget_lane_f16(_b1, 2);
       *(dst+i+3) = vget_lane_f16(_b1, 3);
    }
    if (num - i < 4 && num - i > 0) {
        memcpy(tmp, src + i, (num - i) * sizeof(float));
        _a1 = vld1q_f32(tmp);
        _b1 = vcvt_f16_f32(_a1);
        if (num - i == 3) {
            *(dst+i) = vget_lane_f16(_b1, 0);
            *(dst+i+1) = vget_lane_f16(_b1, 1);
            *(dst+i+2) = vget_lane_f16(_b1, 2);
        } else if (num - i == 2) {
            *(dst+i) = vget_lane_f16(_b1, 0);
            *(dst+i+1) = vget_lane_f16(_b1, 1);
        } else {
            *(dst+i) = vget_lane_f16(_b1, 0);
        }
    }
}

static int ea_whisper_generate_embedding(ea_whisper_decoder_t *decoder, int tokens, int offset, unsigned short *buf)
{
    int rval = 0;

    float *p_tokens = NULL;
    float *p_position = NULL;
    float *embedding = NULL;
    float32x4_t _a;
    float32x4_t _b;

    int i;

    do {
        RVAL_ASSERT(decoder != NULL);
        RVAL_ASSERT(decoder->whisper_token_embedding != NULL);
        RVAL_ASSERT(decoder->whisper_position_embedding != NULL);

        p_tokens = decoder->whisper_token_embedding + tokens * decoder->params.n_text_state;
        p_position = decoder->whisper_position_embedding + offset * decoder->params.n_text_state;
        embedding = (float *)malloc(sizeof(float) * decoder->params.n_text_state);
        RVAL_ASSERT(embedding != NULL);
        memset(embedding, 0, sizeof(float) * decoder->params.n_text_state);

        for (i = 0; i + 3 < decoder->params.n_text_state; i+=4) {
            _a = vld1q_f32(p_tokens + i);
            _b = vld1q_f32(p_position + i);
            vst1q_f32(embedding + i, vaddq_f32(_a, _b));
        }
        for (; i < decoder->params.n_text_state; i++) {
            embedding[i] = p_tokens[i] + p_position[i];
        }
        ea_whisper_fp32_to_fp16(embedding, (__fp16 *)buf, decoder->params.n_text_state);

        free(embedding);
    } while (0);

    return rval;
}

static int ea_whisper_decoder_greedy_update(ea_whisper_decoder_t *decoder)
{
    int rval = 0;
    float max = 0.0f;
    int i;
    float *logits = NULL;
    int next_token = 0;

    do {
        RVAL_ASSERT(decoder != NULL);
        logits = (float *)ea_tensor_data(decoder->logits[0]);
        max = logits[0];
        decoder->complete = 0;
        for (i = 1; i < decoder->params.n_vocab; i++) {
            if (max < logits[i]) {
                max = logits[i];
                next_token = i;
            }
        }
        if (next_token != decoder->eot_token) {
            decoder->tokens_sequence[0].tokens[decoder->tokens_sequence[0].tokens_num] = next_token;
            decoder->tokens_sequence[0].tokens_num++;
            memcpy(decoder->finished_sequence[0].tokens, decoder->tokens_sequence[0].tokens, sizeof(int) * decoder->tokens_sequence[0].tokens_num);
            decoder->finished_sequence[0].tokens_num = decoder->tokens_sequence[0].tokens_num;
        } else {
            decoder->finished_sequence[0].tokens[decoder->finished_sequence[0].tokens_num] = decoder->eot_token;
            decoder->finished_sequence[0].tokens_num++;
            decoder->complete = 1;
        }
    } while (0);

    return rval;
}

static void ea_whisper_decoder_greedy_finalize(ea_whisper_decoder_t *decoder)
{
    if (decoder->complete != 1) {
        decoder->finished_sequence[0].tokens[decoder->finished_sequence[0].tokens_num] = decoder->eot_token;
        decoder->finished_sequence[0].tokens_num++;
    }
    decoder->result_id = 0;
}

static void ea_whisper_rearrange_kv_cache(ea_whisper_decoder_t *decoder, int *source_indices)
{
    int i, j;
    float *src = NULL;
    float *dst = NULL;
    float *ptr = NULL;

    for (i = 0; i < decoder->params.layer_num; i++) {
        for (j = 0; j < decoder->params.beam_size; j++) {
            src = decoder->kv_cache[2 * i] + source_indices[j] *
                decoder->params.n_text_ctx * decoder->params.n_text_state;
            dst = decoder->pre_kv_cache[2 * i] + j * decoder->params.n_text_ctx * decoder->params.n_text_state;
            memcpy(dst, src, sizeof(float) *
                (decoder->tokens_sequence[0].tokens_num - 1) * decoder->params.n_text_state);
        }

        for (j = 0; j < decoder->params.beam_size; j++) {
            src = decoder->kv_cache[2 * i + 1] + source_indices[j] *
                decoder->params.n_text_ctx * decoder->params.n_text_state;

            dst = decoder->pre_kv_cache[2 * i + 1] + j * decoder->params.n_text_ctx * decoder->params.n_text_state;
            memcpy(dst, src,
                sizeof(float) * (decoder->tokens_sequence[0].tokens_num - 1) * decoder->params.n_text_state);
        }

        for (j = 0; j < decoder->params.beam_size; j++) {
            ptr = decoder->kv_cache[2 * i];
            decoder->kv_cache[2 * i] = decoder->pre_kv_cache[2 * i];
            decoder->pre_kv_cache[2 * i] = ptr;
            ptr = decoder->kv_cache[2 * i + 1];
            decoder->kv_cache[2 * i + 1] = decoder->pre_kv_cache[2 * i + 1];
            decoder->pre_kv_cache[2 * i + 1] = ptr;
        }
    }
}

static void ea_whisper_sort(struct ea_whisper_score_and_index_s *score_and_index, int num)
{
    int i, j;
    struct ea_whisper_score_and_index_s tmp;
    for (i = 0; i < num - 1; i++) {
        for (j = i + 1; j < num; j++) {
            if (score_and_index[j].score >= score_and_index[i].score) {
                tmp = score_and_index[i];
                score_and_index[i] = score_and_index[j];
                score_and_index[j] = tmp;
            }
        }
    }
}

static void ea_whisper_topk(struct ea_whisper_score_and_index_s *score_and_index, int num, int topk)
{
    int i, j;
    struct ea_whisper_score_and_index_s tmp;
    for (i = 0; i < topk; i++) {
        for (j = i + 1; j < num; j++) {
            if (score_and_index[j].score >= score_and_index[i].score) {
                tmp = score_and_index[i];
                score_and_index[i] = score_and_index[j];
                score_and_index[j] = tmp;
            }
        }
    }
}

static int ea_whisper_decoder_beam_search_update(ea_whisper_decoder_t *decoder)
{
    int rval = 0;
    int i, j;

    int *source_indices = NULL;

    struct ea_whisper_score_and_index_s *topk_score_and_index = NULL;
    struct ea_whisper_score_and_index_s *logit_and_index = NULL;

    float *data = NULL;
    float sum;


    std::map<std::string, int> sequence, next_tokens;
    std::map<std::string, float> sequence_score;
    std::vector<int> tokens;

    int map_size = 0;

    int saved = 0;
    struct ea_whisper_score_and_index_s *finished_score_index = NULL;

    do {
        source_indices = (int *)malloc(sizeof(int) * decoder->params.beam_size);
        RVAL_ASSERT(source_indices != NULL);
        memset(source_indices, 0, sizeof(int) * decoder->params.beam_size);
        logit_and_index = (struct ea_whisper_score_and_index_s *)malloc(sizeof(struct ea_whisper_score_and_index_s) * decoder->params.n_vocab);
        RVAL_ASSERT(logit_and_index != NULL);
        memset(logit_and_index, 0, sizeof(struct ea_whisper_score_and_index_s) * decoder->params.n_vocab);

        for (i = 0; i < decoder->params.beam_size; i++) {
            sum = 0.0f;
            data = (float *)ea_tensor_data(decoder->logits[i]);

            tokens.clear();
            for (j = 0; j < decoder->tokens_sequence[i].tokens_num; j++) {
                tokens.push_back(decoder->tokens_sequence[i].tokens[j]);
            }
            std::stringstream ss;
            for (auto it = tokens.begin(); it != tokens.end(); it++) {
                if (it != tokens.begin()) {
                    ss << " ";
                }
                ss << *it;
            }
            ss << " ";

            #pragma omp parallel for num_threads(EA_WHISPER_THREAD_NUM) reduction(+:sum)
            for (j = 0; j < decoder->params.n_vocab; j++) {
                logit_and_index[j].id = i;
                logit_and_index[j].score = data[j];
                logit_and_index[j].token_id = j;
                sum += exp(data[j]);
            }

            ea_whisper_topk(logit_and_index, decoder->params.n_vocab, decoder->params.beam_size + 1);

            for (j = 0; j < decoder->params.beam_size + 1; j++) {
                std::string key = ss.str() + std::to_string(logit_and_index[j].token_id);
                sequence[key] = logit_and_index[j].id;
                sequence_score[key] =  logf(exp(logit_and_index[j].score) / sum) + decoder->sum_logprobs[i];
                next_tokens[key] = logit_and_index[j].token_id;
            }
        }

        map_size = sequence.size();
        topk_score_and_index = (struct ea_whisper_score_and_index_s *)malloc(sizeof(struct ea_whisper_score_and_index_s) * map_size);
        RVAL_ASSERT(topk_score_and_index != NULL);
        memset(topk_score_and_index, 0, sizeof(struct ea_whisper_score_and_index_s) * map_size);
        i = 0;
        for (const auto &[key, value] : sequence) {
            topk_score_and_index[i].id = value;
            topk_score_and_index[i].token_id = next_tokens[key];
            topk_score_and_index[i].score = sequence_score[key];
            i++;
        }

        ea_whisper_sort(topk_score_and_index, map_size);

        for (i = 0; i < decoder->params.beam_size; i++) {
            memcpy(decoder->pre_tokens_sequence[i].tokens, decoder->tokens_sequence[i].tokens,
                decoder->tokens_sequence[i].tokens_num * sizeof(int));
            decoder->pre_tokens_sequence[i].tokens_num = decoder->tokens_sequence[i].tokens_num;
        }

        finished_score_index =
            (struct ea_whisper_score_and_index_s *)malloc(sizeof(struct ea_whisper_score_and_index_s) * map_size);
        RVAL_ASSERT(finished_score_index != NULL);
        memset(finished_score_index, 0, sizeof(struct ea_whisper_score_and_index_s) * map_size);
        int finished_count = 0;

        for (i = 0; i < map_size; i++) {
            if (topk_score_and_index[i].token_id == decoder->eot_token) {
                finished_score_index[finished_count] = topk_score_and_index[i];
                finished_count++;
            } else {
                decoder->sum_logprobs[saved] = topk_score_and_index[i].score;
                source_indices[saved] = topk_score_and_index[i].id;
                memcpy(decoder->tokens_sequence[saved].tokens,
                        decoder->pre_tokens_sequence[topk_score_and_index[i].id].tokens, decoder->pre_tokens_sequence[topk_score_and_index[i].id].tokens_num * sizeof(int));
                decoder->tokens_sequence[saved].tokens_num = decoder->pre_tokens_sequence[topk_score_and_index[i].id].tokens_num;
                decoder->tokens_sequence[saved].tokens[decoder->tokens_sequence[saved].tokens_num] = topk_score_and_index[i].token_id;
                decoder->tokens_sequence[saved].tokens_num++;
                saved++;
                if (saved == decoder->params.beam_size) {
                    break;
                }
            }
        }
        if (finished_count > 0) {
            for (int i = 0; i < finished_count; i++) {
                memcpy(decoder->finished_sequence[decoder->finished_sequence_num].tokens,
                    decoder->pre_tokens_sequence[finished_score_index[i].id].tokens,
                    sizeof(int) * decoder->pre_tokens_sequence[finished_score_index[i].id].tokens_num);
                decoder->finished_sequence[decoder->finished_sequence_num].tokens[decoder->pre_tokens_sequence[finished_score_index[i].id].tokens_num] = decoder->eot_token;
                decoder->finished_sequence_score[decoder->finished_sequence_num] = finished_score_index[i].score;

                decoder->finished_sequence[decoder->finished_sequence_num].tokens_num = decoder->pre_tokens_sequence[finished_score_index[i].id].tokens_num + 1;
                decoder->finished_sequence_num++;

                if (decoder->finished_sequence_num >= decoder->params.max_candidate) {
                    decoder->complete = 1;
                    break;
                }
            }
        }

        if (decoder->complete == 1) {
            break;
        }

        ea_whisper_rearrange_kv_cache(decoder, source_indices);

    } while (0);

    if (topk_score_and_index != NULL) {
        free(topk_score_and_index);
    }

    if (logit_and_index != NULL) {
        free(logit_and_index);
    }

    if (finished_score_index != NULL) {
        free(finished_score_index);
    }

    if (source_indices != NULL) {
        free(source_indices);
    }

    return rval;
}

static void ea_whisper_rank(ea_whisper_decoder_t *decoder)
{
    int i;
    for (i = 0; i < decoder->params.beam_size; i++) {
        decoder->avg_logprobs[i] = decoder->finished_sequence_score[i] / (decoder->finished_sequence[i].tokens_num - 3);
        decoder->finished_sequence_score[i] /= (decoder->finished_sequence[i].tokens_num - 4);
    }
}

static int ea_whisper_decoder_beam_search_finalize(ea_whisper_decoder_t *decoder)
{
    struct ea_whisper_score_and_index_s *tmp = NULL;
    int i;
    int rval = 0;

    do {
        tmp = (struct ea_whisper_score_and_index_s *)malloc(decoder->params.beam_size * sizeof(struct ea_whisper_score_and_index_s));
        RVAL_ASSERT(tmp != NULL);
        memset(tmp, 0, decoder->params.beam_size * sizeof(struct ea_whisper_score_and_index_s));

        if (decoder->finished_sequence_num < decoder->params.beam_size) {
            for (i = 0; i < decoder->params.beam_size; i++) {
                tmp[i].score = decoder->sum_logprobs[i];
                tmp[i].id = i;
            }

            ea_whisper_sort(tmp, decoder->params.beam_size);
            for (i = 0; i < decoder->params.beam_size - decoder->finished_sequence_num; i++) {
                memcpy(decoder->finished_sequence[decoder->finished_sequence_num].tokens,
                        decoder->tokens_sequence[tmp[i].id].tokens, sizeof(int) * decoder->tokens_sequence[tmp[i].id].tokens_num);
                decoder->finished_sequence[decoder->finished_sequence_num].tokens_num =
                    decoder->tokens_sequence[tmp[i].id].tokens_num;
                decoder->finished_sequence[decoder->finished_sequence_num].tokens[decoder->finished_sequence[decoder->finished_sequence_num].tokens_num] = decoder->eot_token;
                decoder->finished_sequence[decoder->finished_sequence_num].tokens_num++;
                decoder->finished_sequence_score[decoder->finished_sequence_num] = decoder->sum_logprobs[tmp[i].id];
                decoder->finished_sequence_num++;
                if (decoder->finished_sequence_num >= decoder->params.beam_size) {
                    break;
                }
            }
        }

        ea_whisper_rank(decoder);

        for (i = 0; i < decoder->params.beam_size; i++) {
            tmp[i].score = decoder->finished_sequence_score[i];
            tmp[i].id = i;
        }
        ea_whisper_sort(tmp, decoder->params.beam_size);
        decoder->result_id = tmp[0].id;
    } while (0);

    if (tmp != NULL) {
        free(tmp);
    }

    return rval;
}

static int ea_whisper_decoder_qkv_attention(int n_head, float *q_out, float *k_cache,
    float *v_cache, float *mask, int n_ctx, float scale, int offset, int n_text_state, int start_tokens_num)
{
    int i, j, k, q, v;
    int rval = 0;
    int qkv_dim = n_text_state / n_head;

    float *q_value = NULL;
    float *k_value = NULL;
    float *v_value = NULL;
    float *qkv_out = NULL;

    float *q_value_ptr = NULL;
    float *k_value_ptr = NULL;

    float *qk = NULL;
    float *qkv = NULL;
    float scale_pow_2 = scale * scale;

    float sum;
    float exp_value = 0.0f;

    do {
        q_value = (float *)malloc(sizeof(float) * n_ctx * qkv_dim);
        RVAL_ASSERT(q_value != NULL);
        k_value = (float *)malloc(sizeof(float) * offset * qkv_dim);
        RVAL_ASSERT(k_value != NULL);
        v_value = (float *)malloc(sizeof(float) * offset * qkv_dim);
        RVAL_ASSERT(v_value != NULL);
        qkv_out = (float *)malloc(sizeof(float) * n_ctx * n_text_state);
        RVAL_ASSERT(qkv_out != NULL);
        qk = (float *)malloc(n_ctx * offset * sizeof(float));
        RVAL_ASSERT(qk != NULL);
        qkv = (float *)malloc(sizeof(float) * n_ctx * qkv_dim);
        RVAL_ASSERT(qkv != NULL);

        for (i = 0; i < n_head; i++) {
            for (j = 0; j < n_ctx; j++) {
                memcpy(q_value + j * qkv_dim,
                    q_out + j * n_text_state + qkv_dim * i, qkv_dim * sizeof(float));
            }

            for (j = 0; j < offset; j++) {
                memcpy(k_value + j * qkv_dim,
                    k_cache + j * n_text_state + qkv_dim * i, qkv_dim * sizeof(float));
            }

            for (j = 0; j < offset; j++) {
                memcpy(v_value + j * qkv_dim,
                    v_cache + j * n_text_state + qkv_dim * i, qkv_dim * sizeof(float));
            }

            for (q = 0; q < n_ctx; q++) {
                q_value_ptr = q_value + q * qkv_dim;
                for (k = 0; k < offset; k++) {
                    k_value_ptr = k_value + k * qkv_dim;
                    sum = 0.0f;
                    for (v = 0; v < qkv_dim; v++) {
                        sum += q_value_ptr[v] * k_value_ptr[v];
                    }
                    qk[q * offset + k] = sum * scale_pow_2;
                    if (n_ctx == start_tokens_num) {
                        qk[q * offset + k] += mask[q * offset + k];
                    }
                }
            }

            for (j = 0; j < n_ctx; j++) {
                sum = 0.0f;
                for (k = 0; k < offset; k++) {
                    exp_value = exp(qk[j * n_ctx + k]);
                    sum += exp_value;
                    qk[j * n_ctx + k] = exp_value;
                }
                for (k = 0; k < offset; k++) {
                    qk[j * n_ctx + k] = qk[j * n_ctx + k] / sum;
                }
            }

            for (q = 0; q < n_ctx; q++) {
                for (v = 0; v < qkv_dim; v++) {
                    sum = 0.0f;
                    for (k = 0; k < offset; k++) {
                        sum += qk[q * offset + k] * v_value[k * qkv_dim + v];
                    }
                    qkv[q * qkv_dim + v] = sum;
                }
            }

            for (j = 0; j < n_ctx; j++) {
                memcpy(qkv_out + j * n_text_state + qkv_dim * i,
                    qkv + j * qkv_dim, qkv_dim * sizeof(float));
            }
        }
        memcpy(q_out, qkv_out, n_ctx * n_text_state * sizeof(float));
    } while (0);

    if (q_value != NULL) {
        free(q_value);
    }
    if (k_value != NULL) {
        free(k_value);
    }
    if (v_value != NULL) {
        free(v_value);
    }
    if (qkv_out != NULL) {
        free(qkv_out);
    }
    if (qkv != NULL) {
        free(qkv);
    }
    if (qk != NULL) {
        free(qk);
    }

    return rval;
}

static float ea_whisper_no_speech_logprobs(ea_whisper_decoder_t *decoder)
{
    float *logits;
    float logprobs;
    float sum = 0.0f;
    int i;

    logits = (float *)ea_tensor_data(decoder->logits[0]);
    ea_tensor_sync_cache(decoder->logits[0], EA_VP, EA_CPU);

    #pragma omp parallel for num_threads(EA_WHISPER_THREAD_NUM) reduction(+:sum)
    for (i = 0; i < decoder->params.n_vocab; i++) {
        sum += exp(logits[i]);
    }

    logprobs = exp(logits[decoder->no_speech_token]) / sum;

    return logprobs;
}

static int ea_whisper_decoder_run_once(ea_whisper_decoder_t *decoder, int *tokens, int tokens_num,
    int batch_index, int offset)
{
    int rval = 0;
    int i,j;

    float *q_out = NULL;
    float *k_cache = NULL;
    float *v_cache = NULL;
    uint8_t *model_input = NULL;
    uint8_t *model_output = NULL;
    uint8_t *block_input[4];
    unsigned short *block_output = NULL;
    unsigned short **qkv_model_input = NULL;

    int pitch;
    unsigned short *q_out_f16 = NULL;

    size_t shape[4];
    ea_tensor_t *cross_k_tensor = NULL;
    ea_tensor_t *cross_v_tensor = NULL;

    uint8_t *data_0 = NULL;
    const size_t *encoder_out_shape = NULL;
    struct timeval start;
    struct timeval end;

    do {
        RVAL_ASSERT(decoder != NULL);
        RVAL_ASSERT(tokens != NULL);
        RVAL_ASSERT(tokens_num <= decoder->start_tokens_num);

        encoder_out_shape = ea_tensor_shape(decoder->encoder->output_tensor[0]);
        shape[EA_N] = 1;
        shape[EA_C] = 1;
        shape[EA_H] = encoder_out_shape[EA_H];
        shape[EA_W] = encoder_out_shape[EA_W];
        qkv_model_input = (unsigned short **)malloc(sizeof(unsigned short *) * tokens_num);
        RVAL_ASSERT(qkv_model_input != NULL);
        q_out_f16 = (unsigned short *)malloc(sizeof(unsigned short) * tokens_num * decoder->params.n_text_state);
        for (i = 0; i < tokens_num; i++) {
            ea_whisper_generate_embedding(decoder, tokens[i], offset + i, decoder->embedding[i]);
            qkv_model_input[i] = decoder->embedding[i];
        }

        q_out = (float *)malloc(tokens_num * decoder->params.n_text_state * sizeof(float));
        RVAL_ASSERT(q_out != NULL);
        block_output = (unsigned short *)malloc(tokens_num * decoder->params.n_text_state * sizeof(unsigned short));
        RVAL_ASSERT(block_output != NULL);

        for (i = 0; i < decoder->params.layer_num; i++) {
            k_cache = decoder->kv_cache[2 * i] + batch_index * decoder->params.n_text_state * decoder->params.n_text_ctx;
            v_cache = decoder->kv_cache[2 * i + 1] + batch_index * decoder->params.n_text_state * decoder->params.n_text_ctx;
            model_input = (uint8_t *)ea_tensor_data(decoder->attn_qkv_net[i]->input_tensor);
            model_output = (uint8_t *)ea_tensor_data(decoder->attn_qkv_net[i]->output_tensor);

            pitch = ea_tensor_pitch(decoder->attn_qkv_net[i]->output_tensor);

            for (j = 0; j < tokens_num; j++) {
                memcpy(model_input, qkv_model_input[j], sizeof(uint16_t) * decoder->params.n_text_state);
                ea_tensor_sync_cache(decoder->attn_qkv_net[i]->input_tensor,
                    EA_CPU, EA_VP);
                gettimeofday(&start, NULL);
                RVAL_OK(ea_net_forward(decoder->attn_qkv_net[i]->net, 1));
                gettimeofday(&end, NULL);
                decoder->total_decoder_time += (end.tv_sec - start.tv_sec) * 1000000 + end.tv_usec - start.tv_usec;
                ea_tensor_sync_cache(decoder->attn_qkv_net[i]->output_tensor, EA_VP, EA_CPU);

                memcpy(k_cache + (offset + j) * decoder->params.n_text_state,
                    model_output + pitch, sizeof(float) * decoder->params.n_text_state);
                memcpy(v_cache + (offset + j) * decoder->params.n_text_state,
                    model_output + 2 * pitch, sizeof(float) * decoder->params.n_text_state);
                memcpy(q_out + j * decoder->params.n_text_state, model_output, sizeof(float) * decoder->params.n_text_state);
            }

            RVAL_BREAK();

            if (offset == 0 && decoder->is_multilingual == 1) {
                RVAL_OK(ea_whisper_decoder_qkv_attention(decoder->params.n_text_head,
                    q_out, k_cache, v_cache, decoder->whisper_mask,
                    tokens_num, decoder->scale, offset+decoder->start_tokens_num, decoder->params.n_text_state, decoder->start_tokens_num));
            } else {
                RVAL_OK(ea_whisper_decoder_qkv_attention(decoder->params.n_text_head,
                    q_out, k_cache, v_cache, decoder->whisper_mask,
                    tokens_num, decoder->scale, offset+1, decoder->params.n_text_state, decoder->start_tokens_num));
            }

            ea_whisper_fp32_to_fp16(q_out, (__fp16 *)q_out_f16, tokens_num * decoder->params.n_text_state);
            for (j = 0; j < 4; j++) {
                block_input[j] = (uint8_t *)ea_tensor_data(decoder->attn_block_net[i]->input_tensor[j]);
            }
            model_output = (uint8_t *)ea_tensor_data(decoder->attn_block_net[i]->output_tensor);

            data_0 = (uint8_t *)ea_tensor_data(decoder->encoder->output_tensor[0]);
            pitch = ea_tensor_pitch(decoder->encoder->output_tensor[0]);

            cross_k_tensor = ea_tensor_new_from_other_buffer(EA_MEM_CAVALRY, 0, EA_F16, shape, pitch, data_0 + i * 1500 * pitch, 0);

            RVAL_ASSERT(cross_k_tensor != NULL);

            data_0 = (uint8_t *)ea_tensor_data(decoder->encoder->output_tensor[1]);

            cross_v_tensor = ea_tensor_new_from_other_buffer(EA_MEM_CAVALRY, 0, EA_F16, shape, pitch, data_0 + i * 1500 * pitch, 0);
            RVAL_ASSERT(cross_v_tensor != NULL);
            RVAL_OK(ea_net_update_input(decoder->attn_block_net[i]->net,
                decoder->params.attn_block_input_name[2], cross_k_tensor));
            RVAL_OK(ea_net_update_input(decoder->attn_block_net[i]->net,
                decoder->params.attn_block_input_name[3], cross_v_tensor));
            for (j = 0; j < tokens_num; j++) {
                memcpy(block_input[0], qkv_model_input[j], sizeof(uint16_t) * decoder->params.n_text_state);
                ea_tensor_sync_cache(decoder->attn_block_net[i]->input_tensor[0],
                    EA_CPU, EA_VP);
                memcpy(block_input[1], q_out_f16 + j * decoder->params.n_text_state, sizeof(uint16_t) * decoder->params.n_text_state);
                ea_tensor_sync_cache(decoder->attn_block_net[i]->input_tensor[1],
                    EA_CPU, EA_VP);
                gettimeofday(&start, NULL);
                RVAL_OK(ea_net_forward(decoder->attn_block_net[i]->net, 1));
                gettimeofday(&end, NULL);
                decoder->total_decoder_time += (end.tv_sec - start.tv_sec) * 1000000 + end.tv_usec - start.tv_usec;
                ea_tensor_sync_cache(decoder->attn_block_net[i]->output_tensor, EA_VP, EA_CPU);
                memcpy(block_output + j * decoder->params.n_text_state, model_output, sizeof(unsigned short) * decoder->params.n_text_state);
                qkv_model_input[j] = block_output + j * decoder->params.n_text_state;
            }

            ea_tensor_free(cross_k_tensor);
            cross_k_tensor = NULL;

            ea_tensor_free(cross_v_tensor);
            cross_v_tensor = NULL;

            RVAL_BREAK();
        }

        RVAL_BREAK();

        model_input = (uint8_t *)ea_tensor_data(decoder->backbone_net->input_tensor);
        RVAL_OK(ea_net_update_output(decoder->backbone_net->net, decoder->params.decoder_backbone_output_name, decoder->logits[batch_index]));

        for (i = 0; i < tokens_num; i++) {
            memcpy(model_input, qkv_model_input[i], sizeof(unsigned short) * decoder->params.n_text_state);
            ea_tensor_sync_cache(decoder->backbone_net->input_tensor, EA_CPU, EA_VP);
            gettimeofday(&start, NULL);
            RVAL_OK(ea_net_forward(decoder->backbone_net->net, 1));
            gettimeofday(&end, NULL);
            decoder->total_decoder_time += (end.tv_sec - start.tv_sec) * 1000000 + end.tv_usec - start.tv_usec;
            if (batch_index == 0 && offset == 0 && i == decoder->sot_index) {
                decoder->no_speech_logprobs = ea_whisper_no_speech_logprobs(decoder);
            }
        }

        RVAL_BREAK();
        decoder->tokens_num += tokens_num;
    } while (0);

    if (qkv_model_input != NULL) {
        free(qkv_model_input);
    }
    if (q_out_f16 != NULL) {
        free(q_out_f16);
    }
    if (q_out != NULL) {
        free(q_out);
    }
    if (block_output != NULL) {
        free(block_output);
    }

    return rval;
}

static void ea_whisper_suppress_blank(ea_whisper_decoder_t *decoder, float *logits)
{
    logits[decoder->blank_token] = -INFINITY;
    logits[decoder->eot_token] = -INFINITY;
}

static void ea_whisper_suppress_tokens(float *logits, int *suppress_tokens, int num)
{
    int i;
    for (i = 0; i < num; i++) {
        logits[suppress_tokens[i]] = -INFINITY;
    }
}

static void ea_whisper_timestamp(ea_whisper_decoder_t *decoder, float *logits, int *tokens, int tokens_num, int n_vocab)
{
    int last_was_timestamp = 0;
    int penultimate_was_timestamp = 0;
    int timestamp_last = -1;
    float sum_logsoftmax = 0.0f;
    float max = -INFINITY;
    float timestamp_logprob = 0.0f;
    float *logprobs = NULL;
    int max_initial_timestamp_index = 50;
    int i = 0;

    logits[decoder->no_timestamps_token] = -INFINITY;

    if (tokens_num > decoder->start_tokens_num) {
        if (tokens[tokens_num - 1] >= decoder->timestamp_begin_token) {
            last_was_timestamp = 1;
        } else {
            last_was_timestamp = 0;
        }
    } else {
        last_was_timestamp = 0;
    }

    if (((tokens_num - decoder->start_tokens_num) < 2) || tokens[tokens_num - 2] >= decoder->timestamp_begin_token) {
            penultimate_was_timestamp = 1;
    } else {
        penultimate_was_timestamp = 0;
    }

    if (last_was_timestamp == 1) {
        if (penultimate_was_timestamp == 1) {
            for (i = decoder->timestamp_begin_token; i < n_vocab; i++) {
                logits[i] = -INFINITY;
            }
        } else {
            for (i = 0; i < decoder->eot_token; i++) {
                logits[i] = -INFINITY;
            }
        }
    }

    timestamp_last = -1;
    for (i = tokens_num - 1; i >= decoder->start_tokens_num; i--) {
        if (tokens[i] >= decoder->timestamp_begin_token) {
            if (last_was_timestamp == 1 && penultimate_was_timestamp == 0) {
                timestamp_last = tokens[i];
            } else {
                timestamp_last = tokens[i] + 1;
            }
            break;
        }
    }

    for (i = decoder->timestamp_begin_token; i < timestamp_last; i++) {
        logits[i] = -INFINITY;
    }

    if (tokens_num == decoder->start_tokens_num) {
        for (i = 0; i < decoder->timestamp_begin_token; i++) {
            logits[i] = -INFINITY;
        }
        for (i = decoder->timestamp_begin_token + max_initial_timestamp_index + 1; i < n_vocab; i++) {
            logits[i] = -INFINITY;
        }
    }

    logprobs = (float *)malloc(n_vocab * sizeof(float));
    #pragma omp parallel for num_threads(EA_WHISPER_THREAD_NUM) reduction(+:sum_logsoftmax)
    for (i = 0; i < n_vocab; i++) {
        logprobs[i] = exp(logits[i]);
        sum_logsoftmax += logprobs[i];
    }

    #pragma omp parallel for num_threads(EA_WHISPER_THREAD_NUM)
    for (i = 0; i < n_vocab; i++) {
        logprobs[i] = logf(logprobs[i] / sum_logsoftmax);
    }

    for (i = decoder->timestamp_begin_token; i < n_vocab; i++) {
        timestamp_logprob += exp(logprobs[i]);
    }
    timestamp_logprob = logf(timestamp_logprob);

    max = logprobs[0];
    for (i = 0; i < decoder->timestamp_begin_token; i++) {
        if (max < logprobs[i]) {
            max = logprobs[i];
        }
    }

    if (timestamp_logprob > max) {
        for (i = 0; i < decoder->timestamp_begin_token; i++) {
            logits[i] = -INFINITY;
        }
    }
    free(logprobs);
}

static void ea_whisper_logits_filter(ea_whisper_decoder_t *decoder, int offset)
{
    int i;
    float *logits;


    #pragma omp parallel for num_threads(EA_WHISPER_THREAD_NUM) private(logits)
    for (i = 0; i < decoder->params.beam_size; i++) {
        logits = (float *)ea_tensor_data(decoder->logits[i]);
        ea_tensor_sync_cache(decoder->logits[i], EA_VP, EA_CPU);

        if (offset == 0) {
            ea_whisper_suppress_blank(decoder, logits);
        }
        ea_whisper_suppress_tokens(logits, decoder->suppress_tokens, decoder->suppress_tokens_num);
        ea_whisper_timestamp(decoder, logits, decoder->tokens_sequence[i].tokens,
            decoder->tokens_sequence[i].tokens_num, decoder->params.n_vocab);
    }
}

static uint8_t *ea_whisper_read_file(const char *path)
{
    int rval = 0;
    FILE *file = NULL;
    uint8_t *buffer = NULL;
    int file_size = 0;
    int offset = 0;
    int read_ret = 0;

    do {
        file = fopen(path, "rb+");
        RVAL_ASSERT(file != NULL);
        fseek(file, 0, SEEK_END);
        file_size = ftell(file);
        buffer = (uint8_t *)malloc(file_size);
        RVAL_ASSERT(buffer != NULL);

        fseek(file, 0, SEEK_SET);
        do {
            read_ret = fread(buffer + offset, 1, file_size, file);
            RVAL_ASSERT(read_ret >= 0);
            offset += read_ret;
            file_size -= read_ret;
        } while (file_size > 0);

    } while (0);

    if (rval < 0) {
        if (buffer != NULL) {
            free(buffer);
            buffer = NULL;
        }
    }

    if (file != NULL) {
        fclose(file);
    }

    return buffer;
}

static void ea_whisper_decoder_deinit(ea_whisper_decoder_t *decoder)
{
    ea_whisper_decoder_params_t *params = NULL;
    int i;
    if (decoder != NULL) {
        params = &decoder->params;
        for (i = 0; i < params->layer_num; i++) {
            if (decoder->kv_cache[i] != NULL) {
                free(decoder->kv_cache[i]);
                decoder->kv_cache[i] = NULL;
            }
        }

        if (decoder->tokens_sequence != NULL) {
            for (i = 0; i < params->beam_size; i++) {
                if (decoder->tokens_sequence[i].tokens != NULL) {
                    free(decoder->tokens_sequence[i].tokens);
                    decoder->tokens_sequence[i].tokens = NULL;
                }
            }
            free(decoder->tokens_sequence);
            decoder->tokens_sequence = NULL;
        }


        if (decoder->pre_tokens_sequence != NULL) {
            for (i = 0; i < params->beam_size; i++) {
                if (decoder->pre_tokens_sequence[i].tokens != NULL) {
                    free(decoder->pre_tokens_sequence[i].tokens);
                    decoder->pre_tokens_sequence[i].tokens = NULL;
                }
            }
            free(decoder->pre_tokens_sequence);
            decoder->pre_tokens_sequence = NULL;
        }

        if (decoder->sum_logprobs != NULL) {
            free(decoder->sum_logprobs);
        }

        for (i = 0; i < params->beam_size; i++) {
            ea_tensor_free(decoder->logits[i]);
        }

        if (decoder->finished_sequence != NULL) {
            for (i = 0; i < params->beam_size; i++) {
                free(decoder->finished_sequence[i].tokens);
            }
            free(decoder->finished_sequence);
        }
        if (decoder->finished_sequence_score != NULL) {
            free(decoder->finished_sequence_score);
        }

        if (decoder->avg_logprobs != NULL) {
            free(decoder->avg_logprobs);
        }

        if (decoder->whisper_token_embedding != NULL) {
            free(decoder->whisper_token_embedding);
        }

        if (decoder->whisper_position_embedding != NULL) {
            free(decoder->whisper_position_embedding);
        }

        for (i = 0; i < params->layer_num; i++) {
            if (decoder->attn_qkv_net[i] != NULL) {
                ea_whisper_decoder_attn_qkv_deinit(decoder->attn_qkv_net[i]);
                decoder->attn_qkv_net[i] = NULL;
            }
            if (decoder->attn_block_net[i] != NULL) {
                ea_whisper_decoder_attn_block_deinit(decoder->attn_block_net[i]);
                decoder->attn_block_net[i] = NULL;
            }
        }
        if (decoder->backbone_net != NULL) {
            ea_whisper_decoder_backbone_deinit(decoder->backbone_net);
            decoder->backbone_net = NULL;
        }
        for (i = 0; i < params->layer_num; i++) {
            if (decoder->kv_cache[2 * i] != NULL) {
                free(decoder->kv_cache[2 * i]);
            }
            if (decoder->kv_cache[2 * i + 1] != NULL) {
                free(decoder->kv_cache[2 * i + 1]);
            }
            if (decoder->pre_kv_cache[2 * i] != NULL) {
                free(decoder->pre_kv_cache[2 * i]);
            }
            if (decoder->pre_kv_cache[2 * i + 1] != NULL) {
                free(decoder->pre_kv_cache[2 * i + 1]);
            }
        }
        if (decoder->start_tokens != NULL) {
            free(decoder->start_tokens);
            decoder->start_tokens = NULL;
        }
        if (decoder->whisper_mask != NULL) {
            free(decoder->whisper_mask);
            decoder->whisper_mask = NULL;
        }
        if (decoder->embedding != NULL) {
            for (i = 0; i < decoder->start_tokens_num; i++) {
                free(decoder->embedding[i]);
            }
            free(decoder->embedding);
            decoder->embedding = NULL;
        }
        free(decoder);
    }
}

static int ea_whispere_init_start_tokens_for_multilingual(ea_whisper_decoder_t *decoder, ea_whisper_decoder_params_t *params)
{
    int rval = 0;
    int language_token = 0;
    uint32_t i;

    do {
        if (params->language == NULL) {
            params->language = "english";
        }
        for (i = 0; i < sizeof(language_to_id) / sizeof(struct language_to_id_s); i++) {
            if (strncmp(params->language, language_to_id[i].language, strlen(params->language)) == 0) {
                language_token = language_to_id[i].id;
                break;
            }
        }
        if (language_token == 0) {
            rval = -1;
            EA_LOG_ERROR("language %s not supported", params->language);
            break;
        }
        if (strncmp(params->language, "chinese", strlen(params->language)) == 0) {
            decoder->start_tokens = (int *)malloc(sizeof(int) * (3 + sizeof(zh_cn_init_tokens) / sizeof(int)));
            RVAL_ASSERT(decoder->start_tokens != NULL);
            memcpy(decoder->start_tokens, zh_cn_init_tokens, sizeof(zh_cn_init_tokens));
            decoder->start_tokens_num = 3 + sizeof(zh_cn_init_tokens) / sizeof(int);
            decoder->sot_index = sizeof(zh_cn_init_tokens) / sizeof(int);
        } else {
            decoder->start_tokens = (int *)malloc(sizeof(int) * 3);
            RVAL_ASSERT(decoder->start_tokens != NULL);
            decoder->start_tokens_num = 3;
            decoder->sot_index = 0;
        }

        decoder->start_tokens[decoder->sot_index] = 50258;
        decoder->start_tokens[decoder->sot_index + 1] = language_token;
        decoder->start_tokens[decoder->sot_index + 2] = 50359;
    } while (0);

    return rval;
}

static ea_whisper_decoder_t *ea_whisper_decoder_init(ea_whisper_decoder_params_t *params, ea_whisper_encoder_t *encoder)
{
    int rval = 0;
    int i, j;

    ea_whisper_decoder_t *decoder = NULL;
    size_t shape[4];

    do {
        RVAL_ASSERT(params != NULL);
        RVAL_ASSERT(encoder != NULL);

        decoder = (ea_whisper_decoder_t *)malloc(sizeof(ea_whisper_decoder_t));
        RVAL_ASSERT(decoder != NULL);
        memset(decoder, 0, sizeof(ea_whisper_decoder_t));
        decoder->params = *params;

        for (i = 0; i < params->layer_num; i++) {
            decoder->attn_qkv_net[i] = ea_whisper_decoder_attn_qkv_init(params, i);
            RVAL_ASSERT(decoder->attn_qkv_net[i] != NULL);
        }
        RVAL_BREAK();

        for (i = 0; i < params->layer_num; i++) {
            decoder->attn_block_net[i] = ea_whisper_decoder_attn_block_init(params, i);
            RVAL_ASSERT(decoder->attn_block_net[i] != NULL);
        }
        RVAL_BREAK();

        decoder->backbone_net = ea_whisper_decoder_backbone_init(params);
        RVAL_ASSERT(decoder->backbone_net != NULL);

        shape[EA_N] = 1;
        shape[EA_C] = 1;
        shape[EA_H] = 1;
        shape[EA_W] = params->n_vocab;
        for (i = 0; i < params->beam_size; i++) {
            decoder->logits[i] = ea_tensor_new(EA_F32, shape, 0);
            RVAL_ASSERT(decoder->logits[i]);
        }

        RVAL_BREAK();

        decoder->finished_sequence_score = (float *)malloc(sizeof(float) * params->beam_size);
        RVAL_ASSERT(decoder->finished_sequence_score != NULL);

        decoder->avg_logprobs = (float *)malloc(sizeof(float) * params->beam_size);
        RVAL_ASSERT(decoder->avg_logprobs != NULL);

        decoder->sum_logprobs = (float *)malloc(sizeof(float) * params->beam_size);
        RVAL_ASSERT(decoder->sum_logprobs != NULL);

        for (i = 0; i < params->layer_num; i++) {
            decoder->kv_cache[2 * i] = (float *)malloc(sizeof(float) *
                params->beam_size * params->n_text_ctx * params->n_text_state);
            RVAL_ASSERT(decoder->kv_cache[2 * i] != NULL);

            decoder->pre_kv_cache[2 * i] = (float *)malloc(sizeof(float) *
                params->beam_size * params->n_text_ctx * params->n_text_state);
            RVAL_ASSERT(decoder->pre_kv_cache[2 * i] != NULL);

            decoder->kv_cache[2 * i + 1] = (float *)malloc(sizeof(float) *
                params->beam_size * params->n_text_ctx * params->n_text_state);
            RVAL_ASSERT(decoder->kv_cache[2 * i + 1] != NULL);

            decoder->pre_kv_cache[2 * i + 1] = (float *)malloc(sizeof(float) *
                params->beam_size * params->n_text_ctx * params->n_text_state);
            RVAL_ASSERT(decoder->pre_kv_cache[2 * i + 1] != NULL);
        }
        RVAL_BREAK();

        decoder->tokens_sequence = (ea_whisper_decoder_tokens_t *)malloc(params->beam_size * sizeof(ea_whisper_decoder_tokens_t));
        RVAL_ASSERT(decoder->tokens_sequence);
        for (i = 0; i< params->beam_size; i++) {
            decoder->tokens_sequence[i].tokens_num = 0;
            decoder->tokens_sequence[i].tokens = (int *)malloc(sizeof(int) * params->sample_len * 2);
            RVAL_ASSERT(decoder->tokens_sequence[i].tokens);
        }
        RVAL_BREAK();

        decoder->pre_tokens_sequence = (ea_whisper_decoder_tokens_t *)malloc(params->beam_size * sizeof(ea_whisper_decoder_tokens_t));
        RVAL_ASSERT(decoder->pre_tokens_sequence);
        for (i = 0; i< params->beam_size; i++) {
            decoder->pre_tokens_sequence[i].tokens_num = 0;
            decoder->pre_tokens_sequence[i].tokens = (int *)malloc(sizeof(int) * params->sample_len * 2);
            RVAL_ASSERT(decoder->pre_tokens_sequence[i].tokens);
        }
        RVAL_BREAK();

        decoder->finished_sequence = (ea_whisper_decoder_tokens_t *)malloc(params->beam_size * sizeof(ea_whisper_decoder_tokens_t));
        RVAL_ASSERT(decoder->finished_sequence != NULL);
        for (i = 0; i< params->beam_size; i++) {
            decoder->finished_sequence[i].tokens_num = 0;
            decoder->finished_sequence[i].tokens = (int *)malloc(sizeof(int) * params->sample_len * 2);
            RVAL_ASSERT(decoder->finished_sequence[i].tokens)
        }
        RVAL_BREAK();

        RVAL_ASSERT(params->tokens_embedding_path != NULL);
        decoder->whisper_token_embedding = (float *)ea_whisper_read_file(params->tokens_embedding_path);
        RVAL_ASSERT(decoder->whisper_token_embedding != NULL);

        RVAL_ASSERT(params->position_embedding_path);
        decoder->whisper_position_embedding = (float *)ea_whisper_read_file(params->position_embedding_path);
        RVAL_ASSERT(decoder->whisper_position_embedding != NULL);
        decoder->scale = pow(decoder->params.n_text_state / decoder->params.n_text_head, -0.25);
        decoder->encoder = encoder;

        if (params->n_vocab >= 51865) {
            decoder->is_multilingual = 1;
            RVAL_OK(ea_whispere_init_start_tokens_for_multilingual(decoder, params));
            decoder->eot_token = EA_WHISPER_TOKEN_EOT;
            decoder->no_timestamps_token = EA_WHISPER_TOKEN_NO_TIMESTAMPS;
            decoder->timestamp_begin_token = EA_WHISPER_TOKEN_TIMESTAMP_BEGIN;
            decoder->suppress_tokens = suppress_tokens;
            decoder->suppress_tokens_num= sizeof(suppress_tokens) / sizeof(int);
            decoder->no_speech_token = EA_WHISPER_TOKEN_NO_SPEECH;
        } else {
            decoder->is_multilingual = 0;
            decoder->start_tokens = (int *)malloc(sizeof(int) * 1);
            RVAL_ASSERT(decoder->start_tokens != NULL);
            decoder->start_tokens[0] = 50257;
            decoder->sot_index = 0;
            decoder->start_tokens_num = 1;
            decoder->eot_token = EA_WHISPER_TOKEN_EOT_EN;
            decoder->no_timestamps_token = EA_WHISPER_TOKEN_NO_TIMESTAMPS_EN;
            decoder->timestamp_begin_token = EA_WHISPER_TOKEN_TIMESTAMP_BEGIN_EN;
            decoder->suppress_tokens = suppress_tokens_en;
            decoder->suppress_tokens_num= sizeof(suppress_tokens_en) / sizeof(int);
            decoder->no_speech_token = EA_WHISPER_TOKEN_NO_SPEECH_EN;
        }
        decoder->blank_token = EA_WHISPER_TOKEN_BLANK;
        decoder->whisper_mask = (float *)malloc(decoder->start_tokens_num * decoder->start_tokens_num * sizeof(float));
        RVAL_ASSERT(decoder->whisper_mask != NULL);
        memset(decoder->whisper_mask, 0, decoder->start_tokens_num * decoder->start_tokens_num * sizeof(float));
        for (i = 0; i < decoder->start_tokens_num; i++) {
            for (j = 0; j < decoder->start_tokens_num; j++) {
                if (j > i) {
                    *(decoder->whisper_mask + i * decoder->start_tokens_num + j)= -INFINITY;
                }
            }
        }
        decoder->embedding = (unsigned short **)malloc(sizeof(unsigned short *) * decoder->start_tokens_num);
        for (i = 0; i < decoder->start_tokens_num; i++) {
            decoder->embedding[i] = (unsigned short *)malloc(sizeof(unsigned short) * decoder->params.n_text_state);
            RVAL_ASSERT(decoder->embedding[i] != NULL);
        }
    } while (0);

    if (rval < 0) {
       ea_whisper_decoder_deinit(decoder);
       decoder = NULL;
    }

    return decoder;
}

static int ea_whisper_decoder_process(ea_whisper_decoder_t *decoder)
{
    int rval = 0;

    int i = 0;
    int j = 0;
    int offset = 0;
    int input_tokens;

    do {
        RVAL_ASSERT(decoder != NULL);

        decoder->complete = 0;
        for (i = 0; i < decoder->params.beam_size; i++) {
            decoder->tokens_sequence[i].tokens_num = 0;
            decoder->sum_logprobs[i] = 0;
        }
        decoder->finished_sequence_num = 0;

        for (i = 0; i < decoder->params.sample_len; i++) {
            for (j = 0; j < decoder->params.beam_size; j++) {
                if (offset == 0) {
                    memcpy(decoder->tokens_sequence[j].tokens, decoder->start_tokens, sizeof(int) * decoder->start_tokens_num);
                    decoder->tokens_sequence[j].tokens_num = decoder->start_tokens_num;
                    RVAL_OK(ea_whisper_decoder_run_once(decoder, decoder->start_tokens, decoder->start_tokens_num, j, offset));
                } else {
                    input_tokens = decoder->tokens_sequence[j].tokens[decoder->tokens_sequence[j].tokens_num - 1];
                    RVAL_OK(ea_whisper_decoder_run_once(decoder, &input_tokens, 1, j, offset));
                }
            }
            ea_whisper_logits_filter(decoder, offset);
            decoder->complete = 0;

            if (decoder->params.beam_size == 1) {
                RVAL_OK(ea_whisper_decoder_greedy_update(decoder));
            } else {
                RVAL_OK(ea_whisper_decoder_beam_search_update(decoder));
            }
            if (decoder->complete == 1) {
                break;
            }

            if (offset == 0) {
                offset += decoder->start_tokens_num;
            } else {
                offset += 1;
            }
            if ((i == 0) && (decoder->no_speech_logprobs >= decoder->params.no_speech_threshold)) {
                break;
            }
        }

        if (decoder->params.beam_size == 1) {
            ea_whisper_decoder_greedy_finalize(decoder);
        } else {
            RVAL_OK(ea_whisper_decoder_beam_search_finalize(decoder));
        }

    } while (0);

    return rval;
}

static int ea_whisper_load_vocab(ea_whisper_vocab_t *vocab, const char *path, int num)
{
    int rval = 0;

    FILE *file = NULL;
    int len = 0;
    char buffer;
    int i = 0;

    do {
        file = fopen(path, "rb");
        RVAL_ASSERT(file != NULL);
        do {
            len = fread(&buffer, 1, 1, file);
            RVAL_ASSERT(len == 1);
            RVAL_ASSERT(len < EA_WHISPER_TOKENS_MAX_LEN);
            len = fread(&(vocab[i].tokens[0]), 1, buffer, file);
            RVAL_ASSERT(len == buffer);
            i++;
        } while (i < num);
        RVAL_BREAK();
    } while (0);

    if (file != NULL) {
        fclose(file);
    }

    return rval;
}

ea_whisper_ctx_t  *ea_whisper_init(ea_whisper_params_t *params)
{
    int rval = 0;
    ea_whisper_ctx_t *ctx = NULL;
    FILE *mel_filter_file = NULL;
    int i, read_len, read_ret;
    int n_vocab;

    do {
        EA_LOG_SET_LOCAL(params->encoder_params.log_level);
        RVAL_ASSERT(params != NULL);
        ctx = (ea_whisper_ctx_t *)malloc(sizeof(ea_whisper_ctx_t));
        RVAL_ASSERT(ctx != NULL);
        memset(ctx, 0, sizeof(ea_whisper_ctx_t));

        ctx->encoder = ea_whisper_encoder_init(&params->encoder_params);
        RVAL_ASSERT(ctx->encoder != NULL);
        ctx->decoder = ea_whisper_decoder_init(&params->decoder_params, ctx->encoder);
        RVAL_ASSERT(ctx->decoder != NULL);
        ctx->hanning_data = (float *)malloc(sizeof(float) * EA_WHISPER_N_FFT);
        RVAL_ASSERT(ctx->hanning_data != NULL);
        memset(ctx->hanning_data, 0, sizeof(float) * EA_WHISPER_N_FFT);
        for (i = 0; i < EA_WHISPER_N_FFT; i++) {
            ctx->hanning_data[i] = 0.5 * (1.0 - cosf((2.0 * M_PI * i) / EA_WHISPER_N_FFT));
        }
        ctx->cos_values = (float *)malloc(EA_WHISPER_N_FFT * sizeof(float));
        RVAL_ASSERT(ctx->cos_values != NULL);
        ctx->sin_values = (float *)malloc(EA_WHISPER_N_FFT * sizeof(float));
        RVAL_ASSERT(ctx->sin_values != NULL);
        for (i = 0; i < EA_WHISPER_N_FFT; i++) {
            ctx->sin_values[i] = sinf((2 * M_PI * i) / EA_WHISPER_N_FFT);
            ctx->cos_values[i] = cosf((2 * M_PI * i) / EA_WHISPER_N_FFT);
        }
        ctx->n_mel = params->n_mel;
        read_len = sizeof(float)*(ctx->n_mel * (1 + EA_WHISPER_N_FFT / 2));
        ctx->mel_filter_data = (float *)malloc(read_len);
        RVAL_ASSERT(params->mel_filter_path != NULL);
        mel_filter_file = fopen(params->mel_filter_path, "r");
        RVAL_ASSERT(mel_filter_file != NULL);
        read_ret = fread(ctx->mel_filter_data, 1, read_len, mel_filter_file);
        RVAL_ASSERT(read_ret == read_len);
        fclose(mel_filter_file);
        n_vocab = ctx->decoder->eot_token;
        ctx->vocab = (ea_whisper_vocab_t *)malloc(sizeof(ea_whisper_vocab_t) * n_vocab);
        RVAL_ASSERT(ctx->vocab != NULL);
        memset(ctx->vocab, 0, sizeof(ea_whisper_vocab_t) * n_vocab);
        RVAL_OK(ea_whisper_load_vocab(ctx->vocab, params->vocab_path, n_vocab))
    } while (0);

    if (rval < 0) {
        if (ctx != NULL) {
            if (ctx->encoder != NULL) {
                ea_whisper_encoder_deinit(ctx->encoder);
            }
            if (ctx->decoder != NULL) {
                ea_whisper_decoder_deinit(ctx->decoder);
            }
            if (ctx->hanning_data != NULL) {
                free(ctx->hanning_data);
                ctx->hanning_data = NULL;
            }
            if (ctx->vocab != NULL) {
                free(ctx->vocab);
                ctx->vocab = NULL;
            }
            if (ctx->mel_filter_data != NULL) {
                free(ctx->mel_filter_data);
                ctx->mel_filter_data = NULL;
            }

            if (ctx->cos_values != NULL) {
                free(ctx->cos_values);
                ctx->cos_values = NULL;
            }

            if (ctx->sin_values != NULL) {
                free(ctx->sin_values);
                ctx->sin_values = NULL;
            }

            free(ctx);
            ctx = NULL;
        }
    }

    return ctx;
}

int ea_whisper_inf(ea_whisper_ctx_t *ctx, int pcm_len, float *pcm, int text_len, char *text)
{
    int rval = 0;

    int offset = 0;
    uint8_t *data = NULL;
    unsigned short *tmp = NULL;
    int i;
    size_t j;
    int pitch;
    int length = 0;
    int intern_text_len = 0;

    const size_t *shape = NULL;
    struct timeval start;
    struct timeval end;
    struct timeval total_start;
    struct timeval total_end;
    double total_time = 0;
    double mfcc_time = 0;
    double encoder_time = 0;

    do {
        RVAL_ASSERT(ctx != NULL);
        RVAL_ASSERT(pcm != NULL);
        RVAL_ASSERT(text != NULL);
        ctx->decoder->tokens_num = 0;
        ctx->decoder->total_decoder_time = 0;
        gettimeofday(&total_start, NULL);
        RVAL_OK(ea_whisper_log_mel(ctx, pcm, pcm_len));
        gettimeofday(&total_end, NULL);
        mfcc_time = (total_end.tv_sec - total_start.tv_sec) * 1000000 + total_end.tv_usec - total_start.tv_usec;

        while (offset < ctx->n_len_org) {
            gettimeofday(&total_start, NULL);
            shape = ea_tensor_shape(ctx->encoder->input_tensor);
            if (offset + (int)shape[EA_W] > ctx->n_len_org) {
                length = ctx->n_len_org - offset;
            } else {
                length = shape[EA_W];
            }

            data = (uint8_t *)ea_tensor_data(ctx->encoder->input_tensor);
            memset(data, 0, ea_tensor_size(ctx->encoder->input_tensor));
            pitch = ea_tensor_pitch(ctx->encoder->input_tensor);

            for (j = 0; j < shape[EA_H]; j++) {
                tmp = (unsigned short *)(data + j * pitch);
                ea_whisper_fp32_to_fp16(ctx->log_mel_data + j * ctx->n_len + offset, (__fp16 *)tmp, length);
            }

            ea_tensor_sync_cache(ctx->encoder->input_tensor, EA_CPU, EA_VP);
            gettimeofday(&start, NULL);
            RVAL_OK(ea_whisper_encoder_process(ctx->encoder));
            gettimeofday(&end, NULL);
            encoder_time = (end.tv_sec - start.tv_sec) * 1000000 + end.tv_usec - start.tv_usec;
            RVAL_OK(ea_whisper_decoder_process(ctx->decoder));
            gettimeofday(&total_end, NULL);

            if (ctx->decoder->no_speech_logprobs <= ctx->decoder->params.no_speech_threshold) {
                for (i = ctx->decoder->start_tokens_num; i < ctx->decoder->finished_sequence[ctx->decoder->result_id].tokens_num - 1; i++) {
                    int tokens_id = ctx->decoder->finished_sequence[ctx->decoder->result_id].tokens[i];
                    if (tokens_id < ctx->decoder->eot_token) {
                        intern_text_len += strlen(ctx->vocab[tokens_id].tokens);
                    }
                }

                intern_text_len = text_len > intern_text_len ? intern_text_len : text_len;
                memset(text, 0, text_len);

                for (i = ctx->decoder->start_tokens_num; i < ctx->decoder->finished_sequence[ctx->decoder->result_id].tokens_num - 1; i++) {
                    int tokens_id = ctx->decoder->finished_sequence[ctx->decoder->result_id].tokens[i];
                    if (tokens_id < ctx->decoder->eot_token) {
                        strncat(text, ctx->vocab[tokens_id].tokens, intern_text_len - strlen(text));
                    }
                }

                total_time = (total_end.tv_sec - total_start.tv_sec) * 1000000 + total_end.tv_usec - total_start.tv_usec;
                total_time += mfcc_time;
                EA_LOG_DEBUG("total tokens num: %d, result tokens num: %d, encoder time: %lf ms, "
                        "decoder time: %lf ms, arm time: %lf ms, performance: %lf tokens/s\n",
                        ctx->decoder->tokens_num, ctx->decoder->finished_sequence[ctx->decoder->result_id].tokens_num - 1,
                        encoder_time / 1000, ctx->decoder->total_decoder_time / 1000,
                        (total_time - encoder_time - ctx->decoder->total_decoder_time) / 1000, ctx->decoder->tokens_num * 1000000 / total_time);
            } else {
                text[0] = '\0';
            }

            offset += pcm_len;
        }
    } while (0);

    return rval;
}

void ea_whisper_deinit(ea_whisper_ctx_t *ctx)
{
    if (ctx != NULL) {
        if (ctx->encoder != NULL) {
            ea_whisper_encoder_deinit(ctx->encoder);
        }
        if (ctx->decoder != NULL) {
            ea_whisper_decoder_deinit(ctx->decoder);
        }
        if (ctx->hanning_data != NULL) {
            free(ctx->hanning_data);
        }
        if (ctx->vocab != NULL) {
            free(ctx->vocab);
            ctx->vocab = NULL;
        }
        if (ctx->log_mel_data != NULL) {
            free(ctx->log_mel_data);
            ctx->log_mel_data = NULL;
        }
        if (ctx->mel_filter_data != NULL) {
            free(ctx->mel_filter_data);
            ctx->mel_filter_data = NULL;
        }
        if (ctx->cos_values != NULL) {
            free(ctx->cos_values);
            ctx->cos_values = NULL;
        }
        if (ctx->sin_values != NULL) {
            free(ctx->sin_values);
            ctx->sin_values = NULL;
        }

        free(ctx);
    }
}
