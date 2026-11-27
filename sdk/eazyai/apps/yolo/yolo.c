/*******************************************************************************
 * yolo.c
 *
 * History:
 *  2021/03/16  - [Yang Cao] created
 *  2024/09/23  - [Qiangqiang Zhang] Modified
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "eazyai.h"
#include "eazyai_postprocess.h"
#include "yolo.h"

#define MAX_FLOAT_VALUE_NUM (32)
#define DEAFULT_CLASS_NUM   (80)

EA_LOG_DEFINE_LOCAL_IN_FILE(EA_LOG_LEVEL_NOTICE);

static const char *DEFAULT_CLASS_NAMES[DEAFULT_CLASS_NUM] =
	{"person", "bicycle", "car", "motorcycle", "airplane",
	"bus", "train", "truck", "boat", "traffic light",
	"fire hydrant", "stop sign", "parking meter", "bench", "bird",
	"cat", "dog", "horse", "sheep", "cow",
	"elephant", "bear", "zebra", "giraffe", "backpack",
	"umbrella", "handbag", "tie", "suitcase", "frisbee",
	"skis", "snowboard", "sports ball", "kite", "baseball bat",
	"baseball glove", "skateboard", "surfboard", "tennis racket", "bottle",
	"wine glass", "cup", "fork", "knife", "spoon",
	"bowl", "banana", "apple", "sandwich", "orange",
	"broccoli", "carrot", "hot dog", "pizza", "donut",
	"cake", "chair", "couch", "potted plant", "bed",
	"dining table", "toilet", "tv", "laptop", "mouse",
	"remote", "keyboard", "cell phone", "microwave", "oven",
	"toaster", "sink", "refrigerator", "book", "clock",
	"vase", "scissors", "teddy bear", "hair drier", "toothbrush"};

static float ANCHORS[YOLO_ANCHOR_NUM] = {10, 13, 16, 30, 33, 23, 30, 61, 62, 45, 59, 119, 116, 90, 156, 198, 373, 326};

static int get_anchor_from_file(const char *anchor_file, float *anchor, uint32_t anchor_num)
{
	int rval = 0;
	FILE *file= NULL;
	char temp_ch;
	char temp_str[MAX_FLOAT_VALUE_NUM];
	uint32_t i = 0, n = 0, not_file_end = 1;

	file = fopen(anchor_file, "r");
	if (file) {
		printf("Reload anchor value with anchor file!\n");

		memset(anchor, 0, sizeof(float) * anchor_num);
		while (not_file_end) {
			temp_ch = fgetc(file);
			if (temp_ch == ',' || feof(file)) {
				if (i > 0 && n < anchor_num) {
					temp_str[i++] = '\0';
					anchor[n] = atof(temp_str);
					memset(temp_str, 0, MAX_FLOAT_VALUE_NUM);
					i = 0;
					n++;

					if (n > anchor_num) {
						printf("The anchor num > %d which should be wrong!\n", anchor_num);
						not_file_end = 1;
						break;
					}

					if (feof(file)) {
						not_file_end = 1;
						break;
					}
				} else {
					printf("Skip invalid digital!\n");
				}
			} else {
				if (i < MAX_FLOAT_VALUE_NUM) {
					temp_str[i++] = temp_ch;
				} else {
					printf("The valid float value > %d which is not supported!\n", MAX_FLOAT_VALUE_NUM);
					not_file_end = 1;
					break;
				}
			}
		}

		if (n == anchor_num) {
			printf("Anchor Value is: ");
			for (i = 0; i < (n - 1); i++) {
				printf("%f, ", anchor[i]);
			}
			printf("%f!\n", anchor[n - 1]);

		} else {
			printf("Fail to init anchor value!\n");
			rval = -1;
		}

		fclose(file);
	} else {
		printf("Open anchor file fail ! \n");
		rval = -1;
	}

	return rval;
}

static int get_label_from_file(const char *label_file, char (*labels)[YOLO_MAX_LABEL_LEN], uint32_t *label_num)
{
	int rval = 0;
	uint32_t label_count = 0;
	int32_t len = 0, file_len = 0;
	FILE *fp_label = NULL;
	char *label_line_start = NULL;
	char *label_line_end = NULL;
	char label_line[YOLO_MAX_LABEL_LEN];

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

		while (len != file_len) {
			memset(label_line, 0, YOLO_MAX_LABEL_LEN);
			if (fgets(label_line, YOLO_MAX_LABEL_LEN, fp_label) == NULL) { //Read a line
				printf("fgets error !\n");
				rval = -1;
				break;
			}
			len = ftell(fp_label);

			// YOLO_MAX_LABEL_LEN is too small, fp_label may be truncated.
			if (strlen(label_line) >= YOLO_MAX_LABEL_LEN - 1) {
				printf("YOLO_MAX_LABEL_LEN[%d] is too small, fp_label may be truncated!\n", YOLO_MAX_LABEL_LEN);
				rval = -1;
				break;
			}

			//remove '\''
			label_line_start = strchr(label_line, '\'');
			label_line_end = strrchr(label_line, '\'');
			if (label_line_start && label_line_end && (label_line_end > label_line_start + 1)) {
				*label_line_end = '\0';
				snprintf(labels[label_count], YOLO_MAX_LABEL_LEN, "%s", label_line_start + 1);
				label_count++;
			} else {
				printf("[Warning] %s don't satisfy label's format, it will be ignored !\n", label_line);
				continue;
			}

			if ((label_count >= YOLO_MAX_LABEL_NUM) && (len != file_len)) {
				printf("The number of label exceeds the maximum %d !\n", YOLO_MAX_LABEL_NUM);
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

static int yolo_postproc_init(yolo_ctx_t *yolo_ctx, const yolo_params_t *param)
{
	int rval = 0;
	uint32_t i = 0;
	ea_postproc_detection_config_t config;
	ea_postproc_nn_input_info_t nn_input_info = {0};
	ea_postproc_tensor_t anchor;

	do {
		EA_R_ASSERT(yolo_ctx != NULL);
		EA_R_ASSERT(param != NULL);

		memset(&config, 0, sizeof(ea_postproc_detection_config_t));

		config.conf_threshold = param->conf_threshold;
		config.nms_threshold = param->nms_threshold;
		config.topk = param->topk;
		config.output_normalize = 1;
		config.class_num = param->class_num;
		config.log_level = param->log_level;
		config.use_multi_cls = param->use_multi_cls;
		config.use_exp = param->use_exp;

		// postp_input
		yolo_ctx->postp_input = (ea_postproc_input_t *)malloc(sizeof(ea_postproc_input_t));
		EA_R_ASSERT(yolo_ctx->postp_input != NULL);
		memset(yolo_ctx->postp_input, 0, sizeof(ea_postproc_input_t));

		yolo_ctx->postp_input->num = param->feature_number;
		yolo_ctx->postp_input->p_tensor = \
			(ea_postproc_tensor_t *)malloc(yolo_ctx->postp_input->num * sizeof(ea_postproc_tensor_t));
		EA_R_ASSERT(yolo_ctx->postp_input->p_tensor != NULL);
		memset(yolo_ctx->postp_input->p_tensor, 0, yolo_ctx->postp_input->num * sizeof(ea_postproc_tensor_t));
		for (i = 0; i < yolo_ctx->postp_input->num; i++) {
			yolo_ctx->postp_input->p_tensor[i].data_format = EA_P_F32;
			yolo_ctx->postp_input->p_tensor[i].shape[EA_N] = ea_tensor_shape(yolo_ctx->feature_map_tensors[i])[EA_N];
			yolo_ctx->postp_input->p_tensor[i].shape[EA_C] = ea_tensor_shape(yolo_ctx->feature_map_tensors[i])[EA_C];
			yolo_ctx->postp_input->p_tensor[i].shape[EA_H] = ea_tensor_shape(yolo_ctx->feature_map_tensors[i])[EA_H];
			yolo_ctx->postp_input->p_tensor[i].shape[EA_W] = ea_tensor_shape(yolo_ctx->feature_map_tensors[i])[EA_W];
			yolo_ctx->postp_input->p_tensor[i].pitch = ea_tensor_pitch(yolo_ctx->feature_map_tensors[i]);
			yolo_ctx->postp_input->p_tensor[i].p_buffer = ea_tensor_data(yolo_ctx->feature_map_tensors[i]);
			yolo_ctx->postp_input->p_tensor[i].p_name = param->feature_map_names[i];
		}
		memcpy(&config.postp_input, yolo_ctx->postp_input, sizeof(ea_postproc_input_t));

		// nn_orig_input_info
		config.nn_orig_input_info_num = 1;
		config.p_nn_orig_input_info = &nn_input_info;
		config.p_nn_orig_input_info->p_in_port_name = NULL;	// Not necessary
		config.p_nn_orig_input_info->shape[EA_N] = ea_tensor_shape(yolo_ctx->input_tensor)[EA_N];
		config.p_nn_orig_input_info->shape[EA_C] = ea_tensor_shape(yolo_ctx->input_tensor)[EA_C];
		config.p_nn_orig_input_info->shape[EA_H] = ea_tensor_shape(yolo_ctx->input_tensor)[EA_H];
		config.p_nn_orig_input_info->shape[EA_W] = ea_tensor_shape(yolo_ctx->input_tensor)[EA_W];

		// p_extra_data, for anchor
		memset(&anchor, 0, sizeof(ea_postproc_tensor_t));
		anchor.shape[EA_N] = 1;
		anchor.shape[EA_C] = 1;
		anchor.shape[EA_H] = 1;
		anchor.shape[EA_W] = param->feature_number == YOLO_FEATURE_MAP_NUM ? YOLO_ANCHOR_NUM : TINY_YOLO_ANCHOR_NUM;
		anchor.pitch = anchor.shape[EA_W];
		anchor.data_format = EA_P_F32;
		anchor.p_name = NULL;	// Not necessary
		anchor.p_buffer = (float *)malloc(anchor.shape[EA_W] * sizeof(float));
		EA_R_ASSERT(anchor.p_buffer != NULL);
		memset(anchor.p_buffer, 0, anchor.shape[EA_W] * sizeof(float));
		memcpy((float *)anchor.p_buffer, ANCHORS, anchor.shape[EA_W] * sizeof(float));
		config.p_extra_data = &anchor;    // just need it in init()

		// init()
		yolo_ctx->postp_ctx = ea_postp_yolo_det_common_init(&config);
		EA_R_ASSERT(yolo_ctx->postp_ctx != NULL);

		// postp_result
		yolo_ctx->postp_result = (ea_postproc_detection_bbox_t *)malloc(MAX_DETECTION_NUM * sizeof(ea_postproc_detection_bbox_t));
		EA_R_ASSERT(yolo_ctx->postp_result != NULL);
		memset(yolo_ctx->postp_result, 0, MAX_DETECTION_NUM * sizeof(ea_postproc_detection_bbox_t));
	} while (0);

	if (rval < 0) {
		if (yolo_ctx->postp_result) {
			free(yolo_ctx->postp_result);
			yolo_ctx->postp_result = NULL;
		}

		if (yolo_ctx->postp_ctx) {
			ea_postp_yolo_det_common_deinit(yolo_ctx->postp_ctx);
			yolo_ctx->postp_ctx = NULL;
		}

		if (yolo_ctx->postp_input) {
			if (yolo_ctx->postp_input->p_tensor) {
				free(yolo_ctx->postp_input->p_tensor);
				yolo_ctx->postp_input->p_tensor = NULL;
			}

			free(yolo_ctx->postp_input);
			yolo_ctx->postp_input = NULL;
		}
	}

	if (anchor.p_buffer) {
		free(anchor.p_buffer);
		anchor.p_buffer = NULL;
	}

	return rval;
}

static void yolo_postproc_deinit(yolo_ctx_t *yolo_ctx)
{
	if (yolo_ctx->postp_result) {
		free(yolo_ctx->postp_result);
		yolo_ctx->postp_result = NULL;
	}

	if (yolo_ctx->postp_ctx) {
		ea_postp_yolo_det_common_deinit(yolo_ctx->postp_ctx);
		yolo_ctx->postp_ctx = NULL;
	}

	if (yolo_ctx->postp_input) {
		if (yolo_ctx->postp_input->p_tensor) {
			free(yolo_ctx->postp_input->p_tensor);
			yolo_ctx->postp_input->p_tensor = NULL;
		}

		free(yolo_ctx->postp_input);
		yolo_ctx->postp_input = NULL;
	}
}

void *yolo_init(const yolo_params_t *params)
{
	int rval = 0, i = 0;
	int postp_ret = 0;
	uint32_t valid_label_count = 0;
	yolo_ctx_t *yolo_ctx = NULL;
	ea_net_params_t net_param = {0};

	do {
		EA_R_ASSERT(params != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		yolo_ctx = (yolo_ctx_t *)malloc(sizeof(yolo_ctx_t));
		EA_R_ASSERT(yolo_ctx != NULL);
		memset(yolo_ctx, 0, sizeof(yolo_ctx_t));

		// net
		memset(&net_param, 0, sizeof(ea_net_params_t));
		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			net_param.verbose_print = 1;
		}
		yolo_ctx->net = ea_net_new(&net_param);
		EA_R_ASSERT(yolo_ctx->net != NULL);

		// input
		ea_net_config_input(yolo_ctx->net, params->input_name);

		// output
		for (i = 0; i < params->feature_number; i++) {
			ea_net_config_output(yolo_ctx->net, params->feature_map_names[i]);
		}

		// load net
		RVAL_OK(ea_net_load(yolo_ctx->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/));

		// get intput/output tensor
		yolo_ctx->input_tensor = ea_net_input(yolo_ctx->net, params->input_name);
		for (i = 0; i < params->feature_number; i++) {
			yolo_ctx->feature_map_tensors[i] = ea_net_output(yolo_ctx->net, params->feature_map_names[i]);
		}

		// get label from file
		memset(yolo_ctx->labels, 0, YOLO_MAX_LABEL_NUM * YOLO_MAX_LABEL_LEN);
		if (params->label_path != NULL && strlen(params->label_path) > 0) {
			if (get_label_from_file(params->label_path, yolo_ctx->labels, &valid_label_count) < 0) {
				printf("get_label_from_file for yolo failed! \n");
				rval = -1;
				break;
			}
		} else {
			for (i = 0; i < DEAFULT_CLASS_NUM; i++) {
				memset(yolo_ctx->labels[i], 0, YOLO_MAX_LABEL_LEN);
				snprintf(yolo_ctx->labels[i], YOLO_MAX_LABEL_LEN, "%s", DEFAULT_CLASS_NAMES[i]);
			}
			valid_label_count = DEAFULT_CLASS_NUM;
		}

		// get ANCHORS from file
		uint32_t anchor_num = params->feature_number == YOLO_FEATURE_MAP_NUM ? YOLO_ANCHOR_NUM : TINY_YOLO_ANCHOR_NUM;
		if (params->anchor_path != NULL && strlen(params->anchor_path) > 0) {
			memset(ANCHORS, 0, sizeof(float) * YOLO_ANCHOR_NUM);
			EA_R_OK(get_anchor_from_file(params->anchor_path, ANCHORS, anchor_num));
		}

		postp_ret = yolo_postproc_init(yolo_ctx, params);
		if (postp_ret < 0) {
			printf("yolo_postproc_init failed! \n");
			rval = -1;
			break;
		}
	} while (0);

	if (rval < 0) {
		if (postp_ret) {
			yolo_postproc_deinit(yolo_ctx);
		}

		if (yolo_ctx) {
			if (yolo_ctx->net) {
				ea_net_free(yolo_ctx->net);
				yolo_ctx->net = NULL;
			}

			free(yolo_ctx);
			yolo_ctx = NULL;
		}
	}

	return yolo_ctx;
}

void yolo_deinit(yolo_ctx_t *yolo_ctx)
{
	yolo_postproc_deinit(yolo_ctx);

	if (yolo_ctx) {
		if (yolo_ctx->net) {
			ea_net_free(yolo_ctx->net);
			yolo_ctx->net = NULL;
		}

		free(yolo_ctx);
		yolo_ctx = NULL;
	}

	EA_LOG_NOTICE("yolo_deinit\n");
}

ea_tensor_t *yolo_input(yolo_ctx_t *yolo_ctx)
{
	return yolo_ctx->input_tensor;
}

int yolo_vp_forward(yolo_ctx_t *yolo_ctx)
{
	int rval = 0;

	do {
		EA_R_OK(ea_net_forward(yolo_ctx->net, 1/*batch*/));
	} while (0);

	return rval;
}

int yolo_arm_postproc(yolo_ctx_t *yolo_ctx, yolo_result_t *yolo_result)
{
	int rval = 0;
	ea_postproc_input_t *postp_input = NULL;
	uint32_t valid_det_num = 0, i = 0;
	ea_postproc_detection_bbox_t *postp_result = NULL;

	do {
		postp_input = yolo_ctx->postp_input;
		for (i = 0; i < postp_input->num; i++) {
			ea_tensor_sync_cache(yolo_ctx->feature_map_tensors[i], EA_VP, EA_CPU);
			postp_input->p_tensor[i].p_buffer = ea_tensor_data(yolo_ctx->feature_map_tensors[i]);
		}

		postp_result = (ea_postproc_detection_bbox_t *)yolo_ctx->postp_result;
		EA_R_OK(ea_postp_yolo_det_common(yolo_ctx->postp_ctx, postp_input, MAX_DETECTION_NUM, postp_result, &valid_det_num));

		yolo_result->valid_det_count = valid_det_num;
		for (i = 0; i < valid_det_num; i++) {
			yolo_result->bbox[i].id = postp_result[i].id;
			yolo_result->bbox[i].score = postp_result[i].score;
			yolo_result->bbox[i].x_min = postp_result[i].box.x_start;
			yolo_result->bbox[i].y_min = postp_result[i].box.y_start;
			yolo_result->bbox[i].x_max = postp_result[i].box.x_end;
			yolo_result->bbox[i].y_max = postp_result[i].box.y_end;
			snprintf(yolo_result->bbox[i].label, YOLO_MAX_LABEL_LEN, "%s", yolo_ctx->labels[postp_result[i].id]);
		}
	} while (0);

	return rval;
}

