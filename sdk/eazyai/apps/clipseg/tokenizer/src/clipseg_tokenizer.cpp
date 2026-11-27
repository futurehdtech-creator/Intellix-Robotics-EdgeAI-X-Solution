/*******************************************************************************
 * clipseg_tokenizer.cpp
 *
 * History:
 *  2025/05/30  - [Ying-Jie Xue] created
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

#include <iostream>
#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include "clipseg_tokenizer.hpp"
#include <eazyai.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static std::string load_string_from_file(const std::string& tokenizer_json_path)
{
	std::ifstream fs(tokenizer_json_path, std::ios::in | std::ios::binary);
	if (fs.fail()) {
		std::cerr << "Cannot open " << tokenizer_json_path << std::endl;
		exit(1);
	}

	std::string data;
	fs.seekg(0, std::ios::end);
	size_t size = static_cast<size_t>(fs.tellg());
	fs.seekg(0, std::ios::beg);
	data.resize(size);
	fs.read(data.data(), size);

	return data;
}

std::unique_ptr<Tokenizer> init_clipseg_tokenizer(char *tokenizer_path_path)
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
			printf("error: failed to init tokenizer for CLIP\n");
			exit(-1);
		}
	} while(0);

	return hf_tokenizer;
}

int encode_clipseg_tokenizer(std::unique_ptr<Tokenizer> &hf_tokenizer, clipseg_tokenizer_t *clip_tokenizer, const char **in_text, uint16_t *out_token_id)
{
	int rval = 0;
	int last_nonzero_value = 0;
	char full_prompt[1024] = {0};
	std::vector<std::string> text_sets;
	std::vector<int> token_ids_sets;
	std::vector<std::vector<int>> token_ids;

	do {
		EA_R_ASSERT(clip_tokenizer != NULL);
		EA_R_ASSERT(in_text != NULL);
		EA_R_ASSERT(out_token_id != NULL);

		if (clip_tokenizer->batch == 0) {
			clip_tokenizer->batch = 1;
		}
		if (clip_tokenizer->pitch == 0) {
			clip_tokenizer->pitch = 1;
		}
		for (int i = 0; i < (int)clip_tokenizer->batch; i++) {
			if (clip_tokenizer->token_cls != nullptr || clip_tokenizer->token_sep != nullptr) {
				snprintf(full_prompt, sizeof(full_prompt), "%s%s%s", clip_tokenizer->token_cls, in_text[i], clip_tokenizer->token_sep);
			} else {
				snprintf(full_prompt, sizeof(full_prompt), "%s", in_text[i]);
			}
			std::string text = std::string(full_prompt);
			text_sets.push_back(text);
		}
		token_ids.resize(text_sets.size());
		for (size_t i = 0; i < text_sets.size(); i++) {
			token_ids[i] = hf_tokenizer->Encode(text_sets[i]);
		}

#if 0
	printf("[Notice] pre token_ids: \n");
	for (size_t i = 0; i < token_ids.size(); i++) {
		for (auto ids = token_ids[i].begin(); ids != token_ids[i].end(); ++ids) {
			std::cout << *ids << " ";
		}
		std::cout << std::endl;
	}
#endif

		if (token_ids.size() * clip_tokenizer->in_token_maxlen > token_ids_sets.size()) {
			token_ids_sets.resize(token_ids.size() * clip_tokenizer->in_token_maxlen);
		}
		memset(token_ids_sets.data(), 0, token_ids.size() * clip_tokenizer->in_token_maxlen * sizeof(int));
		auto token_ids_sets_input_ptr = token_ids_sets.data();
		for (size_t i = 0; i < token_ids.size(); i++) {
			if (token_ids[i].size() > clip_tokenizer->in_token_maxlen) {
				if (clip_tokenizer->enable_adaptive_truncation) {
					printf("input prompt is too long, will truncate it to %d length\n", clip_tokenizer->in_token_maxlen);
					token_ids[i].resize(clip_tokenizer->in_token_maxlen);
					token_ids[i][clip_tokenizer->in_token_maxlen - 1] = hf_tokenizer->Encode(clip_tokenizer->token_sep)[0];
				} else {
					printf("token_id index %ld ,bigger than %d\n", i, clip_tokenizer->in_token_maxlen);
					rval = -1;
					break;
				}
			} else {
				token_ids[i].resize(clip_tokenizer->in_token_maxlen);
				if (clip_tokenizer->enable_custom_padding) {
					for (uint32_t start = 0; start < token_ids[i].size(); start += clip_tokenizer->in_token_maxlen) {
						auto it = std::find(token_ids[i].begin() + start, token_ids[i].begin() + std::min(start + clip_tokenizer->in_token_maxlen, (uint32_t)token_ids[i].size()), last_nonzero_value);
						if (it != token_ids[i].begin() + std::min(start + clip_tokenizer->in_token_maxlen, (uint32_t)token_ids[i].size())) {
							std::fill(std::next(it), token_ids[i].begin() + std::min(start + clip_tokenizer->in_token_maxlen, (uint32_t)token_ids[i].size()), (int)clip_tokenizer->padding_id);
						}
					}
				}
			}
			memcpy(token_ids_sets_input_ptr + i * clip_tokenizer->in_token_maxlen, token_ids[i].data(), clip_tokenizer->in_token_maxlen * sizeof(int));
		}
		EA_R_BREAK();

		std::vector<uint16_t> token_ids_sets_uint16(token_ids_sets.begin(), token_ids_sets.end());
		auto token_ids_sets_uint16_ptr = token_ids_sets_uint16.data();
		for (int i = 0; i < (int)clip_tokenizer->batch; i++) {
			memcpy(out_token_id + i * clip_tokenizer->pitch / sizeof(uint16_t), token_ids_sets_uint16_ptr + i * clip_tokenizer->in_token_maxlen, clip_tokenizer->in_token_maxlen * sizeof(uint16_t));
		}

#if 0
		printf("[Notice] after token_ids: \n");
		for (size_t i = 0; i < token_ids.size(); i++) {
			for (auto ids = token_ids[i].begin(); ids != token_ids[i].end(); ++ids) {
				std::cout << *ids << " ";
			}
			std::cout << std::endl;
		}

		printf("[Notice] token ids sets: \n");
		for (size_t i = 0; i < token_ids_sets_uint16.size(); i++) {
			std::cout << token_ids_sets_uint16[i] << " ";
			if ((i+1) % clip_tokenizer->in_token_maxlen == 0) {
				std::cout << std::endl;
			}
		}
		std::cout << std::endl;
#endif
	} while(0);

	return rval;
}
