/*******************************************************************************
 * test_yolo_world.cpp
 *
 * History:
 *  2024/07/09  - [Haopeng Wu] created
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

#include <cstring>
#include <fstream>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <signal.h>

#include <eazyai_io.h>
#include <eazyai_inf.h>

#define MAX_PATH_STRLEN      (256)
#define MAX_TOKEN_LENGTH     (77)
#define MAX_PORT_STRLEN      (128)
#define MAX_LABEL_COUNT      (200)
#define MAX_STR_LEN          (256)

#define YOLO_WORLD_TEXT_FEATURE_IN_NAME   "text_feature"
#define YOLO_WORLD_IMAGE_IN_NAME          "image"
#define YOLO_WORLD_BBOXES_SCORES_NAME     "bboxes_scores"

#define NO_ARG 0
#define HAS_ARG 1

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
};

enum {
	RUN_MODE_LIVE,
	RUN_MODE_FILE,
};

typedef struct yolo_world_roi_s {
	float x_start;
	float y_start;
	float width;
	float height;
} yolo_world_roi_t;

typedef struct yolo_world_params_s {
	char clip_text_enc_model_path[MAX_PATH_STRLEN];
	char clip_text_enc_vocab_path[MAX_PATH_STRLEN];
	char clip_text_enc_embedded_weight_path[MAX_PATH_STRLEN];
	char label_path[MAX_PATH_STRLEN];
	char text_feature_path[MAX_PATH_STRLEN];

	char yolo_world_model_path[MAX_PATH_STRLEN];
	char image_path[MAX_PATH_STRLEN];
	char output_dir[MAX_PATH_STRLEN];

	int run_mode;
	int draw_mode;
	int text_encode_mode;
	int stream_id;
	int canvas_id;
	float conf_threshold;
	float nms_threshold;
	uint32_t nvp_affinity;
	int top_k;
	uint32_t font_size;
	char font_path[MAX_PATH_STRLEN];
	int log_level;
} yolo_world_params_t;

typedef struct yolo_world_ctx_s {
	yolo_world_params_t params;

	int sig_flag;

	ea_clip_text_enc_t *clip_text_enc;
	ea_clip_port_t *clip_text_in;
	ea_clip_port_t *clip_text_out;
	ea_io_clip_bpe_t bpe;
	char clip_text_enc_vocab_path[MAX_PATH_STRLEN];
	int text_encode_mode;
	char text_feature_path[MAX_PATH_STRLEN];

	char labels[MAX_LABEL_COUNT][MAX_STR_LEN];
	int label_num;

	ea_img_resource_t *img_resource;
	ea_display_t *display;
	yolo_world_roi_t roi;

	ea_yolo_world_t *yolo_world;
	ea_yolo_world_port_t *text_feature_in;
	ea_yolo_world_port_t *image_in;
	ea_yolo_world_det_result_t result;
} yolo_world_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static yolo_world_ctx_t yolo_world_ctx;

static struct option long_options[] = {
	{"yolo_world_model", HAS_ARG, 0, 'p'},
	{"clip_text_enc_model", HAS_ARG, 0, 't'},
	{"clip_text_enc_vocab_path", HAS_ARG, 0, 'v'},
	{"clip_text_enc_embedded_weight", HAS_ARG, 0, 'w'},
	{"text_encode_mode", HAS_ARG, 0, 'e'},
	{"extra_text_feature_path", HAS_ARG, 0, 'E'},
	{"label_path", HAS_ARG, 0, 'f'},
	{"image_path", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"mode", HAS_ARG, 0, 'm'},
	{"draw_mode", HAS_ARG, 0, 'd'},
	{"stream_id", HAS_ARG, 0, 'S'},
	{"canvas_id", HAS_ARG, 0, 'C'},
	{"threshold", HAS_ARG, 0, 'c'},
	{"nvp_affinity", HAS_ARG, 0, 'n'},
	{"top_k", HAS_ARG, 0, 'k'},
	{"font_size", HAS_ARG, 0, 'z'},
	{"font_path", HAS_ARG, 0, 'a'},
	{"log_level", HAS_ARG, 0, 'l'},
	{0, 0, 0, 0}
};

static const char *short_options = "p:t:v:w:e:E:f:i:o:m:d:S:C:c:n:k:z:a:l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\tPath of yolo-world model."},
	{"", "\tPath of clip text encoder model."},
	{"", "\t\tPath of clip text encoder vocab."},
	{"", "\t\tSpecify the path of clip text content embedded weight"},
	{"", "\t\tText encoder mode: 0=Clip Text Encoder, 1=Use Extra Text Feature File. Default=0"},
	{"", "\t\tPath of extra text feature file, only for text_encode_mode=1."},
	{"", "\t\tPath of label txt."},
	{"", "\t\tPath of input image."},
	{"", "\t\tPath of folder saving output files."},
	{"", "\t\tRun mode: 0=live, 1=file. Default=0."},
	{"", "\t\tDraw mode: 0=Draw on VOUT, 1=Draw on Stream. Default=1."},
	{"", "\t\tStream ID to draw."},
	{"", "\t\tYUV canvas ID."},
	{"", "\t\tObject confidence threshold. Default=0.2."},
	{"", "\tSpecify NVP affinity for multi-core CVflow platform. Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... Default automatic allocation."},
	{"", "\t\tTop K detection results to show. Default=200."},
	{"", "\t\tFont sieze for drawing text."},
	{"", "\t\tPath of font file for drawing text."},
	{"", "\t\tLog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
};

static void usage(void)
{
	printf("\ntest_yolo_world usage:\n");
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
			"test_yolo_world -p yolo_world.bin -t clip_text_encode.bin "
			"-w token_embedded_weight.bin -v vocab.txt "
			"-i img/ -o output/ -f label.txt -m 1 -d 0 -e 0 "
			"-l 3 -c 0.3 \n");
}

static int parse_param(int argc, char **argv, yolo_world_params_t *params)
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
			case 'p':
				value = strlen(optarg);
				if (value == 0) {
					printf("Yolo world model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->yolo_world_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 't':
				value = strlen(optarg);
				if (value == 0) {
					printf("Clip text encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->clip_text_enc_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'v':
				value = strlen(optarg);
				if (value == 0) {
					printf("Vocab.txt file path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->clip_text_enc_vocab_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'w':
				value = strlen(optarg);
				if (value == 0) {
					printf("Clip text embedded weight path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->clip_text_enc_embedded_weight_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'e':
				value = atoi(optarg);
				if (value < 0 || value > 1) {
					printf("Text encode mode is wrong, %d, it should be 0 or 1.\n", value);
					rval = -1;
					break;
				}
				params->text_encode_mode = value;
				break;
			case 'E':
				value = strlen(optarg);
				if (value == 0) {
					printf("Text feature path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->text_feature_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'f':
				value = strlen(optarg);
				if (value == 0) {
					printf("Label file path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->label_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("Input image path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->image_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					printf("Output dir is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->output_dir, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'm':
				value = atoi(optarg);
				if (value < 0 || value > 1) {
					printf("Mode is wrong, %d, it should be 0 or 1.\n", value);
					rval = -1;
					break;
				}
				params->run_mode = value;
				break;
			case 'd':
				value = atoi(optarg);
				if (value < DRAW_MODE_VOUT || value > DRAW_MODE_STREAM) {
					printf("Draw mode is wrong, %d, it should be 0 or 1.\n", value);
					rval = -1;
					break;
				}
				params->draw_mode = value;
				break;
			case 'S':
				value = atoi(optarg);
				if (value > 8 || value < 0) {
					printf("Stream ID is wrong, %d, it should be (0 ~ 8).\n", value);
					rval = -1;
					break;
				}
				params->stream_id = value;
				break;
			case 'C':
				value = atoi(optarg);
				if (value < 0) {
					printf("Canvas ID [%d] cannot be less than 0.\n", value);
					rval =  -1;
					break;
				}
				params->canvas_id = value;
				printf("Input canvas id = %d\n", params->canvas_id);
				break;
			case 'c':
				fvalue = atof(optarg);
				if (fvalue < 0.0f || fvalue > 1.0f) {
					printf("Threshold is wrong, %f, it should be (0 ~ 1).\n", fvalue);
					rval = -1;
					break;
				}
				params->conf_threshold = fvalue;
				break;
			case 'n':
				value = strtoul(optarg, NULL, 0);
				params->nvp_affinity = value;
				break;
			case 'k':
				value = atoi(optarg);
				if (value < 1) {
					printf("Top K is wrong, %d, it should be (1 ~).\n", value);
					rval = -1;
					break;
				}
					params->top_k = value;
					break;
			case 'z':
				value = atoi(optarg);
				if (value < 1) {
					printf("Font size is wrong, %d, it should be (1 ~).\n", value);
					rval = -1;
					break;
				}
					params->font_size = value;
					break;
			case 'a':
				value = strlen(optarg);
				if (value == 0) {
					printf("Font path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->font_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'l':
				value = atoi(optarg);
				if (value < 0 || value > 4) {
					printf("Log level is wrong, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose.\n");
					rval = -1;
					break;
				}
				params->log_level = value;
				break;
			default:
				printf("Unknown option found: %c\n", ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, yolo_world_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(yolo_world_params_t));

	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->run_mode = RUN_MODE_LIVE;
	params->draw_mode = DRAW_MODE_STREAM;
	params->text_encode_mode = 0;
	params->conf_threshold = 0.2f;
	params->stream_id = 0;
	params->canvas_id = 1;
	params->top_k = 200;
	params->nms_threshold = 0.35;
	params->nvp_affinity = 0;
	params->font_size = 15;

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

		EA_LOG_NOTICE("Live parameters:\n");
		EA_LOG_NOTICE("\tYolo world model path: %s\n", params->yolo_world_model_path);
		EA_LOG_NOTICE("\tClip text encoder model path: %s\n", params->clip_text_enc_model_path);
		EA_LOG_NOTICE("\tClip text embedded weight path : %s\n", params->clip_text_enc_embedded_weight_path);
		EA_LOG_NOTICE("\tClip text encoder vocab path: %s\n", params->clip_text_enc_vocab_path);
		EA_LOG_NOTICE("\tText encode mode: %d\n", params->text_encode_mode);
		if (params->text_encode_mode == 1) {
			EA_LOG_NOTICE("\tExtra text feature path: %s\n", params->text_feature_path);
		}
		EA_LOG_NOTICE("\tLabel file path: %s\n", params->label_path);
		EA_LOG_NOTICE("\tRun mode: %d(0=live, 1=file)\n", params->run_mode);
		EA_LOG_NOTICE("\tDraw mode: %d (0=VOUT, 1=Stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tStream ID: %d \n", params->stream_id);
		EA_LOG_NOTICE("\tCanvas ID: %d \n", params->canvas_id);
		EA_LOG_NOTICE("\tConf threshold value: %f\n", params->conf_threshold);
		EA_LOG_NOTICE("\tTop K: %d\n", params->top_k);
		EA_LOG_NOTICE("\tFont size: %d\n", params->font_size);
		if (strlen(params->font_path) > 0) {
			EA_LOG_NOTICE("\tFont path: %s\n", params->font_path);
		}
		EA_LOG_NOTICE("\tLog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);

		if (params->run_mode == RUN_MODE_FILE && strlen(params->image_path) == 0) {
			EA_LOG_ERROR("Input image path should not be empty in file mode!\n");
			rval = -1;
			break;
		}

	} while (0);

	return rval;
}

static int clip_vocab_to_token_init(yolo_world_ctx_t *yolo_world_ctx)
{
	int rval = 0;
	int idx = 0;
	std::string s;
	std::ifstream infile;

	do {
		std::string tokenize(yolo_world_ctx->clip_text_enc_vocab_path);
		EA_LOG_DEBUG("Vocab path: %s\n", tokenize.c_str());

		infile.open(tokenize.data());
		if (!infile.good()) {
			EA_LOG_ERROR("Failed to open file.\n");
			rval = -1;
			break;
		}

		while (getline(infile, s)) {
			yolo_world_ctx->bpe.count++;
		}
		EA_LOG_DEBUG("The numbers of vocab root words: %d\n", yolo_world_ctx->bpe.count);

		yolo_world_ctx->bpe.bpe = (ea_io_clip_token_id_t *)malloc(yolo_world_ctx->bpe.count * sizeof(ea_io_clip_token_id_t));

		infile.clear();
		infile.seekg(0, std::ios::beg); // Move the file location pointer to the beginning of the file.

		while (getline(infile, s)) {
			yolo_world_ctx->bpe.bpe[idx].token = (char *)malloc((s.length() + 1) * sizeof(char));
			std::strcpy(yolo_world_ctx->bpe.bpe[idx].token, s.c_str());
			yolo_world_ctx->bpe.bpe[idx].token_id = idx;
			idx++;
		}
		infile.close();
		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			for (int j = 0; j < yolo_world_ctx->bpe.count; j++) {
				printf("root: %s, token_id: %d, root length: %ld\n",
						yolo_world_ctx->bpe.bpe[j].token, yolo_world_ctx->bpe.bpe[j].token_id, strlen(yolo_world_ctx->bpe.bpe[j].token));
			}
		}
	} while (0);

	if (rval < 0) {
		if (yolo_world_ctx) {
			if (yolo_world_ctx->bpe.bpe) {
				for (int i = 0; i < yolo_world_ctx->bpe.count; i++) {
					free(yolo_world_ctx->bpe.bpe[i].token);
					yolo_world_ctx->bpe.bpe[i].token = NULL;
				}
				free(yolo_world_ctx->bpe.bpe);
				yolo_world_ctx->bpe.bpe = NULL;
			}
		}
	}

	return rval;
}

static void clip_vocab_to_token_deinit(yolo_world_ctx_t *yolo_world_ctx)
{
	int i = 0;

	if (yolo_world_ctx->bpe.bpe) {
		for (i = 0; i < yolo_world_ctx->bpe.count; i++) {
			free(yolo_world_ctx->bpe.bpe[i].token);
			yolo_world_ctx->bpe.bpe[i].token = NULL;
		}
		free(yolo_world_ctx->bpe.bpe);
		yolo_world_ctx->bpe.bpe = NULL;
	}
}

static int cv_env_init(yolo_world_ctx_t *yolo_world_ctx)
{
	int rval = 0;
	int features = 0;
	yolo_world_params_t *params = &yolo_world_ctx->params;

	do {
		features = EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_NNCTRL;
		if (params->run_mode == RUN_MODE_LIVE) {
			features |= EA_ENV_ENABLE_IAV;
			if (params->draw_mode == DRAW_MODE_VOUT) {
				features |= EA_ENV_ENABLE_OSD_VOUT;
			} else {
				features |= EA_ENV_ENABLE_OSD_STREAM;
			}
		}

		RVAL_OK(ea_env_open(features));

		if (params->run_mode == RUN_MODE_FILE) {
			ea_utils_env_callbacks_register();
		}

		if (params->run_mode == RUN_MODE_LIVE) {
			yolo_world_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		} else {
			yolo_world_ctx->img_resource = ea_img_resource_new(EA_JPEG_FOLDER, (void *)params->image_path);
		}

		RVAL_ASSERT(yolo_world_ctx->img_resource != NULL);

		if (params->run_mode == RUN_MODE_LIVE) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				yolo_world_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			} else {
				yolo_world_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			}
		} else {
			yolo_world_ctx->display = ea_display_new(EA_DISPLAY_JPEG, EA_TENSOR_COLOR_MODE_BGR, EA_DISPLAY_BBOX_TEXTBOX, (void *)params->output_dir);
		}

		RVAL_ASSERT(yolo_world_ctx->display != NULL);
	} while (0);

	if (rval < 0) {
		if (yolo_world_ctx->display) {
			ea_display_free(yolo_world_ctx->display);
			yolo_world_ctx->display = NULL;
		}

		if (yolo_world_ctx->img_resource) {
			ea_img_resource_free(yolo_world_ctx->img_resource);
			yolo_world_ctx->img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(yolo_world_ctx_t *yolo_world_ctx)
{
	if (yolo_world_ctx->display) {
		ea_display_free(yolo_world_ctx->display);
		yolo_world_ctx->display = NULL;
	}

	if (yolo_world_ctx->img_resource) {
		ea_img_resource_free(yolo_world_ctx->img_resource);
		yolo_world_ctx->img_resource = NULL;
	}

	ea_env_close();
}

static int label_init(const char *label_path, char *label, int *label_num)
{
	int rval = 0;
	FILE *fp_label = NULL;
	char *tmp = NULL;
	char str[MAX_STR_LEN];
	char *ptr_start;
	char *ptr_end;
	char separator;
	int label_count = 0;

	do {
		fp_label = fopen(label_path, "r");
		if (fp_label == NULL) {
			EA_LOG_ERROR("Can't open file %s ! \n", label_path);
			rval = -1;
			break;
		}

		while (fgets(str, MAX_STR_LEN - 1, fp_label) != NULL) {
			if (strlen(str) >= MAX_STR_LEN - 1) {
				EA_LOG_ERROR("Label string length is bigger than MAX_STR_LEN %d.\n", MAX_STR_LEN);
				rval = -1;
				break;
			}
			tmp = label + (label_count * MAX_STR_LEN);
			ptr_start = strchr(str, '\"');
			if (ptr_start != NULL) {
				separator = '\"';
			} else {
				ptr_start = strchr(str, '\'');
				if (ptr_start == NULL) {
					rval = -1;
					EA_LOG_ERROR("ptr_start != NULL failed\n");
					break;
				}
				separator = '\'';
			}
			ptr_end = strchr(ptr_start + 1, separator);
			if (ptr_end == NULL) {
				rval = -1;
				EA_LOG_ERROR("ptr_end != NULL failed\n");
				break;
			}
			*ptr_end = '\0';
			strncpy(tmp, ptr_start + 1, MAX_STR_LEN);
			tmp[MAX_STR_LEN - 1] = '\0';
			memset(str, 0 ,MAX_STR_LEN);
			label_count++;
			if (label_count > MAX_LABEL_COUNT) {
				rval = -1;
				EA_LOG_ERROR("Label count should be smaller than MAX_LABEL_COUNT (%d)\n", MAX_LABEL_COUNT);
				break;
			}
		}

		if (rval < 0) {
			EA_LOG_ERROR("Can't parse label file %s \n", label_path);
			break;
		}
		*label_num = label_count;
	} while (0);

	if (fp_label) {
		fclose(fp_label);
		fp_label = NULL;
	}

	return rval;
}

static int yolo_world_roi_init(float src_h, float src_w, float dst_h, float dst_w, yolo_world_roi_t *roi)
{
	int rval = 0;
	float src_aspect_ratio = 0.0;
	float dst_aspect_ratio = 0.0;

	do {
		src_aspect_ratio = src_h / src_w;
		dst_aspect_ratio = dst_h / dst_w;

		if (src_aspect_ratio > dst_aspect_ratio) {
			roi->height = 1.0;
			roi->y_start = 0.0;
			roi->width = dst_aspect_ratio / src_aspect_ratio;
			roi->x_start = (1 - roi->width) / 2;
		} else {
			roi->width = 1.0;
			roi->x_start = 0.0;
			roi->height = src_aspect_ratio / dst_aspect_ratio;
			roi->y_start = (1 - roi->height) / 2;
		}
		EA_LOG_DEBUG("yolo_world_roi_init: x: %f, y: %f, width: %f, height%f\n", roi->x_start, roi->y_start, roi->width, roi->height);
	} while (0);

	return rval;
}

static int yolo_world_roi_cvt_abs(yolo_world_roi_t *src_roi, ea_roi_t *dst_roi, int height, int width)
{
	int rval = 0;

	do {
		memset(dst_roi, 0, sizeof(ea_roi_t));
		dst_roi->h = (int)(src_roi->height * height);
		dst_roi->w = (int)(src_roi->width * width);
		dst_roi->x = (width - dst_roi->w) / 2;
		dst_roi->y = (height - dst_roi->h) / 2;
	} while (0);

	return rval;
}

static int text_encoder_init(yolo_world_ctx_t *yolo_world_ctx)
{
	int rval = 0;
	yolo_world_params_t *params = &yolo_world_ctx->params;
	ea_clip_text_params_t clip_text_enc_params;

	do {
		snprintf(yolo_world_ctx->clip_text_enc_vocab_path, MAX_PATH_STRLEN, "%s", params->clip_text_enc_vocab_path);
		RVAL_OK(clip_vocab_to_token_init(yolo_world_ctx));

		memset(&clip_text_enc_params, 0, sizeof(ea_clip_text_params_t));
		clip_text_enc_params.log_level = params->log_level;
		clip_text_enc_params.model_path = params->clip_text_enc_model_path;
		clip_text_enc_params.token_embedded_weight_path = params->clip_text_enc_embedded_weight_path;
		clip_text_enc_params.max_batch_num = yolo_world_ctx->label_num;
		clip_text_enc_params.disable_output_fp16_2_fp32 = 1;
		yolo_world_ctx->clip_text_enc = ea_clip_text_enc_init(&clip_text_enc_params);
		EA_R_ASSERT(yolo_world_ctx->clip_text_enc != NULL);

		//CLIP text input info
		yolo_world_ctx->clip_text_in = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(yolo_world_ctx->clip_text_in != NULL);
		memset(yolo_world_ctx->clip_text_in, 0, sizeof(ea_clip_port_t));
		snprintf(yolo_world_ctx->clip_text_in->port_name, MAX_PORT_STRLEN, "%s", yolo_world_ctx->clip_text_enc->in_info->name);
		yolo_world_ctx->clip_text_in->port = ea_tensor_new(yolo_world_ctx->clip_text_enc->in_info->dtype,
								yolo_world_ctx->clip_text_enc->in_info->shape,
								yolo_world_ctx->clip_text_enc->in_info->pitch);
		EA_R_ASSERT(yolo_world_ctx->clip_text_in->port != NULL);
		ea_tensor_set_data_format(yolo_world_ctx->clip_text_in->port, &yolo_world_ctx->clip_text_enc->in_info->data_format);

		//CLIP text output info
		yolo_world_ctx->clip_text_out = (ea_clip_port_t *)malloc(sizeof(ea_clip_port_t));
		EA_R_ASSERT(yolo_world_ctx->clip_text_out != NULL);
		memset(yolo_world_ctx->clip_text_out, 0, sizeof(ea_clip_port_t));
		snprintf(yolo_world_ctx->clip_text_out->port_name, MAX_PORT_STRLEN, "%s", yolo_world_ctx->clip_text_enc->out_info->name);
		yolo_world_ctx->clip_text_out->port = ea_tensor_new(yolo_world_ctx->clip_text_enc->out_info->dtype,
								yolo_world_ctx->clip_text_enc->out_info->shape,
								yolo_world_ctx->clip_text_enc->out_info->pitch);
		EA_R_ASSERT(yolo_world_ctx->clip_text_out->port != NULL);
	} while (0);

	if (rval < 0) {
		if (yolo_world_ctx->clip_text_in != NULL) {
			if (yolo_world_ctx->clip_text_in->port != NULL) {
				ea_tensor_free(yolo_world_ctx->clip_text_in->port);
				yolo_world_ctx->clip_text_in->port = NULL;
			}
			free(yolo_world_ctx->clip_text_in);
			yolo_world_ctx->clip_text_in = NULL;
		}
		if (yolo_world_ctx->clip_text_out != NULL) {
			if (yolo_world_ctx->clip_text_out->port != NULL) {
				ea_tensor_free(yolo_world_ctx->clip_text_out->port);
				yolo_world_ctx->clip_text_out->port = NULL;
			}
			free(yolo_world_ctx->clip_text_out);
			yolo_world_ctx->clip_text_out = NULL;
		}
	}

	return rval;
}

static int yolo_world_backbone_init(yolo_world_ctx_t *yolo_world_ctx)
{
	int rval = 0;
	yolo_world_params_t *params = &yolo_world_ctx->params;
	ea_yolo_world_params_t yolo_world_params;

	do {
		memset(&yolo_world_params, 0, sizeof(ea_yolo_world_params_t));
		yolo_world_params.model_path = params->yolo_world_model_path;
		yolo_world_params.text_feature_in_name = YOLO_WORLD_TEXT_FEATURE_IN_NAME;
		yolo_world_params.image_in_name = YOLO_WORLD_IMAGE_IN_NAME;
		yolo_world_params.boxes_scores_out_name = YOLO_WORLD_BBOXES_SCORES_NAME;
		yolo_world_params.nvp_affinity = params->nvp_affinity;
		yolo_world_params.log_level = params->log_level;
		yolo_world_params.max_batch_num = 1;
		yolo_world_params.conf_threshold = params->conf_threshold;
		yolo_world_params.nms_threshold = params->nms_threshold;
		yolo_world_params.label_num = yolo_world_ctx->label_num;
		yolo_world_params.top_k = params->top_k;
		yolo_world_ctx->yolo_world = ea_yolo_world_init(&yolo_world_params);
		EA_R_ASSERT(yolo_world_ctx->yolo_world != NULL);

		yolo_world_ctx->text_feature_in = (ea_yolo_world_port_t *)malloc(sizeof(ea_yolo_world_port_t));
		EA_R_ASSERT(yolo_world_ctx->text_feature_in != NULL);
		memset(yolo_world_ctx->text_feature_in, 0, sizeof(ea_yolo_world_port_t));
		snprintf(yolo_world_ctx->text_feature_in->port_name, MAX_PORT_STRLEN, "%s", yolo_world_ctx->yolo_world->text_feature_port_info->name);
		yolo_world_ctx->text_feature_in->port = ea_tensor_new(yolo_world_ctx->yolo_world->text_feature_port_info->dtype,
							yolo_world_ctx->yolo_world->text_feature_port_info->shape,
							yolo_world_ctx->yolo_world->text_feature_port_info->pitch);
		EA_R_ASSERT(yolo_world_ctx->text_feature_in->port != NULL);
		ea_tensor_set_data_format(yolo_world_ctx->text_feature_in->port, &yolo_world_ctx->yolo_world->text_feature_port_info->data_format);

		yolo_world_ctx->image_in = (ea_yolo_world_port_t *)malloc(sizeof(ea_yolo_world_port_t));
		EA_R_ASSERT(yolo_world_ctx->image_in != NULL);
		memset(yolo_world_ctx->image_in, 0, sizeof(ea_yolo_world_port_t));
		snprintf(yolo_world_ctx->image_in->port_name, MAX_PORT_STRLEN, "%s", yolo_world_ctx->yolo_world->image_port_info->name);
		yolo_world_ctx->image_in->port = ea_tensor_new(yolo_world_ctx->yolo_world->image_port_info->dtype,
							yolo_world_ctx->yolo_world->image_port_info->shape,
							yolo_world_ctx->yolo_world->image_port_info->pitch);
		EA_R_ASSERT(yolo_world_ctx->image_in->port != NULL);
		ea_tensor_set_data_format(yolo_world_ctx->image_in->port, &yolo_world_ctx->yolo_world->image_port_info->data_format);
	} while (0);

	if (rval < 0) {
		if (yolo_world_ctx->text_feature_in != NULL) {
			if (yolo_world_ctx->text_feature_in->port != NULL) {
				ea_tensor_free(yolo_world_ctx->text_feature_in->port);
				yolo_world_ctx->text_feature_in->port = NULL;
			}
			free(yolo_world_ctx->text_feature_in);
			yolo_world_ctx->text_feature_in = NULL;
		}
		if (yolo_world_ctx->image_in != NULL) {
			if (yolo_world_ctx->image_in->port != NULL) {
				ea_tensor_free(yolo_world_ctx->image_in->port);
				yolo_world_ctx->image_in->port = NULL;
			}
			free(yolo_world_ctx->image_in);
			yolo_world_ctx->image_in = NULL;
		}
	}

	return rval;
}

static int yolo_world_init(yolo_world_ctx_t *yolo_world_ctx)
{
	int rval = 0;
	yolo_world_params_t *params = &yolo_world_ctx->params;

	do {
		RVAL_OK(cv_env_init(yolo_world_ctx));
		memset(yolo_world_ctx->labels, 0, MAX_LABEL_COUNT * MAX_STR_LEN);
		RVAL_OK(label_init(params->label_path, (char*)yolo_world_ctx->labels, &yolo_world_ctx->label_num));

		RVAL_OK(text_encoder_init(yolo_world_ctx));
		RVAL_OK(yolo_world_backbone_init(yolo_world_ctx));

		RVAL_OK(yolo_world_roi_init((float)yolo_world_ctx->yolo_world->image_port_info->shape[EA_H], (float)yolo_world_ctx->yolo_world->image_port_info->shape[EA_W],
			(float)ea_display_obj_params(yolo_world_ctx->display)->dis_win_h, (float)ea_display_obj_params(yolo_world_ctx->display)->dis_win_w,
			&yolo_world_ctx->roi));
	} while (0);

	return rval;
}

static void yolo_world_deinit(yolo_world_ctx_t *yolo_world_ctx)
{
	if (yolo_world_ctx) {
		if (yolo_world_ctx->clip_text_in != NULL) {
			if (yolo_world_ctx->clip_text_in->port != NULL) {
				ea_tensor_free(yolo_world_ctx->clip_text_in->port);
				yolo_world_ctx->clip_text_in->port = NULL;
			}
			free(yolo_world_ctx->clip_text_in);
			yolo_world_ctx->clip_text_in = NULL;
		}
		if (yolo_world_ctx->clip_text_out != NULL) {
			if (yolo_world_ctx->clip_text_out->port != NULL) {
				ea_tensor_free(yolo_world_ctx->clip_text_out->port);
				yolo_world_ctx->clip_text_out->port = NULL;
			}
			free(yolo_world_ctx->clip_text_out);
			yolo_world_ctx->clip_text_out = NULL;
		}
		if (yolo_world_ctx->text_feature_in != NULL) {
			if (yolo_world_ctx->text_feature_in->port != NULL) {
				ea_tensor_free(yolo_world_ctx->text_feature_in->port);
				yolo_world_ctx->text_feature_in->port = NULL;
			}
			free(yolo_world_ctx->text_feature_in);
			yolo_world_ctx->text_feature_in = NULL;
		}
		if (yolo_world_ctx->image_in != NULL) {
			if (yolo_world_ctx->image_in->port != NULL) {
				ea_tensor_free(yolo_world_ctx->image_in->port);
				yolo_world_ctx->image_in->port = NULL;
			}
			free(yolo_world_ctx->image_in);
			yolo_world_ctx->image_in = NULL;
		}

		ea_yolo_world_deinit(yolo_world_ctx->yolo_world);
		ea_clip_text_enc_deinit(yolo_world_ctx->clip_text_enc);
		cv_env_deinit(yolo_world_ctx);
		clip_vocab_to_token_deinit(yolo_world_ctx);
	}
	EA_LOG_NOTICE("yolo_world_deinit\n");
}

static int draw_det_result(yolo_world_ctx_t *yolo_world_ctx)
{
	int rval = 0;
	int i = 0;
	char text[MAX_STR_LEN + 22];
	ea_yolo_world_det_result_t *yolo_world_det_result = &yolo_world_ctx->result;

	do {
		memset(text, 0, (MAX_STR_LEN + 22) * sizeof(char));
		ea_display_obj_params(yolo_world_ctx->display)->border_thickness = 8;
		ea_display_obj_params(yolo_world_ctx->display)->box_color = EA_16_COLORS_GREEN;
		ea_display_set_bbox(yolo_world_ctx->display, NULL, yolo_world_ctx->roi.x_start, yolo_world_ctx->roi.y_start, yolo_world_ctx->roi.width, yolo_world_ctx->roi.height);

		ea_display_obj_params(yolo_world_ctx->display)->obj_win_w = 1.0f;
		ea_display_obj_params(yolo_world_ctx->display)->obj_win_h = 1.0f;
		ea_display_obj_params(yolo_world_ctx->display)->border_thickness = 2;
		ea_display_obj_params(yolo_world_ctx->display)->font_size = yolo_world_ctx->params.font_size;
		if (strlen(yolo_world_ctx->params.font_path) > 0) {
			ea_display_obj_params(yolo_world_ctx->display)->font_path = yolo_world_ctx->params.font_path;
		}
		ea_display_obj_params(yolo_world_ctx->display)->text_color = EA_16_COLORS_WHITE;

		for (i = 0; i < yolo_world_det_result->valid_det_count; i++) {
			snprintf(text, MAX_STR_LEN + 22, "%s score:%.2f",
				yolo_world_ctx->labels[yolo_world_det_result->detections[i].id],
				yolo_world_det_result->detections[i].score);

			ea_display_obj_params(yolo_world_ctx->display)->box_color = \
				(ea_16_colors_t)(yolo_world_det_result->detections[i].id % EA_16_COLORS_MAX_NUM);

			if (yolo_world_det_result->detections[i].x_start < 0) {
				yolo_world_det_result->detections[i].x_start = 0;
			}
			if (yolo_world_det_result->detections[i].y_start < 0) {
				yolo_world_det_result->detections[i].y_start = 0;
			}
			if (yolo_world_det_result->detections[i].x_end > 1) {
				yolo_world_det_result->detections[i].x_end = 1;
			}
			if (yolo_world_det_result->detections[i].y_end > 1) {
				yolo_world_det_result->detections[i].y_end = 1;
			}

			ea_display_set_bbox(yolo_world_ctx->display, text,
				yolo_world_det_result->detections[i].x_start * yolo_world_ctx->roi.width + yolo_world_ctx->roi.x_start,
				yolo_world_det_result->detections[i].y_start * yolo_world_ctx->roi.height + yolo_world_ctx->roi.y_start,
				(yolo_world_det_result->detections[i].x_end - yolo_world_det_result->detections[i].x_start) * yolo_world_ctx->roi.width,
				(yolo_world_det_result->detections[i].y_end - yolo_world_det_result->detections[i].y_start) * yolo_world_ctx->roi.height);
		}
	} while (0);

	return rval;
}

static int yolo_world_run_loop(yolo_world_ctx_t *yolo_world_ctx)
{
	int rval = 0;
	yolo_world_params_t *params = &yolo_world_ctx->params;
	ea_clip_text_enc_t *clip_text_enc = yolo_world_ctx->clip_text_enc;
	ea_img_resource_data_t data;
	ea_tensor_t *tmp_batch_tensor = NULL;
	uint16_t *tokens_data = NULL;

	ea_roi_t roi;
	ea_tensor_t *tmp_image_tensor = NULL;
	size_t tmp_shape[4] = {0};

	int i;
	EA_MEASURE_TIME_DECLARE();

	memset(&data, 0, sizeof(ea_img_resource_data_t));
	memset(&yolo_world_ctx->result, 0, sizeof(ea_yolo_world_det_result_t));

	do {
		if (params->text_encode_mode == 0) {
			for (i = 0; i < yolo_world_ctx->label_num; i++) {
				tmp_batch_tensor = ea_tensor_new_from_other_sub(yolo_world_ctx->clip_text_in->port, i, i+1);
				RVAL_ASSERT(tmp_batch_tensor != NULL);
				tokens_data = (uint16_t *)ea_tensor_data(tmp_batch_tensor);
				RVAL_ASSERT(tokens_data != NULL);
				RVAL_OK(ea_io_clip_tokenizer(&yolo_world_ctx->bpe, MAX_TOKEN_LENGTH, yolo_world_ctx->labels[i], tokens_data));
				if (tmp_batch_tensor != NULL) {
					ea_tensor_free(tmp_batch_tensor);
					tmp_batch_tensor = NULL;
				}
			}
			RVAL_OK(ea_clip_text_enc_inf(clip_text_enc, yolo_world_ctx->clip_text_in, yolo_world_ctx->clip_text_out, yolo_world_ctx->label_num));

			yolo_world_ctx->text_feature_in->port = ea_tensor_new_from_other_buffer(ea_tensor_mem_type(yolo_world_ctx->clip_text_out->port), 0, EA_F16,
				ea_tensor_shape(yolo_world_ctx->text_feature_in->port), ea_tensor_pitch(yolo_world_ctx->clip_text_out->port),
				ea_tensor_data(yolo_world_ctx->clip_text_out->port), ea_tensor_phys(yolo_world_ctx->clip_text_out->port));
		} else {
			yolo_world_ctx->text_feature_in->port = ea_tensor_new_from_file(EA_F16, yolo_world_ctx->yolo_world->text_feature_port_info->shape, params->text_feature_path);
		}

		while (yolo_world_ctx->sig_flag != 1) {
			RVAL_OK(ea_img_resource_hold_data(yolo_world_ctx->img_resource, &data));

			if (params->run_mode == RUN_MODE_LIVE) {
				if (tmp_image_tensor == NULL) {
					tmp_shape[EA_N] = ea_tensor_shape(data.tensor_group[0])[EA_N];
					tmp_shape[EA_C] = 3;
					tmp_shape[EA_H] = ea_tensor_shape(data.tensor_group[0])[EA_H];
					tmp_shape[EA_W] = ea_tensor_shape(data.tensor_group[0])[EA_W];
					tmp_image_tensor = ea_tensor_new(ea_tensor_dtype(data.tensor_group[0]), tmp_shape, 0);
				}
				RVAL_ASSERT(data.tensor_group != NULL);
				RVAL_ASSERT(data.tensor_num >= 1);
				RVAL_OK(yolo_world_roi_cvt_abs(&yolo_world_ctx->roi, &roi, (int)ea_tensor_shape(data.tensor_group[0])[EA_H],
					(int)ea_tensor_shape(data.tensor_group[0])[EA_W]));
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], tmp_image_tensor, EA_COLOR_YUV2RGB_NV12, EA_VP));

				RVAL_OK(ea_crop_resize(&tmp_image_tensor, 1, &yolo_world_ctx->image_in->port, 1, &roi, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
			} else {
				if (data.tensor_group == NULL) {
					EA_LOG_NOTICE("All files are handled\n");
					break;
				}
				tmp_shape[EA_N] = ea_tensor_shape(data.tensor_group[0])[EA_N];
				tmp_shape[EA_C] = 3;
				tmp_shape[EA_H] = ea_tensor_shape(data.tensor_group[0])[EA_H];
				tmp_shape[EA_W] = ea_tensor_shape(data.tensor_group[0])[EA_W];
				tmp_image_tensor = ea_tensor_new(ea_tensor_dtype(data.tensor_group[0]), tmp_shape, 0);
				RVAL_OK(yolo_world_roi_init((float)ea_tensor_shape(yolo_world_ctx->image_in->port)[EA_H], (float)ea_tensor_shape(yolo_world_ctx->image_in->port)[EA_W],
					(float)ea_tensor_shape(data.tensor_group[0])[EA_H], (float)ea_tensor_shape(data.tensor_group[0])[EA_W], &yolo_world_ctx->roi));
				RVAL_OK(yolo_world_roi_cvt_abs(&yolo_world_ctx->roi, &roi, (int)ea_tensor_shape(data.tensor_group[0])[EA_H],
					(int)ea_tensor_shape(data.tensor_group[0])[EA_W]));
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], tmp_image_tensor, EA_COLOR_BGR2RGB, EA_VP));
				RVAL_OK(ea_crop_resize(&tmp_image_tensor, 1, &yolo_world_ctx->image_in->port, 1, &roi, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
				ea_tensor_free(tmp_image_tensor);
				tmp_image_tensor = NULL;
			}
	#if 0	// save image data in tensor to JPEG file for debug
			RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[0], EA_TENSOR_COLOR_MODE_BGR, "/tmp/src.jpg"));
			RVAL_OK(ea_tensor_to_jpeg(yolo_world_ctx->image_in->port, EA_TENSOR_COLOR_MODE_RGB, "/tmp/input.jpg"));
	#endif
			EA_MEASURE_TIME_START();
			RVAL_OK(ea_yolo_world_inf(yolo_world_ctx->yolo_world, yolo_world_ctx->text_feature_in, yolo_world_ctx->image_in, &yolo_world_ctx->result, 1));
			EA_LOG_DEBUG("yolo world vp time: %ld us\n", yolo_world_ctx->yolo_world->inf_vp_time);

			RVAL_OK(draw_det_result(yolo_world_ctx));

			if (params->run_mode == RUN_MODE_LIVE) {
				RVAL_OK(ea_display_refresh(yolo_world_ctx->display, (void *)(unsigned long)data.dsp_pts));
			} else if (params->run_mode == RUN_MODE_FILE) {
				RVAL_OK(ea_display_refresh(yolo_world_ctx->display, (void *)data.tensor_group[0]));
			}
			EA_MEASURE_TIME_END("Total time: ");

			RVAL_OK(ea_img_resource_drop_data(yolo_world_ctx->img_resource, &data));
		}
	} while (0);

	if (tmp_image_tensor != NULL) {
		ea_tensor_free(tmp_image_tensor);
		tmp_image_tensor = NULL;
	}
	if (tmp_batch_tensor != NULL) {
		ea_tensor_free(tmp_batch_tensor);
		tmp_batch_tensor = NULL;
	}

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	yolo_world_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&yolo_world_ctx, 0, sizeof(yolo_world_ctx_t));

	do {
		rval = init_param(argc, argv, &yolo_world_ctx.params);
		if (rval < 0) {
			break;
		}

		RVAL_OK(yolo_world_init(&yolo_world_ctx));
		RVAL_OK(yolo_world_run_loop(&yolo_world_ctx));
	} while (0);

	yolo_world_deinit(&yolo_world_ctx);

	return rval;
}
