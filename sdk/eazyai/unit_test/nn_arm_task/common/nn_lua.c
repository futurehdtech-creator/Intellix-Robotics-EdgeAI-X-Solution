/*******************************************************************************
 * nn_lua.c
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

#include <string.h>
#include <stdlib.h>

#include "nn_lua.h"

#define PRINT_NNL_ERROR(format, args...)	\
	printf("%s:: %s(%d): " format, __FILE__, __func__, __LINE__, ##args)

static int nnl_is_item_exist_str(lua_State *L, const char *item)
{
	int is_exist = 1;

	lua_pushstring(L, item);
	lua_gettable(L, -2);
	if (lua_isnil(L, -1)) {
		is_exist = 0;
		PRINT_NNL_ERROR("item(%s) doesn't exist\n", item);
	}
	lua_pop(L, 1);

	return is_exist;
}

/* index starts from 0 */
static int nnl_is_item_exist_int(lua_State *L, const int item_index)
{
	int is_exist = 1;

	lua_pushinteger(L, item_index + 1);
	lua_gettable(L, -2);
	if (lua_isnil(L, -1)) {
		is_exist = 0;
	}
	lua_pop(L, 1);

	return is_exist;
}

/* index starts from 0 */
static int nnl_get_integer_item_int(lua_State *L, const int item_index,
	int* item_value)
{
	int rtn_val = 0;

	if (nnl_is_item_exist_int(L, item_index)) {
		lua_pushinteger(L, item_index + 1);
		lua_gettable(L, -2);
		*item_value = lua_tointeger(L, -1);
		lua_pop(L, 1);
	} else {
		rtn_val = -1;
	}

	return rtn_val;
}

/* index starts from 0 */
static int nnl_is_item_exist_float(lua_State *L, const int item_index)
{
	int is_exist = 1;

	lua_pushnumber(L, item_index + 1);
	lua_gettable(L, -2);
	if (lua_isnil(L, -1)) {
		is_exist = 0;
	}
	lua_pop(L, 1);

	return is_exist;
}

/* index starts from 0 */
static int nnl_get_float_item_float(lua_State *L, const int item_index,
	double *item_float_value)
{
	int rtn_val = 0;

	if (nnl_is_item_exist_float(L, item_index)) {
		lua_pushnumber(L, item_index + 1);
		lua_gettable(L, -2);
		*item_float_value = lua_tonumber(L, -1);
		lua_pop(L, 1);
	} else {
		rtn_val = -1;
	}

	return rtn_val;
}

static int nnl_get_integer_item_str(lua_State *L, const char *item,
	int *item_value)
{
	int rval = 0;

	if (nnl_is_item_exist_str(L, item)) {
		lua_pushstring(L, item);
		lua_gettable(L, -2);
		*item_value = lua_tointeger(L, -1);
		lua_pop(L, 1);
	} else {
		rval = -1;
	}

	return rval;
}

static int nnl_get_string_item_str(lua_State *L, const char *item,
	char *item_value)
{
	int rtn_val = 0;
	const char* temp = NULL;

	if (nnl_is_item_exist_str(L, item)) {
		lua_pushstring(L, item);
		lua_gettable(L, -2);
		temp = lua_tostring(L, -1);
		memcpy(item_value, temp, strlen(temp) + 1);
		lua_pop(L, 1);
	} else {
		rtn_val = -1;
	}

	return rtn_val;
}

static int nnl_get_double_item_str(lua_State *L, const char *item,
	double *item_double_value)
{
	int rval = 0;

	if (nnl_is_item_exist_str(L, item)) {
		lua_pushstring(L, item);
		lua_gettable(L, -2);
		*item_double_value = lua_tonumber(L, -1);
		lua_pop(L, 1);
	} else {
		rval = -1;
	}

	return rval;
}

static int nnl_get_array_item_num_str(lua_State *L, const char *array_item)
{
	int index = 0;

	if (!nnl_is_item_exist_str(L, array_item)) {
		PRINT_NNL_ERROR("array item(%s) doesn't exist\n", array_item);
		return 0;
	}

	lua_pushstring(L, array_item);
	lua_gettable(L, -2);

	while(1) {
		if (nnl_is_item_exist_float(L, index)) {
			++index;
		} else {
			break;
		}
	}

	lua_pop(L, 1);

	return index;
}

static int nnl_get_array_integer_item_str(lua_State *L, const char *array_item,
	const int array_index, int *item_value)
{
	int rtn_val = 0;

	if (!nnl_is_item_exist_str(L, array_item)) {
		PRINT_NNL_ERROR("array item(%s) doesn't exist\n", array_item);
		return -1;
	}

	lua_pushstring(L, array_item);
	lua_gettable(L, -2);

	if (nnl_get_integer_item_int(L, array_index, item_value)) {
		PRINT_NNL_ERROR("array item(%s) doesn't have item of index(%d)\n",
			array_item, array_index);
		rtn_val = -1;
	}

	lua_pop(L, 1);

	return rtn_val;
}

static int nnl_get_array_float_item_str(lua_State *L, const char *array_item,
	const int array_index, double *item_float_value)
{
	int rtn_val = 0;

	if (!nnl_is_item_exist_str(L, array_item)) {
		PRINT_NNL_ERROR("array item(%s) doesn't exist\n", array_item);
		return -1;
	}

	lua_pushstring(L, array_item);
	lua_gettable(L, -2);

	if (nnl_get_float_item_float(L, array_index, item_float_value)) {
		PRINT_NNL_ERROR("array item(%s) doesn't have item of index(%d)\n",
			array_item, array_index);
		rtn_val = -1;
	}

	lua_pop(L, 1);

	return rtn_val;
}

int nnl_init(lua_State **L, const char *lua_file)
{
	int rval = NNL_SUCCESS;

	do {
		*L = luaL_newstate();
		if (*L == NULL) {
			PRINT_NNL_ERROR("Fail to alloc Lua state!\n");
			rval = NNL_EINVALID;
			break;
		}

		if (lua_file != NULL) {
			if (luaL_loadfile(*L, lua_file) ||
				lua_pcall(*L, 0, 0, 0)) {
				PRINT_NNL_ERROR("Lua error msg is %s!\n", lua_tostring(*L,-1));
				rval = NNL_EINVALID;
				break;
			}
		} else {
			PRINT_NNL_ERROR("INvalid lua_file path!\n");
			rval = NNL_EINVALID;
			break;
		}

		lua_getglobal(*L, NNL_MAIN_ITEM_STR);
		if (lua_isnil(*L, -1)) {
			PRINT_NNL_ERROR("No %s item, invalid file format!\n", NNL_MAIN_ITEM_STR);
			rval = NNL_EINVALID;
			break;
		}
	} while (0);

	return rval;
}

int nnl_deinit(lua_State *L)
{
	int rval = NNL_SUCCESS;

	if (L != NULL) {
		lua_close(L);
	}

	return rval;
}

int nnl_get_integer(lua_State *L, const char *item_str, int *item_value,
	int enable_log)
{
	int rval = NNL_SUCCESS;

	do {
		if ((L == NULL) || (item_str == NULL) || item_value == NULL) {
			PRINT_NNL_ERROR("The 1st, 2nd or 3nd param is NULL!\n");
			rval = NNL_EINVALID;
			break;
		}

		if (nnl_get_integer_item_str(L, item_str, item_value) < 0) {
			PRINT_NNL_ERROR("item(%s) doesn't exist!\n", item_str);
			rval = NNL_EFAULT;
			break;
		}

		if (enable_log) {
			printf("item(%s): %d\n", item_str, *item_value);
		}
	} while (0);

	return rval;
}

int nnl_get_float(lua_State *L, const char *item_str, float *item_float_value,
	int enable_log)
{
	int rval = NNL_SUCCESS;
	double item_double_value = 0.0;

	do {
		if ((L == NULL) || (item_str == NULL) || item_float_value == NULL) {
			PRINT_NNL_ERROR("The 1st, 2nd or 3nd param is NULL!\n");
			rval = NNL_EINVALID;
			break;
		}

		if (nnl_get_double_item_str(L, item_str, &item_double_value) < 0) {
			PRINT_NNL_ERROR("item(%s) doesn't exist!\n", item_str);
			rval = NNL_EFAULT;
			break;
		}

		*item_float_value = (float) item_double_value;
		if (enable_log) {
			printf("item(%s): %f\n", item_str, item_double_value);
		}
	} while (0);

	return rval;
}

int nnl_get_str(lua_State *L, const char *item_str, char *item_value,
	int enable_log)
{
	int rval = NNL_SUCCESS;

	do {
		if ((L == NULL) || (item_str == NULL) || item_value == NULL) {
			PRINT_NNL_ERROR("The 1st, 2nd or 3nd param is NULL!\n");
			rval = NNL_EINVALID;
			break;
		}

		if (nnl_get_string_item_str(L, item_str, item_value) < 0) {
			PRINT_NNL_ERROR("item(%s) doesn't exist!\n", item_str);
			rval = NNL_EFAULT;
			break;
		}

		if (enable_log) {
			printf("item(%s): %s\n", item_str, item_value);
		}
	} while (0);

	return rval;
}

int nnl_get_arrary_integer(lua_State *L, const char *item_str, int arrary_num,
	int *item_value, int enable_log)
{
	int rval = NNL_SUCCESS;
	int i = 0;
	int array_item_num = 0;

	do {
		if ((L == NULL) || (item_str == NULL) || item_value == NULL) {
			PRINT_NNL_ERROR("The 1st, 2nd or 4nd param is NULL!\n");
			rval = NNL_EINVALID;
			break;
		}

		array_item_num = nnl_get_array_item_num_str(L, item_str);
		if (array_item_num == arrary_num) {
			for (i = 0; i < array_item_num; i++) {
				if (nnl_get_array_integer_item_str(L, item_str, i, (item_value + i)) < 0) {
					PRINT_NNL_ERROR("fail to get array integar!\n");
					rval = NNL_EFAULT;
					break;
				}
			}
		} else {
			if (array_item_num > 0) {
				PRINT_NNL_ERROR("item(%s): real arrary num (%d) != request num (%d)\n",
					item_str, array_item_num, arrary_num);
			} else {
				PRINT_NNL_ERROR("item(%s) doesn't exist\n", item_str);
			}
			rval = NNL_EFAULT;
			break;
		}

		if ((rval == NNL_SUCCESS) && enable_log) {
			printf("item(%s)-(%d): {", item_str, array_item_num);
			for (i = 0; i < (array_item_num - 1); i++) {
				printf("%d, ", item_value[i]);
			}
			printf("%d", item_value[i]);
			printf("}\n");
		}
	} while (0);

	return rval;
}

int nnl_get_arrary_float(lua_State *L, const char *item_str, int arrary_num,
	float *item_float_value, int enable_log)
{
	int rval = NNL_SUCCESS;
	int i = 0;
	int array_item_num = 0;
	double item_double_value = 0.0;
	double *item_double_value_p = NULL;

	do {
		if ((L == NULL) || (item_str == NULL) || item_float_value == NULL) {
			PRINT_NNL_ERROR("The 1st, 2nd or 4nd param is NULL!\n");
			rval = NNL_EINVALID;
			break;
		}

		array_item_num = nnl_get_array_item_num_str(L, item_str);
		if (array_item_num == arrary_num) {
			if (enable_log) {
				item_double_value_p = (double *)malloc(array_item_num * sizeof(double));
			}
			for (i = 0; i < array_item_num; i++) {
				if (nnl_get_array_float_item_str(L, item_str, i, &item_double_value) < 0) {
					PRINT_NNL_ERROR("fail to get array float!\n");
					rval = NNL_EFAULT;
					break;
				}
				*(item_float_value + i) = (float) item_double_value;
				if (enable_log) {
					*(item_double_value_p + i) = item_double_value;
				}
			}
		} else {
			if (array_item_num > 0) {
				PRINT_NNL_ERROR("item(%s): real arrary num (%d) != request num (%d)\n",
					item_str, array_item_num, arrary_num);
			} else {
				PRINT_NNL_ERROR("item(%s) doesn't exist\n", item_str);
			}
			rval = NNL_EFAULT;
			break;
		}

		if ((rval == NNL_SUCCESS) && enable_log && array_item_num > 0) {
			printf("item(%s)-(%d): {", item_str, array_item_num);
			for (i = 0; i < (array_item_num - 1); i++) {
				printf("%f, ", item_double_value_p[i]);
			}
			printf("%f", item_double_value_p[i]);
			printf("}\n");
		}

		if (item_double_value_p != NULL) {
			free(item_double_value_p);
			item_double_value_p = NULL;
		}
	} while (0);

	return rval;
}
