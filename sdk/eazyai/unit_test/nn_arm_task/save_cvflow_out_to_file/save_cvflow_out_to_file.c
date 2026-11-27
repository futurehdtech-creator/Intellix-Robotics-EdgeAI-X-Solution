/*******************************************************************************
 * save_cvflow_out_to_file.c
 *
 * History:
 *  2022/08/17  - [Yang Cao] created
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
#include <unistd.h>
#include <sys/stat.h>
#include <eazyai.h>

#include "nn_arm.h"
#include "nn_arm_show_result.h"
#include "save_cvflow_out_to_file.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

typedef struct nnl_save_result_arm_cfg_s {
	char output_name[MAX_OUT_NUM][MAX_STR_LEN + 1];
} nnl_save_result_arm_cfg_t;

int save_cvflow_out_to_file_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS;
	nnl_save_result_arm_cfg_t *cfg = NULL;
	vp_output_t *vp_out = NULL;
	int i;
	do {
		RVAL_ASSERT(ctx != NULL);
		(void)lua_file;
		cfg = (nnl_save_result_arm_cfg_t *)malloc(sizeof(nnl_save_result_arm_cfg_t));
		if (cfg == NULL) {
			EA_LOG_ERROR("create save_result cfg failed\n");
			rval = EA_FAIL;
			break;
		}
		memset(cfg, 0, sizeof(nnl_save_result_arm_cfg_t));
		vp_out = ctx->vp_output;
		RVAL_ASSERT(vp_out != NULL);
		RVAL_ASSERT(vp_out->out_num < MAX_OUT_NUM);
		RVAL_ASSERT(ctx->output_dir != NULL);
		if (access(ctx->output_dir, F_OK) == 0) {
			RVAL_ASSERT(access(ctx->output_dir, R_OK | W_OK) == 0);
		} else {
			RVAL_OK(mkdir(ctx->output_dir, 0755));
		}
		for (i = 0; i < vp_out->out_num; i++) {
			snprintf(cfg->output_name[i], MAX_STR_LEN, "%s", vp_out->out[i].tensor_name);
		}
		RVAL_BREAK();
		ctx->nn_arm_config = cfg;
	} while (0);
	if (rval < 0) {
		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
	}

	EA_LOG_NOTICE("save cvflow out init\n");

	return rval;
}

void save_cvflow_out_to_file_arm_deinit(nn_arm_context_t *ctx)
{
	if (ctx) {
		if (ctx->nn_arm_config) {
			free(ctx->nn_arm_config);
			ctx->nn_arm_config = NULL;
		}
	}
	EA_LOG_NOTICE("save vp result deinit\n");
}

int save_cvflow_out_to_file_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output, nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	char *ptr = NULL;
	nnl_save_result_arm_cfg_t *cfg;
	ea_tensor_t *out_tensor = NULL;
	char path[4 * MAX_STR_LEN + 1] = {0};
	char file_name[MAX_STR_LEN + 1] = {0};
	const size_t *shape = NULL;
	const ea_data_format_t *fmt = NULL;
	char port_name[MAX_STR_LEN + 1] = {0};
	int i;
	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		(void)labels;
		(void)label_count;
		cfg = (nnl_save_result_arm_cfg_t *)ctx->nn_arm_config;
		RVAL_ASSERT(cfg != NULL);
		RVAL_ASSERT(ctx->file_path != NULL);
		RVAL_ASSERT(strlen(ctx->file_path) > 0);
		ptr = strrchr(ctx->file_path, '/');
		if (ptr == NULL) {
			snprintf(file_name, MAX_STR_LEN, "%s", ctx->file_path);
		} else {
			snprintf(file_name, MAX_STR_LEN, "%s", ptr + 1);
		}
		ptr = strrchr(file_name, '.');
		RVAL_ASSERT(ptr != NULL);
		*ptr = '\0';
		for (i = 0; i < vp_output->out_num; i++) {
			RVAL_ASSERT(get_tensor_by_name_from_output(vp_output, cfg->output_name[i], &out_tensor) == 0);
			RVAL_OK(ea_tensor_sync_cache(out_tensor, EA_VP, EA_CPU));
			memcpy(port_name, cfg->output_name[i], MAX_STR_LEN);
			port_name[MAX_STR_LEN] = '\0';
			while((ptr = strchr(port_name, '/'))) {
				memcpy(ptr, ptr + 1, strlen(ptr + 1));
				ptr[strlen(ptr + 1)] = '\0';
			}
			shape = ea_tensor_shape(out_tensor);
			fmt = ea_tensor_data_format(out_tensor);
			snprintf(path, 4 * MAX_STR_LEN + 1, "%s/%s#%s#%ld-%ld-%ld-%ld#%u-%u-%u-%u.bin",
				ctx->output_dir, file_name, port_name, shape[0], shape[1], shape[2], shape[3],
				fmt->sign, fmt->datasize, fmt->exp_offset, fmt->exp_bits);

			ea_tensor_tofile(out_tensor, path, 0);
			memset(port_name, 0, MAX_STR_LEN + 1);
		}
	} while (0);

	return rval;
}
