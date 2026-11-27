/*******************************************************************************
 * fgfd_for_multi_vin.c
 *
 * History:
 *  2020/08/06 - [Qiangqiang Zhang] created
 *
 *
 * Copyright (C) 2020 Ambarella International LP
 *
 * This file and its contents ("Software") are protected by intellectual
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
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/time.h>
#include <pthread.h>

#include "eazyai.h"
#include "fgfd.h"
#include "fgfd_for_multi_vin.h"

extern volatile int fgfd_ssd_run_flag;

typedef struct fgfd_thread_ctx_s {
	fgfd_net_ctx_t fgfd_net_ctx;
	fgfd_net_result_t fgfd_net_result;
	fgfd_net_input_t net_input;
	ea_img_resource_t *img_resource;
	ea_display_t *display;
	uint32_t dsp_pts;
} fgfd_thread_ctx_t;

static fgfd_thread_ctx_t fgfd_thread_ctx;

static unsigned long gettimeus(void)
{
	struct timeval tv;

	memset(&tv, 0, sizeof(struct timeval));
	gettimeofday(&tv, NULL);

	return (unsigned long) 1000000 * (unsigned long) (tv.tv_sec) + (unsigned long) (tv.tv_usec);
}

static int cv_env_init(fgfd_thread_params_t *params)
{
	int rval = 0;

	do {
		fgfd_thread_ctx.img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		if (fgfd_thread_ctx.img_resource == NULL) {
			printf("fgfd new img_resource failed !\n");
			rval = -1;
			break;
		}

		fgfd_thread_ctx.display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
		if (fgfd_thread_ctx.display == NULL) {
			printf("fgfd new ea_display failed !\n");
			rval = -1;
			break;
		}
	} while(0);

	if (rval < 0) {
		if (fgfd_thread_ctx.display) {
			ea_display_free(fgfd_thread_ctx.display);
			fgfd_thread_ctx.display = NULL;
		}

		if (fgfd_thread_ctx.img_resource) {
			ea_img_resource_free(fgfd_thread_ctx.img_resource);
			fgfd_thread_ctx.img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(void)
{
	if (fgfd_thread_ctx.display) {
		ea_display_free(fgfd_thread_ctx.display);
		fgfd_thread_ctx.display = NULL;
	}

	if (fgfd_thread_ctx.img_resource) {
		ea_img_resource_free(fgfd_thread_ctx.img_resource);
		fgfd_thread_ctx.img_resource = NULL;
	}
}

static int draw_net_name(void)
{
	int rval = 0;
	char net_name[9] = "FGFD NET";
	int font_size = 32;

	do {
		ea_display_obj_params(fgfd_thread_ctx.display)->obj_win_w = ea_display_obj_params(fgfd_thread_ctx.display)->dis_win_w;
		ea_display_obj_params(fgfd_thread_ctx.display)->obj_win_h = ea_display_obj_params(fgfd_thread_ctx.display)->dis_win_h;
		ea_display_obj_params(fgfd_thread_ctx.display)->border_thickness = 0;
		ea_display_obj_params(fgfd_thread_ctx.display)->font_size = font_size;
		ea_display_obj_params(fgfd_thread_ctx.display)->text_color = EA_16_COLORS_WHITE;

		if (ea_display_set_textbox(fgfd_thread_ctx.display, net_name,
			0, 0, strlen(net_name) * font_size, strlen(net_name) * font_size) < 0) {  //12
			rval = -1;
			printf("[%s:%d]Error: draw_net_name failed\n", __FILE__, __LINE__);
			break;
		}
	} while (0);

	return rval;
}

static int draw_detection(void)
{
	int rval = 0, i = 0;
	char text[10];

	int fgfd_det_num = fgfd_thread_ctx.fgfd_net_result.det_num;
	bbox_param_t *bbox = fgfd_thread_ctx.fgfd_net_result.bbox;
	float *score = fgfd_thread_ctx.fgfd_net_result.score;

	do {
		// only draw net name
		draw_net_name();

		ea_display_obj_params(fgfd_thread_ctx.display)->obj_win_w = 1.0;
		ea_display_obj_params(fgfd_thread_ctx.display)->obj_win_h = 1.0;
		ea_display_obj_params(fgfd_thread_ctx.display)->border_thickness = 3;
		ea_display_obj_params(fgfd_thread_ctx.display)->font_size = 24;
		ea_display_obj_params(fgfd_thread_ctx.display)->text_color = EA_16_COLORS_BLUE;

		for (i = 0; i < fgfd_det_num; i++) {
			snprintf(text, 10, "%.3f", score[i]);
			ea_display_obj_params(fgfd_thread_ctx.display)->box_color = EA_16_COLORS_RED;
			ea_display_set_bbox(fgfd_thread_ctx.display, text,
				bbox->x_min, bbox->y_min,
				bbox->x_max - bbox->x_min,
				bbox->y_max - bbox->y_min);
		}

		// if loop time is too long to sync with pts, you pass (void *)(unsigned long)0 to refresh without pts
		ea_display_refresh(fgfd_thread_ctx.display, (void *)(size_t)fgfd_thread_ctx.dsp_pts);
	} while (0);

	return rval;
}

void *start_fgfd_net_thread(void *fgfd_thread_params)
{
	int rval = 0;
	int env_ret = -1, net_ret = -1;
	unsigned long vp_start_time_us = 0, sum_vp_time_us = 0;
	unsigned long arm_start_time_us = 0, sum_arm_time_us = 0;
	uint32_t loop_count = 0, cycle_number = 100;
	ea_img_resource_data_t img_data;

	memset(&fgfd_thread_ctx, 0, sizeof(fgfd_thread_ctx_t));

	// get param from main program
	fgfd_thread_params_t *thread_params = (fgfd_thread_params_t *)fgfd_thread_params;
	fgfd_net_params_t *net_params = &thread_params->fgfd_net_params;

	do {
		env_ret = cv_env_init(thread_params);
		if (env_ret < 0) {
			rval = -1;
			printf("[%s:%d]Error: cv_env_init failed\n", __FILE__, __LINE__);
			break;
		}

		net_ret = fgfd_net_init(&fgfd_thread_ctx.fgfd_net_ctx, net_params, &fgfd_thread_ctx.net_input);
		if (net_ret < 0) {
			printf("[%s:%d]Error: fgfd_net_init failed\n", __FILE__, __LINE__);
			rval = -1;
			break;
		}

		fgfd_thread_ctx.fgfd_net_result.bbox = (bbox_param_t *)malloc(net_params->keep_top_k * sizeof(bbox_param_t));
		if (fgfd_thread_ctx.fgfd_net_result.bbox == NULL) {
			printf("[%s:%d]Error: malloc bbox error!\n", __FILE__, __LINE__);
			rval = -1;
			break;
		}
		fgfd_thread_ctx.fgfd_net_result.score = (float *)malloc(net_params->keep_top_k * sizeof(float));
		if (fgfd_thread_ctx.fgfd_net_result.score == NULL) {
			printf("[%s:%d]Error: malloc bbox error!\n", __FILE__, __LINE__);
			rval = -1;
			break;
		}

		while (fgfd_ssd_run_flag) {
			if (ea_img_resource_hold_data(fgfd_thread_ctx.img_resource, &img_data) < 0) {
				printf("ea_img_resource_hold_data for fgfd failed !\n");
				rval = -1;
				break;
			}

			// ONLY SUPPORT RGB MODE
			if (ea_cvt_color_resize(img_data.tensor_group[0], fgfd_thread_ctx.net_input.rgb_tensor,
				EA_COLOR_YUV2RGB_NV12, EA_VP) < 0) {
				printf("ea_cvt_color_resize for fgfd failed !\n");
				rval = -1;
				break;
			}

			vp_start_time_us = gettimeus();
			if (fgfd_net_vp_forward(&fgfd_thread_ctx.fgfd_net_ctx) < 0) {
				printf("fgfd_net_vp_forward for fgfd failed !\n");
				rval = -1;
				break;
			}
			sum_vp_time_us = sum_vp_time_us + (gettimeus() - vp_start_time_us);

			// data will be read by CPU, arm cache is enable by default
			ea_tensor_sync_cache(fgfd_thread_ctx.fgfd_net_ctx.output_bbox_tensor, EA_VP, EA_CPU);
			ea_tensor_sync_cache(fgfd_thread_ctx.fgfd_net_ctx.output_score_tensor, EA_VP, EA_CPU);

			fgfd_thread_ctx.fgfd_net_result.det_num = 0;
			memset(fgfd_thread_ctx.fgfd_net_result.bbox, 0, net_params->keep_top_k * sizeof(bbox_param_t));
			memset(fgfd_thread_ctx.fgfd_net_result.score, 0, net_params->keep_top_k * sizeof(float));

			arm_start_time_us = gettimeus();
			if (fgfd_net_arm_post_process(&fgfd_thread_ctx.fgfd_net_ctx, &fgfd_thread_ctx.fgfd_net_result) < 0) {
				printf("fgfd_net_arm_post_process for fgfd failed !\n");
				rval = -1;
				break;
			}
			sum_arm_time_us = sum_arm_time_us + (gettimeus() - arm_start_time_us);

			if (draw_detection() < 0) {
				printf("draw_detection for fgfd failed !\n");
				rval = -1;
				break;
			}

			ea_img_resource_drop_data(fgfd_thread_ctx.img_resource, &img_data);

			loop_count++;

			if (loop_count % cycle_number == 0) {
				printf("FGFD one Loop time: %ld us, including [VP time: %ld us] and [ARM time: %ld us]\n",
					sum_vp_time_us / cycle_number + sum_arm_time_us / cycle_number,
					sum_vp_time_us / cycle_number, sum_arm_time_us / cycle_number);
				sum_vp_time_us = 0;
				sum_arm_time_us = 0;
			}
		}
	} while (0);

	if (fgfd_thread_ctx.fgfd_net_result.bbox) {
		free(fgfd_thread_ctx.fgfd_net_result.bbox);
		fgfd_thread_ctx.fgfd_net_result.bbox = NULL;
	}
	if (fgfd_thread_ctx.fgfd_net_result.score) {
		free(fgfd_thread_ctx.fgfd_net_result.score);
		fgfd_thread_ctx.fgfd_net_result.score = NULL;
	}

	if (net_ret >= 0) {
		fgfd_net_deinit(&fgfd_thread_ctx.fgfd_net_ctx);
	}

	if (env_ret >= 0) {
		cv_env_deinit();
	}

	return ((void *)(long) rval);
}

