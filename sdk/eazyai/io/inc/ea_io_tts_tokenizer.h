/*******************************************************************************
 * ea_io_tts_tokenizer.h
 *
 * History:
 *  2025/03/04  - [Yang Cao] created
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

#ifndef __EA_IO_TTS_TOKENIZER_H
#define __EA_IO_TTS_TOKENIZER_H
#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

/*!
 * The structure to represent the parameters of TTS tokenizer.
 */
typedef struct ea_io_tts_tokenizer_params_s {
    const char *phoneme_path;      /*!< The path of phoneme file. */
    const char *dict_path;         /*!< The path of english dictionary. */
    const char *vocab_path;        /*!< The path of vacab file. */
    int log_level;                 /*!< Log level. */
} ea_io_tts_tokenizer_params_t;


typedef struct ea_io_tts_tokenizer_s ea_io_tts_tokenizer_t;

/*! @} */ // End of eazyai-io-helper

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * The initialization function of TTS tokenizer.
 *
 * @param params The structure to represents initialization parameters of TTS tokenizer.
 *
 * @return ea_io_tts_tokenizer_t * A pointer of the structure which holds TTS tokenizer.
 */
AMBA_API ea_io_tts_tokenizer_t *ea_io_tts_tokenizer_init(ea_io_tts_tokenizer_params_t *params);

/*!
 * The tokenizer function of TTS.
 *
 * @param tokenizer A pointer to represents the TTS tokenizer.
 * @param text A pointer to represents TTS tokenizer.
 * @param tokens_id A pointer to represents buffer to hold the token ID of input text.
 * @param max_num The max number of tokens holding in buffer.
 * @param valid_num The valid number of tokens.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_tts_tokenizer(ea_io_tts_tokenizer_t *tokenizer, const char *text, uint16_t *tokens_id, uint32_t max_num, uint32_t *valid_num);

/*!
 * The recovery function of TTS tokenizer.
 *
 * @param tokenizer A pointer to represents the TTS tokenizer.
 *
 */
AMBA_API void ea_io_tts_tokenizer_deinit(ea_io_tts_tokenizer_t *tokenizer);

/*! @} */ // End of eazyai-inf-details

#ifdef __cplusplus
}
#endif
#endif

