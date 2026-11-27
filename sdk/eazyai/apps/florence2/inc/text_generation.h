/*******************************************************************************
 * text_generation.h
 *
 * History:
 *  2025/02/25 - [Du You] created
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

#ifndef TEXT_GENERATION_H
#define TEXT_GENERATION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TEXT_GENERATION_ENTRY_CAVALRY_BINARY_FILE_NAME_KEYWORDS                   "cavalry,entry"
#define TEXT_GENERATION_HEAD_CAVALRY_BINARY_FILE_NAME_KEYWORDS                    "cavalry,head"
#define TEXT_GENERATION_IMAGE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS           "cavalry,image_encoder"
#define TEXT_GENERATION_LANGUAGE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS        "cavalry,language_encoder"

#define TEXT_GENERATION_ENCODER_TOKEN_EMBEDDING_FILE_NAME_KEYWORDS                "encoder_token_embedding"
#define TEXT_GENERATION_DECODER_TOKEN_EMBEDDING_FILE_NAME_KEYWORDS                "decoder_token_embedding"
#define TEXT_GENERATION_ENCODER_POSITION_EMBEDDING_FILE_NAME_KEYWORDS             "encoder_position_embedding"
#define TEXT_GENERATION_DECODER_POSITION_EMBEDDING_FILE_NAME_KEYWORDS             "decoder_position_embedding"

#define TEXT_GENERATION_ENTRY_INPUT_NAME_INPUT_EMBEDS                             "input_embeds"
#define TEXT_GENERATION_ENTRY_INPUT_NAME_POSITION_EMBEDS                          "position_embeds"
#define TEXT_GENERATION_ENTRY_INPUT_NAME_HIDDEN_STATES_OUT                        "hidden_states_output"
#define TEXT_GENERATION_HEAD_INPUT_NAME_HIDDEN_STATES                             "hidden_states"
#define TEXT_GENERATION_ENCODER_INPUT_NAME_INPUT_EMBEDS                           "input_embeds"
#define TEXT_GENERATION_ENCODER_INPUT_NAME_POSITION_EMBEDS                        "position_embeds"
#define TEXT_GENERATION_ENCODER_INPUT_NAME_ATTENTION_MASK                         "attention_mask"
#define TEXT_GENERATION_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_KEY_STATES       "cross_attention_past_key_states_output"
#define TEXT_GENERATION_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_KEY_SCALES       "cross_attention_past_key_scales_output"
#define TEXT_GENERATION_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_VALUE_STATES     "cross_attention_past_value_states_output"
#define TEXT_GENERATION_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_VALUE_SCALES     "cross_attention_past_value_scales_output"

#define TEXT_GENERATION_PLACEHOLDER_IMAGE                   "<image>"
#define TEXT_GENERATION_PLACEHOLDER_AUDIO                   "<audio>"
#define TEXT_GENERATION_HEX_OF_FLOAT16_0                    0x0000
#define TEXT_GENERATION_HEX_OF_FLOAT16_MIN                  0xFBFF

typedef struct ea_tensor_s ea_tensor_t;
typedef void (*text_generation_lm_head_cb)(ea_tensor_t *hidden_states, void *arg);

// bitmap
enum {
	TEXT_GENERATION_MEDIA_TYPE_IMAGE = 0x00000001,
	TEXT_GENERATION_MEDIA_TYPE_AUDIO = 0x00000002,
};

typedef struct text_generation_params_s {
	const char *dir_cavalry_binary;
	const char *dir_tensor;
	const char *path_tokenizer_json;
	const char *token_bos;
	const char *token_eos;
} text_generation_params_t;

typedef struct text_generation_decoder_fill_input_s {
	const char *prompt;
	ea_tensor_t **embeds_group;
	size_t position_begin;
	text_generation_lm_head_cb additional_lm_head_cb;
	void *arg;
	size_t max_new_tokens;
	int start_generation;
} text_generation_decoder_fill_input_t;

typedef struct text_generation_decoder_fill_output_s {
	int next_token_is_eos;
} text_generation_decoder_fill_output_t;

typedef struct text_generation_encoder_fill_params_s {
	const char *prompt;
	unsigned int media_update_bitmap;
	int max_new_tokens;
} text_generation_encoder_fill_params_t;

typedef struct text_generation_s text_generation_t;

text_generation_t *text_generation_new(const text_generation_params_t *params);

void text_generation_free(text_generation_t *text_generation);

ea_tensor_t *text_generation_image_tensor(text_generation_t *text_generation);

int text_generation_decoder_fill(text_generation_t *text_generation,
	const text_generation_decoder_fill_input_t *input,
	text_generation_decoder_fill_output_t *output);

int text_generation_encoder_fill(text_generation_t *text_generation, const text_generation_encoder_fill_params_t *params);

const char *text_generation_decoder_text_output(text_generation_t *text_generation);

size_t text_generation_decoder_current_position(text_generation_t *text_generation);

size_t text_generation_decoder_max_num_positions(text_generation_t *text_generation);

typedef struct text_generation_performance_s {
	unsigned long load_time_us;
	unsigned long image_encoder_time_us;
	unsigned long prefill_time_us;
	unsigned long decode_time_us;
	int prefill_token_num;
	int decode_token_num;
} text_generation_performance_t;

const text_generation_performance_t *text_generation_performance(text_generation_t *text_generation);

#ifdef __cplusplus
}
#endif

#endif
