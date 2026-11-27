/*******************************************************************************
 * test_clip_live.cpp
 *
 * History:
 *  2024/10/11  - [Ying-Jie Xue] created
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


#include <cstdint>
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
#include "clip_tokenizer.hpp"
#include <eazyai_postprocess.h>

#define MAX_PATH_STRLEN            (256)
#define MAX_TEXT_STRLEN            (1024)
#define MATCH_RESULT1              "Match Successful"
#define MATCH_RESULT2              "Match Failure"

#define NO_ARG 0
#define HAS_ARG 1

enum {
	DRAW_MODE_VOUT = 0,
	DRAW_MODE_STREAM,
	DRAW_MODE_FILE,
};

typedef struct clip_params_s {
	char image_model_path[MAX_PATH_STRLEN];
	char text_model_path[MAX_PATH_STRLEN];
	char vocab_path[MAX_PATH_STRLEN];
	char text_embedded_weight_path[MAX_PATH_STRLEN];
	char text[MAX_TEXT_STRLEN];
	char images_path[MAX_PATH_STRLEN];
	char output_dir[MAX_PATH_STRLEN];

	int mode;
	int draw_mode;
	int stream_id;
	int canvas_id;
	float threshold;
	int log_level;
	uint8_t empty_embedded_weight;
} clip_params_t;

typedef struct clip_ctx_s {
	int sig_flag;
	char **text;
	float threshold;
	int mode;
	int draw_mode;

	ea_clip_image_enc_t *clip_image;
	ea_clip_port_t *clip_image_in;
	ea_clip_port_t *clip_image_out;
	ea_clip_text_enc_t *clip_text;
	ea_clip_port_t *clip_text_in;
	ea_clip_port_t *clip_text_out;
	clip_tokenizer_t clip_tokenizer;
	ea_img_resource_t *img_resource;
	ea_display_t *display;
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
	{"text_embedded_weight_path", HAS_ARG, 0, OPTION_TEXT_EMBEDDED_WEIGHT_PATH},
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
	{"", "\tSpecify the path of clip image encoder model."},
	{"", "\tSpecify the path of clip text encoder model."},
	{"", "Specify the path of clip text content embedded weight"},
	{"", "\t\tSpecify the path of clip vocab."},
	{"", "\t\tSpecify the text content for input."},
	{"", "\t\tSpecify the path of image files in file mode."},
	{"", "\t\tPath to contain output file in file mode."},
	{"", "\t\tRun mode: (0 = live), (1 = file). Default is live mode."},
	{"", "\t\tDraw mode: 0=Draw on VOUT, 1=Draw on Stream. Default is draw on Stream."},
	{"", "\t\tSet live overlay display stream id, [0~8]"},
	{"", "\t\tSet live input data source canvas id"},
	{"", "\t\tSpecify the threshold value of object. The default value is 0.28."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
};

static void usage(void)
{
	printf("\ntest_clip_live usage:\n");
	printf("\tThis is a text match image APP based on CLIP, which can match frame image through a single text "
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
			"test_clip_live --img_enc_model clip_image_encoder.bin --text_enc_model clip_text_encoder.bin "
			"--text_embedded_weight_path token_embedded_weight.bin -v tokenizer.json -s 0.30 -t \"a photo of dog\" \n"
			);
}

static int parse_param(int argc, char **argv, clip_params_t *params)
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
			case 'v':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of CLIP vocab.txt is empty\n");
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

static int init_param(int argc, char **argv, clip_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(clip_params_t));
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->threshold = 0.28f;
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
				EA_LOG_ERROR("input_dir/output_dir should not be empty in file mode !\n");
				rval = -1;
				break;
			}
		}

		EA_LOG_NOTICE("live parameters:\n");
		EA_LOG_NOTICE("\tThe path of clip_image_encoder model: %s\n", params->image_model_path);
		EA_LOG_NOTICE("\tThe path of clip_text_encoder model: %s\n", params->text_model_path);
		if (params->empty_embedded_weight) {
			EA_LOG_NOTICE("\tThe path of clip text embedded weight : %s\n", params->text_embedded_weight_path);
		}
		EA_LOG_NOTICE("\tThe path of the text: %s\n", params->text);
		EA_LOG_NOTICE("\tThe path of the vocab: %s\n", params->vocab_path);
		if (params->draw_mode != DRAW_MODE_VOUT && params->draw_mode != DRAW_MODE_STREAM) {
			EA_LOG_NOTICE("\tThe path of the images: %s\n", params->images_path);
			EA_LOG_NOTICE("\tThe path of the image detect result file: %s\n", params->output_dir);
		}
		EA_LOG_NOTICE("\tThe mode value of CLIP: %d\n", params->mode);
		EA_LOG_NOTICE("\tDraw mode: %d (0=VOUT, 1=Stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tStream ID: %d \n", params->stream_id);
		EA_LOG_NOTICE("\tCanvas ID: %d \n", params->canvas_id);
		EA_LOG_NOTICE("\tThe threshold value of CLIP: %f\n", params->threshold);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
	} while (0);

	return rval;
}

static int cv_env_init(clip_ctx_t *owlvit_ctx, clip_params_t *params)
{
	int rval = 0;
	int features = 0;
	int env_ret = 0;

	do {
		EA_R_ASSERT(owlvit_ctx != NULL);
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

static void cv_env_deinit(clip_ctx_t *owlvit_ctx)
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

static int clip_init(clip_ctx_t *clip_ctx, clip_params_t *params)
{
	int rval = 0;
	ea_clip_image_params_t clip_image_params;
	ea_clip_text_params_t clip_text_params;

	do {
		EA_R_ASSERT(clip_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		EA_R_OK(cv_env_init(clip_ctx, params));
		clip_ctx->threshold = params->threshold * 100;
		clip_ctx->mode = params->mode;
		clip_ctx->draw_mode = params->draw_mode;
		clip_ctx->text = (char **)malloc(sizeof(char*));
		clip_ctx->text[0] = strdup(params->text);

		memset(&clip_image_params, 0, sizeof(ea_clip_image_params_t));
		clip_image_params.log_level = params->log_level;
		clip_image_params.model_path = params->image_model_path;
		clip_image_params.max_batch_num = 1;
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
		cv_env_deinit(clip_ctx);
	}
	EA_LOG_NOTICE("clip_deinit\n");
}

static int clip_image_encoder(clip_ctx_t *clip_ctx, ea_img_resource_data_t *data)
{
	int rval = EA_SUCCESS;
	int crop_size = 0;
	ea_tensor_t *tmp_tensor = NULL;
	size_t tmp_shape[4] = {0};
	ea_roi_t roi;
	int height = 0, width = 0;
	ea_clip_image_enc_t *clip_image_net = clip_ctx->clip_image;

	do {
		height = ea_tensor_shape(data->tensor_group[0])[EA_H];
		width = ea_tensor_shape(data->tensor_group[0])[EA_W];
		memset(&roi, 0, sizeof(ea_roi_t));

		crop_size = (width < height) ? width : height;
		roi.h = crop_size;
		roi.w = crop_size;
		roi.x = (width - crop_size) / 2;
		roi.y = (height - crop_size) / 2;

		if (clip_ctx->mode == 0) {
			RVAL_ASSERT(data->tensor_group != NULL);
			RVAL_ASSERT(data->tensor_num >= 1);
			tmp_tensor = ea_tensor_new_from_other_roi(data->tensor_group[0], 0, 0, &roi);
			EA_R_ASSERT(tmp_tensor != NULL);
			EA_R_OK(ea_cvt_color_resize(tmp_tensor, clip_ctx->clip_image_in->port, EA_COLOR_YUV2RGB_NV12, EA_VP));
		} else {
			tmp_shape[EA_N] = ea_tensor_shape(data->tensor_group[0])[EA_N];
			tmp_shape[EA_C] = ea_tensor_shape(data->tensor_group[0])[EA_C];
			tmp_shape[EA_H] = roi.h;
			tmp_shape[EA_W] = roi.w;
			tmp_tensor = ea_tensor_new(ea_tensor_dtype(data->tensor_group[0]), tmp_shape, 0);
			RVAL_ASSERT(tmp_tensor != NULL);
			RVAL_OK(ea_crop_resize(&data->tensor_group[0], 1, &tmp_tensor, 1, &roi, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
			EA_R_OK(ea_cvt_color_resize(tmp_tensor, clip_ctx->clip_image_in->port, EA_COLOR_BGR2RGB, EA_VP));
		}

		EA_R_OK(ea_clip_image_enc_inf(clip_image_net, clip_ctx->clip_image_in, clip_ctx->clip_image_out, 1));
		EA_LOG_DEBUG("CLIP image encoder VP times: %lu us\n", clip_image_net->inf_vp_time);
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

static int clip_text_encoder(clip_ctx_t *clip_ctx)
{
	int rval = EA_SUCCESS;
	uint16_t *tokens_data = NULL;
	char cls[16] = "<|startoftext|>";
	char seq[14] = "<|endoftext|>";
	ea_clip_text_enc_t *clip_text_net = clip_ctx->clip_text;

	do {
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
		EA_LOG_DEBUG("CLIP text encoder VP times: %lu us\n", clip_text_net->inf_vp_time);
	} while (0);

	return rval;
}

static int clip_draw_result(clip_ctx_t *clip_ctx, float logits)
{
	int rval = 0;
	char text[MAX_TEXT_STRLEN] = {0};
	float plate_w = 0.45f;
	float plate_h = 0.15f;
	float plate_x = 0.05f;
	float plate_y = 0.05f;

	do {
		EA_R_ASSERT(clip_ctx != NULL);

		memset(text, 0, MAX_TEXT_STRLEN);

		ea_display_obj_params(clip_ctx->display)->obj_win_w = 1.0;
		ea_display_obj_params(clip_ctx->display)->obj_win_h = 1.0;
		ea_display_obj_params(clip_ctx->display)->text_background_color = EA_16_COLORS_GRAY;
		ea_display_obj_params(clip_ctx->display)->text_background_transparency = 128;
		if (ea_display_obj_params(clip_ctx->display)->dis_win_w < 800) {
			ea_display_obj_params(clip_ctx->display)->border_thickness = 2;
			ea_display_obj_params(clip_ctx->display)->font_size = 80;
		} else {
			ea_display_obj_params(clip_ctx->display)->border_thickness = 5;
			ea_display_obj_params(clip_ctx->display)->font_size = 100;
		}
		ea_display_obj_params(clip_ctx->display)->box_color = EA_16_COLORS_WHITE;
		ea_display_obj_params(clip_ctx->display)->text_color = EA_16_COLORS_RED;
		ea_display_obj_params(clip_ctx->display)->title_pos = EA_TITLE_POS_RIGHT;

		if (logits > clip_ctx->threshold) {
			EA_LOG_DEBUG("\tPicture text < %s > matching successful, logits: %f\n", clip_ctx->text[0], logits);
			snprintf(text, MAX_TEXT_STRLEN, "%s", MATCH_RESULT1);
		} else {
			EA_LOG_DEBUG("\tlogits: %f\n", logits);
			snprintf(text, MAX_TEXT_STRLEN, "%s", MATCH_RESULT2);
		}

		ea_display_set_textbox(clip_ctx->display, text, plate_x, plate_y, plate_w, plate_h);
	} while (0);

	return rval;
}

static int clip_feature_match(clip_ctx_t *clip_ctx)
{
	int rval = EA_SUCCESS;
	ea_postproc_tensor_t data1;
	ea_postproc_tensor_t data2;
	ea_postproc_tensor_t logits;

	do {
		for (int i = 0; i < 4; i++) {
			logits.shape[i] = 1;
		}
		logits.pitch = 0;
		logits.data_format = EA_P_F32;
		logits.p_buffer = (float *)malloc(logits.shape[2] * logits.shape[3] * sizeof(float));

		for (int i = 0; i < 4; i++) {
			data1.shape[i] = ea_tensor_shape(clip_ctx->clip_text_out->port)[i];
		}
		data1.p_buffer = (uint8_t *)ea_tensor_data(clip_ctx->clip_text_out->port);
		data1.data_format = EA_P_F32;
		data1.pitch = ea_tensor_pitch(clip_ctx->clip_text_out->port);

		EA_R_OK(ea_normalization_by_norm(&data1, &data1, EA_P_NORM_L2));

		for (int i = 0; i < 4; i++) {
			data2.shape[i] = ea_tensor_shape(clip_ctx->clip_image_out->port)[i];
		}
		data2.p_buffer = (uint8_t *)ea_tensor_data(clip_ctx->clip_image_out->port);
		data2.data_format = EA_P_F32;
		data2.pitch = ea_tensor_pitch(clip_ctx->clip_image_out->port);
		EA_R_OK(ea_normalization_by_norm(&data2, &data2, EA_P_NORM_L2));
		EA_R_OK(ea_matmul(&data1, &data2, &logits, 100.0f, 0, 1));
		EA_R_OK(clip_draw_result(clip_ctx, ((float *)logits.p_buffer)[0]));

		if (logits.p_buffer != NULL) {
			free(logits.p_buffer);
			logits.p_buffer = NULL;
		}
	} while (0);

	if (rval < 0) {
		if (logits.p_buffer != NULL) {
			free(logits.p_buffer);
			logits.p_buffer = NULL;
		}
	}

	return rval;
}

static int clip_run_loop(clip_ctx_t *clip_ctx)
{
	int rval = EA_SUCCESS;
	ea_img_resource_data_t data;

	do {
		EA_R_ASSERT(clip_ctx != NULL);

		EA_R_OK(clip_text_encoder(clip_ctx));

		while (clip_ctx->sig_flag == 0) {
			memset(&data, 0, sizeof(ea_img_resource_data_t));
			EA_R_OK(ea_img_resource_hold_data(clip_ctx->img_resource, &data));
			if (clip_ctx->mode == 1) {
				if (data.tensor_group == NULL) {
					break;
				}
			}
			EA_R_OK(clip_image_encoder(clip_ctx, &data));
			EA_R_OK(clip_feature_match(clip_ctx));

			if (clip_ctx->mode == 0) {
				EA_R_OK(ea_display_refresh(clip_ctx->display, (void *)(unsigned long)data.dsp_pts));
			} else {
				EA_R_OK(ea_display_refresh(clip_ctx->display, (void *)data.tensor_group[0]));
			}

			EA_R_OK(ea_img_resource_drop_data(clip_ctx->img_resource, &data));
		}

		EA_R_BREAK();
	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	clip_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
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
