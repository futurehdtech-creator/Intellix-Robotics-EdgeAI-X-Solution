/*******************************************************************************
 * eazyai_clip_tokenizer.cpp
 *
 * History:
 *  2024/01/02  - [Ying-Jie Xue] created
 *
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

#include <map>
#include <vector>
#include <string>
#include <iostream>
#include <regex>
#include "clip_tokenizer.hpp"


#define STRAT_INDEX_OF_TEXT      (49406)
#define END_INDEX_OF_TEXT        (49407)
#define END_OF_VOCBA_MARKER      "</w>"
#define VOCBA_SPLIT_SPACE        ' '

static bool contains_newline_char(std::string &str)
{
	return str.find_first_of("\r\n\t") != std::string::npos;
}

static void remove_special_chars(std::string &str) {
	size_t index = str.find_first_of("\r\n\t");

	while (index != std::string::npos) {
		str.erase(index, 1);
		index = str.find_first_of("\r\n\t");
	}
}

static std::vector<std::string> split_text_content(const std::string &str, char delim)
{
	std::string elem;
	std::vector<std::string> elems;

	do {
		auto lastPos = str.find_first_not_of(delim, 0);
		auto pos = str.find_first_of(delim, lastPos);

		while (pos != std::string::npos || lastPos != std::string::npos) {
			elem = str.substr(lastPos, pos - lastPos);
			if (contains_newline_char(elem)) {
				printf("\t[Notice]: The text content contains escape characters such as \\t\\n\\r, "
					"and tokenizer does not support escape character encoding. Escape characters will be filtered.");
				remove_special_chars(elem);
			}
			elems.push_back(elem);
			lastPos = str.find_first_not_of(delim, pos);
			pos = str.find_first_of(delim, lastPos);
		}
	} while (0);

	return elems;
}

static void tokenize(std::string &token, std::vector<int> &idx, std::map<std::string, int> &token_id)
{
	std::string word;
	int start = 0;
	int end = 0;
	std::regex pattern("\\d+(\\.\\d+)?");
	std::regex special_char_regex("[^a-zA-Z0-9 ]");

	do {

		idx.push_back(STRAT_INDEX_OF_TEXT);

		{
			std::vector<std::string> tokens = split_text_content(token, VOCBA_SPLIT_SPACE);

			for (auto t : tokens) {
				if (token_id.find(t + END_OF_VOCBA_MARKER) != token_id.end()) {
					idx.push_back(token_id[t + END_OF_VOCBA_MARKER]);
				} else {
					word = t;
					if (std::regex_search(word, special_char_regex)) {
						while (word != "") {
							end = word.length();
							if (token_id.find(word + END_OF_VOCBA_MARKER) != token_id.end()) {
								idx.push_back(token_id[word + END_OF_VOCBA_MARKER]);
								break;
							}
							while (start < end) {
								std::string part = word.substr(start, end);
								if (token_id.find(part + END_OF_VOCBA_MARKER) != token_id.end()) {
									idx.push_back(token_id[part + END_OF_VOCBA_MARKER]);
									word = word.substr(end, word.length());
									break;
								}
								end -= 1;
							}
						}
					} else {
						while (word != "") {
							end = word.length();
							if (token_id.find(word + END_OF_VOCBA_MARKER) != token_id.end()) {
								idx.push_back(token_id[word + END_OF_VOCBA_MARKER]);
								break;
							}
							while (start < end) {
								std::string part = word.substr(start, end);
								if (std::regex_match(part, pattern)) {
									if (token_id.find(part + END_OF_VOCBA_MARKER) != token_id.end()) {
										idx.push_back(token_id[part + END_OF_VOCBA_MARKER]);
										word = word.substr(end, word.length());
										break;
									}
								}
								if (token_id.find(part) != token_id.end()) {
									idx.push_back(token_id[part]);
									word = word.substr(end, word.length());
									break;
								}
								end -= 1;
							}
						}
					}
				}
			}
		}

		idx.push_back(END_INDEX_OF_TEXT);

	} while (0);
}

void encode_text(std::string &text, std::vector<int> &token, std::map<std::string, int> &token_id)
{
	do {
		token.clear();
	} while (0);

	return tokenize(text, token, token_id);
}
