/*******************************************************************************
 * causal_lm.cpp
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cmath>
#include <memory>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>
#include <mutex>
#include <condition_variable>

#include <sys/ioctl.h>
#include <sys/stat.h>
#include <dirent.h>

#include <core/eazyai_core.h>
#include <decoder_layers.h>
#include <causal_lm.h>
#include <tokenizers_cpp.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct causal_lm_s {
	const char *dir_cavalry_binary;

	ea_tensor_t *encoder_token_embedding;
	ea_tensor_t *decoder_token_embedding;
	ea_tensor_t *encoder_position_embedding;
	ea_tensor_t *decoder_position_embedding;

	ea_net_t *image_encoder;
	ea_net_t *language_encoder;
	ea_net_t *entry;
	ea_net_t *head;
	decoder_layers_t *decoder_layers;

	ea_tensor_t *encoder_input_embeds;
	ea_tensor_t *encoder_attention_mask;
	ea_tensor_t *entry_position_embeds;
	ea_tensor_t *logits_output;
	ea_tensor_t *next_tokens_output;

	size_t image_num_position_embeddings;
	size_t position_embedding_offset;
	std::unique_ptr<tokenizers::Tokenizer> tokenizer;
	int32_t bos_token_id;
	int32_t eos_token_id;

	std::string static_context;
	size_t static_prefill_num;
	size_t encoder_last_seq_len;

	std::mutex decoding_mutex;
	std::thread *decoding_thread;
	bool quit;

	std::mutex data_mutex;
	std::condition_variable cond_var;
	bool decoding_ready;
	bool decoding_done;
	size_t decoding_postion_begin;
	int32_t decoding_first_token_id;
	std::vector<int32_t> decoding_output_token_ids;
	std::string decoding_text;

	causal_lm_performance_t performance;

	causal_lm_s()
	{
		dir_cavalry_binary = NULL;
		encoder_token_embedding = NULL;
		decoder_token_embedding = NULL;
		encoder_position_embedding = NULL;
		decoder_position_embedding = NULL;
		image_encoder = NULL;
		language_encoder = NULL;
		entry = NULL;
		head = NULL;
		decoder_layers = NULL;
		logits_output = NULL;
		next_tokens_output = NULL;
		image_num_position_embeddings = 0;
		position_embedding_offset = 2;
		bos_token_id = 0;
		eos_token_id = 0;
		static_prefill_num = 0;
		encoder_last_seq_len = 0;
		decoding_thread = NULL;
		quit = false;
		decoding_ready = false;
		decoding_done = false;
		decoding_postion_begin = 0;
		decoding_first_token_id = 0;
		memset(&performance, 0, sizeof(causal_lm_performance_t));
	}
} causal_lm_t;

#if 0 // for debug
static void show_tensor_info(ea_tensor_t *tensor)
{
	const ea_data_format_t *df = ea_tensor_data_format(tensor);
	const size_t *shape = ea_tensor_shape(tensor);

	printf("data format %d, %d, %d, %d\n", df->sign, df->datasize, df->exp_offset, df->exp_bits);
	printf("shape %lu, %lu, %lu, %lu\n", shape[0], shape[1], shape[2], shape[3]);
	printf("phys 0x%08lX, size %lu\n", ea_tensor_phys(tensor), ea_tensor_size(tensor));
	if (df->sign == 1 && df->datasize == 1 && df->exp_offset == 0 && df->exp_bits == 4) {
		__fp16 *data = (__fp16 *)ea_tensor_data_for_read(tensor, EA_CPU);
		printf("FLOAT16[:8] ");
		for (size_t i = 0; i < (shape[EA_W] < 8 ? shape[EA_W] : 8); ++i) {
			printf("%f ", (float)data[i]);
		}

		printf("\n");
	} else {
		uint8_t *data = (uint8_t *)ea_tensor_data_for_read(tensor, EA_CPU);
		printf("BYTE[:8] ");
		for (size_t i = 0; i < (shape[EA_W] < 8 ? shape[EA_W] : 8); ++i) {
			printf("%02X ", data[i]);
		}

		printf("\n");
	}
}
#endif

static bool is_hidden_states_input(const std::string &name)
{
	return name == CAUSAL_LM_HEAD_INPUT_NAME_HIDDEN_STATES;
}

static bool is_input_embeds_input(const std::string &name)
{
	return name == CAUSAL_LM_ENTRY_INPUT_NAME_INPUT_EMBEDS;
}

static bool is_position_embeds_input(const std::string &name)
{
	return name == CAUSAL_LM_ENTRY_INPUT_NAME_POSITION_EMBEDS;
}

static int check_file_type(const char *file_path)
{
	int rval = 0;
	struct stat statbuf;

	do {
		memset(&statbuf, 0, sizeof(struct stat));
		EA_R_OK(stat(file_path, &statbuf));
		switch (statbuf.st_mode & S_IFMT) {
		case S_IFBLK: rval = EA_FAILED;	break;  //block device
		case S_IFCHR: rval = EA_FAILED;	break;  // character device
		case S_IFDIR: rval = EA_FAILED;	break;  // directory
		case S_IFIFO: rval = EA_FAILED;	break;  // FIFO/pipe
		case S_IFLNK: rval = EA_FAILED;	break;  // symlink
		case S_IFREG: rval = EA_SUCCESS; break; // regular file
		case S_IFSOCK: rval = EA_FAILED; break; // socket
		default: rval = EA_FAILED; break;       // unknown?
		}
	} while (0);

	return rval;
}

static size_t get_file_size(const char *file_path)
{
	struct stat statbuf;
	size_t file_size = 0;

	memset(&statbuf, 0, sizeof(struct stat));
	if (stat(file_path, &statbuf) >= 0) {
		file_size = statbuf.st_size;
	}

	return file_size;
}

static bool has_keywords(const std::string &name, const std::string &keywords, char delimiter = ',')
{
	std::stringstream ss(keywords);
	std::string token;
	std::vector<std::string> tokens;
	bool found = true;

	while (getline(ss, token, delimiter)) {
		tokens.push_back(token);
	}

	for (const auto &keyword : tokens) {
		if (std::string(name).find(keyword) == std::string::npos) {
			found = false;
			break;
		}
	}

	return found;
}

static std::vector<std::string> find_files(const char *dir_path, const char *keywords_in_name)
{
	int n;
	struct dirent **namelist = NULL;
	struct dirent *entry = NULL;
	std::string file_path;
	std::vector<std::string> file_paths;
	int i;

	n = scandir(dir_path, &namelist, 0, alphasort);
	for (i = 0; i < n; ++i) {
		entry = namelist[i];
		if (entry != NULL) {
			if (!has_keywords(std::string(entry->d_name), std::string(keywords_in_name))) {
				continue;
			}

			file_path = dir_path;
			if (file_path[file_path.size() - 1] != '/') {
				file_path += "/";
			}

			file_path += std::string(entry->d_name);
			if (entry->d_type == DT_REG || check_file_type(file_path.c_str()) >= 0) {
				file_paths.push_back(file_path);
			}
		}
	}

	for (i = 0; i < n; ++i) {
		free(namelist[i]);
	}

	free(namelist);

	return file_paths;
}

static int read_file(const char *path, ea_tensor_t *tensor)
{
	int rval = 0;
	FILE *fp = NULL;

	do {
		fp = fopen(path, "rb");
		EA_R_ASSERT(fp != NULL);
		EA_R_ASSERT(ea_tensor_size(tensor) == fread(ea_tensor_data_for_write(tensor, EA_CPU), 1, ea_tensor_size(tensor), fp));
		fclose(fp);
	} while (0);

	if (rval < 0) {
		if (fp) {
			fclose(fp);
		}
	}

	return rval;
}

static std::vector<std::string> split_prompt_by_image(std::string prompt)
{
	size_t image_placeholder_len = strlen(CAUSAL_LM_CHAT_PLACEHOLDER_IMAGE);
	std::size_t image_pos = prompt.find(CAUSAL_LM_CHAT_PLACEHOLDER_IMAGE);
	std::vector<std::string> split_strings;

	if (image_pos != std::string::npos) {
		split_strings.push_back(prompt.substr(0, image_pos));
		split_strings.push_back(prompt.substr(image_pos + image_placeholder_len));
	} else {
		split_strings.push_back(prompt);
	}

	return split_strings;
}

static void fill_encoder_attention_mask(ea_tensor_t *attention_mask, size_t last_seq_len, size_t new_seq_len)
{
	size_t h, w;
	size_t pitch;
	uint16_t *data_u16 = NULL;
	uint8_t *data = NULL;

	data = (uint8_t *)ea_tensor_data_for_write(attention_mask, EA_CPU);
	pitch = ea_tensor_pitch(attention_mask);
	if (last_seq_len < new_seq_len) {
		for (h = 0; h < last_seq_len; ++h) {
			data_u16 = (uint16_t *)(data + pitch * h);
			for (w = last_seq_len; w < new_seq_len; ++w) {
				data_u16[w] = CAUSAL_LM_HEX_OF_FLOAT16_0;
			}
		}

		for (h = last_seq_len; h < new_seq_len; ++h) {
			data_u16 = (uint16_t *)(data + pitch * h);
			for (w = 0; w < new_seq_len; ++w) {
				data_u16[w] = CAUSAL_LM_HEX_OF_FLOAT16_0;
			}
		}
	} else if (new_seq_len < last_seq_len) {
		for (h = 0; h < new_seq_len; ++h) {
			data_u16 = (uint16_t *)(data + pitch * h);
			for (w = new_seq_len; w < last_seq_len; ++w) {
				data_u16[w] = CAUSAL_LM_HEX_OF_FLOAT16_MIN;
			}
		}

		for (h = new_seq_len; h < last_seq_len; ++h) {
			data_u16 = (uint16_t *)(data + pitch * h);
			for (w = 0; w < last_seq_len; ++w) {
				data_u16[w] = CAUSAL_LM_HEX_OF_FLOAT16_MIN;
			}
		}
	}
}


static ea_tensor_t *new_shared_tensor_from_hidden_states(ea_tensor_t *tensor, size_t seq_offset, size_t seq_len)
{
	int rval = 0;
	const size_t *shape = NULL;
	ea_tensor_t *new_tensor = NULL;
	ea_roi_t roi;

	do {
		shape = ea_tensor_shape(tensor);

		roi.y = (int)seq_offset;
		roi.x = 0;
		roi.h = (int)seq_len;
		roi.w = (int)shape[EA_W];
		new_tensor = ea_tensor_new_from_other_roi(tensor, shape[EA_N], shape[EA_C], &roi);
		EA_R_ASSERT(new_tensor != NULL);
	} while (0);

	if (rval < 0) {
		if (new_tensor) {
			ea_tensor_free(new_tensor);
		}
	}

	return new_tensor;
}

static inline size_t align_size_t(size_t x, size_t a)
{
	return (x + a - 1) / a * a;
}

static int config_tokenizer(causal_lm_t *causal_lm, const char *path_tokenizer_json)
{
	int rval = 0;
	std::ifstream fs(path_tokenizer_json, std::ios::in | std::ios::binary);
	std::string data;
	size_t size;

	do {
		EA_R_ASSERT(!fs.fail());

		fs.seekg(0, std::ios::end);
		size = static_cast<size_t>(fs.tellg());

		data.resize(size);
		fs.seekg(0, std::ios::beg);
		fs.read(data.data(), size);

		causal_lm->tokenizer = tokenizers::Tokenizer::FromBlobJSON(data);
		EA_R_ASSERT(causal_lm->tokenizer != nullptr);
		causal_lm->eos_token_id = causal_lm->tokenizer->TokenToId(std::string(CAUSAL_LM_DECODER_TOKEN_EOS));
		EA_LOG_NOTICE("eos_token_id: %d\n", causal_lm->eos_token_id);
	} while (0);

	return rval;
}

static int config_image_encoder(causal_lm_t *causal_lm, const char *dir_cavalry_binary)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	ea_net_params_t net_params;
	ea_net_t *net = NULL;
	ea_tensor_t *output_tensor = NULL;

	do {
		memset(&net_params, 0, sizeof(ea_net_params_t));
		net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;

		file_paths = find_files(dir_cavalry_binary, CAUSAL_LM_IMAGE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		if (file_paths.size() == 0) {
			break;
		}

		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		net = ea_net_new(&net_params);
		EA_R_ASSERT(net != NULL);
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, (void *)file_path.c_str(), 1));

		output_tensor = ea_net_output_by_index(net, 0);
		causal_lm->image_num_position_embeddings = ea_tensor_shape(output_tensor)[EA_H];

		causal_lm->image_encoder = net;
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
			causal_lm->image_encoder = NULL;
		}
	}

	return rval;
}

static int config_language_encoder(causal_lm_t *causal_lm, const char *dir_cavalry_binary)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	ea_net_params_t net_params;
	ea_net_t *net = NULL;
	const char *name = NULL;
	int i, num;
	const decoder_layers_cross_attention_inputs_t *cross_attention_inputs = NULL;
	ea_tensor_t *sharing_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;
	int updated_count = 0;

	do {
		file_paths = find_files(dir_cavalry_binary, CAUSAL_LM_LANGUAGE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		if (file_paths.size() == 0) {
			break;
		}

		EA_R_ASSERT(causal_lm->decoder_layers != NULL); // config decoder_layers first
		EA_R_ASSERT(causal_lm->image_encoder != NULL);

		memset(&net_params, 0, sizeof(ea_net_params_t));
		net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;

		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		net = ea_net_new(&net_params);
		EA_R_ASSERT(net != NULL);
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, (void *)file_path.c_str(), 1));

		cross_attention_inputs = decoder_layer_cross_attention_inputs(causal_lm->decoder_layers);
		num = ea_net_output_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_output_name(net, i);
			if (std::string(name) == CAUSAL_LM_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_KEY_STATES) {
				EA_R_ASSERT(cross_attention_inputs->cross_attention_past_key_states != NULL);
				EA_R_OK(ea_net_update_output(net, name, cross_attention_inputs->cross_attention_past_key_states));
				updated_count++;
			} else if (std::string(name) == CAUSAL_LM_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_VALUE_STATES) {
				EA_R_ASSERT(cross_attention_inputs->cross_attention_past_value_states != NULL);
				EA_R_OK(ea_net_update_output(net, name, cross_attention_inputs->cross_attention_past_value_states));
				updated_count++;
			} else if (std::string(name) == CAUSAL_LM_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_KEY_SCALES) {
				EA_R_ASSERT(cross_attention_inputs->cross_attention_past_key_scales != NULL);
				EA_R_OK(ea_net_update_output(net, name, cross_attention_inputs->cross_attention_past_key_scales));
				updated_count++;
			} else if (std::string(name) == CAUSAL_LM_ENCODER_OUTPUT_NAME_CROSS_ATTENTION_PAST_VALUE_SCALES) {
				EA_R_ASSERT(cross_attention_inputs->cross_attention_past_value_scales != NULL);
				EA_R_OK(ea_net_update_output(net, name, cross_attention_inputs->cross_attention_past_value_scales));
				updated_count++;
			}
		}
		EA_R_BREAK();

		EA_R_ASSERT(updated_count == 2 || updated_count == 4);

		causal_lm->encoder_input_embeds = ea_net_input(net, CAUSAL_LM_ENCODER_INPUT_NAME_INPUT_EMBEDS);
		EA_R_ASSERT(causal_lm->encoder_input_embeds != NULL);
		memset(ea_tensor_data_for_write(causal_lm->encoder_input_embeds, EA_CPU),
			0, ea_tensor_size(causal_lm->encoder_input_embeds));

		sharing_tensor = causal_lm->encoder_input_embeds;
		shared_tensor = new_shared_tensor_from_hidden_states(sharing_tensor, 0, causal_lm->image_num_position_embeddings);
		EA_R_ASSERT(shared_tensor != NULL);
		EA_R_OK(ea_net_update_output(causal_lm->image_encoder, ea_net_output_name(causal_lm->image_encoder, 0), shared_tensor));
		ea_tensor_free(shared_tensor);
		shared_tensor = NULL;

		causal_lm->encoder_attention_mask = ea_net_input(net, CAUSAL_LM_ENCODER_INPUT_NAME_ATTENTION_MASK);
		EA_R_ASSERT(causal_lm->encoder_attention_mask != NULL);
		memset(ea_tensor_data_for_write(causal_lm->encoder_attention_mask, EA_CPU),
			0, ea_tensor_size(causal_lm->encoder_attention_mask));
		fill_encoder_attention_mask(causal_lm->encoder_attention_mask,
			ea_tensor_shape(causal_lm->encoder_attention_mask)[EA_W], causal_lm->image_num_position_embeddings);
		causal_lm->encoder_last_seq_len = causal_lm->image_num_position_embeddings;

		causal_lm->bos_token_id = causal_lm->tokenizer->TokenToId(std::string(CAUSAL_LM_ENCODER_TOKEN_BOS));
		causal_lm->eos_token_id = causal_lm->tokenizer->TokenToId(std::string(CAUSAL_LM_ENCODER_TOKEN_EOS));
		EA_LOG_NOTICE("bos_token_id: %d\n", causal_lm->bos_token_id);
		EA_LOG_NOTICE("eos_token_id: %d\n", causal_lm->eos_token_id);

		causal_lm->language_encoder = net;
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
			causal_lm->image_encoder = NULL;
		}

		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}
	}

	return rval;
}

static int config_entry(causal_lm_t *causal_lm, const char *dir_cavalry_binary, const char *dir_tensor)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	ea_net_params_t net_params;
	int i, num;
	ea_net_t *net = NULL;
	const char *name = NULL;
	ea_tensor_t *input_tensor = NULL;

	do {
		memset(&net_params, 0, sizeof(ea_net_params_t));
		net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;

		file_paths = find_files(dir_cavalry_binary, CAUSAL_LM_ENTRY_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		if (file_paths.size() == 0) {
			break;
		}

		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		net = ea_net_new(&net_params);
		EA_R_ASSERT(net != NULL);
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, (void *)file_path.c_str(), 1));

		num = ea_net_input_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_input_name(net, i);
			if (is_input_embeds_input(std::string(name))) {
				continue;
			}

			if (is_position_embeds_input(std::string(name))) {
				causal_lm->entry_position_embeds = ea_net_input(net, CAUSAL_LM_ENTRY_INPUT_NAME_POSITION_EMBEDS);
				EA_R_ASSERT(causal_lm->entry_position_embeds != NULL);
				continue;
			}

			file_paths = find_files(dir_tensor, name);
			EA_R_ASSERT(file_paths.size() == 1);
			file_path = file_paths[0];
			input_tensor = ea_net_input(net, name);
			EA_R_ASSERT(get_file_size(file_path.c_str()) == ea_tensor_size(input_tensor));
			EA_R_OK(read_file(file_path.c_str(), input_tensor));
		}
		EA_R_BREAK();

		causal_lm->entry = net;
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
			causal_lm->entry = NULL;
		}
	}

	return rval;
}

static int config_head(causal_lm_t *causal_lm, const char *dir_cavalry_binary, const char *dir_tensor)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	ea_net_params_t net_params;
	int i, num;
	ea_net_t *net = NULL;
	const char *name = NULL;
	ea_tensor_t *input_tensor = NULL;
	ea_tensor_t *output_tensor = NULL;

	do {
		memset(&net_params, 0, sizeof(ea_net_params_t));
		net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;

		file_paths = find_files(dir_cavalry_binary, CAUSAL_LM_HEAD_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		net = ea_net_new(&net_params);
		EA_R_ASSERT(net != NULL);
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, (void *)file_path.c_str(), 1));

		num = ea_net_input_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_input_name(net, i);
			if (is_hidden_states_input(std::string(name))) {
				continue;
			}

			file_paths = find_files(dir_tensor, name);
			EA_R_ASSERT(file_paths.size() == 1);
			file_path = file_paths[0];
			input_tensor = ea_net_input(net, name);
			EA_R_ASSERT(get_file_size(file_path.c_str()) == ea_tensor_size(input_tensor));
			EA_R_OK(read_file(file_path.c_str(), input_tensor));
		}
		EA_R_BREAK();

		causal_lm->head = net;

		num = ea_net_output_num(causal_lm->head);
		for (i = 0; i < num; ++i) {
			name = ea_net_output_name(causal_lm->head, i);
			output_tensor = ea_net_output(causal_lm->head, name);
			if (ea_tensor_shape(output_tensor)[EA_W] > 1) {
				causal_lm->logits_output = output_tensor;
			} else {
				causal_lm->next_tokens_output = output_tensor;
			}
		}
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
			causal_lm->head = NULL;
		}
	}

	return rval;
}

static int config_encoder_token_embedding(causal_lm_t *causal_lm, const char *dir_tensor)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	size_t file_size;
	ea_tensor_t *input_tensor = NULL;
	size_t new_shape[EA_DIM];
	size_t pitch;
	ea_tensor_t *new_tensor = NULL;

	do {
		file_paths = find_files(dir_tensor, CAUSAL_LM_ENCODER_TOKEN_EMBEDDING_FILE_NAME_KEYWORDS);
		if (file_paths.size() == 0) {
			file_paths = find_files(dir_tensor, CAUSAL_LM_DECODER_TOKEN_EMBEDDING_FILE_NAME_KEYWORDS); // encoder and decoder may share the token embedding
			if (file_paths.size() == 0) {
				EA_R_ASSERT(causal_lm->language_encoder == NULL); // language encoder should have encoder token embedding
				break;
			}
		}

		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		EA_R_ASSERT(causal_lm->language_encoder != NULL); // causal_lm->language_encoder should be already configured in config_language_encoder()

		file_size = get_file_size(file_path.c_str());
		EA_R_ASSERT(file_size > 0);

		input_tensor = ea_net_input(causal_lm->language_encoder, CAUSAL_LM_ENCODER_INPUT_NAME_INPUT_EMBEDS);
		EA_R_ASSERT(input_tensor != NULL);
		new_shape[EA_N] = 1;
		new_shape[EA_C] = 1;
		new_shape[EA_H] = file_size / ea_tensor_pitch(input_tensor);
		new_shape[EA_W] = ea_tensor_shape(input_tensor)[EA_W];
		pitch = ea_tensor_pitch(input_tensor);
		new_tensor = ea_tensor_new(ea_tensor_dtype(input_tensor), new_shape, pitch);
		EA_R_ASSERT(new_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(new_tensor, ea_tensor_data_format(input_tensor)));
		EA_R_OK(read_file(file_path.c_str(), new_tensor));

		causal_lm->encoder_token_embedding = new_tensor;
	} while (0);

	if (rval < 0) {
		if (new_tensor) {
			ea_tensor_free(new_tensor);
			causal_lm->encoder_token_embedding = NULL;
		}
	}

	return rval;
}

static int config_encoder_position_embedding(causal_lm_t *causal_lm, const char *dir_tensor)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	size_t file_size;
	ea_tensor_t *input_tensor = NULL;
	size_t new_shape[EA_DIM];
	size_t pitch;
	ea_tensor_t *new_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;

	do {
		EA_R_ASSERT(causal_lm->language_encoder != NULL); // causal_lm->language_encoder should be already configured in config_language_encoder()

		file_paths = find_files(dir_tensor, CAUSAL_LM_ENCODER_POSITION_EMBEDDING_FILE_NAME_KEYWORDS);
		if (file_paths.size() == 0) {
			break;
		}

		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		file_size = get_file_size(file_path.c_str());
		EA_R_ASSERT(file_size > 0);

		input_tensor = ea_net_input(causal_lm->language_encoder, CAUSAL_LM_ENCODER_INPUT_NAME_POSITION_EMBEDS);
		EA_R_ASSERT(input_tensor != NULL);
		new_shape[EA_N] = 1;
		new_shape[EA_C] = 1;
		new_shape[EA_H] = file_size / ea_tensor_pitch(input_tensor);
		new_shape[EA_W] = ea_tensor_shape(input_tensor)[EA_W];
		pitch = ea_tensor_pitch(input_tensor);
		new_tensor = ea_tensor_new(ea_tensor_dtype(input_tensor), new_shape, pitch);
		EA_R_ASSERT(new_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(new_tensor, ea_tensor_data_format(input_tensor)));
		EA_R_OK(read_file(file_path.c_str(), new_tensor));

		shared_tensor = new_shared_tensor_from_hidden_states(new_tensor,
			causal_lm->position_embedding_offset, ea_tensor_shape(input_tensor)[EA_H]);
		EA_R_ASSERT(shared_tensor != NULL);
		EA_R_OK(ea_net_update_input(causal_lm->language_encoder, CAUSAL_LM_ENCODER_INPUT_NAME_POSITION_EMBEDS, shared_tensor));
		ea_tensor_free(shared_tensor);
		shared_tensor = NULL;

		causal_lm->encoder_position_embedding = new_tensor;
	} while (0);

	if (rval < 0) {
		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}

		if (new_tensor) {
			ea_tensor_free(new_tensor);
			causal_lm->encoder_position_embedding = NULL;
		}
	}

	return rval;
}

static int config_decoder_token_embedding(causal_lm_t *causal_lm, const char *dir_tensor)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	size_t file_size;
	ea_tensor_t *input_tensor = NULL;
	size_t new_shape[EA_DIM];
	size_t pitch;
	ea_tensor_t *new_tensor = NULL;

	do {
		EA_R_ASSERT(causal_lm->head != NULL); // causal_lm->head should be already configured in config_head()

		file_paths = find_files(dir_tensor, CAUSAL_LM_DECODER_TOKEN_EMBEDDING_FILE_NAME_KEYWORDS);
		if (file_paths.size() == 0) {
			file_paths = find_files(dir_tensor, CAUSAL_LM_ENCODER_TOKEN_EMBEDDING_FILE_NAME_KEYWORDS); // encoder and decoder may share the token embedding
		}

		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		file_size = get_file_size(file_path.c_str());
		EA_R_ASSERT(file_size > 0);

		input_tensor = ea_net_input(causal_lm->head, CAUSAL_LM_HEAD_INPUT_NAME_HIDDEN_STATES);
		EA_R_ASSERT(input_tensor != NULL);
		new_shape[EA_N] = 1;
		new_shape[EA_C] = 1;
		new_shape[EA_H] = file_size / ea_tensor_pitch(input_tensor);
		new_shape[EA_W] = ea_tensor_shape(input_tensor)[EA_W];
		pitch = ea_tensor_pitch(input_tensor);
		new_tensor = ea_tensor_new(ea_tensor_dtype(input_tensor), new_shape, pitch);
		EA_R_ASSERT(new_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(new_tensor, ea_tensor_data_format(input_tensor)));
		EA_R_OK(read_file(file_path.c_str(), new_tensor));

		causal_lm->decoder_token_embedding = new_tensor;
	} while (0);

	if (rval < 0) {
		if (new_tensor) {
			ea_tensor_free(new_tensor);
			causal_lm->decoder_token_embedding = NULL;
		}
	}

	return rval;
}

static int config_decoder_position_embedding(causal_lm_t *causal_lm, const char *dir_tensor)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	size_t file_size;
	ea_tensor_t *input_tensor = NULL;
	size_t new_shape[EA_DIM];
	size_t pitch;
	ea_tensor_t *new_tensor = NULL;

	do {
		EA_R_ASSERT(causal_lm->entry != NULL); // causal_lm->entry should be already configured in config_entry()

		file_paths = find_files(dir_tensor, CAUSAL_LM_DECODER_POSITION_EMBEDDING_FILE_NAME_KEYWORDS);
		if (file_paths.size() == 0) {
			break;
		}

		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		file_size = get_file_size(file_path.c_str());
		EA_R_ASSERT(file_size > 0);

		input_tensor = ea_net_input(causal_lm->entry, CAUSAL_LM_ENTRY_INPUT_NAME_POSITION_EMBEDS);
		EA_R_ASSERT(input_tensor != NULL);
		new_shape[EA_N] = 1;
		new_shape[EA_C] = 1;
		new_shape[EA_H] = file_size / ea_tensor_pitch(input_tensor);
		new_shape[EA_W] = ea_tensor_shape(input_tensor)[EA_W];
		pitch = ea_tensor_pitch(input_tensor);
		new_tensor = ea_tensor_new(ea_tensor_dtype(input_tensor), new_shape, pitch);
		EA_R_ASSERT(new_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(new_tensor, ea_tensor_data_format(input_tensor)));
		EA_R_OK(read_file(file_path.c_str(), new_tensor));

		causal_lm->decoder_position_embedding = new_tensor;
	} while (0);

	if (rval < 0) {
		if (new_tensor) {
			ea_tensor_free(new_tensor);
			causal_lm->decoder_position_embedding = NULL;
		}
	}

	return rval;
}

int entry_forward(causal_lm_t *causal_lm, size_t position_begin, size_t seq_len, ea_tensor_t *hidden_states_in_out)
{
	int rval = 0;
	ea_tensor_t *in_out_shared_tensor = NULL;
	ea_tensor_t *position_shared_tensor = NULL;
	size_t i;

	do {
		if (causal_lm->entry == NULL) {
			break;
		}

		for (i = 0; i < seq_len; ++i) {
			if (causal_lm->decoder_position_embedding != NULL) {
				position_shared_tensor = \
					new_shared_tensor_from_hidden_states(causal_lm->decoder_position_embedding,
						position_begin + causal_lm->position_embedding_offset + i, 1);
				EA_R_ASSERT(position_shared_tensor != NULL);
				EA_R_OK(ea_net_update_input(causal_lm->entry, CAUSAL_LM_ENTRY_INPUT_NAME_POSITION_EMBEDS, position_shared_tensor));
				ea_tensor_free(position_shared_tensor);
				position_shared_tensor = NULL;
			}

			in_out_shared_tensor = \
				new_shared_tensor_from_hidden_states(hidden_states_in_out, i, 1);
			EA_R_ASSERT(in_out_shared_tensor != NULL);
			EA_R_OK(ea_net_update_input(causal_lm->entry, CAUSAL_LM_ENTRY_INPUT_NAME_INPUT_EMBEDS, in_out_shared_tensor));
			EA_R_OK(ea_net_update_output(causal_lm->entry, CAUSAL_LM_ENTRY_INPUT_NAME_HIDDEN_STATES_OUT, in_out_shared_tensor));
			ea_tensor_free(in_out_shared_tensor);
			in_out_shared_tensor = NULL;
#if 0 // for debug
			{
				ea_tensor_tofile(ea_net_input(causal_lm->entry, CAUSAL_LM_ENTRY_INPUT_NAME_POSITION_EMBEDS), "entry_position_embeds.bin", 0);
				ea_tensor_tofile(ea_net_input(causal_lm->entry, CAUSAL_LM_ENTRY_INPUT_NAME_INPUT_EMBEDS), "entry_input_embeds.bin", 0);
			}
#endif
			EA_R_OK(ea_net_forward(causal_lm->entry, 1));
#if 0 // for debug
			{
				ea_tensor_tofile(ea_net_output(causal_lm->entry, CAUSAL_LM_ENTRY_INPUT_NAME_HIDDEN_STATES_OUT), "entry_hidden_states_output.bin", 0);
				exit(0);
			}
#endif
		}
		EA_R_BREAK();
	} while (0);

	if (rval < 0) {
		if (in_out_shared_tensor) {
			ea_tensor_free(in_out_shared_tensor);
		}

		if (position_shared_tensor) {
			ea_tensor_free(position_shared_tensor);
		}
	}

	return rval;
}

static int head_forward(causal_lm_t *causal_lm, size_t token_count, ea_tensor_t *hidden_states)
{
	int rval = 0;
	ea_tensor_t *shared_tensor = NULL;

	do {
		shared_tensor = new_shared_tensor_from_hidden_states(hidden_states, token_count - 1, 1);
		EA_R_ASSERT(shared_tensor != NULL);
		EA_R_OK(ea_net_update_input(causal_lm->head, CAUSAL_LM_HEAD_INPUT_NAME_HIDDEN_STATES, shared_tensor));
		EA_R_OK(ea_net_forward(causal_lm->head, 1));
		ea_tensor_free(shared_tensor);
		shared_tensor = NULL;

#if 0
		{
			ea_tensor_t *output = ea_net_output(causal_lm->head, "debug");
			EA_R_ASSERT(output != NULL);
			ea_tensor_tofile(output, "head_lm_head_weight.bin", 0);
			output = ea_net_output(causal_lm->head, "debug_a");
			ea_tensor_tofile(output, "head_lm_head_act.bin", 0);
			output = ea_net_output(causal_lm->head, "debug_out");
			ea_tensor_tofile(output, "head_lm_head_out.bin", 0);
			exit(0);
		}
#endif
	} while (0);

	if (rval < 0) {
		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}
	}

	return rval;
}

int prefill_static_context(causal_lm_t *causal_lm)
{
	int rval = 0;
	std::vector<int32_t> tokens;
	ea_tensor_t *input_embeds = NULL;
	size_t shape[EA_DIM];
	size_t shape_height;
	size_t token_idx;
	uint8_t *src, *dst;
	size_t pitch;
	size_t cur_max_seq_len;

	do {
		if (causal_lm->static_context.size() == 0) {
			break;
		}

		tokens = causal_lm->tokenizer->Encode(causal_lm->static_context);
		EA_R_ASSERT(tokens.size() < decoder_layer_max_position_embeddings(causal_lm->decoder_layers));

		shape_height = tokens.size();
		cur_max_seq_len = decoder_layer_max_seq_len(causal_lm->decoder_layers, 0, shape_height);
		EA_R_ASSERT(cur_max_seq_len > 0);
		if (shape_height < cur_max_seq_len) {
			shape_height = cur_max_seq_len;
		} else {
			shape_height = align_size_t(shape_height, cur_max_seq_len);
		}
#if 0 // for debug
		std::cout << "prefill shape_height: " << shape_height << std::endl;
#endif
		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = shape_height;
		shape[EA_W] = ea_tensor_shape(causal_lm->decoder_token_embedding)[EA_W];
		pitch = ea_tensor_pitch(causal_lm->decoder_token_embedding);
		input_embeds = ea_tensor_new(ea_tensor_dtype(causal_lm->decoder_token_embedding), shape, pitch);
		EA_R_ASSERT(input_embeds != NULL);
		EA_R_OK(ea_tensor_set_data_format(input_embeds, ea_tensor_data_format(causal_lm->decoder_token_embedding)));
		memset(ea_tensor_data_for_write(input_embeds, EA_CPU), 0, ea_tensor_size(input_embeds));

		src = (uint8_t *)ea_tensor_data_for_read(causal_lm->decoder_token_embedding, EA_CPU);
		dst = (uint8_t *)ea_tensor_data_for_write(input_embeds, EA_CPU);
		for (token_idx = 0; token_idx < tokens.size(); ++token_idx) {
			memcpy(dst + token_idx * pitch, src + tokens[token_idx] * pitch, pitch);
		}

		EA_R_OK(entry_forward(causal_lm, 0, tokens.size(), input_embeds));
		EA_R_OK(decoder_layers_forward(causal_lm->decoder_layers, 0, tokens.size(), input_embeds));
#if 0 // for debug
		{
			uint8_t *u8_data = (uint8_t *)ea_tensor_data_for_read(input_embeds, EA_CPU);
			FILE *fp = NULL;
			fp = fopen("hidden_states_out.bin", "wb");
			fwrite(u8_data, 1, ea_tensor_size(input_embeds), fp);
			fclose(fp);
			exit(0);
		}
#endif
#if 0 // for debug
		for (size_t i = 0; i < tokens.size(); ++i) {
			EA_R_OK(head_forward(causal_lm, i + 1, input_embeds));
			uint16_t *data = (uint16_t *)ea_tensor_data_for_read(causal_lm->next_tokens_output, EA_CPU);
			std::cout << data[0] << std::endl;
		}
		exit(0);
#endif
		causal_lm->static_prefill_num = tokens.size();

		ea_tensor_free(input_embeds);
		input_embeds = NULL;
	} while (0);

	if (rval < 0) {
		if (input_embeds) {
			ea_tensor_free(input_embeds);
		}
	}

	return rval;
}

static void thread_func(causal_lm_t *causal_lm)
{
	int rval = 0;
	ea_tensor_t *input_embeds = NULL;
	size_t shape[EA_DIM];
	uint8_t *src, *dst;
	size_t pitch;
	size_t max_position_embeddings;
	uint16_t next_token_id;
	uint16_t *data = NULL;
	unsigned long start_time_us;
	size_t position_begin;

	do {
		std::unique_lock<std::mutex> lock(causal_lm->decoding_mutex);

		if (!causal_lm->cond_var.wait_for(lock, std::chrono::seconds(2), [=]{ return causal_lm->decoding_ready; })) {
			continue;
		}

		causal_lm->decoding_ready = false;

		next_token_id = causal_lm->decoding_first_token_id;
		{
			std::unique_lock<std::mutex> lock(causal_lm->data_mutex);
			causal_lm->decoding_output_token_ids.clear();
			if (next_token_id != causal_lm->eos_token_id) {
				if (next_token_id != causal_lm->bos_token_id) {
					causal_lm->decoding_output_token_ids.push_back(next_token_id);
				}
			} else {
				causal_lm->decoding_done = true;
			}
		}
		causal_lm->cond_var.notify_one();
		if (next_token_id == causal_lm->eos_token_id) {
			continue;
		}

		start_time_us = ea_gettime_us();
		position_begin = causal_lm->decoding_postion_begin;

		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 1;
		shape[EA_W] = ea_tensor_shape(causal_lm->decoder_token_embedding)[EA_W];
		pitch = ea_tensor_pitch(causal_lm->decoder_token_embedding);
		input_embeds = ea_tensor_new(ea_tensor_dtype(causal_lm->decoder_token_embedding), shape, pitch);
		EA_R_ASSERT(input_embeds != NULL);
		EA_R_OK(ea_tensor_set_data_format(input_embeds, ea_tensor_data_format(causal_lm->decoder_token_embedding)));
		max_position_embeddings = decoder_layer_max_position_embeddings(causal_lm->decoder_layers);

		for (; causal_lm->decoding_postion_begin < max_position_embeddings; ++causal_lm->decoding_postion_begin) {
			src = (uint8_t *)ea_tensor_data_for_read(causal_lm->decoder_token_embedding, EA_CPU);
			dst = (uint8_t *)ea_tensor_data_for_write(input_embeds, EA_CPU);
			memcpy(dst, src + next_token_id * pitch, pitch);

			EA_R_OK(entry_forward(causal_lm, causal_lm->decoding_postion_begin, 1, input_embeds));
			EA_R_OK(decoder_layers_forward(causal_lm->decoder_layers, causal_lm->decoding_postion_begin, 1, input_embeds));
			EA_R_OK(head_forward(causal_lm, 1, input_embeds));

			data = (uint16_t *)ea_tensor_data_for_read(causal_lm->next_tokens_output, EA_CPU);
			next_token_id = data[0];
			{
				std::unique_lock<std::mutex> lock(causal_lm->data_mutex);
				if (next_token_id != causal_lm->eos_token_id) {
					causal_lm->decoding_output_token_ids.push_back(next_token_id);
				}
			}

			if (next_token_id != causal_lm->eos_token_id) {
				causal_lm->cond_var.notify_one();
			} else {
				break;
			}
		}
		EA_R_BREAK();

		causal_lm->performance.decode_time_us = ea_gettime_us() - start_time_us;
		causal_lm->performance.decode_token_num = causal_lm->decoding_postion_begin - position_begin;

		{
			std::unique_lock<std::mutex> lock(causal_lm->data_mutex);
			causal_lm->decoding_done = true;
		}
		causal_lm->cond_var.notify_one();
	} while (!causal_lm->quit);

	if (rval < 0) {
		{
			std::unique_lock<std::mutex> lock(causal_lm->data_mutex);
			causal_lm->decoding_done = true;
		}
		causal_lm->cond_var.notify_one();
		EA_LOG_ERROR("causal_lm %s quit with error %d.\n", __func__, rval);
	}
}

static void internal_free(causal_lm_t *causal_lm)
{
	if (causal_lm) {
		if (causal_lm->encoder_token_embedding) {
			ea_tensor_free(causal_lm->encoder_token_embedding);
			causal_lm->encoder_token_embedding = NULL;
		}

		if (causal_lm->decoder_token_embedding) {
			ea_tensor_free(causal_lm->decoder_token_embedding);
			causal_lm->decoder_token_embedding = NULL;
		}

		if (causal_lm->encoder_position_embedding) {
			ea_tensor_free(causal_lm->encoder_position_embedding);
			causal_lm->encoder_position_embedding = NULL;
		}

		if (causal_lm->decoder_position_embedding) {
			ea_tensor_free(causal_lm->decoder_position_embedding);
			causal_lm->decoder_position_embedding = NULL;
		}

		if (causal_lm->image_encoder) {
			ea_net_free(causal_lm->image_encoder);
			causal_lm->image_encoder = NULL;
		}

		if (causal_lm->language_encoder) {
			ea_net_free(causal_lm->language_encoder);
			causal_lm->language_encoder = NULL;
		}

		if (causal_lm->entry) {
			ea_net_free(causal_lm->entry);
			causal_lm->entry = NULL;
		}

		if (causal_lm->head) {
			ea_net_free(causal_lm->head);
			causal_lm->head = NULL;
		}

		if (causal_lm->decoder_layers) {
			decoder_layers_free(causal_lm->decoder_layers);
			causal_lm->decoder_layers = NULL;
		}

		if (causal_lm->decoding_thread) {
			causal_lm->quit = true;
			causal_lm->decoding_thread->join();
			delete causal_lm->decoding_thread;
			causal_lm->decoding_thread = NULL;
		}

		delete causal_lm;
	}
}

causal_lm_t *causal_lm_new(const causal_lm_params_t *params)
{
	int rval = 0;
	causal_lm_t *causal_lm = NULL;
	decoder_layers_params_t decoder_layers_params;
	unsigned long start_time_us;

	do {
		EA_R_ASSERT(params->dir_cavalry_binary != NULL);
		EA_R_ASSERT(params->dir_tensor != NULL);
		EA_R_ASSERT(params->path_tokenizer_json != NULL);
		EA_R_ASSERT(params->static_context != NULL);

		start_time_us = ea_gettime_us();

		causal_lm = new causal_lm_t();

		causal_lm->dir_cavalry_binary = params->dir_cavalry_binary;
		EA_R_OK(config_image_encoder(causal_lm, causal_lm->dir_cavalry_binary));
		EA_R_OK(config_tokenizer(causal_lm, params->path_tokenizer_json));
		EA_R_OK(config_entry(causal_lm, params->dir_cavalry_binary, params->dir_tensor));
		EA_R_OK(config_head(causal_lm, params->dir_cavalry_binary, params->dir_tensor));
		EA_R_OK(config_decoder_token_embedding(causal_lm, params->dir_tensor));
		EA_R_OK(config_decoder_position_embedding(causal_lm, params->dir_tensor));

		memset(&decoder_layers_params, 0, sizeof(decoder_layers_params_t));
		decoder_layers_params.dir_cavalry_binary = params->dir_cavalry_binary;
		decoder_layers_params.dir_tensor = params->dir_tensor;
		causal_lm->decoder_layers = decoder_layers_new(&decoder_layers_params);
		EA_R_ASSERT(causal_lm->decoder_layers != NULL);

		EA_R_OK(config_language_encoder(causal_lm, params->dir_cavalry_binary));
		EA_R_OK(config_encoder_token_embedding(causal_lm, params->dir_tensor));
		EA_R_OK(config_encoder_position_embedding(causal_lm, params->dir_tensor));

		causal_lm->static_context = std::string(params->static_context);
		EA_R_OK(prefill_static_context(causal_lm));

		causal_lm->decoding_thread = new std::thread(thread_func, causal_lm);

		causal_lm->performance.load_time_us = ea_gettime_us() - start_time_us;
	} while (0);

	if (rval < 0) {
		if (causal_lm) {
			internal_free(causal_lm);
			causal_lm = NULL;
		}
	}

	return causal_lm;
}

void causal_lm_free(causal_lm_t *causal_lm)
{
	if (causal_lm) {
		internal_free(causal_lm);
	}
}

const char *causal_lm_static_context(causal_lm_t *causal_lm)
{
	return causal_lm->static_context.c_str();
}

int causal_lm_set_static_context(causal_lm_t *causal_lm, const char *text)
{
	causal_lm->static_context = std::string(text);

	return prefill_static_context(causal_lm);
}

ea_tensor_t *causal_lm_image_tensor(causal_lm_t *causal_lm)
{
	return ea_net_input_by_index(causal_lm->image_encoder, 0);
}

static int generate_decoder(causal_lm_t *causal_lm, const char *prompt, uint32_t other_input_bitmap, size_t position_begin)
{
	int rval = 0;
	std::vector<std::string> split_strings;
	std::vector<int32_t> head_tokens;
	std::vector<int32_t> tail_tokens;
	ea_tensor_t *input_embeds = NULL;
	size_t image_embeds_len = 0;
	size_t shape[EA_DIM];
	size_t shape_height;
	size_t cur_max_seq_len;
	uint8_t *src = NULL, *dst = NULL;
	size_t pitch;
	ea_tensor_t *shared_tensor = NULL;
	size_t token_idx, token_count;
	uint16_t *data = NULL;
	unsigned long start_time_us;

	do {
		if (other_input_bitmap & CAUSAL_LM_INPUT_TYPE_IMAGE) {
			EA_R_ASSERT(causal_lm->image_encoder != NULL);
			split_strings = split_prompt_by_image(prompt);
			EA_R_ASSERT(split_strings.size() == 2 && causal_lm->image_encoder);
		} else {
			split_strings.push_back(std::string(prompt));
		}

		start_time_us = ea_gettime_us();

		head_tokens = causal_lm->tokenizer->Encode(split_strings[0]);
		if (split_strings.size() > 1) {
			tail_tokens = causal_lm->tokenizer->Encode(split_strings[1]);
		}

		causal_lm->performance.tokenize_time_us = ea_gettime_us() - start_time_us;

		shape_height = head_tokens.size() + tail_tokens.size();
		if (other_input_bitmap & CAUSAL_LM_INPUT_TYPE_IMAGE) {
			image_embeds_len = causal_lm->image_num_position_embeddings;
			shape_height += image_embeds_len;
		}

		EA_R_ASSERT(shape_height < decoder_layer_max_position_embeddings(causal_lm->decoder_layers));

		cur_max_seq_len = decoder_layer_max_seq_len(causal_lm->decoder_layers, position_begin, shape_height);
		if (shape_height < cur_max_seq_len) {
			shape_height = cur_max_seq_len;
		} else {
			shape_height = align_size_t(shape_height, cur_max_seq_len);
		}
#if 0 // for debug
		std::cout << "shape_height: " << shape_height << std::endl;
#endif
		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = shape_height;
		shape[EA_W] = ea_tensor_shape(causal_lm->decoder_token_embedding)[EA_W];
		pitch = ea_tensor_pitch(causal_lm->decoder_token_embedding);
		input_embeds = ea_tensor_new(ea_tensor_dtype(causal_lm->decoder_token_embedding), shape, pitch);
		EA_R_ASSERT(input_embeds != NULL);
		EA_R_OK(ea_tensor_set_data_format(input_embeds, ea_tensor_data_format(causal_lm->decoder_token_embedding)));
		memset(ea_tensor_data_for_write(input_embeds, EA_CPU), 0, ea_tensor_size(input_embeds));

		src = (uint8_t *)ea_tensor_data_for_read(causal_lm->decoder_token_embedding, EA_CPU);
		dst = (uint8_t *)ea_tensor_data_for_write(input_embeds, EA_CPU);
		for (token_idx = 0, token_count = 0; token_idx < head_tokens.size(); ++token_idx, ++token_count) {
			memcpy(dst + token_count * pitch, src + head_tokens[token_idx] * pitch, pitch);
		}

		if (other_input_bitmap & CAUSAL_LM_INPUT_TYPE_IMAGE) {
			start_time_us = ea_gettime_us();

			shared_tensor = new_shared_tensor_from_hidden_states(input_embeds, token_count, image_embeds_len);
			EA_R_ASSERT(shared_tensor != NULL);
			EA_R_OK(ea_net_update_output(causal_lm->image_encoder, ea_net_output_name(causal_lm->image_encoder, 0), shared_tensor));
			EA_R_OK(ea_net_forward(causal_lm->image_encoder, 1));
			ea_tensor_free(shared_tensor);
			shared_tensor = NULL;
			token_count += image_embeds_len;

			causal_lm->performance.image_encoder_time_us = ea_gettime_us() - start_time_us;

			dst = (uint8_t *)ea_tensor_data_for_write(input_embeds, EA_CPU); // marked for the following memcpy
		}

		for (token_idx = 0; token_idx < tail_tokens.size(); ++token_idx, ++token_count) {
			memcpy(dst + token_count * pitch, src + tail_tokens[token_idx] * pitch, pitch);
		}

		start_time_us = ea_gettime_us();
		{
			std::unique_lock<std::mutex> lock(causal_lm->decoding_mutex);

			EA_R_OK(entry_forward(causal_lm, position_begin, token_count, input_embeds));
			EA_R_OK(decoder_layers_forward(causal_lm->decoder_layers, position_begin, token_count, input_embeds));
			EA_R_OK(head_forward(causal_lm, token_count, input_embeds));

			data = (uint16_t *)ea_tensor_data_for_read(causal_lm->next_tokens_output, EA_CPU);
			causal_lm->decoding_first_token_id = data[0];
			causal_lm->decoding_postion_begin = position_begin + token_count;
			causal_lm->decoding_ready = true;
			causal_lm->decoding_done = false;
			causal_lm->cond_var.notify_one();
		}
		causal_lm->performance.prefill_time_us = ea_gettime_us() - start_time_us;
		causal_lm->performance.prefill_token_num = token_count;

		ea_tensor_free(input_embeds);
		input_embeds = NULL;
	} while (0);

	if (rval < 0) {
		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}

		if (input_embeds) {
			ea_tensor_free(input_embeds);
		}
	}

	return rval;
}


static int generate_encoder_decoder(causal_lm_t *causal_lm, const char *prompt, uint32_t other_input_bitmap, size_t position_begin)
{
	int rval = 0;
	std::vector<int32_t> tokens;
	ea_tensor_t *input_embeds = NULL;
	size_t shape[EA_DIM];
	uint8_t *src = NULL, *dst = NULL;
	size_t pitch;
	ea_tensor_t *sharing_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;
	const decoder_layers_cross_attention_inputs_t *cross_attention_inputs = NULL;
	size_t encoder_seq_len;
	size_t token_idx, token_count;
	uint16_t *data = NULL;
	unsigned long start_time_us;

	do {
		EA_R_ASSERT(causal_lm->image_encoder != NULL);

		cross_attention_inputs = decoder_layer_cross_attention_inputs(causal_lm->decoder_layers);

		if (other_input_bitmap & CAUSAL_LM_INPUT_TYPE_IMAGE) {
			start_time_us = ea_gettime_us();
			EA_R_OK(ea_net_forward(causal_lm->image_encoder, 1)); // output to input_embeds of language encoder
			causal_lm->performance.image_encoder_time_us = ea_gettime_us() - start_time_us;
		}

		start_time_us = ea_gettime_us();

		tokens = causal_lm->tokenizer->Encode(std::string(CAUSAL_LM_ENCODER_TOKEN_BOS) + \
			prompt + std::string(CAUSAL_LM_ENCODER_TOKEN_EOS));
		encoder_seq_len = causal_lm->image_num_position_embeddings + tokens.size();

		causal_lm->performance.tokenize_time_us = ea_gettime_us() - start_time_us;

		start_time_us = ea_gettime_us();

		sharing_tensor = causal_lm->encoder_input_embeds;
		shared_tensor = new_shared_tensor_from_hidden_states(sharing_tensor, causal_lm->image_num_position_embeddings, tokens.size());
		EA_R_ASSERT(shared_tensor != NULL);

		pitch = ea_tensor_pitch(causal_lm->encoder_token_embedding);
		src = (uint8_t *)ea_tensor_data_for_read(causal_lm->encoder_token_embedding, EA_CPU);
		dst = (uint8_t *)ea_tensor_data_for_write(shared_tensor, EA_CPU);
		for (token_idx = 0; token_idx < tokens.size(); ++token_idx) {
			memcpy(dst + token_idx * pitch, src + tokens[token_idx] * pitch, pitch);
		}

		fill_encoder_attention_mask(causal_lm->encoder_attention_mask,
			causal_lm->encoder_last_seq_len, encoder_seq_len);
		causal_lm->encoder_last_seq_len = encoder_seq_len;
#if 0 // for debug
		{
			size_t shape[EA_DIM] = {1, 1, 145, 768};
			ea_tensor_t *dst = ea_net_input(causal_lm->language_encoder, "input_embeds");
			ea_tensor_t *src = ea_tensor_new_from_file(EA_F16, shape, "pc_image_embeds.bin");
			EA_R_ASSERT(src != NULL);
			uint8_t *dst_u8 = (uint8_t *)ea_tensor_data_for_write(dst, EA_CPU);
			uint8_t *src_u8 = (uint8_t *)ea_tensor_data_for_read(src, EA_CPU);
			EA_R_ASSERT(ea_tensor_shape(dst)[EA_H] >= ea_tensor_shape(src)[EA_H]);
			EA_R_ASSERT(ea_tensor_shape(dst)[EA_W] == ea_tensor_shape(src)[EA_W]);
			for (size_t h = 0; h < ea_tensor_shape(src)[EA_H]; ++h) {
				memcpy(dst_u8 + h * ea_tensor_pitch(dst),
					src_u8 + h * ea_tensor_pitch(src),
					ea_tensor_shape(src)[EA_W] * 2);
			}
		}
#endif

		EA_R_OK(ea_net_forward(causal_lm->language_encoder, 1)); // position_embeds input is set in config_encoder_position_embedding()

#if 0
		{
			ea_tensor_tofile(ea_net_output_by_index(causal_lm->image_encoder, 0), "image_embeds.bin", 0);
			ea_tensor_tofile(ea_net_input(causal_lm->language_encoder, "input_embeds"), "encoder_input_embeds.bin", 0);
			ea_tensor_tofile(ea_net_input(causal_lm->language_encoder, "position_embeds"), "encoder_position_embeds.bin", 0);
			ea_tensor_tofile(ea_net_input(causal_lm->language_encoder, "attention_mask"), "encoder_attention_mask.bin", 0);
			exit(0);
		}
#endif

		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 1;
		shape[EA_W] = ea_tensor_shape(causal_lm->decoder_token_embedding)[EA_W];
		pitch = ea_tensor_pitch(causal_lm->decoder_token_embedding);
		input_embeds = ea_tensor_new(ea_tensor_dtype(causal_lm->decoder_token_embedding), shape, pitch);
		EA_R_ASSERT(input_embeds != NULL);
		EA_R_OK(ea_tensor_set_data_format(input_embeds, ea_tensor_data_format(causal_lm->decoder_token_embedding)));

		src = (uint8_t *)ea_tensor_data_for_read(causal_lm->decoder_token_embedding, EA_CPU);
		dst = (uint8_t *)ea_tensor_data_for_write(input_embeds, EA_CPU);
		memcpy(dst, src + causal_lm->eos_token_id * pitch, pitch);

		pitch = ea_tensor_pitch(cross_attention_inputs->cross_attention_mask);
		src = (uint8_t *)ea_tensor_data_for_read(causal_lm->encoder_attention_mask, EA_CPU);
		dst = (uint8_t *)ea_tensor_data_for_write(cross_attention_inputs->cross_attention_mask, EA_CPU);
		memcpy(dst, src, pitch);
		token_count = 1;
#if 0
		{
			show_tensor_info(cross_attention_inputs->cross_attention_mask);
			show_tensor_info(cross_attention_inputs->cross_attention_past_key_states);
			show_tensor_info(cross_attention_inputs->cross_attention_past_value_states);
			ea_tensor_tofile(cross_attention_inputs->cross_attention_mask, "cross_attention_mask.bin", 0);
			ea_tensor_tofile(cross_attention_inputs->cross_attention_past_key_states, "cross_attention_past_key_states.bin", 0);
			ea_tensor_tofile(cross_attention_inputs->cross_attention_past_value_states, "cross_attention_past_value_states.bin", 0);
			std::cout << "position_begin: " << position_begin << std::endl;
			exit(0);
		}
#endif
		{
			std::unique_lock<std::mutex> lock(causal_lm->decoding_mutex);

			EA_R_OK(entry_forward(causal_lm, position_begin, token_count, input_embeds));
			EA_R_OK(decoder_layers_forward(causal_lm->decoder_layers, position_begin, token_count, input_embeds));
			EA_R_OK(head_forward(causal_lm, token_count, input_embeds));

			data = (uint16_t *)ea_tensor_data_for_read(causal_lm->next_tokens_output, EA_CPU);
			causal_lm->decoding_first_token_id = data[0];
			causal_lm->decoding_postion_begin = position_begin + token_count;
			causal_lm->decoding_ready = true;
			causal_lm->decoding_done = false;
			causal_lm->cond_var.notify_one();
		}

		causal_lm->performance.prefill_time_us = ea_gettime_us() - start_time_us;
		causal_lm->performance.prefill_token_num = encoder_seq_len + token_count;
		ea_tensor_free(input_embeds);
		input_embeds = NULL;
	} while (0);

	if (rval < 0) {
		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}

		if (input_embeds) {
			ea_tensor_free(input_embeds);
		}
	}

	return rval;
}

int causal_lm_generate_new(causal_lm_t *causal_lm, const char *prompt, uint32_t other_input_bitmap)
{
	int rval = 0;

	do {
		EA_R_ASSERT(causal_lm != NULL);

		if (causal_lm->language_encoder == NULL) {
			EA_R_OK(generate_decoder(causal_lm, prompt, other_input_bitmap, causal_lm->static_prefill_num));
		} else {
			EA_R_OK(generate_encoder_decoder(causal_lm, prompt, other_input_bitmap, causal_lm->static_prefill_num));
		}
	} while (0);

	return rval;
}

int causal_lm_generate_continue(causal_lm_t *causal_lm, const char *prompt, uint32_t other_input_bitmap)
{
	int rval = 0;

	do {
		EA_R_ASSERT(causal_lm != NULL);

		if (causal_lm->language_encoder == NULL) {
			EA_R_OK(generate_decoder(causal_lm, prompt, other_input_bitmap, causal_lm->decoding_postion_begin));
		} else {
			EA_R_OK(generate_encoder_decoder(causal_lm, prompt, other_input_bitmap, causal_lm->static_prefill_num));
		}
	} while (0);

	return rval;
}

const char *causal_lm_next_text(causal_lm_t *causal_lm)
{
	const char *next_text = NULL;

	do {
		std::unique_lock<std::mutex> lock(causal_lm->data_mutex);

		causal_lm->cond_var.wait(lock, [=]{ return causal_lm->decoding_output_token_ids.size() || causal_lm->decoding_done; });

		if (causal_lm->decoding_output_token_ids.size() > 0) {
			causal_lm->decoding_text = causal_lm->tokenizer->Decode(causal_lm->decoding_output_token_ids);
			causal_lm->decoding_output_token_ids.clear();
			next_text = causal_lm->decoding_text.c_str();
		} else if (!causal_lm->decoding_done) {
			next_text = "<error>";
		}
	} while (0);

	return next_text;
}

const causal_lm_performance_t *causal_lm_performance(causal_lm_t *causal_lm)
{
	return &causal_lm->performance;
}
