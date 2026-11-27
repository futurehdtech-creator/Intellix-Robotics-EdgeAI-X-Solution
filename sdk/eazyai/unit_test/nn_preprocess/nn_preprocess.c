/*******************************************************************************
 * nn_preprocess.c
 *
 * History:
 *  2023/02/24  - [Yang Cao] created
 *
 *
 * Copyright (c) 2023 Ambarella International LP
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
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <eazyai.h>

#include "nn_common.h"
#include "nn_preprocess.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

nn_prep_ctx_t *nn_prep_init(nn_prep_params_t *params)
{
	int rval = EA_SUCCESS;
	nn_prep_ctx_t *ctx = NULL;

	do {
		RVAL_ASSERT(params != NULL);
		EA_LOG_SET_LOCAL(params->log_level);
		ctx = (nn_prep_ctx_t *)malloc(sizeof(nn_prep_ctx_t));
		RVAL_ASSERT(ctx != NULL);
		memset(ctx, 0, sizeof(*ctx));
		memcpy(&ctx->params, params, sizeof(*params));
	} while (0);

	if (rval < 0) {
		if (ctx != NULL) {
			free(ctx);
			ctx = NULL;
		}
	}

	return ctx;
}

void nn_prep_deinit(nn_prep_ctx_t *ctx)
{
	if (ctx != NULL) {
		free(ctx);
	}
}

int nn_prep_process(nn_prep_ctx_t *ctx, ea_tensor_t *src, ea_tensor_t **dst, nn_prep_type_t prep_type, int index)
{
	int rval = EA_SUCCESS;
	const size_t *shape = NULL;
	ea_roi_t *roi = NULL;
	ea_tensor_t *tmp = NULL;

	size_t tmp_shape[4] = {0};

	do {
		RVAL_ASSERT(ctx != NULL);
		roi = &(ctx->params.roi[index]);
		switch (prep_type) {
		case NN_PREP_YUV2RGB_NV12:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == YUV_NV12);
			RVAL_ASSERT(ctx->params.out_color_format[index] == RGB_PLANAR);
			RVAL_OK(ea_cvt_color_resize(src, *dst, EA_COLOR_YUV2RGB_NV12, ctx->params.device[index]));
			break;
		case NN_PREP_YUV2BGR_NV12:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == YUV_NV12);
			RVAL_ASSERT(ctx->params.out_color_format[index] == BGR_PLANAR);
			RVAL_OK(ea_cvt_color_resize(src, *dst, EA_COLOR_YUV2BGR_NV12, ctx->params.device[index]));
			break;
		case NN_PREP_YUV2GRAY_NV12:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == YUV_NV12);
			RVAL_ASSERT(ctx->params.out_color_format[index] == GRAYSCALE);
			RVAL_OK(ea_crop_resize(&src, 1, dst, 1, roi, EA_TENSOR_COLOR_MODE_GRAY, ctx->params.device[index]));
			break;
		case NN_PREP_YUV2YUV_NV12:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == YUV_NV12);
			RVAL_ASSERT(ctx->params.out_color_format[index] == YUV_NV12);
			tmp = ea_tensor_new_from_other_roi(src, 0, 0, roi);
			RVAL_OK(tmp != NULL);
			RVAL_OK(ea_crop_resize(&tmp, 1, dst, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, ctx->params.device[index]))
			break;
		case NN_PREP_BGR2RGB:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == BGR_PLANAR);
			RVAL_ASSERT(ctx->params.out_color_format[index] == RGB_PLANAR);
			RVAL_OK(ea_cvt_color_resize(src, *dst, EA_COLOR_BGR2RGB, ctx->params.device[index]));
			break;
		case NN_PREP_BGR2BGR:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == BGR_PLANAR);
			RVAL_ASSERT(ctx->params.out_color_format[index] == BGR_PLANAR)
			RVAL_OK(ea_crop_resize(&src, 1, dst, 1, roi, EA_TENSOR_COLOR_MODE_BGR, ctx->params.device[index]));
			break;
		case NN_PREP_BGR2GRAY:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == BGR_PLANAR);
			RVAL_ASSERT(ctx->params.out_color_format[index] == GRAYSCALE);
			RVAL_OK(ea_cvt_color_resize(src, *dst, EA_COLOR_BGR2GRAY, EA_CPU));
			break;
		case NN_PREP_RGB2BGR:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == RGB_PLANAR)
			RVAL_ASSERT(ctx->params.out_color_format[index] == BGR_PLANAR);
			RVAL_OK(ea_cvt_color_resize(src, *dst, EA_COLOR_RGB2BGR, ctx->params.device[index]));
			break;
		case NN_PREP_RGB2GRAY:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == RGB_PLANAR);
			RVAL_ASSERT(ctx->params.out_color_format[index] == GRAYSCALE);
			RVAL_OK(ea_cvt_color_resize(src, *dst, EA_COLOR_RGB2GRAY, EA_CPU));
			break;
		case NN_PREP_RGB2RGB:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.in_color_format[index] == RGB_PLANAR);
			RVAL_ASSERT(ctx->params.out_color_format[index] == RGB_PLANAR)
			RVAL_OK(ea_crop_resize(&src, 1, dst, 1, roi, EA_TENSOR_COLOR_MODE_RGB, ctx->params.device[index]));
			break;
		case NN_PREP_CROP_RGB:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.out_color_format[index] == RGB_PLANAR);
			shape = ea_tensor_shape(src);
			if (ctx->params.in_color_format[index] == BGR_PLANAR) {
				RVAL_ASSERT(*dst != NULL);
				tmp_shape[EA_N] = shape[EA_N];
				tmp_shape[EA_C] = shape[EA_C];
				tmp_shape[EA_H] = roi->h;
				tmp_shape[EA_W] = roi->w;
				tmp = ea_tensor_new(ea_tensor_dtype(src), tmp_shape, 0);
				RVAL_ASSERT(tmp != NULL);
				RVAL_OK(ea_crop_resize(&src, 1, &tmp, 1, roi, EA_TENSOR_COLOR_MODE_BGR, ctx->params.device[index]));
				RVAL_OK(ea_cvt_color_resize(tmp, *dst, EA_COLOR_BGR2RGB, ctx->params.device[index]));
			} else if (ctx->params.in_color_format[index] == YUV_NV12) {
				tmp = ea_tensor_new_from_other_roi(src, 0, 0, roi);
				RVAL_OK(ea_cvt_color_resize(tmp, *dst, EA_COLOR_YUV2RGB_NV12, ctx->params.device[index]));
			} else {
				EA_LOG_ERROR("Preprocess doesn't support crop color format %d and convert to rgb planner format\n",
					ctx->params.in_color_format[index]);
				rval = EA_FAIL;
			}
			break;
		case NN_PREP_CROP_BGR:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.out_color_format[index] == BGR_PLANAR);
			if (ctx->params.in_color_format[index] == BGR_PLANAR) {
				RVAL_OK(ea_crop_resize(&src, 1, dst, 1, roi, EA_TENSOR_COLOR_MODE_BGR, ctx->params.device[index]));
			} else if (ctx->params.in_color_format[index] == YUV_NV12) {
				tmp = ea_tensor_new_from_other_roi(src, 0, 0, roi);
				RVAL_OK(ea_cvt_color_resize(tmp, *dst, EA_COLOR_YUV2BGR_NV12, ctx->params.device[index]));
			} else {
				EA_LOG_ERROR("Preprocess doesn't support crop color format %d and convert to rgb planner format\n",
					ctx->params.in_color_format[index]);
				rval = EA_FAIL;
			}
			break;
		case NN_PREP_CROP_GRAY:
			RVAL_ASSERT(src != NULL);
			RVAL_ASSERT(dst != NULL && *dst != NULL);
			RVAL_ASSERT(ctx->params.out_color_format[index] == GRAYSCALE);
			if (ctx->params.in_color_format[index] == BGR_PLANAR) {
				shape = ea_tensor_shape(src);
				tmp_shape[EA_N] = shape[EA_N];
				tmp_shape[EA_C] = shape[EA_C];
				tmp_shape[EA_H] = roi->h;
				tmp_shape[EA_W] = roi->w;
				tmp = ea_tensor_new(ea_tensor_dtype(src), tmp_shape, 0);
				RVAL_ASSERT(tmp != NULL);
				RVAL_OK(ea_crop_resize(&src, 1, &tmp, 1, roi, EA_TENSOR_COLOR_MODE_BGR, ctx->params.device[index]));
				RVAL_OK(ea_cvt_color_resize(tmp, *dst, EA_COLOR_BGR2GRAY, EA_CPU));
			} else if (ctx->params.in_color_format[index] == YUV_NV12) {
				RVAL_OK(ea_crop_resize(&src, 1, dst, 1, roi, EA_TENSOR_COLOR_MODE_GRAY, ctx->params.device[index]));
			} else {
				EA_LOG_ERROR("Preprocess doesn't support crop color format %d and convert to rgb planner format\n",
					ctx->params.in_color_format[index]);
				rval = EA_FAIL;
			}
			break;
		default:
			EA_LOG_ERROR("Preprocess doesn't support case %d.\n", prep_type);
			rval = EA_FAIL;
			break;
		}
	} while (0);

	if (tmp != NULL) {
		ea_tensor_free(tmp);
		tmp = NULL;
	}

	return rval;
}
