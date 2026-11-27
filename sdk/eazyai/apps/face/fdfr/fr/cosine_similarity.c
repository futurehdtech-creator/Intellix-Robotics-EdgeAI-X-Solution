/*******************************************************************************
 *  cosine_similarity.c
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

#include <stdio.h>
#include "calc.h"

TFloat asm_neon_consine_distance_float_m16(TFloat *input1, TFloat *input2, TInteger n);

TFloat __cosine_similarity_quadratic_c(TFloat *data_1, TFloat *data_2, TInteger n)
{
	TInteger i = 0;
	TFloat sum1 = 0;
	TFloat sum2 = 0;
	TFloat sum3 = 0;

	for (i = 0; i < n; i ++) {
		sum1 += data_1[i] * data_1[i];
		sum2 += data_2[i] * data_2[i];
		sum3 += data_1[i] * data_2[i];
	}

	if (0 > sum3) {
		return 0;
	}
	return ((sum3 * sum3) / (sum1 * sum2));
}

TFloat cosine_similarity_quadratic(TFloat *vec_1, TFloat *vec_2, TInteger vec_length)
{
	if (vec_1 && vec_2 && vec_length) {
#if 0
		if (!(vec_length & 0xf)) {
			return asm_neon_consine_distance_float_m16(vec_1, vec_2, vec_length);
		} else {
			return __cosine_similarity_quadratic_c(vec_1, vec_2, vec_length);
		}
#else
		return __cosine_similarity_quadratic_c(vec_1, vec_2, vec_length);
#endif
	} else {
		printf("error: null params\n");
		return 0;
	}
}
