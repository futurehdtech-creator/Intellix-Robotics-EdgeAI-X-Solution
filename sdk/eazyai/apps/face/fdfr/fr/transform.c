/*******************************************************************************
 *  transform.c
 *
 * History:
 *  2017/5/19 - [Zhi He] Create
 *
 * Copyright (c) 2016 Ambarella International LP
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
#include "calc.h"

static float __inner_product_10(TFloat *p1, TFloat *p2)
{
	TInteger i = 0;
	float v = p1[0] * p2[0];
	for (i = 1; i < 10; i ++) {
		v += p1[i] * p2[i];
	}
	return v;
}

static TInteger __most_significant_4(TFloat v1, TFloat v2, TFloat v3, TFloat v4)
{
	TInteger most = 0;
	TFloat mv = 0, mv_tmp = 0;

	if (0 < v1) {
		mv = v1;
	} else {
		mv = 0 - v1;
	}

	if (0 < v2) {
		mv_tmp = v2;
	} else {
		mv_tmp = 0 - v2;
	}

	if (mv_tmp > mv) {
		most = 1;
		mv = mv_tmp;
	}

	if (0 < v3) {
		mv_tmp = v3;
	} else {
		mv_tmp = 0 - v3;
	}

	if (mv_tmp > mv) {
		most = 2;
		mv = mv_tmp;
	}

	if (0 < v4) {
		mv_tmp = v4;
	} else {
		mv_tmp = 0 - v4;
	}

	if (mv_tmp > mv) {
		return 3;
	}
	return most;
}

static TInteger __most_significant_3(TFloat v1, TFloat v2, TFloat v3)
{
	TInteger most = 0;
	TFloat mv = 0, mv_tmp = 0;

	if (0 < v1) {
		mv = v1;
	} else {
		mv = 0 - v1;
	}

	if (0 < v2) {
		mv_tmp = v2;
	} else {
		mv_tmp = 0 - v2;
	}

	if (mv_tmp > mv) {
		most = 1;
		mv = mv_tmp;
	}

	if (0 < v3) {
		mv_tmp = v3;
	} else {
		mv_tmp = 0 - v3;
	}

	if (mv_tmp > mv) {
		return 2;
	}

	return most;
}

static TInteger __most_significant_2(TFloat v1, TFloat v2)
{
	TFloat mv = 0, mv_tmp = 0;

	if (0 < v1) {
		mv = v1;
	} else {
		mv = 0 - v1;
	}

	if (0 < v2) {
		mv_tmp = v2;
	} else {
		mv_tmp = 0 - v2;
	}

	if (mv_tmp > mv) {
		return 1;
	}

	return 0;
}

static void __eq_5_multiply_sub(TFloat *eq, TFloat *eq_src, TFloat v)
{
	eq[0] = eq[0] - (eq_src[0] * v);
	eq[1] = eq[1] - (eq_src[1] * v);
	eq[2] = eq[2] - (eq_src[2] * v);
	eq[3] = eq[3] - (eq_src[3] * v);
	eq[4] = eq[4] - (eq_src[4] * v);
}

static void __eq_5_swap(TFloat *eq, TFloat *eq_src)
{
	TFloat v = 0;

	v = eq[0];
	eq[0] = eq_src[0];
	eq_src[0] = v;

	v = eq[1];
	eq[1] = eq_src[1];
	eq_src[1] = v;

	v = eq[2];
	eq[2] = eq_src[2];
	eq_src[2] = v;

	v = eq[3];
	eq[3] = eq_src[3];
	eq_src[3] = v;

	v = eq[4];
	eq[4] = eq_src[4];
	eq_src[4] = v;
}

static void __solve_linear_equations_4x4(TFloat *result, TFloat *matrix, TFloat *target)
{
	TInteger i = 0;
	TFloat eq[4][5];

	for (i = 0; i < 4; i ++) {
		eq[i][0] = matrix[0];
		eq[i][1] = matrix[1];
		eq[i][2] = matrix[2];
		eq[i][3] = matrix[3];
		eq[i][4] = target[i];
		matrix += 4;
	}

	i = __most_significant_4(eq[0][0], eq[1][0], eq[2][0], eq[3][0]);
	if (0 != i) {
		__eq_5_swap(eq[i], eq[0]);
	}

	for (i = 1; i < 4; i ++) {
		__eq_5_multiply_sub(eq[i], eq[0], eq[i][0] / eq[0][0]);
	}

	i = __most_significant_3(eq[1][1], eq[2][1], eq[3][1]);
	if (0 != i) {
		__eq_5_swap(eq[i + 1], eq[1]);
	}

	for (i = 2; i < 4; i ++) {
		__eq_5_multiply_sub(eq[i], eq[1], eq[i][1] / eq[1][1]);
	}

	i = __most_significant_2(eq[2][2], eq[3][2]);
	if (0 != i) {
		__eq_5_swap(eq[3], eq[2]);
	}

	__eq_5_multiply_sub(eq[3], eq[2], eq[3][2] / eq[2][2]);

	for (i = 0; i < 3; i ++) {
		__eq_5_multiply_sub(eq[i], eq[3], eq[i][3] / eq[3][3]);
	}

	for (i = 0; i < 2; i ++) {
		__eq_5_multiply_sub(eq[i], eq[2], eq[i][2] / eq[2][2]);
	}

	__eq_5_multiply_sub(eq[0], eq[1], eq[0][1] / eq[1][1]);

	result[0] = eq[0][4] / eq[0][0];
	result[1] = eq[1][4] / eq[1][1];
	result[2] = eq[2][4] / eq[2][2];
	result[3] = eq[3][4] / eq[3][3];
}

void img_tool_setup_similarity_transform_5(img_tool_similarity_transform_t *tranform,
	TFloat *cur_dim, TFloat *fixed_dim)
{
	TInteger i = 0, j = 0;
	TFloat matrix[4][4];
	TFloat target[4];
	TFloat col[4][10] = {
		{
			fixed_dim[0], fixed_dim[1], fixed_dim[2], fixed_dim[3], fixed_dim[4],
			fixed_dim[5], fixed_dim[6], fixed_dim[7], fixed_dim[8], fixed_dim[9],
		},
		{
			fixed_dim[1], 0 - fixed_dim[0], fixed_dim[3], 0 - fixed_dim[2], fixed_dim[5],
			0 - fixed_dim[4], fixed_dim[7], 0 - fixed_dim[6], fixed_dim[9], 0 - fixed_dim[8],
		},
		{
			1, 0, 1, 0, 1,
			0, 1, 0, 1, 0,
		},
		{
			0, 1, 0, 1, 0,
			1, 0, 1, 0, 1,
		},
	};

	//least squares solution
	for (i = 0; i < 4; i ++) {
		matrix[i][i] = __inner_product_10(col[i], col[i]);
		for (j = i + 1; j < 4; j ++) {
			matrix[j][i] = matrix[i][j] = __inner_product_10(col[i], col[j]);
		}
		target[i] = __inner_product_10(col[i], cur_dim);
	}

	__solve_linear_equations_4x4((TFloat *) tranform, (TFloat *) matrix, target);
	return;
}

void img_tool_similarity_transform(img_tool_similarity_transform_t *tranform,
	TFloat *input, TFloat *output,
	TInteger input_width, TInteger input_height,
	TInteger output_width, TInteger output_height)
{
	TInteger i = 0, j = 0;
	float u, v, u_base, v_base;
	TInteger ui, vi;
	TFloat *input_1 = input + (input_width * input_height);
	TFloat *input_2 = input_1 + (input_width * input_height);
	TFloat *output_1 = output + (output_width * output_height);
	TFloat *output_2 = output_1 + (output_width * output_height);

	for (j = 0; j < output_height; j ++) {
		u_base = tranform->ss * ((float) j) + tranform->tx;
		v_base = tranform->sc * ((float) j) + tranform->ty;
		for (i = 0; i < output_width; i ++, output ++, output_1 ++, output_2 ++) {
			u = u_base + tranform->sc * ((float) i);
			v = v_base - tranform->ss * ((float) i);
			ui = (TInteger) (u + 0.5);
			vi = (TInteger) (v + 0.5);
			if (ui < 0) {
				ui = 0;
			} else if (ui >= ((TFloat) input_width)) {
				ui = input_width - 1;
			}
			if (vi < 0) {
				vi = 0;
			} else if (vi >= ((TFloat) input_height)) {
				vi = input_height - 1;
			}
			output[0] = input[vi * input_width + ui];
			output_1[0] = input_1[vi * input_width + ui];
			output_2[0] = input_2[vi * input_width + ui];
		}
	}

	return;
}

void img_tool_similarity_transform_u8(img_tool_similarity_transform_t *tranform,
	TUI8 *input, TUI8 *output,
	TInteger input_width, TInteger input_height,
	TInteger output_width, TInteger output_height,
	TInteger input_pitch, TInteger output_pitch)
{
	TInteger i = 0, j = 0;
	float u, v, u_base, v_base;
	TInteger ui, vi;
	TUI8 *input_1 = input + (input_pitch * input_height);
	TUI8 *input_2 = input_1 + (input_pitch * input_height);
	TUI8 *output_1 = output + (output_pitch * output_height);
	TUI8 *output_2 = output_1 + (output_pitch * output_height);

	if ((!tranform) || (!input) || (!output) || (!input_width) || (!input_height)
		|| (!output_width) || (!output_height)
		|| (!input_pitch) || (!output_pitch)
		|| (input_pitch < input_width) || (output_pitch < output_width)) {
		return;
	}

	for (j = 0; j < output_height; j ++) {
		u_base = tranform->ss * ((float) j) + tranform->tx;
		v_base = tranform->sc * ((float) j) + tranform->ty;
		for (i = 0; i < output_width; i ++) {
			u = u_base + tranform->sc * ((float) i);
			v = v_base - tranform->ss * ((float) i);
			ui = (TInteger) (u + 0.5);
			vi = (TInteger) (v + 0.5);
			if (ui < 0) {
				ui = 0;
			} else if (ui >= ((TFloat) input_width)) {
				ui = input_width - 1;
			}
			if (vi < 0) {
				vi = 0;
			} else if (vi >= ((TFloat) input_height)) {
				vi = input_height - 1;
			}
			output[i] = input[vi * input_pitch + ui];
			output_1[i] = input_1[vi * input_pitch + ui];
			output_2[i] = input_2[vi * input_pitch + ui];
		}
		output += output_pitch;
		output_1 += output_pitch;
		output_2 += output_pitch;
	}

	return;
}
