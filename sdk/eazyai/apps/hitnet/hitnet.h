/*******************************************************************************
 * hitnet.h
 *
 * History:
 *  2023/02/14 - [Zhenwu Xue] create file
 *  2023/11/22 - [Yang Cao] modify file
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

#ifndef __HITNET_H
#define __HITNET_H

#ifdef __cplusplus
extern "C" {
#endif

#define HITNET_FEATURE_EXTRACTION_NET_INPUT_NUM 2
#define HITNET_FEATURE_EXTRACTION_NET_OUTPUT_NUM 5

#define HITNET_PROPAGATION_NET_INPUT_NUM 6

#define HITNET_SCALE 2

#define HITNET_INPUT_W    (1024 / HITNET_SCALE)
#define HITNET_INPUT_H    (576 / HITNET_SCALE)

#define HITNET_FEATURE_C   16
#define HITNET_INITD_W    (HITNET_INPUT_W / 4)
#define HITNET_INITD_H    (HITNET_INPUT_H / 4)
#define HITNET_INITD_P    HITNET_INITD_W

#define	HITNET_EMD	   192

#define HITNET_MEASURE_TIME_VAR()    \
	struct timeval tv1, tv2;   \
	double ms, total = 0

#define HITNET_MEASURE_TIME_START() gettimeofday(&tv1, NULL)
#define HITNET_MEASURE_TIME_END(s) \
	gettimeofday(&tv2, NULL);   \
	ms = (double) 1000 * (long) (tv2.tv_sec - tv1.tv_sec) + (double)(tv2.tv_usec - tv1.tv_usec) / 1000; \
	total += ms;	\
	tv1 = tv2; \
	if ((0 & 0xff) == 0) {	\
		EA_LOG_DEBUG("%20s : %f ms\n", s, ms);	\
	}

typedef struct hitnet_feature_extraction_net_params_s {
	int log_level;
	const char *model_path;
	const char *input_names[HITNET_FEATURE_EXTRACTION_NET_INPUT_NUM];
	const char *output_names[HITNET_FEATURE_EXTRACTION_NET_OUTPUT_NUM];
} hitnet_feature_extraction_params_t;

typedef struct hitnet_propagation_net_params_s {
	int log_level;
	const char *model_path;
	const char *input_names[HITNET_PROPAGATION_NET_INPUT_NUM];
	const char *output_name;
} hitnet_propagation_params_t;

typedef struct hitnet_feature_extraction_net_s {
	ea_net_t *net;
	ea_tensor_t *input_tensors[HITNET_FEATURE_EXTRACTION_NET_INPUT_NUM];
	ea_tensor_t *output_tensors[HITNET_FEATURE_EXTRACTION_NET_OUTPUT_NUM];
	hitnet_feature_extraction_params_t params;
} hitnet_feature_extraction_t;

typedef struct hitnet_propagation_net_s {
	ea_net_t *net;
	ea_tensor_t *input_tensors[HITNET_PROPAGATION_NET_INPUT_NUM];
	ea_tensor_t *output_tensor;
	hitnet_propagation_params_t params;
} hitnet_propagation_t;

int hitnet_feature_extraction_init(hitnet_feature_extraction_t *net, const hitnet_feature_extraction_params_t *params);
int hitnet_feature_extraction_vp_forward(hitnet_feature_extraction_t *net);
void hitnet_feature_extraction_deinit(hitnet_feature_extraction_t *net);

int hitnet_propagation_init(hitnet_propagation_t *net, const hitnet_propagation_params_t *params);
int hitnet_propagation_vp_forward(hitnet_propagation_t *net);
void hitnet_propagation_deinit(hitnet_propagation_t *net);

void hitnet_make_cost_volume_v2(const __fp16 *tilde_feature, __fp16 *cost_f, unsigned char *d_init);
void hitnet_warp_and_aggregate(const __fp16 *feature, unsigned char *d_init, __fp16 *cost);

#ifdef __cplusplus
}
#endif

#endif // __HITNET_H
