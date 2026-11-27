/*******************************************************************************
 * decoder_layers.cpp
 *
 * History:
 *  2024/07/11 - [Du You] created
 *  2024/10/22 - [Du You] modified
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
#include <wchar.h>

#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <sstream>
#include <limits>

#include <sys/stat.h>
#include <dirent.h>

#include <core/eazyai_core.h>
#include <decoder_layers.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef std::map<size_t, ea_net_t *> seq_len_net_pairs_t; // the iteration of map is sorted by key
typedef std::map<size_t, ea_net_t *> position_num_net_pairs_t;

typedef struct net_info_s {
	size_t seq_len;
	size_t position_num;
	unsigned long forward_time_us;
} net_info_t;

typedef struct decoder_layers_s {
	size_t num_hidden_layers;
	size_t max_position_embeddings;
	std::map<ea_net_t *, net_info_t> nets;
	std::map<std::string, std::vector<ea_tensor_t *>> weight_named_layer_shared_tensors;
	std::map<std::string, ea_tensor_t *> rotary_named_sharing_tensors;
	std::map<std::string, std::vector<ea_tensor_t *>> past_named_sharing_tensors;
	std::vector<ea_tensor_t *> tensors_in_map;
	ea_tensor_t *attention_mask_sharing_tensor;
	std::map<std::string, std::string> kv_name_map;
	std::vector<std::pair<std::string, std::string>> kv_name_pairs;
	ea_tensor_t *cross_attention_mask_sharing_tensor;
	std::map<std::string, ea_tensor_t *> cross_attention_past_named_sharing_tensors;
	decoder_layers_cross_attention_inputs_t cross_attention_inputs;
	decoder_layers_s()
	{
		num_hidden_layers = 0;
		max_position_embeddings = 0;
		attention_mask_sharing_tensor = NULL;
		cross_attention_mask_sharing_tensor = NULL;
		memset(&cross_attention_inputs, 0, sizeof(decoder_layers_cross_attention_inputs_t));
		kv_name_map[DECODER_LAYERS_OUTPUT_NAME_KEY_STATES] = DECODER_LAYERS_INPUT_NAME_PAST_KEY_STATES;
		kv_name_map[DECODER_LAYERS_OUTPUT_NAME_VALUE_STATES] = DECODER_LAYERS_INPUT_NAME_PAST_VALUE_STATES;
		kv_name_map[DECODER_LAYERS_OUTPUT_NAME_KEY_SCALES] = DECODER_LAYERS_INPUT_NAME_PAST_KEY_SCALES;
		kv_name_map[DECODER_LAYERS_OUTPUT_NAME_VALUE_SCALES] = DECODER_LAYERS_INPUT_NAME_PAST_VALUE_SCALES;
	}
} decoder_layers_t;

static size_t get_net_seq_len(ea_net_t *net)
{
	int rval = 0;
	size_t seq_len = 0;
	ea_tensor_t *input = NULL;

	do {
		input = ea_net_input(net, DECODER_LAYERS_INPUT_NAME_HIDDEN_STATES);
		EA_R_ASSERT(input != NULL);
		seq_len = ea_tensor_shape(input)[EA_H];
		(void)rval;
	} while (0);

	return seq_len;
}

static size_t get_net_position_num(ea_net_t *net)
{
	int rval = 0;
	size_t position_num = 0;
	ea_tensor_t *input = NULL;

	do {
		input = ea_net_input(net, DECODER_LAYERS_INPUT_NAME_ATTENTION_MASK);
		EA_R_ASSERT(input != NULL);
		position_num = ea_tensor_shape(input)[EA_W];
		(void)rval;
	} while (0);

	return position_num;
}

static size_t get_tensor_element_size(ea_tensor_t *tensor)
{
	int8_t datasize = ea_tensor_data_format(tensor)->datasize;

	return (size_t)(std::pow(2, datasize));
}

static ea_tensor_t *new_shared_tensor_from_rotary(ea_tensor_t *tensor, size_t position_begin, size_t seq_len)
{
	int rval = 0;
	const size_t *shape = NULL;
	ea_tensor_t *new_tensor = NULL;
	ea_roi_t roi;

	do {
		shape = ea_tensor_shape(tensor);

		roi.y = (int)position_begin;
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

static ea_tensor_t *new_shared_tensor_from_past_for_input(ea_tensor_t *tensor, size_t position_num)
{
	int rval = 0;
	const size_t *shape = NULL;
	ea_tensor_t *new_tensor = NULL;
	ea_roi_t roi;

	do {
		shape = ea_tensor_shape(tensor);

		roi.y = 0;
		roi.x = 0;
		roi.h = (int)shape[EA_H];
		roi.w = (int)position_num;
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

static ea_tensor_t *new_shared_tensor_from_cross_attention_past_for_input(ea_tensor_t *tensor, size_t n, size_t layer_idx)
{
	int rval = 0;
	ea_tensor_t *new_tensor = NULL;

	do {
		new_tensor = ea_tensor_new_from_other_sub(tensor, n * layer_idx, n * (layer_idx + 1));
		EA_R_ASSERT(new_tensor != NULL);
	} while (0);

	if (rval < 0) {
		if (new_tensor) {
			ea_tensor_free(new_tensor);
		}
	}

	return new_tensor;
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

static ea_tensor_t *new_shared_tensor_from_past_for_output(ea_tensor_t *tensor, size_t position_begin, size_t seq_len)
{
	int rval = 0;
	const size_t *shape = NULL;
	ea_tensor_t *new_tensor = NULL;
	ea_roi_t roi;

	do {
		shape = ea_tensor_shape(tensor);

		roi.y = 0;
		roi.x = position_begin;
		roi.h = (int)shape[EA_H];
		roi.w = (int)seq_len;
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

static ea_tensor_t *new_shared_tensor_from_attention_mask(ea_tensor_t *tensor,
	size_t position_begin, size_t seq_len, size_t position_num)
{
	int rval = 0;
	const size_t *shape = NULL;
	ea_tensor_t *new_tensor = NULL;
	ea_roi_t roi;

	do {
		shape = ea_tensor_shape(tensor);

		roi.y = position_begin;
		roi.x = 0;
		roi.h = (int)seq_len;
		roi.w = (int)position_num;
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

static bool is_weight_input(const std::string &name)
{
	std::vector<std::string> non_weight_names = {
		DECODER_LAYERS_INPUT_NAME_HIDDEN_STATES,
		DECODER_LAYERS_INPUT_NAME_ATTENTION_MASK,
		DECODER_LAYERS_INPUT_NAME_ROTARY_COS,
		DECODER_LAYERS_INPUT_NAME_ROTARY_SIN,
		DECODER_LAYERS_INPUT_NAME_PAST_KEY_STATES,
		DECODER_LAYERS_INPUT_NAME_PAST_KEY_SCALES,
		DECODER_LAYERS_INPUT_NAME_PAST_VALUE_STATES,
		DECODER_LAYERS_INPUT_NAME_PAST_VALUE_SCALES,
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_MASK,
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_KEY_STATES,
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_KEY_SCALES,
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_VALUE_STATES,
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_VALUE_SCALES,
	};

	auto it = std::find(non_weight_names.begin(), non_weight_names.end(), name);
	return it == non_weight_names.end();
}

static bool is_rotary_input(const std::string &name)
{
	std::vector<std::string> rotary_names = {
		DECODER_LAYERS_INPUT_NAME_ROTARY_COS,
		DECODER_LAYERS_INPUT_NAME_ROTARY_SIN,
	};

	auto it = std::find(rotary_names.begin(), rotary_names.end(), name);
	return it != rotary_names.end();
}

static bool is_attention_mask_input(const std::string &name)
{
	return name == DECODER_LAYERS_INPUT_NAME_ATTENTION_MASK;
}

static bool is_cross_attention_mask_input(const std::string &name)
{
	return name == DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_MASK;
}

static bool is_past_input(const std::string &name)
{
	std::vector<std::string> past_names = {
		DECODER_LAYERS_INPUT_NAME_PAST_KEY_STATES,
		DECODER_LAYERS_INPUT_NAME_PAST_KEY_SCALES,
		DECODER_LAYERS_INPUT_NAME_PAST_VALUE_STATES,
		DECODER_LAYERS_INPUT_NAME_PAST_VALUE_SCALES,
	};

	auto it = std::find(past_names.begin(), past_names.end(), name);
	return it != past_names.end();
}

static bool is_cross_attention_past_input(const std::string &name)
{
	std::vector<std::string> past_names = {
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_KEY_STATES,
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_KEY_SCALES,
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_VALUE_STATES,
		DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_VALUE_SCALES,
	};

	auto it = std::find(past_names.begin(), past_names.end(), name);
	return it != past_names.end();
}

static bool is_kv_output(const std::string &name)
{
	std::vector<std::string> kv_names = {
		DECODER_LAYERS_OUTPUT_NAME_KEY_STATES,
		DECODER_LAYERS_OUTPUT_NAME_VALUE_STATES,
		DECODER_LAYERS_OUTPUT_NAME_KEY_SCALES,
		DECODER_LAYERS_OUTPUT_NAME_VALUE_SCALES,
	};

	auto it = std::find(kv_names.begin(), kv_names.end(), name);
	return it != kv_names.end();
}

static int config_weight(decoder_layers_t *decoder_layers, const char *dir_tensor, ea_net_t *net)
{
	int rval = 0;
	const char *name = NULL;
	int i, num;
	size_t layer_idx;
	std::vector<std::string> file_paths;
	std::string file_path;
	size_t file_size;
	ea_tensor_t *input_tensor = NULL;
	size_t input_size;
	ea_data_type_t input_dtype;
	const size_t *input_shape = NULL;
	ea_tensor_t *sharing_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;
	size_t new_shape[EA_DIM];
	size_t num_hidden_layers;
	std::vector<ea_tensor_t *> tensors_in_map;

	do {
		num = ea_net_input_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_input_name(net, i);
			if (!is_weight_input(std::string(name))) {
				continue;
			}

			if (decoder_layers->weight_named_layer_shared_tensors.count(std::string(name)) > 0) { // weight tensor is already allocated
				EA_R_OK(ea_net_update_input(net, name, decoder_layers->weight_named_layer_shared_tensors[std::string(name)][0]));
				continue;
			}

			input_tensor = ea_net_input(net, name);
			EA_R_ASSERT(input_tensor != NULL);
			input_shape = ea_tensor_shape(input_tensor);
			EA_R_ASSERT(input_shape[EA_N] == 1);
			input_size = ea_tensor_size(input_tensor);
			input_dtype = ea_tensor_dtype(input_tensor);

			file_paths = find_files(dir_tensor, name);
			EA_R_ASSERT(file_paths.size() == 1);
			file_path = file_paths[0];
			file_size = get_file_size(file_path.c_str());
			EA_R_ASSERT((file_size % input_size) == 0);

			EA_R_ASSERT(file_size % input_size == 0);
			num_hidden_layers = file_size / input_size;
			if (decoder_layers->num_hidden_layers == 0) {
				decoder_layers->num_hidden_layers = num_hidden_layers;
			}
			EA_R_ASSERT(decoder_layers->num_hidden_layers == num_hidden_layers);

			new_shape[EA_N] = num_hidden_layers;
			new_shape[EA_C] = input_shape[EA_C];
			new_shape[EA_H] = input_shape[EA_H];
			new_shape[EA_W] = input_shape[EA_W];
			sharing_tensor = ea_tensor_new(input_dtype, new_shape, 0);
			EA_R_ASSERT(sharing_tensor != NULL);
			tensors_in_map.push_back(sharing_tensor);
			EA_R_OK(ea_tensor_set_data_format(sharing_tensor, ea_tensor_data_format(input_tensor)));
			EA_R_ASSERT(file_size == ea_tensor_size(sharing_tensor));
			EA_R_OK(read_file(file_path.c_str(), sharing_tensor));
			for (layer_idx = 0; layer_idx < num_hidden_layers; ++layer_idx) {
				shared_tensor = ea_tensor_new_from_other_sub(sharing_tensor, layer_idx, layer_idx + 1);
				EA_R_ASSERT(shared_tensor != NULL);
				tensors_in_map.push_back(shared_tensor);
				decoder_layers->weight_named_layer_shared_tensors[std::string(name)].push_back(shared_tensor);
			}
			EA_R_BREAK();

			EA_R_OK(ea_net_update_input(net, name, decoder_layers->weight_named_layer_shared_tensors[std::string(name)][0]));
		}
		EA_R_BREAK();

		decoder_layers->tensors_in_map.insert(decoder_layers->tensors_in_map.end(),
			tensors_in_map.begin(), tensors_in_map.end());
	} while (0);

	if (rval < 0) {
		for (auto &t : tensors_in_map) {
			ea_tensor_free(t);
		}

		tensors_in_map.clear();
	}

	return rval;
}

static int config_rotary(decoder_layers_t *decoder_layers, const char *dir_tensor, ea_net_t *net)
{
	int rval = 0;
	const char *name = NULL;
	int i, num;
	std::vector<std::string> file_paths;
	std::string file_path;
	size_t file_size;
	ea_tensor_t *input_tensor = NULL;
	size_t input_size;
	ea_data_type_t input_dtype;
	const size_t *input_shape = NULL;
	size_t seq_len;
	ea_tensor_t *sharing_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;
	size_t new_shape[EA_DIM];
	size_t max_position_embeddings;
	std::vector<ea_tensor_t *> tensors_in_map;

	do {
		num = ea_net_input_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_input_name(net, i);
			if (!is_rotary_input(std::string(name))) {
				continue;
			}

			input_tensor = ea_net_input(net, name);
			EA_R_ASSERT(input_tensor != NULL);
			input_shape = ea_tensor_shape(input_tensor);

			if (decoder_layers->rotary_named_sharing_tensors.count(std::string(name)) > 0) { // tensor is already allocated
				sharing_tensor = decoder_layers->rotary_named_sharing_tensors[std::string(name)];
				shared_tensor = new_shared_tensor_from_rotary(sharing_tensor, 0, input_shape[EA_H]);
				EA_R_ASSERT(shared_tensor != NULL);
				EA_R_OK(ea_net_update_input(net, name, shared_tensor));
				ea_tensor_free(shared_tensor);
				shared_tensor = NULL;
				continue;
			}

			seq_len = input_shape[EA_H];
			input_size = ea_tensor_size(input_tensor);
			input_dtype = ea_tensor_dtype(input_tensor);

			file_paths = find_files(dir_tensor, name);
			EA_R_ASSERT(file_paths.size() == 1);
			file_path = file_paths[0];
			file_size = get_file_size(file_path.c_str());
			EA_R_ASSERT((file_size % input_size) == 0);

			EA_R_ASSERT(file_size % (input_size / seq_len) == 0);
			max_position_embeddings = file_size / (input_size / seq_len);
			if (decoder_layers->max_position_embeddings == 0) {
				decoder_layers->max_position_embeddings = max_position_embeddings;
			}
			EA_R_ASSERT(decoder_layers->max_position_embeddings == max_position_embeddings);

			new_shape[EA_N] = input_shape[EA_N];
			new_shape[EA_C] = input_shape[EA_C];
			new_shape[EA_H] = max_position_embeddings;
			new_shape[EA_W] = input_shape[EA_W];
			sharing_tensor = ea_tensor_new(input_dtype, new_shape, 0);
			EA_R_ASSERT(sharing_tensor != NULL);
			tensors_in_map.push_back(sharing_tensor);
			EA_R_OK(ea_tensor_set_data_format(sharing_tensor, ea_tensor_data_format(input_tensor)));
			EA_R_ASSERT(file_size == ea_tensor_size(sharing_tensor));
			EA_R_OK(read_file(file_path.c_str(), sharing_tensor));

			decoder_layers->rotary_named_sharing_tensors[std::string(name)] = sharing_tensor;
			shared_tensor = new_shared_tensor_from_rotary(sharing_tensor, 0, input_shape[EA_H]);
			EA_R_ASSERT(shared_tensor != NULL);
			EA_R_OK(ea_net_update_input(net, name, shared_tensor));
			ea_tensor_free(shared_tensor);
			shared_tensor = NULL;
		}
		EA_R_BREAK();

		decoder_layers->tensors_in_map.insert(decoder_layers->tensors_in_map.end(),
			tensors_in_map.begin(), tensors_in_map.end());
	} while (0);

	if (rval < 0) {
		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}

		for (auto &t : tensors_in_map) {
			ea_tensor_free(t);
		}

		tensors_in_map.clear();
	}

	return rval;
}

static int config_attention_mask(decoder_layers_t *decoder_layers, const char *dir_tensor, ea_net_t *net)
{
	int rval = 0;
	const char *name = NULL;
	int i, num;
	std::vector<std::string> file_paths;
	std::string file_path;
	size_t file_size;
	ea_tensor_t *input_tensor = NULL;
	ea_data_type_t input_dtype;
	const size_t *input_shape = NULL;
	ea_tensor_t *sharing_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;
	size_t new_shape[EA_DIM];
	size_t max_position_embeddings;

	do {
		num = ea_net_input_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_input_name(net, i);
			if (!is_attention_mask_input(std::string(name))) {
				continue;
			}

			input_tensor = ea_net_input(net, name);
			EA_R_ASSERT(input_tensor != NULL);
			input_shape = ea_tensor_shape(input_tensor);

			if (decoder_layers->attention_mask_sharing_tensor != NULL) { // tensor is already allocated
				sharing_tensor = decoder_layers->attention_mask_sharing_tensor;
				shared_tensor = new_shared_tensor_from_attention_mask(sharing_tensor, 0, input_shape[EA_H], input_shape[EA_W]);
				EA_R_ASSERT(shared_tensor != NULL);
				EA_R_OK(ea_net_update_input(net, name, shared_tensor));
				ea_tensor_free(shared_tensor);
				shared_tensor = NULL;
				break; // only 1 attention_mask input
			}

			input_dtype = ea_tensor_dtype(input_tensor);

			file_paths = find_files(dir_tensor, name);
			EA_R_ASSERT(file_paths.size() == 1);
			file_path = file_paths[0];
			file_size = get_file_size(file_path.c_str());

			max_position_embeddings = (size_t)(std::sqrt(file_size / get_tensor_element_size(input_tensor)));
			EA_R_ASSERT(max_position_embeddings * max_position_embeddings * get_tensor_element_size(input_tensor) == file_size);
			if (decoder_layers->max_position_embeddings == 0) {
				decoder_layers->max_position_embeddings = max_position_embeddings;
			}
			EA_R_ASSERT(decoder_layers->max_position_embeddings == max_position_embeddings);

			new_shape[EA_N] = input_shape[EA_N];
			new_shape[EA_C] = input_shape[EA_C];
			new_shape[EA_H] = max_position_embeddings;
			new_shape[EA_W] = max_position_embeddings;
			sharing_tensor = ea_tensor_new(input_dtype, new_shape, 0);
			EA_R_ASSERT(sharing_tensor != NULL);
			decoder_layers->attention_mask_sharing_tensor = sharing_tensor;
			EA_R_OK(ea_tensor_set_data_format(sharing_tensor, ea_tensor_data_format(input_tensor)));
			EA_R_ASSERT(file_size == ea_tensor_size(sharing_tensor));
			EA_R_OK(read_file(file_path.c_str(), sharing_tensor));

			shared_tensor = new_shared_tensor_from_attention_mask(sharing_tensor, 0, input_shape[EA_H], input_shape[EA_W]);
			EA_R_ASSERT(shared_tensor != NULL);
			EA_R_OK(ea_net_update_input(net, name, shared_tensor));
			ea_tensor_free(shared_tensor);
			shared_tensor = NULL;
			break; // only 1 attention_mask input
		}
		EA_R_BREAK();
	} while (0);

	if (rval < 0) {
		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}

		if (decoder_layers->attention_mask_sharing_tensor) {
			ea_tensor_free(decoder_layers->attention_mask_sharing_tensor);
			decoder_layers->attention_mask_sharing_tensor = NULL;
		}
	}

	return rval;
}

static int config_cross_attention_mask(decoder_layers_t *decoder_layers, ea_net_t *net)
{
	int rval = 0;
	const char *name = NULL;
	int i, num;
	ea_tensor_t *input_tensor = NULL;
	ea_data_type_t input_dtype;
	const size_t *input_shape = NULL;
	ea_tensor_t *sharing_tensor = NULL;

	do {
		EA_R_ASSERT(decoder_layers->attention_mask_sharing_tensor != NULL); // config attention_mask first

		num = ea_net_input_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_input_name(net, i);
			if (!is_cross_attention_mask_input(std::string(name))) {
				continue;
			}

			if (decoder_layers->cross_attention_mask_sharing_tensor != NULL) { // tensor is already allocated
				sharing_tensor = decoder_layers->cross_attention_mask_sharing_tensor;
				EA_R_OK(ea_net_update_input(net, name, sharing_tensor));
				break; // only 1 attention_mask input
			}

			input_tensor = ea_net_input(net, name);
			EA_R_ASSERT(input_tensor != NULL);
			input_shape = ea_tensor_shape(input_tensor);
			input_dtype = ea_tensor_dtype(input_tensor);

			sharing_tensor = ea_tensor_new(input_dtype, input_shape, 0);
			EA_R_ASSERT(sharing_tensor != NULL);
			decoder_layers->cross_attention_mask_sharing_tensor = sharing_tensor;
			EA_R_OK(ea_tensor_set_data_format(sharing_tensor, ea_tensor_data_format(input_tensor)));
			decoder_layers->cross_attention_inputs.cross_attention_mask = sharing_tensor;

			EA_R_OK(ea_net_update_input(net, name, sharing_tensor));
			break; // only 1 attention_mask input
		}
		EA_R_BREAK();
	} while (0);

	if (rval < 0) {
		if (decoder_layers->cross_attention_mask_sharing_tensor) {
			ea_tensor_free(decoder_layers->cross_attention_mask_sharing_tensor);
			decoder_layers->cross_attention_mask_sharing_tensor = NULL;
		}
	}

	return rval;
}

static int config_past(decoder_layers_t *decoder_layers, ea_net_t *net)
{
	int rval = 0;
	const char *name = NULL;
	int i, num;
	ea_tensor_t *input_tensor = NULL;
	ea_data_type_t input_dtype;
	const size_t *input_shape = NULL;
	ea_tensor_t *sharing_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;
	size_t new_shape[EA_DIM];
	std::vector<ea_tensor_t *> tensors_in_map;
	size_t layer_idx;

	do {
		num = ea_net_input_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_input_name(net, i);
			if (!is_past_input(std::string(name))) {
				continue;
			}

			input_tensor = ea_net_input(net, name);
			EA_R_ASSERT(input_tensor != NULL);
			input_shape = ea_tensor_shape(input_tensor);

			if (decoder_layers->past_named_sharing_tensors.count(std::string(name)) > 0) { // tensor is already allocated
				sharing_tensor = decoder_layers->past_named_sharing_tensors[std::string(name)][0];
				shared_tensor = new_shared_tensor_from_past_for_input(sharing_tensor, input_shape[EA_W]);
				EA_R_ASSERT(shared_tensor != NULL);
				EA_R_OK(ea_net_update_input(net, name, shared_tensor));
				ea_tensor_free(shared_tensor);
				shared_tensor = NULL;
				continue;
			}

			input_dtype = ea_tensor_dtype(input_tensor);

			EA_R_ASSERT(decoder_layers->max_position_embeddings > 0); // max_position_embeddings should have been set in other config_*()
			EA_R_ASSERT(decoder_layers->num_hidden_layers > 0);       // num_hidden_layers should have been set in other config_*()
			for (layer_idx = 0; layer_idx < decoder_layers->num_hidden_layers; ++layer_idx) {
				new_shape[EA_N] = input_shape[EA_N];
				new_shape[EA_C] = input_shape[EA_C];
				new_shape[EA_H] = input_shape[EA_H];
				new_shape[EA_W] = decoder_layers->max_position_embeddings;
				sharing_tensor = ea_tensor_new(input_dtype, new_shape, 0);
				EA_R_ASSERT(sharing_tensor != NULL);
				tensors_in_map.push_back(sharing_tensor);
				EA_R_OK(ea_tensor_set_data_format(sharing_tensor, ea_tensor_data_format(input_tensor)));
				memset(ea_tensor_data_for_write(sharing_tensor, EA_CPU), 0, ea_tensor_size(sharing_tensor));
				decoder_layers->past_named_sharing_tensors[std::string(name)].push_back(sharing_tensor);
			}

			sharing_tensor = decoder_layers->past_named_sharing_tensors[std::string(name)][0];
			shared_tensor = new_shared_tensor_from_past_for_input(sharing_tensor, input_shape[EA_W]);
			EA_R_ASSERT(shared_tensor != NULL);
			EA_R_OK(ea_net_update_input(net, name, shared_tensor));
			ea_tensor_free(shared_tensor);
			shared_tensor = NULL;
		}
		EA_R_BREAK();

		decoder_layers->tensors_in_map.insert(decoder_layers->tensors_in_map.end(),
			tensors_in_map.begin(), tensors_in_map.end());
	} while (0);

	if (rval < 0) {
		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}

		for (auto &t : tensors_in_map) {
			ea_tensor_free(t);
		}

		tensors_in_map.clear();
	}

	return rval;
}

static int config_cross_attention_past(decoder_layers_t *decoder_layers, ea_net_t *net)
{
	int rval = 0;
	const char *name = NULL;
	int i, num;
	ea_tensor_t *input_tensor = NULL;
	ea_data_type_t input_dtype;
	const size_t *input_shape = NULL;
	ea_tensor_t *sharing_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;
	size_t new_shape[EA_DIM];
	std::vector<ea_tensor_t *> tensors_in_map;

	do {
		num = ea_net_input_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_input_name(net, i);
			if (!is_cross_attention_past_input(std::string(name))) {
				continue;
			}

			input_tensor = ea_net_input(net, name);
			EA_R_ASSERT(input_tensor != NULL);
			input_shape = ea_tensor_shape(input_tensor);

			if (decoder_layers->cross_attention_past_named_sharing_tensors.count(std::string(name)) > 0) { // tensor is already allocated
				sharing_tensor = decoder_layers->cross_attention_past_named_sharing_tensors[std::string(name)];
				shared_tensor = new_shared_tensor_from_cross_attention_past_for_input(sharing_tensor, input_shape[EA_N], 0);
				EA_R_ASSERT(shared_tensor != NULL);
				EA_R_OK(ea_net_update_input(net, name, shared_tensor));
				ea_tensor_free(shared_tensor);
				shared_tensor = NULL;
				continue;
			}

			input_dtype = ea_tensor_dtype(input_tensor);

			EA_R_ASSERT(decoder_layers->num_hidden_layers > 0);       // num_hidden_layers should have been set in other config_*()
			new_shape[EA_N] = input_shape[EA_N] * decoder_layers->num_hidden_layers;
			new_shape[EA_C] = input_shape[EA_C];
			new_shape[EA_H] = input_shape[EA_H];
			new_shape[EA_W] = input_shape[EA_W];
			sharing_tensor = ea_tensor_new(input_dtype, new_shape, 0);
			EA_R_ASSERT(sharing_tensor != NULL);
			EA_R_OK(ea_tensor_set_data_format(sharing_tensor, ea_tensor_data_format(input_tensor)));
			memset(ea_tensor_data_for_write(sharing_tensor, EA_CPU), 0, ea_tensor_size(sharing_tensor));
			decoder_layers->cross_attention_past_named_sharing_tensors[std::string(name)] = sharing_tensor;
			tensors_in_map.push_back(sharing_tensor);

			shared_tensor = new_shared_tensor_from_cross_attention_past_for_input(sharing_tensor, input_shape[EA_N], 0);
			EA_R_ASSERT(shared_tensor != NULL);
			EA_R_OK(ea_net_update_input(net, name, shared_tensor));
			ea_tensor_free(shared_tensor);
			shared_tensor = NULL;
		}
		EA_R_BREAK();

		decoder_layers->tensors_in_map.insert(decoder_layers->tensors_in_map.end(),
			tensors_in_map.begin(), tensors_in_map.end());

		for (auto &[name, tensor] : decoder_layers->cross_attention_past_named_sharing_tensors) {
			if (name == DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_KEY_STATES) {
				decoder_layers->cross_attention_inputs.cross_attention_past_key_states = tensor;
			} else if (name == DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_KEY_SCALES) {
				decoder_layers->cross_attention_inputs.cross_attention_past_key_scales = tensor;
			} else if (name == DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_VALUE_STATES) {
				decoder_layers->cross_attention_inputs.cross_attention_past_value_states = tensor;
			} else if (name == DECODER_LAYERS_INPUT_NAME_CROSS_ATTENTION_PAST_VALUE_SCALES) {
				decoder_layers->cross_attention_inputs.cross_attention_past_value_scales = tensor;
			}
		}
	} while (0);

	if (rval < 0) {
		if (shared_tensor) {
			ea_tensor_free(shared_tensor);
		}

		if (sharing_tensor) {
			ea_tensor_free(sharing_tensor);
		}
	}

	return rval;
}

static int config_hidden_states(decoder_layers_t *decoder_layers, ea_net_t *net)
{
	int rval = 0;
	ea_tensor_t *input_tensor = NULL;

	(void)decoder_layers;

	do {
		input_tensor = ea_net_input(net, DECODER_LAYERS_INPUT_NAME_HIDDEN_STATES);
		EA_R_ASSERT(input_tensor != NULL);
		memset(ea_tensor_data_for_write(input_tensor, EA_CPU), 0, ea_tensor_size(input_tensor));
	} while (0);

	return rval;
}

static int config_output(decoder_layers_t *decoder_layers, ea_net_t *net)
{
	int rval = 0;
	int i, num;
	const char *name = NULL;
	std::string past_name;
	ea_tensor_t *output_tensor = NULL;
	const size_t *output_shape = NULL;
	ea_tensor_t *sharing_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;

	do {
		name = DECODER_LAYERS_OUTPUT_NAME_HIDDEN_STATES_OUT;
		output_tensor = ea_net_output(net, name);
		EA_R_ASSERT(output_tensor != NULL);

		num = ea_net_output_num(net);
		for (i = 0; i < num; ++i) {
			name = ea_net_output_name(net, i);
			if (!is_kv_output(std::string(name))) {
				continue;
			}

			output_tensor = ea_net_output(net, name);
			EA_R_ASSERT(output_tensor != NULL);
			output_shape = ea_tensor_shape(output_tensor);
			past_name = decoder_layers->kv_name_map[name];
			if (decoder_layers->kv_name_pairs.size() < (size_t)num) {
				decoder_layers->kv_name_pairs.push_back({name, past_name});
			}

			EA_R_ASSERT(decoder_layers->past_named_sharing_tensors.count(past_name) > 0);
			sharing_tensor = decoder_layers->past_named_sharing_tensors[past_name][0];
			shared_tensor = new_shared_tensor_from_past_for_output(sharing_tensor, 0, output_shape[EA_W]);
			EA_R_ASSERT(shared_tensor != NULL);
			EA_R_OK(ea_net_update_output(net, name, shared_tensor));
			ea_tensor_free(shared_tensor);
			shared_tensor = NULL;
		}
	} while (0);

	return rval;
}

static ea_net_t *find_proper_net(decoder_layers_t *decoder_layers,
	size_t position_begin, size_t seq_len)
{
	int rval = 0;
	size_t required_position_num = position_begin + seq_len;
	unsigned long min_time_us = std::numeric_limits<unsigned long>::max();
	unsigned long eval_time_us;
	ea_net_t *found_net = NULL;

	do {
		EA_R_ASSERT(required_position_num <= decoder_layers->max_position_embeddings);

		for (auto &[net, net_info] : decoder_layers->nets) {
#if 0
			if (seq_len == 1 && net_info.seq_len != 1) {
				continue;
			}
#endif
			if (net_info.position_num >= required_position_num) {
				eval_time_us = (unsigned long)(std::ceil(float(seq_len) / float(net_info.seq_len)) * net_info.forward_time_us);
				if (eval_time_us < min_time_us) {
					found_net = net;
					min_time_us = eval_time_us;
				}
			}
		}

		EA_R_ASSERT(found_net != NULL); // maybe there are no seq_len=1 net for this position
	} while (0);

	if (rval < 0) {
		found_net = NULL;
	}

	return found_net;
}

static void internal_free(decoder_layers_t *decoder_layers)
{
	if (decoder_layers) {
		for (auto &[net, info]: decoder_layers->nets) {
			if (net) {
				ea_net_free(net);
			}
		}

		decoder_layers->nets.clear();

		for (auto &t : decoder_layers->tensors_in_map) {
			ea_tensor_free(t);
		}

		decoder_layers->tensors_in_map.clear();

		if (decoder_layers->attention_mask_sharing_tensor) {
			ea_tensor_free(decoder_layers->attention_mask_sharing_tensor);
		}

		if (decoder_layers->cross_attention_mask_sharing_tensor) {
			ea_tensor_free(decoder_layers->cross_attention_mask_sharing_tensor);
		}

		delete decoder_layers;
	}
}

decoder_layers_t *decoder_layers_new(const decoder_layers_params_t *params)
{
	int rval = 0;
	decoder_layers_t *decoder_layers = NULL;
	std::vector<std::string> file_paths;
	ea_net_t *net = NULL;
	ea_net_params_t net_params;
	std::set<std::string> input_names;
	std::set<std::string> output_names;
	const char *name;
	int i, num;
	net_info_t net_info;

	do {
		EA_R_ASSERT(params->dir_cavalry_binary != NULL);
		EA_R_ASSERT(params->dir_tensor != NULL);

		memset(&net_info, 0, sizeof(net_info_t));

		memset(&net_params, 0, sizeof(ea_net_params_t));
		net_params.nvp_affinity = 1;  // Layer has dependency relationship
		net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;

		decoder_layers = new decoder_layers_t();
		file_paths = find_files(params->dir_cavalry_binary, DECODER_LAYERS_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		EA_R_ASSERT(file_paths.size() > 0);
		for (auto &file_path : file_paths) { // load nets from cavalry binaries
			net = ea_net_new(&net_params);
			EA_R_ASSERT(net != NULL);
			EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, (void *)file_path.c_str(), 1));
			if (input_names.empty()) { // store io names
				num = ea_net_input_num(net);
				for (i = 0; i < num; ++i) {
					name = ea_net_input_name(net, i);
					input_names.insert(name);
				}
				num = ea_net_output_num(net);
				for (i = 0; i < num; ++i) {
					name = ea_net_output_name(net, i);
					output_names.insert(name);
				}
			} else { // check io names
				num = ea_net_input_num(net);
				EA_R_ASSERT((size_t)num == input_names.size());
				for (i = 0; i < num; ++i) {
					name = ea_net_input_name(net, i);
					EA_R_ASSERT(input_names.find(std::string(name)) != input_names.end());
				}
				EA_R_BREAK();
				num = ea_net_output_num(net);
				EA_R_ASSERT((size_t)num == output_names.size());
				for (i = 0; i < num; ++i) {
					name = ea_net_output_name(net, i);
					EA_R_ASSERT(output_names.find(std::string(name)) != output_names.end());
				}
				EA_R_BREAK();
			}

			EA_R_OK(ea_net_forward(net, 1));
			net_info.forward_time_us = ea_net_params(net)->vp_time_us;

			net_info.seq_len = get_net_seq_len(net);
			EA_R_ASSERT(net_info.seq_len > 0);
			net_info.position_num = get_net_position_num(net);
			EA_R_ASSERT(net_info.position_num > 0);

			EA_LOG_NOTICE("decoder_layers net seq_len: %lu, position_num: %lu, time: %lu us\n",
				net_info.seq_len, net_info.position_num, net_info.forward_time_us);

			EA_R_OK(config_weight(decoder_layers, params->dir_tensor, net));
			EA_R_ASSERT(decoder_layers->num_hidden_layers > 0); // should be set in config_weight()
			EA_R_OK(config_rotary(decoder_layers, params->dir_tensor, net));
			EA_R_ASSERT(decoder_layers->max_position_embeddings > 0); // should be set in config_rotary()
			EA_R_ASSERT(net_info.position_num <= decoder_layers->max_position_embeddings);
			EA_R_OK(config_attention_mask(decoder_layers, params->dir_tensor, net));
			EA_R_OK(config_cross_attention_mask(decoder_layers, net));
			EA_R_OK(config_past(decoder_layers, net));
			EA_R_OK(config_cross_attention_past(decoder_layers, net));
			EA_R_OK(config_hidden_states(decoder_layers, net));
			EA_R_OK(config_output(decoder_layers, net));
			decoder_layers->nets[net] = net_info;
		}
		EA_R_BREAK();
	} while (0);

	if (rval < 0) {
		if (decoder_layers) {
			internal_free(decoder_layers);
			decoder_layers = NULL;
		}
	}

	return decoder_layers;
}

void decoder_layers_free(decoder_layers_t *decoder_layers)
{
	if (decoder_layers) {
		internal_free(decoder_layers);
	}
}

#if 0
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

int decoder_layers_forward(decoder_layers_t *decoder_layers,
	size_t position_begin, size_t seq_len, ea_tensor_t *hidden_states_in_out)
{
	int rval = 0;
	ea_net_t *net = NULL;
	size_t net_seq_len;
	size_t net_position_num;
	size_t cur_position_begin;
	ssize_t remain_seq_len;
	size_t seq_offset;
	size_t layer_idx;
	ea_tensor_t *input_tensor = NULL;
	ea_tensor_t *shared_tensor = NULL;
	ea_tensor_t *sharing_tensor = NULL;

	do {
		EA_R_ASSERT(decoder_layers != NULL);
		EA_R_ASSERT(hidden_states_in_out != NULL);

		cur_position_begin = position_begin;
		remain_seq_len = seq_len;
		seq_offset = 0;
		while (remain_seq_len > 0) {
			net = find_proper_net(decoder_layers, cur_position_begin, remain_seq_len);
			EA_R_ASSERT(net != NULL);
			net_seq_len = get_net_seq_len(net);
			net_position_num = get_net_position_num(net);

			shared_tensor = new_shared_tensor_from_hidden_states(hidden_states_in_out,
				seq_offset, net_seq_len);
			EA_R_ASSERT(shared_tensor != NULL);
			EA_R_OK(ea_net_update_input(net, DECODER_LAYERS_INPUT_NAME_HIDDEN_STATES, shared_tensor));
			EA_R_OK(ea_net_update_output(net, DECODER_LAYERS_OUTPUT_NAME_HIDDEN_STATES_OUT, shared_tensor));
			ea_tensor_free(shared_tensor);
			shared_tensor = NULL;

			shared_tensor = new_shared_tensor_from_attention_mask(decoder_layers->attention_mask_sharing_tensor,
				cur_position_begin, net_seq_len, net_position_num);
			EA_R_ASSERT(shared_tensor != NULL);
			EA_R_OK(ea_net_update_input(net, DECODER_LAYERS_INPUT_NAME_ATTENTION_MASK, shared_tensor));
			ea_tensor_free(shared_tensor);
			shared_tensor = NULL;

			for (auto &[name, tensor] : decoder_layers->rotary_named_sharing_tensors) {
				shared_tensor = new_shared_tensor_from_rotary(tensor, cur_position_begin, net_seq_len);
				EA_R_ASSERT(shared_tensor != NULL);
				EA_R_OK(ea_net_update_input(net, name.c_str(), shared_tensor));
				ea_tensor_free(shared_tensor);
				shared_tensor = NULL;
			}
			EA_R_BREAK();

			for (layer_idx = 0; layer_idx < decoder_layers->num_hidden_layers; ++layer_idx) {
				for (auto &[name, v] : decoder_layers->weight_named_layer_shared_tensors) {
					EA_R_OK(ea_net_update_input(net, name.c_str(), v[layer_idx]));
				}
				EA_R_BREAK();

				for (auto &[name, v] : decoder_layers->past_named_sharing_tensors) {
					if (cur_position_begin == 0) {
						memset(ea_tensor_data_for_write(v[layer_idx], EA_CPU), 0, ea_tensor_size(v[layer_idx]));
					}

					shared_tensor = new_shared_tensor_from_past_for_input(v[layer_idx], net_position_num);
					EA_R_ASSERT(shared_tensor != NULL);
					EA_R_OK(ea_net_update_input(net, name.c_str(), shared_tensor));
					ea_tensor_free(shared_tensor);
					shared_tensor = NULL;
				}
				EA_R_BREAK();

				for (auto &[name, tensor] : decoder_layers->cross_attention_past_named_sharing_tensors) {
					input_tensor = ea_net_input(net, name.c_str());
					EA_R_ASSERT(input_tensor != NULL);
					shared_tensor = \
						new_shared_tensor_from_cross_attention_past_for_input(tensor,
							ea_tensor_shape(input_tensor)[EA_N], layer_idx);
					EA_R_ASSERT(shared_tensor != NULL);
					EA_R_OK(ea_net_update_input(net, name.c_str(), shared_tensor));
					ea_tensor_free(shared_tensor);
					shared_tensor = NULL;
				}
				EA_R_BREAK();

				for (auto &[name, past_name] : decoder_layers->kv_name_pairs) {
					sharing_tensor = decoder_layers->past_named_sharing_tensors[past_name][layer_idx];
					shared_tensor = new_shared_tensor_from_past_for_output(sharing_tensor, cur_position_begin, net_seq_len);
					EA_R_ASSERT(shared_tensor != NULL);
					EA_R_OK(ea_net_update_output(net, name.c_str(), shared_tensor));
					ea_tensor_free(shared_tensor);
					shared_tensor = NULL;
				}
				EA_R_BREAK();

				EA_R_OK(ea_net_forward(net, 1));
			}
			EA_R_BREAK();

#if 0
			ea_tensor_t *output = ea_net_output(net, "key_scales_output");
			ea_tensor_tofile(output, "dump_lay_output/key_scales_output.bin", 0);
			output = ea_net_output(net, "key_states_output");
			ea_tensor_tofile(output, "dump_lay_output/key_states_output.bin", 0);
			output = ea_net_output(net, "value_scales_output");
			ea_tensor_tofile(output, "dump_lay_output/value_scales_output.bin", 0);
			output = ea_net_output(net, "value_states_output");
			ea_tensor_tofile(output, "dump_lay_output/value_states_output.bin", 0);
			output = ea_net_output(net, "hidden_states_output");
			ea_tensor_tofile(output, "dump_lay_output/hidden_states_output.bin", 0);
			exit(0);
#endif

			remain_seq_len = (ssize_t)remain_seq_len - (ssize_t)net_seq_len;
			cur_position_begin += net_seq_len;
			seq_offset += net_seq_len;
		}
		EA_R_BREAK();
	} while (0);

	return rval;
}

size_t decoder_layer_max_position_embeddings(decoder_layers_t *decoder_layers)
{
	return decoder_layers->max_position_embeddings;
}

size_t decoder_layer_max_seq_len(decoder_layers_t *decoder_layers, size_t position_begin, size_t seq_len)
{
	size_t max_seq_len = 0;
	ea_net_t *net = find_proper_net(decoder_layers, position_begin, seq_len);

	if (net != NULL) {
		max_seq_len = decoder_layers->nets[net].seq_len;
#if 0 // for debug
		std::cout << "seq_len " << decoder_layers->nets[net].seq_len << std::endl;
		std::cout << "pos_num " << decoder_layers->nets[net].position_num << std::endl;
		std::cout << "time_us " << decoder_layers->nets[net].forward_time_us << std::endl;
#endif
	}

	return max_seq_len;
}

const decoder_layers_cross_attention_inputs_t *
decoder_layer_cross_attention_inputs(decoder_layers_t *decoder_layers)
{
	return &decoder_layers->cross_attention_inputs;
}
