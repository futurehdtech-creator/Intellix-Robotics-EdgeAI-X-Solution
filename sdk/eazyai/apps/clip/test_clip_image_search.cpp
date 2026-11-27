/*******************************************************************************
 * test_clip_image_search.cpp
 *
 * History:
 *  2024/08/02  - [Ying-Jie Xue] created
 *  2025/07/22  - [Ying-Jie Xue] modified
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
#include <eazyai_postprocess.h>


#define MAX_PATH_STRLEN			(256)

#define PARH_BASE				"/tmp/image_search_results.txt"

#define NO_ARG 0
#define HAS_ARG 1

typedef struct confidence_levels_s {
	float score;
	char image_info[MAX_PATH_STRLEN];
} confidence_levels_t;

typedef struct clip_params_s {
	char image_model_path[MAX_PATH_STRLEN];
	char base_image_path[MAX_PATH_STRLEN];
	char images_path[MAX_PATH_STRLEN];
	char save_path[MAX_PATH_STRLEN];
	char result_json_path[MAX_PATH_STRLEN];
	char work_dir[MAX_PATH_STRLEN];

	int disable_output_fp16_2_fp32;
	uint32_t nvp_affinity;
	int top_k;
	int paddingcrop;
	int empty_work_dir;
	uint32_t batch_num;
	int log_level;
} clip_params_t;

typedef struct clip_ctx_s {
	int sig_flag;
	int top_k;
	char base_image_path[MAX_PATH_STRLEN];
	char save_path[MAX_PATH_STRLEN];
	char result_json_path[MAX_PATH_STRLEN];
	char **images;
	int images_count;
	uint32_t batch_num;
	int paddingcrop;

	ea_clip_image_enc_t *clip_image;
	ea_clip_port_t *clip_image_in;
	ea_clip_port_t *clip_image_out;
	confidence_levels_t *confidence_levels;
} clip_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static clip_ctx_t clip_ctx;

static struct option long_options[] = {
	{"img_enc_model", HAS_ARG, 0, 'm'},
	{"ref_image", HAS_ARG, 0, 'r'},
	{"image_list", HAS_ARG, 0, 'i'},
	{"save_result", HAS_ARG, 0, 's'},
	{"result_json", HAS_ARG, 0, 'j'},
	{"work_dir", HAS_ARG, 0, 'w'},
	{"top_k", HAS_ARG, 0, 'k'},
	{"batch_num", HAS_ARG, 0, 'b'},
	{"nvp_affinity", HAS_ARG, 0, 'n'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"paddingcrop", NO_ARG, 0, 'p'},
	{"dis_auto_odfc", NO_ARG, 0, 'd'},
	{0, 0, 0, 0}
};

static const char *short_options = "m:r:i:s:j:w:k:b:n:l:pd";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\tSpecify the path of clip image encoder model."},
	{"", "\t\tSpecify the path of base line image."},
	{"", "\t\tSpecify the path of image list, it is txt file. It can be a image name or an absolute path, and if it is an absolute path, '-w' is not required."},
	{"", "\tSpecify the path to save image search results, which is a TXT text. The default path is located in /tmp/."},
	{"", "\tSpecify the path to save image search results as JSON for Web integration."},
	{"", "\t\tSpecify the base path of image files. The default path is empty."},
	{"", "\t\tSpecify the top_k value of image search. The default value is 1, it cannot be greater than the number of given images."},
	{"", "\t\tSpecify the batch_num value for images forward. The default value is 1."},
	{"", "\tSpecify NVP affinity for multi-core CVflow platform. Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... Default automatic allocation."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\tSpecify the image cropping method, either center point cropping or adding padding. By default, crop to equal width and height."},
	{"", "\tDisable output float32 data from float16 data on non-float32 CVflow ARCH. Default is enable."},
};

static void usage(void)
{
	printf("\ntest_clip_image_search usage:\n");
	printf("\tThis is a text search image APP based on CLIP, which can search multiple images through a reference image "
			"and obtain the desired results for users.\n\n");
	printf("\timg_enc_model: The image encoder model which is used to extract image feature.\n"
				"\tref_image: Reference image, used to search for other similar images.\n"
				"\timage_list: The image library list is a txt file used to store the names of the images to be retrieved.\n"
				"\twork_dir: The path to store the image library.\n"
				"\tsave_result: Store the search results.\n\n");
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
			"test_clip_image_search -m clip_image_encoder.bin -r ./image.jpg -i ./image/image_paths.txt "
			"-k 4 -w /sdcard/mmcblk1p1/clip/dra_img -b 1 \n"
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
			case 'm':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of clip_image_encoder model path is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->image_model_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'r':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of base line image is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->base_image_path, MAX_PATH_STRLEN, "%s", optarg);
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
			case 'd':
				params->disable_output_fp16_2_fp32 = 1;
				break;
			case 's':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of image search result file is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->save_path, MAX_PATH_STRLEN, "%s", optarg);
				break;
			case 'j':
				value = strlen(optarg);
				if (value == 0) {
					printf("[Error] The path of image search JSON result file is empty\n");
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
	int rval = -1;
	struct stat file_stat;

	if (stat(path, &file_stat) == 0 && S_ISREG(file_stat.st_mode)) {
		rval = 0;
	}

	return rval;
}

static int images_file_init(clip_ctx_t *clip_ctx, clip_params_t *params)
{
	int rval = 0;
	int image_index = 0;
	char buffer[MAX_PATH_STRLEN];
	FILE *file = NULL;

	do {
		file = fopen(params->images_path, "r");
		EA_R_ASSERT(file != NULL);

		while (fgets(buffer, MAX_PATH_STRLEN, file)) {
			char *line = buffer;
			size_t newline_pos = strcspn(line, "\n\r");
			if (newline_pos < strlen(line)) {
				line[newline_pos] = '\0';
			}
			while (isspace(*line)) line++;
			if (*line == '\0') continue;

			if (params->empty_work_dir) {
				if (is_file(line) < 0) {
					EA_LOG_ERROR("The image path: <%s> does not exist and will be filtered.\n", line);
					continue;
				}
			} else {
				size_t work_dir_len = strlen(params->work_dir);
				size_t line_len = strlen(line);
				// +2 for '/' and '\0'
				size_t combined_len = work_dir_len + 1 + line_len + 1;
				char *combined_path = (char *)malloc(combined_len);
				if (combined_path == NULL) {
					EA_LOG_ERROR("Failed to allocate memory for combined_path.\n");
					rval = -1;
					break;
				}
				snprintf(combined_path, combined_len, "%s/%s", params->work_dir, line);
				if (is_file(combined_path) < 0) {
					EA_LOG_ERROR("The image path: <%s> does not exist and will be filtered.\n", combined_path);
					free(combined_path);
					continue;
				}
				free(combined_path);
			}
			clip_ctx->images_count++;
		}

		if (clip_ctx->images_count <= 0) {
			EA_LOG_ERROR("No valid images found.\n");
			rval = -1;
			break;
		}

		clip_ctx->images = (char **)malloc(clip_ctx->images_count * sizeof(char *));
		EA_R_ASSERT(clip_ctx->images != NULL);
		clip_ctx->confidence_levels = (confidence_levels_t *)malloc(clip_ctx->images_count * sizeof(confidence_levels_t));
		EA_R_ASSERT(clip_ctx->confidence_levels != NULL);

		rewind(file);

		while (fgets(buffer, MAX_PATH_STRLEN, file)) {
			char *line = buffer;
			while (isspace(*line)) {
				line++;
			}
			if (*line == '\0') {
				continue;
			}

			size_t len = strlen(line);
			while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
				line[--len] = '\0';
			}

			if (params->empty_work_dir) {
				if (is_file(line) < 0) continue;
				clip_ctx->images[image_index] = strdup(line);
				EA_LOG_DEBUG("work_dir is empty, image[%d] path is: %s\n", image_index, line);
			} else {
				size_t work_dir_len = strlen(params->work_dir);
				size_t line_len = strlen(line);
				size_t combined_len = work_dir_len + 1 + line_len + 1;
				char *combined_path = (char *)malloc(combined_len);
				if (combined_path == NULL) {
					EA_LOG_ERROR("Failed to allocate memory for combined_path.\n");
					rval = -1;
					break;
				}
				snprintf(combined_path, combined_len, "%s/%s", params->work_dir, line);
				if (is_file(combined_path) < 0) {
					free(combined_path);
					continue;
				}
				clip_ctx->images[image_index] = strdup(combined_path);
				EA_LOG_DEBUG("work_dir is not empty, combined image[%d] path is: %s\n", image_index, combined_path);
				free(combined_path);
			}
			image_index++;
		}
		fclose(file);

		EA_LOG_DEBUG("total images numbers: %d\n", clip_ctx->images_count);
		if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
			for (int i = 0; i < clip_ctx->images_count; i++) {
				printf("prompt: %s\n", clip_ctx->images[i]);
			}
		}
	} while (0);

	return rval;
}

static void images_file_deinit(clip_ctx_t *clip_ctx)
{
	if (clip_ctx->images) {
		for (int i = 0; i < clip_ctx->images_count; i++) {
			free(clip_ctx->images[i]);
			clip_ctx->images[i] = NULL;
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
	params->disable_output_fp16_2_fp32 = 0;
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
		EA_LOG_NOTICE("\tThe path of the base line image: %s\n", params->base_image_path);
		EA_LOG_NOTICE("\tThe path of the images: %s\n", params->images_path);
		EA_LOG_NOTICE("\tThe path of the image search result file: %s\n", params->save_path);
		if (strlen(params->result_json_path) > 0) {
			EA_LOG_NOTICE("\tThe path of the image search JSON result file: %s\n", params->result_json_path);
		}
		EA_LOG_NOTICE("\tThe absolute base path of the images: %s\n", params->work_dir);
		EA_LOG_NOTICE("\tThe top_k value of clip: %d\n", params->top_k);
		EA_LOG_NOTICE("\tThe batch_num value of clip: %d\n", params->batch_num);
		EA_LOG_NOTICE("\tThe nvp_affinity bitmap of clip: %d\n", params->nvp_affinity);
		EA_LOG_NOTICE("\tdisable output float32 data from float16 data on non-float32 CVflow ARCH: %s\n", params->disable_output_fp16_2_fp32 == 0 ? "False" : "True");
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

	do {
		EA_R_ASSERT(clip_ctx != NULL);
		EA_R_ASSERT(params != NULL);

		EA_R_OK(cv_env_init(clip_ctx, params));

		clip_ctx->top_k = params->top_k;
		clip_ctx->batch_num = params->batch_num;
		clip_ctx->paddingcrop = params->paddingcrop;
		snprintf(clip_ctx->base_image_path, MAX_PATH_STRLEN, "%s", params->base_image_path);
		snprintf(clip_ctx->save_path, MAX_PATH_STRLEN, "%s", params->save_path);
		snprintf(clip_ctx->result_json_path, MAX_PATH_STRLEN, "%s", params->result_json_path);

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
		clip_image_params.disable_output_fp16_2_fp32 = params->disable_output_fp16_2_fp32;
		clip_image_params.nvp_affinity = params->nvp_affinity;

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
	fprintf(fp, "  \"type\": \"image_search\",\n");
	fprintf(fp, "  \"reference_image\": ");
	write_json_string(fp, clip_ctx->base_image_path);
	fprintf(fp, ",\n");
	fprintf(fp, "  \"top_k\": %d,\n", clip_ctx->top_k);
	fprintf(fp, "  \"items\": [\n");
	for (int i = 0; i < clip_ctx->top_k; ++i) {
		fprintf(fp, "    {\n");
		fprintf(fp, "      \"rank\": %d,\n", i + 1);
		fprintf(fp, "      \"image_path\": ");
		write_json_string(fp, clip_ctx->confidence_levels[i].image_info);
		fprintf(fp, ",\n");
		fprintf(fp, "      \"score\": %.8f\n", clip_ctx->confidence_levels[i].score);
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
		ea_clip_image_enc_deinit(clip_ctx->clip_image);
		clip_env_deinit(clip_ctx);
		images_file_deinit(clip_ctx);
	}
	EA_LOG_NOTICE("clip_deinit\n");
}

static int clip_image_crop_process(char *image_path, ea_tensor_t *dst)
{
	int rval = 0;
	ea_tensor_t *image_tensor = NULL;
	ea_tensor_t *cropped_tensor = NULL;

	do {
		EA_R_ASSERT(image_path != NULL);
		EA_R_ASSERT(dst != NULL);

		image_tensor = ea_tensor_new_from_image(image_path);
		EA_R_ASSERT(image_tensor != NULL);

		const size_t *image_shape = ea_tensor_shape(image_tensor);
		EA_R_ASSERT(image_shape != NULL);

		int image_height = image_shape[EA_H];
		int image_width = image_shape[EA_W];
		int crop_size = (image_width < image_height) ? image_width : image_height;

		ea_roi_t crop_roi = {0, 0, 0, 0};
		crop_roi.w = crop_size;
		crop_roi.h = crop_size;
		crop_roi.x = (image_width - crop_size) / 2;
		crop_roi.y = (image_height - crop_size) / 2;

		EA_LOG_DEBUG("Crop size: x: %d y: %d w: %d h: %d\n", crop_roi.x, crop_roi.y, crop_roi.w, crop_roi.h);

		size_t crop_shape[4] = {
			image_shape[EA_N],
			image_shape[EA_C],
			(size_t)crop_roi.h,
			(size_t)crop_roi.w
		};

		cropped_tensor = ea_tensor_new(ea_tensor_dtype(image_tensor), crop_shape, 0);
		EA_R_ASSERT(cropped_tensor != NULL);

		EA_R_OK(ea_crop_resize(&image_tensor, 1, &cropped_tensor, 1, &crop_roi, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		EA_R_OK(ea_cvt_color_resize(cropped_tensor, dst, EA_COLOR_BGR2RGB, EA_VP));
	} while (0);

	if (image_tensor != NULL) {
		ea_tensor_free(image_tensor);
		image_tensor = NULL;
	}
	if (cropped_tensor != NULL) {
		ea_tensor_free(cropped_tensor);
		cropped_tensor = NULL;
	}

	return rval;
}

static int clip_image_padding_process(char *image_path, ea_tensor_t *dst)
{
	int rval = EA_SUCCESS;
	ea_tensor_t *padded_tensor = NULL;

	do {
		EA_R_ASSERT(image_path != NULL);
		EA_R_ASSERT(dst != NULL);

		cv::Mat input_img = cv::imread(image_path);
		if (input_img.empty()) {
			EA_LOG_ERROR("Error loading image: %s\n", image_path);
			rval = -1;
			break;
		}

		int max_side = std::max(input_img.cols, input_img.rows);
		size_t shape[4] = {1, 3, (size_t)max_side, (size_t)max_side};
		padded_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(padded_tensor);

		int top = (max_side - input_img.rows) / 2;
		int bottom = max_side - input_img.rows - top;
		int left = (max_side - input_img.cols) / 2;
		int right = max_side - input_img.cols - left;

		cv::Mat padded_image;
		cv::copyMakeBorder(input_img, padded_image, top, bottom, left, right, cv::BORDER_REPLICATE);

		uint8_t *padded_data = (uint8_t *)ea_tensor_data(padded_tensor);
		EA_R_ASSERT(padded_data);

		std::vector<cv::Mat> channels;
		cv::split(padded_image, channels);
		int channel_size = padded_image.rows * padded_image.cols;
		for (int c = 0; c < 3; ++c) {
			memcpy(padded_data + c * channel_size, channels[c].data, channel_size);
		}

		EA_R_OK(ea_cvt_color_resize(padded_tensor, dst, EA_COLOR_BGR2RGB, EA_VP));

		if (padded_tensor) {
			ea_tensor_free(padded_tensor);
			padded_tensor = NULL;
		}
	} while (0);

	if (rval < 0 && padded_tensor) {
		ea_tensor_free(padded_tensor);
		padded_tensor = NULL;
	}

	return rval;
}

static int clip_run_loop(clip_ctx_t *clip_ctx)
{
	int rval = EA_SUCCESS;
	int image_index = 0, result_index = 0;
	int unprocessed_image_count = 0;
	uint32_t batch_index = 0;
	ea_clip_image_enc_t *clip_image_net = clip_ctx->clip_image;
	ea_tensor_t *tmp_batch_tensor = NULL;
	ea_postproc_tensor_t base_tensor;
	ea_postproc_tensor_t image_tensor;
	ea_postproc_tensor_t logits_tensor;

	do {
		EA_R_ASSERT(clip_ctx != NULL);

		memset(&logits_tensor, 0, sizeof(logits_tensor));
		for (int i = 0; i < 4; ++i) {
			logits_tensor.shape[i] = 1;
		}
		logits_tensor.data_format = EA_P_F32;
		logits_tensor.p_buffer = (float *)malloc(sizeof(float));
		EA_R_ASSERT(logits_tensor.p_buffer != NULL);

		tmp_batch_tensor = ea_tensor_new_from_other_sub(clip_ctx->clip_image_in->port, 0, 1);
		EA_R_ASSERT(tmp_batch_tensor != NULL);
		if (clip_ctx->paddingcrop) {
			EA_R_OK(clip_image_padding_process(clip_ctx->base_image_path, tmp_batch_tensor));
		} else {
			EA_R_OK(clip_image_crop_process(clip_ctx->base_image_path, tmp_batch_tensor));
		}
		ea_tensor_free(tmp_batch_tensor);
		tmp_batch_tensor = NULL;

		EA_R_OK(ea_clip_image_enc_inf(clip_image_net, clip_ctx->clip_image_in, clip_ctx->clip_image_out, 1));
		EA_LOG_NOTICE("clip image encoder VP times: %lu us\n", clip_image_net->inf_vp_time);

		tmp_batch_tensor = ea_tensor_new_from_other_sub(clip_ctx->clip_image_out->port, 0, 1);
		EA_R_ASSERT(tmp_batch_tensor != NULL);

		for (int i = 0; i < 4; ++i) {
			base_tensor.shape[i] = ea_tensor_shape(tmp_batch_tensor)[i];
		}
		base_tensor.data_format = EA_P_F32;
		base_tensor.pitch = ea_tensor_pitch(tmp_batch_tensor);
		size_t tensor_data_size = ea_tensor_size(tmp_batch_tensor);
		base_tensor.p_buffer = (uint8_t *)malloc(tensor_data_size);
		EA_R_ASSERT(base_tensor.p_buffer != NULL);
		memcpy(base_tensor.p_buffer, ea_tensor_data(tmp_batch_tensor), tensor_data_size);
		ea_tensor_free(tmp_batch_tensor);
		tmp_batch_tensor = NULL;

		EA_R_OK(ea_normalization_by_norm(&base_tensor, &base_tensor, EA_P_NORM_L2));

		unprocessed_image_count = clip_ctx->images_count;
		image_index = 0;
		result_index = 0;
		batch_index = 0;

		while (image_index < clip_ctx->images_count) {
			tmp_batch_tensor = ea_tensor_new_from_other_sub(clip_ctx->clip_image_in->port, batch_index, batch_index + 1);
			EA_R_ASSERT(tmp_batch_tensor != NULL);
			if (clip_ctx->paddingcrop) {
				EA_R_OK(clip_image_padding_process(clip_ctx->images[image_index], tmp_batch_tensor));
			} else {
				EA_R_OK(clip_image_crop_process(clip_ctx->images[image_index], tmp_batch_tensor));
			}
			ea_tensor_free(tmp_batch_tensor);
			tmp_batch_tensor = NULL;

			++batch_index;
			--unprocessed_image_count;
			++image_index;

			if (batch_index == clip_ctx->batch_num || unprocessed_image_count == 0) {
				EA_R_OK(ea_clip_image_enc_inf(clip_image_net, clip_ctx->clip_image_in, clip_ctx->clip_image_out, batch_index));
				EA_LOG_NOTICE("clip image encoder VP times: %lu us\n", clip_image_net->inf_vp_time);

				for (uint32_t k = 0; k < batch_index; ++k) {
					tmp_batch_tensor = ea_tensor_new_from_other_sub(clip_ctx->clip_image_out->port, k, k + 1);
					EA_R_ASSERT(tmp_batch_tensor != NULL);

					for (int m = 0; m < 4; ++m) {
						image_tensor.shape[m] = ea_tensor_shape(tmp_batch_tensor)[m];
					}
					image_tensor.p_buffer = (uint8_t *)ea_tensor_data(tmp_batch_tensor);
					image_tensor.data_format = EA_P_F32;
					image_tensor.pitch = ea_tensor_pitch(tmp_batch_tensor);

					EA_R_OK(ea_normalization_by_norm(&image_tensor, &image_tensor, EA_P_NORM_L2));
					EA_R_OK(ea_matmul(&base_tensor, &image_tensor, &logits_tensor, 100.0f, 0, 1));

					memset(&clip_ctx->confidence_levels[result_index], 0, sizeof(confidence_levels_t));
					clip_ctx->confidence_levels[result_index].score = ((float *)logits_tensor.p_buffer)[0];
					snprintf(clip_ctx->confidence_levels[result_index].image_info, MAX_PATH_STRLEN, "%s", clip_ctx->images[result_index]);
					++result_index;

					ea_tensor_free(tmp_batch_tensor);
					tmp_batch_tensor = NULL;

					if (clip_ctx->sig_flag == 1) break;
				}
				batch_index = 0;
				if (clip_ctx->sig_flag == 1) break;
			}
			if (clip_ctx->sig_flag == 1) break;
		}

		free(base_tensor.p_buffer);
		base_tensor.p_buffer = NULL;
		free(logits_tensor.p_buffer);
		logits_tensor.p_buffer = NULL;

		if (clip_ctx->sig_flag == 1) break;

		for (int i = 0; i < clip_ctx->images_count - 1; ++i) {
			for (int j = 0; j < clip_ctx->images_count - i - 1; ++j) {
				if (clip_ctx->confidence_levels[j].score < clip_ctx->confidence_levels[j + 1].score) {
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

		FILE *result_file = fopen(clip_ctx->save_path, "w");
		EA_R_ASSERT(result_file != NULL);
		EA_R_OK(write_result_json(clip_ctx));
		printf("\n\n\t==============================result==============================\n");
		printf("\tThe image matched to base line image < %s > includes: \n", clip_ctx->base_image_path);
		for (int i = 0; i < clip_ctx->top_k; ++i) {
			printf("\t\t[%s:  %3.2f]\n", clip_ctx->confidence_levels[i].image_info, clip_ctx->confidence_levels[i].score);
			fprintf(result_file, "%s\n", clip_ctx->confidence_levels[i].image_info);
		}
		printf("\n\tThe image path for text search is saved in < %s >.\n", clip_ctx->save_path);
		printf("\n\tImage search completed.\n");
		printf("\t==================================================================\n\n");
		fclose(result_file);
	} while (0);

	if (rval < 0) {
		if (tmp_batch_tensor != NULL) {
			ea_tensor_free(tmp_batch_tensor);
			tmp_batch_tensor = NULL;
		}
		if (base_tensor.p_buffer != NULL) {
			free(base_tensor.p_buffer);
			base_tensor.p_buffer = NULL;
		}
		if (logits_tensor.p_buffer != NULL) {
			free(logits_tensor.p_buffer);
			logits_tensor.p_buffer = NULL;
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
