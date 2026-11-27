/*******************************************************************************
 * mtcnn.c
 *
 * History:
 *  2020/08/06 - [Du You] create file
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>

#include <eazyai.h>

#include "mtcnn.h"

// choose the original resolution to do resize, this will improve the precision but cut down the performance
#define USE_IMG_TENSOR_IN_PYRAMID_RESIZE	1

#define MAX_PATH_STRLEN		256
#define STRIDE				2
#define CELL_SIZE			12
#define ONET_SIZE			48

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static void sort_pnet(mtcnn_t *mtcnn)
{
	int i, k;
	ea_net_t *net;

	// sort pnet by input size in descending, for pyramid resize
	for (i = 0; i < mtcnn->pnet_valid_count - 1; i++) {
		for (k = i + 1; k < mtcnn->pnet_valid_count; k++) {
			if (ea_tensor_shape(ea_net_input(mtcnn->pnet[i], MTCNN_PNET_INPUT_NAME))[2]
				< ea_tensor_shape(ea_net_input(mtcnn->pnet[k], MTCNN_PNET_INPUT_NAME))[2]) {
				net = mtcnn->pnet[i];
				mtcnn->pnet[i] = mtcnn->pnet[k];
				mtcnn->pnet[k] = net;
			}
		}
	}
}

static int load_models(mtcnn_t *mtcnn, const mtcnn_params_t *params)
{
	int rval = 0;
	char *model_dir_slant = NULL;
	char *model_path = NULL;
	DIR *d = NULL;
	struct dirent *dir;
	ea_net_params_t net_params = {0};
	int i;

	do {
		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			net_params.verbose_print = 1;
		}

		RVAL_ASSERT(strlen(params->model_dir) <= MAX_PATH_STRLEN);
		model_dir_slant = (char *)malloc(MAX_PATH_STRLEN + 1);
		RVAL_ASSERT(model_dir_slant != NULL);
		memset(model_dir_slant, 0, MAX_PATH_STRLEN + 1);
		model_path = (char *)malloc(MAX_PATH_STRLEN + 1);
		RVAL_ASSERT(model_path != NULL);
		memset(model_path, 0, MAX_PATH_STRLEN + 1);

		snprintf(model_dir_slant, MAX_PATH_STRLEN + 1, "%s", params->model_dir);
		if (model_dir_slant[strlen(model_dir_slant) - 1] != '/') {
			strncat(model_dir_slant, "/", MAX_PATH_STRLEN - strlen(model_dir_slant));
		}

		d = opendir(model_dir_slant);

		if (d)
		{
			mtcnn->pnet_valid_count = 0;

			while ((dir = readdir(d)) != NULL)
			{
				if (strlen(dir->d_name) > MAX_PATH_STRLEN) {
					EA_LOG_ERROR("file name is too long, should be less than %d\n", MAX_PATH_STRLEN);
					rval = -1;
					break;
				}

				if (strstr(dir->d_name, "pnet") && strstr(dir->d_name, ".bin")) {
					if (mtcnn->pnet_valid_count >= MAX_PNET_NUM) {
						EA_LOG_ERROR("more than %d pnet models are under the directory\n", MAX_PNET_NUM);
						rval = -1;
						break;
					}
					memset(model_path, 0, MAX_PATH_STRLEN + 1);
					snprintf(model_path, MAX_PATH_STRLEN + 1, "%s", model_dir_slant);
					strncat(model_path, dir->d_name, MAX_PATH_STRLEN - strlen(model_path));
					mtcnn->pnet[mtcnn->pnet_valid_count] = ea_net_new(&net_params);
					RVAL_ASSERT(mtcnn->pnet[mtcnn->pnet_valid_count] != NULL);
					ea_net_config_input(mtcnn->pnet[mtcnn->pnet_valid_count], MTCNN_PNET_INPUT_NAME);
					ea_net_config_output(mtcnn->pnet[mtcnn->pnet_valid_count], MTCNN_PNET_CLS_PROB_NAME);
					ea_net_config_output(mtcnn->pnet[mtcnn->pnet_valid_count], MTCNN_PNET_BBOX_PRED_NAME);
					RVAL_OK(ea_net_load(mtcnn->pnet[mtcnn->pnet_valid_count], EA_NET_LOAD_FILE, (void *)model_path, 1/*max_batch*/));
					mtcnn->pnet_valid_count++;
				} else if (strstr(dir->d_name, "rnet") && strstr(dir->d_name, ".bin")) {
					if (mtcnn->rnet != NULL) {
						EA_LOG_ERROR("there should be only one rnet model under the directory\n");
						rval = -1;
						break;
					}
					memset(model_path, 0, MAX_PATH_STRLEN + 1);
					snprintf(model_path, MAX_PATH_STRLEN + 1, "%s", model_dir_slant);
					strncat(model_path, dir->d_name, MAX_PATH_STRLEN - strlen(model_path));
					mtcnn->rnet = ea_net_new(&net_params);
					RVAL_ASSERT(mtcnn->rnet != NULL);
					ea_net_config_input(mtcnn->rnet, MTCNN_RNET_INPUT_NAME);
					ea_net_config_output(mtcnn->rnet, MTCNN_RNET_CLS_PROB_NAME);
					ea_net_config_output(mtcnn->rnet, MTCNN_RNET_BBOX_PRED_NAME);
					RVAL_OK(ea_net_load(mtcnn->rnet, EA_NET_LOAD_FILE, (void *)model_path, params->pnet_max_nms_out/*max_batch*/));
				} else if (strstr(dir->d_name, "onet") && strstr(dir->d_name, ".bin")) {
					if (mtcnn->onet != NULL) {
						EA_LOG_ERROR("there should be only one onet model under the directory\n");
						rval = -1;
						break;
					}
					memset(model_path, 0, MAX_PATH_STRLEN + 1);
					snprintf(model_path, MAX_PATH_STRLEN + 1, "%s", model_dir_slant);
					strncat(model_path, dir->d_name, MAX_PATH_STRLEN - strlen(model_path));
					mtcnn->onet = ea_net_new(&net_params);
					RVAL_ASSERT(mtcnn->onet != NULL);
					ea_net_config_input(mtcnn->onet, MTCNN_ONET_INPUT_NAME);
					ea_net_config_output(mtcnn->onet, MTCNN_ONET_CLS_PROB_NAME);
					ea_net_config_output(mtcnn->onet, MTCNN_ONET_BBOX_PRED_NAME);
					ea_net_config_output(mtcnn->onet, MTCNN_ONET_LANDMARK_PRED_NAME);
					RVAL_OK(ea_net_load(mtcnn->onet, EA_NET_LOAD_FILE, (void *)model_path, params->rnet_max_nms_out/*max_batch*/));
				}
			}

			RVAL_BREAK();
		} else {
			EA_LOG_ERROR("can't open directory %s\n", model_dir_slant);
			rval = -1;
			break;
		}

		if (mtcnn->pnet_valid_count == 0) {
			EA_LOG_ERROR("no pnet model found\n");
			rval = -1;
			break;
		}

		if (mtcnn->rnet == NULL) {
			EA_LOG_ERROR("no rnet model found\n");
			rval = -1;
			break;
		}

		if (mtcnn->onet == NULL) {
			EA_LOG_ERROR("no onet model found\n");
			rval = -1;
			break;
		}

		sort_pnet(mtcnn);
		for (i = 0; i < mtcnn->pnet_valid_count; i++) {
			mtcnn->pnet_input_tensor[i] = ea_net_input(mtcnn->pnet[i], MTCNN_PNET_INPUT_NAME);
			mtcnn->pnet_cls_prob_tensor[i] = ea_net_output(mtcnn->pnet[i], MTCNN_PNET_CLS_PROB_NAME);
			mtcnn->pnet_bbox_pred_tensor[i] = ea_net_output(mtcnn->pnet[i], MTCNN_PNET_BBOX_PRED_NAME);
		}

		mtcnn->rnet_input_tensor = ea_net_input(mtcnn->rnet, MTCNN_RNET_INPUT_NAME);
		mtcnn->rnet_cls_prob_tensor = ea_net_output(mtcnn->rnet, MTCNN_RNET_CLS_PROB_NAME);
		mtcnn->rnet_bbox_pred_tensor = ea_net_output(mtcnn->rnet, MTCNN_RNET_BBOX_PRED_NAME);
		mtcnn->onet_input_tensor = ea_net_input(mtcnn->onet, MTCNN_ONET_INPUT_NAME);
		mtcnn->onet_cls_prob_tensor = ea_net_output(mtcnn->onet, MTCNN_ONET_CLS_PROB_NAME);
		mtcnn->onet_bbox_pred_tensor = ea_net_output(mtcnn->onet, MTCNN_ONET_BBOX_PRED_NAME);
		mtcnn->onet_landmark_pred_tensor = ea_net_output(mtcnn->onet, MTCNN_ONET_LANDMARK_PRED_NAME);
	} while(0);

	if (d) {
		closedir(d);
	}

	if (model_dir_slant) {
		free(model_dir_slant);
	}

	if (model_path) {
		free(model_path);
	}

	return rval;
}

int mtcnn_init(mtcnn_t *mtcnn, const mtcnn_params_t *params)
{
	int rval = 0;
	size_t shape[4];
	int i;

	do {
		RVAL_ASSERT(mtcnn != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->model_dir != NULL);
		RVAL_ASSERT(strlen(params->model_dir) != 0);
		memset(mtcnn, 0, sizeof(mtcnn_t));
		mtcnn->pnet_max_nms_out = params->pnet_max_nms_out;
		mtcnn->rnet_max_nms_out = params->rnet_max_nms_out;
		mtcnn->pnet_nms_threshold = params->pnet_nms_threshold;
		mtcnn->all_pnet_nms_threshold = params->all_pnet_nms_threshold;
		mtcnn->rnet_nms_threshold = params->rnet_nms_threshold;
		mtcnn->onet_nms_threshold = params->onet_nms_threshold;
		mtcnn->pnet_score_threshold = params->pnet_score_threshold;
		mtcnn->rnet_score_threshold = params->rnet_score_threshold;
		mtcnn->onet_score_threshold = params->onet_score_threshold;
		RVAL_OK(load_models(mtcnn, params));
		shape[0] = 1;
		shape[1] = 3;
		shape[2] = ea_tensor_shape(mtcnn->pnet_input_tensor[0])[2] * ONET_SIZE / CELL_SIZE;
		shape[3] = ea_tensor_shape(mtcnn->pnet_input_tensor[0])[3] * ONET_SIZE / CELL_SIZE;
		// pnet size has the same aspect ratio as FOV
		if (shape[3] > (size_t)params->image_width) {
			shape[2] = params->image_width * shape[2] / shape[3];
			shape[3] = params->image_width;
		}

		EA_LOG_NOTICE("MTCNN preferred YUV size is around %ldx%ld\n", shape[3], shape[2]);
		mtcnn->img_tensor = ea_tensor_new(EA_U8, shape, 0/*pitch*/);
		RVAL_ASSERT(mtcnn->img_tensor != NULL);
	} while (0);

	if (rval < 0) {
		if (mtcnn) {
			if (mtcnn->img_tensor) {
				ea_tensor_free(mtcnn->img_tensor);
			}

			for (i = 0; i < mtcnn->pnet_valid_count; i++) {
				ea_net_free(mtcnn->pnet[i]);
			}

			mtcnn->pnet_valid_count = 0;
			ea_net_free(mtcnn->rnet);
			ea_net_free(mtcnn->onet);
		}
	}

	return rval;
}

void mtcnn_deinit(mtcnn_t *mtcnn)
{
	int i;

	if (mtcnn) {
		if (mtcnn->onet_bbox_x1y1x2y2score) {
			free(mtcnn->onet_bbox_x1y1x2y2score);
			mtcnn->onet_bbox_x1y1x2y2score = NULL;
			mtcnn->onet_bbox_count = 0;
		}

		if (mtcnn->onet_landmarks) {
			free(mtcnn->onet_landmarks);
			mtcnn->onet_landmarks = NULL;
		}

		if (mtcnn->img_tensor) {
			ea_tensor_free(mtcnn->img_tensor);
			mtcnn->img_tensor = NULL;
		}

		for (i = 0; i < mtcnn->pnet_valid_count; i++) {
			ea_net_free(mtcnn->pnet[i]);
			mtcnn->pnet[i] = NULL;
		}

		mtcnn->pnet_valid_count = 0;
		ea_net_free(mtcnn->rnet);
		mtcnn->rnet = NULL;
		ea_net_free(mtcnn->onet);
		mtcnn->onet = NULL;
	}
}

ea_tensor_t *mtcnn_input(mtcnn_t *mtcnn)
{
	return mtcnn->img_tensor;
}

int mtcnn_update_input(mtcnn_t *mtcnn, ea_tensor_t *input)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(mtcnn != NULL);
		RVAL_ASSERT(input != NULL);
		if (mtcnn->img_tensor) {
			ea_tensor_free(mtcnn->img_tensor);
			mtcnn->img_tensor = NULL;
		}

		mtcnn->img_tensor = ea_tensor_new_from_other(input, 0);
	} while (0);

	return rval;
}

static int pnet_preprocess(mtcnn_t *mtcnn)
{
	int rval = 0;
	ea_tensor_t **resize_src = NULL;
	ea_tensor_t **resize_dst = NULL;
	int i;

	do {
		resize_src = (ea_tensor_t **)malloc(sizeof(ea_tensor_t *) * mtcnn->pnet_valid_count);
		RVAL_ASSERT(resize_src != NULL);
		resize_dst = (ea_tensor_t **)malloc(sizeof(ea_tensor_t *) * mtcnn->pnet_valid_count);
		RVAL_ASSERT(resize_dst != NULL);
		resize_src[0] = mtcnn->img_tensor;
		resize_dst[0] = mtcnn->pnet_input_tensor[0];
		for (i = 1; i < mtcnn->pnet_valid_count; i++) {
			resize_src[i] = mtcnn->pnet_input_tensor[i - 1];
			resize_dst[i] = mtcnn->pnet_input_tensor[i];
		}

		RVAL_OK(ea_crop_resize(resize_src, mtcnn->pnet_valid_count, resize_dst, mtcnn->pnet_valid_count, NULL, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
	} while (0);

	if (resize_src) {
		free(resize_src);
	}

	if (resize_dst) {
		free(resize_dst);
	}

	return rval;
}

static int pnet_forward(mtcnn_t *mtcnn)
{
	int rval = 0;
	int i;

	do {
		for (i = 0; i < mtcnn->pnet_valid_count; i++) {
			RVAL_OK(ea_net_forward(mtcnn->pnet[i], 1/*batch*/));
		}

		RVAL_BREAK();
	} while (0);

	return rval;
}

static int pnet_post_process(mtcnn_t *mtcnn)
{
	int rval = 0;
	float *cls_prob = NULL;
	float *bbox_pred_y1 = NULL;
	float *bbox_pred_x1 = NULL;
	float *bbox_pred_y2 = NULL;
	float *bbox_pred_x2 = NULL;
	float scale_w;
	float scale_h;
	int output_h;
	int output_w;
	int output_pitch;
	float *anchor_x1y1x2y2score[MAX_PNET_NUM] = {NULL};
	float *bbox_pred_x1y1x2y2[MAX_PNET_NUM] = {NULL};
	int count[MAX_PNET_NUM] = {0};
	float *nms_anchor_x1y1x2y2score[MAX_PNET_NUM] = {NULL};
	float *nms_bbox_pred_x1y1x2y2[MAX_PNET_NUM] = {NULL};
	int nms_count[MAX_PNET_NUM] = {0};
	float *all_anchor_x1y1x2y2score = NULL;
	float *all_bbox_pred_x1y1x2y2 = NULL;
	int all_count = 0;
	float *nms_all_anchor_x1y1x2y2score = NULL;
	float *nms_all_bbox_pred_x1y1x2y2 = NULL;
	int nms_all_count = 0;
	float score;
	float bbox_w;
	float bbox_h;
	int index;
	int i, h, w;

	do {
		for (int i = 0; i < mtcnn->pnet_valid_count; i++) {
			scale_w = (float)ea_tensor_shape(mtcnn->pnet_input_tensor[i])[3] / (float)ea_tensor_shape(mtcnn->img_tensor)[3];
			scale_h = (float)ea_tensor_shape(mtcnn->pnet_input_tensor[i])[2] / (float)ea_tensor_shape(mtcnn->img_tensor)[2];

			output_h = ea_tensor_shape(mtcnn->pnet_cls_prob_tensor[i])[2];
			output_w = ea_tensor_shape(mtcnn->pnet_cls_prob_tensor[i])[3];
			RVAL_ASSERT((ea_tensor_pitch(mtcnn->pnet_cls_prob_tensor[i]) % sizeof(float)) == 0);
			// pitch of float array
			output_pitch = ea_tensor_pitch(mtcnn->pnet_cls_prob_tensor[i]) / sizeof(float);
			// the second score matrix is the real score
			RVAL_OK(ea_tensor_sync_cache(mtcnn->pnet_cls_prob_tensor[i], EA_VP, EA_CPU));
			RVAL_OK(ea_tensor_sync_cache(mtcnn->pnet_bbox_pred_tensor[i], EA_VP, EA_CPU));
			cls_prob = (float *)ea_tensor_data(mtcnn->pnet_cls_prob_tensor[i]) +
				output_h * output_pitch;
			// the channel of bbox_pred is in x1y1x2y2 order
			bbox_pred_x1 = (float *)ea_tensor_data(mtcnn->pnet_bbox_pred_tensor[i]);
			bbox_pred_y1 = (float *)ea_tensor_data(mtcnn->pnet_bbox_pred_tensor[i]) + output_h * output_pitch;
			bbox_pred_x2 = (float *)ea_tensor_data(mtcnn->pnet_bbox_pred_tensor[i]) + output_h * output_pitch * 2;
			bbox_pred_y2 = (float *)ea_tensor_data(mtcnn->pnet_bbox_pred_tensor[i]) + output_h * output_pitch * 3;

			count[i] = 0;
			anchor_x1y1x2y2score[i] = (float *)malloc(output_h * output_w * sizeof(float) * 5);
			RVAL_ASSERT(anchor_x1y1x2y2score[i] != NULL);
			bbox_pred_x1y1x2y2[i] = (float *)malloc(output_h * output_w * sizeof(float) * 4);
			RVAL_ASSERT(bbox_pred_x1y1x2y2[i] != NULL);

			for (h = 0; h < output_h; h++) {
				for (w = 0; w < output_w; w++) {
					score = cls_prob[h * output_pitch + w];
					if (score > mtcnn->pnet_score_threshold) {
						anchor_x1y1x2y2score[i][count[i] * 5 + 4] = score;
						// the H,W is transposed inside cavalry binary model, transpose it back here
						anchor_x1y1x2y2score[i][count[i] * 5 + 0] = round((STRIDE * h + 1) / scale_w);
						anchor_x1y1x2y2score[i][count[i] * 5 + 1] = round((STRIDE * w + 1) / scale_h);
						anchor_x1y1x2y2score[i][count[i] * 5 + 2] = round((STRIDE * h + 1 + CELL_SIZE) / scale_w) + 1;
						anchor_x1y1x2y2score[i][count[i] * 5 + 3] = round((STRIDE * w + 1 + CELL_SIZE) / scale_h) + 1;
						bbox_pred_x1y1x2y2[i][count[i] * 4 + 0] = bbox_pred_x1[h * output_pitch + w];
						bbox_pred_x1y1x2y2[i][count[i] * 4 + 1] = bbox_pred_y1[h * output_pitch + w];
						bbox_pred_x1y1x2y2[i][count[i] * 4 + 2] = bbox_pred_x2[h * output_pitch + w];
						bbox_pred_x1y1x2y2[i][count[i] * 4 + 3] = bbox_pred_y2[h * output_pitch + w];
						EA_LOG_DEBUG("pnet: [score]%f; [anchor]%f, %f, %f, %f; [pred]%f, %f, %f, %f\n",
								anchor_x1y1x2y2score[i][count[i] * 5 + 4],
								anchor_x1y1x2y2score[i][count[i] * 5 + 0],
								anchor_x1y1x2y2score[i][count[i] * 5 + 1],
								anchor_x1y1x2y2score[i][count[i] * 5 + 2],
								anchor_x1y1x2y2score[i][count[i] * 5 + 3],
								bbox_pred_x1y1x2y2[i][count[i] * 4 + 0],
								bbox_pred_x1y1x2y2[i][count[i] * 4 + 1],
								bbox_pred_x1y1x2y2[i][count[i] * 4 + 2],
								bbox_pred_x1y1x2y2[i][count[i] * 4 + 3]);
						count[i]++;
					}
				}
			}

			EA_LOG_DEBUG("pnet W=%d,H=%d out %d\n", output_w, output_h, count[i]);
		}

		RVAL_BREAK();

		for (i = 0; i < mtcnn->pnet_valid_count; i++) {
			if (count[i] > 0) {
				nms_anchor_x1y1x2y2score[i] = (float *)malloc(count[i] * sizeof(float) * 5);
				RVAL_ASSERT(nms_anchor_x1y1x2y2score[i] != NULL);
				nms_bbox_pred_x1y1x2y2[i] = (float *)malloc(count[i] * sizeof(float) * 4);
				RVAL_ASSERT(nms_bbox_pred_x1y1x2y2[i] != NULL);
				RVAL_OK(ea_nms(anchor_x1y1x2y2score[i], bbox_pred_x1y1x2y2[i], sizeof(float) * 4,
					count[i], mtcnn->pnet_nms_threshold, 0/*use_iou_min*/, mtcnn->pnet_max_nms_out,
					nms_anchor_x1y1x2y2score[i], nms_bbox_pred_x1y1x2y2[i], &nms_count[i]));
			} else {
				nms_anchor_x1y1x2y2score[i] = NULL;
				nms_bbox_pred_x1y1x2y2[i] = NULL;
				nms_count[i] = 0;
			}
		}

		RVAL_BREAK();

		all_count = 0;
		for(i = 0; i < mtcnn->pnet_valid_count; i++) {
			all_count += nms_count[i];
		}

		if (all_count > 0) {
			all_anchor_x1y1x2y2score = (float *)malloc(all_count * sizeof(float) * 5);
			RVAL_ASSERT(all_anchor_x1y1x2y2score != NULL);
			all_bbox_pred_x1y1x2y2 = (float *)malloc(all_count * sizeof(float) * 4);
			RVAL_ASSERT(all_bbox_pred_x1y1x2y2 != NULL);
		} else {
			mtcnn->pnet_bbox_x1y1x2y2score = NULL;
			mtcnn->pnet_bbox_count = 0;
			break;
		}

		index = 0;
		for (i = 0; i < mtcnn->pnet_valid_count; i++) {
			if (nms_anchor_x1y1x2y2score[i] && nms_bbox_pred_x1y1x2y2[i]) {
				memcpy(&all_anchor_x1y1x2y2score[index * 5], nms_anchor_x1y1x2y2score[i], nms_count[i] * sizeof(float) * 5);
				memcpy(&all_bbox_pred_x1y1x2y2[index * 4], nms_bbox_pred_x1y1x2y2[i], nms_count[i] * sizeof(float) * 4);
				index += nms_count[i];
			}
		}

		nms_all_anchor_x1y1x2y2score = (float *)malloc(all_count * sizeof(float) * 5);
		RVAL_ASSERT(nms_all_anchor_x1y1x2y2score != NULL);
		nms_all_bbox_pred_x1y1x2y2 = (float *)malloc(all_count * sizeof(float) * 4);
		RVAL_ASSERT(nms_all_bbox_pred_x1y1x2y2 != NULL);
		RVAL_OK(ea_nms(all_anchor_x1y1x2y2score, all_bbox_pred_x1y1x2y2, sizeof(float) * 4,
				all_count, mtcnn->all_pnet_nms_threshold, 0/*use_iou_min*/, mtcnn->pnet_max_nms_out,
				nms_all_anchor_x1y1x2y2score, nms_all_bbox_pred_x1y1x2y2, &nms_all_count));

		nms_all_count = EA_MIN(nms_all_count, mtcnn->pnet_max_nms_out);
		if (nms_all_count > 0) {
			mtcnn->pnet_bbox_x1y1x2y2score = (float *)malloc(nms_all_count * sizeof(float) * 5);
			RVAL_ASSERT(mtcnn->pnet_bbox_x1y1x2y2score != NULL);
			mtcnn->pnet_bbox_count = nms_all_count;
		} else {
			mtcnn->pnet_bbox_x1y1x2y2score = NULL;
			mtcnn->pnet_bbox_count = 0;
			break;
		}

		for (i = 0; i < nms_all_count; i++) {
			bbox_w = nms_all_anchor_x1y1x2y2score[i * 5 + 2] - nms_all_anchor_x1y1x2y2score[i * 5 + 0];
			bbox_h = nms_all_anchor_x1y1x2y2score[i * 5 + 3] - nms_all_anchor_x1y1x2y2score[i * 5 + 1];
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 0] = nms_all_anchor_x1y1x2y2score[i * 5 + 0] + nms_all_bbox_pred_x1y1x2y2[i * 4 + 0] * bbox_w;
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 1] = nms_all_anchor_x1y1x2y2score[i * 5 + 1] + nms_all_bbox_pred_x1y1x2y2[i * 4 + 1] * bbox_h;
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 2] = nms_all_anchor_x1y1x2y2score[i * 5 + 2] + nms_all_bbox_pred_x1y1x2y2[i * 4 + 2] * bbox_w;
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 3] = nms_all_anchor_x1y1x2y2score[i * 5 + 3] + nms_all_bbox_pred_x1y1x2y2[i * 4 + 3] * bbox_h;
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 4] = nms_all_anchor_x1y1x2y2score[i * 5 + 4];
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 0] = EA_MAX(0, mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 0]);
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 1] = EA_MAX(0, mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 1]);
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 2] = EA_MAX(mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 2], mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 0] + 1);
			mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 3] = EA_MAX(mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 3], mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 1] + 1);
		}
	} while (0);

	for (i = 0; i < mtcnn->pnet_valid_count; i++) {
		if (anchor_x1y1x2y2score[i]) {
			free(anchor_x1y1x2y2score[i]);
		}

		if (bbox_pred_x1y1x2y2[i]) {
			free(bbox_pred_x1y1x2y2[i]);
		}

		if (nms_anchor_x1y1x2y2score[i]) {
			free(nms_anchor_x1y1x2y2score[i]);
		}

		if (nms_bbox_pred_x1y1x2y2[i]) {
			free(nms_bbox_pred_x1y1x2y2[i]);
		}
	}

	if (all_anchor_x1y1x2y2score) {
		free(all_anchor_x1y1x2y2score);
	}

	if (all_bbox_pred_x1y1x2y2) {
		free(all_bbox_pred_x1y1x2y2);
	}

	if (nms_all_anchor_x1y1x2y2score) {
		free(nms_all_anchor_x1y1x2y2score);
	}

	if (nms_all_bbox_pred_x1y1x2y2) {
		free(nms_all_bbox_pred_x1y1x2y2);
	}

	return rval;
}

static void choose_net_input_from_pyramid(mtcnn_t *mtcnn, ea_tensor_t *input_tensor, float *x1y1x2y2, ea_tensor_t **chosen_src, ea_roi_t *roi)
{
	size_t prefer_w;
	size_t prefer_h;
	int i;
	int chosen = -1;

	prefer_w = (float)ea_tensor_shape(mtcnn->img_tensor)[3] * (float)ea_tensor_shape(input_tensor)[3] / (x1y1x2y2[2] - x1y1x2y2[0]);
	prefer_h = (float)ea_tensor_shape(mtcnn->img_tensor)[2] * (float)ea_tensor_shape(input_tensor)[2] / (x1y1x2y2[3] - x1y1x2y2[1]);
	for (i = 0; i < mtcnn->pnet_valid_count; i++) {
		if (prefer_w <= ea_tensor_shape(mtcnn->pnet_input_tensor[i])[3]
			&& prefer_h <= ea_tensor_shape(mtcnn->pnet_input_tensor[i])[2]) {
			chosen = i;
		} else {
			break;
		}
	}

	if (chosen >= 0) {
		*chosen_src = mtcnn->pnet_input_tensor[chosen];
	} else {
#if USE_IMG_TENSOR_IN_PYRAMID_RESIZE
		*chosen_src = mtcnn->img_tensor;
#else
		*chosen_src = mtcnn->pnet_input_tensor[0];
#endif
	}

	roi->x = round(x1y1x2y2[0] * ea_tensor_shape(*chosen_src)[3] / ea_tensor_shape(mtcnn->img_tensor)[3]);
	roi->y = round(x1y1x2y2[1] * ea_tensor_shape(*chosen_src)[2] / ea_tensor_shape(mtcnn->img_tensor)[2]);
	roi->w = round((x1y1x2y2[2] - x1y1x2y2[0]) * ea_tensor_shape(*chosen_src)[3] / ea_tensor_shape(mtcnn->img_tensor)[3]);
	roi->h = round((x1y1x2y2[3] - x1y1x2y2[1]) * ea_tensor_shape(*chosen_src)[2] / ea_tensor_shape(mtcnn->img_tensor)[2]);
	roi->x = EA_MIN(EA_MAX(0, roi->x), ea_tensor_shape(*chosen_src)[3] - 1);
	roi->y = EA_MIN(EA_MAX(0, roi->y), ea_tensor_shape(*chosen_src)[2] - 1);
	roi->w = EA_MIN((size_t)(roi->w), ea_tensor_shape(*chosen_src)[3] - roi->x);
	roi->h = EA_MIN((size_t)(roi->h), ea_tensor_shape(*chosen_src)[2] - roi->y);
}

static int rnet_preprocess(mtcnn_t *mtcnn)
{
	int rval = 0;
	ea_tensor_t **resize_src = NULL;
	ea_tensor_t *resize_dst = NULL;
	ea_roi_t *roi_group = NULL;
	float *face_x1y1x2y2 = NULL;
	float face_w, face_h, max_side;
	int i;

	do {
		EA_LOG_DEBUG("rnet input %d\n", mtcnn->pnet_bbox_count);
		if (mtcnn->pnet_bbox_count == 0) {
			break;
		}

		resize_src = (ea_tensor_t **)malloc(sizeof(ea_tensor_t *) * mtcnn->pnet_bbox_count);
		RVAL_ASSERT(resize_src != NULL);
		memset(resize_src, 0, sizeof(ea_tensor_t *) * mtcnn->pnet_bbox_count);
		roi_group = (ea_roi_t *)malloc(sizeof(ea_roi_t) * mtcnn->pnet_bbox_count);
		memset(roi_group, 0, sizeof(ea_roi_t) * mtcnn->pnet_bbox_count);

		mtcnn->rnet_input_bbox_x1y1x2y2 = (float *)malloc(mtcnn->pnet_bbox_count * sizeof(float) * 4);
		RVAL_ASSERT(mtcnn->rnet_input_bbox_x1y1x2y2 != NULL);

		for (i = 0; i < mtcnn->pnet_bbox_count; i++) {
			face_w = mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 2] - mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 0];
			face_h = mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 3] - mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 1];
			max_side = EA_MAX(face_w, face_h);
			face_x1y1x2y2 = &mtcnn->rnet_input_bbox_x1y1x2y2[i * 4 + 0];
			face_x1y1x2y2[0] = mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 0] + (face_w - max_side) * 0.5;
			face_x1y1x2y2[1] = mtcnn->pnet_bbox_x1y1x2y2score[i * 5 + 1] + (face_h - max_side) * 0.5;
			face_x1y1x2y2[2] = face_x1y1x2y2[0] + max_side;
			face_x1y1x2y2[3] = face_x1y1x2y2[1] + max_side;
			face_x1y1x2y2[0] = EA_MIN(EA_MAX(0, face_x1y1x2y2[0]), ea_tensor_shape(mtcnn->img_tensor)[3] - 1);
			face_x1y1x2y2[1] = EA_MIN(EA_MAX(0, face_x1y1x2y2[1]), ea_tensor_shape(mtcnn->img_tensor)[2] - 1);
			face_x1y1x2y2[2] = EA_MAX(0, face_x1y1x2y2[2]);
			face_x1y1x2y2[3] = EA_MAX(0, face_x1y1x2y2[3]);
			face_x1y1x2y2[2] = EA_MIN(face_x1y1x2y2[2], ea_tensor_shape(mtcnn->img_tensor)[3]);
			face_x1y1x2y2[3] = EA_MIN(face_x1y1x2y2[3], ea_tensor_shape(mtcnn->img_tensor)[2]);
			choose_net_input_from_pyramid(mtcnn, mtcnn->rnet_input_tensor,
				face_x1y1x2y2, &resize_src[i], &roi_group[i]);
		}

		resize_dst = ea_tensor_new_from_other(mtcnn->rnet_input_tensor, mtcnn->pnet_bbox_count);
		RVAL_ASSERT(resize_dst != NULL);
		RVAL_OK(ea_crop_resize(resize_src, mtcnn->pnet_bbox_count, &resize_dst, 1, roi_group, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
	} while (0);

	if (mtcnn->pnet_bbox_x1y1x2y2score) {
		free(mtcnn->pnet_bbox_x1y1x2y2score);
		mtcnn->pnet_bbox_x1y1x2y2score = NULL;
	}

	if (resize_src) {
		free(resize_src);
	}

	if (resize_dst) {
		ea_tensor_free(resize_dst);
	}

	if (roi_group) {
		free(roi_group);
	}

	return rval;
}

static int rnet_forward(mtcnn_t *mtcnn)
{
	int rval = 0;

	do {
		if (mtcnn->pnet_bbox_count > 0) {
			RVAL_OK(ea_net_forward(mtcnn->rnet, mtcnn->pnet_bbox_count/*batch*/));
		}
	} while (0);

	return rval;
}

static int rnet_post_process(mtcnn_t *mtcnn)
{
	int rval = 0;
	float *cls_prob = NULL;
	float *bbox_pred = NULL;
	float *anchor_x1y1x2y2score = NULL;
	float *bbox_pred_x1y1x2y2 = NULL;
	int count = 0;
	float score;
	float *nms_anchor_x1y1x2y2score = NULL;
	float *nms_bbox_pred_x1y1x2y2 = NULL;
	int nms_count = 0;
	float bbox_w;
	float bbox_h;
	int i;

	do {
		if (mtcnn->pnet_bbox_count == 0) {
			mtcnn->rnet_bbox_x1y1x2y2score = NULL;
			mtcnn->rnet_bbox_count = 0;
			break;
		}

		anchor_x1y1x2y2score = (float *)malloc(mtcnn->pnet_bbox_count * sizeof(float) * 5);
		RVAL_ASSERT(anchor_x1y1x2y2score != NULL);
		bbox_pred_x1y1x2y2 = (float *)malloc(mtcnn->pnet_bbox_count * sizeof(float) * 4);
		RVAL_ASSERT(bbox_pred_x1y1x2y2 != NULL);
		RVAL_OK(ea_tensor_sync_cache(mtcnn->rnet_cls_prob_tensor, EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(mtcnn->rnet_bbox_pred_tensor, EA_VP, EA_CPU));
		for (i = 0; i < mtcnn->pnet_bbox_count; i++) {
			cls_prob = (float *)((uint8_t *)ea_tensor_data(mtcnn->rnet_cls_prob_tensor) +
				i * ea_tensor_size(mtcnn->rnet_cls_prob_tensor) / ea_tensor_shape(mtcnn->rnet_cls_prob_tensor)[0]);
			bbox_pred = (float *)((uint8_t *)ea_tensor_data(mtcnn->rnet_bbox_pred_tensor) +
				i * ea_tensor_size(mtcnn->rnet_bbox_pred_tensor) / ea_tensor_shape(mtcnn->rnet_bbox_pred_tensor)[0]);
			score = cls_prob[1];
			if (score > mtcnn->rnet_score_threshold) {
				anchor_x1y1x2y2score[count * 5 + 0] = mtcnn->rnet_input_bbox_x1y1x2y2[i * 4 + 0];
				anchor_x1y1x2y2score[count * 5 + 1] = mtcnn->rnet_input_bbox_x1y1x2y2[i * 4 + 1];
				anchor_x1y1x2y2score[count * 5 + 2] = mtcnn->rnet_input_bbox_x1y1x2y2[i * 4 + 2];
				anchor_x1y1x2y2score[count * 5 + 3] = mtcnn->rnet_input_bbox_x1y1x2y2[i * 4 + 3];
				anchor_x1y1x2y2score[count * 5 + 4] = score;
				bbox_pred_x1y1x2y2[count * 4 + 0] = bbox_pred[0];
				bbox_pred_x1y1x2y2[count * 4 + 1] = bbox_pred[1];
				bbox_pred_x1y1x2y2[count * 4 + 2] = bbox_pred[2];
				bbox_pred_x1y1x2y2[count * 4 + 3] = bbox_pred[3];
				EA_LOG_DEBUG("rnet: [score]%f; [anchor]%f, %f, %f, %f; [pred]%f, %f, %f, %f\n",
					anchor_x1y1x2y2score[count * 5 + 4],
					anchor_x1y1x2y2score[count * 5 + 0],
					anchor_x1y1x2y2score[count * 5 + 1],
					anchor_x1y1x2y2score[count * 5 + 2],
					anchor_x1y1x2y2score[count * 5 + 3],
					bbox_pred_x1y1x2y2[count * 4 + 0],
					bbox_pred_x1y1x2y2[count * 4 + 1],
					bbox_pred_x1y1x2y2[count * 4 + 2],
					bbox_pred_x1y1x2y2[count * 4 + 3]);
				count++;
			}
		}

		if (count == 0) {
			mtcnn->rnet_bbox_x1y1x2y2score = NULL;
			mtcnn->rnet_bbox_count = 0;
			break;
		}

		nms_anchor_x1y1x2y2score = (float *)malloc(count * sizeof(float) * 5);
		RVAL_ASSERT(nms_anchor_x1y1x2y2score != NULL);
		nms_bbox_pred_x1y1x2y2 = (float *)malloc(count * sizeof(float) * 4);
		RVAL_ASSERT(nms_bbox_pred_x1y1x2y2 != NULL);
		RVAL_OK(ea_nms(anchor_x1y1x2y2score, bbox_pred_x1y1x2y2, sizeof(float) * 4,
			count, mtcnn->rnet_nms_threshold, 0/*use_iou_min*/, mtcnn->rnet_max_nms_out,
			nms_anchor_x1y1x2y2score, nms_bbox_pred_x1y1x2y2, &nms_count));

		nms_count = EA_MIN(nms_count, mtcnn->rnet_max_nms_out);
		if (nms_count > 0) {
			mtcnn->rnet_bbox_x1y1x2y2score = (float *)malloc(nms_count * sizeof(float) * 5);
			RVAL_ASSERT(mtcnn->rnet_bbox_x1y1x2y2score != NULL);
			mtcnn->rnet_bbox_count = nms_count;
		} else {
			mtcnn->rnet_bbox_x1y1x2y2score = NULL;
			mtcnn->rnet_bbox_count = 0;
			break;
		}

		for (i = 0; i < nms_count; i++) {
			bbox_w = nms_anchor_x1y1x2y2score[i * 5 + 2] - nms_anchor_x1y1x2y2score[i * 5 + 0];
			bbox_h = nms_anchor_x1y1x2y2score[i * 5 + 3] - nms_anchor_x1y1x2y2score[i * 5 + 1];
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 0] = nms_anchor_x1y1x2y2score[i * 5 + 0] + nms_bbox_pred_x1y1x2y2[i * 4 + 0] * bbox_w;
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 1] = nms_anchor_x1y1x2y2score[i * 5 + 1] + nms_bbox_pred_x1y1x2y2[i * 4 + 1] * bbox_h;
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 2] = nms_anchor_x1y1x2y2score[i * 5 + 2] + nms_bbox_pred_x1y1x2y2[i * 4 + 2] * bbox_w;
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 3] = nms_anchor_x1y1x2y2score[i * 5 + 3] + nms_bbox_pred_x1y1x2y2[i * 4 + 3] * bbox_h;
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 4] = nms_anchor_x1y1x2y2score[i * 5 + 4];
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 0] = EA_MAX(0, mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 0]);
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 1] = EA_MAX(0, mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 1]);
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 2] = EA_MAX(mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 2], mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 0] + 1);
			mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 3] = EA_MAX(mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 3], mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 1] + 1);
		}
	} while (0);

	if (mtcnn->rnet_input_bbox_x1y1x2y2) {
		free(mtcnn->rnet_input_bbox_x1y1x2y2);
		mtcnn->rnet_input_bbox_x1y1x2y2 = NULL;
	}

	if (anchor_x1y1x2y2score) {
		free(anchor_x1y1x2y2score);
	}

	if (bbox_pred_x1y1x2y2) {
		free(bbox_pred_x1y1x2y2);
	}

	if (nms_anchor_x1y1x2y2score) {
		free(nms_anchor_x1y1x2y2score);
	}

	if (nms_bbox_pred_x1y1x2y2) {
		free(nms_bbox_pred_x1y1x2y2);
	}

	return rval;
}

static int onet_preprocess(mtcnn_t *mtcnn)
{
	int rval = 0;
	ea_tensor_t **resize_src = NULL;
	ea_tensor_t *resize_dst = NULL;
	ea_roi_t *roi_group = NULL;
	float *face_x1y1x2y2 = NULL;
	float face_w, face_h, max_side;
	int i;

	do {
		EA_LOG_DEBUG("onet input %d\n", mtcnn->rnet_bbox_count);
		if (mtcnn->rnet_bbox_count == 0) {
			break;
		}

		resize_src = (ea_tensor_t **)malloc(sizeof(ea_tensor_t *) * mtcnn->rnet_bbox_count);
		RVAL_ASSERT(resize_src != NULL);
		memset(resize_src, 0, sizeof(ea_tensor_t *) * mtcnn->rnet_bbox_count);
		roi_group = (ea_roi_t *)malloc(sizeof(ea_roi_t) * mtcnn->rnet_bbox_count);
		memset(roi_group, 0, sizeof(ea_roi_t) * mtcnn->rnet_bbox_count);

		mtcnn->onet_input_bbox_x1y1x2y2 = (float *)malloc(mtcnn->rnet_bbox_count * sizeof(float) * 4);
		RVAL_ASSERT(mtcnn->onet_input_bbox_x1y1x2y2 != NULL);

		for (i = 0; i < mtcnn->rnet_bbox_count; i++) {
			face_w = mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 2] - mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 0];
			face_h = mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 3] - mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 1];
			max_side = EA_MAX(face_w, face_h);
			face_x1y1x2y2 = &mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 0];
			face_x1y1x2y2[0] = mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 0] + (face_w - max_side) * 0.5;
			face_x1y1x2y2[1] = mtcnn->rnet_bbox_x1y1x2y2score[i * 5 + 1] + (face_h - max_side) * 0.5;
			face_x1y1x2y2[2] = face_x1y1x2y2[0] + max_side;
			face_x1y1x2y2[3] = face_x1y1x2y2[1] + max_side;
			face_x1y1x2y2[0] = EA_MIN(EA_MAX(0, face_x1y1x2y2[0]), ea_tensor_shape(mtcnn->img_tensor)[3] - 1);
			face_x1y1x2y2[1] = EA_MIN(EA_MAX(0, face_x1y1x2y2[1]), ea_tensor_shape(mtcnn->img_tensor)[2] - 1);
			face_x1y1x2y2[2] = EA_MAX(0, face_x1y1x2y2[2]);
			face_x1y1x2y2[3] = EA_MAX(0, face_x1y1x2y2[3]);
			face_x1y1x2y2[2] = EA_MIN(face_x1y1x2y2[2], ea_tensor_shape(mtcnn->img_tensor)[3]);
			face_x1y1x2y2[3] = EA_MIN(face_x1y1x2y2[3], ea_tensor_shape(mtcnn->img_tensor)[2]);
			choose_net_input_from_pyramid(mtcnn, mtcnn->onet_input_tensor,
				face_x1y1x2y2, &resize_src[i], &roi_group[i]);
		}

		resize_dst = ea_tensor_new_from_other(mtcnn->onet_input_tensor, mtcnn->rnet_bbox_count);
		RVAL_ASSERT(resize_dst != NULL);
		RVAL_OK(ea_crop_resize(resize_src, mtcnn->rnet_bbox_count, &resize_dst, 1, roi_group, EA_TENSOR_COLOR_MODE_RGB, EA_VP));
	} while (0);

	if (mtcnn->rnet_bbox_x1y1x2y2score) {
		free(mtcnn->rnet_bbox_x1y1x2y2score);
		mtcnn->rnet_bbox_x1y1x2y2score = NULL;
	}

	if (resize_src) {
		free(resize_src);
	}

	if (resize_dst) {
		ea_tensor_free(resize_dst);
	}

	if (roi_group) {
		free(roi_group);
	}

	return rval;
}

static int onet_forward(mtcnn_t *mtcnn)
{
	int rval = 0;

	do {
		if (mtcnn->rnet_bbox_count > 0) {
			RVAL_OK(ea_net_forward(mtcnn->onet, mtcnn->rnet_bbox_count/*batch*/));
		}
	} while (0);

	return rval;
}

static int onet_post_process(mtcnn_t *mtcnn)
{
	int rval = 0;
	float *cls_prob = NULL;
	float *bbox_pred = NULL;
	float *landmark_pred = NULL;
	float *bbox_x1y1x2y2score = NULL;
	float *landmarks = NULL;
	int count = 0;
	float score;
	float bbox_w;
	float bbox_h;
	int i;

	do {
		if (mtcnn->rnet_bbox_count == 0) {
			mtcnn->onet_bbox_x1y1x2y2score = NULL;
			mtcnn->onet_landmarks = NULL;
			mtcnn->onet_bbox_count = 0;
			break;
		}

		bbox_x1y1x2y2score = (float *)malloc(mtcnn->rnet_bbox_count * sizeof(float) * 5);
		RVAL_ASSERT(bbox_x1y1x2y2score != NULL);
		landmarks = (float *)malloc(mtcnn->rnet_bbox_count * sizeof(float) * 10);
		RVAL_ASSERT(landmarks != NULL);
		RVAL_OK(ea_tensor_sync_cache(mtcnn->onet_cls_prob_tensor, EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(mtcnn->onet_bbox_pred_tensor, EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(mtcnn->onet_landmark_pred_tensor, EA_VP, EA_CPU));
		for (i = 0; i < mtcnn->rnet_bbox_count; i++) {
			cls_prob = (float *)((uint8_t *)ea_tensor_data(mtcnn->onet_cls_prob_tensor) +
				i * ea_tensor_size(mtcnn->onet_cls_prob_tensor) / ea_tensor_shape(mtcnn->onet_cls_prob_tensor)[0]);
			bbox_pred = (float *)((uint8_t *)ea_tensor_data(mtcnn->onet_bbox_pred_tensor) +
				i * ea_tensor_size(mtcnn->onet_bbox_pred_tensor) / ea_tensor_shape(mtcnn->onet_bbox_pred_tensor)[0]);
			landmark_pred = (float *)((uint8_t *)ea_tensor_data(mtcnn->onet_landmark_pred_tensor) +
				i * ea_tensor_size(mtcnn->onet_landmark_pred_tensor) / ea_tensor_shape(mtcnn->onet_landmark_pred_tensor)[0]);
			score = cls_prob[1];
			if (score > mtcnn->onet_score_threshold) {
				bbox_w = mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 2] - mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 0];
				bbox_h = mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 3] - mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 1];
				bbox_x1y1x2y2score[count * 5 + 0] = mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 0] + bbox_pred[0] * bbox_w;
				bbox_x1y1x2y2score[count * 5 + 1] = mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 1] + bbox_pred[1] * bbox_h;
				bbox_x1y1x2y2score[count * 5 + 2] = mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 2] + bbox_pred[2] * bbox_w;
				bbox_x1y1x2y2score[count * 5 + 3] = mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 3] + bbox_pred[3] * bbox_h;
				bbox_x1y1x2y2score[count * 5 + 4] = score;
				// landmark_pred is in x1x2x3x4x5y1y2y3y4y5 order, put them to x1y1x2y2... order
				landmarks[count * 10 + 0] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 0] + landmark_pred[0] * bbox_w), ea_tensor_shape(mtcnn->img_tensor)[3] - 1);
				landmarks[count * 10 + 1] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 1] + landmark_pred[5] * bbox_h), ea_tensor_shape(mtcnn->img_tensor)[2] - 1);
				landmarks[count * 10 + 2] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 0] + landmark_pred[1] * bbox_w), ea_tensor_shape(mtcnn->img_tensor)[3] - 1);
				landmarks[count * 10 + 3] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 1] + landmark_pred[6] * bbox_h), ea_tensor_shape(mtcnn->img_tensor)[2] - 1);
				landmarks[count * 10 + 4] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 0] + landmark_pred[2] * bbox_w), ea_tensor_shape(mtcnn->img_tensor)[3] - 1);
				landmarks[count * 10 + 5] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 1] + landmark_pred[7] * bbox_h), ea_tensor_shape(mtcnn->img_tensor)[2] - 1);
				landmarks[count * 10 + 6] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 0] + landmark_pred[3] * bbox_w), ea_tensor_shape(mtcnn->img_tensor)[3] - 1);
				landmarks[count * 10 + 7] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 1] + landmark_pred[8] * bbox_h), ea_tensor_shape(mtcnn->img_tensor)[2] - 1);
				landmarks[count * 10 + 8] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 0] + landmark_pred[4] * bbox_w), ea_tensor_shape(mtcnn->img_tensor)[3] - 1);
				landmarks[count * 10 + 9] = EA_MIN(EA_MAX(0, mtcnn->onet_input_bbox_x1y1x2y2[i * 4 + 1] + landmark_pred[9] * bbox_h), ea_tensor_shape(mtcnn->img_tensor)[2] - 1);

				bbox_x1y1x2y2score[count * 5 + 0] = EA_MIN(EA_MAX(0, bbox_x1y1x2y2score[count * 5 + 0]), ea_tensor_shape(mtcnn->img_tensor)[3] - 1);
				bbox_x1y1x2y2score[count * 5 + 1] = EA_MIN(EA_MAX(0, bbox_x1y1x2y2score[count * 5 + 1]), ea_tensor_shape(mtcnn->img_tensor)[2] - 1);
				bbox_x1y1x2y2score[count * 5 + 2] = EA_MAX(bbox_x1y1x2y2score[count * 5 + 2], bbox_x1y1x2y2score[count * 5 + 0] + 1);
				bbox_x1y1x2y2score[count * 5 + 3] = EA_MAX(bbox_x1y1x2y2score[count * 5 + 3], bbox_x1y1x2y2score[count * 5 + 1] + 1);
				bbox_x1y1x2y2score[count * 5 + 2] = EA_MIN(bbox_x1y1x2y2score[count * 5 + 2], ea_tensor_shape(mtcnn->img_tensor)[3]);
				bbox_x1y1x2y2score[count * 5 + 3] = EA_MIN(bbox_x1y1x2y2score[count * 5 + 3], ea_tensor_shape(mtcnn->img_tensor)[2]);
				EA_LOG_DEBUG("onet: [score]%f; [box]%f, %f, %f, %f; [landmark](%f, %f), (%f, %f), (%f, %f), (%f, %f), (%f, %f)\n",
					bbox_x1y1x2y2score[count * 5 + 4],
					bbox_x1y1x2y2score[count * 5 + 0],
					bbox_x1y1x2y2score[count * 5 + 1],
					bbox_x1y1x2y2score[count * 5 + 2],
					bbox_x1y1x2y2score[count * 5 + 3],
					landmarks[count * 10 + 0],
					landmarks[count * 10 + 1],
					landmarks[count * 10 + 2],
					landmarks[count * 10 + 3],
					landmarks[count * 10 + 4],
					landmarks[count * 10 + 5],
					landmarks[count * 10 + 6],
					landmarks[count * 10 + 7],
					landmarks[count * 10 + 8],
					landmarks[count * 10 + 9]);
				count++;
			}
		}

		if (count == 0) {
			mtcnn->onet_bbox_x1y1x2y2score = NULL;
			mtcnn->onet_landmarks = NULL;
			mtcnn->onet_bbox_count = 0;
			break;
		}

		mtcnn->onet_bbox_x1y1x2y2score = (float *)malloc(count * sizeof(float) * 5);
		RVAL_ASSERT(mtcnn->onet_bbox_x1y1x2y2score != NULL);
		mtcnn->onet_landmarks = (float *)malloc(count * sizeof(float) * 10);
		RVAL_ASSERT(mtcnn->onet_landmarks != NULL);
		RVAL_OK(ea_nms(bbox_x1y1x2y2score, landmarks, sizeof(float) * 10,
			count, mtcnn->onet_nms_threshold, 1/*use_iou_min*/, 0,
			mtcnn->onet_bbox_x1y1x2y2score, mtcnn->onet_landmarks, &mtcnn->onet_bbox_count));
	} while (0);

	if (mtcnn->onet_input_bbox_x1y1x2y2) {
		free(mtcnn->onet_input_bbox_x1y1x2y2);
		mtcnn->onet_input_bbox_x1y1x2y2 = NULL;
	}

	if (bbox_x1y1x2y2score) {
		free(bbox_x1y1x2y2score);
	}

	if (landmarks) {
		free(landmarks);
	}

	return rval;
}

int mtcnn_forward(mtcnn_t *mtcnn)
{
	int rval = 0;

	do {
		RVAL_ASSERT(mtcnn != NULL);

		if (mtcnn->onet_bbox_x1y1x2y2score) {
			free(mtcnn->onet_bbox_x1y1x2y2score);
			mtcnn->onet_bbox_x1y1x2y2score = NULL;
			mtcnn->onet_bbox_count = 0;
		}

		if (mtcnn->onet_landmarks) {
			free(mtcnn->onet_landmarks);
			mtcnn->onet_landmarks = NULL;
		}

		RVAL_OK(pnet_preprocess(mtcnn));
		RVAL_OK(pnet_forward(mtcnn));
		RVAL_OK(pnet_post_process(mtcnn));

		RVAL_OK(rnet_preprocess(mtcnn));
		RVAL_OK(rnet_forward(mtcnn));
		RVAL_OK(rnet_post_process(mtcnn));

		RVAL_OK(onet_preprocess(mtcnn));
		RVAL_OK(onet_forward(mtcnn));
		RVAL_OK(onet_post_process(mtcnn));
	} while (0);

	if (mtcnn->pnet_bbox_x1y1x2y2score) {
		free(mtcnn->pnet_bbox_x1y1x2y2score);
		mtcnn->pnet_bbox_x1y1x2y2score = NULL;
		mtcnn->pnet_bbox_count = 0;
	}

	if (mtcnn->rnet_input_bbox_x1y1x2y2) {
		free(mtcnn->rnet_input_bbox_x1y1x2y2);
		mtcnn->rnet_input_bbox_x1y1x2y2 = NULL;
	}

	if (mtcnn->rnet_bbox_x1y1x2y2score) {
		free(mtcnn->rnet_bbox_x1y1x2y2score);
		mtcnn->rnet_bbox_x1y1x2y2score = NULL;
		mtcnn->rnet_bbox_count = 0;
	}

	if (mtcnn->onet_input_bbox_x1y1x2y2) {
		free(mtcnn->onet_input_bbox_x1y1x2y2);
		mtcnn->onet_input_bbox_x1y1x2y2 = NULL;
	}

	return rval;
}

static void sort_detection_by_area(mtcnn_t *mtcnn)
{
	int i, k;
	float area1, area2;
	float x1y1x2y2score[5];
	float landmarks[10];

	for (i = 0; i < mtcnn->onet_bbox_count - 1; i++) {
		area1 = (mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 2] - mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 0]) *
			(mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 3] - mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 1]);
		for (k = i + 1; k < mtcnn->onet_bbox_count; k++) {
			area2 = (mtcnn->onet_bbox_x1y1x2y2score[k * 5 + 2] - mtcnn->onet_bbox_x1y1x2y2score[k * 5 + 0]) *
				(mtcnn->onet_bbox_x1y1x2y2score[k * 5 + 3] - mtcnn->onet_bbox_x1y1x2y2score[k * 5 + 1]);
			if (area1 < area2) {
				memcpy(x1y1x2y2score, &mtcnn->onet_bbox_x1y1x2y2score[i * 5], sizeof(float) * 5);
				memcpy(landmarks, &mtcnn->onet_landmarks[i * 10], sizeof(float) * 10);
				memcpy(&mtcnn->onet_bbox_x1y1x2y2score[i * 5], &mtcnn->onet_bbox_x1y1x2y2score[k * 5], sizeof(float) * 5);
				memcpy(&mtcnn->onet_landmarks[i * 10], &mtcnn->onet_landmarks[k * 10], sizeof(float) * 10);
				memcpy(&mtcnn->onet_bbox_x1y1x2y2score[k * 5], x1y1x2y2score, sizeof(float) * 5);
				memcpy(&mtcnn->onet_landmarks[k * 10], landmarks, sizeof(float) * 10);
				area1 = (mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 2] - mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 0]) *
					(mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 3] - mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 1]);
			}
		}
	}
}

int mtcnn_post_process(mtcnn_t *mtcnn, mtcnn_result_t *result)
{
	int rval = 0;
	size_t img_h, img_w;
	int i, k;

	do {
		sort_detection_by_area(mtcnn);
		img_h = ea_tensor_shape(mtcnn->img_tensor)[2];
		img_w = ea_tensor_shape(mtcnn->img_tensor)[3];
		result->valid_det_count = EA_MIN(mtcnn->onet_bbox_count, MTCNN_MAX_OUT_NUM);
		for (i = 0; i < result->valid_det_count; i++) {
			result->detections[i].x_start = mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 0] / img_w;
			result->detections[i].y_start = mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 1] / img_h;
			result->detections[i].x_end = mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 2] / img_w;
			result->detections[i].y_end = mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 3] / img_h;
			result->detections[i].score = mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 4];
			for (k = 0; k < 5; k++) {
				result->detections[i].landmarks[k][0] = mtcnn->onet_landmarks[i * 10 + k * 2] / img_w;
				result->detections[i].landmarks[k][1] = mtcnn->onet_landmarks[i * 10 + k * 2 + 1] / img_h;
			}

			EA_LOG_DEBUG("det: [score]%f; [box]%f, %f, %f, %f; [landmark](%f, %f), (%f, %f), (%f, %f), (%f, %f), (%f, %f)\n",
				mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 4],
				mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 0],
				mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 1],
				mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 2],
				mtcnn->onet_bbox_x1y1x2y2score[i * 5 + 3],
				mtcnn->onet_landmarks[i * 10 + 0],
				mtcnn->onet_landmarks[i * 10 + 1],
				mtcnn->onet_landmarks[i * 10 + 2],
				mtcnn->onet_landmarks[i * 10 + 3],
				mtcnn->onet_landmarks[i * 10 + 4],
				mtcnn->onet_landmarks[i * 10 + 5],
				mtcnn->onet_landmarks[i * 10 + 6],
				mtcnn->onet_landmarks[i * 10 + 7],
				mtcnn->onet_landmarks[i * 10 + 8],
				mtcnn->onet_landmarks[i * 10 + 9]);
		}
	} while (0);

	return rval;
}
