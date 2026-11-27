/*******************************************************************************
 * test_ea_socket_send.cpp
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
#include <sys/stat.h>
#include <sys/mman.h>
#include <openssl/md5.h>
#include <openssl/evp.h>
#include <fcntl.h>

#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>
#include <comm/ea_socket.h>

#define MAX_PATH_STRLEN				256
#define DEFAULT_TCP_PORT_NUMBER		62023

typedef struct ea_socket_multi_thread_s {
	ea_socket_t *socket;
	void *p_buf;
	uint32_t p_len;
} ea_socket_multi_thread_t;

typedef struct app_params_s {
	char input_filepath[MAX_PATH_STRLEN + 1];
	int log_level;
	const char *server_ip;
	int port;
	uint32_t thread_num;
} app_params_t;

typedef struct socket_ctx_s {
	int sig_flag;
	app_params_t params;
	ea_socket_t **socket;
} socket_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static socket_ctx_t socket_ctx;

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_SERVER_IP,
	OPTION_PORT,
};

static struct option long_options[] = {
	{"input_filepath", HAS_ARG, 0, 'i'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"server_ip", HAS_ARG, 0, OPTION_SERVER_IP},
	{"port", HAS_ARG, 0, OPTION_PORT},
	{"thread_num", HAS_ARG, 0, 't'},
	{0, 0, 0, 0}
};

static const char *short_options = "i:l:t:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tpath to the target file to transfer."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose. Default is Notice."},
	{"", "\t\tserver IP address."},
	{"", "\t\tTCP port number."},
	{"", "\t\tsend thread number."},
};

static void usage(void)
{
	printf("test_ea_socket_send:\n");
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
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("input_filepath is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("input_filepath should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->input_filepath, sizeof(params->input_filepath), "%s", optarg);
				break;
			case 'l':
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log level is wrong, %d\n", params->log_level);
					return -1;
				}
				break;
			case 't':
				params->thread_num = (uint32_t)atoi(optarg);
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
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->server_ip = "127.0.0.1";
	params->port = DEFAULT_TCP_PORT_NUMBER;
	params->thread_num = 10;

	do {
		rval = parse_param(argc, argv, params);
		if (rval < 0) {
			usage();
			break;
		}

		EA_LOG_SET_LOCAL(params->log_level);

		EA_LOG_NOTICE("parameters:\n");
		EA_LOG_NOTICE("\tinput_dir path: %s\n", params->input_filepath);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\tserver IP: %s\n", params->server_ip);
		EA_LOG_NOTICE("\tport: %d\n", params->port);

	} while (0);

	return rval;
}

static void *send_mt_func(void *params)
{
	int rval = EA_SUCCESS;
	ea_socket_multi_thread_t *mt = (ea_socket_multi_thread_t*)params;

	do {
		EA_R_OK(ea_socket_send(mt->socket, mt->p_buf, mt->p_len));
		//printf("Thread [%ld] send len %ld.\n", pthread_self(), mt->p_len);
	} while (0);
	return NULL;
}

void print_md5_sum(unsigned char* md) {
    int i;
    for(i=0; i <MD5_DIGEST_LENGTH; i++) {
        printf("%02x",md[i]);
    }
	printf("\n");
}

static int send_mt(socket_ctx_t *socket_ctx)
{
	int rval = EA_SUCCESS;
	ea_socket_multi_thread_t *mt;
	pthread_t *tid = NULL;
	std::string filename = socket_ctx->params.input_filepath;
	int f = 0;
	size_t p_len = 0;
	uint32_t i = 0, thread_num = socket_ctx->params.thread_num;
	unsigned char result[MD5_DIGEST_LENGTH];
	struct stat statbuf;

	do {
		EA_R_ASSERT(socket_ctx != NULL);
		memset(&statbuf, 0, sizeof(statbuf));
		mt = (ea_socket_multi_thread_t*)calloc(thread_num, sizeof(ea_socket_multi_thread_t));
		for (i = 0; i < thread_num; ++i) {
			f = open(filename.c_str(), O_RDONLY);
			EA_R_ASSERT(f > 0);
			if (fstat(f, &statbuf) != 0) {
				EA_LOG_ERROR("%s\n", strerror(errno));
				rval = -1;
				break;
			}
			p_len = statbuf.st_size;
			mt[i].p_buf = calloc(1, p_len);
			EA_R_ASSERT(mt[i].p_buf != NULL);
			mt[i].p_len = p_len;
			rval = read(f, mt[i].p_buf, p_len);
			printf("Read file len %d, MD5: ", rval);
			EA_R_ASSERT((int)p_len == rval);
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
			EVP_Q_digest(NULL, "MD5", NULL, (unsigned char*)mt[i].p_buf, p_len, result, NULL);
#else
			MD5((unsigned char*)mt[i].p_buf, p_len, result);
#endif

			print_md5_sum(result);
			close(f);
		}
		tid = (pthread_t*)calloc(thread_num, sizeof(pthread_t));
		for (i = 0; i < thread_num; ++i) {
			mt[i].socket = socket_ctx->socket[i];
			rval = pthread_create(&tid[i], NULL, send_mt_func, &mt[i]);
			if (rval != 0) {
				rval = EA_FAIL;
				// Send back msg
				break;
			}
		}
		EA_R_BREAK();
		for (i = 0; i < thread_num; ++i) {
			rval = pthread_join(tid[i], NULL);
			if (rval != 0) {
				perror("pthread_join");
				rval = EA_FAIL;
				break;
			}
		}

	} while (0);
	if (mt) {
		for (i = 0; i < thread_num; ++i) {
			if (mt[i].p_buf) {
				free(mt[i].p_buf);
				mt[i].p_buf = NULL;
			}
		}
		free(mt);
		mt = NULL;
	}
	return rval;
}

static int app_init(socket_ctx_t *socket_ctx)
{
	int rval = 0;
	ea_socket_params_t socket_param;
	uint64_t i = 0;

	do {
		memset(&socket_param, 0, sizeof(ea_socket_params_t));
		socket_param.server_ip = socket_ctx->params.server_ip;
		socket_param.port = socket_ctx->params.port;
		socket_param.mode = 2;
		socket_param.connect_timeout = 1000000;
		socket_param.log_level = socket_ctx->params.log_level;
		/* 0: None, 1: Error, 2: Notice, 3: Debug, 4:Verbose */
		socket_ctx->socket = (ea_socket_t**)calloc(socket_ctx->params.thread_num, sizeof(unsigned long));
		for (i = 0; i < socket_ctx->params.thread_num; ++i) {
			socket_ctx->socket[i] = ea_socket_new(&socket_param);
			EA_R_ASSERT(socket_ctx->socket[i] != NULL);
			usleep(1000);
		}
	} while (0);

	return rval;
}

static void app_deinit(socket_ctx_t *socket_ctx)
{
	uint64_t i = 0;

	if (socket_ctx) {
		for (i = 0; i < socket_ctx->params.thread_num; ++i) {
			if (socket_ctx->socket[i]) {
				ea_socket_free(socket_ctx->socket[i]);
				socket_ctx->socket[i] = NULL;
			}
		}
		free(socket_ctx->socket);
		socket_ctx->socket = NULL;
		memset(socket_ctx, 0, sizeof(socket_ctx_t));
	}

	EA_LOG_NOTICE("app_deinit\n");
}

static int app_run(socket_ctx_t *socket_ctx)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_OK(send_mt(socket_ctx));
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
			return -1;
		}

		EA_R_OK(app_init(&socket_ctx));
		EA_R_OK(app_run(&socket_ctx));
	} while (0);

	app_deinit(&socket_ctx);

	return rval;
}
