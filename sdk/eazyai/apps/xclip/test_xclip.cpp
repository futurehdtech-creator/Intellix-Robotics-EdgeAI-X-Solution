/*******************************************************************************
 * test_xclip.cpp
 *
 * History:
 *  2025/03/11  - [Ying-Jie Xue] created
 *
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

#include <cstddef>
#include <cstdint>
#include <string>
#include <iostream>
#include <fstream>
#include <cstring>
#include <sstream>
#include <vector>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <sys/wait.h>
#include <sys/stat.h>

#include <eazyai.h>
#include <eazyai_inf.h>
#include "core/ea_tensor.h"
#include "xclip_tokenizer.hpp"

#define MAX_PATH_STRLEN         (256)
#define MAX_TEXT_STRLEN         (512)
#define MAX_TEXT_NUM            (20)

#define NO_ARG 0
#define HAS_ARG 1

enum {
	DRAW_MODE_VOUT = 0,
	DRAW_MODE_STREAM,
};

enum {
	RUN_MODE_LIVE,
	RUN_MODE_FILE,
};

typedef struct confidence_levels_s {
	float logits;
	float score;
	char prompt[MAX_TEXT_STRLEN];
} confidence_levels_t;

typedef struct xclip_params_s {
	char video_model_path[MAX_PATH_STRLEN];
	char text_model_path[MAX_PATH_STRLEN];
	char text_embedded_weight_path[MAX_PATH_STRLEN];
	char post_model_path[MAX_PATH_STRLEN];
	char tokenizer_path[MAX_PATH_STRLEN];

	char prompts[MAX_TEXT_STRLEN];
	char images_path[MAX_PATH_STRLEN];
	char work_dir[MAX_PATH_STRLEN];
	int empty_work_dir;

	uint32_t nvp_affinity;
	uint32_t batch_num;
	uint32_t frame_interval;
	int top_k;
	int mode;
	int draw_mode;
	int stream_id;
	int canvas_id;
	int log_level;
} xclip_params_t;

typedef struct xclip_ctx_s {
	int sig_flag;
	char **images;
	int images_count;
	int token_count;
	char **text;
	int top_k;
	uint32_t batch_num;
	uint32_t frame_interval;
	int mode;
	int draw_mode;

	xclip_tokenizer_params_t xclip_tokenizer_params;

	ea_xclip_video_enc_t *xclip_image;
	ea_xclip_port_t *xclip_image_in;
	ea_xclip_port_t *xclip_image_out;
	ea_xclip_text_enc_t *xclip_text;
	ea_xclip_port_t *xclip_text_in;
	ea_xclip_port_t *xclip_text_out;

	ea_xclip_post_enc_t *xclip_post;
	ea_xclip_port_t *xclip_post_in;
	ea_xclip_port_t *xclip_post_out;
	confidence_levels_t *confidence_levels;

	ea_img_resource_t *img_resource;
	ea_display_t *display;
} xclip_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static xclip_ctx_t xclip_ctx;
static std::unique_ptr<Tokenizer> hf_tokenizer = NULL;

enum {
	OPTION_VIDEO_MODEL_PATH = 0,
	OPTION_TEXT_MODEL_PATH,
	OPTION_TOKENIZER_PATH,
	OPTION_POST_MODEL_PATH,
	OPTION_TEXT_EMBEDDED_WEIGHT_PATH,
};

static struct option long_options[] = {
	{"video_enc_model", HAS_ARG, 0, OPTION_VIDEO_MODEL_PATH},
	{"text_enc_model", HAS_ARG, 0, OPTION_TEXT_MODEL_PATH},
	{"tokenizer_path", HAS_ARG, 0, OPTION_TOKENIZER_PATH},
	{"text_embedded_weight_path", HAS_ARG, 0, OPTION_TEXT_EMBEDDED_WEIGHT_PATH},
	{"post_enc_model", HAS_ARG, 0, OPTION_POST_MODEL_PATH},

	{"prompts", HAS_ARG, 0, 'p'},
	{"image_list", HAS_ARG, 0, 'i'},
	{"work_dir", HAS_ARG, 0, 'w'},

	{"mode", HAS_ARG, 0, 'm'},
	{"draw_mode", HAS_ARG, 0, 'd'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"canvas_id", HAS_ARG, 0, 'c'},
	{"frame_interval", HAS_ARG, 0, 'f'},

	{"top_k", HAS_ARG, 0, 't'},
	{"batch_num", HAS_ARG, 0, 'b'},
	{"nvp_affinity", HAS_ARG, 0, 'n'},
	{"log_level", HAS_ARG, 0, 'l'},

	{0, 0, 0, 0}
};

static const char *short_options = "p:i:w:m:d:s:c:f:t:b:n:l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\tSpecify the path of XCLIP video encoder model."},
	{"", "\tSpecify the path of XCLIP text encoder model."},
	{"", "\tSpecify the path of XCLIP tokenizer.json."},
	{"", "Specify the path of XCLIP text content embedded weight"},
	{"", "\tSpecify the path of XCLIP post model."},

	{"", "\t\tSpecify the text content for input. Please separate multiple texts with ';'."},
	{"", "\t\tSpecify the path of image list, it is txt file. It can be a image name or an absolute path, and if it is an absolute path, '-w' is not required."},
	{"", "\t\tSpecify the base path of image files. The default path is empty."},

	{"", "\t\tRun mode: (0 = live), (1 = file). Default is live mode."},
	{"", "\t\tDraw mode: 0=Draw on VOUT, 1=Draw on Stream. Default is draw on Stream."},
	{"", "\t\tSet live overlay display stream id, [0~8]"},
	{"", "\t\tSet live input data source canvas id"},
	{"", "\t\tSet the frame interval for live mode, default is 1."},

	{"", "\t\tSpecify the top_k value. The default value is 1."},
	{"", "\t\tSpecify the batch_num value for XCLIP text encoder model. The default value is 1."},
	{"", "\tSpecify NVP affinity for multi-core CVflow platform. Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... Default automatic allocation."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
};

static void usage(void)
{
	printf("\ntest_xclip usage:\n");
	printf("\tThis is a video-test match APP based on XCLIP, which can match multiple text contents with one video(8frames or 16frames model) "
			"and obtain the desired results for users.\n\n");
	printf("\tvideo_enc_model: The video encoder model which is used to extract video feature.\n"
				"\ttext_enc_model:  The text encoder model which is used to extract text feature.\n"
				"\ttokenizer.json: A vocabulary that contains the root words of XCLIP text encoding.\n"
				"\ttoken_embedded_weight.bin: A weight file that contains weight values of CLIP text encoding.\n\n");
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
			"test_xclip --video_enc_model xclip_video_encoder.bin --text_enc_model xclip_text_encoder.bin "
			"--tokenizer_path tokenizer.json --text_embedded_weight_path token_embedded_weight.bin "
			"--post_enc_model xclip_post_encoder.bin -p \"making desserts; eating desserts\" \n"
			"\tcat image_paths.txt (The image list file must be a Linux text file with one image path placed on each line.)\n"
			"\t\\tmp\\xxx1.jpg\n\t\\tmp\\xxx2.jpg\n\t\\tmp\\xxx3.jpg\n\t...\n");
}

static int parse_param(int argc, char **argv, xclip_params_t *params)
{
	int rval = EA_SUCCESS;
	int ch = 0;
	int option_index = 0;
	int value = 0;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1)  {
			switch (ch) {
			case OPTION_VIDEO_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of xclip_video_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->video_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TEXT_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of xclip_text_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TOKENIZER_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of XCLIP tokenizer.json is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->tokenizer_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TEXT_EMBEDDED_WEIGHT_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of XCLIP text embedded weight path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text_embedded_weight_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_POST_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of xclip post model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->post_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'p':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The text content is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->prompts, MAX_TEXT_STRLEN, "%s", optarg);
				break;
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of images is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->images_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'w':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Notice] The path of images work_dir is empty\n");
					break;
				} else {
					snprintf(params->work_dir, MAX_PATH_STRLEN, "%s", optarg);
					params->empty_work_dir = 0;
					break;
				}
			case 'm':
				value = atoi(optarg);
				if (value < 0 || value > 1) {
					printf("[Error]The mode is wrong, %d, it should be 0 or 1.\n", value);
					rval = -1;
					break;
				}
				params->mode = value;
				break;
			case 'd':
				value = atoi(optarg);
				if (value < DRAW_MODE_VOUT || value > DRAW_MODE_STREAM) {
					printf("[Error] Invalid draw mode value: %d\n", value);
					rval = -1;
					break;
				}
				params->draw_mode = value;
				break;
			case 's':
				value = atoi(optarg);
				if (value < 0 || value > 8) {
					printf("[Error]The stream_id is wrong, %d, it should be (0 ~ 8).\n", value);
					rval = -1;
					break;
				}
				params->stream_id = value;
				break;
			case 'c':
				value = atoi(optarg);
				if (value < 0) {
					printf("canvas_id [%d] cannot be less than 0.\n", value);
					rval = -1;
					break;
				}
				params->canvas_id = value;
				break;
			case 'f':
				value = atoi(optarg);
				if (value < 1) {
					printf("[Error] The value of frame_interval is error, it should be greater than or equal to 1.\n");
					rval = -1;
					break;
				}
				params->frame_interval = value;
				break;
			case 't':
				value = atoi(optarg);
				if (value < 1) {
					printf("[Error] Invalid top_k value: %d\n", value);
					rval = -1;
					break;
				}
				params->top_k = value;
				break;
			case 'b':
				value = atoi(optarg);
				if (value < 1) {
					printf("[Error] The value of batch_num is error, it should be greater than or equal to 1.\n");
					rval = -1;
					break;
				}
				params->batch_num = value;
				break;
			case 'n':
				value = strtoul(optarg, NULL, 0);
				params->nvp_affinity = value;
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
				printf("[Error] Unknown option found: %c\n", ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int is_file(const char *path) {
	int rval = 0;
	struct stat st;

	if (stat(path, &st) == 0) {
		if (S_ISREG(st.st_mode)) {
			rval = 0;
		} else {
			rval = -1;
		}
	} else {
		rval = -1;
	}

	return rval;
}

static int images_file_init(xclip_ctx_t *xclip_ctx, xclip_params_t *params)
{
	int rval = 0;
	int index = 0;
	char buffer[MAX_PATH_STRLEN];
	char combined_path[MAX_PATH_STRLEN];

	do {
		FILE *file = fopen(params->images_path, "r");
		EA_R_ASSERT(file != NULL);

		memset(buffer, 0, MAX_PATH_STRLEN);
		memset(combined_path, 0, MAX_PATH_STRLEN);
		while (fgets(buffer, MAX_PATH_STRLEN, file)) {
			buffer[strcspn(buffer, "\n")] = 0;
			if (!(isspace(buffer[0]))) {
				if (params->empty_work_dir) {
					if ((is_file(buffer)) < 0) {
						EA_LOG_ERROR("The image path: <%s> does not exist and will be filtered.\n", buffer);
						continue;
					}
        			xclip_ctx->images_count++;
				} else {
					strcpy(combined_path, params->work_dir);
					strcat(combined_path, "/");
					strcat(combined_path, buffer);
					if ((is_file(combined_path)) < 0) {
						EA_LOG_ERROR("The image path: <%s> does not exist and will be filtered.\n", combined_path);
						continue;
					}
					xclip_ctx->images_count++;
					memset(combined_path, 0, MAX_PATH_STRLEN);
				}

			}
  		}

		if (xclip_ctx->images_count % (int)(ea_tensor_shape(xclip_ctx->xclip_image_in->port)[EA_C] / 3) != 0) {
			EA_LOG_ERROR("In file mode, the number of images provided is not a multiple of the frames processed by the model.\n");
			rval = -1;
			break;
		}

		xclip_ctx->images = (char **)malloc(xclip_ctx->images_count * sizeof(char *));
		EA_R_ASSERT(xclip_ctx->images != NULL);

		rewind(file);
		memset(buffer, 0, MAX_PATH_STRLEN);
		memset(combined_path, 0, MAX_PATH_STRLEN);
		while (fgets(buffer, MAX_PATH_STRLEN, file)) {
			if (!(isspace(buffer[0]))) {
				if (params->empty_work_dir) {
					buffer[strcspn(buffer, "\n")] = 0;
					size_t len = strlen(buffer);
					if (len > 0 && buffer[len - 1] == '\n') {
						buffer[len - 1] = '\0';
					}
					if ((is_file(buffer)) < 0) {
						continue;
					}
					xclip_ctx->images[index] = strdup(buffer);
					index++;
					EA_LOG_DEBUG("work_dir is empty, image[%d] path is: %s\n", index, buffer);
				} else {
					buffer[strcspn(buffer, "\n")] = 0;
					strcpy(combined_path, params->work_dir);
					strcat(combined_path, "/");
					strcat(combined_path, buffer);
					size_t len = strlen(combined_path);
					if (len > 0 && combined_path[len - 1] == '\n') {
						combined_path[len - 1] = '\0';
					}
					if ((is_file(combined_path)) < 0) {
						continue;
					}
					xclip_ctx->images[index] = strdup(combined_path);
					index++;
					EA_LOG_DEBUG("work_dir is not empty, combined image[%d] path is: %s\n", index, combined_path);
					memset(combined_path, 0, MAX_PATH_STRLEN);
				}
			}
		}
		fclose(file);

		EA_LOG_DEBUG("total images numbers: %d\n", xclip_ctx->images_count);
		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			for (int i = 0; i < xclip_ctx->images_count; i++) {
				printf("prompt: %s", xclip_ctx->images[i]);
			}
		}
	} while (0);

	return rval;
}


static void images_file_deinit(xclip_ctx_t *xclip_ctx)
{
	int i = 0;

	if (xclip_ctx->images) {
		for (i = 0; i < xclip_ctx->images_count; i++) {
			if (xclip_ctx->images[i]) {
				free(xclip_ctx->images[i]);
				xclip_ctx->images[i] = NULL;
			}
		}
		free(xclip_ctx->images);
		xclip_ctx->images = NULL;
	}
}

static int init_prompts_seg_by_semicolon(xclip_ctx_t *xclip_ctx, xclip_params_t *params)
{
	int rval = EA_SUCCESS;
	size_t num_parts = 0;
	size_t count = 0;

	do {
		std::string sentence = std::string(params->prompts);
		std::stringstream ss(sentence);
		std::string part;

		while (std::getline(ss, part, ';')) {
			++num_parts;
		}
		xclip_ctx->token_count = num_parts;
		xclip_ctx->confidence_levels = (confidence_levels_t *)malloc(xclip_ctx->token_count * sizeof(confidence_levels_t));
		EA_R_ASSERT(xclip_ctx->confidence_levels != NULL);
		// Reset character stream for re reading sentences
		ss.clear();
		ss.str(sentence);
		xclip_ctx->text = (char **)malloc(num_parts * sizeof(char*));
		EA_R_ASSERT(xclip_ctx->text != NULL);

		while (std::getline(ss, part, ';')) {
			part.erase(0, part.find_first_not_of(" \t\n\r\f\v"));
			part.erase(part.find_last_not_of(" \t\n\r\f\v") + 1);
			xclip_ctx->text[count] = (char *)malloc((part.length() + 1) * sizeof(char));
			EA_R_ASSERT(xclip_ctx->text[count] != NULL);
			strcpy(xclip_ctx->text[count], part.c_str());
			++count;
		}
	} while (0);

	if (rval < 0) {
		if (xclip_ctx->text != NULL) {
			for (size_t i = 0; i < count; i++) {
				free(xclip_ctx->text[i]);
				xclip_ctx->text[i] = NULL;
			}
			free(xclip_ctx->text);
			xclip_ctx->text = NULL;
		}
	}

	return rval;
}

static void deinit_prompts_seg(xclip_ctx_t *xclip_ctx)
{
	int i = 0;

	if (xclip_ctx->text) {
		for (i = 0; i < xclip_ctx->token_count; i++) {
			if (xclip_ctx->text[i]) {
				free(xclip_ctx->text[i]);
				xclip_ctx->text[i] = NULL;
			}
		}
		free(xclip_ctx->text);
		xclip_ctx->text = NULL;
	}

	if (xclip_ctx->confidence_levels) {
		free(xclip_ctx->confidence_levels);
		xclip_ctx->confidence_levels = NULL;
	}
}

static int init_param(int argc, char **argv, xclip_params_t *params)
{
	int rval = 0;

	do {
		memset(params, 0, sizeof(xclip_params_t));
		params->log_level = EA_LOG_LEVEL_NOTICE;
		params->top_k = 1;
		params->batch_num = 1;
		params->empty_work_dir = 1;
		params->nvp_affinity = 0;
		params->mode = 0;
		params->draw_mode = DRAW_MODE_STREAM;
		params->stream_id = 0;
		params->canvas_id = 1;
		params->frame_interval = 1;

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

		if (params->draw_mode != DRAW_MODE_VOUT && params->draw_mode != DRAW_MODE_STREAM) {
			if (strlen(params->images_path) == 0) {
				EA_LOG_ERROR("input_dir should not be empty in file mode !\n");
				rval = -1;
				break;
			}
		}

		EA_LOG_NOTICE("live parameters:\n");
		EA_LOG_NOTICE("\tThe path of xclip_video_encoder model: %s\n", params->video_model_path);
		EA_LOG_NOTICE("\tThe path of xclip_text_encoder model: %s\n", params->text_model_path);
		EA_LOG_NOTICE("\tThe path of xclip_post_processor model : %s\n", params->post_model_path);
		EA_LOG_NOTICE("\tThe path of xclip text embedded weight : %s\n", params->text_embedded_weight_path);
		EA_LOG_NOTICE("\tThe path of the tokenzier vocabulary: %s\n", params->tokenizer_path);
		EA_LOG_NOTICE("\tThe content of the prompt: %s\n", params->prompts);
		if (params->draw_mode != DRAW_MODE_VOUT && params->draw_mode != DRAW_MODE_STREAM) {
			EA_LOG_NOTICE("\tThe path of the images list: %s\n", params->images_path);
			EA_LOG_NOTICE("\tThe absolute base path of the images: %s\n", params->work_dir);
		}
		EA_LOG_NOTICE("\tThe mode value of XCLIP: %d\n", params->mode);
		EA_LOG_NOTICE("\tDraw mode: %d (0=VOUT, 1=Stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tStream ID: %d \n", params->stream_id);
		EA_LOG_NOTICE("\tCanvas ID: %d \n", params->canvas_id);
		EA_LOG_NOTICE("\tCapture frame interval: %d \n", params->frame_interval)
;		EA_LOG_NOTICE("\tThe top_k value of xclip: %d\n", params->top_k);
		EA_LOG_NOTICE("\tThe batch_num value of xclip: %d\n", params->batch_num);
		EA_LOG_NOTICE("\tThe nvp_affinity bitmap of xclip: %d\n", params->nvp_affinity);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
	} while (0);

	return rval;
}

static int cv_env_init(xclip_ctx_t *xclip_ctx, xclip_params_t *params)
{
	int rval = 0;
	int features = 0;
	int env_ret = 0;

	do {
		EA_R_ASSERT(xclip_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		features = EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_NNCTRL | EA_ENV_ENABLE_VPROC;

		if (params->mode == 0) {
			features |= EA_ENV_ENABLE_IAV;
			if (params->draw_mode) {
				features |= EA_ENV_ENABLE_OSD_STREAM;
			} else {
				features |= EA_ENV_ENABLE_OSD_VOUT;
			}
		}

		env_ret = ea_env_open(features);
		EA_R_ASSERT(env_ret == EA_SUCCESS);

		if (params->mode == RUN_MODE_LIVE) {
			xclip_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
			EA_R_ASSERT(xclip_ctx->img_resource != NULL);
		}

		if (params->mode == RUN_MODE_LIVE) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				xclip_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			} else {
				xclip_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			}
			EA_R_ASSERT(xclip_ctx->display != NULL);
		}

		ea_utils_env_callbacks_register();
	} while (0);

	if (rval < 0) {
		if (xclip_ctx->display) {
			ea_display_free(xclip_ctx->display);
			xclip_ctx->display = NULL;
		}

		if (xclip_ctx->img_resource) {
			ea_img_resource_free(xclip_ctx->img_resource);
			xclip_ctx->img_resource = NULL;
		}

		if (env_ret == EA_SUCCESS) {
			ea_env_close();
		}
	}

	return rval;
}

static void cv_env_deinit(xclip_ctx_t *xclip_ctx)
{
	if (xclip_ctx->display) {
		ea_display_free(xclip_ctx->display);
		xclip_ctx->display = NULL;
	}

	if (xclip_ctx->img_resource) {
		ea_img_resource_free(xclip_ctx->img_resource);
		xclip_ctx->img_resource = NULL;
	}

	ea_env_close();
}

static int xclip_init(xclip_ctx_t *xclip_ctx, xclip_params_t *params)
{
	int rval = EA_SUCCESS;
	char cls[16] = "<|startoftext|>";
	char seq[14] = "<|endoftext|>";
	ea_xclip_video_params_t xclip_video_params;
	ea_xclip_text_params_t xclip_text_params;
	ea_xclip_post_params_t xclip_post_params;

	do {
		EA_R_ASSERT(xclip_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		EA_R_OK(cv_env_init(xclip_ctx, params));
		xclip_ctx->mode = params->mode;
		xclip_ctx->draw_mode = params->draw_mode;
		xclip_ctx->frame_interval = params->frame_interval;
		xclip_ctx->top_k = params->top_k;
		EA_R_OK(init_prompts_seg_by_semicolon(xclip_ctx, params));
		EA_R_ASSERT(xclip_ctx->token_count > 0 && xclip_ctx->token_count <= MAX_TEXT_NUM);
		if ((xclip_ctx->top_k) > xclip_ctx->token_count) {
			EA_LOG_ERROR("The top_k: %d should be less than or equal to the number of texts: %d.\n", xclip_ctx->top_k, xclip_ctx->token_count);
			rval = -1;
			break;
		}

		memset(&xclip_video_params, 0, sizeof(ea_xclip_video_params_t));
		xclip_video_params.log_level = params->log_level;
		xclip_video_params.model_path = params->video_model_path;
		xclip_video_params.max_batch_num = 1;
		xclip_video_params.nvp_affinity = params->nvp_affinity;

		xclip_ctx->xclip_image = ea_xclip_video_enc_init(&xclip_video_params);
		EA_R_ASSERT(xclip_ctx->xclip_image != NULL);
		// XCLIP video input
		xclip_ctx->xclip_image_in = (ea_xclip_port_t *)malloc(sizeof(ea_xclip_port_t));
		EA_R_ASSERT(xclip_ctx->xclip_image_in != NULL);
		memset(xclip_ctx->xclip_image_in, 0, sizeof(ea_xclip_port_t));
		snprintf(xclip_ctx->xclip_image_in->port_name, 128, "%s", xclip_ctx->xclip_image->in_info->name);
		xclip_ctx->xclip_image_in->port = ea_tensor_new(xclip_ctx->xclip_image->in_info->dtype,
							xclip_ctx->xclip_image->in_info->shape,
							xclip_ctx->xclip_image->in_info->pitch);
		EA_R_ASSERT(xclip_ctx->xclip_image_in->port != NULL);
		// XCLIP video output
		xclip_ctx->xclip_image_out = (ea_xclip_port_t *)malloc(2 * sizeof(ea_xclip_port_t));
		EA_R_ASSERT(xclip_ctx->xclip_image_out != NULL);
		memset(xclip_ctx->xclip_image_out, 0, 2 * sizeof(ea_xclip_port_t));
		for (int i = 0; i < 2; i++) {
			snprintf(xclip_ctx->xclip_image_out[i].port_name, 128, "%s", xclip_ctx->xclip_image->out_info[i].name);
			xclip_ctx->xclip_image_out[i].port = ea_tensor_new(xclip_ctx->xclip_image->out_info[i].dtype,
								xclip_ctx->xclip_image->out_info[i].shape,
								xclip_ctx->xclip_image->out_info[i].pitch);
			EA_R_ASSERT(xclip_ctx->xclip_image_out[i].port != NULL);
		}

		// XCLIP text input
		memset(&xclip_text_params, 0, sizeof(ea_xclip_text_params_t));
		xclip_text_params.log_level = params->log_level;
		xclip_text_params.model_path = params->text_model_path;
		xclip_text_params.token_embedded_weight_path = params->text_embedded_weight_path;
		xclip_text_params.token_embedded_weight_dtype = EA_F32;
		xclip_text_params.max_batch_num = xclip_ctx->token_count;
		xclip_text_params.nvp_affinity = params->nvp_affinity;

		xclip_ctx->xclip_text = ea_xclip_text_enc_init(&xclip_text_params);
		EA_R_ASSERT(xclip_ctx->xclip_text != NULL);
		// XCLIP text input
		xclip_ctx->xclip_text_in = (ea_xclip_port_t *)malloc(sizeof(ea_xclip_port_t));
		EA_R_ASSERT(xclip_ctx->xclip_text_in != NULL);
		memset(xclip_ctx->xclip_text_in, 0, sizeof(ea_xclip_port_t));
		snprintf(xclip_ctx->xclip_text_in->port_name, 128, "%s", xclip_ctx->xclip_text->in_info->name);
		xclip_ctx->xclip_text_in->port = ea_tensor_new(xclip_ctx->xclip_text->in_info->dtype,
							xclip_ctx->xclip_text->in_info->shape,
							xclip_ctx->xclip_text->in_info->pitch);
		EA_R_ASSERT(xclip_ctx->xclip_text_in->port);
		ea_tensor_set_data_format(xclip_ctx->xclip_text_in->port, &xclip_ctx->xclip_text->in_info->data_format);
		// XCLIP text output
		xclip_ctx->xclip_text_out = (ea_xclip_port_t *)malloc(sizeof(ea_xclip_port_t));
		EA_R_ASSERT(xclip_ctx->xclip_text_out != NULL);
		memset(xclip_ctx->xclip_text_out, 0, sizeof(ea_xclip_port_t));
		snprintf(xclip_ctx->xclip_text_out->port_name, 128, "%s", xclip_ctx->xclip_text->out_info->name);
		xclip_ctx->xclip_text_out->port = ea_tensor_new(xclip_ctx->xclip_text->out_info->dtype,
							xclip_ctx->xclip_text->out_info->shape,
							xclip_ctx->xclip_text->out_info->pitch);
		EA_R_ASSERT(xclip_ctx->xclip_text_out->port != NULL);

		// XCLIP post-processor
		memset(&xclip_post_params, 0, sizeof(ea_xclip_post_params_t));
		xclip_post_params.log_level = params->log_level;
		xclip_post_params.model_path = params->post_model_path;

		xclip_ctx->xclip_post = ea_xclip_post_init(&xclip_post_params);
		EA_R_ASSERT(xclip_ctx->xclip_post != NULL);

		// OWLViT nms input
		xclip_ctx->xclip_post_in = (ea_xclip_port_t *)malloc(3 * sizeof(ea_xclip_port_t));
		EA_R_ASSERT(xclip_ctx->xclip_post_in != NULL);
		memset(xclip_ctx->xclip_post_in, 0, 3 * sizeof(ea_xclip_port_t));
		// OWLViT nms output
		xclip_ctx->xclip_post_out = (ea_xclip_port_t *)malloc(sizeof(ea_xclip_port_t));
		EA_R_ASSERT(xclip_ctx->xclip_post_out != NULL);
		memset(xclip_ctx->xclip_post_out, 0, sizeof(ea_xclip_port_t));
		snprintf(xclip_ctx->xclip_post_out->port_name, 128, "%s", xclip_ctx->xclip_post->out_info->name);
		xclip_ctx->xclip_post_out->port = ea_tensor_new(xclip_ctx->xclip_post->out_info->dtype,
							xclip_ctx->xclip_post->out_info->shape,
							xclip_ctx->xclip_post->out_info->pitch);
		EA_R_ASSERT(xclip_ctx->xclip_post_out->port != NULL);

		xclip_ctx->xclip_tokenizer_params.enable_adaptive_truncation = 1;
		xclip_ctx->xclip_tokenizer_params.in_token_maxlen = xclip_ctx->xclip_text->in_info->shape[EA_W];
		xclip_ctx->xclip_tokenizer_params.token_cls = cls;
		xclip_ctx->xclip_tokenizer_params.token_sep = seq;
		xclip_ctx->xclip_tokenizer_params.enable_custom_padding = 1;
		xclip_ctx->xclip_tokenizer_params.padding_id = 40497;
		xclip_ctx->xclip_tokenizer_params.batch = xclip_ctx->token_count;
		xclip_ctx->xclip_tokenizer_params.pitch = xclip_ctx->xclip_text->in_info->pitch;
		hf_tokenizer = init_xclip_tokenizer(&xclip_ctx->xclip_tokenizer_params, params->tokenizer_path);
		EA_R_ASSERT(hf_tokenizer != NULL);

		if (params->mode == RUN_MODE_FILE) {
			EA_R_OK(images_file_init(xclip_ctx, params));
		}
	} while (0);

	if (rval < 0) {
		if (xclip_ctx->xclip_image_in) {
			if (xclip_ctx->xclip_image_in->port != NULL) {
				ea_tensor_free(xclip_ctx->xclip_image_in->port);
				xclip_ctx->xclip_image_in->port = NULL;
			}
			free(xclip_ctx->xclip_image_in);
			xclip_ctx->xclip_image_in = NULL;
		}
		if (xclip_ctx->xclip_image_out) {
			for (int i = 0; i < 2; i++) {
				if (xclip_ctx->xclip_image_out[i].port != NULL) {
					ea_tensor_free(xclip_ctx->xclip_image_out[i].port);
					xclip_ctx->xclip_image_out[i].port = NULL;
				}
			}
			free(xclip_ctx->xclip_image_out);
			xclip_ctx->xclip_image_out = NULL;
		}
		if (xclip_ctx->xclip_text_in) {
			if (xclip_ctx->xclip_text_in->port) {
				ea_tensor_free(xclip_ctx->xclip_text_in->port);
				xclip_ctx->xclip_text_in->port = NULL;
			}
			free(xclip_ctx->xclip_text_in);
			xclip_ctx->xclip_text_in = NULL;
		}
		if (xclip_ctx->xclip_text_out) {
			if (xclip_ctx->xclip_text_out->port != NULL) {
				ea_tensor_free(xclip_ctx->xclip_text_out->port);
				xclip_ctx->xclip_text_out->port = NULL;
			}
			free(xclip_ctx->xclip_text_out);
			xclip_ctx->xclip_text_out = NULL;
		}
		if (xclip_ctx->xclip_post_in) {
			for (int i = 0; i < 3; i++) {
				if (xclip_ctx->xclip_post_in[i].port != NULL) {
					ea_tensor_free(xclip_ctx->xclip_post_in[i].port);
					xclip_ctx->xclip_post_in[i].port = NULL;
				}
			}
			free(xclip_ctx->xclip_post_in);
			xclip_ctx->xclip_post_in = NULL;
		}
		if (xclip_ctx->xclip_post_out) {
			if (xclip_ctx->xclip_post_out->port != NULL) {
				ea_tensor_free(xclip_ctx->xclip_post_out->port);
				xclip_ctx->xclip_post_out->port = NULL;
			}
			free(xclip_ctx->xclip_post_out);
			xclip_ctx->xclip_post_out = NULL;
		}
		deinit_prompts_seg(xclip_ctx);
	}

	return rval;
}

static void xclip_deinit(xclip_ctx_t *xclip_ctx)
{
	if (xclip_ctx) {
		if (xclip_ctx->xclip_image_in) {
			if (xclip_ctx->xclip_image_in->port != NULL) {
				ea_tensor_free(xclip_ctx->xclip_image_in->port);
				xclip_ctx->xclip_image_in->port = NULL;
			}
			free(xclip_ctx->xclip_image_in);
			xclip_ctx->xclip_image_in = NULL;
		}
		if (xclip_ctx->xclip_image_out) {
			for (int i = 0; i < 2; i++) {
				if (xclip_ctx->xclip_image_out[i].port != NULL) {
					ea_tensor_free(xclip_ctx->xclip_image_out[i].port);
					xclip_ctx->xclip_image_out[i].port = NULL;
				}
			}
			free(xclip_ctx->xclip_image_out);
			xclip_ctx->xclip_image_out = NULL;
		}
		if (xclip_ctx->xclip_text_in) {
			if (xclip_ctx->xclip_text_in->port) {
				ea_tensor_free(xclip_ctx->xclip_text_in->port);
				xclip_ctx->xclip_text_in->port = NULL;
			}
			free(xclip_ctx->xclip_text_in);
			xclip_ctx->xclip_text_in = NULL;
		}
		if (xclip_ctx->xclip_text_out) {
			if (xclip_ctx->xclip_text_out->port != NULL) {
				ea_tensor_free(xclip_ctx->xclip_text_out->port);
				xclip_ctx->xclip_text_out->port = NULL;
			}
			free(xclip_ctx->xclip_text_out);
			xclip_ctx->xclip_text_out = NULL;
		}
		if (xclip_ctx->xclip_post_in) {
			for (int i = 0; i < 3; i++) {
				if (xclip_ctx->xclip_post_in[i].port != NULL) {
					ea_tensor_free(xclip_ctx->xclip_post_in[i].port);
					xclip_ctx->xclip_post_in[i].port = NULL;
				}
			}
			free(xclip_ctx->xclip_post_in);
			xclip_ctx->xclip_post_in = NULL;
		}
		if (xclip_ctx->xclip_post_out) {
			if (xclip_ctx->xclip_post_out->port != NULL) {
				ea_tensor_free(xclip_ctx->xclip_post_out->port);
				xclip_ctx->xclip_post_out->port = NULL;
			}
			free(xclip_ctx->xclip_post_out);
			xclip_ctx->xclip_post_out = NULL;
		}
		deinit_prompts_seg(xclip_ctx);
		ea_xclip_video_enc_deinit(xclip_ctx->xclip_image);
		ea_xclip_text_enc_deinit(xclip_ctx->xclip_text);
		ea_xclip_post_deinit(xclip_ctx->xclip_post);
		cv_env_deinit(xclip_ctx);
		images_file_deinit(xclip_ctx);
	}
	EA_LOG_NOTICE("xclip_deinit\n");
}

static int xclip_text_encoder(xclip_ctx_t *xclip_ctx)
{
	int rval = EA_SUCCESS;
	uint16_t *text_input = NULL;
	ea_xclip_text_enc_t *xclip_text_net = xclip_ctx->xclip_text;

	do {
		text_input = (uint16_t *)ea_tensor_data(xclip_ctx->xclip_text_in->port);
		EA_R_OK(encode_xclip_tokenizer(hf_tokenizer, &xclip_ctx->xclip_tokenizer_params, (const char **)xclip_ctx->text, text_input));
		EA_R_OK(ea_xclip_text_enc_inf(xclip_text_net, xclip_ctx->xclip_text_in, xclip_ctx->xclip_text_out, xclip_ctx->token_count));
		EA_LOG_NOTICE("XCLIP text encoder VP times: %lu us\n", xclip_text_net->inf_vp_time);
	} while (0);

	return rval;
}

static int xclip_softmax(confidence_levels_t *results, int length)
{
	int rval = EA_SUCCESS;
	float sum = 0.0;

	do {
		EA_R_ASSERT(results != NULL);
		float max = results[0].score;

		for (int i = 1; i < length; i++) {
			if (results[i].score > max) {
				max = results[i].score;
			}
		}

		for (int i = 0; i < length; i++) {
			results[i].logits = exp(results[i].score - max);
			sum += results[i].logits;
		}

		for (int i = 0; i < length; i++) {
			results[i].logits /= sum;
		}
	} while(0);

	return rval;
}

static int xclip_post_processor(xclip_ctx_t *xclip_ctx)
{
	int rval = EA_SUCCESS;
	ea_tensor_t *feature_tensor = NULL;
	ea_xclip_post_enc_t *xclip_post_net = xclip_ctx->xclip_post;

	do {
		EA_R_ASSERT(xclip_ctx != NULL);

		snprintf(xclip_ctx->xclip_post_in[0].port_name, 128, "%s", xclip_ctx->xclip_image_out[1].port_name);
		xclip_ctx->xclip_post_in[0].port = ea_tensor_new_from_other(xclip_ctx->xclip_image_out[1].port, 0);
		EA_R_ASSERT(xclip_ctx->xclip_post_in[0].port != NULL);
		snprintf(xclip_ctx->xclip_post_in[1].port_name, 128, "%s", xclip_ctx->xclip_image_out[0].port_name);
		xclip_ctx->xclip_post_in[1].port = ea_tensor_new_from_other(xclip_ctx->xclip_image_out[0].port, 0);
		EA_R_ASSERT(xclip_ctx->xclip_post_in[1].port != NULL);

		for (int i = 0; i < xclip_ctx->token_count; i++) {
			feature_tensor = ea_tensor_new_from_other_sub(xclip_ctx->xclip_text_out->port, i, i+1);
			EA_R_ASSERT(feature_tensor != NULL);
			snprintf(xclip_ctx->xclip_post_in[2].port_name, 128, "%s", xclip_ctx->xclip_text_out->port_name);
			xclip_ctx->xclip_post_in[2].port = ea_tensor_new_from_other(feature_tensor, 0);
			EA_R_ASSERT(xclip_ctx->xclip_post_in[2].port != NULL);
			EA_R_OK(ea_xclip_post_inf(xclip_post_net, xclip_ctx->xclip_post_in, xclip_ctx->xclip_post_out));

			memset(&xclip_ctx->confidence_levels[i], 0, sizeof(confidence_levels_t));
			snprintf(xclip_ctx->confidence_levels[i].prompt, MAX_TEXT_STRLEN, "%s", xclip_ctx->text[i]);
			EA_R_OK(ea_tensor_sync_cache(xclip_ctx->xclip_post_out->port, EA_VP, EA_CPU));
			float *logits = (float *)ea_tensor_data(xclip_ctx->xclip_post_out->port);
			xclip_ctx->confidence_levels[i].score = logits[0];

			if (feature_tensor != NULL) {
				ea_tensor_free(feature_tensor);
				feature_tensor = NULL;
			}
			if (xclip_ctx->xclip_post_in[2].port != NULL) {
				ea_tensor_free(xclip_ctx->xclip_post_in[2].port);
				xclip_ctx->xclip_post_in[2].port = NULL;
			}
		}
		if (xclip_ctx->xclip_post_in[0].port != NULL) {
			ea_tensor_free(xclip_ctx->xclip_post_in[0].port);
			xclip_ctx->xclip_post_in[0].port = NULL;
		}
		if (xclip_ctx->xclip_post_in[1].port != NULL) {
			ea_tensor_free(xclip_ctx->xclip_post_in[1].port);
			xclip_ctx->xclip_post_in[1].port = NULL;
		}
	} while (0);

	if (rval < 0) {
		if (feature_tensor != NULL) {
			ea_tensor_free(feature_tensor);
			feature_tensor = NULL;
		}
	}

	return rval;
}

static int xclip_run_loop(xclip_ctx_t *xclip_ctx)
{
	int rval = EA_SUCCESS;
	size_t data_count = 0;
	size_t frame_count = 0;
	ea_img_resource_data_t data;
	const size_t *orig_tensor_shape = NULL;
	ea_tensor_t *reshaped_tensor = NULL;
	ea_tensor_t *extracted_tensor = NULL;
	ea_tensor_t *image_data_tensor = NULL;
	ea_tensor_t *tmp_image_tensor = NULL;
	size_t tmp_shape[4] = {0};
	int height = 0, width = 0, crop_size = 0;
	ea_roi_t roi;
	ea_xclip_video_enc_t *xclip_image_net = xclip_ctx->xclip_image;

	do {
		EA_R_ASSERT(xclip_ctx != NULL);

		EA_R_OK(xclip_text_encoder(xclip_ctx));
		orig_tensor_shape = ea_tensor_shape(xclip_ctx->xclip_image_in->port);
		EA_R_ASSERT(orig_tensor_shape != NULL);
		reshaped_tensor = ea_tensor_new_from_other_reshape_nc(xclip_ctx->xclip_image_in->port, orig_tensor_shape[EA_C] / 3, 3);
		EA_R_ASSERT(reshaped_tensor != NULL);

		while (xclip_ctx->sig_flag == 0) {
			if (xclip_ctx->mode == RUN_MODE_LIVE) {
				memset(&data, 0, sizeof(ea_img_resource_data_t));
				EA_R_OK(ea_img_resource_hold_data(xclip_ctx->img_resource, &data));
				EA_R_ASSERT(data.tensor_group != NULL);
				EA_R_ASSERT(data.tensor_num >= 1);

				if (data_count % xclip_ctx->frame_interval == 0) {
					height = ea_tensor_shape(data.tensor_group[0])[EA_H];
					width = ea_tensor_shape(data.tensor_group[0])[EA_W];
					crop_size = width < height ? width : height;
					roi.h = crop_size;
					roi.w = crop_size;
					roi.x = (width - crop_size) / 2;
					roi.y = (height - crop_size) / 2;
					tmp_image_tensor = ea_tensor_new_from_other_roi(data.tensor_group[0], 0, 0, &roi);
					EA_R_ASSERT(tmp_image_tensor != NULL);
					if (frame_count < orig_tensor_shape[EA_C] / 3) {
						extracted_tensor = ea_tensor_new_from_other_sub(reshaped_tensor, frame_count, frame_count+1);
						EA_R_ASSERT(extracted_tensor != NULL);
						EA_R_OK(ea_cvt_color_resize(tmp_image_tensor, extracted_tensor, EA_COLOR_YUV2RGB_NV12, EA_VP));
						if (extracted_tensor != NULL) {
							ea_tensor_free(extracted_tensor);
							extracted_tensor = NULL;
						}
					}
					if (tmp_image_tensor != NULL) {
						ea_tensor_free(tmp_image_tensor);
						tmp_image_tensor = NULL;
					}
					frame_count++;
				}
			} else {
				if (data_count < (size_t)xclip_ctx->images_count) {
					image_data_tensor = ea_tensor_new_from_image(xclip_ctx->images[data_count]);
					height = ea_tensor_shape(image_data_tensor)[EA_H];
					width = ea_tensor_shape(image_data_tensor)[EA_W];
					crop_size = width < height ? width : height;
					roi.h = crop_size;
					roi.w = crop_size;
					roi.x = (width - crop_size) / 2;
					roi.y = (height - crop_size) / 2;
					tmp_shape[EA_N] = ea_tensor_shape(image_data_tensor)[EA_N];
					tmp_shape[EA_C] = 3;
					tmp_shape[EA_H] = roi.h;
					tmp_shape[EA_W] = roi.w;
					tmp_image_tensor = ea_tensor_new(ea_tensor_dtype(image_data_tensor), tmp_shape, 0);
					EA_R_ASSERT(tmp_image_tensor != NULL);
					if (frame_count < orig_tensor_shape[EA_C] / 3) {
						RVAL_OK(ea_crop_resize(&image_data_tensor, 1, &tmp_image_tensor, 1, &roi, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
						extracted_tensor = ea_tensor_new_from_other_sub(reshaped_tensor, frame_count, frame_count+1);
						EA_R_ASSERT(extracted_tensor != NULL);
						EA_R_OK(ea_cvt_color_resize(tmp_image_tensor, extracted_tensor, EA_COLOR_BGR2RGB, EA_VP));
						if (extracted_tensor != NULL) {
							ea_tensor_free(extracted_tensor);
							extracted_tensor = NULL;
						}
					}
					if (tmp_image_tensor != NULL) {
						ea_tensor_free(tmp_image_tensor);
						tmp_image_tensor = NULL;
					}
					if (image_data_tensor != NULL) {
						ea_tensor_free(tmp_image_tensor);
						tmp_image_tensor = NULL;
					}
					frame_count++;
				} else {
					if (data_count % (orig_tensor_shape[EA_C] / 3) != 0) {
						EA_LOG_ERROR("In file mode, the number of images provided is not a multiple of the frames processed by the model.\n");
						rval = EA_FAILED;
						break;
					}
					break;
				}
			}
			data_count++;

			if (frame_count == orig_tensor_shape[EA_C] / 3) {
				frame_count = 0;
				EA_R_OK(ea_xclip_video_enc_inf(xclip_image_net, xclip_ctx->xclip_image_in, xclip_ctx->xclip_image_out, 1));
				EA_LOG_NOTICE("XCLIP image encoder VP times: %lu us\n", xclip_image_net->inf_vp_time);
				EA_R_OK(xclip_post_processor(xclip_ctx));
				EA_R_OK(xclip_softmax(xclip_ctx->confidence_levels, xclip_ctx->token_count));

				for (int i = 0; i < xclip_ctx->token_count; ++i) {
					for (int j = 0; j < xclip_ctx->token_count - i - 1; ++j) {
						if (xclip_ctx->confidence_levels[j].logits < xclip_ctx->confidence_levels[j + 1].logits) {
							confidence_levels_t temp = xclip_ctx->confidence_levels[j];
							xclip_ctx->confidence_levels[j] = xclip_ctx->confidence_levels[j + 1];
							xclip_ctx->confidence_levels[j + 1] = temp;
						}
					}
				}

				if (xclip_ctx->mode == RUN_MODE_FILE) {
					printf("\n\n\t==============================result==============================\n");
					printf("\tResults from frame <%lu> to <%lu>:: \n", data_count - orig_tensor_shape[EA_C] / 3 + 1, data_count);
					for (int i = 0; i < xclip_ctx->top_k; ++i) {
						printf("\t\t[<%s>: (score: %3.2f), (logits: %3.2f%%)]\n", xclip_ctx->confidence_levels[i].prompt, xclip_ctx->confidence_levels[i].score, xclip_ctx->confidence_levels[i].logits * 100);
					}
					printf("\t==================================================================\n\n");
				} else {
					printf("\n\n\t==============================result==============================\n");
					printf("\tCurrent captured <%lu> frames confidence level: \n", orig_tensor_shape[EA_C] / 3);
					for (int i = 0; i < xclip_ctx->top_k; ++i) {
						printf("\t\t[<%s>: (score: %3.2f), (logits: %3.2f%%)]\n", xclip_ctx->confidence_levels[i].prompt, xclip_ctx->confidence_levels[i].score, xclip_ctx->confidence_levels[i].logits * 100);
					}
				}
			}

			if (xclip_ctx->mode == RUN_MODE_LIVE) {
				RVAL_OK(ea_img_resource_drop_data(xclip_ctx->img_resource, &data));
			}
		}

		if (reshaped_tensor != NULL) {
			ea_tensor_free(reshaped_tensor);
			reshaped_tensor = NULL;
		}
	} while (0);

	if (rval < 0) {
		if (tmp_image_tensor != NULL) {
			ea_tensor_free(tmp_image_tensor);
			tmp_image_tensor = NULL;
		}
		if (image_data_tensor != NULL) {
			ea_tensor_free(tmp_image_tensor);
			tmp_image_tensor = NULL;
		}
		if (reshaped_tensor != NULL) {
			ea_tensor_free(reshaped_tensor);
			reshaped_tensor = NULL;
		}
		if (extracted_tensor != NULL) {
			ea_tensor_free(extracted_tensor);
			extracted_tensor = NULL;
		}
	}

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	xclip_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;
	xclip_params_t params;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&xclip_ctx, 0, sizeof(xclip_ctx_t));

	do {
		EA_R_OK(init_param(argc, argv, &params));
		EA_R_OK(xclip_init(&xclip_ctx, &params));
		EA_R_OK(xclip_run_loop(&xclip_ctx));
	} while (0);

	xclip_deinit(&xclip_ctx);

	return rval;
}
