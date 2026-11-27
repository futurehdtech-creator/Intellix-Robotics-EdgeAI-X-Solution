/*******************************************************************************
 * test_eazyai.c
 *
 * History:
 *  2022/06/28  - [Yang Cao] created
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
#include <sys/stat.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>

#include <eazyai.h>
#include <nn_arm.h>

#include "nn_common.h"
#include "params_parser.h"
#include "file_parser.h"

#include "nn_input.h"
#include "nn_preprocess.h"
#include "nn_inference.h"
#include "nn_postprocess.h"
#include "nn_show_results.h"
#include "utils.h"
#include "test_eazyai_params.h"
#include "test_eazyai.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static char *file_extension[FILE_NUM] = {
	"bin",
	"jpg",
	"jpeg",
	"png"
};

static test_eazyai_ctx_t ctx;

int cv_env_init(test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;
	int features;
	char *p_str = NULL;
	char *ptr = NULL;
	int len = 0;
	char str[MAX_STR_LEN + 1];
	int device = -1;
	int i = 0;

	do {
		features = EA_ENV_ENABLE_CAVALRY | EA_ENV_ENABLE_NNCTRL;

		if (params->mode == RUN_MODE_LIVE) {
			if (params->prep_device_id == EA_VP) {
				features |= EA_ENV_ENABLE_VPROC;
			}
			features |= EA_ENV_ENABLE_IAV;
			if (params->out_type_map & NN_OUT_DST_VOUT) {
				features |= EA_ENV_ENABLE_OSD_VOUT;
			} else {
				features |= EA_ENV_ENABLE_OSD_STREAM;
			}
		}

		if (params->mode == RUN_MODE_FILE) {
			for (i = 0; i < params->multi_in_num; i++) {
				device = -1;
				p_str = &(params->multi_in_params[i][0]);
				while ((ptr = strchr(p_str, '|')) != NULL) {
					memset(str, 0, MAX_STR_LEN + 1);
					len = ptr - p_str;
					RVAL_ASSERT(len > 0);
					strncpy(str, p_str, len);
					RVAL_OK(parse_device_info(&device, str));
					if (device == EA_VP) {
						features |= EA_ENV_ENABLE_VPROC;
						break;
					}
					p_str = ptr + 1;
				}
				if (device == EA_VP) {
					break;
				}
				RVAL_ASSERT(strlen(p_str) > 0);
				strncpy(str, p_str, len);
				RVAL_OK(parse_device_info(&device, str));
				if (device == EA_VP) {
					features |= EA_ENV_ENABLE_VPROC;
					break;
				}
			}
		}

		RVAL_OK(ea_env_open(features));

	} while (0);

	return rval;
}

void cv_env_deinit()
{
	ea_env_close();
}

int in_file_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params, nn_in_file_params_t *in_params)
{
	int rval = EA_SUCCESS;
	char str[MAX_STR_LEN + 1];
	char *ptr = NULL;
	char *p_str = NULL;
	int i, len;
	struct stat s_buf;

	do {
		memset(in_params, 0, sizeof(*in_params));

		for (i = 0; i < params->multi_in_num; i++) {
			p_str = &(params->multi_in_params[i][0]);
			while ((ptr = strchr(p_str, '|')) != NULL) {
				memset(str, 0, MAX_STR_LEN + 1);
				len = ptr - p_str;
				RVAL_ASSERT(len > 0);
				strncpy(str, p_str, len);
				RVAL_OK(parse_input_info(in_params->port_name[i], in_params->in_dir[i], str));
				RVAL_OK(parse_file_type((int *)&(in_params->file_type[i]), str));
				p_str = ptr + 1;
			}
			RVAL_ASSERT(strlen(p_str) > 0);
			strncpy(str, p_str, MAX_STR_LEN);
			RVAL_OK(parse_input_info(in_params->port_name[i], in_params->in_dir[i], str));
			RVAL_OK(parse_file_type((int *)&(in_params->file_type[i]), str));
			stat(in_params->in_dir[i], &s_buf);
			if (S_ISDIR(s_buf.st_mode) != 1) {
				ctx->in_single_raw_file = 1;
			}
		}
		in_params->multi_in_num = params->multi_in_num;

		ctx->in_ctx = nn_in_file_init(in_params);
		RVAL_ASSERT(ctx->in_ctx != NULL);
	} while (0);

	return rval;
}

void in_file_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	if (ctx->in_ctx != NULL && params != NULL) {
		nn_in_file_deinit(ctx->in_ctx);
		ctx->in_ctx = NULL;
	}
}

int in_live_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params, nn_in_live_params_t *in_params)
{
	int rval = EA_SUCCESS;
	do {
		memset(in_params, 0, sizeof(*in_params));
		in_params->canvas_id = params->canvas_id;
		in_params->pyramid[0] = params->pyramid[0];
		in_params->pyramid[1] = params->pyramid[1];
		in_params->in_type_map = params->in_type_map;
		ctx->in_ctx = nn_in_live_init(in_params);
		RVAL_ASSERT(ctx->in_ctx != NULL);
	} while (0);
	return rval;
}

void in_live_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	if (ctx->in_ctx != NULL && params != NULL) {
		nn_in_live_deinit(ctx->in_ctx);
		ctx->in_ctx = NULL;
	}
}

int preprocess_file_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
	nn_prep_params_t *preproc_params, nn_in_file_params_t *in_params)
{
	int rval = EA_SUCCESS;
	char str[MAX_STR_LEN + 1];
	char *ptr = NULL;
	char *p_str = NULL;
	int i, len;
	int *x, *y, *h, *w, *color;

	do {
		memset(preproc_params, 0, sizeof(*preproc_params));

		memcpy(preproc_params->port_name, in_params->port_name, sizeof(preproc_params->port_name));
		preproc_params->multi_in_num = params->multi_in_num;
		preproc_params->log_level = params->log_level;
		for (i = 0; i < params->multi_in_num; i++) {
			preproc_params->device[i] = EA_CPU;
			p_str = &(params->multi_in_params[i][0]);
			while ((ptr = strchr(p_str, '|')) != NULL) {
				memset(str, 0, MAX_STR_LEN + 1);
				len = ptr - p_str;
				RVAL_ASSERT(len > 0);
				strncpy(str, p_str, len);
				x = &(preproc_params->roi[i].x);
				y = &(preproc_params->roi[i].y);
				h = &(preproc_params->roi[i].h);
				w = &(preproc_params->roi[i].w);
				RVAL_OK(parse_roi_info(x, y, h, w, str));
				color = (int *)&(preproc_params->out_color_format[i]);
				RVAL_OK(parse_color_type(color, str));
				RVAL_OK(parse_device_info((int *)&preproc_params->device[i], str));
				p_str = ptr + 1;
			}
			RVAL_ASSERT(strlen(p_str) > 0);
			strncpy(str, p_str, MAX_STR_LEN);
			x = &(preproc_params->roi[i].x);
			y = &(preproc_params->roi[i].y);
			h = &(preproc_params->roi[i].h);
			w = &(preproc_params->roi[i].w);
			RVAL_OK(parse_roi_info(x, y, h, w, str));
			color = (int *)&(preproc_params->out_color_format[i]);
			RVAL_OK(parse_color_type(color, str));
			RVAL_OK(parse_device_info((int *)&preproc_params->device[i], str));
			if (preproc_params->device[i] == EA_CPU) {
				EA_LOG_NOTICE("preprocessing of input %s use CPU.\n", preproc_params->port_name[i]);
			} else {
				EA_LOG_NOTICE("preprocessing of input %s use CVflow.\n", preproc_params->port_name[i]);
			}
		}

		ctx->preproc_ctx = nn_prep_init(preproc_params);
		RVAL_ASSERT(ctx->preproc_ctx != NULL);
	} while (0);

	return rval;
}

static void preprocess_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	if (ctx->preproc_ctx != NULL && params != NULL) {
		nn_prep_deinit(ctx->preproc_ctx);
		ctx->preproc_ctx = NULL;
	}
}

void preprocess_file_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	preprocess_deinit(ctx, params);
}

int preprocess_live_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
	nn_prep_params_t *preproc_params)
{
	int rval = EA_SUCCESS;

	do {
		memset(preproc_params, 0, sizeof(*preproc_params));

		preproc_params->roi[0] = params->roi;
		preproc_params->multi_in_num = 1;
		preproc_params->device[0] = params->prep_device_id;
		if (params->prep_device_id == EA_CPU) {
			ea_utils_env_callbacks_register();
		}
		preproc_params->out_color_format[0] = params->nn_in_cf;
		ctx->preproc_ctx = nn_prep_init(preproc_params);
		RVAL_ASSERT(ctx->preproc_ctx != NULL);
	} while (0);

	return rval;
}

void preprocess_live_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	preprocess_deinit(ctx, params);
}

int inference_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
	nn_inference_params_t *nn_inference_params)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(nn_inference_params != NULL);
		memset(nn_inference_params, 0, sizeof(*nn_inference_params));
		nn_inference_params->model_path = params->model_path;
		nn_inference_params->log_level = params->log_level;
		nn_inference_params->ades_cmd_file = params->ades_cmd_file;
		nn_inference_params->acinf_gpu_id = params->acinf_gpu_id;
		nn_inference_params->disable_output_fp16_2_fp32 = params->disable_output_fp16_2_fp32;
		nn_inference_params->nvp_id_map = params->nvp_id_map;
		nn_inference_params->batch = params->batch;
		nn_inference_params->priority = params->priority;
		RVAL_OK(nn_inference_init(&ctx->nn_inf, nn_inference_params));
		RVAL_OK(get_inference_output(&ctx->vp_output, &ctx->nn_inf));
	} while (0);

	return rval;
}

void inference_deinit(test_eazyai_ctx_t *ctx)
{
	if (ctx->vp_output != NULL) {
		if (ctx->vp_output->out != NULL) {
			free(ctx->vp_output->out);
			ctx->vp_output->out = NULL;
		}
		free(ctx->vp_output);
		ctx->vp_output = NULL;
	}
	nn_inference_deinit(&ctx->nn_inf);
}

int postprocess_init(test_eazyai_ctx_t *ctx,
	test_eazyai_params_t *params,
	nn_postp_params_t *postproc_params,
	nn_prep_params_t *preproc_params)
{
	int rval = EA_SUCCESS;
	int label_num = 0;

	do {
		memset(postproc_params, 0, sizeof(*postproc_params));

		if (params->label_path) {
			postproc_params->labels = (nn_label_t *)malloc(sizeof(nn_label_t) * MAX_LABEL_COUNT);
			RVAL_ASSERT(postproc_params->labels != NULL);
			memset(postproc_params->labels, 0, sizeof(nn_label_t) * MAX_LABEL_COUNT);
			label_num = label_init(params->label_path, (char*)postproc_params->labels);
			if (label_num > 0) {
				postproc_params->class_num = label_num;
			} else {
				EA_LOG_ERROR("label number: %d <= 0 !\n", label_num);
				rval = EA_FAIL;
				break;
			}
		}

		postproc_params->arm_nn_name = params->arm_nn_name;
		postproc_params->log_level = params->log_level;
		postproc_params->mode = params->mode;

		if (postproc_params->arm_nn_name &&
			strncmp(postproc_params->arm_nn_name, TO_FILE_POSTPROCESS_NAME, strlen(TO_FILE_POSTPROCESS_NAME)) == 0) {
			if (strlen(params->output_dir) == 0) {
				rval = -1;
				EA_LOG_ERROR("The path of output folder for postprocess to_file isn't set.\n");
				break;
			}
		}
		postproc_params->output_dir = params->output_dir;
		postproc_params->extra_input = params->extra_input;
		if ((params->in_type_map & NN_IN_SRC_PYRAMID_BUF) == NN_IN_SRC_PYRAMID_BUF) {
			postproc_params->enable_pyramid_flag = 1;
				postproc_params->img_src_id = params->pyramid[1];
		}
		postproc_params->enable_fsync_flag = params->enable_fsync_flag;
		postproc_params->input = nn_inference_input(&ctx->nn_inf, 0);
		postproc_params->vp_output = ctx->vp_output;
		postproc_params->f_result = ctx->f_result;
		postproc_params->lua_file_path = params->lua_file_path;
		postproc_params->roi = preproc_params->roi[0];
		postproc_params->display = ctx->display;

		ctx->postproc_ctx = nn_postp_init(postproc_params);
		RVAL_ASSERT(ctx->postproc_ctx != NULL);

	} while (0);

	if (rval < 0) {
		if (postproc_params->labels) {
			free(postproc_params->labels);
			postproc_params->labels = NULL;
		}
	}

	return rval;
}

void postprocess_deinit(test_eazyai_ctx_t *ctx)
{
	if (ctx->postproc_ctx != NULL) {
		if (ctx->postproc_ctx->params.labels) {
			free(ctx->postproc_ctx->params.labels);
			ctx->postproc_ctx->params.labels = NULL;
		}
		nn_postp_deinit(ctx->postproc_ctx);
	}
}

int show_result_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params,
	nn_show_results_params_t *show_result_params)
{
	int rval = EA_SUCCESS;

	do {
		memset(show_result_params, 0, sizeof(*show_result_params));
		show_result_params->out_type_map = params->out_type_map;
		show_result_params->stream_id = params->stream_id;
		show_result_params->vout_id = params->vout_id;
		show_result_params->overlay_buffer_offset = params->overlay_buffer_offset;
		show_result_params->draw_mode = params->draw_mode;
		show_result_params->output_dir = params->output_dir;
		ctx->display = nn_show_results_init(show_result_params);
	} while (0);

	return rval;
}

void show_result_deinit(test_eazyai_ctx_t *ctx)
{
	if (ctx->display) {
		nn_show_results_deinit(ctx->display);
		ctx->display = NULL;
	}
}

/* Print EA Stats results summary */
static void print_ea_stats_summary(const ea_stats_t *stats, test_eazyai_params_t *params)
{
	uint32_t i = 0;
	const ea_stats_cvflow_task_t *task = NULL;

	if (stats == NULL) {
		EA_LOG_NOTICE("=== Summary ===\n");
		EA_LOG_NOTICE("Error: NULL statistics pointer\n");
		return;
	}

	EA_LOG_NOTICE("=== Summary ===\n");

	/* CVFlow statistics - only print if CVFlow stats were enabled */
	if (params->enable_ea_stats_cvflow) {
		EA_LOG_NOTICE("CVFlow:\n");
		EA_LOG_NOTICE("  - NVP core count: %u\n", stats->cvflow_info.nvp_cnt);

		if (stats->cvflow_info.record_num > 0) {
			EA_LOG_NOTICE("  - Per-NVP utilization:\n");
			for (i = 0; i < stats->cvflow_info.record_num; i++) {
				task = &stats->cvflow_info.task_list[i];
				if (task->vproc_op_name[0] != '\0') {
					EA_LOG_NOTICE("    NVP %u (Vproc: %s): %.2f%%\n",
						task->nvp_id, task->vproc_op_name, task->nvp_utilization);
				} else {
					EA_LOG_NOTICE("    NVP %u (Network ID: %u): %.2f%%\n",
						task->nvp_id, task->network_id, task->nvp_utilization);
				}
			}
		}
	}

	/* CPU statistics - only print if CPU stats were enabled */
	if (params->enable_ea_stats_cpu) {
		EA_LOG_NOTICE("CPU:\n");
		EA_LOG_NOTICE("  - Process CPU utilization: %.2f%% (%.2f%% per core)\n",
		              stats->cpu_info.process_utilization, stats->cpu_info.process_utilization / stats->cpu_info.cpu_cnt);
		EA_LOG_NOTICE("  - System CPU utilization: %.2f%%\n", stats->cpu_info.system_utilization);
		EA_LOG_NOTICE("    - CPU core count: %u\n", stats->cpu_info.cpu_cnt);

		EA_LOG_NOTICE("    - Per-core CPU utilization:\n");
		for (i = 0; i < stats->cpu_info.cpu_cnt; i++) {
			EA_LOG_NOTICE("      Core %u: %.2f%%\n",
				stats->cpu_info.cpu_ids[i], stats->cpu_info.cpu_utilizations[i]);
		}
	}

	/* DDR statistics - only print if DDR stats were enabled */
	if (params->enable_ea_stats_ddr) {
		EA_LOG_NOTICE("DDR:\n");
		EA_LOG_NOTICE("  - Theoretical bandwidth: %.2f MB/s\n",
			stats->ddr_info.theoretical_bw_mbps);
		EA_LOG_NOTICE("  - Cortex bandwidth: %.2f MB/s (%.2f%%)\n",
			stats->ddr_info.cortex_bw_mbps, stats->ddr_info.cortex_bw_util);
		EA_LOG_NOTICE("  - DSP bandwidth: %.2f MB/s (%.2f%%)\n",
			stats->ddr_info.dsp_bw_mbps, stats->ddr_info.dsp_bw_util);
		EA_LOG_NOTICE("  - CVFlow bandwidth: %.2f MB/s (%.2f%%)\n",
			stats->ddr_info.cvflow_bw_mbps, stats->ddr_info.cvflow_bw_util);
		EA_LOG_NOTICE("  - Total bandwidth: %.2f MB/s (%.2f%%)\n",
			stats->ddr_info.total_bw_mbps, stats->ddr_info.total_bw_util);
	}
	EA_LOG_NOTICE("========================\n");
}

#define SLIDE_WINDOWS_LEN 100
static int run_dummy_loop(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;
	float fps;
	int i;
	ea_tensor_t *tmp = NULL;

	double total_vp_time = 0;
	double interval_vp_time = 0;
	double vp_time = 0;
	unsigned long loop_count = 0;
	unsigned long interval_count = 0;

	int sleep_time = 0;
	int sleep_windows[SLIDE_WINDOWS_LEN];
	int windows_len = 0;
	int sleep_count = 0;

	struct timeval start;
	struct timeval end;
	double total_loop_time = 0;
	double interval_loop_time = 0;
	double arm_time = 0;

	do {
		RVAL_ASSERT(ctx != NULL);

		for (i = 0; i < ctx->nn_inf.in_num; i++) {
			tmp = nn_inference_input(&ctx->nn_inf, i);
			RVAL_OK(dummy_input_generate_data(tmp));
		}

		do {
			gettimeofday(&start, NULL);
			RVAL_OK(nn_inference_process(&ctx->nn_inf));
			vp_time = (double)ea_net_params(ctx->nn_inf.net)->vp_time_us;
			if (params->cavalry_load_percent != 1) {
				if (windows_len == SLIDE_WINDOWS_LEN) {
					sleep_time = sleep_time - sleep_windows[sleep_count] + vp_time;
					sleep_windows[sleep_count] = vp_time;
				} else {
					sleep_time = sleep_time + vp_time;
					sleep_windows[sleep_count] = vp_time;
					windows_len++;
				}
				usleep((useconds_t)(sleep_time / windows_len * (1 - params->cavalry_load_percent) / params->cavalry_load_percent));
				sleep_count++;
				sleep_count = sleep_count >= SLIDE_WINDOWS_LEN ? 0 : sleep_count;
			}

			gettimeofday(&end, NULL);
			arm_time = (double)((end.tv_sec - start.tv_sec) * 1000000 + (double)(end.tv_usec - start.tv_usec));
			total_vp_time += vp_time / 1000;
			interval_vp_time += vp_time / 1000;
			total_loop_time += arm_time / 1000;
			interval_loop_time += arm_time / 1000;
			loop_count++;
			interval_count++;
			if (interval_count == params->interval_loop_count) {
				if (interval_count != params->total_loop_count) {
					printf("CVflow Average Execute Time: %lf us\n", interval_vp_time / params->interval_loop_count * 1000);
					printf("Total Loop Average Time: %lf us\n", interval_loop_time / params->interval_loop_count * 1000);

					fps = 1000.0 * params->interval_loop_count / interval_loop_time;
					if (fps > 0) {
						printf("FPS: %f\n", fps);
					}
				}
				interval_count = 0;
				interval_vp_time = 0;
				interval_loop_time = 0;
			}
			if (loop_count == params->total_loop_count) {
				printf("CVflow Average Execute Time: %lf us\n", total_vp_time / params->total_loop_count * 1000);
				printf("Total Loop Average Time: %lf us\n", total_loop_time / params->total_loop_count * 1000);

				fps = 1000.0 * params->total_loop_count / total_loop_time;
				if (fps > 0) {
					printf("FPS: %f\n", fps);
				}

				total_vp_time = 0;
				total_loop_time = 0;
				loop_count = 0;
				break;
			}
		} while (ctx->sig_flag == 0);

	} while (0);

	return rval;
}

static int run_file_loop(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;
	int i = 0;
	ea_calc_fps_ctx_t calc_fps_ctx;

	memset(&calc_fps_ctx, 0, sizeof(ea_calc_fps_ctx_t));
	calc_fps_ctx.count_period = params->total_loop_count;

	ea_img_resource_data_t img[NN_MAX_PORT_NUM];
	int img_src_id = 0;

	const char *name = NULL;
	ea_tensor_t *bgr = NULL;
	memset(img, 0, sizeof(img));
	nn_prep_type_t prep_type;
	nn_prep_params_t *prep_params = NULL;
	int j;
	uint32_t k;
	nn_in_file_params_t *in_params;
	ea_tensor_t **tmp = NULL;
	ea_tensor_t *in_tensor = NULL;

	unsigned long time_start = 0;
	unsigned long time_end = 0;

	double fp16tofp32_time = 0.0;
	double total_fp16tofp32_time = 0.0;
	double interval_fp16tofp32_time = 0.0;
	int fp16tofp32_flag = 0;

	uint32_t interval_count = 0;
	double vp_time = 0.0;
	double total_vp_time = 0.0;
	double interval_vp_time = 0.0;
	ea_display_obj_params_t *display_obj_params = NULL;

	double post_time = 0.0;
	double interval_post_time = 0.0;
	double total_loop_time = 0.0;
	double interval_loop_time = 0.0;
	unsigned long loop_time_start = 0;
	unsigned long loop_time_end = 0;

	do {
		if (ctx->sig_flag) {
			break;
		}

		//get network input data.
		prep_params = &ctx->preproc_ctx->params;
		for (i = 0; i < ctx->nn_inf.in_num; i++) {
			RVAL_OK(nn_in_file_query(ctx->in_ctx,
				&img[i], ea_net_input_name(ctx->nn_inf.net, i)));
			if (img[i].tensor_group == NULL) {
				EA_LOG_NOTICE("All files are handled\n");
				ctx->sig_flag = 1;
				break;
			}
			name = ea_net_input_name(ctx->nn_inf.net, i);
			j = get_index_by_name(prep_params, name);
			RVAL_ASSERT(j >= 0 && j < ctx->nn_inf.in_num);
			in_params = &ctx->in_ctx->file_params;
			in_tensor = nn_inference_input(&ctx->nn_inf, i);
			// Raw file doesn't need to do preprocess, update net input to resource image tensor directly.
			if (in_params->file_type[j] == FILE_RAW) {
				RVAL_OK(ea_net_update_input(ctx->nn_inf.net,
					name, img[i].tensor_group[0]));
			}
		}

		RVAL_BREAK();
		if (ctx->sig_flag) {
			break;
		}

		for (k = 0; k < params->total_loop_count; k++) {
			if (ctx->sig_flag) {
				break;
			}
			// network preprocess process
			for (i = 0; i < ctx->nn_inf.in_num; i++) {
				name = ea_net_input_name(ctx->nn_inf.net, i);
				j = get_index_by_name(prep_params, name);
				RVAL_ASSERT(j >= 0 && j < ctx->nn_inf.in_num);
				in_params = &ctx->in_ctx->file_params;
				in_tensor = nn_inference_input(&ctx->nn_inf, i);
				if (in_params->file_type[j] != FILE_RAW) {
					RVAL_OK(get_file_prep_type(img[i].tensor_group[0], ea_tensor_shape(in_tensor),
						prep_params, j, &prep_type));
					tmp = &in_tensor;
					RVAL_OK(nn_prep_process(ctx->preproc_ctx,
						img[i].tensor_group[0], tmp, prep_type, j));
				}
			}

			RVAL_BREAK();

			time_start = ea_gettime_us();
			loop_time_start = time_start;
			RVAL_OK(nn_inference_process(&ctx->nn_inf));

			fp16tofp32_time = (double)ea_net_params(ctx->nn_inf.net)->fp16tofp32_time_us / 1000;
			fp16tofp32_flag = ea_net_params(ctx->nn_inf.net)->fp16tofp32_time_us == 0 ? 0 : 1;
			interval_fp16tofp32_time += fp16tofp32_time;
			total_fp16tofp32_time += fp16tofp32_time;

			vp_time = (double)ea_net_params(ctx->nn_inf.net)->vp_time_us / 1000;
			total_vp_time += vp_time;
			interval_vp_time += vp_time;

			// network postprocessing process.
			time_start = ea_gettime_us();
			if (params->arm_nn_name != NULL) {
				RVAL_OK(nn_postp_process(ctx->postproc_ctx, ctx->vp_output, &img[img_src_id], bgr));
			}
			time_end = ea_gettime_us();
			post_time += (double)(time_end - time_start) / 1000.0;
			interval_post_time += (double)(time_end - time_start) / 1000.0;

			loop_time_end = time_end;
			total_loop_time += (double)(loop_time_end - loop_time_start) / 1000.0;
			interval_loop_time += (double)(loop_time_end - loop_time_start) / 1000.0;
			interval_count++;
			if (interval_count % params->interval_loop_count == 0) {
				if (interval_count != params->total_loop_count) {
					printf("CVflow Average Execute Time: %f us\n", interval_vp_time / params->interval_loop_count * 1000);
					if (fp16tofp32_flag == 1) {
						printf("CPU Average FP16 To FP32 Time: %f us\n", interval_fp16tofp32_time / params->interval_loop_count * 1000);
					}
					if ((params->arm_nn_name != NULL) &&
						(strncmp(params->arm_nn_name, TO_FILE_POSTPROCESS_NAME, strlen(TO_FILE_POSTPROCESS_NAME)) != 0)) {
						printf("CPU Postprocess Average Time: %f us\n", interval_post_time / params->interval_loop_count * 1000);
					}
					printf("Total Loop Average Time: %f us\n", interval_loop_time / params->interval_loop_count * 1000);
				}
				interval_vp_time = 0.0;
				interval_fp16tofp32_time = 0.0;
				interval_post_time = 0.0;
				interval_loop_time = 0.0;
			}
		}

		RVAL_BREAK();
		if (ctx->sig_flag) {
			break;
		}

		// network shows results.
		if (ctx->display != NULL) {
			display_obj_params = ea_display_obj_params(ctx->display);
			display_obj_params->src_img_path = img[0].file_path;
		}
		if (params->arm_nn_name != NULL) {
			nn_show_results_process(&ctx->postproc_ctx->nn_arm_ctx, &img[0], img_src_id);
		}

		printf("CVflow Average Execute Time: %f us\n", total_vp_time / params->total_loop_count * 1000);
		if (fp16tofp32_flag == 1) {
			printf("CPU Average FP16 To FP32 Time: %f us\n", total_fp16tofp32_time / params->total_loop_count * 1000);
		}
		if ((params->arm_nn_name != NULL) &&
			(strncmp(params->arm_nn_name, TO_FILE_POSTPROCESS_NAME, strlen(TO_FILE_POSTPROCESS_NAME)) != 0)) {
			printf("CPU Postprocess Average Time: %f us\n", post_time / params->total_loop_count * 1000);
		}
		printf("Total Loop Average Time: %f us\n", total_loop_time / params->total_loop_count * 1000);
		total_vp_time = 0.0;
		interval_vp_time = 0.0;
		interval_fp16tofp32_time = 0.0;
		total_fp16tofp32_time = 0.0;
		interval_count = 0;
		post_time = 0.0;
		interval_post_time = 0.0;
		total_loop_time = 0.0;



		if (ctx->in_single_raw_file == 1) {
			ctx->sig_flag = 1;
		}
	} while (ctx->sig_flag == 0);

	return rval;
}

static int run_live_loop(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;

	ea_calc_fps_ctx_t calc_fps_ctx;
	float fps;

	memset(&calc_fps_ctx, 0, sizeof(ea_calc_fps_ctx_t));
	calc_fps_ctx.count_period = params->total_loop_count;
	int fps_notice_flag = 0;
	ea_img_resource_data_t img[NN_MAX_PORT_NUM];
	int img_src_id = 0;

	ea_tensor_t *bgr = NULL;
	memset(img, 0, sizeof(img));
	nn_prep_type_t prep_type;
	nn_prep_params_t *prep_params = NULL;

	ea_tensor_t **tmp = NULL;
	ea_tensor_t *in_tensor = NULL;

	unsigned long time_start = 0;
	unsigned long time_end = 0;

	double fp16tofp32_time = 0.0;
	double total_fp16tofp32_time = 0.0;
	int fp16tofp32_flag = 0;

	uint32_t loop_count = 0;
	double vp_time = 0.0;
	double total_vp_time = 0.0;
	double post_time = 0.0;

	do {
		if (ctx->sig_flag) {
			break;
		}

		//get network input data.
		img_src_id = ((params->in_type_map & NN_IN_SRC_PYRAMID_BUF) == NN_IN_SRC_PYRAMID_BUF) ? params->pyramid[1] : 0;
		RVAL_OK(nn_in_live_query(ctx->in_ctx, &img[0]));

		// network preprocess process
		prep_params = &ctx->preproc_ctx->params;
		if (params->nn_in_cf == YUV_NV12 && ctx->nn_inf.in_num == 2) {
			tmp = &(ctx->yuv_tensor);
			RVAL_OK(get_live_prep_type(img[0].tensor_group[img_src_id],
				NULL, prep_params, 0, &prep_type));
		} else {
			in_tensor = nn_inference_input(&ctx->nn_inf, 0);
			tmp = &in_tensor;
			RVAL_OK(get_live_prep_type(img[0].tensor_group[img_src_id],
				ea_tensor_shape(in_tensor), prep_params, 0, &prep_type));
		}
		RVAL_OK(nn_prep_process(ctx->preproc_ctx,
			img[0].tensor_group[img_src_id], tmp, prep_type, 0));

		// network inference.
		RVAL_OK(nn_inference_process(&ctx->nn_inf));
		fp16tofp32_time = (double)ea_net_params(ctx->nn_inf.net)->fp16tofp32_time_us / 1000;
		fp16tofp32_flag = ea_net_params(ctx->nn_inf.net)->fp16tofp32_time_us == 0 ? 0 : 1;
		total_fp16tofp32_time += fp16tofp32_time;
		vp_time = (double)ea_net_params(ctx->nn_inf.net)->vp_time_us / 1000;
		total_vp_time += vp_time;

		fps = ea_calc_fps(&calc_fps_ctx);
		if (fps > 0) {
			if (fps_notice_flag == 0) {
				EA_LOG_NOTICE("!!! FPS based on frame query, preprocess, inference, postprocess and showing results.\n");
				fps_notice_flag = 1;
			}
			EA_LOG_NOTICE("FPS %.1f\n", fps);
		}

		// network postprocessing process.
		if (params->enable_hold_img_flag == 1) {
			RVAL_OK(convert_yuv2bgr_data(params->in_type_map,
				&img[0], &bgr, params->pyramid[1], params->prep_device_id));
		}

		time_start = ea_gettime_us();
		RVAL_OK(nn_postp_process(ctx->postproc_ctx, ctx->vp_output, &img[img_src_id], bgr));
		time_end = ea_gettime_us();
		post_time += (double)(time_end - time_start) / 1000.0;

		// network shows results.
		nn_show_results_process(&ctx->postproc_ctx->nn_arm_ctx, &img[0], img_src_id);

		loop_count++;
		if (loop_count == params->total_loop_count) {
			EA_LOG_NOTICE("CVflow Average Execute Time: %f us\n", total_vp_time / params->total_loop_count * 1000);
			if (fp16tofp32_flag == 1) {
				EA_LOG_NOTICE("CPU Average FP16 To FP32 Time: %f us\n", total_fp16tofp32_time / params->total_loop_count * 1000);
			}
			EA_LOG_NOTICE("CPU Postprocess Average Time: %f us\n", (double)post_time / params->total_loop_count * 1000);
			loop_count = 0;
			total_vp_time = 0.0;
			total_fp16tofp32_time = 0.0;
			post_time = 0.0;
		}

	} while (ctx->sig_flag == 0);

	if (bgr != NULL) {
		ea_tensor_free(bgr);
		bgr = NULL;
	}

	return rval;
}

int test_eazyai_init(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;
	nn_in_live_params_t in_live_params;
	nn_in_file_params_t in_file_params;
	nn_prep_params_t preproc_params;
	nn_inference_params_t nn_inference_params;
	nn_postp_params_t postproc_params;
	nn_show_results_params_t show_result_params;
	ea_img_resource_file_info_t info;
	int i, j;
	ea_tensor_t *nv12_y_tensor = NULL;
	ea_tensor_t *nv12_uv_tensor = NULL;
	ea_net_t *net = NULL;
	const char *name = NULL;

	do {
		ctx->f_result = -1;

		//environment initialization.
		RVAL_OK(cv_env_init(params));
		switch (params->mode) {
		case RUN_MODE_DUMMY:
			RVAL_OK(inference_init(ctx, params, &nn_inference_params));
			break;
		case RUN_MODE_FILE:
			if (params->result_f_path) {
				ctx->f_result = open(params->result_f_path, O_CREAT | O_RDWR | O_TRUNC, 0644);
				RVAL_ASSERT(ctx->f_result != -1);
			}
			//nn input initialization.
			RVAL_OK(in_file_init(ctx, params, &in_file_params));

			//nn preprocess initialization.
			RVAL_OK(preprocess_file_init(ctx, params, &preproc_params, &in_file_params));

			//nn inference initialization.
			RVAL_OK(inference_init(ctx, params, &nn_inference_params));
			RVAL_OK(check_file_inference_port_info(&ctx->nn_inf, &in_file_params));

			for (i = 0; i < params->multi_in_num; i++) {
				memset(&info, 0, sizeof(info));
				info.filename_extension = file_extension[in_file_params.file_type[i]];
				for (j = 0; j < ctx->nn_inf.in_num; j++) {
					if (strcmp(ea_net_input_name(ctx->nn_inf.net, j),
						in_file_params.port_name[i]) == 0) {
						break;
					}
				}
				if (in_file_params.file_type[i] == FILE_RAW) {
					memcpy(info.raw_file.shape, ea_tensor_shape(ea_net_input_by_index(ctx->nn_inf.net, j)), sizeof(size_t) * EA_DIM);
					memcpy(&(info.raw_file.data_format), ea_tensor_data_format(ea_net_input_by_index(ctx->nn_inf.net, j)), sizeof(ea_data_format_t));
				}
				nn_in_file_set_file_info(ctx->in_ctx, &info, i);

				if (in_file_params.file_type[i] == FILE_JPG ||
					in_file_params.file_type[i] == FILE_JPEG ||
					in_file_params.file_type[i] == FILE_PNG) {
					params->out_type_map |= NN_OUT_DST_JPEG;
				}
			}

			if (params->arm_nn_name != NULL) {
				//show result initialization.
				RVAL_OK(show_result_init(ctx, params, &show_result_params));
				if(params->out_type_map & NN_OUT_DST_JPEG) {
					RVAL_ASSERT(ctx->display != NULL);
				}

				//postprocess initialization.
				RVAL_OK(postprocess_init(ctx, params, &postproc_params, &preproc_params));
			}
			break;
		case RUN_MODE_LIVE:
			//nn input initialization.
			RVAL_OK(in_live_init(ctx, params, &in_live_params));

			//nn preprocess initialization.
			RVAL_OK(preprocess_live_init(ctx, params, &preproc_params));

			//nn inference initialization.
			RVAL_OK(inference_init(ctx, params, &nn_inference_params));
			RVAL_OK(check_live_inference_port_info(&ctx->nn_inf, params->nn_in_cf));
			if ((ctx->nn_inf.in_num == 2) && (params->nn_in_cf == YUV_NV12)) {
				net = ctx->nn_inf.net;
				RVAL_OK(get_y_uv_id_for_yuv_input(ctx->nn_inf.net,
					&ctx->y_id, &ctx->uv_id));
				ctx->yuv_tensor = yuv_tensor_new(ctx->nn_inf.net, ctx->y_id);
				RVAL_ASSERT(ctx->yuv_tensor != NULL);
				nv12_y_tensor = ea_net_input_by_index(net, ctx->y_id);
				nv12_uv_tensor = ea_net_input_by_index(net, ctx->uv_id);
				if (ea_tensor_shape(nv12_y_tensor)[2] == ea_tensor_shape(ctx->yuv_tensor)[2]
					&& ea_tensor_shape(nv12_y_tensor)[3] == ea_tensor_shape(ctx->yuv_tensor)[3]
					&& ea_tensor_shape(nv12_uv_tensor)[2] == ea_tensor_shape(ea_tensor_related(ctx->yuv_tensor))[2]
					&& ea_tensor_shape(nv12_uv_tensor)[3] == ea_tensor_shape(ea_tensor_related(ctx->yuv_tensor))[3]) {
					name = ea_net_input_name(net, ctx->y_id);
					ea_net_update_input(net, name, ctx->yuv_tensor);
					name = ea_net_input_name(net, ctx->uv_id);
					ea_net_update_input(net, name, ea_tensor_related(ctx->yuv_tensor));
				} else {
					EA_LOG_ERROR("update input err, please check pyramid height/width\n");
					rval = -1;
					break;
				}
			}

			//show result initialization.
			RVAL_OK(show_result_init(ctx, params, &show_result_params));
			RVAL_ASSERT(ctx->display != NULL);

			//postprocess initialization.
			RVAL_OK(postprocess_init(ctx, params, &postproc_params, &preproc_params));
			break;
		default:
			EA_LOG_ERROR("Not support %d mode.\n", params->mode);
			rval = EA_FAIL;
			break;
		}
		RVAL_BREAK();

	} while (0);

	return rval;
}

/* Start EA Stats collection */
int test_eazyai_start_stats(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_stats_params_t stats_params;

	do {
		if (!(params->enable_ea_stats_cvflow || params->enable_ea_stats_cpu || params->enable_ea_stats_ddr)) {
			break;
		}

		/* Initialize EA Stats result structure */
		memset(&ctx->ea_stats_result, 0, sizeof(ea_stats_t));

		EA_LOG_VERBOSE("EA Stats result structure initialized: CVFlow=%u, CPU=%u, OpName=%u\n",
		               EA_STATS_MAX_CVFLOW_TASK_NUM,
		               EA_STATS_MAX_CPU_CNT,
		               EA_STATS_MAX_STR_LENGTH);

		memset(&stats_params, 0, sizeof(ea_stats_params_t));
		stats_params.process_id = getpid();
		stats_params.log_level = params->log_level;
		if (params->enable_ea_stats_cvflow) {
			stats_params.enabled_features |= EA_STATS_ENABLE_CVFLOW;
			stats_params.cvflow_sample_interval_us = params->ea_stats_cvflow_sample_interval_us;
		}
		if (params->enable_ea_stats_cpu) {
			stats_params.enabled_features |= EA_STATS_ENABLE_CPU;
		}
		if (params->enable_ea_stats_ddr) {
			stats_params.enabled_features |= EA_STATS_ENABLE_DDR;
			stats_params.ddr_sample_interval_ms = params->ea_stats_ddr_sample_interval_ms;
		}
		ctx->ea_stats_ctx = ea_stats_start(&stats_params);
		if (ctx->ea_stats_ctx == NULL) {
			EA_LOG_ERROR("Failed to start EA Stats collection\n");
			rval = EA_FAIL;
			break;
		}
		EA_LOG_NOTICE("Statistics collection started with features: CVFlow=%d, CPU=%d, DDR=%d\n",
		              params->enable_ea_stats_cvflow, params->enable_ea_stats_cpu, params->enable_ea_stats_ddr);
	} while (0);
	return rval;
}

/* Stop EA Stats collection and get results */
int test_eazyai_stop_stats(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;

	do {
		if (ctx->ea_stats_ctx == NULL) {
			break;
		}

		if (ea_stats_stop(ctx->ea_stats_ctx, &ctx->ea_stats_result) == EA_SUCCESS) {
			EA_LOG_NOTICE("Statistics completed\n");

			/* Print detailed statistics summary */
			print_ea_stats_summary(&ctx->ea_stats_result, params);

			/* Log memory usage statistics */
			EA_LOG_VERBOSE("EA Stats memory usage: CVFlow=%u/%u, CPU=%u/%u\n",
			               ctx->ea_stats_result.cvflow_info.record_num,
			               EA_STATS_MAX_CVFLOW_TASK_NUM,
			               ctx->ea_stats_result.cpu_info.cpu_cnt,
			               EA_STATS_MAX_CPU_CNT);
		} else {
			EA_LOG_ERROR("Failed to stop EA Stats collection\n");
			rval = EA_FAIL;
		}

		ctx->ea_stats_ctx = NULL;
	} while (0);

	return rval;
}

int test_eazyai_run_loop(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;

	do {
		/* Start EA Stats collection */
		RVAL_OK(test_eazyai_start_stats(ctx, params));

		/* Run the main loop based on mode */
		switch (params->mode) {
		case RUN_MODE_DUMMY:
			RVAL_OK(run_dummy_loop(ctx, params));
			break;
		case RUN_MODE_FILE:
			RVAL_OK(run_file_loop(ctx, params));
			break;
		case RUN_MODE_LIVE:
			RVAL_OK(run_live_loop(ctx, params));
			break;
		default:
			EA_LOG_ERROR("Not support %d mode.\n", params->mode);
			rval = EA_FAIL;
			break;
		}

		/* Stop EA Stats collection and get results */
		RVAL_OK(test_eazyai_stop_stats(ctx, params));

	} while (0);

	return rval;
}

int test_eazyai_deinit(test_eazyai_ctx_t *ctx, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(params != NULL);
		switch (params->mode) {
		case RUN_MODE_FILE:
			postprocess_deinit(ctx);
			show_result_deinit(ctx);
			inference_deinit(ctx);
			preprocess_file_deinit(ctx, params);
			in_file_deinit(ctx, params);
			if (ctx->f_result > -1) {
				close(ctx->f_result);
				ctx->f_result = -1;
			}
			break;
		case RUN_MODE_LIVE:
			postprocess_deinit(ctx);
			show_result_deinit(ctx);
			if (ctx->yuv_tensor != NULL &&
				params->nn_in_cf == YUV_NV12 && ctx->nn_inf.in_num == 2) {
				yuv_tensor_free(ctx->yuv_tensor);
				ctx->yuv_tensor = NULL;
			}
			inference_deinit(ctx);
			preprocess_live_deinit(ctx, params);
			in_live_deinit(ctx, params);
			break;
		case RUN_MODE_DUMMY:
			inference_deinit(ctx);
			break;
		default:
			EA_LOG_ERROR("Not support %d mode.\n", params->mode);
			rval = EA_FAIL;
			break;
		}
	} while (0);
	cv_env_deinit();

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;
	test_eazyai_params_t params;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&ctx, 0, sizeof(test_eazyai_ctx_t));
	do {
		RVAL_OK(test_eazyai_init_param(argc, argv, &params));
		RVAL_OK(test_eazyai_init(&ctx, &params));
		RVAL_OK(test_eazyai_run_loop(&ctx, &params));
	} while (0);

	rval = test_eazyai_deinit(&ctx, &params) == 0 ? rval : EA_FAIL;

	return rval;
}
