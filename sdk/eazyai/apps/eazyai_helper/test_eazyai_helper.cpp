/*******************************************************************************
 * test_eazyai_helper.cpp
 *
 * History:
 *  2025/07/16  - [Qiangqiang Zhang] created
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
#include <ctype.h>

#include <signal.h>
#include <unistd.h>
#include <getopt.h>
#include <sys/stat.h>
#include <string>
#include <iostream>
#include <fstream>
#include <regex>
#include <readline.h>

#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>
#include <text_generation.h>

#define MAX_PATH_STRLEN			256

#define CAUSAL_LM_CHAT_PLACEHOLDER_PROMPT  "{prompt}"

#define RESET   "\033[0m"
#define BLACK   "\033[30m"      /* Black */
#define RED     "\033[31m"      /* Red */
#define GREEN   "\033[32m"      /* Green */
#define YELLOW  "\033[33m"      /* Yellow */
#define BLUE    "\033[34m"      /* Blue */
#define MAGENTA "\033[35m"      /* Magenta */
#define CYAN    "\033[36m"      /* Cyan */
#define WHITE   "\033[37m"      /* White */

typedef struct app_params_s {
	char cavalry_binary_dir[MAX_PATH_STRLEN + 2];
	char tensor_dir[MAX_PATH_STRLEN + 2];
	const char *tokenizer_path;
	char output_dir[MAX_PATH_STRLEN + 2];
	int log_level;
	const char *chat_template_start;
	const char *chat_template_continue;
	const char *bos_token;
	const char *eos_token;
	float margin_ratio;
} app_params_t;

typedef struct app_ctx_s {
	int sig_stop_flag;
	int clear_history;
	std::ofstream txt_file;
	app_params_t params;
	text_generation_t *text_generation;
} app_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static app_ctx_t app_ctx;

static int cv_env_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	int features = 0;
	(void)app_ctx;

	do {
		features = EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;

		EA_R_OK(ea_env_open(features));
	} while(0);

	if (rval < 0) {
		ea_env_close();
	}

	return rval;
}

static void cv_env_deinit(app_ctx_t *app_ctx)
{
	(void)app_ctx;
	ea_env_close();
}

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_CAVALRY_BINARY_DIR,
	OPTION_TENSOR_DIR,
	OPTION_TOKENIZER_PATH,
	OPTION_OUTPUT_DIR,
	OPTION_LOG_LEVEL,
	OPTION_CHAT_TEMPLATE_START,
	OPTION_CHAT_TEMPLATE_CONTINUE,
	OPTION_BOS_TOKEN,
	OPTION_EOS_TOKEN,
	OPTION_MARGIN_RATIO,
};

static struct option long_options[] = {
	{"cavalry_binary_dir", HAS_ARG, 0, OPTION_CAVALRY_BINARY_DIR},
	{"tensor_dir", HAS_ARG, 0, OPTION_TENSOR_DIR},
	{"tokenizer_path", HAS_ARG, 0, OPTION_TOKENIZER_PATH},
	{"output_dir", HAS_ARG, 0, OPTION_OUTPUT_DIR},
	{"log_level", HAS_ARG, 0, OPTION_LOG_LEVEL},
	{"chat_template_start", HAS_ARG, 0, OPTION_CHAT_TEMPLATE_START},
	{"chat_template_continue", HAS_ARG, 0, OPTION_CHAT_TEMPLATE_CONTINUE},
	{"bos_token", HAS_ARG, 0, OPTION_BOS_TOKEN},
	{"eos_token", HAS_ARG, 0, OPTION_EOS_TOKEN},
	{"margin_ratio", HAS_ARG, 0, OPTION_MARGIN_RATIO},
	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0}
};

static const char *short_options = "h";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tdirectory containing the cavalry binary files of decoder layers, lm head."},
	{"", "\t\t\tdirectory containing the binary files of tensors."},
	{"", "\t\tpath of the tokenizer file."},
	{"", "\t\t\tdirectory to save output files."},
	{"", "\t\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\tchat template for starting."},
	{"", "\tchat template for continuing."},
	{"", "\t\t\tbos token."},
	{"", "\t\t\teos token."},
	{"", "\t\tThe ratio of margin to max_position_embeddings, 1.0 means no history is retained."},
	{"", "\t\t\tPrint help info."},
};

static void usage(void)
{
	printf("test_eazyai_helper:\n");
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
			case OPTION_TOKENIZER_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("tokenizer_path is empty\n");
					rval = -1;
					break;
				}

				params->tokenizer_path = optarg;
				break;
			case OPTION_OUTPUT_DIR:
				value = strlen(optarg);
				if (value == 0) {
					printf("output_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN - 1) {
					printf("output_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN - 1, optarg);
					rval = -1;
					break;
				}

				snprintf(params->output_dir, sizeof(params->output_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->output_dir, "/", MAX_PATH_STRLEN - strlen(params->output_dir));
				}
				break;
			case OPTION_LOG_LEVEL:
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log_level is wrong, %d\n", params->log_level);
					return -1;
				}
				break;
			case OPTION_CHAT_TEMPLATE_START:
				value = strlen(optarg);
				if (value == 0) {
					printf("chat_template_start is empty\n");
					rval = -1;
					break;
				}

				params->chat_template_start = optarg;
				break;
			case OPTION_CHAT_TEMPLATE_CONTINUE:
				value = strlen(optarg);
				if (value == 0) {
					printf("chat_template_continue is empty\n");
					rval = -1;
					break;
				}

				params->chat_template_continue = optarg;
				break;
			case OPTION_BOS_TOKEN:
				value = strlen(optarg);
				if (value == 0) {
					printf("bos token is empty\n");
					rval = -1;
					break;
				}

				params->bos_token = optarg;
				break;
			case OPTION_EOS_TOKEN:
				value = strlen(optarg);
				if (value == 0) {
					printf("eos token is empty\n");
					rval = -1;
					break;
				}

				params->eos_token = optarg;
				break;
			case OPTION_MARGIN_RATIO:
				params->margin_ratio = atof(optarg);
				if (params->margin_ratio < 0) {
					printf("margin_ratio is wrong, %f\n", params->margin_ratio);
					rval = -1;
					break;
				}
				break;
			case 'h':
				usage();
				exit(0);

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

	params->tokenizer_path = "";
	params->log_level = EA_LOG_LEVEL_ERROR;  // EA_LOG_LEVEL_NOTICE
	params->chat_template_start = "";
	params->chat_template_continue = "";
	params->bos_token = "<|endoftext|>";
	params->eos_token = "<|endoftext|>";
	params->margin_ratio = 1.0;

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
		EA_LOG_NOTICE("\tcavalry_binary_dir: %s\n", params->cavalry_binary_dir);
		EA_LOG_NOTICE("\ttensor_dir: %s\n", params->tensor_dir);
		EA_LOG_NOTICE("\ttokenizer_path: %s\n", params->tokenizer_path);
		EA_LOG_NOTICE("\tlog_level: %d\n", params->log_level);
		EA_LOG_NOTICE("\tchat_template_start: %s\n", params->chat_template_start);
		EA_LOG_NOTICE("\tchat_template_continue: %s\n", params->chat_template_continue);
		EA_LOG_NOTICE("\tbos_token: %s\n", params->bos_token);
		EA_LOG_NOTICE("\teos_token: %s\n", params->eos_token);
		EA_LOG_NOTICE("\tmargin_ratio: %f\n", params->margin_ratio);

		EA_R_ASSERT(strlen(params->cavalry_binary_dir) > 0);
		EA_R_ASSERT(strlen(params->tensor_dir) > 0);
		EA_R_ASSERT(strlen(params->tokenizer_path) > 0);
		EA_R_ASSERT(strlen(params->chat_template_start) > 0);
		EA_R_ASSERT(strlen(params->chat_template_continue) > 0);
	} while (0);

	return rval;
}

static std::ofstream init_output_txt_file(const std::string& dir)
{
	struct stat info;
	std::string file_name = dir;
	std::ofstream txt_file;

	if (stat(dir.c_str(), &info) != 0) {
		EA_LOG_ERROR("The path[%s] does not exist or cannot be accessed\n", dir.c_str());
		return txt_file;
	}
	if (!(info.st_mode & S_IFDIR)) {
		EA_LOG_ERROR("The path[%s] is not a directory\n", dir.c_str());
		return txt_file;
	}

	if (!file_name.empty() && file_name.back() != '/') {
		file_name += '/';
	}
	file_name += "eazyai_helper_log.txt";

	txt_file.open(file_name, std::ios_base::out);
	if (!txt_file.is_open()) {
		EA_LOG_ERROR("Failed to open file: %s\n", file_name.c_str());
		return txt_file;
	}

	return txt_file;
}

static void deinit_output_txt_file(std::ofstream &txt_file)
{
	if (txt_file.is_open()) {
		txt_file.close();
	}
}

static int app_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	text_generation_params_t text_generation_params;

	do {
		EA_R_OK(cv_env_init(app_ctx));

		if (strlen(params->output_dir) > 0) {
			app_ctx->txt_file = init_output_txt_file(params->output_dir);
			EA_R_ASSERT(app_ctx->txt_file.is_open());
		}

		printf("loading...\n");
		memset(&text_generation_params, 0, sizeof(text_generation_params_t));
		text_generation_params.dir_cavalry_binary = params->cavalry_binary_dir;
		text_generation_params.dir_tensor = params->tensor_dir;
		text_generation_params.path_tokenizer_file = params->tokenizer_path;
		text_generation_params.token_bos = params->bos_token;
		text_generation_params.token_eos = params->eos_token;
		app_ctx->text_generation = text_generation_new(&text_generation_params);
		EA_R_ASSERT(app_ctx->text_generation != NULL);
		printf("load time %.2f\n", text_generation_performance(app_ctx->text_generation)->load_time_us / 1000000.0f);
	} while (0);

	if (rval < 0) {
		if (app_ctx->text_generation) {
			text_generation_free(app_ctx->text_generation);
			app_ctx->text_generation = NULL;
		}

		if (app_ctx->txt_file.is_open()) {
			deinit_output_txt_file(app_ctx->txt_file);
		}

		cv_env_deinit(app_ctx);
	}

	return rval;
}

static void app_deinit(app_ctx_t *app_ctx)
{
	if (app_ctx->text_generation) {
		text_generation_free(app_ctx->text_generation);
		app_ctx->text_generation = NULL;
	}

	if (app_ctx->txt_file.is_open()) {
		deinit_output_txt_file(app_ctx->txt_file);
	}

	cv_env_deinit(app_ctx);

	EA_LOG_NOTICE("app_deinit\n");
}

static void show_performance(app_ctx_t *app_ctx, size_t left_tokens)
{
	const text_generation_performance_t *performance = text_generation_performance(app_ctx->text_generation);
	float prefill_time = performance->prefill_time_us / 1000000.0f;
	float decode_time = performance->decode_time_us / 1000000.0f;

	EA_LOG_NOTICE("Input: %.2f s, %.2f token/s; "
		"Output: %.2f s, %.2f token/s. "
		"%ld tokens left.\n\n",
		prefill_time, performance->prefill_token_num / prefill_time,
		decode_time, performance->decode_token_num / decode_time,
		left_tokens);
}

static std::string format_prompt(const std::string &chat_template, const std::string &prompt)
{
	std::string norm_chat_template = std::regex_replace(chat_template, std::regex(R"(\\n)"), "\n");
	size_t prompt_placeholder_len = strlen(CAUSAL_LM_CHAT_PLACEHOLDER_PROMPT);
	std::size_t prompt_pos = norm_chat_template.find(CAUSAL_LM_CHAT_PLACEHOLDER_PROMPT);
	std::string chat_msg = norm_chat_template;

	return chat_msg.replace(prompt_pos, prompt_placeholder_len, prompt);
}

static int app_run_loop(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	std::string prompt;
	text_generation_decoder_fill_input_t fill_input;
	std::string user_input;
	const char *next_text = NULL;
	std::string text_answer;
	int stop_flag = 0;
	int continue_chat = 0;
	size_t left_tokens = 0;

	do {
		std::cout << "==============================================================" << std::endl;
		std::cout << "[INFO] Type 'q' to exit the chat, type 'c' to clear history.\n" << std::endl;

		rl_bind_key('\177', rl_delete_text);  // ASCII DEL (127)
		do {
			std::cout << RED;

			// Get user input
			char* input = readline("Question: ");

			// handle EOF (Ctrl+D)
			if (!input) {
				std::cout << "\nGoodbye!\n";
				break;
			}

			// Convert to string for processing
			std::string user_input(input);
			free(input); // Release readline allocated memory
			//printf("user_input: [%s]\n", user_input.c_str());

			std::cout << RESET;
			if (user_input == "q" || user_input == "quit") {
				std::cout << "Quit, see you next time !" << std::endl;
				break;
			}
			if (user_input == "c" || user_input == "clear") {
				std::cout << "Clear history.\n" << std::endl;
				continue_chat = 0;
				continue;
			}

			std::cout << "Answer:" << std::endl;
			fflush(stdout);

			memset(&fill_input, 0, sizeof(fill_input)); // to get x_center
			if (continue_chat) {
				prompt = format_prompt(params->chat_template_continue, user_input);
				fill_input.prompt = prompt.c_str();
				fill_input.position_begin = text_generation_decoder_current_position(app_ctx->text_generation);
			} else {
				prompt = format_prompt(params->chat_template_start, user_input);
				fill_input.prompt = prompt.c_str();
				fill_input.position_begin = 0;
			}
			fill_input.start_generation = 1;
			EA_R_OK(text_generation_decoder_fill(app_ctx->text_generation, &fill_input, NULL));
			continue_chat = 1;

			std::cout << GREEN;
			text_answer.clear();
			do {
				next_text = text_generation_decoder_text_output(app_ctx->text_generation);
				if (next_text) {
					std::cout << next_text;
					fflush(stdout);
					text_answer += next_text;
				}

				if (app_ctx->sig_stop_flag) {
					stop_flag = 1;
					std::cout << "Received stop signal to stop text_output !" << std::endl;
					break;
				}
			} while (next_text);
			std::cout << RESET << std::endl;

			if (stop_flag) {
				break;
			}

			left_tokens = text_generation_decoder_max_num_positions(app_ctx->text_generation) -
					text_generation_decoder_current_position(app_ctx->text_generation);
			show_performance(app_ctx, left_tokens);

			if (left_tokens < (size_t)(params->margin_ratio * text_generation_decoder_max_num_positions(app_ctx->text_generation))) {
				continue_chat = 0;
			}

			if (app_ctx->txt_file.is_open()) {
				app_ctx->txt_file << "[user]: " << user_input << std::endl << "[eazyai_helper]:\n" << text_answer << std::endl << std::endl;
			}
		} while (1);
		EA_R_BREAK();
	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	app_ctx.sig_stop_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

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
