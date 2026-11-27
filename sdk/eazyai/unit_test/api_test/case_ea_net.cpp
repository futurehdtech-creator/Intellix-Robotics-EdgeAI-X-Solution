/*******************************************************************************
 * case_ea_net.c
 *
 * History:
 *  2023/01/05  - [Du You] created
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>

#include "fixture.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

/**
 * Network forward.
*/
int p01a_ea_net_01()
{
	int rval = 0;
	int features = 0;
	ea_net_t *net = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *image_bin = NULL;
	ea_tensor_t *output_bin = NULL;
	size_t shape[EA_DIM];

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_arch_dir()) != 0);

		features = EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_NNCTRL;
		EA_R_OK(ea_env_open(features));

		if (ea_env_arch() == EA_ENV_ARCH_CV72 || ea_env_arch() == EA_ENV_ARCH_CV75) {
			printf("ignored this case for CV7x\n");
			ea_env_close();
			break;
		}

		net = ea_net_new(NULL);
		EA_R_ASSERT(net != NULL);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "onnx_yolox_tiny_cavalry.bin");
		ea_net_config_input(net, "images");
		ea_net_config_output(net, "output");
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, in_path, 1));

		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "images"))[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "images"))[EA_C] == 3);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "images"))[EA_H] == 416);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "images"))[EA_W] == 416);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "output"))[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "output"))[EA_C] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "output"))[EA_H] == 3549);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "output"))[EA_W] == 85);
		EA_R_ASSERT(ea_tensor_dtype(ea_net_input(net, "images")) == EA_U8);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "images"))->sign == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "images"))->datasize == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "images"))->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "images"))->exp_bits == 0);
		EA_R_ASSERT(ea_tensor_dtype(ea_net_output(net, "output")) == EA_F32);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "output"))->sign == 1);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "output"))->datasize == 2);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "output"))->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "output"))->exp_bits == 7);

		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 416;
		shape[EA_W] = 416;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "dog.bin");
		image_bin = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(image_bin != NULL);
		EA_R_ASSERT(ea_tensor_size(image_bin) == ea_tensor_size(ea_net_input(net, "images")));

		memcpy(ea_tensor_data(ea_net_input(net, "images")), ea_tensor_data(image_bin), ea_tensor_size(image_bin));
		EA_R_OK(ea_tensor_sync_cache(ea_net_input(net, "images"), EA_CPU, EA_VP));
		EA_R_OK(ea_net_forward(net, 1));
		EA_R_OK(ea_tensor_sync_cache(ea_net_output(net, "output"), EA_VP, EA_CPU));

		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 3549;
		shape[EA_W] = 85;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_onnx_yolox_tiny_output.bin");
		output_bin = ea_tensor_new_from_file(EA_F32, shape, in_path);
		EA_R_ASSERT(output_bin != NULL);
		EA_R_OK(tensor_data_compare_equal(output_bin, ea_net_output(net, "output")));

		ea_tensor_free(output_bin);
		ea_tensor_free(image_bin);
		ea_net_free(net);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
		}

		if (image_bin) {
			ea_tensor_free(image_bin);
		}

		if (output_bin) {
			ea_tensor_free(output_bin);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Network forward time.
*/
int p01a_ea_net_02()
{
	int rval = 0;
	int features = 0;
	ea_env_arch_t arch;
	ea_net_t *net = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	EA_MEASURE_TIME_DECLARE();
	const arch_clock_time_pairs_t pairs = {
		.cv2 =  {.clock_hz =  912 * 1000000,  .time_us = 13967},
		.cv22 = {.clock_hz = 1008 * 1000000,  .time_us = 25172},
		.cv28 = {.clock_hz =  504 * 1000000,  .time_us = 89140},
		.cv5 =  {.clock_hz = 1104 * 1000000,  .time_us = 17008},
	};

	do {
		features = EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_NNCTRL;
		RVAL_OK(ea_env_open(features));

		if (ea_env_arch() == EA_ENV_ARCH_CV72 || ea_env_arch() == EA_ENV_ARCH_CV75) {
			printf("ignored this case for CV7x\n");
			ea_env_close();
			break;
		}

		arch = ea_env_arch();
		EA_R_ASSERT(arch != EA_ENV_ARCH_INVALID);

		net = ea_net_new(NULL);
		EA_R_ASSERT(net != NULL);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "onnx_yolox_tiny_cavalry.bin");
		ea_net_config_input(net, "images");
		ea_net_config_output(net, "output");
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, in_path, 1));
		EA_MEASURE_TIME_START();
		EA_R_OK(ea_net_forward(net, 1));
		EA_MEASURE_TIME_END("net forward");
		EA_R_OK(vp_time_is_in_span(&pairs, EA_MEASURE_TIME_US()));

		ea_net_free(net);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Update ea_net input and output.
*/
int p01a_ea_net_03()
{
	int rval = 0;
	int features = 0;
	ea_net_t *net = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *image_bin = NULL;
	ea_tensor_t *output_bin = NULL;
	ea_tensor_t *update_output = NULL;
	size_t shape[EA_DIM];

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_arch_dir()) != 0);

		features = EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_NNCTRL;
		EA_R_OK(ea_env_open(features));

		if (ea_env_arch() == EA_ENV_ARCH_CV72 || ea_env_arch() == EA_ENV_ARCH_CV75) {
			printf("ignored this case for CV7x\n");
			ea_env_close();
			break;
		}

		net = ea_net_new(NULL);
		EA_R_ASSERT(net != NULL);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "onnx_yolox_tiny_cavalry.bin");
		ea_net_config_input(net, "images");
		ea_net_config_output(net, "output");
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, in_path, 1));

		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "images"))[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "images"))[EA_C] == 3);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "images"))[EA_H] == 416);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "images"))[EA_W] == 416);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "output"))[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "output"))[EA_C] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "output"))[EA_H] == 3549);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "output"))[EA_W] == 85);
		EA_R_ASSERT(ea_tensor_dtype(ea_net_input(net, "images")) == EA_U8);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "images"))->sign == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "images"))->datasize == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "images"))->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "images"))->exp_bits == 0);
		EA_R_ASSERT(ea_tensor_dtype(ea_net_output(net, "output")) == EA_F32);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "output"))->sign == 1);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "output"))->datasize == 2);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "output"))->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "output"))->exp_bits == 7);

		shape[EA_N] = ea_tensor_shape(ea_net_input(net, "images"))[EA_N];
		shape[EA_C] = ea_tensor_shape(ea_net_input(net, "images"))[EA_C];
		shape[EA_H] = ea_tensor_shape(ea_net_input(net, "images"))[EA_H];
		shape[EA_W] = ea_tensor_shape(ea_net_input(net, "images"))[EA_W];
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "dog.bin");
		image_bin = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(image_bin != NULL);
		EA_R_ASSERT(ea_tensor_size(image_bin) == ea_tensor_size(ea_net_input(net, "images")));
		EA_R_OK(ea_net_update_input(net, "images", image_bin));

		EA_R_OK(ea_net_forward(net, 1));
		EA_R_OK(ea_tensor_sync_cache(ea_net_output(net, "output"), EA_VP, EA_CPU));

		shape[EA_N] = ea_tensor_shape(ea_net_output(net, "output"))[EA_N];
		shape[EA_C] = ea_tensor_shape(ea_net_output(net, "output"))[EA_C];
		shape[EA_H] = ea_tensor_shape(ea_net_output(net, "output"))[EA_H];
		shape[EA_W] = ea_tensor_shape(ea_net_output(net, "output"))[EA_W];
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_onnx_yolox_tiny_output.bin");
		output_bin = ea_tensor_new_from_file(EA_F32, shape, in_path);
		EA_R_ASSERT(output_bin != NULL);
		EA_R_OK(tensor_data_compare_equal(output_bin, ea_net_output(net, "output")));

		update_output = ea_tensor_new(ea_tensor_dtype(ea_net_output(net, "output")),
		ea_tensor_shape(ea_net_output(net, "output")), 0);
		EA_R_ASSERT(update_output != NULL);
		memset(ea_tensor_data(update_output), 0xAA, ea_tensor_size(update_output));
		EA_R_OK(ea_tensor_sync_cache(update_output, EA_CPU, EA_VP)); // need sync, the data may be auto synced to mem unexpectedly when or after VP's writing
		// or memset(ea_tensor_data_for_write(update_output, EA_CPU), 0xAA, ea_tensor_size(update_output));
		EA_R_OK(ea_net_update_output(net, "output", update_output));
		EA_R_OK(ea_tensor_size(update_output) == ea_tensor_size(ea_net_output(net, "output")));
		EA_R_OK(ea_tensor_phys(update_output) == ea_tensor_phys(ea_net_output(net, "output")));
		EA_R_OK(ea_tensor_data(update_output) == ea_tensor_data(ea_net_output(net, "output")));

		EA_R_OK(ea_net_forward(net, 1));

		EA_R_OK(ea_tensor_sync_cache(update_output, EA_VP, EA_CPU)); // or EA_R_OK(ea_tensor_sync_cache(ea_net_output(net, "output"), EA_VP, EA_CPU));
		EA_R_OK(tensor_data_compare_equal(output_bin, update_output));

		ea_tensor_free(output_bin);
		ea_tensor_free(image_bin);
		ea_tensor_free(update_output);
		ea_net_free(net);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
		}

		if (image_bin) {
			ea_tensor_free(image_bin);
		}

		if (update_output) {
			ea_tensor_free(update_output);
		}

		if (output_bin) {
			ea_tensor_free(output_bin);
		}

		ea_env_close();
	}

	return rval;
}


/**
 * Use u8(0,0,0,0) data to update ea_net (0,0,8,0) input.
*/
int p01a_ea_net_04()
{
	int rval = 0;

	// removed because the license of YOLOv5 is GNU General Public License v3.0

	return rval;
}

/**
 * network forward with float16 (1.1.0.4) outputs.
*/
int p01a_ea_net_f16_output_05()
{
	int rval = 0;
	ea_net_t *net = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *image_bin = NULL;
	ea_tensor_t *output_scores_bin = NULL;
	ea_tensor_t *output_boxes_bin = NULL;
	size_t shape[EA_DIM];

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_arch_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_NNCTRL));

		net = ea_net_new(NULL);
		EA_R_ASSERT(net != NULL);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "onnx_fgfd_cavalry.bin");
		ea_net_config_input(net, "input");
		ea_net_config_output(net, "scores");
		ea_net_config_output(net, "boxes");
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, in_path, 1));

		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "input"))[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "input"))[EA_C] == 3);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "input"))[EA_H] == 240);
		EA_R_ASSERT(ea_tensor_shape(ea_net_input(net, "input"))[EA_W] == 320);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "scores"))[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "scores"))[EA_C] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "scores"))[EA_H] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "scores"))[EA_W] == 8840);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "boxes"))[EA_N] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "boxes"))[EA_C] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "boxes"))[EA_H] == 1);
		EA_R_ASSERT(ea_tensor_shape(ea_net_output(net, "boxes"))[EA_W] == 17680);
		EA_R_ASSERT(ea_tensor_dtype(ea_net_input(net, "input")) == EA_U8);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "input"))->sign == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "input"))->datasize == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "input"))->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_input(net, "input"))->exp_bits == 0);
		if (ea_env_arch() == EA_ENV_ARCH_CV72 || ea_env_arch() == EA_ENV_ARCH_CV75) {
			EA_R_ASSERT(ea_tensor_dtype(ea_net_output(net, "scores")) == EA_F32);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->sign == 1);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->datasize == 2);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->exp_offset == 0);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->exp_bits == 7);
			EA_R_ASSERT(ea_tensor_dtype(ea_net_output(net, "boxes")) == EA_F32);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->sign == 1);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->datasize == 2);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->exp_offset == 0);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->exp_bits == 7);
		} else {
			EA_R_ASSERT(ea_tensor_dtype(ea_net_output(net, "scores")) == EA_F16);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->sign == 1);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->datasize == 1);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->exp_offset == 0);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->exp_bits == 4);
			EA_R_ASSERT(ea_tensor_dtype(ea_net_output(net, "boxes")) == EA_F16);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->sign == 1);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->datasize == 1);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->exp_offset == 0);
			EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->exp_bits == 4);
		}

		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 240;
		shape[EA_W] = 320;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "2.bin");
		image_bin = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(image_bin != NULL);
		EA_R_ASSERT(ea_tensor_size(image_bin) == ea_tensor_size(ea_net_input(net, "input")));

		memcpy(ea_tensor_data(ea_net_input(net, "input")), ea_tensor_data(image_bin), ea_tensor_size(image_bin));
		EA_R_OK(ea_tensor_sync_cache(ea_net_input(net, "input"), EA_CPU, EA_VP));
		EA_R_OK(ea_net_forward(net, 1));
		EA_R_OK(ea_tensor_sync_cache(ea_net_output(net, "scores"), EA_VP, EA_CPU));
		EA_R_OK(ea_tensor_sync_cache(ea_net_output(net, "boxes"), EA_VP, EA_CPU));

		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 1;
		shape[EA_W] = 8840;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_onnx_fgfd_output_scores.bin");
		output_scores_bin = ea_tensor_new_from_file(EA_F16, shape, in_path);
		EA_R_ASSERT(output_scores_bin != NULL);
		if (ea_env_arch() == EA_ENV_ARCH_CV72 || ea_env_arch() == EA_ENV_ARCH_CV75) {
			EA_R_OK(tensor_data_f16_f32_compare_equal(output_scores_bin, ea_net_output(net, "scores")));
		} else {
			EA_R_OK(tensor_data_compare_equal(output_scores_bin, ea_net_output(net, "scores")));
		}

		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 1;
		shape[EA_W] = 17680;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_onnx_fgfd_output_boxes.bin");
		output_boxes_bin = ea_tensor_new_from_file(EA_F16, shape, in_path);
		EA_R_ASSERT(output_boxes_bin != NULL);

		if (ea_env_arch() == EA_ENV_ARCH_CV72 || ea_env_arch() == EA_ENV_ARCH_CV75) {
			EA_R_OK(tensor_data_f16_f32_compare_equal(output_boxes_bin, ea_net_output(net, "boxes")));
		} else {
			EA_R_OK(tensor_data_compare_equal(output_boxes_bin, ea_net_output(net, "boxes")));
		}

		ea_tensor_free(output_scores_bin);
		ea_tensor_free(output_boxes_bin);
		ea_tensor_free(image_bin);
		ea_net_free(net);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
		}

		if (image_bin) {
			ea_tensor_free(image_bin);
		}

		if (output_scores_bin) {
			ea_tensor_free(output_scores_bin);
		}

		if (output_boxes_bin) {
			ea_tensor_free(output_boxes_bin);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Test ea_net_params_t::disable_output_fp32_from_fp16_on_non_fp32_arch.
*/
int p01a_ea_net_disable_output_f32_06()
{
	int rval = 0;
	ea_net_params_t net_params = {};
	ea_net_t *net = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *image_bin = NULL;
	ea_tensor_t *output_scores_bin = NULL;
	ea_tensor_t *output_boxes_bin = NULL;
	size_t shape[EA_DIM];

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_arch_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_NNCTRL));

		net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
		net = ea_net_new(&net_params);
		EA_R_ASSERT(net != NULL);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "onnx_fgfd_cavalry.bin");
		ea_net_config_input(net, "input");
		ea_net_config_output(net, "scores");
		ea_net_config_output(net, "boxes");
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, in_path, 1));

		EA_R_ASSERT(ea_tensor_dtype(ea_net_output(net, "scores")) == EA_F16);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->sign == 1);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->datasize == 1);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "scores"))->exp_bits == 4);
		EA_R_ASSERT(ea_tensor_dtype(ea_net_output(net, "boxes")) == EA_F16);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->sign == 1);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->datasize == 1);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(ea_net_output(net, "boxes"))->exp_bits == 4);

		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 240;
		shape[EA_W] = 320;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "2.bin");
		image_bin = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(image_bin != NULL);
		EA_R_ASSERT(ea_tensor_size(image_bin) == ea_tensor_size(ea_net_input(net, "input")));

		memcpy(ea_tensor_data(ea_net_input(net, "input")), ea_tensor_data(image_bin), ea_tensor_size(image_bin));
		EA_R_OK(ea_tensor_sync_cache(ea_net_input(net, "input"), EA_CPU, EA_VP));
		EA_R_OK(ea_net_forward(net, 1));
		EA_R_OK(ea_tensor_sync_cache(ea_net_output(net, "scores"), EA_VP, EA_CPU));
		EA_R_OK(ea_tensor_sync_cache(ea_net_output(net, "boxes"), EA_VP, EA_CPU));

		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 1;
		shape[EA_W] = 8840;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_onnx_fgfd_output_scores.bin");
		output_scores_bin = ea_tensor_new_from_file(EA_F16, shape, in_path);
		EA_R_ASSERT(output_scores_bin != NULL);
		EA_R_OK(tensor_data_compare_equal(output_scores_bin, ea_net_output(net, "scores")));

		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 1;
		shape[EA_W] = 17680;
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "golden_sample_onnx_fgfd_output_boxes.bin");
		output_boxes_bin = ea_tensor_new_from_file(EA_F16, shape, in_path);
		EA_R_ASSERT(output_boxes_bin != NULL);
		EA_R_OK(tensor_data_compare_equal(output_boxes_bin, ea_net_output(net, "boxes")));

		ea_tensor_free(output_scores_bin);
		ea_tensor_free(output_boxes_bin);
		ea_tensor_free(image_bin);
		ea_net_free(net);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
		}

		if (image_bin) {
			ea_tensor_free(image_bin);
		}

		if (output_scores_bin) {
			ea_tensor_free(output_scores_bin);
		}

		if (output_boxes_bin) {
			ea_tensor_free(output_boxes_bin);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Test all the cases in this module.
*/
int case_ea_net()
{
	int rval = 0;

	do {
		TEST_CASE(p01a_ea_net_01());
		TEST_CASE(p01a_ea_net_02());
		TEST_CASE(p01a_ea_net_03());
		TEST_CASE(p01a_ea_net_04());
		TEST_CASE(p01a_ea_net_f16_output_05());
		TEST_CASE(p01a_ea_net_disable_output_f32_06());
	} while (0);

	return rval;
}
