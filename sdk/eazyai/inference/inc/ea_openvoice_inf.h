/*******************************************************************************
 * ea_openvoice_inf.h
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

#ifndef __EA_OPENVOICE_H
#define __EA_OPENVOICE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <eazyai.h>

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

#define EA_OPENVOICE_MAX_STR_LEN 512                    /*!< The max length of string. */
#define EA_OPENVOICE_TTS_MODEL0_INPUT_NUM 4             /*!< TTS model0 input port number. */
#define EA_OPENVOICE_TTS_MODEL0_OUTPUT_NUM 3            /*!< TTS model0 output port number. */
#define EA_OPENVOICE_TTS_MODEL1_INPUT_NUM 10            /*!< TTS model1 input port number. */

/*!
 * Tensor message which represents a network port.
 */
typedef struct ea_openvoice_port_msg_s {
    char *name;                     /*!< tensor name which represents a network port. */
    ea_data_type_t dtype;           /*!< the data type of a tensor. */
    ea_data_format_t data_format;   /*!< data format of a tensor */
    size_t shape[EA_DIM];           /*!< shape of a tensor, order of arrangement: NCHW */
    size_t pitch;                   /*!< byte step of a row */
} ea_openvoice_port_msg_t;

/*!
 * The structure to represent the parameters of openvoice tts model.
 */
typedef struct ea_openvoice_tts_params_s {
    const char *model0_path;  /*!< The path of model0 cavalry binary. */
    const char *model1_path;  /*!< The path of model1 cavalry binary. */
    const char *model0_input_name[EA_OPENVOICE_TTS_MODEL0_INPUT_NUM];                 /*!< A pointer which represents the input name of model0. */
    const char *model0_output_name[EA_OPENVOICE_TTS_MODEL0_OUTPUT_NUM];                 /*!< A pointer which represents the output name of model0. */
    const char *model1_input_name[EA_OPENVOICE_TTS_MODEL1_INPUT_NUM];                 /*!< A pointer which represents the input name of model1. */
    const char *model1_output_name;                 /*!< A pointer which represents the output name of model1. */
    int log_level;            /*!< Log level. */
} ea_openvoice_tts_params_t;

typedef struct ea_openvoice_tts_s ea_openvoice_tts_t;

/*
 * The structure to represent openvoice tts context.
 */
typedef struct ea_openvoice_tts_ctx_s {
    ea_openvoice_tts_t *tts;       /*!< A pointer which represents OpenVoice TTS network. */
    ea_openvoice_port_msg_t input_info[EA_OPENVOICE_TTS_MODEL0_INPUT_NUM];    /*!< The input info for OpenVoice TTS. */
    ea_openvoice_port_msg_t output_info;   /*!< The output info for OpenVoice TTS. */
} ea_openvoice_tts_ctx_t;

/*! @} */ // End of eazyai-inf-helper

/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function of OpenVoice TTS model.
 *
 * @param params The structure to represents initialization parameters of OpenVoice TTS.
 *
 * @return ea_openvoice_ctx_t * A pointer of the structure which holds the OpenVoice TTS context.
 */
AMBA_API ea_openvoice_tts_ctx_t *ea_openvoice_tts_init(ea_openvoice_tts_params_t *params);

/*!
 * The inference function of OpenVoice TTS model.
 *
 * @param ctx A pointer to represents the OpenVoice TTS context.
 * @param tokens A pointer to represents the token ID of text as input.
 * @param mask A pointer to represents the mask of input tokens.
 * @param valid_len The valid length of input tokens.
 * @param embed A pointer to represent the embedding value of speaker ID.
 * @param randn A pointer to hold randn value as input.
 * @param audio A pointer to hold output audio data.
 * @param audio_len A pointer to hold the length of output audio data.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_openvoice_tts_inf(ea_openvoice_tts_ctx_t *ctx, ea_tensor_t *tokens, ea_tensor_t *mask, int valid_len,
        ea_tensor_t *embed, ea_tensor_t *randn, ea_tensor_t *audio, uint32_t *audio_len);
/*!
 * The recovery function of OpenVoice TTS model.
 *
 * @param ctx A pointer to represents the context of OpenVoice TTS model.
 *
 */
AMBA_API void ea_openvoice_tts_deinit(ea_openvoice_tts_ctx_t *ctx);

/*! @} */ // End of eazyai-inf-details

#ifdef __cplusplus
}
#endif
#endif

