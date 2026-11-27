/*******************************************************************************
 * fastsam.cpp
 *
 * History:
 *  2024/02/27  - [Ying-Jie Xue] created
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

#include <opencv2/opencv.hpp>

#include "nn_arm_common_private.h"
#include "fastsam.h"

#define FASTSAM_MAX_COLOR_NUM              (256)
#define FASTSAM_OUTPUT0_LOCAL_NUMBER       (5)
#define FASTSAM_OUTPUT0_SCORE_OFFSET       (4)

typedef struct draw_map_s {
	uint8_t *mask_map;
	int mask_w;
	int mask_h;
} draw_map_t;

typedef struct fastsam_arm_cfg_s {
	float conf_threshold;
	int top_k;
	float nms_threshold;
	int mask_num;
	int log_level;

	char output_0[MAX_STR_LEN];
	char output_1[MAX_STR_LEN];
} fastsam_arm_cfg_t;

typedef struct fastsam_ctx_s {
	ea_postproc_input_t postproc_input;
	ea_tensor_t *output0_tensor;
	ea_tensor_t *output1_tensor;
	ea_postproc_detection_bbox_t *bbox;
	void *fastsam_postproc_ctx;
	fastsam_arm_cfg_t *arm_cfg;
} fastsam_ctx_t;

static draw_map_t draw_map;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int init_fastsam_post_process(nn_arm_context_t *ctx, fastsam_ctx_t *fastsam_ctx)
{
	int rval = EA_SUCCESS;
	fastsam_arm_cfg_t *fastsam_cfg = (fastsam_arm_cfg_t *)fastsam_ctx->arm_cfg;
	ea_postproc_detection_config_t postproc_cfg;
	ea_postproc_nn_input_info_t nn_input_info;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(fastsam_ctx != NULL);
		memset(&postproc_cfg, 0, sizeof(ea_postproc_detection_config_t));
		postproc_cfg.conf_threshold = fastsam_cfg->conf_threshold;
		postproc_cfg.nms_threshold = fastsam_cfg->nms_threshold;
		postproc_cfg.topk = fastsam_cfg->top_k;
		postproc_cfg.output_normalize = 1;
		postproc_cfg.log_level = fastsam_cfg->log_level;

		memset(&nn_input_info, 0, sizeof(ea_postproc_nn_input_info_t));
		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];

		postproc_cfg.p_nn_orig_input_info = &nn_input_info;
		postproc_cfg.nn_orig_input_info_num = 1;

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, fastsam_cfg->output_0, &fastsam_ctx->output0_tensor));
		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, fastsam_cfg->output_1, &fastsam_ctx->output1_tensor));

		fastsam_ctx->postproc_input.num = 2;
		fastsam_ctx->postproc_input.p_tensor = (ea_postproc_tensor_t *)malloc(fastsam_ctx->postproc_input.num * sizeof(ea_postproc_tensor_t));
		memset(fastsam_ctx->postproc_input.p_tensor, 0, sizeof(ea_postproc_tensor_t));

		if (ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_W] - ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_W] == FASTSAM_OUTPUT0_LOCAL_NUMBER) {
			fastsam_ctx->postproc_input.p_tensor[0].p_name = fastsam_cfg->output_0;
			fastsam_ctx->postproc_input.p_tensor[0].data_format = EA_P_F32;
			fastsam_ctx->postproc_input.p_tensor[0].pitch = ea_tensor_pitch(fastsam_ctx->output0_tensor);
			fastsam_ctx->postproc_input.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_N]; // 1
			fastsam_ctx->postproc_input.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_C]; // 1
			fastsam_ctx->postproc_input.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_H]; // 21536
			fastsam_ctx->postproc_input.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_W]; // 37
			fastsam_ctx->postproc_input.p_tensor[1].p_name = fastsam_cfg->output_1;
			fastsam_ctx->postproc_input.p_tensor[1].data_format = EA_P_F32;
			fastsam_ctx->postproc_input.p_tensor[1].pitch = ea_tensor_pitch(fastsam_ctx->output1_tensor);
			fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_N] = ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_N]; // 1
			fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_C] = ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_C]; // 256
			fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_H] = ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_H]; // 256
			fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_W] = ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_W]; // 32
		} else if (ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_W] - ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_W] == FASTSAM_OUTPUT0_LOCAL_NUMBER) {
			fastsam_ctx->postproc_input.p_tensor[0].p_name = fastsam_cfg->output_1;
			fastsam_ctx->postproc_input.p_tensor[0].data_format = EA_P_F32;
			fastsam_ctx->postproc_input.p_tensor[0].pitch = ea_tensor_pitch(fastsam_ctx->output1_tensor);
			fastsam_ctx->postproc_input.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_N]; // 1
			fastsam_ctx->postproc_input.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_C]; // 1
			fastsam_ctx->postproc_input.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_H]; // 21536
			fastsam_ctx->postproc_input.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_W]; // 37
			fastsam_ctx->postproc_input.p_tensor[1].p_name = fastsam_cfg->output_0;
			fastsam_ctx->postproc_input.p_tensor[1].data_format = EA_P_F32;
			fastsam_ctx->postproc_input.p_tensor[1].pitch = ea_tensor_pitch(fastsam_ctx->output0_tensor);
			fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_N] = ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_N]; // 1
			fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_C] = ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_C]; // 256
			fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_H] = ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_H]; // 256
			fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_W] = ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_W]; // 32
		} else {
			EA_LOG_ERROR("FastSAM post-processing input tensor dimension error, please check if it is transposed or reshaped.\n");
			EA_LOG_NOTICE("If using the FastSAM post-processing function, the bbox tensor dimension should be transposed to 0,1,3,2; \
						The map tensor dimension should be transposed as 0,2,3,1.\n");
			rval = EA_FAIL;
			break;
		}

		postproc_cfg.postp_input = fastsam_ctx->postproc_input;
		fastsam_ctx->fastsam_postproc_ctx = ea_postp_fastsam_init(&postproc_cfg);
		RVAL_ASSERT(fastsam_ctx->fastsam_postproc_ctx != NULL);
		fastsam_ctx->bbox = (ea_postproc_detection_bbox_t *)malloc(fastsam_cfg->top_k * sizeof(ea_postproc_detection_bbox_t));
		EA_R_ASSERT(fastsam_ctx->bbox != NULL);
		memset(fastsam_ctx->bbox, 0, fastsam_cfg->top_k * sizeof(ea_postproc_detection_bbox_t));

		for (int i = 0; i < fastsam_cfg->top_k; i++) {
			fastsam_ctx->bbox[i].map.p_buffer = (int *)malloc(fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_H]
						* fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_W] * sizeof(int));
			RVAL_ASSERT(fastsam_ctx->bbox[i].map.p_buffer != NULL);
			memset(fastsam_ctx->bbox[i].map.p_buffer, 0, HFNET_DESCRIPTOR_SIZE * sizeof(int));
		}

		ctx->result = (fastsam_result_t *)malloc(sizeof(fastsam_result_t));
		RVAL_ASSERT(ctx->result != NULL);
		memset(ctx->result, 0, sizeof(fastsam_result_t));
		ctx->nn_arm_config = fastsam_ctx;

		draw_map.mask_map = (uint8_t *)malloc(sizeof(uint8_t) * fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_H] *
					fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_C]);
		EA_R_ASSERT(draw_map.mask_map != NULL);
		memset(draw_map.mask_map, 0, fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_C] *
					fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_H] * sizeof(uint8_t));
	} while (0);

	if (rval < 0) {
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
		if (fastsam_ctx->bbox != NULL) {
			for (int i = 0; i < fastsam_cfg->top_k; i++) {
				if (fastsam_ctx->bbox[i].map.p_buffer != NULL) {
					free(fastsam_ctx->bbox[i].map.p_buffer);
					fastsam_ctx->bbox[i].map.p_buffer = NULL;
				}
			}
			free(fastsam_ctx->bbox);
			fastsam_ctx->bbox = NULL;
		}
		if (fastsam_ctx->fastsam_postproc_ctx != NULL) {
			ea_postp_fastsam_deinit(fastsam_ctx->fastsam_postproc_ctx);
			fastsam_ctx->fastsam_postproc_ctx = NULL;
		}
		if (fastsam_ctx->postproc_input.p_tensor != NULL) {
			free(fastsam_ctx->postproc_input.p_tensor);
			fastsam_ctx->postproc_input.p_tensor = NULL;
		}
		if (draw_map.mask_map) {
			free(draw_map.mask_map);
			draw_map.mask_map = NULL;
		}
	}

	return rval;
}

static void deinit_fastsam_post_process(nn_arm_context_t *ctx, fastsam_ctx_t *fastsam_ctx)
{
	if (ctx->result) {
		free(ctx->result);
		ctx->result = NULL;
	}
	if (fastsam_ctx != NULL) {
		if (fastsam_ctx->bbox != NULL) {
			for (int i = 0; i < fastsam_ctx->arm_cfg->top_k; i++) {
				if (fastsam_ctx->bbox[i].map.p_buffer != NULL) {
					free(fastsam_ctx->bbox[i].map.p_buffer);
					fastsam_ctx->bbox[i].map.p_buffer = NULL;
				}
			}
			free(fastsam_ctx->bbox);
			fastsam_ctx->bbox = NULL;
		}
		if (fastsam_ctx->fastsam_postproc_ctx != NULL) {
			ea_postp_fastsam_deinit(fastsam_ctx->fastsam_postproc_ctx);
			fastsam_ctx->fastsam_postproc_ctx = NULL;
		}
		if (fastsam_ctx->postproc_input.p_tensor != NULL) {
			free(fastsam_ctx->postproc_input.p_tensor);
			fastsam_ctx->postproc_input.p_tensor = NULL;
		}
	}
	if (draw_map.mask_map) {
		free(draw_map.mask_map);
		draw_map.mask_map = NULL;
	}
}



int fastsam_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	int log_level = 0;
	int ret_nnl_init = 0;
	fastsam_arm_cfg_t *fastsam_cfg = NULL;
	fastsam_ctx_t *fastsam_ctx = NULL;
	ea_display_rgba_t colors_table[FASTSAM_MAX_COLOR_NUM];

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

		fastsam_cfg = (fastsam_arm_cfg_t *)malloc(sizeof(fastsam_arm_cfg_t));
		if (fastsam_cfg == NULL) {
			EA_LOG_ERROR("create fastsam_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(fastsam_cfg, 0, sizeof(fastsam_arm_cfg_t));

		fastsam_cfg->log_level = log_level;

		if (nnl_get_float(L, "conf_threshold", &(fastsam_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "top_k", (int *)&(fastsam_cfg->top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_threshold", &(fastsam_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "mask_num", (int *)&(fastsam_cfg->mask_num), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "output_0", fastsam_cfg->output_0, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "output_1", fastsam_cfg->output_1, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		fastsam_ctx = (fastsam_ctx_t *)malloc(sizeof(fastsam_ctx_t));
		EA_R_ASSERT(fastsam_ctx != NULL);
		memset(fastsam_ctx, 0, sizeof(fastsam_ctx_t));
		fastsam_ctx->arm_cfg = fastsam_cfg;
		EA_R_OK(init_fastsam_post_process(ctx, fastsam_ctx));

		EA_R_ASSERT(ctx->display != NULL);
		RVAL_OK(init_color_table(colors_table, FASTSAM_MAX_COLOR_NUM));
		RVAL_OK(ea_display_set_256_colors_table(ctx->display, colors_table, FASTSAM_MAX_COLOR_NUM));
	} while (0);

	if (rval < 0) {
		if (fastsam_ctx != NULL) {
			deinit_fastsam_post_process(ctx, fastsam_ctx);
			if (fastsam_ctx != NULL) {
				free(fastsam_ctx);
				fastsam_ctx = NULL;
			}
		}
		if (fastsam_cfg) {
			free(fastsam_cfg);
			fastsam_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
	}

	if (ret_nnl_init >= 0) {
		nnl_deinit(L);
	}

	return rval;
}

void fastsam_arm_deinit(nn_arm_context_t *ctx)
{
	fastsam_ctx_t *fastsam_ctx = NULL;
	if (ctx) {
		fastsam_ctx = (fastsam_ctx_t *) ctx->nn_arm_config;
		if (fastsam_ctx != NULL) {
			deinit_fastsam_post_process(ctx, fastsam_ctx);
			if (fastsam_ctx->arm_cfg) {
				free(fastsam_ctx->arm_cfg);
				fastsam_ctx->arm_cfg = NULL;
			}
		}
		free(fastsam_ctx);
		fastsam_ctx = NULL;
	}

	EA_LOG_NOTICE("fastsam_arm_deinit\n");
}

int fastsam_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	uint8_t *output0_addr = NULL;
	float *float_output1_addr = NULL;
	fastsam_ctx_t *fastsam_ctx = NULL;
	fastsam_arm_cfg_t *fastsam_cfg = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		(void)labels;
		(void)label_count;

		fastsam_ctx = (fastsam_ctx_t *)ctx->nn_arm_config;
		fastsam_cfg = (fastsam_arm_cfg_t *)fastsam_ctx->arm_cfg;

		RVAL_OK(get_tensor_by_name_from_output(vp_output, fastsam_cfg->output_0, &fastsam_ctx->output0_tensor));
		RVAL_OK(ea_tensor_sync_cache(fastsam_ctx->output0_tensor, EA_VP, EA_CPU));
		RVAL_OK(get_tensor_by_name_from_output(vp_output, fastsam_cfg->output_1, &fastsam_ctx->output1_tensor));
		RVAL_OK(ea_tensor_sync_cache(fastsam_ctx->output1_tensor, EA_VP, EA_CPU));

		if (ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_W] - ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_W] == FASTSAM_OUTPUT0_LOCAL_NUMBER) {
			output0_addr = (uint8_t *)ea_tensor_data(fastsam_ctx->output0_tensor);
			float_output1_addr = (float *)ea_tensor_data(fastsam_ctx->output1_tensor);
		} else if (ea_tensor_shape(fastsam_ctx->output1_tensor)[EA_W] - ea_tensor_shape(fastsam_ctx->output0_tensor)[EA_W] == FASTSAM_OUTPUT0_LOCAL_NUMBER) {
			output0_addr = (uint8_t *)ea_tensor_data(fastsam_ctx->output1_tensor);
			float_output1_addr = (float *)ea_tensor_data(fastsam_ctx->output0_tensor);
		} else {
			EA_LOG_ERROR("FastSAM post-processing input tensor dimension error, please check if it is transposed or reshaped.\n");
			EA_LOG_NOTICE("If using the FastSAM post-processing function, the bbox tensor dimension should be transposed to 0,1,3,2; \
						The map tensor dimension should be transposed as 0,2,3,1.\n");
			rval = EA_FAIL;
			break;
		}

		fastsam_ctx->postproc_input.p_tensor[0].p_buffer = output0_addr;
		fastsam_ctx->postproc_input.p_tensor[1].p_buffer = float_output1_addr;

		draw_map.mask_w = fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_H];
		draw_map.mask_h = fastsam_ctx->postproc_input.p_tensor[1].shape[EA_P_C];
		memset(draw_map.mask_map, 0, draw_map.mask_w * draw_map.mask_h * sizeof(uint8_t));
		RVAL_OK(ea_postp_fastsam(fastsam_ctx->fastsam_postproc_ctx, &fastsam_ctx->postproc_input, draw_map.mask_map, fastsam_ctx->bbox));
	} while (0);

	return rval;
}

static int draw_fastsam_segmentation_map(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(buffer != NULL);
		RVAL_ASSERT(arg != NULL);
		RVAL_ASSERT(rotate_type == 0);

		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);

		cv::Mat src_img(draw_map.mask_h, draw_map.mask_w, CV_8UC1, draw_map.mask_map, draw_map.mask_w);
		cv::resize(src_img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

int fastsam_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(ctx != NULL);

		RVAL_OK(ea_display_set_256_colors_image_with_cb(ctx->display, &draw_fastsam_segmentation_map, ctx));

		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			RVAL_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)0));
		} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
			RVAL_OK(ea_display_refresh(ctx->display, (void *)tensor));
		} else {
			EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
		}
	} while (0);

	return rval;
}
