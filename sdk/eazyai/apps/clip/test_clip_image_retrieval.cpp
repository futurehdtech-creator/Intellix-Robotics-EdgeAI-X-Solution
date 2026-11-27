/*******************************************************************************
 * test_clip_image_retrieval.cpp
 *
 * History:
 *  2024/01/23  - [Ying-Jie Xue] created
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

#include <string>
#include <iostream>
#include <fstream>
#include <cstring>
#include <stdint.h>
#include <stdio.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <getopt.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <opencv2/opencv.hpp>

#include <eazyai.h>
#include <eazyai_inf.h>
#include "clip_tokenizer.hpp"
#include <eazyai_postprocess.h>


#define MAX_PATH_STRLEN            (256)
#define MAX_TEXT_STRLEN            (1024)

#define PARH_BASE                  "/tmp/image_retrieval_results.txt"

#define NO_ARG 0
#define HAS_ARG 1

typedef struct confidence_levels_s {
	float logits;
	float score;
	char image_info[MAX_PATH_STRLEN];
} confidence_levels_t;

typedef struct clip_params_s {
	char image_model_path[MAX_PATH_STRLEN];
	char text_model_path[MAX_PATH_STRLEN];
	char vocab_path[MAX_PATH_STRLEN];
	char text_embedded_weight_path[MAX_PATH_STRLEN];
	char text[MAX_TEXT_STRLEN];
	char images_path[MAX_PATH_STRLEN];
	char save_path[MAX_PATH_STRLEN];
	char result_json_path[MAX_PATH_STRLEN];
	char work_dir[MAX_PATH_STRLEN];

	uint32_t nvp_affinity;
	uint8_t empty_embedded_weight;
	int top_k;
	int paddingcrop;
	int empty_work_dir;
	uint32_t batch_num;
	int log_level;
} clip_params_t;

typedef struct clip_ctx_s {
	int sig_flag;
	int top_k;
	char vocab_path[MAX_PATH_STRLEN];
	char save_path[MAX_PATH_STRLEN];
	char result_json_path[MAX_PATH_STRLEN];
	char **text;
	char **images;
	int images_count;
	uint32_t batch_num;
	int paddingcrop;

	ea_clip_image_enc_t *clip_image;
	ea_clip_port_t *clip_image_in;
	ea_clip_port_t *clip_image_out;
	ea_clip_text_enc_t *clip_text;
	ea_clip_port_t *clip_text_in;
	ea_clip_port_t *clip_text_out;
	clip_tokenizer_t clip_tokenizer;
	confidence_levels_t *confidence_levels;
} clip_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static clip_ctx_t clip_ctx;
static std::unique_ptr<Tokenizer> hf_tokenizer = NULL;

enum {
	OPTION_IMAGE_MODEL_PATH = 0,
	OPTION_TEXT_MODEL_PATH,
	OPTION_TEXT_EMBEDDED_WEIGHT_PATH,
};

static struct option long_options[] = {
	{"img_enc_model", HAS_ARG, 0, OPTION_IMAGE_MODEL_PATH},
	{"text_enc_model", HAS_ARG, 0, OPTION_TEXT_MODEL_PATH},
	{"vocab_path", HAS_ARG, 0, 'v'},
	{"text_embedded_weight_path", HAS_ARG, 0, OPTION_TEXT_EMBEDDED_WEIGHT_PATH},
	{"text", HAS_ARG, 0, 't'},
	{"image_list", HAS_ARG, 0, 'i'},
	{"save_result", HAS_ARG, 0, 's'},
	{"result_json", HAS_ARG, 0, 'j'},
	{"work_dir", HAS_ARG, 0, 'w'},
	{"top_k", HAS_ARG, 0, 'k'},
	{"batch_num", HAS_ARG, 0, 'b'},
	{"nvp_affinity", HAS_ARG, 0, 'n'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"paddingcrop", NO_ARG, 0, 'p'},
	{0, 0, 0, 0}
};

static const char *short_options = "v:t:i:s:j:w:k:b:n:l:p";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\tSpecify the path of clip image encoder model."},
	{"", "\tSpecify the path of clip text encoder model."},
	{"", "\t\tSpecify the path of clip vocab."},
	{"", "Specify the path of clip text content embedded weight"},
	{"", "\t\tSpecify the text content for input."},
	{"", "\t\tSpecify the path of image list, it is txt file. It can be a image name or an absolute path, and if it is an absolute path, '-w' is not required."},
	{"", "\tSpecify the path to save image retrieval results, which is a TXT text. The default path is located in /tmp/."},
	{"", "\tSpecify the path to save image retrieval results as JSON for Web integration."},
	{"", "\t\tSpecify the base path of image files. The default path is empty."},
	{"", "\t\tSpecify the top_k value of image retrieval. The default value is 1, it cannot be greater than the number of given images."},
	{"", "\t\tSpecify the batch_num value for images forward. The default value is 1."},
	{"", "\tSpecify NVP affinity for multi-core CVflow platform. Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... Default automatic allocation."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\tSpecify the image cropping method, either center point cropping or adding padding. By default, crop to equal width and height."},
};

static void usage(void)
{
	printf("\ntest_clip_image_retrieval usage:\n");
	printf("\tThis is a text search image APP based on CLIP, which can search multiple images through a single text "
			"and obtain the desired results for users.\n\n");
	printf("\timg_enc_model: The image encoder model which is used to extract image feature.\n"
				"\ttext_enc_model:  The text encoder model which is used to extract text feature.\n"
				"\ttokenizer.json: A vocabulary that contains the root words of CLIP text encoding.\n"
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
			"test_clip_image_retrieval --img_enc_model clip_image_encoder.bin --text_enc_model clip_text_encoder.bin "
			"-v tokenizer.json -i ./image/image_paths.txt -k 4 -w /sdcard/mmcblk1p1/clip/dra_img -b 10 -t \"a photo of dog\" \n"
			"\tcat image_paths.txt (The image list file must be a Linux text file with one image path placed on each line.)\n"
			"\t\\tmp\\xxx1.jpg\n\t\\tmp\\xxx2.jpg\n\t\\tmp\\xxx3.jpg\n\t...\n");
}

static int parse_param(int argc, char **argv, clip_params_t *params)
{
	int rval = 0;
	int ch = 0;
	int option_index = 0;
	int value = 0;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
			case OPTION_IMAGE_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of clip_image_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->image_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TEXT_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of clip_text_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TEXT_EMBEDDED_WEIGHT_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of clip text embedded weight path is empty\n");
					rval = -1;
					break;
				}
				params->empty_embedded_weight = 1;
				snprintf(params->text_embedded_weight_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 't':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The text content is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'v':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of clip vocab.txt is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->vocab_path, MAX_PATH_STRLEN, "%s", optarg);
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
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of images is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->images_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 's':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of image retrieval result file is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->save_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'j':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of image retrieval JSON result file is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->result_json_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'k':
				value = atoi(optarg);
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
			case 'p':
				params->paddingcrop = 1;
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

static int images_file_init(clip_ctx_t *clip_ctx, clip_params_t *params)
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
        			clip_ctx->images_count++;
				} else {
					strcpy(combined_path, params->work_dir);
					strcat(combined_path, "/");
					strcat(combined_path, buffer);
					if ((is_file(combined_path)) < 0) {
						EA_LOG_ERROR("The image path: <%s> does not exist and will be filtered.\n", combined_path);
						continue;
					}
					clip_ctx->images_count++;
					memset(combined_path, 0, MAX_PATH_STRLEN);
				}

			}
  		}

		clip_ctx->images = (char **)malloc(clip_ctx->images_count * sizeof(char *));
		EA_R_ASSERT(clip_ctx->images != NULL);
		clip_ctx->confidence_levels = (confidence_levels_t *)malloc((clip_ctx->images_count) * sizeof(confidence_levels_t));
		EA_R_ASSERT(clip_ctx->confidence_levels != NULL);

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
					clip_ctx->images[index] = strdup(buffer);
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
					clip_ctx->images[index] = strdup(combined_path);
					index++;
					EA_LOG_DEBUG("work_dir is not empty, combined image[%d] path is: %s\n", index, combined_path);
					memset(combined_path, 0, MAX_PATH_STRLEN);
				}
			}
		}
		fclose(file);

		EA_LOG_DEBUG("total images numbers: %d\n", clip_ctx->images_count);
		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			for (int i = 0; i < clip_ctx->images_count; i++) {
				printf("prompt: %s", clip_ctx->images[i]);
			}
		}
	} while (0);

	return rval;
}

static void images_file_deinit(clip_ctx_t *clip_ctx)
{
	int i = 0;

	if (clip_ctx->images) {
		for (i = 0; i < clip_ctx->images_count; i++) {
			if (clip_ctx->images[i]) {
				free(clip_ctx->images[i]);
				clip_ctx->images[i] = NULL;
			}
		}
		free(clip_ctx->images);
		clip_ctx->images = NULL;
	}

	if (clip_ctx->confidence_levels) {
		free(clip_ctx->confidence_levels);
		clip_ctx->confidence_levels = NULL;
	}
}

static int init_param(int argc, char **argv, clip_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(clip_params_t));
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->top_k = 1;
	params->batch_num = 1;
	params->empty_work_dir = 1;
	params->paddingcrop = 0;
	params->nvp_affinity = 0;
	snprintf(params->save_path, MAX_PATH_STRLEN, "%s", PARH_BASE);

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
		EA_LOG_NOTICE("\tThe path of clip_image_encoder model: %s\n", params->image_model_path);
		EA_LOG_NOTICE("\tThe path of clip_text_encoder model: %s\n", params->text_model_path);
		if (params->empty_embedded_weight) {
			EA_LOG_NOTICE("\tThe path of clip text embedded weight : %s\n", params->text_embedded_weight_path);
		}
		EA_LOG_NOTICE("\tThe path of the text: %s\n", params->text);
		EA_LOG_NOTICE("\tThe path of the vocab: %s\n", params->vocab_path);
		EA_LOG_NOTICE("\tThe path of the images: %s\n", params->images_path);
		EA_LOG_NOTICE("\tThe path of the image retrieval result file: %s\n", params->save_path);
		if (strlen(params->result_json_path) > 0) {
			EA_LOG_NOTICE("\tThe path of the image retrieval JSON result file: %s\n", params->result_json_path);
		}
		EA_LOG_NOTICE("\tThe absolute base path of the images: %s\n", params->work_dir);
		EA_LOG_NOTICE("\tThe top_k value of clip: %d\n", params->top_k);
		EA_LOG_NOTICE("\tThe batch_num value of clip: %d\n", params->batch_num);
		EA_LOG_NOTICE("\tThe nvp_affinity bitmap of clip: %d\n", params->nvp_affinity);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
	} while (0);

	return rval;
}

static int cv_env_init(clip_ctx_t *clip_ctx, clip_params_t *params)
{
	int rval = 0;
	int features = 0;

	do {
		(void)clip_ctx;
		(void)params;

		features = EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_NNCTRL;

		EA_R_OK(ea_env_open(features));
		ea_utils_env_callbacks_register();
	} while (0);

	return rval;
}

static void clip_env_deinit(clip_ctx_t *clip_ctx)
{
	(void)clip_ctx;
	ea_env_close();
}

static int clip_init(clip_ctx_t *clip_ctx, clip_params_t *params)
{
	int rval = 0;
	ea_clip_image_params_t clip_image_params;
	ea_clip_text_params_t clip_text_params;

	do {
		EA_R_ASSERT(clip_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		EA_R_OK(cv_env_init(clip_ctx, params));

		clip_ctx->top_k = params->top_k;
		clip_ctx->batch_num = params->batch_num;
		clip_ctx->paddingcrop = params->paddingcrop;
		snprintf(clip_ctx->vocab_path, MAX_PATH_STRLEN, "%s", params->vocab_path);
		snprintf(clip_ctx->save_path, MAX_PATH_STRLEN, "%s", params->save_path);
		snprintf(clip_ctx->result_json_path, MAX_PATH_STRLEN, "%s", params->result_json_path);
		clip_ctx->text = (char **)malloc(sizeof(char*));
		clip_ctx->text[0] = strdup(params->text);

		EA_R_OK(images_file_init(clip_ctx, params));

		if ((clip_ctx->top_k) > (clip_ctx->images_count)) {
			EA_LOG_ERROR("The top_k: %d should be less than or equal to the number of images: %d.\n", clip_ctx->top_k, clip_ctx->images_count);
			rval = -1;
			break;
		}

		memset(&clip_image_params, 0, sizeof(ea_clip_image_params_t));
		clip_image_params.log_level = params->log_level;
		clip_image_params.model_path = params->image_model_path;
		clip_image_params.max_batch_num = params->batch_num;
		clip_image_params.nvp_affinity = params->nvp_affinity;
		clip_image_params.disable_output_fp16_2_fp32 = 0;

		clip_ctx->clip_image = ea_clip_image_enc_init(&clip_image_params);
		EA_R_ASSERT(clip_ctx->clip_image != NULL);
		//CLIP image input info
		clip_ctx->clip_image_in = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(clip_ctx->clip_image_in != NULL);
		memset(clip_ctx->clip_image_in, 0, sizeof(ea_clip_port_t));
		snprintf(clip_ctx->clip_image_in->port_name, 128, "%s", clip_ctx->clip_image->in_info->name);
		clip_ctx->clip_image_in->port = ea_tensor_new(clip_ctx->clip_image->in_info->dtype,
								clip_ctx->clip_image->in_info->shape,
								clip_ctx->clip_image->in_info->pitch);
		EA_R_ASSERT(clip_ctx->clip_image_in->port != NULL);
		//CLIP image output info
		clip_ctx->clip_image_out = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(clip_ctx->clip_image_out != NULL);
		memset(clip_ctx->clip_image_out, 0, sizeof(ea_clip_port_t));
		snprintf(clip_ctx->clip_image_out->port_name, 128, "%s", clip_ctx->clip_image->out_info->name);
		clip_ctx->clip_image_out->port = ea_tensor_new(clip_ctx->clip_image->out_info->dtype,
								clip_ctx->clip_image->out_info->shape,
								clip_ctx->clip_image->out_info->pitch);
		EA_R_ASSERT(clip_ctx->clip_image_out->port != NULL);

		memset(&clip_text_params, 0, sizeof(ea_clip_text_params_t));
		clip_text_params.log_level = params->log_level;
		clip_text_params.model_path = params->text_model_path;
		clip_text_params.token_embedded_weight_path = params->text_embedded_weight_path;
		clip_text_params.disable_output_fp16_2_fp32 = 0;
		clip_text_params.max_batch_num = 1;

		clip_ctx->clip_text = ea_clip_text_enc_init(&clip_text_params);
		EA_R_ASSERT(clip_ctx->clip_text != NULL);
		//CLIP text input info
		clip_ctx->clip_text_in = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(clip_ctx->clip_text_in != NULL);
		memset(clip_ctx->clip_text_in, 0, sizeof(ea_clip_port_t));
		snprintf(clip_ctx->clip_text_in->port_name, 128, "%s", clip_ctx->clip_text->in_info->name);
		clip_ctx->clip_text_in->port = ea_tensor_new(clip_ctx->clip_text->in_info->dtype,
								clip_ctx->clip_text->in_info->shape,
								clip_ctx->clip_text->in_info->pitch);
		EA_R_ASSERT(clip_ctx->clip_text_in->port != NULL);
		ea_tensor_set_data_format(clip_ctx->clip_text_in->port, &clip_ctx->clip_text->in_info->data_format);
		//CLIP text output info
		clip_ctx->clip_text_out = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(clip_ctx->clip_text_out != NULL);
		memset(clip_ctx->clip_text_out, 0, sizeof(ea_clip_port_t));
		snprintf(clip_ctx->clip_text_out->port_name, 128, "%s", clip_ctx->clip_text->out_info->name);
		clip_ctx->clip_text_out->port = ea_tensor_new(clip_ctx->clip_text->out_info->dtype,
								clip_ctx->clip_text->out_info->shape,
								clip_ctx->clip_text->out_info->pitch);
		EA_R_ASSERT(clip_ctx->clip_text_out->port != NULL);

		hf_tokenizer = init_clip_tokenizer(params->vocab_path);
		EA_R_ASSERT(hf_tokenizer != NULL);
	} while (0);

	if (rval < 0) {
		if (clip_ctx->clip_image_in != NULL) {
			if (clip_ctx->clip_image_in->port != NULL) {
				ea_tensor_free(clip_ctx->clip_image_in->port);
				clip_ctx->clip_image_in->port = NULL;
			}
			free(clip_ctx->clip_image_in);
			clip_ctx->clip_image_in = NULL;
		}
		if (clip_ctx->clip_image_out != NULL) {
			if (clip_ctx->clip_image_out->port != NULL) {
				ea_tensor_free(clip_ctx->clip_image_out->port);
				clip_ctx->clip_image_out->port = NULL;
			}
			free(clip_ctx->clip_image_out);
			clip_ctx->clip_image_out = NULL;
		}
		if (clip_ctx->clip_text_in != NULL) {
			if (clip_ctx->clip_text_in->port != NULL) {
				ea_tensor_free(clip_ctx->clip_text_in->port);
				clip_ctx->clip_text_in->port = NULL;
			}
			free(clip_ctx->clip_text_in);
			clip_ctx->clip_text_in = NULL;
		}
		if (clip_ctx->clip_text_out != NULL) {
			if (clip_ctx->clip_text_out->port != NULL) {
				ea_tensor_free(clip_ctx->clip_text_out->port);
				clip_ctx->clip_text_out->port = NULL;
			}
			free(clip_ctx->clip_text_out);
			clip_ctx->clip_text_out = NULL;
		}
		if (clip_ctx->text != NULL) {
			if (clip_ctx->text[0] != NULL) {
				free(clip_ctx->text[0]);
				clip_ctx->text[0] = NULL;
			}
			free(clip_ctx->text);
			clip_ctx->text = NULL;
		}
	}

	return rval;
}

static void write_json_string(FILE *fp, const char *value)
{
	const unsigned char *ptr = (const unsigned char *)(value != NULL ? value : "");

	fputc('"', fp);
	while (*ptr != '\0') {
		switch (*ptr) {
		case '\\':
			fputs("\\\\", fp);
			break;
		case '"':
			fputs("\\\"", fp);
			break;
		case '\n':
			fputs("\\n", fp);
			break;
		case '\r':
			fputs("\\r", fp);
			break;
		case '\t':
			fputs("\\t", fp);
			break;
		default:
			fputc(*ptr, fp);
			break;
		}
		++ptr;
	}
	fputc('"', fp);
}

static int write_result_json(const clip_ctx_t *clip_ctx)
{
	FILE *fp = NULL;

	if (clip_ctx == NULL || strlen(clip_ctx->result_json_path) == 0) {
		return 0;
	}

	fp = fopen(clip_ctx->result_json_path, "w");
	if(fp == NULL) {
		EA_LOG_ERROR("Failed to open JSON result file: %s\n", clip_ctx->result_json_path);
		return -1;
	}

	fprintf(fp, "{\n");
	fprintf(fp, "  \"type\": \"image_retrieval\",\n");
	fprintf(fp, "  \"query_text\": ");
	write_json_string(fp, clip_ctx->text[0]);
	fprintf(fp, ",\n");
	fprintf(fp, "  \"top_k\": %d,\n", clip_ctx->top_k);
	fprintf(fp, "  \"items\": [\n");
	for (int i = 0; i < clip_ctx->top_k; ++i) {
		fprintf(fp, "    {\n");
		fprintf(fp, "      \"rank\": %d,\n", i + 1);
		fprintf(fp, "      \"image_path\": ");
		write_json_string(fp, clip_ctx->confidence_levels[i].image_info);
		fprintf(fp, ",\n");
		fprintf(fp, "      \"score_raw\": %.8f,\n", clip_ctx->confidence_levels[i].score);
		fprintf(fp, "      \"probability\": %.8f,\n", clip_ctx->confidence_levels[i].logits);
		fprintf(fp, "      \"probability_percent\": %.4f\n", clip_ctx->confidence_levels[i].logits * 100.0f);
		fprintf(fp, "    }%s\n", (i + 1 == clip_ctx->top_k) ? "" : ",");
	}
	fprintf(fp, "  ]\n");
	fprintf(fp, "}\n");

	fclose(fp);
	return 0;
}

static void clip_deinit(clip_ctx_t *clip_ctx)
{
	if (clip_ctx) {
		if (clip_ctx->clip_image_in != NULL) {
			if (clip_ctx->clip_image_in->port != NULL) {
				ea_tensor_free(clip_ctx->clip_image_in->port);
				clip_ctx->clip_image_in->port = NULL;
			}
			free(clip_ctx->clip_image_in);
			clip_ctx->clip_image_in = NULL;
		}
		if (clip_ctx->clip_image_out != NULL) {
			if (clip_ctx->clip_image_out->port != NULL) {
				ea_tensor_free(clip_ctx->clip_image_out->port);
				clip_ctx->clip_image_out->port = NULL;
			}
			free(clip_ctx->clip_image_out);
			clip_ctx->clip_image_out = NULL;
		}
		if (clip_ctx->clip_text_in != NULL) {
			if (clip_ctx->clip_text_in->port != NULL) {
				ea_tensor_free(clip_ctx->clip_text_in->port);
				clip_ctx->clip_text_in->port = NULL;
			}
			free(clip_ctx->clip_text_in);
			clip_ctx->clip_text_in = NULL;
		}
		if (clip_ctx->clip_text_out != NULL) {
			if (clip_ctx->clip_text_out->port != NULL) {
				ea_tensor_free(clip_ctx->clip_text_out->port);
				clip_ctx->clip_text_out->port = NULL;
			}
			free(clip_ctx->clip_text_out);
			clip_ctx->clip_text_out = NULL;
		}
		if (clip_ctx->text != NULL) {
			if (clip_ctx->text[0] != NULL) {
				free(clip_ctx->text[0]);
				clip_ctx->text[0] = NULL;
			}
			free(clip_ctx->text);
			clip_ctx->text = NULL;
		}
		ea_clip_image_enc_deinit(clip_ctx->clip_image);
		ea_clip_text_enc_deinit(clip_ctx->clip_text);
		clip_env_deinit(clip_ctx);
		images_file_deinit(clip_ctx);
	}
	EA_LOG_NOTICE("clip_deinit\n");
}

static int clip_image_crop_process(char *image_path, ea_tensor_t *dst)
{
	int rval = 0;
	int crop_size = 0;
	int height = 0;
	int width = 0;
	ea_roi_t roi;
	ea_tensor_t *tmp_image_tensor = NULL;
	ea_tensor_t *tmp_tensor = NULL;
	const size_t *shape = NULL;
	size_t tmp_shape[4] = {0};

	do {
		EA_R_ASSERT(image_path != NULL);
		EA_R_ASSERT(dst != NULL);

		tmp_image_tensor = ea_tensor_new_from_image(image_path);
		EA_R_ASSERT(tmp_image_tensor != NULL);
		height = ea_tensor_shape(tmp_image_tensor)[EA_H];
		width = ea_tensor_shape(tmp_image_tensor)[EA_W];
		memset(&roi, 0, sizeof(ea_roi_t));

		crop_size = (width < height) ? width : height;
		roi.h = crop_size;
		roi.w = crop_size;
		roi.x = (width - crop_size) / 2;
    	roi.y = (height - crop_size) / 2;
		EA_LOG_DEBUG("Crop size: x: %d y: %d w: %d h: %d\n", roi.x, roi.y, roi.w, roi.h);

		EA_R_ASSERT(tmp_image_tensor != NULL);
		shape = ea_tensor_shape(tmp_image_tensor);
		EA_R_ASSERT(shape != NULL);
		tmp_shape[EA_N] = shape[EA_N];
		tmp_shape[EA_C] = shape[EA_C];
		tmp_shape[EA_H] = roi.h;
		tmp_shape[EA_W] = roi.w;
		tmp_tensor = ea_tensor_new(ea_tensor_dtype(tmp_image_tensor), tmp_shape, 0);
		EA_R_ASSERT(tmp_tensor != NULL);
		EA_R_OK(ea_crop_resize(&tmp_image_tensor, 1, &tmp_tensor, 1, &roi, EA_TENSOR_COLOR_MODE_BGR, EA_VP));

		EA_R_OK(ea_cvt_color_resize(tmp_tensor, dst, EA_COLOR_BGR2RGB, EA_VP));
		if (tmp_image_tensor != NULL) {
			ea_tensor_free(tmp_image_tensor);
			tmp_image_tensor = NULL;
		}
		if (tmp_tensor != NULL) {
			ea_tensor_free(tmp_tensor);
			tmp_tensor = NULL;
		}
	} while (0);

	if (rval < 0) {
		if (tmp_image_tensor != NULL) {
			ea_tensor_free(tmp_image_tensor);
			tmp_image_tensor = NULL;
		}
		if (tmp_tensor != NULL) {
			ea_tensor_free(tmp_tensor);
			tmp_tensor = NULL;
		}
	}

	return rval;
}

static int clip_image_padding_process(char *image_path, ea_tensor_t *dst)
{
	int rval = EA_SUCCESS;
	int original_width = 0, original_height = 0;
	int new_width = 0, new_height = 0;
	ea_tensor_t *padded_tensor = NULL;
	size_t shape[4] = {0};
	uint8_t *padded_data = NULL;

	do {
		EA_R_ASSERT(image_path != NULL);
		EA_R_ASSERT(dst != NULL);

		std::string f_name(image_path);
		cv::Mat input_img = cv::imread(f_name);
		if (input_img.empty()) {
			EA_LOG_ERROR("Error loading image!\n");
			rval = -1;
			break;
		}

		original_width = input_img.cols;
		original_height = input_img.rows;

		new_width = std::max(original_width, original_height);
		new_height = new_width;

		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = new_height;
		shape[EA_W] = new_width;
		padded_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(padded_tensor);
		padded_data = (uint8_t *)ea_tensor_data(padded_tensor);
		EA_R_ASSERT(padded_data);
		int pitch = (int)ea_tensor_pitch(padded_tensor);

		cv::Mat padded_image;
		cv::copyMakeBorder(input_img, padded_image,
				(int)((new_height - original_height) / 2), (int)((new_height - original_height + 1) / 2),
				0, pitch - original_width,
				cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));

		uint8_t *data_ptr = padded_data;
		std::vector<cv::Mat> channel_data;
		cv::split(padded_image, channel_data);
		int channel_data_size = padded_image.rows * padded_image.cols;
		memcpy(data_ptr, channel_data[0].data, channel_data_size);
		data_ptr += channel_data_size;
		memcpy(data_ptr, channel_data[1].data, channel_data_size);
		data_ptr += channel_data_size;
		memcpy(data_ptr, channel_data[2].data, channel_data_size);

		EA_R_OK(ea_cvt_color_resize(padded_tensor, dst, EA_COLOR_BGR2RGB, EA_VP));

		if (padded_tensor != NULL) {
			ea_tensor_free(padded_tensor);
			padded_tensor = NULL;
		}
	} while (0);

	if (rval < 0) {
		if (padded_tensor != NULL) {
			ea_tensor_free(padded_tensor);
			padded_tensor = NULL;
		}
	}

	return rval;
}

static int clip_run_loop(clip_ctx_t *clip_ctx)
{
	int rval = EA_SUCCESS;
	int i = 0, j = 0, k = 0;
	int unpro_image_num = 0;
	uint32_t batch_index = 0;
	ea_clip_image_enc_t *clip_image_net = clip_ctx->clip_image;
	ea_clip_text_enc_t *clip_text_net = clip_ctx->clip_text;
	uint16_t *tokens_data = NULL;
	ea_tensor_t *tmp_batch_tensor = NULL;
	float text_scores[clip_ctx->images_count];
	ea_postproc_tensor_t data1;
	ea_postproc_tensor_t data2;
	ea_postproc_tensor_t logits;
	char cls[16] = "<|startoftext|>";
	char seq[14] = "<|endoftext|>";

	do {
		EA_R_ASSERT(clip_ctx != NULL);
		for (int m = 0; m < 4; m++) {
			logits.shape[m] = 1;
		}
		logits.pitch = 0;
		logits.data_format = EA_P_F32;
		logits.p_buffer = (float *)malloc(logits.shape[2] * logits.shape[3] * sizeof(float));

		tokens_data = (uint16_t *)ea_tensor_data(clip_ctx->clip_text_in->port);
		EA_R_ASSERT(tokens_data != NULL);
		clip_ctx->clip_tokenizer.enable_adaptive_truncation = 1;
		clip_ctx->clip_tokenizer.in_token_maxlen = clip_ctx->clip_text->in_info->shape[EA_W];
		clip_ctx->clip_tokenizer.token_cls = cls;
		clip_ctx->clip_tokenizer.token_sep = seq;
		clip_ctx->clip_tokenizer.pitch = clip_ctx->clip_text->in_info->pitch;
		clip_ctx->clip_tokenizer.batch = 1;
		EA_R_OK(encode_clip_tokenizer(hf_tokenizer, &clip_ctx->clip_tokenizer, (const char **)clip_ctx->text, tokens_data));
		EA_R_OK(ea_clip_text_enc_inf(clip_text_net, clip_ctx->clip_text_in, clip_ctx->clip_text_out, 1));
		EA_LOG_NOTICE("clip text encoder VP times: %lu us\n", clip_text_net->inf_vp_time);

		for (int m = 0; m < 4; m++) {
			data1.shape[m] = ea_tensor_shape(clip_ctx->clip_text_out->port)[m];
		}
		data1.p_buffer = (uint8_t *)ea_tensor_data(clip_ctx->clip_text_out->port);
		data1.data_format = EA_P_F32;
		data1.pitch = ea_tensor_pitch(clip_ctx->clip_text_out->port);

		EA_R_OK(ea_normalization_by_norm(&data1, &data1, EA_P_NORM_L2));

		unpro_image_num = clip_ctx->images_count;
		for (i = 0; i < clip_ctx->images_count; i++) {
			tmp_batch_tensor = ea_tensor_new_from_other_sub(clip_ctx->clip_image_in->port, batch_index, batch_index+1);
			if (clip_ctx->paddingcrop) {
				EA_R_OK(clip_image_padding_process(clip_ctx->images[i], tmp_batch_tensor));
			} else {
				EA_R_OK(clip_image_crop_process(clip_ctx->images[i], tmp_batch_tensor));
			}

			if (tmp_batch_tensor != NULL) {
				ea_tensor_free(tmp_batch_tensor);
				tmp_batch_tensor = NULL;
			}

			batch_index++;
			unpro_image_num--;
			if ((batch_index == clip_ctx->batch_num) || (unpro_image_num == 0)) {
				EA_R_OK(ea_clip_image_enc_inf(clip_image_net, clip_ctx->clip_image_in, clip_ctx->clip_image_out, batch_index));
				EA_LOG_NOTICE("clip image encoder VP times: %lu us\n", clip_image_net->inf_vp_time);
			}
			if ((batch_index < clip_ctx->batch_num) && (unpro_image_num != 0)) {
				continue;
			}

			for (k = 0; k < (int)batch_index; k++) {
				tmp_batch_tensor = ea_tensor_new_from_other_sub(clip_ctx->clip_image_out->port, k, k+1);
				EA_R_ASSERT(tmp_batch_tensor != NULL);

				for (int m = 0; m < 4; m++) {
					data2.shape[m] = ea_tensor_shape(tmp_batch_tensor)[m];
				}
				data2.p_buffer = (uint8_t *)ea_tensor_data(tmp_batch_tensor);
				data2.data_format = EA_P_F32;
				data2.pitch = ea_tensor_pitch(tmp_batch_tensor);
				EA_R_OK(ea_normalization_by_norm(&data2, &data2, EA_P_NORM_L2));

				EA_R_OK(ea_matmul(&data1, &data2, &logits, 100.0f, 0, 1));

				memset(&clip_ctx->confidence_levels[j], 0, sizeof(confidence_levels_t));
				text_scores[j] = ((float *)logits.p_buffer)[0];
				snprintf(clip_ctx->confidence_levels[j].image_info, MAX_PATH_STRLEN, "%s", clip_ctx->images[j]);
				j++;
				if (tmp_batch_tensor != NULL) {
					ea_tensor_free(tmp_batch_tensor);
					tmp_batch_tensor = NULL;
				}

				if (clip_ctx->sig_flag == 1) {
					break;
				}
			}
			EA_R_BREAK();
			batch_index = 0;

			if (clip_ctx->sig_flag == 1) {
				break;
			}
		}
		EA_R_BREAK();
		if (logits.p_buffer != NULL) {
			free(logits.p_buffer);
			logits.p_buffer = NULL;
		}

		if (clip_ctx->sig_flag == 1) {
			break;
		}

		for (i = 0; i < clip_ctx->images_count; ++i) {
			clip_ctx->confidence_levels[i].score = text_scores[i];
		}

		EA_R_OK(ea_softmax(text_scores, clip_ctx->images_count, text_scores));

		for (i = 0; i < clip_ctx->images_count; ++i) {
			clip_ctx->confidence_levels[i].logits = text_scores[i];
		}

		for (i = 0; i < clip_ctx->images_count; ++i) {
			for (j = 0; j < clip_ctx->images_count - i - 1; ++j) {
				if (clip_ctx->confidence_levels[j].logits < clip_ctx->confidence_levels[j + 1].logits) {
					confidence_levels_t temp = clip_ctx->confidence_levels[j];
					clip_ctx->confidence_levels[j] = clip_ctx->confidence_levels[j + 1];
					clip_ctx->confidence_levels[j + 1] = temp;
				}
			}
		}

		if (clip_ctx->top_k > clip_ctx->images_count) {
			EA_LOG_ERROR("The top_k: %d should be less than or equal to the number of images: %d.\n", clip_ctx->top_k, clip_ctx->images_count);
			rval = -1;
			break;
		}

		FILE *fp = fopen(clip_ctx->save_path, "w");
		EA_R_ASSERT(fp != NULL);
		EA_R_OK(write_result_json(clip_ctx));
		printf("\n\n\t==============================result==============================\n");
		printf("\tThe image matched to text < %s > includes: \n", clip_ctx->text[0]);
		for (i = 0; i < clip_ctx->top_k; ++i) {
			printf("\t\t[<%s>: (score: %3.2f), (logits: %3.2f%%)]\n", clip_ctx->confidence_levels[i].image_info, clip_ctx->confidence_levels[i].score, clip_ctx->confidence_levels[i].logits*100);
			fprintf(fp, "%s\n", clip_ctx->confidence_levels[i].image_info);
		}
		printf("\n\tThe image path for text retrieval is saved in < %s >.\n", clip_ctx->save_path);
		printf("\n\tImage retrieval completed.\n");
		printf("\t==================================================================\n\n");
		fclose(fp);
	} while (0);

	if (rval < 0) {
		if (tmp_batch_tensor != NULL) {
			ea_tensor_free(tmp_batch_tensor);
			tmp_batch_tensor = NULL;
		}
		if (logits.p_buffer != NULL) {
			free(logits.p_buffer);
			logits.p_buffer = NULL;
		}
	}

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	clip_ctx.sig_flag = 1;
}

int main (int argc, char **argv)
{
	int rval = EA_SUCCESS;
	clip_params_t params;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&clip_ctx, 0, sizeof(clip_ctx_t));

	do {
		EA_R_OK(init_param(argc, argv, &params));
		EA_R_OK(clip_init(&clip_ctx, &params));
		EA_R_OK(clip_run_loop(&clip_ctx));
	} while (0);

	clip_deinit(&clip_ctx);

	return rval;
}
