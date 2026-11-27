/*******************************************************************************
 * case_ea_tensor.c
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

#include <cavalry_mem.h>
#include <vproc.h>
#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>

#include "fixture.h"

#define ALIGN_PITCH(x) (((x) + (CAVALRY_PORT_PITCH_ALIGN) - 1) & ~((CAVALRY_PORT_PITCH_ALIGN) - 1))

struct cv_mem {
	void *virt;
	unsigned long phys;
	unsigned long size;
};

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

/**
 * Creating a tensor object from vect_desc in vproc lib.
*/
int p00a_ea_tensor_new_from_vect_desc_01()
{
	int rval = 0;
	struct cv_mem vp_mem;
	vect_desc_t vp_desc;
	int en_cache = 1;
	ea_tensor_t *tensor = NULL;
	vect_desc_t vp_desc_from_tensor;

	do {
		memset(&vp_mem, 0, sizeof(vp_mem));
		memset(&vp_desc, 0, sizeof(vp_desc));

		// vp_desc.shape.p = 1;
		vp_desc.shape.w = 100;
		vp_desc.shape.h = 200;
		vp_desc.shape.d = 3;
		vp_desc.pitch = ALIGN_PITCH(vp_desc.shape.w);
		vp_desc.color_space = CS_VECT;
		if (vp_desc.shape.p == 0) {
			vp_mem.size = vp_desc.shape.d * vp_desc.shape.h * vp_desc.pitch;
		}
		else {
			vp_mem.size = vp_desc.shape.p * vp_desc.shape.d * vp_desc.shape.h * vp_desc.pitch;
		}

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));

		EA_R_OK(cavalry_mem_alloc(&vp_mem.size, &vp_mem.phys, &vp_mem.virt, en_cache));
		vp_desc.data_addr = vp_mem.phys;
		memset(vp_mem.virt, 100, vp_mem.size);

		tensor = ea_tensor_new_from_vect_desc(EA_MEM_CAVALRY, &vp_desc, vp_mem.virt);
		EA_R_ASSERT(tensor != NULL);

		EA_R_OK(ea_tensor_sync_cache(tensor, EA_CPU, EA_VP));

		EA_R_ASSERT(ea_tensor_dtype(tensor) == EA_U8);
		EA_R_ASSERT(ea_tensor_data_format(tensor)->sign == vp_desc.data_format.sign);
		EA_R_ASSERT(ea_tensor_data_format(tensor)->datasize == vp_desc.data_format.datasize);
		EA_R_ASSERT(ea_tensor_data_format(tensor)->exp_offset == vp_desc.data_format.exp_offset);
		EA_R_ASSERT(ea_tensor_data_format(tensor)->exp_bits == vp_desc.data_format.exp_bits);
		EA_R_ASSERT(ea_tensor_mem_type(tensor) == EA_MEM_CAVALRY);
		if (vp_desc.shape.p == 0) {
			EA_R_ASSERT(ea_tensor_shape(tensor)[EA_N] == 1);
		}
		else {
			EA_R_ASSERT(ea_tensor_shape(tensor)[EA_N] == vp_desc.shape.p);
		}

		EA_R_ASSERT(ea_tensor_shape(tensor)[EA_C] == vp_desc.shape.d);
		EA_R_ASSERT(ea_tensor_shape(tensor)[EA_H] == vp_desc.shape.h);
		EA_R_ASSERT(ea_tensor_shape(tensor)[EA_W] == vp_desc.shape.w);
		EA_R_ASSERT(ea_tensor_pitch(tensor) == vp_desc.pitch);
		EA_R_ASSERT(ea_tensor_size(tensor) == vp_mem.size);
		EA_R_ASSERT(ea_tensor_data(tensor) == vp_mem.virt);
		EA_R_ASSERT(ea_tensor_phys(tensor) == vp_mem.phys);
		EA_R_ASSERT(*(uint8_t *)ea_tensor_at(tensor, 0, 0, 0, 0) == 100);

		EA_R_OK(ea_tensor_vect_desc(tensor, &vp_desc_from_tensor));
		EA_R_ASSERT(vp_desc_from_tensor.color_space == CS_VECT);
		EA_R_ASSERT(vp_desc_from_tensor.data_addr == vp_desc.data_addr);
		EA_R_ASSERT(vp_desc_from_tensor.pitch == vp_desc.pitch);
		if (vp_desc.shape.p == 0) {
			EA_R_ASSERT(vp_desc_from_tensor.shape.p == 1);
			EA_R_ASSERT(vp_desc_from_tensor.shape.d == vp_desc.shape.d);
			EA_R_ASSERT(vp_desc_from_tensor.shape.h == vp_desc.shape.h);
			EA_R_ASSERT(vp_desc_from_tensor.shape.w == vp_desc.shape.w);
		}
		else {
			EA_R_ASSERT(memcmp(&vp_desc_from_tensor.shape, &vp_desc.shape, sizeof(vect_shape_t)) == 0);
		}

		EA_R_ASSERT(memcmp(&vp_desc_from_tensor.data_format, &vp_desc.data_format, sizeof(data_format_t)) == 0);
		EA_R_ASSERT(memcmp(&vp_desc_from_tensor.roi, &vp_desc.roi, sizeof(roi_area_t)) == 0);

		ea_tensor_free(tensor);
		cavalry_mem_free(vp_mem.size , vp_mem.phys, vp_mem.virt);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (tensor) {
			ea_tensor_free(tensor);
		}

		if (vp_mem.size) {
			cavalry_mem_free(vp_mem.size , vp_mem.phys, vp_mem.virt);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Creating tensor objects from image files.
*/
int p00a_ea_tensor_new_from_image_02()
{
	int rval = 0;
	ea_tensor_t *png_tensor = NULL;
	ea_tensor_t *jpg_tensor = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "dog.png");
		png_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(png_tensor == NULL);

		EA_R_OK(ea_utils_env_callbacks_register());

		png_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(png_tensor != NULL);

		EA_R_ASSERT(ea_tensor_shape(png_tensor)[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(png_tensor)[EA_C] == 3);
		EA_R_ASSERT(ea_tensor_shape(png_tensor)[EA_H] == 576);
		EA_R_ASSERT(ea_tensor_shape(png_tensor)[EA_W] == 768);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_tensor_new_from_image_02_out.png");
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_tensor_new_from_image_02_out.png");
		EA_R_OK(ea_tensor_to_image(png_tensor, EA_TENSOR_COLOR_MODE_BGR, out_path));
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "dog.jpg");
		jpg_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(jpg_tensor != NULL);

		EA_R_ASSERT(ea_tensor_shape(jpg_tensor)[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(jpg_tensor)[EA_C] == 3);
		EA_R_ASSERT(ea_tensor_shape(jpg_tensor)[EA_H] == 576);
		EA_R_ASSERT(ea_tensor_shape(jpg_tensor)[EA_W] == 768);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "golden_sample_p00a_ea_tensor_new_from_image_02_out.jpg");
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p00a_ea_tensor_new_from_image_02_out.jpg");
		EA_R_OK(ea_tensor_to_image(jpg_tensor, EA_TENSOR_COLOR_MODE_BGR, out_path));
		EA_R_OK(file_binary_compare_equal(in_path, out_path));

		ea_tensor_free(png_tensor);
		ea_tensor_free(jpg_tensor);

		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (png_tensor) {
			ea_tensor_free(png_tensor);
		}

		if (jpg_tensor) {
			ea_tensor_free(jpg_tensor);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Saving tensor objects to image files.
*/
int p02m_ea_tensor_to_image_03()
{
	int rval = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	ea_tensor_t *nv12_tensor = NULL;
	int canvas_id = 1;
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};

	do {
		EA_R_ASSERT(strlen(test_api_output_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_IAV));

		img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)canvas_id);
		EA_R_OK(img_resource != NULL);

		memset(&data, 0, sizeof(ea_img_resource_data_t));
		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));

		nv12_tensor = EA_CANVAS_YUV_TENSOR(data.tensor_group);

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p02m_ea_tensor_to_image_03_out_01.png");
		rval = ea_tensor_to_image(nv12_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path);
		EA_R_ASSERT(rval < 0);

		EA_R_OK(ea_utils_env_callbacks_register());

		EA_R_OK(ea_tensor_to_image(nv12_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		EA_R_OK(manual_confirm("Does %s have the content of canvas 1?", out_path));
		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p02m_ea_tensor_to_image_03_out_02.jpg");
		EA_R_OK(ea_tensor_to_image(nv12_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		EA_R_OK(manual_confirm("Does %s have the content of canvas 1?", out_path));

		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_img_resource_free(img_resource);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (img_resource) {
			ea_img_resource_free(img_resource);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Creating a tensor from a raw file with float32 data format.
*/
int p00a_ea_tensor_new_from_file_float32_04()
{
	int rval = 0;
	ea_tensor_t *f32_tensor = NULL;
	size_t shape[EA_DIM] = {0};
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	uint8_t file_data[128] = {0};
	FILE *fp = NULL;
	size_t read_bytes = 0;
	uint8_t *tensor_data = NULL;
	size_t i = 0;

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/set_shape_dtype/p072_dog_1.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 18;
		f32_tensor = ea_tensor_new_from_file(EA_F32, shape, in_path);
		EA_R_ASSERT(f32_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(f32_tensor) >= 72);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_N] == shape[EA_N]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_C] == shape[EA_C]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_H] == shape[EA_H]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_W] == shape[EA_W]);
		EA_R_ASSERT(ea_tensor_dtype(f32_tensor) == EA_F32);
		fp = fopen(in_path, "rb");
		EA_R_ASSERT(fp != NULL);
		tensor_data = (uint8_t *)ea_tensor_data(f32_tensor);
		for (i = 0; i < shape[EA_N] * shape[EA_C] * shape[EA_H]; i++) {
			read_bytes = fread(file_data, 1, 72, fp);
			EA_R_ASSERT(read_bytes == 72);
			EA_R_ASSERT(memcmp(file_data, tensor_data, shape[EA_W] * sizeof(float)) == 0);
			tensor_data += ea_tensor_pitch(f32_tensor);
		}
		EA_R_BREAK();

		fclose(fp);
		fp = NULL;
		ea_tensor_free(f32_tensor);
		f32_tensor = NULL;

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/set_shape_dtype/p080_dog_1.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 18;
		f32_tensor = ea_tensor_new_from_file(EA_F32, shape, in_path);
		EA_R_ASSERT(f32_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(f32_tensor) >= 80);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_N] == shape[EA_N]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_C] == shape[EA_C]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_H] == shape[EA_H]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_W] == shape[EA_W]);
		EA_R_ASSERT(ea_tensor_dtype(f32_tensor) == EA_F32);
		fp = fopen(in_path, "rb");
		EA_R_ASSERT(fp != NULL);
		tensor_data = (uint8_t *)ea_tensor_data(f32_tensor);
		for (i = 0; i < shape[EA_N] * shape[EA_C] * shape[EA_H]; i++) {
			read_bytes = fread(file_data, 1, 80, fp);
			EA_R_ASSERT(read_bytes == 80);
			EA_R_ASSERT(memcmp(file_data, tensor_data, shape[EA_W] * sizeof(float)) == 0);
			tensor_data += ea_tensor_pitch(f32_tensor);
		}
		EA_R_BREAK();

		fclose(fp);
		fp = NULL;
		ea_tensor_free(f32_tensor);
		f32_tensor = NULL;

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/set_shape_dtype/p128_dog_1.raw_bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 18;
		f32_tensor = ea_tensor_new_from_file(EA_F32, shape, in_path);
		EA_R_ASSERT(f32_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(f32_tensor) >= 128);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_N] == shape[EA_N]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_C] == shape[EA_C]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_H] == shape[EA_H]);
		EA_R_ASSERT(ea_tensor_shape(f32_tensor)[EA_W] == shape[EA_W]);
		EA_R_ASSERT(ea_tensor_dtype(f32_tensor) == EA_F32);
		fp = fopen(in_path, "rb");
		EA_R_ASSERT(fp != NULL);
		tensor_data = (uint8_t *)ea_tensor_data(f32_tensor);
		for (i = 0; i < shape[EA_N] * shape[EA_C] * shape[EA_H]; i++) {
			read_bytes = fread(file_data, 1, 128, fp);
			EA_R_ASSERT(read_bytes == 128);
			EA_R_ASSERT(memcmp(file_data, tensor_data, shape[EA_W] * sizeof(float)) == 0);
			tensor_data += ea_tensor_pitch(f32_tensor);
		}
		EA_R_BREAK();

		fclose(fp);
		fp = NULL;
		ea_tensor_free(f32_tensor);
		f32_tensor = NULL;

		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (fp) {
			fclose(fp);
		}

		if (f32_tensor) {
			ea_tensor_free(f32_tensor);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Sync cache invalidate.
*/
int p01a_ea_tensor_sync_cache_invalidate_05()
{
	int rval = 0;
	ea_tensor_t *from = NULL;
	ea_tensor_t *to = NULL;
	size_t shape[EA_DIM] = {1, 1, 1, 256};
	int has_one = 0;
	size_t i;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_VPROC));

		from = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(from != NULL);
		to = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(to != NULL);

		memset(ea_tensor_data(from), 0, ea_tensor_size(from));
		EA_R_OK(ea_tensor_sync_cache(from, EA_CPU, EA_VP));
		for (i = 0; i < ea_tensor_size(from); i++) {
			EA_R_ASSERT(((uint8_t *)ea_tensor_data(from))[i] == 0);
		}
		EA_R_BREAK();

		memset(ea_tensor_data(to), 1, ea_tensor_size(to));
		EA_R_OK(ea_tensor_sync_cache(to, EA_CPU, EA_VP));

		for (i = 0; i < ea_tensor_size(to); i++) {
			EA_R_ASSERT(((uint8_t *)ea_tensor_data(to))[i] == 1);
		}
		EA_R_BREAK();

		EA_R_OK(ea_tensor_memcpy_by_vp(to, from, ea_tensor_size(to)));

		has_one = 0;
		for (i = 0; i < ea_tensor_size(to); i++) {
			if (((uint8_t *)ea_tensor_data(to))[i] == 1) {
				has_one = 1;
				break;
			}
		}
		EA_R_ASSERT(has_one == 1);

		EA_R_OK(ea_tensor_sync_cache(to, EA_VP, EA_CPU)); // invalidate
		has_one = 0;
		for (i = 0; i < ea_tensor_size(to); i++) {
			if (((uint8_t *)ea_tensor_data(to))[i] == 1) {
				has_one = 1;
				break;
			}
		}
		EA_R_ASSERT(has_one == 0);

		ea_tensor_free(from);
		ea_tensor_free(to);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (from) {
			ea_tensor_free(from);
		}

		if (to) {
			ea_tensor_free(to);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Test all the cases in this module.
*/
int case_ea_tensor()
{
	int rval = 0;

	do {
		TEST_CASE(p00a_ea_tensor_new_from_vect_desc_01());
		TEST_CASE(p00a_ea_tensor_new_from_image_02());
		TEST_CASE(p02m_ea_tensor_to_image_03());
		TEST_CASE(p00a_ea_tensor_new_from_file_float32_04());
		TEST_CASE(p01a_ea_tensor_sync_cache_invalidate_05());
	} while (0);

	return rval;
}
