/*******************************************************************************
 * test_bevdet.c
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
#include <ctype.h>
#include <wchar.h>
#include <signal.h>
#include <unistd.h>
#include <getopt.h>
#include <fcntl.h>
#include <dirent.h>
#include <errno.h>
#include <pthread.h>

#include "eazyai.h"
#include "eazyai_inf.h"
#include "bevdet_get_lua_cfg.h"
#include "bevdet_prepare_data.h"
#include "bevdet_draw.h"


typedef struct bevdet_ctx_s {
	char input_dir[EA_BEVDET_MAX_STR_LEN];

	bevdet_get_lua_ctx_t *get_lua_ctx;
	char cfg_lua_file[EA_BEVDET_MAX_STR_LEN];

	float score_threshold;
	int show_img_w;
	int show_img_h;
	int max_samples_num;

	int fb_id;
	int log_level;
	ea_bevdet_params_t inf_params;
	ea_bevdet_t *inf_ctx;
	prepare_data_param_t prepare_data_param;
	scene_data_info_t *prepare_data_info;
} bevdet_ctx_t;


static bevdet_ctx_t bevdet_ctx;
volatile int bevdet_run_flag = 1;

EA_LOG_DEFINE_LOCAL_IN_FILE(EA_LOG_LEVEL_NOTICE);


enum bevdet_numeric_short_options {
	POOL_DEPTH_INDICES_FILE,
	POOL_FEATURE_INDICES_FILE,
	POOL_GROUP_HEIGHT_FILE,
};


#define NO_ARG		0
#define HAS_ARG		1
static struct option long_options[] = {
	{"input_dir", HAS_ARG, 0, 'i'},
	{"backbone_model", HAS_ARG, 0, 'b'},
	{"pool_model", HAS_ARG, 0, 'p'},
	{"head_model", HAS_ARG, 0, 'a'},

	{"pool_depth_indices", HAS_ARG, 0, POOL_DEPTH_INDICES_FILE},
	{"pool_feature_indices", HAS_ARG, 0, POOL_FEATURE_INDICES_FILE},
	{"pool_group_height", HAS_ARG, 0, POOL_GROUP_HEIGHT_FILE},

	{"threshold", HAS_ARG, 0, 't'},
	{"cfg_lua_file", HAS_ARG, 0, 'u'},
	{"show_img_res", HAS_ARG, 0, 's'},
	{"fb_id", HAS_ARG, 0, 'f'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"max_sample", HAS_ARG, 0, 'm'},

	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0}
};

static const char *short_options = "i:b:p:a:t:u:s:f:l:m:h";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tPath to folder containing input data."},
	{"", "\tSpecify the path of backbone model."},
	{"", "\t\tSpecify the path of pool model."},
	{"", "\t\tSpecify the path of head model."},

	{"", "\tSpecify the path of pool_depth_indices."},
	{"", "Specify the path of pool_feature_indices."},
	{"", "\tSpecify the path of pool_group_height."},

	{"", "\t\tSpecify the threshold."},
	{"", "\tSpecify the lua file."},
	{"", "\tSpecify the resolution of show_img, default is: 480,270."},
	{"", "\t\tSpecify the framebuffer id."},
	{"", "\t\tSpecify the log_level."},
	{"", "\t\tSpecify the maximum number of samples to load for each scene."},

	{"", "\t\tPrint help info."},
};

static void usage(void)
{
	const char *itself = "BEVDet";
	uint32_t i = 0;

	printf("%s usage:\n", itself);
	for (i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; i++) {
		if (isalpha(long_options[i].val))
			printf("-%c ", long_options[i].val);
		else
			printf("   ");
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0)
			printf(" [%s]", hint[i].arg);
		printf("\t%s\n", hint[i].str);
	}

	printf("\nExample:\n"
		   "  test_bevdet -i inputs/ -b cavalry_backbone.bin -p cavalry_pool.bin -a cavalry_head.bin -u bevdet.lua\n"
	);
}

static int parse_param(int argc, char **argv, bevdet_ctx_t *bevdet_ctx)
{
	int rval = 0;
	int ch;
	int option_index = 0;
	int value;
	float fvalue = 0.0f;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("input_dir is empty\n");
					rval = -1;
					break;
				}

				if (value >= EA_BEVDET_MAX_STR_LEN) {
					printf("input_dir should be no more than %d characters, %s\n", EA_BEVDET_MAX_STR_LEN, optarg);
					rval = -1;
					break;
				}

				snprintf(bevdet_ctx->input_dir, sizeof(bevdet_ctx->input_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(bevdet_ctx->input_dir, "/", EA_BEVDET_MAX_STR_LEN - strlen(bevdet_ctx->input_dir) - 1);
				}
				break;
			case 'b':
				value = strlen(optarg);
				if (value == 0) {
					printf("backbone model path is empty\n");
					rval = -1;
					break;
				}

				if (value >= EA_BEVDET_MAX_STR_LEN) {
					printf("backbone model path should be no more than %d characters, %s\n", EA_BEVDET_MAX_STR_LEN, optarg);
					rval = -1;
					break;
				}

				snprintf(bevdet_ctx->inf_params.backbone_model_path, EA_BEVDET_MAX_STR_LEN, "%s", optarg);
				break;
			case 'p':
				value = strlen(optarg);
				if (value == 0) {
					printf("pool model path is empty\n");
					rval = -1;
					break;
				}

				if (value >= EA_BEVDET_MAX_STR_LEN) {
					printf("pool model path should be no more than %d characters, %s\n", EA_BEVDET_MAX_STR_LEN, optarg);
					rval = -1;
					break;
				}

				snprintf(bevdet_ctx->inf_params.pool_model_path, EA_BEVDET_MAX_STR_LEN, "%s", optarg);
				break;
			case 'a':
				value = strlen(optarg);
				if (value == 0) {
					printf("head model path is empty\n");
					rval = -1;
					break;
				}

				if (value >= EA_BEVDET_MAX_STR_LEN) {
					printf("head model path should be no more than %d characters, %s\n", EA_BEVDET_MAX_STR_LEN, optarg);
					rval = -1;
					break;
				}

				snprintf(bevdet_ctx->inf_params.head_model_path, EA_BEVDET_MAX_STR_LEN, "%s", optarg);
				break;
			case 't':
				fvalue = atof(optarg);
				bevdet_ctx->inf_params.score_threshold = fvalue;
				break;
			case POOL_DEPTH_INDICES_FILE:
				value = strlen(optarg);
				if (value == 0) {
					printf("pool_depth_indices path is empty\n");
					rval = -1;
					break;
				}

				if (value >= EA_BEVDET_MAX_STR_LEN) {
					printf("pool_depth_indices path should be no more than %d characters, %s\n", EA_BEVDET_MAX_STR_LEN, optarg);
					rval = -1;
					break;
				}

				snprintf(bevdet_ctx->inf_params.pool_depth_indices_path, EA_BEVDET_MAX_STR_LEN, "%s", optarg);
				break;
			case POOL_FEATURE_INDICES_FILE:
				value = strlen(optarg);
				if (value == 0) {
					printf("pool_feature_indices path is empty\n");
					rval = -1;
					break;
				}

				if (value >= EA_BEVDET_MAX_STR_LEN) {
					printf("pool_feature_indices path should be no more than %d characters, %s\n", EA_BEVDET_MAX_STR_LEN, optarg);
					rval = -1;
					break;
				}

				snprintf(bevdet_ctx->inf_params.pool_feature_indices_path, EA_BEVDET_MAX_STR_LEN, "%s", optarg);
				break;
			case POOL_GROUP_HEIGHT_FILE:
				value = strlen(optarg);
				if (value == 0) {
					printf("pool_group_height path is empty\n");
					rval = -1;
					break;
				}

				if (value >= EA_BEVDET_MAX_STR_LEN) {
					printf("pool_group_height path should be no more than %d characters, %s\n", EA_BEVDET_MAX_STR_LEN, optarg);
					rval = -1;
					break;
				}

				snprintf(bevdet_ctx->inf_params.pool_group_height_path, EA_BEVDET_MAX_STR_LEN, "%s", optarg);
				break;
			case 'u':
				value = strlen(optarg);
				if (value == 0) {
					printf("lua file is empty\n");
					rval = -1;
					break;
				}

				if (value >= EA_BEVDET_MAX_STR_LEN) {
					printf("cfg lua file should be no more than %d characters, %s\n", EA_BEVDET_MAX_STR_LEN, optarg);
					rval = -1;
					break;
				}

				snprintf(bevdet_ctx->cfg_lua_file, sizeof(bevdet_ctx->cfg_lua_file), "%s", optarg);
				break;
			case 's':
				value = sscanf(optarg, "%d,%d",
					&(bevdet_ctx->show_img_w), &(bevdet_ctx->show_img_h));
				if (value != 2) {
					printf("show_img_res parameters are wrong, %s\n", optarg);
					rval = EA_FAIL;
					break;
				}
				EA_R_ASSERT(bevdet_ctx->show_img_w > 0 && bevdet_ctx->show_img_h > 0);
				break;
			case 'f':
				bevdet_ctx->fb_id = atoi(optarg);
				if (bevdet_ctx->fb_id < 0) {
					printf("fb id is wrong, %s\n", optarg);
					rval = -1;
					break;
				}
				break;
			case 'l':
				bevdet_ctx->log_level = atoi(optarg);
				if (bevdet_ctx->log_level < EA_LOG_LEVEL_NONE || bevdet_ctx->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log level is wrong, %d\n", bevdet_ctx->log_level);
					return -1;
				}
				break;
			case 'm':
				bevdet_ctx->max_samples_num = atoi(optarg);
				if (bevdet_ctx->max_samples_num < 0) {
					printf("max_samples_num is wrong, %d\n", bevdet_ctx->max_samples_num);
					return -1;
				}
				break;

			default:
				printf("unknown option found: %d, %c\n", ch, ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, bevdet_ctx_t *bevdet_ctx)
{
	int rval = 0;

	memset(bevdet_ctx, 0, sizeof(bevdet_ctx_t));

	bevdet_ctx->fb_id = 2; // for cv72
	bevdet_ctx->log_level = EA_LOG_LEVEL_NOTICE;
	bevdet_ctx->show_img_w = 480;
	bevdet_ctx->show_img_h = 270;
	bevdet_ctx->max_samples_num = 41;
	bevdet_ctx->inf_params.score_threshold = 0.3f;
	snprintf(bevdet_ctx->inf_params.pool_depth_indices_path, EA_BEVDET_MAX_STR_LEN,
		"%s", "inputs/apl_indices/depth_indices_uint8.bin");
	snprintf(bevdet_ctx->inf_params.pool_feature_indices_path, EA_BEVDET_MAX_STR_LEN,
		"%s", "inputs/apl_indices/feature_indices_uint16.bin");
	snprintf(bevdet_ctx->inf_params.pool_group_height_path, EA_BEVDET_MAX_STR_LEN,
		"%s", "inputs/apl_indices/group_height_uint16.bin");

	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			rval = parse_param(argc, argv, bevdet_ctx);
			if (rval < 0) {
				break;
			}
		}

		EA_LOG_SET_LOCAL(bevdet_ctx->log_level);

		EA_LOG_NOTICE("BEVDet parameters:\n");
		EA_LOG_NOTICE("\tinput_dir path: %s\n", bevdet_ctx->input_dir);
		EA_LOG_NOTICE("\tcfg_lua_file path: %s\n", bevdet_ctx->cfg_lua_file);
		EA_LOG_NOTICE("\tshow_img_res: %dx%d\n", bevdet_ctx->show_img_w, bevdet_ctx->show_img_h);
		EA_LOG_NOTICE("\tbevdet_backbone_model path: %s\n", bevdet_ctx->inf_params.backbone_model_path);
		EA_LOG_NOTICE("\tbevdet_pool_model path: %s\n", bevdet_ctx->inf_params.pool_model_path);
		EA_LOG_NOTICE("\tbevdet_head_model path: %s\n", bevdet_ctx->inf_params.head_model_path);

		EA_LOG_NOTICE("\tbevdet_pool_depth_indices_path: %s\n", bevdet_ctx->inf_params.pool_depth_indices_path);
		EA_LOG_NOTICE("\tbevdet_pool_feature_indices_path: %s\n", bevdet_ctx->inf_params.pool_feature_indices_path);
		EA_LOG_NOTICE("\tbevdet_pool_group_height_path: %s\n", bevdet_ctx->inf_params.pool_group_height_path);

		EA_LOG_NOTICE("\tfb_id: %d\n", bevdet_ctx->fb_id);
		EA_LOG_NOTICE("\tscore_threshold: %f\n", bevdet_ctx->inf_params.score_threshold);
		EA_LOG_NOTICE("\tmax_samples_num for each scene: %d\n", bevdet_ctx->max_samples_num);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", bevdet_ctx->log_level);
	} while (0);

	return rval;
}

static int cv_env_init(void)
{
	int rval = 0;
	int features = 0;

	do {
		features = EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_NNCTRL;

		RVAL_OK(ea_env_open(features));

		ea_utils_env_callbacks_register();
	} while(0);

	if (rval < 0) {
		ea_env_close();
	}

	return rval;
}

static void cv_env_deinit(void)
{
	ea_env_close();
}

static int bevdet_init(bevdet_ctx_t *bevdet_ctx)
{
	int rval = 0;

	do {
		// env
		EA_R_OK(cv_env_init());

		// get config from lua
		EA_R_ASSERT(bevdet_ctx->cfg_lua_file != NULL && strlen(bevdet_ctx->cfg_lua_file) != 0);
		bevdet_ctx->get_lua_ctx = get_lua_cfg_new(bevdet_ctx->cfg_lua_file, bevdet_ctx->log_level);
		EA_R_ASSERT(bevdet_ctx->get_lua_ctx != NULL);

		EA_R_OK(run_get_lua_cfg(bevdet_ctx->get_lua_ctx, &bevdet_ctx->inf_params.bevdet_cfg));

		// inference
		bevdet_ctx->inf_params.log_level = bevdet_ctx->log_level;
		bevdet_ctx->inf_ctx = ea_bevdet_init(&bevdet_ctx->inf_params);
		EA_R_ASSERT(bevdet_ctx->inf_ctx != NULL);

		// prepare_data
		bevdet_ctx->prepare_data_param.input_dir = bevdet_ctx->input_dir;
		bevdet_ctx->prepare_data_param.show_img_w = bevdet_ctx->show_img_w;
		bevdet_ctx->prepare_data_param.show_img_h = bevdet_ctx->show_img_h;
		bevdet_ctx->prepare_data_param.log_level = bevdet_ctx->log_level;
		bevdet_ctx->prepare_data_param.max_samples_num = bevdet_ctx->max_samples_num;
		bevdet_ctx->prepare_data_param.input_dim[0] = bevdet_ctx->inf_ctx->backbone.input_dim[0];
		bevdet_ctx->prepare_data_param.input_dim[1] = bevdet_ctx->inf_ctx->backbone.input_dim[1];
		bevdet_ctx->prepare_data_param.input_dim[2] = bevdet_ctx->inf_ctx->backbone.input_dim[2];
		bevdet_ctx->prepare_data_param.input_dim[3] = bevdet_ctx->inf_ctx->backbone.input_dim[3];
		bevdet_ctx->prepare_data_param.input_pitch = bevdet_ctx->inf_ctx->backbone.input_pitch;
		bevdet_ctx->prepare_data_param.input_df = bevdet_ctx->inf_ctx->backbone.input_df;
		bevdet_ctx->prepare_data_param.camera_num = bevdet_ctx->inf_ctx->backbone.camera_num;
		EA_R_OK(init_prepare_data(&bevdet_ctx->prepare_data_param));
		bevdet_ctx->prepare_data_info = get_prepare_data_info();

		// draw
		ea_bevdet_cfg_t *bevdet_cfg = &bevdet_ctx->inf_params.bevdet_cfg;
		draw_params_t draw_params = {0};
		draw_params.log_level = bevdet_ctx->log_level;
		draw_params.src_width = bevdet_cfg->src_width;
		draw_params.src_height = bevdet_cfg->src_height;
		draw_params.camera_num = bevdet_cfg->camera_num;
		draw_params.bbox_coder_post_center_range_x_min = bevdet_cfg->bbox_coder_post_center_range_x_min;
		draw_params.bbox_coder_post_center_range_x_max = bevdet_cfg->bbox_coder_post_center_range_x_max;
		draw_params.bbox_coder_post_center_range_y_min = bevdet_cfg->bbox_coder_post_center_range_y_min;
		draw_params.bbox_coder_post_center_range_y_max = bevdet_cfg->bbox_coder_post_center_range_y_max;
		draw_params.bbox_coder_post_center_range_z_min = bevdet_cfg->bbox_coder_post_center_range_z_min;
		draw_params.bbox_coder_post_center_range_z_max = bevdet_cfg->bbox_coder_post_center_range_z_max;
		EA_R_OK(init_vout_drawer(bevdet_ctx->fb_id, &draw_params, bevdet_ctx->prepare_data_info));
	} while (0);

	return rval;
}

static void bevdet_deinit(bevdet_ctx_t *bevdet_ctx)
{
	deinit_vout_drawer();
	deinit_prepare_data();
	if (bevdet_ctx->inf_ctx) {
		ea_bevdet_deinit(bevdet_ctx->inf_ctx);
	}
	get_lua_cfg_free(bevdet_ctx->get_lua_ctx);
	cv_env_deinit();

	EA_LOG_NOTICE("BEVDet deinit\n");
}

static int bevdet_run_loop(bevdet_ctx_t *bevdet_ctx)
{
	int rval = 0;
	unsigned long start_time = 0;
	unsigned long inf_time = 0;
	unsigned long post_time = 0;
	unsigned long copy_start_time = 0;
	unsigned long end_time = 0;
	unsigned long loop_time = 0;
	unsigned long sum_time = 0;
	unsigned long loop = 40;
	unsigned long loop_cnt = 0;

	ea_tensor_t *input_tensor = NULL;
	uint8_t *imgs_for_show = NULL;
	float *cam2ego_trans = NULL;
	float *cam2ego_rots = NULL;
	float *camera2image = NULL;
	float *point_cloud = NULL;

	ea_bevdet_result_t bevdet_inf_result;
	memset(&bevdet_inf_result, 0, sizeof(ea_bevdet_result_t));

	// prepare data info
	uint32_t one_sample_show_img_data_size = bevdet_ctx->prepare_data_info->one_sample_show_img_data_size;
	uint32_t one_sample_points_data_size = bevdet_ctx->prepare_data_info->point_num;
	uint32_t one_sample_rots_data_size = bevdet_ctx->prepare_data_info->rots_num;
	uint32_t one_sample_trans_data_size = bevdet_ctx->prepare_data_info->trans_num;
	uint32_t one_sample_intrins_data_size = bevdet_ctx->prepare_data_info->intrins_num;
	int camera_num = bevdet_ctx->prepare_data_info->camera_num;

	// prepare data thread
	pthread_mutex_t *data_loader_lock_p = get_prepare_data_loader_lock();
	pthread_t th_load_data;
	pthread_create(&th_load_data, NULL, prepare_data, NULL);  //&bevdet_run_flag
	printf("    [Notice]: Loading data ");

	scene_buffer_info_t *data_buf = get_prepare_data_buf();
	scene_buffer_info_t *buffer_0 = &data_buf[0];
	scene_buffer_info_t *buffer_1 = &data_buf[1];
	scene_buffer_info_t *buffer_in_use = buffer_0;
	int sample_used = 0;
	// Only for first time, ensure that the data has been loaded into buffer_0 before starting run
	while (buffer_in_use->state != DATA_BUF_READ){
		printf(". "); fflush(stdout);
		usleep(500000);

		if (!bevdet_run_flag) {
			pthread_join(th_load_data, NULL);
			return 0;
		}
		continue;
	}
	printf("\n");

	// draw result thread
	int draw_result_ret = 0;
	pthread_mutex_t *draw_result_lock_p = get_draw_result_lock();
	pthread_cond_t *read_draw_buf_cond_p = get_read_draw_buf_cond();
	bevdet_draw_info_t *draw_info = get_bevdet_draw_info();
	draw_info->write_draw_buf_flag = 1;
	pthread_t th_draw_result;
	pthread_create(&th_draw_result, NULL, draw_result_func, NULL);

	EA_LOG_NOTICE("Start running\n");
	while (bevdet_run_flag) {
		// If the scene in the current buffer has finished running,
		// check if the other buffer is ready. Once it is ready, switch to it. If it is not ready, run again
		start_time = ea_gettime_us();
		if (sample_used == buffer_in_use->sample_num) {
			EA_LOG_DEBUG("buffer [%d] is run out\n", buffer_in_use->id);
			if (buffer_in_use->id == 0) {
				if(buffer_1->state == DATA_BUF_READ) {
					buffer_in_use = buffer_1;
					EA_LOG_DEBUG("switch to buffer_1\n");
					pthread_mutex_lock(data_loader_lock_p);
					buffer_0->state = DATA_BUF_WRITE;
					pthread_mutex_unlock(data_loader_lock_p);
				}
			} else if (buffer_in_use->id == 1) {
				if (buffer_0->state == DATA_BUF_READ){
					buffer_in_use = buffer_0;
					EA_LOG_DEBUG("switch to buffer_0\n");
					pthread_mutex_lock(data_loader_lock_p);
					buffer_1->state = DATA_BUF_WRITE;
					pthread_mutex_unlock(data_loader_lock_p);
				}
			}
			// Switch or not, still need to reset the count
			sample_used = 0;
		}

		input_tensor = ea_tensor_new_from_other_sub(buffer_in_use->input_tensor,
			sample_used * camera_num, (sample_used + 1) * camera_num);
		EA_R_ASSERT(input_tensor != NULL);
		imgs_for_show = buffer_in_use->input_img_for_show + sample_used * one_sample_show_img_data_size;
		point_cloud = buffer_in_use->point_cloud_for_show + sample_used * one_sample_points_data_size;
		cam2ego_rots = buffer_in_use->rots + sample_used * one_sample_rots_data_size;
		cam2ego_trans = buffer_in_use->trans + sample_used * one_sample_trans_data_size;
		camera2image = buffer_in_use->intrins + sample_used * one_sample_intrins_data_size;

		sample_used ++;

		memset(&bevdet_inf_result, 0, sizeof(ea_bevdet_result_t));
		EA_R_OK(ea_bevdet_inf(bevdet_ctx->inf_ctx, input_tensor, &bevdet_inf_result));

		inf_time = bevdet_inf_result.inf_cvflow_time;
		post_time = bevdet_inf_result.inf_arm_time;
		if (input_tensor) {
			ea_tensor_free(input_tensor);
			input_tensor = NULL;
		}

		copy_start_time = ea_gettime_us();
		// For draw result
		// 1. If got lock, draw_thread is waitting, copy result to draw_buf and send a signal to start draw
		// 2. If the lock cannot be obtained, it indicates that draw_thread is drawing result,
		// not blocking, continue the loop
		draw_result_ret = pthread_mutex_trylock(draw_result_lock_p);
		if(EBUSY == draw_result_ret) {
			//The mutex could not be acquired because it was already locked.
		} else {
			draw_info->inf_time = inf_time;
			draw_info->postproc_time = post_time;
			draw_info->bevdet_det_num = bevdet_inf_result.det_num;
			memcpy(draw_info->final_results, bevdet_inf_result.pred_box, sizeof(ea_bevdet_box_t) * bevdet_inf_result.det_num);

			memcpy(draw_info->imgs_for_show, imgs_for_show, one_sample_show_img_data_size * sizeof(uint8_t));
			memcpy(draw_info->point_cloud, point_cloud, one_sample_points_data_size * sizeof(float));
			memcpy(draw_info->cam2ego_rots, cam2ego_rots, one_sample_rots_data_size * sizeof(float));
			memcpy(draw_info->cam2ego_trans, cam2ego_trans, one_sample_trans_data_size * sizeof(float));
			memcpy(draw_info->camera2image, camera2image, one_sample_intrins_data_size * sizeof(float));

			draw_info->write_draw_buf_flag = 0;
			pthread_cond_signal(read_draw_buf_cond_p);
			pthread_mutex_unlock(draw_result_lock_p);
		}
		EA_LOG_DEBUG("Copy data for draw time: %lu us, bevdet_det_num: %d\n",
			ea_gettime_us() - copy_start_time, bevdet_inf_result.det_num);

		// Calculate time
		end_time = ea_gettime_us();
		loop_time = end_time - start_time;
		EA_LOG_DEBUG("Loop time: %lu us, inference: %lu us, postproc: %lu us\n", loop_time, inf_time, post_time);
		loop_cnt ++;
		sum_time += loop_time;
		if (loop_cnt % loop == 0) {
			EA_LOG_NOTICE("Loop time: %lu us, FPS: %.2f\n", sum_time / loop, (float)1000000 * loop / sum_time);
			loop_cnt = 0;
			sum_time = 0;
		}
	}

	EA_LOG_NOTICE("Shutting down prepare_data thread\n");
	pthread_join(th_load_data, NULL);

	EA_LOG_NOTICE("Shutting down draw_result thread\n");
	pthread_mutex_lock(draw_result_lock_p); // Avoid blocking in pthread_cond_wait() in draw_thread.
	draw_info->write_draw_buf_flag = 0;
	pthread_cond_signal(read_draw_buf_cond_p);
	pthread_mutex_unlock(draw_result_lock_p);
	pthread_join(th_draw_result, NULL);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	bevdet_run_flag = 0;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&bevdet_ctx, 0, sizeof(bevdet_ctx_t));

	do {
		rval = init_param(argc, argv, &bevdet_ctx);
		if (rval < 0) {
			break;
		}

		EA_R_OK(bevdet_init(&bevdet_ctx));
		EA_R_OK(bevdet_run_loop(&bevdet_ctx));
	} while (0);

	bevdet_deinit(&bevdet_ctx);

	return rval;
}


