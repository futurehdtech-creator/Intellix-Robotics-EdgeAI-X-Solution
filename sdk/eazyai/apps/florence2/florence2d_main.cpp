/*******************************************************************************
 * florence2d_main.cpp
 *
 * History:
 *  2025/03/04 - [Ying-Jie Xue] create file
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

#include <ostream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <signal.h>
#include <unistd.h>
#include <getopt.h>

#include <string>
#include <iostream>
#include <fstream>

#include <opencv2/opencv.hpp>

#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>
#include <causal_lm.h>
#include <postproc_florence2.h>

#include "florence2_json.h"
#include "florence2_socket.h"

typedef struct app_params_s {
	char cavalry_binary_dir[MAX_PATH_STRLEN + 2];
	char tensor_dir[MAX_PATH_STRLEN + 2];
	const char *tokenizer_json_path;
	const char *ip;
	int server_port;
	int log_level;
} app_params_t;

typedef struct app_ctx_s {
	int sig_flag;
	int seq_num;
	app_params_t params;
	causal_lm_t *causal_lm;
	postproc_florence2_t *postproc;

	const postproc_florence2_regions_t *regions;
	florence2_recv_msg_t input_info;
	florence2_send_msg_t output_info;
} app_ctx_t;

typedef struct sort_regoin_params_s {
	float area;
	int original_index;
} sort_regoin_params_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static app_ctx_t app_ctx;

static int cv_env_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	int features = 0;
	(void) app_ctx;

	do {
		features = EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;

		EA_R_OK(ea_env_open(features));
		EA_R_OK(ea_utils_env_callbacks_register());
	} while(0);

	if (rval < 0) {
		ea_env_close();
	}

	return rval;
}

static void cv_env_deinit()
{
	ea_env_close();
}

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_CAVALRY_BINARY_DIR,
	OPTION_TENSOR_DIR,
	OPTION_TOKENIZER_JSON_PATH,
	OPTION_LOG_LEVEL,
};

static struct option long_options[] = {
	{"ip", HAS_ARG, 0, 'i'},
	{"port", HAS_ARG, 0, 'p'},
	{"cavalry_binary_dir", HAS_ARG, 0, OPTION_CAVALRY_BINARY_DIR},
	{"tensor_dir", HAS_ARG, 0, OPTION_TENSOR_DIR},
	{"tokenizer_json_path", HAS_ARG, 0, OPTION_TOKENIZER_JSON_PATH},
	{"log_level", HAS_ARG, 0, OPTION_LOG_LEVEL},
	{0, 0, 0, 0}
};

static const char *short_options = "i:p:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\t\tSpecify the socket ip address, default=127.0.0.1"},
	{"", "\t\tSpecify the socket port, default=5002"},
	{"", "\tdirectory containing the cavalry binary files of decoder layers, lm head."},
	{"", "\t\tdirectory containing the binary files of tensors."},
	{"", "path of the tokenizer json file."},
	{"", "\t\tlog level 0=None(can show performance), 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
};

static void usage(void)
{
	printf("florence2d:\n");
	for (size_t i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; ++i) {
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
					printf("The ip address is empty! \n");
					rval = -1;
					break;
				}
				params->ip = optarg;
				break;
			case 'p':
				value = atoi(optarg);
				if (value < 1024 || value > 65535) {
					printf("[Error]The socket port is wrong, %d, it should be 1024 or 65535.\n", value);
					rval = -1;
					break;
				}
				params->server_port = value;
				break;
			case OPTION_CAVALRY_BINARY_DIR:
				value = strlen(optarg);
				if (value == 0) {
					printf("cavalry_binary_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("cavalry_binary_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->cavalry_binary_dir, sizeof(params->cavalry_binary_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->cavalry_binary_dir, "/", MAX_PATH_STRLEN - strlen(params->cavalry_binary_dir));
				}
				break;
			case OPTION_TENSOR_DIR:
				value = strlen(optarg);
				if (value == 0) {
					printf("tensor_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("tensor_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->tensor_dir, sizeof(params->tensor_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->tensor_dir, "/", MAX_PATH_STRLEN - strlen(params->tensor_dir));
				}
				break;
			case OPTION_TOKENIZER_JSON_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("tokenizer_json_path is empty\n");
					rval = -1;
					break;
				}

				params->tokenizer_json_path = optarg;
				break;
			case OPTION_LOG_LEVEL:
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log_level is wrong, %d\n", params->log_level);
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

	params->tokenizer_json_path = "";
	params->log_level = EA_LOG_LEVEL_ERROR;
	params->ip = FLORENCE_DEFAULT_IP_ADDR;
	params->server_port = FLORENCE_DEFAULT_PORT;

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
		EA_LOG_SET_GLOBAL(params->log_level);

		EA_LOG_NOTICE("parameters:\n");
		EA_LOG_NOTICE("\tThe ip address of socket server: %s\n", params->ip);
		EA_LOG_NOTICE("\tThe G_port of socket server: %d\n", params->server_port);
		EA_LOG_NOTICE("\tcavalry_binary_dir: %s\n", params->cavalry_binary_dir);
		EA_LOG_NOTICE("\ttensor_dir: %s\n", params->tensor_dir);
		EA_LOG_NOTICE("\ttokenizer_json_path: %s\n", params->tokenizer_json_path);
		EA_LOG_NOTICE("\tlog_level: %d\n", params->log_level);

		EA_R_ASSERT(strlen(params->cavalry_binary_dir) > 0);
		EA_R_ASSERT(strlen(params->tensor_dir) > 0);
		EA_R_ASSERT(strlen(params->tokenizer_json_path) > 0);
	} while (0);

	return rval;
}

static int app_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	causal_lm_params_t causal_lm_params;
	postproc_florence2_params_t postproc_params;
	const size_t *shape = NULL;

	do {
		EA_R_OK(cv_env_init(app_ctx));

		printf("loading...\n");
		memset(&causal_lm_params, 0, sizeof(causal_lm_params_t));
		causal_lm_params.dir_cavalry_binary = params->cavalry_binary_dir;
		causal_lm_params.dir_tensor = params->tensor_dir;
		causal_lm_params.path_tokenizer_json = params->tokenizer_json_path;
		causal_lm_params.static_context = "";
		app_ctx->causal_lm = causal_lm_new(&causal_lm_params);
		EA_R_ASSERT(app_ctx->causal_lm != NULL);
		printf("load time %.2f\n", causal_lm_performance(app_ctx->causal_lm)->load_time_us / 1000000.0f);

		shape = ea_tensor_shape(causal_lm_image_tensor(app_ctx->causal_lm));
		memset(&postproc_params, 0, sizeof(postproc_florence2_params_t));
		postproc_params.bins_width = 1000 * shape[EA_W] / 768;
		postproc_params.bins_height = 1000 * shape[EA_H] / 768;
		app_ctx->postproc = postproc_florence2_new(&postproc_params);
		EA_R_ASSERT(app_ctx->postproc != NULL);
	} while (0);

	if (rval < 0) {
		if (app_ctx->causal_lm) {
			causal_lm_free(app_ctx->causal_lm);
			app_ctx->causal_lm = NULL;
		}

		if (app_ctx->postproc) {
			postproc_florence2_free(app_ctx->postproc);
			app_ctx->postproc = NULL;
		}

		cv_env_deinit();
	}

	return rval;
}

static void app_deinit(app_ctx_t *app_ctx)
{
	if (app_ctx->causal_lm) {
		causal_lm_free(app_ctx->causal_lm);
		app_ctx->causal_lm = NULL;
	}

	if (app_ctx->postproc) {
		postproc_florence2_free(app_ctx->postproc);
		app_ctx->postproc = NULL;
	}

	cv_env_deinit();

	memset(app_ctx, 0, sizeof(app_ctx_t));
	EA_LOG_NOTICE("app_deinit\n");
}

static bool compare_by_area(sort_regoin_params_t &a, sort_regoin_params_t &b)
{
	return a.area > b.area;
}

static std::vector<sort_regoin_params_t> sort_regoins(const postproc_florence2_regions_t *regoins)
{
	std::vector<sort_regoin_params_t> sorted_regoins_candidate;
	int regoin_num = regoins->region_num;
	postproc_florence2_region_t* regoin = regoins->regions;
	int regoin_point_num = regoin->point_num;
	for (int i=0; i < regoin_num; i++){
		std::vector<cv::Point2f> opencv_points;
		sort_regoin_params_t sort_ref;
		for(int j=0; j < regoin_point_num; j++){
			opencv_points.push_back(cv::Point2f(regoin[i].points[j].x, regoin[i].points[j].y));
		}
		sort_ref.area = cv::contourArea(opencv_points);
		sort_ref.original_index = i;
		sorted_regoins_candidate.push_back(sort_ref);
	}
	std::sort(sorted_regoins_candidate.begin(), sorted_regoins_candidate.end(), compare_by_area);
	return sorted_regoins_candidate;
}

static int prepare_data_for_json(app_ctx_t *app_ctx, const postproc_florence2_regions_t *regions)
{
	int rval = 0;
	do {
		EA_R_ASSERT(app_ctx != NULL);

		app_ctx->output_info.florence2_info = (florence2_regions_t *)malloc(sizeof(florence2_regions_t));
		EA_R_ASSERT(app_ctx->output_info.florence2_info != NULL);
		memset(app_ctx->output_info.florence2_info, 0, sizeof(florence2_regions_t));
		app_ctx->output_info.florence2_info->region_num = regions->region_num;
		app_ctx->output_info.florence2_info->regions = (florence2_region_t *)malloc(sizeof(florence2_region_t) * regions->region_num);
		EA_R_ASSERT(app_ctx->output_info.florence2_info->regions != NULL);
		memset(app_ctx->output_info.florence2_info->regions, 0, sizeof(florence2_region_t) * regions->region_num);
		if (regions->region_num > 1){
			std::vector<sort_regoin_params_t> sorted_regoin_ref = sort_regoins(regions);
			for (int i = 0; i < regions->region_num; i++) {
				int index = sorted_regoin_ref[i].original_index;
				snprintf(app_ctx->output_info.florence2_info->regions[i].label, MAX_PROMPT_LEN, "%s", regions->regions[index].label);
				snprintf(app_ctx->output_info.florence2_info->regions[i].region_text, MAX_PROMPT_LEN, "%s", regions->regions[index].region_text);
				app_ctx->output_info.florence2_info->regions[i].point_num = regions->regions[index].point_num;
				app_ctx->output_info.florence2_info->regions[i].points = (florence2_point_t*)malloc(sizeof(florence2_point_t) * regions->regions[index].point_num);
				EA_R_ASSERT(app_ctx->output_info.florence2_info->regions[i].points != NULL);
				memset(app_ctx->output_info.florence2_info->regions[i].points, 0, sizeof(florence2_point_t) * regions->regions[index].point_num);
				for (int j = 0; j < regions->regions[index].point_num; j++) {
					app_ctx->output_info.florence2_info->regions[i].points[j].x = regions->regions[index].points[j].x;
					app_ctx->output_info.florence2_info->regions[i].points[j].y = regions->regions[index].points[j].y;
				}
			}
		}else{
			for (int i = 0; i < regions->region_num; i++) {
				snprintf(app_ctx->output_info.florence2_info->regions[i].label, MAX_PROMPT_LEN, "%s", regions->regions[i].label);
				snprintf(app_ctx->output_info.florence2_info->regions[i].region_text, MAX_PROMPT_LEN, "%s", regions->regions[i].region_text);
				app_ctx->output_info.florence2_info->regions[i].point_num = regions->regions[i].point_num;
				app_ctx->output_info.florence2_info->regions[i].points = (florence2_point_t*)malloc(sizeof(florence2_point_t) * regions->regions[i].point_num);
				EA_R_ASSERT(app_ctx->output_info.florence2_info->regions[i].points != NULL);
				memset(app_ctx->output_info.florence2_info->regions[i].points, 0, sizeof(florence2_point_t) * regions->regions[i].point_num);
				for (int j = 0; j < regions->regions[i].point_num; j++) {
					app_ctx->output_info.florence2_info->regions[i].points[j].x = regions->regions[i].points[j].x;
					app_ctx->output_info.florence2_info->regions[i].points[j].y = regions->regions[i].points[j].y;
				}
			}
		}
#if 0
		printf("json output_info:\n");
		printf("region_num: %d \n", app_ctx->output_info.florence2_info->region_num);
		for (int i = 0; i <  app_ctx->output_info.florence2_info->region_num; i++) {
			printf("point_num: %d \n", app_ctx->output_info.florence2_info->regions[i].point_num);
			printf("label: %s \n", app_ctx->output_info.florence2_info->regions[i].label);
			printf("region_text: %s \n", app_ctx->output_info.florence2_info->regions[i].region_text);
			for (int j = 0; j < app_ctx->output_info.florence2_info->regions[i].point_num; j++) {
				printf("point: %f, %f\n", app_ctx->output_info.florence2_info->regions[i].points[j].x, app_ctx->output_info.florence2_info->regions[i].points[j].y);
			}
		}
#endif
	} while (0);

	return rval;
}

static int destroy_data_for_json(app_ctx_t *app_ctx)
{
	int rval = 0;

	do {
		EA_R_ASSERT(app_ctx != NULL);

		if (app_ctx->output_info.florence2_info != NULL) {
			if (app_ctx->output_info.florence2_info->regions != NULL) {
				for (int i = 0; i < app_ctx->output_info.florence2_info->region_num; i++) {
					if (app_ctx->output_info.florence2_info->regions[i].points != NULL) {
						free(app_ctx->output_info.florence2_info->regions[i].points);
						app_ctx->output_info.florence2_info->regions[i].points = NULL;
					}
				}
				free(app_ctx->output_info.florence2_info->regions);
				app_ctx->output_info.florence2_info->regions = NULL;
			}
			free(app_ctx->output_info.florence2_info);
			app_ctx->output_info.florence2_info = NULL;
		}
	} while (0);

	return rval;
}

static int continue_generate_text(app_ctx_t *app_ctx, const char *prompt, int encoder_flag)
{
	int rval = 0;
	const char *next_text = NULL;
	std::string text_answer;

	do {
		EA_R_ASSERT(prompt != NULL);

		EA_R_OK(causal_lm_generate_continue(app_ctx->causal_lm, prompt, encoder_flag));
		do {
			next_text = causal_lm_next_text(app_ctx->causal_lm);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		snprintf(app_ctx->output_info.label, MAX_PROMPT_LEN, "%s", text_answer.c_str());
	} while (0);

	return rval;
}

static int continue_generate_bboxes(app_ctx_t *app_ctx, int allow_empty_phrase, size_t image_width, size_t image_height, const char *prompt, int encoder_flag)
{
	int rval = 0;
	const char *next_text = NULL;
	std::string text_answer;
	const postproc_florence2_regions_t *regions = NULL;

	do {
		EA_R_ASSERT(prompt != NULL);
		EA_R_OK(causal_lm_generate_continue(app_ctx->causal_lm, prompt, encoder_flag));
		do {
			next_text = causal_lm_next_text(app_ctx->causal_lm);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		snprintf(app_ctx->output_info.label, MAX_PROMPT_LEN, "%s", text_answer.c_str());

		// printf("Image shape: %d, %d\n", image_height, image_width);
		regions = postproc_florence2_parse_bboxes(app_ctx->postproc, text_answer.c_str(), image_width, image_height, allow_empty_phrase);
#if 0
		printf("regions output_info:\n");
		printf("region_num: %d \n", regions->region_num);
		for (int i = 0; i < regions->region_num; i++) {
			printf("point_num: %d \n",regions->regions[i].point_num);
			printf("label: %s \n", regions->regions[i].label);
			printf("region_text: %s \n", regions->regions[i].region_text);
			for (int j = 0; j < regions->regions[i].point_num; j++) {
				printf("point: %f, %f\n", regions->regions[i].points[j].x, regions->regions[i].points[j].y);
			}
		}
#endif
		EA_R_OK(prepare_data_for_json(app_ctx, regions));
	} while (0);

	return rval;
}

static int continue_generate_ocr(app_ctx_t *app_ctx, size_t image_width, size_t image_height, const char *prompt, int encoder_flag)
{
	int rval = 0;
	const char *next_text = NULL;
	std::string text_answer;
	const postproc_florence2_regions_t *regions = NULL;

	do {
		EA_R_ASSERT(prompt != NULL);

		EA_R_OK(causal_lm_generate_continue(app_ctx->causal_lm, prompt, encoder_flag));
		do {
			next_text = causal_lm_next_text(app_ctx->causal_lm);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);

		snprintf(app_ctx->output_info.label, MAX_PROMPT_LEN, "%s", text_answer.c_str());

		// printf("Image shape: %d, %d\n", image_height, image_width);
		regions = postproc_florence2_parse_ocr(app_ctx->postproc, text_answer.c_str(), image_width, image_height);
#if 0
		printf("regions output_info:\n");
		printf("region_num: %d \n", regions->region_num);
		for (int i = 0; i < regions->region_num; i++) {
			printf("point_num: %d \n",regions->regions[i].point_num);
			printf("label: %s \n", regions->regions[i].label);
			printf("region_text: %s \n", regions->regions[i].region_text);
			for (int j = 0; j < regions->regions[i].point_num; j++) {
				printf("point: %f, %f\n", regions->regions[i].points[j].x, regions->regions[i].points[j].y);
			}
		}
#endif
		EA_R_OK(prepare_data_for_json(app_ctx, regions));
	} while (0);

	return rval;
}

static int continue_generate_bboxes_or_polygons(app_ctx_t *app_ctx, size_t image_width, size_t image_height, const char*prompt, int encoder_flag)
{
	int rval = 0;
	const char *next_text = NULL;
	std::string text_answer;
	const postproc_florence2_regions_t *regions = NULL;

	do {
		EA_R_ASSERT(prompt != NULL);

		EA_R_OK(causal_lm_generate_continue(app_ctx->causal_lm, prompt, encoder_flag));
		do {
			next_text = causal_lm_next_text(app_ctx->causal_lm);
			if (next_text) {
				text_answer += next_text;
			}
		} while (next_text);
		snprintf(app_ctx->output_info.label, MAX_PROMPT_LEN, "%s", text_answer.c_str());

		// printf("Image shape: %d, %d\n", image_height, image_width);
		regions = postproc_florence2_parse_bboxes_or_polygons(app_ctx->postproc, text_answer.c_str(), image_width, image_height);
#if 0
		printf("regions output_info:\n");
		printf("region_num: %d \n", regions->region_num);
		for (int i = 0; i < regions->region_num; i++) {
			printf("point_num: %d \n",regions->regions[i].point_num);
			printf("label: %s \n", regions->regions[i].label);
			printf("region_text: %s \n", regions->regions[i].region_text);
			for (int j = 0; j < regions->regions[i].point_num; j++) {
				printf("point: %f, %f\n", regions->regions[i].points[j].x, regions->regions[i].points[j].y);
			}
		}
#endif
		EA_R_OK(prepare_data_for_json(app_ctx, regions));
	} while (0);

	return rval;
}

static int app_run_loop(app_ctx_t *app_ctx, socket_params_t *socket)
{
	int rval = 0;
	int ret = 0;
	char *json_buffer = NULL;
	char *buffer = NULL;
	char buf[SOCKET_BUFF_SZIE] = {0};

	ea_tensor_t *image_tensor = NULL;
	const size_t *shape = NULL;
	size_t img_w = 0, img_h = 0;
	int encoder_flag = 0;

	do {
		do {
			if (app_ctx->sig_flag) {
				break;
			}
			memset(buf, 0, SOCKET_BUFF_SZIE);
			rval = florence2_tcp_recv_data(socket, buf);
			if (rval == -1) {
				if (errno == EAGAIN) {
				} else {
					perror("Recv");
					break;
				}
			} else if (rval == 0) {
				EA_LOG_ERROR("Disconnect\n");
				break;
			} else {
				memset(&app_ctx->input_info, 0, sizeof(florence2_recv_msg_t));
				rval = florence2_parse_json_from_client(buf, &app_ctx->input_info);
				if (rval < 0) {
					EA_LOG_ERROR("JSON parsing failed, please check if there are any errors in the input.\n");
					continue;
				}
			}

			if (app_ctx->sig_flag) {
				break;
			}

			if (app_ctx->seq_num != app_ctx->input_info.seq_num) {
				encoder_flag = CAUSAL_LM_INPUT_TYPE_IMAGE;
				app_ctx->seq_num = app_ctx->input_info.seq_num;
				image_tensor = ea_tensor_new_from_image(app_ctx->input_info.image_path);
				if (image_tensor == NULL) {
					EA_LOG_ERROR("Image reading failed, please check the image path.\n");
					rval = -1;
				}
				shape = ea_tensor_shape(image_tensor);
				img_w = shape[EA_W];
				img_h = shape[EA_H];

				if (shape == NULL) {
					EA_LOG_ERROR("Image tensor shape info reading failed, please check.\n");
					rval = -1;
				}
				rval = ea_cvt_color_resize(image_tensor, causal_lm_image_tensor(app_ctx->causal_lm), EA_COLOR_BGR2RGB, EA_VP);
				if (image_tensor) {
					ea_tensor_free(image_tensor);
					image_tensor = NULL;
				}
			} else {
				encoder_flag = 0;
			}

			if (rval < 0) {
				EA_LOG_ERROR("No image detected or incorrect seq_num, please check.\n");
				if (image_tensor) {
					ea_tensor_free(image_tensor);
					image_tensor = NULL;
				}
				continue;
			}

			memset(&app_ctx->output_info, 0, sizeof(florence2_send_msg_t));
			switch (app_ctx->input_info.prompt_id) {
			case 2:
				rval = continue_generate_text(app_ctx, app_ctx->input_info.prompt, encoder_flag);
				app_ctx->output_info.seq_num = app_ctx->input_info.seq_num;
				app_ctx->output_info.prompt_id = app_ctx->input_info.prompt_id;
				snprintf(app_ctx->output_info.prompt, MAX_PROMPT_LEN, "%s", app_ctx->input_info.prompt);
				break;
			case 5:
				rval = continue_generate_bboxes(app_ctx, 0, img_w, img_h, app_ctx->input_info.prompt, encoder_flag);
				app_ctx->output_info.seq_num = app_ctx->input_info.seq_num;
				app_ctx->output_info.prompt_id = app_ctx->input_info.prompt_id;
				snprintf(app_ctx->output_info.prompt, MAX_PROMPT_LEN, "%s", app_ctx->input_info.prompt);
				break;
			case 6:
				rval = continue_generate_bboxes(app_ctx, 1, img_w, img_h, app_ctx->input_info.prompt, encoder_flag);
				app_ctx->output_info.seq_num = app_ctx->input_info.seq_num;
				app_ctx->output_info.prompt_id = app_ctx->input_info.prompt_id;

				for(int i=0; i < app_ctx->output_info.florence2_info->region_num; i++){
					snprintf(app_ctx->output_info.florence2_info->regions[i].label, MAX_PROMPT_LEN, "%s", std::to_string(i + 1).c_str());
				}

				snprintf(app_ctx->output_info.prompt, MAX_PROMPT_LEN, "%s", app_ctx->input_info.prompt);
				break;
			case 8:
				rval = continue_generate_ocr(app_ctx, img_w, img_h, app_ctx->input_info.prompt, encoder_flag);
				app_ctx->output_info.seq_num = app_ctx->input_info.seq_num;
				app_ctx->output_info.prompt_id = app_ctx->input_info.prompt_id;
				snprintf(app_ctx->output_info.prompt, MAX_PROMPT_LEN, "%s", app_ctx->input_info.prompt);
				break;
			case 11:
				rval = continue_generate_bboxes_or_polygons(app_ctx, img_w, img_h, app_ctx->input_info.prompt, encoder_flag);
				app_ctx->output_info.seq_num = app_ctx->input_info.seq_num;
				app_ctx->output_info.prompt_id = app_ctx->input_info.prompt_id;
				snprintf(app_ctx->output_info.prompt, MAX_PROMPT_LEN, "%s", app_ctx->input_info.prompt);
				break;
			case 14:
				rval = continue_generate_text(app_ctx, app_ctx->input_info.prompt, encoder_flag);
				app_ctx->output_info.seq_num = app_ctx->input_info.seq_num;
				app_ctx->output_info.prompt_id = app_ctx->input_info.prompt_id;
				snprintf(app_ctx->output_info.prompt, MAX_PROMPT_LEN, "%s", app_ctx->input_info.prompt);
				break;
			default:
				printf("[Error] Unknown prompt id: %c\n", app_ctx->input_info.prompt_id);
				break;
			}

			if (rval < 0) {
				EA_LOG_ERROR("Florence2 model post-processing error, please check.\n");
				rval = destroy_data_for_json(app_ctx);
				continue;
			}

			if (app_ctx->params.log_level == EA_LOG_LEVEL_NONE) {
				printf("Performance:\n");
				printf("\t image_encoder_time_us:  %.2f s\n", causal_lm_performance(app_ctx->causal_lm)->image_encoder_time_us / 1000000.0f);
				printf("\t tokenize_time_us:       %.2f s\n", causal_lm_performance(app_ctx->causal_lm)->tokenize_time_us / 1000000.0f);
				printf("\t prefill_time_us:        %.2f s\n", causal_lm_performance(app_ctx->causal_lm)->prefill_time_us / 1000000.0f);
				printf("\t decode_time_us:         %.2f s\n", causal_lm_performance(app_ctx->causal_lm)->decode_time_us / 1000000.0f);
				printf("\t prefill_token_num:      %d\n",  causal_lm_performance(app_ctx->causal_lm)->prefill_token_num);
				printf("\t decode_token_num:       %d\n",  causal_lm_performance(app_ctx->causal_lm)->decode_token_num);
			}

			rval = florence2_creat_json_to_client(&json_buffer, &app_ctx->output_info);
			if (rval < 0) {
				EA_LOG_ERROR("Failed to create JSON data., please check.\n");
				if (json_buffer) {
					free(json_buffer);
					json_buffer = NULL;
				}
			}
			rval = destroy_data_for_json(app_ctx);
			if (rval < 0) {
				EA_LOG_ERROR("Failed to destroy the prepared data memory for JSON, please check.\n");
			}
			buffer = (char*)malloc(strlen(json_buffer) + 128);
			if (buffer == NULL) {
				EA_LOG_ERROR("Socket buffer malloc failed.\n");
				rval = -1;
				continue;
			}
			memset(buffer, 0, strlen(json_buffer) + 128);
			snprintf(buffer, strlen(json_buffer) + sizeof(FLORENCE_JSON_START_TOKEN) + sizeof(FLORENCE_JSON_END_TOKEN),
				"%s%s%s", FLORENCE_JSON_START_TOKEN, json_buffer, FLORENCE_JSON_END_TOKEN);

			ret = florence2_tcp_send_data(socket, buffer);
			if (ret < 0) {
				EA_LOG_ERROR("Send failed!\n");
			}
			if (json_buffer) {
				free(json_buffer);
				json_buffer = NULL;
			}
			if (buffer) {
				free(buffer);
				buffer = NULL;
			}

			if (app_ctx->sig_flag) {
				break;
			}
		} while (1);
	} while (0);

	if (rval < 0) {
		if (image_tensor) {
			ea_tensor_free(image_tensor);
			image_tensor = NULL;
		}
	}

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
	socket_params_t socket_info;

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
		EA_R_OK(florence2_create_tcp_server(&socket_info, app_ctx.params.ip, app_ctx.params.server_port));
		EA_R_OK(app_run_loop(&app_ctx, &socket_info));
		app_deinit(&app_ctx);
	} while (0);

	florence2_tcp_server_exit(&socket_info);
	if (rval < 0) {
		app_deinit(&app_ctx);
	}

	return rval;
}
