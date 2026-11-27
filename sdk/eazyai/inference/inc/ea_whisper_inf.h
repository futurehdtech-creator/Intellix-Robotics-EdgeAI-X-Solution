/*******************************************************************************
 * whisper.h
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

#ifndef __WHISPER_H
#define __WHISPER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <eazyai.h>

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

#define EA_WHISPER_TOKEN_BLANK 220                    /*!< The id of blank token. */
#define EA_WHISPER_TOKEN_EOT 50257                    /*!< The id of eot token for multilinual model. */
#define EA_WHISPER_TOKEN_EOT_EN 50256                    /*!< The id of eot token for english model. */
#define EA_WHISPER_TOKEN_NO_TIMESTAMPS 50363          /*!< The id of no timestamp token for multilingual model. */
#define EA_WHISPER_TOKEN_TIMESTAMP_BEGIN 50364        /*!< The id of timestamp begin token for multilingual model. */
#define EA_WHISPER_TOKEN_NO_SPEECH 50362              /*!< The id of no speech for multilinual model. */
#define EA_WHISPER_TOKEN_NO_SPEECH_EN 50361              /*!< The id of no speech for english model. */
#define EA_WHISPER_TOKEN_NO_TIMESTAMPS_EN 50362          /*!< The id of no timestamp token for english model. */
#define EA_WHISPER_TOKEN_TIMESTAMP_BEGIN_EN 50363        /*!< The id of timestamp begin token for english model. */

#define EA_WHISPER_SAMPLE_RATE 16000                  /*!< The sample rate of audio. */
#define EA_WHISPER_N_FFT       400                    /*!< The length of fft. */
#define EA_WHISPER_HOP_LENGTH  160                    /*!< The length of stride. */
#define EA_WHISPER_CHUNK_SIZE  30                     /*!< THe chunk size. */
#define EA_WHISPER_N_SAMPLES EA_WHISPER_CHUNK_LENGTH * EA_WHISPER_SAMPLE_RATE   /*!< The 30s audio size. */
#define EA_WHISPER_THREAD_NUM 2                       /*!< The thread number. */

#define EA_WHISPER_TOKENS_MAX_LEN 60                  /*!< The length of token text. */
#define EA_WHISPER_MAX_TOKENS_NUM 0XFFFF              /*!< The max id of token. */

#define EA_WHISPER_MAX_ATTN_LAYER_NUM 32              /*!< The max layer number of transform*/
#define EA_WHISPER_MAX_TEXT_LEN 448                   /*!< The max length of result text. */

#define EA_WHISPER_MAX_BEAM_SIZE 20                   /*!< The max beam search size. */
#define EA_WHISPER_MAX_STR_LEN 512                    /*!< The max length of string. */

/*
 * The structure to represent the parameters of encoder model.
 */
typedef struct ea_whisper_encoder_params_s {
    int log_level;                             /*!< Log level. */
    char model_path[EA_WHISPER_MAX_STR_LEN + 1];  /*!< The path of encoder cavalry binary. */
    const char *input_name;                    /*!< A pointer which represents the input name of encoder model. */
    const char *output_name[2];                /*!< A pointer array which represents the output names of encoder model. */
} ea_whisper_encoder_params_t;

/*!
 * The structure to represents the parameters of decoder model.
 */
typedef struct ea_whisper_decoder_params_s {
    int log_level;                                                              /*!< Log level. */
    char model_block_path[EA_WHISPER_MAX_ATTN_LAYER_NUM][EA_WHISPER_MAX_STR_LEN + 1]; /*!< The path of the attention block part of decoder model. */
    char model_qkv_path[EA_WHISPER_MAX_ATTN_LAYER_NUM][EA_WHISPER_MAX_STR_LEN + 1];   /*!< The path of the attention qkv part of decoder model. */
    char model_backbone_path[EA_WHISPER_MAX_STR_LEN + 1];                          /*!< The path of the backbone part of decoder model. */

    const char *position_embedding_path;            /*!< A point which represents path of position embedding file. */
    const char *tokens_embedding_path;              /*!< A point which represents path of tokens embedding file. */

    const char *attn_block_input_name[4];           /*!< A point array which represents input name of the attention block part of decoder model. */
    const char *attn_block_output_name;             /*!< A point which represents output name of the attention block part of decoder model. */

    const char *decoder_backbone_input_name;        /*!< A point which represents input name of the backbone part of decoder model. */
    const char *decoder_backbone_output_name;       /*!< A point which represents output name of the backbone part of decoder model. */

    const char *attn_qkv_input_name;                /*!< A point which represents input name of the attention qkv part of decoder model. */
    const char *attn_qkv_output_name;               /*!< A point which represents output name of the attention qkv part of decoder model. */

    int beam_size;                                  /*!< Beam search size. */
    int max_candidate;                              /*!< The max candidate for beam search. */

    int sample_len;                                 /*!< The max length of text for every audio segment. */
    int max_initial_timestamp_index;                /*!< The max initial index for timestamp filter. */

    int layer_num;                                  /*!< The layer number of transformer. */

    int n_vocab;                                    /*!< The vocab number. */
    int n_text_ctx;                                 /*!< The max text number for kv cache. */
    int n_text_state;                               /*!< The text state number. */
    int n_text_head;                                /*!< The head number of attention. */

    float no_speech_threshold;                      /*!< The threshold of no speech.*/
    const char *language;                           /*!< The language of input audio. */

} ea_whisper_decoder_params_t;

/*
 * The structure to represent the vocab.
 */
typedef struct ea_whisper_vocab_s {
    char tokens[EA_WHISPER_TOKENS_MAX_LEN];          /*!< The text content for every vocab. */
} ea_whisper_vocab_t;

typedef struct ea_whisper_decoder_s ea_whisper_decoder_t;
typedef struct ea_whisper_encoder_s ea_whisper_encoder_t;

/*
 * The structure to represent whisper context.
 */
typedef struct ea_whisper_ctx_s {
    ea_whisper_encoder_t *encoder;     /*!< A pointer which represents encoder model. */
    ea_whisper_decoder_t *decoder;     /*!< A pointer which represents decoder model. */

    int n_len;                      /*!< Audio length with 30s padding. */
    int n_len_org;                  /*!< The real length of audio. */

    float *log_mel_data;            /*!< A pointer which represents audio log mel data. */
    float *mel_filter_data;         /*!< A pointer which represents log mel filter data. */
    float *hanning_data;            /*!< A pointer which represents hanning window data. */
    int n_mel;                      /*!< The number of log mel. */
    float *cos_values;              /*!< A pointer which represents the cos values for hanning windows. */
    float *sin_values;              /*!< A pointer which represents the sin value for hanning windows. */
    ea_whisper_vocab_t *vocab;         /*!< A pointer which represents the vocab. */
} ea_whisper_ctx_t;

/*
 * The structure to represent the parameters of whisper.
 */
typedef struct ea_whisper_params_s {
    const char *mel_filter_path;              /*!< A pointer which represents the path of mel filer file. */
    int n_mel;                                /*!< The number of log mel. */
    ea_whisper_encoder_params_t encoder_params;  /*!< The parameters of encoder model. */
    ea_whisper_decoder_params_t decoder_params;  /*!< The parameters of decoder mdoel. */
    const char *vocab_path;                   /*!< A pointer which represents the path of vocab file. */
} ea_whisper_params_t;

/*! @} */ // End of eazyai-inf-helper

/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function of whisper model.
 *
 * @param params The structure to represents the whisper init params.
 *
 * @return ea_whisper_ctx_t * A pointer of the structure which holds the whisper context.
 */
AMBA_API ea_whisper_ctx_t *ea_whisper_init(ea_whisper_params_t *params);

/*!
 * The inference function of whisper model.
 *
 * @param ctx A pointer to represents the whisper context.
 * @param pcm_len The length of audio data.
 * @param pcm A pointer to represent audio data as input.
 * @param text_len The max length of text.
 * @param text A pointer to hold text as output.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_whisper_inf(ea_whisper_ctx_t *ctx, int pcm_len, float *pcm,
    int text_len, char *text);

/*!
 * The recovery function of whisper model.
 *
 * @param ctx A pointer to represents the whisper model.
 *
 */
AMBA_API void ea_whisper_deinit(ea_whisper_ctx_t *ctx);

/*! @} */ // End of eazyai-inf-details

#ifdef __cplusplus
}
#endif
#endif
