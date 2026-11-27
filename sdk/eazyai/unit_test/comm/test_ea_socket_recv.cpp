/*******************************************************************************
 * test_ea_socket_recv.cpp
 *
 * History:
 *  2024/12/26 - [Junshuai ZHU] created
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <signal.h>
#include <unistd.h>
#include <getopt.h>
#include <unistd.h>
#include <pthread.h>
#include <map>
#include <mutex>
#include <openssl/evp.h>
#include <openssl/md5.h>
#include <core/eazyai_core.h>
#include <comm/ea_socket.h>

#define MAX_PATH_STRLEN				256
#define DEFAULT_TCP_PORT_NUMBER		62023

typedef struct app_params_s {
	char output_folder[MAX_PATH_STRLEN];
	int log_level;
	const char *server_ip;
	int port;
} app_params_t;

typedef struct socket_ctx_s {
	int sig_flag;
	app_params_t params;
	ea_socket_t *socket;
} socket_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static socket_ctx_t socket_ctx;
static std::mutex data_mutex;

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_SERVER_IP,
	OPTION_PORT,
};

static struct option long_options[] = {
	{"output_folder", HAS_ARG, 0, 'o'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"port", HAS_ARG, 0, OPTION_PORT},
	{0, 0, 0, 0}
};

static const char *short_options = "o:l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tpath to folder saving output files for receiving."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose. Default is Notice."},
	{"", "\t\tTCP port number."},
};

static void usage(void)
{
	printf("test_ea_socket_recv:\n");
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
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					printf("output_folder is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("output_folder should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->output_folder, sizeof(params->output_folder), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->output_folder, "/", MAX_PATH_STRLEN - strlen(params->output_folder));
				}
				break;
			case 'l':
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log level is wrong, %d\n", params->log_level);
					return -1;
				}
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
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->port = DEFAULT_TCP_PORT_NUMBER;

	do {
		rval = parse_param(argc, argv, params);
		if (rval < 0) {
			usage();
			break;
		}

		EA_LOG_SET_LOCAL(params->log_level);

		EA_LOG_NOTICE("parameters:\n");
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\tport: %d\n", params->port);
		if (strlen(params->output_folder) > 0) {
			EA_LOG_NOTICE("\toutput_dir path: %s\n", params->output_folder);
			if (access(params->output_folder, F_OK) != 0) {
				EA_LOG_ERROR("Folder [%s] doesn't exist.\n", params->output_folder);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int app_init(socket_ctx_t *socket_ctx)
{
	int rval = 0;
	ea_socket_params_t socket_param;

	do {
		memset(&socket_param, 0, sizeof(ea_socket_params_t));
		socket_param.port = socket_ctx->params.port;
		socket_param.log_level = socket_ctx->params.log_level;
		socket_param.mode = 1;
		socket_ctx->socket = ea_socket_new(&socket_param);
		EA_R_ASSERT(socket_ctx->socket != NULL);
	} while (0);

	return rval;
}

static void app_deinit(socket_ctx_t *socket_ctx)
{
	if (socket_ctx) {
		if (socket_ctx->socket) {
			ea_socket_free(socket_ctx->socket);
			socket_ctx->socket = NULL;
		}
		memset(socket_ctx, 0, sizeof(socket_ctx_t));
	}

	EA_LOG_NOTICE("app_deinit\n");
}

void print_md5_sum(unsigned char* md) {
    int i;
    for(i=0; i < MD5_DIGEST_LENGTH; i++) {
        printf("%02x",md[i]);
    }
	printf("\n");
}

static int recv_count = 0;

static void* recv_func(void *args)
{
	int p_fd = 0;
	void *p_buf = NULL;
	size_t p_len = 0;
	std::string filename = socket_ctx.params.output_folder;
	int count = 0;
	FILE *f = NULL;
	int rval = EA_SUCCESS;
	unsigned char result[MD5_DIGEST_LENGTH];
	long int tid = 0;
	char *file_name_c = NULL;

	do {
		(void)args;
		data_mutex.lock();
		ea_socket_read(socket_ctx.socket, 1000 * 1000, &p_fd, &p_buf, &p_len);

		if (p_len > 0) {
			recv_count++;
			printf("[%d] recv len %ld, MD5: ", recv_count, p_len);
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
			EVP_Q_digest(NULL, "MD5", NULL, p_buf, p_len, result, NULL);
#else
			MD5((unsigned char*)p_buf, p_len, result);
#endif
			print_md5_sum(result);

			if (strlen(socket_ctx.params.output_folder) > 0) {
				filename = socket_ctx.params.output_folder;
				filename += "/";
				tid = pthread_self();
				filename += std::to_string(pthread_self());
				filename += "_";
				filename += std::to_string(count);
				filename += ".bin";
				file_name_c = (char*)filename.c_str();
				f = fopen(file_name_c, "w+");
				EA_R_ASSERT(f != NULL);
				printf("Thread [%ld] received file len: %ld ", tid, p_len);
				rval = fwrite(p_buf, 1, p_len, f);
				EA_R_ASSERT((int)p_len == rval);
				fclose(f);
				++count;
			}
		}
		data_mutex.unlock();
		usleep(1000);
	} while (socket_ctx.sig_flag != 1);
	return NULL;
}

static int app_run(socket_ctx_t *socket_ctx)
{
	int rval = EA_SUCCESS;
	pthread_t tid[2];
	uint32_t i = 0, thread_num = 1;

	do {
		(void)socket_ctx;
		for (i = 0; i < thread_num; ++i) {
			rval = pthread_create(&tid[i], NULL, recv_func, NULL);
			if (rval != 0) {
				rval = EA_FAIL;
				// Send back msg
				break;
			}
		}
		for (i = 0; i < thread_num; ++i) {
			rval = pthread_join(tid[i], NULL);
		}

	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	socket_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&socket_ctx, 0, sizeof(socket_ctx_t));

	do {
		rval = init_param(argc, argv, &socket_ctx.params);
		if (rval < 0) {
			break;
		}

		EA_R_OK(app_init(&socket_ctx));
		EA_R_OK(app_run(&socket_ctx));
	} while (0);

	app_deinit(&socket_ctx);

	return rval;
}
