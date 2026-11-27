/*******************************************************************************
 * owlvit_tokenizer.hpp
 *
 * History:
 *  2024/12/26  - [Ying-Jie Xue] created
 *  2025/06/25  - [Ying-Jie Xue] modified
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

#ifndef __OWLVIT_TOKENIZER_H_
#define __OWLVIT_TOKENIZER_H_

#include "tokenizers_cpp.h"
#include <cstdint>

using tokenizers::Tokenizer;

typedef struct owlvit_tokenizer_params_s {
	uint8_t enable_adaptive_truncation;	/*!< Enable adaptive truncation. When non-zero and input token length exceeds model input length,
											excess tokens are automatically discarded. Default: 0 (error on overflow). */
	uint8_t enable_custom_padding;		/*!< Enable custom padding. When non-zero and input token length is less than model input length,
											automatically pad with ::padding_id. Default: 0 (pad with 0). */
	uint16_t padding_id;				/*!< Custom padding ID used when ::enable_custom_padding is enabled. */
	char *token_cls;					/*!< Classification token string prepended to sentence. */
	char *token_sep;					/*!< Separator token string appended to sentence. */
	uint32_t in_token_maxlen;			/*!< Maximum input token length. */
	uint32_t batch;						/*!< Number of text inputs in in_text array. Default: 1. */
	uint32_t pitch;						/*!< Memory stride in bytes for each output token. Required when batch > 1. Default: 1. */
} owlvit_tokenizer_params_t;

std::unique_ptr<Tokenizer> init_owlvit_tokenizer(char *tokenizer_path_path);
int encode_owlvit_tokenizer(std::unique_ptr<Tokenizer> &hf_tokenizer, owlvit_tokenizer_params_t *owlvit_tokenizer,
		const char **in_text, uint16_t *out_token_id);

#endif
