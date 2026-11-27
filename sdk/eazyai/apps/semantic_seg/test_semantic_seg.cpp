/*******************************************************************************
 * test_semantic_seg.cpp
 *
 * History:
 *  2024/11/25  - [Qiangqiang Zhang] created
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include <unistd.h>
#include <getopt.h>
#include <opencv2/opencv.hpp>

#include "eazyai.h"
#include "eazyai_inf.h"

#define TOPFORMER_INPUT_NAME				"input"
#define TOPFORMER_OUTPUT_NAME				"output"
#define SEMANTIC_SEG_RESULT_MAP_W			(1920)
#define SEMANTIC_SEG_RESULT_MAP_H			(1080)

// Just for reference
#if 0
#define TOPFORMER_CLASS_NUM (19)
static char TOPFORMER_CLASS_NAME[TOPFORMER_CLASS_NUM][EA_SEMANTIC_SEG_MAX_STR_LEN] = {
	"road", "sidewalk", "building", "wall", "fence", "pole",
	"traffic light", "traffic sign", "vegetation", "terrain", "sky", "person",
	"rider", "car", "truck", "bus", "train", "motorcycle",
	"bicycle"};
#endif

typedef struct semantic_seg_ctx_s {
	char input_name[EA_SEMANTIC_SEG_MAX_STR_LEN];
	char output_name[EA_SEMANTIC_SEG_MAX_STR_LEN];
	char model_path[EA_SEMANTIC_SEG_MAX_STR_LEN];

	ea_semantic_seg_t *inf_ctx;
	ea_tensor_t *input_tensor;
	ea_tensor_t *output_tensor;
	ea_tensor_t *map_tensor;

	int map_w;
	int map_h;
	int canvas_id;
	int stream_id;
	ea_img_resource_t *img_resource;
	ea_display_t *display;

	int draw_result;
	int log_level;
} semantic_seg_ctx_t;

EA_LOG_DEFINE_LOCAL_IN_FILE(EA_LOG_LEVEL_NOTICE);
static volatile int semantic_seg_run_flag = 1;


#define NO_ARG		0
#define HAS_ARG		1
static struct option long_options[] = {
	{"input_name", HAS_ARG, 0, 'i'},
	{"output_name", HAS_ARG, 0, 'o'},
	{"model_path", HAS_ARG, 0, 'm'},

	{"map_res", HAS_ARG, 0, 'p'},
	{"canvas_id", HAS_ARG, 0, 'c'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"draw_result", HAS_ARG, 0, 'd'},
	{"log_level", HAS_ARG, 0, 'l'},

	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0}
};

static const char *short_options = "i:o:m:p:c:s:d:l:h";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tSpecify the input name of model."},
	{"", "\tSpecify the output name of model."},
	{"", "\t\tSpecify the path of model."},

	{"", "\t\tSpecify the resolution of map for storing results. Such as(W,H): 1920,1080."},
	{"", "\t\tSpecify the canvas id."},
	{"", "\t\tSpecify the stream id."},
	{"", "\tThe flag for drawing the result."},
	{"", "\t\tSpecify the log_level."},

	{"", "\t\tPrint help info."},
};

static void usage(void)
{
	const char *itself = "Semantic Segmentation";
	uint32_t i = 0;

	printf("%s usage:\n", itself);
	for (i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; i++) {
		if (isalpha(long_options[i].val))
			printf("-%c ", long_options[i].val);
		else
			printf("   ");
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0)
			printf(" [%s]", hint[i].arg);
		printf("\t%s\n", hint[i].str);
	}

	printf("\nExample:\n"
		   "  test_semantic_seg -m cavalry_semantic_seg.bin \n"
	);
}

static int parse_param(int argc, char **argv, semantic_seg_ctx_t *semantic_seg_ctx)
{
	int rval = 0;
	int ch = 0, option_index = 0;
	int value = 0;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("The input name is empty !\n");
					rval = -1;
					break;
				}

				if (value >= EA_SEMANTIC_SEG_MAX_STR_LEN) {
					printf("The input name[%s] should be no more than %d characters\n", optarg, EA_SEMANTIC_SEG_MAX_STR_LEN);
					rval = -1;
					break;
				}

				snprintf(semantic_seg_ctx->input_name, sizeof(semantic_seg_ctx->input_name), "%s", optarg);
				break;
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					printf("The output name is empty !\n");
					rval = -1;
					break;
				}

				if (value >= EA_SEMANTIC_SEG_MAX_STR_LEN) {
					printf("The output name[%s] should be no more than %d characters\n", optarg, EA_SEMANTIC_SEG_MAX_STR_LEN);
					rval = -1;
					break;
				}

				snprintf(semantic_seg_ctx->output_name, sizeof(semantic_seg_ctx->output_name), "%s", optarg);
				break;
			case 'm':
				value = strlen(optarg);
				if (value == 0) {
					printf("The model path is empty !\n");
					rval = -1;
					break;
				}

				if (value >= EA_SEMANTIC_SEG_MAX_STR_LEN) {
					printf("The model path[%s] should be no more than %d characters\n", optarg, EA_SEMANTIC_SEG_MAX_STR_LEN);
					rval = -1;
					break;
				}

				snprintf(semantic_seg_ctx->model_path, sizeof(semantic_seg_ctx->model_path), "%s", optarg);
				break;
			case 'p':
				value = sscanf(optarg, "%d,%d", &semantic_seg_ctx->map_w, &semantic_seg_ctx->map_h);
				if (value != 2) {
					printf("The resolution of map is wrong !\n");
					rval = -1;
					break;
				}
				break;
			case 'c':
				semantic_seg_ctx->canvas_id = atoi(optarg);
				break;
			case 's':
				semantic_seg_ctx->stream_id = atoi(optarg);
				break;
			case 'd':
				semantic_seg_ctx->draw_result = !!atoi(optarg);
				break;

			case 'l':
				semantic_seg_ctx->log_level = atoi(optarg);
				if (semantic_seg_ctx->log_level < EA_LOG_LEVEL_NONE || semantic_seg_ctx->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("The log level[%d] is wrong \n", semantic_seg_ctx->log_level);
					rval = -1;
					break;
				}
				break;
			case 'h':
				usage();
				exit(0);

			default:
				printf("unknown option found: %d, %c\n", ch, ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, semantic_seg_ctx_t *semantic_seg_ctx)
{
	int rval = 0;

	// set default params
	semantic_seg_ctx->canvas_id = 1;
	semantic_seg_ctx->stream_id = 0;
	semantic_seg_ctx->draw_result = 1;
	semantic_seg_ctx->map_w = SEMANTIC_SEG_RESULT_MAP_W;
	semantic_seg_ctx->map_h = SEMANTIC_SEG_RESULT_MAP_H;
	semantic_seg_ctx->log_level = EA_LOG_LEVEL_NOTICE;
	snprintf(semantic_seg_ctx->input_name, sizeof(semantic_seg_ctx->input_name), "%s", TOPFORMER_INPUT_NAME);
	snprintf(semantic_seg_ctx->output_name, sizeof(semantic_seg_ctx->output_name), "%s", TOPFORMER_OUTPUT_NAME);

	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			rval = parse_param(argc, argv, semantic_seg_ctx);
			if (rval < 0) {
				break;
			}
		}

		EA_LOG_SET_LOCAL(semantic_seg_ctx->log_level);

		EA_LOG_NOTICE("Semantic Segmentation parameters:\n");
		EA_LOG_NOTICE("\tinput_name: %s\n", semantic_seg_ctx->input_name);
		EA_LOG_NOTICE("\toutput_name: %s\n", semantic_seg_ctx->output_name);
		EA_LOG_NOTICE("\tmodel_path: %s\n", semantic_seg_ctx->model_path);

		EA_LOG_NOTICE("\tthe resolution of result map is(WxH): %dx%d\n", semantic_seg_ctx->map_w, semantic_seg_ctx->map_h);
		EA_LOG_NOTICE("\tcanvas_id: %d\n", semantic_seg_ctx->canvas_id);
		EA_LOG_NOTICE("\tstream_id: %d\n", semantic_seg_ctx->stream_id);
		EA_LOG_NOTICE("\tdraw_result: %d\n", semantic_seg_ctx->draw_result);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", semantic_seg_ctx->log_level);
	} while (0);

	return rval;
}

static int init_256_color_table(ea_display_rgba_t *colors_table)
{
	int rval = EA_SUCCESS;
	int color_num = 256;
	int ind[256];
	int i = 0, shift = 0;

	do {
		EA_R_ASSERT(colors_table != NULL);
		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);

		for (i = 0; i < color_num; i++) {
			ind[i] = i;
		}

		// init color_num color and alpha table
		for (shift = 7; shift >= 0; shift--) {
			for (i = 0; i < color_num; i++) {
				colors_table[i].r |= ((ind[i] >> 0) & 1) << shift;
				colors_table[i].g |= ((ind[i] >> 1) & 1) << shift;
				colors_table[i].b |= ((ind[i] >> 2) & 1) << shift;
				colors_table[i].a = 200;
			}

			for (i = 0; i < color_num; i++) {
				ind[i] >>= 3;
			}
		}
	} while (0);

	return rval;
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = 0;
	ea_tensor_t *output = NULL;

	do {
		EA_R_ASSERT(arg != NULL);
		EA_R_ASSERT(rotate_type == 0);

		output = (ea_tensor_t *)arg;

		cv::Mat src_img(ea_tensor_shape(output)[EA_H], ea_tensor_shape(output)[EA_W], CV_8UC1,
			ea_tensor_data(output), ea_tensor_pitch(output));
		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);
		cv::resize(src_img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

static int cv_env_init(semantic_seg_ctx_t *semantic_seg_ctx)
{
	int rval = 0;
	int features = 0;
	ea_display_rgba_t colors_table[256];

	do {
		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;

		if (semantic_seg_ctx->draw_result) {
			features |= EA_ENV_ENABLE_OSD_STREAM;
		}

		EA_R_OK(ea_env_open(features));

		semantic_seg_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)semantic_seg_ctx->canvas_id);
		EA_R_ASSERT(semantic_seg_ctx->img_resource != NULL);

		if (semantic_seg_ctx->draw_result) {
			semantic_seg_ctx->display = ea_display_new(EA_DISPLAY_STREAM, semantic_seg_ctx->stream_id,
				EA_DISPLAY_256_COLORS, NULL);
			EA_R_ASSERT(semantic_seg_ctx->display != NULL);

			memset(colors_table, 0, sizeof(ea_display_rgba_t) * 256);
			EA_R_OK(init_256_color_table(colors_table));
			EA_R_OK(ea_display_set_256_colors_table(semantic_seg_ctx->display, colors_table, 256));
		}
	} while(0);

	if (rval < 0) {
		if (semantic_seg_ctx->display) {
			ea_display_free(semantic_seg_ctx->display);
			semantic_seg_ctx->display = NULL;
		}

		if (semantic_seg_ctx->img_resource) {
			ea_img_resource_free(semantic_seg_ctx->img_resource);
			semantic_seg_ctx->img_resource = NULL;
		}

		ea_env_close();
	}

	return rval;
}

static void cv_env_deinit(semantic_seg_ctx_t *semantic_seg_ctx)
{
	if (semantic_seg_ctx->display) {
		ea_display_free(semantic_seg_ctx->display);
		semantic_seg_ctx->display = NULL;
	}

	if (semantic_seg_ctx->img_resource) {
		ea_img_resource_free(semantic_seg_ctx->img_resource);
		semantic_seg_ctx->img_resource = NULL;
	}

	ea_env_close();
}

static int semantic_seg_init(semantic_seg_ctx_t *semantic_seg_ctx)
{
	int rval = 0;
	ea_semantic_seg_params_t params;
	ea_data_type_t dtype = EA_U8;
	ea_data_format_t data_format;
	size_t shape[EA_DIM] = {0};
	size_t pitch = 0;

	do {
		// env
		EA_R_OK(cv_env_init(semantic_seg_ctx));

		// init params for ea_semantic_seg_init
		memset(&params, 0, sizeof(ea_semantic_seg_params_t));
		params.input_name = semantic_seg_ctx->input_name;
		params.output_name = semantic_seg_ctx->output_name;
		params.model_path = semantic_seg_ctx->model_path;
		params.log_level = semantic_seg_ctx->log_level;

		semantic_seg_ctx->inf_ctx = ea_semantic_seg_init(&params);
		EA_R_ASSERT(semantic_seg_ctx->inf_ctx != NULL);

		// for run_inf
		/* new input tensor */
		dtype = semantic_seg_ctx->inf_ctx->input_info.data_type;
		data_format = semantic_seg_ctx->inf_ctx->input_info.data_format;
		memcpy(shape, semantic_seg_ctx->inf_ctx->input_info.shape, EA_DIM * sizeof(size_t));
		pitch = semantic_seg_ctx->inf_ctx->input_info.pitch;
		// The tensor data is stored in the cavalry memory so that it can be shared between CPU and VP.
		semantic_seg_ctx->input_tensor = ea_tensor_new(dtype, shape, pitch);
		EA_R_ASSERT(semantic_seg_ctx->input_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(semantic_seg_ctx->input_tensor, &data_format)); // For the dtype is EA_OTHER_xx

		/* new output tensor */
		dtype = semantic_seg_ctx->inf_ctx->output_info.data_type;
		data_format = semantic_seg_ctx->inf_ctx->output_info.data_format;
		memcpy(shape, semantic_seg_ctx->inf_ctx->output_info.shape, EA_DIM * sizeof(size_t));
		pitch = semantic_seg_ctx->inf_ctx->output_info.pitch;
		// The tensor data is stored in the cavalry memory so that it can be shared between CPU and VP.
		semantic_seg_ctx->output_tensor = ea_tensor_new(dtype, shape, pitch);
		EA_R_ASSERT(semantic_seg_ctx->output_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(semantic_seg_ctx->output_tensor, &data_format)); // For the dtype is EA_OTHER_xx

		/* new map tensor */
		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = semantic_seg_ctx->map_h;
		shape[EA_W] = semantic_seg_ctx->map_w;
		semantic_seg_ctx->map_tensor = ea_tensor_new(EA_U8, shape, 0/*default alignment*/);
		EA_R_ASSERT(semantic_seg_ctx->map_tensor != NULL);

		if (semantic_seg_ctx->draw_result) {
			EA_R_OK(ea_display_set_256_colors_image_with_cb(semantic_seg_ctx->display, draw_256_colors_image,
				semantic_seg_ctx->map_tensor));
		}
	} while (0);

	return rval;
}

static void semantic_seg_deinit(semantic_seg_ctx_t *semantic_seg_ctx)
{
	if (semantic_seg_ctx->map_tensor) {
		ea_tensor_free(semantic_seg_ctx->map_tensor);
	}
	if (semantic_seg_ctx->output_tensor) {
		ea_tensor_free(semantic_seg_ctx->output_tensor);
	}
	if (semantic_seg_ctx->input_tensor) {
		ea_tensor_free(semantic_seg_ctx->input_tensor);
	}

	if (semantic_seg_ctx->inf_ctx) {
		ea_semantic_seg_deinit(semantic_seg_ctx->inf_ctx);
	}

	cv_env_deinit(semantic_seg_ctx);

	EA_LOG_NOTICE("semantic_seg deinit\n");
}

static int resize_semantic_seg_result(ea_tensor_t *output_tensor, ea_tensor_t *map_tensor)
{
	int rval = 0;

	do {
		EA_R_ASSERT(output_tensor != NULL);
		EA_R_ASSERT(map_tensor != NULL);
		EA_R_ASSERT(ea_tensor_dtype(output_tensor) == EA_U8);
		EA_R_ASSERT(ea_tensor_dtype(map_tensor) == EA_U8);

		cv::Mat src(ea_tensor_shape(output_tensor)[EA_H], ea_tensor_shape(output_tensor)[EA_W], CV_8UC1,
			ea_tensor_data(output_tensor), ea_tensor_pitch(output_tensor));
		cv::Mat dst(ea_tensor_shape(map_tensor)[EA_H], ea_tensor_shape(map_tensor)[EA_W], CV_8UC1,
			ea_tensor_data(map_tensor), ea_tensor_pitch(map_tensor));

		cv::resize(src, dst, dst.size(), 0.0, 0.0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

static int semantic_seg_run_loop(semantic_seg_ctx_t *semantic_seg_ctx)
{
	int rval = 0;
	ea_img_resource_data_t data;

	unsigned long loop = 50;
	unsigned long loop_cnt = 0;
	unsigned long start_time = 0;
	unsigned long end_time = 0;
	unsigned long loop_time = 0;
	unsigned long sum_time = 0;

	while (semantic_seg_run_flag) {
		memset(&data, 0, sizeof(ea_img_resource_data_t));
		EA_R_OK(ea_img_resource_hold_data(semantic_seg_ctx->img_resource, &data));

		start_time = ea_gettime_us();

		EA_R_ASSERT(data.tensor_group != NULL);
		EA_R_ASSERT(data.tensor_num >= 1);
		EA_R_OK(ea_cvt_color_resize(data.tensor_group[0], semantic_seg_ctx->input_tensor,
			EA_COLOR_YUV2RGB_NV12, EA_VP)); // refer to cvt.yaml

		EA_R_OK(ea_semantic_seg_inf(semantic_seg_ctx->inf_ctx, semantic_seg_ctx->input_tensor, semantic_seg_ctx->output_tensor));

		EA_R_OK(resize_semantic_seg_result(semantic_seg_ctx->output_tensor, semantic_seg_ctx->map_tensor));

		// Calculate time
		end_time = ea_gettime_us();
		loop_time = end_time - start_time;
		loop_cnt ++;
		sum_time += loop_time;
		if (loop_cnt % loop == 0) {
			EA_LOG_NOTICE("Loop time: %lu us, FPS: %.2f\n", sum_time / loop, (float)1000000 * loop / sum_time);
			loop_cnt = 0;
			sum_time = 0;
		}

		// draw result
		if (semantic_seg_ctx->draw_result) {
			EA_R_OK(ea_display_refresh(semantic_seg_ctx->display, (void *)(unsigned long)data.dsp_pts));
		}

		ea_img_resource_drop_data(semantic_seg_ctx->img_resource, &data);
	}

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	semantic_seg_run_flag = 0;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	semantic_seg_ctx_t semantic_seg_ctx;
	memset(&semantic_seg_ctx, 0, sizeof(semantic_seg_ctx_t));

	do {
		rval = init_param(argc, argv, &semantic_seg_ctx);
		if (rval < 0) {
			break;
		}

		EA_R_OK(semantic_seg_init(&semantic_seg_ctx));
		EA_R_OK(semantic_seg_run_loop(&semantic_seg_ctx));
	} while (0);

	semantic_seg_deinit(&semantic_seg_ctx);

	return rval;
}
