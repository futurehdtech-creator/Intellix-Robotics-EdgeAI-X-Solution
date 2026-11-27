/*******************************************************************************
 * yolov8_seg.cpp
 *
 * History:
 *  2023/03/27  - [Qiangqiang Zhang] created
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


#include "nn_arm_common_private.h"
#include <limits.h>
#include <opencv2/opencv.hpp>
#include "yolov8_seg.h"

#define YOLOV8_SEG_MAX_OUT_NUM            (32)
#define YOLOV8_SEG_MAP_CLUT_NUM           (256)

typedef struct yolov8_seg_arm_cfg_s {
	float conf_threshold;
	int top_k;
	float nms_threshold;
	int thread_num;
	int class_num;
	int mask_num;
	int log_level;

	char output_box[MAX_STR_LEN];
	char output_mask[MAX_STR_LEN];
} yolov8_seg_arm_cfg_t;

typedef struct yolov8_seg_ctx_s {
	yolov8_seg_arm_cfg_t arm_cfg;

	void *postp_ctx;
	ea_postproc_input_t postp_input;

	nn_label_t *labels;
	uint32_t valid_num;
	ea_postproc_detection_bbox_t *result;

	int mask_w;
	int mask_h;
	uint8_t *mask_map;
} yolov8_seg_ctx_t;

EA_LOG_DEFINE_LOCAL_IN_FILE(EA_LOG_LEVEL_NOTICE);


// follow int init_color_table() in nn_arm_show_result.cpp
static int set_color_table_for_seg(ea_display_rgba_t *colors_table, int color_num)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(colors_table != NULL);
		EA_R_ASSERT(color_num <= MAX_COLOR_NUM);

		EA_R_OK(init_color_table(colors_table, color_num));

		// index_0 for invalid region, set it to Transparent
		colors_table[0].r = 0;
		colors_table[0].g = 0;
		colors_table[0].b = 0;
		colors_table[0].a = 0;
	} while (0);

	return rval;
}

static int init_yolov8_seg_post_process(nn_arm_context_t *ctx)
{
	int rval = EA_SUCCESS;
	int i = 0;
	vp_output_t *vp_output = NULL;
	yolov8_seg_ctx_t *yolov8_seg_ctx = NULL;
	yolov8_seg_arm_cfg_t *yolov8_seg_arm_cfg = NULL;
	ea_tensor_t *output_box_tensor = NULL, *output_mask_tensor = NULL;
	ea_postproc_detection_config_t yolov8_seg_postp_cfg = {0};
	ea_postproc_nn_input_info_t nn_input_info = {0};

	do {
		EA_R_ASSERT(ctx != NULL);
		yolov8_seg_ctx = (yolov8_seg_ctx_t *)ctx->nn_arm_config;
		yolov8_seg_arm_cfg = &yolov8_seg_ctx->arm_cfg;

		vp_output = (vp_output_t *)ctx->vp_output;
		EA_R_OK(get_tensor_by_name_from_output(vp_output, yolov8_seg_arm_cfg->output_box, &output_box_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, yolov8_seg_arm_cfg->output_mask, &output_mask_tensor));

		// postp_input
		yolov8_seg_ctx->postp_input.num = 2;
		yolov8_seg_ctx->postp_input.p_tensor = \
			(ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t) * yolov8_seg_ctx->postp_input.num);
		EA_R_ASSERT(yolov8_seg_ctx->postp_input.p_tensor != NULL);
		memset(yolov8_seg_ctx->postp_input.p_tensor, 0, sizeof(ea_postproc_tensor_t) * yolov8_seg_ctx->postp_input.num);

		// libpostp will automatically determine which output is box and which output is mask
		yolov8_seg_ctx->postp_input.p_tensor[0].p_buffer = (uint8_t *)ea_tensor_data(output_box_tensor);
		yolov8_seg_ctx->postp_input.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(output_box_tensor)[EA_N];
		yolov8_seg_ctx->postp_input.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(output_box_tensor)[EA_C];
		yolov8_seg_ctx->postp_input.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(output_box_tensor)[EA_H];
		yolov8_seg_ctx->postp_input.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(output_box_tensor)[EA_W];
		yolov8_seg_ctx->postp_input.p_tensor[0].pitch = ea_tensor_pitch(output_box_tensor);
		yolov8_seg_ctx->postp_input.p_tensor[0].data_format = EA_P_F32;
		yolov8_seg_ctx->postp_input.p_tensor[0].p_name = yolov8_seg_arm_cfg->output_box;

		yolov8_seg_ctx->postp_input.p_tensor[1].p_buffer = (uint8_t *)ea_tensor_data(output_mask_tensor);
		yolov8_seg_ctx->postp_input.p_tensor[1].shape[EA_P_N] = ea_tensor_shape(output_mask_tensor)[EA_N];
		yolov8_seg_ctx->postp_input.p_tensor[1].shape[EA_P_C] = ea_tensor_shape(output_mask_tensor)[EA_C];
		yolov8_seg_ctx->postp_input.p_tensor[1].shape[EA_P_H] = ea_tensor_shape(output_mask_tensor)[EA_H];
		yolov8_seg_ctx->postp_input.p_tensor[1].shape[EA_P_W] = ea_tensor_shape(output_mask_tensor)[EA_W];
		yolov8_seg_ctx->postp_input.p_tensor[1].pitch = ea_tensor_pitch(output_mask_tensor);
		yolov8_seg_ctx->postp_input.p_tensor[1].data_format = EA_P_F32;
		yolov8_seg_ctx->postp_input.p_tensor[1].p_name = yolov8_seg_arm_cfg->output_mask;

		// nn_orig_input
		yolov8_seg_postp_cfg.p_nn_orig_input_info = &nn_input_info;
		yolov8_seg_postp_cfg.nn_orig_input_info_num = 1;
		yolov8_seg_postp_cfg.p_nn_orig_input_info->shape[EA_P_N] = ea_tensor_shape(ctx->input)[EA_N];
		yolov8_seg_postp_cfg.p_nn_orig_input_info->shape[EA_P_C] = ea_tensor_shape(ctx->input)[EA_C];
		yolov8_seg_postp_cfg.p_nn_orig_input_info->shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		yolov8_seg_postp_cfg.p_nn_orig_input_info->shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];

		// yolov8_postp_cfg
		yolov8_seg_postp_cfg.postp_input = yolov8_seg_ctx->postp_input;
		yolov8_seg_postp_cfg.conf_threshold = yolov8_seg_arm_cfg->conf_threshold;
		yolov8_seg_postp_cfg.nms_threshold = yolov8_seg_arm_cfg->nms_threshold;
		yolov8_seg_postp_cfg.topk = yolov8_seg_arm_cfg->top_k;
		yolov8_seg_postp_cfg.output_normalize = 1;
		yolov8_seg_postp_cfg.class_num = yolov8_seg_arm_cfg->class_num;
		yolov8_seg_postp_cfg.log_level = yolov8_seg_arm_cfg->log_level;

		// for full map, output: 0,2,3,1 by convert--> nchw--> nhwc
		yolov8_seg_ctx->mask_h = ea_tensor_shape(output_mask_tensor)[EA_C];
		yolov8_seg_ctx->mask_w = ea_tensor_shape(output_mask_tensor)[EA_H];
		yolov8_seg_ctx->mask_map = (uint8_t *)malloc(sizeof(uint8_t) * yolov8_seg_ctx->mask_w * yolov8_seg_ctx->mask_h);
		EA_R_ASSERT(yolov8_seg_ctx->mask_map != NULL);
		memset(yolov8_seg_ctx->mask_map, 0, sizeof(uint8_t) * yolov8_seg_ctx->mask_w * yolov8_seg_ctx->mask_h);

		// yolov8 result
		yolov8_seg_ctx->result = (ea_postproc_detection_bbox_t *)malloc(YOLOV8_SEG_MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
		EA_R_ASSERT(yolov8_seg_ctx->result != NULL);
		memset(yolov8_seg_ctx->result, 0, YOLOV8_SEG_MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
		for (i = 0; i < YOLOV8_SEG_MAX_OUT_NUM; i++) {
			yolov8_seg_ctx->result[i].map.p_buffer = (uint8_t *)malloc(yolov8_seg_ctx->mask_w * yolov8_seg_ctx->mask_h * sizeof(uint8_t));
			EA_R_ASSERT(yolov8_seg_ctx->result[i].map.p_buffer != NULL);
			memset(yolov8_seg_ctx->result[i].map.p_buffer, 0, sizeof(uint8_t) * yolov8_seg_ctx->mask_w * yolov8_seg_ctx->mask_h);
			yolov8_seg_ctx->result[i].map.shape[EA_P_N] = 1;
			yolov8_seg_ctx->result[i].map.shape[EA_P_C] = 1;
			yolov8_seg_ctx->result[i].map.shape[EA_P_H] = yolov8_seg_ctx->mask_h;
			yolov8_seg_ctx->result[i].map.shape[EA_P_W] = yolov8_seg_ctx->mask_w;
			yolov8_seg_ctx->result[i].map.pitch = yolov8_seg_ctx->mask_w;
			yolov8_seg_ctx->result[i].map.data_format = EA_P_U8;
		}

		// libpostp_init
		// If enable OpenMP, 0 means setting thread_num to the number of processing cores.
		// if disable OpenMP, thread_num is invalid and the program will run in series.
		yolov8_seg_ctx->postp_ctx = ea_postp_yolov8_seg_init(&yolov8_seg_postp_cfg, yolov8_seg_arm_cfg->thread_num);
		EA_R_ASSERT(yolov8_seg_ctx->postp_ctx != NULL);
	} while (0);

	if (rval < 0) {
		if (yolov8_seg_ctx->postp_ctx) {
			ea_postp_yolov8_seg_deinit(yolov8_seg_ctx->postp_ctx);
			yolov8_seg_ctx->postp_ctx = NULL;
		}

		if (yolov8_seg_ctx->result) {
			for (i = 0; i < YOLOV8_SEG_MAX_OUT_NUM; i++) {
				if (yolov8_seg_ctx->result[i].map.p_buffer) {
					free(yolov8_seg_ctx->result[i].map.p_buffer);
					yolov8_seg_ctx->result[i].map.p_buffer = NULL;
				}
			}

			free(yolov8_seg_ctx->result);
			yolov8_seg_ctx->result = NULL;
		}

		if (yolov8_seg_ctx->mask_map) {
			free(yolov8_seg_ctx->mask_map);
			yolov8_seg_ctx->mask_map = NULL;
		}

		if (yolov8_seg_ctx->postp_input.p_tensor) {
			free(yolov8_seg_ctx->postp_input.p_tensor);
			yolov8_seg_ctx->postp_input.p_tensor = NULL;
		}
	}

	return rval;
}

static void deinit_yolov8_seg_post_process(nn_arm_context_t *ctx)
{
	int i = 0;
	yolov8_seg_ctx_t *yolov8_seg_ctx = NULL;

	if (ctx) {
		yolov8_seg_ctx = (yolov8_seg_ctx_t *)ctx->nn_arm_config;

		if (yolov8_seg_ctx->postp_ctx) {
			ea_postp_yolov8_seg_deinit(yolov8_seg_ctx->postp_ctx);
			yolov8_seg_ctx->postp_ctx = NULL;
		}

		if (yolov8_seg_ctx->result) {
			for (i = 0; i < YOLOV8_SEG_MAX_OUT_NUM; i++) {
				if (yolov8_seg_ctx->result[i].map.p_buffer) {
					free(yolov8_seg_ctx->result[i].map.p_buffer);
					yolov8_seg_ctx->result[i].map.p_buffer = NULL;
				}
			}

			free(yolov8_seg_ctx->result);
			yolov8_seg_ctx->result = NULL;
		}


		if (yolov8_seg_ctx->mask_map) {
			free(yolov8_seg_ctx->mask_map);
			yolov8_seg_ctx->mask_map = NULL;
		}

		if (yolov8_seg_ctx->postp_input.p_tensor) {
			free(yolov8_seg_ctx->postp_input.p_tensor);
			yolov8_seg_ctx->postp_input.p_tensor = NULL;
		}
	}
}

int yolov8_seg_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int ret_nnl_init = 0;
	int enable_log = 0;
	int class_num = 0;
	ea_tensor_t *output_box_tensor = NULL;
	yolov8_seg_ctx_t *yolov8_seg_ctx = NULL;
	yolov8_seg_arm_cfg_t *yolov8_seg_arm_cfg = NULL;
	ea_display_rgba_t colors_table[YOLOV8_SEG_MAP_CLUT_NUM];

	do {
		EA_R_ASSERT(ctx != NULL);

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

		yolov8_seg_ctx = (yolov8_seg_ctx_t *)malloc(sizeof(yolov8_seg_ctx_t));
		EA_R_ASSERT(yolov8_seg_ctx != NULL);
		memset(yolov8_seg_ctx, 0, sizeof(yolov8_seg_ctx_t));
		ctx->nn_arm_config = yolov8_seg_ctx;
		yolov8_seg_arm_cfg = &yolov8_seg_ctx->arm_cfg;

		if (nnl_get_integer(L, "log_level", &(yolov8_seg_arm_cfg->log_level), enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(yolov8_seg_arm_cfg->log_level);

		if (nnl_get_float(L, "conf_threshold", &(yolov8_seg_arm_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "top_k", (int *)&(yolov8_seg_arm_cfg->top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "nms_threshold", &(yolov8_seg_arm_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "class_num", (int *)&(yolov8_seg_arm_cfg->class_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "output_0", yolov8_seg_arm_cfg->output_box, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "output_1", yolov8_seg_arm_cfg->output_mask, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		// for libpostp, always set to 32
		if (nnl_get_integer(L, "mask_num", (int *)&(yolov8_seg_arm_cfg->mask_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "thread_num", (int *)&(yolov8_seg_arm_cfg->thread_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (ctx->label_count > 0) {
			EA_R_OK(get_tensor_by_name_from_output(ctx->vp_output, yolov8_seg_arm_cfg->output_box, &output_box_tensor));
			class_num = (int)ea_tensor_shape(output_box_tensor)[EA_W] - yolov8_seg_arm_cfg->mask_num - 4;
			EA_LOG_NOTICE("model class number: %d, label number:%d\n", class_num, ctx->label_count);
			if (ctx->label_count != class_num) {
				EA_LOG_ERROR("The label_count is [%d], but the class_num get from model is [%d] !\n",
							ctx->label_count, class_num);
				rval = EA_FAIL;
				break;
			}
		}

		// init libpostp
		EA_R_OK(init_yolov8_seg_post_process(ctx));

		// for seg
		EA_R_ASSERT(ctx->display != NULL);
		EA_R_OK(set_color_table_for_seg(colors_table, YOLOV8_SEG_MAP_CLUT_NUM));
		EA_R_OK(ea_display_set_256_colors_table(ctx->display, colors_table, YOLOV8_SEG_MAP_CLUT_NUM));
	} while (0);

	if (rval < 0) {
		deinit_yolov8_seg_post_process(ctx);

		if (yolov8_seg_ctx) {
			free(yolov8_seg_ctx);
			yolov8_seg_ctx = NULL;
			ctx->nn_arm_config = NULL;
		}
	}

	// always do it
	if (ret_nnl_init >= 0) {
		nnl_deinit(L);
	}

	return rval;
}

void yolov8_seg_arm_deinit(nn_arm_context_t *ctx)
{
	if (ctx) {
		deinit_yolov8_seg_post_process(ctx);

		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
	}

	EA_LOG_NOTICE("yolov8_seg_arm_deinit\n");
}

int yolov8_seg_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	yolov8_seg_ctx_t *yolov8_seg_ctx = NULL;
	yolov8_seg_arm_cfg_t *yolov8_seg_arm_cfg = NULL;
	ea_tensor_t *output_box_tensor = NULL;
	ea_tensor_t *output_mask_tensor = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);
		(void)label_count;

		yolov8_seg_ctx = (yolov8_seg_ctx_t *)ctx->nn_arm_config;
		yolov8_seg_arm_cfg = &yolov8_seg_ctx->arm_cfg;

		// The case for changing the input address at runtime
		EA_R_OK(get_tensor_by_name_from_output(vp_output, yolov8_seg_arm_cfg->output_box, &output_box_tensor));
		EA_R_OK(ea_tensor_sync_cache(output_box_tensor, EA_VP, EA_CPU));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, yolov8_seg_arm_cfg->output_mask, &output_mask_tensor));
		EA_R_OK(ea_tensor_sync_cache(output_mask_tensor, EA_VP, EA_CPU));
		for (i = 0; i < yolov8_seg_ctx->postp_input.num; i++) {
			// output_box
			if (strncmp(yolov8_seg_ctx->postp_input.p_tensor[i].p_name, yolov8_seg_arm_cfg->output_box,
					strlen(yolov8_seg_arm_cfg->output_box)) == 0) {
				yolov8_seg_ctx->postp_input.p_tensor[i].p_buffer = (uint8_t *)ea_tensor_data(output_box_tensor);
			// out_put mask
			} else if(strncmp(yolov8_seg_ctx->postp_input.p_tensor[i].p_name, yolov8_seg_arm_cfg->output_mask,
					strlen(yolov8_seg_arm_cfg->output_mask)) == 0) {
				yolov8_seg_ctx->postp_input.p_tensor[i].p_buffer = (uint8_t *)ea_tensor_data(output_mask_tensor);
			} else {
				EA_LOG_ERROR("For nn_arm_yolov8_seg, cannot match output ! \n");
			}
		}

		EA_R_OK(ea_postp_yolov8_seg(yolov8_seg_ctx->postp_ctx, &yolov8_seg_ctx->postp_input, YOLOV8_SEG_MAX_OUT_NUM,
			yolov8_seg_ctx->result, &yolov8_seg_ctx->valid_num));
		yolov8_seg_ctx->labels = labels;
	} while (0);

	return rval;
}

static int merge_yolov8_seg_map(yolov8_seg_ctx_t *yolov8_seg_ctx)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0, class_idx = 0;
	int h = 0, w = 0;
	uint8_t *map_buf_addr = NULL;
	ea_postproc_detection_bbox_t *yolov8_seg_result = NULL;

	do {
		EA_R_ASSERT(yolov8_seg_ctx != NULL);
		if (yolov8_seg_ctx->valid_num <= 0) {
			break;
		}
		yolov8_seg_result = (ea_postproc_detection_bbox_t *)yolov8_seg_ctx->result;

		// Merge map, CLUT index_0 is transparent
		memset(yolov8_seg_ctx->mask_map, 0, yolov8_seg_ctx->mask_w * yolov8_seg_ctx->mask_h * sizeof(uint8_t));
		for (i = 0; i < yolov8_seg_ctx->valid_num; i++) {
			class_idx = yolov8_seg_result[i].id + 1;
			EA_R_ASSERT((class_idx <= UCHAR_MAX) && (class_idx < YOLOV8_SEG_MAP_CLUT_NUM));
			map_buf_addr = (uint8_t *)yolov8_seg_result[i].map.p_buffer;
			for (h = 0; h < yolov8_seg_ctx->mask_h; h++) {
				for (w = 0; w < yolov8_seg_ctx->mask_w; w++) {
					if (map_buf_addr[h * yolov8_seg_ctx->mask_w + w] == 1) {
						// 0 is invalid, the class_idx in merged_mask_map is (label_id + 1)
						yolov8_seg_ctx->mask_map[h * yolov8_seg_ctx->mask_w + w] = class_idx;
					}
				}
			}
		}
		EA_R_BREAK();
	} while (0);

	return rval;
}

static int draw_yolov8_seg(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	uint32_t i = 0;
	nn_arm_context_t *ctx = NULL;
	yolov8_seg_ctx_t *yolov8_seg_ctx = NULL;
	ea_postproc_detection_bbox_t *yolov8_seg_result = NULL;

	int color = 0;
	int thickness = 2;
	int font_face = cv::FONT_HERSHEY_SIMPLEX;
	float font_scale = 1.0f;
	char text[MAX_STR_LEN + 22];

	do {
		EA_R_ASSERT(buffer != NULL);
		EA_R_ASSERT(arg != NULL);
		EA_R_ASSERT(rotate_type == 0);

		ctx = (nn_arm_context_t *)arg;
		yolov8_seg_ctx = (yolov8_seg_ctx_t *)ctx->nn_arm_config;
		yolov8_seg_result = (ea_postproc_detection_bbox_t *)yolov8_seg_ctx->result;
		if (yolov8_seg_ctx->valid_num <= 0) {
			break;
		}

		/* For segmentation */
		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);
		cv::Mat src_img(yolov8_seg_ctx->mask_h, yolov8_seg_ctx->mask_w, CV_8UC1, yolov8_seg_ctx->mask_map, yolov8_seg_ctx->mask_w);
		cv::resize(src_img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);

		/* For detected bbox */
		for (i = 0; i < yolov8_seg_ctx->valid_num; i++) {
			color = yolov8_seg_result[i].id + 1;  // Keep the color consistent with mask_map

			// bbox
			cv::Point pt_1(yolov8_seg_result[i].box.x_start * w, yolov8_seg_result[i].box.y_start * h);
			cv::Point pt_2(yolov8_seg_result[i].box.x_end * w, yolov8_seg_result[i].box.y_end * h);
			cv::rectangle(dst_img, pt_1, pt_2, cv::Scalar(color), thickness, cv::LINE_4, 0);

			// for text
			memset(text, 0, sizeof(char) * (MAX_STR_LEN + 22));
			if (yolov8_seg_ctx->labels) { // compatible without label_file
				snprintf(text, MAX_STR_LEN + 22, "%s score:%.2f",
					yolov8_seg_ctx->labels[yolov8_seg_result[i].id].label, yolov8_seg_result[i].score);
			} else {
				snprintf(text, MAX_STR_LEN + 22, "%d score:%.2f", yolov8_seg_result[i].id, yolov8_seg_result[i].score);
			}
			cv::Point bot_left(yolov8_seg_result[i].box.x_start * w, yolov8_seg_result[i].box.y_start * h - thickness);
			cv::putText(dst_img, text, bot_left, font_face, font_scale, color, thickness, cv::LINE_4, 0);
		}
	} while (0);

	return rval;
}

static int save_yolov8_seg_result_to_txt(yolov8_seg_ctx_t *yolov8_seg_ctx, char *img_file_name, int f_result)
{
	int rval = EA_SUCCESS;
	int i = 0, h = 0, w = 0, valid_det_num = 0;
	char text[MAX_STR_LEN];
	size_t ret;
	ea_postproc_detection_bbox_t *yolov8_seg_result = NULL;

	do {
		EA_R_ASSERT(yolov8_seg_ctx != NULL);
		EA_R_ASSERT(img_file_name != NULL);
		EA_R_ASSERT(f_result > 0);

		yolov8_seg_result = yolov8_seg_ctx->result;
		valid_det_num = yolov8_seg_ctx->valid_num;

		// file name
		memset(text, 0, MAX_STR_LEN);
		snprintf(text, MAX_STR_LEN, "===> Input file: %s\n", img_file_name);
		ret = write(f_result, text, strlen(text));
		if (ret != strlen(text)) {
			EA_LOG_ERROR("save img_file_name to txt file error.\n");
			rval = EA_FAIL;
			break;
		}

		// det_num
		memset(text, 0, MAX_STR_LEN);
		snprintf(text, MAX_STR_LEN, "valid_det_count: %d\n", valid_det_num);
		ret = write(f_result, text, strlen(text));
		if (ret != strlen(text)) {
			EA_LOG_ERROR("save det_num to txt file error.\n");
			rval = EA_FAIL;
			break;
		}

		// detected object
		for (i = 0; i < valid_det_num; i++) {
			memset(text, 0, MAX_STR_LEN);
			snprintf(text, MAX_STR_LEN,
				"id: %d, score: %f, x_min: %f, y_min: %f, x_max: %f, y_max: %f\n",
				yolov8_seg_result[i].id,
				yolov8_seg_result[i].score,
				yolov8_seg_result[i].box.x_start,
				yolov8_seg_result[i].box.y_start,
				yolov8_seg_result[i].box.x_end,
				yolov8_seg_result[i].box.y_end);
			ret = write(f_result, text, strlen(text));
			if (ret != strlen(text)) {
				EA_LOG_ERROR("save bbox to txt file error.\n");
				rval = EA_FAIL;
				break;
			}
		}

		// Add map
		for (h = 0; h < yolov8_seg_ctx->mask_h; h++) {
			EA_R_ASSERT(MAX_STR_LEN > yolov8_seg_ctx->mask_w);
			memset(text, 0, MAX_STR_LEN);
			for (w = 0; w < yolov8_seg_ctx->mask_w; w++) {
				snprintf(text + w, MAX_STR_LEN, "%u", yolov8_seg_ctx->mask_map[h * yolov8_seg_ctx->mask_w + w]);
			}
			snprintf(text + yolov8_seg_ctx->mask_w, MAX_STR_LEN, "\n");

			ret = write(f_result, text, strlen(text));
			EA_R_ASSERT(ret == (size_t)yolov8_seg_ctx->mask_w + 1);
		}
		EA_R_BREAK();

		// Add line_break
		ret = write(f_result, "\n", 1);
		if (ret != 1) {
			EA_LOG_ERROR("save line_break to txt file error.\n");
			rval = EA_FAIL;
			break;
		}

		fsync(f_result);
	} while (0);

	return rval;
}

int yolov8_seg_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	yolov8_seg_ctx_t *yolov8_seg_ctx = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		yolov8_seg_ctx = (yolov8_seg_ctx_t *)ctx->nn_arm_config;

		EA_R_OK(merge_yolov8_seg_map(yolov8_seg_ctx));

		EA_R_OK(ea_display_set_256_colors_image_with_cb(ctx->display, &draw_yolov8_seg, ctx));

		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			EA_R_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts));
		} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
			EA_R_OK(ea_display_refresh(ctx->display, (void *)tensor));
		} else {
			EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
		}

		// For file mode, it will save detection results to txt when result.txt is specified.
		if (ctx->in_mode == NN_ARM_RUN_FILE_MODE && ctx->f_result > 0) {
			EA_R_OK(save_yolov8_seg_result_to_txt(yolov8_seg_ctx, ctx->file_path, ctx->f_result));
		}
	} while (0);

	return rval;
}
