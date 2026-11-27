/*******************************************************************************
 * bevdet_prepare_data.cpp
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


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <pthread.h>
#include <sys/stat.h>

#include <opencv2/opencv.hpp>

#include "eazyai.h"
#include "bevdet_get_lua_cfg.h"
#include "bevdet_prepare_data.h"


#define SCENE_LIST_NAME						"scenes_list.txt"
#define SCENE_SAMPLE_LIST_NAME				"sample_list.txt"

#define FRONT_LEFT_JPG						"CAM_FRONT_LEFT.jpg"
#define FRONT_RIGHT_JPG						"CAM_FRONT_RIGHT.jpg"
#define FRONT_JPG							"CAM_FRONT.jpg"
#define BACK_JPG							"CAM_BACK.jpg"
#define BACK_LEFT_JPG						"CAM_BACK_LEFT.jpg"
#define BACK_RIGHT_JPG						"CAM_BACK_RIGHT.jpg"

#define POINT_CLOUD_SHOW_BIN				"points.bin"
#define ROTS_BIN							"rots.bin"
#define TRANS_BIN							"trans.bin"
#define INTRINS_BIN							"intrins.bin"

#define DATA_BUF_NUM						(2)


//This is the name of the file that needs to be loaded in the scene
typedef struct scene_info_s {
	int sample_num;

	char (*front_left)[SCENE_MAX_STRING_LEN];
	char (*front_right)[SCENE_MAX_STRING_LEN];
	char (*front)[SCENE_MAX_STRING_LEN];
	char (*back)[SCENE_MAX_STRING_LEN];
	char (*back_left)[SCENE_MAX_STRING_LEN];
	char (*back_right)[SCENE_MAX_STRING_LEN];

	char (*point_cloud_show)[SCENE_MAX_STRING_LEN];
	char (*rots)[SCENE_MAX_STRING_LEN];
	char (*trans)[SCENE_MAX_STRING_LEN];
	char (*intrins)[SCENE_MAX_STRING_LEN];
} scene_info_t;

typedef struct prepare_data_ctx_s {
	int input_w;
	int input_h;
	int camera_num;
	char scenes_path_list[MAX_SCENE_NUM][MAX_SCENE_PATH_STRING_LEN];
	int scene_num;
	int input_pitch;
	int max_samples_num_per_scene;

	scene_data_info_t scene_data_info;
	scene_info_t scenes_info;

	scene_buffer_info_t buffer[DATA_BUF_NUM];
	pthread_mutex_t data_loader_lock;
} prepare_data_ctx_t;


EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);


static prepare_data_ctx_t prepare_data_ctx;


static int get_file_bytes(char* filename)
{
	struct stat statbuf;
	int size = 0;

	stat(filename, &statbuf);
	size = statbuf.st_size;

	return size;
}

static int get_scene_list(const char *input_path, prepare_data_ctx_t *prepare_data_ctx)
{
	int rval = 0;
	FILE *fp_scene = NULL;
	int scene_num = 0;
	char buf[SCENE_NAME_LENGTH];
	int len = 0;
	char scene_file[EA_BEVDET_MAX_STR_LEN + 32];

	do {
		snprintf(scene_file, EA_BEVDET_MAX_STR_LEN + 32, "%s/%s", input_path, SCENE_LIST_NAME);

		fp_scene = fopen(scene_file, "r");
		if (fp_scene == NULL) {
			printf("Open %s failed: %s !\n", scene_file, strerror(errno));
			exit(1);
		}

		memset(buf, 0, SCENE_NAME_LENGTH);
		while (fgets(buf, SCENE_NAME_LENGTH - 1, fp_scene) != NULL) {
			if (scene_num == MAX_SCENE_NUM) {
				rval = -1;
				printf("[Error]: Exceeding MAX_SCENE_NUM: %d\n", MAX_SCENE_NUM);
				break;
			}

			len = strlen(buf);
			buf[len - 1] = '\0'; // del "\n" in linux format

			snprintf(&prepare_data_ctx->scenes_path_list[scene_num][0], MAX_SCENE_PATH_STRING_LEN, "%s/%s", input_path, buf);

			scene_num ++;
			memset(buf, 0, SCENE_NAME_LENGTH);
		}
		if (rval < 0) {
			break;
		}

		prepare_data_ctx->scene_num = scene_num;
	} while (0);

	if (fp_scene) {
		fclose(fp_scene);
		fp_scene = NULL;
	}

	return rval;
}

static int get_scene_sample_list(char *scene_path, scene_info_t *scenes_info)
{
	int rval = 0;
	FILE *fp = NULL;
	int num = 0;
	char buf[SAMPLE_TOKEN_LENGTH];
	int len = 0;
	char scene_sample_file[MAX_SCENE_PATH_STRING_LEN + 32];
	int max_samples_num_per_scene = prepare_data_ctx.max_samples_num_per_scene;

	do {
		snprintf(scene_sample_file, MAX_SCENE_PATH_STRING_LEN + 32, "%s/%s", scene_path, SCENE_SAMPLE_LIST_NAME);

		fp = fopen(scene_sample_file, "r");
		if (fp == NULL) {
			printf("Open %s failed: %s !\n", scene_sample_file, strerror(errno));
			exit(1);
		}

		memset(buf, 0, SAMPLE_TOKEN_LENGTH);
		while (fgets(buf, SAMPLE_TOKEN_LENGTH - 1, fp) != NULL) {
			if (num == max_samples_num_per_scene) {
				EA_LOG_NOTICE("Only load %d samples for per scene\n", max_samples_num_per_scene);
				break;
			}

			len = strlen(buf);
			buf[len - 1] = '\0'; // del "\n" in linux format

			snprintf(scenes_info->front_left[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, FRONT_LEFT_JPG);
			snprintf(scenes_info->front_right[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, FRONT_RIGHT_JPG);
			snprintf(scenes_info->front[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, FRONT_JPG);
			snprintf(scenes_info->back[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, BACK_JPG);
			snprintf(scenes_info->back_left[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, BACK_LEFT_JPG);
			snprintf(scenes_info->back_right[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, BACK_RIGHT_JPG);

			snprintf(scenes_info->point_cloud_show[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, POINT_CLOUD_SHOW_BIN);
			snprintf(scenes_info->rots[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, ROTS_BIN);
			snprintf(scenes_info->trans[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, TRANS_BIN);
			snprintf(scenes_info->intrins[num], SCENE_MAX_STRING_LEN, "%s/%s/%s", scene_path, buf, INTRINS_BIN);

			num ++;
			memset(buf, 0, SAMPLE_TOKEN_LENGTH);
		}

		if (rval < 0) {
			break;
		}

		scenes_info->sample_num = num;
	} while (0);

	if (fp) {
		fclose(fp);
		fp = NULL;
	}

	return rval;
}

static int get_scene_sample_data_info(prepare_data_param_t *prepare_data_param,
	scene_info_t *scenes_info, scene_data_info_t *scene_data_info)
{
	int rval = 0;
	int file_bytes = 0;

	do {
		// All input_img resolutions should be the same
		std::string f_name(scenes_info->front_left[0]);
		cv::Mat input_img = cv::imread(f_name);
		scene_data_info->raw_img_w = input_img.cols;
		scene_data_info->raw_img_h = input_img.rows;

		// points, x,y,z --> 3, folat
		file_bytes = get_file_bytes(scenes_info->point_cloud_show[0]);
		scene_data_info->point_num = file_bytes / sizeof(float);
		scene_data_info->point_group_num = scene_data_info->point_num / 3;

		// rots, 3*3 matrix, float
		file_bytes = get_file_bytes(scenes_info->rots[0]);
		scene_data_info->rots_num = file_bytes / sizeof(float);

		// trans, x,y,z --> 3, folat
		file_bytes = get_file_bytes(scenes_info->trans[0]);
		scene_data_info->trans_num = file_bytes / sizeof(float);

		// intrins, 3*3 matrix, float
		file_bytes = get_file_bytes(scenes_info->intrins[0]);
		scene_data_info->intrins_num = file_bytes / sizeof(float);

		scene_data_info->one_sample_show_img_data_size = \
				prepare_data_param->camera_num * prepare_data_param->show_img_w * prepare_data_param->show_img_h * 3;

		scene_data_info->show_img_w = prepare_data_param->show_img_w;
		scene_data_info->show_img_h = prepare_data_param->show_img_h;
		scene_data_info->camera_num = prepare_data_param->camera_num;

		EA_LOG_DEBUG("scene_data_info: \n"
			"raw_img_w: %u, raw_img_h: %d, show_img_w: %d, show_img_h: %d\n"
			"point_num: %u, point_group_num: %d, rots_num: %d, trans_num: %d, intrins_num: %u\n"
			"one_sample_show_img_data_size: %u \n",
			scene_data_info->raw_img_w, scene_data_info->raw_img_h, scene_data_info->show_img_w, scene_data_info->show_img_h,
			scene_data_info->point_num, scene_data_info->point_group_num, scene_data_info->rots_num,
			scene_data_info->trans_num, scene_data_info->intrins_num,
			scene_data_info->one_sample_show_img_data_size
		);
	} while (0);

	return rval;
}


int init_prepare_data(prepare_data_param_t *prepare_data_param)
{
	int rval = 0;
	int i = 0;
	int one_sample_show_img_data_size = 0;
	int one_sample_points_data_size = 0, one_sample_rots_data_size = 0;
	int one_sample_trans_data_size = 0, one_sample_intrins_data_size = 0;
	int max_samples_num_per_scene = prepare_data_param->max_samples_num;
	ea_data_type_t dtype = EA_U8;
	size_t shape[EA_DIM] = {0};

	do {
		EA_LOG_SET_LOCAL(prepare_data_param->log_level);

		memset(&prepare_data_ctx, 0, sizeof(prepare_data_ctx_t));
		prepare_data_ctx.input_w = prepare_data_param->input_dim[EA_W];
		prepare_data_ctx.input_h = prepare_data_param->input_dim[EA_H];
		prepare_data_ctx.camera_num = prepare_data_param->camera_num;
		prepare_data_ctx.max_samples_num_per_scene = prepare_data_param->max_samples_num;

		pthread_mutex_init(&prepare_data_ctx.data_loader_lock, NULL);

		// malloc buffer to store file name
		prepare_data_ctx.scenes_info.front_left = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.front_left != NULL);
		memset(prepare_data_ctx.scenes_info.front_left, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.front_right = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.front_right != NULL);
		memset(prepare_data_ctx.scenes_info.front_right, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.front = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.front != NULL);
		memset(prepare_data_ctx.scenes_info.front, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.back = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.back != NULL);
		memset(prepare_data_ctx.scenes_info.back, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.back_left = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.back_left != NULL);
		memset(prepare_data_ctx.scenes_info.back_left, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.back_right = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.back_right != NULL);
		memset(prepare_data_ctx.scenes_info.back_right, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.point_cloud_show = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.point_cloud_show != NULL);
		memset(prepare_data_ctx.scenes_info.point_cloud_show, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.rots = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.rots != NULL);
		memset(prepare_data_ctx.scenes_info.rots, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.trans = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.trans != NULL);
		memset(prepare_data_ctx.scenes_info.trans, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		prepare_data_ctx.scenes_info.intrins = \
				(char (*)[SCENE_MAX_STRING_LEN])malloc(sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);
		EA_R_ASSERT(prepare_data_ctx.scenes_info.intrins != NULL);
		memset(prepare_data_ctx.scenes_info.intrins, 0, sizeof(char) * max_samples_num_per_scene * SCENE_MAX_STRING_LEN);

		// get all scene in input_path
		EA_R_OK(get_scene_list(prepare_data_param->input_dir, &prepare_data_ctx));
		EA_R_ASSERT(prepare_data_ctx.scene_num > 0);

		// for get file size of one sample
		EA_R_OK(get_scene_sample_list(&prepare_data_ctx.scenes_path_list[0][0], &prepare_data_ctx.scenes_info));
		get_scene_sample_data_info(prepare_data_param, &prepare_data_ctx.scenes_info, &prepare_data_ctx.scene_data_info);

		one_sample_show_img_data_size = prepare_data_ctx.scene_data_info.one_sample_show_img_data_size;
		one_sample_points_data_size = prepare_data_ctx.scene_data_info.point_num;
		one_sample_rots_data_size = prepare_data_ctx.scene_data_info.rots_num;
		one_sample_trans_data_size = prepare_data_ctx.scene_data_info.trans_num;
		one_sample_intrins_data_size = prepare_data_ctx.scene_data_info.intrins_num;

		// malloc buffer
		EA_R_ASSERT(prepare_data_param->input_df.sign == 0 && prepare_data_param->input_df.datasize == 0 \
			&& prepare_data_param->input_df.exp_offset == 0 && prepare_data_param->input_df.exp_bits == 0);
		for (i = 0; i < DATA_BUF_NUM; i ++) {
			prepare_data_ctx.buffer[i].input_img_for_show =
				(uint8_t *)malloc(sizeof(uint8_t) * max_samples_num_per_scene * one_sample_show_img_data_size);
			EA_R_ASSERT(prepare_data_ctx.buffer[i].input_img_for_show != NULL);
			memset(prepare_data_ctx.buffer[i].input_img_for_show, 0, sizeof(uint8_t) * max_samples_num_per_scene * one_sample_show_img_data_size);

			shape[EA_N] = max_samples_num_per_scene * prepare_data_param->camera_num;
			shape[EA_C] = 3;
			shape[EA_H] = prepare_data_param->input_dim[2]; // input_height
			shape[EA_W] = prepare_data_param->input_dim[3]; // input_width
			prepare_data_ctx.buffer[i].input_tensor = ea_tensor_new(dtype, shape, 0);
			EA_R_ASSERT(prepare_data_ctx.buffer[i].input_tensor != NULL);
			memset(ea_tensor_data(prepare_data_ctx.buffer[i].input_tensor), 0, ea_tensor_size(prepare_data_ctx.buffer[i].input_tensor));
			prepare_data_ctx.scene_data_info.one_sample_img_data_size = \
				ea_tensor_size(prepare_data_ctx.buffer[i].input_tensor) / max_samples_num_per_scene;
			prepare_data_ctx.input_pitch = ea_tensor_pitch(prepare_data_ctx.buffer[i].input_tensor);
			EA_R_ASSERT((size_t)prepare_data_ctx.input_pitch == prepare_data_param->input_pitch);
			EA_LOG_DEBUG("one_sample_img_data_size:%d, input_tensor_pitch:%d\n",
				prepare_data_ctx.scene_data_info.one_sample_img_data_size, prepare_data_ctx.input_pitch);

			prepare_data_ctx.buffer[i].point_cloud_for_show =
				(float *)malloc(sizeof(float) * max_samples_num_per_scene * one_sample_points_data_size);
			EA_R_ASSERT(prepare_data_ctx.buffer[i].point_cloud_for_show != NULL);
			memset(prepare_data_ctx.buffer[i].point_cloud_for_show, 0, sizeof(float) * max_samples_num_per_scene * one_sample_points_data_size);

			prepare_data_ctx.buffer[i].rots =
				(float *)malloc(sizeof(float) * max_samples_num_per_scene * one_sample_rots_data_size);
			EA_R_ASSERT(prepare_data_ctx.buffer[i].rots != NULL);
			memset(prepare_data_ctx.buffer[i].rots, 0, sizeof(float) * max_samples_num_per_scene * one_sample_rots_data_size);

			prepare_data_ctx.buffer[i].trans =
				(float *)malloc(sizeof(float) * max_samples_num_per_scene *  one_sample_trans_data_size);
			EA_R_ASSERT(prepare_data_ctx.buffer[i].trans != NULL);
			memset(prepare_data_ctx.buffer[i].trans, 0, sizeof(float) * max_samples_num_per_scene * one_sample_trans_data_size);

			prepare_data_ctx.buffer[i].intrins =
				(float *)malloc(sizeof(float) * max_samples_num_per_scene * one_sample_intrins_data_size);
			EA_R_ASSERT(prepare_data_ctx.buffer[i].intrins != NULL);
			memset(prepare_data_ctx.buffer[i].intrins, 0, sizeof(float) * max_samples_num_per_scene * one_sample_intrins_data_size);

			prepare_data_ctx.buffer[i].ready = 0;
			prepare_data_ctx.buffer[i].load = 1;
			prepare_data_ctx.buffer[i].id = i;
			prepare_data_ctx.buffer[i].state = DATA_BUF_WRITE;
		}
	} while (0);

	return rval;
}

void deinit_prepare_data(void)
{
	int i = 0;

	for (i = 0; i < DATA_BUF_NUM; i ++) {
		if (prepare_data_ctx.buffer[i].input_img_for_show) {
			free(prepare_data_ctx.buffer[i].input_img_for_show);
			prepare_data_ctx.buffer[i].input_img_for_show = NULL;
		}

		if (prepare_data_ctx.buffer[i].input_tensor) {
			ea_tensor_free(prepare_data_ctx.buffer[i].input_tensor);
			prepare_data_ctx.buffer[i].input_tensor = NULL;
		}

		if (prepare_data_ctx.buffer[i].point_cloud_for_show) {
			free(prepare_data_ctx.buffer[i].point_cloud_for_show);
			prepare_data_ctx.buffer[i].point_cloud_for_show = NULL;
		}

		if (prepare_data_ctx.buffer[i].rots) {
			free(prepare_data_ctx.buffer[i].rots);
			prepare_data_ctx.buffer[i].rots = NULL;
		}

		if (prepare_data_ctx.buffer[i].trans) {
			free(prepare_data_ctx.buffer[i].trans);
			prepare_data_ctx.buffer[i].trans = NULL;
		}

		if (prepare_data_ctx.buffer[i].intrins) {
			free(prepare_data_ctx.buffer[i].intrins);
			prepare_data_ctx.buffer[i].intrins = NULL;
		}
	}

	if (prepare_data_ctx.scenes_info.intrins) {
		free(prepare_data_ctx.scenes_info.intrins);
		prepare_data_ctx.scenes_info.intrins = NULL;
	}
	if (prepare_data_ctx.scenes_info.trans) {
		free(prepare_data_ctx.scenes_info.trans);
		prepare_data_ctx.scenes_info.trans = NULL;
	}
	if (prepare_data_ctx.scenes_info.rots) {
		free(prepare_data_ctx.scenes_info.rots);
		prepare_data_ctx.scenes_info.rots = NULL;
	}
	if (prepare_data_ctx.scenes_info.point_cloud_show) {
		free(prepare_data_ctx.scenes_info.point_cloud_show);
		prepare_data_ctx.scenes_info.point_cloud_show = NULL;
	}
	if (prepare_data_ctx.scenes_info.back_right) {
		free(prepare_data_ctx.scenes_info.back_right);
		prepare_data_ctx.scenes_info.back_right = NULL;
	}
	if (prepare_data_ctx.scenes_info.back_left) {
		free(prepare_data_ctx.scenes_info.back_left);
		prepare_data_ctx.scenes_info.back_left = NULL;
	}
	if (prepare_data_ctx.scenes_info.back) {
		free(prepare_data_ctx.scenes_info.back);
		prepare_data_ctx.scenes_info.back = NULL;
	}
	if (prepare_data_ctx.scenes_info.front) {
		free(prepare_data_ctx.scenes_info.front);
		prepare_data_ctx.scenes_info.front = NULL;
	}
	if (prepare_data_ctx.scenes_info.front_right) {
		free(prepare_data_ctx.scenes_info.front_right);
		prepare_data_ctx.scenes_info.front_right = NULL;
	}
	if (prepare_data_ctx.scenes_info.front_left) {
		free(prepare_data_ctx.scenes_info.front_left);
		prepare_data_ctx.scenes_info.front_left = NULL;
	}

	pthread_mutex_destroy(&prepare_data_ctx.data_loader_lock);
}

static int load_float(const char *file_name, float *buf, uint32_t size)
{

	FILE *in = NULL;
	int rval = 0;

	do {
		if ((in = fopen(file_name, "rb")) == NULL) {
			printf("Open %s failed: %s !\n", file_name, strerror(errno));
			rval = -1;
			break;
		}

		if (fread(buf, 4, size, in) != size) {
			printf("Fread input file failed: %s !\n", strerror(errno));
			rval = -1;
			break;
		}
	} while (0);

	if (in) {
		fclose(in);
		in = NULL;
	}

	return rval;
}

static int load_img(const char* file_name, uint8_t *buffer_for_show, uint8_t *buffer_for_inference)
{
	int rval = 0;
	int cropped_h = 0, idx = 0;
	int input_w = prepare_data_ctx.input_w;
	int input_h = prepare_data_ctx.input_h;
	int raw_img_w = prepare_data_ctx.scene_data_info.raw_img_w;
	int raw_img_h = prepare_data_ctx.scene_data_info.raw_img_h;
	int show_img_w = prepare_data_ctx.scene_data_info.show_img_w;
	int show_img_h = prepare_data_ctx.scene_data_info.show_img_h;
	int one_show_img_data_size = show_img_w * show_img_h * 3;
	int input_pitch = prepare_data_ctx.input_pitch;

	do {
		std::string f_name(file_name);
		cv::Mat input_raw_img = cv::imread(f_name); // 704, 396
		// Check that the resolution of input image is the same
		if (input_raw_img.rows != raw_img_h || input_raw_img.cols != raw_img_w) {
			printf("The input raw image is not %dx%d \n", raw_img_w, raw_img_h);
			rval = -1;
			break;
		}

		// for buffer_for_show, 480x270
		cv::Mat show_img;
		cv::resize(input_raw_img, show_img, cv::Size(show_img_w, show_img_h));
		memcpy(buffer_for_show, show_img.data, one_show_img_data_size * sizeof(uint8_t));

		// for inference, 396,704,3 -> 256,704,3 -> 256,768,3 -> 3,256,768
		cropped_h = raw_img_w * input_h / input_w;
		EA_R_ASSERT(raw_img_h >= cropped_h);
		cv::Rect rect(0, (raw_img_h - cropped_h), raw_img_w, cropped_h);

		cv::Mat inf_img;
		cv::resize(input_raw_img(rect), inf_img, cv::Size(input_w, input_h));

		cv::Mat inf_img_padding;
		cv::copyMakeBorder(inf_img, inf_img_padding, 0, 0, 0, (input_pitch - input_w), cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));

		// split channel
		std::vector<cv::Mat> channel_data;
		cv::split(inf_img_padding, channel_data);

		uint8_t *data_ptr = NULL;
		int channel_data_size = inf_img_padding.rows * inf_img_padding.cols; // 256, 768
		EA_R_ASSERT(inf_img_padding.rows == input_h && inf_img_padding.cols == input_pitch);
		// BGR
		for (idx = 0; idx < 3; idx++) {
			data_ptr = buffer_for_inference + channel_data_size * idx;
			memcpy(data_ptr, channel_data[idx].data, channel_data_size);
		}

		// for debug
		// cv::imwrite("img_for_show.jpg", cropped_image);
		// cvtColor(cropped_image, COLOR_BGR2BGR565);
		// ofstream outFile(f, ios::out | ios::binary);
		// outFile.write((char*)buffer_for_inference, channel_data_size*3);
		// outFile.close();
	}while (0);

	return rval;
}

scene_data_info_t *get_prepare_data_info(void)
{
	return &prepare_data_ctx.scene_data_info;
}

scene_buffer_info_t *get_prepare_data_buf(void)
{
	return prepare_data_ctx.buffer;
}

pthread_mutex_t *get_prepare_data_loader_lock(void)
{
	return &prepare_data_ctx.data_loader_lock;
}

extern volatile int bevdet_run_flag;
void *prepare_data(void *arg)
{
	int rval = 0;
	//volatile int bevdet_run_flag = *((volatile int *)arg); // will discards volatile
	(void)arg;
	int i = 0;
	unsigned long start_time = 0;
	scene_buffer_info_t *buffer_0 = &prepare_data_ctx.buffer[0];
	scene_buffer_info_t *buffer_1 = &prepare_data_ctx.buffer[1];
	scene_buffer_info_t *buffer = NULL;
	int scene_num = prepare_data_ctx.scene_num;
	int scene_index = 0;
	scene_info_t *scene_info = &prepare_data_ctx.scenes_info;
	uint8_t *input_img_buf = NULL;
	int camera_num = prepare_data_ctx.camera_num;

	uint32_t one_sample_show_img_data_size = prepare_data_ctx.scene_data_info.one_sample_show_img_data_size;
	uint32_t one_sample_img_data_size = prepare_data_ctx.scene_data_info.one_sample_img_data_size;
	uint32_t one_sample_points_data_size = prepare_data_ctx.scene_data_info.point_num;
	uint32_t one_sample_rots_data_size = prepare_data_ctx.scene_data_info.rots_num;
	uint32_t one_sample_trans_data_size = prepare_data_ctx.scene_data_info.trans_num;
	uint32_t one_sample_intrins_data_size = prepare_data_ctx.scene_data_info.intrins_num;

	while (bevdet_run_flag) {
		if (buffer_0->state == DATA_BUF_WRITE) {
			buffer = buffer_0;
		} else if (buffer_1->state == DATA_BUF_WRITE) {
			buffer = buffer_1;
		} else {
			continue;
		}

		start_time = ea_gettime_us();
		// get scene_sample in one scene
		EA_R_OK(get_scene_sample_list(&prepare_data_ctx.scenes_path_list[scene_index][0], scene_info));

		buffer->sample_num = scene_info->sample_num;
		input_img_buf = (uint8_t *)ea_tensor_data(buffer->input_tensor);
		for (i = 0; i < scene_info->sample_num; i++) {
			// load image
			load_img(scene_info->front_left[i],
				buffer->input_img_for_show + i * one_sample_show_img_data_size + 0 * (one_sample_show_img_data_size / camera_num),
				input_img_buf + i * one_sample_img_data_size + 0 * (one_sample_img_data_size / camera_num));
			load_img(scene_info->front[i],
				buffer->input_img_for_show + i * one_sample_show_img_data_size + 1 * (one_sample_show_img_data_size / camera_num),
				input_img_buf + i * one_sample_img_data_size + 1 * (one_sample_img_data_size / camera_num));
			load_img(scene_info->front_right[i],
				buffer->input_img_for_show + i * one_sample_show_img_data_size + 2 * (one_sample_show_img_data_size / camera_num),
				input_img_buf + i * one_sample_img_data_size + 2 * (one_sample_img_data_size / camera_num));
			load_img(scene_info->back_left[i],
				buffer->input_img_for_show + i * one_sample_show_img_data_size + 3 * (one_sample_show_img_data_size / camera_num),
				input_img_buf + i * one_sample_img_data_size + 3 * (one_sample_img_data_size / camera_num));
			load_img(scene_info->back[i],
				buffer->input_img_for_show + i * one_sample_show_img_data_size + 4 * (one_sample_show_img_data_size / camera_num),
				input_img_buf + i * one_sample_img_data_size + 4 * (one_sample_img_data_size / camera_num));
			load_img(scene_info->back_right[i],
				buffer->input_img_for_show + i * one_sample_show_img_data_size + 5 * (one_sample_show_img_data_size / camera_num),
				input_img_buf + i * one_sample_img_data_size + 5 * (one_sample_img_data_size / camera_num));

			// load matrix
			load_float(scene_info->point_cloud_show[i],
				buffer->point_cloud_for_show + i * one_sample_points_data_size, one_sample_points_data_size);
			load_float(scene_info->rots[i],
				buffer->rots + i * one_sample_rots_data_size, one_sample_rots_data_size);
			load_float(scene_info->trans[i],
				buffer->trans + i * one_sample_trans_data_size, one_sample_trans_data_size);
			load_float(scene_info->intrins[i],
				buffer->intrins + i * one_sample_intrins_data_size, one_sample_intrins_data_size);

			if (!bevdet_run_flag) {
				return (void *)(unsigned long)rval;
			}
		}
		EA_R_OK(ea_tensor_sync_cache(buffer->input_tensor, EA_CPU, EA_VP));
		EA_LOG_DEBUG("Prepare scene data time: %lu us\n", ea_gettime_us() - start_time);


		pthread_mutex_lock(&prepare_data_ctx.data_loader_lock);
		buffer->state = DATA_BUF_READ;
		pthread_mutex_unlock(&prepare_data_ctx.data_loader_lock);

		scene_index++;
		if (scene_index == scene_num) {  // LOOP TO READ scene_dir
			scene_index = 0;
		}
	}

	return (void *)(unsigned long)rval;
}

