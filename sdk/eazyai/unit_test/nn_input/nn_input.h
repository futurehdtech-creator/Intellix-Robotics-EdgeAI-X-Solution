/*******************************************************************************
 * nn_input.h
 *
 * History:
 *  2022/08/01  - [Yang Cao] created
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

#ifndef _NN_INPUT_H_
#define _NN_INPUT_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef struct nn_in_context_type_s nn_in_context_type_t;

typedef enum nn_in_src_type_e {
	NN_IN_SRC_CANVAS_BUF = (1 << 0),
	NN_IN_SRC_PYRAMID_BUF = (1 << 1),
	NN_IN_SRC_FILE = (1 << 2)
} nn_in_src_type_t;

typedef struct nn_in_live_params_s {
	int canvas_id;
	int pyramid[2];
	int in_type_map;
} nn_in_live_params_t;

typedef struct nn_in_file_params_s{
	file_type_t file_type[NN_MAX_PORT_NUM];
	char in_dir[NN_MAX_PORT_NUM][MAX_STR_LEN + 1];
	char port_name[NN_MAX_PORT_NUM][MAX_STR_LEN + 1];
	int multi_in_num;
} nn_in_file_params_t;

typedef struct nn_in_context_type_s {
	ea_img_resource_t *img_resource[NN_MAX_PORT_NUM];
	union {
		nn_in_file_params_t file_params;
		nn_in_live_params_t live_params;
	};
} nn_in_context_type_t;

nn_in_context_type_t *nn_in_live_init(nn_in_live_params_t *params);
int nn_in_live_query(nn_in_context_type_t *ctx, ea_img_resource_data_t *img);
void nn_in_live_deinit(nn_in_context_type_t *ctx);

nn_in_context_type_t *nn_in_file_init(nn_in_file_params_t *params);
int nn_in_file_query(nn_in_context_type_t *ctx, ea_img_resource_data_t *img, const char *name);
int nn_in_file_set_file_info(nn_in_context_type_t *ctx, const ea_img_resource_file_info_t *info, int index);
void nn_in_file_deinit(nn_in_context_type_t *ctx);

#ifdef __cplusplus
}
#endif

#endif
