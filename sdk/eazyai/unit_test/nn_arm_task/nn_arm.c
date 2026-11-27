/*******************************************************************************
 * nn_arm.c
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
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

#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <eazyai.h>

#include "nn_arm.h"
#include "nn_arm_show_result.h"
#include "nn_arm_list.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define REGISTER_NN_ARM_TASK(name, init, deinit, \
	post_process, show_result) \
	{ \
		.nn_arm_name = (char*)(name), \
		.nn_arm_init = init, \
		.nn_arm_deinit = deinit, \
		.nn_arm_post_process = post_process, \
		.nn_arm_show_result = show_result \
	}

nn_arm_type_t nn_arm_task[] =
{
#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV6
	REGISTER_NN_ARM_TASK("yolov6", yolov6_arm_init, yolov6_arm_deinit, yolov6_arm_post_process, yolov6_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEEPLABV3
	REGISTER_NN_ARM_TASK("deeplabv3", deeplabv3_arm_init, deeplabv3_arm_deinit, deeplabv3_arm_post_process, draw_detection_img),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEPTH_ANYTHING
	REGISTER_NN_ARM_TASK("depth_anything", depth_anything_arm_init, depth_anything_arm_deinit, depth_anything_arm_post_process, depth_anything_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_CENTERNET
	REGISTER_NN_ARM_TASK("centernet", centernet_arm_init, centernet_arm_deinit, centernet_arm_post_process, centernet_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOX
	REGISTER_NN_ARM_TASK("yolox", yolox_arm_init, yolox_arm_deinit, yolox_arm_post_process, yolox_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RETINAFACE
	REGISTER_NN_ARM_TASK("retinaface", retinaface_arm_init, retinaface_arm_deinit, retinaface_arm_post_process, retinaface_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_LFFD
	REGISTER_NN_ARM_TASK("lffd", lffd_arm_init, lffd_arm_deinit, lffd_arm_post_process, lffd_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FGFD
	REGISTER_NN_ARM_TASK("fgfd", fgfd_arm_init, fgfd_arm_deinit, fgfd_arm_post_process, fgfd_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV3
	REGISTER_NN_ARM_TASK("yolov3", yolo_det_common_arm_init, yolo_det_common_arm_deinit, yolo_det_common_arm_post_process, yolo_det_common_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV5
	REGISTER_NN_ARM_TASK("yolov5", yolo_det_common_arm_init, yolo_det_common_arm_deinit, yolo_det_common_arm_post_process, yolo_det_common_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_SSD
	REGISTER_NN_ARM_TASK("ssd", ssd_arm_init, ssd_arm_deinit, ssd_arm_post_process, ssd_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_MOBILENETV2_NV12
	REGISTER_NN_ARM_TASK("mobilenetv2_nv12", mobilenetv2_nv12_arm_init, mobilenetv2_nv12_arm_deinit, mobilenetv2_nv12_arm_post_process, mobilenetv2_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_OPENNET
	REGISTER_NN_ARM_TASK("opennet", opennet_arm_init, opennet_arm_deinit, opennet_arm_post_process, opennet_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_HFNET
	REGISTER_NN_ARM_TASK("hfnet", hfnet_arm_init, hfnet_arm_deinit, hfnet_arm_post_process, hfnet_draw_show_detection),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_BISENET
	REGISTER_NN_ARM_TASK("bisenet", bisenet_arm_init, bisenet_arm_deinit, bisenet_arm_post_process, draw_detection_segmentation_map),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FAIRMOT
	REGISTER_NN_ARM_TASK("fairmot", fairmot_arm_init, fairmot_arm_deinit, fairmot_arm_post_process, fairmot_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_DET
	REGISTER_NN_ARM_TASK("yolov8_det", yolov8_det_arm_init, yolov8_det_arm_deinit, yolov8_det_arm_post_process, yolov8_det_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_SEG
	REGISTER_NN_ARM_TASK("yolov8_seg", yolov8_seg_arm_init, yolov8_seg_arm_deinit, yolov8_seg_arm_post_process, yolov8_seg_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV10
	REGISTER_NN_ARM_TASK("yolov10", yolov10_arm_init, yolov10_arm_deinit, yolov10_arm_post_process, yolov10_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLO11_DET
	REGISTER_NN_ARM_TASK("yolo11_det", yolo11_det_arm_init, yolo11_det_arm_deinit, yolo11_det_arm_post_process, yolo11_det_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLO11_SEG
	REGISTER_NN_ARM_TASK("yolo11_seg", yolo11_seg_arm_init, yolo11_seg_arm_deinit, yolo11_seg_arm_post_process, yolo11_seg_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_QRCODE
	REGISTER_NN_ARM_TASK("qrcode", qrcode_arm_init, qrcode_arm_deinit, qrcode_arm_post_process, qrcode_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOP
	REGISTER_NN_ARM_TASK("yolop", yolop_arm_init, yolop_arm_deinit, yolop_arm_post_process, yolop_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_U2NET
	REGISTER_NN_ARM_TASK("u2net", u2net_arm_init, u2net_arm_deinit, u2net_arm_post_process, u2net_draw_detection_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FASTSAM
	REGISTER_NN_ARM_TASK("fastsam", fastsam_arm_init, fastsam_arm_deinit, fastsam_arm_post_process, fastsam_arm_show_result),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_CLASSIFICATION
	REGISTER_NN_ARM_TASK("classification", classification_arm_init, classification_arm_deinit, classification_arm_post_process, NULL),
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RT_DETR
	REGISTER_NN_ARM_TASK("rt_detr", rt_detr_arm_init, rt_detr_arm_deinit, rt_detr_arm_post_process, rt_detr_arm_show_result),
#endif

	REGISTER_NN_ARM_TASK("to_file", save_cvflow_out_to_file_arm_init, save_cvflow_out_to_file_arm_deinit,
		save_cvflow_out_to_file_arm_post_process, NULL),
};

nn_arm_type_t *nn_arm_task_get(const char *name)
{
	int i;
	nn_arm_type_t *rval = NULL;
	int nn_arm_task_count = sizeof(nn_arm_task) / sizeof(nn_arm_type_t);

	if (name != NULL) {
		for (i = 0; i < nn_arm_task_count; i++) {
			if (!strcmp(name, nn_arm_task[i].nn_arm_name)) {
				rval = &nn_arm_task[i];
				break;
			}
		}
	} else {
		EA_LOG_ERROR("The name of postprocess is NULL\n");
	}

	return rval;
}

int nn_arm_task_get_support_list(nn_task_name_t **nn_task_name)
{
	int i;
	int nn_arm_task_count;
	nn_arm_task_count = sizeof(nn_arm_task) / sizeof(nn_arm_type_t);
	if (nn_arm_task_count == 0) {
		return 0;
	}
	*nn_task_name = (nn_task_name_t *)malloc(nn_arm_task_count * sizeof(nn_task_name_t));
	EA_LOG_ASSERT(*nn_task_name != NULL);
	memset(*nn_task_name, 0, nn_arm_task_count * sizeof(nn_task_name_t));
	for (i = 0; i < nn_arm_task_count; i++) {
		strncpy((*nn_task_name + i)->label, nn_arm_task[i].nn_arm_name, MAX_STR_LEN - 1);
	}
	return nn_arm_task_count;
}

void *nn_arm_get_result(nn_arm_context_t *ctx)
{
	void *ret = NULL;
	if (ctx != NULL) {
		ret = ctx->result;
	}

	return ret;
}
