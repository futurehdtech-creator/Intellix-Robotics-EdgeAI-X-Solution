/*******************************************************************************
 * reid_yolov3.c
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
 *	2024/01/10  - [Sikun Liu] modified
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
#include <math.h>

#include <eazyai.h>
#include "core/ea_log.h"
#include "core/ea_net.h"
#include "core/ea_tensor.h"
#include "reid_yolov3.h"

#define YOLOV3_ANCHOR_NUM (18)
#define TINY_YOLOV3_ANCHOR_NUM (12)

#define REID_LOGACT(x) (1.0f / (1.0f + exp(-x)))

#define YOLOV3_MIN_WH					(2)
#define YOLOV3_MAX_WH					(4096)

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define NMS_THRESHOLD 0.3
#define LOG_LEVEL 2
#define FEATURE_MAP_16 "layer125-conv"
#define FEATURE_MAP_8 "layer115-conv"
#define CLASS_NUM 20
#define TINY_ENABLE 1
#define ANCHORS_START_OFFSET 3
#define INPUT_NAME "data"
#define FEATURE_MAP_NUM 2
#define FEATURE_MAP_16_RATIO 16	//feature map size = input size/ratio
#define FEATURE_MAP_8_RATIO 32	//feature map size = input size/ratio
#define PERSON_CLASS_ID 14

static float anchors_value[] = {26, 48, 67, 84, 72, 175, 189, 126, 137, 236, 265, 259};

int yolov3_person_init(yolov3_t *yolov3_ctx, const char *model_path, const float conf_threshold, int log_level)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(yolov3_ctx != NULL);
		RVAL_ASSERT(model_path != NULL);
		EA_LOG_SET_LOCAL(log_level);
		memset(yolov3_ctx, 0, sizeof(yolov3_t));

		yolov3_ctx->net = ea_net_new(NULL);
		RVAL_ASSERT(yolov3_ctx->net != NULL);
		if (log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(yolov3_ctx->net)->verbose_print = 1;
		}

		RVAL_OK(ea_net_config_input(yolov3_ctx->net, INPUT_NAME));
		RVAL_OK(ea_net_config_output(yolov3_ctx->net, FEATURE_MAP_16));
		RVAL_OK(ea_net_config_output(yolov3_ctx->net, FEATURE_MAP_8));
		RVAL_OK(ea_net_load(yolov3_ctx->net, EA_NET_LOAD_FILE, (void *)model_path, 1/*max_batch*/));
		RVAL_BREAK();
		yolov3_ctx->input_tensor = ea_net_input(yolov3_ctx->net, INPUT_NAME);
		yolov3_ctx->feature_map_16 = ea_net_output(yolov3_ctx->net, FEATURE_MAP_16);
		yolov3_ctx->feature_map_8 = ea_net_output(yolov3_ctx->net, FEATURE_MAP_8);
		RVAL_ASSERT(yolov3_ctx->input_tensor != NULL);
		RVAL_ASSERT(yolov3_ctx->feature_map_16 != NULL);
		RVAL_ASSERT(yolov3_ctx->feature_map_8 != NULL);

		yolov3_ctx->input_height = ea_tensor_shape(yolov3_ctx->input_tensor)[2];
		yolov3_ctx->input_width = ea_tensor_shape(yolov3_ctx->input_tensor)[3];
		yolov3_ctx->conf_threshold = conf_threshold;
	} while (0);

	if (rval < 0) {
		if (yolov3_ctx->net) {
			ea_net_free(yolov3_ctx->net);
			yolov3_ctx->net = NULL;
		}
	}

	return rval;
}

void yolov3_person_deinit(yolov3_t *yolov3_ctx)
{
	if (yolov3_ctx->net != NULL) {
		ea_net_free(yolov3_ctx->net);
		yolov3_ctx->net = NULL;
	}

	EA_LOG_NOTICE("yolov3_person_deinit\n");
}

ea_tensor_t *yolov3_input(yolov3_t *yolov3_ctx)
{
	return yolov3_ctx->input_tensor;
}

int yolov3_vp_forward(yolov3_t *yolov3_ctx)
{
	int rval = EA_SUCCESS;

	do {
		RVAL_OK(ea_net_forward(yolov3_ctx->net, 1/*batch*/));
	} while (0);

	return rval;
}

static void nms(boxes_result_t *box_result, float nms_threshold)
{
	uint32_t k = 0;
	uint32_t i = 0;

	box_result_t *boxes = NULL;
	int object_num = 0;
	int temp_box_num=0;
	float left, right, low, high, a1, a2, sa;
	box_result_t *ob1 = NULL, *ob2 = NULL;
	box_result_t tmp;

	do {
		object_num = box_result->box_num;
		boxes = box_result->boxes;
		if (object_num == 0) {
			break;
		}
		for (i = 0; i < object_num - 1; i++) {
			for (k = i+1; k < object_num; k++) {
				if (boxes[i].score < boxes[k].score) {
					tmp = boxes[i];
					boxes[i] = boxes[k];
					boxes[k] = tmp;
				}
			}
		}

		for (i = 0, ob1 = boxes; i < object_num; i++, ob1++) {
			if (!boxes[i].valid) {
				continue;
			}
			a1 = (ob1->x_max - ob1->x_min) * (ob1->y_max - ob1->y_min);

			for (k = 0, ob2 = boxes; k < object_num; k++, ob2++) {
				//if (k == i || !boxes[k].valid || ob2->label != ob1->label) {
				if (k == i || !boxes[k].valid) {
					continue;
				}
				// calculate common ROI sa
				left = ob1->x_min;
				low = ob1->y_min;
				right = ob1->x_max;
				high = ob1->y_max;

				if (ob2->x_min > left) {
					left = ob2->x_min;
				}
				if (ob2->x_max < right) {
					right = ob2->x_max;
				}
				if (ob2->y_min > low) {
					low = ob2->y_min;
				}
				if (ob2->y_max < high) {
					high = ob2->y_max;
				}

				if (left >= right || low >= high) {
					continue;
				}

				a2 = (ob2->x_max - ob2->x_min) * (ob2->y_max - ob2->y_min);
				sa = (right - left) * (high - low);

				if ((sa / (a2 + a1 - sa)) > nms_threshold) {
					boxes[k].valid = 0;
				}
			}
		}
	} while (0);
}

static void scale_bbox(box_result_t *bbox, int scale_w, int scale_h)
{
	bbox->x_min = round(bbox->x_min * scale_w);
	bbox->y_min = round(bbox->y_min * scale_h);
	bbox->x_max = round(bbox->x_max * scale_w);
	bbox->y_max = round(bbox->y_max * scale_h);

	return;
}

// When o is 0, 1, 2, 3, 4, it means X_min, Y_min, X_max, Y_max, Confidence
static inline int idx(uint32_t total_cls, int x, int y, int z, int h, int p, int o)
{
	return ((z * (total_cls + 5) + (o)) * h * p + y * p + x);
}

static void yolov3_layer(float *df, yolov3_t *yolov3_ctx, uint16_t layer_height,
	uint16_t layer_width, uint16_t layer_pitch,
	uint32_t anchors_offset, boxes_result_t *results, float *anchors)
{
	int z;
	int y;
	int x;
	uint32_t c;
	int C;
	float objectness, max;
	float rx, ry, rw, rh;
	int num = results->box_num;
	float threshold = yolov3_ctx->conf_threshold;
	uint32_t total_cls = CLASS_NUM;
	uint16_t img_height = yolov3_ctx->input_height;
	uint16_t img_width = yolov3_ctx->input_width;

	for (y = 0; y < layer_height; y++) {
		for (x = 0; x < layer_width; x++) {
			for (z = 0; z < 3; z++) {
				objectness = REID_LOGACT((float)df[idx(total_cls, x, y, z, layer_height, layer_pitch, 4)]);
				if (objectness < threshold) {
					continue;
				}

				if (num >= MAX_BOX_NUM) {
					EA_LOG_NOTICE("yolov3 detect too much boxes, will discard this box\n");
					continue;
				}

				max = -1e10;
				C = 0;
				for (c = 0; c < total_cls; c++) {
					if (df[idx(total_cls, x, y, z, layer_height, layer_pitch, 5 + c)] > max) {
						max = df[idx(total_cls, x, y, z, layer_height, layer_pitch, 5 + c)];
						C = c;
					}
				}
				max = REID_LOGACT(max);
				objectness *= max;
				if (objectness <= threshold) {
					continue;
				}
				//only keep person detection box
				if (C != PERSON_CLASS_ID) {
					continue;
				}
				/* get_yolo_box */
				rx = (x + REID_LOGACT(df[idx(total_cls, x, y, z, layer_height, layer_pitch, 0)])) / layer_width;
				ry = (y + REID_LOGACT(df[idx(total_cls, x, y, z, layer_height, layer_pitch, 1)])) / layer_height;
				rw = (exp(df[idx(total_cls, x, y, z, layer_height, layer_pitch, 2)]) * anchors[2 * (z + anchors_offset) + 0]);
				rh = (exp(df[idx(total_cls, x, y, z, layer_height, layer_pitch, 3)]) * anchors[2 * (z + anchors_offset) + 1]);
				if (rw <= YOLOV3_MIN_WH || rw >= YOLOV3_MAX_WH) {
					continue;
				}
				if (rh <= YOLOV3_MIN_WH || rh >= YOLOV3_MAX_WH) {
					continue;
				}
				rw = rw / img_width;
				rh = rh / img_height;
				rx -= rw / 2;
				ry -= rh / 2;
				//EA_LOG_DEBUG("get boxes %f rw:%f rh:%f rx:%f ry:%f\n",objectness ,rw, rh, rx, ry);
				rx = (rx < 0.0f) ? 0.0f : ((rx > img_width) ? img_width : rx);
				ry = (ry < 0.0f) ? 0.0f : ((ry > img_height) ? img_height : ry);

				results->boxes[num].x_min = rx;
				results->boxes[num].y_min = ry;
				results->boxes[num].x_max = (rx + rw) < 0.0f ? 0.0f : (((rx + rw) > 1.0f) ? 1.0f : (rx + rw));
				results->boxes[num].y_max = (ry + rh) < 0.0f ? 0.0f : (((ry + rh) > 1.0f) ? 1.0f : (ry + rh));
				results->boxes[num].score = objectness;
				results->boxes[num].valid = 1;
				//EA_LOG_DEBUG("get boxes %f x_min:%f y_min:%f x_max:%f y_max:%f\n",objectness ,results->boxes[num].x_min, results->boxes[num].y_min, results->boxes[num].x_max, results->boxes[num].y_max);
				num++;
			}
		}
	}

	results->box_num = num;
	return;
}

int yolov3_arm_post_process(yolov3_t *yolov3_ctx, boxes_result_t *results)
{
	int rval = EA_SUCCESS;
	int input_hight, input_width;
	int feature_map_height, feature_map_width;
	int feature_map_pitch;
	int anchors_start_offset;
	int i = 0;
	do {
		results->box_num = 0;	//clean boxes
		input_hight = yolov3_ctx->input_height;
		input_width = yolov3_ctx->input_width;

		RVAL_OK(ea_tensor_sync_cache(yolov3_ctx->feature_map_16, EA_VP, EA_CPU));
		RVAL_OK(ea_tensor_sync_cache(yolov3_ctx->feature_map_8, EA_VP, EA_CPU));
		// get all the objects from feature maps
		feature_map_height = input_hight / FEATURE_MAP_16_RATIO;
		feature_map_width = input_width / FEATURE_MAP_16_RATIO;
		feature_map_pitch = ea_tensor_pitch(yolov3_ctx->feature_map_16) / sizeof(float);
		anchors_start_offset = ANCHORS_START_OFFSET - 1 * 3;
		EA_LOG_DEBUG("height:%d, width:%d pitch:%d \n",feature_map_height, feature_map_width, feature_map_pitch);
		yolov3_layer((float *)ea_tensor_data(yolov3_ctx->feature_map_16), yolov3_ctx,
			feature_map_height,
			feature_map_width,
			feature_map_pitch,
			anchors_start_offset, results, anchors_value);

		feature_map_height = input_hight / FEATURE_MAP_8_RATIO;
		feature_map_width = input_width / FEATURE_MAP_8_RATIO;
		feature_map_pitch = ea_tensor_pitch(yolov3_ctx->feature_map_8) / sizeof(float);
		anchors_start_offset = ANCHORS_START_OFFSET - 0 * 3;
		EA_LOG_DEBUG("height:%d, width:%d pitch:%d \n",feature_map_height, feature_map_width, feature_map_pitch);
		yolov3_layer((float *)ea_tensor_data(yolov3_ctx->feature_map_8), yolov3_ctx,
			feature_map_height,
			feature_map_width,
			feature_map_pitch,
			anchors_start_offset, results, anchors_value);
		EA_LOG_DEBUG("get %d boxes before nms\n", results->box_num);
		nms(results, NMS_THRESHOLD);

	} while (0);

	return rval;
}

