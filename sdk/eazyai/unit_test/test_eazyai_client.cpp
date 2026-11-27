/*!
 * @file test_eazyai_client.cpp
 * @brief The source code of EazyAI service unit_test.
 *
 * History:
 *  2025/06/03 - [Junshuai ZHU] created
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

#include <vector>
#include <string>
#include <fstream>
#include <iostream>
#include <sstream>
#include <cstring>
#include <map>
#include <math.h>
#include <dirent.h>
#include <algorithm>
#include <algorithm>
#include <sys/stat.h>
#include <sys/types.h>
#include <eazyai.h>
#include <comm/eazyai_comm.h>
#include "ea_service_unit_test.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static task_ack_t task_ack;

// command-line parameters
typedef struct cli_params_s {
	const char *model;
	const char *server_ip;
	int server_port;
	int client_id;
	uint32_t loop_num;
	uint32_t nvp_affinity;
	uint32_t batch_size;
	int priority;
	uint8_t check_crc;
	int disable_output_fp32_from_fp16_on_non_fp32_arch;
	std::map<std::string, std::string> input_files;
	std::map<std::string, std::string> output_files;
	uint8_t log_level;
} cli_params_t;

static void print_usage(int /*argc*/, char ** argv, const cli_params_t *params) {
	fprintf(stderr, "\n");
	fprintf(stderr, "usage: %s [options]\n", argv[0]);
	fprintf(stderr, "\n");
	fprintf(stderr, "options:\n");
	fprintf(stderr, "-b  Network binary file path. Default: %s\n", params->model);
	fprintf(stderr, "--in  The input pair.\n");
	fprintf(stderr, "--out  The output pair.\n");

	fprintf(stderr, "--server_ip  The ip address of the server. Default: %s\n", params->server_ip);
	fprintf(stderr, "--server_port  The por of the server. Default: %d\n", params->server_port);
	fprintf(stderr, "--client_id  The arbitrary id for the client. Default: %d\n", params->client_id);
	fprintf(stderr, "-t --iteration The loop number for each frame. Default: %u\n", params->loop_num);
	fprintf(stderr, "--affinity  The choice for NVP id. Valid for multi-VP only. Default: %u\n", params->nvp_affinity);
	fprintf(stderr, "--batch_size  The batch size for a frame. Default: %u\n", params->batch_size);
	fprintf(stderr, "--priority  The priority for a frame. Default: %d\n", params->priority);
	fprintf(stderr, "-k --check_crc Whether to check the output crc of the network. Default is deiabled\n");
	fprintf(stderr, "--disable_fp16_to_fp32  Disable convert for cv7x platform. Default is enabled.\n");
	fprintf(stderr, "-l --log_level   log_level [0, 4]\n");
	fprintf(stderr, "--help  show this help message and exit\n");
	fprintf(stderr, "\n");
	fprintf(stderr, "\n");
}

static int is_same_string(const char *s1, const char *s2)
{
	int rval = 0;
	if (strlen(s1) == strlen(s2) && strncmp(s1, s2, strlen(s2)) == 0) {
		rval = 1;
	}

	return rval;
}

static void set_name_file_pair (const char* pair_str,
	std::map<std::string, std::string> &name_file_pairs)
{
	std::string str = pair_str;
	size_t pos = str.find('=');
	name_file_pairs[str.substr(0, pos)] = str.substr(pos + 1, std::string::npos);

	return;
}

static int cli_params_t_parse(int argc, char **argv, cli_params_t *params)
{
	int rval = EA_SUCCESS;
	params->model = "./model.bin";
	params->server_ip = "127.0.0.1";
	params->server_port = 4262;
	params->client_id = 8582;
	params->loop_num = 1;
	params->nvp_affinity = 0;
	params->batch_size = 1;
	params->priority = 0;
	params->check_crc = 0;
	params->log_level = 2;

	do {
		for (int i = 1; i < argc; i++) {
			char *arg = argv[i];
			if (is_same_string(arg, "-h") || is_same_string(arg, "--help")) {
				print_usage(argc, argv, params);
				rval = EA_FAIL;
				break;
			}
			else if (is_same_string(arg, "-b")) { params->model = argv[++i]; }
			else if (is_same_string(arg, "--server_ip"))  { params->server_ip = argv[++i]; }
			else if (is_same_string(arg, "--server_port"))	{ params->server_port = atoi(argv[++i]); }
			else if (is_same_string(arg, "--client_id"))  { params->client_id = atoi(argv[++i]); }
			else if (is_same_string(arg, "-t") || is_same_string(arg, "--iteration"))  { params->loop_num = (uint32_t)atoi(argv[++i]); }
			else if (is_same_string(arg, "--affinity"))  { params->nvp_affinity = (uint32_t)atoi(argv[++i]); }
			else if (is_same_string(arg, "--batch_size"))  { params->batch_size = (uint32_t)atoi(argv[++i]); }
			else if (is_same_string(arg, "--priority"))  { params->priority = atoi(argv[++i]); }
			else if (is_same_string(arg, "-k") || is_same_string(arg, "--check_crc"))  { params->check_crc = 1; }
			else if (is_same_string(arg, "-l") || is_same_string(arg, "--log_level")) { params->log_level = atoi(argv[++i]); }
			else if (is_same_string(arg, "--in")) { set_name_file_pair(argv[++i], params->input_files); }
			else if (is_same_string(arg, "--out")) { set_name_file_pair(argv[++i], params->output_files); }
			else if (is_same_string(arg, "--disable_fp16_to_fp32")) { params->disable_output_fp32_from_fp16_on_non_fp32_arch = 1; }
			else {
				fprintf(stderr, "error: unknown argument: %s\n", arg);
				print_usage(argc, argv, params);
				rval = EA_FAIL;
				break;
			}
		}
		if (params->input_files.size() == 0 || params->output_files.size() == 0) {
			fprintf(stderr, "Need to provide input or output [port_name=path] pair\n");
			print_usage(argc, argv, params);
			rval = EA_FAIL;
			break;
		}
	} while (0);

    return rval;
}

template <typename T>
static T fetch_value(const uint8_t *buf, size_t *offset)
{
	T value;
	uint8_t *pval = (uint8_t *)std::addressof(value);

	for (size_t i = 0; i < sizeof(value); i++) {
		pval[i] = buf[*offset + i];
	}
	*offset += sizeof(value);

	return value;
}

static const char *fetch_string(const uint8_t *buf, size_t *offset)
{
	const char *str = (const char *)&buf[*offset];

	while (buf[*offset] != '\0') {
		(*offset)++;
	}
	*offset += 1;

	return str;
}

static int get_tensor_info_list_from_bytes(tensor_info_t *tensor, void *buf)
{
	size_t offset = 0;
	const char *name = NULL;
	int rval = EA_SUCCESS;

	do {
		tensor->format = fetch_value<ea_data_format_t>((const uint8_t*)buf, &offset);
		tensor->shape[0] = fetch_value<uint32_t>((const uint8_t*)buf, &offset);
		tensor->shape[1] = fetch_value<uint32_t>((const uint8_t*)buf, &offset);
		tensor->shape[2] = fetch_value<uint32_t>((const uint8_t*)buf, &offset);
		tensor->shape[3] = fetch_value<uint32_t>((const uint8_t*)buf, &offset);
		tensor->pitch = fetch_value<uint32_t>((const uint8_t*)buf, &offset);
		name = fetch_string((const uint8_t*)buf, &offset);
		tensor->name = (char*)calloc(1, strlen(name) + 1);
		memcpy(tensor->name, name, strlen(name));
		EA_LOG_NOTICE("Tensor: [%s], format (%d, %d, %d, %d), shape (%u, %u, %u, %u), pitch %u.\n",
			tensor->name,
			tensor->format.sign, tensor->format.datasize, tensor->format.exp_offset, tensor->format.exp_bits,
			tensor->shape[0], tensor->shape[1], tensor->shape[2], tensor->shape[3], tensor->pitch);
	} while (0);

	return rval;
}

static int send_task(ea_service_client_t *client, const char *model_file,
	const task_config_t *task_cfg)
{
	uint32_t i = 0;
    ea_service_message_t recv_msg;
	ea_service_message_t msg;
	int rval = EA_SUCCESS;

	do {
		std::ifstream ifs(model_file, std::ios::binary);
		std::vector<uint8_t> model((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
		memset(&msg, 0, sizeof(ea_service_message_t));
		msg.msg_buf_num = 2;
		msg.msg_buf = (ea_service_message_buf_t*)calloc(2, sizeof(ea_service_message_buf_t));
		msg.msg_buf[0].buf_len = sizeof(task_config_params_t);
		msg.msg_buf[0].buf = (void*)&task_cfg->params;
		msg.msg_buf[1].buf_len = model.size();
		msg.msg_buf[1].buf = model.data();
		EA_R_OK(ea_service_client_send_request(client, "upload_task", &msg));

		memset(&recv_msg, 0, sizeof(ea_service_message_t));
		memset(&task_ack, 0, sizeof(task_ack_t));
		EA_R_OK(ea_service_client_recv_response(client, &recv_msg, -1));
		task_ack.params = *((task_ack_params_t*)recv_msg.msg_buf[0].buf);
		task_ack.info = (char*)recv_msg.msg_buf[1].buf; // Shouldn't be called outside this func unless using an alloc mem
		EA_LOG_NOTICE("Task ack: status [%d], info [%s], inport_num [%u], outport_num [%u], "
			"net_mem_total [%lu], bandwidth_total [%lu]\n",
			task_ack.params.status, (task_ack.info ? task_ack.info : ""),
			task_ack.params.inport_num, task_ack.params.outport_num,
			task_ack.params.net_mem_total, task_ack.params.bandwidth_total);
		if (task_ack.params.status == EA_SUCCESS) {
			task_ack.in_list = (tensor_info_t*)calloc(
				task_ack.params.inport_num, sizeof(tensor_info_t));
			EA_R_ASSERT(task_ack.in_list != NULL);
			EA_LOG_NOTICE("Input:\n");
			for (i = 0; i < task_ack.params.inport_num; ++i) {
				EA_R_OK(get_tensor_info_list_from_bytes(&task_ack.in_list[i],
					recv_msg.msg_buf[i + 2].buf));
			}
			task_ack.out_list = (tensor_info_t*)calloc(task_ack.params.outport_num, sizeof(tensor_info_t));
			EA_R_ASSERT(task_ack.out_list != NULL);
			EA_LOG_NOTICE("Output:\n");
			for (i = 0; i < task_ack.params.outport_num; ++i) {
				EA_R_OK(get_tensor_info_list_from_bytes(&task_ack.out_list[i],
					recv_msg.msg_buf[i + 2 + task_ack.params.inport_num].buf));
			}
		} else {
			rval = EA_FAIL;
			EA_LOG_ERROR("Get failure response from server. Comm info [%s].\n", ea_service_client_get_info(client));
			break;
		}
	} while (0);

	return rval;
}

static int terminate_task(ea_service_client_t *client, const task_config_t *task_cfg)
{
    ea_service_message_t recv_msg;
	ea_service_message_t msg;
	int rval = EA_SUCCESS;
	task_ack_params_t *params;
	char *info = NULL;

	do {
		memset(&msg, 0, sizeof(ea_service_message_t));
		msg.msg_buf_num = 1;
		msg.msg_buf = (ea_service_message_buf_t*)calloc(1, sizeof(ea_service_message_buf_t));
		msg.msg_buf[0].buf_len = sizeof(task_config_params_t);
		msg.msg_buf[0].buf = (void*)&task_cfg->params;
		EA_R_OK(ea_service_client_send_request(client, "terminate_task", &msg));

		memset(&recv_msg, 0, sizeof(ea_service_message_t));
		memset(&task_ack, 0, sizeof(task_ack_t));
		EA_R_OK(ea_service_client_recv_response(client, &recv_msg, -1));

		params = (task_ack_params_t*)recv_msg.msg_buf[0].buf;
		info = (char*)recv_msg.msg_buf[1].buf; // Shouldn't be called outside this func unless using an alloc mem
		EA_LOG_NOTICE("Task ack: status [%d], info [%s]\n", params->status, (info ? info : ""));
		if (params->status != EA_SUCCESS) {
			rval = EA_FAIL;
			EA_LOG_ERROR("Get failure response from server. Comm info [%s].\n", ea_service_client_get_info(client));
			break;
		}
	} while (0);

	return rval;
}

int get_filepath_from_folder(std::string folderpath,
	std::vector<std::string> &filenames, const char *user_extension)
{
	int rval = EA_SUCCESS;
	DIR *dir = NULL;
	struct dirent *content = NULL;
	std::vector<std::string> extensions = {"bin", "jpeg", "jpg", "png", "bmp", "jpe", "dib",
		"jp2", "webp", "pbm", "pgm", "ppm", "sr", "ras", "tiff", "tif"};
	std::string user_extension_str = "";
	std::string filename = "";
	std::string ext = "";

	do {
		dir = opendir(folderpath.c_str());
		EA_R_ASSERT(dir != NULL);
		while ((content = readdir(dir)) != NULL) {
			filename = content->d_name;
			ext = filename.substr(filename.find_last_of('.') + 1);
			transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
			if (user_extension != NULL) {
				user_extension_str = user_extension;
				std::transform(user_extension_str.begin(), user_extension_str.end(), user_extension_str.begin(), ::tolower);
				if (user_extension_str.compare(ext) == 0) {
					filenames.push_back(folderpath + "/" + filename);
				}
			} else {
				auto it = std::find(extensions.begin(), extensions.end(), ext);
				if (it != extensions.end()) {
					filenames.push_back(folderpath + "/" + filename);
				}
			}
		}
		std::sort(filenames.begin(), filenames.end());
	} while (0);
	if (dir) {
		closedir(dir);
		dir = NULL;
	}

	return rval;
}

static int read_file_to_buffer(std::string path, void *buf, tensor_info_t *tensor)
{
	FILE* fp = NULL;
	unsigned long filesize = 0;
	int rval = EA_SUCCESS;
	unsigned long tensor_size = 0;
	unsigned long data_size = 0;
	unsigned long line_size = 0;
	size_t offset = 0, read_size = 0;
	unsigned long i = 0;
	unsigned long line_num = 0;

	do {
		fp = fopen(path.c_str(), "rb");
		if (fp == NULL) {
			EA_LOG_ERROR("Open path [%s] failed.\n", path.c_str());
			rval = EA_FAIL;
			break;
		} else {
			EA_LOG_DEBUG("Reading path [%s].\n", path.c_str());
		}
		fseek(fp, 0, SEEK_END);
		filesize = (unsigned long)ftell(fp);
		fseek(fp, 0, SEEK_SET);
		line_num = tensor->shape[EA_C] * tensor->shape[EA_H];
		tensor_size = tensor->shape[EA_C] * tensor->shape[EA_H] * tensor->pitch;
		line_size = tensor->shape[EA_W] * pow(2, tensor->format.datasize);
		data_size = tensor->shape[EA_C] * tensor->shape[EA_H] * line_size;
		if (filesize == tensor_size) { // data with pitch
			read_size = fread(buf, 1, filesize, fp);
			EA_R_ASSERT(read_size == filesize);
		} else if (filesize == data_size) { // data without pitch
			for (i = 0; i < line_num; ++i) {
				read_size = fread((void*)((unsigned long)buf + offset), 1, line_size, fp);
				offset += tensor->pitch;
				EA_R_ASSERT(read_size == line_size);
			}
		} else {
			EA_LOG_ERROR("Size [%ld] of file [%s] error for port [%s]. Should be [%lu] or [%lu]\n",
				filesize, path.c_str(), tensor->name, tensor_size, data_size);
			rval = EA_FAIL;
			break;
		}
	} while (0);

	if (fp != NULL) {
		fclose(fp);
	}

	return rval;
}

static int save_buffer_to_file(std::string path, void *buf, tensor_info_t *tensor,
	uint32_t idx, uint32_t batch_size)
{
	std::string filepath = "";
	struct stat path_stat;
	int rval = EA_SUCCESS;
	size_t pos = 0;
	uint32_t i = 0, j = 0;
	unsigned long line_num = 0, line_size = 0, tensor_ele_size = 0;
	std::stringstream stream;

	do {
		memset(&path_stat, 0, sizeof(struct stat));
		line_num = tensor->shape[EA_C] * tensor->shape[EA_H];
		line_size = tensor->shape[EA_W] * pow(2, tensor->format.datasize);
		tensor_ele_size = tensor->shape[EA_C] * tensor->shape[EA_H] * tensor->pitch;
		pos = path.find(".bin");
		if (pos != std::string::npos) {
			std::ofstream ofs(path, std::ios::binary);
			for (i = 0; i < line_num; ++i) {
				ofs.write((char*)((unsigned long)buf + i * tensor->pitch), line_size);
			}
			ofs.close();
		} else {
			if (stat(path.c_str(), &path_stat) != 0) {
				EA_LOG_NOTICE("Creating folder [%s] for port [%s].\n", path.c_str(), tensor->name);
				if (mkdir(path.c_str(), 0755) == 0) {
					EA_LOG_DEBUG("Directory created successfully.\n");
				} else {
					EA_LOG_ERROR("Failed to create directory [%s]", path.c_str());
					rval = EA_FAIL;
					break;
				}
			}
			for (j = 0; j < batch_size; ++j) {
				stream.str("");
				// example: idx#portname#N-C-H-W#1-2-0-7.bin
				stream << path << "/" << idx << "#" << tensor->name << "#" <<
					1 << "-" << tensor->shape[EA_C] << "-" <<
					tensor->shape[EA_H] << "-" << tensor->shape[EA_W] << "#" <<
					std::to_string(tensor->format.sign) << "-" <<
					std::to_string(tensor->format.datasize) << "-" <<
					std::to_string(tensor->format.exp_offset) << "-" <<
					std::to_string(tensor->format.exp_bits) << ".bin";
				EA_LOG_DEBUG("Result saved to: [%s]\n", stream.str().c_str());
				std::ofstream ofs(stream.str(), std::ios::binary);
				for (i = 0; i < line_num; ++i) {
					ofs.write((char*)((unsigned long)buf + j * tensor_ele_size + i * tensor->pitch), line_size);
				}
				ofs.close();
				++idx;
			}
		}
	} while (0);

	return rval;
}

static int send_frames(ea_service_client_t *client, task_config_t *task_cfg, cli_params_t *cli_params,
	std::map<std::string, std::string> &input_files, std::map<std::string, std::string> &output_files)
{
	int rval = EA_SUCCESS;
	ea_service_message_t msg;
	frame_ack_t *ack = NULL;
	ea_service_message_t resp;
	struct stat path_stat;
	std::map<std::string, int> input_file_numbers;
	std::vector<std::string> port_list;
	std::map<std::string, std::vector<std::string>> input_file_paths;
	std::vector<void*> buf_list;
	uint32_t i = 0, j = 0, b = 0;
	void *addr = NULL;
	unsigned long tensor_size = 0, tensor_ele_size = 0;
	int filenum = 0;
	uint32_t batch_num = 0, final_num = 0;
	std::string port_name = "";
	uint8_t port_found = 0;
	frame_config_t frame_cfg;

	do {
		memset(&path_stat, 0, sizeof(struct stat));
		memset(&msg, 0, sizeof(ea_service_message_t));
		memset(&frame_cfg, 0, sizeof(frame_config_t));

		frame_cfg.client_id = cli_params->client_id;
		frame_cfg.loop_num = cli_params->loop_num;
		frame_cfg.nvp_affinity = cli_params->nvp_affinity;
		frame_cfg.priority = cli_params->priority;
		frame_cfg.check_crc = cli_params->check_crc;

		// Get file paths for input port from user input.
		for (const auto &pair: input_files) {
			if (stat(pair.second.c_str(), &path_stat) == 0) {
				if (path_stat.st_mode & S_IFDIR) {
					EA_R_OK(get_filepath_from_folder(pair.second, input_file_paths[pair.first], "bin"));
					input_file_numbers[pair.first] = input_file_paths[pair.first].size();
					if (input_file_paths[pair.first].size() == 0) {
						EA_LOG_ERROR("Folder [%s] for port [%s] is empty.\n",
							pair.second.c_str(), pair.first.c_str());
						rval = EA_FAIL;
						break;
					}
				}  else if (path_stat.st_mode & S_IFREG) {
					input_file_numbers[pair.first] = 1;
					input_file_paths[pair.first].push_back(pair.second);
				} else {
					EA_LOG_ERROR("Path [%s] is not file nor folder.\n", pair.second.c_str());
					rval = EA_FAIL;
					break;
				}
			} else {
				EA_LOG_ERROR("Path [%s] for port [%s] doesn't exist.\n",
					pair.first.c_str(), pair.second.c_str());
				rval = EA_FAIL;
				break;
			}
		}
		EA_R_BREAK();
		// Check the file_number for each port is the same.
		filenum = input_file_numbers.begin()->second;
		for (const auto &pair : input_file_numbers) {
			if (pair.second != filenum) {
				EA_LOG_ERROR("File number not same [%d] and [%d], port [%s].\n",
					filenum, (int)pair.second, pair.first.c_str());
				rval = EA_FAIL;
				break;
			}
		}
		if (task_cfg->params.max_batch_size > (uint32_t)filenum) {
			EA_LOG_ERROR("frame batch number [%u] should be smaller than [%d]\n", frame_cfg.batch_size, filenum);
			rval = EA_FAIL;
			break;
		}

		// Alloc input port mem and check input port name from user cmd line
		for (i = 0; i < task_ack.params.inport_num; ++i) {
			tensor_size = task_ack.in_list[i].shape[EA_N] * task_ack.in_list[i].shape[EA_C] *
				task_ack.in_list[i].shape[EA_H] * task_ack.in_list[i].pitch;
			addr = calloc(1, tensor_size);	// Alloc buffer to store input batch data
			EA_R_ASSERT(addr != NULL);
			buf_list.push_back(addr); 		// Batch data of each port is stored in one mem block
			port_list.push_back(task_ack.in_list[i].name);
			port_found = 0;
			for (const auto &pair: input_files) {
				if (strcmp(pair.first.c_str(), task_ack.in_list[i].name) == 0) {
					port_found = 1;
				}
			}
			if (!port_found) {
				EA_LOG_ERROR("Input port [%s] not found from CLI input\n.", task_ack.in_list[i].name);
				rval = EA_FAIL;
				break;
			}
		}
		EA_R_BREAK();

		// Check output port name from user cmd line
		for (i = 0; i < task_ack.params.outport_num; ++i) {
			port_found = 0;
			for (const auto &pair: output_files) {
				if (strcmp(pair.first.c_str(), task_ack.out_list[i].name) == 0) {
					port_found = 1;
				}
			}
			if (!port_found) {
				EA_LOG_ERROR("Output port [%s] not found from CLI input.\n", task_ack.out_list[i].name);
				rval = EA_FAIL;
				break;
			}
		}
		EA_R_BREAK();

		msg.msg_buf_num = 1 + task_ack.params.inport_num;
		msg.msg_buf = (ea_service_message_buf_t*)calloc(
			msg.msg_buf_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(msg.msg_buf != NULL);
		msg.msg_buf[0].buf_len = sizeof(frame_config_t);
		msg.msg_buf[0].buf = (void*)&frame_cfg;

		final_num = filenum % task_cfg->params.max_batch_size;
		batch_num = ceil((float)filenum / task_cfg->params.max_batch_size);

		// Send batch data for frame forward inference
		for (b = 0; b < batch_num; ++b) {
			frame_cfg.batch_size = (final_num != 0 && b == batch_num - 1) ? final_num : task_cfg->params.max_batch_size;
			for (i = 0; i < task_ack.params.inport_num; ++i) {
				port_name = port_list[i];
				tensor_ele_size = task_ack.in_list[i].shape[EA_C] *
					task_ack.in_list[i].shape[EA_H] * task_ack.in_list[i].pitch;
				tensor_size = frame_cfg.batch_size * tensor_ele_size;
				for (j = 0; j < frame_cfg.batch_size; ++j) {
					EA_R_OK(read_file_to_buffer(input_file_paths[port_name][task_cfg->params.max_batch_size * b + j],
						(void*)((unsigned long)buf_list[i] + j * tensor_ele_size),
						&task_ack.in_list[i]));
				}
				msg.msg_buf[1 + i].buf_len = tensor_size;
				msg.msg_buf[1 + i].buf = buf_list[i];
				EA_R_BREAK();
			}
			EA_R_BREAK();
			// Each request frame run one batch
			EA_R_OK(ea_service_client_send_request(client, "run_frame", &msg));
			memset(&resp, 0, sizeof(ea_service_message_t));
			rval = ea_service_client_recv_response(client, &resp, -1);
			if (rval == EA_SERVICE_FAIL) {
				EA_LOG_ERROR("ea_service_client_recv_response failed.\n");
				rval = EA_FAIL;
				break;
			}
			ack = (frame_ack_t*)resp.msg_buf[0].buf;
			EA_LOG_NOTICE("Frame ack: status [%d], info [%s]. vp_time_us: [%f] us, vp_exec_time_us: [%f] us\n",
				ack->status, (const char *)(resp.msg_buf[1].buf ? resp.msg_buf[1].buf : ""),
				ack->vp_time_us, ack->vp_exec_time_us);
			if (ack->status != EA_SERVICE_FAIL) {
				for (i = 0; i < task_ack.params.outport_num; ++i) {
					EA_R_OK(save_buffer_to_file(output_files[task_ack.out_list[i].name],
						resp.msg_buf[2 + i].buf, &task_ack.out_list[i], b * task_cfg->params.max_batch_size, frame_cfg.batch_size));
				}
			}
		}
		EA_R_BREAK();
	} while (0);

	if (msg.msg_buf) {
		free(msg.msg_buf);
		msg.msg_buf = NULL;
	}
	for (auto &item : buf_list) {
		free(item);
		item = NULL;
	}

	return rval;
}

int main(int argc, char **argv)
{
    ea_service_client_params_t params;
	ea_service_client_t *client = NULL;
	task_config_t task_cfg;
	int rval = EA_SUCCESS;
	cli_params_t cli_params;

	do {
		memset(&params, 0, sizeof(ea_service_client_params_t));
		memset(&task_cfg, 0, sizeof(task_config_t));
		EA_R_OK(cli_params_t_parse(argc, argv, &cli_params));
		EA_LOG_SET_LOCAL(cli_params.log_level);

		params.server_ip = cli_params.server_ip;
		params.server_port = cli_params.server_port;
		params.log_level = cli_params.log_level;
		client = ea_service_client_new(&params);
		EA_R_ASSERT(client != NULL);

		task_cfg.params.client_id = cli_params.client_id;
		task_cfg.params.max_batch_size = cli_params.batch_size;
		task_cfg.params.disable_output_fp32_from_fp16_on_non_fp32_arch =
			cli_params.disable_output_fp32_from_fp16_on_non_fp32_arch;
		EA_R_OK(send_task(client, cli_params.model, &task_cfg));
		EA_R_OK(send_frames(client, &task_cfg, &cli_params, cli_params.input_files,
			cli_params.output_files));
		EA_R_OK(terminate_task(client, &task_cfg));
	} while (0);

	if (client != NULL) {
		ea_service_client_free(client);
	}
	if (task_ack.in_list) {
		free(task_ack.in_list);
		task_ack.in_list = NULL;
	}
	if (task_ack.out_list) {
		free(task_ack.out_list);
		task_ack.out_list = NULL;
	}

    return rval;
}

