/*******************************************************************************
 * test_clipseg.cpp
 *
 * History:
 *  2024/10/24  - [Ying-Jie Xue] created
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
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <getopt.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <opencv2/opencv.hpp>

#include <eazyai.h>
#include <eazyai_inf.h>
#include "clipseg_tokenizer.hpp"

#define MAX_TEXT_NUM         (10)
#define MAX_PATH_STRLEN      (256)
#define MAX_TEXT_STRLEN      (1024)
#define MAX_COLOR_NUM        (256)
#define USED_COLOR_NUM       (256)

#define NO_ARG 0
#define HAS_ARG 1

enum {
	DRAW_MODE_VOUT = 0,
	DRAW_MODE_STREAM,
	DRAW_MODE_FILE,
};

typedef struct clipseg_params_s {
	char image_model_path[MAX_PATH_STRLEN];
	char text_model_path[MAX_PATH_STRLEN];
	char dec_model_path[MAX_PATH_STRLEN];
	char vocab_path[MAX_PATH_STRLEN];
	char text_embedded_weight_path[MAX_PATH_STRLEN];
	char text[MAX_TEXT_STRLEN];
	char images_path[MAX_PATH_STRLEN];
	char output_dir[MAX_PATH_STRLEN];

	int mode;
	int enable_crop;
	int draw_mode;
	int stream_id;
	int canvas_id;
	int log_level;
} clipseg_params_t;

typedef struct clipseg_ctx_s {
	int sig_flag;
	char **text;
	int mode;
	int draw_mode;
	int token_count;
	int height;
	int width;
	int enable_crop;

	ea_roi_t roi;
	ea_clipseg_image_enc_t *clipseg_image;
	ea_clipseg_port_t *clipseg_image_in;
	ea_clipseg_port_t *clipseg_image_out;
	ea_clip_text_enc_t *clipseg_text;
	ea_clip_port_t *clipseg_text_in;
	ea_clip_port_t *clipseg_text_out;
	ea_clipseg_decoder_t *clipseg_decoder;
	ea_clipseg_port_t *clipseg_dec_in;
	ea_clipseg_port_t *clipseg_dec_out;
	clipseg_tokenizer_t clipseg_tokenizer;
	ea_img_resource_t *img_resource;
	ea_display_t *display;
} clipseg_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static clipseg_ctx_t clipseg_ctx;
static std::unique_ptr<Tokenizer> hf_tokenizer = NULL;

enum {
	OPTION_IMAGE_MODEL_PATH = 0,
	OPTION_TEXT_MODEL_PATH,
	OPTION_DECODER_MODEL_PATH,
	OPTION_TEXT_EMBEDDED_WEIGHT_PATH,
};

static struct option long_options[] = {
	{"img_enc_model", HAS_ARG, 0, OPTION_IMAGE_MODEL_PATH},
	{"text_enc_model", HAS_ARG, 0, OPTION_TEXT_MODEL_PATH},
	{"decoder_model", HAS_ARG, 0, OPTION_DECODER_MODEL_PATH},
	{"text_embedded_weight_path", HAS_ARG, 0, OPTION_TEXT_EMBEDDED_WEIGHT_PATH},
	{"vocab_path", HAS_ARG, 0, 'v'},
	{"text", HAS_ARG, 0, 't'},
	{"image_path", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"mode", HAS_ARG, 0, 'm'},
	{"draw_mode", HAS_ARG, 0, 'd'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"canvas_id", HAS_ARG, 0, 'c'},
	{"enable_crop", NO_ARG, 0, 'e'},
	{"log_level", HAS_ARG, 0, 'l'},
	{0, 0, 0, 0}
};

static const char *short_options = "v:t:i:o:m:d:s:c:el:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\tSpecify the path of clipseg image encoder model."},
	{"", "\tSpecify the path of clipseg text encoder model."},
	{"", "\tSpecify the path of clipseg decoder model."},
	{"", "Specify the path of clipseg text content embedded weight"},
	{"", "\t\tSpecify the path of clipseg vocab."},
	{"", "\t\tSpecify the text content for input."},
	{"", "\t\tSpecify the path of image files in file mode."},
	{"", "\t\tPath to contain output file in file mode."},
	{"", "\t\tRun mode: (0 = live), (1 = file). Default is live mode."},
	{"", "\t\tDraw mode: 0=Draw on VOUT, 1=Draw on Stream. Default is draw on Stream."},
	{"", "\t\tSet live overlay display stream id, [0~8]"},
	{"", "\t\tSet live input data source canvas id"},
	{"", "\tSpecify the image cropping, either center point cropping."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
};

static void usage(void)
{
	printf("\ntest_clipseg usage:\n");
	printf("\tThis is a zero-shot segmentation APP based on CLIPSeg\n\n");
	printf("\timg_enc_model: The image encoder model which is used to extract image feature.\n"
				"\ttext_enc_model: The text encoder model which is used to extract text feature.\n"
				"\tdecoder_model: The decoder model which is used to segment.\n"
				"\ttokenizer.json: A vocabulary that contains the root words of CLIPSeg text encoding.\n"
				"\ttoken_embedded_weight.bin: A weight file that contains weight values of CLIPSeg text encoding.\n\n");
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
			"test_clipseg --img_enc_model clipseg_image_encoder.bin --text_enc_model clipseg_text_encoder.bin "
			"--decoder_model clipseg_decoder.bin --text_embedded_weight_path token_embedded_weight.bin -v tokenizer.json -t \"a photo of dog\" \n"
			);
}

static int parse_param(int argc, char **argv, clipseg_params_t *params)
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
					printf("[Error] The path of clipseg_image_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->image_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TEXT_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of clipseg_text_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_DECODER_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of clipseg_decoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->dec_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TEXT_EMBEDDED_WEIGHT_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of clipseg text embedded weight path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text_embedded_weight_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'v':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of CLIPSeg vocab.txt is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->vocab_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 't':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The text content is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text, MAX_TEXT_STRLEN, "%s", optarg);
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
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of image match result file is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->output_dir, MAX_PATH_STRLEN, "%s", optarg);
				break;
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
				if (value < DRAW_MODE_VOUT || value > DRAW_MODE_FILE) {
					printf("[Error]The draw mode is wrong, %d, it should be 0 or 1.\n", value);
					rval = -1;
					break;
				}
				params->draw_mode = value;
				break;
			case 's':
				value = atoi(optarg);
				if (value > 8 || value < 0) {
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
					rval =  -1;
					break;
				}
				params->canvas_id = value;
				printf("Input canvas id = %d\n", params->canvas_id);
				break;
			case 'e':
				params->enable_crop = 1;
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

static int init_param(int argc, char **argv, clipseg_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(clipseg_params_t));
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->mode = 0;
	params->draw_mode = DRAW_MODE_STREAM;
	params->stream_id = 0;
	params->canvas_id = 1;
	params->enable_crop = 0;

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

		if (params->draw_mode != DRAW_MODE_VOUT && params->draw_mode != DRAW_MODE_STREAM) {
			if (strlen(params->images_path) == 0 || strlen(params->output_dir) == 0) {
				EA_LOG_ERROR("input_dir/output_dir should not be empty in file mode !\n");
				rval = -1;
				break;
			}
		}

		EA_LOG_NOTICE("live parameters:\n");
		EA_LOG_NOTICE("\tThe path of clipseg_image_encoder model: %s\n", params->image_model_path);
		EA_LOG_NOTICE("\tThe path of clipseg_text_encoder model: %s\n", params->text_model_path);
		EA_LOG_NOTICE("\tThe path of clipseg_decoder model: %s\n", params->dec_model_path);
		EA_LOG_NOTICE("\tThe path of clipseg text embedded weight : %s\n", params->text_embedded_weight_path);
		EA_LOG_NOTICE("\tThe path of the text: %s\n", params->text);
		EA_LOG_NOTICE("\tThe path of the vocab: %s\n", params->vocab_path);
		if (params->draw_mode != DRAW_MODE_VOUT && params->draw_mode != DRAW_MODE_STREAM) {
			EA_LOG_NOTICE("\tThe path of the images: %s\n", params->images_path);
			EA_LOG_NOTICE("\tThe path of the image detect result file: %s\n", params->output_dir);
		}
		EA_LOG_NOTICE("\tThe mode value of CLIPSeg: %d\n", params->mode);
		EA_LOG_NOTICE("\tDraw mode: %d (0=VOUT, 1=Stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tStream ID: %d \n", params->stream_id);
		EA_LOG_NOTICE("\tCanvas ID: %d \n", params->canvas_id);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
	} while (0);

	return rval;
}

static int init_clipseg_color_table(clipseg_ctx_t *clipseg_ctx, int color_num)
{
	int rval = EA_SUCCESS;
	ea_display_rgba_t colors_table[USED_COLOR_NUM];

	do {
		RVAL_ASSERT(colors_table != NULL);
		RVAL_ASSERT(color_num <= MAX_COLOR_NUM);

		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);

		/* class #0, Transparent */
		colors_table[0].r = 0;
		colors_table[0].g = 0;
		colors_table[0].b = 0;
		colors_table[0].a = 0;
		/* seg class 1, BLUE */
		colors_table[1].r = 0;
		colors_table[1].g = 0;
		colors_table[1].b = 255;
		colors_table[1].a = 143;
		/* seg class 2, GREEN */
		colors_table[2].r = 0;
		colors_table[2].g = 128;
		colors_table[2].b = 0;
		colors_table[2].a = 143;
		/* seg class 3, WHITE */
		colors_table[3].r = 255;
		colors_table[3].g = 255;
		colors_table[3].b = 255;
		colors_table[3].a = 143;
		/* seg class 4, YELLOW */
		colors_table[4].r = 255;
		colors_table[4].g = 255;
		colors_table[4].b = 0;
		colors_table[4].a = 143;
		/* seg class 5, FUCHSIA */
		colors_table[5].r = 255;
		colors_table[5].g = 0;
		colors_table[5].b = 255;
		colors_table[5].a = 143;
		/* seg class 6, AQUA */
		colors_table[6].r = 0;
		colors_table[6].g = 255;
		colors_table[6].b = 255;
		colors_table[6].a = 143;
		/* seg class 7, BLACK */
		colors_table[7].r = 0;
		colors_table[7].g = 0;
		colors_table[7].b = 0;
		colors_table[7].a = 143;
		/* seg class 8, GRAY */
		colors_table[8].r = 128;
		colors_table[8].g = 128;
		colors_table[8].b = 128;
		colors_table[8].a = 143;
		/* seg class 9, LIME */
		colors_table[9].r = 0;
		colors_table[9].g = 255;
		colors_table[9].b = 0;
		colors_table[9].a = 143;
		/* seg class 10, MAROON */
		colors_table[10].r = 128;
		colors_table[10].g = 0;
		colors_table[10].b = 0;
		colors_table[10].a = 143;
		/* crop box, RED */
		colors_table[255].r = 255;
		colors_table[255].g = 0;
		colors_table[255].b = 0;
		colors_table[255].a = 255;
		RVAL_OK(ea_display_set_256_colors_table(clipseg_ctx->display, colors_table, USED_COLOR_NUM));
	} while (0);

	return rval;
}

static int cv_env_init(clipseg_ctx_t *clipseg_ctx, clipseg_params_t *params)
{
	int rval = 0;
	int features = 0;
	int env_ret = 0;

	do {
		EA_R_ASSERT(clipseg_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		features = EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_NNCTRL;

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

		if (params->mode == 1) {
			ea_utils_env_callbacks_register();
		}

		if (params->mode == 0) {
			clipseg_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		} else {
			clipseg_ctx->img_resource = ea_img_resource_new(EA_JPEG_FOLDER, (void *)params->images_path);
		}
		EA_R_ASSERT(clipseg_ctx->img_resource != NULL);

		if (params->mode == 0) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				clipseg_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_256_COLORS, NULL);
			} else {
				clipseg_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_256_COLORS, NULL);
			}
		} else {
			clipseg_ctx->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_256_COLORS, (void *)params->output_dir);
		}
		EA_R_ASSERT(clipseg_ctx->display != NULL);

		RVAL_OK(init_clipseg_color_table(clipseg_ctx, USED_COLOR_NUM));
	} while (0);

	if (rval < 0) {
		if (clipseg_ctx->display) {
			ea_display_free(clipseg_ctx->display);
			clipseg_ctx->display = NULL;
		}

		if (clipseg_ctx->img_resource) {
			ea_img_resource_free(clipseg_ctx->img_resource);
			clipseg_ctx->img_resource = NULL;
		}

		if (env_ret == EA_SUCCESS) {
			ea_env_close();
		}
	}

	return rval;
}

static void cv_env_deinit(clipseg_ctx_t *clipseg_ctx)
{
	if (clipseg_ctx->display) {
		ea_display_free(clipseg_ctx->display);
		clipseg_ctx->display = NULL;
	}

	if (clipseg_ctx->img_resource) {
		ea_img_resource_free(clipseg_ctx->img_resource);
		clipseg_ctx->img_resource = NULL;
	}

	ea_env_close();
}

static int init_string_partition_by_semicolon(clipseg_ctx_t *clipseg_ctx, clipseg_params_t *params)
{
	int rval = EA_SUCCESS;
	size_t num_parts = 0;
	size_t count = 0;

	do {
		std::string sentence = std::string(params->text);
		std::stringstream ss(sentence);
		std::string part;

		while (std::getline(ss, part, ';')) {
			++num_parts;
		}
		clipseg_ctx->token_count = num_parts;

		// Reset character stream for re reading sentences
		ss.clear();
		ss.str(sentence);
		clipseg_ctx->text = (char **)malloc(num_parts * sizeof(char*));
		EA_R_ASSERT(clipseg_ctx->text != NULL);

		while (std::getline(ss, part, ';')) {
			part.erase(0, part.find_first_not_of(" \t\n\r\f\v"));
			part.erase(part.find_last_not_of(" \t\n\r\f\v") + 1);
			clipseg_ctx->text[count] = (char *)malloc((part.length() + 1) * sizeof(char));
			EA_R_ASSERT(clipseg_ctx->text[count] != NULL);
			strcpy(clipseg_ctx->text[count], part.c_str());
			++count;
		}
	} while (0);

	if (rval < 0) {
		if (clipseg_ctx->text != NULL) {
			for (size_t i = 0; i < count; i++) {
				free(clipseg_ctx->text[i]);
				clipseg_ctx->text[i] = NULL;
			}
			free(clipseg_ctx->text);
			clipseg_ctx->text = NULL;
		}
	}

	return rval;
}

static void deinit_string_partition(clipseg_ctx_t *clipseg_ctx)
{
	int i = 0;

	if (clipseg_ctx->text) {
		for (i = 0; i < clipseg_ctx->token_count; i++) {
			if (clipseg_ctx->text[i]) {
				free(clipseg_ctx->text[i]);
				clipseg_ctx->text[i] = NULL;
			}
		}
		free(clipseg_ctx->text);
		clipseg_ctx->text = NULL;
	}
}

static int clipseg_init(clipseg_ctx_t *clipseg_ctx, clipseg_params_t *params)
{
	int rval = 0;
	ea_clipseg_image_params_t clipseg_image_params;
	ea_clip_text_params_t clipseg_text_params;
	ea_clipseg_decoder_params_t clipseg_decoder_params;

	do {
		EA_R_ASSERT(clipseg_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		EA_R_OK(cv_env_init(clipseg_ctx, params));
		clipseg_ctx->mode = params->mode;
		clipseg_ctx->draw_mode = params->draw_mode;
		clipseg_ctx->enable_crop = params->enable_crop;

		EA_R_OK(init_string_partition_by_semicolon(clipseg_ctx, params));
		EA_R_ASSERT(clipseg_ctx->token_count > 0 && clipseg_ctx->token_count <= MAX_TEXT_NUM);
		if (clipseg_ctx->token_count == MAX_TEXT_NUM) {
			EA_LOG_NOTICE("[WARNING] The current program supports a maximum of [10] texts.\n");
		}
		hf_tokenizer = init_clipseg_tokenizer(params->vocab_path);
		EA_R_ASSERT(hf_tokenizer != NULL);

		memset(&clipseg_image_params, 0, sizeof(ea_clipseg_image_params_t));
		clipseg_image_params.log_level = params->log_level;
		clipseg_image_params.model_path = params->image_model_path;
		clipseg_image_params.max_batch_num = 1;
		clipseg_image_params.disable_output_fp16_2_fp32 = 1;

		clipseg_ctx->clipseg_image = ea_clipseg_image_enc_init(&clipseg_image_params);
		EA_R_ASSERT(clipseg_ctx->clipseg_image != NULL);
		//CLIPSeg image input info
		clipseg_ctx->clipseg_image_in = (ea_clipseg_port_t *)malloc(sizeof(ea_clipseg_port_t));
		EA_R_ASSERT(clipseg_ctx->clipseg_image_in != NULL);
		memset(clipseg_ctx->clipseg_image_in, 0, sizeof(ea_clipseg_port_t));
		snprintf(clipseg_ctx->clipseg_image_in->port_name, 128, "%s", clipseg_ctx->clipseg_image->in_info->name);
		clipseg_ctx->clipseg_image_in->port = ea_tensor_new(clipseg_ctx->clipseg_image->in_info->dtype,
								clipseg_ctx->clipseg_image->in_info->shape,
								clipseg_ctx->clipseg_image->in_info->pitch);
		EA_R_ASSERT(clipseg_ctx->clipseg_image_in->port != NULL);

		//CLIPSeg image output info
		clipseg_ctx->clipseg_image_out = (ea_clipseg_port_t *)malloc(3 * sizeof(ea_clipseg_port_t));
		EA_R_ASSERT(clipseg_ctx->clipseg_image_out != NULL);
		memset(clipseg_ctx->clipseg_image_out, 0, 3 * sizeof(ea_clipseg_port_t));
		for (int i = 0; i < 3; i++) {
			snprintf(clipseg_ctx->clipseg_image_out[i].port_name, 128, "%s", clipseg_ctx->clipseg_image->out_info[i].name);
			clipseg_ctx->clipseg_image_out[i].port = ea_tensor_new(clipseg_ctx->clipseg_image->out_info[i].dtype,
									clipseg_ctx->clipseg_image->out_info[i].shape,
									clipseg_ctx->clipseg_image->out_info[i].pitch);
			EA_R_ASSERT(clipseg_ctx->clipseg_image_out[i].port != NULL);
		}

		memset(&clipseg_text_params, 0, sizeof(ea_clip_text_params_t));
		clipseg_text_params.log_level = params->log_level;
		clipseg_text_params.model_path = params->text_model_path;
		clipseg_text_params.token_embedded_weight_path = params->text_embedded_weight_path;
		clipseg_text_params.disable_output_fp16_2_fp32 = 1;
		clipseg_text_params.max_batch_num = clipseg_ctx->token_count;

		clipseg_ctx->clipseg_text = ea_clip_text_enc_init(&clipseg_text_params);
		EA_R_ASSERT(clipseg_ctx->clipseg_text != NULL);
		//CLIPSeg text input info
		clipseg_ctx->clipseg_text_in = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(clipseg_ctx->clipseg_text_in != NULL);
		memset(clipseg_ctx->clipseg_text_in, 0, sizeof(ea_clip_port_t));
		snprintf(clipseg_ctx->clipseg_text_in->port_name, 128, "%s", clipseg_ctx->clipseg_text->in_info->name);
		clipseg_ctx->clipseg_text_in->port = ea_tensor_new(clipseg_ctx->clipseg_text->in_info->dtype,
								clipseg_ctx->clipseg_text->in_info->shape,
								clipseg_ctx->clipseg_text->in_info->pitch);
		EA_R_ASSERT(clipseg_ctx->clipseg_text_in->port != NULL);
		ea_tensor_set_data_format(clipseg_ctx->clipseg_text_in->port, &clipseg_ctx->clipseg_text->in_info->data_format);
		//CLIPSeg text output info
		clipseg_ctx->clipseg_text_out = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(clipseg_ctx->clipseg_text_out != NULL);
		memset(clipseg_ctx->clipseg_text_out, 0, sizeof(ea_clip_port_t));
		snprintf(clipseg_ctx->clipseg_text_out->port_name, 128, "%s", clipseg_ctx->clipseg_text->out_info->name);
		clipseg_ctx->clipseg_text_out->port = ea_tensor_new(clipseg_ctx->clipseg_text->out_info->dtype,
								clipseg_ctx->clipseg_text->out_info->shape,
								clipseg_ctx->clipseg_text->out_info->pitch);
		EA_R_ASSERT(clipseg_ctx->clipseg_text_out->port != NULL);

		memset(&clipseg_decoder_params, 0, sizeof(ea_clipseg_decoder_params_t));
		clipseg_decoder_params.log_level = params->log_level;
		clipseg_decoder_params.model_path = params->dec_model_path;
		clipseg_decoder_params.max_batch_num = clipseg_ctx->token_count;;
		clipseg_decoder_params.disable_output_fp16_2_fp32 = 0;
		clipseg_ctx->clipseg_decoder = ea_clipseg_decoder_init(&clipseg_decoder_params);
		EA_R_ASSERT(clipseg_ctx->clipseg_decoder != NULL);
		//CLIPSeg decoder input info
		clipseg_ctx->clipseg_dec_in = (ea_clipseg_port_t *)malloc(4 * sizeof(ea_clipseg_port_t));
		for (int i = 0; i < 4; i++) {
			snprintf(clipseg_ctx->clipseg_dec_in[i].port_name, 128, "%s", clipseg_ctx->clipseg_decoder->in_info[i].name);
			clipseg_ctx->clipseg_dec_in[i].port = ea_tensor_new(clipseg_ctx->clipseg_decoder->in_info[i].dtype,
									clipseg_ctx->clipseg_decoder->in_info[i].shape,
									clipseg_ctx->clipseg_decoder->in_info[i].pitch);
			EA_R_ASSERT(clipseg_ctx->clipseg_dec_in[i].port != NULL);
		}
		//CLIPSeg decoder output info
		clipseg_ctx->clipseg_dec_out = (ea_clipseg_port_t *)malloc(sizeof(ea_clipseg_port_t));
		EA_R_ASSERT(clipseg_ctx->clipseg_dec_out != NULL);
		memset(clipseg_ctx->clipseg_dec_out, 0, sizeof(ea_clipseg_port_t));
		snprintf(clipseg_ctx->clipseg_dec_out->port_name, 128, "%s", clipseg_ctx->clipseg_decoder->out_info->name);
		clipseg_ctx->clipseg_dec_out->port = ea_tensor_new(clipseg_ctx->clipseg_decoder->out_info->dtype,
								clipseg_ctx->clipseg_decoder->out_info->shape,
								clipseg_ctx->clipseg_decoder->out_info->pitch);
		EA_R_ASSERT(clipseg_ctx->clipseg_dec_out->port != NULL);
	} while (0);

	if (rval < 0) {
		if (clipseg_ctx->clipseg_image_in != NULL) {
			if (clipseg_ctx->clipseg_image_in->port != NULL) {
				ea_tensor_free(clipseg_ctx->clipseg_image_in->port);
				clipseg_ctx->clipseg_image_in->port = NULL;
			}
			free(clipseg_ctx->clipseg_image_in);
			clipseg_ctx->clipseg_image_in = NULL;
		}
		if (clipseg_ctx->clipseg_image_out != NULL) {
			for (int i = 0; i < 3; i++) {
				if (clipseg_ctx->clipseg_image_out[i].port != NULL) {
					ea_tensor_free(clipseg_ctx->clipseg_image_out[i].port);
					clipseg_ctx->clipseg_image_out[i].port = NULL;
				}
			}
			free(clipseg_ctx->clipseg_image_out);
			clipseg_ctx->clipseg_image_out = NULL;
		}
		if (clipseg_ctx->clipseg_text_in != NULL) {
			if (clipseg_ctx->clipseg_text_in->port != NULL) {
				ea_tensor_free(clipseg_ctx->clipseg_text_in->port);
				clipseg_ctx->clipseg_text_in->port = NULL;
			}
			free(clipseg_ctx->clipseg_text_in);
			clipseg_ctx->clipseg_text_in = NULL;
		}
		if (clipseg_ctx->clipseg_text_out != NULL) {
			if (clipseg_ctx->clipseg_text_out->port != NULL) {
				ea_tensor_free(clipseg_ctx->clipseg_text_out->port);
				clipseg_ctx->clipseg_text_out->port = NULL;
			}
			free(clipseg_ctx->clipseg_text_out);
			clipseg_ctx->clipseg_text_out = NULL;
		}
		if (clipseg_ctx->clipseg_dec_in) {
			for (int i = 0; i < 4; i++) {
				if (clipseg_ctx->clipseg_dec_in[i].port != NULL) {
					ea_tensor_free(clipseg_ctx->clipseg_dec_in[i].port);
					clipseg_ctx->clipseg_dec_in[i].port = NULL;
				}
			}
			free(clipseg_ctx->clipseg_dec_in);
			clipseg_ctx->clipseg_dec_in = NULL;
		}
		if (clipseg_ctx->clipseg_dec_out) {
			if (clipseg_ctx->clipseg_dec_out->port != NULL) {
				ea_tensor_free(clipseg_ctx->clipseg_dec_out->port);
				clipseg_ctx->clipseg_dec_out->port = NULL;
			}
			free(clipseg_ctx->clipseg_dec_out);
			clipseg_ctx->clipseg_dec_out = NULL;
		}
		deinit_string_partition(clipseg_ctx);
	}

	return rval;
}

static void clipseg_deinit(clipseg_ctx_t *clipseg_ctx)
{
	if (clipseg_ctx) {
		if (clipseg_ctx->clipseg_image_in != NULL) {
			if (clipseg_ctx->clipseg_image_in->port != NULL) {
				ea_tensor_free(clipseg_ctx->clipseg_image_in->port);
				clipseg_ctx->clipseg_image_in->port = NULL;
			}
			free(clipseg_ctx->clipseg_image_in);
			clipseg_ctx->clipseg_image_in = NULL;
		}
		if (clipseg_ctx->clipseg_image_out != NULL) {
			for (int i = 0; i < 3; i++) {
				if (clipseg_ctx->clipseg_image_out[i].port != NULL) {
					ea_tensor_free(clipseg_ctx->clipseg_image_out[i].port);
					clipseg_ctx->clipseg_image_out[i].port = NULL;
				}
			}
			free(clipseg_ctx->clipseg_image_out);
			clipseg_ctx->clipseg_image_out = NULL;
		}
		if (clipseg_ctx->clipseg_text_in != NULL) {
			if (clipseg_ctx->clipseg_text_in->port != NULL) {
				ea_tensor_free(clipseg_ctx->clipseg_text_in->port);
				clipseg_ctx->clipseg_text_in->port = NULL;
			}
			free(clipseg_ctx->clipseg_text_in);
			clipseg_ctx->clipseg_text_in = NULL;
		}
		if (clipseg_ctx->clipseg_text_out != NULL) {
			if (clipseg_ctx->clipseg_text_out->port != NULL) {
				ea_tensor_free(clipseg_ctx->clipseg_text_out->port);
				clipseg_ctx->clipseg_text_out->port = NULL;
			}
			free(clipseg_ctx->clipseg_text_out);
			clipseg_ctx->clipseg_text_out = NULL;
		}
		if (clipseg_ctx->clipseg_dec_in) {
			for (int i = 0; i < 4; i++) {
				if (clipseg_ctx->clipseg_dec_in[i].port != NULL) {
					ea_tensor_free(clipseg_ctx->clipseg_dec_in[i].port);
					clipseg_ctx->clipseg_dec_in[i].port = NULL;
				}
			}
			free(clipseg_ctx->clipseg_dec_in);
			clipseg_ctx->clipseg_dec_in = NULL;
		}
		if (clipseg_ctx->clipseg_dec_out) {
			if (clipseg_ctx->clipseg_dec_out->port != NULL) {
				ea_tensor_free(clipseg_ctx->clipseg_dec_out->port);
				clipseg_ctx->clipseg_dec_out->port = NULL;
			}
			free(clipseg_ctx->clipseg_dec_out);
			clipseg_ctx->clipseg_dec_out = NULL;
		}
		deinit_string_partition(clipseg_ctx);
		ea_clipseg_image_enc_deinit(clipseg_ctx->clipseg_image);
		ea_clip_text_enc_deinit(clipseg_ctx->clipseg_text);
		ea_clipseg_decoder_deinit(clipseg_ctx->clipseg_decoder);
		cv_env_deinit(clipseg_ctx);
	}
	EA_LOG_NOTICE("clipseg_deinit\n");
}

static int clipseg_image_encoder(clipseg_ctx_t *clipseg_ctx, ea_img_resource_data_t *data)
{
	int rval = EA_SUCCESS;
	int crop_size = 0;
	ea_tensor_t *tmp_tensor = NULL;
	size_t tmp_shape[4] = {0};
	ea_clipseg_image_enc_t *clipseg_image_net = clipseg_ctx->clipseg_image;

	do {
		clipseg_ctx->height = ea_tensor_shape(data->tensor_group[0])[EA_H];
		clipseg_ctx->width = ea_tensor_shape(data->tensor_group[0])[EA_W];
		memset(&clipseg_ctx->roi, 0, sizeof(ea_roi_t));

		if (clipseg_ctx->enable_crop) {
			crop_size = (clipseg_ctx->width < clipseg_ctx->height) ? clipseg_ctx->width : clipseg_ctx->height;
			clipseg_ctx->roi.h = crop_size;
			clipseg_ctx->roi.w = crop_size;
			clipseg_ctx->roi.x = (clipseg_ctx->width - crop_size) / 2;
			clipseg_ctx->roi.y = (clipseg_ctx->height - crop_size) / 2;
			if (clipseg_ctx->mode == 0) {
				RVAL_ASSERT(data->tensor_group != NULL);
				RVAL_ASSERT(data->tensor_num >= 1);
				tmp_tensor = ea_tensor_new_from_other_roi(data->tensor_group[0], 0, 0, &clipseg_ctx->roi);
				EA_R_ASSERT(tmp_tensor != NULL);
				EA_R_OK(ea_cvt_color_resize(tmp_tensor, clipseg_ctx->clipseg_image_in->port, EA_COLOR_YUV2RGB_NV12, EA_VP));
			} else {
				tmp_shape[EA_N] = ea_tensor_shape(data->tensor_group[0])[EA_N];
				tmp_shape[EA_C] = ea_tensor_shape(data->tensor_group[0])[EA_C];
				tmp_shape[EA_H] = clipseg_ctx->roi.h;
				tmp_shape[EA_W] = clipseg_ctx->roi.w;
				tmp_tensor = ea_tensor_new(ea_tensor_dtype(data->tensor_group[0]), tmp_shape, 0);
				RVAL_ASSERT(tmp_tensor != NULL);
				RVAL_OK(ea_crop_resize(&data->tensor_group[0], 1, &tmp_tensor, 1, &clipseg_ctx->roi, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
				EA_R_OK(ea_cvt_color_resize(tmp_tensor, clipseg_ctx->clipseg_image_in->port, EA_COLOR_BGR2RGB, EA_VP));
			}
		} else {
			if (clipseg_ctx->mode == 0) {
				EA_R_OK(ea_cvt_color_resize(data->tensor_group[0], clipseg_ctx->clipseg_image_in->port, EA_COLOR_YUV2RGB_NV12, EA_VP));
			} else {
				EA_R_OK(ea_cvt_color_resize(data->tensor_group[0], clipseg_ctx->clipseg_image_in->port, EA_COLOR_BGR2RGB, EA_VP));
			}
		}

		EA_R_OK(ea_clipseg_image_enc_inf(clipseg_image_net, clipseg_ctx->clipseg_image_in, clipseg_ctx->clipseg_image_out, 1));
		EA_LOG_NOTICE("CLIPSeg image encoder VP times: %lu us\n", clipseg_image_net->inf_vp_time);
		if (tmp_tensor != NULL) {
			ea_tensor_free(tmp_tensor);
			tmp_tensor = NULL;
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

static int clipseg_text_encoder(clipseg_ctx_t *clipseg_ctx)
{
	int rval = EA_SUCCESS;
	char cls[16] = "<|startoftext|>";
	char seq[14] = "<|endoftext|>";
	uint16_t *tokens_data = NULL;
	ea_clip_text_enc_t *clipseg_text_net = clipseg_ctx->clipseg_text;

	do {
		tokens_data = (uint16_t *)ea_tensor_data(clipseg_ctx->clipseg_text_in->port);
		EA_R_ASSERT(tokens_data != NULL);
		clipseg_ctx->clipseg_tokenizer.enable_adaptive_truncation = 1;
		clipseg_ctx->clipseg_tokenizer.in_token_maxlen = clipseg_ctx->clipseg_text->in_info->shape[EA_W];
		clipseg_ctx->clipseg_tokenizer.token_cls = cls;
		clipseg_ctx->clipseg_tokenizer.token_sep = seq;
		clipseg_ctx->clipseg_tokenizer.pitch = clipseg_ctx->clipseg_text->in_info->pitch;
		clipseg_ctx->clipseg_tokenizer.batch = clipseg_ctx->token_count;
		EA_R_OK(encode_clipseg_tokenizer(hf_tokenizer, &clipseg_ctx->clipseg_tokenizer, (const char **)clipseg_ctx->text, tokens_data));

		EA_R_OK(ea_clip_text_enc_inf(clipseg_text_net, clipseg_ctx->clipseg_text_in, clipseg_ctx->clipseg_text_out, clipseg_ctx->token_count));
		EA_LOG_NOTICE("CLIPSeg text encoder VP times: %lu us\n", clipseg_text_net->inf_vp_time);
	} while (0);

	return rval;
}

static int clipseg_decoder(clipseg_ctx_t *clipseg_ctx)
{
	int rval = EA_SUCCESS;
	ea_tensor_t *feature_tensor = NULL;
	ea_clipseg_decoder_t *clipseg_decoder = clipseg_ctx->clipseg_decoder;

	do {
		EA_R_OK(ea_tensor_memcpy_by_vp(clipseg_ctx->clipseg_dec_in[0].port, clipseg_ctx->clipseg_text_out->port, ea_tensor_size(clipseg_ctx->clipseg_dec_in[0].port)));

		for (int j = 1; j < 4; j++) {
			for (int i = 0; i < clipseg_ctx->token_count; i++) {
				feature_tensor = ea_tensor_new_from_other_sub(clipseg_ctx->clipseg_dec_in[j].port, i, i+1);
				EA_R_ASSERT(feature_tensor != NULL);
				EA_R_OK(ea_tensor_memcpy_by_vp(feature_tensor, clipseg_ctx->clipseg_image_out[3-j].port, ea_tensor_size(feature_tensor)));
				if (feature_tensor != NULL) {
					ea_tensor_free(feature_tensor);
					feature_tensor = NULL;
				}
			}
			EA_R_BREAK();
		}
		EA_R_BREAK();

		EA_R_OK(ea_clipseg_decoder_inf(clipseg_decoder, clipseg_ctx->clipseg_dec_in, clipseg_ctx->clipseg_dec_out, clipseg_ctx->token_count));
		EA_LOG_NOTICE("CLIPSeg decoder VP times: %lu us\n", clipseg_decoder->inf_vp_time);
	} while (0);

	if (rval < 0) {
		if (feature_tensor != NULL) {
			ea_tensor_free(feature_tensor);
			feature_tensor = NULL;
		}
	}

	return rval;
}

static void sigmoid(const float* input_array, float* output_array, int length)
{
	for (int i = 0; i < length; i++) {
		output_array[i] = 1.0 / (1.0 + exp(-input_array[i]));
	}
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	clipseg_ctx_t *clipseg_ctx = (clipseg_ctx_t *)arg;
	ea_tensor_t *logits = NULL;
	float *data = NULL;
	float scale_w = 0.0;
	float scale_h = 0.0;
	cv::Mat adjMap;
	cv::Mat roiMap;

	do {
		RVAL_ASSERT(rotate_type == 0);
		ea_tensor_sync_cache(clipseg_ctx->clipseg_dec_out->port, EA_VP, EA_CPU);
		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);
		cv::Mat dra_mat = cv::Mat::zeros(clipseg_ctx->clipseg_image->in_info->shape[EA_H], clipseg_ctx->clipseg_image->in_info->shape[EA_W], CV_8UC1);

		for (int i = 0; i < clipseg_ctx->token_count; i++) {
			logits = ea_tensor_new_from_other_sub(clipseg_ctx->clipseg_dec_out->port, i, i+1);
			EA_R_ASSERT(logits != NULL);
			data = (float *)ea_tensor_data(logits);
			EA_R_ASSERT(data != NULL);
			sigmoid(data, data, ea_tensor_size(logits) / sizeof(data[0]));

			cv::Mat src_img(ea_tensor_shape(logits)[EA_H], ea_tensor_shape(logits)[EA_W],
				CV_32FC1, ea_tensor_data(logits), ea_tensor_pitch(logits));

#if 0
			double min = 0.0;
			double max = 0.0;
			cv::minMaxIdx(src_img, &min, &max);
			src_img.convertTo(adjMap, CV_8UC1, 255 / (max - min), -min);
			cv::threshold(adjMap, adjMap, 100, ((i+1) % 255), cv::THRESH_BINARY);
#elif 1
			cv::convertScaleAbs(src_img, adjMap, 255.0);
			cv::threshold(adjMap, adjMap, 100, ((i+1) % 255), cv::THRESH_BINARY);
#elif 0
			adjMap = cv::Mat::zeros(src_img.size(), CV_8UC1);
			for (int j = 0; j < src_img.rows; ++j) {
				for (int k = 0; k < src_img.cols; ++k) {
					if (src_img.at<float>(j, k) > 0.40f) {
						adjMap.at<uchar>(j, k) = (i+1) % 255;
					}
				}
			}
#endif
			cv::addWeighted(dra_mat, 1, adjMap , 1, 0.0, dra_mat);

			if (logits != NULL) {
				ea_tensor_free(logits);
				logits = NULL;
			}
		}
		EA_R_BREAK();
		if (clipseg_ctx->enable_crop) {
			scale_w = (float)w / clipseg_ctx->width;
			scale_h = (float)h / clipseg_ctx->height;
			clipseg_ctx->roi.x = clipseg_ctx->roi.x * scale_w;
			clipseg_ctx->roi.y = clipseg_ctx->roi.y * scale_h;
			if (clipseg_ctx->roi.x < 0) {
				clipseg_ctx->roi.x = 0;
			}
			if (clipseg_ctx->roi.y < 0) {
				clipseg_ctx->roi.y = 0;
			}
			clipseg_ctx->roi.w = clipseg_ctx->roi.w * scale_w;
			if (clipseg_ctx->roi.w + clipseg_ctx->roi.x > w) {
				clipseg_ctx->roi.w = w - clipseg_ctx->roi.x;
			}
			clipseg_ctx->roi.h = clipseg_ctx->roi.h * scale_h;
			if (clipseg_ctx->roi.h + clipseg_ctx->roi.y > h) {
				clipseg_ctx->roi.h = h - clipseg_ctx->roi.y;
			}
			cv::Rect roiRect(clipseg_ctx->roi.x, clipseg_ctx->roi.y, clipseg_ctx->roi.w, clipseg_ctx->roi.h);
			cv::resize(dra_mat, roiMap, cv::Size(clipseg_ctx->roi.w, clipseg_ctx->roi.h), 0.0, 0.0, cv::INTER_NEAREST);
			cv::Point pt1(0, 0);
			cv::Point pt2(clipseg_ctx->roi.w, clipseg_ctx->roi.h);
			cv::rectangle(roiMap, pt1, pt2, cv::Scalar(255), 5);
			roiMap.copyTo(dst_img(roiRect));
		} else {
			cv::resize(dra_mat, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
		}
	} while (0);

	if (rval < 0) {
		if (logits != NULL) {
			ea_tensor_free(logits);
			logits = NULL;
		}
	}

	return rval;
}

static int clipseg_draw_result(clipseg_ctx_t *clipseg_ctx)
{
	int rval = 0;

	do {
		EA_R_ASSERT(clipseg_ctx != NULL);
		RVAL_OK(ea_display_set_256_colors_image_with_cb(clipseg_ctx->display, &draw_256_colors_image, clipseg_ctx));
	} while (0);

	return rval;
}

static int clipseg_run_loop(clipseg_ctx_t *clipseg_ctx)
{
	int rval = EA_SUCCESS;
	ea_img_resource_data_t data;

	do {
		EA_R_ASSERT(clipseg_ctx != NULL);

		EA_R_OK(clipseg_text_encoder(clipseg_ctx));

		while (clipseg_ctx->sig_flag == 0) {
			memset(&data, 0, sizeof(ea_img_resource_data_t));
			EA_R_OK(ea_img_resource_hold_data(clipseg_ctx->img_resource, &data));
			if (clipseg_ctx->mode == 1) {
				if (data.tensor_group == NULL) {
					break;
				}
			}
			EA_R_OK(clipseg_image_encoder(clipseg_ctx, &data));
			EA_R_OK(clipseg_decoder(clipseg_ctx));
			EA_R_OK(clipseg_draw_result(clipseg_ctx));

			if (clipseg_ctx->mode == 0) {
				EA_R_OK(ea_display_refresh(clipseg_ctx->display, (void *)(unsigned long)data.dsp_pts));
			} else {
				EA_R_OK(ea_display_refresh(clipseg_ctx->display, (void *)data.tensor_group[0]));
			}

			EA_R_OK(ea_img_resource_drop_data(clipseg_ctx->img_resource, &data));
		}

		EA_R_BREAK();
	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	clipseg_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;
	clipseg_params_t params;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&clipseg_ctx, 0, sizeof(clipseg_ctx_t));

	do {
		EA_R_OK(init_param(argc, argv, &params));
		EA_R_OK(clipseg_init(&clipseg_ctx, &params));
		EA_R_OK(clipseg_run_loop(&clipseg_ctx));
	} while (0);

	clipseg_deinit(&clipseg_ctx);

	return rval;
}
