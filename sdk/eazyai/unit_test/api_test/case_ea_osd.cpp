/*******************************************************************************
 * case_ea_osd.c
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

#include <unistd.h>

#include <opencv2/opencv.hpp>

#include <core/eazyai_core.h>

#include "fixture.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

/**
 * One ea_osd objects draws on VOUT through HDMI.
*/
int p03m_ea_osd_vout_01()
{
	int rval = 0;
	ea_env_arch_t arch;
	const ea_env_properties_t *env_prop = NULL;
	ea_osd_t *osd = NULL;
	int fb_id = -1;
	const ea_osd_properties_t *osd_prop = NULL;
	int local_area_id = 0;
	const ea_osd_area_buffer_t *osd_area = NULL;
	int i, k;
	uint8_t *pattern_buf = NULL;
	int h, pattern_index;
	int success_flag = 0;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_VOUT));

		env_prop = ea_env_properties();
		EA_R_ASSERT(env_prop != NULL);
		EA_R_ASSERT(env_prop->vout.frame_buffer_color_table_size == 256);

		arch = ea_env_arch();
		switch (arch) {
		case EA_ENV_ARCH_CV22:
			printf("ARCH CV22\n");
			fb_id = 1;
			break;
		case EA_ENV_ARCH_CV2:
			printf("ARCH CV2\n");
			fb_id = 1;
			break;
		case EA_ENV_ARCH_CV25:
			printf("ARCH CV25\n");
			fb_id = 1;
			break;
		case EA_ENV_ARCH_CV28:
			printf("ARCH CV28\n");
			fb_id = 0;
			break;
		case EA_ENV_ARCH_CV5:
			printf("ARCH CV5\n");
			fb_id = 2;
			break;
		case EA_ENV_ARCH_CV52:
			printf("ARCH CV52\n");
			fb_id = 2;
			break;
		case EA_ENV_ARCH_CV72:
			printf("ARCH CV72\n");
			fb_id = 2;
			break;
		case EA_ENV_ARCH_CV75:
			printf("ARCH CV75\n");
			fb_id = 0;
			break;
		default :
			printf("ARCH not test\n");
			break;
		}

		EA_R_ASSERT(arch != EA_ENV_ARCH_INVALID);
		if (fb_id == -1) { // this platform doesn't support frame buffer, pass this case
			success_flag = 1;
			rval = -1;
			break;
		}

		osd = ea_osd_new(EA_OSD_VOUT, fb_id, NULL);
		EA_R_ASSERT(osd != NULL);

		osd_prop = ea_osd_properties(osd);
		EA_R_ASSERT(osd_prop != NULL);
		EA_R_ASSERT(osd_prop->type == EA_OSD_VOUT);

		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, local_area_id));

		pattern_buf = (uint8_t *) malloc(osd_prop->resolution_width * env_prop->vout.frame_buffer_color_table_size * 32);
		EA_R_ASSERT(pattern_buf != NULL);
		for (i = 0; i < env_prop->vout.frame_buffer_color_table_size; i++) {
			memset(pattern_buf + 32 * i * osd_prop->resolution_width, i, 32 * osd_prop->resolution_width);
		}

		EA_R_OK(manual_confirm("Ready to check display on VOUT screen?"));
		printf("Displaying on VOUT screen for 30 seconds ...\n");
		printf("Please view the moving of the color pattern.\n");
		for (k = 0; k < 3; k++) {
			for (i = 0; i < env_prop->vout.frame_buffer_color_table_size; i++) {
				osd_area = ea_osd_area_current_buffer(osd, local_area_id, NULL);
				EA_R_ASSERT(osd_area != NULL);
				EA_R_ASSERT(osd_area->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);
				EA_R_ASSERT((int)osd_area->width == osd_prop->resolution_width);
				EA_R_ASSERT((int)osd_area->height == osd_prop->resolution_height);

				// cv::Mat area_mat = cv::Mat(osd_area->height, osd_area->width, CV_8UC1, osd_area->buf, osd_area->pitch);
				pattern_index = i * 32;
				for (h = 0; h < (int)osd_area->height; h++) {
					memcpy(osd_area->buf + h * osd_area->pitch,
						pattern_buf + pattern_index * osd_prop->resolution_width,
						osd_prop->resolution_width);
					pattern_index++;
					if (pattern_index == env_prop->vout.frame_buffer_color_table_size * 32) {
						pattern_index = 0;
					}
				}

				EA_R_OK(ea_osd_refresh(osd, NULL));
				usleep(33 * 1000);
			}
			EA_R_BREAK();
		}
		EA_R_BREAK();

		EA_R_OK(manual_confirm("Is the color pattern on the screen moving smoothly without glitch?"));

		free(pattern_buf);
		ea_osd_free(osd);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (pattern_buf) {
			free(pattern_buf);
		}

		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	if (success_flag) {
		rval = 0;
	}

	return rval;
}

/**
 * One ea_osd object draws on stream.
*/
int p02m_ea_osd_stream_02()
{
	int rval = 0;
	int stream_id = 0;
	const ea_env_properties_t *env_prop = NULL;
	ea_osd_t *osd = NULL;
	const ea_osd_properties_t *osd_prop = NULL;
	int local_area_id = 0;
	const ea_osd_area_buffer_t *osd_area = NULL;
	int i, k;
	uint8_t *pattern_buf = NULL;
	int h, pattern_index;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));

		env_prop = ea_env_properties();
		EA_R_ASSERT(env_prop != NULL);
		EA_R_ASSERT(env_prop->stream.overlay_area_color_table_size == 256);

		osd = ea_osd_new(EA_OSD_STREAM, stream_id, NULL);
		EA_R_ASSERT(osd != NULL);

		osd_prop = ea_osd_properties(osd);
		EA_R_ASSERT(osd_prop != NULL);
		EA_R_ASSERT(osd_prop->type == EA_OSD_STREAM);

		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, local_area_id));

		pattern_buf = (uint8_t *) malloc(osd_prop->resolution_width * env_prop->stream.overlay_area_color_table_size * 32);
		EA_R_ASSERT(pattern_buf != NULL);
		for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i++) {
			memset(pattern_buf + 32 * i * osd_prop->resolution_width, i, 32 * osd_prop->resolution_width);
		}

		EA_R_OK(manual_confirm("Ready to check display on rtsp://10.0.0.2/stream1?"));
		printf("Displaying for 30 seconds ...\n");
		printf("Please view the moving of the color pattern.\n");
		for (k = 0; k < 3; k++) {
			for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i++) {
				osd_area = ea_osd_area_current_buffer(osd, local_area_id, NULL);
				EA_R_ASSERT(osd_area != NULL);
				EA_R_ASSERT(osd_area->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);
				EA_R_ASSERT((int)osd_area->width == osd_prop->resolution_width);
				EA_R_ASSERT((int)osd_area->height == osd_prop->resolution_height);

				// cv::Mat area_mat = cv::Mat(osd_area->height, osd_area->width, CV_8UC1, osd_area->buf, osd_area->pitch);
				pattern_index = i * 32;
				for (h = 0; h < (int)osd_area->height; h++) {
					memcpy(osd_area->buf + h * osd_area->pitch,
						pattern_buf + pattern_index * osd_prop->resolution_width,
						osd_prop->resolution_width);
					pattern_index++;
					if (pattern_index == env_prop->stream.overlay_area_color_table_size * 32) {
						pattern_index = 0;
					}
				}

				EA_R_OK(ea_osd_refresh(osd, NULL));
				usleep(33 * 1000);
			}
			EA_R_BREAK();
		}
		EA_R_BREAK();

		EA_R_OK(manual_confirm("Is the color pattern on the stream A moving smoothly without glitch?"));

		free(pattern_buf);
		ea_osd_free(osd);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (pattern_buf) {
			free(pattern_buf);
		}

		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * One ea_osd object draws on stream with frame sync.
*/
int p05m_ea_osd_stream_03()
{
	int rval = 0;
	int stream_id = 0;
	const ea_env_properties_t *env_prop = NULL;
	ea_osd_t *osd = NULL;
	const ea_osd_properties_t *osd_prop = NULL;
	int local_area_id = 0;
	const ea_osd_area_buffer_t *osd_area = NULL;
	int i, k;
	uint8_t *pattern_buf = NULL;
	int h, pattern_index;
	int canvas_id = 1;
	ea_img_resource_t *img_resource = NULL;
	ea_img_resource_data_t data = {};
	ea_osd_refresh_stream_params_t refresh_params = {0};

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_IAV | EA_ENV_ENABLE_OSD_STREAM));

		env_prop = ea_env_properties();
		EA_R_ASSERT(env_prop != NULL);
		EA_R_ASSERT(env_prop->stream.overlay_area_color_table_size == 256);

		osd = ea_osd_new(EA_OSD_STREAM, stream_id, NULL);
		EA_R_ASSERT(osd != NULL);

		osd_prop = ea_osd_properties(osd);
		EA_R_ASSERT(osd_prop != NULL);
		EA_R_ASSERT(osd_prop->type == EA_OSD_STREAM);

		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, local_area_id));

		pattern_buf = (uint8_t *) malloc(osd_prop->resolution_width * env_prop->stream.overlay_area_color_table_size * 32);
		EA_R_ASSERT(pattern_buf != NULL);
		for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i++) {
			memset(pattern_buf + 32 * i * osd_prop->resolution_width, i, 32 * osd_prop->resolution_width);
		}

		EA_R_OK(manual_confirm("Ready to check display on rtsp://10.0.0.2/stream1?"));
		printf("Displaying for 30 seconds ...\n");
		printf("Please view the moving of the color pattern.\n");

		img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)canvas_id);
		EA_R_ASSERT(img_resource != NULL);

		for (k = 0; k < 3; k++) {
			for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i++) {
				EA_R_OK(ea_img_resource_hold_data(img_resource, &data));
				osd_area = ea_osd_area_current_buffer(osd, local_area_id, NULL);
				EA_R_ASSERT(osd_area != NULL);
				EA_R_ASSERT(osd_area->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);
				EA_R_ASSERT((int)osd_area->width == osd_prop->resolution_width);
				EA_R_ASSERT((int)osd_area->height == osd_prop->resolution_height);

				// cv::Mat area_mat = cv::Mat(osd_area->height, osd_area->width, CV_8UC1, osd_area->buf, osd_area->pitch);
				pattern_index = i * 32;
				for (h = 0; h < (int)osd_area->height; h++) {
					memcpy(osd_area->buf + h * osd_area->pitch,
						pattern_buf + pattern_index * osd_prop->resolution_width,
						osd_prop->resolution_width);
					pattern_index++;
					if (pattern_index == env_prop->stream.overlay_area_color_table_size * 32) {
						pattern_index = 0;
					}
				}

				refresh_params.dsp_pts = data.dsp_pts;
				EA_R_OK(ea_osd_refresh(osd, &refresh_params));
				EA_R_OK(ea_img_resource_drop_data(img_resource, &data));
				usleep(33 * 1000);
			}
			EA_R_BREAK();
		}
		EA_R_BREAK();

		EA_R_OK(manual_confirm("Is the color pattern on the stream A moving smoothly without glitch?"));

		free(pattern_buf);
		ea_osd_free(osd);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (pattern_buf) {
			free(pattern_buf);
		}

		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * One ea_osd object draws on stream A, another ea_osd object draws on stream B.
*/
int p06m_ea_osd_stream_04()
{
	int rval = 0;
	ea_osd_t *osd_a = NULL;
	ea_osd_t *osd_b = NULL;
	int local_area_id = 0;
	const ea_osd_area_buffer_t *osd_a_area = NULL;
	const ea_osd_area_buffer_t *osd_b_area = NULL;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));

		osd_a = ea_osd_new(EA_OSD_STREAM, 0, NULL);
		EA_R_ASSERT(osd_a != NULL);
		osd_b = ea_osd_new(EA_OSD_STREAM, 1, NULL);
		EA_R_ASSERT(osd_b != NULL);

		EA_R_OK(ea_osd_area_set_default_16_color_table(osd_a, local_area_id));
		EA_R_OK(ea_osd_area_set_default_16_color_table(osd_b, local_area_id));

		osd_a_area = ea_osd_area_current_buffer(osd_a, local_area_id, NULL);
		osd_b_area = ea_osd_area_current_buffer(osd_b, local_area_id, NULL);
		EA_R_ASSERT(osd_a_area->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);
		memset(osd_a_area->buf, EA_OSD_16_COLORS_WHITE * 16 + 15, osd_a_area->height * osd_a_area->pitch);
		EA_R_ASSERT(osd_b_area->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);
		memset(osd_b_area->buf, EA_OSD_16_COLORS_GREEN * 16 + 15, osd_b_area->height * osd_b_area->pitch);

		EA_R_OK(ea_osd_refresh(osd_a, NULL));
		EA_R_OK(ea_osd_refresh(osd_b, NULL));

		EA_R_OK(manual_confirm("Stream A turns white and stream B turns green?"));

		ea_osd_free(osd_a);
		ea_osd_free(osd_b);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (osd_a) {
			ea_osd_free(osd_a);
		}

		if (osd_b) {
			ea_osd_free(osd_b);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Config overlay circular buffer size.
*/
int p06m_ea_osd_stream_05()
{
	int rval = 0;
	int stream_id = 0;
	const ea_env_properties_t *env_prop = NULL;
	ea_osd_t *osd = NULL;
	const ea_osd_properties_t *osd_prop = NULL;
	ea_osd_stream_params_t stream_params = {};
	int buffer_circle_size[1];
	int local_area_id = 0;
	const ea_osd_area_buffer_t *osd_area = NULL;
	int i, k;
	uint8_t *pattern_buf = NULL;
	int h, pattern_index;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));

		env_prop = ea_env_properties();
		EA_R_ASSERT(env_prop != NULL);
		EA_R_ASSERT(env_prop->stream.overlay_area_color_table_size == 256);

		memset(&stream_params, 0, sizeof(ea_osd_stream_params_t));
		buffer_circle_size[0] = 2;
		stream_params.overlay_buffer_circle_size = buffer_circle_size;
		osd = ea_osd_new(EA_OSD_STREAM, stream_id, &stream_params);
		EA_R_ASSERT(osd != NULL);

		osd_prop = ea_osd_properties(osd);
		EA_R_ASSERT(osd_prop != NULL);
		EA_R_ASSERT(osd_prop->type == EA_OSD_STREAM);

		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, local_area_id));

		pattern_buf = (uint8_t *) malloc(osd_prop->resolution_width * env_prop->stream.overlay_area_color_table_size * 32);
		EA_R_ASSERT(pattern_buf != NULL);
		for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i++) {
			memset(pattern_buf + 32 * i * osd_prop->resolution_width, i / 16 * 16 + 15, 32 * osd_prop->resolution_width);
		}

		EA_R_OK(manual_confirm("Ready to check display on rtsp://10.0.0.2/stream1?"));
		printf("Displaying for 30 seconds ...\n");
		printf("Please view the moving of the color pattern.\n");
		for (k = 0; k < 3; k++) {
			for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i++) {
				osd_area = ea_osd_area_current_buffer(osd, local_area_id, NULL);
				EA_R_ASSERT(osd_area != NULL);
				EA_R_ASSERT(osd_area->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);
				EA_R_ASSERT((int)osd_area->width == osd_prop->resolution_width);
				EA_R_ASSERT((int)osd_area->height == osd_prop->resolution_height);

				// cv::Mat area_mat = cv::Mat(osd_area->height, osd_area->width, CV_8UC1, osd_area->buf, osd_area->pitch);
				pattern_index = i * 32;
				for (h = 0; h < (int)osd_area->height; h++) {
					memcpy(osd_area->buf + h * osd_area->pitch,
						pattern_buf + pattern_index * osd_prop->resolution_width,
						osd_prop->resolution_width);
					pattern_index++;
					if (pattern_index == env_prop->stream.overlay_area_color_table_size * 32) {
						pattern_index = 0;
					}
				}

				EA_R_OK(ea_osd_refresh(osd, NULL));
				usleep(28 * 1000); // use less value to make test easier, because 33 * 1000 can't get the expected occasional glitch most of the time.
			}
			EA_R_BREAK();
		}
		EA_R_BREAK();

		EA_R_OK(manual_confirm("Is the color pattern on the stream A moving smoothly WITH occasional glitch?"
			" (It's OK if there is no occasional glitch sometimes. But at least one board should have the occasional glitch once.)"));

		printf("Displaying on rtsp://10.0.0.2/stream1 for 30 seconds ...\n");
		printf("Please view the moving of the color pattern.\n");
		for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i++) {
			osd_area = ea_osd_area_current_buffer(osd, local_area_id, NULL);
			EA_R_ASSERT(osd_area != NULL);
			EA_R_ASSERT(osd_area->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);
			EA_R_ASSERT((int)osd_area->width == osd_prop->resolution_width);
			EA_R_ASSERT((int)osd_area->height == osd_prop->resolution_height);

			// cv::Mat area_mat = cv::Mat(osd_area->height, osd_area->width, CV_8UC1, osd_area->buf, osd_area->pitch);
			pattern_index = i * 32;
			for (h = 0; h < (int)osd_area->height; h++) {
				memcpy(osd_area->buf + h * osd_area->pitch,
					pattern_buf + pattern_index * osd_prop->resolution_width,
					osd_prop->resolution_width);
				pattern_index++;
				if (pattern_index == env_prop->stream.overlay_area_color_table_size * 32) {
					pattern_index = 0;
				}
			}

			EA_R_OK(ea_osd_refresh(osd, NULL));
			usleep(33 * 1000 * 3);
		}
		EA_R_BREAK();

		EA_R_OK(manual_confirm("Is the color pattern on the stream A moving smoothly without glitch?"));

		free(pattern_buf);
		ea_osd_free(osd);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (pattern_buf) {
			free(pattern_buf);
		}

		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Draw on 3 overlay areas with different circular buffer sizes.
*/
int p06m_ea_osd_stream_06()
{
#define TEST_PATTERN_WIDTH	600
	int rval = 0;
	int stream_id = 0;
	ea_osd_t *osd = NULL;
	ea_osd_stream_params_t stream_params = {};
	const ea_env_properties_t *env_prop = NULL;
	int buffer_circle_size[3];
	ea_osd_roi_t roi_group[3];
	const ea_osd_area_buffer_t *osd_area = NULL;
	uint8_t *pattern_buf = NULL;
	int i, k, h, pattern_index;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));

		env_prop = ea_env_properties();

		memset(&stream_params, 0, sizeof(ea_osd_stream_params_t));
		buffer_circle_size[0] = 1;
		buffer_circle_size[1] = 2;
		buffer_circle_size[2] = 5;
		roi_group[0].x = 0;
		roi_group[0].y = 0;
		roi_group[0].w = TEST_PATTERN_WIDTH;
		roi_group[0].h = 1080;
		roi_group[1].x = 660;
		roi_group[1].y = 0;
		roi_group[1].w = TEST_PATTERN_WIDTH;
		roi_group[1].h = 1080;
		roi_group[2].x = 1320;
		roi_group[2].y = 0;
		roi_group[2].w = TEST_PATTERN_WIDTH;
		roi_group[2].h = 1080;
		stream_params.overlay_start_area = 0;
		stream_params.overlay_area_num = 3;
		stream_params.overlay_area_roi_group = roi_group;
		stream_params.overlay_buffer_circle_size = buffer_circle_size;
		osd = ea_osd_new(EA_OSD_STREAM, stream_id, &stream_params);
		EA_R_ASSERT(osd != NULL);

		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, 0));
		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, 1));
		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, 2));

		pattern_buf = (uint8_t *) malloc(TEST_PATTERN_WIDTH * env_prop->stream.overlay_area_color_table_size * 32);
		EA_R_ASSERT(pattern_buf != NULL);
		for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i++) {
			memset(pattern_buf + 32 * i * TEST_PATTERN_WIDTH, i / 16 * 16 + 15, 32 * TEST_PATTERN_WIDTH);
		}

		EA_R_OK(manual_confirm("Ready to check display on rtsp://10.0.0.2/stream1?"));

		osd_area = ea_osd_area_current_buffer(osd, 0, NULL);
		EA_R_ASSERT(osd_area != NULL);
		memset(osd_area->buf, EA_OSD_16_COLORS_RED * 16 + 15, osd_area->height * osd_area->pitch);

		printf("Displaying for 30 seconds ...\n");
		printf("Please view the colors in the 3 boxes.\n");
		for (k = 0; k < 3; k++) {
			for (i = 0; i < env_prop->stream.overlay_area_color_table_size; i ++) {
				osd_area = ea_osd_area_current_buffer(osd, 1, NULL);
				EA_R_ASSERT(osd_area != NULL);
				pattern_index = i * 32;
				for (h = 0; h < (int)osd_area->height; h++) {
					memcpy(osd_area->buf + h * osd_area->pitch,
						pattern_buf + pattern_index * TEST_PATTERN_WIDTH,
						TEST_PATTERN_WIDTH);
					pattern_index++;
					if (pattern_index == env_prop->stream.overlay_area_color_table_size * 32) {
						pattern_index = 0;
					}
				}

				osd_area = ea_osd_area_current_buffer(osd, 2, NULL);
				EA_R_ASSERT(osd_area != NULL);
				pattern_index = i * 32;
				for (h = 0; h < (int)osd_area->height; h++) {
					memcpy(osd_area->buf + h * osd_area->pitch,
						pattern_buf + pattern_index * TEST_PATTERN_WIDTH,
						TEST_PATTERN_WIDTH);
					pattern_index++;
					if (pattern_index == env_prop->stream.overlay_area_color_table_size * 32) {
						pattern_index = 0;
					}
				}

				EA_R_OK(ea_osd_refresh(osd, NULL));
				usleep(28 * 1000); // use less value to make test easier, because 33 * 1000 can't get the expected occasional glitch most of the time.
			}
			EA_R_BREAK();
		}
		EA_R_BREAK();

		EA_R_OK(manual_confirm("Is the left box keeping red, the middle box changing color WITH occasional glitch, "
			"and the right box changing color without glitch?"
			" (It's OK if there is no occasional glitch sometimes. But at least one board should have the occasional glitch once.)"));

		free(pattern_buf);
		ea_osd_free(osd);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (pattern_buf) {
			free(pattern_buf);
		}

		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Check blur not enabled.
*/
int p02a_ea_osd_stream_blur_not_enabled_07()
{
	int rval = 0;
	ea_osd_t *osd = NULL;
	ea_osd_stream_params_t stream_params = {};

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));

		stream_params.blur_start_area = 0;
		stream_params.blur_box_area_num = 1;
		osd = ea_osd_new(EA_OSD_STREAM, 0, &stream_params);
		EA_R_ASSERT(osd == NULL);

		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Draw boxes with DSP blur.
*/
int p06m_ea_osd_stream_blur_boxes_08()
{
	int rval = 0;
	const ea_env_properties_t *env_prop = NULL;
	ea_osd_t *osd = NULL;
	ea_osd_stream_params_t stream_params = {};
	const ea_osd_properties_t *osd_prop = NULL;
	ea_osd_roi_t roi = {};
	int start_pos, i;
	ea_osd_dsp_blur_area_param_t blur_params = {};
	ea_stream_info_t stream_info;
	int stream_id = 0;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));

		env_prop = ea_env_properties();

		stream_params.blur_start_area = 0;
		memset(&stream_info, 0, sizeof(ea_stream_info_t));
		EA_R_OK(ea_env_stream_info(stream_id, &stream_info));
		stream_params.blur_box_area_num = stream_info.canvas_max_blur_area_num;
		osd = ea_osd_new(EA_OSD_STREAM, stream_id, &stream_params);
		EA_R_ASSERT(osd != NULL);

		osd_prop = ea_osd_properties(osd);

		start_pos = 0;
		for (i = 0; i < stream_params.blur_box_area_num; i++) {
			roi.x = (start_pos + i * 250) % (osd_prop->resolution_width - 200);
			roi.y = ((start_pos + i * 250) / (osd_prop->resolution_width - 200) * 250) % (osd_prop->resolution_height - 200);
			roi.w = 200;
			roi.h = 200;
			EA_R_OK(ea_osd_set_dsp_blur_box(osd, i, &roi));
		}
		EA_R_BREAK();

		EA_R_OK(ea_osd_refresh(osd, NULL));
		EA_R_OK(manual_confirm("Are there %d blur boxes on rtsp://10.0.0.2/stream1?", stream_params.blur_box_area_num));

		start_pos = 0;
		for (i = 0; i < stream_params.blur_box_area_num; i++) {
			roi.x = (start_pos + i * 250) % (osd_prop->resolution_width - 200);
			roi.y = ((start_pos + i * 250) / (osd_prop->resolution_width - 200) * 250) % (osd_prop->resolution_height - 200);
			roi.w = 200;
			roi.h = 200;
			blur_params.is_blocky = 1;
			blur_params.strength = env_prop->stream.dsp_blur_min_strength;
			EA_R_OK(ea_osd_set_dsp_blur_area_param(osd, i, &blur_params));
			EA_R_OK(ea_osd_set_dsp_blur_box(osd, i, &roi));
		}
		EA_R_BREAK();

		EA_R_OK(ea_osd_refresh(osd, NULL));
		EA_R_OK(manual_confirm("Has their blurring become blocky?"));

		start_pos = 0;
		for (i = 0; i < stream_params.blur_box_area_num; i++) {
			roi.x = (start_pos + i * 250) % (osd_prop->resolution_width - 200);
			roi.y = ((start_pos + i * 250) / (osd_prop->resolution_width - 200) * 250) % (osd_prop->resolution_height - 200);
			roi.w = 200;
			roi.h = 200;
			blur_params.is_blocky = 1;
			blur_params.strength = env_prop->stream.dsp_blur_max_strength;
			EA_R_OK(ea_osd_set_dsp_blur_area_param(osd, i, &blur_params));
			EA_R_OK(ea_osd_set_dsp_blur_box(osd, i, &roi));
		}
		EA_R_BREAK();

		EA_R_OK(ea_osd_refresh(osd, NULL));
		EA_R_OK(manual_confirm("Has their blurring become more blocky?"));

		printf("Displaying for 30 seconds ...\n");
		printf("Please view the moving of the blurring boxes.\n");
		for (start_pos = 0; start_pos < 900; start_pos++) {
			for (i = 0; i < stream_params.blur_box_area_num; i++) {
				roi.x = (start_pos + i * 250) % (osd_prop->resolution_width - 200);
				roi.y = ((start_pos + i * 250) / (osd_prop->resolution_width - 200) * 250) % (osd_prop->resolution_height - 200);
				roi.w = 200;
				roi.h = 200;
				blur_params.is_blocky = 1;
				blur_params.strength = env_prop->stream.dsp_blur_max_strength;
				EA_R_OK(ea_osd_set_dsp_blur_area_param(osd, i, &blur_params));
				EA_R_OK(ea_osd_set_dsp_blur_box(osd, i, &roi));
			}
			EA_R_BREAK();

			EA_R_OK(ea_osd_refresh(osd, NULL));
			usleep(33 * 1000);
		}
		EA_R_BREAK();

		EA_R_OK(manual_confirm("Are the blurring boxes moving without glitch?"));

		ea_osd_free(osd);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Draw areas with dynamic ROI.
*/
int p02m_ea_osd_stream_dynamic_roi_09()
{

	int rval = 0;
	const ea_env_properties_t *env_prop = NULL;
	ea_osd_t *osd = NULL;
	ea_osd_stream_params_t stream_params = {};
	const ea_osd_properties_t *osd_prop = NULL;
	const ea_osd_area_buffer_t *osd_area = NULL;
	ea_osd_roi_t roi = {};
	int start_pos, i;

	do {
		// use dynamic ROI in OSD with static ROI
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));
		env_prop = ea_env_properties();
		osd = ea_osd_new(EA_OSD_STREAM, 0, &stream_params);
		EA_R_ASSERT(osd != NULL);
		osd_area = ea_osd_area_current_buffer(osd, 0, &roi);
		EA_R_ASSERT(osd_area == NULL);
		ea_osd_free(osd);
		osd = NULL;
		ea_env_close();

		// overlay buffer size is not enough for CLUT
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));
		env_prop = ea_env_properties();
		stream_params.overlay_start_area = 0;
		stream_params.overlay_area_num = env_prop->stream.overlay_max_area_num;
		stream_params.overlay_buffer_size = 0x01;
		osd = ea_osd_new(EA_OSD_STREAM, 0, &stream_params);
		EA_R_ASSERT(osd == NULL);
		ea_env_close();

		// overlay buffer size is not enough for the dynamic ROI
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));
		env_prop = ea_env_properties();
		stream_params.overlay_start_area = 0;
		stream_params.overlay_area_num = env_prop->stream.overlay_max_area_num;
		stream_params.overlay_buffer_size = 1024 * env_prop->stream.overlay_max_area_num;
		osd = ea_osd_new(EA_OSD_STREAM, 0, &stream_params);
		EA_R_ASSERT(osd != NULL);
		roi.x = 0;
		roi.y = 0;
		roi.w = 100;
		roi.h = 100;
		osd_area = ea_osd_area_current_buffer(osd, 0, &roi);
		EA_R_ASSERT(osd_area == NULL);
		ea_osd_free(osd);
		osd = NULL;
		ea_env_close();

		// draw areas with dynamic ROI
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));
		env_prop = ea_env_properties();

		stream_params.overlay_start_area = 0;
		stream_params.overlay_area_num = env_prop->stream.overlay_max_area_num;
		stream_params.overlay_buffer_size = ea_env_overlay_buffer_size();
		osd = ea_osd_new(EA_OSD_STREAM, 0, &stream_params);
		EA_R_ASSERT(osd != NULL);

		for (i = 0; i < env_prop->stream.overlay_max_area_num; i++) {
			EA_R_OK(ea_osd_area_set_default_16_color_table(osd, i));
		}

		osd_prop = ea_osd_properties(osd);
		start_pos = 0;
		for (i = 0; i < env_prop->stream.overlay_max_area_num / 2; i++) {
			roi.x = (start_pos + i * 250) % (osd_prop->resolution_width - 200);
			roi.y = ((start_pos + i * 250) / (osd_prop->resolution_width - 200) * 250) % (osd_prop->resolution_height - 200);
			roi.w = 200;
			roi.h = 200;
			osd_area = ea_osd_area_current_buffer(osd, i, &roi);
			EA_R_ASSERT(osd_area != NULL);
			memset(osd_area->buf, EA_OSD_16_COLORS_RED * 16 + 15, osd_area->height * osd_area->pitch);
		}
		EA_R_BREAK();

		usleep(50 * 1000); // to avoid #iav_error# ioctl_cmd_audit_inc_and_check(208)
		EA_R_OK(ea_osd_refresh(osd, NULL));
		EA_R_OK(manual_confirm("Are there only %d red boxes on rtsp://10.0.0.2/stream1?", env_prop->stream.overlay_max_area_num / 2));

		start_pos = 0;
		for (i = env_prop->stream.overlay_max_area_num / 2; i < env_prop->stream.overlay_max_area_num; i++) {
			roi.x = (start_pos + i * 250) % (osd_prop->resolution_width - 200);
			roi.y = ((start_pos + i * 250) / (osd_prop->resolution_width - 200) * 250) % (osd_prop->resolution_height - 200);
			roi.w = 200;
			roi.h = 200;
			osd_area = ea_osd_area_current_buffer(osd, i, &roi);
			EA_R_ASSERT(osd_area != NULL);
			memset(osd_area->buf, EA_OSD_16_COLORS_GREEN * 16 + 15, osd_area->height * osd_area->pitch);
		}
		EA_R_BREAK();

		EA_R_OK(ea_osd_refresh(osd, NULL));
		EA_R_OK(manual_confirm("Are there only %d green boxes on rtsp://10.0.0.2/stream1?",
			env_prop->stream.overlay_max_area_num - env_prop->stream.overlay_max_area_num / 2));

		printf("Displaying for 30 seconds ...\n");
		printf("Please view the moving of the blue boxes.\n");
		for (start_pos = 0; start_pos < 900; start_pos++) {
			for (i = 0; i < env_prop->stream.overlay_max_area_num; i++) {
				roi.x = (start_pos + i * 250) % (osd_prop->resolution_width - 200);
				roi.y = ((start_pos + i * 250) / (osd_prop->resolution_width - 200) * 250) % (osd_prop->resolution_height - 200);
				roi.w = 200;
				roi.h = 200;
				osd_area = ea_osd_area_current_buffer(osd, i, &roi);
				EA_R_ASSERT(osd_area != NULL);
				memset(osd_area->buf, EA_OSD_16_COLORS_BLUE * 16 + 15, osd_area->height * osd_area->pitch);
			}
			EA_R_BREAK();

			EA_R_OK(ea_osd_refresh(osd, NULL));
			usleep(33 * 1000);
		}
		EA_R_BREAK();

		EA_R_OK(manual_confirm("Are the blue boxes moving without glitch?"));

		ea_osd_free(osd);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Test multi full screens.
*/
int p02a_ea_osd_stream_multi_full_screen_10()
{
	int rval = 0;
	int stream_id = 0;
	ea_osd_t *osd = NULL;
	ea_osd_stream_params_t stream_params = {};
	ea_osd_roi_t roi_group[3];
	int buffer_circle_size[3];
	const ea_osd_properties_t *osd_prop = NULL;
	const ea_osd_area_buffer_t *osd_area = NULL;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));

		memset(&stream_params, 0, sizeof(ea_osd_stream_params_t));
		memset(roi_group, 0, sizeof(roi_group));
		buffer_circle_size[0] = 1;
		buffer_circle_size[1] = 1;
		buffer_circle_size[2] = 2;
		stream_params.overlay_start_area = 0;
		stream_params.overlay_area_num = 3;
		stream_params.overlay_area_roi_group = roi_group;
		stream_params.overlay_buffer_circle_size = buffer_circle_size;
		osd = ea_osd_new(EA_OSD_STREAM, stream_id, &stream_params);
		EA_R_ASSERT(osd != NULL);

		osd_prop = ea_osd_properties(osd);

		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, 0));
		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, 1));
		EA_R_OK(ea_osd_area_set_default_16_color_table(osd, 2));

		osd_area = ea_osd_area_current_buffer(osd, 0, NULL);
		EA_R_ASSERT((int)osd_area->width == osd_prop->resolution_width);
		EA_R_ASSERT((int)osd_area->height == osd_prop->resolution_height);
		EA_R_ASSERT(osd_area->buf != NULL);
		osd_area = ea_osd_area_current_buffer(osd, 1, NULL);
		EA_R_ASSERT((int)osd_area->width == osd_prop->resolution_width);
		EA_R_ASSERT((int)osd_area->height == osd_prop->resolution_height);
		EA_R_ASSERT(osd_area->buf != NULL);
		osd_area = ea_osd_area_current_buffer(osd, 2, NULL);
		EA_R_ASSERT((int)osd_area->width == osd_prop->resolution_width);
		EA_R_ASSERT((int)osd_area->height == osd_prop->resolution_height);
		EA_R_ASSERT(osd_area->buf != NULL);

		ea_osd_free(osd);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (osd) {
			ea_osd_free(osd);
		}

		ea_env_close();
	}

	return rval;
}

/**
 * Test all the cases in this module.
*/
int case_ea_osd()
{
	int rval = 0;

	do {
		TEST_CASE(p03m_ea_osd_vout_01());
		TEST_CASE(p02m_ea_osd_stream_02());
		TEST_CASE(p05m_ea_osd_stream_03());
		TEST_CASE(p06m_ea_osd_stream_04());
		TEST_CASE(p06m_ea_osd_stream_05());
		TEST_CASE(p06m_ea_osd_stream_06());
		TEST_CASE(p02a_ea_osd_stream_blur_not_enabled_07());
		TEST_CASE(p06m_ea_osd_stream_blur_boxes_08());
		TEST_CASE(p02m_ea_osd_stream_dynamic_roi_09());
		TEST_CASE(p02a_ea_osd_stream_multi_full_screen_10());
	} while (0);

	return rval;
}
