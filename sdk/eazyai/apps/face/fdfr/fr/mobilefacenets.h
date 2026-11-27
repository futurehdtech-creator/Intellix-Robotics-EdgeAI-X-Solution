/*******************************************************************************
 * mobilefacenets.h
 *
 * History:
 *  2020/07/23 - [Du You] create file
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

#ifndef _MOBILEFACENETS_H_
#define _MOBILEFACENETS_H_

#ifdef __cplusplus
extern "C" {
#endif

#define MOBILEFACENETS_MODEL_BINARY_NAME			"mobilefacenets_cavalry.bin"
#define MOBILEFACENETS_MAX_OUT_NUM					10
#define MOBILEFACENETS_FEATURE_VECTOR_SIZE			128
#define MOBILEFACENETS_INPUT_NAME					"data"
#define MOBILEFACENETS_OUTPUT_NAME					"fc5"

typedef struct ea_tensor_s ea_tensor_t;

struct mobilefacenets_s {
	ea_net_t *net;
	ea_tensor_t *input_tensor;
	ea_tensor_t *feature_vectors_tensor;
	int batch_num;
	int max_batch_num;
};
typedef struct mobilefacenets_s mobilefacenets_t;

typedef struct mobilefacenets_params_s {
	int log_level;
	const char *model_path;
	int max_batch_num;
} mobilefacenets_params_t;

int mobilefacenets_init(mobilefacenets_t *mobilefacenets, const mobilefacenets_params_t *params);
void mobilefacenets_deinit(mobilefacenets_t *mobilefacenets);
ea_tensor_t *mobilefacenets_input(mobilefacenets_t *mobilefacenets);
int mobilefacenets_vp_forward(mobilefacenets_t *mobilefacenets, int batch_num);	/*!< accelerated by VP */

typedef struct  mobilefacenets_result_s {
	float feature_vectors[MOBILEFACENETS_MAX_OUT_NUM][MOBILEFACENETS_FEATURE_VECTOR_SIZE];
	int valid_count;
} mobilefacenets_result_t;

int mobilefacenets_arm_post_process(mobilefacenets_t *mobilefacenets, mobilefacenets_result_t *result);

#ifdef __cplusplus
}
#endif

#endif
