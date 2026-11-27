/*******************************************************************************
 * nn_arm_list.h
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

// EA_MACH_SIMULATOR macro is for simulator platform, simulator platform includes all networks.
#ifdef EA_MACH_SIMULATOR
#include "nn_arm_simulator_config.h"
#else
#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV6
#include "yolov6.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_DET
#include "yolov8_det.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_SEG
#include "yolov8_seg.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV10
#include "yolov10.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLO11_DET
#include "yolo11_det.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLO11_SEG
#include "yolo11_seg.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEEPLABV3
#include "deeplabv3.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_CENTERNET
#include "centernet.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOX
#include "yolox.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RETINAFACE
#include "retinaface.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_LFFD
#include "lffd.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FGFD
#include "fgfd.h"
#endif

#if (defined BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV3) || (defined BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV5)
#include "yolo_det_common.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_SSD
#include "ssd.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_MOBILENETV2_NV12
#include "mobilenetv2_nv12.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_OPENNET
#include "opennet.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_HFNET
#include "hfnet.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_BISENET
#include "bisenet.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FAIRMOT
#include "fairmot.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_QRCODE
#include "qrcode.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOP
#include "yolop.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEPTH_ANYTHING
#include "depth_anything.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_U2NET
#include "u2net.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FASTSAM
#include "fastsam.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_CLASSIFICATION
#include "classification.h"
#endif

#ifdef BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RT_DETR
#include "rt_detr.h"
#endif

#include "save_cvflow_out_to_file.h"
