/*******************************************************************************
 * nn_inference.h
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

#ifndef _NN_CVFLOW_H_
#define _NN_CVFLOW_H_

#ifdef __cplusplus
extern "C" {
#endif

#define NN_MAX_PORT_NUM 20
#define NN_MAX_STR_LEN 256

#define MAX_PATH_STRLEN 256
#define MAX_LABEL_LEN 256
#define MAX_LABEL_NUM 256

typedef struct nn_model_port_info_s {
	const char *name;
	ea_tensor_t *tensor;
} nn_model_port_info_t;

typedef struct nn_inference_s {
	ea_net_t *net;
	void *arm_cfg;
	int in_num;
	int out_num;
	nn_model_port_info_t in_info[NN_MAX_PORT_NUM];
	nn_model_port_info_t out_info[NN_MAX_PORT_NUM];
	int batch;
} nn_inference_t;

typedef struct nn_inference_params_s {
	int log_level;
	const char *model_path;
	//Ades command file for SIMULATOR platform.
	const char *ades_cmd_file;
	//If linked to a gpu-enabled libambacnn.so, acinf_gpu_id specifies which gpu, as reported in nvidia-smi, will be used.
	//Fill -1 to use cpu only. Only for Acinference SIMULATOR.
	int acinf_gpu_id;
	int disable_output_fp16_2_fp32;
	uint32_t nvp_id_map;
	int batch;
	int priority;
} nn_inference_params_t;

int nn_inference_init(nn_inference_t *nn, const nn_inference_params_t *params);
void nn_inference_deinit(nn_inference_t *nn);
ea_tensor_t *nn_inference_input(nn_inference_t *nn, int index);
int nn_inference_process(nn_inference_t *nn);

#ifdef __cplusplus
}
#endif

#endif
