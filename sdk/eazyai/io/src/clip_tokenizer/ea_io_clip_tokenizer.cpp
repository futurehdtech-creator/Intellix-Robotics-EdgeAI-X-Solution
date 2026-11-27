/*******************************************************************************
 * ea_io_clip_tokenizer.cpp
 *
 * History:
 *  2023/11/02  - [Junshuai ZHU] created
 *  2024/07/03  - [Yang Cao] modifed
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

#include <stdint.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <vector>
#include <string>
#include <iostream>
#include <cstring>
#include <algorithm>

#include <eazyai.h>
#include "ea_io_clip_tokenizer.h"
#include "clip_tokenizer.hpp"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static std::string remove_substr(std::string str, const std::string& to_remove)
{
	size_t start_pos = str.find(to_remove);

	while(start_pos != std::string::npos) {
		str.erase(start_pos, to_remove.length());
		start_pos = str.find(to_remove, start_pos);
	}

	return str;
}

static void decoder_tokenizer(std::map<std::string, int> &token_id, std::vector<int> &tokens_input, uint32_t in_token_maxlen, std::string &text)
{
	std::string to_remove = "</w>";
	std::string str;

	for (uint16_t i = 0; i < in_token_maxlen; i++) {
		for (const auto& pair : token_id) {
			if (pair.second == tokens_input[i]) {
				str = remove_substr(pair.first, to_remove);
				text = text + str + " ";
				break;
			}
		}
	}
}

int ea_io_clip_tokenizer(ea_io_clip_bpe_t *bpe, uint32_t in_token_maxlen, const char *in_text, uint16_t *out_token_id)
{
	int rval = 0, i = 0;
	std::string decoder_text;
	std::vector<std::vector<int>> tokens;
	std::vector<int> tokens_input;
	std::vector<std::string> texts;
	std::map<std::string, int> token_id;

	do {
		EA_R_ASSERT(bpe != NULL);
		EA_R_ASSERT(in_text != NULL);
		EA_R_ASSERT(out_token_id != NULL);
		EA_LOG_DEBUG("The token input length of the CLIP text encoder model is: %u\n", in_token_maxlen);

		for (i = 0; i < bpe->count; i++) {
			token_id.emplace(bpe->bpe[i].token, bpe->bpe[i].token_id);
		}
		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			EA_LOG_DEBUG("Vocab root encoding pairs: \n");
			for (auto itr = token_id.begin(); itr != token_id.end(); ++itr) {
				std::cout << "Key: " << itr->first << ", Value: " << itr->second;
			}
			std::cout << std::endl;
		}

		tokens_input = std::vector<int>(in_token_maxlen);
		std::string text(in_text);
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c){ return std::tolower(c); });
		texts.push_back(text);

		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			EA_LOG_DEBUG("The input text batch size: %ld, content:\n", texts.size());
			for (size_t i = 0; i < texts.size(); i++) {
				std::cout << texts[i] << " ";
			}
			std::cout << std::endl;
		}

		tokens.resize(texts.size());
		for (size_t i = 0; i < texts.size(); i++) {
			encode_text(texts[i], tokens[i], token_id);
		}

		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			EA_LOG_DEBUG("After encoding, the corresponding Token ID for the text is:\n");
			for (size_t i = 0; i < tokens.size(); i++) {
				for (size_t j = 0; j < tokens[i].size(); j++) {
					std::cout << tokens[i][j] << " ";
				}
				std::cout << std::endl;
			}
			std::cout << std::endl;
		}

		if (tokens.size() * in_token_maxlen > tokens_input.size()) {
			tokens_input.resize(tokens.size() * in_token_maxlen);
		}

		memset(tokens_input.data(), 0, tokens.size() * in_token_maxlen * sizeof(int));
		auto text_tokens_input_ptr = tokens_input.data();
		for (size_t i = 0; i < tokens.size(); i++) {
			if (tokens[i].size() > in_token_maxlen) {
				if (bpe->enable_adaptive_truncation) {
					memcpy(text_tokens_input_ptr + i * in_token_maxlen, tokens[i].data(), (in_token_maxlen - 1) * sizeof(int));
					*((text_tokens_input_ptr + ((i+1) * in_token_maxlen)) - 1) = 49407;
					EA_LOG_DEBUG("[WARNING] token_id index %ld ,bigger than %d\n", i, in_token_maxlen);
					decoder_tokenizer(token_id, tokens[i], in_token_maxlen, decoder_text);
					EA_LOG_DEBUG("Text retained after truncation: %s\n", decoder_text.c_str());
				} else {
					EA_LOG_ERROR("token_id index %ld ,bigger than %d\n", i, in_token_maxlen);
					rval = -1;
					break;
				}
			} else {
				memcpy(text_tokens_input_ptr + i * in_token_maxlen, tokens[i].data(), tokens[i].size() * sizeof(int));

				if (bpe->enable_custom_padding) {
					if (bpe->padding_id == 0) {
						continue;
					}
					for (uint32_t start = 0; start < tokens_input.size(); start += in_token_maxlen) {
						auto it = std::find(tokens_input.begin() + start, tokens_input.begin() + std::min(start + in_token_maxlen, (uint32_t)tokens_input.size()), 49407);
						if (it != tokens_input.begin() + std::min(start + in_token_maxlen, (uint32_t)tokens_input.size())) {
							std::fill(std::next(it), tokens_input.begin() + std::min(start + in_token_maxlen, (uint32_t)tokens_input.size()), (int)bpe->padding_id);
						}
					}

				}
			}
		}
		EA_R_BREAK();

		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			EA_LOG_DEBUG("After special processing, the corresponding token ID for the text is:\n");
			for (size_t i = 0; i < tokens_input.size(); i++) {
				if (tokens_input[i] > 0) {
					std::cout << tokens_input[i] << " ";
				}
			}
			std::cout << std::endl;
		}

		for (size_t i = 0; i < tokens_input.size(); ++i) {
			out_token_id[i] = (uint16_t)tokens_input[i];
		}

		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			EA_LOG_DEBUG("The final input tokenID for the network:\n");
			for (size_t i = 0; i < tokens_input.size(); i++) {
				std::cout << out_token_id[i] << " ";
			}
			std::cout << std::endl;
		}
	} while (0);

	return rval;
}

int ea_io_clip_tokenizer_batch(ea_io_clip_bpe_t *bpe, uint32_t in_token_maxlen,
			const char **in_text, int batch, uint16_t *out_token_id, int pitch)
{
	int rval = 0, i = 0;
	std::string decoder_text;
	std::vector<std::vector<int>> token_id;
	std::vector<int> token_id_sets;
	std::vector<std::string> text_sets;
	std::map<std::string, int> vocab_pairs;

	do {
		EA_R_ASSERT(bpe != NULL);
		EA_R_ASSERT(in_text != NULL);
		EA_R_ASSERT(out_token_id != NULL);

		for (i = 0; i < bpe->count; i++) {
			vocab_pairs.emplace(bpe->bpe[i].token, bpe->bpe[i].token_id);
		}

		token_id_sets = std::vector<int>(in_token_maxlen);
		for (int i = 0; i < (int)batch; i++) {
			std::string text(in_text[i]);
			std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c){ return std::tolower(c); });
			text_sets.push_back(text);
		}

		token_id.resize(text_sets.size());
		for (size_t i = 0; i < text_sets.size(); i++) {
			encode_text(text_sets[i], token_id[i], vocab_pairs);
		}

		if (token_id.size() * in_token_maxlen > token_id_sets.size()) {
			token_id_sets.resize(token_id.size() * in_token_maxlen);
		}

		memset(token_id_sets.data(), 0, token_id.size() * in_token_maxlen * sizeof(int));
		auto text_tokens_input_ptr = token_id_sets.data();
		for (size_t i = 0; i < token_id.size(); i++) {
			if (token_id[i].size() > in_token_maxlen) {
				if (bpe->enable_adaptive_truncation) {
					memcpy(text_tokens_input_ptr + i * in_token_maxlen, token_id[i].data(), (in_token_maxlen - 1) * sizeof(int));
					*((text_tokens_input_ptr + ((i+1) * in_token_maxlen)) - 1) = 49407;
					EA_LOG_DEBUG("[WARNING] token_id index %ld ,bigger than %d\n", i, in_token_maxlen);
					decoder_tokenizer(vocab_pairs, token_id[i], in_token_maxlen, decoder_text);
					EA_LOG_DEBUG("Text retained after truncation: %s\n", decoder_text.c_str());
				} else {
					EA_LOG_ERROR("token_id index %ld ,bigger than %d\n", i, in_token_maxlen);
					rval = -1;
					break;
				}
			} else {
				memcpy(text_tokens_input_ptr + i * in_token_maxlen, token_id[i].data(), token_id[i].size() * sizeof(int));

				if (bpe->enable_custom_padding) {
					if (bpe->padding_id == 0) {
						continue;
					}
					for (uint32_t start = 0; start < token_id_sets.size(); start += in_token_maxlen) {
						auto it = std::find(token_id_sets.begin() + start, token_id_sets.begin() + std::min(start + in_token_maxlen, (uint32_t)token_id_sets.size()), 49407);
						if (it != token_id_sets.begin() + std::min(start + in_token_maxlen, (uint32_t)token_id_sets.size())) {
							std::fill(std::next(it), token_id_sets.begin() + std::min(start + in_token_maxlen, (uint32_t)token_id_sets.size()), (int)bpe->padding_id);
						}
					}

				}
			}
		}

		EA_R_BREAK();

		std::vector<uint16_t> token_id_sets_uint16(token_id_sets.begin(), token_id_sets.end());
		auto token_id_sets_uint16_ptr = token_id_sets_uint16.data();
		for (int i = 0; i < batch; i++) {
			memcpy(out_token_id + i * pitch / sizeof(uint16_t), token_id_sets_uint16_ptr + i * in_token_maxlen, in_token_maxlen * sizeof(uint16_t));
		}
	} while (0);

	return rval;
}
