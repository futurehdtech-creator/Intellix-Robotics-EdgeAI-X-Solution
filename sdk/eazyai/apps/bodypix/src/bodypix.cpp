/*******************************************************************************
 * bodypix.cpp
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
#include <stdint.h>
#include <time.h>
#include <eazyai.h>
#include <opencv2/opencv.hpp>
#include "utils.h"
#include "bodypix.h"
#include "posenet_decoder.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int bodypix_init_backbone(bodypix_ctx_t *bodypix_ctx)
{
	int rval = EA_SUCCESS;
	backbone_ctx_t *backbone_ctx = &bodypix_ctx->backbone_ctx;
	ea_net_config_output_params_t config_output_params;

	do {
		backbone_ctx->net = ea_net_new(NULL);
		RVAL_ASSERT(backbone_ctx->net != NULL);
		ea_net_config_input(backbone_ctx->net, backbone_ctx->input_tensor_name);
		ea_net_config_output(backbone_ctx->net, backbone_ctx->person_seg_name);
		if (bodypix_ctx->part_enable) {
			memset(&config_output_params, 0, sizeof(ea_net_config_output_params_t));
			config_output_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
			ea_net_config_output_ext(backbone_ctx->net, backbone_ctx->part_seg_name, &config_output_params);
		}
		if (bodypix_ctx->pose_enable) {
			ea_net_config_output(backbone_ctx->net, backbone_ctx->kp_heatmap_name);
			ea_net_config_output(backbone_ctx->net, backbone_ctx->short_offset_name);
			ea_net_config_output(backbone_ctx->net, backbone_ctx->mid_offset_fw_name);
			ea_net_config_output(backbone_ctx->net, backbone_ctx->mid_offset_bw_name);
		}
		RVAL_OK(ea_net_load(backbone_ctx->net, EA_NET_LOAD_FILE,
			(void *)backbone_ctx->net_name, 1/*max_batch*/));
		backbone_ctx->input_tensor = ea_net_input(backbone_ctx->net,
			backbone_ctx->input_tensor_name);
		bodypix_ctx->input_h = ea_tensor_shape(backbone_ctx->input_tensor)[EA_H];
		bodypix_ctx->input_w = ea_tensor_shape(backbone_ctx->input_tensor)[EA_W];
		printf("[INFO] Bodypix backbone input size: %dx%d\n", bodypix_ctx->input_h,
			bodypix_ctx->input_w);
		backbone_ctx->person_seg = ea_net_output(backbone_ctx->net,
			backbone_ctx->person_seg_name);
		if (ea_tensor_dtype(backbone_ctx->person_seg) != EA_F32) {
			printf("[Error] person_seg should use float32 data format.\n");
			rval = EA_FAIL;
			break;
		}
		if (bodypix_ctx->part_enable) {
			backbone_ctx->part_seg = ea_net_output(backbone_ctx->net,
				backbone_ctx->part_seg_name);
		}
		if (bodypix_ctx->pose_enable) {
			backbone_ctx->kp_heatmap = ea_net_output(backbone_ctx->net,
				backbone_ctx->kp_heatmap_name);
			backbone_ctx->short_offset = ea_net_output(backbone_ctx->net,
				backbone_ctx->short_offset_name);
			backbone_ctx->mid_offset_fw = ea_net_output(backbone_ctx->net,
				backbone_ctx->mid_offset_fw_name);
			backbone_ctx->mid_offset_bw = ea_net_output(backbone_ctx->net,
				backbone_ctx->mid_offset_bw_name);
			if (ea_tensor_dtype(backbone_ctx->kp_heatmap) != EA_F32 ||
				ea_tensor_dtype(backbone_ctx->short_offset) != EA_F32 ||
				ea_tensor_dtype(backbone_ctx->mid_offset_fw) != EA_F32 ||
				ea_tensor_dtype(backbone_ctx->mid_offset_bw) != EA_F32) {
				printf("[Error] heatmap, short_offset and mid_offset should use float32 data format.\n");
				rval = EA_FAIL;
				break;
			}
			if (PCH_SIZE_IS_NOT_ONE(ea_tensor_shape(backbone_ctx->kp_heatmap)) ||
				PCH_SIZE_IS_NOT_ONE(ea_tensor_shape(backbone_ctx->short_offset)) ||
				PCH_SIZE_IS_NOT_ONE(ea_tensor_shape(backbone_ctx->mid_offset_fw)) ||
				PCH_SIZE_IS_NOT_ONE(ea_tensor_shape(backbone_ctx->mid_offset_bw))) {
				printf("[Error] heatmap, short_offset and mid_offset should be flattened.\n");
				rval = EA_FAIL;
				break;
			}
			RVAL_ASSERT(ea_tensor_shape(backbone_ctx->mid_offset_fw)[EA_W] ==
				ea_tensor_shape(backbone_ctx->mid_offset_bw)[EA_W]);
		}
	} while (0);

	return rval;
}

static void bodypix_deinit_backbone(backbone_ctx_t *backbone_ctx)
{
	ea_net_free(backbone_ctx->net);
	backbone_ctx->net = NULL;
	printf("Bodypix_backbone_deinit\n");
}

static int bodypix_init_segpost(segpost_ctx_t *segpost_ctx)
{
	int rval = EA_SUCCESS;

	do {
		segpost_ctx->net = ea_net_new(NULL);
		RVAL_ASSERT(segpost_ctx->net != NULL);
		ea_net_config_input(segpost_ctx->net, segpost_ctx->input_tensor_name);
		ea_net_config_output(segpost_ctx->net, segpost_ctx->argmax_name);
		RVAL_OK(ea_net_load(segpost_ctx->net, EA_NET_LOAD_FILE,
			(void *)segpost_ctx->net_name, 1/*max_batch*/));
		segpost_ctx->input_tensor = ea_net_input(segpost_ctx->net,
			segpost_ctx->input_tensor_name);
		if (ea_tensor_dtype(segpost_ctx->input_tensor) != EA_F32
			&& ea_tensor_dtype(segpost_ctx->input_tensor) != EA_F16) {
			printf("[Error] segpost input should use float32 or float16 data format.\n");
			rval = EA_FAIL;
			break;
		}
		segpost_ctx->argmax = ea_net_output(segpost_ctx->net,
			segpost_ctx->argmax_name);
		if (ea_tensor_dtype(segpost_ctx->argmax) != EA_U8) {
			printf("[Error] segpost argmax should use uint8(0,0,0,0) data format.\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

static void bodypix_deinit_segpost(segpost_ctx_t *segpost_ctx)
{
	ea_net_free(segpost_ctx->net);
	segpost_ctx->net = NULL;
	printf("Segpost_deinit\n");

	return;
}

static int bodypix_check_param(bodypix_ctx_t *bodypix_ctx)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(bodypix_ctx != NULL);
		RVAL_ASSERT(bodypix_ctx->debug_en < MAX_DEBUG_NUM);
		bodypix_ctx->pose_enable = !!bodypix_ctx->pose_enable;
		bodypix_ctx->part_enable = !!bodypix_ctx->part_enable;
		RVAL_ASSERT(bodypix_ctx->stride == 8 ||
			bodypix_ctx->stride == 16 || bodypix_ctx->stride == 32);
		RVAL_ASSERT(bodypix_ctx->pose_max_num < MAX_POSE_NUM);
		RVAL_ASSERT(bodypix_ctx->refine_steps < MAX_REFINE_STEPS);
		RVAL_ASSERT(bodypix_ctx->nms_radius < MAX_NMS_RADIUS);
		RVAL_ASSERT(bodypix_ctx->pose_score_threshold > MIN_POSE_SCORE_THRES &&
			bodypix_ctx->pose_score_threshold < MAX_POSE_SCORE_THRES);
		RVAL_ASSERT(bodypix_ctx->seg_score_threshold > MIN_SEG_SCORE_THRES &&
			bodypix_ctx->seg_score_threshold < MAX_SEG_SCORE_THRES);
		RVAL_ASSERT(bodypix_ctx->backbone_ctx.net_name != NULL);
		RVAL_ASSERT(bodypix_ctx->backbone_ctx.person_seg_name != NULL);
		if (bodypix_ctx->part_enable) {
			RVAL_ASSERT(strlen(bodypix_ctx->backbone_ctx.part_seg_name) > 0);
			RVAL_ASSERT(strlen(bodypix_ctx->segpost_ctx.net_name) > 0);
			RVAL_ASSERT(strlen(bodypix_ctx->segpost_ctx.input_tensor_name) > 0);
			RVAL_ASSERT(strlen(bodypix_ctx->segpost_ctx.argmax_name) > 0);
		}
		if (bodypix_ctx->pose_enable) {
			RVAL_ASSERT(strlen(bodypix_ctx->backbone_ctx.kp_heatmap_name) > 0);
			RVAL_ASSERT(strlen(bodypix_ctx->backbone_ctx.short_offset_name) > 0);
			RVAL_ASSERT(strlen(bodypix_ctx->backbone_ctx.mid_offset_fw_name) > 0);
			RVAL_ASSERT(strlen(bodypix_ctx->backbone_ctx.mid_offset_bw_name) > 0);
		}
	} while (0);

	return rval;
}

int bodypix_init(bodypix_ctx_t *bodypix_ctx)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_OK(bodypix_check_param(bodypix_ctx));
		RVAL_OK(bodypix_init_backbone(bodypix_ctx));
		bodypix_ctx->output_resize_h = BODYPIX_CAL_RESIZE_OUTPUT_DIM(bodypix_ctx->input_h);
		bodypix_ctx->output_resize_w = BODYPIX_CAL_RESIZE_OUTPUT_DIM(bodypix_ctx->input_w);
		bodypix_ctx->output_h =
			BODYPIX_CAL_OUTPUT_DIM(bodypix_ctx->input_h, bodypix_ctx->stride);
		bodypix_ctx->output_w =
			BODYPIX_CAL_OUTPUT_DIM(bodypix_ctx->input_w, bodypix_ctx->stride);
		if (bodypix_ctx->part_enable) {
			RVAL_OK(bodypix_init_segpost(&(bodypix_ctx->segpost_ctx)));
			// Use the output of the previous net as the input of the current net without memcpy
			ea_net_update_input(bodypix_ctx->segpost_ctx.net,
				bodypix_ctx->segpost_ctx.input_tensor_name,
				bodypix_ctx->backbone_ctx.part_seg);
		}
	} while (0);

	return rval;
}

void bodypix_deinit(bodypix_ctx_t *bodypix_ctx)
{
	bodypix_deinit_backbone(&bodypix_ctx->backbone_ctx);
	if (bodypix_ctx->part_enable) {
		bodypix_deinit_segpost(&bodypix_ctx->segpost_ctx);
	}

	return;
}

int run_bodypix_arm_post_process(bodypix_ctx_t *bodypix_ctx,
	bodypix_result_t *result_buffer, void *clut_idx, int *pose_num,
	keypoint_score_t *keypoint_score)
{
	int i = 0, j = 0, rval = EA_SUCCESS;
	cv::Mat person_seg_resized;
	coral::posenet_decoder_op::PoseKeypoints pose_keypoint[MAX_POSE_NUM];
	coral::posenet_decoder_op::PoseKeypointScores pose_keypointscore[MAX_POSE_NUM];
	float pose_scores_data[MAX_POSE_NUM];
	unsigned long debug_time = 0;

	do {
		RVAL_ASSERT(bodypix_ctx != NULL);
		RVAL_ASSERT(clut_idx != NULL);
		RVAL_ASSERT(result_buffer != NULL);
		RVAL_ASSERT(keypoint_score != NULL);
		cv::Mat draw_mat(bodypix_ctx->output_resize_h, bodypix_ctx->output_resize_w,
			CV_8UC1, clut_idx, 0);
		cv::Mat person_seg(bodypix_ctx->output_h, bodypix_ctx->output_w, CV_32FC(1),
			result_buffer->person_seg_addr,
			ea_tensor_pitch(bodypix_ctx->backbone_ctx.person_seg));
		TIME_MEASURE_START(bodypix_ctx->debug_en);
		cv::resize(person_seg, person_seg_resized,
			cv::Size(bodypix_ctx->output_resize_w, bodypix_ctx->output_resize_h));
		cv::threshold(person_seg_resized, person_seg_resized,
			bodypix_ctx->seg_score_threshold, 1, cv::THRESH_BINARY);
		person_seg_resized.convertTo(draw_mat, CV_8UC1, 1, 0);
		TIME_MEASURE_END("Person segment post proc.", bodypix_ctx->debug_en);
		if (bodypix_ctx->debug_en == DEBUG_LEVEL) {
			cv::imwrite("person_seg.jpg", draw_mat * 255);
		}
		if (bodypix_ctx->part_enable) {
			TIME_MEASURE_START(bodypix_ctx->debug_en);
			cv::Mat part_seg_result(bodypix_ctx->output_resize_h,
				bodypix_ctx->output_resize_w, CV_8UC1,
				result_buffer->part_seg_addr,
				ea_tensor_pitch(bodypix_ctx->segpost_ctx.argmax));
			cv::add(part_seg_result, 1, part_seg_result);
			cv::multiply(draw_mat, part_seg_result, draw_mat, 1);
			TIME_MEASURE_END("Body part post proc.", bodypix_ctx->debug_en);
			if (bodypix_ctx->debug_en == DEBUG_LEVEL) {
				cv::imwrite("part_seg.jpg", part_seg_result * 10);
				cv::imwrite("person_part.jpg", draw_mat * 10);
			}
		}
		if (bodypix_ctx->pose_enable) {
			TIME_MEASURE_START(bodypix_ctx->debug_en);
			cv::Mat keypoint_heat_map(bodypix_ctx->output_h,
				bodypix_ctx->output_w, CV_32FC(KEYPOINT_NUM),
				result_buffer->kp_heatmap_addr, 0);
			cv::Mat short_offset(bodypix_ctx->output_h, bodypix_ctx->output_w,
				CV_32FC(KEYPOINT_NUM * 2), result_buffer->short_offset_addr, 0);
			cv::Mat mid_offset(bodypix_ctx->output_h, bodypix_ctx->output_w,
				CV_32FC(POSE_LINE_NUM * 2 * 2), result_buffer->mid_offset_addr, 0);
			short_offset = short_offset / bodypix_ctx->stride;
			mid_offset = mid_offset / bodypix_ctx->stride;
			memset(pose_keypoint, 0, sizeof(pose_keypoint));
			memset(pose_keypointscore, 0, sizeof(pose_keypointscore));
			memset(pose_scores_data, 0, sizeof(pose_scores_data));
			*pose_num = coral::posenet_decoder_op::DecodeAllPoses(
				(float *)keypoint_heat_map.data,
				(float *)short_offset.data, (float *)mid_offset.data,
				bodypix_ctx->output_h, bodypix_ctx->output_w,
				bodypix_ctx->pose_max_num, bodypix_ctx->pose_score_threshold,
				bodypix_ctx->refine_steps,
				bodypix_ctx->nms_radius / bodypix_ctx->stride, bodypix_ctx->stride,
				pose_keypoint, pose_keypointscore, pose_scores_data);

			for (i = 0; i < *pose_num; ++i) {
				keypoint_score[i].score = pose_scores_data[i];
				for (j = 0; j < KEYPOINT_NUM; ++j) {
					keypoint_score[i].keypoint[j].x = pose_keypoint[i].keypoint[j].x;
					keypoint_score[i].keypoint[j].y = pose_keypoint[i].keypoint[j].y;
				}
			}
			TIME_MEASURE_END("Pose post proc.", bodypix_ctx->debug_en);
		}
	} while (0);

	return rval;
}

int run_bodypix_vp_forward(bodypix_ctx_t *bodypix_ctx)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(bodypix_ctx != NULL);
		RVAL_OK(ea_net_forward(bodypix_ctx->backbone_ctx.net, 1));
		if (bodypix_ctx->part_enable) {
			RVAL_OK(ea_net_forward(bodypix_ctx->segpost_ctx.net, 1));
		}
	} while (0);

	return rval;
}

