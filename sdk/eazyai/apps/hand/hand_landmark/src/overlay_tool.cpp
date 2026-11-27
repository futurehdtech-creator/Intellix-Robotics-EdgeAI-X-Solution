/*******************************************************************************
 * overlay_tool.cpp
 *
 * History:
 *    2021/03/22  - [Junshuai ZHU] created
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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <pthread.h>
#include <semaphore.h>
#include <eazyai.h>
#include <math.h>
#include <opencv2/opencv.hpp>
#include "vproc.h"
#include "hand_landmark.hpp"
#include "palm_detection.hpp"
#include "overlay_tool.hpp"

#define MAX_COLOR_NUM			(256)
#define USED_COLOR_NUM			(256)

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

const int hand_landmark_edge_list[HAND_LANDMARK_EDGE_NUM][HAND_LANDMARK_EDGE_POINT_NUM] = {
	{WRIST, THUMB_CMC},
	{THUMB_CMC, THUMB_MCP},
	{THUMB_MCP, THUMB_IP},
	{THUMB_IP, THUMB_TIP},
	{WRIST, INDEX_FINGER_MCP},
	{INDEX_FINGER_MCP, INDEX_FINGER_PIP},
	{INDEX_FINGER_PIP, INDEX_FINGER_DIP},
	{INDEX_FINGER_DIP, INDEX_FINGER_TIP},
	{INDEX_FINGER_MCP, MIDDLE_FINGER_MCP},
	{MIDDLE_FINGER_MCP, MIDDLE_FINGER_PIP},
	{MIDDLE_FINGER_PIP, MIDDLE_FINGER_DIP},
	{MIDDLE_FINGER_DIP, MIDDLE_FINGER_TIP},
	{MIDDLE_FINGER_MCP, RING_FINGER_MCP},
	{RING_FINGER_MCP, RING_FINGER_PIP},
	{RING_FINGER_PIP, RING_FINGER_DIP},
	{RING_FINGER_DIP, RING_FINGER_TIP},
	{WRIST, PINKY_MCP},
	{PINKY_MCP, RING_FINGER_MCP},
	{PINKY_MCP, PINKY_PIP},
	{PINKY_PIP, PINKY_DIP},
	{PINKY_DIP, PINKY_TIP}
};

static int init_color_table(ea_display_rgba_t *colors_table, int color_num,
	uint32_t transparency)
{
	int rval = EA_SUCCESS;
	int ind[MAX_COLOR_NUM];
	int i, shift;

	do {
		RVAL_ASSERT(color_num <= MAX_COLOR_NUM);

		memset(colors_table, 0, sizeof(ea_display_rgba_t) * color_num);
		for (i = 0; i < color_num; ++i) {
			ind[i] = i;
		}

		// init color_num color and alpha table
		for (shift = 7; shift >= 0; shift--) {
			for (i = 0; i < color_num; ++i) {
				colors_table[i].r |= ((ind[i] >> 0) & 1) << shift;
				colors_table[i].g |= ((ind[i] >> 1) & 1) << shift;
				colors_table[i].b |= ((ind[i] >> 2) & 1) << shift;
				colors_table[i].a = transparency;
			}

			for (i = 0; i < color_num; ++i) {
				ind[i] >>= 3;
			}
		}
		colors_table[0].a = 0;
	} while (0);

	return rval;
}

void display_refresh(draw_landmark_param_t *draw_param)
{
	sem_post(&draw_param->draw_sem);
	return;
}

static int draw_256_colors_image(uint8_t *buffer, int w, int h, int pitch, int rotate_type, void *arg)
{
	int rval = EA_SUCCESS;
	cv::Mat src_img = *((cv::Mat*)arg);
	cv::Mat dst_img(h, w, CV_8UC1, buffer, pitch);

	do {
		RVAL_ASSERT(rotate_type == 0);
		cv::resize(src_img, dst_img, dst_img.size(), 0.0, 0.0, cv::INTER_NEAREST);
	} while (0);

	return rval;
}

static int draw_display(draw_landmark_param_t *draw_param)
{
	uint32_t i = 0;
	int j = 0, rval = 0;
	float display_h = draw_param->display_h;
	float display_w = draw_param->display_w;
	float lable = 0.0f;
	cv::Mat draw_mat = *(draw_param->draw_mat_p);
	std::string text;
	cv::Point text_pos(draw_param->overlay_x_offset, draw_param->overlay_y_offset);
	float z_max = 0.0f;
	cv::Point key_point;
	cv::Point line_start;
	cv::Point line_end;
	int draw_r = 0;
	palm_detection_t *detections = draw_param->palm_detection_result;
	hand_landmark_result_t *landmark = NULL;

	do {
		memset(draw_mat.data, 0, draw_mat.total() * draw_mat.elemSize());
		pthread_mutex_lock(&draw_param->draw_mutex);
		for (i = 0; i < draw_param->palm_num; ++i) {
			cv::rectangle(draw_mat, cv::Rect(detections[i].xmin * display_w,
				detections[i].ymin * display_h, detections[i].w * display_w,
				detections[i].h * display_h), 11, DEFAULT_OVERLAY_LINE_WIDTH, 1, 0);
		}
		for (i = 0; i < draw_param->landmark_num; ++i) {
			landmark = &(draw_param->hand_landmark_result[i]);
			for (j = 0; j < HAND_LANDMARK_EDGE_NUM; ++j) {
				line_start.x = landmark->keypoints[hand_landmark_edge_list[j][0]].x;
				line_start.y = landmark->keypoints[hand_landmark_edge_list[j][0]].y;
				line_end.x = landmark->keypoints[hand_landmark_edge_list[j][1]].x;
				line_end.y = landmark->keypoints[hand_landmark_edge_list[j][1]].y;
				cv::line(draw_mat, line_start, line_end, 14, DEFAULT_OVERLAY_LINE_WIDTH); // TODO
			}
			z_max = -std::numeric_limits<float>::max();
			for (j = 0; j < HAND_LANDMARK_KEYPOINT_NUM; ++j) {
				z_max = std::max(z_max, landmark->keypoints[j].z);
			}
			for (j = 0; j < HAND_LANDMARK_KEYPOINT_NUM; ++j) {
				key_point.x = landmark->keypoints[j].x;
				key_point.y = landmark->keypoints[j].y;
				draw_r = (int)(std::abs(landmark->keypoints[j].z - z_max) * draw_param->overlay_kp_scale);
				cv::circle(draw_mat, key_point, draw_r, 255, -1);
			}
		}
		if (draw_param->landmark_num == 1) {
			lable = draw_param->hand_landmark_result[0].label;
			if (lable <= 0.5f) {
				text = "Left";
			} else if (lable > 0.5f) {
				text = "Right";
			} else {
				text = "None";
			}
		} else if (draw_param->landmark_num == 2) {
			text = "Both";
		} else {
			text = "None";
		}
		pthread_mutex_unlock(&draw_param->draw_mutex);
		cv::putText(draw_mat, text, text_pos, cv::FONT_HERSHEY_SIMPLEX,
			draw_param->overlay_text_scale_ratio, DEFAULT_OVERLAY_TEXT_COLOR,
			DEFAULT_OVERLAY_TEXT_WIDTH);
		RVAL_OK(ea_display_set_256_colors_image_with_cb(draw_param->display, &draw_256_colors_image, (void*)&draw_mat));
		if (draw_param->last_dsp_pts != draw_param->dsp_pts) {
			draw_param->last_dsp_pts = draw_param->dsp_pts;
			RVAL_OK(ea_display_refresh(draw_param->display, (void *)(unsigned long)draw_param->dsp_pts));
		}
	} while (0);

	return rval;
}

static void *draw_display_thread(void* thread_param)
{
	int rval = EA_SUCCESS;
	draw_landmark_param_t *draw_param = (draw_landmark_param_t *)thread_param;
	sem_wait(&draw_param->draw_sem);
	do {
		RVAL_OK(draw_display(draw_param));
	} while (*(draw_param->run_flag));

	return NULL;
}

int init_display_task(draw_landmark_param_t *draw_param,
	ea_display_type_t display_type, int display_id, volatile int *run_flag)
{
	int rval = 0;
	ea_display_rgba_t colors_table[USED_COLOR_NUM];

	do {
		draw_param->display = ea_display_new(display_type,
			display_id, EA_DISPLAY_256_COLORS, NULL);
		RVAL_ASSERT(draw_param->display != NULL);
		draw_param->draw_mat_p = new cv::Mat(
			ea_display_obj_params(draw_param->display)->dis_win_h,
			ea_display_obj_params(draw_param->display)->dis_win_w, CV_8UC1);
		RVAL_OK(init_color_table(colors_table, USED_COLOR_NUM, draw_param->overlay_transparency));
		RVAL_OK(ea_display_set_256_colors_table(draw_param->display, colors_table, USED_COLOR_NUM));

		draw_param->display_h = ea_display_obj_params(draw_param->display)->dis_win_h;
		draw_param->display_w = ea_display_obj_params(draw_param->display)->dis_win_w;
		pthread_mutex_init(&draw_param->draw_mutex, NULL);
		sem_init(&draw_param->draw_sem, 0, 0);
		draw_param->run_flag = run_flag;
		rval = pthread_create(&draw_param->thread_id, NULL, draw_display_thread, (void*)draw_param);
		RVAL_ASSERT(rval == 0);
	} while (0);

	return rval;
}

void deinit_display_task(draw_landmark_param_t *draw_param)
{
	if (draw_param) {
		sem_post(&draw_param->draw_sem);
		pthread_mutex_destroy(&draw_param->draw_mutex);
		sem_destroy(&draw_param->draw_sem);
		if (draw_param->thread_id > 0) {
			pthread_join(draw_param->thread_id, NULL);
		}
		ea_display_free(draw_param->display);
		draw_param->display = NULL;
		if (draw_param->draw_mat_p != NULL) {
			delete draw_param->draw_mat_p;
		}
	}

	printf("display thread quit.\n");

	return;
}

