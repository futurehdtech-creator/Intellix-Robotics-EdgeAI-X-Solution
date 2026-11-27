/*******************************************************************************
 * qrcode.cpp
 *
 * History:
 *  2022/08/16 - [Chengdong Diao] created
 *  2022/08/17 - [Yang Cao] modified
 *
 *
 * Copyright (c) 2022 Ambarella International LP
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
#include <opencv2/opencv.hpp>

#include <eazyai.h>

#include "nn_lua.h"
#include "nn_arm.h"
#include "nn_arm_show_result.h"
#include "ssd.h"
#include "qrcode.h"

#define QR_MIN_RESOLUTION 20

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

enum available_color_list_e {
	COLOR_BLACK,
	COLOR_RED,
	COLOR_ORANGE,
	COLOR_YELLOW,
	COLOR_LIME,
	COLOR_CYAN,
	COLOR_BLUE,
	COLOR_PURPLE,
	AVALIABLE_COLOR_NUM
};

typedef struct qrcode_param_s {
	float bbox_enlarge_r;
	int decode_res_h;
	int decode_res_w;
	cv::Mat *img;
	int display_h;
	int display_w;
} qrcode_param_t;

ea_display_rgba_t colors_table[AVALIABLE_COLOR_NUM] = {
	[COLOR_BLACK] = {.r = 0, .g = 0, .b = 0, .a = 0},
	[COLOR_RED] = { .r = 255, .g = 0, .b = 0, .a = 255 },
	[COLOR_ORANGE] = { .r = 255, .g = 128, .b = 0, .a = 128 },
	[COLOR_YELLOW] = { .r = 255, .g = 255, .b = 225, .a = 255 },
	[COLOR_LIME] = { .r = 0, .g = 0, .b = 255, .a = 255 },
	[COLOR_CYAN] = { .r = 0, .g = 255, .b = 255, .a = 255 },
	[COLOR_BLUE] = { .r = 127, .g = 0, .b = 255, .a = 255 },
	[COLOR_PURPLE] = { .r = 127, .g = 0, .b = 127, .a = 255 },
};

static qrcode_param_t qrcode_param;

int qrcode_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	int color_num;
	lua_State *L = NULL;
	int enable_log = 0;
	int class_num = 0;
	ea_display_obj_params_t *display_params = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		if (ctx->label_count) {
			class_num = (int) ea_tensor_shape(ctx->vp_output->out[0].out)[EA_C] + 1;
			EA_LOG_NOTICE("model class number: %d, label number:%d\n", class_num, ctx->label_count);
			if (ctx->label_count != class_num) {
				EA_LOG_ERROR("The label_count: *%d* dose not match the real network: *%d* !!!\n",
							ctx->label_count, class_num);
				rval = EA_FAIL;
				break;
			}
		}

		memset(&qrcode_param, 0, sizeof(qrcode_param));
		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("qrcode postprocess not support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}
		if (nnl_init(&L, lua_file) < 0) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "bbox_enlarge_r", (float *)&qrcode_param.bbox_enlarge_r, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		RVAL_ASSERT(qrcode_param.bbox_enlarge_r >= 0.0f && qrcode_param.bbox_enlarge_r <= 1.0f);
		if (nnl_get_integer(L, "decode_res_h", (int *)&qrcode_param.decode_res_h, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		RVAL_ASSERT(qrcode_param.decode_res_h > 0);
		if (nnl_get_integer(L, "decode_res_w", (int *)&qrcode_param.decode_res_w, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		RVAL_ASSERT(qrcode_param.decode_res_w > 0);
		if (qrcode_param.decode_res_w <= QR_MIN_RESOLUTION || qrcode_param.decode_res_h <= QR_MIN_RESOLUTION) {
			EA_LOG_ERROR("decode resolution W [%d] and decode resolution H [%d] should all be larger than %d.\n",
				qrcode_param.decode_res_w, qrcode_param.decode_res_h, QR_MIN_RESOLUTION);
			rval = EA_FAIL;
			break;
		}

		nnl_deinit(L);
		RVAL_OK(ssd_arm_init(ctx, lua_file));
		RVAL_ASSERT(ctx->display != NULL);
		color_num = sizeof(colors_table) / sizeof(ea_display_rgba_t);
		RVAL_OK(ea_display_set_256_colors_table(ctx->display, colors_table, color_num));
		display_params = ea_display_obj_params(ctx->display);
		qrcode_param.display_h = (int)display_params->dis_win_h;
		qrcode_param.display_w = (int)display_params->dis_win_w;
		qrcode_param.img = new cv::Mat(qrcode_param.display_h, qrcode_param.display_w, CV_8UC1);
		RVAL_ASSERT(qrcode_param.img != NULL);
	} while (0);

	return rval;
}

static void get_qrcode(ea_tensor_t *tensor, char *result, int id)
{
	cv::QRCodeDetector qrDecoder = cv::QRCodeDetector();
	cv::Mat bbox, rect;
	cv::Mat qr = cv::Mat(ea_tensor_shape(tensor)[EA_H], ea_tensor_shape(tensor)[EA_W], CV_8UC1, ea_tensor_data(tensor),
		ea_tensor_pitch(tensor));

	// Detect occupy 20% of total calculation time. Need detect as SSD result is not accurate enough.
	std::string data = qrDecoder.detectAndDecode(qr, bbox, rect);
	if (data.length() > 0) {
		snprintf(result, MAX_STR_LEN, "qr[%d] is: %s", id, (const char *)data.c_str());
	}
}

static void img_init(cv::Mat &img)
{
	int i = 0, j = 0, c = 0;
	int height = img.rows;
	int width = img.cols;
	int channel = img.channels();
	for (i = 0; i < height; ++i) {
		for (j = 0; j < width; ++j) {
			for (c = 0; c < channel; ++c) {
				*(img.ptr<uint8_t>(i, j) + c) = 0;
			}
		}
	}
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	cv::Mat *result = NULL;

	do {
		result = (cv::Mat *)arg;
		RVAL_ASSERT(result != NULL);
		(void)rotate_type;
		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);
		cv::resize(*result, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

void qrcode_arm_deinit(nn_arm_context_t *ctx)
{
	ssd_arm_deinit(ctx);
	if (qrcode_param.img) {
		delete qrcode_param.img;
		qrcode_param.img = NULL;
	}
}

int qrcode_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	int i;
	ea_roi_t roi;
	int img_h;
	int img_w;
	ea_tensor_t *roi_tensor = NULL;
	size_t roi_shape[4];
	size_t src_shape[4];
	char result[MAX_STR_LEN + 1] = {0};

	int x_min;
	int y_min;
	int x_max;
	int y_max;
	std::string text;
	cv::Point origin;
	detection_result_t *res = NULL;
	ea_tensor_t *src = NULL;
	ea_tensor_t *gray = NULL;
	do {
		RVAL_ASSERT(ctx != NULL);
		ssd_arm_post_process(ctx, vp_output, labels, label_count);
		RVAL_ASSERT(ctx->result != NULL);
		res = (detection_result_t *)ctx->result;
		RVAL_ASSERT(ctx->bgr != NULL);
		img_h = ea_tensor_shape(ctx->bgr)[EA_H];
		img_w = ea_tensor_shape(ctx->bgr)[EA_W];
		roi_shape[EA_N] = 1;
		roi_shape[EA_C] = 1;
		roi_shape[EA_H] = qrcode_param.decode_res_h;
		roi_shape[EA_W] = qrcode_param.decode_res_w;
		src_shape[EA_N] = 1;
		src_shape[EA_C] = 1;
		src_shape[EA_H] = img_h;
		src_shape[EA_W] = img_w;
		img_init(*qrcode_param.img);
		roi_tensor = ea_tensor_new(EA_U8, roi_shape, 0);
		RVAL_ASSERT(roi_tensor != NULL);
		gray = ea_tensor_new(EA_U8, src_shape, 0);
		RVAL_ASSERT(gray != NULL);
		origin.x = 40;
		for (i = 0; i < res->valid_det_count; i++) {
			x_min = res->detections[i].x_start * img_w;
			y_min = res->detections[i].y_start * img_h;
			x_max = res->detections[i].x_end * img_w;
			y_max = res->detections[i].y_end * img_h;
			roi.x = x_min - (int)((x_max - x_min) * qrcode_param.bbox_enlarge_r);
			roi.y = y_min - (int)((y_max - y_min) * qrcode_param.bbox_enlarge_r);
			if (roi.x < 0) {
				roi.x = 0;
			}
			if (roi.y < 0) {
				roi.y = 0;
			}
			roi.h = y_max - y_min + (int)(qrcode_param.bbox_enlarge_r * (y_max - y_min) * 2);
			if (roi.h + roi.y> img_h) {
				roi.h = img_h - roi.y;
			}
			roi.w = x_max - x_min + (int)(qrcode_param.bbox_enlarge_r * (x_max - x_min) * 2);
			if (roi.w + roi.x > img_w) {
				roi.w = img_w - roi.x;
			}
			if (roi.w <= QR_MIN_RESOLUTION || roi.h <= QR_MIN_RESOLUTION) {
				EA_LOG_NOTICE("WARNING: ROI W %d and H %d should all be larger than %d. Jumped over current detection.\n",
					roi.w, roi.h, QR_MIN_RESOLUTION);
				continue;
			}
			src = (ea_tensor_t *)ctx->bgr;
			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
				ea_utils_env_callbacks_register();
			}
			RVAL_OK(ea_cvt_color_resize(src, gray, EA_COLOR_BGR2GRAY, EA_CPU));
			RVAL_OK(ea_crop_resize(&gray, 1, &roi_tensor, 1, &roi, EA_TENSOR_COLOR_MODE_GRAY, EA_CPU));

			memset(result, 0, MAX_STR_LEN + 1);
			get_qrcode(roi_tensor, result, i);
			origin.y = 40 * (i + 1);
			cv::putText(*qrcode_param.img, result, origin, cv::FONT_HERSHEY_SIMPLEX,
				0.9, COLOR_RED, 1),
			cv::rectangle(*qrcode_param.img,
				cv::Point(res->detections[i].x_start * qrcode_param.display_w,
					res->detections[i].y_start * qrcode_param.display_h),
				cv::Point(res->detections[i].x_end * qrcode_param.display_w,
					res->detections[i].y_end * qrcode_param.display_h),
				COLOR_ORANGE, cv::FILLED, 1, 0);
		}
	} while (0);

	if (roi_tensor) {
		ea_tensor_free(roi_tensor);
		roi_tensor = NULL;
	}

	if (gray) {
		ea_tensor_free(gray);
		gray = NULL;
	}

	return rval;
}

int qrcode_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;

	do {
		if (ctx->display != NULL) {
			RVAL_OK(ea_display_set_256_colors_image_with_cb(ctx->display, &draw_256_colors_image, qrcode_param.img));
			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
				ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts);
			} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
				ea_display_refresh(ctx->display, (void *)tensor);
			} else {
				EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
			}
		}
	} while (0);

	return rval;
}
