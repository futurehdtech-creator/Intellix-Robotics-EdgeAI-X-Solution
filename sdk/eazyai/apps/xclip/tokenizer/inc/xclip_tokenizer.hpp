/*******************************************************************************
 * xclip_tokenizer.h
 *
 * History:
 *  2025/03/11  - [Ying-Jie Xue] created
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

#ifndef __XCLIP_TOKENIZER_H_
#define __XCLIP_TOKENIZER_H_

#include "tokenizers_cpp.h"
using tokenizers::Tokenizer;

typedef struct xclip_tokenizer_params_s {
	uint8_t enable_adaptive_truncation;	/*!< Tokenizer adaptive truncation flag. If this flag is set to a non-zero value, when the input token
											length exceeds the actual length of the model input, the excess token portion will be automatically
											discarded. Default is 0, exceeding the required length will result in an error and exit the program. */
	uint8_t enable_custom_padding;		/*!< Fill the tokenizer with a custom ID flag. If this flag is set to a non-zero value,
											when the the input token length is less than the model input actual length, it will be
											automatically padded with ::padding_id at the end. Default is 0, automatically filled with 0.*/
	uint16_t padding_id;				/*!< Customize tokenizer padding ID to take effect when ::enable_custom_padding is enabled.*/
	char *token_cls;					/*!< Token classification string at the beginning of the sentence. */
	char *token_sep;					/*!< Token separator string at the end of the sentence. */
	uint32_t in_token_maxlen;			/*!< Maximum input token length. */
	uint32_t batch;						/*!< The number of the in_text array. The default value is 1. */
	uint32_t pitch;						/*!< The out_token_id actual memory size in bytes of each W. If the @params batch is greater than 1,
											this parameter value needs to be set. The default value is 1.*/
} xclip_tokenizer_params_t;

std::unique_ptr<Tokenizer> init_xclip_tokenizer(xclip_tokenizer_params_t *xclip_tokenizer, char *tokenizer_path_path);
int encode_xclip_tokenizer(std::unique_ptr<Tokenizer> &hf_tokenizer, xclip_tokenizer_params_t *xclip_tokenizer, const char **in_text, uint16_t *out_token_id);

#endif
