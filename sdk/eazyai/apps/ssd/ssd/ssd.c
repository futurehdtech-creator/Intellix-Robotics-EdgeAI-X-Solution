/*******************************************************************************
 * ssd.c
 *
 * History:
 *  2020/07/28  - [Qiangqiang Zhang] created
 *
 *
 * Copyright (c) 2020 Ambarella International LP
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

#include "eazyai.h"
#include "eazyai_postprocess.h"
#include "ssd.h"

typedef enum ssd_output_idx_e {
	SSD_OUTPUT_IDX_LOC = 0,
	SSD_OUTPUT_IDX_CONF,
	SSD_OUTPUT_IDX_NUM,
} ssd_output_idx_t;

#define RVAL_ASSERT_STRING_NULL(statement) \
	if (((statement) == NULL) || (strlen(statement) == 0)) { \
		rval = -1; \
		printf("[Error]: %s is NULL !\n", #statement); \
		printf("         [Trace] File: %s, Function: %s, Line: %d\n", __FILE__, __func__, __LINE__); \
		break; \
	}

// for SSD CAFFE
#define DEAFULT_CLASS_NUM	(21)
static const char *DEFAULT_CLASS_NAMES[DEAFULT_CLASS_NUM] = {"background",
							"aeroplane", "bicycle", "bird", "boat",
							"bottle", "bus", "car", "cat", "chair",
							"cow", "diningtable", "dog", "horse",
							"motorbike", "person", "pottedplant",
							"sheep", "sofa", "train", "tvmonitor"};

EA_LOG_DEFINE_LOCAL_IN_FILE(EA_LOG_LEVEL_NOTICE);


static void print_ssd_results(ssd_net_final_result_t *ssd_net_result)
{
	int i = 0;
	printf("*******************************\n");
	printf("SSD detection results\n");
	printf("*******************************\n");
	printf("Detected [%d] objects\n", ssd_net_result->valid_det_count);

	if (ssd_net_result->valid_det_count > 0) {
		printf("-----------------------------------------------------------------------\n");
		printf("#\tlabel\tmin(x, y)\t\tmax(x, y)\t\tscore\n");
		printf("-----------------------------------------------------------------------\n");
		for (i = 0; i < ssd_net_result->valid_det_count; i++) {
			printf("%d\t%d\t(%1.5f, %1.5f)\t(%1.5f, %1.5f)\t%.5f\n",
				i, ssd_net_result->bbox[i].id,
				ssd_net_result->bbox[i].x_min, ssd_net_result->bbox[i].y_min,
				ssd_net_result->bbox[i].x_max, ssd_net_result->bbox[i].y_max,
				ssd_net_result->bbox[i].score);
		}
	}
	printf("-----------------------------------------------------------------------\n\n");

	return;
}

static int get_label_from_file(const char *label_file, char (*labels)[SSD_NET_MAX_LABEL_LEN], uint32_t *label_num)
{
	int rval = 0;
	uint32_t label_count = 0;
	int32_t len = 0, file_len = 0;
	FILE *fp_label = NULL;
	char *label_line_start = NULL;
	char *label_line_end = NULL;
	char label_line[SSD_NET_MAX_LABEL_LEN];

	do {
		// load label from file
		fp_label = fopen(label_file, "r");
		if (fp_label == NULL) {
			printf("can't open label_file[%s] !\n", label_file);
			rval = -1;
			break;
		}

		rval = fseek(fp_label, 0L, SEEK_END);
		if (rval != 0) {
			printf("fseek to end failed !\n");
			rval = -1;
			break;
		}
		file_len = ftell(fp_label);
		if (file_len <= 0) {
			printf("Error: get file size is [%d]!\n", file_len);
			rval = -1;
			break;
		}
		rval = fseek(fp_label, 0L, SEEK_SET);
		if (rval != 0) {
			printf("fseek to start failed !\n");
			rval = -1;
			break;
		}

		while(len != file_len) {
			memset(label_line, 0, SSD_NET_MAX_LABEL_LEN);
			if (fgets(label_line, SSD_NET_MAX_LABEL_LEN, fp_label) == NULL) { //Read a line
				printf("fgets error !\n");
				rval = -1;
				break;
			}
			len = ftell(fp_label);

			// SSD_NET_MAX_LABEL_LEN is too small, fp_label may be truncated.
			if (strlen(label_line) >= SSD_NET_MAX_LABEL_LEN - 1) {
				printf("SSD_NET_MAX_LABEL_LEN[%d] is too small, fp_label may be truncated!\n", SSD_NET_MAX_LABEL_LEN);
				rval = -1;
				break;
			}

			//remove '\''
			label_line_start = strchr(label_line, '\'');
			label_line_end = strrchr(label_line, '\'');
			if (label_line_start && label_line_end && (label_line_end > label_line_start + 1)) {
				*label_line_end = '\0';
				snprintf(labels[label_count], SSD_NET_MAX_LABEL_LEN, "%s", label_line_start + 1);
				label_count++;
			} else {
				printf("[Warning] %s don't satisfy label's format, it will be ignored !\n", label_line);
				continue;
			}

			if ((label_count >= SSD_NET_MAX_LABEL_NUM) && (len != file_len)) {
				printf("The number of label exceeds the maximum %d !\n", SSD_NET_MAX_LABEL_NUM);
				rval = -1;
				break;
			}
		}

		if (rval < 0) {
			break;
		}

		*label_num = label_count;
	} while (0);

	if (fp_label) {
		fclose(fp_label);
		fp_label = NULL;
	}

	return rval;
}

static int get_byte_num_from_bin(const char* filename, uint32_t *byte_num)
{
	FILE* fp = NULL;
	int rval = 0, num = 0;

	do {
		fp = fopen(filename, "rb");
		if (fp == NULL) {
			perror("get_byte_num_from_bin fopen error !\n");
			rval = -1;
			break;
		}

		if (fseek(fp, 0, SEEK_END) != 0) {
			perror("get_byte_num_from_bin fseek error !\n");
			rval = -1;
			break;
		}

		num = ftell(fp);
		if (num < 0) {
			perror("get_byte_num_from_bin ftell error !\n");
			rval = -1;
			break;
		}

		*byte_num = num;
	} while (0);

	if (fp != NULL) {
		fclose(fp);
		fp = NULL;
	}

	return rval;
}

static int get_float_from_bin(const char* filename, uint32_t byte_num, float* buffer)
{
	FILE* fp = NULL;
	int rval = 0;
	uint32_t read_num = 0;

	do {
		fp = fopen(filename, "rb");
		if (fp == NULL) {
			perror("get_float_from_bin fopen error !\n");
			rval = -1;
			break;
		}

		read_num = fread(buffer, 1, byte_num, fp);
		if (read_num != byte_num) {
			printf("get_float_from_bin fread error !\n");
			rval = -1;
			break;
		}

	} while (0);

	if (fp != NULL) {
		fclose(fp);
		fp = NULL;
	}

	return rval;
}

static int ssd_net_arm_postp_init(ssd_net_ctx_t *ssd_net_ctx, ssd_net_params_t *params)
{
	int rval = 0;
	uint32_t byte_num = 0;
	ea_postproc_nn_input_info_t nn_input_info = {0};
	ea_postproc_detection_config_t postp_cfg = {0};
	ea_postproc_tensor_t priorbox = {0};

	do {
		// postp_input
		ssd_net_ctx->postp_input.num = 2;
		ssd_net_ctx->postp_input.p_tensor = \
			(ea_postproc_tensor_t *)malloc(sizeof(ea_postproc_tensor_t) * ssd_net_ctx->postp_input.num);
		memset(ssd_net_ctx->postp_input.p_tensor, 0, sizeof(ea_postproc_tensor_t) * ssd_net_ctx->postp_input.num);

		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_LOC].p_buffer = \
			(uint8_t *)ea_tensor_data(ssd_net_ctx->output_loc_tensor);
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_LOC].shape[EA_P_N] = \
			ea_tensor_shape(ssd_net_ctx->output_loc_tensor)[EA_N];
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_LOC].shape[EA_P_C] = \
			ea_tensor_shape(ssd_net_ctx->output_loc_tensor)[EA_C];
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_LOC].shape[EA_P_H] = \
			ea_tensor_shape(ssd_net_ctx->output_loc_tensor)[EA_H];
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_LOC].shape[EA_P_W] = \
			ea_tensor_shape(ssd_net_ctx->output_loc_tensor)[EA_W];
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_LOC].pitch = ea_tensor_pitch(ssd_net_ctx->output_loc_tensor);
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_LOC].data_format = EA_P_F32;
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_LOC].p_name = params->output_loc;

		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_CONF].p_buffer = \
			(uint8_t *)ea_tensor_data(ssd_net_ctx->output_conf_tensor);
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_CONF].shape[EA_P_N] = \
			ea_tensor_shape(ssd_net_ctx->output_conf_tensor)[EA_N];
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_CONF].shape[EA_P_C] = \
			ea_tensor_shape(ssd_net_ctx->output_conf_tensor)[EA_C];
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_CONF].shape[EA_P_H] = \
			ea_tensor_shape(ssd_net_ctx->output_conf_tensor)[EA_H];
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_CONF].shape[EA_P_W] = \
			ea_tensor_shape(ssd_net_ctx->output_conf_tensor)[EA_W];
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_CONF].pitch = ea_tensor_pitch(ssd_net_ctx->output_conf_tensor);
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_CONF].data_format = EA_P_F32;
		ssd_net_ctx->postp_input.p_tensor[SSD_OUTPUT_IDX_CONF].p_name = params->output_conf;

		// nn_input_info
		nn_input_info.p_in_port_name = NULL;
		nn_input_info.shape[EA_P_N] = ea_tensor_shape(ssd_net_ctx->input_tensor)[EA_N];
		nn_input_info.shape[EA_P_C] = ea_tensor_shape(ssd_net_ctx->input_tensor)[EA_C];
		nn_input_info.shape[EA_P_H] = ea_tensor_shape(ssd_net_ctx->input_tensor)[EA_H];
		nn_input_info.shape[EA_P_W] = ea_tensor_shape(ssd_net_ctx->input_tensor)[EA_W];

		// priorbox
		RVAL_ASSERT_STRING_NULL(params->priorbox_path);
		EA_R_OK(get_byte_num_from_bin(params->priorbox_path, &byte_num));
		priorbox.p_buffer = (float *)malloc(byte_num);
		EA_R_ASSERT(priorbox.p_buffer != NULL);
		memset(priorbox.p_buffer, 0, byte_num);
		EA_R_OK(get_float_from_bin(params->priorbox_path, byte_num, priorbox.p_buffer));
		priorbox.shape[EA_P_N] = 1;
		priorbox.shape[EA_P_C] = 1;
		priorbox.shape[EA_P_H] = 1;
		priorbox.shape[EA_P_W] = byte_num / sizeof(float);
		priorbox.pitch = byte_num;
		priorbox.data_format = EA_P_F32;
		priorbox.p_name = NULL;

		// for run
		ssd_net_ctx->thread_num = params->thread_num;
		ssd_net_ctx->priorbox_scale_factors = params->priorbox_scale_factors;
		ssd_net_ctx->debug_en = params->debug_en;

		// postp_cfg
		postp_cfg.postp_input = ssd_net_ctx->postp_input;
		postp_cfg.p_nn_orig_input_info = &nn_input_info;
		postp_cfg.nn_orig_input_info_num = 1;
		postp_cfg.p_extra_data = &priorbox; // lib will copy them
		postp_cfg.conf_threshold = params->conf_threshold;
		postp_cfg.nms_threshold = params->nms_threshold;
		postp_cfg.nms_topk = params->nms_top_k;
		postp_cfg.topk = params->keep_top_k;
		postp_cfg.output_normalize = !params->unnormalized;
		postp_cfg.class_num = params->class_num;
		postp_cfg.log_level = (params->debug_en) ? (EA_P_LOG_LEVEL_DEBUG) : (EA_P_LOG_LEVEL_NOTICE);
		postp_cfg.box_coord_type = params->box_coord_type;
		postp_cfg.background_label_id = params->background_label_id;

		// ea_postp_ssd_init()
		ssd_net_ctx->postp_ctx = ea_postp_ssd_init(&postp_cfg);
		EA_R_ASSERT(ssd_net_ctx->postp_ctx != NULL);
	} while (0);

	if (rval < 0) {
		if (ssd_net_ctx->postp_ctx) {
			ea_postp_ssd_deinit(ssd_net_ctx->postp_ctx);
			ssd_net_ctx->postp_ctx = NULL;
		}

		if (ssd_net_ctx->postp_input.p_tensor) {
			free(ssd_net_ctx->postp_input.p_tensor);
			ssd_net_ctx->postp_input.p_tensor =NULL;
		}
	}

	if (priorbox.p_buffer) { // Aways do it as it will be copied to lib
		free(priorbox.p_buffer);
		priorbox.p_buffer = NULL;
	}

	return rval;
}

static void ssd_net_arm_postp_deinit(ssd_net_ctx_t *ssd_net_ctx)
{
	if (ssd_net_ctx->postp_ctx) {
		ea_postp_ssd_deinit(ssd_net_ctx->postp_ctx);
		ssd_net_ctx->postp_ctx = NULL;
	}

	if (ssd_net_ctx->postp_input.p_tensor) {
		free(ssd_net_ctx->postp_input.p_tensor);
		ssd_net_ctx->postp_input.p_tensor =NULL;
	}
}

void *ssd_net_init(ssd_net_params_t *params)
{
	int rval = 0;
	int i = 0, ret = -1;
	ssd_net_ctx_t *ssd_net_ctx = NULL;
	uint32_t label_count = 0;
	ea_net_params_t net_param;

	do {
		ssd_net_ctx = (ssd_net_ctx_t *)malloc(sizeof(ssd_net_ctx_t));
		EA_R_ASSERT(ssd_net_ctx != NULL);
		memset(ssd_net_ctx, 0, sizeof(ssd_net_ctx_t));

		// net
		memset(&net_param, 0, sizeof(ea_net_params_t));
		net_param.abort_if_preempted = params->abort_if_preempted;
		net_param.priority = params->priority;
		net_param.print_time = params->nnctrl_print_time;
		ssd_net_ctx->net = ea_net_new(&net_param);
		if (ssd_net_ctx->net == NULL) {
			printf("ea_net_new for ssd failed! \n");
			rval = -1;
			break;
		}

		// input/output
		RVAL_ASSERT_STRING_NULL(params->input_name);
		RVAL_ASSERT_STRING_NULL(params->output_loc);
		RVAL_ASSERT_STRING_NULL(params->output_conf);
		ea_net_config_input(ssd_net_ctx->net, params->input_name);
		ea_net_config_output(ssd_net_ctx->net, params->output_loc);
		ea_net_config_output(ssd_net_ctx->net, params->output_conf);

		// ea_net_load
		RVAL_ASSERT_STRING_NULL(params->model_path);
		if (ea_net_load(ssd_net_ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/) < 0) {
			printf("ea_net_load for ssd failed! \n");
			rval = -1;
			break;
		}

		// get input and output
		ssd_net_ctx->input_tensor = ea_net_input(ssd_net_ctx->net, params->input_name);
		EA_R_ASSERT(ssd_net_ctx->input_tensor);
		ssd_net_ctx->output_loc_tensor = ea_net_output(ssd_net_ctx->net, params->output_loc);
		EA_R_ASSERT(ssd_net_ctx->output_loc_tensor);
		ssd_net_ctx->output_conf_tensor = ea_net_output(ssd_net_ctx->net, params->output_conf);
		EA_R_ASSERT(ssd_net_ctx->output_conf_tensor);

		// loc_tensor: N is 1, C is 1, H is 1, W is all_box_num * 4
		// conf_tensor: N is 1, C is 1, H is 1, W is all_box_num * class_num
		if (params->class_num == 4) {
			printf("!!!!!!! Please make sure the output of network is correct  !!!!!!!\n");
		}
		if ((ea_tensor_shape(ssd_net_ctx->output_loc_tensor)[3] >> 2)
			!= (ea_tensor_shape(ssd_net_ctx->output_conf_tensor)[3] / params->class_num)) {
			printf("The output of network is wrong !\n");
			rval = -1;
			break;
		}

		// get label from file
		memset(ssd_net_ctx->labels, 0, sizeof(char) * SSD_NET_MAX_LABEL_NUM * SSD_NET_MAX_LABEL_LEN);
		if (params->label_path != NULL && strlen(params->label_path) != 0) {
			if (get_label_from_file(params->label_path, ssd_net_ctx->labels, &label_count) < 0) {
				printf("get_label_from_file for ssd failed! \n");
				rval = -1;
				break;
			}
		} else {
			EA_R_ASSERT(DEAFULT_CLASS_NUM <= SSD_NET_MAX_LABEL_NUM);
			for (i = 0; i < DEAFULT_CLASS_NUM; i++) {
				snprintf(ssd_net_ctx->labels[i], sizeof(ssd_net_ctx->labels[i]), "%s", DEFAULT_CLASS_NAMES[i]);
			}
		}

		// for arm postprocess
		ret = ssd_net_arm_postp_init(ssd_net_ctx, params);
		if (ret < 0) {
			printf("ssd_net_arm_postp_init for ssd failed! \n");
			rval = -1;
			break;
		}
	} while (0);

	if (rval < 0) {
		if (ret == 0) {
			ssd_net_arm_postp_deinit(ssd_net_ctx);
		}

		if (ssd_net_ctx) {
			if (ssd_net_ctx->net) {
				ea_net_free(ssd_net_ctx->net);
				ssd_net_ctx->net = NULL;
			}

			free(ssd_net_ctx);
			ssd_net_ctx = NULL;
		}
	}

	return ssd_net_ctx;
}

void ssd_net_deinit(ssd_net_ctx_t *ssd_net_ctx)
{
	ssd_net_arm_postp_deinit(ssd_net_ctx);

	if (ssd_net_ctx) {
		if (ssd_net_ctx->net) {
			ea_net_free(ssd_net_ctx->net);
			ssd_net_ctx->net = NULL;
		}

		free(ssd_net_ctx);
		ssd_net_ctx = NULL;
	}
}

int ssd_net_run_vp_forward(ssd_net_ctx_t *ssd_net_ctx)
{
	int rval = 0;

	rval = ea_net_forward(ssd_net_ctx->net, 1);

	return rval;
}

int ssd_net_run_arm_postproc(IN ssd_net_ctx_t *ssd_net_ctx, IN uint8_t *loc_dram_addr,
	IN uint8_t *conf_dram_addr, OUT ssd_net_final_result_t *ssd_net_result)
{
	int rval = 0;
	uint32_t i = 0, ssd_det_num = 0;
	ea_postproc_input_t *postp_input = NULL;

	do {
		postp_input = &ssd_net_ctx->postp_input;
		postp_input->p_tensor[SSD_OUTPUT_IDX_LOC].p_buffer = loc_dram_addr;
		postp_input->p_tensor[SSD_OUTPUT_IDX_CONF].p_buffer = conf_dram_addr;

		EA_R_OK(ea_postp_ssd(ssd_net_ctx->postp_ctx, postp_input, SSD_NET_MAX_DET_NUM, ssd_net_ctx->thread_num,
			&ssd_net_ctx->priorbox_scale_factors, ssd_net_ctx->postp_result, &ssd_det_num));

		ssd_net_result->valid_det_count = ssd_det_num;
		for (i = 0; i < ssd_det_num; i++) {
			ssd_net_result->bbox[i].id = ssd_net_ctx->postp_result[i].id;
			ssd_net_result->bbox[i].score = ssd_net_ctx->postp_result[i].score;
			ssd_net_result->bbox[i].x_min = ssd_net_ctx->postp_result[i].box.x_start;
			ssd_net_result->bbox[i].y_min = ssd_net_ctx->postp_result[i].box.y_start;
			ssd_net_result->bbox[i].x_max = ssd_net_ctx->postp_result[i].box.x_end;
			ssd_net_result->bbox[i].y_max = ssd_net_ctx->postp_result[i].box.y_end;
			memcpy(ssd_net_result->bbox[i].label, ssd_net_ctx->labels[ssd_net_result->bbox[i].id],
				SSD_NET_MAX_LABEL_LEN);
		}

		if (ssd_net_ctx->debug_en) { // for debug
			print_ssd_results(ssd_net_result);
		}
	} while (0);

	return rval;
}

