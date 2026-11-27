/*******************************************************************************
 * test_ea_topic.cpp
 *
 * History:
 *  2023/11/24 - [Du You] created
 *
 * Copyright (c) 2023 Ambarella International LP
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include <signal.h>
#include <unistd.h>
#include <getopt.h>

#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>


#define MAX_PATH_STRLEN				256
#define IMAGE_FILE_EXTENSION		"png"
#define DEFAULT_TCP_PORT_NUMBER		62023
#define TOPIC_RECEIVING_IS_READY	"receiving is ready"
#define TOPIC_BUFFER				"buffer"
#define TOPIC_BUFFER_ARRAY			"buffer array"
#define TOPIC_TENSOR				"tensor"
#define TOPIC_TENSOR_ARRAY			"tensor array"

typedef struct app_params_s {
	int mode;
	char input_dir[MAX_PATH_STRLEN + 1];
	char output_dir[MAX_PATH_STRLEN + 1];
	int log_level;
	const char *server_ip;
	int port;
} app_params_t;

enum {
	BUFFER_MODE = 0,
	BUFFER_ARRAY_MODE,
	TENSOR_MODE,
	TENSOR_ARRAY_MODE,
};

enum {
	RECEIVE_STATE_INIT = 0,
	RECEIVE_STATE_READY,
	RECEIVE_STATE_DONE,
};

typedef struct app_ctx_s {
	int sig_flag;
	app_params_t params;

	ea_img_resource_t *img_resource;
	ea_topic_t *topic_link;

	int receive_is_ready;
	int receive_is_done;
} app_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static app_ctx_t app_ctx;

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_SERVER_IP,
	OPTION_PORT,
};

static struct option long_options[] = {
	{"mode", HAS_ARG, 0, 'm'},
	{"input_dir", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"server_ip", HAS_ARG, 0, OPTION_SERVER_IP},
	{"port", HAS_ARG, 0, OPTION_PORT},
	{0, 0, 0, 0}
};

static const char *short_options = "m:i:o:l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\trunning mode. 0: buffer, 1: buffer array, 2: tensor, 3: tensor array."},
	{"", "\t\tpath to folder containing PNG images. The images will be fetched in name order for sending."},
	{"", "\t\tpath to folder saving output files for receiving."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose. Default is Notice."},
	{"", "\t\tserver IP address."},
	{"", "\t\tTCP port number."},
};

static void usage(void)
{
	printf("test_ea_topic:\n");
	for (size_t i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; i++) {
		if (isalpha(long_options[i].val)) {
			printf("-%c ", long_options[i].val);
		} else {
			printf("   ");
		}
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0)
			printf(" [%s]", hint[i].arg);
		printf("\t%s\n", hint[i].str);
	}
}

static int parse_param(int argc, char **argv, app_params_t *params)
{
	int rval = 0;
	int ch;
	int option_index = 0;
	int value;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
			case 'm':
				params->mode = atoi(optarg);
				if (params->mode != BUFFER_MODE
					&& params->mode != BUFFER_ARRAY_MODE
					&& params->mode != TENSOR_MODE
					&& params->mode != TENSOR_ARRAY_MODE) {
					printf("mode is wrong, %d\n", params->mode);
					return -1;
				}
				break;
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("input_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("input_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->input_dir, sizeof(params->input_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->input_dir, "/", MAX_PATH_STRLEN - strlen(params->input_dir));
				}
				break;
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					printf("output_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("output_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->output_dir, sizeof(params->output_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->output_dir, "/", MAX_PATH_STRLEN - strlen(params->output_dir));
				}
				break;
			case 'l':
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log level is wrong, %d\n", params->log_level);
					return -1;
				}
				break;
			case OPTION_SERVER_IP:
				value = strlen(optarg);
				if (value == 0) {
					printf("server_ip is empty\n");
					rval = -1;
					break;
				}
				params->server_ip = optarg;
				break;
			case OPTION_PORT:
				params->port = atoi(optarg);
				if (params->port < 0) {
					printf("port is wrong, %d\n", params->port);
					return -1;
				}
				break;
			default:
				printf("unknown option found: %c\n", ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, app_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(app_params_t));

	params->mode = BUFFER_MODE;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->server_ip = NULL;
	params->port = DEFAULT_TCP_PORT_NUMBER;

	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			rval = parse_param(argc, argv, params);
			if (rval < 0) {
				break;
			}
		}

		EA_LOG_SET_LOCAL(params->log_level);

		EA_LOG_NOTICE("parameters:\n");
		EA_LOG_NOTICE("\tmode: %d\n", params->mode);
		EA_LOG_NOTICE("\tinput_dir path: %s\n", params->input_dir);
		EA_LOG_NOTICE("\toutput_dir path: %s\n", params->output_dir);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\tserver IP: %s\n", params->server_ip);
		EA_LOG_NOTICE("\tport: %d\n", params->port);

		EA_R_ASSERT((strlen(params->input_dir) > 0 && strlen(params->output_dir) == 0)
			|| (strlen(params->input_dir) == 0 || strlen(params->output_dir) > 0));	// send or receive
	} while (0);

	return rval;
}

static std::string dir_name(std::string const &path, std::string const &delims = "/\\")
{
	return path.substr(0, path.find_last_of(delims) + 1);
}

static std::string base_name(std::string const &path, std::string const &delims = "/\\")
{
	return path.substr(path.find_last_of(delims) + 1);
}

static int cv_env_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	int features = 0;
	app_params_t *params = &app_ctx->params;
	ea_img_resource_file_info_t file_info;

	memset(&file_info, 0, sizeof(file_info));
	do {
		features = EA_ENV_ENABLE_CAVALRY;

		EA_R_OK(ea_env_open(features));
		ea_utils_env_callbacks_register();

		app_ctx->img_resource = ea_img_resource_new(EA_IMAGE_FOLDER, (void *)params->input_dir);
		RVAL_ASSERT(app_ctx->img_resource != NULL);
		memset(&file_info, 0, sizeof(ea_img_resource_file_info_t));
		file_info.filename_extension = IMAGE_FILE_EXTENSION;
		EA_R_OK(ea_img_resource_set_file_info(app_ctx->img_resource, &file_info));
	} while(0);

	if (rval < 0) {
		if (app_ctx->img_resource) {
			ea_img_resource_free(app_ctx->img_resource);
			app_ctx->img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(app_ctx_t *app_ctx)
{
	ea_img_resource_free(app_ctx->img_resource);
	app_ctx->img_resource = NULL;
	ea_env_close();
}

static int app_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	ea_topic_params_t topic_params;

	do {
		EA_R_OK(cv_env_init(app_ctx));

		memset(&topic_params, 0, sizeof(ea_topic_params_t));
		topic_params.server_ip = params->server_ip;
		topic_params.port = params->port;
		topic_params.log_level = params->log_level;
		app_ctx->topic_link = ea_topic_new(&topic_params);
		EA_R_ASSERT(app_ctx->topic_link != NULL);
	} while (0);

	return rval;
}

static void app_deinit(app_ctx_t *app_ctx)
{
	if (app_ctx->topic_link) {
		ea_topic_free(app_ctx->topic_link);
	}

	cv_env_deinit(app_ctx);

	memset(app_ctx, 0, sizeof(app_ctx_t));
	EA_LOG_NOTICE("app_deinit\n");
}

static void receive_ready_cb(const ea_topic_msg_int32_t *msg, void *arg)
{
	app_ctx_t *app_ctx = (app_ctx_t *)arg;

	app_ctx->receive_is_ready = msg->value;
	EA_LOG_NOTICE("receive_ready_cb is called\n");
}

static int run_send_buffer_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_img_resource_data_t data;
	ea_topic_publisher_t *publisher = NULL;
	FILE *fp = NULL;
	size_t file_size;
	size_t read_bytes;
	uint8_t *file_data = NULL;
	ea_topic_msg_buffer_t msg_buffer;
	std::string dir_path;
	std::string file_name;

	EA_LOG_NOTICE("enter run_send_buffer_mode mode.\n");

	do {
		EA_R_OK(ea_topic_create_subscription(app_ctx->topic_link, EA_TOPIC_MSG_INT32, TOPIC_RECEIVING_IS_READY,
			(ea_topic_msg_abstract_callback_t)&receive_ready_cb, app_ctx));
		while (app_ctx->receive_is_ready != RECEIVE_STATE_READY) {
			EA_LOG_NOTICE("wait receive ready...\n");
			EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));
			if (app_ctx->sig_flag) {
				break;
			}
		}

		publisher = ea_topic_create_publisher(app_ctx->topic_link, EA_TOPIC_MSG_BUFFER, TOPIC_BUFFER);
		EA_R_ASSERT(publisher != NULL);

		do {
			EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
			if (data.tensor_group == NULL) {
				msg_buffer.info = "";
				msg_buffer.size = 0;
				EA_R_OK(ea_topic_publish(publisher, &msg_buffer));
				EA_LOG_NOTICE("All files are handled\n");

				while (app_ctx->receive_is_ready != RECEIVE_STATE_DONE) {
					EA_LOG_NOTICE("wait receive ready...\n");
					EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));
					if (app_ctx->sig_flag) {
						break;
					}
				}

				break;
			}

			fp = fopen(data.file_path, "rb");
			EA_R_ASSERT(fp != NULL);

			fseek(fp, 0L, SEEK_END);
			file_size = ftell(fp);
			fseek(fp, 0L, SEEK_SET);

			file_data = (uint8_t *)malloc(file_size);
			EA_R_ASSERT(file_data != NULL);

			read_bytes = fread(file_data, 1, file_size, fp);
			EA_R_ASSERT(read_bytes == file_size);

			memset(&msg_buffer, 0, sizeof(ea_topic_msg_buffer_t));
			dir_path = dir_name(data.file_path);
			file_name = base_name(data.file_path);
			msg_buffer.header.frame_id = dir_path.c_str();
			msg_buffer.header.stamp.sec = 1;
			msg_buffer.header.stamp.nanosec = 2;
			msg_buffer.info = file_name.c_str();
			msg_buffer.size = file_size;
			msg_buffer.data = file_data;
			EA_R_OK(ea_topic_publish(publisher, &msg_buffer));

			fclose(fp);
			fp = NULL;
			free(file_data);
			file_data = NULL;
			EA_LOG_NOTICE("sent %s\n", data.file_path);

			EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data));

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	if (rval < 0) {
		if (fp) {
			fclose(fp);
		}

		if (file_data) {
			free(file_data);
		}
	}

	EA_LOG_NOTICE("exit run_send_buffer_mode mode.\n");

	return rval;
}

static void msg_buffer_cb(const ea_topic_msg_buffer_t *msg, void *arg)
{
	int rval = 0;
	app_ctx_t *app_ctx = (app_ctx_t *)arg;
	app_params_t *params = &app_ctx->params;
	std::string out_path;
	FILE *fp = NULL;
	size_t write_bytes;

	do {
		if (msg->size > 0) {
			out_path = std::string(params->output_dir) + msg->info;
			fp = fopen(out_path.c_str(), "wb");
			EA_R_ASSERT(fp != NULL);

			write_bytes = fwrite(msg->data, 1, msg->size, fp);
			EA_R_ASSERT(write_bytes == msg->size);
			fclose(fp);
			fp = NULL;

			EA_LOG_NOTICE("received %s%s\n", msg->header.frame_id, msg->info);
			EA_LOG_NOTICE("saved %s\n", out_path.c_str());
		} else {
			app_ctx->receive_is_done = 1;
			EA_LOG_NOTICE("got 0 size, consider msg buffer publish is done\n");
		}
	} while (0);

	if (rval < 0) {
		if (fp) {
			fclose(fp);
		}
	}

	EA_LOG_NOTICE("msg_buffer_cb is called\n");
}

static int run_receive_buffer_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_topic_publisher_t *publisher = NULL;
	ea_topic_msg_int32_t msg_int32;

	EA_LOG_NOTICE("enter run_receive_buffer_mode mode.\n");

	do {
		publisher = ea_topic_create_publisher(app_ctx->topic_link,
				EA_TOPIC_MSG_INT32, TOPIC_RECEIVING_IS_READY);
		EA_R_ASSERT(publisher != NULL);

		memset(&msg_int32, 0, sizeof(ea_topic_msg_int32_t));
		msg_int32.value = RECEIVE_STATE_READY;

		EA_R_OK(ea_topic_create_subscription(app_ctx->topic_link, EA_TOPIC_MSG_BUFFER, TOPIC_BUFFER,
			(ea_topic_msg_abstract_callback_t)&msg_buffer_cb, app_ctx));

		do {
			EA_R_OK(ea_topic_publish(publisher, &msg_int32));
			EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));

			if (app_ctx->receive_is_done) {
				memset(&msg_int32, 0, sizeof(ea_topic_msg_int32_t));
				msg_int32.value = RECEIVE_STATE_DONE;
				EA_R_OK(ea_topic_publish(publisher, &msg_int32));
				break;
			}

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	EA_LOG_NOTICE("exit run_receive_buffer_mode mode.\n");

	return rval;
}

#define BUFFER_ARRAY_MAX_SIZE	2

static int run_send_buffer_array_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_img_resource_data_t data[BUFFER_ARRAY_MAX_SIZE];
	ea_topic_msg_buffer_t msg_buffer_group[BUFFER_ARRAY_MAX_SIZE];
	ea_topic_msg_buffer_array_t msg_buffer_array;
	size_t i, k;
	ea_topic_publisher_t *publisher = NULL;
	FILE *fp = NULL;
	size_t file_size;
	size_t read_bytes;
	uint8_t *file_data[BUFFER_ARRAY_MAX_SIZE] = {NULL};
	std::string dir_path[BUFFER_ARRAY_MAX_SIZE];
	std::string file_name[BUFFER_ARRAY_MAX_SIZE];

	EA_LOG_NOTICE("enter run_send_buffer_array_mode mode.\n");

	do {
		EA_R_OK(ea_topic_create_subscription(app_ctx->topic_link, EA_TOPIC_MSG_INT32, TOPIC_RECEIVING_IS_READY,
			(ea_topic_msg_abstract_callback_t)&receive_ready_cb, app_ctx));
		while (app_ctx->receive_is_ready != RECEIVE_STATE_READY) {
			EA_LOG_NOTICE("wait receive ready...\n");
			EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));
			if (app_ctx->sig_flag) {
				break;
			}
		}

		publisher = ea_topic_create_publisher(app_ctx->topic_link, EA_TOPIC_MSG_BUFFER_ARRAY, TOPIC_BUFFER_ARRAY);
		EA_R_ASSERT(publisher != NULL);

		do {
			for (i = 0; i < BUFFER_ARRAY_MAX_SIZE; i++) {
				EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data[i]));
				if (data[i].tensor_group == NULL) {
					break;
				}

				fp = fopen(data[i].file_path, "rb");
				EA_R_ASSERT(fp != NULL);

				fseek(fp, 0L, SEEK_END);
				file_size = ftell(fp);
				fseek(fp, 0L, SEEK_SET);

				file_data[i] = (uint8_t *)malloc(file_size);
				EA_R_ASSERT(file_data[i] != NULL);

				read_bytes = fread(file_data[i], 1, file_size, fp);
				EA_R_ASSERT(read_bytes == file_size);

				memset(&msg_buffer_group[i], 0, sizeof(ea_topic_msg_buffer_t));
				dir_path[i] = dir_name(data[i].file_path);
				file_name[i] = base_name(data[i].file_path);
				msg_buffer_group[i].header.frame_id = dir_path[i].c_str();
				msg_buffer_group[i].header.stamp.sec = 1;
				msg_buffer_group[i].header.stamp.nanosec = 2;
				msg_buffer_group[i].info = file_name[i].c_str();
				msg_buffer_group[i].size = file_size;
				msg_buffer_group[i].data = file_data[i];

				fclose(fp);
				fp = NULL;
				EA_LOG_NOTICE("read %s\n", data[i].file_path);

				EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data[i]));
			}
			EA_R_BREAK();

			memset(&msg_buffer_array, 0, sizeof(ea_topic_msg_buffer_array_t));
			msg_buffer_array.size = i;
			msg_buffer_array.buffers = msg_buffer_group;
			EA_R_OK(ea_topic_publish(publisher, &msg_buffer_array));

			for (k = 0; k < i; k++) {
				if (file_data[k]) {
					free(file_data[k]);
					file_data[k] = NULL;
				}
			}

			EA_LOG_NOTICE("sent %lu files\n", i);

			if (i > 0 && i < BUFFER_ARRAY_MAX_SIZE) {
				memset(&msg_buffer_array, 0, sizeof(ea_topic_msg_buffer_array_t));
				msg_buffer_array.size = 0;		// send 0 size to notify receiver that send is done.
				msg_buffer_array.buffers = NULL;
				EA_R_OK(ea_topic_publish(publisher, &msg_buffer_array));
				EA_LOG_NOTICE("All files are handled\n");
				i = 0;
			}

			if (i == 0) {
				while (app_ctx->receive_is_ready != RECEIVE_STATE_DONE) {
					EA_LOG_NOTICE("wait receive done...\n");
					EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));
					if (app_ctx->sig_flag) {
						break;
					}
				}

				break;
			}

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	if (rval < 0) {
		for (i = 0; i < BUFFER_ARRAY_MAX_SIZE; i++) {
			if (file_data[i]) {
				free(file_data[i]);
			}
		}

		if (fp) {
			fclose(fp);
		}
	}

	EA_LOG_NOTICE("exit run_send_buffer_array_mode mode.\n");

	return rval;
}


static void msg_buffer_array_cb(const ea_topic_msg_buffer_array_t *msg, void *arg)
{
	int rval = 0;
	app_ctx_t *app_ctx = (app_ctx_t *)arg;
	app_params_t *params = &app_ctx->params;
	std::string out_path;
	FILE *fp = NULL;
	size_t write_bytes;
	size_t i;

	do {
		if (msg->size > 0) {
			for (i = 0; i < msg->size; i++) {
				out_path = std::string(params->output_dir) + msg->buffers[i].info;
				fp = fopen(out_path.c_str(), "wb");
				EA_R_ASSERT(fp != NULL);

				write_bytes = fwrite(msg->buffers[i].data, 1, msg->buffers[i].size, fp);
				EA_R_ASSERT(write_bytes == msg->buffers[i].size);
				fclose(fp);
				fp = NULL;

				EA_LOG_NOTICE("received %s%s\n", msg->buffers[i].header.frame_id, msg->buffers[i].info);
				EA_LOG_NOTICE("saved %s\n", out_path.c_str());
			}

			EA_LOG_NOTICE("received %u files\n", msg->size);
		} else {
			app_ctx->receive_is_done = 1;
			EA_LOG_NOTICE("got 0 size, consider msg buffer array publish is done\n");
		}
	} while (0);

	if (rval < 0) {
		if (fp) {
			fclose(fp);
		}
	}

	EA_LOG_NOTICE("msg_buffer_array_cb is called\n");
}

static int run_receive_buffer_array_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_topic_publisher_t *publisher = NULL;
	ea_topic_msg_int32_t msg_int32;

	EA_LOG_NOTICE("enter run_receive_buffer_array_mode mode.\n");

	do {
		publisher = ea_topic_create_publisher(app_ctx->topic_link,
				EA_TOPIC_MSG_INT32, TOPIC_RECEIVING_IS_READY);
		EA_R_ASSERT(publisher != NULL);

		memset(&msg_int32, 0, sizeof(ea_topic_msg_int32_t));
		msg_int32.value = RECEIVE_STATE_READY;

		EA_R_OK(ea_topic_create_subscription(app_ctx->topic_link, EA_TOPIC_MSG_BUFFER_ARRAY, TOPIC_BUFFER_ARRAY,
			(ea_topic_msg_abstract_callback_t)&msg_buffer_array_cb, app_ctx));

		do {
			EA_R_OK(ea_topic_publish(publisher, &msg_int32));
			EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));

			if (app_ctx->receive_is_done) {
				memset(&msg_int32, 0, sizeof(ea_topic_msg_int32_t));
				msg_int32.value = RECEIVE_STATE_DONE;
				EA_R_OK(ea_topic_publish(publisher, &msg_int32));
				break;
			}

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	EA_LOG_NOTICE("exit run_receive_buffer_array_mode mode.\n");

	return rval;
}

static int run_send_tensor_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_img_resource_data_t data;
	ea_topic_publisher_t *publisher = NULL;
	ea_topic_msg_tensor_t msg_tensor;
	std::string dir_path;
	std::string file_name;
	const ea_data_format_t *data_format = NULL;
	const size_t *shape = NULL;
	size_t pitch = 0;

	EA_LOG_NOTICE("enter run_send_tensor_mode mode.\n");

	do {
		EA_R_OK(ea_topic_create_subscription(app_ctx->topic_link, EA_TOPIC_MSG_INT32, TOPIC_RECEIVING_IS_READY,
			(ea_topic_msg_abstract_callback_t)&receive_ready_cb, app_ctx));
		while (app_ctx->receive_is_ready != RECEIVE_STATE_READY) {
			EA_LOG_NOTICE("wait receive ready...\n");
			EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));
			if (app_ctx->sig_flag) {
				break;
			}
		}

		publisher = ea_topic_create_publisher(app_ctx->topic_link, EA_TOPIC_MSG_TENSOR, TOPIC_TENSOR);
		EA_R_ASSERT(publisher != NULL);

		do {
			EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
			if (data.tensor_group == NULL) {
				memset(&msg_tensor, 0, sizeof(ea_topic_msg_tensor_t));
				msg_tensor.info = "";
				EA_R_OK(ea_topic_publish(publisher, &msg_tensor));
				EA_LOG_NOTICE("All files are handled\n");
				while (app_ctx->receive_is_ready != RECEIVE_STATE_DONE) {
					EA_LOG_NOTICE("wait receive ready...\n");
					EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));
					if (app_ctx->sig_flag) {
						break;
					}
				}

				break;
			}

			memset(&msg_tensor, 0, sizeof(ea_topic_msg_tensor_t));

			data_format = ea_tensor_data_format(data.tensor_group[0]);
			RVAL_ASSERT(data_format != NULL);
			shape = ea_tensor_shape(data.tensor_group[0]);
			RVAL_ASSERT(shape != NULL);
			pitch =  ea_tensor_pitch(data.tensor_group[0]);
			dir_path = dir_name(data.file_path);
			file_name = base_name(data.file_path);

			msg_tensor.header.frame_id = dir_path.c_str();
			msg_tensor.header.stamp.sec = 1;
			msg_tensor.header.stamp.nanosec = 2;
			msg_tensor.info = file_name.c_str();
			msg_tensor.data_format.sign = data_format->sign;
			msg_tensor.data_format.datasize = data_format->datasize;
			msg_tensor.data_format.exp_offset = data_format->exp_offset;
			msg_tensor.data_format.exp_bits = data_format->exp_bits;
			msg_tensor.shape.n = shape[EA_N];
			msg_tensor.shape.c = shape[EA_C];
			msg_tensor.shape.h = shape[EA_H];
			msg_tensor.shape.w = shape[EA_W];
			msg_tensor.pitch = pitch;
			msg_tensor.data = (const uint8_t *)ea_tensor_data(*(data.tensor_group));

			EA_R_OK(ea_topic_publish(publisher, &msg_tensor));

			EA_LOG_NOTICE("sent %s\n", data.file_path);

			EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data));

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	EA_LOG_NOTICE("exit run_send_tensor_mode mode.\n");

	return rval;
}

static void msg_tensor_cb(const ea_topic_msg_tensor_t *msg, void *arg)
{
	int rval = 0;
	app_ctx_t *app_ctx = (app_ctx_t *)arg;
	app_params_t *params = &app_ctx->params;
	std::string out_path;
	ea_tensor_t *tensor = NULL;
	size_t *shape = NULL;
	ea_data_type_t dtype = EA_U8;

	do {
		if (msg->pitch > 0) {
			out_path = std::string(params->output_dir) + msg->info;
			shape = (size_t *)malloc(4 * sizeof(size_t));
			RVAL_ASSERT(shape != NULL);
			memset(shape, 0, 4 * sizeof(size_t));

			shape[0] = msg->shape.n;
			shape[1] = msg->shape.c;
			shape[2] = msg->shape.h;
			shape[3] = msg->shape.w;

			EA_R_ASSERT(0 == msg->data_format.sign);
			EA_R_ASSERT(0 == msg->data_format.datasize);
			EA_R_ASSERT(0 == msg->data_format.exp_offset);
			EA_R_ASSERT(0 == msg->data_format.exp_bits);

			tensor = ea_tensor_new_from_other_buffer(EA_MEM_HEAP, 0, dtype, shape,
											(size_t)msg->pitch, (void *)msg->data, 0);
			RVAL_ASSERT(tensor != NULL);
			EA_R_OK(ea_tensor_to_image(tensor, EA_TENSOR_COLOR_MODE_BGR, out_path.c_str()));

			EA_LOG_NOTICE("saved %s\n", out_path.c_str());
		} else {
			app_ctx->receive_is_done = 1;
			EA_LOG_NOTICE("got 0 size, consider msg tensor publish is done\n");
		}
	} while (0);

	if (shape) {
		free(shape);
		shape = NULL;
	}

	if (rval < 0) {
		ea_tensor_free(tensor);
	}

	EA_LOG_NOTICE("msg_tensor_cb is called\n");
}

static int run_receive_tensor_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_topic_publisher_t *publisher = NULL;
	ea_topic_msg_int32_t msg_int32;

	EA_LOG_NOTICE("enter run_receive_tensor_mode mode.\n");

	do {
		publisher = ea_topic_create_publisher(app_ctx->topic_link,
					EA_TOPIC_MSG_INT32, TOPIC_RECEIVING_IS_READY);
		EA_R_ASSERT(publisher != NULL);

		memset(&msg_int32, 0, sizeof(ea_topic_msg_int32_t));
		msg_int32.value = RECEIVE_STATE_READY;

		EA_R_OK(ea_topic_create_subscription(app_ctx->topic_link, EA_TOPIC_MSG_TENSOR, TOPIC_TENSOR,
			(ea_topic_msg_abstract_callback_t)&msg_tensor_cb, app_ctx));

		do {
			EA_R_OK(ea_topic_publish(publisher, &msg_int32));
			EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));

			if (app_ctx->receive_is_done) {
				memset(&msg_int32, 0, sizeof(ea_topic_msg_int32_t));
				msg_int32.value = RECEIVE_STATE_DONE;
				EA_R_OK(ea_topic_publish(publisher, &msg_int32));
				break;
			}

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	EA_LOG_NOTICE("exit run_receive_tensor_mode mode.\n");

	return rval;
}

#define TENSOR_ARRAY_MAX_SIZE	2

static int run_send_tensor_array_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	size_t i = 0, k = 0;
	ea_img_resource_data_t data[TENSOR_ARRAY_MAX_SIZE];
	ea_topic_msg_tensor_t msg_tensor_group[TENSOR_ARRAY_MAX_SIZE];
	ea_topic_msg_tensor_array_t msg_tensor_array;
	ea_topic_publisher_t *publisher = NULL;
	std::string dir_path[TENSOR_ARRAY_MAX_SIZE];
	std::string file_name[TENSOR_ARRAY_MAX_SIZE];

	EA_LOG_NOTICE("enter run_send_tensor_array_mode mode.\n");

	do {
		EA_R_OK(ea_topic_create_subscription(app_ctx->topic_link, EA_TOPIC_MSG_INT32, TOPIC_RECEIVING_IS_READY,
			(ea_topic_msg_abstract_callback_t)&receive_ready_cb, app_ctx));
		while (app_ctx->receive_is_ready != RECEIVE_STATE_READY) {
			EA_LOG_NOTICE("wait receive ready...\n");
			EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));
			if (app_ctx->sig_flag) {
				break;
			}
		}

		publisher = ea_topic_create_publisher(app_ctx->topic_link, EA_TOPIC_MSG_TENSOR_ARRAY, TOPIC_TENSOR_ARRAY);
		EA_R_ASSERT(publisher != NULL);

		do {
			for (i = 0; i < TENSOR_ARRAY_MAX_SIZE; i++) {
				EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data[i]));
				if (data[i].tensor_group == NULL) {
					break;
				}

				memset(&msg_tensor_group[i], 0, sizeof(ea_topic_msg_tensor_t));

				dir_path[i] = dir_name(data[i].file_path);
				file_name[i] = base_name(data[i].file_path);
				msg_tensor_group[i].header.frame_id = dir_path[i].c_str();
				msg_tensor_group[i].header.stamp.sec = 1;
				msg_tensor_group[i].header.stamp.nanosec = 2;
				msg_tensor_group[i].info = file_name[i].c_str();
				msg_tensor_group[i].data_format.sign = (int8_t)ea_tensor_data_format(data[i].tensor_group[0])->sign;
				msg_tensor_group[i].data_format.datasize = (int8_t)ea_tensor_data_format(data[i].tensor_group[0])->datasize;
				msg_tensor_group[i].data_format.exp_offset = (int8_t)ea_tensor_data_format(data[i].tensor_group[0])->exp_offset;
				msg_tensor_group[i].data_format.exp_bits = (int8_t)ea_tensor_data_format(data[i].tensor_group[0])->exp_bits;
				msg_tensor_group[i].shape.n = (uint32_t)ea_tensor_shape(data[i].tensor_group[0])[EA_N];
				msg_tensor_group[i].shape.c = (uint32_t)ea_tensor_shape(data[i].tensor_group[0])[EA_C];
				msg_tensor_group[i].shape.h = (uint32_t)ea_tensor_shape(data[i].tensor_group[0])[EA_H];
				msg_tensor_group[i].shape.w = (uint32_t)ea_tensor_shape(data[i].tensor_group[0])[EA_W];
				msg_tensor_group[i].pitch = (uint32_t)ea_tensor_pitch(data[i].tensor_group[0]);
				msg_tensor_group[i].data = (const uint8_t *)ea_tensor_data(data[i].tensor_group[0]);
			}

			EA_R_BREAK();

			memset(&msg_tensor_array, 0, sizeof(ea_topic_msg_tensor_array_t));
			msg_tensor_array.size = i;
			msg_tensor_array.tensors = msg_tensor_group;
			EA_R_OK(ea_topic_publish(publisher, &msg_tensor_array));

			for (k = 0; k < i; k++) {
				EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data[k]));
			}

			EA_LOG_NOTICE("sent %lu files\n", i);

			if (i > 0 && i < TENSOR_ARRAY_MAX_SIZE) {
				memset(&msg_tensor_array, 0, sizeof(ea_topic_msg_tensor_array_t));
				msg_tensor_array.size = 0;	// send size 0 to notify receiver the send is done
				msg_tensor_array.tensors = NULL;
				EA_R_OK(ea_topic_publish(publisher, &msg_tensor_array));
				EA_LOG_NOTICE("All files are handled\n");
				i = 0;
			}

			if (i == 0) {
				while (app_ctx->receive_is_ready != RECEIVE_STATE_DONE) {
					EA_LOG_NOTICE("wait receive done...\n");
					EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));
					if (app_ctx->sig_flag) {
						break;
					}
				}

				break;
			}

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	EA_LOG_NOTICE("exit run_send_buffer_array_mode mode.\n");

	return rval;
}

static void msg_tensor_array_cb(const ea_topic_msg_tensor_array_t *msg, void *arg)
{
	int rval = 0;
	app_ctx_t *app_ctx = (app_ctx_t *)arg;
	app_params_t *params = &app_ctx->params;
	std::string out_path;
	ea_tensor_t *tensor = NULL;
	size_t *shape = NULL;
	ea_data_type_t dtype = EA_U8;
	size_t i = 0;

	do {
		if (msg->size > 0) {
			shape = (size_t *)malloc(4 * sizeof(size_t));
			RVAL_ASSERT(shape != NULL);
			for (i = 0; i < msg->size; i++) {
				out_path = std::string(params->output_dir) + msg->tensors[i].info;
				memset(shape, 0, 4 * sizeof(size_t));

				shape[0] = msg->tensors[i].shape.n;
				shape[1] = msg->tensors[i].shape.c;
				shape[2] = msg->tensors[i].shape.h;
				shape[3] = msg->tensors[i].shape.w;

				EA_R_ASSERT(0 == msg->tensors[i].data_format.sign);
				EA_R_ASSERT(0 == msg->tensors[i].data_format.datasize);
				EA_R_ASSERT(0 == msg->tensors[i].data_format.exp_offset);
				EA_R_ASSERT(0 == msg->tensors[i].data_format.exp_bits);

				tensor = ea_tensor_new_from_other_buffer(EA_MEM_HEAP, 0, dtype, shape,
										(size_t)msg->tensors[i].pitch, (void *)msg->tensors[i].data, 0);
				RVAL_ASSERT(tensor != NULL);
				EA_R_OK(ea_tensor_to_image(tensor, EA_TENSOR_COLOR_MODE_BGR, out_path.c_str()));
				EA_LOG_NOTICE("received %s%s\n", msg->tensors[i].header.frame_id, msg->tensors[i].info);
				EA_LOG_NOTICE("saved %s\n", out_path.c_str());
			}

			EA_LOG_NOTICE("received %u files\n", msg->size);
		} else {
			app_ctx->receive_is_done = 1;
			EA_LOG_NOTICE("got 0 size, consider msg tensor array publish is done\n");
		}
	} while (0);

	if (shape) {
		free(shape);
		shape = NULL;
	}

	if (rval < 0) {
		ea_tensor_free(tensor);
	}

	EA_LOG_NOTICE("msg_tensor_array_cb is called\n");
}


static int run_receive_tensor_array_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	ea_topic_publisher_t *publisher = NULL;
	ea_topic_msg_int32_t msg_int32;

	EA_LOG_NOTICE("enter run_receive_tensor_array_mode mode.\n");

	do {
		publisher = ea_topic_create_publisher(app_ctx->topic_link,
				EA_TOPIC_MSG_INT32, TOPIC_RECEIVING_IS_READY);
		EA_R_ASSERT(publisher != NULL);

		memset(&msg_int32, 0, sizeof(ea_topic_msg_int32_t));
		msg_int32.value = RECEIVE_STATE_READY;

		EA_R_OK(ea_topic_create_subscription(app_ctx->topic_link, EA_TOPIC_MSG_TENSOR_ARRAY, TOPIC_TENSOR_ARRAY,
			(ea_topic_msg_abstract_callback_t)&msg_tensor_array_cb, app_ctx));

		do {
			EA_R_OK(ea_topic_publish(publisher, &msg_int32));
			EA_R_OK(ea_topic_spin_once(app_ctx->topic_link, 1000 * 1000));

			if (app_ctx->receive_is_done) {
				memset(&msg_int32, 0, sizeof(ea_topic_msg_int32_t));
				msg_int32.value = RECEIVE_STATE_DONE;
				EA_R_OK(ea_topic_publish(publisher, &msg_int32));
				break;
			}

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	EA_LOG_NOTICE("exit run_receive_tensor_array_mode mode.\n");

	return rval;
}

static int app_run_loop(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;

	do {
		if (strlen(params->input_dir) > 0) {
			if (params->mode == BUFFER_MODE) {
				EA_R_OK(run_send_buffer_mode(app_ctx));
			} else if (params->mode == BUFFER_ARRAY_MODE) {
				EA_R_OK(run_send_buffer_array_mode(app_ctx));
			} else if (params->mode == TENSOR_MODE) {
				EA_R_OK(run_send_tensor_mode(app_ctx));
			} else {
				EA_R_OK(run_send_tensor_array_mode(app_ctx));
			}
		} else {
			if (params->mode == BUFFER_MODE) {
				EA_R_OK(run_receive_buffer_mode(app_ctx));
			} else if (params->mode == BUFFER_ARRAY_MODE) {
				EA_R_OK(run_receive_buffer_array_mode(app_ctx));
			} else if (params->mode == TENSOR_MODE) {
				EA_R_OK(run_receive_tensor_mode(app_ctx));
			} else {
				EA_R_OK(run_receive_tensor_array_mode(app_ctx));
			}
		}
	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	app_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&app_ctx, 0, sizeof(app_ctx_t));

	do {
		rval = init_param(argc, argv, &app_ctx.params);
		if (rval < 0) {
			break;
		}

		EA_R_OK(app_init(&app_ctx));
		EA_R_OK(app_run_loop(&app_ctx));
	} while (0);

	app_deinit(&app_ctx);

	return rval;
}
