/*******************************************************************************
 * case_ea_img_resource.c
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

#define CANVAS_GROUP_PTS_SAMPLE_NUM	150
#define ABS_DIFF(a, b)	((a) > (b)) ? ((a) - (b)) : ((b) - (a))

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

/**
 * Blocking and non-blocking query.
*/
int p02a_ea_img_resource_01()
{
	int rval = 0;
	int canvas_id = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data[3];
	EA_MEASURE_TIME_DECLARE();

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_IAV));

		img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)canvas_id);
		EA_R_ASSERT(img_resource != NULL);

		EA_MEASURE_TIME_START();
		EA_R_OK(ea_img_resource_hold_data(img_resource, &data[0]));
		EA_R_OK(ea_img_resource_hold_data(img_resource, &data[1]));
		EA_R_OK(ea_img_resource_hold_data(img_resource, &data[2]));
		EA_MEASURE_TIME_END("blocking query");
		EA_R_ASSERT(EA_MEASURE_TIME_US() > 33 * 1000);
		EA_R_ASSERT(ea_tensor_shape(EA_CANVAS_YUV_TENSOR(data[0].tensor_group))[EA_H] == 1080);
		EA_R_ASSERT(ea_tensor_shape(EA_CANVAS_YUV_TENSOR(data[0].tensor_group))[EA_W] == 1920);
		EA_R_ASSERT(data[0].dsp_pts != data[1].dsp_pts);
		EA_R_ASSERT(data[1].dsp_pts != data[2].dsp_pts);
		EA_R_ASSERT(data[0].mono_pts != data[1].mono_pts);
		EA_R_ASSERT(data[1].mono_pts != data[2].mono_pts);

		EA_R_OK(ea_img_resource_drop_data(img_resource, &data[0]));
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data[1]));
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data[2]));

		EA_MEASURE_TIME_START();
		EA_R_OK(ea_img_resource_hold_data_nowait(img_resource, &data[0]));
		EA_R_OK(ea_img_resource_hold_data_nowait(img_resource, &data[1]));
		EA_R_OK(ea_img_resource_hold_data_nowait(img_resource, &data[2]));
		EA_MEASURE_TIME_END("non blocking query");
		EA_R_ASSERT(EA_MEASURE_TIME_US() < 5 * 1000);
		EA_R_ASSERT(data[0].dsp_pts == data[1].dsp_pts || data[1].dsp_pts == data[2].dsp_pts);
		EA_R_ASSERT(data[0].mono_pts == data[1].mono_pts || data[1].mono_pts == data[2].mono_pts);

		EA_R_OK(ea_img_resource_drop_data(img_resource, &data[0]));
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data[1]));
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data[2]));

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
 * Query canvas group.
*/
int p02m_ea_img_resource_02()
{
	int rval = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	ea_tensor_t *canvas_0_tensor = NULL;
	ea_tensor_t *canvas_1_tensor = NULL;
	char out_path[2 * MAX_PATH_STRLEN + 1] = {0};
	uint32_t dsp_pts[CANVAS_GROUP_PTS_SAMPLE_NUM];
	uint64_t mono_pts[CANVAS_GROUP_PTS_SAMPLE_NUM];
	uint64_t dsp_pts_interval_sum = 0;
	uint64_t mono_pts_interval_sum = 0;
	uint64_t dsp_pts_interval_avg = 0;
	uint64_t mono_pts_interval_avg = 0;
	int i;
	EA_MEASURE_TIME_DECLARE();
	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_IAV));
		EA_R_OK(ea_utils_env_callbacks_register());

		img_resource = ea_img_resource_new(EA_CANVAS_GROUP,
			(void*)(unsigned long)ea_img_resource_canvas_id_map(2, 0, 1));
		EA_R_ASSERT(img_resource != NULL);

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		canvas_0_tensor = EA_CANVAS_GROUP_YUV_TENSOR(data.tensor_group, 0);
		canvas_1_tensor = EA_CANVAS_GROUP_YUV_TENSOR(data.tensor_group, 1);
		EA_R_ASSERT(canvas_0_tensor != NULL);
		EA_R_ASSERT(canvas_1_tensor != NULL);
		EA_R_ASSERT(ea_tensor_shape(canvas_0_tensor)[EA_H] == 1080);
		EA_R_ASSERT(ea_tensor_shape(canvas_0_tensor)[EA_W] == 1920);
		EA_R_ASSERT(ea_tensor_shape(canvas_1_tensor)[EA_H] == 480);
		EA_R_ASSERT(ea_tensor_shape(canvas_1_tensor)[EA_W] == 720);

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p02m_ea_img_resource_02_out_1.jpg");
		EA_R_OK(ea_tensor_to_image(canvas_0_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		EA_R_OK(manual_confirm("Does %s have the content of canvas 0?", out_path));

		snprintf(out_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_output_dir(), "p02m_ea_img_resource_02_out_2.jpg");
		EA_R_OK(ea_tensor_to_image(canvas_1_tensor, EA_TENSOR_COLOR_MODE_YUV_NV12, out_path));
		EA_R_OK(manual_confirm("Does %s have the content of canvas 1?", out_path));

		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		// check canvas group PTS interval is stable
		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		dsp_pts[0] = data.dsp_pts;
		mono_pts[0] = data.mono_pts;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		for (i = 1; i < CANVAS_GROUP_PTS_SAMPLE_NUM; i++) {
			EA_MEASURE_TIME_START();
			EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
			EA_R_ASSERT(EA_MEASURE_TIME_US() < (33 + 5) * 1000);
			dsp_pts[i] = data.dsp_pts;
			dsp_pts_interval_sum += dsp_pts[i] - dsp_pts[i - 1];
			mono_pts[i] = data.mono_pts;
			mono_pts_interval_sum += mono_pts[i] - mono_pts[i - 1];
			EA_R_OK(ea_img_resource_drop_data(img_resource, &data));
		}
		EA_R_BREAK();

		dsp_pts_interval_avg = dsp_pts_interval_sum / (CANVAS_GROUP_PTS_SAMPLE_NUM - 1);
		mono_pts_interval_avg = mono_pts_interval_sum / (CANVAS_GROUP_PTS_SAMPLE_NUM - 1);

		if (ea_env_dsp_version() == EA_ENV_DSP_V5) {
			EA_R_ASSERT(dsp_pts_interval_avg / 90 < 33 + 5);	// 90KHz clock source for dsp_pts
			EA_R_ASSERT(dsp_pts_interval_avg / 90 > 33 - 5);
		}

		EA_R_ASSERT(mono_pts_interval_avg / 90 < 33 + 5);	// 90KHz clock source for mono_pts
		EA_R_ASSERT(mono_pts_interval_avg / 90 > 33 - 5);

		for (i = 1; i < CANVAS_GROUP_PTS_SAMPLE_NUM; i++) {
			if (ea_env_dsp_version() == EA_ENV_DSP_V5) {
				EA_R_ASSERT(ABS_DIFF(dsp_pts[i] - dsp_pts[i - 1], dsp_pts_interval_avg) / 90 < 5);		// 90KHz clock source for dsp_pts
				EA_R_ASSERT(ABS_DIFF(dsp_pts[i] - dsp_pts[i - 1], dsp_pts_interval_avg) / 90 < 5);
			}

			EA_R_ASSERT(ABS_DIFF(mono_pts[i] - mono_pts[i - 1], mono_pts_interval_avg) / 90 < 5);	// 90KHz clock source for mono_pts
			EA_R_ASSERT(ABS_DIFF(mono_pts[i] - mono_pts[i - 1], mono_pts_interval_avg) / 90 < 5);
		}
		EA_R_BREAK();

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
 * check PTS interval.
*/
int p02a_ea_img_resource_03()
{
	int rval = 0;
	int canvas_id = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	uint32_t dsp_pts[CANVAS_GROUP_PTS_SAMPLE_NUM];
	uint64_t mono_pts[CANVAS_GROUP_PTS_SAMPLE_NUM];
	uint64_t dsp_pts_interval_sum = 0;
	uint64_t mono_pts_interval_sum = 0;
	uint64_t dsp_pts_interval_avg = 0;
	uint64_t mono_pts_interval_avg = 0;
	int i;
	EA_MEASURE_TIME_DECLARE();

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_IAV));

		img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)canvas_id);
		EA_R_ASSERT(img_resource != NULL);

		// check canvas PTS interval is stable
		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		dsp_pts[0] = data.dsp_pts;
		mono_pts[0] = data.mono_pts;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		for (i = 1; i < CANVAS_GROUP_PTS_SAMPLE_NUM; i++) {
			EA_MEASURE_TIME_START();
			EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
			EA_R_ASSERT(EA_MEASURE_TIME_US() < (33 + 5) * 1000);
			dsp_pts[i] = data.dsp_pts;
			dsp_pts_interval_sum += dsp_pts[i] - dsp_pts[i - 1];
			mono_pts[i] = data.mono_pts;
			mono_pts_interval_sum += mono_pts[i] - mono_pts[i - 1];
			EA_R_OK(ea_img_resource_drop_data(img_resource, &data));
		}
		EA_R_BREAK();

		dsp_pts_interval_avg = dsp_pts_interval_sum / (CANVAS_GROUP_PTS_SAMPLE_NUM - 1);
		mono_pts_interval_avg = mono_pts_interval_sum / (CANVAS_GROUP_PTS_SAMPLE_NUM - 1);

		if (ea_env_dsp_version() == EA_ENV_DSP_V5) { // TODO: why dsp_pts on DSP v6 is not stale?
			EA_R_ASSERT(dsp_pts_interval_avg / 90 < 33 + 5);	// 90KHz clock source for dsp_pts
			EA_R_ASSERT(dsp_pts_interval_avg / 90 > 33 - 5);
		}

		EA_R_ASSERT(mono_pts_interval_avg / 90 < 33 + 5);	// 90KHz clock source for mono_pts
		EA_R_ASSERT(mono_pts_interval_avg / 90 > 33 - 5);

		for (i = 1; i < CANVAS_GROUP_PTS_SAMPLE_NUM; i++) {
			if (ea_env_dsp_version() == EA_ENV_DSP_V5) {
				EA_R_ASSERT(ABS_DIFF(dsp_pts[i] - dsp_pts[i - 1], dsp_pts_interval_avg) / 90 < 5);		// 90KHz clock source for dsp_pts
				EA_R_ASSERT(ABS_DIFF(dsp_pts[i] - dsp_pts[i - 1], dsp_pts_interval_avg) / 90 < 5);
			}

			EA_R_ASSERT(ABS_DIFF(mono_pts[i] - mono_pts[i - 1], mono_pts_interval_avg) / 90 < 5);	// 90KHz clock source for mono_pts
			EA_R_ASSERT(ABS_DIFF(mono_pts[i] - mono_pts[i - 1], mono_pts_interval_avg) / 90 < 5);
		}
		EA_R_BREAK();

#if 0 // for debug
		printf("dsp_pts_interval_avg: %u\n", dsp_pts_interval_avg);
		printf("mono_pts_interval_avg:%lu\n", mono_pts_interval_avg);
#endif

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
 * set file extension.
*/
int p00a_ea_img_resource_04()
{
	int rval = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *golden_tensor = NULL;

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));
		EA_R_OK(ea_utils_env_callbacks_register());

		// jpg
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg");
		img_resource = ea_img_resource_new(EA_IMAGE_FOLDER, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg/dog_1.jpg");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg/dog_2.jpg");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg/dog_3.jpg");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group == NULL);
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_img_resource_free(img_resource);
		img_resource = NULL;

		// png
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/png");
		img_resource = ea_img_resource_new(EA_IMAGE_FOLDER, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		EA_R_ASSERT(ea_img_resource_hold_data(img_resource, &data) < 0);

		ea_img_resource_free(img_resource);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/png");
		img_resource = ea_img_resource_new(EA_IMAGE_FOLDER, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);
		EA_R_OK(ea_img_resource_set_file_ext(img_resource, "png"));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/png/dog_1.png");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/png/dog_2.png");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/png/dog_3.png");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group == NULL);
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_img_resource_free(img_resource);

		ea_env_close();

	} while (0);

	if (rval < 0) {
		if (img_resource) {
			ea_img_resource_free(img_resource);
		}

		if (golden_tensor) {
			ea_tensor_free(golden_tensor);
		}
	}

	return rval;
}

/**
 * Test set raw file shape.
*/
int p00a_ea_img_resource_05()
{
	int rval = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *golden_tensor = NULL;
	size_t shape[EA_DIM];

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));

		// shape in name
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/shape_in_name");
		img_resource = ea_img_resource_new(EA_RAW_FILE_FOLDER, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/shape_in_name/1x3x54x72_p072_dog_1.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 72;
		golden_tensor = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/shape_in_name/1x3x54x72_p080_dog_1.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 72;
		golden_tensor = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 80);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/shape_in_name/1x3x54x72_p128_dog_1.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 72;
		golden_tensor = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 128);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_img_resource_free(img_resource);

		ea_env_close();

	} while (0);

	if (rval < 0) {
		if (img_resource) {
			ea_img_resource_free(img_resource);
		}

		if (golden_tensor) {
			ea_tensor_free(golden_tensor);
		}
	}

	return rval;
}

/**
 * Test set file info.
*/
int p00a_ea_img_resource_06()
{
	int rval = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *golden_tensor = NULL;
	size_t shape[EA_DIM];
	ea_img_resource_file_info_t file_info;

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));
		EA_R_OK(ea_utils_env_callbacks_register());

		// use empty extension to read all files in name order.
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg");
		img_resource = ea_img_resource_new(EA_IMAGE_FOLDER, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		memset(&file_info, 0, sizeof(ea_img_resource_file_info_t));
		file_info.filename_extension = "";
		EA_R_OK(ea_img_resource_set_file_info(img_resource, &file_info));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg/dog_1.jpg");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg/dog_2.jpg");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg/dog_3.jpg");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg/dog_3.png");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group == NULL);
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_img_resource_free(img_resource);
		img_resource = NULL;

		// use png extension.
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg");
		img_resource = ea_img_resource_new(EA_IMAGE_FOLDER, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		memset(&file_info, 0, sizeof(ea_img_resource_file_info_t));
		file_info.filename_extension = "png";
		EA_R_OK(ea_img_resource_set_file_info(img_resource, &file_info));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "image/jpg/dog_3.png");
		golden_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group == NULL);
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_img_resource_free(img_resource);
		img_resource = NULL;

		ea_env_close();

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));

		// use float32 data format
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/set_shape_dtype");
		img_resource = ea_img_resource_new(EA_RAW_FILE_FOLDER, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		memset(&file_info, 0, sizeof(ea_img_resource_file_info_t));
		file_info.filename_extension = "";
		file_info.raw_file.data_format.sign = 1;
		file_info.raw_file.data_format.datasize = 2;
		file_info.raw_file.data_format.exp_offset = 0;
		file_info.raw_file.data_format.exp_bits = 7;
		file_info.raw_file.shape[EA_N] = 1;
		file_info.raw_file.shape[EA_C] = 3;
		file_info.raw_file.shape[EA_H] = 54;
		file_info.raw_file.shape[EA_W] = 18;
		EA_R_OK(ea_img_resource_set_file_info(img_resource, &file_info));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/set_shape_dtype/p072_dog_1.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 18;
		golden_tensor = ea_tensor_new_from_file(EA_F32, shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/set_shape_dtype/p080_dog_1.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 18;
		golden_tensor = ea_tensor_new_from_file(EA_F32, shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/set_shape_dtype/p128_dog_1.raw_bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 18;
		golden_tensor = ea_tensor_new_from_file(EA_F32, shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group == NULL);
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_img_resource_free(img_resource);

		ea_env_close();

	} while (0);

	if (rval < 0) {
		if (img_resource) {
			ea_img_resource_free(img_resource);
		}

		if (golden_tensor) {
			ea_tensor_free(golden_tensor);
		}
	}

	return rval;
}

/**
 * Read NV12 file folder.
*/
int p00a_ea_img_resource_07()
{
	int rval = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *golden_tensor = NULL;
	size_t shape[EA_DIM];
	ea_img_resource_file_info_t file_info;

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/nv12");
		img_resource = ea_img_resource_new(EA_RAW_FILE_FOLDER_NV12, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		memset(&file_info, 0, sizeof(ea_img_resource_file_info_t));
		file_info.filename_extension = "yuv";
		EA_R_OK(ea_img_resource_set_file_info(img_resource, &file_info));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL && ea_tensor_related(data.tensor_group[0]) != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/nv12/1x1x54x72_p072_dog_1.yuv");
		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 54;
		shape[EA_W] = 72;
		golden_tensor = ea_tensor_new_nv12_from_file(shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL && ea_tensor_related(golden_tensor) != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(ea_tensor_related(data.tensor_group[0])) == ea_tensor_pitch(ea_tensor_related(golden_tensor)));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		EA_R_OK(tensor_data_compare_equal(ea_tensor_related(data.tensor_group[0]), ea_tensor_related(golden_tensor)));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL && ea_tensor_related(data.tensor_group[0]) != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/nv12/1x1x54x72_p080_dog_1.yuv");
		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 54;
		shape[EA_W] = 72;
		golden_tensor = ea_tensor_new_nv12_from_file(shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL && ea_tensor_related(golden_tensor) != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(ea_tensor_related(data.tensor_group[0])) == ea_tensor_pitch(ea_tensor_related(golden_tensor)));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		EA_R_OK(tensor_data_compare_equal(ea_tensor_related(data.tensor_group[0]), ea_tensor_related(golden_tensor)));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
		EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL && ea_tensor_related(data.tensor_group[0]) != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/nv12/1x1x54x72_p128_dog_1.yuv");
		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 54;
		shape[EA_W] = 72;
		golden_tensor = ea_tensor_new_nv12_from_file(shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL && ea_tensor_related(golden_tensor) != NULL);
		EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
		EA_R_ASSERT(ea_tensor_pitch(ea_tensor_related(data.tensor_group[0])) == ea_tensor_pitch(ea_tensor_related(golden_tensor)));
		EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
		EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
		EA_R_OK(tensor_data_compare_equal(ea_tensor_related(data.tensor_group[0]), ea_tensor_related(golden_tensor)));
		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		EA_R_OK(ea_img_resource_drop_data(img_resource, &data));

		ea_img_resource_free(img_resource);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (img_resource) {
			ea_img_resource_free(img_resource);
		}

		if (golden_tensor) {
			ea_tensor_free(golden_tensor);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Hold raw file.
*/
int p00a_ea_img_resource_08()
{
	int rval = 0;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};
	ea_tensor_t *golden_tensor = NULL;
	size_t shape[EA_DIM];
	int i;

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));

		// raw file
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/shape_in_name/1x3x54x72_p072_dog_1.bin");
		img_resource = ea_img_resource_new(EA_RAW_FILE, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/set_shape_dtype/p072_dog_1.bin");
		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = 54;
		shape[EA_W] = 72;
		golden_tensor = ea_tensor_new_from_file(EA_U8, shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL);

		for (i = 0; i < 3; i++) { // can hold the same file repeatedly
			EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
			EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL);
			EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
			EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
			EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
			EA_R_OK(ea_img_resource_drop_data(img_resource, &data));
		}
		EA_R_BREAK();

		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;
		ea_img_resource_free(img_resource);
		img_resource = NULL;

		// raw NV12 file
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/nv12/1x1x54x72_p072_dog_1.yuv");
		img_resource = ea_img_resource_new(EA_RAW_FILE_NV12, (void *)in_path);
		EA_R_ASSERT(img_resource != NULL);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "raw_binary/nv12/1x1x54x72_p072_dog_1.yuv");
		shape[EA_N] = 1;
		shape[EA_C] = 1;
		shape[EA_H] = 54;
		shape[EA_W] = 72;
		golden_tensor = ea_tensor_new_nv12_from_file(shape, in_path);
		EA_R_ASSERT(golden_tensor != NULL && ea_tensor_related(golden_tensor) != NULL);

		for (i = 0; i < 3; i++) { // can hold the same file repeatedly
			EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
			EA_R_ASSERT(data.tensor_group != NULL && data.tensor_group[0] != NULL && ea_tensor_related(data.tensor_group[0]) != NULL);
			EA_R_ASSERT(ea_tensor_pitch(data.tensor_group[0]) == ea_tensor_pitch(golden_tensor));
			EA_R_ASSERT(ea_tensor_pitch(ea_tensor_related(data.tensor_group[0])) == ea_tensor_pitch(ea_tensor_related(golden_tensor)));
			EA_R_ASSERT(ea_tensor_pitch(golden_tensor) >= 72);
			EA_R_OK(tensor_data_compare_equal(data.tensor_group[0], golden_tensor));
			EA_R_OK(tensor_data_compare_equal(ea_tensor_related(data.tensor_group[0]), ea_tensor_related(golden_tensor)));
			EA_R_OK(ea_img_resource_drop_data(img_resource, &data));
		}
		EA_R_BREAK();

		ea_tensor_free(golden_tensor);
		golden_tensor = NULL;

		ea_img_resource_free(img_resource);

		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (img_resource) {
			ea_img_resource_free(img_resource);
		}

		if (golden_tensor) {
			ea_tensor_free(golden_tensor);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * IAV RAW_BUF.
 *
 * TODO: add test precondition p07 in test_api_eazyai_core_all.sh
 * Currently, use the following preconditions manually.
 * 1. CV22 Walnut
 * board # modprobe imx274_mipi vinc_id=0
 * board # test_aaa_service -a &
 * board # test_encode --resource-cfg /usr/share/ambarella/lua_scripts/cv22_vin0_1080p_linear.lua --raw-capture 1
 * 2. CV72 Gaga
 * board # modprobe imx274_mipi vinc_id=8
 * board # test_aaa_service -a &
 * board # test_encode --resource-cfg /usr/share/ambarella/lua_scripts/cv72_vin0_1080p_linear.lua --vout-cfg /usr/share/ambarella/lua_scripts/vout_hdmi.lua --raw-capture 1
*/
int p07a_ea_img_resource_09()
{
	int rval = 0;
	int vin_id;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_IAV));

		if (ea_env_dsp_version() == EA_ENV_DSP_V5) {
			vin_id = 0;
		} else {
			vin_id = 8;
		}

		img_resource = ea_img_resource_new(EA_RAW_BUF, (void *)(unsigned long)vin_id);
		EA_R_ASSERT(img_resource != NULL);

		EA_R_OK(ea_img_resource_hold_data(img_resource, &data));

		// raw buf
		EA_R_ASSERT(ea_tensor_phys(data.tensor_group[0]) > 0);
		EA_R_ASSERT(ea_tensor_data(data.tensor_group[0]) != NULL);
		EA_R_ASSERT(ea_tensor_shape(data.tensor_group[0])[EA_H] == 1080);
		EA_R_ASSERT(ea_tensor_shape(data.tensor_group[0])[EA_W] == 1920);
		EA_R_ASSERT(ea_tensor_data_format(data.tensor_group[0])->datasize == 1);

		// raw ce buf (contrast enhance image)
		EA_R_ASSERT(ea_tensor_phys(data.tensor_group[1]) > 0);
		EA_R_ASSERT(ea_tensor_data(data.tensor_group[1]) != NULL);
		EA_R_ASSERT(ea_tensor_shape(data.tensor_group[1])[EA_H] == 1080);
		EA_R_ASSERT(ea_tensor_shape(data.tensor_group[1])[EA_W] == 480);
		EA_R_ASSERT(ea_tensor_data_format(data.tensor_group[1])->datasize == 1);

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
 * Test all the cases in this module.
*/
int case_ea_img_resource()
{
	int rval = 0;

	do {
		TEST_CASE(p02a_ea_img_resource_01());
		TEST_CASE(p02m_ea_img_resource_02());
		TEST_CASE(p02a_ea_img_resource_03());
		TEST_CASE(p00a_ea_img_resource_04());
		TEST_CASE(p00a_ea_img_resource_05());
		TEST_CASE(p00a_ea_img_resource_06());
		TEST_CASE(p00a_ea_img_resource_07());
		TEST_CASE(p00a_ea_img_resource_08());
		TEST_CASE(p07a_ea_img_resource_09());
	} while (0);

	return rval;
}
