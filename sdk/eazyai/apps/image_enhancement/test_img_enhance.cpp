/*******************************************************************************
 * test_img_enhance.cpp
 *
 * History:
 *	  2024/04/18  - [Junshuai ZHU] created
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
 * This file includes sample code and is only for internal testing and evaluation.	If you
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

#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <sched.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <time.h>
#include <stdint.h>
#include <signal.h>
#include <iav_ioctl.h>
#include <opencv2/opencv.hpp>
#include <eazyai.h>
#include <eazyai_io.h>

#define FILENAME_LENGTH				(256)
#define BODYPIX_NET_NUM				(2)
#define DEFAULT_CIRCLE_BUF_NUM		(2)
#define DEFAULT_STREAM_ID			(0)
#define DEFAULT_CANVAS_ID			(0)
#define DEFAULT_PART_ENABLE			(0)
#define DEFAULT_POSE_ENABLE			(0)
#define DEFAULT_BACKGROUND_ENABLE	(0)
#define DEFAULT_CROP_ENABLE			(0)
#define DEFAULT_STRIDE				(16)
#define DEFAULT_REFINE_STEPS		(10)
#define DEFAULT_POSE_SCORE_THRES	(0.4f)
#define DEFAULT_SEG_SCORE_THRESHOLD	(0.0f)
#define DEFAULT_NMS_RADIUS			(20.0f)
#define TIME_MEASURE_LOOPS			(100)
#define IO_NAME_MAX_LEN				(512)
#define DEFAULT_SEG_TRANSPARENCY	(210)
#define DEFAULT_POSE_NUM			(5)
#define DEFAULT_DRAW_POSE_NUM		(5)
#define DEFAULT_OVERLAY_SCALE_RATIO	(1.0f)
#define DEFAULT_OVERLAY_TEXT_WIDTH	(2)
#define DEFAULT_OVERLAY_POINT_RAD	(4)
#define DEFAULT_OVERLAY_LINE_WIDTH	(2)
#define DEFAULT_OVERLAY_X_OFFSET	(30)
#define DEFAULT_OVERLAY_Y_OFFSET	(50)
#define DEFAULT_ROI_H_W				(0)
#define MAX_OVERLAY_Y_OFFSET		(200)
#define MAX_MASK_TRANS				(255)
#define MAX_BACKGROUND_CLUT_NUM		(255)
#define UINT16_MAX_VALUE			((1 << 16) - 1)
#define CLUT_TRANSPARENT_ALPHA		(0)
#define CLUT_NON_TRANSPARENT_ALPHA	(255)
#define U8_BYTE_NUM					(1)

#ifndef MAX_IO_NUM
#define MAX_IO_NUM				(128)
#endif

#ifndef DEFAULT_INPUT_PORT_NAME
#define DEFAULT_INPUT_PORT_NAME "input"
#endif

#ifndef DEFAULT_OUTPUT_PORT_NAME
#define DEFAULT_OUTPUT_PORT_NAME "output"
#endif

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

// Network input port name
typedef struct port_name_s {
	char name[IO_NAME_MAX_LEN];
} port_name_t;

// Network IO port setup
typedef struct net_match_s {
	char net_name[FILENAME_LENGTH];
	uint32_t in_num;
	uint32_t out_num;
	port_name_t in_port[MAX_IO_NUM];
	port_name_t out_port[MAX_IO_NUM];
} net_match_t;

typedef struct img_enhance_ctx_s {
	ea_io_efm_t *efm;
	ea_net_t *net;
	ea_display_t *display;
	ea_img_resource_t *img_resource;
} img_enhance_ctx_t;

typedef struct cli_param_s {
	uint8_t canvas_id;
	uint8_t stream_id;
	uint8_t image_mode;
	net_match_t net_pair;
	uint8_t bilinear;
	const char *input_image;
	uint32_t efm_update_interval;
	uint32_t debug_en; /* 0: disable; 1: time measure,2: log; 3: run once & save picture */
} cli_param_t;

volatile int run_flag = 1;

#define NO_ARG 0
#define HAS_ARG 1

enum img_enh_debug_config {
	NONE_LEVEL,
	TIME_LEVEL,
	INFO_LEVEL,
	DEBUG_LEVEL,
	MAX_DEBUG_NUM
};

enum img_enhance_color_mode {
	IMG_ENHANCE_COLOR_MODE_RGB = 0,
	IMG_ENHANCE_COLOR_MODE_Y = 1,
	IMG_ENHANCE_COLOR_MODE_YUV_NV12 = 2,
	IMG_ENHANCE_COLOR_MODE_NUM,
};

enum numeric_short_options {
	INPUT,
	OUTPUT,
	INPUT_IMAGE,
	BILINEAR,
};

static struct option long_options[] = {
	{"cavalry_bin", HAS_ARG, 0, 'b'},
	{"in", HAS_ARG, 0, INPUT},
	{"out", HAS_ARG, 0, OUTPUT},

	{"canvas_id", HAS_ARG, 0, 'c'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"image_mode", HAS_ARG, 0, 'm'},
	{"bilinear", NO_ARG, 0, BILINEAR},
	{"input_image", HAS_ARG, 0, INPUT_IMAGE},
	{"debug_info", HAS_ARG, 0, 'd'},

	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0},
};

static const char *short_options = "b:c:m:d:s:h";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	// Baisc info of network
	{"", "Network binary, generated by cavalry_gen"},
	{"", "\t\tInput port name, initial network input, specify after network"},
	{"", "\tOutput port name, \n\t\t\tfor multi output network,"
		"output order is command order, specify after network"},

	// Data source, destination
	{"", "\tSet live input canvas id, [0~4]"},
	{"", "\tSet live overlay display stream id, [0~8]"},
	{"", "\tSet image mode, 0: RGB, 1: Y(Greyscale), 2: YUV, default is 0"},
	{"", "\tUse bilinear interpolation method instead of SR network."},
	{"", "Input image for Y mode."},
	{"", "\tDebug info configuration and result."
		" 0: disable; 1: print time, 2: log; 3: run once & save picture"},
	{"", "\tPrint help info"},
};

static void usage(void)
{
	int i = 0;

	printf("test_img_enhance usage:\n");
	for (i = 0; i < (int)(sizeof(long_options) / sizeof(long_options[0])) - 1; i++) {
		if (isalpha(long_options[i].val)) {
			printf("-%c ", long_options[i].val);
		} else {
			printf("   ");
		}
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0) {
			printf(" [%s]", hint[i].arg);
		}
		printf("\t%s\n", hint[i].str);
	}
	printf("\nExample:\n"
		"For using 3 channel to do RGB enhancement:"
		"test_img_enhance -b bsrn_cavalry.bin -c 0 -s 1 -m 0"
		"For using 1 channel to do RGB enhancement:"
		"test_img_enhance -b fsrcnn_cavalry.bin -c 0 -s 1 -m 2"
		"For using 1 channel to do Grayscale enhancement:"
		"test_img_enhance -b fsrcnn_thermal_cavalry.bin -c 0 -s 1 -m 1"
		);

	return;
}

static int set_io_pair(char *in_opt, uint32_t count, port_name_t *io_port)
{
	int rval = EA_SUCCESS;
	size_t len;

	do {
		if (count >= MAX_IO_NUM) {
			printf("IO pair number [%u] exceeds max IO number limits [%u].\n",
				count, MAX_IO_NUM);
			rval = EA_FAIL;
			break;
		}

		len = strlen(in_opt);
		if (len >= sizeof(io_port[count].name)) {
			printf("io port name [%s] is too long, max[%lu]\n", in_opt, sizeof(io_port[count].name));
			rval = EA_FAIL;
			break;
		}
		memcpy(io_port[count].name, in_opt, len);
		io_port[count].name[len] = 0;
	} while (0);

	return rval;
}

static int init_param(cli_param_t *cli_param, int argc, char **argv)
{
	uint32_t in_idx = 0;
	uint32_t out_idx = 0;

	int ch = 0;
	int rval = EA_SUCCESS;
	int value = 0;
	int option_index = 0;
	char opt_buf[IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH];

	cli_param->canvas_id = DEFAULT_CANVAS_ID;
	cli_param->stream_id = DEFAULT_STREAM_ID;
	cli_param->image_mode = 0;
	cli_param->debug_en = NONE_LEVEL;
	cli_param->bilinear = 0;
	cli_param->input_image = NULL;
	cli_param->efm_update_interval = 0; // User ea_io default interval value

	opterr = 0;
	while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
		case 'b':
			value = strlen(optarg);
			if (value >= FILENAME_LENGTH) {
				EA_LOG_ERROR("Filename [%s] is too long [%u] (>%u).\n",
					optarg, value, FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			snprintf(cli_param->net_pair.net_name, sizeof(cli_param->net_pair.net_name), "%s", optarg);
			EA_LOG_NOTICE("Cavalry Bin: [%s]\n", cli_param->net_pair.net_name);
			break;
		case INPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				EA_LOG_ERROR("io pair [%s] is too long [%u] (>%u).\n",
					optarg,	value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			EA_LOG_NOTICE("INPUT: [%s]\n", opt_buf);
			in_idx = cli_param->net_pair.in_num;
			if (set_io_pair(opt_buf, in_idx,
				(port_name_t *)&cli_param->net_pair.in_port) < 0) {
				EA_LOG_ERROR("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = EA_FAIL;
				break;
			}
			cli_param->net_pair.in_num++;
			if (cli_param->net_pair.in_num > 1) {
				EA_LOG_ERROR("Only support 1 image input, current input = %d \n",
					cli_param->net_pair.in_num);
				rval = EA_FAIL;
				break;
			}
			break;
		case OUTPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				EA_LOG_ERROR("io pair [%s] is too long [%u] (>%u).\n",
					optarg,	value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			EA_LOG_NOTICE("OUTPUT: [%s]\n", opt_buf);
			out_idx = cli_param->net_pair.out_num;
			if (set_io_pair(opt_buf, out_idx,
				(port_name_t *)&cli_param->net_pair.out_port) < 0) {
				EA_LOG_ERROR("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = EA_FAIL;
				break;
			}
			cli_param->net_pair.out_num++;
			break;
		case 'c':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_CHANNEL_NUM) {
				EA_LOG_ERROR("channel id[%d] should be [0~%d).\n", value, IAV_MAX_CHANNEL_NUM);
				rval = EA_FAIL;
				break;
			}
			cli_param->canvas_id = (uint8_t)value;
			EA_LOG_NOTICE("Input channel id = %d\n", cli_param->canvas_id);
			break;
		case 's':
			value = atoi(optarg);
			if (value > IAV_STREAM_MAX_NUM_ALL || value < 0) {
				EA_LOG_ERROR("stream_id[%d] should be [0~%d).\n", value, IAV_STREAM_MAX_NUM_ALL);
				rval = EA_FAIL;
				break;
			}
			cli_param->stream_id = value;
			EA_LOG_NOTICE("Input stream_id = %d \n", cli_param->stream_id);
			break;
		case 'm':
			cli_param->image_mode = atoi(optarg);
			if (cli_param->image_mode >= IMG_ENHANCE_COLOR_MODE_NUM) {
				EA_LOG_ERROR("image_mode[%d] should be [0~%d).\n", cli_param->image_mode , IMG_ENHANCE_COLOR_MODE_NUM);
				rval = EA_FAIL;
				break;
			} else {
				EA_LOG_NOTICE("Image mode is %d.\n", cli_param->image_mode);
			}
			break;
		case 'd':
			value = atoi(optarg);
			if (value < 0 || value > DEBUG_LEVEL) {
				EA_LOG_ERROR("Debug level(%d) should in range [0~%d].\n", value, DEBUG_LEVEL);
				rval = EA_FAIL;
				break;
			}
			cli_param->debug_en = value;
			if (cli_param->debug_en >= TIME_LEVEL) {
				EA_LOG_NOTICE("[WARNING] In time measure debug mode." \
					"User should observe these time log flood in telnet terminal only!\n");
			}
			break;
		case BILINEAR:
			cli_param->bilinear = 1;
			break;
		case INPUT_IMAGE:
			cli_param->input_image = optarg;
			EA_LOG_NOTICE("Using image: %s\n", cli_param->input_image);
			break;
		case 'h':
			usage();
			rval = EA_FAIL;
			break;
		default:
			EA_LOG_ERROR("unknown option found: %c\n", ch);
			rval = EA_FAIL;
		}
		if (rval < 0) {
			EA_LOG_ERROR("init_param error.");
			break;
		}
	}

	return rval;
}

#define TIME_MEASURE_START(flag) \
	if ((flag) >= TIME_LEVEL) { \
		debug_time = ea_gettime_us(); \
	}

#define TIME_MEASURE_END(str, flag) \
	if ((flag) >= TIME_LEVEL) { \
		EA_LOG_NOTICE("%s: %lu ms (%lu us)\n", (str), \
		(ea_gettime_us() - (debug_time)) / 1000, (ea_gettime_us() - (debug_time))); \
	}

static ea_tensor_t *tensor_new_from_grayscale(const char *path)
{
	int rval = EA_SUCCESS;
	ea_tensor_t *image_tensor = NULL;
	cv::Mat image_mat;
	size_t shape[EA_DIM];

	do {
		image_mat = cv::imread(path, cv::IMREAD_GRAYSCALE);

		shape[EA_N] = 1;
		shape[EA_C] = image_mat.channels();
		EA_R_ASSERT(image_mat.channels() == 1);
		shape[EA_W] = image_mat.cols;
		shape[EA_H] = image_mat.rows;
		image_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(image_tensor);
		cv::Mat image_mat_pitch = cv::Mat(image_mat.rows, image_mat.cols, CV_8UC1,
				(void*)(unsigned long)ea_tensor_data(image_tensor), ea_tensor_pitch(image_tensor));
		image_mat.copyTo(image_mat_pitch);
	} while (0);

	if (rval < 0) {
		ea_tensor_free(image_tensor);
		image_tensor = NULL;
	}

	return image_tensor;
}

static int run_demo(cli_param_t *cli_param, img_enhance_ctx_t *img_enhance_ctx)
{
	int rval = EA_SUCCESS;
	ea_io_image_preprocess_t prep;
	ea_io_image_preprocess_t bilinear_prep;
	ea_img_resource_data_t data;
	ea_tensor_t *src = NULL;
	ea_tensor_t *greyscale = NULL;
	ea_tensor_t *uv = NULL;
	ea_tensor_t *uv_res = NULL;
	ea_tensor_t *img_efm = NULL;
	ea_tensor_t *input_port = NULL, *output_port = NULL;
	size_t shape[EA_DIM] = {1, 1, 0, 0};
	unsigned long debug_time = 0;

	do {
		memset(&prep, 0, sizeof(prep));
		memset(&data, 0, sizeof(data));

		input_port = ea_net_input_by_index(img_enhance_ctx->net, 0);
		output_port = ea_net_output_by_index(img_enhance_ctx->net, 0);
		prep.crop_to_square = 0;
		prep.device = EA_VP;
		if (cli_param->image_mode == IMG_ENHANCE_COLOR_MODE_RGB) {
			prep.src_color = EA_TENSOR_COLOR_MODE_RGB;
			prep.dst_color = EA_TENSOR_COLOR_MODE_YUV_NV12;
			if (cli_param->bilinear == 1) {
				memset(&bilinear_prep, 0, sizeof(bilinear_prep));
				bilinear_prep.crop_to_square = 0;
				bilinear_prep.device = EA_VP;
				bilinear_prep.src_color = EA_TENSOR_COLOR_MODE_RGB;
				bilinear_prep.dst_color = EA_TENSOR_COLOR_MODE_RGB;
			}
		} else if (cli_param->image_mode == IMG_ENHANCE_COLOR_MODE_Y) {
			prep.src_color = EA_TENSOR_COLOR_MODE_YUV_NV12;
			prep.dst_color = EA_TENSOR_COLOR_MODE_YUV_NV12;
			EA_R_ASSERT(cli_param->input_image != NULL && strlen(cli_param->input_image) > 0);
			greyscale = tensor_new_from_grayscale(cli_param->input_image);
			EA_R_ASSERT(greyscale != NULL);
			shape[EA_N] = 1;
			shape[EA_C] = 1;
			shape[EA_H] = ea_tensor_shape(output_port)[EA_H] >> 1;
			shape[EA_W] = ea_tensor_shape(output_port)[EA_W];
			uv_res = ea_tensor_new(EA_U8, shape, 0);
			if (cli_param->bilinear == 1) {
				memset(&bilinear_prep, 0, sizeof(bilinear_prep));
				bilinear_prep.crop_to_square = 0;
				bilinear_prep.device = EA_VP;
				bilinear_prep.src_color = EA_TENSOR_COLOR_MODE_GRAY;
				bilinear_prep.dst_color = EA_TENSOR_COLOR_MODE_GRAY;
			}
		} else if (cli_param->image_mode == IMG_ENHANCE_COLOR_MODE_YUV_NV12) {
			prep.src_color = EA_TENSOR_COLOR_MODE_YUV_NV12;
			prep.dst_color = EA_TENSOR_COLOR_MODE_YUV_NV12;
			shape[EA_N] = 1;
			shape[EA_C] = 1;
			shape[EA_H] = ea_tensor_shape(output_port)[EA_H] >> 1;
			shape[EA_W] = ea_tensor_shape(output_port)[EA_W];
			uv_res = ea_tensor_new(EA_U8, shape, 0);
			if (cli_param->bilinear == 1) {
				memset(&bilinear_prep, 0, sizeof(bilinear_prep));
				bilinear_prep.crop_to_square = 0;
				bilinear_prep.device = EA_VP;
				bilinear_prep.src_color = EA_TENSOR_COLOR_MODE_GRAY;
				bilinear_prep.dst_color = EA_TENSOR_COLOR_MODE_GRAY;
			}
		} else {
			EA_LOG_ERROR("Unknown color.\n");
			rval = EA_FAIL;
			break;
		}

		while (run_flag) {
			EA_R_OK(ea_img_resource_hold_data(img_enhance_ctx->img_resource, &data));
			EA_R_ASSERT(data.tensor_group != NULL);
			EA_R_ASSERT(data.tensor_num >= 1);
			src = data.tensor_group[0];
			TIME_MEASURE_START(cli_param->debug_en);
			if (cli_param->image_mode == IMG_ENHANCE_COLOR_MODE_RGB) {
				EA_R_OK(ea_cvt_color_resize(src, input_port, EA_COLOR_YUV2RGB_NV12, EA_VP));
			} else if (cli_param->image_mode == IMG_ENHANCE_COLOR_MODE_YUV_NV12) {
				EA_R_OK(ea_crop_resize(&src, 1, &input_port, 1, NULL, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
				uv = ea_tensor_related(src);
				EA_R_ASSERT(uv != NULL);
				EA_R_OK(ea_crop_resize(&uv, 1, &uv_res, 1, NULL, EA_TENSOR_COLOR_MODE_ITL, EA_VP));
			} else if (cli_param->image_mode == IMG_ENHANCE_COLOR_MODE_Y) {
				EA_R_OK(ea_crop_resize(&greyscale, 1, &input_port, 1, NULL, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
				memset(ea_tensor_data_for_write(uv_res, EA_CPU), 0, ea_tensor_size(uv_res));
			}
			EA_R_OK(ea_img_resource_drop_data(img_enhance_ctx->img_resource, &data));

			if (cli_param->bilinear == 1) {
				EA_R_OK(ea_io_image_preprocess(input_port, output_port, &bilinear_prep));
			} else {
				EA_R_OK(ea_net_forward(img_enhance_ctx->net, 1));
			}
			if (cli_param->image_mode == IMG_ENHANCE_COLOR_MODE_YUV_NV12 ||
				cli_param->image_mode == IMG_ENHANCE_COLOR_MODE_Y) {
				img_efm = output_port;
				EA_R_OK(ea_tensor_set_related(img_efm, uv_res));
			} else {
				img_efm = output_port;
			}
			EA_R_OK(ea_io_set_efm_image(img_enhance_ctx->efm, img_efm , &prep));
			TIME_MEASURE_END("Loop", cli_param->debug_en);
		}
		EA_R_BREAK();
	} while (0);
	ea_tensor_free(greyscale);
	greyscale = NULL;
	ea_tensor_free(uv_res);
	uv_res = NULL;
	printf("Main thread quit.\n");

	return rval;
}

static void sigstop(int signal_number)
{
	run_flag = 0;
	(void)signal_number;
	printf("sigstop msg, exit live mode\n");

	return;
}

static int init_demo(cli_param_t *cli_param, img_enhance_ctx_t *img_enhance_ctx)
{
	int rval = EA_SUCCESS;
	int features = 0;
	ea_net_params_t net_params;
	ea_io_efm_params_t efm_params;

	do {
		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL
			| EA_ENV_ENABLE_OSD_STREAM;

		EA_R_OK(ea_env_open(features));
		EA_R_OK(ea_utils_env_callbacks_register());
		img_enhance_ctx->img_resource = ea_img_resource_new(EA_CANVAS,
			(void *)(unsigned long)cli_param->canvas_id);
		EA_R_ASSERT(img_enhance_ctx->img_resource != NULL);
		if (strlen(cli_param->net_pair.in_port[0].name) == 0) {
			strncpy(cli_param->net_pair.in_port[0].name, DEFAULT_INPUT_PORT_NAME, strlen(DEFAULT_INPUT_PORT_NAME));
			cli_param->net_pair.in_port[0].name[strlen(DEFAULT_INPUT_PORT_NAME)] = '\0';
			cli_param->net_pair.in_num = 1;
		}
		if (strlen(cli_param->net_pair.out_port[0].name) == 0) {
			strncpy(cli_param->net_pair.out_port[0].name, DEFAULT_OUTPUT_PORT_NAME, strlen(DEFAULT_OUTPUT_PORT_NAME));
			cli_param->net_pair.out_port[0].name[strlen(DEFAULT_OUTPUT_PORT_NAME)] = '\0';
			cli_param->net_pair.out_num = 1;
		}
		memset(&net_params, 0, sizeof(net_params));
		img_enhance_ctx->net = ea_net_new(&net_params);
		EA_R_ASSERT(img_enhance_ctx->net != NULL);
		EA_R_OK(ea_net_load(img_enhance_ctx->net, EA_NET_LOAD_FILE, cli_param->net_pair.net_name, 1));

		img_enhance_ctx->display = ea_display_new(EA_DISPLAY_STREAM,
			cli_param->stream_id, 0, NULL);
		EA_R_ASSERT(img_enhance_ctx->display != NULL);
		memset(&efm_params, 0 , sizeof(efm_params));
		efm_params.display = img_enhance_ctx->display;
		efm_params.hold_frame = 0;
		efm_params.update_interval = cli_param->efm_update_interval;
		img_enhance_ctx->efm = ea_io_init_efm(&efm_params);
		EA_R_ASSERT(img_enhance_ctx->efm != NULL);
	} while(0);

	return rval;
}

static void deinit_demo(img_enhance_ctx_t *img_enhance_ctx)
{
	ea_net_free(img_enhance_ctx->net);
	img_enhance_ctx->net = NULL;
	ea_io_deinit_efm(img_enhance_ctx->efm);
	img_enhance_ctx->efm = NULL;
	ea_display_free(img_enhance_ctx->display);
	img_enhance_ctx->display = NULL;
	ea_img_resource_free(img_enhance_ctx->img_resource);
	img_enhance_ctx->img_resource = NULL;
	ea_env_close();
	return;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;
	img_enhance_ctx_t img_enhance_ctx;
	cli_param_t cli_param;
	signal(SIGINT, sigstop);
	signal(SIGQUIT, sigstop);
	signal(SIGTERM, sigstop);

	do {
		memset(&cli_param, 0, sizeof(cli_param_t));
		memset(&img_enhance_ctx, 0, sizeof(img_enhance_ctx));
		if (argc < 2) {
			usage();
			rval = EA_FAIL;
			break;
		}
		EA_R_OK(init_param(&cli_param, argc, argv));
		EA_R_OK(init_demo(&cli_param, &img_enhance_ctx));
		EA_R_OK(run_demo(&cli_param, &img_enhance_ctx));
	} while (0);
	deinit_demo(&img_enhance_ctx);
	printf("All Quit.\n");

	return rval;
}

