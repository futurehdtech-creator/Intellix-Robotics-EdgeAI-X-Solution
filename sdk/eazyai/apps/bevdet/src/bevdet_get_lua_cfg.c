/*******************************************************************************
 * bevdet_get_lua_cfg.c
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "eazyai.h"
#include "bevdet_get_lua_cfg.h"


EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);


struct bevdet_get_lua_ctx_s {
	lua_State *L;
};


bevdet_get_lua_ctx_t *get_lua_cfg_new(const char *cfg_lua_file, int log_level)
{
	int rval = EA_SUCCESS;
	bevdet_get_lua_ctx_t *bevdet_get_lua_ctx = NULL;

	do {
		EA_LOG_SET_LOCAL(log_level);

		bevdet_get_lua_ctx = (bevdet_get_lua_ctx_t *)malloc(sizeof(bevdet_get_lua_ctx_t));
		EA_R_ASSERT(bevdet_get_lua_ctx != NULL);
		memset(bevdet_get_lua_ctx, 0, sizeof(bevdet_get_lua_ctx_t));

		EA_R_OK(ea_lua_init(&bevdet_get_lua_ctx->L, cfg_lua_file));
	} while (0);

	if (rval < 0) {
		if (bevdet_get_lua_ctx) {
			if (bevdet_get_lua_ctx->L) {
				if (ea_lua_deinit(bevdet_get_lua_ctx->L) < 0) {
					EA_LOG_ERROR("ea_lua_deinit failed!\n");
					rval = EA_FAIL;
				}
			}

			free(bevdet_get_lua_ctx);
			bevdet_get_lua_ctx = NULL;
		}
	}

	return bevdet_get_lua_ctx;
}

int get_lua_cfg_free(bevdet_get_lua_ctx_t *bevdet_get_lua_ctx)
{
	int rval = EA_SUCCESS;

	do {
		if (bevdet_get_lua_ctx) {
			if (bevdet_get_lua_ctx->L) {
				if (ea_lua_deinit(bevdet_get_lua_ctx->L) < 0) {
					EA_LOG_ERROR("ea_lua_deinit failed!\n");
					rval = EA_FAIL;
					break;
				}
			}

			free(bevdet_get_lua_ctx);
			bevdet_get_lua_ctx = NULL;
		}
	} while (0);

	return rval;
}

int run_get_lua_cfg(bevdet_get_lua_ctx_t *bevdet_get_lua_ctx, ea_bevdet_cfg_t *bevdet_cfg)
{
	int rval = EA_SUCCESS;
	int i = 0;
	int enable_log = 0;
	char name_buf[EA_BEVDET_MAX_STR_LEN];
	lua_State *L = bevdet_get_lua_ctx->L;

	do {
		EA_R_ASSERT(L != NULL);
		EA_R_ASSERT(bevdet_cfg != NULL);

		if (ea_lua_get_integer(L, "camera_num", &bevdet_cfg->camera_num, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "src_width", &bevdet_cfg->src_width, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "src_height", &bevdet_cfg->src_height, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "input_width", &bevdet_cfg->input_width, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "input_height", &bevdet_cfg->input_height, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "pts_bbox_head_task_num", &bevdet_cfg->pts_bbox_head_task_num, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "pts_bbox_head_task_output_num", &bevdet_cfg->pts_bbox_head_task_output_num, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}


		if (ea_lua_get_integer(L, "bev_encoder_input_width", &bevdet_cfg->bev_encoder_input_width, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "bev_encoder_input_height", &bevdet_cfg->bev_encoder_input_height, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "bev_encoder_input_channel", &bevdet_cfg->bev_encoder_input_channel, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}


		if (ea_lua_get_float(L, "grid_config_depth_min", &bevdet_cfg->grid_config_depth_min, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_float(L, "grid_config_depth_max", &bevdet_cfg->grid_config_depth_max, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_integer(L, "grid_config_depth_num", &bevdet_cfg->grid_config_depth_num, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		if (ea_lua_get_float(L, "bbox_coder_post_center_range_x_min", &bevdet_cfg->bbox_coder_post_center_range_x_min, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_float(L, "bbox_coder_post_center_range_y_min", &bevdet_cfg->bbox_coder_post_center_range_y_min, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_float(L, "bbox_coder_post_center_range_z_min", &bevdet_cfg->bbox_coder_post_center_range_z_min, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_float(L, "bbox_coder_post_center_range_x_max", &bevdet_cfg->bbox_coder_post_center_range_x_max, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_float(L, "bbox_coder_post_center_range_y_max", &bevdet_cfg->bbox_coder_post_center_range_y_max, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_float(L, "bbox_coder_post_center_range_z_max", &bevdet_cfg->bbox_coder_post_center_range_z_max, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}


		if (ea_lua_get_str(L, "pts_nms_type", bevdet_cfg->pts_nms_type, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_R_ASSERT(EA_BEVDET_MAX_TASK_NUM >= bevdet_cfg->pts_bbox_head_task_num);
		if (ea_lua_get_arrary_float(L, "pts_min_radius", bevdet_cfg->pts_bbox_head_task_num, bevdet_cfg->pts_min_radius, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_arrary_float(L, "pts_nms_thr", bevdet_cfg->pts_bbox_head_task_num, bevdet_cfg->pts_nms_thr, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_arrary_integer(L, "pts_bbox_head_task_class_num", bevdet_cfg->pts_bbox_head_task_num,
			bevdet_cfg->pts_bbox_head_task_class_num, enable_log) != EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_arrary_float(L, "pts_nms_rescale_factor", 2 * bevdet_cfg->pts_bbox_head_task_num,
			bevdet_cfg->pts_nms_rescale_factor, enable_log) != EA_SUCCESS) { // {{1.0, 1.0}, {0.7, 0.7}...}
			rval = EA_FAIL;
			break;
		}

		// For bevdet_backbone
		if (ea_lua_get_str(L, "image_view_encoder_input_name", bevdet_cfg->image_view_encoder_input_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_str(L, "depth_classification_output_name", bevdet_cfg->depth_classification_output_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_str(L, "image_view_encoder_output_feature_name", bevdet_cfg->image_view_encoder_output_feature_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		// For bevdet_pool
		if (ea_lua_get_str(L, "bev_pool_v2_input_depth_indices_name", bevdet_cfg->bev_pool_v2_input_depth_indices_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_str(L, "bev_pool_v2_input_depth_name", bevdet_cfg->bev_pool_v2_input_depth_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_str(L, "bev_pool_v2_input_feature_indices_name", bevdet_cfg->bev_pool_v2_input_feature_indices_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_str(L, "bev_pool_v2_input_feature_name", bevdet_cfg->bev_pool_v2_input_feature_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_str(L, "bev_pool_v2_input_height_name", bevdet_cfg->bev_pool_v2_input_height_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (ea_lua_get_str(L, "bev_pool_v2_output_bev_feature_name", bevdet_cfg->bev_pool_v2_output_bev_feature_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		// For bevdet_head
		if (ea_lua_get_str(L, "bev_encoder_input_name", bevdet_cfg->bev_encoder_input_name, enable_log)
			!= EA_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		// bevdet_head_output
		EA_R_ASSERT(EA_BEVDET_MAX_TASK_NUM >= bevdet_cfg->pts_bbox_head_task_num);
		EA_R_ASSERT(EA_BEVDET_OUTPUT_NUM_PER_TASK == bevdet_cfg->pts_bbox_head_task_output_num);

		memset(name_buf, 0, EA_BEVDET_MAX_STR_LEN);
		for (i = 0; i < bevdet_cfg->pts_bbox_head_task_num; i++) {
			snprintf(name_buf, EA_BEVDET_MAX_STR_LEN, "pts_bbox_head_task_%d_output_reg_x_name", i);
			if (ea_lua_get_str(L, name_buf, bevdet_cfg->pts_bbox_head_task_output_name[i * 8 + 0], enable_log)
				!= EA_SUCCESS) {
				rval = EA_FAIL;
				break;
			}

			snprintf(name_buf, EA_BEVDET_MAX_STR_LEN, "pts_bbox_head_task_%d_output_reg_y_name", i);
			if (ea_lua_get_str(L, name_buf, bevdet_cfg->pts_bbox_head_task_output_name[i * 8 + 1], enable_log)
				!= EA_SUCCESS) {
				rval = EA_FAIL;
				break;
			}

			snprintf(name_buf, EA_BEVDET_MAX_STR_LEN, "pts_bbox_head_task_%d_output_height_name", i);
			if (ea_lua_get_str(L, name_buf, bevdet_cfg->pts_bbox_head_task_output_name[i * 8 + 2], enable_log)
				!= EA_SUCCESS) {
				rval = EA_FAIL;
				break;
			}

			snprintf(name_buf, EA_BEVDET_MAX_STR_LEN, "pts_bbox_head_task_%d_output_dim_name", i);
			if (ea_lua_get_str(L, name_buf, bevdet_cfg->pts_bbox_head_task_output_name[i * 8 + 3], enable_log)
				!= EA_SUCCESS) {
				rval = EA_FAIL;
				break;
			}

			snprintf(name_buf, EA_BEVDET_MAX_STR_LEN, "pts_bbox_head_task_%d_output_rot_name", i);
			if (ea_lua_get_str(L, name_buf, bevdet_cfg->pts_bbox_head_task_output_name[i * 8 + 4], enable_log)
				!= EA_SUCCESS) {
				rval = EA_FAIL;
				break;
			}

			snprintf(name_buf, EA_BEVDET_MAX_STR_LEN, "pts_bbox_head_task_%d_output_vel_name", i);
			if (ea_lua_get_str(L, name_buf, bevdet_cfg->pts_bbox_head_task_output_name[i * 8 + 5], enable_log)
				!= EA_SUCCESS) {
				rval = EA_FAIL;
				break;
			}

			snprintf(name_buf, EA_BEVDET_MAX_STR_LEN, "pts_bbox_head_task_%d_output_score_name", i);
			if (ea_lua_get_str(L, name_buf, bevdet_cfg->pts_bbox_head_task_output_name[i * 8 + 6], enable_log)
				!= EA_SUCCESS) {
				rval = EA_FAIL;
				break;
			}

			snprintf(name_buf, EA_BEVDET_MAX_STR_LEN, "pts_bbox_head_task_%d_output_class_name", i);
			if (ea_lua_get_str(L, name_buf, bevdet_cfg->pts_bbox_head_task_output_name[i * 8 + 7], enable_log)
				!= EA_SUCCESS) {
				rval = EA_FAIL;
				break;
			}
		}
	} while (0);

	return rval;
}


