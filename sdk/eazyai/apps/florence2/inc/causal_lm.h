/*******************************************************************************
 * causal_lm.h
 *
 * History:
 *  2024/07/16 - [Du You] created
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

#ifndef CAUSAL_LM_H
#define CAUSAL_LM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CAUSAL_LM_ENTRY_CAVALRY_BINARY_FILE_NAME_KEYWORDS                   "cavalry,entry"
#define CAUSAL_LM_HEAD_CAVALRY_BINARY_FILE_NAME_KEYWORDS                    "cavalry,head"
#define CAUSAL_LM_IMAGE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS           "cavalry,image_encoder"
#define CAUSAL_LM_LANGUAGE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS        "cavalry,language_encoder"

#define CAUSAL_LM_ENCODER_TOKEN_EMBEDDING_FILE_NAME_KEYWORDS                "encoder_token_embedding"
#define CAUSAL_LM_DECODER_TOKEN_EMBEDDING_FILE_NAME_KEYWORDS                "decoder_token_embedding"
#define CAUSAL_LM_ENCODER_POSITION_EMBEDDING_FILE_NAME_KEYWORDS             "encoder_position_embedding"
#define CAUSAL_LM_DECODER_POSITION_EMBEDDING_FILE_NAME_KEYWORDS             "decoder_position_embedding"

#define CAUSAL_LM_ENTRY_INPUT_NAME_INPUT_EMBEDS                             "input_embeds"
#define CAUSAL_LM_ENTRY_INPUT_NAME_POSITION_EMBEDS                          "position_embeds"
#define CAUSAL_LM_ENTRY_INPUT_NAME_HIDDEN_STATES_OUT                        "hidden_states_output"
#define CAUSAL_LM_HEAD_INPUT_NAME_HIDDEN_STATES                             "hidden_states"
#define CAUSAL_LM_ENCODER_INPUT_NAME_INPUT_EMBEDS                           "input_embeds"
#define CAUSAL_LM_ENCODER_INPUT_NAME_POSITION_EMBEDS                        "position_embeds"
#define CAUSAL_LM_ENCODER_INPUT_NAME_ATTENTION_MASK                         "attention_mask"
#define CAUSAL_LM_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_KEY_STATES       "cross_attention_past_key_states_output"
#define CAUSAL_LM_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_KEY_SCALES       "cross_attention_past_key_scales_output"
#define CAUSAL_LM_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_VALUE_STATES     "cross_attention_past_value_states_output"
#define CAUSAL_LM_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_VALUE_SCALES     "cross_attention_past_value_scales_output"

#define CAUSAL_LM_CHAT_PLACEHOLDER_IMAGE                   "<image>"
#define CAUSAL_LM_CHAT_PLACEHOLDER_PROMPT                  "{prompt}"
#define CAUSAL_LM_DECODER_TOKEN_EOS                        "<|endoftext|>"
#define CAUSAL_LM_ENCODER_TOKEN_BOS                        "<s>"
#define CAUSAL_LM_ENCODER_TOKEN_EOS                        "</s>"
#define CAUSAL_LM_HEX_OF_FLOAT16_0                         0x0000
#define CAUSAL_LM_HEX_OF_FLOAT16_MIN                       0xFBFF

typedef struct ea_tensor_s ea_tensor_t;

enum {
	CAUSAL_LM_INPUT_TYPE_IMAGE = 0x00000001,
	CAUSAL_LM_INPUT_TYPE_AUDIO = 0x00000002,
};

typedef struct causal_lm_params_s {
	const char *dir_cavalry_binary;
	const char *dir_tensor;
	const char *path_tokenizer_json;
	const char *static_context;
} causal_lm_params_t;

typedef struct causal_lm_s causal_lm_t;

causal_lm_t *causal_lm_new(const causal_lm_params_t *params);

void causal_lm_free(causal_lm_t *causal_lm);

const char *causal_lm_static_context(causal_lm_t *causal_lm);

int causal_lm_set_static_context(causal_lm_t *causal_lm, const char *text);

ea_tensor_t *causal_lm_image_tensor(causal_lm_t *causal_lm);

int causal_lm_generate_new(causal_lm_t *causal_lm, const char *prompt, uint32_t other_input_bitmap);

int causal_lm_generate_continue(causal_lm_t *causal_lm, const char *prompt, uint32_t other_input_bitmap);

const char *causal_lm_next_text(causal_lm_t *causal_lm);

typedef struct causal_lm_performance_s {
	unsigned long load_time_us;
	unsigned long image_encoder_time_us;
	unsigned long tokenize_time_us;
	unsigned long prefill_time_us;
	unsigned long decode_time_us;
	int prefill_token_num;
	int decode_token_num;
} causal_lm_performance_t;

const causal_lm_performance_t *causal_lm_performance(causal_lm_t *causal_lm);

#ifdef __cplusplus
}
#endif

#endif
