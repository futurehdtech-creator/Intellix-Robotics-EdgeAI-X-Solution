/*******************************************************************************
 * test_owlvit.cpp
 *
 * History:
 *  2024/04/29  - [Ying-Jie Xue] created
 *  2025/06/25  - [Ying-Jie Xue] modified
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
#include <sstream>
#include <cstring>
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
#include "owlvit_tokenizer.hpp"

#define MAX_PATH_STRLEN      (256)
#define MAX_BOX_NUM          (128)
#define MAX_TEXT_STRLEN      (128)
#define MAX_TOKEN_LENGTH     (16)
#define MAX_TEXT_NUM         (20)
#ifndef OWLVIT_MAX
#define OWLVIT_MAX(a,b) (((a) > (b)) ? (a) : (b))
#define OWLVIT_MIN(a,b) (((a) < (b)) ? (a) : (b))
#endif

#define OWLVIT_ENC_IMAGE_IN_NAME        "pixel_values"
#define OWLVIT_ENC_IMAGE_OUT_NAME       "image_embeds"
#define OWLVIT_ENC_TEXT_IN0_NAME        "input_ids"
#define OWLVIT_ENC_TEXT_IN1_NAME        "attention_mask"
#define OWLVIT_ENC_TEXT_IN2_NAME        "token_embedding"
#define OWLVIT_ENC_TEXT_OUT_NAME        "text_features"
#define OWLVIT_PREDICTOR_OUT0_NAME      "logits"
#define OWLVIT_PREDICTOR_OUT1_NAME      "pred_boxes"

#define NO_ARG 0
#define HAS_ARG 1

enum {
	DRAW_MODE_VOUT = 0,
	DRAW_MODE_STREAM,
	DRAW_MODE_FILE,
};

typedef struct bbox_result_s {
	float score;
	int id;
	char label[MAX_TEXT_STRLEN];
	float xs;
	float ys;
	float w;
	float h;
} bbox_result_t;

typedef struct det_idx_s {
	int det_idx;
	float score;
} det_idx_t;

typedef struct owlvit_det_result_s {
	int valid_det_count;
	det_idx_t det_idxs[MAX_BOX_NUM];
	bbox_result_t detections[MAX_BOX_NUM];
} owlvit_det_result_t;

typedef struct owlvit_params_s {
	char image_model_path[MAX_PATH_STRLEN];
	char text_model_path[MAX_PATH_STRLEN];
	char post_model_path[MAX_PATH_STRLEN];
	char vocab_path[MAX_PATH_STRLEN];
	char token_embed_weight_path[MAX_PATH_STRLEN];
	char text[MAX_TEXT_STRLEN];
	char images_path[MAX_PATH_STRLEN];
	char output_dir[MAX_PATH_STRLEN];

	int mode;
	int draw_mode;
	int stream_id;
	int canvas_id;
	float threshold;
	int log_level;
} owlvit_params_t;

typedef struct owlvit_ctx_s {
	int sig_flag;
	float threshold;
	int arch;
	ea_device_t prep_device_id;
	int mode;
	int draw_mode;
	int token_count;
	int height;
	int width;
	char **text;
	ea_roi_t roi;

	owlvit_tokenizer_params_t owlvit_tokenizer;

	ea_owlvit_image_enc_t *owlvit_image;
	ea_owlvit_port_t *owlvit_image_in;
	ea_owlvit_port_t *owlvit_image_out;
	ea_owlvit_text_enc_t *owlvit_text;
	ea_owlvit_port_t *owlvit_text_in;
	ea_owlvit_port_t *owlvit_text_out;
	ea_owlvit_nms_t *owlvit_post;
	ea_owlvit_port_t *owlvit_post_in;
	ea_owlvit_port_t *owlvit_post_out;

	ea_img_resource_t *img_resource;
	ea_display_t *display;

	owlvit_det_result_t *result;
} owlvit_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static owlvit_ctx_t owlvit_ctx;
static std::unique_ptr<Tokenizer> hf_tokenizer = NULL;

enum {
	OPTION_IMAGE_MODEL_PATH = 0,
	OPTION_TEXT_MODEL_PATH,
	OPTION_PREDICTOR_MODEL_PATH,
	OPTION_TOKEN_EMBED_WEIGHT_PATH,
};

static struct option long_options[] = {
	{"img_enc_model", HAS_ARG, 0, OPTION_IMAGE_MODEL_PATH},
	{"text_enc_model", HAS_ARG, 0, OPTION_TEXT_MODEL_PATH},
	{"predictor_model", HAS_ARG, 0, OPTION_PREDICTOR_MODEL_PATH},
	{"text_embed_weight_path", HAS_ARG, 0, OPTION_TOKEN_EMBED_WEIGHT_PATH},
	{"vocab_path", HAS_ARG, 0, 'v'},
	{"text", HAS_ARG, 0, 't'},
	{"image_path", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"mode", HAS_ARG, 0, 'm'},
	{"draw_mode", HAS_ARG, 0, 'd'},
	{"stream_id", HAS_ARG, 0, 'S'},
	{"canvas_id", HAS_ARG, 0, 'c'},
	{"threshold", HAS_ARG, 0, 's'},
	{"log_level", HAS_ARG, 0, 'l'},
	{0, 0, 0, 0}
};

static const char *short_options = "v:t:i:o:m:d:S:c:s:l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\tSpecify the path of OWLViT image encoder model."},
	{"", "\tSpecify the path of OWLViT text encoder model."},
	{"", "\tSpecify the path of OWLViT predictor model."},
	{"", "Specify the path of OWLViT text content embedded weight"},
	{"", "\t\tSpecify the path of OWLViT tokenizer.json."},
	{"", "\t\tSpecify the text content for input."},
	{"", "\t\tSpecify the path of image files."},
	{"", "\t\tPath to contain output file."},
	{"", "\t\tRun mode: (0 = live), (1 = file). Default is live mode."},
	{"", "\t\tDraw mode: 0=Draw on VOUT, 1=Draw on Stream. Default is draw on Stream."},
	{"", "\t\tSet live overlay display stream id, [0~8]"},
	{"", "\t\tSet live input data source canvas id"},
	{"", "\t\tSpecify the threshold value of object. The default value is 0.15."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
};

static void usage(void)
{
	printf("\nOWLViT Object Detection Application\n");
	printf("====================================\n\n");
	printf("Description: Text-guided object detection using OWLViT model.\n");
	printf("             Detects objects in images based on text descriptions.\n\n");
	printf("Model Components:\n");
	printf("  • Image Encoder: Extracts image features and bounding box coordinates\n");
	printf("  • Text Encoder: Extracts text features from input descriptions\n");
	printf("  • Predictor: Post-processes features to identify object locations\n");
	printf("  • Tokenizer: Vocabulary for OWLViT text encoding\n");
	printf("  • Embedding Weights: Pre-trained weights for text encoding\n\n");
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
			"test_owlvit --img_enc_model owlvit_image_encoder.bin --text_enc_model owlvit_text_encoder.bin --predictor_model owlvit_predictor.bin"
			"--text_embed_weight_path token_embedded_weight.bin -t \"a photo of person\" -v tokenizer.json -t 0.15 \n");
}

int get_chip_id()
{
	int rval = EA_SUCCESS;
	int features;
	ea_env_arch_t arch = EA_ENV_ARCH_INVALID;

	do {
		features = EA_ENV_ENABLE_CAVALRY;
		RVAL_OK(ea_env_open(features));
		arch = ea_env_arch();
	} while (0);

	if (rval >= 0) {
		ea_env_close();
	}

	return arch;
}

static int parse_param(int argc, char **argv, owlvit_params_t *params)
{
	int rval = 0;
	int ch = 0;
	int option_index = 0;
	int value = 0;
	float fvalue = 0.00f;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
			case OPTION_IMAGE_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of owlvit_image_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->image_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TEXT_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of owlvit_text_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_PREDICTOR_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of post model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->post_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case OPTION_TOKEN_EMBED_WEIGHT_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of OWLViT text embedded weight path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->token_embed_weight_path, MAX_PATH_STRLEN, "%s", optarg);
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
			case 'v':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of OWLViT tokenizer.json is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->vocab_path, MAX_PATH_STRLEN, "%s", optarg);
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
					printf("[Error] The path of image detect result file is empty\n");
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
			case 'S':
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
			case 's':
				fvalue = atof(optarg);
				if (fvalue < 0.0f || fvalue > 1.0f) {
					printf("[Error] The threshold is wrong, %f, it should be (0 ~ 1).\n", fvalue);
					rval = -1;
					break;
				}
				params->threshold = fvalue;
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

static int init_param(int argc, char **argv, owlvit_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(owlvit_params_t));
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->threshold = 0.15f;
	params->mode = 0;
	params->draw_mode = DRAW_MODE_STREAM;
	params->stream_id = 0;
	params->canvas_id = 1;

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
				EA_LOG_ERROR("images_path and output_dir must be specified in file mode\n");
				rval = -1;
				break;
			}
		}

		EA_LOG_NOTICE("live parameters:\n");
		EA_LOG_NOTICE("\tThe path of owlvit_image_encoder model: %s\n", params->image_model_path);
		EA_LOG_NOTICE("\tThe path of owlvit_text_encoder model: %s\n", params->text_model_path);
		EA_LOG_NOTICE("\tThe path of owlvit_decoder model : %s\n", params->post_model_path);
		EA_LOG_NOTICE("\tThe path of OWLViT text embedded weight : %s\n", params->token_embed_weight_path);
		EA_LOG_NOTICE("\tThe path of the text: %s\n", params->text);
		EA_LOG_NOTICE("\tThe path of the vocab: %s\n", params->vocab_path);
		if (params->draw_mode != DRAW_MODE_VOUT && params->draw_mode != DRAW_MODE_STREAM) {
			EA_LOG_NOTICE("\tThe path of the images: %s\n", params->images_path);
			EA_LOG_NOTICE("\tThe path of the image detect result file: %s\n", params->output_dir);
		}
		EA_LOG_NOTICE("\tThe mode value of OWLViT: %d\n", params->mode);
		EA_LOG_NOTICE("\tDraw mode: %d (0=VOUT, 1=Stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tStream ID: %d \n", params->stream_id);
		EA_LOG_NOTICE("\tCanvas ID: %d \n", params->canvas_id);
		EA_LOG_NOTICE("\tThe threshold value of OWLViT: %f\n", params->threshold);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
	} while (0);

	return rval;
}

static int cv_env_init(owlvit_ctx_t *owlvit_ctx, owlvit_params_t *params)
{
	int rval = 0;
	int features = 0;
	int env_ret = 0;

	do {
		EA_R_ASSERT(owlvit_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		features = EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_NNCTRL;

		owlvit_ctx->arch = get_chip_id();
		if (owlvit_ctx->arch != EA_ENV_ARCH_INVALID) {
			features |= EA_ENV_ENABLE_VPROC;
			owlvit_ctx->prep_device_id = EA_VP;
		} else {
			owlvit_ctx->prep_device_id = EA_CPU;
		}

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

		if (params->mode == 0) {
			owlvit_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		} else {
			owlvit_ctx->img_resource = ea_img_resource_new(EA_JPEG_FOLDER, (void *)params->images_path);
		}
		EA_R_ASSERT(owlvit_ctx->img_resource != NULL);

		if (params->mode == 0) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				owlvit_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			} else {
				owlvit_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			}
		} else {
			owlvit_ctx->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_BBOX_TEXTBOX, (void *)params->output_dir);
		}
		EA_R_ASSERT(owlvit_ctx->display != NULL);

		ea_utils_env_callbacks_register();
	} while (0);

	if (rval < 0) {
		if (owlvit_ctx->display) {
			ea_display_free(owlvit_ctx->display);
			owlvit_ctx->display = NULL;
		}

		if (owlvit_ctx->img_resource) {
			ea_img_resource_free(owlvit_ctx->img_resource);
			owlvit_ctx->img_resource = NULL;
		}

		if (env_ret == EA_SUCCESS) {
			ea_env_close();
		}
	}

	return rval;
}

static void cv_env_deinit(owlvit_ctx_t *owlvit_ctx)
{
	if (owlvit_ctx->display) {
		ea_display_free(owlvit_ctx->display);
		owlvit_ctx->display = NULL;
	}

	if (owlvit_ctx->img_resource) {
		ea_img_resource_free(owlvit_ctx->img_resource);
		owlvit_ctx->img_resource = NULL;
	}

	ea_env_close();
}

static int init_string_partition_by_semicolon(owlvit_ctx_t *owlvit_ctx, owlvit_params_t *params)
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
		owlvit_ctx->token_count = num_parts;

		// Reset character stream for re reading sentences
		ss.clear();
		ss.str(sentence);
		owlvit_ctx->text = (char **)malloc(num_parts * sizeof(char*));
		EA_R_ASSERT(owlvit_ctx->text != NULL);

		while (std::getline(ss, part, ';')) {
			part.erase(0, part.find_first_not_of(" \t\n\r\f\v"));
			part.erase(part.find_last_not_of(" \t\n\r\f\v") + 1);
			owlvit_ctx->text[count] = (char *)malloc((part.length() + 1) * sizeof(char));
			EA_R_ASSERT(owlvit_ctx->text[count] != NULL);
			strcpy(owlvit_ctx->text[count], part.c_str());
			++count;
		}
	} while (0);

	if (rval < 0) {
		if (owlvit_ctx->text != NULL) {
			for (size_t i = 0; i < count; i++) {
				free(owlvit_ctx->text[i]);
				owlvit_ctx->text[i] = NULL;
			}
			free(owlvit_ctx->text);
			owlvit_ctx->text = NULL;
		}
	}

	return rval;
}

static void deinit_string_partition(owlvit_ctx_t *owlvit_ctx)
{
	int i = 0;

	if (owlvit_ctx->text) {
		for (i = 0; i < owlvit_ctx->token_count; i++) {
			if (owlvit_ctx->text[i]) {
				free(owlvit_ctx->text[i]);
				owlvit_ctx->text[i] = NULL;
			}
		}
		free(owlvit_ctx->text);
		owlvit_ctx->text = NULL;
	}
}

static int owlvit_init(owlvit_ctx_t *owlvit_ctx, owlvit_params_t *params)
{
	int rval = 0;
	char cls[16] = "<|startoftext|>";
	char seq[14] = "<|endoftext|>";
	ea_owlvit_image_params_t owlvit_image_params;
	ea_owlvit_text_params_t owlvit_text_params;
	ea_owlvit_nms_params_t owlvit_post_params;

	do {
		EA_R_ASSERT(owlvit_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		EA_R_OK(cv_env_init(owlvit_ctx, params));
		owlvit_ctx->threshold = params->threshold;
		owlvit_ctx->mode = params->mode;
		owlvit_ctx->draw_mode = params->draw_mode;

		EA_R_OK(init_string_partition_by_semicolon(owlvit_ctx, params));
		EA_R_ASSERT(owlvit_ctx->token_count > 0 && owlvit_ctx->token_count <= MAX_TEXT_NUM);

		memset(&owlvit_image_params, 0, sizeof(ea_owlvit_image_params_t));
		owlvit_image_params.log_level = params->log_level;
		owlvit_image_params.model_path = params->image_model_path;
		owlvit_image_params.pixel_in_name = OWLVIT_ENC_IMAGE_IN_NAME;
		owlvit_image_params.embeds_out_name = OWLVIT_ENC_IMAGE_OUT_NAME;
		owlvit_image_params.boxes_out_name = NULL;
		owlvit_image_params.disable_bbox_graph = 1;
		owlvit_image_params.max_batch_num = 1;

		owlvit_ctx->owlvit_image = ea_owlvit_image_enc_init(&owlvit_image_params);
		EA_R_ASSERT(owlvit_ctx->owlvit_image != NULL);
		// OWLViT image input
		owlvit_ctx->owlvit_image_in = (ea_owlvit_port_t *)malloc(sizeof(ea_owlvit_port_t));
		EA_R_ASSERT(owlvit_ctx->owlvit_image_in != NULL);
		memset(owlvit_ctx->owlvit_image_in, 0, sizeof(ea_owlvit_port_t));
		snprintf(owlvit_ctx->owlvit_image_in->port_name, MAX_TEXT_STRLEN, "%s", owlvit_ctx->owlvit_image->in_info->name);
		owlvit_ctx->owlvit_image_in->port = ea_tensor_new(owlvit_ctx->owlvit_image->in_info->dtype,
							owlvit_ctx->owlvit_image->in_info->shape,
							owlvit_ctx->owlvit_image->in_info->pitch);
		EA_R_ASSERT(owlvit_ctx->owlvit_image_in->port != NULL);
		// OWLViT image output
		owlvit_ctx->owlvit_image_out = (ea_owlvit_port_t *)malloc(sizeof(ea_owlvit_port_t));
		EA_R_ASSERT(owlvit_ctx->owlvit_image_out != NULL);
		memset(owlvit_ctx->owlvit_image_out, 0, sizeof(ea_owlvit_port_t));
		snprintf(owlvit_ctx->owlvit_image_out->port_name, MAX_TEXT_STRLEN, "%s", owlvit_ctx->owlvit_image->out_info->name);
		owlvit_ctx->owlvit_image_out->port = ea_tensor_new(owlvit_ctx->owlvit_image->out_info->dtype,
							owlvit_ctx->owlvit_image->out_info->shape,
							owlvit_ctx->owlvit_image->out_info->pitch);
		EA_R_ASSERT(owlvit_ctx->owlvit_image_out->port != NULL);

		memset(&owlvit_text_params, 0, sizeof(ea_owlvit_text_params_t));
		owlvit_text_params.log_level = params->log_level;
		owlvit_text_params.model_path = params->text_model_path;
		owlvit_text_params.token_embed_weight_path = params->token_embed_weight_path;
		owlvit_text_params.token_in_name = OWLVIT_ENC_TEXT_IN0_NAME;
		owlvit_text_params.att_mask_in_name = OWLVIT_ENC_TEXT_IN1_NAME;
		owlvit_text_params.token_embed_in_name = OWLVIT_ENC_TEXT_IN2_NAME;
		owlvit_text_params.text_features_out_name = OWLVIT_ENC_TEXT_OUT_NAME;
		owlvit_text_params.max_batch_num = owlvit_ctx->token_count;

		owlvit_ctx->owlvit_text = ea_owlvit_text_enc_init(&owlvit_text_params);
		EA_R_ASSERT(owlvit_ctx->owlvit_text != NULL);
		// OWLViT text input
		owlvit_ctx->owlvit_text_in = (ea_owlvit_port_t *)malloc(sizeof(ea_owlvit_port_t));
		EA_R_ASSERT(owlvit_ctx->owlvit_text_in != NULL);
		memset(owlvit_ctx->owlvit_text_in, 0, sizeof(ea_owlvit_port_t));
		snprintf(owlvit_ctx->owlvit_text_in->port_name, MAX_TEXT_STRLEN, "%s", owlvit_ctx->owlvit_text->in_info->name);
		owlvit_ctx->owlvit_text_in->port = ea_tensor_new(owlvit_ctx->owlvit_text->in_info->dtype,
							owlvit_ctx->owlvit_text->in_info->shape,
							owlvit_ctx->owlvit_text->in_info->pitch);
		EA_R_ASSERT(owlvit_ctx->owlvit_text_in->port);
		ea_tensor_set_data_format(owlvit_ctx->owlvit_text_in->port, &owlvit_ctx->owlvit_text->in_info->data_format);
		// OWLViT text output
		owlvit_ctx->owlvit_text_out = (ea_owlvit_port_t *)malloc(sizeof(ea_owlvit_port_t));
		EA_R_ASSERT(owlvit_ctx->owlvit_text_out != NULL);
		memset(owlvit_ctx->owlvit_text_out, 0, sizeof(ea_owlvit_port_t));
		snprintf(owlvit_ctx->owlvit_text_out->port_name, MAX_TEXT_STRLEN, "%s", owlvit_ctx->owlvit_text->out_info->name);
		owlvit_ctx->owlvit_text_out->port = ea_tensor_new(owlvit_ctx->owlvit_text->out_info->dtype,
							owlvit_ctx->owlvit_text->out_info->shape,
							owlvit_ctx->owlvit_text->out_info->pitch);
		EA_R_ASSERT(owlvit_ctx->owlvit_text_out->port != NULL);

		memset(&owlvit_post_params, 0, sizeof(ea_owlvit_nms_params_t));
		owlvit_post_params.log_level = params->log_level;
		owlvit_post_params.model_path = params->post_model_path;
		owlvit_post_params.enable_bbox_graph = 1;
		owlvit_post_params.image_embeds_in_name = OWLVIT_ENC_IMAGE_OUT_NAME;
		owlvit_post_params.token_in_name = OWLVIT_ENC_TEXT_IN0_NAME;
		owlvit_post_params.text_features_in_name = OWLVIT_ENC_TEXT_OUT_NAME;
		owlvit_post_params.logits_out_name = OWLVIT_PREDICTOR_OUT0_NAME;
		owlvit_post_params.boxes_out_name = OWLVIT_PREDICTOR_OUT1_NAME;

		owlvit_ctx->owlvit_post = ea_owlvit_nms_init(&owlvit_post_params);
		EA_R_ASSERT(owlvit_ctx->owlvit_post != NULL);

		// OWLViT nms input
		owlvit_ctx->owlvit_post_in = (ea_owlvit_port_t *)malloc(3 * sizeof(ea_owlvit_port_t));
		EA_R_ASSERT(owlvit_ctx->owlvit_post_in != NULL);
		memset(owlvit_ctx->owlvit_post_in, 0, 3 * sizeof(ea_owlvit_port_t));
		// OWLViT nms output
		owlvit_ctx->owlvit_post_out = (ea_owlvit_port_t *)malloc(2 * sizeof(ea_owlvit_port_t));
		EA_R_ASSERT(owlvit_ctx->owlvit_post_out != NULL);
		memset(owlvit_ctx->owlvit_post_out, 0, 2 * sizeof(ea_owlvit_port_t));
		for (int i = 0; i < 2; i++) {
			snprintf(owlvit_ctx->owlvit_post_out[i].port_name, MAX_TEXT_STRLEN, "%s", owlvit_ctx->owlvit_post->out_info[i].name);
			owlvit_ctx->owlvit_post_out[i].port = ea_tensor_new(owlvit_ctx->owlvit_post->out_info[i].dtype,
							owlvit_ctx->owlvit_post->out_info[i].shape,
							owlvit_ctx->owlvit_post->out_info[i].pitch);
			EA_R_ASSERT(owlvit_ctx->owlvit_post_out[i].port != NULL);
		}

		owlvit_ctx->owlvit_tokenizer.enable_adaptive_truncation = 1;
		owlvit_ctx->owlvit_tokenizer.in_token_maxlen = owlvit_ctx->owlvit_text->in_info->shape[EA_W];
		owlvit_ctx->owlvit_tokenizer.token_cls = cls;
		owlvit_ctx->owlvit_tokenizer.token_sep = seq;
		owlvit_ctx->owlvit_tokenizer.batch = owlvit_ctx->token_count;
		owlvit_ctx->owlvit_tokenizer.pitch = owlvit_ctx->owlvit_text->in_info->pitch;
		hf_tokenizer = init_owlvit_tokenizer(params->vocab_path);
		EA_R_ASSERT(hf_tokenizer != NULL);
	} while (0);

	if (rval < 0) {
		if (owlvit_ctx->owlvit_image_in) {
			if (owlvit_ctx->owlvit_image_in->port != NULL) {
				ea_tensor_free(owlvit_ctx->owlvit_image_in->port);
				owlvit_ctx->owlvit_image_in->port = NULL;
			}
			free(owlvit_ctx->owlvit_image_in);
			owlvit_ctx->owlvit_image_in = NULL;
		}
		if (owlvit_ctx->owlvit_image_out) {
			if (owlvit_ctx->owlvit_image_out->port != NULL) {
				ea_tensor_free(owlvit_ctx->owlvit_image_out->port);
				owlvit_ctx->owlvit_image_out->port = NULL;
			}
			free(owlvit_ctx->owlvit_image_out);
			owlvit_ctx->owlvit_image_out = NULL;
		}
		if (owlvit_ctx->owlvit_text_in) {
			if (owlvit_ctx->owlvit_text_in->port) {
				ea_tensor_free(owlvit_ctx->owlvit_text_in->port);
				owlvit_ctx->owlvit_text_in->port = NULL;
			}
			free(owlvit_ctx->owlvit_text_in);
			owlvit_ctx->owlvit_text_in = NULL;
		}
		if (owlvit_ctx->owlvit_text_out) {
			if (owlvit_ctx->owlvit_text_out->port != NULL) {
				ea_tensor_free(owlvit_ctx->owlvit_text_out->port);
				owlvit_ctx->owlvit_text_out->port = NULL;
			}
			free(owlvit_ctx->owlvit_text_out);
			owlvit_ctx->owlvit_text_out = NULL;
		}
		if (owlvit_ctx->owlvit_post_in) {
			for (int i = 0; i < 3; i++) {
				if (owlvit_ctx->owlvit_post_in[i].port != NULL) {
					ea_tensor_free(owlvit_ctx->owlvit_post_in[i].port);
					owlvit_ctx->owlvit_post_in[i].port = NULL;
				}
			}
			free(owlvit_ctx->owlvit_post_in);
			owlvit_ctx->owlvit_post_in = NULL;
		}
		if (owlvit_ctx->owlvit_post_out) {
			for (int i = 0; i < 2; i++) {
				if (owlvit_ctx->owlvit_post_out[i].port != NULL) {
					ea_tensor_free(owlvit_ctx->owlvit_post_out[i].port);
					owlvit_ctx->owlvit_post_out[i].port = NULL;
				}
			}
			free(owlvit_ctx->owlvit_post_out);
			owlvit_ctx->owlvit_post_out = NULL;
		}
		deinit_string_partition(owlvit_ctx);
	}

	return rval;
}

static void owlvit_deinit(owlvit_ctx_t *owlvit_ctx)
{
	if (owlvit_ctx) {
		if (owlvit_ctx->owlvit_image_in) {
			if (owlvit_ctx->owlvit_image_in->port != NULL) {
				ea_tensor_free(owlvit_ctx->owlvit_image_in->port);
				owlvit_ctx->owlvit_image_in->port = NULL;
			}
			free(owlvit_ctx->owlvit_image_in);
			owlvit_ctx->owlvit_image_in = NULL;
		}
		if (owlvit_ctx->owlvit_image_out) {
			if (owlvit_ctx->owlvit_image_out->port != NULL) {
				ea_tensor_free(owlvit_ctx->owlvit_image_out->port);
				owlvit_ctx->owlvit_image_out->port = NULL;
			}
			free(owlvit_ctx->owlvit_image_out);
			owlvit_ctx->owlvit_image_out = NULL;
		}
		if (owlvit_ctx->owlvit_text_in) {
			if (owlvit_ctx->owlvit_text_in->port) {
				ea_tensor_free(owlvit_ctx->owlvit_text_in->port);
				owlvit_ctx->owlvit_text_in->port = NULL;
			}
			free(owlvit_ctx->owlvit_text_in);
			owlvit_ctx->owlvit_text_in = NULL;
		}
		if (owlvit_ctx->owlvit_text_out) {
			if (owlvit_ctx->owlvit_text_out->port != NULL) {
				ea_tensor_free(owlvit_ctx->owlvit_text_out->port);
				owlvit_ctx->owlvit_text_out->port = NULL;
			}
			free(owlvit_ctx->owlvit_text_out);
			owlvit_ctx->owlvit_text_out = NULL;
		}
		if (owlvit_ctx->owlvit_post_in) {
			for (int i = 0; i < 3; i++) {
				if (owlvit_ctx->owlvit_post_in[i].port != NULL) {
					ea_tensor_free(owlvit_ctx->owlvit_post_in[i].port);
					owlvit_ctx->owlvit_post_in[i].port = NULL;
				}
			}
			free(owlvit_ctx->owlvit_post_in);
			owlvit_ctx->owlvit_post_in = NULL;
		}
		if (owlvit_ctx->owlvit_post_out) {
			for (int i = 0; i < 2; i++) {
				if (owlvit_ctx->owlvit_post_out[i].port != NULL) {
					ea_tensor_free(owlvit_ctx->owlvit_post_out[i].port);
					owlvit_ctx->owlvit_post_out[i].port = NULL;
				}
			}
			free(owlvit_ctx->owlvit_post_out);
			owlvit_ctx->owlvit_post_out = NULL;
		}
		deinit_string_partition(owlvit_ctx);
		ea_owlvit_image_enc_deinit(owlvit_ctx->owlvit_image);
		ea_owlvit_text_enc_deinit(owlvit_ctx->owlvit_text);
		ea_owlvit_nms_deinit(owlvit_ctx->owlvit_post);
		cv_env_deinit(owlvit_ctx);
	}
	EA_LOG_NOTICE("owlvit_deinit\n");
}

static int owlvit_draw_result(owlvit_ctx_t *owlvit_ctx)
{
	int rval = 0;
	char text[MAX_TEXT_STRLEN];
	int draw_num = 0;
	float x_offset = 0, y_offset = 0, width = 0, height = 0;
	unsigned long start_time = ea_gettime_us();

	do {
		EA_R_ASSERT(owlvit_ctx != NULL);

		draw_num = owlvit_ctx->result->valid_det_count;
		if (draw_num <= 0) {
			break;
		}

		auto display_params = ea_display_obj_params(owlvit_ctx->display);
		display_params->obj_win_w = owlvit_ctx->width;
		display_params->obj_win_h = owlvit_ctx->height;
		display_params->text_color = EA_16_COLORS_WHITE;

		const bool is_small_window = display_params->dis_win_w < 800;
		display_params->border_thickness = is_small_window ? 2 : 5;
		display_params->font_size = is_small_window ? 18 : 32;

		const float roi_w = owlvit_ctx->roi.w;
		const float roi_h = owlvit_ctx->roi.h;
		const float roi_x = static_cast<float>(owlvit_ctx->roi.x);
		const float roi_y = static_cast<float>(owlvit_ctx->roi.y);
		const float max_width = display_params->obj_win_w;
		const float max_height = display_params->obj_win_h;

		for (int i = 0; i < draw_num; i++) {
			const auto& detection = owlvit_ctx->result->detections[i];
			x_offset = detection.xs * roi_w + roi_x;
			y_offset = detection.ys * roi_h + roi_y;
			width = detection.w * roi_w;
			height = detection.h * roi_h;

			EA_LOG_DEBUG("x_offset: %f, y_offset: %f, width: %f, height: %f, max_width: %f, max_height: %f\n",
						x_offset, y_offset, width, height, max_width, max_height);

			if ((x_offset + width) > max_width || (y_offset + height) > max_height) {
				continue;
			}

			snprintf(text, MAX_TEXT_STRLEN, "%s", detection.label);
			display_params->box_color = static_cast<ea_16_colors_t>(detection.id % EA_16_COLORS_MAX_NUM);
			ea_display_set_textbox(owlvit_ctx->display, text, x_offset, y_offset, width, height);
		}

		EA_LOG_DEBUG("OWLViT owlvit_draw_result time: %ld us\n", ea_gettime_us() - start_time);
	} while (0);

	return rval;
}

static int owlvit_text_encoder(owlvit_ctx_t *owlvit_ctx)
{
	int rval = EA_SUCCESS;
	uint16_t *text_input = NULL;
	ea_owlvit_text_enc_t *owlvit_text_net = owlvit_ctx->owlvit_text;

	do {
		text_input = (uint16_t *)ea_tensor_data(owlvit_ctx->owlvit_text_in->port);
		EA_R_OK(encode_owlvit_tokenizer(hf_tokenizer, &owlvit_ctx->owlvit_tokenizer, (const char **)owlvit_ctx->text, text_input));

		EA_R_OK(ea_tensor_sync_cache(owlvit_ctx->owlvit_text_in->port, EA_CPU, EA_VP));
		EA_R_OK(ea_owlvit_text_enc_inf(owlvit_text_net, owlvit_ctx->owlvit_text_in, owlvit_ctx->owlvit_text_out, owlvit_ctx->token_count));
		EA_LOG_NOTICE("OWLViT text encoder VP times: %lu us\n", owlvit_text_net->inf_vp_time);
	} while (0);

	return rval;
}

static inline __fp16 sigmoid_fp16(__fp16 x)
{
	const float x_f32 = (float)x;
	const float abs_x = fabsf(x_f32);

	if (abs_x > 8.0f) {
		return x_f32 > 0.0f ? 1.0f : 0.0f;
	}

	const float t = 1.0f + abs_x * 0.5f;
	const float y = 1.0f / (1.0f + t * t);
	const float result = x_f32 > 0.0f ? 1.0f - y : y;

	return (__fp16)result;
}

static int owlvit_get_bbox(owlvit_ctx_t *owlvit_ctx, int token_index)
{
	int rval = EA_SUCCESS;
	int i = 0, j = 0;
	int total_det_count = 0;
	float x = 0.0f, y = 0.0f, center_x = 0.0f, center_y = 0.0f, width = 0.0f, height = 0.0f;
	__fp16 *logits = NULL;
	uint8_t *bbox_addr = NULL;
	uint64_t bbox_pitch = 0;
	__fp16 *fp16_line_addr = NULL;

	do {
		EA_R_ASSERT(owlvit_ctx != NULL);
		EA_R_ASSERT(token_index < owlvit_ctx->token_count);

		EA_R_OK(ea_tensor_sync_cache(owlvit_ctx->owlvit_post_out[0].port, EA_VP, EA_CPU));
		logits = (__fp16 *)ea_tensor_data(owlvit_ctx->owlvit_post_out[0].port);
		EA_R_ASSERT(logits != NULL);

		const int tensor_width = (int)ea_tensor_shape(owlvit_ctx->owlvit_post_out[0].port)[EA_W];
		const __fp16 threshold = owlvit_ctx->threshold;
		det_idx_t *det_idxs = owlvit_ctx->result->det_idxs;

		for (i = 0; i < tensor_width && total_det_count < MAX_BOX_NUM; i++) {
			const __fp16 sigmoid_val = sigmoid_fp16(logits[i]);

			if (sigmoid_val >= threshold) {
				EA_LOG_DEBUG("\tBBoxes index[%d]: score: %f\n", i, sigmoid_val);
				det_idxs[total_det_count].det_idx = i;
				det_idxs[total_det_count].score = sigmoid_val;
				total_det_count++;
			}
		}

		if (total_det_count >= MAX_BOX_NUM) {
			EA_LOG_NOTICE("The maximum number of detections per frame shall not exceed %d, please reset the detection threshold.\n", MAX_BOX_NUM);
			break;
		}

		EA_R_OK(ea_tensor_sync_cache(owlvit_ctx->owlvit_post_out[1].port, EA_VP, EA_CPU));
		bbox_addr = (uint8_t *)ea_tensor_data(owlvit_ctx->owlvit_post_out[1].port);
		EA_R_ASSERT(bbox_addr != NULL);
		bbox_pitch = ea_tensor_pitch(owlvit_ctx->owlvit_post_out[1].port);

		if (total_det_count == 0) {
			break;
		}

		const int tensor_height = (int)ea_tensor_shape(owlvit_ctx->owlvit_post_out[1].port)[EA_H];

		for (j = 0; j < total_det_count && owlvit_ctx->result->valid_det_count < MAX_BOX_NUM; j++) {
			const int det_idx = owlvit_ctx->result->det_idxs[j].det_idx;

			if (det_idx < 0 || det_idx >= tensor_height) {
				continue;
			}

			fp16_line_addr = (__fp16 *)(bbox_addr + bbox_pitch * det_idx);
			center_x = (float)(*(fp16_line_addr + 0));
			center_y = (float)(*(fp16_line_addr + 1));
			width = (float)(*(fp16_line_addr + 2));
			height = (float)(*(fp16_line_addr + 3));
			x = OWLVIT_MAX(center_x - (width * 0.5f), 0.0f);
			y = OWLVIT_MAX(center_y - (height * 0.5f), 0.0f);

			if (width <= 0.0f || height <= 0.0f) {
				continue;
			}
			EA_LOG_DEBUG("Bboxes coordinates: x: %f, y: %f, w: %f, h: %f\n", x, y, width, height);
			const int result_idx = owlvit_ctx->result->valid_det_count;
			owlvit_ctx->result->detections[result_idx].id = token_index;
			owlvit_ctx->result->detections[result_idx].score = owlvit_ctx->result->det_idxs[j].score;
			owlvit_ctx->result->detections[result_idx].xs = x;
			owlvit_ctx->result->detections[result_idx].ys = y;
			owlvit_ctx->result->detections[result_idx].w = width;
			owlvit_ctx->result->detections[result_idx].h = height;
			snprintf(owlvit_ctx->result->detections[result_idx].label, MAX_TEXT_STRLEN, "%s", owlvit_ctx->text[token_index]);

			owlvit_ctx->result->valid_det_count++;
		}
	} while (0);

	return rval;
}

static int owlvit_nms(owlvit_ctx_t *owlvit_ctx)
{
	int rval = EA_SUCCESS;
	ea_tensor_t *token_tensor = NULL;
	ea_tensor_t *feature_tensor = NULL;
	ea_owlvit_nms_t *owlvit_post_net = owlvit_ctx->owlvit_post;

	do {
		snprintf(owlvit_ctx->owlvit_post_in[0].port_name, MAX_TEXT_STRLEN, "%s", OWLVIT_ENC_IMAGE_OUT_NAME);
		owlvit_ctx->owlvit_post_in[0].port = ea_tensor_new_from_other(owlvit_ctx->owlvit_image_out->port, 0);
		EA_R_ASSERT(owlvit_ctx->owlvit_post_in[0].port != NULL);

		snprintf(owlvit_ctx->owlvit_post_in[1].port_name, MAX_TEXT_STRLEN, "%s", OWLVIT_ENC_TEXT_IN0_NAME);
		snprintf(owlvit_ctx->owlvit_post_in[2].port_name, MAX_TEXT_STRLEN, "%s", OWLVIT_ENC_TEXT_OUT_NAME);

		for (int i = 0; i < owlvit_ctx->token_count; i++) {
			token_tensor = ea_tensor_new_from_other_sub(owlvit_ctx->owlvit_text_in->port, i, i+1);
			EA_R_ASSERT(token_tensor != NULL);
			feature_tensor = ea_tensor_new_from_other_sub(owlvit_ctx->owlvit_text_out->port, i, i+1);
			EA_R_ASSERT(feature_tensor != NULL);

			owlvit_ctx->owlvit_post_in[1].port = ea_tensor_new_from_other(token_tensor, 0);
			EA_R_ASSERT(owlvit_ctx->owlvit_post_in[1].port != NULL);
			owlvit_ctx->owlvit_post_in[2].port = ea_tensor_new_from_other(feature_tensor, 0);
			EA_R_ASSERT(owlvit_ctx->owlvit_post_in[2].port != NULL);

			EA_R_OK(ea_owlvit_nms_inf(owlvit_post_net, owlvit_ctx->owlvit_post_in, owlvit_ctx->owlvit_post_out));
			EA_R_OK(owlvit_get_bbox(owlvit_ctx, i));

			ea_tensor_free(token_tensor);
			token_tensor = NULL;
			ea_tensor_free(feature_tensor);
			feature_tensor = NULL;
			ea_tensor_free(owlvit_ctx->owlvit_post_in[1].port);
			owlvit_ctx->owlvit_post_in[1].port = NULL;
			ea_tensor_free(owlvit_ctx->owlvit_post_in[2].port);
			owlvit_ctx->owlvit_post_in[2].port = NULL;
		}
		ea_tensor_free(owlvit_ctx->owlvit_post_in[0].port);
		owlvit_ctx->owlvit_post_in[0].port = NULL;
		EA_R_BREAK();
	} while (0);

	if (rval < 0) {
		if (token_tensor != NULL) {
			ea_tensor_free(token_tensor);
			token_tensor = NULL;
		}
		if (feature_tensor != NULL) {
			ea_tensor_free(feature_tensor);
			feature_tensor = NULL;
		}
	}

	return rval;
}

static int owlvit_image_encoder(owlvit_ctx_t *owlvit_ctx, ea_img_resource_data_t *data)
{
	int rval = EA_SUCCESS;
	ea_tensor_t *tmp_tensor = NULL;
	ea_owlvit_image_enc_t *owlvit_image_net = owlvit_ctx->owlvit_image;

	do {
		EA_R_OK(ea_img_resource_hold_data(owlvit_ctx->img_resource, data));

		if (owlvit_ctx->mode == 1 && data->tensor_group == NULL) {
			EA_LOG_NOTICE("All files are handled\n");
			break;
		}

		const size_t *tensor_shape = ea_tensor_shape(data->tensor_group[0]);
		owlvit_ctx->height = tensor_shape[EA_H];
		owlvit_ctx->width = tensor_shape[EA_W];

		const int crop_size = (owlvit_ctx->width < owlvit_ctx->height) ? owlvit_ctx->width : owlvit_ctx->height;
		owlvit_ctx->roi = (ea_roi_t){
			.x = (owlvit_ctx->width - crop_size) / 2,
			.y = (owlvit_ctx->height - crop_size) / 2,
			.w = crop_size,
			.h = crop_size
		};

		if (owlvit_ctx->mode == 0) {
			RVAL_ASSERT(data->tensor_group != NULL && data->tensor_num >= 1);
			tmp_tensor = ea_tensor_new_from_other_roi(data->tensor_group[0], 0, 0, &owlvit_ctx->roi);
			EA_R_ASSERT(tmp_tensor != NULL);
			EA_R_OK(ea_cvt_color_resize(tmp_tensor, owlvit_ctx->owlvit_image_in->port,
				EA_COLOR_YUV2RGB_NV12, owlvit_ctx->prep_device_id));
		} else {
			const size_t tmp_shape[4] = {
				tensor_shape[EA_N],
				tensor_shape[EA_C],
				(size_t)owlvit_ctx->roi.h,
				(size_t)owlvit_ctx->roi.w
			};

			tmp_tensor = ea_tensor_new(ea_tensor_dtype(data->tensor_group[0]), tmp_shape, 0);
			RVAL_ASSERT(tmp_tensor != NULL);

			RVAL_OK(ea_crop_resize(&data->tensor_group[0], 1, &tmp_tensor, 1, &owlvit_ctx->roi,
				EA_TENSOR_COLOR_MODE_BGR, owlvit_ctx->prep_device_id));
			EA_R_OK(ea_cvt_color_resize(tmp_tensor, owlvit_ctx->owlvit_image_in->port,
				EA_COLOR_BGR2RGB, owlvit_ctx->prep_device_id));
		}

		if (owlvit_ctx->prep_device_id == EA_CPU) {
			ea_tensor_sync_cache(owlvit_ctx->owlvit_image_in->port, EA_CPU, EA_VP);
		}

		EA_R_OK(ea_owlvit_image_enc_inf(owlvit_image_net, owlvit_ctx->owlvit_image_in,
			owlvit_ctx->owlvit_image_out, 1));
		EA_LOG_NOTICE("OWLViT image encoder VP times: %lu us\n", owlvit_image_net->inf_vp_time);

		if (tmp_tensor != NULL) {
			ea_tensor_free(tmp_tensor);
			tmp_tensor = NULL;
		}
	} while(0);

	if (rval < 0 && tmp_tensor != NULL) {
		ea_tensor_free(tmp_tensor);
	}

	return rval;
}

static int owlvit_run_loop(owlvit_ctx_t *owlvit_ctx)
{
	int rval = EA_SUCCESS;
	ea_img_resource_data_t data;

	do {
		EA_R_ASSERT(owlvit_ctx != NULL);

		EA_R_OK(owlvit_text_encoder(owlvit_ctx));
		while (owlvit_ctx->sig_flag == 0) {
			memset(&data, 0, sizeof(ea_img_resource_data_t));
			memset(owlvit_ctx->result, 0, sizeof(owlvit_det_result_t));
			EA_R_OK(owlvit_image_encoder(owlvit_ctx, &data));

			if (owlvit_ctx->mode == 1 && data.tensor_group == NULL) {
				break;
			}

			EA_R_OK(owlvit_nms(owlvit_ctx));
			EA_R_OK(owlvit_draw_result(owlvit_ctx));

			if (owlvit_ctx->mode == 0) {
				EA_R_OK(ea_display_refresh(owlvit_ctx->display, NULL));
			} else {
				EA_R_OK(ea_display_refresh(owlvit_ctx->display, (void *)data.tensor_group[0]));
			}

			EA_R_OK(ea_img_resource_drop_data(owlvit_ctx->img_resource, &data));
		}

		EA_R_BREAK();
	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	owlvit_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;
	owlvit_params_t params;
	owlvit_det_result_t owlvit_det_result;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&owlvit_ctx, 0, sizeof(owlvit_ctx_t));
	memset(&owlvit_det_result, 0, sizeof(owlvit_det_result_t));

	do {
		owlvit_ctx.result = &owlvit_det_result;
		EA_R_OK(init_param(argc, argv, &params));
		EA_R_OK(owlvit_init(&owlvit_ctx, &params));
		EA_R_OK(owlvit_run_loop(&owlvit_ctx));
	} while (0);

	owlvit_deinit(&owlvit_ctx);

	return rval;
}
