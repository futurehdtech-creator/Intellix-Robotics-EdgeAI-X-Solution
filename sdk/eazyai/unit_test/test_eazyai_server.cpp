/*!
 * @file test_eazyai_server.cpp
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

#include <map>
#include <vector>
#include <string>
#include <mutex>
#include <fstream>
#include <cstring>
#include <iostream>
#include <sstream>
#include <eazyai.h>
#include <comm/eazyai_comm.h>
#include "ea_service_unit_test.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

struct client_context {
	ea_net_t *net = NULL;
	std::mutex mtx;
	task_config_t task_cfg;
};

// command-line parameters
typedef struct cli_params_s {
	int port;
	uint8_t log_level;
} cli_params_t;

static std::map<int, client_context*> g_client_ctx_map;
static std::mutex g_ctx_map_mtx;

static const uint32_t crc32_tab[] = {
	0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f,
	0xe963a535, 0x9e6495a3, 0x0edb8832, 0x79dcb8a4, 0xe0d5e91e, 0x97d2d988,
	0x09b64c2b, 0x7eb17cbd, 0xe7b82d07, 0x90bf1d91, 0x1db71064, 0x6ab020f2,
	0xf3b97148, 0x84be41de, 0x1adad47d, 0x6ddde4eb, 0xf4d4b551, 0x83d385c7,
	0x136c9856, 0x646ba8c0, 0xfd62f97a, 0x8a65c9ec, 0x14015c4f, 0x63066cd9,
	0xfa0f3d63, 0x8d080df5, 0x3b6e20c8, 0x4c69105e, 0xd56041e4, 0xa2677172,
	0x3c03e4d1, 0x4b04d447, 0xd20d85fd, 0xa50ab56b, 0x35b5a8fa, 0x42b2986c,
	0xdbbbc9d6, 0xacbcf940, 0x32d86ce3, 0x45df5c75, 0xdcd60dcf, 0xabd13d59,
	0x26d930ac, 0x51de003a, 0xc8d75180, 0xbfd06116, 0x21b4f4b5, 0x56b3c423,
	0xcfba9599, 0xb8bda50f, 0x2802b89e, 0x5f058808, 0xc60cd9b2, 0xb10be924,
	0x2f6f7c87, 0x58684c11, 0xc1611dab, 0xb6662d3d, 0x76dc4190, 0x01db7106,
	0x98d220bc, 0xefd5102a, 0x71b18589, 0x06b6b51f, 0x9fbfe4a5, 0xe8b8d433,
	0x7807c9a2, 0x0f00f934, 0x9609a88e, 0xe10e9818, 0x7f6a0dbb, 0x086d3d2d,
	0x91646c97, 0xe6635c01, 0x6b6b51f4, 0x1c6c6162, 0x856530d8, 0xf262004e,
	0x6c0695ed, 0x1b01a57b, 0x8208f4c1, 0xf50fc457, 0x65b0d9c6, 0x12b7e950,
	0x8bbeb8ea, 0xfcb9887c, 0x62dd1ddf, 0x15da2d49, 0x8cd37cf3, 0xfbd44c65,
	0x4db26158, 0x3ab551ce, 0xa3bc0074, 0xd4bb30e2, 0x4adfa541, 0x3dd895d7,
	0xa4d1c46d, 0xd3d6f4fb, 0x4369e96a, 0x346ed9fc, 0xad678846, 0xda60b8d0,
	0x44042d73, 0x33031de5, 0xaa0a4c5f, 0xdd0d7cc9, 0x5005713c, 0x270241aa,
	0xbe0b1010, 0xc90c2086, 0x5768b525, 0x206f85b3, 0xb966d409, 0xce61e49f,
	0x5edef90e, 0x29d9c998, 0xb0d09822, 0xc7d7a8b4, 0x59b33d17, 0x2eb40d81,
	0xb7bd5c3b, 0xc0ba6cad, 0xedb88320, 0x9abfb3b6, 0x03b6e20c, 0x74b1d29a,
	0xead54739, 0x9dd277af, 0x04db2615, 0x73dc1683, 0xe3630b12, 0x94643b84,
	0x0d6d6a3e, 0x7a6a5aa8, 0xe40ecf0b, 0x9309ff9d, 0x0a00ae27, 0x7d079eb1,
	0xf00f9344, 0x8708a3d2, 0x1e01f268, 0x6906c2fe, 0xf762575d, 0x806567cb,
	0x196c3671, 0x6e6b06e7, 0xfed41b76, 0x89d32be0, 0x10da7a5a, 0x67dd4acc,
	0xf9b9df6f, 0x8ebeeff9, 0x17b7be43, 0x60b08ed5, 0xd6d6a3e8, 0xa1d1937e,
	0x38d8c2c4, 0x4fdff252, 0xd1bb67f1, 0xa6bc5767, 0x3fb506dd, 0x48b2364b,
	0xd80d2bda, 0xaf0a1b4c, 0x36034af6, 0x41047a60, 0xdf60efc3, 0xa867df55,
	0x316e8eef, 0x4669be79, 0xcb61b38c, 0xbc66831a, 0x256fd2a0, 0x5268e236,
	0xcc0c7795, 0xbb0b4703, 0x220216b9, 0x5505262f, 0xc5ba3bbe, 0xb2bd0b28,
	0x2bb45a92, 0x5cb36a04, 0xc2d7ffa7, 0xb5d0cf31, 0x2cd99e8b, 0x5bdeae1d,
	0x9b64c2b0, 0xec63f226, 0x756aa39c, 0x026d930a, 0x9c0906a9, 0xeb0e363f,
	0x72076785, 0x05005713, 0x95bf4a82, 0xe2b87a14, 0x7bb12bae, 0x0cb61b38,
	0x92d28e9b, 0xe5d5be0d, 0x7cdcefb7, 0x0bdbdf21, 0x86d3d2d4, 0xf1d4e242,
	0x68ddb3f8, 0x1fda836e, 0x81be16cd, 0xf6b9265b, 0x6fb077e1, 0x18b74777,
	0x88085ae6, 0xff0f6a70, 0x66063bca, 0x11010b5c, 0x8f659eff, 0xf862ae69,
	0x616bffd3, 0x166ccf45, 0xa00ae278, 0xd70dd2ee, 0x4e048354, 0x3903b3c2,
	0xa7672661, 0xd06016f7, 0x4969474d, 0x3e6e77db, 0xaed16a4a, 0xd9d65adc,
	0x40df0b66, 0x37d83bf0, 0xa9bcae53, 0xdebb9ec5, 0x47b2cf7f, 0x30b5ffe9,
	0xbdbdf21c, 0xcabac28a, 0x53b39330, 0x24b4a3a6, 0xbad03605, 0xcdd70693,
	0x54de5729, 0x23d967bf, 0xb3667a2e, 0xc4614ab8, 0x5d681b02, 0x2a6f2b94,
	0xb40bbe37, 0xc30c8ea1, 0x5a05df1b, 0x2d02ef8d
};

static void print_usage(int /*argc*/, char ** argv, const cli_params_t *params) {
	fprintf(stderr, "\n");
	fprintf(stderr, "usage: %s [options]\n", argv[0]);
	fprintf(stderr, "\n");
	fprintf(stderr, "options:\n");

	fprintf(stderr, "--port  The por of the server. Default: %d\n", params->port);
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

static int cli_params_t_parse(int argc, char **argv, cli_params_t *params)
{
	int rval = EA_SUCCESS;
	params->port = 4262;
	params->log_level = 2;

	do {
		for (int i = 1; i < argc; i++) {
			char *arg = argv[i];
			if (is_same_string(arg, "-h") || is_same_string(arg, "--help")) {
				print_usage(argc, argv, params);
				rval = EA_FAIL;
				break;
			}
			else if (is_same_string(arg, "--port"))	{ params->port = atoi(argv[++i]); }
			else if (is_same_string(arg, "-l") || is_same_string(arg, "--log_level")) { params->log_level = atoi(argv[++i]); }
			else {
				fprintf(stderr, "error: unknown argument: %s\n", arg);
				print_usage(argc, argv, params);
				rval = EA_FAIL;
				break;
			}
		}
	} while (0);

    return rval;
}

static uint32_t do_crc32(const void *buf, uint32_t size)
{
	const uint8_t *p = NULL;
	uint32_t crc = 0;

	p = (const uint8_t *)buf;
	crc = ~0U;

	while (size > 0) {
		crc = crc32_tab[(crc ^ *p++) & 0xff] ^ (crc >> 8);
		size--;
	}

	return crc ^ ~0U;
}

template <typename T>
static void add_bytes(std::vector<uint8_t> *bytes, const T value)
{
	const uint8_t *pval = (const uint8_t *)std::addressof(value);

	for (size_t i = 0; i < sizeof(value); i++) {
		bytes->push_back(pval[i]);
	}
}

static void add_string(std::vector<uint8_t> *bytes, const char *str)
{
	size_t len;

	if (str) {
		len = strlen(str);
	} else {
		len = 0;
	}

	for (size_t i = 0; i < len; i++) {
		bytes->push_back((uint8_t)str[i]);
	}

	add_bytes(bytes, (uint8_t)'\0');
}

static client_context* create_or_get_client_ctx(int id)
{
    std::lock_guard<std::mutex> lock(g_ctx_map_mtx);
    if (g_client_ctx_map.count(id) == 0) {
        g_client_ctx_map[id] = new client_context();
    }
    return g_client_ctx_map[id];
}
static void remove_client_ctx(int id)
{
    std::lock_guard<std::mutex> lock(g_ctx_map_mtx);
    if (g_client_ctx_map.count(id)) {
        if (g_client_ctx_map[id]->net) {
			ea_net_free(g_client_ctx_map[id]->net);
			g_client_ctx_map[id]->net = NULL;
		}
        g_client_ctx_map.erase(id);
    }
}

static int upload_task_cb(ea_service_cb_ctx_t *comm,
	const ea_service_message_t *msg, void *args)
{
	client_context *ctx = NULL;
	ea_net_params_t params;
	task_ack_t ack;
	ea_service_message_t resp;
	int rval = EA_SUCCESS;
	uint32_t i = 0, j = 0;
	ea_tensor_t *tensor = NULL;
	std::vector<std::vector<uint8_t>*> bytes_list;
	task_config_t task_config;

	do {
		(void)args;
		memset(&params, 0, sizeof(ea_net_params_t));
		memset(&ack, 0, sizeof(task_ack_t));
		memset(&resp, 0, sizeof(ea_service_message_t));
		memcpy(&task_config.params, msg->msg_buf[0].buf, sizeof(task_config_params_t));
		ctx = create_or_get_client_ctx(task_config.params.client_id);
		EA_R_ASSERT(ctx != NULL);
		std::lock_guard<std::mutex> lock(ctx->mtx);
		memcpy(&ctx->task_cfg.params, msg->msg_buf[0].buf, sizeof(task_config_params_t));
		if (ctx->net) {
			ea_net_free(ctx->net);
			ctx->net = NULL;
		}
		params.disable_output_fp32_from_fp16_on_non_fp32_arch = ctx->task_cfg.params.disable_output_fp32_from_fp16_on_non_fp32_arch;
		ctx->net = ea_net_new(&params);
		if (ctx->net == NULL) {
			ack.info = "NN new failed";
			EA_LOG_ERROR("%s\n", ack.info);
			rval = EA_FAIL;
			break;
		}
		if (ea_net_load(ctx->net, EA_NET_LOAD_DRAM, msg->msg_buf[1].buf,
			ctx->task_cfg.params.max_batch_size) < 0) {
			ack.info = "NN load failed";
			EA_LOG_ERROR("%s\n", ack.info);
			rval = EA_FAIL;
			break;
		}

		ack.params.status = rval;
		ack.params.net_mem_total = ea_net_params(ctx->net)->net_mem_total;
		ack.params.bandwidth_total = ea_net_params(ctx->net)->bandwidth_total;
		ack.params.inport_num = ea_net_input_num(ctx->net);
		ack.params.outport_num = ea_net_output_num(ctx->net);
		ack.info = "NN loaded";
		resp.msg_buf_num = 2 + ack.params.inport_num + ack.params.outport_num;
		resp.msg_buf = (ea_service_message_buf_t*)calloc(
			resp.msg_buf_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(resp.msg_buf != NULL);
		for (i = 2; i < 2 + ack.params.inport_num; ++i) {
			std::vector<uint8_t> *bytes = new std::vector<uint8_t>();
			tensor = ea_net_input_by_index(ctx->net, i - 2);
			if (tensor == NULL) {
				ack.info = "Get ea_net in tensor failed.";
				EA_LOG_ERROR("%s\n", ack.info);
				rval = EA_FAIL;
				break;
			}
			add_bytes<ea_data_format_t>(bytes, *(ea_tensor_data_format(tensor)));
			for (j = 0; j < 4; ++j) {
				add_bytes<uint32_t>(bytes, ea_tensor_shape(tensor)[j]);
			}
			add_bytes<uint32_t>(bytes, ea_tensor_pitch(tensor));
			add_string(bytes, ea_net_input_name(ctx->net, i - 2));
			resp.msg_buf[i].buf_len = bytes->size();
			resp.msg_buf[i].buf = bytes->data();
			bytes_list.push_back(bytes);
		}
		for (i = 2 + ack.params.inport_num; i < resp.msg_buf_num; ++i) {
			std::vector<uint8_t> *bytes = new std::vector<uint8_t>();
			tensor = ea_net_output_by_index(ctx->net, i - 2 - ack.params.inport_num);
			if (tensor == NULL) {
				ack.info = "Get ea_net out tensor failed.";
				EA_LOG_ERROR("%s\n", ack.info);
				rval = EA_FAIL;
				break;
			}
			add_bytes<ea_data_format_t>(bytes, *(ea_tensor_data_format(tensor)));
			for (j = 0; j < 4; ++j) {
				add_bytes<uint32_t>(bytes, ea_tensor_shape(tensor)[j]);
			}
			add_bytes<uint32_t>(bytes, ea_tensor_pitch(tensor));
			add_string(bytes, ea_net_output_name(ctx->net, i - 2 - ack.params.inport_num));
			resp.msg_buf[i].buf_len = bytes->size();
			resp.msg_buf[i].buf = bytes->data();
			bytes_list.push_back(bytes);
		}
	} while (0);

	do {
		std::lock_guard<std::mutex> lock(ctx->mtx);
		if (rval != EA_SUCCESS) {
			ack.params.status = rval;
			resp.msg_buf_num = 2;
			if (resp.msg_buf == NULL) {
				resp.msg_buf = (ea_service_message_buf_t*)calloc(
					resp.msg_buf_num, sizeof(ea_service_message_buf_t));
				EA_R_ASSERT(resp.msg_buf != NULL);
			}
		}
		resp.msg_buf[0].buf_len = sizeof(task_ack_params_t);
		resp.msg_buf[0].buf = &ack.params;
		resp.msg_buf[1].buf_len = strlen(ack.info == NULL ? "" : ack.info) + 1;
		resp.msg_buf[1].buf = (void*)(ack.info == NULL ? "" : ack.info);
		EA_R_OK(ea_service_server_response(comm, &resp));
	} while (0);

	for (auto &bytes : bytes_list) {
		delete bytes;
	}
	if (resp.msg_buf) {
		free(resp.msg_buf);
		resp.msg_buf = NULL;
	}

    return rval;
}

static int terminate_task_cb(ea_service_cb_ctx_t *comm,
	const ea_service_message_t *msg, void *args)
{
	ea_net_params_t params;
	task_ack_t ack;
	ea_service_message_t resp;
	int rval = EA_SUCCESS;
	task_config_t task_config;

	do {
		(void)args;
		memset(&params, 0, sizeof(ea_net_params_t));
		memset(&ack, 0, sizeof(task_ack_t));
		memset(&resp, 0, sizeof(ea_service_message_t));
		memcpy(&task_config.params, msg->msg_buf[0].buf, sizeof(task_config_params_t));
		{
			std::lock_guard<std::mutex> lock(g_ctx_map_mtx);
			if (g_client_ctx_map.count(task_config.params.client_id) == 0) {
				ack.params.status = -1;
				ack.info = "Not exist. Terminate task failed.";
				EA_LOG_ERROR("%s\n", ack.info);
				rval = EA_FAIL;
				break;
			}
		}
		remove_client_ctx(task_config.params.client_id);
		ack.info = "Task terminated.";
		EA_LOG_NOTICE("%s\n", ack.info);

		resp.msg_buf_num = 2;
		resp.msg_buf = (ea_service_message_buf_t*)calloc(resp.msg_buf_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(resp.msg_buf != NULL);
		resp.msg_buf[0].buf_len = sizeof(task_ack_params_t);
		resp.msg_buf[0].buf = &ack.params;
		resp.msg_buf[1].buf_len = strlen(ack.info == NULL ? "" : ack.info) + 1;
		resp.msg_buf[1].buf = (void*)(ack.info == NULL ? "" : ack.info);
		EA_R_OK(ea_service_server_response(comm, &resp));
		if (resp.msg_buf) {
			free(resp.msg_buf);
			resp.msg_buf = NULL;
		}
	} while (0);

	return rval;
}

static int run_frame_cb(ea_service_cb_ctx_t *comm, const ea_service_message_t *msg, void *args)
{
	int rval = EA_SUCCESS;
	frame_ack_t ack;
	ea_service_message_t resp;
	frame_config_t *frame_cfg;
    client_context *ctx = NULL;
	std::string info = "";
	std::stringstream stream;
	int i = 0, inport_num = 0, outport_num = 0;
	unsigned int j = 0;
	ea_tensor_t *input_tensor = NULL, *output_tensor = NULL;
	ea_net_params_t *net_params = NULL;
	uint32_t crc_result = 0;
	std::map<std::string, uint32_t> crc_result_save;

	(void)args;
	memset(&ack, 0, sizeof(frame_ack_t));
	memset(&resp, 0, sizeof(ea_service_message_t));
	do {
		frame_cfg = (frame_config_t*)msg->msg_buf[0].buf;
		ctx = create_or_get_client_ctx(frame_cfg->client_id);
		EA_R_ASSERT(ctx != NULL);
		std::lock_guard<std::mutex> lock(ctx->mtx);
		if (ctx->net == NULL) {
			stream << "Please upload task before calling run_frame.";
			info = stream.str();
			EA_LOG_ERROR("%s.\n", info.c_str());
			rval = EA_FAIL;
			break;
		}
		inport_num = ea_net_input_num(ctx->net);
		EA_R_ASSERT(inport_num > 0);
		if (msg->msg_buf_num != (uint32_t)(1 + inport_num)) {
			stream << "Buffer number [" << msg->msg_buf_num << "] should equal to [" << 1 + inport_num << "]";
			info = stream.str();
			EA_LOG_ERROR("%s.\n", info.c_str());
			rval = EA_FAIL;
			break;
		}
		if (frame_cfg->batch_size > ctx->task_cfg.params.max_batch_size) {
			stream << "Frame batch_size number [" << frame_cfg->batch_size <<
				"] should be smaller than task_cfg max_batch_size [" <<
				ctx->task_cfg.params.max_batch_size << "]";
			info = stream.str();
			EA_LOG_ERROR("%s.\n", info.c_str());
			rval = EA_FAIL;
			break;
		}
		for (i = 0; i < inport_num; ++i) {
			input_tensor = ea_net_input_by_index(ctx->net, i);
			EA_R_ASSERT(input_tensor != NULL);
			EA_R_ASSERT(msg->msg_buf[i + 1].buf_len == frame_cfg->batch_size * ea_tensor_size(input_tensor) / ea_tensor_shape(input_tensor)[EA_N]);
			memcpy(ea_tensor_data(input_tensor), msg->msg_buf[i + 1].buf, msg->msg_buf[i + 1].buf_len);
			EA_R_OK(ea_tensor_sync_cache(input_tensor, EA_CPU, EA_VP));
			// TODO: use self defined vector allocator to modify ea_socket to allocate from cavalry_mem
		}
		EA_R_BREAK();
		net_params = ea_net_params(ctx->net);
		EA_R_ASSERT(net_params != NULL);
		net_params->nvp_affinity = frame_cfg->nvp_affinity;
		net_params->priority = frame_cfg->priority;
		outport_num = ea_net_output_num(ctx->net);
		EA_R_ASSERT(outport_num > 0);
		for (j = 0; j < frame_cfg->loop_num; ++j) {
			if (ea_net_forward(ctx->net, frame_cfg->batch_size) < 0) {
				stream << "Net run failed in loop [" << i << "]";
				info = stream.str();
				EA_LOG_ERROR("%s.\n", info.c_str());
				rval = EA_FAIL;
				break;
			}
			ack.vp_time_us += net_params->vp_time_us;
			ack.vp_exec_time_us += net_params->vp_exec_time_us;
			if (frame_cfg->check_crc) {
				for (i = 0; i < outport_num; ++i) {
					output_tensor = ea_net_output_by_index(ctx->net, i);
					EA_R_ASSERT(output_tensor != NULL);
					EA_R_OK(ea_tensor_sync_cache(output_tensor, EA_VP, EA_CPU));
					crc_result = do_crc32(ea_tensor_data(output_tensor), ea_tensor_size(output_tensor));
					if (j == 0) {
						crc_result_save[ea_net_output_name(ctx->net, i)] = crc_result;
					} else {
						if (crc_result_save[ea_net_output_name(ctx->net, i)] != crc_result) {
							stream << "CRC check failed for port [" << ea_net_output_name(ctx->net, i) <<
								"] in loop[" << j << "]. CRC [" << crc_result << "] should be [" <<
								crc_result_save[ea_net_output_name(ctx->net, i)] << "]";
							info = stream.str();
							EA_LOG_ERROR("%s.\n", info.c_str());
							rval = EA_FAIL;
							break;
						} else {
							stream << "CRC check passed for port [" << ea_net_output_name(ctx->net, i) <<
								"] in loop[" << j << "]. CRC [" << crc_result << "]\n";
							info = stream.str();
							EA_LOG_NOTICE("CRC check passed for port [%s] in loop [%u], CRC [%u].\n",
								ea_net_output_name(ctx->net, i), j, crc_result);
						}
					}
				}
				EA_R_BREAK();
			}
		}
		EA_R_BREAK();
		resp.msg_buf_num = 2 + outport_num;
		resp.msg_buf = (ea_service_message_buf_t*)calloc(2 + outport_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(resp.msg_buf != NULL);

		for (i = 0; i < outport_num; ++i) {
			output_tensor = ea_net_output_by_index(ctx->net, i);
			EA_R_ASSERT(output_tensor != NULL);
			resp.msg_buf[2 + i].buf_len = ea_tensor_size(output_tensor);
			EA_R_ASSERT(resp.msg_buf[2 + i].buf_len != 0);
			resp.msg_buf[2 + i].buf = ea_tensor_data(output_tensor);
			EA_R_ASSERT(resp.msg_buf[2 + i].buf != NULL);
		}
		EA_R_BREAK();
	} while (0);

	do {
		// ack msg
		ack.status = rval;
		info = (info == "") ? ((rval < 0) ? "Inference failed." : "Inference done.") : info;
		resp.msg_buf_num = (rval < 0) ? 2 : resp.msg_buf_num;
		if (resp.msg_buf == NULL) {
			resp.msg_buf = (ea_service_message_buf_t*)calloc(
				resp.msg_buf_num, sizeof(ea_service_message_buf_t));
			EA_R_ASSERT(resp.msg_buf != NULL);
		}
		resp.msg_buf[0].buf_len = sizeof(frame_ack_t);
		resp.msg_buf[0].buf = &ack;
		resp.msg_buf[1].buf_len = info.size() + 1;
		resp.msg_buf[1].buf = (void*)info.c_str();
		EA_R_OK(ea_service_server_response(comm, &resp));
	} while (0);

	if (resp.msg_buf) {
		free(resp.msg_buf);
		resp.msg_buf = NULL;
	}

    return rval;
}

int main(int argc, char **argv) {
	int features = 0;
	int rval = EA_SUCCESS;
    ea_service_server_params_t server_params;
    ea_service_server_t *server = NULL;
	cli_params_t params;

	do {
		memset(&params, 0, sizeof(params));
		memset(&server_params, 0, sizeof(server_params));
		EA_R_OK(cli_params_t_parse(argc, argv, &params));
		EA_LOG_SET_LOCAL(params.log_level);

		features = EA_ENV_ENABLE_CAVALRY
				| EA_ENV_ENABLE_VPROC
				| EA_ENV_ENABLE_NNCTRL;
		EA_R_OK(ea_env_open(features));
		EA_R_OK(ea_utils_env_callbacks_register());

		server_params.port = params.port;
		server_params.log_level = params.log_level;
		server = ea_service_server_new(&server_params);
		EA_R_ASSERT(server != NULL);
		EA_R_OK(ea_service_server_register_func_cb(server, "upload_task", upload_task_cb, NULL));
		EA_R_OK(ea_service_server_register_func_cb(server, "run_frame", run_frame_cb, NULL));
		EA_R_OK(ea_service_server_register_func_cb(server, "terminate_task", terminate_task_cb, NULL));
		while (1) {
			ea_service_server_spin_once(server, 1000 * 1000);
		}
	} while (0);

    ea_service_server_free(server);
    for (auto &kv : g_client_ctx_map) {
		remove_client_ctx(kv.first);
	}
	ea_env_close();
    return 0;
}

