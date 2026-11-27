/*******************************************************************************
 * nn_arm_result.h
 *
 * History:
 *  2023/06/26  - [Yang Cao] created
 *
 *
 * Copyright (c) 2023 Ambarella International LP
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

#ifndef _NN_ARM_RESULT_H_
#define _NN_ARM_RESULT_H_

#ifdef EA_MACH_SIMULATOR
#include "nn_arm_simulator_config.h"
#else
#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_PATH_STRLEN 256
#define MAX_LABEL_LEN 256
#define HIGH_RESOLUTION_BEGIN 800

#define SEGMENTATION_MAP_TRANSPARENCY 200
#define MAX_COLOR_NUM 256
#define USED_COLOR_NUM 256
#define MAX_STR_LEN 256
#define MAX_OUT_NUM 256
#define MAX_LABEL_NUM 256
#define MAX_OUTPUT_QUEUE_SIZE 10
#define MAX_LANDMARK_NUM 20
#define MAX_LANDMARK_ITEM_NUM 2

typedef struct bbox_result_s {
	float score;
	int id;
	char label[MAX_STR_LEN + 7];
	float x_start;
	float y_start;
	float x_end;
	float y_end;
} bbox_result_t;

typedef struct detection_result_s {
	bbox_result_t detections[MAX_OUT_NUM];
	int valid_det_count;
} detection_result_t;

typedef struct bbox_result_with_landmark_s {
	float score;
	float x_start;
	float y_start;
	float x_end;
	float y_end;
	float landmarks[MAX_LANDMARK_NUM][MAX_LANDMARK_ITEM_NUM];
	int landmark_num;
} bbox_result_with_landmark_t;

typedef struct detection_result_with_landmark_s {
	bbox_result_with_landmark_t detections[MAX_OUT_NUM];
	int valid_det_count;
} detection_result_with_landmark_t;

typedef struct segment_result_s {
	ea_tensor_t *output_tensor;
	char labels[MAX_LABEL_NUM][MAX_STR_LEN];
	int valid_label_map[MAX_LABEL_NUM];
} segment_result_t;

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RT_DETR
typedef struct detection_result_s rt_detr_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RT_DETR

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_CENTERNET
typedef struct detection_result_s centernet_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_CENTERNET

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_MOBILENETV2_NV12
typedef struct detection_result_s mobilenetv2_nv12_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_MOBILENETV2_NV12

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_OPENNET
typedef struct detection_result_s opennet_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_OPENNET

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_SSD
typedef struct detection_result_s ssd_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_SSD

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV3
typedef struct detection_result_s yolov3_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV3

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV5
typedef struct detection_result_s yolov5_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV5

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV6
typedef struct detection_result_s yolov6_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV6

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_DET
typedef struct detection_result_s yolov8_det_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_DET

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV10
typedef struct detection_result_s yolov10_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV10

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOX
typedef struct detection_result_s yolox_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOX

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RETINAFACE
typedef struct detection_result_with_landmark_s retina_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RETINAFACE

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEEPLABV3
typedef struct segment_result_s deeplabv3_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEEPLABV3

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEPTH_ANYTHING
typedef struct segment_result_s depth_anything_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEPTH_ANYTHING

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_BISENET
typedef struct bisenet_result_s {
	ea_tensor_t *output;
} bisenet_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_BISENET

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_U2NET
typedef struct u2net_result_s {
	ea_tensor_t *output;
} u2net_result_t;
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FGFD
typedef struct bbox_param_s {
	float x_min;
	float y_min;
	float x_max;
	float y_max;
} bbox_param_t;

typedef struct fgfd_net_result_s {
	bbox_param_t *bbox;
	float *score;
	int det_num;
} fgfd_net_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FGFD

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_LFFD
#define MAX_LFFD_OUTPUT 100
typedef struct lffd_position_s {
	float score;
	float area;
	float bbox_start_x;
	float bbox_start_y;
	float bbox_end_x;
	float bbox_end_y;
} lffd_position_t;

typedef struct lffd_net_result_s {
	lffd_position_t positions[MAX_LFFD_OUTPUT];
	int valid_position_count;
} lffd_net_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_LFFD

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FAIRMOT
#define FAIRMOT_MAX_OUT_NUM			100
#define FAIRMOT_MAX_REID_DIM		128

typedef struct fairmot_det_s {
	float score;
	int id;
	float x_start; // normalized value
	float y_start;
	float x_end;
	float y_end;
	float reid[FAIRMOT_MAX_REID_DIM];
} fairmot_det_t;

typedef struct fairmot_result_s {
	fairmot_det_t detections[FAIRMOT_MAX_OUT_NUM];
	int reid_dim;
	int valid_det_count;
} fairmot_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FAIRMOT

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_HFNET
#define HFNET_DESCRIPTOR_SIZE		256

typedef struct hfnet_det_s {
	int x;
	int y;
	float descriptor[HFNET_DESCRIPTOR_SIZE];
} hfnet_det_t;

typedef struct  hfnet_result_s {
	ea_tensor_t *output_tensor;
	hfnet_det_t *detections;
	int det_num;
} hfnet_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_HFNET

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_SEG
typedef struct yolov8_seg_result_s {
	detection_result_t detections;
	int *mask_cls_id;
} yolov8_seg_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_SEG

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOP
typedef struct yolop_result_s {
	bbox_result_t *bbox;
	int num_box;
	ea_tensor_t *road_seg_mask;
	ea_tensor_t *lane_seg_mask;
} yolop_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOP

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FASTSAM
typedef struct fastsam_result_s {
	bbox_result_t *bbox;
	int *mask_cls_id;
	int num;
} fastsam_result_t;
#endif // End of BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FASTSAM

#ifdef __cplusplus
}
#endif
#endif
