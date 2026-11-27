/*******************************************************************************
 * hitnet.cpp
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arm_neon.h>
#include <sys/time.h>
#include <pthread.h>
#include <cfloat>

#include <eazyai.h>

#include "hitnet.h"

#define MAX_D  256

#define NUM_THREAD   2

/* vabsq_f16, vaddq_f16 and vabsq_f16 only support in armv8.2 architecture.
 * If needed, enable below macro in armv8.2 cpu to accelerate fp16 calculation.
 */

//#define ENABLE_FP16_NEON_WITH_ARMV8_2

typedef struct {
	pthread_t thread;
	int height;
	const __fp16 *l1;
	__fp16 *c1;
	unsigned char *d1;
} tha_t;

typedef struct {
	pthread_t thread;
	int height;
	const __fp16 *l1;
	unsigned char *d1;
	__fp16 *g1;
} thb_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int hitnet_feature_extraction_init(hitnet_feature_extraction_t *net, const hitnet_feature_extraction_params_t *params)
{
	int rval = 0;
	int i;
	ea_net_params_t net_param;

	do {
		RVAL_OK(net != NULL);
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->model_path != NULL);

		EA_LOG_SET_LOCAL(params->log_level);

		memset(net, 0, sizeof(hitnet_feature_extraction_t));
		memset(&net_param, 0, sizeof(net_param));
		net_param.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
		net_param.priority = 1;
		net->net = ea_net_new(&net_param);
		RVAL_ASSERT(net->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(net->net)->verbose_print = 1;
		}

		for (i = 0; i < HITNET_FEATURE_EXTRACTION_NET_INPUT_NUM; i++) {
			RVAL_OK(ea_net_config_input(net->net, params->input_names[i]));
		}
		RVAL_BREAK();

		for (i = 0; i < HITNET_FEATURE_EXTRACTION_NET_OUTPUT_NUM; i++) {
			RVAL_OK(ea_net_config_output(net->net, params->output_names[i]));
		}
		RVAL_BREAK();

		RVAL_OK(ea_net_load(net->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/));
		for (i = 0; i < HITNET_FEATURE_EXTRACTION_NET_INPUT_NUM; i++) {
			net->input_tensors[i] = ea_net_input(net->net, params->input_names[i]);
			RVAL_ASSERT(net->input_tensors[i] != NULL);
		}
		RVAL_BREAK();

		for (i = 0; i < HITNET_FEATURE_EXTRACTION_NET_OUTPUT_NUM; i++) {
			net->output_tensors[i]= ea_net_output(net->net, params->output_names[i]);
			RVAL_ASSERT(net->output_tensors[i] != NULL);
		}
		RVAL_BREAK();

		memcpy(&net->params, params, sizeof(*params));

	} while (0);

	if (rval < 0) {
		if (net) {
			if (net->net != NULL) {
				ea_net_free(net->net);
				net->net = NULL;
			}
		}
	}

	return rval;
}

int hitnet_feature_extraction_vp_forward(hitnet_feature_extraction_t *net)
{
	int rval = 0;

	do {
		RVAL_OK(ea_net_forward(net->net, 1/*batch*/));
	} while (0);

	return rval;
}

void hitnet_feature_extraction_deinit(hitnet_feature_extraction_t *net)
{
	if (net != NULL) {
		if (net->net != NULL) {
			ea_net_free(net->net);
			net->net = NULL;
		}
	}

	EA_LOG_NOTICE("hitnet_feature_extraction_deinit\n");
}

int hitnet_propagation_init(hitnet_propagation_t *net, const hitnet_propagation_params_t *params)
{
	int rval = 0;
	int i;
	ea_net_params_t net_param;

	do {
		memset(&net_param, 0, sizeof(net_param));
		net->net = ea_net_new(&net_param);
		RVAL_ASSERT(net->net != NULL);

		if (params->log_level == EA_LOG_LEVEL_VERBOSE) {
			ea_net_params(net->net)->verbose_print = 1;
		}

		for (i = 0; i < HITNET_PROPAGATION_NET_INPUT_NUM; i++) {
			RVAL_OK(ea_net_config_input(net->net, params->input_names[i]));
		}
		RVAL_BREAK();
		ea_net_config_output(net->net, params->output_name);


		RVAL_OK(ea_net_load(net->net, EA_NET_LOAD_FILE, (void *)params->model_path, 1/*max_batch*/));

		for (i = 0; i < HITNET_PROPAGATION_NET_INPUT_NUM; i++) {
			net->input_tensors[i] = ea_net_input(net->net, params->input_names[i]);
			RVAL_ASSERT(net->input_tensors[i] != NULL);
		}
		RVAL_BREAK();

		net->output_tensor= ea_net_output(net->net, params->output_name);
		RVAL_ASSERT(net->output_tensor != NULL);

		memcpy(&net->params, params, sizeof(*params));

	} while (0);

	if (rval < 0) {
		if (net) {
			if (net->net != NULL) {
				ea_net_free(net->net);
				net->net = NULL;
			}
		}
	}

	return rval;
}

int hitnet_propagation_vp_forward(hitnet_propagation_t *net)
{
	int rval = 0;

	do {
		RVAL_OK(ea_net_forward(net->net, 1/*batch*/));
	} while (0);

	return rval;
}

void hitnet_propagation_deinit(hitnet_propagation_t *net)
{
	if (net != NULL) {
		if (net->net != NULL) {
			ea_net_free(net->net);
			net->net = NULL;
		}
	}

	EA_LOG_NOTICE("hitnet_propagation_deinit\n");
}




static inline int _clamp_(int idx)
{
	if (idx < 0) {
		idx = 0;
	}
	if (idx >= HITNET_INPUT_W) {
		idx = HITNET_INPUT_W - 1;
	}
	return idx;
}

static float16x8_t internal_vabdq_f16(float16x8_t a, float16x8_t b)
{
#ifndef ENABLE_FP16_NEON_WITH_ARMV8_2
	float32x4_t c, d, e, f;
	c = vcvt_f32_f16(vget_high_f16(a));
	d = vcvt_f32_f16(vget_high_f16(b));
	c = vabdq_f32(c, d);
	e = vcvt_f32_f16(vget_low_f16(a));
	f = vcvt_f32_f16(vget_low_f16(b));
	e = vabdq_f32(e, f);
	return vcombine_f16(vcvt_f16_f32(c), vcvt_f16_f32(e));
#else
	return vabdq_f16(a, b);
#endif
}

static float16x8_t internal_vaddq_f16(float16x8_t a, float16x8_t b)
{
#ifndef ENABLE_FP16_NEON_WITH_ARMV8_2
	float32x4_t c, d, e, f;
	c = vcvt_f32_f16(vget_high_f16(a));
	d = vcvt_f32_f16(vget_high_f16(b));
	c = vaddq_f32(c, d);
	e = vcvt_f32_f16(vget_low_f16(a));
	f = vcvt_f32_f16(vget_low_f16(b));
	e = vaddq_f32(e, f);
	return vcombine_f16(vcvt_f16_f32(c), vcvt_f16_f32(e));
#else
	return vaddq_f16(a, b);
#endif
}

static void * cost_volume(void *arg)
{
	const __fp16 *l1, *l2, *r2;
	__fp16 *c1;
	unsigned char *d1;
	int h, w, d;
	float16x8_t L0, L1, R0, R1;
	float32x4_t D0, D1;
	float dist, min;
	unsigned char disp;//, md;
	int md;
	tha_t *data = (tha_t *)arg;

	l1 = data->l1;
	c1 = data->c1;
	d1 = data->d1;
	for (h = 0; h < data->height; h++) {
		for (w = 0, l2 = l1; w < HITNET_INITD_W; w++, l2 += HITNET_FEATURE_C, c1++, d1++) {
			min = FLT_MAX;
			disp = 0;
			md = 4 * w + 1;
			if (md >= MAX_D) {
				md = MAX_D - 1;
			}

			L0 = vld1q_f16(l2);
			L1 = vld1q_f16(l2 + HITNET_FEATURE_C / 2);

			/* Grid search */
			r2 = l1 + (HITNET_INITD_W + 4 * w + 1 - md) * HITNET_FEATURE_C;

			for (d = 0; d <= md; d++, r2 += HITNET_FEATURE_C) {
				R0 = vld1q_f16(r2);
				R1 = vld1q_f16(r2 + HITNET_FEATURE_C / 2);

				R0 = internal_vabdq_f16(L0, R0);
				R1 = internal_vabdq_f16(L1, R1);

				R0 = internal_vaddq_f16(R0, R1);
				D0 = vcvt_f32_f16(vget_high_f16(R0));
				D1 = vcvt_f32_f16(vget_low_f16(R0));

				dist = vaddvq_f32(D0) + vaddvq_f32(D1);

				if (dist < min) {
					min  = dist;
					disp = d;
				}
			}

			*c1 = min / 16;
			*d1 = md - disp;
		}
		l1 += (HITNET_INITD_W + 4 * HITNET_INITD_W) * HITNET_FEATURE_C;
	}

	return NULL;
}

static float16x8_t internal_vabsq_f16(float16x8_t a)
{
#ifndef ENABLE_FP16_NEON_WITH_ARMV8_2
	float32x4_t b, c;
	b = vcvt_f32_f16(vget_high_f16(a));
	c = vcvt_f32_f16(vget_low_f16(a));

	return vcombine_f16(vcvt_f16_f32(vabsq_f32(b)), vcvt_f16_f32(vabsq_f32(c)));
#else
	return vabsq_f16(a);
#endif
}

static void * warp_and_aggregate(void *arg)
{
	const __fp16 *l1, *l2, *r1;
	unsigned char *d1;
	__fp16 *g1, *g2, *g3, *g4;
	int h, w, d, o;
	int y;
	float16x8_t L00, L01, L10, L11, L20, L21, L30, L31;
	float16x8_t R00, R01;
	float16x8_t S;

	thb_t *data = (thb_t *)arg;

	l1 = data->l1;
	r1 = l1 + HITNET_INPUT_W * HITNET_FEATURE_C;
	d1 = data->d1;
	g1 = data->g1;
	g2 = g1 + HITNET_INPUT_H * HITNET_INPUT_W;
	g3 = g2 + HITNET_INPUT_H * HITNET_INPUT_W;
	g4 = g3 + HITNET_INPUT_H * HITNET_INPUT_W;

	for (h = 0; h < data->height; h++) {
		for (y = 0; y < 4; y++) {
			for (w = 0, l2 = l1; w < HITNET_INITD_W; w++, l2 += 4 * HITNET_FEATURE_C, g1 += 4, g2 += 4, g3 += 4, g4 += 4) {
				o = 4 * w - d1[w];

				/* Load 4 horrizontal pixels */
				L00 = vld1q_f16(l2 + 0 * HITNET_FEATURE_C / 2);
				L01 = vld1q_f16(l2 + 1 * HITNET_FEATURE_C / 2);
				L10 = vld1q_f16(l2 + 2 * HITNET_FEATURE_C / 2);
				L11 = vld1q_f16(l2 + 3 * HITNET_FEATURE_C / 2);
				L20 = vld1q_f16(l2 + 4 * HITNET_FEATURE_C / 2);
				L21 = vld1q_f16(l2 + 5 * HITNET_FEATURE_C / 2);
				L30 = vld1q_f16(l2 + 6 * HITNET_FEATURE_C / 2);
				L31 = vld1q_f16(l2 + 7 * HITNET_FEATURE_C / 2);

				/* sum(abs(left)) */
				S = internal_vabsq_f16(L00);
				S = internal_vabsq_f16(L00) + internal_vabsq_f16(L01);
				g1[0] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));
				S = internal_vabsq_f16(L10) + internal_vabsq_f16(L11);
				g1[1] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));
				S = internal_vabsq_f16(L20) + internal_vabsq_f16(L21);
				g1[2] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));
				S = internal_vabsq_f16(L30) + internal_vabsq_f16(L31);
				g1[3] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				/* sum(abs(left - right)), +1 */
				d = o + 1;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L00, R00) + internal_vabdq_f16(L01, R01);
				g2[0] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 2;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L10, R00) + internal_vabdq_f16(L11, R01);
				g2[1] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 3;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L20, R00) + internal_vabdq_f16(L21, R01);
				g2[2] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 4;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L30, R00) + internal_vabdq_f16(L31, R01);
				g2[3] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				/* sum(abs(left - right)) */
				d = o + 0;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L00, R00) + internal_vabdq_f16(L01, R01);
				g3[0] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 1;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L10, R00) + internal_vabdq_f16(L11, R01);
				g3[1] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 2;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L20, R00) + internal_vabdq_f16(L21, R01);
				g3[2] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 3;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L30, R00) + internal_vabdq_f16(L31, R01);
				g3[3] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				/* sum(abs(left - right)), -1 */
				d = o - 1;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L00, R00) + internal_vabdq_f16(L01, R01);
				g4[0] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 0;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L10, R00) + internal_vabdq_f16(L11, R01);
				g4[1] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 1;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L20, R00) + internal_vabdq_f16(L21, R01);
				g4[2] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));

				d = o + 2;
				_clamp_(d);
				R00 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 0 * HITNET_FEATURE_C / 2);
				R01 = vld1q_f16(r1 + d * HITNET_FEATURE_C + 1 * HITNET_FEATURE_C / 2);
				S = internal_vabdq_f16(L30, R00) + internal_vabdq_f16(L31, R01);
				g4[3] = vaddvq_f32(vcvt_f32_f16(vget_high_f16(S))) + vaddvq_f32(vcvt_f32_f16(vget_low_f16(S)));
			}
			l1 += (HITNET_INPUT_W + HITNET_INPUT_W) * HITNET_FEATURE_C;
			r1 += (HITNET_INPUT_W + HITNET_INPUT_W) * HITNET_FEATURE_C;
		}
		d1 += HITNET_INITD_W;
	}

	return NULL;
}

void hitnet_make_cost_volume_v2(const __fp16 *tilde_feature, __fp16 *cost_f, unsigned char *d_init)
{
	HITNET_MEASURE_TIME_VAR();
	const __fp16 *l1;
	__fp16 *c1;
	unsigned char *d1;

	int t;
	tha_t tha_data[NUM_THREAD];

	HITNET_MEASURE_TIME_START();
	l1 = tilde_feature;
	c1 = cost_f;
	d1 = d_init;
	for (t = 0; t < NUM_THREAD; t++) {
		tha_data[t].height = HITNET_INITD_H / NUM_THREAD;
		if (t == NUM_THREAD - 1) {
			tha_data[t].height = HITNET_INITD_H -  tha_data[0].height * (NUM_THREAD - 1);
		}
		tha_data[t].l1 = l1;
		tha_data[t].c1 = c1;
		tha_data[t].d1 = d1;
		pthread_create(&tha_data[t].thread, NULL, cost_volume, tha_data + t);

		l1 += tha_data[t].height * (HITNET_INITD_W + 4 * HITNET_INITD_W) * HITNET_FEATURE_C;
		c1 += tha_data[t].height * HITNET_INITD_P;
		d1 += tha_data[t].height * HITNET_INITD_W;
	}
	for (t = 0; t < NUM_THREAD; t++) {
		pthread_join(tha_data[t].thread, NULL);
	}

	HITNET_MEASURE_TIME_END("make_cost_volume");
}

void hitnet_warp_and_aggregate(const __fp16 *feature, unsigned char *d_init, __fp16 *cost)
{
	const __fp16 *l1;
	unsigned char *d1;
	__fp16 *g1;
	int t;
	thb_t thb_data[NUM_THREAD];

	HITNET_MEASURE_TIME_VAR();
	HITNET_MEASURE_TIME_START();

	l1 = feature;
	d1 = d_init;
	g1 = cost;
	for (t = 0; t < NUM_THREAD; t++) {
		thb_data[t].height = HITNET_INITD_H / NUM_THREAD;
		if (t == NUM_THREAD - 1) {
			thb_data[t].height = HITNET_INITD_H -  thb_data[0].height * (NUM_THREAD - 1);
		}
		thb_data[t].l1 = l1;
		thb_data[t].d1 = d1;
		thb_data[t].g1 = g1;
		pthread_create(&thb_data[t].thread, NULL, warp_and_aggregate, thb_data + t);

		l1 += (thb_data[t].height * 4) * (HITNET_INPUT_W + HITNET_INPUT_W) * HITNET_FEATURE_C;
		d1 += thb_data[t].height * HITNET_INITD_W;
		g1 += (thb_data[t].height * 4) * HITNET_INPUT_W;
	}
	for (t = 0; t < NUM_THREAD; t++) {
		pthread_join(thb_data[t].thread, NULL);
	}

	HITNET_MEASURE_TIME_END("warp_and_aggregate");
}
