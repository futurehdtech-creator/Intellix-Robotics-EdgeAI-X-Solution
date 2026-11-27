/*******************************************************************************
 * test_bodypix.cpp
 *
 * History:
 *    2020/11/02  - [Junshuai ZHU] created
 *
 * Copyright (c) 2020 Ambarella International LP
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

#include <stdio.h>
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
#include <signal.h>
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
#include <iav_ioctl.h>
#include <eazyai.h>
#include <opencv2/opencv.hpp>
#include "utils.h"
#include "bodypix.h"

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

enum {
	DRAW_MODE_VOUT,
	DRAW_MODE_STREAM,
};
#define DEFAULT_DRAW_MODE		(DRAW_MODE_STREAM)
#ifndef MAX_IO_NUM
#define MAX_IO_NUM				(128)
#endif

#ifndef min
#define min(a,b) (((a) < (b)) ? (a) : (b))
#endif

enum avaliable_color_list {
	BODY_PART_COLOR_RED = 0,
	BODY_PART_COLOR_LIME = 1,
	BODY_PART_COLOR_BLUE = 2,
	BODY_PART_COLOR_MAGENTA = 3,
	BODY_PART_COLOR_SPRING_GREEN = 4,
	BODY_PART_COLOR_MEDIUM_SLATE_BLUE = 5,
	BODY_PART_COLOR_YELLOW = 6,
	BODY_PART_COLOR_DARK_ORANGE = 7,
	BODY_PART_COLOR_CYAN = 8,
	BODY_PART_COLOR_GREEN = 9,
	BODY_PART_COLOR_BLUE_VIOLET = 10,
	BODY_PART_COLOR_VIOLET = 11,
	BODY_PART_COLOR_DEEP_PINK = 12,
	BODY_PART_COLOR_NAVY = 13,
	BODY_PART_COLOR_MAROON = 14,
	BODY_PART_COLOR_PURPLE = 15,
	BODY_PART_COLOR_SALMON = 16,
	BODY_PART_COLOR_OLIVE = 17,
	BODY_PART_COLOR_MOCCASIN = 18,
	BODY_PART_COLOR_TEAL = 19,
	BODY_PART_COLOR_GRAY = 20,
	BODY_PART_COLOR_WHITE = 21,
	BODY_PART_COLOR_BLACK = 22,
	BODY_PART_AVALIABLE_COLOR_NUM
};

enum bodypix_color {
	BODYPIX_BACKGROUND,
	BODYPIX_LEFT_FACE,
	BODYPIX_RIGHT_FACE,
	BODYPIX_LEFT_UPPER_ARM_FRONT,
	BODYPIX_LEFT_UPPER_ARM_BACK,
	BODYPIX_RIGHT_UPPER_ARM_FRONT,
	BODYPIX_RIGHT_UPPER_ARM_BACK,
	BODYPIX_LEFT_LOWER_ARM_FRONT,
	BODYPIX_LEFT_LOWER_ARM_BACK,
	BODYPIX_RIGHT_LOWER_ARM_FRONT,
	BODYPIX_RIGHT_LOWER_ARM_BACK,
	BODYPIX_LEFT_HAND,
	BODYPIX_RIGHT_HAND,
	BODYPIX_TORSO_FRONT,
	BODYPIX_TORSO_BACK,
	BODYPIX_LEFT_UPPER_LEG_FRONT,
	BODYPIX_LEFT_UPPER_LEG_BACK,
	BODYPIX_RIGHT_UPPER_LEG_FRONT,
	BODYPIX_RIGHT_UPPER_LEG_BACK,
	BODYPIX_LEFT_LOWER_LEG_FRONT,
	BODYPIX_LEFT_LOWER_LEG_BACK,
	BODYPIX_RIGHT_LOWER_LEG_FRONT,
	BODYPIX_RIGHT_LOWER_LEG_BACK,
	BODYPIX_LEFT_FOOT,
	BODYPIX_RIGHT_FOOT,
	BODYPIX_KEY_POINT,
	BODYPIX_POSE_LINE,
	BODYPIX_TEXT,
	BODYPIX_CLUT_NUM
};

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

typedef struct color_element_s {
	u8 r;
	u8 g;
	u8 b;
	u8 reserve;
} color_element_t;

typedef struct cir_buffer_s {
	uint32_t person_seg_size;
	uint32_t part_seg_size;
	uint32_t kp_heatmap_size;
	uint32_t short_offset_size;
	uint32_t mid_offset_size;
	uint32_t reserve;
	void *person_seg_addr;
	void *part_seg_addr;
	void *kp_heatmap_addr;
	void *short_offset_addr;
	void *mid_offset_addr;
	uint32_t *dsp_pts;
} cir_buffer_t;

typedef struct global_control_param_s {
	uint8_t canvas_id;
	uint8_t stream_id;
	uint8_t draw_mode; /* 0: Stream; 1: VOUT */
	uint8_t mask_transparency;
	uint8_t pose_enable;
	uint8_t part_enable;
	uint8_t stride;
	uint8_t debug_en; /* 0: disable; 1: time measure,2: log; 3: run once & save picture */

	uint16_t crop_enable;
	uint16_t background_enable;
	uint16_t roi_w;
	uint16_t roi_h;
	uint32_t pose_max_num;
	uint32_t overlay_x_offset;
	uint32_t overlay_y_offset;
	uint32_t circle_buf_num;
	uint32_t refine_steps;
	int32_t draw_pose_num;
	float pose_score_threshold;
	float seg_score_threshold;
	float nms_radius;
	float overlay_text_scale_ratio;
	char background_file[FILENAME_LENGTH];

	net_match_t net_pair[BODYPIX_NET_NUM];
	ea_img_resource_t *img_resource;
	cir_buffer_t cir_buffer;
	ea_display_t *display;
	sem_t sem_read_num;
	sem_t sem_write_num;
} global_control_param_t;

typedef struct bodypix_thread_param_s {
	global_control_param_t *G_param;
	bodypix_ctx_t *bodypix_ctx;
} bodypix_thread_param_t;

cv::Mat draw_mat;
cv::Mat idx_g;
volatile int run_flag = 1;

static color_element_t avaliable_colors[BODY_PART_AVALIABLE_COLOR_NUM] = {
	[BODY_PART_COLOR_RED] = {.r = 255, .g = 0, .b = 0, .reserve = 0},
	[BODY_PART_COLOR_LIME] = {.r = 0, .g = 0, .b = 255, .reserve = 0},
	[BODY_PART_COLOR_BLUE] = {.r = 0, .g = 255, .b = 255, .reserve = 0},
	[BODY_PART_COLOR_MAGENTA] = {.r = 255, .g = 0, .b = 255, .reserve = 0},
	[BODY_PART_COLOR_SPRING_GREEN] = {.r = 0, .g = 255, .b = 127, .reserve = 0},
	[BODY_PART_COLOR_MEDIUM_SLATE_BLUE] = {.r = 127, .g = 127, .b = 255, .reserve = 0},
	[BODY_PART_COLOR_YELLOW] = {.r = 255, .g = 255, .b = 0, .reserve = 0},
	[BODY_PART_COLOR_DARK_ORANGE] = {.r = 255, .g = 127, .b = 0, .reserve = 0},
	[BODY_PART_COLOR_CYAN] = {.r = 0, .g = 255, .b = 255, .reserve = 0},
	[BODY_PART_COLOR_GREEN] = {.r = 0, .g = 127, .b = 0, .reserve = 0},
	[BODY_PART_COLOR_BLUE_VIOLET] = {.r = 127, .g = 0, .b = 255, .reserve = 0},
	[BODY_PART_COLOR_VIOLET] = {.r = 255, .g = 127, .b = 255, .reserve = 0},
	[BODY_PART_COLOR_DEEP_PINK] = {.r = 255, .g = 0, .b = 127, .reserve = 0},
	[BODY_PART_COLOR_NAVY] = {.r = 0, .g = 0, .b = 127, .reserve = 0},
	[BODY_PART_COLOR_MAROON] = {.r = 127, .g = 0, .b = 0, .reserve = 0},
	[BODY_PART_COLOR_PURPLE] = {.r = 127, .g = 0, .b = 127, .reserve = 0},
	[BODY_PART_COLOR_SALMON] = {.r = 255, .g = 127, .b = 127, .reserve = 0},
	[BODY_PART_COLOR_OLIVE] = {.r = 127, .g = 127, .b = 0, .reserve = 0},
	[BODY_PART_COLOR_MOCCASIN] = {.r = 255, .g = 255, .b = 180, .reserve = 0},
	[BODY_PART_COLOR_TEAL] = {.r = 0, .g = 127, .b = 127, .reserve = 0},
	[BODY_PART_COLOR_GRAY] = {.r = 127, .g = 127, .b = 127, .reserve = 0},
	[BODY_PART_COLOR_WHITE] = {.r = 255, .g = 255, .b = 255, .reserve = 0},
	[BODY_PART_COLOR_BLACK] = {.r = 0, .g = 0, .b = 0, .reserve = 0},
};

static color_element_t bodypix_color_clut[BODYPIX_CLUT_NUM] = {
	[BODYPIX_BACKGROUND] = avaliable_colors[BODY_PART_COLOR_WHITE],
	[BODYPIX_LEFT_FACE] = avaliable_colors[BODY_PART_COLOR_WHITE],
	[BODYPIX_RIGHT_FACE] = avaliable_colors[BODY_PART_COLOR_WHITE],
	[BODYPIX_LEFT_UPPER_ARM_FRONT] = avaliable_colors[BODY_PART_COLOR_SPRING_GREEN],
	[BODYPIX_LEFT_UPPER_ARM_BACK] = avaliable_colors[BODY_PART_COLOR_SPRING_GREEN],
	[BODYPIX_RIGHT_UPPER_ARM_FRONT] = avaliable_colors[BODY_PART_COLOR_SPRING_GREEN],
	[BODYPIX_RIGHT_UPPER_ARM_BACK] = avaliable_colors[BODY_PART_COLOR_SPRING_GREEN],
	[BODYPIX_LEFT_LOWER_ARM_FRONT] = avaliable_colors[BODY_PART_COLOR_TEAL],
	[BODYPIX_LEFT_LOWER_ARM_BACK] = avaliable_colors[BODY_PART_COLOR_TEAL],
	[BODYPIX_RIGHT_LOWER_ARM_FRONT] = avaliable_colors[BODY_PART_COLOR_TEAL],
	[BODYPIX_RIGHT_LOWER_ARM_BACK] = avaliable_colors[BODY_PART_COLOR_TEAL],
	[BODYPIX_LEFT_HAND] = avaliable_colors[BODY_PART_COLOR_DARK_ORANGE],
	[BODYPIX_RIGHT_HAND] = avaliable_colors[BODY_PART_COLOR_DARK_ORANGE],
	[BODYPIX_TORSO_FRONT] = avaliable_colors[BODY_PART_COLOR_BLUE],
	[BODYPIX_TORSO_BACK] = avaliable_colors[BODY_PART_COLOR_GRAY],
	[BODYPIX_LEFT_UPPER_LEG_FRONT] = avaliable_colors[BODY_PART_COLOR_MEDIUM_SLATE_BLUE],
	[BODYPIX_LEFT_UPPER_LEG_BACK] = avaliable_colors[BODY_PART_COLOR_MEDIUM_SLATE_BLUE],
	[BODYPIX_RIGHT_UPPER_LEG_FRONT] = avaliable_colors[BODY_PART_COLOR_MEDIUM_SLATE_BLUE],
	[BODYPIX_RIGHT_UPPER_LEG_BACK] = avaliable_colors[BODY_PART_COLOR_MEDIUM_SLATE_BLUE],
	[BODYPIX_LEFT_LOWER_LEG_FRONT] = avaliable_colors[BODY_PART_COLOR_BLUE_VIOLET],
	[BODYPIX_LEFT_LOWER_LEG_BACK] = avaliable_colors[BODY_PART_COLOR_BLUE_VIOLET],
	[BODYPIX_RIGHT_LOWER_LEG_FRONT] = avaliable_colors[BODY_PART_COLOR_BLUE_VIOLET],
	[BODYPIX_RIGHT_LOWER_LEG_BACK] = avaliable_colors[BODY_PART_COLOR_BLUE_VIOLET],
	[BODYPIX_LEFT_FOOT] = avaliable_colors[BODY_PART_COLOR_NAVY],
	[BODYPIX_RIGHT_FOOT] = avaliable_colors[BODY_PART_COLOR_NAVY],
	[BODYPIX_KEY_POINT] = avaliable_colors[BODY_PART_COLOR_YELLOW],
	[BODYPIX_POSE_LINE] = avaliable_colors[BODY_PART_COLOR_RED],
	[BODYPIX_TEXT] = avaliable_colors[BODY_PART_COLOR_WHITE]
};

#define NO_ARG 0
#define HAS_ARG 1
enum numeric_short_options {
	INPUT,
	OUTPUT,
	PART_SEG_ENABLE,
	KEYPOINT_ENABLE,
	STRIDE,
	REFINE_STEPS,
	POSE_THRESHOLD,
	SEG_THRESHOLD,
	NMS_RADIUS,
	CIRCULAR_BUFFER_NUM,
	FEATURE_MAP_ROI_W,
	FEATURE_MAP_ROI_H
};

static struct option long_options[] = {
	{"cavalry_bin", HAS_ARG, 0, 'b'},
	{"in", HAS_ARG, 0, INPUT},
	{"out", HAS_ARG, 0, OUTPUT},

	{"canvas_id", HAS_ARG, 0, 'i'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"part_enable", NO_ARG, 0, PART_SEG_ENABLE},
	{"seg_thres", HAS_ARG, 0, SEG_THRESHOLD},
	{"pose_enable", NO_ARG, 0, KEYPOINT_ENABLE},
	{"stride", HAS_ARG, 0, STRIDE},
	{"refine_steps", HAS_ARG, 0, REFINE_STEPS},
	{"pose_max_num", HAS_ARG, 0, 'n'},
	{"pose_thres", HAS_ARG, 0, POSE_THRESHOLD},
	{"nms_radius", HAS_ARG, 0, NMS_RADIUS},
	{"circle_buf_num", HAS_ARG, 0, CIRCULAR_BUFFER_NUM},
	{"crop_enable", HAS_ARG, 0, 'c'},
	{"roi_w", HAS_ARG, 0, FEATURE_MAP_ROI_W},
	{"roi_h", HAS_ARG, 0, FEATURE_MAP_ROI_H},
	{"draw_mode", HAS_ARG, 0, 'm'},
	{"mask_trans", HAS_ARG, 0, 'T'},
	{"draw_pose_num", HAS_ARG, 0, 'N'},
	{"text_ratio", HAS_ARG, 0, 't'},
	{"x_offset", HAS_ARG, 0, 'x'},
	{"y_offset", HAS_ARG, 0, 'y'},
	{"background_file", HAS_ARG, 0, 'f'},
	{"debug_info", HAS_ARG, 0, 'd'},

	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0},
};

static const char *short_options = "b:i:m:d:n:x:y:T:t:s:N:f:ch";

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

	// Post-proc param
	{"", "enable body part detection. Default disable"},
	{"", "\tSegmentation score threshold setting (-10 ~ 10), default is 0.0"},
	{"", "enable pose detection. Default disable."},
	{"", "\tStride of the backbone network. Default 16."},
	{"", "Keypoint refinement iteration num. Default 10."},
	{"", "Detect maximum num of pose, default is 5"},
	{"", "\tPose score threshold, default is 0.4"},
	{"", "\tKeypoint NMS filtering radius, default is 20.0"},
	{"", "The number of circular_buffer, the default number is 2."
		" When number is 1, it means serial processing."},
	{"", "enable feature map crop, default is disabled."},
	{"", "\twidth of the center ROI, default is 0"},
	{"", "\theight of the center ROI, default is 0"},

	// Draw OSD params
	{"", "\tSet result showing method, 0: VOUT, 1: Stream, default is 1"},
	{"", "\tSegmentation mask tranparency, default is 210"},
	{"", "The num of pose drawn on overlay, default is 5"},
	{"", "\tSet the text scale ratio, default is 1.0"},
	{"", "\tSet the text x offset, default is 30"},
	{"", "\tSet the text y offset, default is 50"},
	{"", "Set the background image"},

	{"", "\tDebug info configuration and result."
		" 0: disable; 1: print time, 2: log; 3: run once & save picture"},
	{"", "\tPrint help info"},
};

static void usage(void)
{
	int i = 0;

	printf("test_bodypix usage:\n");
	for (i = 0; i < (int)(sizeof(long_options) / sizeof(long_options[0])) - 1; i++) {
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
		"1. Run person_seg only:\n"
		"\ttest_bodypix -b bodypix_cavalry.bin "
		"--in sub_2 --out float_segments\n"

		"2. Run person_seg + body_part:\n"
		"\ttest_bodypix -b bodypix_cavalry.bin "
		"--in sub_2 --out float_segments --out float_part_heatmaps "
		"-b bodypix_postproc_cavalry.bin --in part_seg --out argmax "
		"--part_enable\n"

		"3. Run person_seg + pose:\n"
		"\ttest_bodypix -b bodypix_cavalry.bin "
		"--in sub_2 --out float_segments --out float_part_heatmaps "
		"--out float_heatmaps --out float_short_offsets "
		"--out MobilenetV1/displacement_fwd_2/BiasAdd "
		"--out MobilenetV1/displacement_bwd_2/BiasAdd "
		"--pose_enable\n"

		"4. Run person_seg + body_part + pose:\n"
		"\ttest_bodypix -b bodypix_cavalry.bin "
		"--in sub_2 --out float_segments --out float_part_heatmaps "
		"--out float_heatmaps --out float_short_offsets "
		"--out MobilenetV1/displacement_fwd_2/BiasAdd "
		"--out MobilenetV1/displacement_bwd_2/BiasAdd "
		"-b bodypix_postproc_cavalry.bin --in part_seg --out argmax "
		"--part_enable --pose_enable\n"

		"5. Apply background image:\n"
		"\ttest_bodypix -b bodypix_cavalry.bin "
		"--in sub_2 --out float_segments --out float_part_heatmaps "
		"--out float_heatmaps --out float_short_offsets "
		"--out MobilenetV1/displacement_fwd_2/BiasAdd "
		"--out MobilenetV1/displacement_bwd_2/BiasAdd "
		"-f user_img_filename\n"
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

static int init_param(global_control_param_t *G_param, int argc, char **argv)
{
	uint32_t net_idx = 0;
	uint32_t net_idx_save = 0;
	uint32_t in_idx = 0;
	uint32_t out_idx = 0;

	int ch = 0;
	int rval = EA_SUCCESS;
	int value = 0;
	float fvalue = 0.00f;
	int option_index = 0;
	char opt_buf[IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH];

	G_param->canvas_id = DEFAULT_CANVAS_ID;
	G_param->stream_id = DEFAULT_STREAM_ID;
	G_param->draw_mode = DEFAULT_DRAW_MODE;
	G_param->circle_buf_num = DEFAULT_CIRCLE_BUF_NUM;
	G_param->part_enable = DEFAULT_PART_ENABLE;
	G_param->pose_enable = DEFAULT_POSE_ENABLE;
	G_param->crop_enable = DEFAULT_CROP_ENABLE;
	G_param->background_enable = DEFAULT_BACKGROUND_ENABLE;
	G_param->stride = DEFAULT_STRIDE;
	G_param->refine_steps = DEFAULT_REFINE_STEPS;
	G_param->pose_score_threshold = DEFAULT_POSE_SCORE_THRES;
	G_param->seg_score_threshold = DEFAULT_SEG_SCORE_THRESHOLD;
	G_param->nms_radius = DEFAULT_NMS_RADIUS;
	G_param->mask_transparency = DEFAULT_SEG_TRANSPARENCY;
	G_param->pose_max_num = DEFAULT_POSE_NUM;
	G_param->draw_pose_num = DEFAULT_DRAW_POSE_NUM;
	G_param->overlay_text_scale_ratio = DEFAULT_OVERLAY_SCALE_RATIO;
	G_param->overlay_x_offset = DEFAULT_OVERLAY_X_OFFSET;
	G_param->overlay_y_offset = DEFAULT_OVERLAY_Y_OFFSET;
	G_param->debug_en = NONE_LEVEL;
	G_param->roi_h = DEFAULT_ROI_H_W;
	G_param->roi_w = DEFAULT_ROI_H_W;

	opterr = 0;
	while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
		case 'b':
			value = strlen(optarg);
			if (value >= FILENAME_LENGTH) {
				printf("Filename [%s] is too long [%u] (>%u).\n",
					optarg, value, FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			net_idx = net_idx_save;
			if (net_idx >= BODYPIX_NET_NUM) {
				printf("Too many cavalry bins, should only take [%d].\n", BODYPIX_NET_NUM);
				rval = EA_FAIL;
				break;
			}
			snprintf(G_param->net_pair[net_idx].net_name, sizeof(G_param->net_pair[net_idx].net_name), "%s", optarg);
			printf("Cavalry Bin: [%u][%s]\n", net_idx, G_param->net_pair[net_idx].net_name);
			++net_idx_save;
			break;
		case INPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				printf("io pair [%s] is too long [%u] (>%u).\n",
					optarg,	value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			printf("INPUT: [%s]\n", opt_buf);
			in_idx = G_param->net_pair[net_idx].in_num;
			if (set_io_pair(opt_buf, in_idx,
				(port_name_t *)&G_param->net_pair[net_idx].in_port) < 0) {
				printf("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = EA_FAIL;
				break;
			}
			G_param->net_pair[net_idx].in_num++;
			if (G_param->net_pair[net_idx].in_num > 1) {
				printf("Only support 1 image input, current input = %d \n",
					G_param->net_pair[net_idx].in_num);
				rval = EA_FAIL;
				break;
			}
			break;
		case OUTPUT:
			value = strlen(optarg);
			if (value > IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH) {
				printf("io pair [%s] is too long [%u] (>%u).\n",
					optarg,	value,
					IO_NAME_MAX_LEN + 1 + FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			snprintf(opt_buf, sizeof(opt_buf), "%s", optarg);
			printf("OUTPUT: [%s]\n", opt_buf);
			out_idx = G_param->net_pair[net_idx].out_num;
			if (set_io_pair(opt_buf, out_idx,
				(port_name_t *)&G_param->net_pair[net_idx].out_port) < 0) {
				printf("parse io pair [%s] failed, discard.\n", opt_buf);
				rval = EA_FAIL;
				break;
			}
			G_param->net_pair[net_idx].out_num++;
			break;
		case 'i':
			value = atoi(optarg);
			if (value < 0 || value >= IAV_MAX_CHANNEL_NUM) {
				printf("channel id[%d] should be [0~%d).\n", value, IAV_MAX_CHANNEL_NUM);
				rval = EA_FAIL;
				break;
			}
			G_param->canvas_id = (uint8_t)value;
			printf("Input channel id = %d\n", G_param->canvas_id);
			break;
		case 's':
			value = atoi(optarg);
			if (value > IAV_STREAM_MAX_NUM_ALL || value < 0) {
				printf("stream_id[%d] should be [0~%d).\n", value, IAV_STREAM_MAX_NUM_ALL);
				rval = EA_FAIL;
				break;
			}
			G_param->stream_id = value;
			printf("Input stream_id = %c \n", G_param->stream_id);
			break;
		case 'N':
			value = atoi(optarg);
			if (value < 0) {
				printf("draw pose num[%d] should not be negative.\n", value);
				rval = EA_FAIL;
				break;
			}
			G_param->draw_pose_num = (uint8_t)value;
			printf("draw pose num = %d.\n", G_param->draw_pose_num);
			break;
		case FEATURE_MAP_ROI_H:
			value = atoi(optarg);
			if (value < 0 || value > UINT16_MAX_VALUE) {
				printf("feature map roi h [%d] should not be [0 ~ %d].\n", value, UINT16_MAX_VALUE);
				rval = EA_FAIL;
				break;
			}
			G_param->roi_h = (uint16_t)value;
			printf("roi_h = %d.\n", G_param->roi_h);
			break;
		case FEATURE_MAP_ROI_W:
			value = atoi(optarg);
			if (value < 0 || value > UINT16_MAX_VALUE) {
				printf("feature map roi h [%d] should not be [0 ~ %d].\n", value, UINT16_MAX_VALUE);
				rval = EA_FAIL;
				break;
			}
			G_param->roi_w = (uint16_t)value;
			printf("roi_w = %d.\n", G_param->roi_w);
			break;
		case 'm':
			G_param->draw_mode = !!atoi(optarg);
			printf("Draw mode is %d.\n", G_param->draw_mode);
			break;
		case 'c':
			G_param->crop_enable = 1;
			printf("Result map crop enabled.\n");
			break;
		case CIRCULAR_BUFFER_NUM:
			value = atoi(optarg);
			if (value < 1) {
				printf("the circular_buffer_number should not be smaller than 1\n");
				rval = EA_FAIL;
				break;
			}
			G_param->circle_buf_num = value;
			break;
		case PART_SEG_ENABLE:
			G_param->part_enable = 1;
			break;
		case KEYPOINT_ENABLE:
			G_param->pose_enable = 1;
			break;
		case STRIDE:
			value = atoi(optarg);
			G_param->stride = value;
			break;
		case REFINE_STEPS:
			value = atoi(optarg);
			G_param->refine_steps = value;
			break;
		case POSE_THRESHOLD:
			fvalue = atof(optarg);
			G_param->pose_score_threshold = fvalue;
			break;
		case SEG_THRESHOLD:
			fvalue = atof(optarg);
			G_param->seg_score_threshold = fvalue;
			break;
		case NMS_RADIUS:
			fvalue = atof(optarg);
			G_param->nms_radius = fvalue;
			break;
		case 'x':
			value = atoi(optarg);
			if (value < 0) {
				printf("invalid y offset [%d], should be positive\n", value);
				rval = EA_FAIL;
				break;
			}
			G_param->overlay_x_offset = value;
			printf("The overlay_x_offset is %u\n", G_param->overlay_x_offset);
			break;
		case 'y':
			value = atoi(optarg);
			if (value < 0) {
				printf("invalid y offset [%d], should be positive\n", value);
				rval = EA_FAIL;
				break;
			}
			G_param->overlay_y_offset = value;
			printf("The overlay_y_offset is %u\n", G_param->overlay_y_offset);
			break;
		case 'n':
			value = atoi(optarg);
			G_param->pose_max_num= value;
			printf("Detect pose_max_num is %d\n", G_param->pose_max_num);
			break;
		case 'T':
			value = atoi(optarg);
			if (value < 0 || value > MAX_MASK_TRANS) {
				printf("invalid mask transparency [%d], should be [0 ~ %d]\n",
					value, MAX_MASK_TRANS);
				rval = EA_FAIL;
				break;
			}
			G_param->mask_transparency = value;
			printf("The mask_transparency is %d\n", G_param->mask_transparency);
			break;
		case 't':
			fvalue = atof(optarg);
			if (fvalue < 0) {
				printf("invalid text scale ratio [%f], should be positive\n", fvalue);
				rval = EA_FAIL;
				break;
			}
			G_param->overlay_text_scale_ratio = fvalue;
			printf("The overlay_text_scale_ratio is %f\n", G_param->overlay_text_scale_ratio);
			break;
		case 'd':
			value = atoi(optarg);
			if (value < 0 || value > DEBUG_LEVEL) {
				printf("Debug level(%d) should in range [0~%d].\n", value, DEBUG_LEVEL);
				rval = EA_FAIL;
				break;
			}
			G_param->debug_en = value;
			if (G_param->debug_en >= TIME_LEVEL) {
				printf("[WARNING] In time measure debug mode." \
					"User should observe these time log flood in telnet terminal only!\n");
			}
			break;
		case 'f':
			value = strlen(optarg);
			if (value >= FILENAME_LENGTH) {
				printf("Filename [%s] is too long [%u] (>%u).\n",
					optarg, value, FILENAME_LENGTH);
				rval = EA_FAIL;
				break;
			}
			G_param->background_enable = 1;
			snprintf(G_param->background_file, sizeof(G_param->background_file), "%s", optarg);
			break;
		case 'h':
			usage();
			rval = EA_FAIL;
			break;
		default:
			printf("unknown option found: %c\n", ch);
			rval = EA_FAIL;
		}
		if (rval < 0) {
			printf("init_param error.");
			break;
		}
	}

	return rval;
}

static int alloc_circular_buffer_memory(global_control_param_t *G_param, bodypix_ctx_t *bodypix_ctx)
{
	int rval = EA_SUCCESS;
	cir_buffer_t *cir_buffer = &G_param->cir_buffer;

	do {
		cir_buffer->person_seg_size = ea_tensor_size(bodypix_ctx->backbone_ctx.person_seg);
		cir_buffer->dsp_pts = (uint32_t *)malloc(sizeof(uint32_t) * G_param->circle_buf_num);
		RVAL_ASSERT(cir_buffer->dsp_pts != NULL);
		cir_buffer->person_seg_addr =
			malloc(cir_buffer->person_seg_size * G_param->circle_buf_num);
		RVAL_ASSERT(cir_buffer->person_seg_addr != NULL);
		if (G_param->part_enable) {
			cir_buffer->part_seg_size = ea_tensor_size(bodypix_ctx->segpost_ctx.argmax);
			cir_buffer->part_seg_addr =
				malloc(cir_buffer->part_seg_size * G_param->circle_buf_num);
			RVAL_ASSERT(cir_buffer->part_seg_addr != NULL);
		}
		if (G_param->pose_enable) {
			// Use width * size to avoid copying padding data. Data should be flattened fp32.
			cir_buffer->kp_heatmap_size = ea_tensor_shape(
				bodypix_ctx->backbone_ctx.kp_heatmap)[EA_W] * sizeof(float);
			cir_buffer->short_offset_size = ea_tensor_shape(
				bodypix_ctx->backbone_ctx.short_offset)[EA_W] * sizeof(float);
			cir_buffer->mid_offset_size = ea_tensor_shape(
				bodypix_ctx->backbone_ctx.mid_offset_fw)[EA_W] * sizeof(float) << 1;
			cir_buffer->kp_heatmap_addr =
				malloc(cir_buffer->kp_heatmap_size * G_param->circle_buf_num);
			RVAL_ASSERT(cir_buffer->kp_heatmap_addr != NULL);
			cir_buffer->short_offset_addr =
				malloc(cir_buffer->short_offset_size * G_param->circle_buf_num);
			RVAL_ASSERT(cir_buffer->short_offset_addr != NULL);
			cir_buffer->mid_offset_addr =
				malloc(cir_buffer->mid_offset_size * G_param->circle_buf_num);
			RVAL_ASSERT(cir_buffer->mid_offset_addr != NULL);
		}
	} while (0);

	return rval;
}

static void free_circular_buffer_memory(global_control_param_t *G_param)
{
	cir_buffer_t *cir_buffer = &G_param->cir_buffer;
	if (cir_buffer->dsp_pts != NULL) {
		free(cir_buffer->dsp_pts);
		cir_buffer->dsp_pts = NULL;
	}
	if (cir_buffer->person_seg_addr != NULL) {
		free(cir_buffer->person_seg_addr);
		cir_buffer->person_seg_addr = NULL;
	}
	if (G_param->part_enable) {
		if (cir_buffer->part_seg_addr != NULL) {
			free(cir_buffer->part_seg_addr);
			cir_buffer->part_seg_addr = NULL;
		}
	}
	if (G_param->pose_enable) {
		if (cir_buffer->kp_heatmap_addr != NULL) {
			free(cir_buffer->kp_heatmap_addr);
			cir_buffer->kp_heatmap_addr = NULL;
		}
		if (cir_buffer->short_offset_addr != NULL) {
			free(cir_buffer->short_offset_addr);
			cir_buffer->short_offset_addr = NULL;
		}
		if (cir_buffer->mid_offset_addr != NULL) {
			free(cir_buffer->mid_offset_addr);
			cir_buffer->mid_offset_addr = NULL;
		}
	}

}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch,
	int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	global_control_param_t *G_param = (global_control_param_t *)arg;
	cv::Mat src_img = draw_mat;
	cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);

	do {
		RVAL_ASSERT(G_param != NULL);
		RVAL_ASSERT(rotate_type == 0);
		RVAL_ASSERT(src_img.cols * src_img.rows * src_img.elemSize() ==
			(long unsigned int)(h * w * U8_BYTE_NUM));
		cv::resize(src_img, dst_img, cv::Size(w, h),   0, 0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

static int copy_data_from_tensor(void *buffer, ea_tensor_t *tensor, uint32_t size)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_OK(ea_tensor_sync_cache(tensor, EA_VP, EA_CPU));
		memcpy(buffer, ea_tensor_data(tensor), size);
	} while(0);

	return rval;
}

static int write_circular_buffer(global_control_param_t *G_param,
	bodypix_ctx_t *bodypix_ctx, int write_index, uint32_t dsp_pts)
{
	int rval = EA_SUCCESS;
	cir_buffer_t *cir_buffer = &G_param->cir_buffer;
	void *data_addr = NULL;

	do {
		cir_buffer->dsp_pts[write_index] = dsp_pts;
		data_addr = (void *)((uint64_t)cir_buffer->person_seg_addr +
			write_index * cir_buffer->person_seg_size);
		RVAL_OK(copy_data_from_tensor(data_addr,
			bodypix_ctx->backbone_ctx.person_seg, cir_buffer->person_seg_size));
		if (G_param->part_enable) {
			data_addr = (void *)((uint64_t)cir_buffer->part_seg_addr +
				write_index * cir_buffer->part_seg_size);
			RVAL_OK(copy_data_from_tensor(data_addr,
				bodypix_ctx->segpost_ctx.argmax, cir_buffer->part_seg_size));
		}
		if (G_param->pose_enable) {
			data_addr = (void *)((uint64_t)cir_buffer->kp_heatmap_addr +
				write_index * cir_buffer->kp_heatmap_size);
			RVAL_OK(copy_data_from_tensor(data_addr,
				bodypix_ctx->backbone_ctx.kp_heatmap, cir_buffer->kp_heatmap_size));
			data_addr = (void *)((uint64_t)cir_buffer->short_offset_addr +
				write_index * cir_buffer->short_offset_size);
			RVAL_OK(copy_data_from_tensor(data_addr,
				bodypix_ctx->backbone_ctx.short_offset, cir_buffer->short_offset_size));
			data_addr = (void *)((uint64_t)cir_buffer->mid_offset_addr +
				write_index * cir_buffer->mid_offset_size);
			RVAL_OK(copy_data_from_tensor(data_addr,
				bodypix_ctx->backbone_ctx.mid_offset_fw, cir_buffer->mid_offset_size >> 1));
			data_addr = (void *)((uint64_t)cir_buffer->mid_offset_addr +
				(cir_buffer->mid_offset_size >> 1) +
				write_index * cir_buffer->mid_offset_size);
			RVAL_OK(copy_data_from_tensor(data_addr,
				bodypix_ctx->backbone_ctx.mid_offset_bw, cir_buffer->mid_offset_size >> 1));
		}
	} while (0);

	return rval;
}

static int get_element_idx(ea_display_rgba_t *bgra, ea_display_rgba_t *clut,
	uint16_t count, uint8_t *element_idx)
{
	uint8_t i;
	int existed_flag = 0;

	for (i = 0; i < count; ++i) {
		existed_flag = (bgra->b == clut->b) &&
			(bgra->g == clut->g) &&
			(bgra->r == clut->r);
		if (existed_flag) {
			break;
		} else {
			++clut;
		}
	}

	if (existed_flag) {
		*element_idx = i;
	} else {
		*element_idx = count;
		clut->b = bgra->b;
		clut->g = bgra->g;
		clut->r = bgra->r;
		clut->a = bgra->a;
	}

	return existed_flag;
}

static int gen_color_table(cv::Mat &img, ea_display_rgba_t *clut, cv::Mat &idx, uint8_t max_color_num)
{
	int i, j;
	int rval = EA_SUCCESS;
	int chans = img.channels();
	int cols = img.cols;
	int rows = img.rows;
	uint8_t *img_ptr = NULL;
	uint8_t *idx_ptr = NULL;
	ea_display_rgba_t bgra;
	int existed_flag = 0;
	uint16_t count = 0;
	uint8_t element_idx = 0;

	do {
		printf("[INFO] Background img info: cols %u, rows %u, chans %u\n",
			cols, rows, chans);
		RVAL_ASSERT(chans == 3);
		for (i = 0; i < rows; ++i) {
			img_ptr = img.ptr<uint8_t>(i);
			idx_ptr = idx.ptr<uint8_t>(i);
			for (j = 0; j < cols; ++j) {
				bgra.b = *(img_ptr++);
				bgra.g = *(img_ptr++);
				bgra.r = *(img_ptr++);
				bgra.a = CLUT_NON_TRANSPARENT_ALPHA;
				existed_flag = get_element_idx(&bgra, clut, count, &element_idx);
				if (!existed_flag) {
					++count;
				}
				*(idx_ptr++) = element_idx + BODYPIX_CLUT_NUM;
				if (count >= max_color_num - 1) {
					break;
				}
			}
			if (count >= max_color_num - 1) {
				rval = EA_FAIL;
				break;
			}
		}
	} while (0);
	printf("[INFO] Found color number: [%u]\n", count);

	return rval;
}

static void reconstruct_background_img(ea_display_rgba_t *clut, cv::Mat &idx)
{
	int i, j;
	uint8_t *img_ptr = NULL;
	uint8_t *idx_ptr = NULL;
	uint8_t idx_num = 0;
	int cols = idx.cols;
	int rows = idx.rows;
	cv::Mat img(rows, cols, CV_8UC(3));

	for (i = 0; i < rows; ++i) {
		img_ptr = img.ptr<uint8_t>(i);
		idx_ptr = idx.ptr<uint8_t>(i);
		for (j = 0; j < cols; ++j) {
			idx_num = *idx_ptr - BODYPIX_CLUT_NUM;
			*(img_ptr++) = clut[idx_num].b;
			*(img_ptr++) = clut[idx_num].g;
			*(img_ptr++) = clut[idx_num].r;
			idx_ptr++;
		}
	}
	cv::imwrite("img_reconstruct.jpg", img);

	return;
}

static int init_color_table(global_control_param_t *G_param,
	ea_display_rgba_t *colors_table, int color_num, uint8_t mask_transparency)
{
	int i, rval = EA_SUCCESS;
	cv::Mat bg_img;
	ea_display_obj_params_t *display_params = NULL;

	do {
		RVAL_ASSERT(color_num <= MAX_BACKGROUND_CLUT_NUM);
		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);
		/* Init color and alpha table */
		for (i = 0; i < BODYPIX_CLUT_NUM; ++i) {
			colors_table[i].r = bodypix_color_clut[i].r;
			colors_table[i].g = bodypix_color_clut[i].g;
			colors_table[i].b = bodypix_color_clut[i].b;
			colors_table[i].a = mask_transparency;
		}
		colors_table[BODYPIX_BACKGROUND].a = CLUT_TRANSPARENT_ALPHA;
		colors_table[BODYPIX_KEY_POINT].a = CLUT_NON_TRANSPARENT_ALPHA;
		colors_table[BODYPIX_POSE_LINE].a = CLUT_NON_TRANSPARENT_ALPHA;
		colors_table[BODYPIX_TEXT].a = CLUT_NON_TRANSPARENT_ALPHA;
		if (G_param->background_enable) {
			RVAL_ASSERT(access(G_param->background_file, 4) == EA_SUCCESS); // READ_ENABLE
			bg_img = cv::imread(G_param->background_file);
			cv::Mat idx(bg_img.rows, bg_img.cols, CV_8UC(1));
			RVAL_OK(gen_color_table(bg_img, colors_table + BODYPIX_CLUT_NUM, idx,
				MAX_BACKGROUND_CLUT_NUM - BODYPIX_CLUT_NUM));
			RVAL_ASSERT(G_param->display != NULL);
			display_params = ea_display_obj_params(G_param->display);
			cv::resize(idx, idx_g, cv::Size(display_params->dis_win_w,
				display_params->dis_win_h), 0, 0, cv::INTER_NEAREST);
			if (G_param->debug_en == DEBUG_LEVEL) {
				reconstruct_background_img(colors_table + BODYPIX_CLUT_NUM, idx_g);
			}
		}
	} while (0);

	return rval;
}

static void calc_bodypix_result_buffer_addr(
	bodypix_result_t *bodypix_result_buffer, global_control_param_t *G_param,
	int read_index)
{
	cir_buffer_t *cir_buffer = &G_param->cir_buffer;

	bodypix_result_buffer->person_seg_addr =
		(void *)((uint64_t)cir_buffer->person_seg_addr +
		read_index * cir_buffer->person_seg_size);
	if (G_param->part_enable) {
		bodypix_result_buffer->part_seg_addr =
			(void *)((uint64_t)cir_buffer->part_seg_addr +
			read_index * cir_buffer->part_seg_size);
	}
	if (G_param->pose_enable) {
		bodypix_result_buffer->kp_heatmap_addr =
			(void *)((uint64_t)cir_buffer->kp_heatmap_addr +
			read_index * cir_buffer->kp_heatmap_size);
		bodypix_result_buffer->short_offset_addr =
			(void *)((uint64_t)cir_buffer->short_offset_addr +
			read_index * cir_buffer->short_offset_size);
		bodypix_result_buffer->mid_offset_addr =
		(void *)((uint64_t)cir_buffer->mid_offset_addr +
			read_index * cir_buffer->mid_offset_size);
	}

	return;
}

static void draw_pose(global_control_param_t *G_param, cv::Mat &idx, int pose_num,
	keypoint_score_t *keypoint_score)
{
	int i = 0, j = 0;
	cv::Point key_point;
	cv::Point line_start;
	cv::Point line_end;

	pose_num = min(G_param->draw_pose_num, pose_num);
	for (i = 0; i < pose_num; ++i) {
		if (G_param->debug_en >= INFO_LEVEL) {
			printf("[%d]Pose conf: %f\n", i, keypoint_score[i].score);
		}
		for (j = 0; j < KEYPOINT_NUM; ++j) {
			if (G_param->debug_en >= INFO_LEVEL) {
				printf("[%d][%d]x:%f, y:%f\n", i, j,
					keypoint_score[i].keypoint[j].x,
					keypoint_score[i].keypoint[j].y);
			}
			key_point.x = keypoint_score[i].keypoint[j].x;
			key_point.y = keypoint_score[i].keypoint[j].y;
			cv::circle(idx, key_point, DEFAULT_OVERLAY_POINT_RAD,
				BODYPIX_KEY_POINT, -1);
		}
		for (j = 0; j < DRAW_POSE_LINE_NUM; ++j) {
			line_start.x = keypoint_score[i].keypoint[edge_list[j][0]].x;
			line_start.y = keypoint_score[i].keypoint[edge_list[j][0]].y;
			line_end.x = keypoint_score[i].keypoint[edge_list[j][1]].x;
			line_end.y = keypoint_score[i].keypoint[edge_list[j][1]].y;
			cv::line(idx, line_start, line_end, BODYPIX_POSE_LINE,
				DEFAULT_OVERLAY_LINE_WIDTH);
		}
	}

	return;
}

static void roi_padding(global_control_param_t *G_param, cv::Mat &input,
	cv::Mat &output, int roi_w, int roi_h, int vertical_pad, int horizontal_pad)
{
	cv::Mat idx_resized;
	(void)G_param;
	// Note: If enabled, the input source buffer size(before crop)
	// should equal to the stream size. Or there will be miss match.
	// Please refer to the bodypix document if needed.
	cv::resize(input, idx_resized,
		cv::Size(roi_w, roi_h),
		0, 0, cv::INTER_NEAREST);
	// keep the bottom part.
	cv::copyMakeBorder(idx_resized, output,
		vertical_pad, 0, horizontal_pad, horizontal_pad,
		cv::BORDER_CONSTANT, 0);

	return;
}

static void cover_background(global_control_param_t *G_param,
	cv::Mat &input, cv::Mat &output)
{
	cv::Mat mask, mask_resized;
	cv::Mat mix;

	cv::threshold(input, mask, 0, 1, cv::THRESH_BINARY_INV);
	cv::multiply(idx_g, mask, mix, 1, CV_8UC1);
	if (G_param->pose_enable || G_param->part_enable) {
		// Add feature map back if needed.
		cv::add(mix, input, output);
	} else {
		output = mix;
	}

	return;
}

static void *run_bodypix_arm_post_process_thread(void *bodypix_thread_param)
{
	int rval = EA_SUCCESS, read_index = 0;
	bodypix_thread_param_t* param = (bodypix_thread_param_t *)bodypix_thread_param;
	global_control_param_t *G_param = (global_control_param_t *)param->G_param;
	bodypix_ctx_t *bodypix_ctx = (bodypix_ctx_t *)param->bodypix_ctx;

	// Bodipix post-proc calculation related
	int pose_num = 0;
	keypoint_score_t keypoint_score[MAX_POSE_NUM];
	bodypix_result_t bodypix_result_buffer;
	ea_display_obj_params_t *display_params;

	// Display related
	cv::Mat idx(bodypix_ctx->output_resize_h, bodypix_ctx->output_resize_w, CV_8UC1);
	cv::Mat idx_cropped, idx_pad, idx_bg;
	std::string text;
	cv::Point text_pos(G_param->overlay_x_offset, G_param->overlay_y_offset);
	int display_h = 0, display_w = 0;
	int border_crop = G_param->stride >> 1;
	int vertical_pad = 0, horizontal_pad = 0;
	int roi_h = 0, roi_w = 0, roi_enable = 0;

	// Time measurement
	unsigned long start_time = 0;
	unsigned long debug_time = 0;
	double sum_time = 0.0f;
	uint32_t loop_count = 1;

	do {
		RVAL_ASSERT(G_param->display != NULL);
		display_params = ea_display_obj_params(G_param->display);
		RVAL_ASSERT(display_params != NULL);
		display_h = (int)display_params->dis_win_h;
		display_w = (int)display_params->dis_win_w;
		RVAL_ASSERT(display_h >= G_param->roi_h && display_w >= G_param->roi_w);

		if (G_param->roi_h != 0 || G_param->roi_w != 0) {
			roi_enable = 1;
			roi_w = G_param->roi_w;
			roi_h = G_param->roi_h;
			if (G_param->roi_h > 0 && G_param->roi_w == 0) {
				roi_w = display_w;
			} else if (G_param->roi_w > 0 && G_param->roi_h == 0) {
				roi_h = display_h;
			} else {
				// do nothing.
			}
			vertical_pad = display_h - roi_h;
			horizontal_pad = (display_w - roi_w) >> 1;
		}

		do {
			sem_wait(&G_param->sem_read_num);
			start_time = ea_gettime_us();
			memset(keypoint_score, 0, sizeof(keypoint_score_t) * MAX_POSE_NUM);
			calc_bodypix_result_buffer_addr(&bodypix_result_buffer, G_param, read_index);
			RVAL_OK(run_bodypix_arm_post_process(bodypix_ctx, &bodypix_result_buffer,
				(void *)idx.data, &pose_num, keypoint_score));
			sem_post(&G_param->sem_write_num);
			TIME_MEASURE_START(bodypix_ctx->debug_en);
			if (G_param->pose_enable) {
				draw_pose(G_param, idx, pose_num, keypoint_score);
			}
			TIME_MEASURE_END("draw_pose.", bodypix_ctx->debug_en);
			// Crop segmentation map border if needed.
			TIME_MEASURE_START(bodypix_ctx->debug_en);
			idx_cropped = G_param->crop_enable ?
				cv::Mat(idx, cv::Rect(border_crop, border_crop,
				idx.cols - (border_crop << 1), idx.rows - (border_crop << 1)))
				: idx;
			TIME_MEASURE_END("crop.", bodypix_ctx->debug_en);
			TIME_MEASURE_START(bodypix_ctx->debug_en);
			// Pad feature map when roi is set.
			if (roi_enable) {
				roi_padding(G_param, idx_cropped, idx_pad, roi_w, roi_h,
					vertical_pad, horizontal_pad);
			} else {
				cv::resize(idx_cropped, idx_pad, cv::Size(display_w, display_h),
					0, 0, cv::INTER_NEAREST);
			}
			TIME_MEASURE_END("roi_padding || resize.", bodypix_ctx->debug_en);
			TIME_MEASURE_START(bodypix_ctx->debug_en);
			// Add background img to feature map if needed
			if (G_param->background_enable) {
				cover_background(G_param, idx_pad, idx_bg);
			}else {
				idx_bg = idx_pad;
			}
			TIME_MEASURE_END("cover_background.", bodypix_ctx->debug_en);

			draw_mat = idx_bg;
			// Add pose num to draw mat.
			if (G_param->pose_enable) {
				text = "Pose Num: ";
				cv::putText(draw_mat, text.append(std::to_string(pose_num).c_str()),
					text_pos, cv::FONT_HERSHEY_SIMPLEX, G_param->overlay_text_scale_ratio,
					BODYPIX_TEXT, DEFAULT_OVERLAY_TEXT_WIDTH);
			}
			if (G_param->debug_en >= TIME_LEVEL) {
				printf("Post process total time %f ms\n",
					(ea_gettime_us() - start_time) / 1000.0f);
			}
			sum_time += (ea_gettime_us() - start_time);
			++loop_count;
			if (loop_count == TIME_MEASURE_LOOPS) {
				printf("Post-process average time [per %d loops]: %f ms\n",
					TIME_MEASURE_LOOPS, sum_time / (1000 * TIME_MEASURE_LOOPS));
				sum_time = 0.0f;
				loop_count = 1;
			}
			RVAL_OK(ea_display_set_256_colors_image_with_cb(G_param->display,
				&draw_256_colors_image, G_param));
			ea_display_refresh(G_param->display,
				(void *)(uint64_t)G_param->cir_buffer.dsp_pts[read_index]);
			read_index = (read_index + 1) % G_param->circle_buf_num;
		} while (run_flag);
	} while (0);

	sem_post(&G_param->sem_write_num);
	run_flag = 0;
	printf("Post-process thread quit.\n");

	return NULL;
}

static void *run_network_thread(void *bodypix_thread_param)
{
	int rval = EA_SUCCESS, write_index = 0;
	ea_tensor_t *img_tensor = NULL;
	ea_img_resource_data_t data;
	bodypix_thread_param_t* param = (bodypix_thread_param_t *)bodypix_thread_param;
	global_control_param_t *G_param = (global_control_param_t *)param->G_param;
	bodypix_ctx_t *bodypix_ctx = (bodypix_ctx_t *)param->bodypix_ctx;

	// Time measurement
	unsigned long debug_time = 0;
	unsigned long start_time = 0;
	double sum_time = 0.0f;
	uint32_t loop_count = 1;

	do {
		do {
			RVAL_OK(ea_img_resource_hold_data(G_param->img_resource, &data));
			RVAL_ASSERT(data.tensor_group != NULL);
			RVAL_ASSERT(data.tensor_num >= 1);
			img_tensor = data.tensor_group[0];
			start_time = ea_gettime_us();
			TIME_MEASURE_START(bodypix_ctx->debug_en);
			RVAL_OK(ea_cvt_color_resize(img_tensor, bodypix_ctx->backbone_ctx.input_tensor,
				EA_COLOR_YUV2RGB_NV12, EA_VP));
			TIME_MEASURE_END("vproc convert image .", bodypix_ctx->debug_en);
			SAVE_TENSOR_IN_DEBUG_MODE("Bodypix_in.jpg",
				bodypix_ctx->backbone_ctx.input_tensor, bodypix_ctx->debug_en);
			RVAL_OK(run_bodypix_vp_forward(bodypix_ctx));
			if (bodypix_ctx->debug_en >= TIME_LEVEL) {
				printf("Network total time %f ms\n", (ea_gettime_us() - start_time) / 1000.0f);
			}
			sum_time += (ea_gettime_us() - start_time);
			++loop_count;
			if (loop_count == TIME_MEASURE_LOOPS) {
				printf("Network average time [per %d loops]: %f ms\n",
					TIME_MEASURE_LOOPS, sum_time / (1000 * TIME_MEASURE_LOOPS));
				sum_time = 0.0f;
				loop_count = 1;
			}
			sem_wait(&G_param->sem_write_num);
			RVAL_OK(write_circular_buffer(G_param, bodypix_ctx,
				write_index, data.dsp_pts));
			write_index = (write_index + 1) % G_param->circle_buf_num;
			sem_post(&G_param->sem_read_num);
			if (bodypix_ctx->debug_en == DEBUG_LEVEL) {
				run_flag = 0;
			}
			ea_img_resource_drop_data(G_param->img_resource, &data);
		} while (run_flag);
	} while (0);
	sem_post(&G_param->sem_read_num);
	run_flag = 0;
	printf("Network thread quit.\n");

	return NULL;
}

static int start_bodypix(global_control_param_t *G_param, bodypix_ctx_t *bodypix_ctx)
{
	int rval = EA_SUCCESS;
	pthread_t network_pthread_id = 0;
	pthread_t postproc_pthread_id = 0;
	bodypix_thread_param_t bodypix_thread_param;

	do {
		memset(&bodypix_thread_param, 0, sizeof(bodypix_thread_param_t));
		bodypix_thread_param.bodypix_ctx = bodypix_ctx;
		bodypix_thread_param.G_param = G_param;
		rval = pthread_create(&network_pthread_id, NULL,
			run_network_thread, (void *)&bodypix_thread_param);
		RVAL_ASSERT(rval == EA_SUCCESS);
		rval = pthread_create(&postproc_pthread_id, NULL,
			run_bodypix_arm_post_process_thread, (void *)&bodypix_thread_param);
		RVAL_ASSERT(rval == EA_SUCCESS);
	} while (0);

	if (network_pthread_id > 0) {
		pthread_join(network_pthread_id, NULL);
	}
	if (postproc_pthread_id > 0) {
		pthread_join(postproc_pthread_id, NULL);
	}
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

static int init_bodypix(global_control_param_t *G_param, bodypix_ctx_t *bodypix_ctx)
{
	int rval = EA_SUCCESS;

	do {
		bodypix_ctx->debug_en = G_param->debug_en;
		bodypix_ctx->pose_enable = !!G_param->pose_enable;
		bodypix_ctx->part_enable = !!G_param->part_enable;
		bodypix_ctx->stride = G_param->stride;
		bodypix_ctx->pose_max_num = G_param->pose_max_num;
		bodypix_ctx->refine_steps = G_param->refine_steps;
		bodypix_ctx->pose_score_threshold = G_param->pose_score_threshold;
		bodypix_ctx->seg_score_threshold = G_param->seg_score_threshold;
		bodypix_ctx->nms_radius = G_param->nms_radius;
		bodypix_ctx->backbone_ctx.net_name = G_param->net_pair[0].net_name;
		bodypix_ctx->backbone_ctx.input_tensor_name = G_param->net_pair[0].in_port[0].name;
		bodypix_ctx->backbone_ctx.person_seg_name = G_param->net_pair[0].out_port[0].name;;
		if (bodypix_ctx->part_enable) {
			bodypix_ctx->backbone_ctx.part_seg_name = G_param->net_pair[0].out_port[1].name;
			bodypix_ctx->segpost_ctx.net_name = G_param->net_pair[1].net_name;
			bodypix_ctx->segpost_ctx.input_tensor_name = G_param->net_pair[1].in_port[0].name;
			bodypix_ctx->segpost_ctx.argmax_name = G_param->net_pair[1].out_port[0].name;
		}
		if (bodypix_ctx->pose_enable) {
			bodypix_ctx->backbone_ctx.kp_heatmap_name = G_param->net_pair[0].out_port[2].name;
			bodypix_ctx->backbone_ctx.short_offset_name = G_param->net_pair[0].out_port[3].name;
			bodypix_ctx->backbone_ctx.mid_offset_fw_name = G_param->net_pair[0].out_port[4].name;
			bodypix_ctx->backbone_ctx.mid_offset_bw_name = G_param->net_pair[0].out_port[5].name;
		}
		RVAL_OK(bodypix_init(bodypix_ctx));
	} while (0);

	return rval;
}

static void deinit_bodypix(bodypix_ctx_t *bodypix_ctx)
{
	bodypix_deinit(bodypix_ctx);

	return;
}

static int env_init(global_control_param_t *G_param, bodypix_ctx_t *bodypix_ctx)
{
	int rval = EA_SUCCESS;
	int features = 0;
	int clut_color_num = 0;
	int display_id = 0;
	ea_display_rgba_t colors_table[MAX_BACKGROUND_CLUT_NUM];
	ea_display_type_t display_type = EA_DISPLAY_STREAM;

	do {
		sem_init(&G_param->sem_read_num, 0, 0);
		sem_init(&G_param->sem_write_num, 0, G_param->circle_buf_num - 1);
		features = EA_ENV_ENABLE_IAV
			| EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;
		if (G_param->draw_mode == DRAW_MODE_VOUT) {
			features |= EA_ENV_ENABLE_OSD_VOUT;
			display_type = EA_DISPLAY_VOUT;
			display_id = EA_DISPLAY_ANALOG_VOUT;
		} else if (G_param->draw_mode == DRAW_MODE_STREAM) {
			features |= EA_ENV_ENABLE_OSD_STREAM;
			display_type = EA_DISPLAY_STREAM;
			display_id = G_param->stream_id;
		} else {
			printf("Draw mode should be 0 (VOUT) | 1 (Stream)\n");
			rval = EA_FAIL;
			break;
		}
		RVAL_OK(ea_env_open(features));
		G_param->display = ea_display_new(display_type,
			display_id, EA_DISPLAY_256_COLORS, NULL);
		RVAL_ASSERT(G_param->display != NULL);
		if (G_param->background_enable) {
			clut_color_num = MAX_BACKGROUND_CLUT_NUM;
		} else {
			clut_color_num = BODYPIX_CLUT_NUM;
		}
		RVAL_OK(init_color_table(G_param, colors_table, clut_color_num, G_param->mask_transparency));
		RVAL_OK(ea_display_set_256_colors_table(G_param->display, colors_table, clut_color_num));
		RVAL_OK(init_bodypix(G_param, bodypix_ctx));
		RVAL_OK(alloc_circular_buffer_memory(G_param, bodypix_ctx));
		G_param->img_resource = ea_img_resource_new(EA_CANVAS,
			(void *)(unsigned long)G_param->canvas_id);
		RVAL_ASSERT(G_param->img_resource != NULL);
	} while(0);

	return rval;
}

static void env_deinit(global_control_param_t *G_param, bodypix_ctx_t *bodypix_ctx)
{
	sem_destroy(&G_param->sem_read_num);
	sem_destroy(&G_param->sem_write_num);
	ea_display_free(G_param->display);
	G_param->display = NULL;
	ea_img_resource_free(G_param->img_resource);
	G_param->img_resource = NULL;
	deinit_bodypix(bodypix_ctx);
	free_circular_buffer_memory(G_param);
	ea_env_close();
	return;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;
	global_control_param_t G_param;
	bodypix_ctx_t bodypix_ctx;

	signal(SIGINT, sigstop);
	signal(SIGQUIT, sigstop);
	signal(SIGTERM, sigstop);

	do {
		memset(&G_param, 0, sizeof(global_control_param_t));
		memset(&bodypix_ctx, 0, sizeof(bodypix_ctx_t));
		if (argc < 2) {
			usage();
			rval = EA_FAIL;
			break;
		}
		RVAL_OK(init_param(&G_param, argc, argv));
		RVAL_OK(env_init(&G_param, &bodypix_ctx));
		RVAL_OK(start_bodypix(&G_param, &bodypix_ctx));
	} while (0);
	env_deinit(&G_param, &bodypix_ctx);
	printf("All Quit.\n");

	return rval;
}

