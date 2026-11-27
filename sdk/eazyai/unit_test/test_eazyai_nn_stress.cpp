/*******************************************************************************
 * test_eazyai_nn_stress.cpp
 *
 * History:
 *  2024/04/03  - [Ying-Jie Xue] created
 *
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
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <getopt.h>
#include <sys/wait.h>

#include <eazyai.h>

#define MAX_PATH_STRLEN            (256)
#define MAX_STR_LEN                (256)
#define DUMMY_INPUT_DATA_LENGTH    (256)
#define DEFAULT_LOOP_INTERVAL      (800)
#define NN_MAX_INPUT_NUM           (20)

#define NO_ARG 0
#define HAS_ARG 1

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct nn_stress_port_info_s {
	const char *name;
	ea_tensor_t *tensor;
} nn_stress_port_info_t;

typedef struct nn_stress_params_s {
	char model_path[MAX_PATH_STRLEN];
	int sleep_us;
	int log_level;
	int batch;
	int enable_print;
	int loop_interval;
} nn_stress_params_t;

typedef struct nn_stress_ctx_s {
	int sig_flag;
	int sleep_us;
	int batch;
	int loop_interval;
	int multi_in_num;

	ea_net_t *net;
	nn_stress_port_info_t in_nn[NN_MAX_INPUT_NUM];
} nn_stress_ctx_t;

static nn_stress_ctx_t nn_stress_ctx;

static struct option long_options[] = {
	{"model_path", HAS_ARG, 0, 'm'},
	{"sleep", HAS_ARG, 0, 's'},
	{"interval", HAS_ARG, 0, 't'},
	{"batch", HAS_ARG, 0, 'b'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"print_info", NO_ARG, 0, 'p'},
	{0, 0, 0, 0}
};

static const char *short_options = "m:s:t:b:l:p";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tSpecify the path of NN model."},
	{"", "\t\tSpecify usleep times every loop. The default value is 1 ms."},
	{"", "\t\tSpecify interval loop count. The default value is 800."},
	{"", "\t\tSpecify the batch value for images forward. The default value is 1."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\tWhether to print messages in the middle of the loop."},
};

static void usage(void)
{
	printf("\ntest_eazyai_nn_stress usage:\n");
	printf("\tThis is a NN stress testing APP based on NN, which can test the performance and stability of the NN model.\n");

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
	printf("\nExample:\n"
			"test_eazyai_nn_stress -m nn_model.bin -s 100 -t 500 -b 16 -p \n");
}

static int parse_param(int argc, char **argv, nn_stress_params_t *params)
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
				value = strlen(optarg);
				if (value == 0) {
					printf("model is empty\n");
					rval = -1;
					break;
				}
				if (value >= MAX_PATH_STRLEN) {
					printf("model path should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}
				snprintf(params->model_path, sizeof(params->model_path), "%s", optarg);
				break;
			case 's':
				params->sleep_us = atoi(optarg);
				if (params->sleep_us < 0) {
					printf("sleep_us is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 't':
				params->loop_interval = atoi(optarg);
				if (params->loop_interval < 0) {
					printf("loop_interval is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'b':
				value = atoi(optarg);
				if (value < 1) {
					printf("[Error] The value of batch is error, it should be greater than or equal to 1.\n");
					rval = -1;
					break;
				}
				params->batch = value;
				break;
			case 'p':
				params->enable_print = 1;
				break;
			case 'l':
				value = atoi(optarg);
				if (value < 0 || value > 4) {
					printf("[Error] The value of log level is error, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose.\n");
					rval = -1;
					break;
				}
				params->log_level = value;
				break;
			default:
				printf("unknown option found: %d, %c\n", ch, ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, nn_stress_params_t *params)
{
	int rval = 0;
	memset(params, 0, sizeof(nn_stress_params_t));
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->sleep_us = 1000;
	params->batch = 1;
	params->loop_interval = DEFAULT_LOOP_INTERVAL;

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
		EA_LOG_NOTICE("live parameters:\n");
		EA_LOG_NOTICE("\tmodel_path: %s\n", params->model_path);
		EA_LOG_NOTICE("\tsleep_us: %d\n", params->sleep_us);
		EA_LOG_NOTICE("\tloop_interval: %d\n", params->loop_interval);
		EA_LOG_NOTICE("\tbatch value: %d\n", params->batch);
		EA_LOG_NOTICE("\tlog_level: %d\n", params->log_level);
	} while (0);

	return rval;
}

static int cv_env_init(nn_stress_ctx_t *nn_stress_ctx, nn_stress_params_t *params)
{
	int rval = 0;
	int features = 0;

	do {
		EA_R_ASSERT(nn_stress_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		features = EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_NNCTRL;

		EA_R_OK(ea_env_open(features));
	} while (0);

	return rval;
}

static void cv_env_deinit(nn_stress_ctx_t *nn_stress_ctx)
{
	(void)nn_stress_ctx;
	ea_env_close();
}

static int nn_stress_init(nn_stress_ctx_t *nn_stress_ctx, nn_stress_params_t *params)
{
	int rval = 0;
	int i = 0;
	ea_net_params_t net_param;

	memset(&net_param, 0, sizeof(net_param));

	do {
		EA_R_ASSERT(nn_stress_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		EA_R_OK(cv_env_init(nn_stress_ctx, params));
		nn_stress_ctx->batch = params->batch;
		nn_stress_ctx->sleep_us = params->sleep_us;
		nn_stress_ctx->loop_interval = params->loop_interval;

		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;

		nn_stress_ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(nn_stress_ctx->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(nn_stress_ctx->net)->verbose_print = 1;
		}

		EA_R_OK(ea_net_load(nn_stress_ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, nn_stress_ctx->batch));
		nn_stress_ctx->multi_in_num = ea_net_input_num(nn_stress_ctx->net);
		if (nn_stress_ctx->multi_in_num > NN_MAX_INPUT_NUM) {
			EA_LOG_ERROR("network input number more than %d\n", NN_MAX_INPUT_NUM);
			rval = EA_FAIL;
			break;
		}
		for (i = 0; i < nn_stress_ctx->multi_in_num; i++) {
			nn_stress_ctx->in_nn[i].name = ea_net_input_name(nn_stress_ctx->net, i);
			EA_R_ASSERT(nn_stress_ctx->in_nn[i].name != NULL);
			nn_stress_ctx->in_nn[i].tensor = ea_net_input_by_index(nn_stress_ctx->net, i);
			EA_R_ASSERT(nn_stress_ctx->in_nn[i].tensor != NULL);
		}
		EA_R_BREAK();
	} while (0);

	if (rval < 0) {
		if (nn_stress_ctx) {
			if (nn_stress_ctx->net != NULL) {
				ea_net_free(nn_stress_ctx->net);
				nn_stress_ctx->net = NULL;
			}
		}
	}

	return rval;
}

static void nn_stress_deinit(nn_stress_ctx_t *nn_stress_ctx)
{
	if (nn_stress_ctx->net) {
		ea_net_free(nn_stress_ctx->net);
		nn_stress_ctx->net = NULL;
	}
	cv_env_deinit(nn_stress_ctx);

	EA_LOG_NOTICE("nn_stress_deinit\n");
}

static int generate_dummy_input_data(ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	int size = 0;
	uint8_t *data = NULL;
	uint32_t loop_num = 0;
	int i = 0, remainder = 0;
	uint32_t j = 0;
	uint8_t dummy_data[DUMMY_INPUT_DATA_LENGTH];

	do {
		EA_R_ASSERT(tensor != NULL);
		data = (uint8_t *)ea_tensor_data(tensor);
		size = ea_tensor_size(tensor);
		for (i = 0; i < DUMMY_INPUT_DATA_LENGTH; i++) {
			dummy_data[i] = i;
		}

		loop_num = size / DUMMY_INPUT_DATA_LENGTH;
		remainder = size % DUMMY_INPUT_DATA_LENGTH;

		for (j = 0; j < loop_num; j++) {
			memcpy(data, &dummy_data[0], DUMMY_INPUT_DATA_LENGTH);
			data += DUMMY_INPUT_DATA_LENGTH;
		}
		if (remainder) {
			memcpy(data, &dummy_data[0], remainder);
		}

		EA_R_OK(ea_tensor_sync_cache(tensor, EA_CPU, EA_VP));
	} while (0);

	return rval;
}

static int nn_stress_run_loop(nn_stress_ctx_t *nn_stress_ctx, nn_stress_params_t *params)
{
	int rval = 0;
	int i = 0;
	int batch = 0;
	int batch_index = 0;
	int loop_interval = 0;
	unsigned long start_time = 0;
	unsigned long create_data_time = 0;
	unsigned long inf_time = 0;
	unsigned long inf_vp_time = 0;
	unsigned long inf_start_time = 0;
	unsigned long sum_inf_time = 0;
	unsigned long sum_vp_time = 0;
	int loop_count = 0;
	ea_tensor_t *tmp_tensor = NULL;

	do {
		EA_R_ASSERT(nn_stress_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		batch = nn_stress_ctx->batch;
		loop_interval = nn_stress_ctx->loop_interval;
		start_time = ea_gettime_us();
		for (i = 0; i < nn_stress_ctx->multi_in_num; i++) {
			for (batch_index = 0; batch_index < params->batch; batch_index++) {
				tmp_tensor = ea_tensor_new_from_other_sub(nn_stress_ctx->in_nn[i].tensor, batch_index, batch_index+1);
				EA_R_OK(generate_dummy_input_data(tmp_tensor));
				EA_R_BREAK();
				if (tmp_tensor != NULL) {
					ea_tensor_free(tmp_tensor);
					tmp_tensor = NULL;
				}
			}
			EA_R_BREAK();
		}
		EA_R_BREAK();
		create_data_time = ea_gettime_us() - start_time;

		while (nn_stress_ctx->sig_flag == 0) {
			inf_start_time = ea_gettime_us();
			EA_R_OK(ea_net_forward(nn_stress_ctx->net, nn_stress_ctx->batch));
			inf_time = ea_gettime_us() - inf_start_time;
			inf_vp_time = ea_net_params(nn_stress_ctx->net)->vp_time_us;
			sum_inf_time += inf_time;
			sum_vp_time += inf_vp_time;
			loop_count++;

			if (params->enable_print) {
				printf("\rThe [%d] cycle is in progress....inf time: %10ld us(VP time: %10ld us)",
						loop_count, sum_inf_time / loop_count / batch, sum_vp_time / loop_count / batch);
				fflush(stdout);
			}

			if (params->sleep_us > 0) {
				usleep(params->sleep_us);
			}

			if ((nn_stress_ctx->loop_interval != 0) && (loop_count % loop_interval == 0)) {
				nn_stress_ctx->sig_flag = 1;
			}

			if (nn_stress_ctx->sig_flag == 1) {
				printf("\n\n[Notice] The loop ends and the program exits...\n");
				printf("[Notice] Creat dummy data time(only one time in init_stage): %5ld us, inf time: %10ld us(VP time: %10ld us)\n\n",
					create_data_time, sum_inf_time / loop_count / batch, sum_vp_time / loop_count / batch);
				sum_inf_time = 0;
				sum_vp_time = 0;
				break;
			}
		}
	} while (0);

	if (rval < 0) {
		if (tmp_tensor != NULL) {
			ea_tensor_free(tmp_tensor);
			tmp_tensor = NULL;
		}
	}

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	nn_stress_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;
	nn_stress_params_t params;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&nn_stress_ctx, 0, sizeof(nn_stress_ctx_t));
	memset(&params, 0, sizeof(nn_stress_params_t));

	do {
		rval = init_param(argc, argv, &params);
		if (rval < 0) {
			break;
		}
		EA_R_OK(nn_stress_init(&nn_stress_ctx, &params));
		EA_R_OK(nn_stress_run_loop(&nn_stress_ctx, &params));
	} while (0);

	nn_stress_deinit(&nn_stress_ctx);

	return rval;
}
