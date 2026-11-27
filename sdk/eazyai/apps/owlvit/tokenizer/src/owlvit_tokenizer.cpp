/*******************************************************************************
 * owlvit_tokenizer.cpp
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

#include <iostream>
#include <string>
#include <vector>
#include <fstream>
#include <algorithm>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include "owlvit_tokenizer.hpp"
#include <eazyai.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static std::string load_string_from_file(const std::string& tokenizer_json_path)
{
	std::ifstream fs(tokenizer_json_path, std::ios::in | std::ios::binary);
	if (!fs.is_open()) {
		std::cerr << "Cannot open " << tokenizer_json_path << std::endl;
		exit(1);
	}

	std::string data;
	fs.seekg(0, std::ios::end);
	const size_t size = static_cast<size_t>(fs.tellg());
	fs.seekg(0, std::ios::beg);

	data.reserve(size);
	data.assign(std::istreambuf_iterator<char>(fs), std::istreambuf_iterator<char>());

	return data;
}

std::unique_ptr<Tokenizer> init_owlvit_tokenizer(char *tokenizer_path_path)
{
	std::unique_ptr<Tokenizer> hf_tokenizer = NULL;

	do {
		if (tokenizer_path_path == NULL) {
			EA_LOG_ERROR("tokenizer_path_path is NULL\n");
			exit(-1);
		}

		std::string jstr = load_string_from_file(tokenizer_path_path);

		hf_tokenizer = Tokenizer::FromBlobJSON(jstr);
		if (hf_tokenizer == NULL) {
			EA_LOG_ERROR("Failed to init tokenizer for OWLViT\n");
			exit(-1);;
		}
	} while(0);

	return hf_tokenizer;
}

int encode_owlvit_tokenizer(std::unique_ptr<Tokenizer> &hf_tokenizer, owlvit_tokenizer_params_t *owlvit_tokenizer,
							const char **in_text, uint16_t *out_token_id)
{
	int rval = 0;

	do {
		EA_R_ASSERT(owlvit_tokenizer != NULL);
		EA_R_ASSERT(in_text != NULL);
		EA_R_ASSERT(out_token_id != NULL);

		const size_t batch_size = owlvit_tokenizer->batch ? owlvit_tokenizer->batch : 1;
		const size_t pitch = owlvit_tokenizer->pitch ? owlvit_tokenizer->pitch : 1;
		const size_t max_len = owlvit_tokenizer->in_token_maxlen;

		std::vector<std::string> text_sets;
		text_sets.reserve(batch_size);

		std::vector<std::vector<int>> token_ids;
		token_ids.reserve(batch_size);

		for (size_t i = 0; i < batch_size; i++) {
			char full_prompt[2048];
			snprintf(full_prompt, sizeof(full_prompt), "%s%s%s",
					owlvit_tokenizer->token_cls, in_text[i], owlvit_tokenizer->token_sep);
			text_sets.emplace_back(full_prompt);
		}

		for (const auto& text : text_sets) {
			token_ids.push_back(hf_tokenizer->Encode(text));
		}

		for (size_t i = 0; i < token_ids.size(); i++) {
			auto& tokens = token_ids[i];

			if (tokens.size() > max_len) {
				if (owlvit_tokenizer->enable_adaptive_truncation) {
					printf("input prompt is too long, will truncate it to %ld length\n", max_len);
					tokens.resize(max_len);
					tokens[max_len - 1] = hf_tokenizer->Encode(owlvit_tokenizer->token_sep)[0];
				} else {
					printf("token_id index %ld ,bigger than %ld\n", i, max_len);
					rval = -1;
					break;
				}
			} else {
				tokens.resize(max_len, 0);
				if (owlvit_tokenizer->enable_custom_padding && owlvit_tokenizer->padding_id != 0) {
					auto it = std::find(tokens.begin(), tokens.end(), 0);
					if (it != tokens.end()) {
						std::fill(it, tokens.end(), owlvit_tokenizer->padding_id);
					}
				}
			}
		}
		EA_R_BREAK();

		for (size_t i = 0; i < batch_size; i++) {
			uint16_t* out_ptr = out_token_id + i * pitch / sizeof(uint16_t);
			const auto& tokens = token_ids[i];

			for (size_t j = 0; j < max_len; j++) {
				out_ptr[j] = static_cast<uint16_t>(tokens[j]);
			}
		}
	} while(0);

	return rval;
}
