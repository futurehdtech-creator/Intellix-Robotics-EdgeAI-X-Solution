/*******************************************************************************
 * bevdet_prepare_data.h
 *
 * History:
 *  2024/01/09  - [Qiangqiang Zhang] created
 *
 *
 * Copyright (c) 2024 Ambarella International LP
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


#ifndef __PREPARE_DATA_H__
#define __PREPARE_DATA_H__


#ifdef __cplusplus
extern "C" {
#endif


#ifndef EA_BEVDET_MAX_STR_LEN
#define EA_BEVDET_MAX_STR_LEN			(128)
#endif
#define MAX_SCENE_NUM				(10)
#define SCENE_NAME_LENGTH			(32)

#define SAMPLE_TOKEN_LENGTH			(64)
#define SCENE_MAX_STRING_LEN		(512)
#define MAX_SCENE_PATH_STRING_LEN	(256)

#define DATA_BUF_WRITE			(0)
#define DATA_BUF_READ			(1)


typedef struct prepare_data_param_s {
	size_t input_dim[4];    // in order of NxCxHxW
	size_t input_pitch;
	ea_data_format_t input_df;
	int camera_num;

	char *input_dir;
	uint32_t show_img_w;
	uint32_t show_img_h;
	int max_samples_num;
	int log_level;
} prepare_data_param_t;


typedef struct scene_data_info_s {
	uint32_t raw_img_w;
	uint32_t raw_img_h;
	uint32_t show_img_w;
	uint32_t show_img_h;

	uint32_t point_num;
	uint32_t point_group_num;  // point_group_num = point_num / 3
	uint32_t rots_num;
	uint32_t trans_num;
	uint32_t intrins_num;

	int camera_num;
	uint32_t one_sample_show_img_data_size; // for show
	uint32_t one_sample_img_data_size;// for inf
} scene_data_info_t;

typedef struct scene_buffer_info_s {
	volatile int ready;
	volatile int load;

	volatile int id;
	volatile int state;
	int sample_num;
	uint8_t *input_img_for_show;
	ea_tensor_t *input_tensor;
	float *point_cloud_for_show;
	float *rots;
	float *trans;
	float *intrins;
} scene_buffer_info_t;


int init_prepare_data(prepare_data_param_t *prepare_data_param);

void deinit_prepare_data(void);

void *prepare_data(void *arg);

scene_buffer_info_t *get_prepare_data_buf(void);

scene_data_info_t *get_prepare_data_info(void);

pthread_mutex_t *get_prepare_data_loader_lock(void);


#ifdef __cplusplus
}
#endif

#endif


