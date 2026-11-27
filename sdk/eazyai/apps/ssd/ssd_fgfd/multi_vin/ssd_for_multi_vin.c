/*******************************************************************************
 * ssd_for_multi_vin.c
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
#include <semaphore.h>

#include "eazyai.h"
#include "ssd_for_multi_vin.h"

extern volatile int fgfd_ssd_run_flag;

typedef struct cir_buffer_s {
	uint8_t *loc_virt_addr;
	uint8_t *conf_virt_addr;
	ea_img_resource_data_t *img_data;
	unsigned long *vp_time_buf;
} cir_buffer_t;

typedef struct ssd_thread_ctx_s {
	ssd_net_ctx_t *ssd_net_ctx;
	ea_img_resource_t *img_resource;
	ea_display_t *display;

	cir_buffer_t cir_buffer;
	int cir_buf_num;
} ssd_thread_ctx_t;

static ssd_thread_ctx_t ssd_thread_ctx;
static sem_t sem_read_num;
static sem_t sem_write_num;

static unsigned long gettimeus(void)
{
	struct timeval tv;

	memset(&tv, 0, sizeof(struct timeval));
	gettimeofday(&tv, NULL);

	return (unsigned long) 1000000 * (unsigned long) (tv.tv_sec) + (unsigned long) (tv.tv_usec);
}

static int alloc_circular_buffer_memory(size_t loc_dram_size, size_t conf_dram_size)
{
	int rval = 0;
	int cir_buf_num = ssd_thread_ctx.cir_buf_num;
	cir_buffer_t *cir_buffer = &ssd_thread_ctx.cir_buffer;

	do {
		cir_buffer->loc_virt_addr = (uint8_t *)malloc(loc_dram_size * cir_buf_num);
		if (cir_buffer->loc_virt_addr == NULL) {
			printf("allocate loc_virt_addr buffer error !\n");
			rval = -1;
			break;
		}

		cir_buffer->conf_virt_addr = (uint8_t *)malloc(conf_dram_size * cir_buf_num);
		if (cir_buffer->conf_virt_addr == NULL) {
			printf("allocate conf_virt_addr buffer error !\n");
			rval = -1;
			break;
		}

		cir_buffer->img_data = (ea_img_resource_data_t *)malloc(sizeof(ea_img_resource_data_t) * cir_buf_num);
		if (cir_buffer->img_data == NULL) {
			printf("allocate img_data buffer error !\n");
			rval = -1;
			break;
		}

		cir_buffer->vp_time_buf = (unsigned long *)malloc(sizeof(unsigned long) * cir_buf_num);
		if (cir_buffer->vp_time_buf == NULL) {
			printf("allocate vp_time_buf buffer error !\n");
			rval = -1;
			break;
		}
	} while (0);

	return rval;
}

static void free_circular_buffer_memory(void)
{
	cir_buffer_t *cir_buffer = &ssd_thread_ctx.cir_buffer;

	if (cir_buffer->loc_virt_addr != NULL) {
		free(cir_buffer->loc_virt_addr);
		cir_buffer->loc_virt_addr = NULL;
	}
	if (cir_buffer->conf_virt_addr != NULL) {
		free(cir_buffer->conf_virt_addr);
		cir_buffer->conf_virt_addr = NULL;
	}
	if (cir_buffer->img_data != NULL) {
		free(cir_buffer->img_data);
		cir_buffer->img_data = NULL;
	}
	if (cir_buffer->vp_time_buf != NULL) {
		free(cir_buffer->vp_time_buf);
		cir_buffer->vp_time_buf = NULL;
	}
}

static void write_circular_buffer(ea_img_resource_data_t *img_data, unsigned long vp_time, int write_index)
{
	cir_buffer_t *cir_buffer = &ssd_thread_ctx.cir_buffer;
	uint8_t *loc_dram_addr = (uint8_t *)ea_tensor_data(ssd_thread_ctx.ssd_net_ctx->output_loc_tensor);
	uint8_t *conf_dram_addr = (uint8_t *)ea_tensor_data(ssd_thread_ctx.ssd_net_ctx->output_conf_tensor);
	size_t loc_dram_size = ea_tensor_size(ssd_thread_ctx.ssd_net_ctx->output_loc_tensor);
	size_t conf_dram_size = ea_tensor_size(ssd_thread_ctx.ssd_net_ctx->output_conf_tensor);

	uint8_t *loc_virt_starting_addr = cir_buffer->loc_virt_addr + write_index * loc_dram_size;
	uint8_t *conf_virt_starting_addr = cir_buffer->conf_virt_addr + write_index * conf_dram_size;
	ea_img_resource_data_t *img_data_starting_addr = cir_buffer->img_data + write_index * sizeof(ea_img_resource_data_t);

	memcpy(loc_virt_starting_addr, loc_dram_addr, loc_dram_size);
	memcpy(conf_virt_starting_addr, conf_dram_addr, conf_dram_size);
	memcpy(img_data_starting_addr, img_data, sizeof(ea_img_resource_data_t));
	cir_buffer->vp_time_buf[write_index] = vp_time;
}

static int draw_net_name(void)
{
	int rval = 0;
	char net_name[8] = "SSD NET";
	int font_size = 32;

	do {
		ea_display_obj_params(ssd_thread_ctx.display)->obj_win_w = ea_display_obj_params(ssd_thread_ctx.display)->dis_win_w;
		ea_display_obj_params(ssd_thread_ctx.display)->obj_win_h = ea_display_obj_params(ssd_thread_ctx.display)->dis_win_h;
		ea_display_obj_params(ssd_thread_ctx.display)->border_thickness = 0;
		ea_display_obj_params(ssd_thread_ctx.display)->font_size = font_size;
		ea_display_obj_params(ssd_thread_ctx.display)->text_color = EA_16_COLORS_WHITE;

		if (ea_display_set_textbox(ssd_thread_ctx.display, net_name,
			0, 0, strlen(net_name) * font_size, strlen(net_name) * font_size) < 0) {  //12
			rval = -1;
			printf("[%s:%d]Error: draw_net_name failed\n", __FILE__, __LINE__);
			break;
		}
	} while (0);

	return rval;
}

static int draw_detection(uint32_t dsp_pts, ssd_net_final_result_t *ssd_net_result)
{
	int rval = 0, i = 0;
	char text[SSD_NET_MAX_LABEL_LEN + 6];

	int ssd_det_num = ssd_net_result->valid_det_count;
	bbox_result_t *bbox = ssd_net_result->bbox;

	do {
		// only draw net name
		draw_net_name();

		ea_display_obj_params(ssd_thread_ctx.display)->obj_win_w = 1.0;
		ea_display_obj_params(ssd_thread_ctx.display)->obj_win_h = 1.0;
		ea_display_obj_params(ssd_thread_ctx.display)->border_thickness = 2;
		ea_display_obj_params(ssd_thread_ctx.display)->font_size = 16;
		ea_display_obj_params(ssd_thread_ctx.display)->text_color = EA_16_COLORS_BLUE;

		for (i = 0; i < ssd_det_num; i++) {
			snprintf(text, SSD_NET_MAX_LABEL_LEN + 6, "%.3f %s", bbox[i].score, bbox[i].label);
			ea_display_obj_params(ssd_thread_ctx.display)->box_color = EA_16_COLORS_RED;/*bbox[i].id % EA_16_COLORS_MAX_NUM*/
			ea_display_set_bbox(ssd_thread_ctx.display, text,
				bbox[i].x_min, bbox[i].y_min,
				bbox[i].x_max - bbox[i].x_min,
				bbox[i].y_max - bbox[i].y_min);
		}

		// if loop time is too long to sync with pts, you pass (void *)(unsigned long)0 to refresh without pts
		ea_display_refresh(ssd_thread_ctx.display, (void *)(size_t)dsp_pts);
	} while (0);

	return rval;
}

static int cv_env_init(ssd_thread_params_t *params)
{
	int rval = 0;

	do {
		ssd_thread_ctx.img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
		if (ssd_thread_ctx.img_resource == NULL) {
			printf("new img_resource for ssd_thread failed !\n");
			rval = -1;
			break;
		}

		ssd_thread_ctx.display = ea_display_new(EA_DISPLAY_STREAM, params->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
		if (ssd_thread_ctx.display == NULL) {
			printf("new ea_display for ssd_thread failed !\n");
			rval = -1;
			break;
		}
	} while(0);

	if (rval < 0) {
		if (ssd_thread_ctx.display) {
			ea_display_free(ssd_thread_ctx.display);
			ssd_thread_ctx.display = NULL;
		}

		if (ssd_thread_ctx.img_resource) {
			ea_img_resource_free(ssd_thread_ctx.img_resource);
			ssd_thread_ctx.img_resource = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(void)
{
	if (ssd_thread_ctx.display) {
		ea_display_free(ssd_thread_ctx.display);
		ssd_thread_ctx.display = NULL;
	}

	if (ssd_thread_ctx.img_resource) {
		ea_img_resource_free(ssd_thread_ctx.img_resource);
		ssd_thread_ctx.img_resource = NULL;
	}
}

static void *start_ssd_run_arm_postproc_pthread(void *arg)
{
	(void)arg;
	int rval = 0;
	int read_index = 0;
	int cir_buff_num = ssd_thread_ctx.cir_buf_num;
	unsigned long vp_time_us = 0, sum_vp_time_us = 0;
	unsigned long arm_start_time_us = 0, sum_arm_time_us = 0;
	uint32_t loop_count = 0, cycle_number = 100;

	ssd_net_final_result_t ssd_net_result = {0};
	cir_buffer_t *cir_buffer = &ssd_thread_ctx.cir_buffer;
	uint8_t *loc_virt_starting_addr = NULL;
	uint8_t *conf_virt_starting_addr = NULL;
	ea_img_resource_data_t *img_data = NULL;

	size_t loc_dram_size = ea_tensor_size(ssd_thread_ctx.ssd_net_ctx->output_loc_tensor);
	size_t conf_dram_size = ea_tensor_size(ssd_thread_ctx.ssd_net_ctx->output_conf_tensor);

	while (fgfd_ssd_run_flag) {
		sem_wait(&sem_read_num);

		loc_virt_starting_addr = cir_buffer->loc_virt_addr + read_index * loc_dram_size;
		conf_virt_starting_addr = cir_buffer->conf_virt_addr + read_index * conf_dram_size;
		img_data = cir_buffer->img_data + read_index * sizeof(ea_img_resource_data_t);
		vp_time_us = cir_buffer->vp_time_buf[read_index];
		sum_vp_time_us = sum_vp_time_us + vp_time_us;

		arm_start_time_us = gettimeus();
		if (ssd_net_run_arm_postproc(ssd_thread_ctx.ssd_net_ctx, loc_virt_starting_addr,
			conf_virt_starting_addr, &ssd_net_result) < 0) {
			printf("ssd_net_run_arm_postproc error !\n");
			rval = -1;
			break;
		}
		sum_arm_time_us = sum_arm_time_us + (gettimeus() - arm_start_time_us);

		if (draw_detection(img_data->dsp_pts, &ssd_net_result) < 0) {
			printf("draw_detection for ssd error !\n");
			rval = -1;
			break;
		}

		ea_img_resource_drop_data(ssd_thread_ctx.img_resource, img_data);

		read_index = (read_index + 1) % cir_buff_num;

		loop_count++;
		if (loop_count % cycle_number == 0) {
			printf("SSD one Loop time: %ld us, including [VP time: %ld us] and [ARM time: %ld us]\n",
				sum_vp_time_us / cycle_number + sum_arm_time_us / cycle_number,
				sum_vp_time_us / cycle_number, sum_arm_time_us / cycle_number);
			sum_vp_time_us = 0;
			sum_arm_time_us = 0;
		}

		sem_post(&sem_write_num);
	}

	//If the current thread fails, set it for main thread
	fgfd_ssd_run_flag = 0;
	//Avoid when the main thread is blocked in sem_wait(&sem_write_num),
	//current thread running error, the process cannot be terminated normally.
	sem_post(&sem_write_num);

	return ((void *)(size_t)rval);;
}

static void ssd_net_thread_deinit(void)
{
	free_circular_buffer_memory();
	ssd_net_deinit(ssd_thread_ctx.ssd_net_ctx);
	cv_env_deinit();
}

void *start_ssd_net_thread(void *ssd_thread_params)
{
	int rval = 0;
	ea_img_resource_data_t img_data = {0};
	unsigned long vp_start_time_us = 0;
	unsigned long vp_time_us = 0;

	int write_index = 0;
	int ssd_run_arm_nms_pthread_ret = -1;
	pthread_t ssd_run_arm_nms_pthread_id = 0;
	int err_num = 0;

	sem_init(&sem_read_num, 0, 0);
	sem_init(&sem_write_num, 0, ssd_thread_ctx.cir_buf_num - 1);

	memset(&ssd_thread_ctx, 0, sizeof(ssd_thread_ctx_t));

	// get param from main program
	ssd_thread_params_t *thread_params = (ssd_thread_params_t *)ssd_thread_params;
	ssd_net_params_t *ssd_net_params = &thread_params->ssd_net_params;
	ssd_thread_ctx.cir_buf_num = thread_params->cir_buf_num;

	do {
		if (cv_env_init(thread_params) < 0) {
			printf("cv_env_init for ssd_net_thread failed !\n");
			rval = -1;
			break;
		}

		ssd_thread_ctx.ssd_net_ctx = ssd_net_init(ssd_net_params);
		if (ssd_thread_ctx.ssd_net_ctx == NULL) {
			printf("ssd_net_init failed !\n");
			rval = -1;
			break;
		}

		size_t loc_dram_size = ea_tensor_size(ssd_thread_ctx.ssd_net_ctx->output_loc_tensor);
		size_t conf_dram_size = ea_tensor_size(ssd_thread_ctx.ssd_net_ctx->output_conf_tensor);
		if (alloc_circular_buffer_memory(loc_dram_size, conf_dram_size) < 0) {
			printf("alloc_circular_buffer_memory failed !\n");
			rval = -1;
			break;
		}

		err_num = pthread_create(&ssd_run_arm_nms_pthread_id, NULL, start_ssd_run_arm_postproc_pthread, NULL);
		if (err_num != 0) {
			printf("start_ssd_run_arm_postproc_pthread create failed: %s\n", strerror(err_num));
			rval = -1;
			break;
		}

		while (fgfd_ssd_run_flag) {
			if (ea_img_resource_hold_data(ssd_thread_ctx.img_resource, &img_data) < 0) {
				printf("ea_img_resource_hold_data for ssd failed !\n");
				rval = -1;
				break;
			}

			// ONLY SUPPORT CAFFE SSD BGR MODE
			if (ea_cvt_color_resize(img_data.tensor_group[0], ssd_thread_ctx.ssd_net_ctx->input_tensor,
				EA_COLOR_YUV2BGR_NV12, EA_VP)) {
				printf("ea_cvt_color_resize for ssd_net_thread failed !\n");
				rval = -1;
				break;
			}

			vp_start_time_us = gettimeus();
			if (ssd_net_run_vp_forward(ssd_thread_ctx.ssd_net_ctx) < 0) {
				printf("ssd_net_run_vp_forward for ssd_net_thread failed !\n");
				rval = -1;
				break;
			}
			vp_time_us = gettimeus() - vp_start_time_us;

			// data will be read by CPU, arm cache is enable by default
			ea_tensor_sync_cache(ssd_thread_ctx.ssd_net_ctx->output_loc_tensor, EA_VP, EA_CPU);
			ea_tensor_sync_cache(ssd_thread_ctx.ssd_net_ctx->output_conf_tensor, EA_VP, EA_CPU);

			write_circular_buffer(&img_data, vp_time_us, write_index);

			write_index = (write_index + 1) % ssd_thread_ctx.cir_buf_num;

			sem_post(&sem_read_num);
			sem_wait(&sem_write_num);
		}
	} while (0);

	//If the current thread fails, set it for child thread
	fgfd_ssd_run_flag = 0;
	//Avoid when the child thread is blocked in sem_wait(&sem_read_num),
	//run the sigstop(), the process cannot be terminated normally.
	sem_post(&sem_read_num);

	pthread_join(ssd_run_arm_nms_pthread_id, (void **)&ssd_run_arm_nms_pthread_ret);
	if (ssd_run_arm_nms_pthread_ret < 0) {
		printf("Error: ssd_run_arm_nms_pthread return failed !\n");
	}
	sem_destroy(&sem_read_num);
	sem_destroy(&sem_write_num);

	ssd_net_thread_deinit();

	return ((void *)(long) rval);
}


