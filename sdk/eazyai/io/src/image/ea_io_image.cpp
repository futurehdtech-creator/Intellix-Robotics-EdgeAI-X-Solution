/*******************************************************************************
 * ea_io_image.cpp
 *
 * History:
 *  2023/11/02  - [Junshuai ZHU] created
 *  2024/07/03  - [Yang Cao] modified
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
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <stdarg.h>
#include <termios.h>
#include <fcntl.h>
#include <iav_ioctl.h>
#include <amba_defines.h>
#include <opencv2/opencv.hpp>
#include <pthread.h>
#include <math.h>
#include <dirent.h>
#include <vector>
#include <algorithm>

#include "eazyai.h"
#include "ea_io_image.h"

#define PTS_CLK			(90000U)
#define EA_IO_MAX_CLUT_NUM (256)

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

struct ea_io_efm_s {
	int run_flag;
	int efm_update;
	uint8_t run_mode; // 0: image, 1: video clip
	pthread_mutex_t efm_mutex;
	pthread_t efm_thread;
	ea_tensor_t *efm_image;
	ea_tensor_t **efm_clip;
	uint32_t clip_frame_max_num;
	uint32_t clip_frame_num;
	ea_display_t *display;
	uint64_t mono_pts;
	int update_interval;
	uint8_t hold_frame;
	ea_device_t device;
};

struct ea_io_canvas_s {
	ea_img_resource_t *img_resource;
	ea_img_resource_data_t *data;
};

static ea_osd_color_rgba_t ea_io_16_rgb_colors[] = {
	{000, 255, 255, 255},	/*!< Aqua, rgb(0,255,255). */
	{000, 000, 000, 255},	/*!< Black, rgb(0,0,0). */
	{000, 000, 255, 255},	/*!< Blue, rgb(0,0,255). */
	{255, 000, 255, 255},	/*!< Fuchsia, rgb(255,0,255). */
	{128, 128, 128, 255},	/*!< Gray, rgb(128,128,128). */
	{000, 128, 000, 255},	/*!< Green, rgb(0,128,0). */
	{000, 255, 000, 255},	/*!< Lime, rgb(0,255,0). */
	{128, 000, 000, 255},	/*!< Maroon, rgb(128,0,0). */
	{000, 000, 128, 255},	/*!< Navy, rgb(0,0,128). */
	{128, 128, 000, 255},	/*!< Olive, rgb(128,128,0). */
	{128, 000, 128, 255},	/*!< Purple, rgb(128,0,128). */
	{255, 000, 000, 255},	/*!< Red, rgb(255,0,0). */
	{192, 192, 192, 255},	/*!< Silver, rgb(192,192,192). */
	{000, 128, 128, 255},	/*!< Teal, rgb(0,128,128). */
	{255, 255, 255, 255},	/*!< White, rgb(255,255,255). */
	{255, 255, 000, 255},	/*!< Yellow, rgb(255,255,0). */
};

static char getch() {
	char buf = 0;
	struct termios old;

	memset(&old, 0, sizeof(struct termios));
	if (tcgetattr(0, &old) < 0) {
		perror("tcsetattr()");
	}
	old.c_lflag &= ~ICANON;
	old.c_lflag &= ~ECHO;
	old.c_cc[VMIN] = 1;
	old.c_cc[VTIME] = 0;
	if (tcsetattr(0, TCSANOW, &old) < 0) {
		perror("tcsetattr ICANON");
	}
	if (read(STDIN_FILENO, &buf, 1) < 0) {
		if (errno == EAGAIN) {
			// Do nothing for Non-blocking read
		} else {
			perror("read from stdin");
		}
	}

	old.c_lflag |= ICANON;
	old.c_lflag |= ECHO;
	if (tcsetattr(0, TCSADRAIN, &old) < 0) {
		perror("tcsetattr ~ICANON");
	}

	return buf;
}

ea_io_func_char_t ea_io_get_char_from_terminal(char *out)
{
	char c = 0;
	ea_io_func_char_e char_type = EA_IO_EOS;
	int debug = 0;

	c = getch();
	if (debug) {
		printf("Get char %d\n", c);
	}
	if (c == 27) {
	  c = getch();
	  if (debug) {
		  printf("1-block %d\n", c);
	  }

	  if (c == 79) {
			c = getch();
			if (debug) {
				printf("F1 ~ F4 %d\n", c);
			}
			if (c == 80) { // F1 for 27, 79, 80
				char_type = EA_IO_F1;
			} else if (c == 81) { // F2
				char_type = EA_IO_F2;
			} else if (c == 82) { //F3
				char_type = EA_IO_F3;
			} else if (c == 83) { //F4
				char_type = EA_IO_F4;
			}
	  } else if (c == 91) {
			c = getch();
			if (debug) {
				 printf("2-block %d\n", c);
			}
			if (c == 49) {
				c = getch();
				if (debug) {
					printf("F5 ~ F8 %d\n", c);
				}
				if (c == 53) {
					char_type = EA_IO_F5;
				} else if (c == 55) {
					char_type = EA_IO_F6;
				} else if (c == 56) {
					char_type = EA_IO_F7;
				}	else if (c == 57) {
					char_type = EA_IO_F8;
				}
				c = getch();
			} else if (c == 50) {
				c = getch();
				if (debug) {
					printf("F9 ~ F12 %d\n", c);
				}
				if (c == 48) { // F9: 27, 91, 50, 48, 126
					char_type = EA_IO_F9;
				} else if (c == 49) { // F10: 27, 91, 50, 49, 126
					char_type = EA_IO_F10;
				} else if (c == 51) { // F11: 27, 91, 50, 51, 126
					char_type = EA_IO_F11;
				} else if (c == 52) { // F12: 27, 91, 50, 52, 126
					char_type = EA_IO_F12;
				}
				c = getch(); // get rid of 126 in the end
			}
		}
		*out = 0;
	} else if (c == '\n') {
		char_type = EA_IO_ENTER;
		*out = c;
	} else if (c == 8 || c == 127) { // 8 for backsapce for termimal and 127 for lychee
		char_type = EA_IO_BACKSPACE;
		*out = 0;
	} else if (c == 0) {
		char_type = EA_IO_EOS;
		*out = 0;
	} else if (isprint(c)) {
		char_type = EA_IO_READABLE_CHAR;
		*out = c;
	} else {
		char_type = EA_IO_UNKNOWN_CHAR;
		*out = c;
	}

	return char_type;
}

ea_io_func_char_t ea_io_get_char_from_terminal_non_block(char *out)
{
	char c = 0;
	ea_io_func_char_e char_type = EA_IO_EOS;
	int rval = 0, orig_mode= 0;

	do {
		rval = fcntl(STDIN_FILENO, F_GETFL, 0);
		if (rval < 0) {
			EA_LOG_ERROR("Get fd flag error.\n");
			break;
		} else {
			orig_mode = rval;
			rval |= O_NONBLOCK;
		}
		rval = fcntl(STDIN_FILENO, F_SETFL, rval);
		if (rval < 0) {
			EA_LOG_ERROR("Set new fd flag error.\n");
			break;
		}
		char_type = ea_io_get_char_from_terminal(&c);
		*out = c;
		rval = fcntl(STDIN_FILENO, F_SETFL, orig_mode);
		if (rval < 0) {
			EA_LOG_ERROR("Set orig fd flag error.\n");
			break;
		}
	} while (0);

	return char_type;
}

ea_io_func_char_t ea_io_get_utf8_4_from_terminal(ea_io_utf8_params_t *param)
{
	char c = 0;
	int i = 0;
	ea_io_func_char_e char_type = EA_IO_EOS;

	memset(param, 0 , sizeof(ea_io_utf8_params_t));
	char_type = ea_io_get_char_from_terminal(&c);
	if ((char_type == EA_IO_UNKNOWN_CHAR) && (c & 0xC0)){
		char_type = EA_IO_READABLE_CHAR;
		for (i = 7; i > 3; --i) {
			if ((c & (1 << i)) != 0) {
				++param->out_len;
			} else {
				break;
			}
		}
		param->out[0] = c;
		for (i = 1; (i < param->out_len) && (i < EA_IO_UTF8_MAX_LEN); ++i) {
			ea_io_get_char_from_terminal(&c);
			if ((c & 0x80) != 0x80) {
				char_type = EA_IO_UNKNOWN_CHAR;
				param->out_len = i;
				break;
			} else {
				param->out[i] = c;
			}
		}
	} else {
		param->out[0] = c;
		param->out_len = 1;
	}
	param->char_type = char_type;

	return char_type;
}

ea_tensor_t *ea_io_get_tensor_from_image(const char *path)
{
	// return a BGR image.
	return ea_tensor_new_from_image(path);
}

void ea_io_release_tensor_from_image(ea_tensor_t *src)
{
	ea_tensor_free(src);
}


void ea_io_canvas_deinit(ea_io_canvas_t *canvas)
{
	if (canvas != NULL) {
		if (canvas->img_resource != NULL) {
			ea_img_resource_free(canvas->img_resource);
			canvas->img_resource = NULL;
		}
		if (canvas->data != NULL) {
			free(canvas->data);
			canvas->data = NULL;
		}
		free(canvas);
	}

	return;
}

ea_io_canvas_t *ea_io_canvas_init(unsigned long canvas_id)
{
	int rval = EA_SUCCESS;
	ea_io_canvas_t *canvas = NULL;

	do {
		canvas = (ea_io_canvas_t*)malloc(sizeof(ea_io_canvas_t));
		EA_R_ASSERT(canvas != NULL);
		canvas->data = (ea_img_resource_data_t*)malloc(sizeof(ea_img_resource_data_t));
		EA_R_ASSERT(canvas->data != NULL);
		canvas->img_resource = ea_img_resource_new(EA_CANVAS, (void*)canvas_id);
		if (canvas->img_resource == NULL) {
			EA_LOG_ERROR("init canvas failed for id [%ld].\n", canvas_id);
			rval = EA_FAIL;
			break;
		}
	} while(0);

	if (rval < 0) {
		ea_io_canvas_deinit(canvas);
		canvas = NULL;
	}
	return canvas;
}

ea_tensor_t *ea_io_get_tensor_from_canvas(ea_io_canvas_t *canvas)
{
	int rval = EA_SUCCESS;
	ea_tensor_t *src = NULL;

	do {
		EA_R_OK(ea_img_resource_hold_data(canvas->img_resource, canvas->data));
		EA_R_ASSERT(canvas->data->tensor_group != NULL);
		EA_R_ASSERT(canvas->data->tensor_num >= 1);
		src = canvas->data->tensor_group[0];
	} while (0);

	if (rval < 0) {
		ea_img_resource_drop_data(canvas->img_resource, canvas->data);
		src = NULL;
	}

	return src;
}

int ea_io_release_tensor_from_canvas(ea_io_canvas_t *canvas)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_OK(ea_img_resource_drop_data(canvas->img_resource, canvas->data));
	} while (0);

	return rval;
}

static int crop_resize_nv12(ea_tensor_t *src, ea_tensor_t *dst, ea_roi_t *roi,
	ea_io_image_preprocess_t *params)
{
	int rval =  EA_SUCCESS;
	const size_t *src_shape = NULL;
	ea_tensor_t *src_y = NULL;
	uint8_t src_y_allocated = 0;
	ea_tensor_t *src_uv = NULL;
	uint8_t src_uv_allocated = 0;
	const size_t *dst_shape = NULL;
	ea_tensor_t *dst_y = NULL;
	uint8_t dst_y_allocated = 0;
	ea_tensor_t *dst_uv = NULL;
	uint8_t dst_uv_allocated = 0;
	ea_roi_t local_roi = {0, 0, 0, 0};
	ea_roi_t src_roi = {0, 0, 0, 0};
	ea_roi_t dst_roi = {0, 0, 0, 0};

	do {
		if (roi != NULL) {
			memcpy(&local_roi, roi, sizeof(ea_roi_t));
		} else {
			local_roi.x = 0;
			local_roi.y = 0;
			local_roi.w = ea_tensor_shape(src)[EA_W];
			local_roi.h = ea_tensor_shape(src)[EA_H];
		}
		src_shape = ea_tensor_shape(src);
		dst_shape = ea_tensor_shape(dst);
		if (ea_tensor_related(src) == NULL && ea_tensor_related(dst) == NULL) {
			EA_R_OK(ea_crop_resize(&src, 1, &dst, 1, &local_roi, params->src_color, params->device));
			break;
		} else if (ea_tensor_related(src) == NULL && ea_tensor_related(dst) != NULL) {
			src_roi.x = 0;
			src_roi.y = 0;
			src_roi.w = src_shape[EA_W];
			EA_R_ASSERT((src_shape[EA_H] % 3) == 0);
			src_roi.h = src_shape[EA_H] / 3 << 1;
			src_y = ea_tensor_new_from_other_roi(src, 0, 0, &src_roi);
			EA_R_ASSERT(src_y != NULL);
			src_y_allocated = 1;

			src_roi.y = src_shape[EA_H] / 3 << 1;
			src_roi.h = src_shape[EA_H] / 3;
			src_uv = ea_tensor_new_from_other_roi(src, 0, 0, &src_roi);
			EA_R_ASSERT(src_uv != NULL);
			src_uv_allocated = 1;

			dst_y = dst;
			dst_uv = ea_tensor_related(dst);
		} else if (ea_tensor_related(src) != NULL && ea_tensor_related(dst) == NULL) {
			src_y = src;
			src_uv = ea_tensor_related(src);
			dst_roi.x = 0;
			dst_roi.y = 0;
			dst_roi.w = dst_shape[EA_W];
			EA_R_ASSERT((dst_shape[EA_H] % 3) == 0);
			dst_roi.h = dst_shape[EA_H] / 3 << 1;

			dst_y = ea_tensor_new_from_other_roi(dst, 0, 0, &dst_roi);
			EA_R_ASSERT(dst_y != NULL);
			dst_y_allocated = 1;

			dst_roi.y = dst_shape[EA_H] / 3 << 1;
			dst_roi.h = dst_shape[EA_H] / 3;
			dst_uv = ea_tensor_new_from_other_roi(dst, 0, 0, &dst_roi);
			EA_R_ASSERT(dst_uv != NULL);
			dst_uv_allocated = 1;
		} else if (ea_tensor_related(src) != NULL && ea_tensor_related(dst) != NULL) {
			src_y = src;
			src_uv = ea_tensor_related(src);
			dst_y = dst;
			dst_uv = ea_tensor_related(dst);
		} else {
			// Do nothing
		}
		EA_R_OK(ea_crop_resize(&src_y, 1, &dst_y, 1, &local_roi,
					EA_TENSOR_COLOR_MODE_GRAY, params->device));
		local_roi.x = local_roi.x >> 1;
		local_roi.y = local_roi.y >> 1;
		local_roi.h = local_roi.h >> 1;
		local_roi.w = local_roi.w >> 1;
		EA_R_OK(ea_crop_resize(&src_uv, 1, &dst_uv, 1, &local_roi,
					EA_TENSOR_COLOR_MODE_ITL, params->device));
	} while (0);

	if (src_y_allocated) {
		ea_tensor_free(src_y);
		src_y = NULL;
	}
	if (src_uv_allocated) {
		ea_tensor_free(src_uv);
		src_uv = NULL;
	}
	if (dst_y_allocated) {
		ea_tensor_free(dst_y);
		dst_y = NULL;
	}
	if (dst_uv_allocated) {
		ea_tensor_free(dst_uv);
		dst_uv = NULL;
	}
	return rval;
}

int ea_io_image_preprocess(ea_tensor_t *src, ea_tensor_t *dst,
	ea_io_image_preprocess_t *params)
{
	int rval = EA_SUCCESS;
	ea_roi_t roi = {0, 0, 0, 0};
	size_t y_h = 0;
	const size_t *src_shape = NULL;
	ea_tensor_t *mid_tensor = NULL;
	ea_tensor_t *mid_tensor_related = NULL;
	uint8_t mid_tensor_allocated = 0;
	size_t mid_shape[EA_DIM] = {0};
	int min_length = 0, x_offset = 0, y_offset = 0;
	uint8_t need_crop_before_resize = 0;

	do {
		EA_R_ASSERT(src != NULL);
		EA_R_ASSERT(dst != NULL);
		EA_R_ASSERT(params != NULL);
		src_shape = ea_tensor_shape(src);

		// Calculate ROI
		if (params->crop_to_square && params->src_color == EA_TENSOR_COLOR_MODE_YUV_NV12 &&
				ea_tensor_related(src) == NULL) {
			EA_R_ASSERT(src_shape[EA_H] % 3 == 0);
			y_h = src_shape[EA_H] / 3 << 1;
			min_length = src_shape[EA_W] > y_h ? y_h : src_shape[EA_W];
			x_offset = (src_shape[EA_W] - min_length) >> 1;
			y_offset = (y_h - min_length) >> 1;
			roi.x = x_offset;
			roi.y = y_offset;
			roi.h = min_length;
			roi.w = min_length;
			need_crop_before_resize = 1;
		} else if (params->crop_to_square) {
			min_length = src_shape[EA_W] > src_shape[EA_H] ? src_shape[EA_H] : src_shape[EA_W];
			x_offset = (src_shape[EA_W] - min_length) >> 1;
			y_offset = (src_shape[EA_H] - min_length) >> 1;
			roi.x = x_offset;
			roi.y = y_offset;
			roi.h = min_length;
			roi.w = min_length;
			need_crop_before_resize = 1;
		} else {
			roi.x = 0;
			roi.y = 0;
			roi.w = ea_tensor_shape(src)[EA_W];
			roi.h = ea_tensor_shape(src)[EA_H];
		}

		// For conversion to NV12, the src tensor should adapt it's height and width to even.
		// Currently crop to 2-align. If h * 3 /2 is odd, floor resize.
		if ((params->src_color != EA_TENSOR_COLOR_MODE_YUV_NV12 &&
				params->dst_color == EA_TENSOR_COLOR_MODE_YUV_NV12) &&
				(roi.w % 2 != 0 || roi.h % 2 != 0)) {
			roi.w = roi.w >> 1 << 1;
			roi.h = roi.h >> 1 << 1;
			min_length = min_length >> 1 << 1;
			need_crop_before_resize = 1;
		}
		EA_LOG_DEBUG("ROI: x %d, y %d, w %d, h %d\n", roi.x, roi.y, roi.w, roi.h);
		if (params->src_color == params->dst_color) {
			if (params->src_color == EA_TENSOR_COLOR_MODE_YUV_NV12) {
				EA_R_OK(crop_resize_nv12(src, dst, &roi, params));
			} else {
				EA_R_OK(ea_crop_resize(&src, 1, &dst, 1, &roi, params->src_color, params->device));
			}
		} else {
			if (need_crop_before_resize) {
				mid_shape[EA_N] = src_shape[EA_N];
				mid_shape[EA_C] = src_shape[EA_C];
				mid_shape[EA_W] = roi.w;
				mid_shape[EA_H] = roi.h;
				EA_LOG_DEBUG("mid_shape n %ld, c %ld, h %ld, w %ld\n", mid_shape[EA_N], mid_shape[EA_C],
					mid_shape[EA_H], mid_shape[EA_W]);

				mid_tensor = ea_tensor_new(EA_U8, mid_shape, 0);
				EA_R_ASSERT(mid_tensor != NULL);
				if (params->src_color == EA_TENSOR_COLOR_MODE_YUV_NV12) {
					mid_shape[EA_C] = 1;
					mid_shape[EA_H] = (roi.h >> 1) >> 1 << 1;
					mid_tensor_related = ea_tensor_new(EA_U8, mid_shape, 0);
					EA_R_ASSERT(mid_tensor_related != NULL);
					EA_R_OK(ea_tensor_set_related(mid_tensor, mid_tensor_related));
				}
				mid_tensor_allocated = 1;
				if (params->src_color == EA_TENSOR_COLOR_MODE_YUV_NV12) {
					EA_R_OK(crop_resize_nv12(src, mid_tensor, &roi, params));
				} else {
					EA_R_OK(ea_crop_resize(&src, 1, &mid_tensor, 1, &roi, params->src_color, params->device));
				}
			} else {
				mid_tensor = src;
			}

			switch (params->src_color) {
			case EA_TENSOR_COLOR_MODE_RGB:
				switch (params->dst_color) {
					case EA_TENSOR_COLOR_MODE_BGR:
						EA_R_OK(ea_cvt_color_resize(mid_tensor, dst, EA_COLOR_RGB2BGR, params->device));
						break;
					case EA_TENSOR_COLOR_MODE_GRAY:
						EA_R_OK(ea_cvt_color_resize(mid_tensor, dst, EA_COLOR_RGB2GRAY, params->device));
						break;
					case EA_TENSOR_COLOR_MODE_YUV_NV12:
						EA_R_OK(ea_cvt_color_resize(mid_tensor, dst, EA_COLOR_RGB2YUV_NV12, params->device));
						break;
					default:
						EA_LOG_ERROR("Unsupported dst color [%d] while src color is [%d].\n", params->dst_color, params->src_color);
						rval = EA_FAIL;
						break;
				}
				break;
			case EA_TENSOR_COLOR_MODE_BGR:
				switch (params->dst_color) {
					case EA_TENSOR_COLOR_MODE_RGB:
						EA_R_OK(ea_cvt_color_resize(mid_tensor, dst, EA_COLOR_BGR2RGB, params->device));
						break;
					case EA_TENSOR_COLOR_MODE_GRAY:
						EA_R_OK(ea_cvt_color_resize(mid_tensor, dst, EA_COLOR_BGR2GRAY, params->device));
						break;
					case EA_TENSOR_COLOR_MODE_YUV_NV12:
						EA_R_OK(ea_cvt_color_resize(mid_tensor, dst, EA_COLOR_BGR2YUV_NV12, params->device));
						break;
					default:
						EA_LOG_ERROR("Unsupported dst color [%d] while src color is [%d].\n", params->dst_color, params->src_color);
						rval = EA_FAIL;
						break;
				}
				break;
			case EA_TENSOR_COLOR_MODE_YUV_NV12:
				switch (params->dst_color) {
					case EA_TENSOR_COLOR_MODE_RGB:
						EA_R_OK(ea_cvt_color_resize(mid_tensor, dst, EA_COLOR_YUV2RGB_NV12, params->device));
						break;
					case EA_TENSOR_COLOR_MODE_BGR:
						EA_R_OK(ea_cvt_color_resize(mid_tensor, dst, EA_COLOR_YUV2BGR_NV12, params->device));
						break;
					default:
						EA_LOG_ERROR("Unsupported dst color [%d] while src color is [%d].\n", params->dst_color, params->src_color);
						rval = EA_FAIL;
						break;
				}
				break;
			default:
				EA_LOG_ERROR("Unsupported src color %d.\n", params->src_color);
				rval = EA_FAIL;
				break;
			}
		}
	} while (0);

	if (mid_tensor_allocated) {
		ea_tensor_free(mid_tensor);
		mid_tensor = NULL;
		ea_tensor_free(mid_tensor_related);
		mid_tensor_related = NULL;
	}

	return rval;
}

int ea_io_get_txt_from_terminal(char* txt_buf, uint32_t buf_len)
{
	int rval = EA_SUCCESS;
	char *txt = NULL;

	do {
		printf("Please type-in:\n");
		int n = scanf("%ms", &txt);
		if (n == 1) {
			strncpy(txt_buf, txt, buf_len - 1);
			txt_buf[buf_len - 1] = '\0';
			free(txt);
		} else {
			EA_LOG_ERROR("Get input string failed.\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

static int tensor2mat_bgr2bgr(ea_tensor_t *tensor, cv::Mat &bgr, int opencv_datatype)
{
	int rval = EA_SUCCESS;
	void *c1_data = ea_tensor_data_for_read(tensor, EA_CPU);
	void *c2_data = (uint8_t *)ea_tensor_data_for_read(tensor, EA_CPU) + ea_tensor_shape(tensor)[2] * ea_tensor_pitch(tensor);
	void *c3_data = (uint8_t *)ea_tensor_data_for_read(tensor, EA_CPU) + ea_tensor_shape(tensor)[2] * ea_tensor_pitch(tensor) * 2;
	cv::Mat c1(ea_tensor_shape(tensor)[2], ea_tensor_shape(tensor)[3], opencv_datatype, c1_data, ea_tensor_pitch(tensor));
	cv::Mat c2(ea_tensor_shape(tensor)[2], ea_tensor_shape(tensor)[3], opencv_datatype, c2_data, ea_tensor_pitch(tensor));
	cv::Mat c3(ea_tensor_shape(tensor)[2], ea_tensor_shape(tensor)[3], opencv_datatype, c3_data, ea_tensor_pitch(tensor));
	std::vector<cv::Mat> channels;

	do {
		if (ea_tensor_shape(tensor)[1] == 1) {
			channels.push_back(c1);
		}
		else if (ea_tensor_shape(tensor)[1] == 3)
		{
			channels.push_back(c1);
			channels.push_back(c2);
			channels.push_back(c3);
		}
		else {
			EA_LOG_ERROR("channel number %lu is not 1 or 3 for saving to jpeg\n", ea_tensor_shape(tensor)[1]);
			rval = EA_FAIL;
			break;
		}

		cv::merge(channels, bgr);
	} while (0);

	return rval;
}

static int tensor2mat_yuv2bgr_nv12(ea_tensor_t *tensor, cv::Mat &bgr, int opencv_datatype)
{
	int rval = EA_SUCCESS;
	cv::Mat nv12(ea_tensor_shape(tensor)[2] +
		(ea_tensor_related(tensor) == NULL ? 0 : ea_tensor_shape(ea_tensor_related(tensor))[2]),
		ea_tensor_shape(tensor)[3], opencv_datatype);
	uint8_t *p_src = NULL;
	uint8_t *p_dst = NULL;
	size_t h;

	do {
		EA_R_ASSERT(ea_tensor_shape(tensor)[1] == 1);

		p_src = (uint8_t *)ea_tensor_data_for_read(tensor, EA_CPU);
		p_dst = nv12.data;
		for (h = 0; h < ea_tensor_shape(tensor)[2]; h++) {
			memcpy(p_dst, p_src, ea_tensor_shape(tensor)[3]);
			p_src += ea_tensor_pitch(tensor);
			p_dst += ea_tensor_shape(tensor)[3];
		}

		if (ea_tensor_related(tensor)) {
			p_src = (uint8_t *)ea_tensor_data_for_read(ea_tensor_related(tensor), EA_CPU);
			for (h = 0; h < ea_tensor_shape(ea_tensor_related(tensor))[2]; h++) {
				memcpy(p_dst, p_src, ea_tensor_shape(ea_tensor_related(tensor))[3]);
				p_src += ea_tensor_pitch(ea_tensor_related(tensor));
				p_dst += ea_tensor_shape(ea_tensor_related(tensor))[3];
			}
		}

		#if CV_VERSION_MAJOR < 4
			cv::cvtColor(nv12, bgr, CV_YUV2BGR_NV12);
		#else
			cv::cvtColor(nv12, bgr, cv::COLOR_YUV2BGR_NV12);
		#endif
	} while (0);

	return rval;
}

static int tensor2mat_rgb2bgr(ea_tensor_t *tensor, cv::Mat &bgr, int opencv_datatype)
{
	int rval = EA_SUCCESS;
	void *c1_data = ea_tensor_data_for_read(tensor, EA_CPU);
	void *c2_data = (uint8_t *)ea_tensor_data_for_read(tensor, EA_CPU) + ea_tensor_shape(tensor)[2] * ea_tensor_pitch(tensor);
	void *c3_data = (uint8_t *)ea_tensor_data_for_read(tensor, EA_CPU) + ea_tensor_shape(tensor)[2] * ea_tensor_pitch(tensor) * 2;
	cv::Mat c1(ea_tensor_shape(tensor)[2], ea_tensor_shape(tensor)[3], opencv_datatype, c1_data, ea_tensor_pitch(tensor));
	cv::Mat c2(ea_tensor_shape(tensor)[2], ea_tensor_shape(tensor)[3], opencv_datatype, c2_data, ea_tensor_pitch(tensor));
	cv::Mat c3(ea_tensor_shape(tensor)[2], ea_tensor_shape(tensor)[3], opencv_datatype, c3_data, ea_tensor_pitch(tensor));
	std::vector<cv::Mat> channels;

	do {
		if (ea_tensor_shape(tensor)[1] == 1) {
			channels.push_back(c1);
		}
		else if (ea_tensor_shape(tensor)[1] == 3)
		{
			channels.push_back(c1);
			channels.push_back(c2);
			channels.push_back(c3);
		}
		else {
			EA_LOG_ERROR("channel number is not 1 or 3 for saving to jpeg\n");
			rval = EA_FAIL;
			break;
		}

		std::swap(channels[0], channels[2]);
		cv::merge(channels, bgr);
	} while (0);

	return rval;
}

// Tensor's life cycle should fully cover matrix's. When tensor is destroyed, matrix is no longer avaliable.
static int tensor2mat(ea_tensor_t *tensor, cv::Mat &matrix, ea_tensor_color_mode_t color)
{
	int rval = EA_SUCCESS;
	int opencv_datatype = 0;
	ea_data_type_t dtype = EA_DTYPE_MAX;
	const size_t *shape = NULL;

	do {
		dtype = ea_tensor_dtype(tensor);
		shape = ea_tensor_shape(tensor);
		if (dtype == EA_U8) {
			opencv_datatype = CV_8UC1;
		} else if (dtype == EA_F16) {
			opencv_datatype = CV_16FC1;
		} else if (dtype == EA_F32) {
			opencv_datatype = CV_32FC1;
		} else {
			EA_LOG_ERROR("Unsupport data type %d\n", dtype);
			rval = EA_FAIL;
			break;
		}
		if (color == EA_TENSOR_COLOR_MODE_RGB) {
			EA_R_OK(tensor2mat_rgb2bgr(tensor,  matrix, opencv_datatype));
		} else if (color == EA_TENSOR_COLOR_MODE_BGR) {
			EA_R_OK(tensor2mat_bgr2bgr(tensor,  matrix, opencv_datatype));
		} else if (color == EA_TENSOR_COLOR_MODE_YUV_NV12) {
			EA_R_OK(tensor2mat_yuv2bgr_nv12(tensor,  matrix, opencv_datatype));
		} else if (color == EA_TENSOR_COLOR_MODE_GRAY) {
			cv::Mat tensor_mat(shape[EA_H], shape[EA_W],
				opencv_datatype, ea_tensor_data_for_read(tensor, EA_CPU),
				ea_tensor_pitch(tensor));
			matrix = tensor_mat;
		} else {
			EA_LOG_ERROR("Unsupport color type %d\n", color);
			rval = EA_FAIL;
			break;
		}
	} while (0);
	return rval;
}

int ea_io_draw_box_opencv(ea_tensor_t *image, uint32_t box_num, ea_io_bbox_t *bbox,
	ea_io_draw_param_t *param)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	cv::Mat image_mat;
	int color_num = 0;
	int idx = 0;
	cv::Scalar color;

	do {
		EA_R_ASSERT(bbox != NULL);
		EA_R_ASSERT(image != NULL);
		EA_R_ASSERT(param != NULL);
		EA_R_OK(tensor2mat(image, image_mat, param->img_color_type));
		if (image_mat.channels() == 1) {
			color = cv::Scalar(param->line_color);
		} else if (image_mat.channels() == 3) {
			color_num = sizeof(ea_io_16_rgb_colors) / sizeof(ea_osd_color_rgba_t);
			idx = param->line_color % color_num;
			color = cv::Scalar(ea_io_16_rgb_colors[idx].b, ea_io_16_rgb_colors[idx].g, ea_io_16_rgb_colors[idx].r);
		} else {
			EA_LOG_ERROR("Unsupport chan num %d\n", image_mat.channels());
			rval = EA_FAIL;
			break;
		}
		for (i = 0; i < box_num; ++i) {
			cv::Rect rec = cv::Rect(bbox[i].xmin, bbox[i].ymin, bbox[i].xmax - bbox[i].xmin, bbox[i].ymax - bbox[i].ymin);
			cv::rectangle(image_mat, rec, color, param->thickness, cv::LINE_4, 0);
		}
		if (param->save_path != NULL) {
			cv::imwrite(param->save_path, image_mat);
		}
	} while (0);

	return rval;
}

int ea_io_send_mask_via_image(ea_tensor_t *image, const char *path,
	ea_io_show_mask_params_t *param)
{
	int rval = EA_SUCCESS;
	int r = 0, c = 0, idx = 0;
	cv::Mat src_img;
	cv::Mat mask_img;
	cv::Mat mask_img_u8;
	cv::Mat mask_img_binary;
	cv::Mat img_256_colors_c3(ea_tensor_shape(image)[EA_H], ea_tensor_shape(image)[EA_W], CV_8UC3);
	cv::Mat add_weighted_src1(1, 1, CV_8UC3);
	cv::Mat add_weighted_src2(1, 1, CV_8UC3);
	cv::Mat add_weighted_dst(1, 1, CV_8UC3);
	cv::Mat mask_img_rsz;
	int color_num = 0;
	float alpha = 0.0f;
	ea_tensor_t *mask = NULL;
	ea_data_type_t dtype = EA_DTYPE_MAX;

	do {
		EA_R_ASSERT(image != NULL);
		EA_R_ASSERT(path != NULL);
		EA_R_ASSERT(param != NULL);
		EA_R_ASSERT(param->mask != NULL);
		mask = param->mask;
		EA_R_ASSERT(ea_tensor_shape(mask)[EA_C] == 1);

		dtype = ea_tensor_dtype(mask);
		if (dtype == EA_U8) {
			cv::Mat mask_tensor(ea_tensor_shape(mask)[EA_H], ea_tensor_shape(mask)[EA_W],
				CV_8UC1, ea_tensor_data(mask), ea_tensor_pitch(mask));
			mask_img = mask_tensor;
		} else if (dtype == EA_F16) {
			cv::Mat mask_tensor(ea_tensor_shape(mask)[EA_H], ea_tensor_shape(mask)[EA_W],
				CV_16FC1, ea_tensor_data(mask), ea_tensor_pitch(mask));
			mask_img = mask_tensor;
		} else if (dtype == EA_F32) {
			cv::Mat mask_tensor(ea_tensor_shape(mask)[EA_H], ea_tensor_shape(mask)[EA_W],
				CV_32FC1, ea_tensor_data(mask), ea_tensor_pitch(mask));
			mask_img = mask_tensor;
		} else {
			EA_LOG_ERROR("Unsupport data type %d\n", dtype);
			rval = EA_FAIL;
			break;
		}
		if (param->img_color_type == EA_TENSOR_COLOR_MODE_RGB) {
			EA_R_OK(tensor2mat_rgb2bgr(image,  src_img, CV_8UC1));
		} else if (param->img_color_type == EA_TENSOR_COLOR_MODE_BGR) {
			EA_R_OK(tensor2mat_bgr2bgr(image,  src_img, CV_8UC1));
		} else {
			EA_LOG_ERROR("Unsupport color type %d\n", param->img_color_type);
			rval = EA_FAIL;
			break;
		}
		color_num = sizeof(ea_io_16_rgb_colors) / sizeof(ea_osd_color_rgba_t);
		cv::resize(mask_img, mask_img_rsz, src_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
		if (param->is_normalized) {
			EA_R_ASSERT(param->class_num > 0);
			mask_img_rsz *= param->class_num;
		}
		if (param->binarization) {
			cv::threshold(mask_img_rsz, mask_img_binary, param->binarization_thres,
				param->osd_color_idx, cv::THRESH_BINARY);
			mask_img_binary.convertTo(mask_img_u8, CV_8UC1);
		} else {
			mask_img_rsz.convertTo(mask_img_u8, CV_8UC1);
		}

		for (r = 0; r < src_img.rows; r++) {
			for (c = 0; c < src_img.cols; c++) {
				idx = mask_img_u8.at<uint8_t>(r, c);
				if (idx == 0) {
					alpha = 0.0f;
				} else {
					alpha = (float)param->alpha;
				}
				if (param->binarization) {
					idx = param->osd_color_idx;
				} else {
					idx %= color_num;
				}
				img_256_colors_c3.at<cv::Vec3b>(r, c)[0] = ea_io_16_rgb_colors[idx].b;
				img_256_colors_c3.at<cv::Vec3b>(r, c)[1] = ea_io_16_rgb_colors[idx].g;
				img_256_colors_c3.at<cv::Vec3b>(r, c)[2] = ea_io_16_rgb_colors[idx].r;
				if (src_img.channels() == 1) {
					add_weighted_src1.at<cv::Vec3b>(0, 0) = {src_img.at<uint8_t>(r, c),
						src_img.at<uint8_t>(r, c), src_img.at<uint8_t>(r, c)};
				} else if (src_img.channels() == 3) {
					add_weighted_src1.at<cv::Vec3b>(0, 0) = src_img.at<cv::Vec3b>(r, c);
				} else {
					EA_LOG_ERROR("Not supported channel num %d\n", src_img.channels());
					rval = EA_FAIL;
					break;
				}
				add_weighted_src2.at<cv::Vec3b>(0, 0) = img_256_colors_c3.at<cv::Vec3b>(r, c);
				cv::addWeighted(add_weighted_src1, 1.0f - alpha / 255.0f, add_weighted_src2, alpha / 255.0f, 0.0, add_weighted_dst);
				img_256_colors_c3.at<cv::Vec3b>(r, c) = add_weighted_dst.at<cv::Vec3b>(0, 0);
			}
		}
		cv::imwrite(path, img_256_colors_c3);
	} while (0);
	return rval;
}

int ea_io_set_osd_color_table(ea_display_t *display, uint8_t alpha)
{
	int rval = EA_SUCCESS, i = 0;
	ea_display_rgba_t colors_table[EA_IO_MAX_CLUT_NUM];
	int def_num = sizeof(ea_io_16_rgb_colors) / sizeof(ea_osd_color_rgba_t);
	int trans_color_idx = 0;

	do {
		EA_R_ASSERT(display != NULL);
		memset(colors_table, 0, sizeof(colors_table));
		for (i = 0; i < EA_IO_MAX_CLUT_NUM; ++i) {
			colors_table[i].r = ea_io_16_rgb_colors[i / def_num].r;
			colors_table[i].g = ea_io_16_rgb_colors[i / def_num].g;
			colors_table[i].b = ea_io_16_rgb_colors[i / def_num].b;
			colors_table[i].a = alpha;
		}
		trans_color_idx = ea_display_obj_params(display)->transparent_color;
		colors_table[trans_color_idx].a = 0;
		EA_R_OK(ea_display_set_256_colors_table(display, colors_table, EA_IO_MAX_CLUT_NUM));
	} while (0);

	return rval;
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch,
	int rotate_type, void *arg)
{
	int rval = EA_SUCCESS, min_length = 0;
	ea_io_show_mask_params_t *param = (ea_io_show_mask_params_t*)arg;
	cv::Mat src_img, src_img_binary;
	cv::Mat src_img_u8;
	cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);

	do {
		EA_R_ASSERT(rotate_type == 0);
		if (param->clean_256_osd > 0 || param->mask == NULL) {
			memset(buffer, param->transparent_idx, pitch * h);
		} else {
			EA_R_ASSERT(ea_tensor_shape(param->mask)[EA_C] == 1);
			EA_R_OK(tensor2mat(param->mask, src_img, EA_TENSOR_COLOR_MODE_GRAY));
			if (param->binarization) {
				cv::threshold(src_img, src_img_binary, param->binarization_thres,
					param->osd_color_idx * 16 + 15, cv::THRESH_BINARY);
				src_img = src_img_binary;
			}
			if (src_img.type() == CV_8UC1) {
				src_img_u8 = src_img;
			} else {
				src_img.convertTo(src_img_u8, CV_8UC1);
			}
			cv::resize(src_img_u8, dst_img, cv::Size(w, h), 0, 0, cv::INTER_NEAREST);
			if (param->crop_to_square) {
				min_length = w > h ? h : w;
				cv::Rect rec = cv::Rect((w - min_length) >> 1, (h - min_length) >> 1,
					min_length, min_length);
				cv::rectangle(dst_img, rec, param->box_color * 16 + 15, param->thickness, cv::LINE_4, 0);
			} else {
				cv::Rect rec = cv::Rect(0, 0, w, h);
				cv::rectangle(dst_img, rec, param->box_color * 16 + 15, param->thickness, cv::LINE_4, 0);
			}
		}
	} while (0);

	return rval;
}

// Need to call ea_io_set_osd_color_table first to get correct OSD
int ea_io_send_mask_via_osd(ea_display_t *display, ea_io_show_mask_params_t *param)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(param != NULL);
		EA_R_ASSERT(display != NULL);
		EA_R_OK(ea_display_set_256_colors_image_with_cb(display, &draw_256_colors_image, param));
		EA_R_OK(ea_display_refresh(display, (void*)(unsigned long)param->dsp_pts));
	} while (0);

	return rval;
}

#define GDMA_COPYTIME_1080p (2000)

static void* efm_thread_func(void* args)
{
	ea_io_efm_t *ctx = (ea_io_efm_t*)args;
	ea_display_refresh_frame_t refresh_params;
	ea_display_efm_frame_t efm;
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	ea_tensor_t *related = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(ctx->efm_image != NULL);
		memset(&refresh_params, 0, sizeof(refresh_params));
		memset(&efm, 0, sizeof(efm));
		efm.mono_pts = 0;
		efm.me0_phys_addr = 0;
		efm.me1_phys_addr = 0;
		refresh_params.efm = &efm;
		refresh_params.update_efm_only_without_256 = 1;
		while (ctx->run_flag) {
			pthread_mutex_lock(&ctx->efm_mutex);
			if (!ctx->run_flag) {
				break;
			}
			if (ctx->run_mode == 0) { // show image
				i = 0;
				efm.y_width = ea_tensor_shape(ctx->efm_image)[EA_W];
				efm.y_pitch = ea_tensor_pitch(ctx->efm_image);
				efm.y_phys_addr = ea_tensor_phys(ctx->efm_image);
				related = ea_tensor_related(ctx->efm_image);
				if (related) {
					efm.y_height = ea_tensor_shape(ctx->efm_image)[EA_H];
					efm.uv_phys_addr = ea_tensor_phys(related);
					efm.uv_height = ea_tensor_shape(related)[EA_H];
					efm.uv_width = ea_tensor_shape(related)[EA_W];
					efm.uv_pitch = ea_tensor_pitch(related);
				} else {
					efm.y_height = ea_tensor_shape(ctx->efm_image)[EA_H] / 3 << 1;
					efm.uv_phys_addr = efm.y_phys_addr + efm.y_pitch * efm.y_height; 
					efm.uv_height = efm.y_height >> 1;
					efm.uv_width = efm.y_width;
					efm.uv_pitch = efm.y_pitch;
				}
			} else if (ctx->run_mode == 1) { // show video clip
				EA_R_ASSERT(ctx->clip_frame_max_num != 0);
				efm.y_phys_addr = ea_tensor_phys(ctx->efm_clip[i]);
				efm.y_width = ea_tensor_shape(ctx->efm_clip[i])[EA_W];
				efm.y_pitch = ea_tensor_pitch(ctx->efm_clip[i]);
				related = ea_tensor_related(ctx->efm_clip[i]);
				if (related) {
					efm.y_height = ea_tensor_shape(ctx->efm_clip[i])[EA_H];
					efm.uv_phys_addr = ea_tensor_phys(related);
					efm.uv_height = ea_tensor_shape(related)[EA_H];
					efm.uv_width = ea_tensor_shape(related)[EA_W];
					efm.uv_pitch = ea_tensor_pitch(related);
				} else {
					efm.y_height = ea_tensor_shape(ctx->efm_clip[i])[EA_H] / 3 << 1;
					efm.uv_phys_addr = efm.y_phys_addr + efm.y_pitch * efm.y_height;
					efm.uv_height = efm.y_height >> 1;
					efm.uv_width = efm.y_width;
					efm.uv_pitch = efm.y_pitch;
				}
				++i;
				if (i >= ctx->clip_frame_num || i >= ctx->clip_frame_max_num) {
					i = 0;
				}
				ctx->efm_update = 1;
			} else {
				EA_LOG_ERROR("Unknown efm run mode[%u].\n", ctx->run_mode);
				break;
			}
			if (ctx->hold_frame != 0) {
				efm.hold_frame = 1;
				if (ctx->efm_update == 0) {
					// EA_IO use the same img for the next frame
					efm.skip_cp_frame = 1;
					efm.release_last_frame_only = 0;
				} else {
					if (ctx->mono_pts != 0) {
						// release last frame
						efm.skip_cp_frame = 1;
						efm.release_last_frame_only = 1;
						EA_R_OK(ea_display_refresh(ctx->display, (void *)&refresh_params));
						ctx->mono_pts += PTS_CLK / ea_display_obj_params(ctx->display)->stream_fps;
						efm.mono_pts = ctx->mono_pts;
						efm.release_last_frame_only = 0;
						usleep(ctx->update_interval);
					}
					// update frame
					efm.skip_cp_frame = 0;
					efm.release_last_frame_only = 0;
					ctx->efm_update = 0;
				}
			} else {
				efm.hold_frame = 0;
			}
			EA_R_OK(ea_display_refresh(ctx->display, (void *)&refresh_params));
			ctx->mono_pts += PTS_CLK / ea_display_obj_params(ctx->display)->stream_fps;
			refresh_params.efm->mono_pts = ctx->mono_pts;
			pthread_mutex_unlock(&ctx->efm_mutex);
			usleep(ctx->update_interval);
		}
		EA_R_BREAK();
	} while (0);
	pthread_mutex_trylock(&ctx->efm_mutex);
	pthread_mutex_unlock(&ctx->efm_mutex);

	return NULL;
}

void ea_io_deinit_efm(ea_io_efm_t *ctx)
{
	uint32_t i = 0;
	if (ctx != NULL) {
		ctx->run_flag = 0;
		pthread_mutex_trylock(&ctx->efm_mutex);
		pthread_mutex_unlock(&ctx->efm_mutex);
		if (ctx->efm_thread != 0) {
			pthread_join(ctx->efm_thread, NULL);
			ctx->efm_thread = 0;
		}
		pthread_mutex_destroy(&ctx->efm_mutex);
		if (ctx->efm_image != NULL) {
			ea_tensor_free(ctx->efm_image);
			ctx->efm_image = NULL;
		}
		for (i = 0; i < ctx->clip_frame_max_num; ++i) {
			ea_tensor_free(ctx->efm_clip[i]);
			ctx->efm_clip[i] = NULL;
		}
		if (ctx->efm_clip) {
			free(ctx->efm_clip);
			ctx->efm_clip = NULL;
		}
		free(ctx);
	}

	return;
}

int set_efm_update_interval(ea_io_efm_t *ctx, int update_interval)
{
	int rval = EA_SUCCESS;
	ea_display_obj_params_t *display_params = NULL;

	do {
		if (ctx != NULL) {
			if (update_interval == 0) {
				// Set default interval value by getting a default update interval from stream
				display_params = ea_display_obj_params(ctx->display);
				EA_R_ASSERT(display_params != NULL);
				ctx->update_interval = 1000000 / ea_display_obj_params(ctx->display)->stream_fps;
				// Shorten the interval for 1080p GDMA copy time by default
				// For other resolution, this update_interval should be set by user.
				if (ctx->update_interval > GDMA_COPYTIME_1080p) {
					ctx->update_interval = ctx->update_interval - GDMA_COPYTIME_1080p;
				}
			} else if (update_interval == -1) {
				// As fast as possible
				ctx->update_interval = 0;
			} else {
				// User requirement
				if (update_interval > 1000 || update_interval < -1) {
					EA_LOG_ERROR("EFM update interval value[%d] should be [-1, 1000].", update_interval);
					rval = EA_FAIL;
					break;
				} else {
					ctx->update_interval = update_interval * 1000;
				}
			}
		} else {
			EA_LOG_ERROR("ctx is NULL, set_efm_update_interval fail.");
		}
	} while (0);
	return rval;
}

ea_io_efm_t *ea_io_init_efm(ea_io_efm_params_t *params)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	ea_io_efm_t *ctx = NULL;
	size_t shape[EA_DIM] = {1, 1, 0, 0};
	ea_tensor_t *bg_img = NULL;
	ea_io_image_preprocess_t prep;
	ea_env_arch_t arch;

	do {
		EA_R_ASSERT(params->display != NULL);
		ctx = (ea_io_efm_t*)malloc(sizeof(ea_io_efm_t));
		EA_R_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(ea_io_efm_t));
		ctx->device = params->device;
		ctx->hold_frame = params->hold_frame;
		ctx->display = params->display;
		ctx->efm_mutex = PTHREAD_MUTEX_INITIALIZER;
		shape[EA_W] = ea_display_obj_params(params->display)->dis_win_w;
		arch = ea_env_arch();
		if (arch == EA_ENV_ARCH_CV5 || arch == EA_ENV_ARCH_CV52) {
			shape[EA_H] = ea_display_obj_params(params->display)->dis_win_h;
			ctx->efm_image = ea_tensor_new_from_iav_anon_mem(shape);
		} else {
			shape[EA_H] = ea_display_obj_params(params->display)->dis_win_h * 3 / 2;
			ctx->efm_image = ea_tensor_new(EA_U8, shape, 0);
		}
		if (params->bg_path != NULL) {
			bg_img = ea_tensor_new_from_image(params->bg_path);
			EA_R_ASSERT(bg_img != NULL);
			EA_R_OK(ea_tensor_sync_cache(bg_img, EA_CPU, EA_VP));
			memset(&prep, 0, sizeof(prep));
			prep.crop_to_square = 0;
			prep.device = ctx->device;
			prep.src_color = EA_TENSOR_COLOR_MODE_BGR;
			prep.dst_color = EA_TENSOR_COLOR_MODE_YUV_NV12;
			EA_R_OK(ea_io_image_preprocess(bg_img, ctx->efm_image, &prep));
			ea_tensor_free(bg_img);
			bg_img = NULL;
		} else {
			memset(ea_tensor_data(ctx->efm_image), 0, ea_tensor_size(ctx->efm_image));
			EA_R_OK(ea_tensor_sync_cache(ctx->efm_image, EA_CPU, EA_DSP));
		}
		ctx->clip_frame_max_num = params->clip_frame_max_num;
		ctx->efm_clip = (ea_tensor_t**)malloc(sizeof(unsigned long) * ctx->clip_frame_max_num);
		for (i = 0; i < ctx->clip_frame_max_num; ++i) {
			if (arch == EA_ENV_ARCH_CV5 || arch == EA_ENV_ARCH_CV52) {
				ctx->efm_clip[i] = ea_tensor_new_from_iav_anon_mem(shape);
			} else {
				ctx->efm_clip[i] = ea_tensor_new(EA_U8, shape, 0);
			}
			memset(ea_tensor_data(ctx->efm_clip[i]), 0, ea_tensor_size(ctx->efm_clip[i]));
			EA_R_OK(ea_tensor_sync_cache(ctx->efm_clip[i], EA_CPU, EA_VP));
		}
		ctx->run_flag = 1;
		ctx->efm_update = 1;
		ctx->run_mode = 0;
		set_efm_update_interval(ctx, params->update_interval);
		EA_LOG_NOTICE("EFM Update interval: %d ms\n", (ctx->update_interval / 1000));
		pthread_create(&ctx->efm_thread, NULL, &efm_thread_func, ctx);
	} while(0);

	if (rval < 0) {
		if (bg_img != NULL) {
			ea_tensor_free(bg_img);
			bg_img = NULL;
		}
		ea_io_deinit_efm(ctx);
		ctx = NULL;
	}

	return ctx;
}

int ea_io_set_efm_image(ea_io_efm_t *ctx, ea_tensor_t *image, ea_io_image_preprocess_t *prep)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(ctx != NULL);
		pthread_mutex_lock(&ctx->efm_mutex);
		ctx->run_mode = 0;
		ctx->efm_update = 1;
		if (image != NULL) {
			EA_R_ASSERT(prep->dst_color == EA_TENSOR_COLOR_MODE_YUV_NV12);
			EA_R_OK(ea_io_image_preprocess(image, ctx->efm_image, prep));
		} else {
			memset(ea_tensor_data(ctx->efm_image), 0, ea_tensor_size(ctx->efm_image));
		}
		ea_tensor_data_for_read(ctx->efm_image, EA_CPU);
		ea_tensor_data_for_read(ctx->efm_image, EA_VP);
		pthread_mutex_unlock(&ctx->efm_mutex);
	} while(0);

	return rval;
}

int ea_io_set_efm_clip(ea_io_efm_t *ctx, ea_tensor_t **frames, uint32_t frame_num,
	ea_io_image_preprocess_t *prep)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(frames != NULL);
		EA_R_ASSERT(prep != NULL);
		if (frame_num == 0) {
			EA_LOG_NOTICE("Input frame_num is [%u], ea_io_set_efm_clip bypassed.\n", frame_num);
			rval = EA_FAIL;
			break;
		}
		pthread_mutex_lock(&ctx->efm_mutex);
		ctx->run_mode = 1;
		ctx->efm_update = 1;
		ctx->clip_frame_num = frame_num < ctx->clip_frame_max_num ? frame_num : ctx->clip_frame_max_num;
		for (i = 0; i < ctx->clip_frame_num; ++i) {
			EA_R_ASSERT(frames[i] != NULL);
			// TODO: Use semaphore to notify show thread the finish of each frame to avoid very long clip processing latency
			EA_R_ASSERT(prep->dst_color == EA_TENSOR_COLOR_MODE_YUV_NV12);
			EA_R_OK(ea_io_image_preprocess(frames[i], ctx->efm_clip[i], prep));
			ea_tensor_data_for_read(ctx->efm_clip[i], EA_CPU);
			ea_tensor_data_for_read(ctx->efm_clip[i], EA_VP);
		}
		pthread_mutex_unlock(&ctx->efm_mutex);
	} while(0);

	return rval;
}

void ea_io_set_efm_run_flag(ea_io_efm_t *ctx, int run_flag)
{
	if (ctx != NULL) {
		ctx->run_flag = !!run_flag;
	} else {
		EA_LOG_ERROR("ctx is NULL, ea_io_set_efm_run_flag fail.");
	}

	return;
}

int ea_io_get_image_names_from_folder(char *folderpath, uint32_t max_num,
	char **out_filenames, uint32_t *out_file_num, char *user_extension)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	DIR *dir = NULL;
	struct dirent *content = NULL;
	std::vector<std::string> extensions = {"jpeg", "jpg", "png", "bmp", "jpe", "dib",
		"jp2", "webp", "pbm", "pgm", "ppm", "sr", "ras", "tiff", "tif"};
	std::string user_extension_str = "";
	std::vector<std::string> filenames;
	std::string filename = "";
	std::string ext = "";

	do {
		EA_R_ASSERT(folderpath != NULL);
		EA_R_ASSERT(out_filenames != NULL);
		EA_R_ASSERT(out_file_num != NULL);
		if (max_num == 0) {
			EA_LOG_NOTICE("max_num is [%u], ea_io_get_image_names_from_folder bypassed.\n", max_num);
			rval = EA_FAIL;
			break;
		}
		dir = opendir(folderpath);
		EA_R_ASSERT(dir != NULL);
		while ((content = readdir(dir)) != NULL) {
			filename = content->d_name;
			ext = filename.substr(filename.find_last_of('.') + 1);
			transform(ext.begin(),ext.end(),ext.begin(),::tolower);
			if (user_extension != NULL) {
				user_extension_str = user_extension;
				transform(user_extension_str.begin(),user_extension_str.end(),user_extension_str.begin(),::tolower);
				if (user_extension_str.compare(ext) == 0) {
					filenames.push_back(filename);
				}
			} else {
				auto it = std::find(extensions.begin(), extensions.end(), ext);
				if (it != extensions.end()) {
					filenames.push_back(filename);
				}
			}
		}
		std::sort(filenames.begin(), filenames.end());
		if (max_num > 0) {
			*out_file_num = max_num < filenames.size() ? max_num : filenames.size();
		} else {
			*out_file_num = filenames.size();
		}
		for (i = 0; i < *out_file_num; ++i) {
			EA_R_ASSERT(out_filenames[i] != NULL);
			memset(out_filenames[i], 0, EA_IO_MAX_FILENAME_LENGTH);
			filenames[i].copy(out_filenames[i], EA_IO_MAX_FILENAME_LENGTH);
			out_filenames[i][EA_IO_MAX_FILENAME_LENGTH - 1] = '\0';
		}
	} while (0);
	if (dir) {
		closedir(dir);
		dir = NULL;
	}

	return rval;
}

int ea_io_generate_image_gride_from_tensor(ea_tensor_t **images, uint32_t num,
	ea_tensor_t *out_image, ea_io_image_preprocess_t *param)
{
	int rval = EA_SUCCESS;
	uint32_t ele_w = 0;
	uint32_t ele_h = 0;
	uint32_t grid_num = 0;
	uint32_t i = 0, j = 0, c = 0, h = 0, count = 0;
	size_t ele_shape[EA_DIM];
	void *virt = NULL;
	ea_tensor_t *mid = NULL;

	do {
		EA_R_ASSERT(images != NULL);
		EA_R_ASSERT(out_image != NULL);
		EA_R_ASSERT(param != NULL);
		if (num == 1) {
			grid_num = 1;
		} else if (num > 1 && num <= 4) {
			grid_num = 2;
		} else if (num > 4 && num <= 9) {
			grid_num = 3;
		} else {
			rval = EA_FAIL;
			EA_LOG_ERROR("images num [%d] not supported.\n", num);
			break;
		}
		EA_LOG_DEBUG("Gen grid edge len [%d].\n", grid_num);
		ele_w = floor(ea_tensor_shape(out_image)[EA_W] / grid_num);
		ele_h = floor(ea_tensor_shape(out_image)[EA_H] / grid_num);
		ele_shape[EA_N] = ea_tensor_shape(out_image)[EA_N];
		ele_shape[EA_C] = ea_tensor_shape(out_image)[EA_C];
		ele_shape[EA_H] = ele_h;
		ele_shape[EA_W] = ele_w;
		ea_tensor_data_for_write(out_image, EA_CPU);
		memset(ea_tensor_data(out_image), 0, ea_tensor_size(out_image));
		mid = ea_tensor_new(EA_U8, ele_shape, 0);
		ea_tensor_data_for_write(mid, EA_CPU);
		memset(ea_tensor_data(mid), 0, ea_tensor_size(mid));
		for (i = 0; i < grid_num; ++i) { // h
			for (j = 0; j < grid_num; ++j) { // w
				EA_R_ASSERT(images[count] != NULL);
				ea_tensor_data_for_read(images[count], param->device);
				ea_tensor_data_for_write(mid, param->device);
				EA_R_OK(ea_io_image_preprocess(images[count], mid, param));
				ea_tensor_data_for_read(mid, EA_CPU);
				virt = (void*)((unsigned long)ea_tensor_data_for_write(out_image, EA_CPU) + ea_tensor_pitch(out_image) * i * ele_h + ele_w * j);
				for (c = 0; c < ea_tensor_shape(out_image)[EA_C]; ++c) {
					for (h = 0; h < ea_tensor_shape(mid)[EA_H]; ++h) {
						memcpy((void*)((unsigned long)virt + c * ea_tensor_pitch(out_image) * ea_tensor_shape(out_image)[EA_H] + h * ea_tensor_pitch(out_image)),
							(void*)((unsigned long)ea_tensor_data(mid) + c * ea_tensor_pitch(mid) * ea_tensor_shape(mid)[EA_H] + h * ea_tensor_pitch(mid)),
							ea_tensor_shape(mid)[EA_W]);
					}
				}
				++count;
				if (count >= num) {
					break;
				}
			}
			if (count >= num) {
				break;
			}
		}
		if (mid) {
			ea_tensor_free(mid);
			mid = NULL;
		}
	} while (0);

	return rval;
}

int ea_io_send_text_via_terminal(ea_io_terminal_text_t *param, uint32_t string_num, ...)
{
	int rval = EA_SUCCESS;
	std::string format;
	std::string content = "";
	const char *piece = NULL;
	uint8_t text_color = 0;
	uint8_t bg_color = 0;
	uint8_t style = 0;
	uint32_t i = 0;
	va_list args;

	do {
		va_start(args, string_num);
		// Ex. "\033[1;47;31mThis is a color test.\033[0m" => Bold white bg and red text
		if (param != NULL) {
			style = param->style;
			bg_color = param->bg_color;
			text_color = param->text_color;
		}
		format = "\033[";
		if (style < 10 && style != 5 && style != 6 && style != 8) {
			format += std::to_string(style);
		} else {
			format += "0";
		}
		format += ";";
		if (bg_color >= 40 && bg_color <= 48) {
			format += std::to_string(bg_color);
		} else {
			format += "0";
		}
		format += ";";
		if (text_color >= 30 && text_color <= 38) {
			format += std::to_string(text_color);
		} else {
			format += "0";
		}
		format += "m";
		for (i = 0; i < string_num; ++i) {
			piece = va_arg(args, const char*);
			if (piece == NULL) { continue; }
			content += piece;
		}
		va_end(args);
		format += content;
		format += "\033[0m";
		std::cout << format;
		fflush(stdout);
	} while (0);

	return rval;
}
