/*******************************************************************************
 * moondream.cpp
 *
 * History:
 *  2025/03/13 - [Du You] created
 *  2025/04/17 - [Du You] modified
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <wchar.h>

#include <string>
#include <vector>
#include <cmath>
#include <sstream>
#include <iostream>

#include <sys/ioctl.h>
#include <sys/stat.h>
#include <dirent.h>

#include <core/eazyai_core.h>
#include <text_generation.h>
#include <moondream.h>

enum DecodingState {
	COORDINATE_DECODING,
	SIZE_DECODING,
};

struct moondream_s {
	text_generation_t *text_generation;

	ea_net_t *coordinate_encoder;
	ea_net_t *coordinate_decoder;
	ea_net_t *size_encoder;
	ea_net_t *size_decoder;

	size_t image_filled_positions;
	DecodingState decoding_state;
	std::vector<__fp16> coordinate_output;
	std::vector<__fp16> size_output;

	std::vector<std::pair<std::string, std::vector<moondream_point_t>>> detections;
	moondream_detections_t out_detections;

	moondream_s() {
		text_generation = NULL;
		coordinate_encoder = NULL;
		coordinate_decoder = NULL;
		size_encoder = NULL;
		size_decoder = NULL;
		image_filled_positions = 0;
		decoding_state = COORDINATE_DECODING;
		memset(&out_detections, 0, sizeof(moondream_detections_t));
	}
};
typedef struct moondream_s moondream_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);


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

static ea_net_t *config_net(const char *dir_cavalry_binary, const char *keywords)
{
	int rval = 0;
	std::vector<std::string> file_paths;
	std::string file_path;
	ea_net_params_t net_params;
	ea_net_t *net = NULL;

	do {
		memset(&net_params, 0, sizeof(ea_net_params_t));
		net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;

		file_paths = find_files(dir_cavalry_binary, keywords);
		if (file_paths.size() == 0) {
			break;
		}

		EA_R_ASSERT(file_paths.size() == 1);
		file_path = file_paths[0];

		net = ea_net_new(&net_params);
		EA_R_ASSERT(net != NULL);
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, (void *)file_path.c_str(), 1));
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
			net = NULL;
		}
	}

	return net;
}

void lm_head_cb(ea_tensor_t *hidden_states, void *arg)
{
	int rval = 0;
	moondream_t *model = (moondream_t *)arg;
	ea_net_t *net = NULL;
	ea_tensor_t *output_tensor = NULL;
	__fp16 *data = NULL;

	do {
		switch (model->decoding_state) {
		case COORDINATE_DECODING:
			net = model->coordinate_decoder;
			EA_R_OK(ea_net_update_input(net, ea_net_input_name(net, 0), hidden_states));
			EA_R_OK(ea_net_forward(net, 1));
			output_tensor = ea_net_output_by_index(net, 0);
			data = (__fp16 *)ea_tensor_data_for_read(output_tensor, EA_CPU);
			model->coordinate_output.push_back(data[0]);
			break;
		case SIZE_DECODING:
			net = model->size_decoder;
			EA_R_OK(ea_net_update_input(net, ea_net_input_name(net, 0), hidden_states));
			EA_R_OK(ea_net_forward(net, 1));
			output_tensor = ea_net_output_by_index(net, 0);
			data = (__fp16 *)ea_tensor_data_for_read(output_tensor, EA_CPU);
			model->size_output.push_back(data[0]);
			model->size_output.push_back(data[1]);
			break;
		default :
			break;
		}
		EA_R_BREAK();
	} while (0);

	return;
}

moondream_t *moondream_new(const moondream_params_t *params)
{
	int rval = 0;
	moondream_t *model = NULL;
	text_generation_params_t text_generation_params;

	do {
		model = new(std::nothrow) moondream_t();
		EA_R_ASSERT(model != NULL);

		model->coordinate_encoder = config_net(params->dir_cavalry_binary,
			MOONDREAM_COORDINATE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		EA_R_ASSERT(model->coordinate_encoder != NULL);
		model->coordinate_decoder = config_net(params->dir_cavalry_binary,
			MOONDREAM_COORDINATE_DECODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		EA_R_ASSERT(model->coordinate_decoder != NULL);
		model->size_encoder = config_net(params->dir_cavalry_binary,
			MOONDREAM_SIZE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		EA_R_ASSERT(model->size_encoder != NULL);
		model->size_decoder = config_net(params->dir_cavalry_binary,
			MOONDREAM_SIZE_DECODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS);
		EA_R_ASSERT(model->size_decoder != NULL);

		memset(&text_generation_params, 0, sizeof(text_generation_params_t));
		text_generation_params.dir_cavalry_binary = params->dir_cavalry_binary;
		text_generation_params.dir_tensor = params->dir_tensor;
		text_generation_params.path_tokenizer_json = params->path_tokenizer_json;
		model->text_generation = text_generation_new(&text_generation_params);
		EA_R_ASSERT(model->text_generation != NULL);
		EA_R_ASSERT(text_generation_image_tensor(model->text_generation) != NULL);
	} while (0);

	if (rval < 0) {
		if (model) {
			if (model->text_generation) {
				text_generation_free(model->text_generation);
				model->text_generation = NULL;
			}

			if (model->coordinate_encoder) {
				ea_net_free(model->coordinate_encoder);
				model->coordinate_encoder = NULL;
			}

			if (model->coordinate_decoder) {
				ea_net_free(model->coordinate_decoder);
				model->coordinate_decoder = NULL;
			}

			if (model->size_encoder) {
				ea_net_free(model->size_encoder);
				model->size_encoder = NULL;
			}

			if (model->size_decoder) {
				ea_net_free(model->size_decoder);
				model->size_decoder = NULL;
			}

			delete model;
			model = NULL;
		}
	}

	return model;
}

void moondream_free(moondream_t *model)
{
	if (model) {
		if (model->text_generation) {
			text_generation_free(model->text_generation);
			model->text_generation = NULL;
		}
	}
}

ea_tensor_t *moondream_image_tensor(moondream_t *model)
{
	return text_generation_image_tensor(model->text_generation);
}

int moondream_encode_image(moondream_t *model)
{
	int rval = 0;
	text_generation_decoder_fill_input_t fill_input;

	do {
		memset(&fill_input, 0, sizeof(fill_input));
		fill_input.prompt = "[50256]<image>";
		fill_input.position_begin = 0;
		EA_R_OK(text_generation_decoder_fill(model->text_generation, &fill_input, NULL));
		model->image_filled_positions = text_generation_decoder_current_position(model->text_generation);
	} while (0);

	return rval;
}

const moondream_detections_t *moondream_detect_object(moondream_t *model, const char *object_name, int max_objects)
{
	int rval = 0;
	std::string prompt;
	text_generation_decoder_fill_input_t fill_input;
	text_generation_decoder_fill_output_t fill_output;
	size_t current_position;
	ea_tensor_t *next_emb = NULL;
	ea_net_t *net = NULL;
	ea_tensor_t *input_tensor = NULL;
	__fp16 *data = NULL;

	do {
		model->detections.clear();
		if (model->out_detections.detections) {
			delete[] model->out_detections.detections;
			model->out_detections.detections = NULL;
		}

		prompt = "[198, 198, 47504, 25]";
		prompt += " ";
		prompt += object_name;
		prompt += "[628]";

		current_position = model->image_filled_positions;

		while (1) {
			model->coordinate_output.clear();
			memset(&fill_input, 0, sizeof(fill_input)); // to get x_center
			if (next_emb) {
				fill_input.embeds_group = &next_emb;
			} else {
				fill_input.prompt = prompt.c_str();
			}
			fill_input.position_begin = current_position;
			model->decoding_state = COORDINATE_DECODING;
			fill_input.additional_lm_head_cb = lm_head_cb;
			fill_input.arg = model;
			EA_R_OK(text_generation_decoder_fill(model->text_generation, &fill_input, &fill_output));
			current_position = text_generation_decoder_current_position(model->text_generation);
			if (fill_output.next_token_is_eos || (int)(model->detections.size()) >= max_objects) {
				break;
			}

			net = model->coordinate_encoder; // to get y_center
			input_tensor = ea_net_input_by_index(net, 0);
			data = (__fp16 *)ea_tensor_data_for_write(input_tensor, EA_CPU);
			data[0] = model->coordinate_output[0]; // x_center
			EA_R_OK(ea_net_forward(net, 1));
			next_emb = ea_net_output_by_index(net, 0);
			memset(&fill_input, 0, sizeof(fill_input));
			fill_input.embeds_group = &next_emb;
			fill_input.position_begin = current_position;
			model->decoding_state = COORDINATE_DECODING;
			fill_input.additional_lm_head_cb = lm_head_cb;
			fill_input.arg = model;
			EA_R_OK(text_generation_decoder_fill(model->text_generation, &fill_input, &fill_output));
			current_position = text_generation_decoder_current_position(model->text_generation);

			model->size_output.clear();
			net = model->coordinate_encoder; // to get size
			input_tensor = ea_net_input_by_index(net, 0);
			data = (__fp16 *)ea_tensor_data_for_write(input_tensor, EA_CPU);
			data[0] = model->coordinate_output[1]; // y_center
			EA_R_OK(ea_net_forward(net, 1));
			next_emb = ea_net_output_by_index(net, 0);
			memset(&fill_input, 0, sizeof(fill_input));
			fill_input.embeds_group = &next_emb;
			fill_input.position_begin = current_position;
			model->decoding_state = SIZE_DECODING;
			fill_input.additional_lm_head_cb = lm_head_cb;
			fill_input.arg = model;
			EA_R_OK(text_generation_decoder_fill(model->text_generation, &fill_input, &fill_output));
			current_position = text_generation_decoder_current_position(model->text_generation);

			std::vector<moondream_point_t> bbox(2);
			bbox[0].x = model->coordinate_output[0] - model->size_output[0] / 2;
			bbox[0].y = model->coordinate_output[1] - model->size_output[1] / 2;
			bbox[1].x = model->coordinate_output[0] + model->size_output[0] / 2;
			bbox[1].y = model->coordinate_output[1] + model->size_output[1] / 2;
			bbox[0].x = std::min(std::max(0.0f, bbox[0].x), 1.0f);
			bbox[0].y = std::min(std::max(0.0f, bbox[0].y), 1.0f);
			bbox[1].x = std::min(std::max(bbox[0].x, bbox[1].x), 1.0f);
			bbox[1].y = std::min(std::max(bbox[0].y, bbox[1].y), 1.0f);
			model->detections.push_back({object_name, bbox});

			net = model->size_encoder; // to get x_center
			input_tensor = ea_net_input_by_index(net, 0);
			data = (__fp16 *)ea_tensor_data_for_write(input_tensor, EA_CPU);
			data[0] = model->size_output[0]; // w
			data[1] = model->size_output[1]; // h
			EA_R_OK(ea_net_forward(net, 1));
			next_emb = ea_net_output_by_index(net, 0);
		}
		EA_R_BREAK();

		model->out_detections.detection_num = model->detections.size();
		model->out_detections.detections = new moondream_detection_t[model->detections.size()];
		for (size_t i = 0; i < model->detections.size(); ++i) {
			model->out_detections.detections[i].label = model->detections[i].first.c_str();
			model->out_detections.detections[i].points = model->detections[i].second.data();
			model->out_detections.detections[i].point_num = (int)model->detections[i].second.size();
		}
	} while (0);

	return &model->out_detections;
}

const moondream_detections_t *moondream_detect_point(moondream_t *model, const char *object_name, int max_objects)
{
	int rval = 0;
	std::string prompt;
	text_generation_decoder_fill_input_t fill_input;
	text_generation_decoder_fill_output_t fill_output;
	size_t current_position;
	ea_tensor_t *next_emb = NULL;
	ea_net_t *net = NULL;
	ea_tensor_t *input_tensor = NULL;
	__fp16 *data = NULL;

	do {
		model->detections.clear();
		if (model->out_detections.detections) {
			delete[] model->out_detections.detections;
			model->out_detections.detections = NULL;
		}

		prompt = "[198, 198, 12727, 25]";
		prompt += " ";
		prompt += object_name;
		prompt += "[628]";

		current_position = model->image_filled_positions;

		while (1) {
			model->coordinate_output.clear();
			memset(&fill_input, 0, sizeof(fill_input)); // to get x_center
			if (next_emb) {
				fill_input.embeds_group = &next_emb;
			} else {
				fill_input.prompt = prompt.c_str();
			}
			fill_input.position_begin = current_position;
			model->decoding_state = COORDINATE_DECODING;
			fill_input.additional_lm_head_cb = lm_head_cb;
			fill_input.arg = model;
			EA_R_OK(text_generation_decoder_fill(model->text_generation, &fill_input, &fill_output));
			current_position = text_generation_decoder_current_position(model->text_generation);
			if (fill_output.next_token_is_eos || (int)(model->detections.size()) >= max_objects) {
				printf("fill_output.next_token_is_eos %d\n", fill_output.next_token_is_eos);
				break;
			}

			net = model->coordinate_encoder; // to get y_center
			input_tensor = ea_net_input_by_index(net, 0);
			data = (__fp16 *)ea_tensor_data_for_write(input_tensor, EA_CPU);
			data[0] = model->coordinate_output[0]; // x_center
			EA_R_OK(ea_net_forward(net, 1));
			next_emb = ea_net_output_by_index(net, 0);
			memset(&fill_input, 0, sizeof(fill_input));
			fill_input.embeds_group = &next_emb;
			fill_input.position_begin = current_position;
			model->decoding_state = COORDINATE_DECODING;
			fill_input.additional_lm_head_cb = lm_head_cb;
			fill_input.arg = model;
			EA_R_OK(text_generation_decoder_fill(model->text_generation, &fill_input, &fill_output));
			current_position = text_generation_decoder_current_position(model->text_generation);

			std::vector<moondream_point_t> point(1);
			point[0].x = model->coordinate_output[0];
			point[0].y = model->coordinate_output[1];
			point[0].x = std::min(std::max(0.0f, point[0].x), 1.0f);
			point[0].y = std::min(std::max(0.0f, point[0].y), 1.0f);
			model->detections.push_back({object_name, point});

			net = model->coordinate_encoder; // to get x_center
			input_tensor = ea_net_input_by_index(net, 0);
			data = (__fp16 *)ea_tensor_data_for_write(input_tensor, EA_CPU);
			data[0] = model->coordinate_output[1]; // y_center
			EA_R_OK(ea_net_forward(net, 1));
			next_emb = ea_net_output_by_index(net, 0);
		}
		EA_R_BREAK();

		model->out_detections.detection_num = model->detections.size();
		model->out_detections.detections = new moondream_detection_t[model->detections.size()];
		for (size_t i = 0; i < model->detections.size(); ++i) {
			model->out_detections.detections[i].label = model->detections[i].first.c_str();
			model->out_detections.detections[i].points = model->detections[i].second.data();
			model->out_detections.detections[i].point_num = (int)model->detections[i].second.size();
		}
	} while (0);

	return &model->out_detections;
}

const moondream_detection_t *moondream_detect_gaze(moondream_t *model, const moondream_detection_t *face, int max_objects)
{
	// TODO
	(void)model;
	(void)face;
	(void)max_objects;
	return NULL;
}

int moondream_caption(moondream_t *model, moondream_caption_type_t caption_type)
{
	int rval = 0;
	std::string prompt;
	text_generation_decoder_fill_input_t fill_input;

	do {
		switch (caption_type) {
		case MOONDREAM_CAPTION_SHORT:
			prompt = "[198, 198, 16438, 8305, 25]";
			break;
		case MOONDREAM_CAPTION_NORMAL:
			prompt = "[198, 198, 24334, 1159, 25]";
			break;
		case MOONDREAM_CAPTION_LONG:
			prompt = "[198, 198, 14617, 8305, 25]";
			break;
		default :
			rval = -1;
			break;
		}

		memset(&fill_input, 0, sizeof(fill_input)); // to get x_center
		fill_input.prompt = prompt.c_str();
		fill_input.position_begin = model->image_filled_positions;
		fill_input.start_generation = 1;
		EA_R_OK(text_generation_decoder_fill(model->text_generation, &fill_input, NULL));
	} while (0);

	return rval;
}

int moondream_visual_query(moondream_t *model, const char *user_text, int continue_chat)
{
	int rval = 0;
	std::string prompt;
	text_generation_decoder_fill_input_t fill_input;

	do {
		prompt = "[198, 198, 24361, 25]";
		prompt += user_text;
		prompt += "[198, 198, 33706, 25]";

		memset(&fill_input, 0, sizeof(fill_input));
		fill_input.prompt = prompt.c_str();
		if (continue_chat) {
			fill_input.position_begin = text_generation_decoder_current_position(model->text_generation);
		} else {
			fill_input.position_begin = model->image_filled_positions;
		}
		fill_input.start_generation = 1;
		EA_R_OK(text_generation_decoder_fill(model->text_generation, &fill_input, NULL));
	} while (0);

	return rval;
}

const char *moondream_text_output(moondream_t *model)
{
	return text_generation_decoder_text_output(model->text_generation);
}

size_t moondream_remaining_positions(moondream_t *model)
{
	return text_generation_decoder_max_num_positions(model->text_generation) -
		text_generation_decoder_current_position(model->text_generation);
}

const moondream_performance_t *moondream_performance(moondream_t *model)
{
	return (const moondream_performance_t *)text_generation_performance(model->text_generation);
}
