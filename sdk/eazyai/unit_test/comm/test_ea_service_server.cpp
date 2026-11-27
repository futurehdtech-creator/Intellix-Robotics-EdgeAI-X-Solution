/*******************************************************************************
 * test_ea_service.cpp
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
#include <unistd.h>
#include <pthread.h>
#include <map>

#include <core/eazyai_core.h>
#include <comm/eazyai_comm.h>

#define MAX_PATH_STRLEN				256
#define DEFAULT_TCP_PORT_NUMBER		62023

typedef struct ea_service_multi_thread_s {
	ea_service_cb_ctx_t *cb_ctx;
	const ea_service_message_t *msg;
	void *args;
} ea_service_multi_thread_t;

typedef struct app_params_s {
	char input_dir[MAX_PATH_STRLEN + 1];
	char output_dir[MAX_PATH_STRLEN + 1];
	int log_level;
	int port;
} app_params_t;

typedef struct service_ctx_s {
	int sig_flag;
	app_params_t params;
	ea_service_server_t *service;
	std::map<pthread_t, ea_service_multi_thread_t*> *thread_params_map;
} service_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static service_ctx_t service_ctx;

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_SERVER_IP,
	OPTION_PORT,
};

static struct option long_options[] = {
	{"log_level", HAS_ARG, 0, 'l'},
	{"port", HAS_ARG, 0, OPTION_PORT},
	{0, 0, 0, 0}
};

static const char *short_options = "l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose. Default is Notice."},
	{"", "\t\tTCP port number."},
};

static void usage(void)
{
	printf("test_ea_service:\n");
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

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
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

	} while (0);

	return rval;
}

static int add_substitute(ea_service_cb_ctx_t *cb_ctx,
	const ea_service_message_t *msg, void *args)
{
	int32_t c = 0;
	int rval = EA_SUCCESS;

	do {
		(void)args;
		EA_R_ASSERT(msg->msg_buf_num == 2);
		EA_R_ASSERT(msg->msg_buf[0].buf_len == sizeof(int32_t));
		EA_R_ASSERT(msg->msg_buf[1].buf_len == sizeof(int32_t));
		c = -1000;
		EA_LOG_DEBUG("In func add_substitute, result %d.\n", c);
		EA_R_OK(ea_service_server_response(cb_ctx, msg));
	} while (0);

	return rval;
}

static int add(ea_service_cb_ctx_t *cb_ctx, const ea_service_message_t *msg, void *args)
{
	int32_t c = 0;
	int rval = EA_SUCCESS;
	ea_service_message_t response;

	do {
		(void)args;
		EA_R_ASSERT(msg->msg_buf_num == 2);
		EA_R_ASSERT(msg->msg_buf[0].buf_len == sizeof(int32_t));
		EA_R_ASSERT(msg->msg_buf[1].buf_len == sizeof(int32_t));
		c = ((int32_t*)msg->msg_buf[0].buf)[0] + ((int32_t*)msg->msg_buf[1].buf)[0];
		EA_LOG_DEBUG("In func add, [%d + %d = %d].\n", *((int32_t*)(msg->msg_buf[0].buf)),
			*((int32_t*)(msg->msg_buf[1].buf)), c);
		response.msg_buf_num = 1;
		response.msg_buf = (ea_service_message_buf_t*)calloc(response.msg_buf_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(response.msg_buf != NULL);
		response.msg_buf[0].buf_len = sizeof(uint32_t);
		response.msg_buf[0].buf = (ea_service_message_buf_t*)calloc(1, response.msg_buf[0].buf_len);
		EA_R_ASSERT(response.msg_buf[0].buf != NULL);
		memcpy((void*)response.msg_buf[0].buf, &c, sizeof(c));
		EA_R_OK(ea_service_server_response(cb_ctx, &response));
	} while (0);

	if (response.msg_buf) {
		if (response.msg_buf[0].buf) {
			free((void*)response.msg_buf[0].buf);
		}
		free(response.msg_buf);
		response.msg_buf = NULL;
	}

	return rval;
}

static int add_mul(ea_service_cb_ctx_t *cb_ctx, const ea_service_message_t *msg, void *args)
{
	int32_t c = 0, d = 0;;
	int rval = EA_SUCCESS;
	ea_service_message_t response;

	do {
		(void)args;
		EA_R_ASSERT(msg->msg_buf_num == 2);
		EA_R_ASSERT(msg->msg_buf[0].buf_len == sizeof(int32_t));
		EA_R_ASSERT(msg->msg_buf[1].buf_len == sizeof(int32_t));
		c = ((int32_t*)msg->msg_buf[0].buf)[0] + ((int32_t*)msg->msg_buf[1].buf)[0];
		d = ((int32_t*)msg->msg_buf[0].buf)[0] * ((int32_t*)msg->msg_buf[1].buf)[0];
		EA_LOG_DEBUG("In func mul, result %d and %d.\n", c, d);
		response.msg_buf_num = 2;
		response.msg_buf = (ea_service_message_buf_t*)calloc(response.msg_buf_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(response.msg_buf != NULL);
		response.msg_buf[0].buf_len = sizeof(uint32_t);
		response.msg_buf[0].buf = (ea_service_message_buf_t*)calloc(1, response.msg_buf[0].buf_len);
		EA_R_ASSERT(response.msg_buf[0].buf != NULL);
		memcpy((void*)response.msg_buf[0].buf, &c, sizeof(c));

		response.msg_buf[1].buf_len = sizeof(uint32_t);
		response.msg_buf[1].buf = (ea_service_message_buf_t*)calloc(1, response.msg_buf[1].buf_len);
		EA_R_ASSERT(response.msg_buf[1].buf != NULL);
		memcpy((void*)response.msg_buf[1].buf, &d, sizeof(d));
		EA_R_OK(ea_service_server_response(cb_ctx, &response));
	} while (0);

	if (response.msg_buf) {
		if (response.msg_buf[0].buf) {
			free((void*)response.msg_buf[0].buf);
		}
		if (response.msg_buf[1].buf) {
			free((void*)response.msg_buf[1].buf);
		}
		free(response.msg_buf);
		response.msg_buf = NULL;
	}

	return rval;
}


static int slow_add(ea_service_cb_ctx_t *cb_ctx, const ea_service_message_t *msg, void *args)
{
	int32_t c = 0;
	int rval = EA_SUCCESS;
	ea_service_message_t response;
	do {
		(void)args;
		EA_R_ASSERT(msg->msg_buf_num == 2);
		EA_R_ASSERT(msg->msg_buf[0].buf_len == sizeof(int32_t));
		EA_R_ASSERT(msg->msg_buf[1].buf_len == sizeof(int32_t));
		sleep(2); // mimic slow calculation
		c = ((int32_t*)msg->msg_buf[0].buf)[0] + ((int32_t*)msg->msg_buf[1].buf)[0];
		response.msg_buf_num = 1;
		response.msg_buf = (ea_service_message_buf_t*)calloc(response.msg_buf_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(response.msg_buf != NULL);
		response.msg_buf[0].buf_len = sizeof(uint32_t);
		response.msg_buf[0].buf = (ea_service_message_buf_t*)calloc(1, response.msg_buf[0].buf_len);
		EA_R_ASSERT(response.msg_buf[0].buf != NULL);
		memcpy((void*)response.msg_buf[0].buf, &c, sizeof(c));
		EA_R_OK(ea_service_server_response(cb_ctx, &response));
	} while (0);

	if (response.msg_buf) {
		if (response.msg_buf[0].buf) {
			free((void*)response.msg_buf[0].buf);
		}
		free(response.msg_buf);
		response.msg_buf = NULL;
	}

	return rval;
}

static void free_msg(ea_service_message_t *msg)
{
	uint32_t i = 0;
	if (msg) {
		if (msg->msg_buf != NULL) {
			for (i = 0; i < msg->msg_buf_num; ++i) {
				if (msg->msg_buf[i].buf != NULL) {
					free(msg->msg_buf[i].buf);
					msg->msg_buf[i].buf = NULL;
				}
			}
			free(msg->msg_buf);
			msg->msg_buf = NULL;
		}
		free(msg);
		msg = NULL;
	}
}

static ea_service_message_t* clone_msg(const ea_service_message_t *msg)
{
	int rval = EA_SUCCESS;
	ea_service_message_t *out_msg = NULL;
	uint32_t i = 0;

	do {
		EA_R_ASSERT(msg != NULL);
		if (msg->msg_buf_num > 0) {
			EA_R_ASSERT(msg->msg_buf != NULL);
		}
		out_msg = (ea_service_message_t*)calloc(1, sizeof(ea_service_message_t));
		EA_R_ASSERT(out_msg != NULL);
		out_msg->msg_buf_num = msg->msg_buf_num;
		out_msg->msg_buf = (ea_service_message_buf_t*)calloc(out_msg->msg_buf_num, sizeof(ea_service_message_buf_t));
		EA_R_ASSERT(out_msg->msg_buf != NULL);
		for (i = 0; i < out_msg->msg_buf_num; ++i) {
			out_msg->msg_buf[i].buf_len = msg->msg_buf[i].buf_len;
			out_msg->msg_buf[i].buf = calloc(1, out_msg->msg_buf[i].buf_len);
			EA_R_ASSERT(out_msg->msg_buf[i].buf != NULL);
			memcpy(out_msg->msg_buf[i].buf, msg->msg_buf[i].buf, out_msg->msg_buf[i].buf_len);
		}
	} while (0);

	if (rval < 0) {
		free_msg(out_msg);
		out_msg = NULL;
	}

	return out_msg;
}

static void *slow_add_mt_func(void *params)
{
	int rval = EA_SUCCESS;
	ea_service_multi_thread_t *mt = (ea_service_multi_thread_t*)params;
	long tid = pthread_self();

	do {
		EA_R_OK(slow_add(mt->cb_ctx, mt->msg, mt->args));
		if (mt) {
			if (mt->msg) {
				free_msg((ea_service_message_t*)mt->msg);
				mt->msg = NULL;
			}
			if (mt->args) {
				service_ctx_t *service_ctx = (service_ctx_t*)mt->args;
				(*(service_ctx->thread_params_map)).erase(tid);
			}
			free(mt);
			mt = NULL;
		}
	} while (0);
	EA_LOG_DEBUG("slow_add_mt_func quit\n");

	return NULL;
}

static int slow_add_mt(ea_service_cb_ctx_t *cb_ctx, const ea_service_message_t *msg, void *args)
{
	int rval = EA_SUCCESS;
	ea_service_multi_thread_t *mt;
	pthread_t tid;
	service_ctx_t *service_ctx = (service_ctx_t*)args;

	do {
		(void)args;
		mt = (ea_service_multi_thread_t*)calloc(1, sizeof(ea_service_multi_thread_t));
		EA_R_ASSERT(mt != NULL);
		mt->cb_ctx = cb_ctx;
		mt->msg = clone_msg(msg);
		EA_R_ASSERT(mt->msg != NULL);
		mt->args = args;
		rval = pthread_create(&tid, NULL, slow_add_mt_func, mt);
		if (rval != 0) {
			rval = EA_SERVICE_FAIL;
			break;
		}
		(*(service_ctx->thread_params_map))[tid] = mt;
		pthread_detach(tid);
	} while (0);

	return rval;
}

static int app_init(service_ctx_t *service_ctx)
{
	int rval = 0;
	ea_service_server_params_t service_params;

	do {
		memset(&service_params, 0, sizeof(ea_service_server_params_t));
		service_params.port = service_ctx->params.port;
		service_params.log_level = service_ctx->params.log_level;
		service_ctx->service = ea_service_server_new(&service_params);
		EA_R_ASSERT(service_ctx->service != NULL);
		service_ctx->thread_params_map = new std::map<pthread_t, ea_service_multi_thread_t*>;
		EA_R_OK(ea_service_server_register_func_cb(service_ctx->service, "add",
			&add_substitute, (void*)"add_substitute_callback_test"));
		EA_R_OK(ea_service_server_register_func_cb(service_ctx->service, "add",
			&add, (void*)"add_callback_test"));
		EA_R_OK(ea_service_server_register_func_cb(service_ctx->service, "add_mul",
			&add_mul, (void*)"mul_callback_test"));
		EA_R_OK(ea_service_server_register_func_cb(service_ctx->service, "slow_add",
			&slow_add, (void*)"slow_add_callback_test"));
		EA_R_OK(ea_service_server_register_func_cb(service_ctx->service, "slow_add_mt",
			&slow_add_mt, (void*)service_ctx));
	} while (0);

	return rval;
}

static void app_deinit(service_ctx_t *service_ctx)
{
	int thread_status = 0;
	int rval = 0;
	int count = 0;
	pthread_t tid = 0;

	if (service_ctx) {
		if (service_ctx->service) {
			ea_service_server_free(service_ctx->service);
			service_ctx->service = NULL;
		}
		if (service_ctx->thread_params_map) {
			auto iter = (*service_ctx->thread_params_map).begin();
			while (iter != (*service_ctx->thread_params_map).end()) {
				tid = iter->first;
				thread_status = pthread_tryjoin_np(tid, NULL);  // Check thread alive or not
				if (thread_status != 0) {  // Still alive, thread_status == EBUSY
					rval = pthread_cancel(tid);  // Quit at subthread breakable system call or a pthread_testcancel()
					if (rval != 0) {
						EA_LOG_DEBUG("Send cancel signal to sub thread [%lu] fail.\n", tid);
					} else {
						EA_LOG_DEBUG("Send cancel signal to sub thread [%lu] succeed.\n", tid);
					}
					++count;
					rval = pthread_join(tid, NULL);
					if (rval) {
						EA_LOG_DEBUG("pthread_join error: %s\n", strerror(rval));
					} else {
						EA_LOG_DEBUG("pthread_join [%lu] done.\n", tid);
					}
				}
				++iter;
				count = 0;
			}
			delete service_ctx->thread_params_map;
			service_ctx->thread_params_map = NULL;
		}
		memset(service_ctx, 0, sizeof(service_ctx_t));
	}

	EA_LOG_NOTICE("app_deinit\n");
}

static int app_run(service_ctx_t *service_ctx)
{
	int rval = EA_SUCCESS;

	do {
		rval = ea_service_server_spin_once(service_ctx->service, 1000 * 1000);
 		if (rval == EA_FAIL) {
			continue;
		} else {
			EA_LOG_DEBUG("Spin done.\n");
		}
	} while (service_ctx->sig_flag != 1);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	service_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&service_ctx, 0, sizeof(service_ctx_t));

	do {
		rval = init_param(argc, argv, &service_ctx.params);
		if (rval < 0) {
			break;
		}

		EA_R_OK(app_init(&service_ctx));
		EA_R_OK(app_run(&service_ctx));
	} while (0);

	app_deinit(&service_ctx);

	return rval;
}
