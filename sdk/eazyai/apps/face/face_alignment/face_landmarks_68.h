/*******************************************************************************
 * face_landmarks_68.h
 *
 * History:
 *  2020/08/25 - [Du You] create file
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

#ifndef _FACE_LANDMARKS_68_H_
#define _FACE_LANDMARKS_68_H_

#ifdef __cplusplus
extern "C" {
#endif

#define FACE_LANDMARKS_68_MODEL_BINARY_NAME				"face_landmarks_68_cavalry.bin"
#define FACE_LANDMARKS_68_MAX_OUT_NUM					100
#define FACE_LANDMARKS_68_POINT_NUM						68
#define FACE_LANDMARKS_68_INPUT_NAME					"data"
#define FACE_LANDMARKS_68_OUTPUT_NAME					"Dense3"

typedef struct ea_tensor_s ea_tensor_t;

struct face_landmarks_68_s {
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *output_tensor;
	int batch_num;
	int max_batch_num;
};
typedef struct face_landmarks_68_s face_landmarks_68_t;

typedef struct face_landmarks_68_params_s {
	int log_level;
	const char *model_path;
	int max_batch_num;
} face_landmarks_68_params_t;

int face_landmarks_68_init(face_landmarks_68_t *face_landmark_68, const face_landmarks_68_params_t *params);
void face_landmarks_68_deinit(face_landmarks_68_t *face_landmarks_68);
ea_tensor_t *face_landmarks_68_input(face_landmarks_68_t *face_landmarks_68);
int face_landmarks_68_vp_forward(face_landmarks_68_t *face_landmarks_68, int batch_num);	/*!< accelerated by VP */

typedef struct  face_landmarks_68_result_s {
	float landmarks[FACE_LANDMARKS_68_MAX_OUT_NUM][FACE_LANDMARKS_68_POINT_NUM * 2];
	int valid_count;
} face_landmarks_68_result_t;

int face_landmarks_68_arm_post_process(face_landmarks_68_t *face_landmarks_68, face_landmarks_68_result_t *result);

#ifdef __cplusplus
}
#endif

#endif
