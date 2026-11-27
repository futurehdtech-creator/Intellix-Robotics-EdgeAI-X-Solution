/*******************************************************************************
 * test_track_anything.cpp
 *
 * History:
 *	2024/10/24  - [Wei Liu] created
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

#include <eazyai.h>
#include "yolo_world.h"
#include "clip_image_enc.h"
#include "data_base.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

enum {
	DRAW_MODE_VOUT = 0,
	DRAW_MODE_STREAM = 1,
};

enum {
	RUN_MODE_LIVE = 0,
	RUN_MODE_FILE = 1,
};

enum {
	PROC_MODE_RESIZE = 0,
	PROC_MODE_PADDING = 1,
	PROC_MODE_CROP = 2,
};

enum {
	IAV_CHANNEL_ID = 0,
	DET_PYD_ID = 1,
	REID_PYD_ID = 2,
};

#define MAX_PATH_STRLEN            (256)

#define CLIP_IMAGE_ENC_MAX_OUT     (10)
#define CLIP_IMAGE_ENC_FEATS_SIZE  (1024)

typedef struct clip_image_enc_result_s {
	float feature_vectors[CLIP_IMAGE_ENC_MAX_OUT][CLIP_IMAGE_ENC_FEATS_SIZE];
	int valid_count;
} clip_image_enc_result_t;

typedef struct yolo_world_roi_s {
	float x_start;
	float y_start;
	float width;
	float height;
} yolo_world_roi_t;

typedef struct drawing_content_s {
	char names[CLIP_IMAGE_ENC_MAX_OUT][MAX_STR_LEN];
	float similarity[CLIP_IMAGE_ENC_MAX_OUT];
	ea_16_colors_t box_color[CLIP_IMAGE_ENC_MAX_OUT];
} drawing_content_t;

typedef struct track_anything_params_s {
	char clip_text_enc_model_path[MAX_PATH_STRLEN];
	char clip_text_enc_vocab_path[MAX_PATH_STRLEN];
	char clip_text_enc_embedded_weight_path[MAX_PATH_STRLEN];
	char label_path[MAX_PATH_STRLEN];
	char text_feature_path[MAX_PATH_STRLEN];
	char yolo_world_model_path[MAX_PATH_STRLEN];

	char clip_image_enc_model_path[MAX_PATH_STRLEN];
	char database_dir[MAX_PATH_STRLEN];
	char image_path[MAX_PATH_STRLEN];

	int run_mode;
	int draw_mode;
	int text_encode_mode;
	int stream_id;
	int canvas_id;
	int use_pyramid;
	int pyramid[3];
	int proc_type_id;
	int print_time;

	float conf_threshold;
	float nms_threshold;
	float sim_threshold;
	uint32_t nvp_affinity;
	int top_k;
	int log_level;
} track_anything_params_t;

typedef struct track_anything_ctx_s {
	int sig_flag;
	track_anything_params_t params;
	yolo_world_roi_t yolo_world_roi;
	ea_img_resource_t *img_resource;
	ea_display_t *display;
	drawing_content_t drawing_content;
	yolo_world_ctx_t yolo_world_ctx;
	clip_image_enc_ctx_t clip_image_enc_ctx;
	clip_image_enc_result_t clip_image_enc_result;
} track_anything_ctx_t;

static track_anything_ctx_t track_anything_ctx;

#define NO_ARG 0
#define HAS_ARG 1

static struct option long_options[] = {
	{"yolo_world_model", HAS_ARG, 0, 'p'},
	{"clip_image_enc_model", HAS_ARG, 0, 'r'},
	{"clip_text_enc_model", HAS_ARG, 0, 't'},
	{"clip_text_enc_vocab_path", HAS_ARG, 0, 'v'},
	{"clip_text_enc_embedded_weight", HAS_ARG, 0, 'w'},
	{"text_encode_mode", HAS_ARG, 0, 'e'},
	{"extra_text_feature_path", HAS_ARG, 0, 'E'},
	{"label_path", HAS_ARG, 0, 'f'},
	{"database_dir", HAS_ARG, 0, 'D'},
	{"draw_mode", HAS_ARG, 0, 'd'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"canvas_id", HAS_ARG, 0, 'c'},
	{"mode", HAS_ARG, 0, 'm'},
	{"image_path", HAS_ARG, 0, 'i'},
	{"conf_threshold", HAS_ARG, 0, 'C'},
	{"sim_threshold", HAS_ARG, 0, 'S'},
	{"pyramid", HAS_ARG, 0, 'P'},
	{"proc_type_id", HAS_ARG, 0, 'T'},
	{"measure_time", NO_ARG, 0, 'M'},
	{"nvp_affinity", HAS_ARG, 0, 'n'},
	{"log_level", HAS_ARG, 0, 'l'},
	{0, 0, 0, 0}
};

static const char *short_options = "p:r:t:v:w:e:E:f:d:s:c:i:m:C:S:D:P:T:Mn:l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tPath of yolo-world model."},
	{"", "\tPath of clip image encoder model."},
	{"", "\tPath of clip text encoder model."},
	{"", "\tPath of clip text encoder vocab."},
	{"", "\tSpecify the path of clip text content embedded weight"},
	{"", "\t\tText encoder mode: 0=Clip Text Encoder, 1=Use Extra Text Feature File. Default=0"},
	{"", "\tPath of extra text feature file, only for text_encode_mode=1."},
	{"", "\t\t\tPath of label txt."},
	{"", "\tPath of database directory."},
	{"", "\t\tDraw mode: 0=Draw on VOUT, 1=Draw on Stream. Default=1."},
	{"", "\t\tStream ID to draw."},
	{"", "\t\tYUV canvas ID."},
	{"", "\t\tRun mode: 0=live, 1=file. Default=0."},
	{"", "\t\tPath of input image."},
	{"", "\tObject confidence threshold. Default=0.2."},
	{"", "\tObject similarity threshold between query and gallery. Default=0.8."},
	{"", "\t\tIAV pyramid configuration in order of chan_id, pyramid_det_layer(index for detection), pyramid_rec_layer(index for reid). e.g. 0,1,0"},
	{"", "\tInput preprocess type of clip image encoder, 0=Resize, 1=Padding, 2=Crop outward."},
	{"", "\tPrint measure time."},
	{"", "\tSpecify NVP affinity for multi-core CVflow platform. Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... Default automatic allocation."},
	{"", "\t\tLog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
};

static void usage(void)
{
	printf("\ntest_track_anything usage:\n");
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
	printf("\nExample canvas:\n"
			"test_track_anything -p yolo_world.bin -t clip_text_encode.bin -e 0 "
			"-w token_embedded_weight.bin -v vocab.txt -f label.txt -C 0.5 "
			"-r clip_image_encode.bin -T 1 -D db -S 0.7 "
			"-s 0 -c 1 -d 1 -l3 \n");
	printf("\nExample pyramid:\n"
			"test_track_anything -p yolo_world.bin -t clip_text_encode.bin -e 0 "
			"-w token_embedded_weight.bin -v vocab.txt -f label.txt -C 0.5 "
			"-r clip_image_encode.bin -T 1 -D db -S 0.7 "
			"-s 0 -P 0,1,0 -d 1 -l3 \n");
}

static int parse_param(int argc, char **argv, track_anything_params_t *params)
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
			case 'r':
				value = strlen(optarg);
				if (value == 0) {
					printf("Clip image encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->clip_image_enc_model_path, MAX_PATH_STRLEN, "%s", optarg);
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
			case 'D':
				value = strlen(optarg);
				if (value == 0) {
					printf("input dir path is empty\n");
					rval = -1;
					break;
				}
				if (value > MAX_PATH_STRLEN - 1) {
					printf("input dir path should be no more than %d characters, %s\n", MAX_STR_LEN - 1, optarg);
					rval = -1;
					break;
				}
				snprintf(params->database_dir, sizeof(params->database_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->database_dir, "/", MAX_PATH_STRLEN - strlen(params->database_dir));
				}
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
			case 's':
				value = atoi(optarg);
				if (value > 8 || value < 0) {
					printf("Stream ID is wrong, %d, it should be (0 ~ 8).\n", value);
					rval = -1;
					break;
				}
				params->stream_id = value;
				break;
			case 'c':
				value = atoi(optarg);
				if (value < 0) {
					printf("Canvas ID [%d] cannot be less than 0.\n", value);
					rval =  -1;
					break;
				}
				params->canvas_id = value;
				printf("Input canvas id = %d\n", params->canvas_id);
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
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("Input image path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->image_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'C':
				fvalue = atof(optarg);
				if (fvalue < 0.0f || fvalue > 1.0f) {
					printf("Conf threshold is wrong, %f, it should be (0 ~ 1).\n", fvalue);
					rval = -1;
					break;
				}
				params->conf_threshold = fvalue;
				break;
			case 'S':
				fvalue = atof(optarg);
				if (fvalue < 0.0f || fvalue > 1.0f) {
					printf("Similarity threshold is wrong, %f, it should be (0 ~ 1).\n", fvalue);
					rval = -1;
					break;
				}
				params->sim_threshold = fvalue;
				break;
			case 'P':
				value = sscanf(optarg, "%d,%d,%d",
					&params->pyramid[0], &params->pyramid[1], &params->pyramid[2]);
				if (value != 3) {
					printf("IAV pyramid configuration is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				params->use_pyramid = 1;
				break;
			case 'T':
				value = atoi(optarg);
				if (value < 0 || value > 2) {
					printf("Process type id is wrong, 0=Resize, 1=Padding, 2=Crop, default is padding mode.\n");
					rval = -1;
					break;
				}
				params->proc_type_id = value;
				break;
			case 'M':
				params->print_time = 1;
				break;
			case 'n':
				value = strtoul(optarg, NULL, 0);
				params->nvp_affinity = value;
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

static int init_param(int argc, char **argv, track_anything_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(track_anything_params_t));

	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->run_mode = RUN_MODE_LIVE;
	params->draw_mode = DRAW_MODE_STREAM;
	params->text_encode_mode = 0;
	params->conf_threshold = 0.2f;
	params->sim_threshold = 0.8f;
	params->stream_id = 0;
	params->canvas_id = 1;
	params->top_k = 200;
	params->nms_threshold = 0.35;
	params->pyramid[IAV_CHANNEL_ID] = 0;
	params->pyramid[DET_PYD_ID] = 1;
	params->pyramid[REID_PYD_ID] = 0;
	params->proc_type_id = PROC_MODE_PADDING;
	params->nvp_affinity = 0;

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

		if (strlen(params->database_dir) == 0) {
			EA_LOG_ERROR("database dir should not be empty\n");
			rval = -1;
			break;
		}

		EA_LOG_NOTICE("Live parameters:\n");
		EA_LOG_NOTICE("\tYolo world model path: %s\n", params->yolo_world_model_path);
		EA_LOG_NOTICE("\tClip image encoder model path: %s\n", params->clip_image_enc_model_path);
		EA_LOG_NOTICE("\tClip text encoder model path: %s\n", params->clip_text_enc_model_path);
		EA_LOG_NOTICE("\tClip text embedded weight path : %s\n", params->clip_text_enc_embedded_weight_path);
		EA_LOG_NOTICE("\tClip text encoder vocab path: %s\n", params->clip_text_enc_vocab_path);
		EA_LOG_NOTICE("\tText encode mode: %d\n", params->text_encode_mode);
		if (params->text_encode_mode == 1) {
			EA_LOG_NOTICE("\tExtra text feature path: %s\n", params->text_feature_path);
		}
		EA_LOG_NOTICE("\tDatabase directory path: %s\n", params->database_dir);
		EA_LOG_NOTICE("\tLabel file path: %s\n", params->label_path);
		EA_LOG_NOTICE("\tDraw mode: %d (0=VOUT, 1=Stream)\n", params->draw_mode);
		EA_LOG_NOTICE("\tStream ID: %d \n", params->stream_id);
		EA_LOG_NOTICE("\tRun mode: %d(0=live, 1=file)\n", params->run_mode);
		if (!params->use_pyramid) {
			EA_LOG_NOTICE("\tCanvas ID: %d \n", params->canvas_id);
		}
		if (params->use_pyramid) {
			EA_LOG_NOTICE("\tDetection pyramid index: %d\n", params->pyramid[DET_PYD_ID]);
			EA_LOG_NOTICE("\tClip image ReID pyramid index: %d\n", params->pyramid[REID_PYD_ID]);
		}
		EA_LOG_NOTICE("\tDetection conf threshold value: %f\n", params->conf_threshold);
		EA_LOG_NOTICE("\tClip image ReId similarity threshold value: %f\n", params->sim_threshold);
		EA_LOG_NOTICE("\tClip image process type: %d, (0=Resize, 1=Padding, 2=Crop outward), default is padding mode\n", params->proc_type_id);
		EA_LOG_NOTICE("\tLog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);

		if (params->run_mode == RUN_MODE_FILE && strlen(params->image_path) == 0) {
			EA_LOG_ERROR("Input image path should not be empty in file mode!\n");
			rval = -1;
			break;
		} else {
			EA_LOG_NOTICE("\tInput image path: %s\n", params->image_path);
		}
	} while (0);

	return rval;
}

static int cv_env_init(track_anything_ctx_t *track_anything_ctx)
{
	int rval = 0;
	int features = 0;
	track_anything_params_t *params = &track_anything_ctx->params;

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
			if (params->use_pyramid) {
				track_anything_ctx->img_resource = ea_img_resource_new(EA_PYRAMID, (void *)(unsigned long)params->pyramid[IAV_CHANNEL_ID]);
			} else {
				track_anything_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
			}
		} else {
			track_anything_ctx->img_resource = ea_img_resource_new(EA_JPEG_FOLDER, (void *)params->image_path);
		}

		RVAL_ASSERT(track_anything_ctx->img_resource != NULL);

		if (params->run_mode == RUN_MODE_LIVE) {
			if (params->draw_mode == DRAW_MODE_VOUT) {
				track_anything_ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			} else {
				track_anything_ctx->display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			}
			RVAL_ASSERT(track_anything_ctx->display != NULL);
		}
	} while (0);

	if (rval < 0) {
		if (track_anything_ctx->display) {
			ea_display_free(track_anything_ctx->display);
			track_anything_ctx->display = NULL;
		}

		if (track_anything_ctx->img_resource) {
			ea_img_resource_free(track_anything_ctx->img_resource);
			track_anything_ctx->img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(track_anything_ctx_t *track_anything_ctx)
{
	if (track_anything_ctx->display) {
		ea_display_free(track_anything_ctx->display);
		track_anything_ctx->display = NULL;
	}

	if (track_anything_ctx->img_resource) {
		ea_img_resource_free(track_anything_ctx->img_resource);
		track_anything_ctx->img_resource = NULL;
	}

	ea_env_close();
}

int label_init(const char *label_path, char *label, int *label_num)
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

void get_valid_features(track_anything_ctx_t *track_anything_ctx, int batch_num, clip_image_enc_result_t *result)
{
	int i = 0;
	clip_image_enc_ctx_t *clip_image_enc_ctx = &track_anything_ctx->clip_image_enc_ctx;
	ea_tensor_t *tensor = clip_image_enc_ctx->clip_image_out->port;
	do {
		result->valid_count = batch_num;
		for (i = 0; i < batch_num; i++) {
			memcpy(result->feature_vectors[i],
				(uint8_t *)ea_tensor_data(tensor) +
				i * ea_tensor_shape(tensor)[1] * ea_tensor_shape(tensor)[2] * ea_tensor_pitch(tensor),
				clip_image_enc_ctx->valid_feature_len * sizeof(float)); // exclude pitch padding
		}
	} while (0);

	return ;
}

// Adapative global ROI
int track_anything_roi_config(float src_h, float src_w, float dst_h, float dst_w, yolo_world_roi_t *roi)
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
		EA_LOG_DEBUG("track_anything_roi_config: x: %f, y: %f, width: %f, height%f\n", roi->x_start, roi->y_start, roi->width, roi->height);
	} while (0);

	return rval;
}

int track_anything_roi_cvt_abs(yolo_world_roi_t *src_roi, ea_roi_t *dst_roi, int height, int width)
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

static int track_anything_init(track_anything_ctx_t *track_anything_ctx)
{
	int rval = 0;
	track_anything_params_t *params = &track_anything_ctx->params;
	yolo_world_ctx_t *yolo_world_ctx = &track_anything_ctx->yolo_world_ctx;
	clip_image_enc_ctx_t *clip_image_enc_ctx = &track_anything_ctx->clip_image_enc_ctx;

	do {
		RVAL_OK(cv_env_init(track_anything_ctx));
		memset(yolo_world_ctx->labels, 0, MAX_LABEL_COUNT * MAX_STR_LEN);
		RVAL_OK(label_init(params->label_path, (char*)yolo_world_ctx->labels, &yolo_world_ctx->label_num));

		yolo_world_ctx->params.log_level = params->log_level;
		yolo_world_ctx->params.clip_text_enc_model_path = params->clip_text_enc_model_path;
		yolo_world_ctx->params.clip_text_enc_vocab_path = params->clip_text_enc_vocab_path;
		yolo_world_ctx->params.clip_text_enc_embedded_weight_path = params->clip_text_enc_embedded_weight_path;
		yolo_world_ctx->params.yolo_world_model_path = params->yolo_world_model_path;

		yolo_world_ctx->params.conf_threshold = params->conf_threshold;
		yolo_world_ctx->params.nms_threshold = params->nms_threshold;
		yolo_world_ctx->params.nvp_affinity = params->nvp_affinity;
		yolo_world_ctx->params.top_k = params->top_k;
		RVAL_OK(yolo_world_text_encoder_init(yolo_world_ctx));
		RVAL_OK(yolo_world_backbone_init(yolo_world_ctx));

		if (params->run_mode == RUN_MODE_LIVE) {
			RVAL_OK(track_anything_roi_config((float)yolo_world_ctx->yolo_world->image_port_info->shape[EA_H], (float)yolo_world_ctx->yolo_world->image_port_info->shape[EA_W],
				(float)ea_display_obj_params(track_anything_ctx->display)->dis_win_h, (float)ea_display_obj_params(track_anything_ctx->display)->dis_win_w,
				&track_anything_ctx->yolo_world_roi));
		}
		clip_image_enc_ctx->params.log_level = params->log_level;
		clip_image_enc_ctx->params.clip_image_enc_model_path = params->clip_image_enc_model_path;
		clip_image_enc_ctx->params.max_batch_num = CLIP_IMAGE_ENC_MAX_OUT - 1;
		RVAL_OK(clip_image_encoder_init(clip_image_enc_ctx));
		RVAL_OK(feature_database_init(params->database_dir, clip_image_enc_ctx->valid_feature_len, params->log_level));
	} while (0);

	return rval;
}

static void track_anything_deinit(track_anything_ctx_t *track_anything_ctx)
{
	yolo_world_ctx_t *yolo_world_ctx = &track_anything_ctx->yolo_world_ctx;
	clip_image_enc_ctx_t *clip_image_enc_ctx = &track_anything_ctx->clip_image_enc_ctx;

	if (yolo_world_ctx) {
		yolo_world_text_encoder_deinit(yolo_world_ctx);
		yolo_world_backbone_deinit(yolo_world_ctx);
	}
	if (clip_image_enc_ctx) {
		clip_image_encoder_deinit(clip_image_enc_ctx);
	}

	feature_database_deinit();
	cv_env_deinit(track_anything_ctx);
	EA_LOG_NOTICE("track_anything_deinit\n");
}

static int draw_det_result(track_anything_ctx_t *track_anything_ctx)
{
	int rval = 0;
	int i = 0;
	char text[MAX_STR_LEN + 22];
	yolo_world_ctx_t *yolo_world_ctx = &track_anything_ctx->yolo_world_ctx;
	ea_yolo_world_det_result_t *yolo_world_det_result = &yolo_world_ctx->result;

	do {
		memset(text, 0, (MAX_STR_LEN + 22) * sizeof(char));
		// Draw global ROI box
		ea_display_obj_params(track_anything_ctx->display)->border_thickness = 8;
		ea_display_obj_params(track_anything_ctx->display)->box_color = EA_16_COLORS_GREEN;
		ea_display_set_bbox(track_anything_ctx->display, NULL, track_anything_ctx->yolo_world_roi.x_start,
			track_anything_ctx->yolo_world_roi.y_start, track_anything_ctx->yolo_world_roi.width, track_anything_ctx->yolo_world_roi.height);

		// draw object bbox in ROI box
		ea_display_obj_params(track_anything_ctx->display)->obj_win_w = 1.0f;
		ea_display_obj_params(track_anything_ctx->display)->obj_win_h = 1.0f;
		ea_display_obj_params(track_anything_ctx->display)->border_thickness = 2;
		ea_display_obj_params(track_anything_ctx->display)->font_size = 15;
		ea_display_obj_params(track_anything_ctx->display)->text_color = EA_16_COLORS_WHITE;


		for (i = 0; i < yolo_world_det_result->valid_det_count; i++) {
			if (strlen(track_anything_ctx->drawing_content.names[i])) {
				snprintf(text, MAX_STR_LEN + 22, "%s scores:%0.2f",
					track_anything_ctx->drawing_content.names[i],
					track_anything_ctx->drawing_content.similarity[i]);
				ea_display_obj_params(track_anything_ctx->display)->box_color = track_anything_ctx->drawing_content.box_color[i];
				ea_display_obj_params(track_anything_ctx->display)->text_color = track_anything_ctx->drawing_content.box_color[i];
			} else {
				snprintf(text, MAX_STR_LEN + 22, "%s", "Unrecognized");
				ea_display_obj_params(track_anything_ctx->display)->box_color = EA_16_COLORS_YELLOW;
				ea_display_obj_params(track_anything_ctx->display)->text_color = EA_16_COLORS_YELLOW;
			}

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

			ea_display_set_bbox(track_anything_ctx->display, text,
				yolo_world_det_result->detections[i].x_start * track_anything_ctx->yolo_world_roi.width + track_anything_ctx->yolo_world_roi.x_start,
				yolo_world_det_result->detections[i].y_start * track_anything_ctx->yolo_world_roi.height + track_anything_ctx->yolo_world_roi.y_start,
				(yolo_world_det_result->detections[i].x_end - yolo_world_det_result->detections[i].x_start) * track_anything_ctx->yolo_world_roi.width,
				(yolo_world_det_result->detections[i].y_end - yolo_world_det_result->detections[i].y_start) * track_anything_ctx->yolo_world_roi.height);
		}
	} while (0);

	return rval;
}

static int track_anything_run_loop(track_anything_ctx_t *track_anything_ctx)
{
	int rval = 0;
	track_anything_params_t *params = &track_anything_ctx->params;
	yolo_world_ctx_t *yolo_world_ctx = &track_anything_ctx->yolo_world_ctx;
	clip_image_enc_ctx_t *clip_image_enc_ctx = &track_anything_ctx->clip_image_enc_ctx;

	ea_clip_text_enc_t *clip_text_enc = yolo_world_ctx->clip_text_enc;
	ea_clip_image_enc_t *clip_image_enc = clip_image_enc_ctx->clip_image_enc;
	ea_yolo_world_det_result_t *yolo_world_det_result = NULL;
	ea_img_resource_data_t data;
	ea_tensor_t *tmp_batch_tensor = NULL;
	uint16_t *tokens_data = NULL;

	ea_roi_t roi;

	int clip_image_src_h = 0, clip_image_src_w = 0;

	ea_roi_t crop_pos[CLIP_IMAGE_ENC_MAX_OUT];
	ea_tensor_t *yolo_world_input_tensor = NULL;
	ea_tensor_t *clip_image_enc_input_tensor = NULL;
	size_t tmp_shape[4] = {0};

	int image_enc_h = 0, image_enc_w = 0;
	ea_roi_t share_roi;
	float scale_roi = 0.0f;

	const char *name;
	float similarity = 0.0f;
	int object_id = 0;

	int i = 0;
	EA_MEASURE_TIME_DECLARE();

	memset(&data, 0, sizeof(ea_img_resource_data_t));
	memset(&yolo_world_ctx->result, 0, sizeof(ea_yolo_world_det_result_t));
	memset(crop_pos, 0, sizeof(ea_roi_t) * CLIP_IMAGE_ENC_MAX_OUT);
	uint8_t *image_enc_in = NULL;

	int square_side_len = 0, center_x = 0, center_y = 0;
	ea_tensor_t *share_tensor_ptr[CLIP_IMAGE_ENC_MAX_OUT] = {NULL};

	do {
		ea_utils_env_callbacks_register();
		// prepare text feature with clip text enc
		if (params->text_encode_mode == 0) {
			for (i = 0; i < yolo_world_ctx->label_num; i++) {
				tmp_batch_tensor = ea_tensor_new_from_other_sub(yolo_world_ctx->clip_text_in->port, i, i+1); // [i, i+1)
				RVAL_ASSERT(tmp_batch_tensor != NULL);
				tokens_data = (uint16_t *)ea_tensor_data(tmp_batch_tensor);
				RVAL_ASSERT(tokens_data != NULL);
				RVAL_OK(ea_io_clip_tokenizer(&yolo_world_ctx->bpe, MAX_TOKEN_LENGTH, yolo_world_ctx->labels[i], tokens_data));
				if (tmp_batch_tensor != NULL) {
					ea_tensor_free(tmp_batch_tensor);
					tmp_batch_tensor = NULL;
				}
			}
			RVAL_OK(yolo_world_text_encoder_vp_forward(yolo_world_ctx, yolo_world_ctx->label_num));

			yolo_world_ctx->text_feature_in->port = ea_tensor_new_from_other_buffer(ea_tensor_mem_type(yolo_world_ctx->clip_text_out->port), 0, EA_F16,
				ea_tensor_shape(yolo_world_ctx->text_feature_in->port), ea_tensor_pitch(yolo_world_ctx->clip_text_out->port),
				ea_tensor_data(yolo_world_ctx->clip_text_out->port), ea_tensor_phys(yolo_world_ctx->clip_text_out->port));
		} else {
			yolo_world_ctx->text_feature_in->port = ea_tensor_new_from_file(EA_F16, yolo_world_ctx->yolo_world->text_feature_port_info->shape, params->text_feature_path);
		}

		// prepare src buffer for yoloworld and clip image enc
		while (track_anything_ctx->sig_flag != 1) {
			RVAL_OK(ea_img_resource_hold_data(track_anything_ctx->img_resource, &data));
			if (params->run_mode == RUN_MODE_LIVE) {
				RVAL_ASSERT(data.tensor_group != NULL);
				RVAL_ASSERT(data.tensor_num >= 1);

				if (params->use_pyramid) {
					if (yolo_world_input_tensor == NULL) {
						tmp_shape[EA_N] = ea_tensor_shape(data.tensor_group[params->pyramid[REID_PYD_ID]])[EA_N];
						tmp_shape[EA_C] = 3;
						tmp_shape[EA_H] = ea_tensor_shape(data.tensor_group[params->pyramid[REID_PYD_ID]])[EA_H];
						tmp_shape[EA_W] = ea_tensor_shape(data.tensor_group[params->pyramid[REID_PYD_ID]])[EA_W];
						yolo_world_input_tensor = ea_tensor_new(ea_tensor_dtype(data.tensor_group[params->pyramid[REID_PYD_ID]]), tmp_shape, 0);
					}
					RVAL_OK(ea_cvt_color_resize(data.tensor_group[params->pyramid[REID_PYD_ID]], yolo_world_input_tensor, EA_COLOR_YUV2RGB_NV12, EA_VP));

					if (clip_image_enc_input_tensor == NULL) {
						tmp_shape[EA_N] = ea_tensor_shape(data.tensor_group[params->pyramid[DET_PYD_ID]])[EA_N];
						tmp_shape[EA_C] = 3;
						tmp_shape[EA_H] = ea_tensor_shape(data.tensor_group[params->pyramid[DET_PYD_ID]])[EA_H];
						tmp_shape[EA_W] = ea_tensor_shape(data.tensor_group[params->pyramid[DET_PYD_ID]])[EA_W];
						clip_image_enc_input_tensor = ea_tensor_new(ea_tensor_dtype(data.tensor_group[params->pyramid[DET_PYD_ID]]), tmp_shape, 0);
					}
					RVAL_OK(ea_cvt_color_resize(data.tensor_group[params->pyramid[DET_PYD_ID]], clip_image_enc_input_tensor, EA_COLOR_YUV2RGB_NV12, EA_VP));

					RVAL_OK(track_anything_roi_cvt_abs(&track_anything_ctx->yolo_world_roi, &roi,
						(int)ea_tensor_shape(data.tensor_group[params->pyramid[REID_PYD_ID]])[EA_H],
						(int)ea_tensor_shape(data.tensor_group[params->pyramid[REID_PYD_ID]])[EA_W]));

					RVAL_OK(ea_crop_resize(&yolo_world_input_tensor, 1, &yolo_world_ctx->image_in->port, 1, &roi, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
					clip_image_src_h = ea_tensor_shape(data.tensor_group[params->pyramid[DET_PYD_ID]])[EA_H];
					clip_image_src_w = ea_tensor_shape(data.tensor_group[params->pyramid[DET_PYD_ID]])[EA_W];
				} else {
					if (yolo_world_input_tensor == NULL) {
						tmp_shape[EA_N] = ea_tensor_shape(data.tensor_group[0])[EA_N];
						tmp_shape[EA_C] = 3;
						tmp_shape[EA_H] = ea_tensor_shape(data.tensor_group[0])[EA_H];
						tmp_shape[EA_W] = ea_tensor_shape(data.tensor_group[0])[EA_W];
						yolo_world_input_tensor = ea_tensor_new(ea_tensor_dtype(data.tensor_group[0]), tmp_shape, 0);
					}
					RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], yolo_world_input_tensor, EA_COLOR_YUV2RGB_NV12, EA_VP));

					clip_image_enc_input_tensor = yolo_world_input_tensor;

					RVAL_OK(track_anything_roi_cvt_abs(&track_anything_ctx->yolo_world_roi, &roi, (int)ea_tensor_shape(data.tensor_group[0])[EA_H],
						(int)ea_tensor_shape(data.tensor_group[0])[EA_W]));

					RVAL_OK(ea_crop_resize(&yolo_world_input_tensor, 1, &yolo_world_ctx->image_in->port, 1, &roi, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
					clip_image_src_h = ea_tensor_shape(data.tensor_group[0])[EA_H];
					clip_image_src_w = ea_tensor_shape(data.tensor_group[0])[EA_W];
				}
			} else { // file mode
				if (data.tensor_group == NULL) {
					EA_LOG_NOTICE("All files are handled\n");
					break;
				}
				RVAL_OK(track_anything_roi_config((float)ea_tensor_shape(yolo_world_ctx->image_in->port)[EA_H], (float)ea_tensor_shape(yolo_world_ctx->image_in->port)[EA_W],
					(float)ea_tensor_shape(data.tensor_group[0])[EA_H], (float)ea_tensor_shape(data.tensor_group[0])[EA_W], &track_anything_ctx->yolo_world_roi));
				RVAL_OK(track_anything_roi_cvt_abs(&track_anything_ctx->yolo_world_roi, &roi, (int)ea_tensor_shape(data.tensor_group[0])[EA_H],
					(int)ea_tensor_shape(data.tensor_group[0])[EA_W]));

				// EA_COLOR_BGR2RGB
				// need to update for each image
				tmp_shape[EA_N] = ea_tensor_shape(data.tensor_group[0])[EA_N];
				tmp_shape[EA_C] = 3;
				tmp_shape[EA_H] = ea_tensor_shape(data.tensor_group[0])[EA_H];
				tmp_shape[EA_W] = ea_tensor_shape(data.tensor_group[0])[EA_W];
				yolo_world_input_tensor = ea_tensor_new(ea_tensor_dtype(data.tensor_group[0]), tmp_shape, 0);
				RVAL_OK(ea_cvt_color_resize(data.tensor_group[0], yolo_world_input_tensor, EA_COLOR_BGR2RGB, EA_VP));
				clip_image_enc_input_tensor = yolo_world_input_tensor;

				RVAL_OK(ea_crop_resize(&yolo_world_input_tensor, 1, &yolo_world_ctx->image_in->port, 1, &roi, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
				clip_image_src_h = ea_tensor_shape(data.tensor_group[0])[EA_H];
				clip_image_src_w = ea_tensor_shape(data.tensor_group[0])[EA_W];
			}

		#if 0
			if (params->run_mode == RUN_MODE_LIVE) {
				if (params->use_pyramid) {
					RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[params->pyramid[DET_PYD_ID]], EA_TENSOR_COLOR_MODE_YUV_NV12, "./yolo_world_src.jpg"));
					RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[params->pyramid[REID_PYD_ID]], EA_TENSOR_COLOR_MODE_YUV_NV12, "./clip_image_enc_src.jpg"));
				} else {
					RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[0], EA_TENSOR_COLOR_MODE_YUV_NV12, "./yolo_world_and_clip_image_enc_src.jpg"));
				}
				RVAL_OK(ea_tensor_to_jpeg(yolo_world_ctx->image_in->port, EA_TENSOR_COLOR_MODE_RGB, "./yolo_wolrd_input.jpg"));
			} else {
				RVAL_OK(ea_tensor_to_jpeg(data.tensor_group[0], EA_TENSOR_COLOR_MODE_BGR, "./yolo_world_and_clip_image_enc_src.jpg"));
				RVAL_OK(ea_tensor_to_jpeg(yolo_world_ctx->image_in->port, EA_TENSOR_COLOR_MODE_RGB, "./yolo_world_input.jpg"));
			}
		#endif
			if (params->print_time) {
				EA_MEASURE_TIME_START();
			}
			// run inference of yolo_world_backbone
			RVAL_OK(yolo_world_backbone_vp_forward(yolo_world_ctx, 1));
			EA_LOG_DEBUG("yolo world vp time: %ld us\n", yolo_world_ctx->yolo_world->inf_vp_time);

			yolo_world_det_result = &yolo_world_ctx->result;

			if (yolo_world_det_result->valid_det_count == 0) {
				RVAL_OK(draw_det_result(track_anything_ctx)); // draw global ROI box
				RVAL_OK(ea_display_refresh(track_anything_ctx->display, (void *)(unsigned long)data.dsp_pts));
				RVAL_OK(ea_img_resource_drop_data(track_anything_ctx->img_resource, &data));
				continue;
			}

			if (params->run_mode == RUN_MODE_LIVE) {
				RVAL_ASSERT(yolo_world_det_result->valid_det_count <= CLIP_IMAGE_ENC_MAX_OUT);
			} else {
				if (yolo_world_det_result->valid_det_count > 1) {
					EA_LOG_ERROR("To record database features with file mode, please make sure one and only one object is detected.\n");
					rval = -1;
					break;
				}
			}

			// preprocess detection result for clip image enc
			switch(params->proc_type_id) {
			case PROC_MODE_RESIZE:
				for (i = 0; i < yolo_world_det_result->valid_det_count; i++) {
					crop_pos[i].x =
						(int)clip_image_src_w *
						(yolo_world_det_result->detections[i].x_start * track_anything_ctx->yolo_world_roi.width + track_anything_ctx->yolo_world_roi.x_start);
					crop_pos[i].y =
						(int)clip_image_src_h *
						(yolo_world_det_result->detections[i].y_start * track_anything_ctx->yolo_world_roi.height + track_anything_ctx->yolo_world_roi.y_start);
					crop_pos[i].w =
						(int)clip_image_src_w *
						(yolo_world_det_result->detections[i].x_end - yolo_world_det_result->detections[i].x_start) * track_anything_ctx->yolo_world_roi.width;
					crop_pos[i].h =
						(int)clip_image_src_h *
						(yolo_world_det_result->detections[i].y_end - yolo_world_det_result->detections[i].y_start) * track_anything_ctx->yolo_world_roi.height;

					if (crop_pos[i].x < 0) {
						crop_pos[i].x = 0;
					}
					if (crop_pos[i].y < 0) {
						crop_pos[i].y = 0;
					}
					if (crop_pos[i].x + crop_pos[i].w > clip_image_src_w ) {
						crop_pos[i].w = clip_image_src_w - crop_pos[i].x;
					}
					if (crop_pos[i].y + crop_pos[i].h > clip_image_src_h) {
						crop_pos[i].h = clip_image_src_h - crop_pos[i].y;
					}
				}
				RVAL_OK(ea_crop_resize(&clip_image_enc_input_tensor, 1,
					&clip_image_enc_ctx->clip_image_in->port, 1, crop_pos, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
				break;
			// adaptive zoom width based on height, then padding the other area
			case PROC_MODE_PADDING:
				image_enc_h = (int)ea_tensor_shape(clip_image_enc_ctx->clip_image_in->port)[EA_H];
				image_enc_w = (int)ea_tensor_shape(clip_image_enc_ctx->clip_image_in->port)[EA_W];
				for (i = 0; i < yolo_world_det_result->valid_det_count; i++) {
					crop_pos[i].x =
						(int)clip_image_src_w *
						(yolo_world_det_result->detections[i].x_start * track_anything_ctx->yolo_world_roi.width + track_anything_ctx->yolo_world_roi.x_start);
					crop_pos[i].y =
						(int)clip_image_src_h *
						(yolo_world_det_result->detections[i].y_start * track_anything_ctx->yolo_world_roi.height + track_anything_ctx->yolo_world_roi.y_start);
					crop_pos[i].w =
						(int)clip_image_src_w *
						(yolo_world_det_result->detections[i].x_end - yolo_world_det_result->detections[i].x_start) * track_anything_ctx->yolo_world_roi.width;
					crop_pos[i].h =
						(int)clip_image_src_h *
						(yolo_world_det_result->detections[i].y_end - yolo_world_det_result->detections[i].y_start) * track_anything_ctx->yolo_world_roi.height;

					if (crop_pos[i].x < 0) {
						crop_pos[i].x = 0;
					}
					if (crop_pos[i].y < 0) {
						crop_pos[i].y = 0;
					}
					if (crop_pos[i].x + crop_pos[i].w > clip_image_src_w ) {
						crop_pos[i].w = clip_image_src_w - crop_pos[i].x;
					}
					if (crop_pos[i].y + crop_pos[i].h > clip_image_src_h) {
						crop_pos[i].h = clip_image_src_h - crop_pos[i].y;
					}

					scale_roi = (float)crop_pos[i].w / crop_pos[i].h;
					if (scale_roi < 1.0) {
						if (scale_roi < 0.4) scale_roi = 0.4f; // Avoid the detected object is too slim
						share_roi.x = (int)((image_enc_w - image_enc_w * scale_roi) / 2);
						share_roi.y = 0;
						share_roi.w = (int)(image_enc_w * scale_roi);
						share_roi.h = image_enc_h;
						share_tensor_ptr[i] = ea_tensor_new_from_other_roi(clip_image_enc_ctx->clip_image_in->port, i, 3, &share_roi);
					} else {
						share_tensor_ptr[i] = ea_tensor_new_from_other_roi(clip_image_enc_ctx->clip_image_in->port, i, 3, NULL);
					}
				}

				// Used to clear last ROI buffer, as ROI is not fixed
				image_enc_in = (uint8_t *)ea_tensor_data_for_write(clip_image_enc_ctx->clip_image_in->port, EA_CPU);
				memset(image_enc_in, 0, sizeof(uint8_t) * clip_image_enc_ctx->clip_image_enc->in_info->shape[EA_N]*
					clip_image_enc_ctx->clip_image_enc->in_info->shape[EA_C]*
					clip_image_enc_ctx->clip_image_enc->in_info->shape[EA_H]*
					clip_image_enc_ctx->clip_image_enc->in_info->pitch);

				RVAL_OK(ea_crop_resize(&clip_image_enc_input_tensor, 1, share_tensor_ptr,
					yolo_world_det_result->valid_det_count, crop_pos, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
				break;
			// crop square area with long side len by fixed center
			case PROC_MODE_CROP:
				for (i = 0; i < yolo_world_det_result->valid_det_count; i++) {
					crop_pos[i].x =
						(int)clip_image_src_w *
						(yolo_world_det_result->detections[i].x_start * track_anything_ctx->yolo_world_roi.width + track_anything_ctx->yolo_world_roi.x_start);
					crop_pos[i].y =
						(int)clip_image_src_h *
						(yolo_world_det_result->detections[i].y_start * track_anything_ctx->yolo_world_roi.height + track_anything_ctx->yolo_world_roi.y_start);
					crop_pos[i].w =
						(int)clip_image_src_w *
						(yolo_world_det_result->detections[i].x_end - yolo_world_det_result->detections[i].x_start) * track_anything_ctx->yolo_world_roi.width;
					crop_pos[i].h =
						(int)clip_image_src_h *
						(yolo_world_det_result->detections[i].y_end - yolo_world_det_result->detections[i].y_start) * track_anything_ctx->yolo_world_roi.height;

					center_x = crop_pos[i].x +  (int) (crop_pos[i].w / 2.0);
					center_y = crop_pos[i].y +  (int) (crop_pos[i].h / 2.0);

					if (((float)crop_pos[i].w < crop_pos[i].h)) {
						square_side_len =  crop_pos[i].h;
					} else {
						square_side_len =  crop_pos[i].w;
					}
					crop_pos[i].x = center_x - (int)(square_side_len / 2.0);
					crop_pos[i].y = center_y - (int)(square_side_len / 2.0);
					crop_pos[i].w = crop_pos[i].h = square_side_len;

					if (crop_pos[i].x < 0) {
						crop_pos[i].x = 0;
					}
					if (crop_pos[i].y < 0) {
						crop_pos[i].y = 0;
					}
					if (crop_pos[i].x + crop_pos[i].w > clip_image_src_w ) {
						crop_pos[i].w = clip_image_src_w - crop_pos[i].x;
					}
					if (crop_pos[i].y + crop_pos[i].h > clip_image_src_h) {
						crop_pos[i].h = clip_image_src_h - crop_pos[i].y;
					}
				}
				RVAL_OK(ea_crop_resize(&clip_image_enc_input_tensor, 1,
					&clip_image_enc_ctx->clip_image_in->port, 1, crop_pos, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
				break;
			default:
				printf("unknown process type\n");
				break;
			}

			// run batch inference of clip image enc
			EA_R_OK(clip_image_encoder_vp_forward(clip_image_enc_ctx, yolo_world_det_result->valid_det_count));

			EA_LOG_DEBUG("clip_image_enc vp time: %ld us\n", clip_image_enc->inf_vp_time);
			get_valid_features(track_anything_ctx,
				yolo_world_det_result->valid_det_count, &track_anything_ctx->clip_image_enc_result);

		#if 0	// save image data in tensor to JPEG file for debug
			if (params->log_level == EA_LOG_LEVEL_DEBUG && track_anything_ctx->clip_image_enc_result.valid_count == 1) {
				RVAL_OK(ea_tensor_to_jpeg(clip_image_enc_ctx->clip_image_in->port,
					EA_TENSOR_COLOR_MODE_RGB, "clip_image_enc_input.jpg"));
			}
		#endif

			// record image features in db
			if (params->run_mode == RUN_MODE_LIVE) {
				// get the bbox label by checking all the features in the database
				for (i = 0; i < track_anything_ctx->clip_image_enc_result.valid_count; i++) {
					name = feature_database_check(track_anything_ctx->clip_image_enc_result.feature_vectors[i],
						&similarity, &object_id);
					track_anything_ctx->drawing_content.box_color[i] = (ea_16_colors_t)object_id;
					memset(track_anything_ctx->drawing_content.names[i], 0, sizeof(track_anything_ctx->drawing_content.names[i]));

					if (name && similarity > params->sim_threshold) {
						snprintf(track_anything_ctx->drawing_content.names[i],
							sizeof(track_anything_ctx->drawing_content.names[i]), "%s", name);
						track_anything_ctx->drawing_content.similarity[i] = similarity;
						EA_LOG_NOTICE("++++++++++ %s %0.2f\n", name, similarity);
					}
				}

				// keyboard trigger, make sure only one object is in the view
				RVAL_OK(feature_database_record(track_anything_ctx->clip_image_enc_result.feature_vectors[0],
					yolo_world_det_result->valid_det_count));

				RVAL_OK(draw_det_result(track_anything_ctx));

				RVAL_OK(ea_display_refresh(track_anything_ctx->display, (void *)(unsigned long)data.dsp_pts));
			} else {
				if (feature_database_record_file_mode(track_anything_ctx->clip_image_enc_result.feature_vectors[0],
					yolo_world_det_result->valid_det_count) < 0) {
					RVAL_OK(ea_img_resource_drop_data(track_anything_ctx->img_resource, &data));
					break;
				}
			}

			if (params->print_time) {
				EA_MEASURE_TIME_END("Total time: ");
			}
			RVAL_OK(ea_img_resource_drop_data(track_anything_ctx->img_resource, &data));
		}
	} while (0);

	if (tmp_batch_tensor != NULL) {
		ea_tensor_free(tmp_batch_tensor);
		tmp_batch_tensor = NULL;
	}

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	track_anything_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&track_anything_ctx, 0, sizeof(track_anything_ctx_t));

	do {
		rval = init_param(argc, argv, &track_anything_ctx.params);
		if (rval < 0) {
			break;
		}

		RVAL_OK(track_anything_init(&track_anything_ctx));
		RVAL_OK(track_anything_run_loop(&track_anything_ctx));
	} while (0);

	track_anything_deinit(&track_anything_ctx);

	return rval;
}
