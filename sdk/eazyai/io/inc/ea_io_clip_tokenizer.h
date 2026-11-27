/*******************************************************************************
 * ea_io_clip_tokenizer.h
 *
 * History:
 *  2023/11/02  - [Junshuai ZHU] created
 *  2024/07/03  - [Yang Cao] modified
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

#ifndef _EA_CLIP_TOKENIZER_H_
#define _EA_CLIP_TOKENIZER_H_

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

/*!
 * The structure to represents the CLIP Tokenizer encoder info.
 */
typedef struct ea_io_clip_token_id_s {
	char *token;		/*!< The root words in the CLIP model root table. */
	int token_id;		/*!< The token_id of root word, a root word corresponds to a token_id. */
} ea_io_clip_token_id_t;

typedef struct ea_io_clip_bpe_s {
	uint8_t enable_adaptive_truncation;	/*!< Tokenizer adaptive truncation flag. */
										/*!< If this flag is set to a non-zero value, when the input token length exceeds the
											actual length of the model input, the excess token portion will be automatically
											discarded. Default is 0, exceeding the required length will result in an error
											and exit the program. */
	uint8_t enable_custom_padding;		/*!< Fill the tokenizer with a custom ID flag. */
										/*!< If this flag is set to a non-zero value, when the the input token length is less
											than the model input actual length, it will be automatically padded with ::padding_id
											at the end. Default is 0, automatically filled with 0.*/
	uint16_t padding_id;				/*!< Customize tokenizer padding ID to take effect when ::enable_custom_padding is enabled.*/
	uint16_t count;						/*!< Number of word libraries. */
	ea_io_clip_token_id_t *bpe;			/*!< The structure to represents Byte Pair Encoding of CLIP tokenizer. */
} ea_io_clip_bpe_t;

/*! @} */ // End of eazyai-io-helper

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * The text encoding function of CLIP which converts the text contents into clip text network tokens.
 *
 * @param bpe The structure to represents Byte Pair Encoding of CLIP tokenizer. It is a <vocab, id>, a root word corresponds to a token_id.
 * @param in_token_maxlen The maximum token size supported by the CLIP text network.
 * @param in_text A pointer to represents the CLIP text input sequence.
 * @param out_token_id A buffer is used to store the token id corresponding to the in_text for CLIP text encoder network.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_clip_tokenizer(ea_io_clip_bpe_t *bpe, uint32_t in_token_maxlen, const char *in_text, uint16_t *out_token_id);

/*!
 * The text encoding batch function of CLIP which converts the text contents into clip text network tokens.
 *
 * @param bpe The structure to represents Byte Pair Encoding of CLIP tokenizer. It is a <vocab, id>, a root word corresponds to a token_id.
 * @param in_token_maxlen The maximum token size supported by the CLIP text network.
 * @param in_text A pointer to represents the CLIP text input sequence array.
 * @param batch The number of the in_text array.
 * @param out_token_id A buffer is used to store the token id corresponding to the in_text for CLIP text encoder network.
 * @param pitch The out_token_id actual memory size in bytes of each W.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_clip_tokenizer_batch(ea_io_clip_bpe_t *bpe, uint32_t in_token_maxlen,
		const char **in_text, int batch, uint16_t *out_token_id, int pitch);

/*! @} */ // End of eazyai-io-details

#ifdef __cplusplus
}
#endif

#endif
