/*******************************************************************************
 * ea_io_tts_tokenizer.cpp
 *
 * History:
 *  2025/03/04  - [Yang Cao] created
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
#include <regex>
#include <vector>
#include <unordered_map>
#include <string>
#include <fstream>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <eazyai.h>
#include <eazyai_io.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

struct ea_io_tts_tokenizer_s {
    std::unordered_map<std::string, std::string> symbols;
    std::unordered_map<std::string, std::string> phones;
    std::unordered_map<std::string, std::vector<std::string>> dict;
    std::unordered_map<std::string, uint16_t> vocab;
};

static std::string re_replace(std::string &src,
        std::string re_text, std::string replace_text)
{
    std::regex re(re_text);
    std::string result;
    std::regex_replace(std::back_inserter(result), src.begin(),
            src.end(), re, replace_text);

    return result;
}

template<typename T> static bool contain_value(std::vector<T> &container, T value)
{
    unsigned int i;
    bool exist = false;
    for (i = 0; i < container.size(); i++) {
        if (container[i] == value) {
            exist = true;
            break;
        }
    }

    return exist;
}

static void split_string(std::string &src, std::vector<std::string> &dst, std::string delimeter)
{
    std::string::size_type start_pos = 0;
    std::string::size_type pos = 0;

    pos = src.find(delimeter, start_pos);
    if (pos == std::string::npos) {
        dst.push_back(src);
    } else {
        while (pos != std::string::npos) {
            dst.push_back(src.substr(start_pos, (pos - start_pos)));
            start_pos = pos + 1;
            pos = src.find(delimeter, start_pos);
        }
        if (start_pos < src.length()) {
            dst.push_back(src.substr(start_pos, src.length() - start_pos));
        }
    }
}

static void init_ipa_symbol(std::unordered_map<std::string, std::string> &symbol)
{
    symbol["a"] = "ə";
    symbol["ey"] = "eɪ";
    symbol["aa"] = "ɑ";
    symbol["ae"] = "æ";
    symbol["ah"] = "ə";
    symbol["ao"] = "ɔ";
    symbol["aw"] = "aʊ";
    symbol["ay"] = "aɪ";
    symbol["ch"] = "ʧ";
    symbol["dh"] = "ð";
    symbol["eh"] = "ɛ";
    symbol["er"] = "ər";
    symbol["hh"] = "h";
    symbol["ih"] = "ɪ";
    symbol["jh"] = "ʤ";
    symbol["ng"] = "ŋ";
    symbol["ow"] = "oʊ";
    symbol["oy"] = "ɔɪ";
    symbol["sh"] = "ʃ";
    symbol["th"] = "θ";
    symbol["uh"] = "ʊ";
    symbol["uw"] = "u";
    symbol["zh"] = "ʒ";
    symbol["iy"] = "i";
    symbol["y"] = "j";
}

static int calc_vowel(std::unordered_map<std::string, std::string> &phones, std::string &symbols)
{
    int num_vowel = 0;
    std::vector<std::string> word;
    std::string symbol;
    uint32_t i;

    symbol = re_replace(symbols, "[0-9]", "");
    split_string(symbol, word, " ");
    for (i = 0; i < word.size(); i++) {
        if (phones[word[i]] == "vowel") {
            if ((i > 0 && phones[word[i - 1]] != "vowel") || (i == 0)) {
                num_vowel += 1;
            } else {
                if (phones.find(word[i - 1] + " " + word[i]) != phones.end()) {
                    num_vowel += 1;
                }
            }
        }
    }

    return num_vowel;
}

static void find_stress(std::unordered_map<std::string, std::string> &phones, std::string &symbols, std::string &result)
{
    int num_vowel = 0;
    unsigned int i;
    int j;
    std::vector<std::string> word;
    std::vector<std::string> cluster;
    std::vector<std::string> stop_set;
    std::unordered_map<std::string, std::string> stress_mark;
    std::vector<std::string> new_word;
    std::string syms, mark, sym, pre_sym, pre_phone;
    char c;
    bool placed = false;
    bool hiatus = false;

    stress_mark["1"] = "ˈ";
    stress_mark["2"] = "ˌ";
    cluster.push_back("sp");
    cluster.push_back("st");
    cluster.push_back("sk");
    cluster.push_back("fr");
    cluster.push_back("fl");

    stop_set.push_back("nasal");
    stop_set.push_back("fricative");
    stop_set.push_back("vowel");
    num_vowel = calc_vowel(phones, symbols);

    if (num_vowel > 1) {
        split_string(symbols, word, " ");
        for (i = 0; i < word.size(); i++) {
            syms = word[i];
            c = syms[syms.length()-1];
            if (c == '1' || c == '2') {
                if (c == '1') {
                    mark = stress_mark["1"];
                } else {
                    mark = stress_mark["2"];
                }
                if (new_word.size() == 0) {
                    new_word.push_back(mark + re_replace(word[i], "[0-9]", ""));
                } else {
                    placed = false;
                    hiatus = false;
                    for (j = (int)new_word.size()-1; j >= 0; j--) {
                        sym = re_replace(new_word[j], "[0-9ˈˌ]", "");
                        pre_sym = re_replace(new_word[(j + 1) % new_word.size()], "[0-9ˈˌ]", "");
                        pre_phone = phones[pre_sym];

                        if (contain_value(stop_set, phones[sym]) || ((j < (int)new_word.size() -1) && pre_phone == "stop") ||
                                (sym == "er" || sym == "w" || sym == "j")) {
                            if (contain_value(cluster, sym+pre_sym)) {
                                new_word[j] = mark + new_word[j];
                            } else if (j < (int)new_word.size() - 1 && pre_phone != "vowel") {
                                new_word[j + 1] = mark + new_word[j + 1];
                            } else {
                                if (phones[sym] == "vowel") {
                                    hiatus = true;
                                    new_word.push_back(mark + re_replace(word[i], "[0-9ˈˌ]", ""));
                                } else {
                                    new_word[j] = mark + new_word[j];
                                }
                            }
                            placed = true;
                            break;
                        }
                    }
                    if (!placed) {
                        if (new_word.size() > 0) {
                            new_word[0] = mark + new_word[0];
                        }
                    }
                    if (!hiatus) {
                        new_word.push_back(re_replace(word[i], "[0-9]", ""));
                    }
                }
            } else {
                new_word.push_back(re_replace(word[i], "[0-9]", ""));
            }
        }
        for (i = 0; i < new_word.size() - 1; i++) {
            result += new_word[i] + " ";
        }
        result += new_word[new_word.size() - 1];
    } else {
        result = re_replace(symbols, "[0-9]", "");
    }
}

static void cmu_to_ipa(std::vector<std::vector<std::string>> &word, std::unordered_map<std::string, std::string> &phones,
        std::unordered_map<std::string, std::string> &symbols, std::vector<std::string> &ipa_list)
{
    unsigned int i, j, k;
    std::vector<std::vector<std::string>> result;

    std::string ipa_word = "";
    std::string stress_word;
    std::vector<std::string> sym_list;
    bool marked = false;
    std::string unmarked;
    std::string mark;

    std::vector<std::string> split_word;

    for (i = 0; i < word.size(); i++) {
        for (k = 0; k < word[i].size(); k++) {
            stress_word = "";
            ipa_word = "";
            find_stress(phones, word[i][k], stress_word);
            if (stress_word.find("__IGNORE__", 0) == 0) {
                ipa_word = re_replace(stress_word, "__IGNORE__", "");
                if (re_replace(ipa_word, "[0-9]*", "") != "") {
                    ipa_word += "*";
                }
            } else {
                split_string(stress_word, split_word, " ");
                for (j = 0; j < split_word.size(); j++) {
                    marked = false;
                    unmarked = split_word[j];
                    if (unmarked.find("ˈ", 0) == 0 ||
                            unmarked.find("ˌ") == 0) {
                        marked = true;
                        if (unmarked.find("ˈ", 0) == 0) {
                            mark = "ˈ";
                        } else {
                            mark = "ˌ";
                        }
                        unmarked = split_word[j].substr(mark.length(), split_word[j].length() - mark.length());
                    }
                    if (symbols.find(unmarked) != symbols.end()) {
                        if (marked) {
                            ipa_word += mark + symbols[unmarked];
                        } else {
                            ipa_word += symbols[unmarked];
                        }
                    } else {
                        ipa_word += split_word[j];
                    }
                }
                if (!split_word.empty()) {
                    split_word.clear();
                }
            }
            if (ipa_word.find("ˈər", 0) != 0) {
                ipa_word = re_replace(ipa_word, "ˈər", "əˈr");
            }
            if (ipa_word.find("ˈie", 0) != 0) {
                ipa_word = re_replace(ipa_word, "ˈie", "iˈe");
            }
            sym_list.push_back(ipa_word);
        }

        if (!sym_list.empty()){
            std::sort(sym_list.begin(), sym_list.end());
            result.push_back(sym_list);
            sym_list.clear();
        }
    }
    for (i = 0; i < result.size(); i++) {
        ipa_list.push_back(result[i][result[i].size()-1]);
    }
}

static void mark_dark_l(std::string &word)
{
    word = re_replace(word, R"(l([^aeiouæɑɔəɛɪʊ ]*(?: |$)))", "ɫ$1");
}

static void ipa_to_ipa2(std::string &word)
{
    word = re_replace(word, "r", "ɹ");
    word = re_replace(word, "ʤ", "dʒ");
    word = re_replace(word, "ʧ", "tʃ");
}

static int char_length(char ch)
{
    if ((ch & 0x80) == 0) return 1;
    if ((ch & 0xe0) == 0xc0) return 2;
    if ((ch & 0xf0) == 0xe0) return 3;
    if ((ch & 0xf8) == 0xf0) return 4;
    return -1;
}

static void decode_tokens(std::unordered_map<std::string, uint16_t> &vocab, std::string &text, std::vector<uint16_t> &tokens)
{
    unsigned int i;
    int j;
    uint16_t token;

    for (i = 0; i < text.length();) {
        j = char_length(text[i]);
        token = vocab[text.substr(i, j)];
        tokens.push_back(token);
        i = i + j;
    }
}

static void init_phones(std::unordered_map<std::string, std::string> &phones, const char *path)
{
    std::ifstream phones_file(path);
    std::string phones_txt;
    std::vector<std::string> line;

    while (getline(phones_file, phones_txt))
    {
        line.clear();
        split_string(phones_txt, line, ",");
        phones[line[0]] = line[1];
    }

    phones["er iy"] = "vowel";
    phones["iy ow"] = "vowel";
    phones["uw ow"] = "vowel";
    phones["iy ah"] = "vowel";
    phones["iy ey"] = "vowel";
    phones["uw eh"] = "vowel";
    phones["er eh"] = "vowel";
}

static void init_vocab(std::unordered_map<std::string, uint16_t> &vocab, const char *path)
{
    std::ifstream vocab_file(path);
    std::string vocab_txt;
    std::vector<std::string> line;

    while (getline(vocab_file, vocab_txt))
    {
        split_string(vocab_txt, line, "$");
        vocab[line[0]] = std::stoi(line[1], nullptr);
        if (!line.empty()) {
            line.clear();
        }
    }
}

static void init_dict(std::unordered_map<std::string, std::vector<std::string>> &dict, const char *file)
{
    std::ifstream dict_file(file);
    std::string dict_txt, k;
    std::vector<std::string> v, line;
    unsigned int i;

    while (getline(dict_file, dict_txt))
    {
        split_string(dict_txt, line, ",");
        k = line[0];
        k = re_replace(k, "^ +", "");
        k = re_replace(k, " +$", "");
        for (i = 1; i < line.size(); i++) {
            line[i]  = re_replace(line[i], "^ +", "");
            line[i]  = re_replace(line[i], " +$", "");
            v.push_back(line[i]);
        }
        dict[k] = v;
        line.clear();
        v.clear();
    }
}

static void text_replace_abbr(std::string &text)
{
    text = re_replace(text, R"( mrs\.)", " misess ");
    text = re_replace(text, R"( mr\.)", " mister ");
    text = re_replace(text, R"( dr\.)", " doctor ");
    text = re_replace(text, R"( st\.)", " saint ");
    text = re_replace(text, R"( co\.)", " company ");
    text = re_replace(text, R"( jr\.)", " junior ");
    text = re_replace(text, R"( gen\.)", " general ");
    text = re_replace(text, R"( drs\.)", " doctors ");
    text = re_replace(text, R"( rev\.)", " reverend ");
    text = re_replace(text, R"( lt\.)", " lieutenant ");
    text = re_replace(text, R"( hon\.)", " honorable ");
    text = re_replace(text, R"( sgt\.)", " sergeant ");
    text = re_replace(text, R"( capt\.)", " captain ");
    text = re_replace(text, R"( esq\.)", " esquire ");
    text = re_replace(text, R"( ltd\.)", " limited ");
    text = re_replace(text, R"( col\.)", " colonel ");
    text = re_replace(text, R"( ft\.)", " fort ");
}

const char *num0to19_en[] = {"zero", "one", "two", "three", "four",
    "five", "six", "seven", "eight", "nine", "ten", "eleven",
    "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen",
    "eighteen", "nineteen"};
const char *num20_en[] = {"twenty", "thirty", "forty", "fifty", "sixty",
    "seventy", "eighty", "ninety"};

static std::string number_to_english(long value)
{
    std::string word;

    if (value < 20) {
        word = num0to19_en[value];
        return word;
    }
    if (value < 100) {
        word = std::string(num20_en[value / 10 - 2]);
        if (value % 10 > 0) {
            word = word + " " + number_to_english(value % 10);
        }
        return word;
    }
    if (value < 1000) {
        word = std::string(num0to19_en[value / 100]) + " hundred";
        if (value % 100 > 0) {
            word = word + " " + number_to_english(value % 100);
        }
        return word;
    }
    if (value < 1000000) {
        word = number_to_english(value / 1000) + " thousand";
        if (value % 1000 > 0) {
            word = word + " " + number_to_english(value % 1000);
        }
        return word;
    }
    if (value < 1000000000) {
        word = number_to_english(value / 1000000) + " million";
        if (value % 1000000 > 0) {
            word = word + " " + number_to_english(value % 1000000);

        }
        return word;
    }
    if (value < 1000000000000) {
        word = number_to_english(value / 1000000000) + " billion";
        if (value % 1000000000 > 0) {
            word = word + " " + number_to_english(value % 1000000000);
        }
        return word;
    }

    return "";
}

static void text_process_number(std::string &text)
{
    std::vector<std::string> v_text;
    int i, j;
    int value = 0;
    std::string::size_type start;
    std::string point = "";
    std::string word = "";

    while (std::regex_search(text, std::regex(R"([0-9]+,[0-9,]+)"))) {
        text = re_replace(text, R"(([0-9]+)(,)([0-9,]+[0-9]))", "$1$3");
    }

    text = re_replace(text, R"((,)([0-9]+))", ", $2");
    text = re_replace(text, R"((£)([ 0-9]+[\.0-9]*))", "$2 pounds ");
    text = re_replace(text, R"((\$)([ 0-9]+[\.0-9]*))", "$2 dollars ");
    text = re_replace(text, R"(([0-9]+[\.0-9 ])(%))", "$1 percent ");

    split_string(text, v_text, " ");
    text = "";
    for (i = 0; i < (int)v_text.size(); i++) {
        if (std::regex_search(v_text[i], std::regex(R"([0-9]+[\.0-9]*)"))) {
            start = v_text[i].find(".", 0);
            if (start != std::string::npos) {
                point = v_text[i].substr(0, start);
                value = std::stoi(point);
                point = v_text[i].substr(start+1, v_text[i].size()-start-1);
            } else {
                value = std::stoi(v_text[i]);
            }
            word = number_to_english(value);
            if (point.size() > 0) {
                word = word + " point";
                for (j = 0; j < (int)point.size(); j++) {
                    word = word + " " + num0to19_en[point[j] - '0'];
                }
            }
            v_text[i] = word;
        }
        text = text + " " + v_text[i];
    }
}

static void phonemizer_process(ea_io_tts_tokenizer_t *tokenizer, std::string &text, std::vector<uint16_t> &tokens)
{
    unsigned i, q, h;
    std::string punt_symbols = ",.?!";
    std::vector<std::string> words;
    std::vector<std::vector<std::string>> ipa;
    std::vector<std::string> ipa_list;
    std::vector<std::string> result_list;
    std::string last;
    std::string item_value = "";
    std::vector<std::string> v;
    std::string word_item;
    std::vector<std::string> items;
    std::string phonemes = "";

    text = re_replace(text, "。|！|？|；", ".");
    text = re_replace(text, "，", ",");
    text = re_replace(text, "“”", "\"");
    text = re_replace(text, "‘’", "'");
    text = re_replace(text,R"("|\{|\}|\[|\]|\<|\>|\(|\))", "");
    text = re_replace(text,R"(\n|\t| )", " ");
    text = re_replace(text,R"(([a-z])([A-Z]))", "$1 $2");
    for (i = 0; i < text.length(); i++) {
        text[i] = tolower(text[i]);
    }

    text = re_replace(text,R"([\.][\.]+)", ".");
    text = re_replace(text,R"([,][,]+)", ",");
    text = re_replace(text,R"([?][?]+)", "?");
    text = re_replace(text,R"([!][!]+)", "!");
    text = re_replace(text,R"([,?!.][,?!.]+)", ".");
    text = re_replace(text,R"(([a-z])(-)([a-z]+))", "$1 $3");
    text_process_number(text);
    text_replace_abbr(text);
    text = re_replace(text," +", " ");
    text = re_replace(text, "^ ", "");
    text = re_replace(text, " $", "");
    text = re_replace(text, ":|;", ",");
    last = text.substr(text.length() - 1, 1);

    if (punt_symbols.find(last, 0) == std::string::npos) {
        text = text + ".";
    }
    EA_LOG_DEBUG("processed text = %s\n", text.c_str());
    split_string(text, words, " ");

    for (i = 0; i < words.size(); i++) {
        item_value = "";
        word_item = re_replace(words[i],R"(([.,?:!;]))", " $1 ");
        split_string(word_item, items, " ");
        if (items.size() == 1) {
            if (punt_symbols.find(items[0], 0) == std::string::npos) {
                v = tokenizer->dict[items[0]];
                ipa.push_back(v);
                cmu_to_ipa(ipa, tokenizer->phones, tokenizer->symbols, ipa_list);
                for(h = 0; h < ipa_list.size(); h++) {
                    item_value += ipa_list[h];
                }
                result_list.push_back(item_value);
            } else {
                result_list.push_back(items[0]);
            }
        } else {
            for (q = 0; q < items.size(); q++) {
                if (punt_symbols.find(items[q], 0) == std::string::npos) {
                    v = tokenizer->dict[items[q]];
                    ipa.push_back(v);
                    continue;
                } else {
                    if (ipa.size() > 0) {
                        cmu_to_ipa(ipa, tokenizer->phones, tokenizer->symbols, ipa_list);
                        item_value = "";
                        for(h = 0; h < ipa_list.size(); h++) {
                            item_value += ipa_list[h];
                        }
                        item_value += items[q];
                        result_list.push_back(item_value);
                        ipa.clear();
                    }
                }
            }
            if (ipa.size() > 0) {
                cmu_to_ipa(ipa, tokenizer->phones, tokenizer->symbols, ipa_list);
                item_value = "";
                for(h = 0; h < ipa_list.size(); h++) {
                    item_value += ipa_list[h];
                }
                result_list.push_back(item_value);
                ipa.clear();
            }

        }

        items.clear();
        ipa_list.clear();
        ipa.clear();
    }

    for (i = 0; i < result_list.size(); i++) {
        mark_dark_l(result_list[i]);
        ipa_to_ipa2(result_list[i]);
        phonemes += result_list[i] + " ";
    }
    phonemes = re_replace(phonemes, " *$", "");
    EA_LOG_DEBUG("phonemes = %s\n", phonemes.c_str());

    decode_tokens(tokenizer->vocab, phonemes, tokens);
}

ea_io_tts_tokenizer_t *ea_io_tts_tokenizer_init(ea_io_tts_tokenizer_params_t *params)
{
    int rval = 0;
    ea_io_tts_tokenizer_t *tokenizer = NULL;
    do {
        RVAL_ASSERT(params != NULL);
        tokenizer = new ea_io_tts_tokenizer_t;
        RVAL_ASSERT(tokenizer != nullptr);
        init_dict(tokenizer->dict, params->dict_path);
        init_ipa_symbol(tokenizer->symbols);
        init_vocab(tokenizer->vocab, params->vocab_path);
        init_phones(tokenizer->phones, params->phoneme_path);
        EA_LOG_SET_LOCAL(params->log_level);
    } while (0);
    if (rval < 0) {
        delete tokenizer;
        tokenizer = NULL;
    }
    return tokenizer;
}

int ea_io_tts_tokenizer(ea_io_tts_tokenizer_t *tokenizer, const char *text, uint16_t *tokens_id, uint32_t max_num, uint32_t *valid_num)
{
    int rval = 0;
    std::vector<uint16_t> tokens;
    std::string texts;
    uint32_t i;
    do {
        texts = text;

        phonemizer_process(tokenizer, texts, tokens);

        *valid_num = tokens.size() * 2 + 1;
        if (*valid_num > max_num) {
            EA_LOG_ERROR("Input text is too long, please split to multi small text.");
            *valid_num = 0;
            rval = -1;
        }
        RVAL_BREAK();
        memset(tokens_id, 0, max_num * sizeof(uint16_t));
         for (i = 0; i < tokens.size(); i++) {
            tokens_id[i * 2 + 1] = tokens[i];
        }
    } while (0);

    return rval;
}

void ea_io_tts_tokenizer_deinit(ea_io_tts_tokenizer_t *tokenizer)
{
    if (tokenizer != nullptr) {
        delete tokenizer;
    }
}

