/*******************************************************************************
 * u2net.cpp
 *
 * History:
 *  2023/09/15  - [Ying-Jie Xue] created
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


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <opencv2/opencv.hpp>

#include <eazyai.h>
#include "nn_lua.h"
#include "nn_arm.h"
#include "nn_arm_result.h"

#include "u2net.h"

#define U2NET_MAP_USED_CLUT_NUM (256)
#define U2NET_MAX_NAME_LEN      (256)

enum {
	MIX_MODE_BG,
	MIX_MODE_FG,
	MIX_MODE_HALF_FG_BG,
	MIX_MODE_NUM,
};

typedef struct u2net_arm_cfg_s {
	char output_class[U2NET_MAX_NAME_LEN];
	int img_w;
	int img_h;
	int draw_mode;
	int portrait;
} u2net_arm_cfg_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int init_color_table_for_u2net(ea_display_rgba_t *colors_table, int color_num)
{
	int rval = EA_SUCCESS;
	int i;

	do {
		RVAL_ASSERT(colors_table != NULL);
		RVAL_ASSERT(color_num <= MAX_COLOR_NUM);

		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);

		for (i = 0; i < 256; i++) {
			colors_table[i].r = 0;
			colors_table[i].g = 0;
			colors_table[i].b = 0;
			colors_table[i].a = 255 - i;
		}
	} while (0);

	return rval;
}

int u2net_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int ret_nnl_init = 0;
	int enable_log = 0;
	int log_level = 0;
	u2net_arm_cfg_t *u2net_cfg = NULL;
	u2net_result_t *u2net_result = NULL;
	ea_display_rgba_t colors_table[U2NET_MAP_USED_CLUT_NUM];

	do {
		RVAL_ASSERT(ctx != NULL);
		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua_file param is NULL!\n");
			rval = EA_FAIL;
			break;
		}

		ret_nnl_init = nnl_init(&L, lua_file);
		if (ret_nnl_init < 0) {
			EA_LOG_ERROR("nnl_init failed!\n");
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "log_level", &log_level, enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(log_level);

		u2net_cfg = (u2net_arm_cfg_t *)malloc(sizeof(u2net_arm_cfg_t));
		if (u2net_cfg == NULL) {
			EA_LOG_ERROR("create u2net_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(u2net_cfg, 0, sizeof(u2net_arm_cfg_t));
		ctx->nn_arm_config = u2net_cfg;

		u2net_result = (u2net_result_t *)malloc(sizeof(u2net_result_t));
		if (u2net_result == NULL) {
			EA_LOG_ERROR("create u2net_result failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(u2net_result, 0, sizeof(u2net_result_t));
		ctx->result = u2net_result;

		if (nnl_get_str(L, "output_class", u2net_cfg->output_class, enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "draw_mode", &u2net_cfg->draw_mode, enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (u2net_cfg->draw_mode >= 3) {
			rval = EA_FAIL;
			EA_LOG_ERROR("The value of draw_mode should be < 3. Please modify the draw_mode value in the u2net.lua file ! \n");
			break;
		}

		if (nnl_get_integer(L, "portrait", &u2net_cfg->portrait, enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (u2net_cfg->portrait >= 2) {
			rval = EA_FAIL;
			EA_LOG_ERROR("The value of portrait should be < 2. Please modify the portrait value in the u2net.lua file ! \n");
			break;
		}

		RVAL_OK(init_color_table_for_u2net(colors_table, U2NET_MAP_USED_CLUT_NUM));
		if (ctx->display != NULL) {
			RVAL_OK(ea_display_set_256_colors_table(ctx->display, colors_table, U2NET_MAP_USED_CLUT_NUM));
		}

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("For u2net, the ROI mode is not supported.\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);

	if (rval < 0) {
		if (u2net_result) {
			free(u2net_result);
			u2net_result = NULL;
		}
		ctx->result = NULL;
		if (u2net_cfg) {
			free(u2net_cfg);
			u2net_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
	}
	if (ret_nnl_init >= 0) {
		nnl_deinit(L);
	}

	return rval;
}

void u2net_arm_deinit(nn_arm_context_t *ctx)
{
	if (ctx) {
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}

		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
	}

	EA_LOG_NOTICE("u2net_arm_deinit\n");
}

static int get_tensor_by_name_from_output(vp_output_t *vp_output, char *name, ea_tensor_t **tensor)
{
	int rval = EA_SUCCESS;
	int i;

	do {
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(name != NULL);
		RVAL_ASSERT(tensor != NULL);
		*tensor = NULL;

		for (i = 0; i < vp_output->out_num; i++) {
			if (!strcmp(name, vp_output->out[i].tensor_name)) {
				*tensor = vp_output->out[i].out;
			}
		}

		if (*tensor == NULL) {
			rval = EA_FAIL;
		}
	} while (0);

	return rval;
}

int u2net_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	u2net_arm_cfg_t *u2net_cfg = NULL;
	u2net_result_t *u2net_result = NULL;
	ea_tensor_t *out_class = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		(void)labels;
		(void)label_count;
		u2net_cfg = (u2net_arm_cfg_t *)ctx->nn_arm_config;
		RVAL_OK(get_tensor_by_name_from_output(vp_output, u2net_cfg->output_class, &out_class));

		u2net_result = (u2net_result_t *)ctx->result;
		u2net_result->output = out_class;
	} while (0);

	return rval;
}

static int save_grayscale_image(char *input_path, char *output_path, cv::Mat img)
{
	int rval = EA_SUCCESS;
	std::string in_file_path;
	std::string out_full_path;
	std::string out_suffix_str = "_grayscale_out.jpg";
	std::size_t split_point;

	do {
		if (output_path != NULL && input_path != NULL) {
			out_full_path = output_path;
			in_file_path = input_path;
			split_point = in_file_path.find_last_of('/');
			if (split_point == std::string::npos) {
				out_full_path += in_file_path;
			} else {
				out_full_path.insert(out_full_path.end(), in_file_path.begin() + split_point + 1, in_file_path.end());
			}
			split_point = out_full_path.find_last_of('.');
			out_full_path.replace(out_full_path.begin() + split_point, out_full_path.end(), out_suffix_str.begin(), out_suffix_str.end());
		} else {
			EA_LOG_ERROR("For file mode, please set folder path by option --isrc && --output_dir to parse and store files.");
		}
		try {
			cv::imwrite(out_full_path.c_str(), img);
			EA_LOG_NOTICE("Result saved in %s\n", out_full_path.c_str());
		}
		catch (...) {
			EA_LOG_ERROR("cv::imwrite(path, gray) on %s\n", out_full_path.c_str());
			rval = EA_FAIL;
			break;
		}
	} while(0);

	return rval;
}

static int live_draw_mode(int draw_mode, cv::Mat src_img, cv::Mat dst_img)
{
	int rval = EA_SUCCESS;

	do {
		switch (draw_mode) {
		case MIX_MODE_BG:
			if (src_img.size() == dst_img.size()) {
				src_img.copyTo(dst_img);
			} else {
				cv::resize(src_img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}
			break;
		case MIX_MODE_FG:
			if (src_img.size() == dst_img.size()) {
				cv::subtract(255, src_img, dst_img);
			} else {
				cv::Mat temp;
				cv::subtract(255, src_img, temp);
				cv::resize(temp, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}
			break;
		case MIX_MODE_HALF_FG_BG:
			if (src_img.size() == dst_img.size()) {
				src_img(cv::Rect(0, 0, src_img.cols / 2, src_img.rows)).copyTo(
					dst_img(cv::Rect(0, 0, src_img.cols / 2, src_img.rows)));
				cv::subtract(255, src_img(cv::Rect(src_img.cols / 2, 0, src_img.cols - src_img.cols / 2, src_img.rows)),
					dst_img(cv::Rect(src_img.cols / 2, 0, src_img.cols - src_img.cols / 2, src_img.rows)));
			} else {
				cv::Mat temp(src_img.size(), CV_8UC1);
				src_img(cv::Rect(0, 0, src_img.cols / 2, src_img.rows)).copyTo(
					temp(cv::Rect(0, 0, src_img.cols / 2, src_img.rows)));
				cv::subtract(255, src_img(cv::Rect(src_img.cols / 2, 0, src_img.cols - src_img.cols / 2, src_img.rows)),
					temp(cv::Rect(src_img.cols / 2, 0, src_img.cols - src_img.cols / 2, src_img.rows)));
				cv::resize(temp, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
			}
			break;
		default:
			break;
		}
	} while (0);

	return rval;
}

static int draw_segmentation_map(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	u2net_result_t *u2net_result = NULL;
	u2net_arm_cfg_t *u2net_cfg = NULL;
	nn_arm_context_t *ctx = NULL;
	int data_type = 0;

	do {
		RVAL_ASSERT(buffer != NULL);
		RVAL_ASSERT(arg != NULL);
		RVAL_ASSERT(rotate_type == 0);

		ctx = (nn_arm_context_t *)arg;
		u2net_result = (u2net_result_t *)ctx->result;
		u2net_cfg = (u2net_arm_cfg_t *)ctx->nn_arm_config;

		EA_LOG_DEBUG("[Original img_input: %d x %d], "
			"[display_buffer: w:%d, h:%d, pitch:%d], [display_mode: %d],"
			"[output_w:%ld, output_h:%ld, data_type:%d, output_size:%lu, output_pitch:%ld] \n",
			u2net_cfg->img_w, u2net_cfg->img_h, w, h, pitch, u2net_cfg->draw_mode,
			ea_tensor_shape(u2net_result->output)[EA_W], ea_tensor_shape(u2net_result->output)[EA_H],
			ea_tensor_dtype(u2net_result->output), ea_tensor_size(u2net_result->output), ea_tensor_pitch(u2net_result->output));

		ea_tensor_sync_cache(u2net_result->output, EA_VP, EA_CPU);
		data_type = ea_tensor_dtype(u2net_result->output);

		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);
		if (data_type == EA_U8 || data_type == EA_OTHER_8BIT) {
			cv::Mat src_img(ea_tensor_shape(u2net_result->output)[EA_H], ea_tensor_shape(u2net_result->output)[EA_W], CV_8UC1,
							ea_tensor_data(u2net_result->output), ea_tensor_pitch(u2net_result->output));
			if (u2net_cfg->portrait == 1) {
				src_img = 255 - src_img;
			}
			if (data_type == EA_U8) {
				src_img = src_img * 255;
			}
			if (ctx->in_mode == 1) {
				cv::resize(src_img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
				RVAL_OK(save_grayscale_image(ctx->file_path, ctx->output_dir, src_img));
			} else {
				if (u2net_cfg->portrait == 1) {
					EA_LOG_ERROR("Portrait mode only support portrait models in file mode, please modify portrait=0 in u2net.lua file.\n");
					exit(-1);
				} else {
					RVAL_OK(live_draw_mode(u2net_cfg->draw_mode, src_img, dst_img));
				}
			}
		} else {
			cv::Mat img;
			cv::Mat src_img(ea_tensor_shape(u2net_result->output)[EA_H], ea_tensor_shape(u2net_result->output)[EA_W], CV_32FC1,
						ea_tensor_data(u2net_result->output), ea_tensor_pitch(u2net_result->output));
			if (u2net_cfg->portrait == 1) {
				src_img = 1.0 - src_img;
			}
			src_img.convertTo(img, CV_8UC1, 255); //Map to 0-255 CV_32FC1
			if (ctx->in_mode == 1) {
				cv::resize(img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
				RVAL_OK(save_grayscale_image(ctx->file_path, ctx->output_dir, img));
			} else {
				if (u2net_cfg->portrait == 1) {
					EA_LOG_ERROR("Portrait mode only support portrait models in file mode, please modify portrait=0 in u2net.lua file.\n");
					exit(-1);
				} else {
					RVAL_OK(live_draw_mode(u2net_cfg->draw_mode, img, dst_img));
				}
			}
		}
	} while (0);

	return rval;
}

int u2net_draw_detection_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	u2net_arm_cfg_t *u2net_cfg = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(tensor != NULL);
		u2net_cfg = (u2net_arm_cfg_t *)ctx->nn_arm_config;

		u2net_cfg->img_w = ea_tensor_shape(tensor)[EA_W];
		u2net_cfg->img_h = ea_tensor_shape(tensor)[EA_H];
		EA_LOG_DEBUG("Original input is %d x %d, network input is %ld x %ld.\n",
			u2net_cfg->img_w, u2net_cfg->img_h,
			ea_tensor_shape(ctx->input)[EA_W], ea_tensor_shape(ctx->input)[EA_H]);

		if (ctx->display != NULL) {
			RVAL_OK(ea_display_set_256_colors_image_with_cb(ctx->display, &draw_segmentation_map, ctx));
			if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {  // from IAV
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
