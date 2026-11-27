/*******************************************************************************
 * nn_lua.h
 *
 * History:
 *  2021/07/30  - [Yang Cao] created
 *
 *
 * Copyright (c) 2021 Ambarella International LP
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


#ifndef __NNL_H
#define __NNL_H

#ifdef __cplusplus
extern "C" {
#endif
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#define NNL_MAIN_ITEM_STR "_nn_arm_nms_config_"

#define NNL_SUCCESS (0) /*!< 0, Return success*/
#define NNL_EINVALID (-1) /*!< -1, Invalid arguement*/
#define NNL_EFAULT (-2) /*!< -2, Bad address*/
#define NNL_EPERM (-3) /*!< -3, Operation not permitted*/

int nnl_init(lua_State **L, const char *lua_file);
int nnl_deinit(lua_State *L);

int nnl_get_integer(lua_State *L, const char *item_str, int *item_value,
	int enable_log);
int nnl_get_float(lua_State *L, const char *item_str, float *item_float_value,
	int enable_log);
int nnl_get_str(lua_State *L, const char *item_str, char *item_value,
	int enable_log);
int nnl_get_arrary_integer(lua_State *L, const char *item_str, int arrary_num,
	int *item_value, int enable_log);
int nnl_get_arrary_float(lua_State *L, const char *item_str, int arrary_num,
	float *item_float_value, int enable_log);


#ifdef __cplusplus
}
#endif
#endif
