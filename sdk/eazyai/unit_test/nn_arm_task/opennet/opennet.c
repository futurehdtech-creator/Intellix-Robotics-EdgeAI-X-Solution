/*******************************************************************************
 * opennet.c
 *
 * History:
 *  2019/03/21  - [Monica Yang] created
 *  2022/08/10  - [Wei Liu] modify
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
#include <math.h>
#include <eazyai.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#include "nn_lua.h"
#include "nn_arm.h"
#include "nn_arm_show_result.h"
#include "opennet.h"

typedef struct opennet_bbox_s {
	uint32_t label : 10;
	uint32_t valid : 1;
	uint32_t reserve : 21;
	float conf;
	float xmin;
	float ymin;
	float xmax;
	float ymax;
} opennet_bbox_t;

// Detection_out for OpenNet odm
typedef struct opennet_proc_param_s {
	uint32_t num_cls : 10;
	uint32_t reserve : 22;
	uint32_t total_bboxes;
	int32_t nms_num_bboxes;
	float *p_arm_priorbox;
	float *p_arm_conf;
	float *p_arm_loc;
	float *p_odm_conf;
	float *p_odm_loc;

	/* osd bbox info */
	opennet_bbox_t *p_nms_bbox;
} opennet_proc_param_t;

typedef struct nnl_opennet_arm_cfg_s {
	int log_level;
	float obj_threshold;
	float conf_threshold;
	float overlap_threshold;
	uint32_t class_num;
	char priorbox_file[MAX_STR_LEN];
	char output_arm_loc_name[MAX_STR_LEN];
	char output_arm_conf_name[MAX_STR_LEN];
	char output_odm_loc_name[MAX_STR_LEN];
	char output_odm_conf_name[MAX_STR_LEN];
	opennet_proc_param_t *p_net_proc;
} nnl_opennet_arm_cfg_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int get_bin_file_length(char *filename)
{
	FILE *fp = NULL;
	int file_length = -1;

	do {
		if ((fp = fopen(filename, "rb")) == NULL) {
			perror(filename);
			break;
		}
		if (fseek(fp, 0, SEEK_END) < 0) {
			perror("SEEK_END");
			break;
		}
		file_length = ftell(fp);
	} while(0);

	if (fp != NULL) {
		fclose(fp);
		fp = NULL;
	}

	return file_length;
}

static int get_float_from_bin(char *filename, int size, float *array)
{
	FILE *fp = NULL;
	int cnt = 0, rval = EA_SUCCESS;
	int rd_size = size / sizeof(float) ;

	do {
		if ((fp = fopen(filename, "rb")) == NULL) {
			perror(filename);
			rval = EA_FAIL;
			break;
		}
		if ((cnt = fread(array, sizeof(float), rd_size, fp)) != rd_size) {
			printf("only read %d bytes but need %d bytes in real.\n", cnt, rd_size);
			memset(array, 0, size);
			rval  = EA_FAIL;
			break;
		}
	} while(0);

	if (fp != NULL) {
		fclose(fp);
		fp = NULL;
	}

	return rval;
}

static int opennet_run_nms_init(nnl_opennet_arm_cfg_t *opennet_cfg,
		opennet_proc_param_t *p_net_proc)
{
	int rval = EA_SUCCESS;
	opennet_bbox_t *p_nms_bbox = NULL;
	uint32_t total_bboxes = 0;
	uint32_t num_cls = 0;
	float *p_arm_priorbox = NULL;
	uint32_t buf_size = 0;
	int32_t pb_len = 0;

	do {
		opennet_cfg->p_net_proc = p_net_proc;
		if (strlen(opennet_cfg->priorbox_file) == 0) {
			printf("Please set priorbox_file first!!!\n");
			rval = EA_FAIL;
			break;
		}
		pb_len = get_bin_file_length(opennet_cfg->priorbox_file);
		if (pb_len < 0) {
			printf("fail to get bin file length\n");
			rval = EA_FAIL;
			break;
		}
		total_bboxes = pb_len >> 5;
		num_cls = opennet_cfg->class_num;
		if ((p_arm_priorbox = (float*)malloc(pb_len)) == NULL) {
			perror("p_arm_priorbox malloc");
			rval = EA_FAIL;
			break;
		}
		memset(p_arm_priorbox, 0, pb_len);
		if (get_float_from_bin(opennet_cfg->priorbox_file, pb_len, p_arm_priorbox) < 0) {
			printf("fail to get float from bin\n");
			rval = EA_FAIL;
			break;
		}
		buf_size = total_bboxes * sizeof(opennet_bbox_t);
		if ((p_nms_bbox = (opennet_bbox_t*)malloc(buf_size)) == NULL) {
			perror("p_nms_bbox malloc");
			rval = EA_FAIL;
			break;
		}
		memset(p_nms_bbox, 0, buf_size);

		p_net_proc->total_bboxes = total_bboxes;
		p_net_proc->nms_num_bboxes = -1;
		p_net_proc->num_cls = num_cls;
		p_net_proc->p_arm_priorbox = p_arm_priorbox;
		p_net_proc->p_nms_bbox = p_nms_bbox;
	} while (0);

	return rval;
}

static void opennet_run_nms_deinit(nnl_opennet_arm_cfg_t *opennet_cfg)
{
	opennet_proc_param_t *p_net_proc = opennet_cfg->p_net_proc;

	if (p_net_proc->p_arm_priorbox!= NULL) {
		free(p_net_proc->p_arm_priorbox);
		p_net_proc->p_arm_priorbox = NULL;
	}
	if (p_net_proc->p_nms_bbox != NULL) {
		free(p_net_proc->p_nms_bbox);
		p_net_proc->p_nms_bbox = NULL;
	}
	if (p_net_proc) {
		free(p_net_proc);
		p_net_proc = NULL;
	}
}

int opennet_arm_init(nn_arm_context_t *ctx, const char *lua_file)
{
	int rval = EA_SUCCESS, ret = 0;
	lua_State *L = NULL;
	int enable_log = 0;
	nnl_opennet_arm_cfg_t *opennet_cfg = NULL;
	detection_result_t *res = NULL;
	int log_level = 0;
	opennet_proc_param_t *p_net_proc = NULL;

	do {
		RVAL_ASSERT(ctx != NULL);
		EA_LOG_SET_LOCAL(EA_LOG_LEVEL_NOTICE);
		opennet_cfg = (nnl_opennet_arm_cfg_t *)malloc(sizeof(nnl_opennet_arm_cfg_t));
		p_net_proc = (opennet_proc_param_t *)malloc(sizeof(opennet_proc_param_t));

		if (opennet_cfg == NULL) {
			EA_LOG_ERROR("create ssd_cfg failed!\n");
			rval = EA_FAIL;
			break;
		}
		memset(opennet_cfg, 0, sizeof(nnl_opennet_arm_cfg_t));
		if (lua_file == NULL) {
			EA_LOG_ERROR("The lua_file param is NULL!\n");
			rval = EA_FAIL;
			break;
		}
		if (nnl_init(&L, lua_file) < 0) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "log_level", (int *)&log_level, enable_log)
			!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		EA_LOG_SET_LOCAL(log_level);

		RVAL_ASSERT(ctx->extra_input != NULL);
		strncpy(opennet_cfg->priorbox_file, ctx->extra_input, MAX_STR_LEN);
		opennet_cfg->priorbox_file[MAX_STR_LEN - 1] = '\0';

		if (nnl_get_float(L, "obj_threshold", &(opennet_cfg->obj_threshold),
			enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "conf_threshold", &(opennet_cfg->conf_threshold),
			enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_float(L, "overlap_threshold", &(opennet_cfg->overlap_threshold),
			enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_integer(L, "num_class", (int *)&(opennet_cfg->class_num),
			enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "output_arm_loc_name", &(opennet_cfg->output_arm_loc_name[0]),
			enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "output_arm_conf_name", &(opennet_cfg->output_arm_conf_name[0]),
			enable_log) != NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "output_odm_loc_name", &(opennet_cfg->output_odm_loc_name[0]),
			enable_log)	!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}
		if (nnl_get_str(L, "output_odm_conf_name", &(opennet_cfg->output_odm_conf_name[0]),
			enable_log)	!= NNL_SUCCESS) {
			rval = EA_FAIL;
			break;
		}

		ret = opennet_run_nms_init(opennet_cfg, p_net_proc);
		if (ret < 0) {
			printf("init amba opennet fail!\n");
			rval = EA_FAIL;
			break;
		}

		ctx->nn_arm_config = opennet_cfg;
		res = (detection_result_t *)malloc(sizeof(detection_result_t));
		RVAL_ASSERT(res != NULL);
		ctx->result = res;

		if (ctx->roi && (ctx->roi->x != 0 ||
			ctx->roi->y != 0 ||
			ctx->roi->h != 0 ||
			ctx->roi->w != 0)) {
			EA_LOG_ERROR("opennet postprocess not support using ROI option to crop image\n");
			rval = EA_FAIL;
			break;
		}
	} while(0);

	if (rval < 0) {
		if (ret == 0) {
			opennet_run_nms_deinit(opennet_cfg);
		}
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}
		if (opennet_cfg) {
			free(opennet_cfg);
			opennet_cfg = NULL;
		}
		ctx->nn_arm_config = NULL;
	}
	nnl_deinit(L);
	EA_LOG_NOTICE("opennet init\n");

	return rval;
}

void opennet_arm_deinit(nn_arm_context_t *ctx)
{
	nnl_opennet_arm_cfg_t *opennet_cfg = NULL;

	if (ctx) {
		if (ctx->result) {
			free(ctx->result);
			ctx->result = NULL;
		}

		opennet_cfg = (nnl_opennet_arm_cfg_t *)ctx->nn_arm_config;
		if (opennet_cfg) {
			opennet_run_nms_deinit(opennet_cfg);
			free(opennet_cfg);
			opennet_cfg = NULL;
		}
	}

	EA_LOG_NOTICE("opennet deinit\n");
}

static void opennet_bbox_regression(opennet_proc_param_t *p_net_proc,
		nnl_opennet_arm_cfg_t *pctl)
{
	const float *arm_conf = p_net_proc->p_arm_conf;
	const float *arm_loc = p_net_proc->p_arm_loc;
	const float *odm_conf = p_net_proc->p_odm_conf;
	const float *odm_loc = p_net_proc->p_odm_loc;
	const float *pbox = p_net_proc->p_arm_priorbox;
	float decbox[4] = {0.0f};
	uint32_t total_bbox = p_net_proc->total_bboxes;
	uint32_t num_cls = p_net_proc->num_cls;
	uint32_t pb_len = total_bbox << 5;
	uint32_t num_dec_bbx = 0;
	uint32_t i = 0, j = 0, ix4 = 0, pos = 0;
	float prior_x_center = 0.0f, prior_y_center = 0.0f;
	float prior_w = 0.0f, prior_h = 0.0f;
	float dec_x_center = 0.0f, dec_y_center = 0.0f;
	float dec_w = 0.0f, dec_h = 0.0f;
	float fltmp = 0.0f, max_conf = 0.0f, conf = 0.0f;
	float obj_thresh = pctl->obj_threshold;
	float conf_thresh = pctl->conf_threshold;
	opennet_bbox_t *nms_dec_box = p_net_proc->p_nms_bbox;
	memset(nms_dec_box, 0, total_bbox * sizeof(opennet_bbox_t));
	// pb_len / 2 / sizeof(float)
	const float *var = p_net_proc->p_arm_priorbox + (pb_len >> 3);

	for (i = 0; i < total_bbox; i++) {
		if (arm_conf[(i * 2U) + 1U] < obj_thresh) {
			continue;
		}

		max_conf = -0.001f;
		pos = 0;
		for (j = 1; j < num_cls; ++ j) {
			conf = odm_conf[i * num_cls + j];
			if (conf > max_conf) {
				max_conf = conf;
				pos = j;
			}
		}

		if ((pos == 0U) || (max_conf < conf_thresh)) {
			continue;
		}

		ix4 = i * 4U;
		/* prior box */
		prior_x_center = (pbox[ix4] + pbox[ix4 + 2U]) / 2.0f;
		prior_y_center = (pbox[ix4 + 1U] + pbox[ix4 + 3U]) / 2.0f;
		prior_w = pbox[ix4 + 2U] - pbox[ix4];
		prior_h = pbox[ix4 + 3U] - pbox[ix4 + 1U];

		/* decode bbox */
		dec_x_center = (var[ix4] * arm_loc[ix4] * prior_w) +
				prior_x_center;
		dec_y_center = (var[ix4 + 1U] * arm_loc[ix4 + 1U] * prior_h) +
				prior_y_center;

		fltmp = var[ix4 + 2U] * arm_loc[ix4 + 2U];
		dec_w = (float) exp((double)fltmp);
		dec_w *= prior_w;

		fltmp = var[ix4 + 3U] * arm_loc[ix4 + 3U];
		dec_h = (float) exp((double)fltmp);
		dec_h *= prior_h;

		/* finetune bbox */
		dec_x_center += (var[ix4] * odm_loc[ix4] * dec_w);
		dec_y_center += (var[ix4 + 1U] * odm_loc[ix4 + 1U] * dec_h);

		fltmp = var[ix4 + 2U] * odm_loc[ix4 + 2U];
		dec_w *= (float) exp((double)fltmp);

		fltmp = var[ix4 + 3U] * odm_loc[ix4 + 3U];
		dec_h *= (float) exp((double)fltmp);

		/* copy decoded box */
		decbox[0] = dec_x_center - (dec_w / 2.0f);
		decbox[1] = dec_y_center - (dec_h / 2.0f);
		decbox[2] = dec_x_center + (dec_w / 2.0f);
		decbox[3] = dec_y_center + (dec_h / 2.0f);

		/* boundary checking */
		decbox[0] = EA_MIN(EA_MAX(0.0f, decbox[0]), 1.0f);
		decbox[1] = EA_MIN(EA_MAX(0.0f, decbox[1]), 1.0f);
		decbox[2] = EA_MIN(EA_MAX(0.0f, decbox[2]), 1.0f);
		decbox[3] = EA_MIN(EA_MAX(0.0f, decbox[3]), 1.0f);

		/* copy decoded box */
		nms_dec_box[num_dec_bbx].xmin = decbox[0];
		nms_dec_box[num_dec_bbx].ymin = decbox[1];
		nms_dec_box[num_dec_bbx].xmax = decbox[2];
		nms_dec_box[num_dec_bbx].ymax = decbox[3];

		nms_dec_box[num_dec_bbx].label = pos;
		nms_dec_box[num_dec_bbx].conf  = max_conf;
		nms_dec_box[num_dec_bbx].valid = 1;

		num_dec_bbx++;
	}
	p_net_proc->nms_num_bboxes = num_dec_bbx;
}

static float bbox_overlap(float x1_min, float y1_min, float x1_max, float y1_max,
		float x2_min, float y2_min, float x2_max, float y2_max)
{
	float area1 = 0.0f, area2 = 0.0f, overlap = 0.0f;

	do {
		float xx1 = EA_MAX(x1_min, x2_min);
		float xx2 = EA_MIN(x1_max, x2_max);
		float yy1 = EA_MAX(y1_min, y2_min);
		float yy2 = EA_MIN(y1_max, y2_max);
		float width = EA_MAX(0.0f, xx2 - xx1);
		float height = EA_MAX(0.0f, yy2 - yy1);

		if (width == 0.0f || height == 0.0f) {
			break;
		}

		area1 = (x1_max - x1_min) * (y1_max - y1_min);
		area2 = (x2_max - x2_min) * (y2_max - y2_min);
		overlap = width * height;
		overlap = overlap / EA_MIN(area1, area2);
	} while(0);

	return overlap;
}

static void opennet_bbox_nms(opennet_proc_param_t *p_net_proc, nnl_opennet_arm_cfg_t *pctl)
{
	opennet_bbox_t *nms_dec_box = p_net_proc->p_nms_bbox;
	uint32_t num_dec_bbx = p_net_proc->nms_num_bboxes;
	uint32_t i = 0, j = 0;
	int merge = 0;
	float overlap_thresh = pctl->overlap_threshold;

	do {
		merge = 0;
		for (i = 0; i < num_dec_bbx; ++i) {
			float conf1 = nms_dec_box[i].conf;
			float xmin_1 = nms_dec_box[i].xmin;
			float ymin_1 = nms_dec_box[i].ymin;
			float xmax_1 = nms_dec_box[i].xmax;
			float ymax_1 = nms_dec_box[i].ymax;
			uint16_t label_1 = nms_dec_box[i].label;
			uint8_t valid1 = nms_dec_box[i].valid;

			if (conf1 == 0.0f || valid1 == 0) {
				continue;
			}

			for (j = 0; j < num_dec_bbx; ++j) {
				float conf2 = nms_dec_box[j].conf;
				uint8_t valid2 = nms_dec_box[j].valid;
				float xmin_2 = nms_dec_box[j].xmin;
				float ymin_2 = nms_dec_box[j].ymin;
				float xmax_2 = nms_dec_box[j].xmax;
				float ymax_2 = nms_dec_box[j].ymax;
				uint16_t label_2 = nms_dec_box[j].label;

				float overlap = bbox_overlap(xmin_1, ymin_1, xmax_1, ymax_1,
					xmin_2, ymin_2, xmax_2, ymax_2);

				if (j == i  || label_1 != label_2 || conf2 == 0.0f ||
					valid2 == 0 || overlap == 0.0f) {
					continue;
				}

				if (overlap > overlap_thresh) {
					merge++;
					if (conf1 > conf2) {
						nms_dec_box[j].valid = 0;
					} else {
						nms_dec_box[i].valid = 0;
						break;
					}
				}
			}
		}
	} while(merge);
}

#define CLASSNAME_LENGTH (24)
#define MAX_CLASS_NUM (1024)
int opennet_arm_post_process(nn_arm_context_t *ctx, vp_output_t *vp_output,
		nn_label_t *labels, int label_count)
{
	int rval = EA_SUCCESS;
	nnl_opennet_arm_cfg_t *opennet_cfg = NULL;
	ea_tensor_t *arm_loc = NULL;
	ea_tensor_t *arm_conf_flatten = NULL;
	ea_tensor_t *odm_loc = NULL;
	ea_tensor_t *odm_conf_flatten = NULL;
	opennet_proc_param_t *p_net_proc = NULL;
	opennet_bbox_t *opennet_result = NULL;
	detection_result_t *res = NULL;
	uint32_t nms_num_bboxes = 0;
	char classNames[MAX_CLASS_NUM][CLASSNAME_LENGTH] =
		{"background", "car", "bicyle", "person"};

	do {
		RVAL_ASSERT(ctx != NULL);
		RVAL_ASSERT(vp_output != NULL);
		RVAL_ASSERT(ctx->result != NULL);
		(void)labels;
		(void)label_count;
		res = (detection_result_t *)ctx->result;
		opennet_cfg = (nnl_opennet_arm_cfg_t *)ctx->nn_arm_config;
		RVAL_ASSERT(opennet_cfg != NULL);
		p_net_proc = opennet_cfg->p_net_proc;
		RVAL_ASSERT(p_net_proc != NULL);
		RVAL_OK(get_tensor_by_name_from_output(vp_output,
					opennet_cfg->output_arm_loc_name, &arm_loc));
		RVAL_OK(ea_tensor_sync_cache(arm_loc, EA_VP, EA_CPU));
		RVAL_OK(get_tensor_by_name_from_output(vp_output,
					opennet_cfg->output_arm_conf_name, &arm_conf_flatten));
		RVAL_OK(ea_tensor_sync_cache(arm_conf_flatten, EA_VP, EA_CPU));
		RVAL_OK(get_tensor_by_name_from_output(vp_output,
					opennet_cfg->output_odm_loc_name, &odm_loc));
		RVAL_OK(ea_tensor_sync_cache(odm_loc, EA_VP, EA_CPU));
		RVAL_OK(get_tensor_by_name_from_output(vp_output,
					opennet_cfg->output_odm_conf_name, &odm_conf_flatten));
		RVAL_OK(ea_tensor_sync_cache(odm_conf_flatten, EA_VP, EA_CPU));

		p_net_proc->p_arm_loc = (float *)ea_tensor_data(arm_loc);
		p_net_proc->p_arm_conf = (float *)ea_tensor_data(arm_conf_flatten);
		p_net_proc->p_odm_loc = (float *)ea_tensor_data(odm_loc);
		p_net_proc->p_odm_conf = (float *)ea_tensor_data(odm_conf_flatten);

		opennet_bbox_regression(p_net_proc, opennet_cfg);
		if (p_net_proc->nms_num_bboxes < 0) {
			printf("opennet nms run failed!\n");
			rval = EA_FAIL;
			break;
		}

		opennet_bbox_nms(p_net_proc, opennet_cfg);
		opennet_result = p_net_proc->p_nms_bbox;
		nms_num_bboxes = p_net_proc->nms_num_bboxes;

		res->valid_det_count = 0;
		for (uint32_t i = 0; i < nms_num_bboxes;i++) {
			if (!opennet_result[i].valid) {
				continue;
			}
			snprintf(res->detections[res->valid_det_count].label, MAX_STR_LEN,
				"%s %.3f", classNames[opennet_result[i].label], opennet_result[i].conf);
			res->detections[res->valid_det_count].x_start = opennet_result[i].xmin;
			res->detections[res->valid_det_count].y_start = opennet_result[i].ymin;
			res->detections[res->valid_det_count].x_end = opennet_result[i].xmax;
			res->detections[res->valid_det_count].y_end = opennet_result[i].ymax;
			res->detections[res->valid_det_count].score = opennet_result[i].conf;
			res->detections[res->valid_det_count].id = opennet_result[i].label;
			res->valid_det_count++;
		}
	} while(0);

	return rval;
}

int opennet_arm_show_result(nn_arm_context_t *ctx, const ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	do {
		if (ctx->in_mode == NN_ARM_RUN_LIVE_MODE) {
			RVAL_OK(draw_detection_bbox_textbox(ctx, tensor));
		} else {
			RVAL_OK(draw_detection_bbox_textbox(ctx, tensor));

			//This will save detection results to txt file which is set by user in file mode.
			if (ctx->f_result > 0) {
				save_bbox_to_txt((detection_result_t *)ctx->result, ctx->file_path, ctx->f_result);
			}

		}
	} while (0);

	return rval;
}
