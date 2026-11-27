/*******************************************************************************
 * deeplabv3.c
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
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
#include <stdlib.h>
#include <string.h>

#include <eazyai.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#include "nn_lua.h"
#include "nn_arm.h"
#include "nn_arm_show_result.h"
#include "deeplabv3.h"

#define DEEPLABV3_MAX_NAME_LEN 256

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct nnl_deeplabv3_arm_cfg_s {
	char output_name[DEEPLABV3_MAX_NAME_LEN];
} nnl_deeplabv3_arm_cfg_t;

int deeplabv3_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	lua_State *L = NULL;
	int enable_log = 0;
	segment_result_t *res = NULL;
	nnl_deeplabv3_arm_cfg_t *deeplabv3_cfg = NULL;
	int log_level;
	ea_display_rgba_t colors_table[USED_COLOR_NUM];

	do {
		RVAL_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		deeplabv3_cfg = (nnl_deeplabv3_arm_cfg_t *)malloc(sizeof(nnl_deeplabv3_arm_cfg_t));
		if (deeplabv3_cfg == NULL) {
			EA_LOG_ERROR("create deeplabv3_cfg failed\n");
			rval = EA_FAIL;
			break;
		}
		memset(deeplabv3_cfg, 0, sizeof(nnl_deeplabv3_arm_cfg_t));
		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua file param is NULL!\n");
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

		if (nnl_get_str(L, "deeplabv3_out_node", deeplabv3_cfg->output_name, enable_log)
			!= NNL_SUCCESS) {
			EA_LOG_ERROR("get deeplab3 out node name failed!\n");
			rval = EA_FAIL;
			break;
		}
		ctx->nn_arm_config = deeplabv3_cfg;
		res = (segment_result_t *)malloc(sizeof(segment_result_t));
		RVAL_ASSERT(res != NULL);
		ctx->result = res;
		RVAL_OK(init_color_table(colors_table, USED_COLOR_NUM));
		if (ctx->display != NULL) {
			RVAL_OK(ea_display_set_256_colors_table(ctx->display, colors_table, USED_COLOR_NUM));
		}
		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("deeplabv3 postprocess doesn't support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);
	if (rval < 0) {
		if (deeplabv3_cfg) {
			free(deeplabv3_cfg);
			deeplabv3_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}
	nnl_deinit(L);
	EA_LOG_NOTICE("deeplabv3 init\n");
	return rval;
}

void deeplabv3_arm_deinit(nn_arm_context_t *ctx)
{
	if (ctx) {
		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
	}
	EA_LOG_NOTICE("deeplabv3_deinit\n");
}

int deeplabv3_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	int height, width, pitch, h, w;
	uint8_t id;
	uint8_t *data;
	nnl_deeplabv3_arm_cfg_t *deeplabv3_cfg;
	ea_tensor_t *out_tensor = NULL;
	segment_result_t *res = NULL;
	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		(void)labels;
		(void)label_count;
		res = (segment_result_t *)ctx->result;
		deeplabv3_cfg = (nnl_deeplabv3_arm_cfg_t *)ctx->nn_arm_config;
		RVAL_ASSERT(deeplabv3_cfg != NULL);
		RVAL_ASSERT(get_tensor_by_name_from_output(vp_output, deeplabv3_cfg->output_name, &out_tensor) == 0);
		res->output_tensor = out_tensor;
		memset(res->valid_label_map, 0, sizeof(res->valid_label_map));
		height = ea_tensor_shape(out_tensor)[EA_H];
		width = ea_tensor_shape(out_tensor)[EA_W];
		pitch = ea_tensor_pitch(out_tensor);
		RVAL_OK(ea_tensor_sync_cache(out_tensor, EA_VP, EA_CPU));
		data = (uint8_t *)ea_tensor_data(out_tensor);
		for (h = 0; h < height; h++) {
			for (w = 0; w < width; w++) {
				id = data[h * pitch + w];
				if (res->valid_label_map[id] != 1) {
					res->valid_label_map[id] = 1;
				}
			}
			RVAL_BREAK();
		}
		RVAL_BREAK();
	} while (0);

	return rval;
}
