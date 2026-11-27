/*******************************************************************************
 * overlay_tool.hpp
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

#ifndef __HAND_LANDMARK_OVERLAY_TOOL_H__
#define __HAND_LANDMARK_OVERLAY_TOOL_H__

#define DEFAULT_OVERLAY_TRANSPARENCY	(220)
#define DEFAULT_OVERLAY_X_OFFSET		(200)
#define DEFAULT_OVERLAY_Y_OFFSET		(100)
#define DEFAULT_OVERLAY_TEXT_WIDTH		(4)
#define DEFAULT_OVERLAY_LINE_WIDTH		(6)
#define DEFAULT_OVERLAY_TEXT_SCALE		(2.0f)
#define DEFAULT_KEYPOINT_SCALE_RATIO	(1.0f)
#define DEFAULT_OVERLAY_TEXT_COLOR		(128)
#define MAX_OVERLAY_TRANS				(255)
#define MAX_DRAW_HAND_DETECTION_NUM		(10lu)

typedef struct draw_landmark_param_s {
	uint32_t palm_num;
	uint32_t landmark_num;
	uint32_t dsp_pts;
	uint32_t last_dsp_pts;
	uint32_t overlay_transparency;
	uint32_t overlay_x_offset;
	uint32_t overlay_y_offset;
	float overlay_text_scale_ratio;
	float display_w;
	float display_h;
	float overlay_kp_scale;
	float reserve;
	volatile int *run_flag;
	cv::Mat *draw_mat_p;
	ea_display_t *display;
	pthread_t thread_id;
	pthread_mutex_t draw_mutex;
	sem_t draw_sem;
	palm_detection_t palm_detection_result[MAX_DRAW_HAND_DETECTION_NUM];
	hand_landmark_result_t hand_landmark_result[MAX_DRAW_HAND_DETECTION_NUM];
} draw_landmark_param_t;

void display_refresh(draw_landmark_param_t *draw_param);
int init_display_task(draw_landmark_param_t *draw_param,
	ea_display_type_t display_type, int display_id, volatile int *run_flag);
void deinit_display_task(draw_landmark_param_t *draw_param);
#endif

