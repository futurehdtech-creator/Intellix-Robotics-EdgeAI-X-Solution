/*******************************************************************************
 * test_hitnet.cpp
 *
 * History:
 *  2023/02/14 - [Zhenwu Xue] create file
 *  2023/11/22 - [Yang Cao] modify file
 *
 * Copyright (c) 2023 Ambarella International LP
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <getopt.h>

#include <opencv2/opencv.hpp>

#include <eazyai.h>

#include "hitnet.h"

using namespace cv;

#define INPUT_IMAGE_HEIGHT 1080
#define INPUT_IMAGE_WIDTH 1920
#define INPUT_ROI_WIDTH 800

#define FEATURE_EXTRACTION_INPUT0_NAME "onnx::Mul_0"
#define FEATURE_EXTRACTION_INPUT1_NAME "onnx::Mul_1"
#define FEATURE_EXTRACTION_OUTPUT0_NAME "/model/feature_extractor/up_1/merge_conv/merge_conv.5/LeakyRelu_output_0"
#define FEATURE_EXTRACTION_OUTPUT1_NAME "/model/feature_extractor/up_2/merge_conv/merge_conv.5/LeakyRelu_output_0"
#define FEATURE_EXTRACTION_OUTPUT2_NAME "/model/feature_extractor/up_0/merge_conv/merge_conv.5/LeakyRelu_output_0"
#define FEATURE_EXTRACTION_OUTPUT3_NAME "926"
#define FEATURE_EXTRACTION_OUTPUT4_NAME "1353"

#define PROPAGATION_INPUT0_NAME "/model/feature_extractor/up_1/merge_conv/merge_conv.5/LeakyRelu_output_0"
#define PROPAGATION_INPUT1_NAME "/model/feature_extractor/up_2/merge_conv/merge_conv.5/LeakyRelu_output_0"
#define PROPAGATION_INPUT2_NAME "/model/feature_extractor/up_0/merge_conv/merge_conv.5/LeakyRelu_output_0"
#define PROPAGATION_INPUT3_NAME "/model/init_layer_0/ReduceMin_output_0"
#define PROPAGATION_INPUT4_NAME "/model/init_layer_0/ArgMin_output_0"
#define PROPAGATION_INPUT5_NAME "/model/prop_layer_0/Concat_9_output_0"
#define PROPAGATION_OUTPUT_NAME "1358"

#define MAX_BACKGROUND_CLUT_NUM 256

#define CLUT_TRANSPARENT_ALPHA		(0)
#define CLUT_NON_TRANSPARENT_ALPHA	(255)

#define MAX_STR_LEN 256
#define DEFAULT_ITERATIONS 100

typedef struct queue_item_s {
	ea_tensor_t *port[HITNET_PROPAGATION_NET_INPUT_NUM];
	uint32_t dsp_pts;
} queue_item_t;

typedef struct live_params_s {
	int canvas_id;
	int vout_id;
	const char *feature_extraction_path;
	const char *propagation_path;
	int log_level;
	int queue_size;
	const char *left_in;
	const char *right_in;
	const char *l0o;
	const char *l1o;
	const char *l2o;
	const char *cat0o;
	const char *cat1o;
	const char *init_cost;
	const char *warp_cost;
	const char *init_dist;
	const char *dist_map;
	int iterations;
} live_params_t;

typedef struct live_ctx_s {
	int sig_flag;
	ea_img_resource_t *img_resource;
	hitnet_propagation_t propagation;
	hitnet_feature_extraction_t feature_extraction;
	ea_display_t *display;
	ea_queue_t *queue;
	pthread_t tid;
	int thread_create;
	queue_item_t *items;
	int queue_size;
	int iterations;
} live_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static live_ctx_t ctx;

static int init_color_table(ea_display_rgba_t *color_table, int color_num)
{
	int rval = EA_SUCCESS;

	Mat jet_color_map;
	Mat img;
	Vec3b *q = NULL;
	int i;

	do {
		RVAL_ASSERT(color_num <= MAX_BACKGROUND_CLUT_NUM);
		Mat img = Mat(1, MAX_BACKGROUND_CLUT_NUM, CV_8UC1);

		for (i = 0; i < MAX_BACKGROUND_CLUT_NUM; i++) {
			img.at<uint8_t>(0, i) = i;
		}

		memset(color_table, 0, sizeof(ea_display_rgba_t) * color_num);
		applyColorMap(img, jet_color_map, COLORMAP_JET);

		q = jet_color_map.ptr<Vec3b>(0);
		for (i = 0; i < color_num; i++) {
			color_table[i].b = q[i][0];
			color_table[i].g = q[i][1];
			color_table[i].r = q[i][2];
			color_table[i].a = CLUT_NON_TRANSPARENT_ALPHA;
		}
		color_table[0].a = CLUT_TRANSPARENT_ALPHA;
	} while (0);

	return rval;
}

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_VOUT_ID,
	OPTION_FEATURE_EXTRACTION_MODEL_PATH,
	OPTION_PROPAGATION_MODEL_PATH,
	OPTION_INPUT_LEFT,
	OPTION_INPUT_RIGHT,
	OPTION_OUTPUT_L0O,
	OPTION_OUTPUT_L1O,
	OPTION_OUTPUT_L2O,
	OPTION_OUTPUT_CAT0O,
	OPTION_OUTPUT_CAT1O,
	OPTION_INPUT_INIT_COST,
	OPTION_INPUT_WARP_COST,
	OPTION_INPUT_INIT_DIST,
	OPTION_OUTPUT_DIST_MAP,
};

static struct option long_options[] = {
	{"canvas_id", HAS_ARG, 0, 'c'},
	{"vout_id", HAS_ARG, 0, OPTION_VOUT_ID},
	{"model_feature_path", HAS_ARG, 0, OPTION_FEATURE_EXTRACTION_MODEL_PATH},
	{"model_propa_path", HAS_ARG, 0, OPTION_PROPAGATION_MODEL_PATH},
	{"left_in", HAS_ARG, 0, OPTION_INPUT_LEFT},
	{"right_in", HAS_ARG, 0, OPTION_INPUT_RIGHT},
	{"l0o", HAS_ARG, 0, OPTION_OUTPUT_L0O},
	{"l1o", HAS_ARG, 0, OPTION_OUTPUT_L1O},
	{"l2o", HAS_ARG, 0, OPTION_OUTPUT_L2O},
	{"cat0o", HAS_ARG, 0, OPTION_OUTPUT_CAT0O},
	{"cat1o", HAS_ARG, 0, OPTION_OUTPUT_CAT1O},
	{"init_cost", HAS_ARG, 0, OPTION_INPUT_INIT_COST},
	{"warp_cost", HAS_ARG, 0, OPTION_INPUT_WARP_COST},
	{"init_dist", HAS_ARG, 0, OPTION_INPUT_INIT_DIST},
	{"dist_map", HAS_ARG, 0, OPTION_OUTPUT_DIST_MAP},
	{"queue_size", HAS_ARG, 0, 'q'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"iter", HAS_ARG, 0, 't'},
	{0, 0, 0, 0}
};

static const char *short_options = "c:l:q:t:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tSpecify the YUV canvas ID."},
	{"", "\t\tSpecify the VOUT Id for display."},
	{"", "\tSpecify the path of feature extraction model."},
	{"", "\tSpecify the path of propagation model."},
	{"", "\t\tSpecify the left input name of feature extraction model."},
	{"", "\t\tSpecify the right input name of feature extraction model."},
	{"", "\t\tSpecify the first left output name of feature extraction model."},
	{"", "\t\tSpecify the second left output name of feature extraction model."},
	{"", "\t\tSpecify the third left output name of feature extraction model."},
	{"", "\t\tSpecify the output name of concatenation between the first left output and right output of feature extraction model."},
	{"", "\t\tSpecify the output name of concatenating tilt feature of feature extraction model."},
	{"", "\t\tSpecify the initial cost input name of propagation model."},
	{"", "\t\tSpecify the warp cost input name of propagation model."},
	{"", "\t\tSpecify the initial distance input name of propagation model."},
	{"", "\t\tSpecify the distance map output name of propagation model."},
	{"", "\t\tSpecify the queue size."},
	{"", "\t\tSpecify the log level, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\tSpecify the number of iteration."}
};

static void sig_stop(int a)
{
	(void)a;
	ctx.sig_flag = 1;
}

static void usage(void)
{
	printf("test_hitnet usage:\n");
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
			"test_hitnet --model_feature_path hitnet_feature.bin --model_propa_path hitnet_propagation.bin -c 0 -q 2\n");
}

static int parse_param(int argc, char **argv, live_params_t *params)
{
	int rval = 0;
	int ch;
	int option_index = 0;
	int value;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
			case 'c':
				value = atoi(optarg);
				if (value < 0) {
					printf("The ID of canvas should be more than or equal to 0.\n");
					rval = -1;
					break;
				}
				params->canvas_id = value;
				break;
			case OPTION_VOUT_ID:
				value = atoi(optarg);
				if (value < 0) {
					printf("The ID of VOUT should be 0 or 1.\n");
					rval = -1;
					break;
				}
				params->vout_id = value;
				break;
			case OPTION_FEATURE_EXTRACTION_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("The path of first part of model is empty\n");
					rval = -1;
					break;
				}

				params->feature_extraction_path = optarg;
				break;
			case OPTION_PROPAGATION_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("The path of second part of model is empty.\n");
					rval = -1;
					break;
				}

				params->propagation_path = optarg;
				break;
			case OPTION_INPUT_LEFT:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of left_in is empty.\n");
					rval = -1;
					break;
				}
				params->left_in = optarg;
				break;
			case OPTION_INPUT_RIGHT:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of right_in is empty.\n");
					rval = -1;
					break;
				}
				params->right_in = optarg;
				break;
			case OPTION_OUTPUT_L0O:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of lo0 is empty.\n");
					rval = -1;
					break;
				}
				params->l0o = optarg;
				break;
			case OPTION_OUTPUT_L1O:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of l1o is empty.\n");
					rval = -1;
					break;
				}
				params->l1o = optarg;
				break;
			case OPTION_OUTPUT_L2O:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of l2o is empty.\n");
					rval = -1;
					break;
				}
				params->l2o = optarg;
				break;
			case OPTION_OUTPUT_CAT0O:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of cat0o is empty.\n");
					rval = -1;
					break;
				}
				params->cat0o = optarg;
				break;
			case OPTION_OUTPUT_CAT1O:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of cat1o is empty.\n");
					rval = -1;
					break;
				}
				params->cat1o = optarg;
				break;
			case OPTION_INPUT_INIT_COST:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of init_cost is empty.\n");
					rval = -1;
					break;
				}
				params->init_cost = optarg;
				break;
			case OPTION_INPUT_WARP_COST:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of warp_cost is empty.\n");
					rval = -1;
					break;
				}
				params->warp_cost = optarg;
				break;
			case OPTION_INPUT_INIT_DIST:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of init_d is empty.\n");
					rval = -1;
					break;
				}
				params->init_dist = optarg;
				break;
			case OPTION_OUTPUT_DIST_MAP:
				value = strlen(optarg);
				if (value == 0) {
					printf("The value of dist_map is empty.\n");
					rval = -1;
					break;
				}
				params->dist_map = optarg;
				break;
			case 'q':
				value = atoi(optarg);
				if (value <= 0) {
					printf("The size of queue should be more than 0.\n");
					rval = -1;
					break;
				}
				params->queue_size = value;
				break;
			case 'l':
				value = atoi(optarg);
				if (value < 0 || value > 4) {
					printf("The value of log level is error, 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose.\n");
					rval = -1;
					break;
				}
				params->log_level = value;
				break;
			case 't':
				value = atoi(optarg);
				if (value < 0) {
					printf("The number of iteration should be greater than 0.\n");
					rval = -1;
					break;
				}
				params->iterations = value;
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

static int init_param(int argc, char **argv, live_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(live_params_t));

	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->canvas_id = 0;
	params->vout_id = 1;
	params->queue_size = 1;
	params->iterations = DEFAULT_ITERATIONS;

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
		EA_LOG_NOTICE("\tYUV canvas ID: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tVOUT ID: %d\n", params->vout_id);
		EA_LOG_NOTICE("\tThe path of feature extraction model : %s\n", params->feature_extraction_path);
		EA_LOG_NOTICE("\tThe path of propagation model: %s\n", params->propagation_path);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
	} while (0);

	return rval;
}

static int cv_env_init(live_ctx_t *ctx, live_params_t *params)
{
	int rval = 0;
	int features = 0;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(params != NULL);

		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_NNCTRL
			| EA_ENV_ENABLE_OSD_VOUT;

		RVAL_OK(ea_env_open(features));

		ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		RVAL_ASSERT(ctx->img_resource != NULL);

		ctx->display = ea_display_new(EA_DISPLAY_VOUT, params->vout_id, EA_DISPLAY_256_COLORS, NULL);

		RVAL_ASSERT(ctx->display != NULL);

	} while(0);

	if (rval < 0) {
		if (ctx->display) {
			ea_display_free(ctx->display);
			ctx->display = NULL;
		}

		if (ctx->img_resource) {
			ea_img_resource_free(ctx->img_resource);
			ctx->img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(live_ctx_t *ctx)
{
	if (ctx->display) {
		ea_display_free(ctx->display);
		ctx->display = NULL;
	}
	if (ctx->img_resource) {
		ea_img_resource_free(ctx->img_resource);
		ctx->img_resource = NULL;
	}
	ea_env_close();
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch,
	int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	Mat gray;
	Mat src_img;
	cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);
	cv::Mat display_img = Mat::zeros(h, w, CV_8UC1);

	live_ctx_t *ctx = NULL;

	uint32_t i, j;
	int32_t k;
	const size_t *shape = NULL;
	size_t out_pitch = 0;
	uint8_t *data = NULL;
	unsigned short *disp = NULL;
	unsigned short q = 0;
	uint8_t *p = NULL;
	uint8_t *d = NULL;
	int offset = 0;
	hitnet_propagation_t *propagation = NULL;

	do {
		RVAL_ASSERT(arg != NULL);
		RVAL_ASSERT(w == INPUT_IMAGE_WIDTH && h == INPUT_IMAGE_HEIGHT);
		(void)rotate_type;
		ctx = (live_ctx_t *)arg;
		gray = Mat(HITNET_INPUT_H, HITNET_INPUT_W, CV_8UC1);
		p = (uint8_t *)gray.data;
		propagation = &ctx->propagation;
		shape = ea_tensor_shape(propagation->output_tensor);
		out_pitch = ea_tensor_pitch(propagation->output_tensor);
		RVAL_OK(ea_tensor_sync_cache(propagation->output_tensor, EA_VP, EA_CPU));
		data = (uint8_t *)ea_tensor_data(propagation->output_tensor);

		for (i = 0; i < shape[EA_H]; i++) {
			disp = (unsigned short *)(data + i * out_pitch);
			for (j = 0; j < shape[EA_W]; j++) {
				q = 255 * disp[j] / (256 * (HITNET_EMD / HITNET_SCALE));
				if (q > 255) {
					q = 255;
				}
				if (q < 1) {
					q = 1;
				}
				gray.at<uint8_t>(i,j) = (uint8_t)q;
			}
		}

		cv::resize(gray, src_img, cv::Size(INPUT_ROI_WIDTH, INPUT_IMAGE_HEIGHT / 2),
					0, 0, cv::INTER_NEAREST);

		for (k = 0; k <  h / 2; k++) {
			p = src_img.ptr(k, 0);
			d = display_img.ptr(k + h / 2, offset);
			memcpy(d, p, INPUT_ROI_WIDTH);
		}

		cv::resize(display_img, dst_img, cv::Size(w, h),   0, 0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

static int draw_detection_img(live_ctx_t *ctx)
{
	int rval = 0;

	do {
		RVAL_ASSERT(ctx != NULL);

		RVAL_OK(ea_display_set_256_colors_image_with_cb(ctx->display,
					&draw_256_colors_image, ctx));
		ea_display_refresh(ctx->display, NULL);
	} while (0);

	return rval;
}


static void *thread_func(void *arg)
{
	int rval = EA_SUCCESS;
	queue_item_t *item = NULL;
	live_ctx_t *ctx = (live_ctx_t *)arg;
	hitnet_propagation_t *propagation = &ctx->propagation;
	hitnet_propagation_params_t *propagation_params = &propagation->params;
	int i;
	int iterations = 0;
	unsigned long start_time = 0;
	unsigned long end_time = 0;

	HITNET_MEASURE_TIME_VAR();

	do {
		item = (queue_item_t *)ea_queue_de(ctx->queue);
		RVAL_ASSERT(item != NULL);

		for (i = 0; i < HITNET_PROPAGATION_NET_INPUT_NUM; i++) {
			if (i >= HITNET_PROPAGATION_NET_INPUT_NUM - 3) {
				RVAL_OK(ea_tensor_sync_cache(propagation->input_tensors[i], EA_CPU, EA_VP));
			}
			RVAL_OK(ea_net_update_input(propagation->net, propagation_params->input_names[i], item->port[i]));
		}

		RVAL_BREAK();
		HITNET_MEASURE_TIME_START();
		RVAL_OK(hitnet_propagation_vp_forward(propagation));
		HITNET_MEASURE_TIME_END("propagation inference");
		RVAL_OK(ea_queue_release_carrier(ctx->queue, item));
		item = NULL;
		draw_detection_img(ctx);

		if (iterations == 0) {
			start_time = ea_gettime_us();
		}

		if (iterations == ctx->iterations) {
			end_time = ea_gettime_us();
			EA_LOG_NOTICE("FPS: %f\n", 1 / ((end_time - start_time) / (1000 * 1000.0) / ctx->iterations));
			iterations = 0;
		} else {
			iterations++;
		}
	} while (ctx->sig_flag == 0);

	ctx->sig_flag = 1;

	if (item != NULL) {
		ea_queue_release_carrier(ctx->queue, item);
	}

	return NULL;
}

static int queue_item_init(live_ctx_t *ctx)
{
	int rval = EA_SUCCESS;
	int i = 0;
	int j = 0;
	const size_t *shape = NULL;
	hitnet_propagation_t *propagation = &ctx->propagation;

	do {
		for (i = 0; i < ctx->queue_size; i++) {
			for (j = 0; j < HITNET_PROPAGATION_NET_INPUT_NUM; j++) {
				shape = ea_tensor_shape(propagation->input_tensors[j]);
				ctx->items[i].port[j] = ea_tensor_new(ea_tensor_dtype(propagation->input_tensors[j]),
										shape, ea_tensor_pitch(propagation->input_tensors[j]));
				RVAL_ASSERT(ctx->items[i].port[j] != NULL);
			}
			RVAL_BREAK();

			RVAL_OK(ea_queue_add_carrier(ctx->queue, &(ctx->items[i])));
		}
		RVAL_BREAK();
	} while (0);

	return rval;
}

static void queue_item_deinit(live_ctx_t *ctx, int port_num)
{
	int i, j;
	if (ctx->items) {
		for (i = 0; i < ctx->queue_size; i++) {
			for (j = 0; j < port_num; j++) {
				ea_tensor_free(ctx->items[i].port[j]);
				ctx->items[i].port[j] = NULL;
			}
		}
	}
}

static int hitnet_queue_init(live_ctx_t *ctx)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(ctx != NULL);

		ctx->queue = ea_queue_new();
		RVAL_ASSERT(ctx->queue != NULL);
		ctx->items =
			(queue_item_t *)malloc(ctx->queue_size * sizeof(queue_item_t));
		RVAL_ASSERT(ctx->items != NULL);
		memset(ctx->items, 0, ctx->queue_size * sizeof(queue_item_t));

		RVAL_BREAK();

		queue_item_init(ctx);
	} while (0);

	return rval;
}

static void hitnet_queue_deinit(live_ctx_t *ctx)
{
	if (ctx != NULL) {
		if (ctx->queue != NULL) {
			ea_queue_free(ctx->queue);
			ctx->queue = NULL;
		}
		if (ctx->items != NULL) {
			queue_item_deinit(ctx, HITNET_PROPAGATION_NET_INPUT_NUM);
			free(ctx->items);
			ctx->items = NULL;
		}
	}
}

static int live_init(live_ctx_t *ctx, live_params_t *params)
{
	int rval = 0;
	hitnet_feature_extraction_params_t feature_extraction_params;
	hitnet_propagation_params_t propagation_params;
	ea_display_rgba_t colors_table[MAX_BACKGROUND_CLUT_NUM];
	ea_env_vproc_tid_attr_t vproc_attr;
	ea_env_arch_t arch;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(params != NULL);

		RVAL_OK(cv_env_init(ctx, params));

		memset(&feature_extraction_params, 0, sizeof(hitnet_feature_extraction_params_t));
		feature_extraction_params.log_level = params->log_level;
		feature_extraction_params.model_path = params->feature_extraction_path;

		if (params->left_in != NULL) {
			feature_extraction_params.input_names[0] = params->left_in;
		} else {
			feature_extraction_params.input_names[0] = FEATURE_EXTRACTION_INPUT0_NAME;
		}
		if (params->right_in != NULL) {
			feature_extraction_params.input_names[1] = params->right_in;
		} else {
			feature_extraction_params.input_names[1] = FEATURE_EXTRACTION_INPUT1_NAME;
		}
		if (params->l1o != NULL) {
			feature_extraction_params.output_names[0] = params->l1o;
		} else {
			feature_extraction_params.output_names[0] = FEATURE_EXTRACTION_OUTPUT0_NAME;
		}
		if (params->l2o != NULL) {
			feature_extraction_params.output_names[1] = params->l2o;
		} else {
			feature_extraction_params.output_names[1] = FEATURE_EXTRACTION_OUTPUT1_NAME;
		}
		if (params->l0o != NULL) {
			feature_extraction_params.output_names[2] = params->l0o;
		} else {
			feature_extraction_params.output_names[2] = FEATURE_EXTRACTION_OUTPUT2_NAME;
		}
		if (params->cat0o != NULL) {
			feature_extraction_params.output_names[3] = params->cat0o;
		} else {
			feature_extraction_params.output_names[3] = FEATURE_EXTRACTION_OUTPUT3_NAME;
		}
		if (params->cat1o != NULL) {
			feature_extraction_params.output_names[4] = params->cat1o;
		} else {
			feature_extraction_params.output_names[4] = FEATURE_EXTRACTION_OUTPUT4_NAME;
		}

		RVAL_OK(hitnet_feature_extraction_init(&ctx->feature_extraction, &feature_extraction_params));

		memset(&propagation_params, 0, sizeof(propagation_params));
		propagation_params.model_path = params->propagation_path;

		if (params->l1o != NULL) {
			propagation_params.input_names[0] = params->l1o;
		} else {
			propagation_params.input_names[0] = PROPAGATION_INPUT0_NAME;
		}
		if (params->l2o != NULL) {
			propagation_params.input_names[1] = params->l2o;
		} else {
			propagation_params.input_names[1] = PROPAGATION_INPUT1_NAME;
		}
		if (params->l0o != NULL) {
			propagation_params.input_names[2] = params->l0o;
		} else {
			propagation_params.input_names[2] = PROPAGATION_INPUT2_NAME;
		}
		if (params->init_cost != NULL) {
			propagation_params.input_names[3] = params->init_cost;
		} else {
			propagation_params.input_names[3] = PROPAGATION_INPUT3_NAME;
		}
		if (params->init_dist != NULL) {
			propagation_params.input_names[4] = params->init_dist;
		} else {
			propagation_params.input_names[4] = PROPAGATION_INPUT4_NAME;
		}
		if (params->warp_cost != NULL) {
			propagation_params.input_names[5] = params->warp_cost;
		} else {
			propagation_params.input_names[5] = PROPAGATION_INPUT5_NAME;
		}
		if (params->dist_map != NULL) {
			propagation_params.output_name = params->dist_map;
		} else {
			propagation_params.output_name = PROPAGATION_OUTPUT_NAME;
		}

		RVAL_OK(hitnet_propagation_init(&ctx->propagation, &propagation_params));

		memset(&vproc_attr, 0, sizeof(vproc_attr));
		vproc_attr.priority = 1;

		arch = ea_env_arch();
		RVAL_ASSERT(arch != EA_ENV_ARCH_INVALID);
		if (arch >= EA_ENV_ARCH_CV22 && arch <= EA_ENV_ARCH_CV52) {
			ea_set_preprocess_priority_on_current_process(1, EA_VP);
		} else {
			ea_env_set_vproc_tid_attr(ea_env_get_vproc_current_tid(), &vproc_attr);
		}

		RVAL_OK(init_color_table(colors_table, MAX_BACKGROUND_CLUT_NUM));

		ea_display_set_256_colors_table(ctx->display, colors_table, MAX_BACKGROUND_CLUT_NUM);
		ctx->queue_size = params->queue_size;
		RVAL_OK(hitnet_queue_init(ctx));
		RVAL_OK(pthread_create(&ctx->tid, NULL, thread_func, ctx));
		ctx->thread_create = 1;
		ctx->iterations = params->iterations;
	} while (0);

	return rval;
}

static int live_run_loop(live_ctx_t *ctx)
{
	int rval = 0;

	ea_img_resource_data_t data;

	HITNET_MEASURE_TIME_VAR();

	ea_roi_t left_roi;
	ea_roi_t right_roi;
	left_roi.x = 0;
	left_roi.y = 0;
	left_roi.h = INPUT_IMAGE_HEIGHT / 2;
	left_roi.w = INPUT_ROI_WIDTH;
	right_roi.x = 0;
	right_roi.y = INPUT_IMAGE_HEIGHT / 2;
	right_roi.h = INPUT_IMAGE_HEIGHT / 2;
	right_roi.w = INPUT_ROI_WIDTH;
	ea_tensor_t *left_in = NULL;
	ea_tensor_t *right_in = NULL;

	hitnet_feature_extraction_t *feature_extraction = &ctx->feature_extraction;
	hitnet_feature_extraction_params_t *feature_extraction_params = &feature_extraction->params;

	const __fp16 *tilde_feature, *feature;
	__fp16 *cost_f, *cost;
	unsigned char *d_init;

	int i;
	queue_item_t *item = NULL;

	do {
		item = (queue_item_t *)ea_queue_request_carrier(ctx->queue);
		RVAL_ASSERT(item != NULL);

		RVAL_OK(ea_img_resource_hold_data(ctx->img_resource, &data));

		left_in = ea_tensor_new_from_other_roi(data.tensor_group[0], 0, 0, &left_roi);
		right_in = ea_tensor_new_from_other_roi(data.tensor_group[0], 0, 0, &right_roi);

		RVAL_OK(ea_cvt_color_resize(left_in, feature_extraction->input_tensors[0], EA_COLOR_YUV2BGR_NV12, EA_VP));
		RVAL_OK(ea_cvt_color_resize(right_in, feature_extraction->input_tensors[1], EA_COLOR_YUV2BGR_NV12, EA_VP));

		item->dsp_pts = data.dsp_pts;

		for (i = 0; i < HITNET_FEATURE_EXTRACTION_NET_OUTPUT_NUM - 2; i++) {
			RVAL_OK(ea_net_update_output(feature_extraction->net, feature_extraction_params->output_names[i], item->port[i]));
		}
		RVAL_BREAK();

		HITNET_MEASURE_TIME_START();
		RVAL_OK(hitnet_feature_extraction_vp_forward(feature_extraction));
		HITNET_MEASURE_TIME_END("feature extraction inference");

		RVAL_OK(ea_tensor_sync_cache(feature_extraction->output_tensors[3], EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(feature_extraction->output_tensors[4], EA_VP, EA_CPU));

		tilde_feature = (const __fp16 *)ea_tensor_data(feature_extraction->output_tensors[3]);
		cost_f = (__fp16 *)ea_tensor_data(item->port[3]);
		d_init = (unsigned char *)ea_tensor_data(item->port[4]);
		hitnet_make_cost_volume_v2(tilde_feature, cost_f, d_init);

		feature = (const __fp16 *)ea_tensor_data(feature_extraction->output_tensors[4]);
		cost = (__fp16 *)ea_tensor_data(item->port[5]);
		hitnet_warp_and_aggregate(feature, d_init, cost);

		RVAL_OK(ea_queue_en(ctx->queue, item));
		ea_img_resource_drop_data(ctx->img_resource, &data);

		if (left_in != NULL) {
			ea_tensor_free(left_in);
			left_in = NULL;
		}
		if (right_in != NULL) {
			ea_tensor_free(right_in);
			right_in = NULL;
		}
		if (ctx->sig_flag) {
			break;
		}

	} while (1);

	if (left_in != NULL) {
		ea_tensor_free(left_in);
		left_in = NULL;
	}
	if (right_in != NULL) {
		ea_tensor_free(right_in);
		right_in = NULL;
	}

	return rval;
}

static void live_deinit(live_ctx_t *ctx)
{
	if (ctx) {

		if (ctx->thread_create) {
			ctx->sig_flag = 1;
			pthread_join(ctx->tid, NULL);
			ctx->thread_create = 0;
		}

		hitnet_queue_deinit(ctx);
		hitnet_propagation_deinit(&ctx->propagation);
		hitnet_feature_extraction_deinit(&ctx->feature_extraction);
		cv_env_deinit(ctx);

	}
	EA_LOG_NOTICE("live_deinit\n");
}

int main(int argc, char **argv)
{
	int rval = 0;
	live_params_t params;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&ctx, 0, sizeof(live_ctx_t));
	memset(&params, 0, sizeof(params));
	do {
		rval = init_param(argc, argv, &params);
		if (rval < 0) {
			break;
		}

		RVAL_OK(live_init(&ctx, &params));
		RVAL_OK(live_run_loop(&ctx));
	} while (0);

	live_deinit(&ctx);

	return rval;
}
