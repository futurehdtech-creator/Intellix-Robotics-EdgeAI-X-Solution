/*******************************************************************************
 * case_ea_preprocess.c
 *
 * History:
 *  2022/12/09  - [Du You] created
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
#include <sys/ioctl.h>
#include <unistd.h>

#include <opencv2/opencv.hpp>

#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>
#include <cavalry_ioctl.h>
#include "cavalry_mem.h"

#include "fixture.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

/**
 * Converting color by CPU.
*/
int p05a_ea_preprocess_cvt_color_resize_cpu_01()
{
	int rval = 0;
	int features;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	ea_tensor_t *nv12_tensor = NULL;
	ea_tensor_t *rgb_tensor = NULL;
	ea_tensor_t *bgr_tensor = NULL;
	size_t shape[EA_DIM] = {1, 3, 0, 0};
	int channel_id = 0;
	char out_path_1[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path_2[2 * MAX_PATH_STRLEN + 1] = {0};

	do {
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		features = EA_ENV_ENABLE_IAV | EA_ENV_ENABLE_CAVALRY;
		EA_R_OK(ea_env_open(features));

		img_resource = ea_img_resource_new(EA_PYRAMID, (void *)(unsigned long)channel_id);
		EA_R_OK(img_resource != NULL);

		memset(&data, 0, sizeof(ea_img_resource_data_t));
		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));

		nv12_tensor = data.tensor_group[1]; // layer 1 is 720x480

		shape[EA_H] = ea_tensor_shape(nv12_tensor)[EA_H];
		shape[EA_W] = ea_tensor_shape(nv12_tensor)[EA_W];
		rgb_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(rgb_tensor != NULL);
		bgr_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(bgr_tensor != NULL);

		rval = ea_cvt_color_resize(nv12_tensor, rgb_tensor, EA_COLOR_YUV2RGB_NV12, EA_CPU);
		EA_R_ASSERT(rval < 0);
		rval = 0;

		EA_R_OK(ea_utils_env_callbacks_register());

		EA_R_OK(ea_cvt_color_resize(nv12_tensor, rgb_tensor, EA_COLOR_YUV2RGB_NV12, EA_CPU));
		EA_R_OK(ea_cvt_color_resize(rgb_tensor, bgr_tensor, EA_COLOR_RGB2BGR, EA_CPU));
		snprintf(out_path_1, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_cvt_color_resize_cpu_01_out_1.png");
		EA_R_OK(ea_tensor_to_image(nv12_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path_1));
		snprintf(out_path_2, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_cvt_color_resize_cpu_01_out_2.png");
		EA_R_OK(ea_tensor_to_image(bgr_tensor, EA_TENSOR_COLOR_MODE_BGR, out_path_2));
		EA_R_OK(file_binary_compare_equal(out_path_1, out_path_2));
		// EA_R_OK(manual_confirm("Does %s have the content of canvas 1?", out_path));

		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_tensor_free(rgb_tensor);
		ea_tensor_free(bgr_tensor);
		ea_img_resource_free(img_resource);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (img_resource) {
			ea_img_resource_free(img_resource);
		}

		if (rgb_tensor) {
			ea_tensor_free(rgb_tensor);
		}

		if (bgr_tensor) {
			ea_tensor_free(bgr_tensor);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Converting color by VP. Mainly check RGB -> YUV_NV12
*/
int p01a_ea_preprocess_cvt_color_resize_nv12_vp_01()
{
	int rval = 0;
	int features;
	ea_tensor_t *nv12_tensor = NULL;
	ea_tensor_t *rgb_tensor = NULL;
	ea_tensor_t *bgr_tensor = NULL;
	size_t shape[EA_DIM] = {1, 1, 0, 0};
	char out_path_1[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path_2[2 * MAX_PATH_STRLEN + 1] = {0};
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_env_arch_t arch = EA_ENV_ARCH_INVALID;

	do {
		arch = ea_env_arch();
		if (arch == EA_ENV_ARCH_CV28) {
			EA_LOG_NOTICE("Bypass test %s for arch CV28.\n", __FUNCTION__);
			rval = EA_SUCCESS;
			break;
		}
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);
		features = EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_VPROC;
		EA_R_OK(ea_env_open(features));
		EA_R_OK(ea_utils_env_callbacks_register());
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "dog.png");
		bgr_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(bgr_tensor != NULL);
		EA_R_ASSERT(ea_tensor_shape(bgr_tensor) != NULL);
		shape[EA_H] = ea_tensor_shape(bgr_tensor)[EA_H] * 3 >> 1;
		shape[EA_W] = ea_tensor_shape(bgr_tensor)[EA_W];
		nv12_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(nv12_tensor != NULL);
		EA_R_OK(ea_cvt_color_resize(bgr_tensor, nv12_tensor, EA_COLOR_BGR2YUV_NV12, EA_VP));
		snprintf(out_path_1, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(),
			"p00a_ea_preprocess_cvt_color_resize_nv12_vp_01_out_1.png");
		EA_R_OK(ea_tensor_to_image(nv12_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path_1));

		shape[EA_C] = 3;
		shape[EA_H] = ea_tensor_shape(bgr_tensor)[EA_H];
		rgb_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(rgb_tensor != NULL);
		EA_R_OK(ea_cvt_color_resize(bgr_tensor, rgb_tensor, EA_COLOR_BGR2RGB, EA_VP));
		memset(ea_tensor_data(nv12_tensor), 0, ea_tensor_size(nv12_tensor));
		ea_tensor_sync_cache(nv12_tensor, EA_CPU, EA_VP);
		EA_R_OK(ea_cvt_color_resize(rgb_tensor, nv12_tensor, EA_COLOR_RGB2YUV_NV12, EA_VP));
		snprintf(out_path_2, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(),
			"p00a_ea_preprocess_cvt_color_resize_nv12_vp_01_out_2.png");
		EA_R_OK(ea_tensor_to_image(nv12_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path_2));
		EA_R_OK(file_binary_compare_equal(out_path_1, out_path_2));

		ea_tensor_free(rgb_tensor);
		ea_tensor_free(bgr_tensor);
		ea_tensor_free(nv12_tensor);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (rgb_tensor) {
			ea_tensor_free(rgb_tensor);
		}

		if (bgr_tensor) {
			ea_tensor_free(bgr_tensor);
		}

		if (nv12_tensor) {
			ea_tensor_free(nv12_tensor);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Converting color by CPU. Mainly check RGB -> YUV_NV12
*/
int p00a_ea_preprocess_cvt_color_resize_nv12_cpu_01()
{
	int rval = 0;
	int features;
	ea_tensor_t *nv12_tensor = NULL;
	ea_tensor_t *rgb_tensor = NULL;
	ea_tensor_t *bgr_tensor = NULL;
	size_t shape[EA_DIM] = {1, 1, 0, 0};
	char out_path_1[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path_2[2 * MAX_PATH_STRLEN + 1] = {0};
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};

	do {
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);
		features = EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_VPROC;
		EA_R_OK(ea_env_open(features));
		EA_R_OK(ea_utils_env_callbacks_register());
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "dog.png");
		bgr_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(bgr_tensor != NULL);
		EA_R_ASSERT(ea_tensor_shape(bgr_tensor) != NULL);
		shape[EA_H] = ea_tensor_shape(bgr_tensor)[EA_H] * 3 >> 1;
		shape[EA_W] = ea_tensor_shape(bgr_tensor)[EA_W];
		nv12_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(nv12_tensor != NULL);
		EA_R_OK(ea_cvt_color_resize(bgr_tensor, nv12_tensor, EA_COLOR_BGR2YUV_NV12, EA_CPU));
		snprintf(out_path_1, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(),
			"p00a_ea_preprocess_cvt_color_resize_nv12_cpu_01_out_1.png");
		EA_R_OK(ea_tensor_to_image(nv12_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path_1));

		shape[EA_C] = 3;
		shape[EA_H] = ea_tensor_shape(bgr_tensor)[EA_H];
		rgb_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(rgb_tensor != NULL);
		EA_R_OK(ea_cvt_color_resize(bgr_tensor, rgb_tensor, EA_COLOR_BGR2RGB, EA_CPU));
		memset(ea_tensor_data(nv12_tensor), 0, ea_tensor_size(nv12_tensor));
		ea_tensor_sync_cache(nv12_tensor, EA_CPU, EA_VP);
		EA_R_OK(ea_cvt_color_resize(rgb_tensor, nv12_tensor, EA_COLOR_RGB2YUV_NV12, EA_CPU));
		snprintf(out_path_2, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(),
			"p00a_ea_preprocess_cvt_color_resize_nv12_cpu_01_out_2.png");
		EA_R_OK(ea_tensor_to_image(nv12_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path_2));
		EA_R_OK(file_binary_compare_equal(out_path_1, out_path_2));

		ea_tensor_free(rgb_tensor);
		ea_tensor_free(bgr_tensor);
		ea_tensor_free(nv12_tensor);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (rgb_tensor) {
			ea_tensor_free(rgb_tensor);
		}

		if (bgr_tensor) {
			ea_tensor_free(bgr_tensor);
		}

		if (nv12_tensor) {
			ea_tensor_free(nv12_tensor);
		}

		ea_env_close();
	}

	return rval;
}


/**
 * Crop and resize by CPU.
*/
int p00a_ea_preprocess_crop_resize_cpu_02()
{
	int rval = 0;
	ea_tensor_t *png_tensor = NULL;
	ea_tensor_t *out_tensor = NULL;
	size_t shape[EA_DIM];
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_roi_t roi;

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "dog.png");
		EA_R_OK(ea_utils_env_callbacks_register());
		png_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(png_tensor != NULL);

		shape[EA_N] = ea_tensor_shape(png_tensor)[EA_N];
		shape[EA_C] = ea_tensor_shape(png_tensor)[EA_C];
		shape[EA_H] = ea_tensor_shape(png_tensor)[EA_H] / 2;
		shape[EA_W] = ea_tensor_shape(png_tensor)[EA_W] / 2;
		out_tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(out_tensor != NULL);

		roi.x = 0;
		roi.y = 0;
		roi.w = ea_tensor_shape(png_tensor)[EA_W];
		roi.h = ea_tensor_shape(png_tensor)[EA_H];
		EA_R_OK(ea_crop_resize(&png_tensor, 1, &out_tensor, 1, &roi, EA_TENSOR_COLOR_MODE_BGR, EA_CPU));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_crop_resize_cpu_02_out.png");
		EA_R_OK(ea_tensor_to_image(out_tensor, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_crop_resize_cpu_02_out.png");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_tensor_free(png_tensor);
		ea_tensor_free(out_tensor);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (png_tensor) {
			ea_tensor_free(png_tensor);
		}

		if (out_tensor) {
			ea_tensor_free(out_tensor);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Rotate and flip image by VP.
*/
int p01a_ea_preprocess_rotate_flip_vp_03()
{
	int rval = 0;
	ea_tensor_t *nv12_file_tensor = NULL;
	ea_tensor_t *nv12_tensor = NULL;
	ea_tensor_t *bgr_tensor = NULL;
	ea_tensor_t *out_nv12 = NULL;
	ea_tensor_t *out_nv12_rot = NULL;
	ea_tensor_t *out_gray = NULL;
	ea_tensor_t *out_gray_rot = NULL;
	ea_tensor_t *out_rgb = NULL;
	ea_tensor_t *out_rgb_rot = NULL;
	size_t shape[EA_DIM];
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_VPROC));
		EA_R_OK(ea_utils_env_callbacks_register());

		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 480;
		shape[EA_W] = 720;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "nv12_720x480.bin");
		nv12_file_tensor = ea_tensor_new_nv12_from_file(shape, in_path); // Y and UV stores in two tensors.
		EA_R_ASSERT(nv12_file_tensor != NULL);
		EA_R_ASSERT(ea_tensor_shape(nv12_file_tensor)[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(nv12_file_tensor)[EA_C] == 1);
		EA_R_ASSERT(ea_tensor_shape(nv12_file_tensor)[EA_H] == 480);
		EA_R_ASSERT(ea_tensor_shape(nv12_file_tensor)[EA_W] == 720);
		EA_R_ASSERT(ea_tensor_related(nv12_file_tensor) != NULL);
		EA_R_ASSERT(ea_tensor_shape(ea_tensor_related(nv12_file_tensor))[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_tensor_related(nv12_file_tensor))[EA_C] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_tensor_related(nv12_file_tensor))[EA_H] == 240);
		EA_R_ASSERT(ea_tensor_shape(ea_tensor_related(nv12_file_tensor))[EA_W] == 720);
		EA_R_ASSERT(ea_tensor_pitch(nv12_file_tensor) == ea_tensor_pitch(ea_tensor_related(nv12_file_tensor)));

		shape[EA_C] = 1;
		shape[EA_H] = 480 * 3 / 2;
		shape[EA_W] = 720;
		nv12_tensor = ea_tensor_new(EA_U8, shape, ea_tensor_pitch(nv12_file_tensor)); // build a tensor to store Y and UV together to adapt ea_rotate_flip.
		memcpy(ea_tensor_data(nv12_tensor), ea_tensor_data(nv12_file_tensor),
			shape[EA_H] * ea_tensor_pitch(nv12_tensor) * 2 / 3);
		memcpy((uint8_t *)ea_tensor_data(nv12_tensor) + shape[EA_H] * ea_tensor_pitch(nv12_tensor) * 2 / 3,
			ea_tensor_data(ea_tensor_related(nv12_file_tensor)),
			shape[EA_H] * ea_tensor_pitch(nv12_tensor) / 3);
		ea_tensor_sync_cache(nv12_tensor, EA_CPU, EA_VP);

		// can't use ea_cvt_color_resize(nv12_tensor, ...) to get rgb_tensor here, because YUV->RGB result is different on CV7x.
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "rgb_720x480.jpg");
		bgr_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(bgr_tensor != NULL);

		shape[EA_C] = 1;
		shape[EA_H] = 480 * 3 / 2;
		shape[EA_W] = 720;
		out_nv12 = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(out_nv12 != NULL);

		shape[EA_C] = 1;
		shape[EA_H] = 720 * 3 / 2;
		shape[EA_W] = 480;
		out_nv12_rot = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(out_nv12_rot != NULL);

		shape[EA_C] = 1;
		shape[EA_H] = 480;
		shape[EA_W] = 720;
		out_gray = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(out_gray != NULL);

		shape[EA_C] = 1;
		shape[EA_H] = 720;
		shape[EA_W] = 480;
		out_gray_rot = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(out_gray_rot != NULL);

		shape[EA_C] = 3;
		shape[EA_H] = 480;
		shape[EA_W] = 720;
		out_rgb = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(out_rgb != NULL);

		shape[EA_C] = 3;
		shape[EA_H] = 720;
		shape[EA_W] = 480;
		out_rgb_rot = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(out_rgb_rot != NULL);

		if (ea_env_arch() != EA_ENV_ARCH_CV72 && ea_env_arch() != EA_ENV_ARCH_CV75) { // CV7x doesn't support rotating UV data with vproc.
			EA_R_OK(ea_rotate_flip(nv12_tensor, out_nv12, 0x00, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
			// It’s weird that the YUV2BGR result is effected by the width of NV12 data with the prebuild OpenCV lib 4.5.0.
			// But it’s OK with the yocto-build OpenCV lib 4.5.5.
			// It’s also OK with the python3 OpenCV lib 3.4.10.37, 4.4.0.46 and 4.5.1.48.
			// Use binary compare here instead of jpg compare to avoid the issue.
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_00.jpg");
			EA_R_OK(ea_tensor_to_image(out_nv12, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_00.bin");
			EA_R_OK(ea_tensor_tofile(out_nv12, out_path, 0));
			snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_nv12_00.bin");
			EA_R_OK(file_binary_compare_equal(in_path, out_path));

			EA_R_OK(ea_rotate_flip(nv12_tensor, out_nv12_rot, 0x01, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_01.jpg");
			EA_R_OK(ea_tensor_to_image(out_nv12_rot, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_01.bin");
			EA_R_OK(ea_tensor_tofile(out_nv12_rot, out_path, 0));
			snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_nv12_01.bin");
			EA_R_OK(file_binary_compare_equal(in_path, out_path));

			EA_R_OK(ea_rotate_flip(nv12_tensor, out_nv12, 0x02, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_02.jpg");
			EA_R_OK(ea_tensor_to_image(out_nv12, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_02.bin");
			EA_R_OK(ea_tensor_tofile(out_nv12, out_path, 0));
			snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_nv12_02.bin");
			EA_R_OK(file_binary_compare_equal(in_path, out_path));

			EA_R_OK(ea_rotate_flip(nv12_tensor, out_nv12_rot, 0x03, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_03.jpg");
			EA_R_OK(ea_tensor_to_image(out_nv12_rot, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_03.bin");
			EA_R_OK(ea_tensor_tofile(out_nv12_rot, out_path, 0));
			snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_nv12_03.bin");
			EA_R_OK(file_binary_compare_equal(in_path, out_path));

			EA_R_OK(ea_rotate_flip(nv12_tensor, out_nv12, 0x04, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_04.jpg");
			EA_R_OK(ea_tensor_to_image(out_nv12, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_04.bin");
			EA_R_OK(ea_tensor_tofile(out_nv12, out_path, 0));
			snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_nv12_04.bin");
			EA_R_OK(file_binary_compare_equal(in_path, out_path));

			EA_R_OK(ea_rotate_flip(nv12_tensor, out_nv12_rot, 0x05, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_05.jpg");
			EA_R_OK(ea_tensor_to_image(out_nv12_rot, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_05.bin");
			EA_R_OK(ea_tensor_tofile(out_nv12_rot, out_path, 0));
			snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_nv12_05.bin");
			EA_R_OK(file_binary_compare_equal(in_path, out_path));

			EA_R_OK(ea_rotate_flip(nv12_tensor, out_nv12, 0x06, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_06.jpg");
			EA_R_OK(ea_tensor_to_image(out_nv12, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_06.bin");
			EA_R_OK(ea_tensor_tofile(out_nv12, out_path, 0));
			snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_nv12_06.bin");
			EA_R_OK(file_binary_compare_equal(in_path, out_path));

			EA_R_OK(ea_rotate_flip(nv12_tensor, out_nv12_rot, 0x07, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_07.jpg");
			EA_R_OK(ea_tensor_to_image(out_nv12_rot, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
			snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_nv12_07.bin");
			EA_R_OK(ea_tensor_tofile(out_nv12_rot, out_path, 0));
			snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_nv12_07.bin");
			EA_R_OK(file_binary_compare_equal(in_path, out_path));
		}

		EA_R_OK(ea_rotate_flip(nv12_file_tensor, out_gray, 0x00, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_gray_00.jpg");
		EA_R_OK(ea_tensor_to_image(out_gray, EA_TENSOR_COLOR_MODE_GRAY, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_gray_00.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(nv12_file_tensor, out_gray_rot, 0x01, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_gray_01.jpg");
		EA_R_OK(ea_tensor_to_image(out_gray_rot, EA_TENSOR_COLOR_MODE_GRAY, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_gray_01.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(nv12_file_tensor, out_gray, 0x02, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_gray_02.jpg");
		EA_R_OK(ea_tensor_to_image(out_gray, EA_TENSOR_COLOR_MODE_GRAY, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_gray_02.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(nv12_file_tensor, out_gray_rot, 0x03, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_gray_03.jpg");
		EA_R_OK(ea_tensor_to_image(out_gray_rot, EA_TENSOR_COLOR_MODE_GRAY, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_gray_03.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(nv12_file_tensor, out_gray, 0x04, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_gray_04.jpg");
		EA_R_OK(ea_tensor_to_image(out_gray, EA_TENSOR_COLOR_MODE_GRAY, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_gray_04.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(nv12_file_tensor, out_gray_rot, 0x05, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_gray_05.jpg");
		EA_R_OK(ea_tensor_to_image(out_gray_rot, EA_TENSOR_COLOR_MODE_GRAY, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_gray_05.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(nv12_file_tensor, out_gray, 0x06, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_gray_06.jpg");
		EA_R_OK(ea_tensor_to_image(out_gray, EA_TENSOR_COLOR_MODE_GRAY, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_gray_06.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(nv12_file_tensor, out_gray_rot, 0x07, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_gray_07.jpg");
		EA_R_OK(ea_tensor_to_image(out_gray_rot, EA_TENSOR_COLOR_MODE_GRAY, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_gray_07.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb, 0x00, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_00.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_00.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb_rot, 0x01, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_01.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb_rot, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_01.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb, 0x02, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_02.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_02.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb_rot, 0x03, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_03.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb_rot, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_03.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb, 0x04, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_04.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_04.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb_rot, 0x05, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_05.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb_rot, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_05.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb, 0x06, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_06.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_06.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb_rot, 0x07, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_07.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb_rot, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_07.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb, 0x08, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_08.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_00.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb_rot, 0x09, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_09.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb_rot, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_01.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb, 0x0A, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_0A.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_02.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb_rot, 0x0B, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_0B.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb_rot, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_03.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb, 0x0C, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_0C.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_04.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb_rot, 0x0D, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_0D.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb_rot, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_05.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb, 0x0E, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_0E.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_06.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));
		EA_R_OK(ea_rotate_flip(bgr_tensor, out_rgb_rot, 0x0F, EA_TENSOR_COLOR_MODE_BGR, EA_VP));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_rotate_flip_vp_03_out_bgr_0F.jpg");
		EA_R_OK(ea_tensor_to_image(out_rgb_rot, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_rotate_flip_vp_03_out_bgr_07.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_tensor_free(nv12_file_tensor);
		ea_tensor_free(nv12_tensor);
		ea_tensor_free(bgr_tensor);
		ea_tensor_free(out_nv12);
		ea_tensor_free(out_nv12_rot);
		ea_tensor_free(out_gray);
		ea_tensor_free(out_gray_rot);
		ea_tensor_free(out_rgb);
		ea_tensor_free(out_rgb_rot);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (nv12_file_tensor) {
			ea_tensor_free(nv12_file_tensor);
		}

		if (nv12_tensor) {
			ea_tensor_free(nv12_tensor);
		}

		if (bgr_tensor) {
			ea_tensor_free(bgr_tensor);
		}

		if (out_nv12) {
			ea_tensor_free(out_nv12);
		}

		if (out_nv12_rot) {
			ea_tensor_free(out_nv12_rot);
		}

		if (out_gray) {
			ea_tensor_free(out_gray);
		}

		if (out_gray_rot) {
			ea_tensor_free(out_gray_rot);
		}

		if (out_rgb) {
			ea_tensor_free(out_rgb);
		}

		if (out_rgb_rot) {
			ea_tensor_free(out_rgb_rot);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Crop and resize image which has size larger than 4096.
*/
int p01a_ea_preprocess_crop_resize_5312x3984_04()
{
	int rval = 0;
	ea_tensor_t *img = NULL;
	ea_tensor_t *dst[3] = {NULL};
	ea_roi_t roi_group[3] = {{0, 0, 1000, 2000}, {1000, 0, 1000, 2000}, {2000, 0, 1000, 2000}};
	size_t shape[EA_DIM] = {0};
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	int i;

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_arch_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_VPROC));
		EA_R_OK(ea_utils_env_callbacks_register());

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "dog_5312x3984.jpg");
		img = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(img != NULL);

		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 500;
		shape[EA_W] = 250;
		for (i = 0; i < 3; i++) {
			dst[i] = ea_tensor_new(EA_U8, shape, 0);
			EA_R_ASSERT(dst[i] != NULL);
		}
		EA_R_BREAK();

		EA_R_OK(ea_crop_resize(&img, 1, dst, 3, roi_group, EA_TENSOR_COLOR_MODE_BGR, EA_VP));

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_crop_resize_5312x3984_04_1.jpg");
		EA_R_OK(ea_tensor_to_image(dst[0], EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_p01a_ea_crop_resize_5312x3984_04_1.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_crop_resize_5312x3984_04_2.jpg");
		EA_R_OK(ea_tensor_to_image(dst[1], EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_p01a_ea_crop_resize_5312x3984_04_2.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_crop_resize_5312x3984_04_3.jpg");
		EA_R_OK(ea_tensor_to_image(dst[2], EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_p01a_ea_crop_resize_5312x3984_04_3.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));


		EA_R_OK(ea_crop_resize_vproc_ext(&img, 1, dst, 3, roi_group, EA_TENSOR_COLOR_MODE_BGR, EA_VP_RESIZE_MUL_STEPS));

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_crop_resize_5312x3984_04_4.jpg");
		EA_R_OK(ea_tensor_to_image(dst[0], EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_p01a_ea_crop_resize_5312x3984_04_1.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_crop_resize_5312x3984_04_5.jpg");
		EA_R_OK(ea_tensor_to_image(dst[1], EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_p01a_ea_crop_resize_5312x3984_04_2.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_crop_resize_5312x3984_04_6.jpg");
		EA_R_OK(ea_tensor_to_image(dst[2], EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_p01a_ea_crop_resize_5312x3984_04_3.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_tensor_free(img);
		for (i = 0; i < 3; i++) {
			ea_tensor_free(dst[i]);
		}

		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (img) {
			ea_tensor_free(img);
		}

		for (i = 0; i < 3; i++) {
			if(dst[i]) {
				ea_tensor_free(dst[i]);
			}
		}

		ea_env_close();
	}

	return rval;
}

/**
 * DSP image scale.
*/
int p06a_ea_preprocess_crop_resize_dsp_05()
{
	int rval = 0;
	ea_tensor_t *nv12_tensor = NULL;
	ea_tensor_t *anon_mem_src = NULL;
	ea_tensor_t *anon_mem_dst = NULL;
	size_t shape[EA_DIM] = {0};
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	size_t i;
	uint8_t *src_data = NULL;
	uint8_t *dst_data = NULL;

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_arch_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_IAV | EA_ENV_ENABLE_CAVALRY));
		EA_R_OK(ea_utils_env_callbacks_register());

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "nv12_720x480.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 480;
		shape[EA_W] = 720;
		nv12_tensor = ea_tensor_new_nv12_from_file(shape, in_path);
		EA_R_ASSERT(nv12_tensor != NULL);

		anon_mem_src = ea_tensor_new_from_iav_anon_mem(shape);
		EA_R_ASSERT(anon_mem_src != NULL && ea_tensor_related(anon_mem_src) != NULL);

		src_data = (uint8_t *)ea_tensor_data(nv12_tensor);
		dst_data = (uint8_t *)ea_tensor_data(anon_mem_src);
		for (i = 0; i < shape[EA_H]; i++) {
			memcpy(dst_data, src_data, shape[EA_W]);
			src_data += ea_tensor_pitch(nv12_tensor);
			dst_data += ea_tensor_pitch(anon_mem_src);
		}

		src_data = (uint8_t *)ea_tensor_data(ea_tensor_related(nv12_tensor));
		dst_data = (uint8_t *)ea_tensor_data(ea_tensor_related(anon_mem_src));
		for (i = 0; i < shape[EA_H] / 2; i++) {
			memcpy(dst_data, src_data, shape[EA_W]);
			src_data += ea_tensor_pitch(ea_tensor_related(nv12_tensor));
			dst_data += ea_tensor_pitch(ea_tensor_related(anon_mem_src));
		}

		EA_R_OK(ea_tensor_sync_cache(anon_mem_src, EA_CPU, EA_DSP));
		EA_R_OK(ea_tensor_sync_cache(ea_tensor_related(anon_mem_src), EA_CPU, EA_DSP));

		shape[EA_H] = 224;
		shape[EA_W] = 224;
		anon_mem_dst = ea_tensor_new_from_iav_anon_mem(shape);
		EA_R_ASSERT(anon_mem_dst != NULL);

		EA_R_OK(ea_crop_resize(&anon_mem_src, 1, &anon_mem_dst, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_DSP));

		// It’s weird that the YUV2BGR result is effected by the width of NV12 data with the prebuild OpenCV lib 4.5.0.
		// But it’s OK with the yocto-build OpenCV lib 4.5.5.
		// It’s also OK with the python3 OpenCV lib 3.4.10.37, 4.4.0.46 and 4.5.1.48.
		// Use binary compare here instead of jpg compare to avoid the issue.
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p06a_ea_preprocess_crop_resize_dsp_05_1.jpg");
		EA_R_OK(ea_tensor_to_image(anon_mem_dst, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p06a_ea_preprocess_crop_resize_dsp_05_1.bin");
		EA_R_OK(ea_tensor_tofile(anon_mem_dst, out_path, 0));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_p06a_ea_preprocess_crop_resize_dsp_05_1.bin");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_tensor_free(nv12_tensor);
		ea_tensor_free(anon_mem_src);
		ea_tensor_free(anon_mem_dst);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (nv12_tensor) {
			ea_tensor_free(nv12_tensor);
		}

		if (anon_mem_src) {
			ea_tensor_free(anon_mem_src);
		}

		if (anon_mem_dst) {
			ea_tensor_free(anon_mem_dst);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Rotate image.
*/
int p01a_ea_warp_affine_rgb_01()
{
	int rval = 0;
	ea_warp_params_t params;
	ea_warp_t *ea_warp = NULL;
	ea_tensor_t *src_img = NULL;
	ea_tensor_t *dst_img = NULL;
	float target_angle = 180;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	cv::Point2f center;
	cv::Mat rotation_matrix;

	memset(&params, 0, sizeof(params));
	do {
		if (ea_env_arch() != EA_ENV_ARCH_CV2
			&& ea_env_arch() != EA_ENV_ARCH_CV72
			&& ea_env_arch() != EA_ENV_ARCH_CV75) {
			break;	// only tested on CV2, CV72 and CV75 by now
		}

		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_VPROC));
		EA_R_OK(ea_utils_env_callbacks_register());
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "rgb_720x480.jpg");
		src_img = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(src_img != NULL);
		ea_tensor_sync_cache(src_img, EA_CPU, EA_VP);
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_affine_rgb_01.jpg");
		dst_img = ea_tensor_new(EA_U8, ea_tensor_shape(src_img), 0);
		EA_R_ASSERT(dst_img != NULL);
		memset(ea_tensor_data(dst_img), 0, ea_tensor_shape(dst_img)[EA_N] * ea_tensor_shape(dst_img)[EA_C] *
			ea_tensor_shape(dst_img)[EA_H] * ea_tensor_pitch(dst_img));
		ea_tensor_sync_cache(dst_img, EA_CPU, EA_VP);

		center.x = ea_tensor_shape(src_img)[EA_W] >> 1;
		center.y = ea_tensor_shape(src_img)[EA_H] >> 1;
		cv::getRotationMatrix2D(center, target_angle, 1).convertTo(rotation_matrix, CV_32FC3);

		params.color_mode = EA_TENSOR_COLOR_MODE_RGB;
		params.warp_table_type = EA_WARP_TABLE_AFFINE;
		params.inverse_mat = 1;
		params.src_height = ea_tensor_shape(src_img)[EA_H];
		params.src_width = ea_tensor_shape(src_img)[EA_W];
		params.dst_height = ea_tensor_shape(dst_img)[EA_H];
		params.dst_width = ea_tensor_shape(dst_img)[EA_W];

		ea_warp = ea_warp_new(&params, EA_VP);
		EA_R_ASSERT(ea_warp != NULL);
		EA_R_OK(ea_warp_set_warp_table_from_mat(ea_warp, &params, (float*)rotation_matrix.data));

		EA_R_OK(ea_warp_run(ea_warp, src_img, dst_img));
		ea_tensor_sync_cache(dst_img, EA_VP, EA_CPU);
		EA_R_OK(ea_tensor_to_jpeg(dst_img, EA_TENSOR_COLOR_MODE_BGR, out_path));

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "p01a_ea_warp_affine_rgb_01_golden.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_warp_free(ea_warp);
		ea_warp = NULL;
		ea_tensor_free(src_img);
		src_img = NULL;
		ea_tensor_free(dst_img);
		dst_img = NULL;
		ea_env_close();
	} while (0);
	if (rval < 0) {
		if (src_img) {
			ea_tensor_free(src_img);
		}
		if (dst_img) {
			ea_tensor_free(dst_img);
		}
		if (ea_warp) {
			ea_warp_free(ea_warp);
		}
		ea_env_close();
	}
	return rval;
}

int p01a_ea_warp_affine_nv12_01()
{
	int rval = 0;
	ea_warp_params_t params;
	ea_warp_t *ea_warp = NULL;
	ea_tensor_t *src_img = NULL;
	ea_tensor_t *src_img_sep = NULL;
	ea_tensor_t *dst_img = NULL;
	float target_angle = 180;
	float scale = 1.0f;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	size_t shape[4] = {1, 1, 480, 720};
	size_t dst_shape[4] = {1, 1, 480 + 240, 720};
	cv::Point2f center;
	cv::Mat rotation_matrix;

	memset(&params, 0, sizeof(params));
	do {
		if (ea_env_arch() != EA_ENV_ARCH_CV2
			&& ea_env_arch() != EA_ENV_ARCH_CV72
			&& ea_env_arch() != EA_ENV_ARCH_CV75) {
			break;	// only tested on CV2, CV72 and CV75 by now
		}

		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_VPROC));
		EA_R_OK(ea_utils_env_callbacks_register());
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "nv12_720x480.bin");
		src_img = ea_tensor_new_from_file(EA_U8, dst_shape, in_path);
		EA_R_ASSERT(src_img != NULL);
		ea_tensor_sync_cache(src_img, EA_CPU, EA_VP);

		src_img_sep = ea_tensor_new_nv12_from_file(shape, in_path);
		EA_R_ASSERT(src_img_sep != NULL);
		ea_tensor_sync_cache(src_img_sep, EA_CPU, EA_VP);
		ea_tensor_sync_cache(ea_tensor_related(src_img_sep), EA_CPU, EA_VP);

		dst_img = ea_tensor_new(EA_U8, dst_shape, 0);
		EA_R_ASSERT(dst_img != NULL);
		memset(ea_tensor_data(dst_img), 0, ea_tensor_shape(dst_img)[EA_N] * ea_tensor_shape(dst_img)[EA_C] *
			ea_tensor_shape(dst_img)[EA_H] * ea_tensor_pitch(dst_img));
		ea_tensor_sync_cache(dst_img, EA_CPU, EA_VP);

		center.x = ea_tensor_shape(src_img)[EA_W] >> 1;
		center.y = shape[EA_H] >> 1;
		cv::getRotationMatrix2D(center, target_angle, scale).convertTo(rotation_matrix, CV_32FC3);
		params.color_mode = EA_TENSOR_COLOR_MODE_YUV_NV12;
		params.warp_table_type = EA_WARP_TABLE_AFFINE;
		params.inverse_mat = 1;
		params.src_height = ea_tensor_shape(src_img)[EA_H];
		params.src_width = ea_tensor_shape(src_img)[EA_W];
		params.dst_height = ea_tensor_shape(dst_img)[EA_H] * 2 / 3;
		params.dst_width = ea_tensor_shape(dst_img)[EA_W];

		ea_warp = ea_warp_new(&params, EA_VP);
		EA_R_ASSERT(ea_warp != NULL);
		EA_R_OK(ea_warp_set_warp_table_from_mat(ea_warp, &params, (float*)rotation_matrix.data));

		EA_R_OK(ea_warp_run(ea_warp, src_img, dst_img));
		ea_tensor_sync_cache(dst_img, EA_VP, EA_CPU);

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_affine_nv12_01.jpg");
		EA_R_OK(ea_tensor_to_jpeg(dst_img, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_affine_nv12_01.bin");
		EA_R_OK(ea_tensor_tofile(dst_img, out_path, 0));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "p01a_ea_warp_affine_nv12_01_golden.bin");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		memset(ea_tensor_data(dst_img), 0, ea_tensor_shape(dst_img)[EA_N] * ea_tensor_shape(dst_img)[EA_C] *
			ea_tensor_shape(dst_img)[EA_H] * ea_tensor_pitch(dst_img));
		ea_tensor_sync_cache(dst_img, EA_CPU, EA_VP);

		EA_R_OK(ea_warp_run(ea_warp, src_img_sep, dst_img));
		ea_tensor_sync_cache(dst_img, EA_VP, EA_CPU);

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_affine_nv12_01_sep.jpg");
		EA_R_OK(ea_tensor_to_jpeg(dst_img, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_affine_nv12_01_sep.bin");
		EA_R_OK(ea_tensor_tofile(dst_img, out_path, 0));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "p01a_ea_warp_affine_nv12_01_sep_golden.bin");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_warp_free(ea_warp);
		ea_warp = NULL;
		ea_tensor_free(src_img);
		src_img = NULL;
		ea_tensor_free(src_img_sep);
		src_img_sep = NULL;
		ea_tensor_free(dst_img);
		dst_img = NULL;
		ea_env_close();
	} while (0);
	if (rval < 0) {
		if (src_img) {
			ea_tensor_free(src_img);
		}
		if (src_img_sep) {
			ea_tensor_free(src_img_sep);
		}
		if (dst_img) {
			ea_tensor_free(dst_img);
		}
		if (ea_warp) {
			ea_warp_free(ea_warp);
		}
		ea_env_close();
	}
	return rval;
}

int p01a_ea_warp_perspective_rgb_01()
{
	int rval = 0;
	ea_warp_params_t params;
	ea_warp_t *ea_warp = NULL;
	ea_tensor_t *src_img = NULL;
	ea_tensor_t *dst_img = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	cv::Mat M;
    cv::Point2f src_points[] = {
		cv::Point2f(100, 0),
		cv::Point2f(200, 0),
		cv::Point2f(100, 400),
		cv::Point2f(200, 400)};

	cv::Point2f dst_points[] = {
		cv::Point2f(100, 0),
		cv::Point2f(200, 0),
		cv::Point2f(120, 400),
		cv::Point2f(180, 400)};

	memset(&params, 0, sizeof(params));
	do {
		if (ea_env_arch() != EA_ENV_ARCH_CV2
			&& ea_env_arch() != EA_ENV_ARCH_CV72
			&& ea_env_arch() != EA_ENV_ARCH_CV75) {
			break;	// only tested on CV2, CV72 and CV75 by now
		}

		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_VPROC));
		EA_R_OK(ea_utils_env_callbacks_register());
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "rgb_720x480.jpg");
		src_img = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(src_img != NULL);

		ea_tensor_sync_cache(src_img, EA_CPU, EA_VP);
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_perspective_rgb_01.jpg");
		dst_img = ea_tensor_new(EA_U8, ea_tensor_shape(src_img), 0);
		EA_R_ASSERT(dst_img != NULL);
		memset(ea_tensor_data(dst_img), 0,
			ea_tensor_shape(dst_img)[EA_N] * ea_tensor_shape(dst_img)[EA_C] *
			ea_tensor_shape(dst_img)[EA_H] * ea_tensor_pitch(dst_img));
		ea_tensor_sync_cache(dst_img, EA_CPU, EA_VP);

		params.warp_table_type = EA_WARP_TABLE_PERSPECTIVE;
		params.color_mode = EA_TENSOR_COLOR_MODE_RGB;
		params.inverse_mat = 1;
		params.src_height = ea_tensor_shape(src_img)[EA_H];
		params.src_width = ea_tensor_shape(src_img)[EA_W];
		params.dst_height = ea_tensor_shape(dst_img)[EA_H];
		params.dst_width = ea_tensor_shape(dst_img)[EA_W];

		ea_warp = ea_warp_new(&params, EA_VP);
		EA_R_ASSERT(ea_warp != NULL);
		cv::getPerspectiveTransform(src_points, dst_points).convertTo(M, CV_32FC3);
		EA_R_OK(ea_warp_set_warp_table_from_mat(ea_warp, &params, (float*)M.data));
		EA_R_OK(ea_warp_run(ea_warp, src_img, dst_img));
		ea_tensor_sync_cache(dst_img, EA_VP, EA_CPU);
		EA_R_OK(ea_tensor_to_jpeg(dst_img, EA_TENSOR_COLOR_MODE_BGR, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "p01a_ea_warp_perspective_rgb_01_golden.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_warp_free(ea_warp);
		ea_warp = NULL;
		ea_tensor_free(src_img);
		src_img = NULL;
		ea_tensor_free(dst_img);
		dst_img = NULL;
		ea_env_close();
		} while (0);
		if (rval < 0) {
			if (src_img) {
				ea_tensor_free(src_img);
			}
			if (dst_img) {
				ea_tensor_free(dst_img);
			}
			if (ea_warp) {
				ea_warp_free(ea_warp);
			}
			ea_env_close();
		}
	return rval;
}

int p01a_ea_warp_perspective_nv12_01()
{
	int rval = 0;
	ea_warp_params_t params;
	ea_warp_t *ea_warp = NULL;
	ea_tensor_t *src_img = NULL;
	ea_tensor_t *src_img_sep = NULL;
	ea_tensor_t *dst_img = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	size_t shape[4] = {1, 1, 480, 720};
	size_t dst_shape[4] = {1, 1, 480 + 240, 720};
	cv::Mat M;
    cv::Point2f src_points[] = {
		cv::Point2f(100, 0),
		cv::Point2f(200, 0),
		cv::Point2f(100, 400),
		cv::Point2f(200, 400)};

	cv::Point2f dst_points[] = {
		cv::Point2f(100, 0),
		cv::Point2f(200, 0),
		cv::Point2f(120, 400),
		cv::Point2f(180, 400)};

	memset(&params, 0, sizeof(params));
	do {
		if (ea_env_arch() != EA_ENV_ARCH_CV2
			&& ea_env_arch() != EA_ENV_ARCH_CV72
			&& ea_env_arch() != EA_ENV_ARCH_CV75) {
			break;	// only tested on CV2, CV72 and CV75 by now
		}

		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_VPROC));
		EA_R_OK(ea_utils_env_callbacks_register());
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "nv12_720x480.bin");
		src_img_sep = ea_tensor_new_nv12_from_file(shape, in_path);
		EA_R_ASSERT(src_img_sep != NULL);

		ea_tensor_sync_cache(src_img_sep, EA_CPU, EA_VP);
		ea_tensor_sync_cache(ea_tensor_related(src_img_sep), EA_CPU, EA_VP);

		src_img = ea_tensor_new_from_file(EA_U8, dst_shape, in_path);
		EA_R_ASSERT(src_img != NULL);
		ea_tensor_sync_cache(src_img, EA_CPU, EA_VP);

		dst_img = ea_tensor_new(EA_U8, dst_shape, 0);
		EA_R_ASSERT(dst_img != NULL);
		memset(ea_tensor_data(dst_img), 0,
			ea_tensor_shape(dst_img)[EA_N] * ea_tensor_shape(dst_img)[EA_C] *
			ea_tensor_shape(dst_img)[EA_H] * ea_tensor_pitch(dst_img));
		ea_tensor_sync_cache(dst_img, EA_CPU, EA_VP);

		params.warp_table_type = EA_WARP_TABLE_PERSPECTIVE;
		params.color_mode = EA_TENSOR_COLOR_MODE_YUV_NV12;
		params.inverse_mat = 1;
		params.src_height = ea_tensor_shape(src_img)[EA_H];
		params.src_width = ea_tensor_shape(src_img)[EA_W];
		params.dst_height = ea_tensor_shape(dst_img)[EA_H] * 2 / 3;
		params.dst_width = ea_tensor_shape(dst_img)[EA_W];
		ea_warp = ea_warp_new(&params, EA_VP);
		EA_R_ASSERT(ea_warp != NULL);
		cv::getPerspectiveTransform(src_points, dst_points).convertTo(M, CV_32FC3);
		EA_R_OK(ea_warp_set_warp_table_from_mat(ea_warp, &params, (float*)M.data));

		EA_R_OK(ea_warp_run(ea_warp, src_img_sep, dst_img));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_perspective_nv12_01_sep.jpg");
		ea_tensor_sync_cache(dst_img, EA_VP, EA_CPU);
		EA_R_OK(ea_tensor_to_jpeg(dst_img, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_perspective_nv12_01_sep.bin");
		EA_R_OK(ea_tensor_tofile(dst_img, out_path, 0));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "p01a_ea_warp_perspective_nv12_01_sep_golden.bin");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		memset(ea_tensor_data(dst_img), 0, ea_tensor_shape(dst_img)[EA_N] * ea_tensor_shape(dst_img)[EA_C] *
			ea_tensor_shape(dst_img)[EA_H] * ea_tensor_pitch(dst_img));
		ea_tensor_sync_cache(dst_img, EA_CPU, EA_VP);

		EA_R_OK(ea_warp_run(ea_warp, src_img, dst_img));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_perspective_nv12_01.jpg");
		ea_tensor_sync_cache(dst_img, EA_VP, EA_CPU);
		EA_R_OK(ea_tensor_to_image(dst_img, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_perspective_nv12_01.bin");
		EA_R_OK(ea_tensor_tofile(dst_img, out_path, 0));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "p01a_ea_warp_perspective_nv12_01_golden.bin");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_warp_free(ea_warp);
		ea_warp = NULL;
		ea_tensor_free(src_img);
		src_img = NULL;
		ea_tensor_free(src_img_sep);
		src_img_sep = NULL;
		ea_tensor_free(dst_img);
		dst_img = NULL;
		ea_env_close();
		} while (0);
		if (rval < 0) {
			if (src_img) {
				ea_tensor_free(src_img);
			}
			if (src_img_sep) {
				ea_tensor_free(src_img_sep);
			}
			if (dst_img) {
				ea_tensor_free(dst_img);
			}
			if (ea_warp) {
				ea_warp_free(ea_warp);
			}
			ea_env_close();
		}

	return rval;
}

int p01a_ea_warp_arbitrary_grid_table_from_file_01()
{
	int rval = 0;
	ea_warp_params_t params;
	ea_warp_t *ea_warp = NULL;
	ea_tensor_t *src_img = NULL;
	ea_tensor_t *dst_img = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char warp_table_path[2 * MAX_PATH_STRLEN + 1] = {0};
	size_t shape[4] = {1, 3, 540, 960};
	int warp_table_w = 121;
	int warp_table_h = 69;

	memset(&params, 0, sizeof(params));
	do {
		// CV75 got error:
		// [LIBVPROC  ERR] warp(127): Output area and width should be smaller than 501120 and 928.
		// [LIBVPROC  ERR] warp(127): Output area and width should be smaller than 501120 and 928.
		// skipped this for now and will see how to fix it
		if (ea_env_arch() != EA_ENV_ARCH_CV2
			&& ea_env_arch() != EA_ENV_ARCH_CV72) {
			break;	// only tested on CV2, CV72 by now
		}

		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_VPROC));
		EA_R_OK(ea_utils_env_callbacks_register());
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "warp_arbitrary_original_960x540.bin");
		src_img = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(src_img != NULL);
		ea_tensor_sync_cache(src_img, EA_CPU, EA_VP);

		dst_img = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(dst_img != NULL);
		memset(ea_tensor_data(dst_img), 0,
			ea_tensor_shape(dst_img)[EA_N] * ea_tensor_shape(dst_img)[EA_C] *
			ea_tensor_shape(dst_img)[EA_H] * ea_tensor_pitch(dst_img));
		ea_tensor_sync_cache(dst_img,  EA_CPU, EA_VP);

		params.warp_table_type = EA_WARP_TABLE_GRID_LEVEL_S11_4;
		params.color_mode = EA_TENSOR_COLOR_MODE_RGB;
		params.src_height = ea_tensor_shape(src_img)[EA_H];
		params.src_width = ea_tensor_shape(src_img)[EA_W];
		params.dst_height = ea_tensor_shape(dst_img)[EA_H];
		params.dst_width = ea_tensor_shape(dst_img)[EA_W];
		snprintf(warp_table_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "grid_table_69x121_960x540_s12_4.bin");
		params.pixel_level_warp_table_file_path = warp_table_path;
		params.warp_table_width = warp_table_w;
		params.warp_table_height = warp_table_h;

		ea_warp = ea_warp_new(&params, EA_VP);
		EA_R_ASSERT(ea_warp != NULL);
		EA_R_OK(ea_warp_set_warp_table_from_file(ea_warp, &params));
		EA_R_OK(ea_warp_run(ea_warp, src_img, dst_img));
		ea_tensor_sync_cache(dst_img, EA_VP, EA_CPU);
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p01a_ea_warp_arbitrary_grid_table_from_file_01.jpg");
		EA_R_OK(ea_tensor_to_image(dst_img, EA_TENSOR_COLOR_MODE_RGB, out_path));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "p01a_ea_warp_arbitrary_grid_table_from_file_01_golden.jpg");
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_warp_free(ea_warp);
		ea_warp = NULL;
		ea_tensor_free(src_img);
		src_img = NULL;
		ea_tensor_free(dst_img);
		dst_img = NULL;
		ea_env_close();
		} while (0);
		if (rval < 0) {
			if (src_img) {
				ea_tensor_free(src_img);
			}
			if (dst_img) {
				ea_tensor_free(dst_img);
			}
			if (ea_warp) {
				ea_warp_free(ea_warp);
			}
			ea_env_close();
		}

	return rval;
}

static uint32_t crc32_tab[] =
{
    0x00000000L, 0x77073096L, 0xee0e612cL, 0x990951baL, 0x076dc419L,
    0x706af48fL, 0xe963a535L, 0x9e6495a3L, 0x0edb8832L, 0x79dcb8a4L,
    0xe0d5e91eL, 0x97d2d988L, 0x09b64c2bL, 0x7eb17cbdL, 0xe7b82d07L,
    0x90bf1d91L, 0x1db71064L, 0x6ab020f2L, 0xf3b97148L, 0x84be41deL,
    0x1adad47dL, 0x6ddde4ebL, 0xf4d4b551L, 0x83d385c7L, 0x136c9856L,
    0x646ba8c0L, 0xfd62f97aL, 0x8a65c9ecL, 0x14015c4fL, 0x63066cd9L,
    0xfa0f3d63L, 0x8d080df5L, 0x3b6e20c8L, 0x4c69105eL, 0xd56041e4L,
    0xa2677172L, 0x3c03e4d1L, 0x4b04d447L, 0xd20d85fdL, 0xa50ab56bL,
    0x35b5a8faL, 0x42b2986cL, 0xdbbbc9d6L, 0xacbcf940L, 0x32d86ce3L,
    0x45df5c75L, 0xdcd60dcfL, 0xabd13d59L, 0x26d930acL, 0x51de003aL,
    0xc8d75180L, 0xbfd06116L, 0x21b4f4b5L, 0x56b3c423L, 0xcfba9599L,
    0xb8bda50fL, 0x2802b89eL, 0x5f058808L, 0xc60cd9b2L, 0xb10be924L,
    0x2f6f7c87L, 0x58684c11L, 0xc1611dabL, 0xb6662d3dL, 0x76dc4190L,
    0x01db7106L, 0x98d220bcL, 0xefd5102aL, 0x71b18589L, 0x06b6b51fL,
    0x9fbfe4a5L, 0xe8b8d433L, 0x7807c9a2L, 0x0f00f934L, 0x9609a88eL,
    0xe10e9818L, 0x7f6a0dbbL, 0x086d3d2dL, 0x91646c97L, 0xe6635c01L,
    0x6b6b51f4L, 0x1c6c6162L, 0x856530d8L, 0xf262004eL, 0x6c0695edL,
    0x1b01a57bL, 0x8208f4c1L, 0xf50fc457L, 0x65b0d9c6L, 0x12b7e950L,
    0x8bbeb8eaL, 0xfcb9887cL, 0x62dd1ddfL, 0x15da2d49L, 0x8cd37cf3L,
    0xfbd44c65L, 0x4db26158L, 0x3ab551ceL, 0xa3bc0074L, 0xd4bb30e2L,
    0x4adfa541L, 0x3dd895d7L, 0xa4d1c46dL, 0xd3d6f4fbL, 0x4369e96aL,
    0x346ed9fcL, 0xad678846L, 0xda60b8d0L, 0x44042d73L, 0x33031de5L,
    0xaa0a4c5fL, 0xdd0d7cc9L, 0x5005713cL, 0x270241aaL, 0xbe0b1010L,
    0xc90c2086L, 0x5768b525L, 0x206f85b3L, 0xb966d409L, 0xce61e49fL,
    0x5edef90eL, 0x29d9c998L, 0xb0d09822L, 0xc7d7a8b4L, 0x59b33d17L,
    0x2eb40d81L, 0xb7bd5c3bL, 0xc0ba6cadL, 0xedb88320L, 0x9abfb3b6L,
    0x03b6e20cL, 0x74b1d29aL, 0xead54739L, 0x9dd277afL, 0x04db2615L,
    0x73dc1683L, 0xe3630b12L, 0x94643b84L, 0x0d6d6a3eL, 0x7a6a5aa8L,
    0xe40ecf0bL, 0x9309ff9dL, 0x0a00ae27L, 0x7d079eb1L, 0xf00f9344L,
    0x8708a3d2L, 0x1e01f268L, 0x6906c2feL, 0xf762575dL, 0x806567cbL,
    0x196c3671L, 0x6e6b06e7L, 0xfed41b76L, 0x89d32be0L, 0x10da7a5aL,
    0x67dd4accL, 0xf9b9df6fL, 0x8ebeeff9L, 0x17b7be43L, 0x60b08ed5L,
    0xd6d6a3e8L, 0xa1d1937eL, 0x38d8c2c4L, 0x4fdff252L, 0xd1bb67f1L,
    0xa6bc5767L, 0x3fb506ddL, 0x48b2364bL, 0xd80d2bdaL, 0xaf0a1b4cL,
    0x36034af6L, 0x41047a60L, 0xdf60efc3L, 0xa867df55L, 0x316e8eefL,
    0x4669be79L, 0xcb61b38cL, 0xbc66831aL, 0x256fd2a0L, 0x5268e236L,
    0xcc0c7795L, 0xbb0b4703L, 0x220216b9L, 0x5505262fL, 0xc5ba3bbeL,
    0xb2bd0b28L, 0x2bb45a92L, 0x5cb36a04L, 0xc2d7ffa7L, 0xb5d0cf31L,
    0x2cd99e8bL, 0x5bdeae1dL, 0x9b64c2b0L, 0xec63f226L, 0x756aa39cL,
    0x026d930aL, 0x9c0906a9L, 0xeb0e363fL, 0x72076785L, 0x05005713L,
    0x95bf4a82L, 0xe2b87a14L, 0x7bb12baeL, 0x0cb61b38L, 0x92d28e9bL,
    0xe5d5be0dL, 0x7cdcefb7L, 0x0bdbdf21L, 0x86d3d2d4L, 0xf1d4e242L,
    0x68ddb3f8L, 0x1fda836eL, 0x81be16cdL, 0xf6b9265bL, 0x6fb077e1L,
    0x18b74777L, 0x88085ae6L, 0xff0f6a70L, 0x66063bcaL, 0x11010b5cL,
    0x8f659effL, 0xf862ae69L, 0x616bffd3L, 0x166ccf45L, 0xa00ae278L,
    0xd70dd2eeL, 0x4e048354L, 0x3903b3c2L, 0xa7672661L, 0xd06016f7L,
    0x4969474dL, 0x3e6e77dbL, 0xaed16a4aL, 0xd9d65adcL, 0x40df0b66L,
    0x37d83bf0L, 0xa9bcae53L, 0xdebb9ec5L, 0x47b2cf7fL, 0x30b5ffe9L,
    0xbdbdf21cL, 0xcabac28aL, 0x53b39330L, 0x24b4a3a6L, 0xbad03605L,
    0xcdd70693L, 0x54de5729L, 0x23d967bfL, 0xb3667a2eL, 0xc4614ab8L,
    0x5d681b02L, 0x2a6f2b94L, 0xb40bbe37L, 0xc30c8ea1L, 0x5a05df1bL,
    0x2d02ef8dL
};

/* crc32 hash */
uint32_t crc32(const unsigned char *s, size_t len)
{
    size_t i;
    uint32_t crc32val = 0;
    crc32val ^= 0xFFFFFFFF;

    for (i = 0;  i < len;  i++) {
        crc32val = crc32_tab[(crc32val ^ s[i]) & 0xFF] ^ ((crc32val >> 8) & 0x00FFFFFF);
    }

    return crc32val ^ 0xFFFFFFFF;
}

int p01a_ea_crop_resize_nv12_01()
{
	int rval = 0;
	ea_tensor_t *src_nv12 = NULL;
	ea_tensor_t *src_y = NULL;
	ea_tensor_t *src_uv = NULL;
	ea_tensor_t *dst_nv12 = NULL;
	ea_tensor_t *dst_y = NULL;
	ea_tensor_t *dst_uv = NULL;
	uint32_t crc32_a = 0;
	uint32_t crc32_b = 0;
	size_t input_nv12_shape[EA_DIM] = {1, 1, 1080 * 3 / 2, 1920};
	size_t output_nv12_shape[EA_DIM] = {1, 1, 360 * 3 / 2, 640};
	ea_roi_t crop_roi = {0, 0, 1900, 1060};
	ea_roi_t itl_crop_roi = {0, 0, 950, 530};
	ea_roi_t roi = {0, 0, 0, 0};
	uint8_t *data = NULL;
	size_t i;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_VPROC));

		src_nv12 = ea_tensor_new(EA_U8, input_nv12_shape, 0);
		EA_R_ASSERT(src_nv12 != NULL);
		data = (uint8_t *)ea_tensor_data_for_write(src_nv12, EA_CPU);
		for (i = 0; i < ea_tensor_size(src_nv12); i++) {
			data[i] = i;
		}

		dst_nv12 = ea_tensor_new(EA_U8, output_nv12_shape, 0);
		EA_R_ASSERT(dst_nv12 != NULL);
		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));

		roi.x = 0;
		roi.w = input_nv12_shape[EA_W];
		roi.y = 0;
		roi.h = input_nv12_shape[EA_H] * 2 / 3;
		src_y = ea_tensor_new_from_other_roi(src_nv12, 1, 1, &roi);
		EA_R_ASSERT(src_y != NULL);
		roi.y = input_nv12_shape[EA_H] * 2 / 3;
		roi.h = input_nv12_shape[EA_H] / 3;
		src_uv = ea_tensor_new_from_other_roi(src_nv12, 1, 1, &roi);
		EA_R_ASSERT(src_uv != NULL);
		EA_R_OK(ea_tensor_set_related(src_y, src_uv));

		roi.x = 0;
		roi.w = output_nv12_shape[EA_W];
		roi.y = 0;
		roi.h = output_nv12_shape[EA_H] * 2 / 3;
		dst_y = ea_tensor_new_from_other_roi(dst_nv12, 1, 1, &roi);
		EA_R_ASSERT(dst_y != NULL);
		roi.y = output_nv12_shape[EA_H] * 2 / 3;
		roi.h = output_nv12_shape[EA_H] / 3;
		dst_uv = ea_tensor_new_from_other_roi(dst_nv12, 1, 1, &roi);
		EA_R_ASSERT(dst_uv != NULL);
		EA_R_OK(ea_tensor_set_related(dst_y, dst_uv));

		EA_R_OK(ea_crop_resize(&src_nv12, 1, &dst_nv12, 1, &crop_roi, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_a = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		rval = ea_crop_resize(&src_y, 1, &dst_nv12, 1, &crop_roi, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP);
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		EA_R_OK(ea_crop_resize(&src_y, 1, &dst_y, 1, &crop_roi, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		EA_R_OK(ea_crop_resize(&src_y, 1, &dst_y, 1, &crop_roi, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		EA_R_OK(ea_crop_resize(&src_uv, 1, &dst_uv, 1, &itl_crop_roi, EA_TENSOR_COLOR_MODE_ITL, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		// full roi
		EA_R_OK(ea_crop_resize(&src_nv12, 1, &dst_nv12, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_a = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		rval = ea_crop_resize(&src_y, 1, &dst_nv12, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP);
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		EA_R_OK(ea_crop_resize(&src_y, 1, &dst_y, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		EA_R_OK(ea_crop_resize(&src_y, 1, &dst_y, 1, NULL, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		EA_R_OK(ea_crop_resize(&src_uv, 1, &dst_uv, 1, NULL, EA_TENSOR_COLOR_MODE_ITL, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		memset(ea_tensor_data_for_write(src_nv12, EA_CPU), 0, ea_tensor_pitch(src_nv12) * 10);
		EA_R_OK(ea_crop_resize(&src_nv12, 1, &dst_nv12, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b != crc32_a);

		ea_tensor_free(src_nv12);
		ea_tensor_free(dst_nv12);
		ea_tensor_free(src_y);
		ea_tensor_free(src_uv);
		ea_tensor_free(dst_y);
		ea_tensor_free(dst_uv);

		ea_env_close();
	} while (0);

	if (rval < 0) {
		ea_tensor_free(src_nv12);
		ea_tensor_free(dst_nv12);
		ea_tensor_free(src_y);
		ea_tensor_free(src_uv);
		ea_tensor_free(dst_y);
		ea_tensor_free(dst_uv);
		ea_env_close();
	}

	return rval;
}

int p01a_ea_crop_resize_nv12_batch_02()
{
	int rval = 0;
	ea_tensor_t *src_nv12 = NULL;
	ea_tensor_t *src_y_tensors[3] = {NULL, NULL, NULL};
	ea_tensor_t *src_uv_tensors[3] = {NULL, NULL, NULL};
	ea_tensor_t *dst_nv12 = NULL;
	ea_tensor_t *dst_y_tensors[3] = {NULL, NULL, NULL};
	ea_tensor_t *dst_uv_tensors[3] = {NULL, NULL, NULL};
	uint32_t crc32_a = 0;
	uint32_t crc32_b = 0;
	size_t input_nv12_shape[EA_DIM] = {3, 1, 1080 * 3 / 2, 1920};
	size_t output_nv12_shape[EA_DIM] = {3, 1, 480 * 3 / 2, 720};
	ea_roi_t roi = {0, 0, 0, 0};
	uint8_t *data = NULL;
	size_t i;
	ea_tensor_t *src[2];
	ea_tensor_t *dst[2];

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_VPROC));

		src_nv12 = ea_tensor_new(EA_U8, input_nv12_shape, 0);
		EA_R_ASSERT(src_nv12 != NULL);
		data = (uint8_t *)ea_tensor_data_for_write(src_nv12, EA_CPU);
		for (i = 0; i < ea_tensor_size(src_nv12); i++) {
			data[i] = i;
		}

		dst_nv12 = ea_tensor_new(EA_U8, output_nv12_shape, 0);
		EA_R_ASSERT(dst_nv12 != NULL);
		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));

		for (i = 0; i < 3; i++) {
			roi.x = 0;
			roi.w = input_nv12_shape[EA_W];
			roi.y = 0;
			roi.h = input_nv12_shape[EA_H] * 2 / 3;
			src_y_tensors[i] = ea_tensor_new_from_other_roi(src_nv12, i, 0, &roi);
			EA_R_ASSERT(src_y_tensors[i] != NULL);
			roi.y = input_nv12_shape[EA_H] * 2 / 3;
			roi.h = input_nv12_shape[EA_H] / 3;
			src_uv_tensors[i] = ea_tensor_new_from_other_roi(src_nv12, i, 0, &roi);
			EA_R_ASSERT(src_uv_tensors[i] != NULL);
			EA_R_OK(ea_tensor_set_related(src_y_tensors[i], src_uv_tensors[i]));

			roi.x = 0;
			roi.w = output_nv12_shape[EA_W];
			roi.y = 0;
			roi.h = output_nv12_shape[EA_H] * 2 / 3;
			dst_y_tensors[i] = ea_tensor_new_from_other_roi(dst_nv12, i, 0, &roi);
			EA_R_ASSERT(dst_y_tensors[i] != NULL);
			roi.y = output_nv12_shape[EA_H] * 2 / 3;
			roi.h = output_nv12_shape[EA_H] / 3;
			dst_uv_tensors[i] = ea_tensor_new_from_other_roi(dst_nv12, i, 0, &roi);
			EA_R_ASSERT(dst_uv_tensors[i] != NULL);
			EA_R_OK(ea_tensor_set_related(dst_y_tensors[i], dst_uv_tensors[i]));
		}

		EA_R_OK(ea_crop_resize(&src_nv12, 1, &dst_nv12, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_a = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		rval = ea_crop_resize(src_y_tensors, 3, &dst_nv12, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP);
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		rval = ea_crop_resize(&src_nv12, 1, dst_y_tensors, 3, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP);
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		EA_R_OK(ea_crop_resize(src_y_tensors, 3, dst_y_tensors, 3, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		EA_R_OK(ea_crop_resize(src_y_tensors, 3, dst_y_tensors, 3, NULL, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		EA_R_OK(ea_crop_resize(src_uv_tensors, 3, dst_uv_tensors, 3, NULL, EA_TENSOR_COLOR_MODE_ITL, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		src[0] = src_nv12;
		src[1] = src_y_tensors[1];
		dst[0] = dst_nv12;
		dst[1] = dst_y_tensors[1];
		memset(ea_tensor_data_for_write(dst_nv12, EA_CPU), 0, ea_tensor_size(dst_nv12));
		EA_R_OK(ea_crop_resize(src, 2, dst, 2, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b == crc32_a);

		memset(ea_tensor_data_for_write(src_nv12, EA_CPU), 0, ea_tensor_pitch(src_nv12) * 10);
		EA_R_OK(ea_crop_resize(&src_nv12, 1, &dst_nv12, 1, NULL, EA_TENSOR_COLOR_MODE_YUV_NV12, EA_VP));
		crc32_b = crc32((unsigned char *)ea_tensor_data_for_read(dst_nv12, EA_CPU), ea_tensor_size(dst_nv12));
		EA_R_ASSERT(crc32_b != crc32_a);

		for (i = 0; i < 3; i++) {
			if (src_y_tensors[i]) {
				ea_tensor_free(src_y_tensors[i]);
			}

			if (src_uv_tensors[i]) {
				ea_tensor_free(src_uv_tensors[i]);
			}

			if (dst_y_tensors[i]) {
				ea_tensor_free(dst_y_tensors[i]);
			}

			if (dst_uv_tensors[i]) {
				ea_tensor_free(dst_uv_tensors[i]);
			}
		}

		ea_tensor_free(src_nv12);
		ea_tensor_free(dst_nv12);

		ea_env_close();
	} while (0);

	if (rval < 0) {
		for (i = 0; i < 3; i++) {
			if (src_y_tensors[i]) {
				ea_tensor_free(src_y_tensors[i]);
			}

			if (src_uv_tensors[i]) {
				ea_tensor_free(src_uv_tensors[i]);
			}

			if (dst_y_tensors[i]) {
				ea_tensor_free(dst_y_tensors[i]);
			}

			if (dst_uv_tensors[i]) {
				ea_tensor_free(dst_uv_tensors[i]);
			}
		}

		ea_tensor_free(src_nv12);
		ea_tensor_free(dst_nv12);

		ea_env_close();
	}

	return rval;
}

/**
 * Under the condition of occupying cavalry memory, Vproc idle test.
*/
int p01a_ea_crop_resize_vp_idle_01()
{
	int rval = 0;

	struct cavalry_usage_mem usage;
	size_t mem_length = 0;
	unsigned long reserve_phys[1000] = {0};
	size_t reserve_memory[1000] = {0};
	void *reserve_virt[1000] = {0};
	uint8_t cache_en = 0;

	ea_tensor_t *nv12_tensor = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	size_t nv12_shape[EA_DIM] = {1, 1, 0, 0};
	size_t dst_shape[EA_DIM] = {1, 3, 224, 224};
	ea_tensor_t *dst = NULL;

	unsigned long start_time = 0;
	unsigned long before_mem_time = 0;
	unsigned long after_mem_time = 0;
	double time_growth_rate = 0;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_VPROC));
		EA_R_OK(ea_utils_env_callbacks_register());

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "nv12_720x480.bin");
		nv12_shape[EA_N] = 1;
		nv12_shape[EA_C] = 1;
		nv12_shape[EA_H] = 480;
		nv12_shape[EA_W] = 720;
		nv12_tensor = ea_tensor_new_nv12_from_file(nv12_shape, in_path);
		EA_R_ASSERT(nv12_tensor != NULL);

		dst = ea_tensor_new(EA_U8, dst_shape, 0);
		EA_R_ASSERT(dst != NULL);

		// After EVK restarts, the first run of vproc will be slow due to the caching mechanism,
		// so the time for the second run will be calculated.
		EA_R_OK(ea_cvt_color_resize(nv12_tensor, dst, EA_COLOR_YUV2RGB_NV12, EA_VP));
		start_time = ea_gettime_us();
		for (int i = 0; i < 100; i++) {
			EA_R_OK(ea_cvt_color_resize(nv12_tensor, dst, EA_COLOR_YUV2RGB_NV12, EA_VP));
		}
		before_mem_time = (ea_gettime_us() - start_time) / 100;
		EA_R_BREAK();

		memset(&usage, 0, sizeof(usage));
		EA_R_OK(ioctl(ea_env_fd_cavalry(), CAVALRY_GET_USAGE_MEM, &usage));
		EA_LOG_DEBUG("cavalry memory: usage: %lu, free: %lu\n", usage.used_length, usage.free_length);
		mem_length = usage.free_length * 0.95 / 1000;
		for (int i = 0; i < 1000; i++) {
			reserve_memory[i] = mem_length;
			if (cavalry_mem_alloc(&reserve_memory[i], &reserve_phys[i], &reserve_virt[i], cache_en) < 0) {
				printf("[Error] cavalry_mem_alloc err\n");
				rval = EA_FAIL;
				break;
			}
		}
		EA_R_BREAK();

		usleep(1000);

		start_time = ea_gettime_us();
		for (int i = 0; i < 100; i++) {
			EA_R_OK(ea_cvt_color_resize(nv12_tensor, dst, EA_COLOR_YUV2RGB_NV12, EA_VP));
		}
		after_mem_time = (ea_gettime_us() - start_time) / 100;
		EA_R_BREAK();

		time_growth_rate = (((double)after_mem_time - (double)before_mem_time)) / (double)before_mem_time;
		if (time_growth_rate >= 0.50f) {
			EA_LOG_NOTICE("\n[Error] Growth rate [%3.2f%%] of data processing time per frame before [%lu] and after [%lu] Cavalry memory usage, "
					"the difference is too large and unexpected.\n",
					(time_growth_rate * 100), before_mem_time, after_mem_time);
			printf("\n[Notice] At the current stage, the failure is expected to trace a non-blocking issue in cavalry_mem lib, please do not report bugs.\n");
			rval = EA_FAIL;
			break;
		}

		for (int i = 0; i < 1000; i++) {
			if (reserve_virt[i]) {
				cavalry_mem_free(reserve_memory[i], reserve_phys[i], reserve_virt[i]);
				reserve_virt[i] = NULL;
			}
		}

		ea_tensor_free(nv12_tensor);
		nv12_tensor = NULL;

		ea_tensor_free(dst);
		dst = NULL;

		ea_env_close();
	} while (0);

	if (rval < 0) {
		for (int i = 0; i < 1000; i++) {
			if (reserve_virt[i]) {
				cavalry_mem_free(reserve_memory[i], reserve_phys[i], reserve_virt[i]);
			}
		}
		if (nv12_tensor != NULL) {
			ea_tensor_free(nv12_tensor);
		}
		if(dst != NULL) {
			ea_tensor_free(dst);
		}
		ea_env_close();
	}

	return rval;
}

/**
 * Test all the cases in this module.
*/
int case_ea_preprocess()
{
	int rval = 0;

	do {
		TEST_CASE(p05a_ea_preprocess_cvt_color_resize_cpu_01());
		TEST_CASE(p01a_ea_preprocess_cvt_color_resize_nv12_vp_01());
		TEST_CASE(p00a_ea_preprocess_cvt_color_resize_nv12_cpu_01());
		TEST_CASE(p00a_ea_preprocess_crop_resize_cpu_02());
		TEST_CASE(p01a_ea_preprocess_rotate_flip_vp_03());
		TEST_CASE(p01a_ea_preprocess_crop_resize_5312x3984_04());
		TEST_CASE(p06a_ea_preprocess_crop_resize_dsp_05());
		TEST_CASE(p01a_ea_warp_affine_rgb_01());
		TEST_CASE(p01a_ea_warp_affine_nv12_01());
		TEST_CASE(p01a_ea_warp_perspective_rgb_01());
		TEST_CASE(p01a_ea_warp_perspective_nv12_01());
		TEST_CASE(p01a_ea_warp_arbitrary_grid_table_from_file_01());
		TEST_CASE(p01a_ea_crop_resize_nv12_01());
		TEST_CASE(p01a_ea_crop_resize_nv12_batch_02());
		TEST_CASE(p01a_ea_crop_resize_vp_idle_01());
	} while (0);

	return rval;
}
