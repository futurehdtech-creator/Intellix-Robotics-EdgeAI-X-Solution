/*******************************************************************************
 * yolop.cpp
 *
 * History:
 *  2024/08/08  - [Sikun Liu] created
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

#include "core/ea_log.h"
#include "core/ea_tensor.h"
#include "nn_arm_common_private.h"
#include "nn_arm_result.h"
#include <opencv2/opencv.hpp>
#include "yolop.h"

#define DETECT_CLASS					"CAR"
#define DETECT_ID						3
#define LANE_LANE_ID					1
#define DRIVE_AREA_ID					2

#ifndef EPSILON
#define EPSILON (1e-6)
#endif

#define YOLO_FEATURE_MAP_NUM		(3)
#define YOLO_ANCHOR_NUM				(18)

typedef struct nnl_yolop_arm_cfg_s {
	uint32_t use_multi_cls;
	uint32_t top_k;
	int batch;
	int channel;
	int height;
	int width;
	float conf_threshold;
	float nms_threshold;

	int feature_map_num;

	char feature_map_32[MAX_STR_LEN];
	char feature_map_16[MAX_STR_LEN];
	char feature_map_8[MAX_STR_LEN];

	uint32_t anchor_num;
	float *anchors;

	char drive_area_seg_name[MAX_STR_LEN];
	char lane_line_seg_name[MAX_STR_LEN];
} nnl_yolop_arm_cfg_t;

typedef struct yolop_ctx_s {
	ea_postproc_input_t postproc_input_det;
	void *yolop_postproc_det_ctx;
	ea_postproc_input_map_t *postp_input_map_seg;
	ea_postproc_input_t postproc_input_seg;
	void *yolop_postproc_seg_ctx;

	ea_tensor_t *output_tensor_map32;
	ea_tensor_t *output_tensor_map16;
	ea_tensor_t *output_tensor_map8;
	ea_tensor_t *output_tensor_drive_area;
	ea_tensor_t *output_tensor_line_seg;

	ea_postproc_detection_bbox_t *bbox;
	ea_postproc_segmentation_map_t drive_area;
	ea_postproc_segmentation_map_t line_seg;
	nnl_yolop_arm_cfg_t *arm_cfg;
	int orig_input_w;
	int orig_input_h;
} yolop_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int set_color_table_for_seg(ea_display_rgba_t *colors_table, int color_num)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(colors_table != NULL);

		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);

		/* class #0, Transparent */
		colors_table[0].r = 0;
		colors_table[0].g = 0;
		colors_table[0].b = 0;
		colors_table[0].a = 0;

		/* seg class lane line, BLUE */
		colors_table[1].r = 0;
		colors_table[1].g = 0;
		colors_table[1].b = 255;
		colors_table[1].a = 96;

		/* seg class drive area, GREEN */
		colors_table[2].r = 0;
		colors_table[2].g = 255;
		colors_table[2].b = 0;
		colors_table[2].a = 96;

		/* det class car, WHITE */
		colors_table[3].r = 255;
		colors_table[3].g = 255;
		colors_table[3].b = 255;
		colors_table[3].a = 143;

	} while (0);

	return rval;
}

static int get_yolop_seg_postp_input_tensor_idx(ea_postproc_input_map_t *postp_input_map,
	ea_postproc_yolop_seg_input_type_t input_type, uint32_t *input_index)
{
	int rval = EA_SUCCESS;
	int i = 0, find_flag = 0;

	do {
		for (i = 0; i < EA_P_YOLOP_SEG_INPUT_NUM; i++) {
			if (input_type == postp_input_map[i].type) {
				*input_index = postp_input_map[i].index;
				find_flag = 1;
				break;
			}
		}

		if (find_flag == 0) {
			EA_LOG_ERROR("Unknown input_type in yolop seg head !\n");
		}
	} while (0);

	return rval;
}

int yolop_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	int log_level = 0;
	nnl_yolop_arm_cfg_t *yolop_cfg = NULL;
	yolop_ctx_t *yolop_ctx = NULL;
	ea_display_rgba_t colors_table[4] = {0};
	yolop_result_t *yolop_result = NULL;
	ea_tensor_t *drive_area_mask = NULL;
	ea_tensor_t *lane_line_mask = NULL;
	size_t shape[4] = {0};
	const size_t *tensor_shape = NULL;
	int w = 0, h = 0;
	ea_postproc_nn_input_info_t nn_input_info;
	ea_postproc_input_map_t *postp_input_map_seg = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);

		yolop_ctx = (yolop_ctx_t *)malloc(sizeof(yolop_ctx_t));
		if (yolop_ctx == NULL) {
			EA_LOG_ERROR("create yolop_ctx failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(yolop_ctx, 0, sizeof(yolop_ctx_t));
		ctx->nn_arm_config = yolop_ctx;

		yolop_cfg = (nnl_yolop_arm_cfg_t *)malloc(sizeof(nnl_yolop_arm_cfg_t));
		if (yolop_cfg == NULL) {
			EA_LOG_ERROR("create yolop_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(yolop_cfg, 0, sizeof(nnl_yolop_arm_cfg_t));
		yolop_ctx->arm_cfg = yolop_cfg;

		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua_file param is NULL!\n");
			rval = EA_FAIL;
			break;
		}

		if (nnl_init(&L, lua_file) < 0) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "log_level", (int *)&log_level, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(log_level);

		yolop_cfg->anchor_num = YOLO_ANCHOR_NUM;
		yolop_cfg->feature_map_num = YOLO_FEATURE_MAP_NUM;

		if (nnl_get_integer(L, "top_k", (int *)&(yolop_cfg->top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "conf_threshold", &(yolop_cfg->conf_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((yolop_cfg->conf_threshold < EPSILON) || ((yolop_cfg->conf_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("conf_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				yolop_cfg->conf_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_float(L, "nms_threshold", &(yolop_cfg->nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if ((yolop_cfg->nms_threshold < EPSILON) || ((yolop_cfg->nms_threshold - 1.0f) > EPSILON)) {
			EA_LOG_ERROR("nms_threshold(%f) should be in range (0.0 ~ 1.0)\n",
				yolop_cfg->nms_threshold);
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "feature_map_32", &(yolop_cfg->feature_map_32[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "feature_map_16", &(yolop_cfg->feature_map_16[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "feature_map_8", &(yolop_cfg->feature_map_8[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		yolop_cfg->anchors = (float *)malloc(yolop_cfg->anchor_num * sizeof(float));
		if (nnl_get_arrary_float(L, "anchors_value", yolop_cfg->anchor_num,
			yolop_cfg->anchors, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "drive_area_seg_name", &(yolop_cfg->drive_area_seg_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_str(L, "lane_line_seg_name", &(yolop_cfg->lane_line_seg_name[0]), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("yolop postprocess not support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}
		EA_R_ASSERT(ctx->display != NULL);
		RVAL_OK(set_color_table_for_seg(colors_table, 4));
		RVAL_OK(ea_display_set_256_colors_table(ctx->display, colors_table, 4));

		ea_postproc_detection_config_t yolop_postproc_cfg_det;
		memset(&yolop_postproc_cfg_det, 0, sizeof(ea_postproc_detection_config_t));
		yolop_postproc_cfg_det.conf_threshold = yolop_cfg->conf_threshold;
		yolop_postproc_cfg_det.nms_threshold = yolop_cfg->nms_threshold;
		yolop_postproc_cfg_det.topk = yolop_cfg->top_k;
		yolop_postproc_cfg_det.class_num = 1;

		yolop_ctx->postproc_input_det.p_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t)*3);
		EA_R_ASSERT(yolop_ctx->postproc_input_det.p_tensor != NULL);
		memset(yolop_ctx->postproc_input_det.p_tensor, 0, sizeof(ea_postproc_tensor_t)*3);

		yolop_ctx->bbox = (ea_postproc_detection_bbox_t *)malloc(MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));
		EA_R_ASSERT(yolop_ctx->bbox != NULL);
		memset(yolop_ctx->bbox, 0, MAX_OUT_NUM * sizeof(ea_postproc_detection_bbox_t));

		ctx->result = (yolop_result_t *)malloc(sizeof(yolop_result_t));
		EA_R_ASSERT(ctx->result != NULL);
		memset(ctx->result, 0, sizeof(yolop_result_t));

		ea_postproc_detection_config_t yolop_postproc_cfg_seg;
		memset(&yolop_postproc_cfg_seg, 0, sizeof(ea_postproc_detection_config_t));

		yolop_ctx->postproc_input_seg.p_tensor = (ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t) * EA_P_YOLOP_SEG_INPUT_NUM);
		EA_R_ASSERT(yolop_ctx->postproc_input_seg.p_tensor != NULL);
		memset(yolop_ctx->postproc_input_seg.p_tensor, 0, sizeof(ea_postproc_tensor_t)*EA_P_YOLOP_SEG_INPUT_NUM);
		yolop_ctx->postp_input_map_seg = (ea_postproc_input_map_t *)malloc(sizeof(ea_postproc_input_map_t) * EA_P_YOLOP_SEG_INPUT_NUM);
		EA_R_ASSERT(yolop_ctx->postp_input_map_seg != NULL);
		memset(yolop_ctx->postp_input_map_seg, 0, sizeof(ea_postproc_input_map_t) * EA_P_YOLOP_SEG_INPUT_NUM);
		postp_input_map_seg = yolop_ctx->postp_input_map_seg;

		nn_input_info.p_in_port_name = yolop_cfg->feature_map_8;
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ctx->input)[EA_W];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ctx->input)[EA_H];
		yolop_ctx->orig_input_h = ea_tensor_shape(ctx->input)[EA_H];
		yolop_ctx->orig_input_w = ea_tensor_shape(ctx->input)[EA_W];
		yolop_postproc_cfg_det.p_nn_orig_input_info = &nn_input_info;
		yolop_postproc_cfg_det.nn_orig_input_info_num = 1;
		yolop_postproc_cfg_seg.p_nn_orig_input_info = &nn_input_info;
		yolop_postproc_cfg_seg.nn_orig_input_info_num = 1;

		yolop_ctx->postproc_input_det.num = 3;
		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, yolop_cfg->feature_map_32, &yolop_ctx->output_tensor_map32));
		yolop_ctx->postproc_input_det.p_tensor[0].p_name = yolop_cfg->feature_map_32;
		yolop_ctx->postproc_input_det.p_tensor[0].data_format = EA_P_F32;
		yolop_ctx->postproc_input_det.p_tensor[0].pitch = ea_tensor_pitch(yolop_ctx->output_tensor_map32);
		yolop_ctx->postproc_input_det.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(yolop_ctx->output_tensor_map32)[EA_N];
		yolop_ctx->postproc_input_det.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(yolop_ctx->output_tensor_map32)[EA_C];
		yolop_ctx->postproc_input_det.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(yolop_ctx->output_tensor_map32)[EA_H];
		yolop_ctx->postproc_input_det.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(yolop_ctx->output_tensor_map32)[EA_W];

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, yolop_cfg->feature_map_16, &yolop_ctx->output_tensor_map16));
		yolop_ctx->postproc_input_det.p_tensor[1].p_name = yolop_cfg->feature_map_16;
		yolop_ctx->postproc_input_det.p_tensor[1].data_format = EA_P_F32;
		yolop_ctx->postproc_input_det.p_tensor[1].pitch = ea_tensor_pitch(yolop_ctx->output_tensor_map16);
		yolop_ctx->postproc_input_det.p_tensor[1].shape[EA_P_N] = ea_tensor_shape(yolop_ctx->output_tensor_map16)[EA_N];
		yolop_ctx->postproc_input_det.p_tensor[1].shape[EA_P_C] = ea_tensor_shape(yolop_ctx->output_tensor_map16)[EA_C];
		yolop_ctx->postproc_input_det.p_tensor[1].shape[EA_P_H] = ea_tensor_shape(yolop_ctx->output_tensor_map16)[EA_H];
		yolop_ctx->postproc_input_det.p_tensor[1].shape[EA_P_W] = ea_tensor_shape(yolop_ctx->output_tensor_map16)[EA_W];

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, yolop_cfg->feature_map_8, &yolop_ctx->output_tensor_map8));
		yolop_ctx->postproc_input_det.p_tensor[2].p_name = yolop_cfg->feature_map_8;
		yolop_ctx->postproc_input_det.p_tensor[2].data_format = EA_P_F32;
		yolop_ctx->postproc_input_det.p_tensor[2].pitch = ea_tensor_pitch(yolop_ctx->output_tensor_map8);
		yolop_ctx->postproc_input_det.p_tensor[2].shape[EA_P_N] = ea_tensor_shape(yolop_ctx->output_tensor_map8)[EA_N];
		yolop_ctx->postproc_input_det.p_tensor[2].shape[EA_P_C] = ea_tensor_shape(yolop_ctx->output_tensor_map8)[EA_C];
		yolop_ctx->postproc_input_det.p_tensor[2].shape[EA_P_H] = ea_tensor_shape(yolop_ctx->output_tensor_map8)[EA_H];
		yolop_ctx->postproc_input_det.p_tensor[2].shape[EA_P_W] = ea_tensor_shape(yolop_ctx->output_tensor_map8)[EA_W];

		yolop_ctx->postproc_input_seg.num = 2;
		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, yolop_cfg->drive_area_seg_name, &yolop_ctx->output_tensor_drive_area));
		postp_input_map_seg[0].type = EA_P_YOLOP_SEG_INPUT_DRIVE_AREA;  // From libpostprocess
		postp_input_map_seg[0].index = EA_P_YOLOP_SEG_INPUT_DRIVE_AREA; // Users can customize it
		yolop_ctx->postproc_input_seg.p_tensor[0].p_name = yolop_cfg->drive_area_seg_name;
		yolop_ctx->postproc_input_seg.p_tensor[0].data_format = EA_P_F32;
		yolop_ctx->postproc_input_seg.p_tensor[0].pitch = ea_tensor_pitch(yolop_ctx->output_tensor_drive_area);
		yolop_ctx->postproc_input_seg.p_tensor[0].shape[EA_P_N] = ea_tensor_shape(yolop_ctx->output_tensor_drive_area)[EA_N];
		yolop_ctx->postproc_input_seg.p_tensor[0].shape[EA_P_C] = ea_tensor_shape(yolop_ctx->output_tensor_drive_area)[EA_C];
		yolop_ctx->postproc_input_seg.p_tensor[0].shape[EA_P_H] = ea_tensor_shape(yolop_ctx->output_tensor_drive_area)[EA_H];
		yolop_ctx->postproc_input_seg.p_tensor[0].shape[EA_P_W] = ea_tensor_shape(yolop_ctx->output_tensor_drive_area)[EA_W];

		RVAL_OK(get_tensor_by_name_from_output(ctx->vp_output, yolop_cfg->lane_line_seg_name, &yolop_ctx->output_tensor_line_seg));
		postp_input_map_seg[1].type = EA_P_YOLOP_SEG_INPUT_LINE;  // From libpostprocess
		postp_input_map_seg[1].index = EA_P_YOLOP_SEG_INPUT_LINE; // Users can customize it
		yolop_ctx->postproc_input_seg.p_tensor[1].p_name = yolop_cfg->lane_line_seg_name;
		yolop_ctx->postproc_input_seg.p_tensor[1].data_format = EA_P_F32;
		yolop_ctx->postproc_input_seg.p_tensor[1].pitch = ea_tensor_pitch(yolop_ctx->output_tensor_line_seg);
		yolop_ctx->postproc_input_seg.p_tensor[1].shape[EA_P_N] = ea_tensor_shape(yolop_ctx->output_tensor_line_seg)[EA_N];
		yolop_ctx->postproc_input_seg.p_tensor[1].shape[EA_P_C] = ea_tensor_shape(yolop_ctx->output_tensor_line_seg)[EA_C];
		yolop_ctx->postproc_input_seg.p_tensor[1].shape[EA_P_H] = ea_tensor_shape(yolop_ctx->output_tensor_line_seg)[EA_H];
		yolop_ctx->postproc_input_seg.p_tensor[1].shape[EA_P_W] = ea_tensor_shape(yolop_ctx->output_tensor_line_seg)[EA_W];

		ea_postproc_tensor_t anchor_tensor;
		memset(&anchor_tensor, 0, sizeof(ea_postproc_tensor_t));
		anchor_tensor.data_format = EA_P_F32;
		anchor_tensor.p_buffer = yolop_cfg->anchors;
		anchor_tensor.shape[EA_P_N] = 1;
		anchor_tensor.shape[EA_P_C] = 1;
		anchor_tensor.shape[EA_P_H] = 1;
		anchor_tensor.shape[EA_P_W] = yolop_cfg->anchor_num;
		yolop_postproc_cfg_det.p_extra_data = &anchor_tensor;
		yolop_postproc_cfg_det.postp_input = yolop_ctx->postproc_input_det;
		yolop_ctx->yolop_postproc_det_ctx = ea_postp_yolo_det_common_init(&yolop_postproc_cfg_det);
		RVAL_ASSERT(yolop_ctx->yolop_postproc_det_ctx != NULL);

		yolop_postproc_cfg_seg.postp_input = yolop_ctx->postproc_input_seg;
		yolop_ctx->yolop_postproc_seg_ctx = ea_postp_yolop_seg_init(&yolop_postproc_cfg_seg, yolop_ctx->postp_input_map_seg);
		RVAL_ASSERT(yolop_ctx->yolop_postproc_seg_ctx != NULL);

		tensor_shape=ea_tensor_shape(yolop_ctx->output_tensor_drive_area);
		w = (int)tensor_shape[EA_W];
		h = (int)tensor_shape[EA_H];
		shape[0] = 1;
		shape[1] = 1;
		shape[2] = h;
		shape[3] = w;
		drive_area_mask = ea_tensor_new(EA_U8, shape, 0);
		lane_line_mask = ea_tensor_new(EA_U8, shape, 0);
		yolop_result = (yolop_result_t *)ctx->result;
		yolop_result->num_box = 0;
		yolop_result->bbox = (bbox_result_t *)malloc(MAX_OUT_NUM * sizeof(bbox_result_t));
		memset(yolop_result->bbox, 0, MAX_OUT_NUM * sizeof(bbox_result_t));
		yolop_result->road_seg_mask = drive_area_mask;
		yolop_result->lane_seg_mask = lane_line_mask;
		yolop_ctx->drive_area.map.p_buffer = (uint8_t *)ea_tensor_data(drive_area_mask);
		yolop_ctx->drive_area.map.pitch = ea_tensor_pitch(drive_area_mask);
		yolop_ctx->drive_area.map.shape[EA_P_N] = 1;
		yolop_ctx->drive_area.map.shape[EA_P_C] = 1;
		yolop_ctx->drive_area.map.shape[EA_P_H] = h;
		yolop_ctx->drive_area.map.shape[EA_P_W] = w;
		yolop_ctx->drive_area.map.data_format = EA_P_U8;
		yolop_ctx->line_seg.map.p_buffer = (uint8_t *)ea_tensor_data(lane_line_mask);
		yolop_ctx->line_seg.map.pitch = ea_tensor_pitch(lane_line_mask);
		yolop_ctx->line_seg.map.shape[EA_P_N] = 1;
		yolop_ctx->line_seg.map.shape[EA_P_C] = 1;
		yolop_ctx->line_seg.map.shape[EA_P_H] = h;
		yolop_ctx->line_seg.map.shape[EA_P_W] = w;
		yolop_ctx->line_seg.map.data_format = EA_P_U8;

	} while (0);
	if (rval < 0) {
		if (yolop_ctx != NULL) {
			if (yolop_ctx->yolop_postproc_det_ctx) {
				ea_postp_yolo_det_common_deinit(yolop_ctx->yolop_postproc_det_ctx);
				yolop_ctx->yolop_postproc_det_ctx = NULL;
			}
			if (yolop_ctx->yolop_postproc_seg_ctx) {
				ea_postp_yolop_seg_deinit(yolop_ctx->yolop_postproc_seg_ctx);
				yolop_ctx->yolop_postproc_seg_ctx = NULL;
			}
			if (yolop_ctx->postproc_input_det.p_tensor) {
				free(yolop_ctx->postproc_input_det.p_tensor);
				yolop_ctx->postproc_input_det.p_tensor = NULL;
			}
			if (yolop_ctx->postproc_input_seg.p_tensor) {
				free(yolop_ctx->postproc_input_seg.p_tensor);
				yolop_ctx->postproc_input_seg.p_tensor = NULL;
			}
			if (yolop_ctx->postp_input_map_seg) {
				free(yolop_ctx->postp_input_map_seg);
				yolop_ctx->postp_input_map_seg = NULL;
			}
			if (yolop_ctx->bbox) {
				free(yolop_ctx->bbox);
				yolop_ctx->bbox = NULL;
			}
			if (yolop_ctx->arm_cfg) {
				yolop_cfg = yolop_ctx->arm_cfg;
				if (yolop_cfg->anchors) {
					free(yolop_cfg->anchors);
					yolop_cfg->anchors = NULL;
				}
				free(yolop_cfg);
				yolop_ctx->arm_cfg = NULL;
			}
			ctx->nn_arm_config = NULL;
			free(yolop_ctx);
			yolop_ctx = NULL;
		}
		if (ctx->result) {
			yolop_result = (yolop_result_t *)ctx->result;
			if(yolop_result->bbox) {
				free(yolop_result->bbox);
				yolop_result->bbox = NULL;
			}
			if (yolop_result->lane_seg_mask) {
				ea_tensor_free(yolop_result->lane_seg_mask);
				yolop_result->lane_seg_mask = NULL;
			}
			if (yolop_result->road_seg_mask) {
				ea_tensor_free(yolop_result->road_seg_mask);
				yolop_result->road_seg_mask = NULL;
			}
			free(yolop_result);
			ctx->result = NULL;
		}
	}
	nnl_deinit(L);

	return rval;
}

void yolop_arm_deinit(nn_arm_context_t *ctx)
{
	yolop_result_t *yolop_result = NULL;
	nnl_yolop_arm_cfg_t *yolop_cfg = NULL;
	yolop_ctx_t *yolop_ctx;

	if (ctx) {
		if (ctx->nn_arm_config) {
			yolop_ctx = (yolop_ctx_t *)ctx->nn_arm_config;
			if (yolop_ctx->yolop_postproc_det_ctx) {
				ea_postp_yolo_det_common_deinit(yolop_ctx->yolop_postproc_det_ctx);
				yolop_ctx->yolop_postproc_det_ctx = NULL;
			}
			if (yolop_ctx->yolop_postproc_seg_ctx) {
				ea_postp_yolop_seg_deinit(yolop_ctx->yolop_postproc_seg_ctx);
				yolop_ctx->yolop_postproc_seg_ctx = NULL;
			}
			if (yolop_ctx->postproc_input_det.p_tensor) {
				free(yolop_ctx->postproc_input_det.p_tensor);
				yolop_ctx->postproc_input_det.p_tensor = NULL;
			}
			if (yolop_ctx->postproc_input_seg.p_tensor) {
				free(yolop_ctx->postproc_input_seg.p_tensor);
				yolop_ctx->postproc_input_seg.p_tensor = NULL;
			}
			if (yolop_ctx->postp_input_map_seg) {
				free(yolop_ctx->postp_input_map_seg);
				yolop_ctx->postp_input_map_seg = NULL;
			}
			if (yolop_ctx->bbox) {
				free(yolop_ctx->bbox);
				yolop_ctx->bbox = NULL;
			}
			if (yolop_ctx->arm_cfg) {
				yolop_cfg = yolop_ctx->arm_cfg;
				if (yolop_cfg->anchors) {
					free(yolop_cfg->anchors);
					yolop_cfg->anchors = NULL;
				}
				free(yolop_cfg);
				yolop_ctx->arm_cfg = NULL;
			}
			ctx->nn_arm_config = NULL;
			free(yolop_ctx);
			yolop_ctx = NULL;
		}
		if (ctx->result) {
			yolop_result = (yolop_result_t *)ctx->result;
			if(yolop_result->bbox) {
				free(yolop_result->bbox);
				yolop_result->bbox = NULL;
			}
			if (yolop_result->lane_seg_mask) {
				ea_tensor_free(yolop_result->lane_seg_mask);
				yolop_result->lane_seg_mask = NULL;
			}
			if (yolop_result->road_seg_mask) {
				ea_tensor_free(yolop_result->road_seg_mask);
				yolop_result->road_seg_mask = NULL;
			}
			free(yolop_result);
			ctx->result = NULL;
		}
	}

	EA_LOG_NOTICE("yolop_arm_deinit\n");
}

static int postprocess_for_yolop(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, yolop_ctx_t *yolop_ctx)
{
	int rval = 0;
	uint32_t i = 0;
	uint32_t valid_box_num = 0;
	uint8_t *output_addr = NULL;
	unsigned int input_index = 0;
	nnl_yolop_arm_cfg_t *yolop_cfg = (nnl_yolop_arm_cfg_t *)yolop_ctx->arm_cfg;
	yolop_result_t *yolop_result = NULL;
	ea_postproc_input_map_t *postp_input_map = NULL;

	do {
		yolop_result = (yolop_result_t *)ctx->result;
		RVAL_ASSERT(yolop_result != NULL);
		postp_input_map = yolop_ctx->postp_input_map_seg;
		EA_R_ASSERT(postp_input_map != NULL);
		RVAL_OK(get_tensor_by_name_from_output(vp_output, yolop_cfg->feature_map_32, &yolop_ctx->output_tensor_map32));
		ea_tensor_sync_cache(yolop_ctx->output_tensor_map32, EA_VP, EA_CPU);
		RVAL_OK(get_tensor_by_name_from_output(vp_output, yolop_cfg->feature_map_16, &yolop_ctx->output_tensor_map16));
		ea_tensor_sync_cache(yolop_ctx->output_tensor_map16, EA_VP, EA_CPU);
		RVAL_OK(get_tensor_by_name_from_output(vp_output, yolop_cfg->feature_map_8, &yolop_ctx->output_tensor_map8));
		ea_tensor_sync_cache(yolop_ctx->output_tensor_map8, EA_VP, EA_CPU);
		RVAL_OK(get_tensor_by_name_from_output(vp_output, yolop_cfg->drive_area_seg_name, &yolop_ctx->output_tensor_drive_area));
		ea_tensor_sync_cache(yolop_ctx->output_tensor_drive_area, EA_VP, EA_CPU);
		RVAL_OK(get_tensor_by_name_from_output(vp_output, yolop_cfg->lane_line_seg_name, &yolop_ctx->output_tensor_line_seg));
		ea_tensor_sync_cache(yolop_ctx->output_tensor_line_seg, EA_VP, EA_CPU);

		output_addr = (uint8_t *)ea_tensor_data(yolop_ctx->output_tensor_map32);
		yolop_ctx->postproc_input_det.p_tensor->p_buffer = output_addr;
		output_addr = (uint8_t *)ea_tensor_data(yolop_ctx->output_tensor_map16);
		yolop_ctx->postproc_input_det.p_tensor[1].p_buffer = output_addr;
		output_addr = (uint8_t *)ea_tensor_data(yolop_ctx->output_tensor_map8);
		yolop_ctx->postproc_input_det.p_tensor[2].p_buffer = output_addr;

		memset(yolop_result->bbox, 0, sizeof(bbox_result_t) * MAX_OUT_NUM);
		yolop_result->num_box = 0;
		memset(yolop_ctx->bbox, 0, sizeof(ea_postproc_detection_bbox_t) * MAX_OUT_NUM);
		RVAL_OK(ea_postp_yolo_det_common(yolop_ctx->yolop_postproc_det_ctx, &yolop_ctx->postproc_input_det, MAX_OUT_NUM, yolop_ctx->bbox, &valid_box_num));

		output_addr = (uint8_t *)ea_tensor_data(yolop_ctx->output_tensor_drive_area);
		EA_R_OK(get_yolop_seg_postp_input_tensor_idx(postp_input_map, EA_P_YOLOP_SEG_INPUT_DRIVE_AREA, &input_index));
		yolop_ctx->postproc_input_seg.p_tensor[input_index].p_buffer = output_addr;
		output_addr = (uint8_t *)ea_tensor_data(yolop_ctx->output_tensor_line_seg);
		EA_R_OK(get_yolop_seg_postp_input_tensor_idx(postp_input_map, EA_P_YOLOP_SEG_INPUT_LINE, &input_index));
		yolop_ctx->postproc_input_seg.p_tensor[input_index].p_buffer = output_addr;
		RVAL_OK(ea_postp_yolop_seg(yolop_ctx->yolop_postproc_seg_ctx, &yolop_ctx->postproc_input_seg, &yolop_ctx->drive_area, &yolop_ctx->line_seg));

		// get yolop_result
		for (i = 0; i < valid_box_num; i++) {
			yolop_result->bbox[i].id = yolop_ctx->bbox[i].id;// class_id
			yolop_result->bbox[i].x_start = yolop_ctx->bbox[i].box.x_start / yolop_ctx->orig_input_w;
			yolop_result->bbox[i].y_start = yolop_ctx->bbox[i].box.y_start / yolop_ctx->orig_input_h;
			yolop_result->bbox[i].x_end = yolop_ctx->bbox[i].box.x_end / yolop_ctx->orig_input_w;
			yolop_result->bbox[i].y_end = yolop_ctx->bbox[i].box.y_end / yolop_ctx->orig_input_h;
			yolop_result->bbox[i].score = yolop_ctx->bbox[i].score; // score
			if (labels) {  // compatible without label_file
				snprintf(yolop_result->bbox[i].label, MAX_STR_LEN, "%s", labels[yolop_ctx->bbox[i].id].label);
			}
		}
		yolop_result->num_box = valid_box_num;
		//yolop_ctx->drive_area & yolop_ctx->line_seg use same address of yolop_result->road_seg_mask & yolop_result->lane_line_mask
		//so no need to get it here
	} while (0);

	return rval;
}

int yolop_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	yolop_ctx_t *yolop_ctx = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		(void)label_count;
		yolop_ctx = (yolop_ctx_t *)ctx->nn_arm_config;
		EA_R_ASSERT(yolop_ctx != NULL);
		EA_R_OK(postprocess_for_yolop(ctx, vp_output, labels, yolop_ctx));
	} while (0);

	return rval;
}


static int draw_det_seg_result(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	int i, j;
	nn_arm_context_t *ctx = NULL;
	yolop_result_t *yolop_result = NULL;
	const size_t *tensor_shape = NULL;
	const uint8_t *road_seg_mask = NULL;
	const uint8_t *line_seg_mask = NULL;
	int font_face = cv::FONT_HERSHEY_SIMPLEX;
	float font_scale = 1.0f;
	int thickness = 2;

	//free in this function
	uint8_t *mask_temp = NULL;

	do {
		RVAL_ASSERT(buffer != NULL);
		RVAL_ASSERT(arg != NULL);
		RVAL_ASSERT(rotate_type == 0);

		ctx = (nn_arm_context_t *)arg;
		yolop_result = (yolop_result_t *)ctx->result;
		tensor_shape = ea_tensor_shape(yolop_result->lane_seg_mask);
		mask_temp = (uint8_t *)malloc(tensor_shape[EA_H] * tensor_shape[EA_W]);
		memset(mask_temp, 0, tensor_shape[EA_H] * tensor_shape[EA_W]);
		cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);

		road_seg_mask = (uint8_t *)ea_tensor_data(yolop_result->road_seg_mask);
		line_seg_mask = (uint8_t *)ea_tensor_data(yolop_result->lane_seg_mask);
		for (i = 0; i < (int)tensor_shape[EA_H]; ++i) {
			for (j = 0; j < (int)tensor_shape[EA_W]; ++j){
				if (*(road_seg_mask + i * tensor_shape[EA_W] + j) == 255){
					*(mask_temp + i * tensor_shape[EA_W] +j) = DRIVE_AREA_ID;
				}
				if (*(line_seg_mask + i * tensor_shape[EA_W] + j) == 255){
					*(mask_temp + i * tensor_shape[EA_W] +j) = LANE_LANE_ID;
				}
			}
		}

		cv::Mat src_img(tensor_shape[EA_H], tensor_shape[EA_W], CV_8UC1, mask_temp, tensor_shape[EA_W]);
		cv::resize(src_img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);

		for (i = 0; i < yolop_result->num_box; ++i){
			cv::Point pt_1(yolop_result->bbox[i].x_start * w, yolop_result->bbox[i].y_start * h);
			cv::Point pt_2(yolop_result->bbox[i].x_end * w, yolop_result->bbox[i].y_end * h);
			cv::rectangle(dst_img, pt_1, pt_2, cv::Scalar(DETECT_ID), thickness, cv::LINE_4, 0);

			// for text
			cv::Point bot_left(yolop_result->bbox[i].x_start * w, yolop_result->bbox[i].y_start * h - thickness);
			cv::putText(dst_img, DETECT_CLASS, bot_left, font_face, font_scale, cv::Scalar(DETECT_ID), thickness, cv::LINE_4, 0);
		}
	} while (0);

	if (mask_temp != NULL){
		free(mask_temp);
	}

	return rval;
}

int yolop_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	do {
		RVAL_OK(ea_display_set_256_colors_image_with_cb(ctx->display, &draw_det_seg_result, ctx));
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
				ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts);
		} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
				ea_display_refresh(ctx->display, (void *)tensor);
		} else {
				EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
		}
	} while (0);

	return rval;
}
