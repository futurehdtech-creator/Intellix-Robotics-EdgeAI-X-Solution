/*******************************************************************************
 * gesture_classification.h
 *
 * History:
 *    2023/10/19  - [Qiangqiang Zhang] created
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

#ifndef __GESTURE_CLASS_H__
#define __GESTURE_CLASS_H__

#include "hand_detection.h"

#define GESTURE_CLASS_MAX_INPUT_NUM			(10)

typedef enum gesture_class_s {
	GESTURE_CLASS_ONE,
	GESTURE_CLASS_FIVE,
	GESTURE_CLASS_FIST,
	GESTURE_CLASS_OK,
	GESTURE_CLASS_FINGER_HEART,
	GESTURE_CLASS_YEAH,
	GESTURE_CLASS_THREE,
	GESTURE_CLASS_FOUR,
	GESTURE_CLASS_SIX,
	GESTURE_CLASS_LOVE,
	GESTURE_CLASS_GUN,
	GESTURE_CLASS_THUMB_UP,
	GESTURE_CLASS_NINE,
	GESTURE_CLASS_PINK,
	GESTURE_CLASS_NUM,
	GESTURE_CLASS_UNKNOWN = 0xFF,
} gesture_class_s;

#define MAX_GESTURE_CLASS_STR_LEN		(32)
static const char gesture_class_str_list[GESTURE_CLASS_NUM][MAX_GESTURE_CLASS_STR_LEN] = {
	"one",
	"five",
	"fist",
	"ok",
	"finger heart",
	"yeah",
	"three",
	"four",
	"six",
	"love",
	"gun",
	"thumb up",
	"nine",
	"pink",
};

typedef struct gesture_s {
	int index;
	float score;
	char name[MAX_GESTURE_CLASS_STR_LEN];
} gesture_t;

typedef struct gesture_class_result_s {
	gesture_t gesture[GESTURE_CLASS_MAX_INPUT_NUM];
	int num;
} gesture_class_result_t;

typedef struct gesture_class_ctx_s {
	// Controls
	int log_level;
	float score_threshold;
	int file_mode;  //0 or 1

	// Network
	char *net_name;
	char *input_tensor_name;
	char *output_tensor_name;
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *output_tensor;
} gesture_class_ctx_t;

int gesture_class_init(gesture_class_ctx_t *gesture_class_ctx);
void gesture_class_deinit(gesture_class_ctx_t *gesture_class_ctx);
int gesture_class_run(gesture_class_ctx_t *gesture_class_ctx, ea_tensor_t *img_tensor,
	hand_det_result_t *det_result, gesture_class_result_t *gesture_class_result);


#endif



