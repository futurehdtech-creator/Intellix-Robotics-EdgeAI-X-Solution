/*******************************************************************************
 * test_ea_client.cpp
 *
 * History:
 *  2025/05/13 - [Junshuai ZHU] created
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <signal.h>
#include <unistd.h>
#include <getopt.h>
#include <map>
#include <random>
#include <pthread.h>

#include <core/eazyai_core.h>
#include <comm/eazyai_comm.h>

#define MAX_PATH_STRLEN				256
#define DEFAULT_TCP_PORT_NUMBER		62023

typedef struct app_params_s {
	uint64_t connect_timeout;
	int log_level;
	const char *server_ip;
	int port;
} app_params_t;

typedef struct client_ctx_s {
	int sig_flag;
	app_params_t params;
	ea_service_client_t *client;
	std::map<std::string, int> *requester_fd_map;
} client_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static client_ctx_t client_ctx;

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_SERVER_IP,
	OPTION_PORT,
};

static struct option long_options[] = {
	{"connect_timeout", HAS_ARG, 0, 't'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"server_ip", HAS_ARG, 0, OPTION_SERVER_IP},
	{"port", HAS_ARG, 0, OPTION_PORT},
	{0, 0, 0, 0}
};

static const char *short_options = "t:l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\trunning mode. 0: buffer, 1: buffer array, 2: tensor, 3: tensor array."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose. Default is Notice."},
	{"", "\t\tserver IP address."},
	{"", "\t\tTCP port number."},
};

static pthread_t tid[5];

static void usage(void)
{
	printf("test_ea_client:\n");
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
			case 't':
				params->connect_timeout = (uint64_t)atoi(optarg);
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

	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->server_ip = "127.0.0.1";
	params->port = DEFAULT_TCP_PORT_NUMBER;
	params->connect_timeout = 100000;
	params->log_level = 2;

	do {
		rval = parse_param(argc, argv, params);
		if (rval < 0) {
			usage();
			break;
		}

		EA_LOG_SET_LOCAL(params->log_level);

		EA_LOG_NOTICE("parameters:\n");
		EA_LOG_NOTICE("\tconnect timeout: %lu\n", params->connect_timeout);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\tserver IP: %s\n", params->server_ip);
		EA_LOG_NOTICE("\tport: %d\n", params->port);

	} while (0);

	return rval;
}

static int app_init(client_ctx_t *client_ctx)
{
	int rval = 0;
	ea_service_client_params_t client_params;

	do {
		memset(&client_params, 0, sizeof(ea_service_client_params_t));
		client_params.server_ip = client_ctx->params.server_ip;
		client_params.server_port = client_ctx->params.port;
		client_params.connect_timeout = client_ctx->params.connect_timeout;
		client_params.log_level = client_ctx->params.log_level;
		client_ctx->client = ea_service_client_new(&client_params);
		EA_R_ASSERT(client_ctx->client != NULL);
	} while (0);

	return rval;
}

static void app_deinit(client_ctx_t *client_ctx)
{
	if (client_ctx->client) {
		ea_service_client_free(client_ctx->client);
		client_ctx->client = NULL;
	}
	memset(client_ctx, 0, sizeof(client_ctx_t));
	EA_LOG_NOTICE("app_deinit\n");
}

static int test_add(client_ctx_t *client_ctx)
{
	int rval = EA_SUCCESS;
	ea_service_message_t send_msg;
	ea_service_message_t recv_msg;
	int32_t a = 0, b = 5;
	int32_t result = 0;
	int count = 0;

	EA_LOG_DEBUG("test_add\n");
	do {
		memset(&send_msg, 0, sizeof(send_msg));
		send_msg.msg_buf_num = 2;
		send_msg.msg_buf = (ea_service_message_buf_t*)calloc(2, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(send_msg.msg_buf != NULL);
		send_msg.msg_buf[0].buf = &a;
		send_msg.msg_buf[0].buf_len = sizeof(int32_t);
		send_msg.msg_buf[1].buf = &b;
		send_msg.msg_buf[1].buf_len = sizeof(int32_t);

		memset(&recv_msg, 0, sizeof(recv_msg));
		while (count < 3 && client_ctx->sig_flag != 1) {
			EA_R_OK(ea_service_client_send_request(client_ctx->client, "add", &send_msg));
			rval = ea_service_client_recv_response(client_ctx->client, &recv_msg, -1);
			EA_R_ASSERT(recv_msg.msg_buf != NULL);
			if (rval == EA_SUCCESS) {
				EA_R_ASSERT(recv_msg.msg_buf[0].buf != NULL);
				result = *((int32_t*)(recv_msg.msg_buf[0].buf));
				if (result == (a + b)) {
					EA_LOG_NOTICE("Result is %d + %d = %d. PASS.\n", a, b, result);
				} else {
					EA_LOG_ERROR("Result is %d + %d = %d. Failed in loop [%d].\n", a, b, result, count);
					rval = EA_FAIL;
					break;
				}
			} else {
				EA_LOG_ERROR("test_add Failed in loop [%d] with info [%s]!\n", count,
					ea_service_client_get_info(client_ctx->client));
				break;
			}
			++a;
			++b;
			++count;
		}

	} while (0);

	if (send_msg.msg_buf) {
		free(send_msg.msg_buf);
		send_msg.msg_buf = NULL;
	}

	return rval;
}

static int test_add_mul(client_ctx_t *client_ctx)
{
	int rval = EA_SUCCESS;
	ea_service_message_t send_msg;
	ea_service_message_t recv_msg;
	int32_t a = 0, b = 5;
	int32_t result_a = 0, result_m = 0;
	int count = 0;

	EA_LOG_DEBUG("test_add_mul\n");
	do {
		memset(&send_msg, 0, sizeof(send_msg));
		send_msg.msg_buf = (ea_service_message_buf_t*)calloc(2, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(send_msg.msg_buf != NULL);
		send_msg.msg_buf_num = 2;
		send_msg.msg_buf[0].buf = &a;
		send_msg.msg_buf[0].buf_len = sizeof(int32_t);
		send_msg.msg_buf[1].buf = &b;
		send_msg.msg_buf[1].buf_len = sizeof(int32_t);

		memset(&recv_msg, 0, sizeof(recv_msg));
		recv_msg.msg_buf_num = 2;
		recv_msg.msg_buf = (ea_service_message_buf_t*)calloc(recv_msg.msg_buf_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(recv_msg.msg_buf != NULL);
		while (count < 3 && client_ctx->sig_flag != 1) {
			EA_R_OK(ea_service_client_send_request(client_ctx->client, "add_mul", &send_msg));
			rval = ea_service_client_recv_response(client_ctx->client, &recv_msg, -1);
			if (rval == EA_SUCCESS) {
				EA_R_ASSERT(recv_msg.msg_buf[0].buf != NULL);
				EA_R_ASSERT(recv_msg.msg_buf[1].buf != NULL);
				result_a = *((int32_t*)(recv_msg.msg_buf[0].buf));
				result_m = *((int32_t*)(recv_msg.msg_buf[1].buf));
				if (result_a == (a + b) && result_m == (a * b)) {
					EA_LOG_NOTICE("Result is [%d + %d = %d] and [%d * %d = %d]. PASS.\n",
						a, b, result_a, a, b, result_m);
				} else {
					EA_LOG_ERROR("Result is [%d + %d = %d] and [%d * %d = %d]. Failed in loop [%d].\n",
						a, b, result_a, a, b, result_m, count);
					rval = EA_FAIL;
					break;
				}
			} else {
				EA_LOG_ERROR("test_add_mul Failed in loop [%d]!\n", count);
				break;
			}
			++a;
			++b;
			++count;
		}
	} while (0);

	if (send_msg.msg_buf) {
		free(send_msg.msg_buf);
		send_msg.msg_buf = NULL;
	}
	if (recv_msg.msg_buf) {
		free(recv_msg.msg_buf);
		recv_msg.msg_buf = NULL;
	}

	return rval;
}

static int test_unregistered_func(client_ctx_t *client_ctx)
{
	int rval = EA_SUCCESS;
	ea_service_message_t send_msg;
	ea_service_message_t recv_msg;
	int32_t a = 0, b = 5;

	EA_LOG_DEBUG("test_unregistered_func\n");
	do {
		memset(&send_msg, 0, sizeof(send_msg));
		send_msg.msg_buf = (ea_service_message_buf_t*)calloc(2, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(send_msg.msg_buf != NULL);
		send_msg.msg_buf_num = 2;
		send_msg.msg_buf[0].buf = &a;
		send_msg.msg_buf[0].buf_len = sizeof(int32_t);
		send_msg.msg_buf[1].buf = &b;
		send_msg.msg_buf[1].buf_len = sizeof(int32_t);
		EA_R_OK(ea_service_client_send_request(client_ctx->client, "unregistered_func", &send_msg));
		memset(&recv_msg, 0, sizeof(recv_msg));
		rval = ea_service_client_recv_response(client_ctx->client, &recv_msg, -1);
		if (rval == EA_SERVICE_FAIL) {
			EA_LOG_NOTICE("test_unregistered_func Pass. Return msg: [%s].\n", ea_service_client_get_info(client_ctx->client));
			rval = EA_SERVICE_SUCCESS;
			break;
		} else {
			EA_LOG_ERROR("test_unregistered_func Fail.\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);

	if (send_msg.msg_buf) {
		free(send_msg.msg_buf);
		send_msg.msg_buf = NULL;
	}

	return rval;
}

static int test_slow_add(client_ctx_t *client_ctx, long timeout)
{
	int rval = EA_SUCCESS;
	ea_service_message_t send_msg;
	ea_service_message_t recv_msg;
	int32_t a = 0, b = 5;
	int32_t result = 0;
	int count = 0;

	EA_LOG_DEBUG("test_slow_add with timeout %ld\n", timeout);
	do {
		memset(&send_msg, 0, sizeof(send_msg));
		send_msg.msg_buf_num = 2;
		send_msg.msg_buf = (ea_service_message_buf_t*)calloc(2, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(send_msg.msg_buf != NULL);
		send_msg.msg_buf[0].buf = &a;
		send_msg.msg_buf[0].buf_len = sizeof(int32_t);
		send_msg.msg_buf[1].buf = &b;
		send_msg.msg_buf[1].buf_len = sizeof(int32_t);
		memset(&recv_msg, 0, sizeof(recv_msg));
		while (count < 5 && client_ctx->sig_flag != 1) {
			EA_R_OK(ea_service_client_send_request(client_ctx->client, "slow_add_mt", &send_msg));
			rval = ea_service_client_recv_response(client_ctx->client, &recv_msg, timeout);
			while ((rval == EA_SERVICE_EAGAIN) && client_ctx->sig_flag != 1) {
				timeout *= 2;
				EA_LOG_DEBUG("client recv with timeout %ld ms.\n", timeout / 1000);
				rval = ea_service_client_recv_response(client_ctx->client, &recv_msg, timeout);
			}
			if (rval == EA_SERVICE_SUCCESS) {
				EA_R_ASSERT(recv_msg.msg_buf[0].buf != NULL);
				result = *((int32_t*)(recv_msg.msg_buf[0].buf));
				if (result == (a + b)) {
					EA_LOG_NOTICE("Result is %d + %d = %d. PASS.\n", a, b, result);
				} else {
					EA_LOG_ERROR("Result is %d + %d = %d. Failed in loop [%d].\n", a, b, result, count);
					rval = EA_FAIL;
					break;
				}
			} else {
				EA_LOG_ERROR("test_slow_add Failed in loop [%d]!\n", count);
			}
			++a;
			++b;
			++count;
		}
	} while (0);

	if (send_msg.msg_buf) {
		free(send_msg.msg_buf);
		send_msg.msg_buf = NULL;
	}

	return rval;
}


static void *slow_add_mt(void *args)
{
	int rval = EA_SUCCESS;
	ea_service_message_t send_msg;
	ea_service_message_t recv_msg;
	int32_t a = 0, b = 0;
	int32_t result = 0;
	int count = 0;
	std::random_device rd;
	long timeout = 100000;
	ea_service_client_t *client = (ea_service_client_t*)args;

	EA_LOG_DEBUG("test_slow_add_multi_thread\n");
	do {
		memset(&send_msg, 0, sizeof(send_msg));
		send_msg.msg_buf_num = 2;
		send_msg.msg_buf = (ea_service_message_buf_t*)calloc(2, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(send_msg.msg_buf != NULL);
		send_msg.msg_buf[0].buf = &a;
		send_msg.msg_buf[0].buf_len = sizeof(int32_t);
		send_msg.msg_buf[1].buf = &b;
		send_msg.msg_buf[1].buf_len = sizeof(int32_t);
		memset(&recv_msg, 0, sizeof(recv_msg));
		while (count < 5 && client_ctx.sig_flag != 1) {
			a = rd();
			b = rd();
			EA_R_OK(ea_service_client_send_request(client, "slow_add_mt", &send_msg));
						rval = ea_service_client_recv_response(client, &recv_msg, timeout);
			while ((rval == EA_SERVICE_EAGAIN) && client_ctx.sig_flag != 1) {
				timeout *= 2;
				EA_LOG_DEBUG("client recv with timeout %ld ms.\n", timeout / 1000);
				rval = ea_service_client_recv_response(client, &recv_msg, timeout);
			}
			if (rval == EA_SERVICE_SUCCESS) {
				EA_R_ASSERT(recv_msg.msg_buf[0].buf != NULL);
				result = *((int32_t*)(recv_msg.msg_buf[0].buf));
				if (result == (a + b)) {
					EA_LOG_NOTICE("Result is %d + %d = %d. PASS.\n", a, b, result);
				} else {
					EA_LOG_ERROR("Result is %d + %d = %d. Failed in loop [%d].\n", a, b, result, count);
					rval = EA_FAIL;
					break;
				}
			} else {
				EA_LOG_ERROR("slow_add_mt Failed in loop [%d]!\n", count);
			}
			++a;
			++b;
			++count;
		}
	} while (0);

	if (send_msg.msg_buf) {
		free(send_msg.msg_buf);
		send_msg.msg_buf = NULL;
	}

	return NULL;
}

static int test_slow_add_mt(client_ctx_t *client_ctx)
{
	int rval = EA_SUCCESS;
	ea_service_client_params_t client_params;
	uint32_t i = 0;
	uint32_t client_num = 5;
	ea_service_client_t *client_mt[5];

	do {
		memset(&client_params, 0, sizeof(ea_service_client_params_t));
		client_params.server_ip = client_ctx->params.server_ip;
		client_params.server_port = client_ctx->params.port;
		client_params.connect_timeout = client_ctx->params.connect_timeout;
		client_params.log_level = client_ctx->params.log_level;
		for (i = 0; i < client_num; ++i) {
			client_mt[i] = ea_service_client_new(&client_params);
			EA_R_ASSERT(client_mt[i] != NULL);
		}
		EA_R_BREAK();
		for (i = 0; i < client_num; ++i) {
			rval = pthread_create(&(tid[i]), NULL, slow_add_mt, client_mt[i]);
			if (rval != 0) {
				rval = EA_FAIL;
				break;
			}
		}
		for (i = 0; i < client_num; ++i) {
			rval = pthread_join(tid[i], NULL);
			if (rval) {
				EA_LOG_DEBUG("pthread_join error: %s\n", strerror(rval));
			} else {
				EA_LOG_DEBUG("pthread_join [%lu] done.\n", tid[i]);
			}
		}
		for (i = 0; i < client_num; ++i) {
			ea_service_client_free(client_mt[i]);
			client_mt[i] = NULL;
		}
	} while (0);

	return rval;
}

static int app_run(client_ctx_t *client_ctx)
{
	int rval = EA_SUCCESS;
	do {
		EA_R_OK(test_add(client_ctx));
		EA_R_OK(test_add_mul(client_ctx));
		EA_R_OK(test_unregistered_func(client_ctx));
		EA_R_OK(test_slow_add(client_ctx, -1)); // blocking
		EA_R_OK(test_slow_add(client_ctx, 10000));
		EA_R_OK(test_slow_add_mt(client_ctx));
	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	uint32_t i = 0;
	int rval = EA_SUCCESS;
	client_ctx.sig_flag = 1;
	for (i = 0; i < 2; ++i) {
		if (tid[i] != 0) {
			rval = pthread_cancel(tid[i]);	// Quit at subthread breakable system call or a pthread_testcancel()
			if (rval != 0) {
				EA_LOG_DEBUG("Send cancel signal to sub thread [%lu] fail.\n", tid[i]);
			} else {
				EA_LOG_DEBUG("Send cancel signal to sub thread [%lu] succeed.\n", tid[i]);
			}
		}
	}
	EA_LOG_DEBUG("Sig_stop done.\n");
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&client_ctx, 0, sizeof(client_ctx_t));
	memset(tid, 0, sizeof(pthread_t) * 2);
	do {
		rval = init_param(argc, argv, &client_ctx.params);
		if (rval < 0) {
			break;
		}
		EA_R_OK(app_init(&client_ctx));
		EA_R_OK(app_run(&client_ctx));
	} while (0);

	app_deinit(&client_ctx);

	return rval;
}
