/*******************************************************************************
 * decoder_layers.h
 *
 * History:
 *  2024/07/11 - [Du You] created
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

#ifndef DECODER_LAYERS_H
#define DECODER_LAYERS_H

#ifdef __cplusplus
extern "C" {
#endif

#define DECODER_LAYERS_CAVALRY_BINARY_FILE_NAME_KEYWORDS   "cavalry,layer"

// #define DECODER_LAYERS_INPUT_NAME_HIDDEN_STATES         "hidden_states"
// #define DECODER_LAYERS_INPUT_NAME_ATTENTION_MASK        "self_attn_attention_mask"
// #define DECODER_LAYERS_INPUT_NAME_ROTARY_COS            "self_attn_rotary_cos"
// #define DECODER_LAYERS_INPUT_NAME_ROTARY_SIN            "self_attn_rotary_sin"
// #define DECODER_LAYERS_INPUT_NAME_PAST_KEY_STATES       "self_attn_past_key_states"
// #define DECODER_LAYERS_INPUT_NAME_PAST_KEY_SCALES       "self_attn_past_key_scales"
// #define DECODER_LAYERS_INPUT_NAME_PAST_VALUE_STATES     "self_attn_past_value_states"
// #define DECODER_LAYERS_INPUT_NAME_PAST_VALUE_SCALES     "self_attn_past_value_scales"
// #define DECODER_LAYERS_OUTPUT_NAME_HIDDEN_STATES_OUT    "hidden_states_out"
// #define DECODER_LAYERS_OUTPUT_NAME_KEY_STATES           "self_attn_key_states"
// #define DECODER_LAYERS_OUTPUT_NAME_VALUE_STATES         "self_attn_value_states"
// #define DECODER_LAYERS_OUTPUT_NAME_KEY_SCALES           "self_attn_key_scales"

#define DECODER_LAYERS_INPUT_NAME_HIDDEN_STATES         "hidden_states"
#define DECODER_LAYERS_INPUT_NAME_ATTENTION_MASK        "attention_mask"
#define DECODER_LAYERS_INPUT_NAME_ROTARY_COS            "rotary_cos"
#define DECODER_LAYERS_INPUT_NAME_ROTARY_SIN            "rotary_sin"
#define DECODER_LAYERS_INPUT_NAME_PAST_KEY_STATES       "past_key_states"
#define DECODER_LAYERS_INPUT_NAME_PAST_KEY_SCALES       "past_key_scales"
#define DECODER_LAYERS_INPUT_NAME_PAST_VALUE_STATES     "past_value_states"
#define DECODER_LAYERS_INPUT_NAME_PAST_VALUE_SCALES     "past_value_scales"
#define DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_MASK                  "cross_attention_mask"
#define DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_KEY_STATES       "cross_attention_past_key_states"
#define DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_KEY_SCALES       "cross_attention_past_key_scales"
#define DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_VALUE_STATES     "cross_attention_past_value_states"
#define DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_VALUE_SCALES     "cross_attention_past_value_scales"
#define DECODER_LAYERS_OUTPUT_NAME_HIDDEN_STATES_OUT    "hidden_states_output"
#define DECODER_LAYERS_OUTPUT_NAME_KEY_STATES           "key_states_output"
#define DECODER_LAYERS_OUTPUT_NAME_VALUE_STATES         "value_states_output"
#define DECODER_LAYERS_OUTPUT_NAME_KEY_SCALES           "key_scales_output"
#define DECODER_LAYERS_OUTPUT_NAME_VALUE_SCALES         "value_scales_output"

typedef struct ea_tensor_s ea_tensor_t;

typedef struct decoder_layers_params_s {
	const char *dir_cavalry_binary;
	const char *dir_tensor;
} decoder_layers_params_t;

typedef struct decoder_layers_cross_attention_inputs_s {
	ea_tensor_t *cross_attention_mask;
	ea_tensor_t *cross_attention_past_key_states;
	ea_tensor_t *cross_attention_past_key_scales;
	ea_tensor_t *cross_attention_past_value_states;
	ea_tensor_t *cross_attention_past_value_scales;
} decoder_layers_cross_attention_inputs_t;

typedef struct decoder_layers_s decoder_layers_t;

decoder_layers_t *decoder_layers_new(const decoder_layers_params_t *params);

void decoder_layers_free(decoder_layers_t *decoder_layers);

int decoder_layers_forward(decoder_layers_t *decoder_layers, size_t position_begin, size_t seq_len,
	ea_tensor_t *hidden_states_in_out);

size_t decoder_layer_max_position_embeddings(decoder_layers_t *decoder_layers);

size_t decoder_layer_max_seq_len(decoder_layers_t *decoder_layers, size_t position_begin, size_t seq_len);

const decoder_layers_cross_attention_inputs_t *decoder_layer_cross_attention_inputs(decoder_layers_t *decoder_layers);

#ifdef __cplusplus
}
#endif

#endif
