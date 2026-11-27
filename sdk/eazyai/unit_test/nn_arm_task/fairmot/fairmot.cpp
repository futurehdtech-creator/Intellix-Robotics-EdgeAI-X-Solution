/*******************************************************************************
 * fairmot.cpp
 *
 * History:
 *  2020/12/14  - [Du You] created
 *  2022/08/10  - [Qiangqiang Zhang] modified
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


#include "nn_arm_common_private.h"

#include "mot.h"
#include "fairmot.h"


#define FAIRMOT_ARM_MAX_NAME_LEN		(128)
typedef struct fairmot_backbone_params_s {
	char heat_map[FAIRMOT_ARM_MAX_NAME_LEN];
	char heat_map_max[FAIRMOT_ARM_MAX_NAME_LEN];
	char wh[FAIRMOT_ARM_MAX_NAME_LEN];
	char reg[FAIRMOT_ARM_MAX_NAME_LEN];
	char id[FAIRMOT_ARM_MAX_NAME_LEN];

	int top_k;
	int class_num;
	float nms_threshold;
	float det_threshold;
	float det_min_area;
} fairmot_backbone_params_t;

typedef struct fairmot_backbone_ctx_s {
	ea_tensor_t *hm_tensor;
	ea_tensor_t *hmax_tensor;
	ea_tensor_t *wh_tensor;
	ea_tensor_t *reg_tensor;
	ea_tensor_t *id_tensor;

	void *postp_ctx;
	ea_postproc_input_t postp_input;
	ea_postproc_input_map_t *postp_input_map;
	ea_postproc_detection_bbox_t *output_result;
	float *output_reid;
} fairmot_backbone_ctx_t;

typedef struct fairmot_arm_cfg_s {
		// backbone
		fairmot_backbone_params_t backbone_params;
		fairmot_backbone_ctx_t backbone_ctx;

		// for Multi-Object Tracking
		mot_params_t mot_params;
		mot_t mot;
		int log_level;
} fairmot_arm_cfg_t;


EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int get_backbone_config_from_nnl(lua_State *L, fairmot_arm_cfg_t *fairmot_arm_cfg, int enable_log)
{
	int rval = EA_SUCCESS;

	do {
		if (nnl_get_str(L, "heat_map", fairmot_arm_cfg->backbone_params.heat_map, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "heat_map_max", fairmot_arm_cfg->backbone_params.heat_map_max, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "wh", fairmot_arm_cfg->backbone_params.wh, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "reg", fairmot_arm_cfg->backbone_params.reg, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "id", fairmot_arm_cfg->backbone_params.id, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "top_k", &(fairmot_arm_cfg->backbone_params.top_k), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "nms_threshold", &(fairmot_arm_cfg->backbone_params.nms_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "det_threshold", &(fairmot_arm_cfg->backbone_params.det_threshold), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "det_min_area", &(fairmot_arm_cfg->backbone_params.det_min_area), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

static int get_mot_config_from_nnl(lua_State *L, fairmot_arm_cfg_t *fairmot_arm_cfg, int enable_log)
{
	int rval = EA_SUCCESS;
	int value = 0;

	do {
		if (nnl_get_integer(L, "measure_time", &(fairmot_arm_cfg->mot_params.measure_time), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "mot_image_width", &(fairmot_arm_cfg->mot_params.image_width), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "mot_image_height", &(fairmot_arm_cfg->mot_params.image_height), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "embedding_reliable_use_iou", &value, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		fairmot_arm_cfg->mot_params.embedding_reliable_use_iou = !!value;
		if (nnl_get_float(L, "embedding_reliable_distance", &(fairmot_arm_cfg->mot_params.embedding_reliable_distance), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "embedding_cosine_distance", &(fairmot_arm_cfg->mot_params.embedding_cosine_distance), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "overlap_reliable_use_iou", &value, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		fairmot_arm_cfg->mot_params.overlap_reliable_use_iou = !!value;
		if (nnl_get_float(L, "overlap_reliable_distance", &(fairmot_arm_cfg->mot_params.overlap_reliable_distance), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "overlap_iou_distance", &(fairmot_arm_cfg->mot_params.overlap_iou_distance), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "confirming_use_iou", &value, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		fairmot_arm_cfg->mot_params.confirming_use_iou = !!value;
		if (nnl_get_float(L, "confirming_distance", &(fairmot_arm_cfg->mot_params.confirming_distance), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "duplicate_iou_distance", &(fairmot_arm_cfg->mot_params.duplicate_iou_distance), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "max_lost_age", &(fairmot_arm_cfg->mot_params.max_lost_age), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "fuse_lambda", &(fairmot_arm_cfg->mot_params.fuse_lambda), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "use_match_priority", &(fairmot_arm_cfg->mot_params.use_match_priority), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "merge_match_priority", &(fairmot_arm_cfg->mot_params.merge_match_priority), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "match_priority_thresh", &(fairmot_arm_cfg->mot_params.match_priority_thresh), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "delta_time", &(fairmot_arm_cfg->mot_params.dt), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "use_smooth_feature", &(fairmot_arm_cfg->mot_params.use_smooth_feature), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "feature_buffer_size", &(fairmot_arm_cfg->mot_params.feature_buffer_size), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "smooth_alpha", &(fairmot_arm_cfg->mot_params.smooth_alpha), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "tentative_thresh", &(fairmot_arm_cfg->mot_params.tentative_thresh), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "mot_verbose", &(fairmot_arm_cfg->mot_params.verbose), enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

static void printf_config_params(fairmot_arm_cfg_t *params)
{
	EA_LOG_NOTICE("fairmot nn_arm parameters:\n");
	EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);

	EA_LOG_NOTICE("Backbone parameters:\n");
	EA_LOG_NOTICE("\tdet_threshold: %f\n", params->backbone_params.det_threshold);
	EA_LOG_NOTICE("\tdet_min_area: %f\n", params->backbone_params.det_min_area);
	EA_LOG_NOTICE("\tnms_threshold: %f\n", params->backbone_params.nms_threshold);
	EA_LOG_NOTICE("\ttop k: %d\n", params->backbone_params.top_k);

	EA_LOG_NOTICE("MOT parameters:\n");
	EA_LOG_NOTICE("\tmeasure time: %d\n", params->mot_params.measure_time);
	EA_LOG_NOTICE("\tmot_image_width: %d\n", params->mot_params.image_width);
	EA_LOG_NOTICE("\tmot_image_height: %d\n", params->mot_params.image_height);
	EA_LOG_NOTICE("\tembedding_reliable_use_iou: %d\n", params->mot_params.embedding_reliable_use_iou);
	EA_LOG_NOTICE("\tembedding_reliable_distance: %f\n", params->mot_params.embedding_reliable_distance);
	EA_LOG_NOTICE("\tembedding_cosine_distance: %f\n", params->mot_params.embedding_cosine_distance);
	EA_LOG_NOTICE("\toverlap_reliable_use_iou: %d\n", params->mot_params.overlap_reliable_use_iou);
	EA_LOG_NOTICE("\toverlap_reliable_distance: %f\n", params->mot_params.overlap_reliable_distance);
	EA_LOG_NOTICE("\toverlap_iou_distance: %f\n", params->mot_params.overlap_iou_distance);
	EA_LOG_NOTICE("\tconfirming_use_iou: %d\n", params->mot_params.confirming_use_iou);
	EA_LOG_NOTICE("\tconfirming_distance: %f\n", params->mot_params.confirming_distance);
	EA_LOG_NOTICE("\tduplicate_iou_distance: %f\n", params->mot_params.duplicate_iou_distance);
	EA_LOG_NOTICE("\tmax_lost_age: %d\n", params->mot_params.max_lost_age);
	EA_LOG_NOTICE("\tfuse_lambda: %f\n", params->mot_params.fuse_lambda);
	EA_LOG_NOTICE("\tuse_match_priority: %d\n", params->mot_params.use_match_priority);
	EA_LOG_NOTICE("\tmerge_match_priority: %d\n", params->mot_params.merge_match_priority);
	EA_LOG_NOTICE("\tmatch_priority_thresh: %d\n", params->mot_params.match_priority_thresh);
	EA_LOG_NOTICE("\tdelta_time: %f\n", params->mot_params.dt);
	EA_LOG_NOTICE("\tuse_smooth_feature: %d\n", params->mot_params.use_smooth_feature);
	EA_LOG_NOTICE("\tfeature_buffer_size: %d\n", params->mot_params.feature_buffer_size);
	EA_LOG_NOTICE("\tsmooth_alpha: %f\n", params->mot_params.smooth_alpha);
	EA_LOG_NOTICE("\ttentative_thresh: %d\n", params->mot_params.tentative_thresh);
	EA_LOG_NOTICE("\tmot_verbose: %d\n", params->mot_params.verbose);
}

static int print_result(mot_result_t *mot_result)
{
	int rval = EA_SUCCESS;
	int i;

	do {
		if (mot_result->valid_track_count >= 0) {
			printf("\n===========================================================================\n");
			printf("valid_track_count is %d \n", mot_result->valid_track_count);
			for (i = 0; i < mot_result->valid_track_count; i++) {
				printf("class_id:%d, x_start:%f, y_start:%f, x_end:%f, y_end:%f, track_id:%d\n",
					mot_result->tracks[i].class_id,
					mot_result->tracks[i].x_start,
					mot_result->tracks[i].y_start,
					mot_result->tracks[i].x_end,
					mot_result->tracks[i].y_end,
					mot_result->tracks[i].track_id);
			}
			printf("===========================================================================\n");
		} else {
			EA_LOG_ERROR("valid_track_count[%d] is wrong\n", mot_result->valid_track_count);
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

static int get_fairmot_postp_input_tensor_idx(ea_postproc_input_map_t *postp_input_map,
	ea_postproc_fairmot_input_type_t input_type, uint32_t *input_index)
{
	int rval = EA_SUCCESS;
	int i = 0, find_flag = 0;

	do {
		for (i = 0; i < EA_P_FAIRMOT_INPUT_NUM; i++) {
			if (input_type == postp_input_map[i].type) {
				*input_index = postp_input_map[i].index;
				find_flag = 1;
				break;
			}
		}

		if (find_flag == 0) {
			EA_LOG_ERROR("Unknown input_type in fairmot !\n");
		}
	} while (0);

	return rval;
}

static int set_fairmot_postp_input_params(nn_arm_context_t *ctx)
{
	int rval = EA_SUCCESS;
	fairmot_arm_cfg_t *fairmot_arm_cfg = NULL;
	vp_output_t *vp_output = NULL;
	ea_postproc_input_map_t *postp_input_map = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		fairmot_arm_cfg = (fairmot_arm_cfg_t *)ctx->nn_arm_config;
		vp_output = (vp_output_t *)ctx->vp_output;
		postp_input_map = fairmot_arm_cfg->backbone_ctx.postp_input_map;
		EA_R_ASSERT(postp_input_map != NULL);

		// get postp_input
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.heat_map,
			&fairmot_arm_cfg->backbone_ctx.hm_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.heat_map_max,
			&fairmot_arm_cfg->backbone_ctx.hmax_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.wh,
			&fairmot_arm_cfg->backbone_ctx.wh_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.reg,
			&fairmot_arm_cfg->backbone_ctx.reg_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.id,
			&fairmot_arm_cfg->backbone_ctx.id_tensor));

		// hm
		postp_input_map[0].type = EA_P_FAIRMOT_INPUT_HM;  // From libpostprocess
		postp_input_map[0].index = EA_P_FAIRMOT_INPUT_HM; // Users can customize it

		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[0].index].p_name = \
			fairmot_arm_cfg->backbone_params.heat_map;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[0].index].data_format = EA_P_F32;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[0].index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.hm_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[0].index].pitch = \
			ea_tensor_pitch(fairmot_arm_cfg->backbone_ctx.hm_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[0].index].shape[EA_P_N] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.hm_tensor)[EA_N];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[0].index].shape[EA_P_C] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.hm_tensor)[EA_C];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[0].index].shape[EA_P_H] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.hm_tensor)[EA_H];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[0].index].shape[EA_P_W] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.hm_tensor)[EA_W];

		// hm_max
		postp_input_map[1].type = EA_P_FAIRMOT_INPUT_HMAX;  // From libpostprocess
		postp_input_map[1].index = EA_P_FAIRMOT_INPUT_HMAX; // Users can customize it

		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[1].index].p_name = \
			fairmot_arm_cfg->backbone_params.heat_map_max;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[1].index].data_format = EA_P_F32;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[1].index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.hmax_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[1].index].pitch = \
			ea_tensor_pitch(fairmot_arm_cfg->backbone_ctx.hmax_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[1].index].shape[EA_P_N] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.hmax_tensor)[EA_N];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[1].index].shape[EA_P_C] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.hmax_tensor)[EA_C];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[1].index].shape[EA_P_H] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.hmax_tensor)[EA_H];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[1].index].shape[EA_P_W] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.hmax_tensor)[EA_W];

		// wh
		postp_input_map[2].type = EA_P_FAIRMOT_INPUT_WH;  // From libpostprocess
		postp_input_map[2].index = EA_P_FAIRMOT_INPUT_WH; // Users can customize it

		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[2].index].p_name = \
			fairmot_arm_cfg->backbone_params.wh;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[2].index].data_format = EA_P_F32;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[2].index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.wh_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[2].index].pitch = \
			ea_tensor_pitch(fairmot_arm_cfg->backbone_ctx.wh_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[2].index].shape[EA_P_N] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.wh_tensor)[EA_N];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[2].index].shape[EA_P_C] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.wh_tensor)[EA_C];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[2].index].shape[EA_P_H] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.wh_tensor)[EA_H];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[2].index].shape[EA_P_W] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.wh_tensor)[EA_W];

		// reg
		postp_input_map[3].type = EA_P_FAIRMOT_INPUT_REG;  // From libpostprocess
		postp_input_map[3].index = EA_P_FAIRMOT_INPUT_REG; // Users can customize it

		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[3].index].p_name = \
			fairmot_arm_cfg->backbone_params.reg;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[3].index].data_format = EA_P_F32;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[3].index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.reg_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[3].index].pitch = \
			ea_tensor_pitch(fairmot_arm_cfg->backbone_ctx.reg_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[3].index].shape[EA_P_N] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.reg_tensor)[EA_N];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[3].index].shape[EA_P_C] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.reg_tensor)[EA_C];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[3].index].shape[EA_P_H] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.reg_tensor)[EA_H];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[3].index].shape[EA_P_W] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.reg_tensor)[EA_W];

		// id
		postp_input_map[4].type = EA_P_FAIRMOT_INPUT_ID;  // From libpostprocess
		postp_input_map[4].index = EA_P_FAIRMOT_INPUT_ID; // Users can customize it

		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[4].index].p_name = \
			fairmot_arm_cfg->backbone_params.id;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[4].index].data_format = EA_P_F32;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[4].index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.id_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[4].index].pitch = \
			ea_tensor_pitch(fairmot_arm_cfg->backbone_ctx.id_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[4].index].shape[EA_P_N] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.id_tensor)[EA_N];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[4].index].shape[EA_P_C] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.id_tensor)[EA_C];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[4].index].shape[EA_P_H] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.id_tensor)[EA_H];
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[postp_input_map[4].index].shape[EA_P_W] = \
			ea_tensor_shape(fairmot_arm_cfg->backbone_ctx.id_tensor)[EA_W];
	} while(0);

	return rval;
}

int fairmot_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int ret_nnl_init = 0;
	int enable_log = 0;
	fairmot_arm_cfg_t *fairmot_arm_cfg = NULL;
	mot_result_t *mot_result = NULL;
	mot_params_t mot_params;
	ea_postproc_detection_config_t fairmot_postp_cfg;
	int reid_dim = 0;

	do {
		EA_R_ASSERT(ctx != NULL);
		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua_file param is NULL!\n");
			rval = EA_FAIL;
			break;
		}
		if (ctx->roi && ((ctx->roi->x != 0) || (ctx->roi->y != 0)
			|| (ctx->roi->w != 0) || (ctx->roi->h != 0))) {
			EA_LOG_ERROR("For fairmot, ROI is not supported!\n");
			rval = EA_FAIL;
			break;
		}

		fairmot_arm_cfg = (fairmot_arm_cfg_t *)malloc(sizeof(fairmot_arm_cfg_t));
		if (fairmot_arm_cfg == NULL) {
			EA_LOG_ERROR("create fairmot_arm_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(fairmot_arm_cfg, 0, sizeof(fairmot_arm_cfg_t));
		ctx->nn_arm_config = fairmot_arm_cfg;

		mot_result = (mot_result_t *)malloc(sizeof(mot_result_t));
		if (mot_result == NULL) {
			EA_LOG_ERROR("create mot_result failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(mot_result, 0, sizeof(mot_result_t));
		ctx->result = mot_result;

		ret_nnl_init = nnl_init(&L, lua_file);
		if (ret_nnl_init < 0) {
			EA_LOG_ERROR("nnl_init failed!\n");
			rval = EA_FAIL;
			break;
		}

		if (nnl_get_integer(L, "log_level", &(fairmot_arm_cfg->log_level), enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(fairmot_arm_cfg->log_level);

		// backbone
		EA_R_OK(get_backbone_config_from_nnl(L, fairmot_arm_cfg, enable_log));
		// Multi-Object Tracking
		EA_R_OK(get_mot_config_from_nnl(L, fairmot_arm_cfg, enable_log));

		// malloc buffer for postp_input_map --> hm: 1x1x40x72, hmax: 1x1x40x72
		fairmot_arm_cfg->backbone_ctx.postp_input_map = \
			(ea_postproc_input_map_t *)malloc(sizeof(ea_postproc_input_map_t) * EA_P_FAIRMOT_INPUT_NUM);
		EA_R_ASSERT(fairmot_arm_cfg->backbone_ctx.postp_input_map != NULL);
		memset(fairmot_arm_cfg->backbone_ctx.postp_input_map, 0,
			sizeof(ea_postproc_input_map_t) * EA_P_FAIRMOT_INPUT_NUM);

		// malloc buffer for postp_input.p_tensor
		fairmot_arm_cfg->backbone_ctx.postp_input.num = EA_P_FAIRMOT_INPUT_NUM;
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor = \
			(ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t) * fairmot_arm_cfg->backbone_ctx.postp_input.num);
		EA_R_ASSERT(fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor != NULL);
		memset(fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor, 0, \
				sizeof(ea_postproc_tensor_t) * fairmot_arm_cfg->backbone_ctx.postp_input.num);

		// fill postp_input_map and postp_input.p_tensor for init()
		EA_R_OK(set_fairmot_postp_input_params(ctx));

		// init fairmot_backbone
		memset(&fairmot_postp_cfg, 0, sizeof(ea_postproc_detection_config_t));
		fairmot_postp_cfg.postp_input = fairmot_arm_cfg->backbone_ctx.postp_input;
		fairmot_postp_cfg.conf_threshold = fairmot_arm_cfg->backbone_params.det_threshold;
		fairmot_postp_cfg.nms_threshold = fairmot_arm_cfg->backbone_params.nms_threshold;
		fairmot_postp_cfg.topk = fairmot_arm_cfg->backbone_params.top_k;
		fairmot_postp_cfg.output_normalize = 1;
		fairmot_postp_cfg.class_num = 1;  // person, In the future, get it from lua
		fairmot_arm_cfg->backbone_ctx.postp_ctx = ea_postp_fairmot_init(&fairmot_postp_cfg,
				fairmot_arm_cfg->backbone_ctx.postp_input_map, fairmot_arm_cfg->backbone_params.det_min_area);
		EA_R_ASSERT(fairmot_arm_cfg->backbone_ctx.postp_ctx != NULL);

		// malloc for backbone output
		fairmot_arm_cfg->backbone_ctx.output_result = \
			(ea_postproc_detection_bbox_t *)malloc(MOT_MAX_TRACK_NUM * sizeof(ea_postproc_detection_bbox_t));
		EA_R_ASSERT(fairmot_arm_cfg->backbone_ctx.output_result != NULL);
		memset(fairmot_arm_cfg->backbone_ctx.output_result, 0, MOT_MAX_TRACK_NUM * sizeof(ea_postproc_detection_bbox_t));

		reid_dim = fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[EA_P_FAIRMOT_INPUT_ID].shape[EA_P_C];
		EA_LOG_NOTICE("\treid_dim: %d\n", reid_dim);
		EA_R_ASSERT(reid_dim == MOT_REID_DIM);
		fairmot_arm_cfg->backbone_ctx.output_reid = (float *)malloc(sizeof(float) * MOT_MAX_TRACK_NUM * reid_dim);
		EA_R_ASSERT(fairmot_arm_cfg->backbone_ctx.output_reid != NULL);
		memset(fairmot_arm_cfg->backbone_ctx.output_reid, 0, sizeof(float) * MOT_MAX_TRACK_NUM * reid_dim);

		// init for MOT
		memset(&mot_params, 0, sizeof(mot_params_t));
		mot_params.log_level = fairmot_arm_cfg->log_level;
		mot_params.measure_time = fairmot_arm_cfg->mot_params.measure_time;
		mot_params.image_width = fairmot_arm_cfg->mot_params.image_width;
		mot_params.image_height = fairmot_arm_cfg->mot_params.image_height;
		mot_params.embedding_reliable_use_iou = fairmot_arm_cfg->mot_params.embedding_reliable_use_iou;
		mot_params.embedding_reliable_distance = fairmot_arm_cfg->mot_params.embedding_reliable_distance;
		mot_params.embedding_cosine_distance = fairmot_arm_cfg->mot_params.embedding_cosine_distance;
		mot_params.overlap_reliable_use_iou = fairmot_arm_cfg->mot_params.overlap_reliable_use_iou;
		mot_params.overlap_reliable_distance = fairmot_arm_cfg->mot_params.overlap_reliable_distance;
		mot_params.overlap_iou_distance = fairmot_arm_cfg->mot_params.overlap_iou_distance;
		mot_params.confirming_use_iou = fairmot_arm_cfg->mot_params.confirming_use_iou;
		mot_params.confirming_distance = fairmot_arm_cfg->mot_params.confirming_distance;
		mot_params.duplicate_iou_distance = fairmot_arm_cfg->mot_params.duplicate_iou_distance;
		mot_params.max_lost_age = fairmot_arm_cfg->mot_params.max_lost_age;
		mot_params.fuse_lambda = fairmot_arm_cfg->mot_params.fuse_lambda;
		mot_params.use_match_priority = fairmot_arm_cfg->mot_params.use_match_priority;
		mot_params.merge_match_priority = fairmot_arm_cfg->mot_params.merge_match_priority;
		mot_params.match_priority_thresh = fairmot_arm_cfg->mot_params.match_priority_thresh;
		mot_params.dt = fairmot_arm_cfg->mot_params.dt;
		mot_params.use_smooth_feature = fairmot_arm_cfg->mot_params.use_smooth_feature;
		mot_params.feature_buffer_size = fairmot_arm_cfg->mot_params.feature_buffer_size;
		mot_params.smooth_alpha = fairmot_arm_cfg->mot_params.smooth_alpha;
		mot_params.tentative_thresh = fairmot_arm_cfg->mot_params.tentative_thresh;
		mot_params.verbose = fairmot_arm_cfg->mot_params.verbose;
		EA_R_OK(mot_init(&fairmot_arm_cfg->mot, &mot_params));

		printf_config_params(fairmot_arm_cfg);
	} while (0);

	if (ret_nnl_init >= 0) {
		nnl_deinit(L);
	}
	if (rval < 0) {
		if (fairmot_arm_cfg->backbone_ctx.postp_ctx) {
			ea_postp_fairmot_deinit(fairmot_arm_cfg->backbone_ctx.postp_ctx);
			fairmot_arm_cfg->backbone_ctx.postp_ctx = NULL;
		}
		if (fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor) {
			free(fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor);
			fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor = NULL;
		}
		if (fairmot_arm_cfg->backbone_ctx.postp_input_map) {
			free(fairmot_arm_cfg->backbone_ctx.postp_input_map);
			fairmot_arm_cfg->backbone_ctx.postp_input_map = NULL;
		}
		if (mot_result) {
			free(mot_result);
			mot_result = NULL;
		}
		ctx->result = NULL;
		if (fairmot_arm_cfg) {
			free(fairmot_arm_cfg);
			fairmot_arm_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
	}

	return rval;
}

void fairmot_arm_deinit(nn_arm_context_t *ctx)
{
	fairmot_arm_cfg_t *fairmot_arm_cfg = NULL;
	fairmot_arm_cfg = (fairmot_arm_cfg_t *)ctx->nn_arm_config;

	if (fairmot_arm_cfg->backbone_ctx.postp_ctx) {
		ea_postp_fairmot_deinit(fairmot_arm_cfg->backbone_ctx.postp_ctx);
		fairmot_arm_cfg->backbone_ctx.postp_ctx = NULL;
	}

	mot_deinit(&fairmot_arm_cfg->mot);

	if (fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor) {
		free(fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor);
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor = NULL;
	}

	if (fairmot_arm_cfg->backbone_ctx.postp_input_map) {
		free(fairmot_arm_cfg->backbone_ctx.postp_input_map);
		fairmot_arm_cfg->backbone_ctx.postp_input_map = NULL;
	}

	if (ctx->result) {
		free(ctx->result);
		ctx->result = NULL;
	}

	if (ctx->nn_arm_config) {
		free(ctx->nn_arm_config);
		ctx->nn_arm_config = NULL;
	}

	EA_LOG_NOTICE("fairmot_arm_deinit\n");
}

int fairmot_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	fairmot_arm_cfg_t *fairmot_arm_cfg = NULL;
	mot_result_t *mot_result = NULL;
	mot_input_t mot_input;
	int i = 0, reid_dim = 0;
	ea_postproc_detection_bbox_t *output_result = NULL;
	float *output_reid = NULL, *reid_addr = NULL;
	uint32_t valid_num = 0, input_index = 0;
	ea_postproc_input_map_t *postp_input_map = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(vp_output != NULL);
		(void)labels;
		(void)label_count;

		fairmot_arm_cfg = (fairmot_arm_cfg_t *)ctx->nn_arm_config;
		mot_result = (mot_result_t *)ctx->result;

		// The case for changing the input address at runtime
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.heat_map,
			&fairmot_arm_cfg->backbone_ctx.hm_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.heat_map_max,
			&fairmot_arm_cfg->backbone_ctx.hmax_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.wh,
			&fairmot_arm_cfg->backbone_ctx.wh_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.reg,
			&fairmot_arm_cfg->backbone_ctx.reg_tensor));
		EA_R_OK(get_tensor_by_name_from_output(vp_output, fairmot_arm_cfg->backbone_params.id,
			&fairmot_arm_cfg->backbone_ctx.id_tensor));

		EA_R_OK(ea_tensor_sync_cache(fairmot_arm_cfg->backbone_ctx.hm_tensor, EA_VP, EA_CPU));
		EA_R_OK(ea_tensor_sync_cache(fairmot_arm_cfg->backbone_ctx.hmax_tensor, EA_VP, EA_CPU));
		EA_R_OK(ea_tensor_sync_cache(fairmot_arm_cfg->backbone_ctx.wh_tensor, EA_VP, EA_CPU));
		EA_R_OK(ea_tensor_sync_cache(fairmot_arm_cfg->backbone_ctx.reg_tensor, EA_VP, EA_CPU));
		EA_R_OK(ea_tensor_sync_cache(fairmot_arm_cfg->backbone_ctx.id_tensor, EA_VP, EA_CPU));

		// postp_input_map was initialized in init()
		postp_input_map = fairmot_arm_cfg->backbone_ctx.postp_input_map;
		EA_R_ASSERT(postp_input_map != NULL);
		EA_R_OK(get_fairmot_postp_input_tensor_idx(postp_input_map, EA_P_FAIRMOT_INPUT_HM, &input_index));
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[input_index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.hm_tensor);
		EA_R_OK(get_fairmot_postp_input_tensor_idx(postp_input_map, EA_P_FAIRMOT_INPUT_HMAX, &input_index));
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[input_index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.hmax_tensor);
		EA_R_OK(get_fairmot_postp_input_tensor_idx(postp_input_map, EA_P_FAIRMOT_INPUT_WH, &input_index));
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[input_index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.wh_tensor);
		EA_R_OK(get_fairmot_postp_input_tensor_idx(postp_input_map, EA_P_FAIRMOT_INPUT_REG, &input_index));
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[input_index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.reg_tensor);
		EA_R_OK(get_fairmot_postp_input_tensor_idx(postp_input_map, EA_P_FAIRMOT_INPUT_ID, &input_index));
		fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[input_index].p_buffer = \
			(uint8_t *)ea_tensor_data(fairmot_arm_cfg->backbone_ctx.id_tensor);

		// backbone
		output_result = fairmot_arm_cfg->backbone_ctx.output_result;
		output_reid = fairmot_arm_cfg->backbone_ctx.output_reid;
		EA_R_OK(ea_postp_fairmot(fairmot_arm_cfg->backbone_ctx.postp_ctx,
			&fairmot_arm_cfg->backbone_ctx.postp_input,
			MOT_MAX_TRACK_NUM, output_result, &valid_num, output_reid));

		// mot
		reid_dim = fairmot_arm_cfg->backbone_ctx.postp_input.p_tensor[EA_P_FAIRMOT_INPUT_ID].shape[EA_P_C];
		memset(&mot_input, 0, sizeof(mot_input_t));
		mot_input.valid_det_count = valid_num; // valid_num < MOT_MAX_TRACK_NUM
		for (i = 0; i < mot_input.valid_det_count; i++) {
			mot_input.detections[i].class_id = output_result[i].id;
			mot_input.detections[i].score = output_result[i].score;
			mot_input.detections[i].x_start = output_result[i].box.x_start;
			mot_input.detections[i].x_end = output_result[i].box.x_end;
			mot_input.detections[i].y_start = output_result[i].box.y_start;
			mot_input.detections[i].y_end = output_result[i].box.y_end;

			reid_addr = output_reid + reid_dim * i;
			memcpy(mot_input.detections[i].reid, reid_addr, reid_dim);
			#if 0 // for debug use
			FILE *f = fopen("/sdcard/mmcblk1/fairmot/out/reid.bin", "w");
			fwrite(mot_input.detections[i].reid, sizeof(float), MOT_REID_DIM, f);
			fclose(f);
			#endif
		}

		EA_R_OK(mot_process(&fairmot_arm_cfg->mot, &mot_input, mot_result));
	} while (0);

	return rval;
}

static int draw_fairmot_result(nn_arm_context_t *ctx)
{
	int rval = EA_SUCCESS;
	int i;
	char text[MAX_LABEL_LEN];
	mot_result_t *mot_result = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		EA_R_ASSERT(ctx->display != NULL);
		mot_result = (mot_result_t *)ctx->result;

		ea_display_obj_params(ctx->display)->obj_win_w = 1.0;
		ea_display_obj_params(ctx->display)->obj_win_h = 1.0;
		ea_display_obj_params(ctx->display)->font_size = 32;
		ea_display_obj_params(ctx->display)->text_color = EA_16_COLORS_WHITE;

		snprintf(text, MAX_LABEL_LEN, "Frame %d", mot_result->frame_id);
		ea_display_obj_params(ctx->display)->border_thickness = 0;
		ea_display_set_textbox(ctx->display, text, 0, 0,
			ea_display_obj_params(ctx->display)->font_size * strlen(text) * 2 / ea_display_obj_params(ctx->display)->dis_win_w,
			ea_display_obj_params(ctx->display)->font_size * 2 / ea_display_obj_params(ctx->display)->dis_win_h);

		ea_display_obj_params(ctx->display)->border_thickness = 5;
		for (i = 0; i < mot_result->valid_track_count; i++) {
			snprintf(text, MAX_LABEL_LEN, "%d", mot_result->tracks[i].track_id);
			ea_display_obj_params(ctx->display)->box_color = (ea_16_colors_t)(mot_result->tracks[i].track_id % EA_16_COLORS_MAX_NUM);
			ea_display_set_bbox(ctx->display, text,
				mot_result->tracks[i].x_start, mot_result->tracks[i].y_start,
				mot_result->tracks[i].x_end - mot_result->tracks[i].x_start,
				mot_result->tracks[i].y_end - mot_result->tracks[i].y_start);
		}
	} while (0);

	return rval;
}

static int save_mot_result_to_txt(mot_result_t *mot_result, char *img_file_name, int f_result)
{
	int rval = EA_SUCCESS;
	int i = 0;
	char text[MAX_STR_LEN];
	size_t ret;

	do {
		EA_R_ASSERT(mot_result != NULL);
		EA_R_ASSERT(img_file_name != NULL);
		EA_R_ASSERT(f_result > 0);

		// file name
		memset(text, 0, MAX_STR_LEN);
		snprintf(text, MAX_STR_LEN, "%s\n", img_file_name);
		ret = write(f_result, text, strlen(text));
		if (ret != strlen(text)) {
			EA_LOG_ERROR("save img_file_name to txt file error.\n");
			rval = EA_FAIL;
			break;
		}

		// det_num
		memset(text, 0, MAX_STR_LEN);
		snprintf(text, MAX_STR_LEN, "valid_track_count: %d\n", mot_result->valid_track_count);
		ret = write(f_result, text, strlen(text));
		if (ret != strlen(text)) {
			EA_LOG_ERROR("save det_num to txt file error.\n");
			rval = EA_FAIL;
			break;
		}

		// detected object
		for (i = 0; i < mot_result->valid_track_count; i++) {
			memset(text, 0, MAX_STR_LEN);
			snprintf(text, MAX_STR_LEN,
				"class_id: %d, track_id: %d, x_min: %f, y_min: %f, x_max: %f, y_max: %f\n",
				mot_result->tracks[i].class_id,
				mot_result->tracks[i].track_id,
				mot_result->tracks[i].x_start,
				mot_result->tracks[i].y_start,
				mot_result->tracks[i].x_end,
				mot_result->tracks[i].y_end);
			ret = write(f_result, text, strlen(text));
			if (ret != strlen(text)) {
				EA_LOG_ERROR("save bbox to txt file error.\n");
				rval = EA_FAIL;
				break;
			}
		}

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

int fairmot_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	mot_result_t *mot_result = NULL;

	do {
		EA_R_ASSERT(ctx != NULL);
		mot_result = (mot_result_t *)ctx->result;

		EA_R_OK(draw_fairmot_result(ctx));

		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			ea_display_refresh(ctx->display, (void *)(unsigned long)ctx->dsp_pts);
		} else if (ctx->in_mode == NN_ARM_RUN_FILE_MODE) {
			EA_R_OK(ea_display_refresh(ctx->display, (void *)tensor));

			print_result(mot_result);
			// This will save detection results to txt file which is set by user in file mode.
			if (ctx->f_result > 0) {
				EA_R_OK(save_mot_result_to_txt(mot_result, ctx->file_path, ctx->f_result));
			}
		} else {
			EA_LOG_ERROR("nn arm task doesn't support %d mode\n", ctx->in_mode);
		}
	} while (0);

	return rval;
}

