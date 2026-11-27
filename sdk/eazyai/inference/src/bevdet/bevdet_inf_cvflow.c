/*******************************************************************************
 * bevdet_inference.c
 *
 * History:
 *  2024/01/09  - [Qiangqiang Zhang] created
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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <float.h>
#include <math.h>
#include <sys/stat.h>

#include "ea_bevdet_inf.h"
#include "bevdet_inf_cvflow.h"


static size_t get_file_bytes(char* filename)
{
	struct stat statbuf;
	size_t size = 0;

	stat(filename, &statbuf);
	size = statbuf.st_size;

	return size;
}

//Input: [image] size: 589824, dim (1, 3, 256, 704), pitch: 768, data_fmt (0, 0, 0, 0)
//Output: [258] size: 163840, dim (1, 80, 16, 44), pitch: 128, data_fmt (1, 0, 0, 0)
//Output: [depth] size: 120832, dim (1, 59, 16, 44), pitch: 128, data_fmt (0, 1, 15, 0)
static int bevdet_backbone_init(ea_bevdet_t *bevdet_inf_ctx, ea_bevdet_params_t *bevdet_inf_params,
	ea_tensor_t **output_feature_tensor, ea_tensor_t **output_depths_tensor)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	ea_net_params_t net_param = {0};
	ea_bevdet_cfg_t *bevdet_cfg = NULL;
	ea_tensor_t *input_tensor = NULL;

	do {
		EA_R_ASSERT(bevdet_inf_ctx != NULL);
		EA_LOG_SET_LOCAL(bevdet_inf_ctx->log_level);

		bevdet_cfg = &bevdet_inf_params->bevdet_cfg;

		memset(&net_param, 0, sizeof(net_param));
		if (bevdet_inf_ctx->log_level == EA_LOG_LEVEL_VERBOSE) {
			net_param.verbose_print = 1;
		}
		bevdet_inf_ctx->backbone.net = ea_net_new(&net_param);
		EA_R_ASSERT(bevdet_inf_ctx->backbone.net != NULL);

		ea_net_config_input(bevdet_inf_ctx->backbone.net, bevdet_cfg->image_view_encoder_input_name);
		ea_net_config_output(bevdet_inf_ctx->backbone.net, bevdet_cfg->image_view_encoder_output_feature_name);
		ea_net_config_output(bevdet_inf_ctx->backbone.net, bevdet_cfg->depth_classification_output_name);

		EA_R_OK(ea_net_load(bevdet_inf_ctx->backbone.net, EA_NET_LOAD_FILE, (void *)bevdet_inf_params->backbone_model_path,
			bevdet_cfg->camera_num/*max_batch:6*/));

		input_tensor = ea_net_input(bevdet_inf_ctx->backbone.net, bevdet_cfg->image_view_encoder_input_name);
		*output_feature_tensor = ea_net_output(bevdet_inf_ctx->backbone.net, bevdet_cfg->image_view_encoder_output_feature_name);
		*output_depths_tensor = ea_net_output(bevdet_inf_ctx->backbone.net, bevdet_cfg->depth_classification_output_name);

		bevdet_inf_ctx->backbone.input_dim[0] = ea_tensor_shape(input_tensor)[EA_N];
		bevdet_inf_ctx->backbone.input_dim[1] = ea_tensor_shape(input_tensor)[EA_C];
		bevdet_inf_ctx->backbone.input_dim[2] = ea_tensor_shape(input_tensor)[EA_H];
		bevdet_inf_ctx->backbone.input_dim[3] = ea_tensor_shape(input_tensor)[EA_W];
		bevdet_inf_ctx->backbone.input_pitch = ea_tensor_pitch(input_tensor);
		memcpy(&bevdet_inf_ctx->backbone.input_df, ea_tensor_data_format(input_tensor), sizeof(ea_data_format_t));

		// for run(), ea_net_update_input()
		snprintf(bevdet_inf_ctx->backbone.input_name, EA_BEVDET_MAX_STR_LEN, "%s", bevdet_cfg->image_view_encoder_input_name);
		bevdet_inf_ctx->backbone.camera_num = bevdet_cfg->camera_num;

		EA_LOG_NOTICE("bevdet_backbone network input size: %ldx%ldx%ldx%ld, pitch: %ld, data_format:%d,%d,%d,%d \n",
			bevdet_inf_ctx->backbone.input_dim[0], bevdet_inf_ctx->backbone.input_dim[1],
			bevdet_inf_ctx->backbone.input_dim[2], bevdet_inf_ctx->backbone.input_dim[3],
			bevdet_inf_ctx->backbone.input_pitch,
			bevdet_inf_ctx->backbone.input_df.sign, bevdet_inf_ctx->backbone.input_df.datasize,
			bevdet_inf_ctx->backbone.input_df.exp_offset, bevdet_inf_ctx->backbone.input_df.exp_bits);
	} while (0);

	if (rval < 0) {
		if (bevdet_inf_ctx->backbone.net) {
			ea_net_free(bevdet_inf_ctx->backbone.net);
			bevdet_inf_ctx->backbone.net = NULL;
		}
	}

	return rval;
}

static void bevdet_backbone_deinit(ea_bevdet_t *bevdet_inf_ctx)
{
	if (bevdet_inf_ctx) {
		if (bevdet_inf_ctx->backbone.net) {
			ea_net_free(bevdet_inf_ctx->backbone.net);
			bevdet_inf_ctx->backbone.net = NULL;
		}
	}
}

static int bevdet_backbone_run(ea_bevdet_t *bevdet_inf_ctx, ea_tensor_t *input_tensor)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	unsigned long inf_start_time = 0;

	do {
		EA_R_ASSERT(bevdet_inf_ctx != NULL);
		EA_LOG_SET_LOCAL(bevdet_inf_ctx->log_level);

		// for cv72, 6,3,256,768
		EA_R_OK(ea_net_update_input(bevdet_inf_ctx->backbone.net, bevdet_inf_ctx->backbone.input_name, input_tensor));

		if (bevdet_inf_ctx->log_level >= EA_LOG_LEVEL_DEBUG) {
			inf_start_time = ea_gettime_us();
		}
		EA_R_OK(ea_net_forward(bevdet_inf_ctx->backbone.net, bevdet_inf_ctx->backbone.camera_num));
		if (bevdet_inf_ctx->log_level >= EA_LOG_LEVEL_DEBUG) {
			printf("For bevdet_backbone, Inference time: %ld us \n", ea_gettime_us() - inf_start_time);
		}
	} while (0);

	return rval;
}

/*
 * input: 0, [gather_indices] dim: (1, 1, 4, 184577), data_fmt: (0, 0, 0, 0)
 * input: 1, [depths]         dim: (6, 59, 16, 44), data_fmt: (0, 1, 15, 0)
 * input: 2, [indices]        dim: (1, 1, 1, 184577), data_fmt: (0, 1, 0, 0)
 * input: 3, [input_features] dim: (6, 80, 16, 44), data_fmt: (1, 0, 0, 0)
 * input: 4, [grp_height_m1]  dim: (1, 1, 1, 16384), data_fmt: (0, 1, 0, 0)
 * output: 0, [out_bev]       dim: (1, 80, 128, 128), data_fmt: (1, 0, 0, 0)
 *
*/
static int bevdet_pool_init(ea_bevdet_t *bevdet_inf_ctx, ea_bevdet_params_t *bevdet_inf_params,
		ea_tensor_t *backbone_output_depths_tensor, ea_tensor_t *backbone_output_feature_tensor,
		ea_tensor_t **pool_output_bev_feature_tensor)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	ea_net_params_t net_param = {0};
	const size_t *tensor_shape = NULL;
	const ea_data_format_t *tensor_data_format = NULL;
	size_t file_bytes = 0;
	ea_bevdet_cfg_t *bevdet_cfg = NULL;
	ea_tensor_t *pool_input_depth_indices_tensor = NULL;
	ea_tensor_t *pool_input_feature_indices_tensor = NULL;
	ea_tensor_t *pool_input_height_tensor = NULL;

	do {
		RVAL_ASSERT(bevdet_inf_ctx != NULL);
		EA_LOG_SET_LOCAL(bevdet_inf_ctx->log_level);

		bevdet_cfg = &bevdet_inf_params->bevdet_cfg;

		memset(&net_param, 0 , sizeof(net_param));
		if (bevdet_inf_ctx->log_level == EA_LOG_LEVEL_VERBOSE) {
			net_param.verbose_print = 1;
		}
		bevdet_inf_ctx->pool.net = ea_net_new(&net_param);
		EA_R_ASSERT(bevdet_inf_ctx->pool.net != NULL);

		ea_net_config_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_depth_indices_name); // from depth_indices_uint8.bin
		ea_net_config_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_depth_name); // from backbone depth
		ea_net_config_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_feature_indices_name); // from feature_indices_uint16.bin
		ea_net_config_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_feature_name); // from backbone feature
		ea_net_config_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_height_name); // from group_height_uint16.bin
		ea_net_config_output(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_output_bev_feature_name); // bev feature

		EA_R_OK(ea_net_load(bevdet_inf_ctx->pool.net, EA_NET_LOAD_FILE, (void *)bevdet_inf_params->pool_model_path, 1));

		/* For output tensor */
		*pool_output_bev_feature_tensor = \
			ea_net_output(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_output_bev_feature_name);

		/* For input tensor */
		// From backbone, input[1], "depths" from backbone
		EA_R_OK(ea_net_update_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_depth_name, \
			backbone_output_depths_tensor));
		// From backbone, input[3], "input_features" from backbone
		EA_R_OK(ea_net_update_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_feature_name, \
			backbone_output_feature_tensor));

		// From bin
		pool_input_depth_indices_tensor = \
			ea_net_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_depth_indices_name);
		pool_input_feature_indices_tensor = \
			ea_net_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_feature_indices_name);
		pool_input_height_tensor = \
			ea_net_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_height_name);

		if (access(bevdet_inf_params->pool_depth_indices_path, F_OK) != 0) {
			EA_LOG_ERROR("bevdet_pool_depth_indices_file: %s does not exist !\n", bevdet_inf_params->pool_depth_indices_path);
			rval = -1;
			break;
		}
		if (access(bevdet_inf_params->pool_feature_indices_path, F_OK) != 0) {
			EA_LOG_ERROR("bevdet_pool_feature_indices_file: %s does not exist !\n", bevdet_inf_params->pool_feature_indices_path);
			rval = -1;
			break;
		}
		if (access(bevdet_inf_params->pool_group_height_path, F_OK) != 0) {
			EA_LOG_ERROR("bevdet_pool_group_height_file: %s does not exist !\n", bevdet_inf_params->pool_group_height_path);
			rval = -1;
			break;
		}

		// input[0], depth_indices_uint8.bin, [gather_indices] dim: (1, 1, 4, 184577), data_fmt: (0, 0, 0, 0)
		tensor_shape = ea_tensor_shape(pool_input_depth_indices_tensor);
		tensor_data_format = ea_tensor_data_format(pool_input_depth_indices_tensor);
		file_bytes = get_file_bytes(bevdet_inf_params->pool_depth_indices_path);
		EA_LOG_DEBUG("For pool_depth_indices_path, shape:%lu,%lu,%lu,%lu, df:%d,%d,%d,%d\n",
			tensor_shape[EA_N], tensor_shape[EA_C], tensor_shape[EA_H], tensor_shape[EA_W],
			tensor_data_format->sign, tensor_data_format->datasize, tensor_data_format->exp_offset, tensor_data_format->exp_bits);
		EA_R_ASSERT(file_bytes == \
			(tensor_shape[EA_N] * tensor_shape[EA_C] * tensor_shape[EA_H] * tensor_shape[EA_W] * (1UL << tensor_data_format->datasize)));

		bevdet_inf_ctx->pool.file_depth_indices_tensor = \
			ea_tensor_new_from_file(EA_OTHER_8BIT, tensor_shape, bevdet_inf_params->pool_depth_indices_path);
		EA_R_ASSERT(bevdet_inf_ctx->pool.file_depth_indices_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(bevdet_inf_ctx->pool.file_depth_indices_tensor, tensor_data_format));
		EA_R_OK(ea_net_update_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_depth_indices_name, bevdet_inf_ctx->pool.file_depth_indices_tensor));
		EA_R_OK(ea_tensor_sync_cache(bevdet_inf_ctx->pool.file_depth_indices_tensor, EA_CPU, EA_VP));

		// input[2], feature_indices_uint16.bin, [indices]        dim: (1, 1, 1, 184577), data_fmt: (0, 1, 0, 0)
		tensor_shape = ea_tensor_shape(pool_input_feature_indices_tensor);
		tensor_data_format = ea_tensor_data_format(pool_input_feature_indices_tensor);
		file_bytes = get_file_bytes(bevdet_inf_params->pool_feature_indices_path);
		EA_LOG_DEBUG("For pool_feature_indices_path, shape:%lu,%lu,%lu,%lu, df:%d,%d,%d,%d\n",
			tensor_shape[EA_N], tensor_shape[EA_C], tensor_shape[EA_H], tensor_shape[EA_W],
			tensor_data_format->sign, tensor_data_format->datasize, tensor_data_format->exp_offset, tensor_data_format->exp_bits);
		EA_R_ASSERT(file_bytes == \
			(tensor_shape[EA_N] * tensor_shape[EA_C] * tensor_shape[EA_H] * tensor_shape[EA_W] * (1UL << tensor_data_format->datasize)));

		bevdet_inf_ctx->pool.file_feature_indices_tensor = \
			ea_tensor_new_from_file(EA_OTHER_16BIT, tensor_shape, bevdet_inf_params->pool_feature_indices_path);
		EA_R_ASSERT(bevdet_inf_ctx->pool.file_feature_indices_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(bevdet_inf_ctx->pool.file_feature_indices_tensor, tensor_data_format));
		EA_R_OK(ea_net_update_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_feature_indices_name, bevdet_inf_ctx->pool.file_feature_indices_tensor));
		EA_R_OK(ea_tensor_sync_cache(bevdet_inf_ctx->pool.file_feature_indices_tensor, EA_CPU, EA_VP));

		// input[4], group_height_uint16.bin, [grp_height_m1]  dim: (1, 1, 1, 16384), data_fmt: (0, 1, 0, 0)
		tensor_shape = ea_tensor_shape(pool_input_height_tensor);
		tensor_data_format = ea_tensor_data_format(pool_input_height_tensor);
		file_bytes = get_file_bytes(bevdet_inf_params->pool_group_height_path);
		EA_LOG_DEBUG("For pool_group_height_path, shape:%lu,%lu,%lu,%lu, df:%d,%d,%d,%d\n",
			tensor_shape[EA_N], tensor_shape[EA_C], tensor_shape[EA_H], tensor_shape[EA_W],
			tensor_data_format->sign, tensor_data_format->datasize, tensor_data_format->exp_offset, tensor_data_format->exp_bits);
		EA_R_ASSERT(file_bytes == \
			(tensor_shape[EA_N] * tensor_shape[EA_C] * tensor_shape[EA_H] * tensor_shape[EA_W] * (1UL << tensor_data_format->datasize)));

		bevdet_inf_ctx->pool.file_group_height_tensor = \
			ea_tensor_new_from_file(EA_OTHER_16BIT, tensor_shape, bevdet_inf_params->pool_group_height_path);
		EA_R_ASSERT(bevdet_inf_ctx->pool.file_group_height_tensor != NULL);
		EA_R_OK(ea_tensor_set_data_format(bevdet_inf_ctx->pool.file_group_height_tensor, tensor_data_format));
		EA_R_OK(ea_net_update_input(bevdet_inf_ctx->pool.net, bevdet_cfg->bev_pool_v2_input_height_name, bevdet_inf_ctx->pool.file_group_height_tensor));
		EA_R_OK(ea_tensor_sync_cache(bevdet_inf_ctx->pool.file_group_height_tensor, EA_CPU, EA_VP));
	} while (0);

	if (rval < 0) {
		if (bevdet_inf_ctx->pool.file_group_height_tensor) {
			ea_tensor_free(bevdet_inf_ctx->pool.file_group_height_tensor);
			bevdet_inf_ctx->pool.file_group_height_tensor = NULL;
		}
		if (bevdet_inf_ctx->pool.file_feature_indices_tensor) {
			ea_tensor_free(bevdet_inf_ctx->pool.file_feature_indices_tensor);
			bevdet_inf_ctx->pool.file_feature_indices_tensor = NULL;
		}
		if (bevdet_inf_ctx->pool.file_depth_indices_tensor) {
			ea_tensor_free(bevdet_inf_ctx->pool.file_depth_indices_tensor);
			bevdet_inf_ctx->pool.file_depth_indices_tensor = NULL;
		}
		if (bevdet_inf_ctx->pool.net) {
			ea_net_free(bevdet_inf_ctx->pool.net);
			bevdet_inf_ctx->pool.net = NULL;
		}
	}

	return rval;
}

static void bevdet_pool_deinit(ea_bevdet_t *bevdet_inf_ctx)
{
	if (bevdet_inf_ctx) {
		if (bevdet_inf_ctx->pool.file_group_height_tensor) {
			ea_tensor_free(bevdet_inf_ctx->pool.file_group_height_tensor);
			bevdet_inf_ctx->pool.file_group_height_tensor = NULL;
		}
		if (bevdet_inf_ctx->pool.file_feature_indices_tensor) {
			ea_tensor_free(bevdet_inf_ctx->pool.file_feature_indices_tensor);
			bevdet_inf_ctx->pool.file_feature_indices_tensor = NULL;
		}
		if (bevdet_inf_ctx->pool.file_depth_indices_tensor) {
			ea_tensor_free(bevdet_inf_ctx->pool.file_depth_indices_tensor);
			bevdet_inf_ctx->pool.file_depth_indices_tensor = NULL;
		}
		if (bevdet_inf_ctx->pool.net) {
			ea_net_free(bevdet_inf_ctx->pool.net);
			bevdet_inf_ctx->pool.net = NULL;
		}
	}
}

static int bevdet_pool_run(ea_bevdet_t *bevdet_inf_ctx)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	unsigned long inf_start_time = 0;

	do {
		EA_R_ASSERT(bevdet_inf_ctx != NULL);
		EA_LOG_SET_LOCAL(bevdet_inf_ctx->log_level);

		if (bevdet_inf_ctx->log_level >= EA_LOG_LEVEL_DEBUG) {
			inf_start_time = ea_gettime_us();
		}
		EA_R_OK(ea_net_forward(bevdet_inf_ctx->pool.net, 1));
		if (bevdet_inf_ctx->log_level >= EA_LOG_LEVEL_DEBUG) {
			printf("For bevdet_pool, Inference time: %ld us \n", ea_gettime_us() - inf_start_time);
		}
	} while (0);

	return rval;
}

static int bevdet_head_init(ea_bevdet_t *bevdet_inf_ctx, ea_bevdet_params_t *bevdet_inf_params,
	ea_tensor_t *pool_output_bev_feature_tensor)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	int i = 0, head_output_num = 0;
	ea_net_params_t net_param = {0};
	ea_bevdet_cfg_t *bevdet_cfg = NULL;

	do {
		EA_R_ASSERT(bevdet_inf_ctx != NULL);
		EA_LOG_SET_LOCAL(bevdet_inf_ctx->log_level);
		bevdet_cfg = &bevdet_inf_params->bevdet_cfg;

		memset(&net_param, 0 , sizeof(net_param));
		if (bevdet_inf_ctx->log_level == EA_LOG_LEVEL_VERBOSE) {
			net_param.verbose_print = 1;
		}
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
		EA_LOG_NOTICE("For bevdet_head, disable_output_fp32_from_fp16_on_non_fp32_arch\n");

		bevdet_inf_ctx->head.net = ea_net_new(&net_param);
		RVAL_ASSERT(bevdet_inf_ctx->head.net != NULL);

		ea_net_config_input(bevdet_inf_ctx->head.net, bevdet_cfg->bev_encoder_input_name); // from BEVDET_POOL network

		head_output_num = bevdet_cfg->pts_bbox_head_task_num * bevdet_cfg->pts_bbox_head_task_output_num;
		EA_R_ASSERT(EA_BEVDET_MAX_OUTPUT_NUM >= head_output_num);
		// Follow the order of lua configuration
		for (i = 0; i < head_output_num; i++) {
			ea_net_config_output(bevdet_inf_ctx->head.net, bevdet_cfg->pts_bbox_head_task_output_name[i]);
		}

		EA_R_OK(ea_net_load(bevdet_inf_ctx->head.net, EA_NET_LOAD_FILE, (void *)bevdet_inf_params->head_model_path, 1));

		/* From bev pool */
		EA_R_OK(ea_net_update_input(bevdet_inf_ctx->head.net, bevdet_cfg->bev_encoder_input_name, pool_output_bev_feature_tensor));

		// output
		bevdet_inf_ctx->head.output_tensor = (ea_tensor_t **)malloc(head_output_num * sizeof(ea_tensor_t *));
		EA_R_ASSERT(bevdet_inf_ctx->head.output_tensor != NULL);
		for (i = 0; i < head_output_num; i++) {
			bevdet_inf_ctx->head.output_tensor[i] = ea_net_output(bevdet_inf_ctx->head.net, bevdet_cfg->pts_bbox_head_task_output_name[i]);
		}
	} while (0);

	if (rval < 0) {
		if (bevdet_inf_ctx->head.output_tensor) {
			free(bevdet_inf_ctx->head.output_tensor);
			bevdet_inf_ctx->head.output_tensor = NULL;
		}

		if (bevdet_inf_ctx->head.net) {
			ea_net_free(bevdet_inf_ctx->head.net);
			bevdet_inf_ctx->head.net = NULL;
		}
	}

	return rval;
}

static void bevdet_head_deinit(ea_bevdet_t *bevdet_inf_ctx)
{
	if (bevdet_inf_ctx) {
		if (bevdet_inf_ctx->head.output_tensor) {
			free(bevdet_inf_ctx->head.output_tensor);
			bevdet_inf_ctx->head.output_tensor = NULL;
		}

		if (bevdet_inf_ctx->head.net) {
			ea_net_free(bevdet_inf_ctx->head.net);
			bevdet_inf_ctx->head.net = NULL;
		}
	}
}

static int bevdet_head_run(ea_bevdet_t *bevdet_inf_ctx, bevdet_inf_cvflow_result_t *bevdet_cvflow_result)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	unsigned long inf_start_time = 0;

	do {
		EA_R_ASSERT(bevdet_inf_ctx != NULL);

		if (bevdet_inf_ctx->log_level >= EA_LOG_LEVEL_DEBUG) {
			inf_start_time = ea_gettime_us();
		}
		EA_R_OK(ea_net_forward(bevdet_inf_ctx->head.net, 1));
		if (bevdet_inf_ctx->log_level >= EA_LOG_LEVEL_DEBUG) {
			printf("For bevdet_head, Inference time: %ld us \n", ea_gettime_us() - inf_start_time);
		}

		bevdet_cvflow_result->output_tensor = bevdet_inf_ctx->head.output_tensor;
	} while (0);

	return rval;
}

int bevdet_inf_cvflow_init(ea_bevdet_t *bevdet_inf_ctx, ea_bevdet_params_t *bevdet_inf_params)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	ea_tensor_t *backbone_output_feature_tensor = NULL, *backbone_output_depths_tensor = NULL;
	ea_tensor_t *pool_output_bev_feature_tensor = NULL;

	do {
		EA_R_ASSERT(bevdet_inf_ctx != NULL);
		EA_LOG_SET_LOCAL(bevdet_inf_ctx->log_level);

		EA_R_OK(bevdet_backbone_init(bevdet_inf_ctx, bevdet_inf_params,
			&backbone_output_feature_tensor, &backbone_output_depths_tensor));
		EA_R_OK(bevdet_pool_init(bevdet_inf_ctx, bevdet_inf_params,
			backbone_output_depths_tensor, backbone_output_feature_tensor, &pool_output_bev_feature_tensor));
		EA_R_OK(bevdet_head_init(bevdet_inf_ctx, bevdet_inf_params, pool_output_bev_feature_tensor));
	} while (0);

	return rval;
}

void bevdet_inf_cvflow_deinit(ea_bevdet_t *bevdet_inf_ctx)
{
	bevdet_head_deinit(bevdet_inf_ctx);
	bevdet_pool_deinit(bevdet_inf_ctx);
	bevdet_backbone_deinit(bevdet_inf_ctx);
}

int bevdet_inf_cvflow_run(ea_bevdet_t *bevdet_inf_ctx,
	ea_tensor_t *input_tensor, bevdet_inf_cvflow_result_t *bevdet_cvflow_result)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);

	do {
		EA_R_OK(bevdet_backbone_run(bevdet_inf_ctx, input_tensor));
		EA_R_OK(bevdet_pool_run(bevdet_inf_ctx));
		EA_R_OK(bevdet_head_run(bevdet_inf_ctx, bevdet_cvflow_result));
	} while (0);

	return rval;
}



