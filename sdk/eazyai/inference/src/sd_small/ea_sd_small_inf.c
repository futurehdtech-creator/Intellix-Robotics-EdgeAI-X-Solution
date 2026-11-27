/*******************************************************************************
 * ea_sd_small_inf.c
 *
 * History:
 *  2024/09/26  - [Yang Cao] created
 *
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

#include <sys/time.h>
#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arm_neon.h>
#include <math.h>
#include <time.h>
#include <eazyai.h>

#include <ea_sd_small_inf.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

struct ea_sd_small_encoder_s {
    ea_net_t *net;
    ea_tensor_t *input_tensor;
    ea_tensor_t *output_tensor;
    char input_name[EA_SD_SMALL_MAX_STR_LEN + 1];
    char output_name[EA_SD_SMALL_MAX_STR_LEN + 1];
    uint32_t encoder_size;
};

struct ea_sd_small_scheduler_s {
    float *betas;
    float *alphas;
    float *alphas_cumprod;
    float *alpha_t;
    float *sigma_t;
    float *lambda_t;
    float *sigmas;
    float *init_noise_sigma;
    float *timesteps;
    uint32_t num_inf_timestep;
    uint32_t solver_order;
    uint8_t *output_cache;
    uint32_t lower_order_num;
};

struct ea_sd_small_unet_s {
    ea_net_t *net;
    ea_tensor_t *input_tensor[3];
    ea_tensor_t *output_tensor;
    uint8_t *sample;
    uint32_t sample_size;
    float guidance_scale;
    char input_name[3][EA_SD_SMALL_MAX_STR_LEN + 1];
    char output_name[EA_SD_SMALL_MAX_STR_LEN + 1];
};

struct ea_sd_small_vae_s {
    ea_net_t *net;
    ea_tensor_t *input_tensor;
    ea_tensor_t *output_tensor;
    char output_name[EA_SD_SMALL_MAX_STR_LEN + 1];
    char input_name[EA_SD_SMALL_MAX_STR_LEN + 1];
};

static void fp32_to_fp16(float *src, __fp16 *dst, int num)
{
    int i;
    float32x4_t _a1;
    float32x4_t _a2;
    float16x4_t _b1;
    float16x4_t _b2;
    float16x8_t _b3;
    float tmp[4];

    for (i = 0; i + 7 < num; i+=8) {
        _a1 = vld1q_f32(src + i);
        _a2 = vld1q_f32(src + i + 4);

        _b1 = vcvt_f16_f32(_a1);
        _b2 = vcvt_f16_f32(_a2);
        _b3 = vcombine_f16(_b1, _b2);
        vst1q_f16(dst + i, _b3);
    }
    for (; i + 3 < num; i+=4) {
        _a1 = vld1q_f32(src + i);
        _b1 = vcvt_f16_f32(_a1);
        *(dst+i) = vget_lane_f16(_b1, 0);
        *(dst+i+1) = vget_lane_f16(_b1, 1);
        *(dst+i+2) = vget_lane_f16(_b1, 2);
        *(dst+i+3) = vget_lane_f16(_b1, 3);
    }
    if (num - i < 4 && num - i > 0) {
        memcpy(tmp, src + i, (num - i) * sizeof(float));
        _a1 = vld1q_f32(tmp);
        _b1 = vcvt_f16_f32(_a1);
        if (num - i == 3) {
            *(dst+i) = vget_lane_f16(_b1, 0);
            *(dst+i+1) = vget_lane_f16(_b1, 1);
            *(dst+i+2) = vget_lane_f16(_b1, 2);
        } else if (num - i == 2) {
            *(dst+i) = vget_lane_f16(_b1, 0);
            *(dst+i+1) = vget_lane_f16(_b1, 1);
        } else {
            *(dst+i) = vget_lane_f16(_b1, 0);
        }
    }
}

static ea_sd_small_encoder_t *ea_sd_small_encoder_init(
        ea_sd_small_encoder_params_t *params)
{
    int rval = 0;
    ea_sd_small_encoder_t *encoder = NULL;
    ea_net_params_t net_params;
    const size_t *shape = NULL;

    do {
        RVAL_ASSERT(params != NULL);
        RVAL_ASSERT(params->model_path != NULL);
        RVAL_ASSERT(params->input_name != NULL);
        RVAL_ASSERT(params->output_name != NULL);

        encoder = (ea_sd_small_encoder_t *)
            malloc(sizeof(ea_sd_small_encoder_t));
        RVAL_ASSERT(encoder != NULL);
        memset(encoder, 0, sizeof(ea_sd_small_encoder_t));
        memset(&net_params, 0, sizeof(ea_net_params_t));
        net_params.disable_output_fp32_from_fp16_on_non_fp32_arch = 1;
        encoder->net = ea_net_new(&net_params);
        RVAL_ASSERT(encoder->net != NULL);
        RVAL_OK(ea_net_config_input(encoder->net, params->input_name));
        RVAL_OK(ea_net_config_output(encoder->net, params->output_name));
        RVAL_OK(ea_net_load(encoder->net, EA_NET_LOAD_FILE,
                    (void *)params->model_path, 2));
        encoder->input_tensor = ea_net_input(encoder->net, params->input_name);
        RVAL_ASSERT(encoder->input_tensor != NULL);
        encoder->output_tensor = ea_net_output(encoder->net, params->output_name);
        RVAL_ASSERT(encoder->output_tensor != NULL);
        RVAL_ASSERT(params->input_name != NULL);
        snprintf(encoder->input_name, EA_SD_SMALL_MAX_STR_LEN, "%s",
                params->input_name);
        snprintf(encoder->output_name, EA_SD_SMALL_MAX_STR_LEN, "%s",
                params->output_name);
        shape = ea_tensor_shape(encoder->output_tensor);
        encoder->encoder_size = shape[EA_N] * shape[EA_C] * shape[EA_H] *
            ea_tensor_pitch(encoder->output_tensor);
    } while (0);

    if (rval < 0) {
        if (encoder != NULL) {
            if (encoder->net != NULL) {
                ea_net_free(encoder->net);
                encoder->net = NULL;
            }
            free(encoder);
            encoder = NULL;
        }
    }

    return encoder;
}

static int ea_sd_small_encoder_process(ea_sd_small_encoder_t *encoder)
{
    int rval = 0;

    do {
        RVAL_OK(ea_net_forward(encoder->net, 2));
    } while (0);

    return rval;
}

static void ea_sd_small_encoder_deinit(ea_sd_small_encoder_t *encoder)
{
    if (encoder != NULL) {
        if (encoder->net != NULL) {
            ea_net_free(encoder->net);
            encoder->net = NULL;
        }
        free(encoder);
    }
}

static ea_sd_small_unet_t *ea_sd_small_unet_init(ea_sd_small_unet_params_t *params) {
    int rval = 0;

    ea_sd_small_unet_t *unet = NULL;
    ea_net_params_t net_params;
    const size_t *shape = NULL;

    do {
        unet = (ea_sd_small_unet_t *)malloc(sizeof(ea_sd_small_unet_t));
        RVAL_ASSERT(unet != NULL);
        memset(unet, 0, sizeof(*unet));
        memset(&net_params, 0, sizeof(ea_net_params_t));
        unet->net = ea_net_new(&net_params);
        RVAL_ASSERT(unet->net != NULL);
        RVAL_OK(ea_net_config_input(unet->net, params->input_name[0]));
        RVAL_OK(ea_net_config_input(unet->net, params->input_name[1]));
        RVAL_OK(ea_net_config_input(unet->net, params->input_name[2]));
        RVAL_OK(ea_net_config_output(unet->net, params->output_name));
        RVAL_OK(ea_net_load(unet->net, EA_NET_LOAD_FILE, (void *)params->model_path, 2));

        unet->input_tensor[0] = ea_net_input(unet->net, params->input_name[0]);
        RVAL_ASSERT(unet->input_tensor[0] != NULL);
        unet->input_tensor[1] = ea_net_input(unet->net, params->input_name[1]);
        RVAL_ASSERT(unet->input_tensor[1] != NULL);
        unet->input_tensor[2] = ea_net_input(unet->net, params->input_name[2]);
        RVAL_ASSERT(unet->input_tensor[2] != NULL);
        unet->output_tensor = ea_net_output(unet->net, params->output_name);
        RVAL_ASSERT(unet->output_tensor != NULL);
        shape = ea_tensor_shape(unet->output_tensor);
        unet->sample_size = shape[EA_C] * shape[EA_H] *
            ea_tensor_pitch(unet->output_tensor);
        unet->sample = (uint8_t *)malloc(unet->sample_size);
        RVAL_ASSERT(unet->sample != NULL);
        snprintf(unet->input_name[0], EA_SD_SMALL_MAX_STR_LEN, "%s", params->input_name[0]);
        snprintf(unet->input_name[1], EA_SD_SMALL_MAX_STR_LEN, "%s", params->input_name[1]);
        snprintf(unet->input_name[2], EA_SD_SMALL_MAX_STR_LEN, "%s", params->input_name[2]);
        snprintf(unet->output_name, EA_SD_SMALL_MAX_STR_LEN, "%s", params->output_name);
        unet->guidance_scale = params->guidance_scale;
    } while(0);

    if (rval < 0) {
        if (unet != NULL) {
            if (unet->net != NULL) {
                ea_net_free(unet->net);
                unet->net = NULL;
            }
            free(unet);
            unet = NULL;
        }
    }

    return unet;
}

static int ea_sd_small_unet_post_process(
        ea_sd_small_unet_t *unet)
{
    int rval = 0;
    const size_t *shape = NULL;
    uint8_t *noise_pred_text = NULL;
    uint8_t *noise_pred_uncond = NULL;
    uint32_t pitch = 0;

    uint32_t c, h, w;
    float *noise_pred_text_data = NULL;
    float *noise_pred_uncond_data = NULL;

    do {
        RVAL_ASSERT(unet != NULL);
        noise_pred_uncond = (uint8_t *)ea_tensor_data(unet->output_tensor);
        shape = ea_tensor_shape(unet->output_tensor);
        pitch = ea_tensor_pitch(unet->output_tensor);
        noise_pred_text = noise_pred_uncond +
            shape[EA_C] * shape[EA_H] * pitch;

        for (c = 0; c < shape[EA_C]; c++) {
            for (h = 0; h < shape[EA_H]; h++) {
                noise_pred_text_data = (float *)(noise_pred_text +
                        c * shape[EA_H] * pitch +
                        h * pitch);
                noise_pred_uncond_data = (float *)(noise_pred_uncond +
                        c * shape[EA_H] * pitch +
                        h * pitch);
                for (w = 0; w < shape[EA_W]; w++) {
                    noise_pred_text_data[w] = noise_pred_uncond_data[w] +
                        unet->guidance_scale * (noise_pred_text_data[w] -
                                noise_pred_uncond_data[w]);
                }
            }
        }
    } while (0);

    return rval;
}

static int ea_sd_small_unet_process(ea_sd_small_unet_t *unet)
{
    int rval = 0;

    do {
        RVAL_OK(ea_net_forward(unet->net, 2));
        ea_tensor_sync_cache(unet->output_tensor, EA_VP, EA_CPU);
        RVAL_OK(ea_sd_small_unet_post_process(unet))
    } while (0);

    return rval;
}

static void ea_sd_small_unet_deinit(ea_sd_small_unet_t *unet)
{
    if (unet != NULL) {
        if (unet->net != NULL) {
            ea_net_free(unet->net);
            unet->net = NULL;
        }
        if (unet->sample != NULL) {
            free(unet->sample);
            unet->sample = NULL;
        }
        free(unet);
    }
}

static int ea_sd_small_linspace(float start, float end,
        uint32_t num, float *out)
{
    uint32_t i = 0;
    int rval = 0;
    float interval = 0.0f;

    do {
        RVAL_ASSERT(num > 0);
        if (num == 1) {
            out[0] = start;
        } else {
            interval = (end - start) / (num - 1);
            for (i = 0; i < num - 1; i++) {
                out[i] = start + interval * i;
            }
            out[num - 1] = end;
        }
    } while (0);

    return rval;
}

static void interp(int x_num, float *x, int xp_num, float *xp,
        float *fp, float *out)
{
    int i, j;
    float tmp = 0.0f;
    int index = -1;
    float *slope = NULL;
    if (xp_num <= x_num) {
        slope = (float *)malloc(sizeof(float) * xp_num);
        for (i = 0; i < xp_num - 1; i++) {
            slope[i] = (fp[i+1] - fp[i]) / (xp[i+1] - xp[i]);
        }
    }

    if (xp_num == 1) {
        for (i = 0; i < x_num; i++) {
            out[i] = fp[0];
        }
    } else {
        for (i = 0; i < x_num; i++) {
            if (x[i] < xp[0]) {
                index = -1;
            } else if (x[i] > xp[xp_num - 1]) {
                index = xp_num;
            } else {
                for (j = 1; j < xp_num && x[i]>= xp[j]; j++);
                index = j - 1;
            }
            if (index == -1) {
                out[i] = x[i];
            } else if (index == xp_num) {
                out[i] = fp[index - 1];
            } else if (index == xp_num - 1) {
                out[i] = fp[index];
            } else if (xp[index] == x[i]) {
                out[i] = fp[index];
            } else {
                tmp = (slope != NULL) ? slope[index] :
                    (fp[index + 1] - fp[index]) /
                    (xp[index + 1] - xp[index]);
                out[i] = tmp * (x[i] - xp[index]) + fp[index];
            }
        }
    }
}

static  ea_sd_small_scheduler_t *
ea_sd_small_scheduler_init(ea_sd_small_scheduler_params_t *params)
{
    int rval = 0;
    ea_sd_small_scheduler_t *scheduler = NULL;
    float *timesteps = NULL;
    float *sigmas_index = NULL;
    uint32_t i;
    float *sigmas_ptr = NULL;

    do {
        RVAL_ASSERT(params != NULL);
        scheduler = (ea_sd_small_scheduler_t *)
            malloc(sizeof(ea_sd_small_scheduler_t));
        RVAL_ASSERT(scheduler != NULL);
        memset(scheduler, 0, sizeof(*scheduler));
        scheduler->betas = (float *)malloc(sizeof(float) *
                params->max_num_timestep);
        RVAL_ASSERT(scheduler->betas != NULL);
        scheduler->alphas = (float *)malloc(sizeof(float) *
                params->max_num_timestep);
        RVAL_ASSERT(scheduler->alphas != NULL);
        scheduler->alphas_cumprod = (float *)malloc(sizeof(float) *
                params->max_num_timestep);
        RVAL_ASSERT(scheduler->alphas_cumprod != NULL);
        scheduler->alpha_t = (float *)malloc(sizeof(float) *
                params->max_num_timestep);
        RVAL_ASSERT(scheduler->alpha_t != NULL);
        scheduler->sigma_t = (float *)malloc(sizeof(float) *
                params->max_num_timestep);
        RVAL_ASSERT(scheduler->sigma_t != NULL);
        scheduler->lambda_t = (float *)malloc(sizeof(float) *
                params->max_num_timestep);
        RVAL_ASSERT(scheduler->lambda_t != NULL);
        sigmas_ptr = (float *)malloc(sizeof(float) *
                params->max_num_timestep);
        RVAL_ASSERT(sigmas_ptr != NULL);

        RVAL_OK(ea_sd_small_linspace(sqrtf(params->beta_start),
                sqrtf(params->beta_end), params->max_num_timestep, scheduler->betas));
        for (i = 0; i < params->max_num_timestep; i++) {
            scheduler->betas[i] = powf(scheduler->betas[i], 2);
            scheduler->alphas[i] = 1 - scheduler->betas[i];
            if (i == 0) {
                scheduler->alphas_cumprod[i] = scheduler->alphas[i];
            } else {
                scheduler->alphas_cumprod[i] =
                    scheduler->alphas[i] * scheduler->alphas_cumprod[i - 1];
            }
            scheduler->alpha_t[i] = sqrtf(scheduler->alphas_cumprod[i]);
            scheduler->sigma_t[i] = sqrtf(1 - scheduler->alphas_cumprod[i]);
            scheduler->lambda_t[i] = logf(scheduler->alpha_t[i]) -
                    logf(scheduler->sigma_t[i]);
            sigmas_ptr[i] = sqrtf((1 - scheduler->alphas_cumprod[i]) /
                    scheduler->alphas_cumprod[i]);
        }

        timesteps = (float *)malloc(sizeof(float) * (params->num_inf_timestep + 1));
        RVAL_ASSERT(timesteps != NULL);
        scheduler->timesteps = (float *)malloc(sizeof(float) * params->num_inf_timestep);
        RVAL_ASSERT(scheduler->timesteps != NULL);
        RVAL_OK(ea_sd_small_linspace(0, params->max_num_timestep - 1,
                    params->num_inf_timestep + 1, timesteps));

        for (i = 0; i < params->num_inf_timestep; i++) {
            scheduler->timesteps[i] = roundf(timesteps[params->num_inf_timestep - i]);
        }
        scheduler->num_inf_timestep = params->num_inf_timestep;
        free(timesteps);

        scheduler->sigmas = (float *)malloc(sizeof(float) *
                (params->num_inf_timestep + 1));
        RVAL_ASSERT(scheduler->sigmas != NULL);
        sigmas_index = (float *)malloc(sizeof(float) *
                params->max_num_timestep);
        RVAL_ASSERT(sigmas_index != NULL);
        memset(sigmas_index, 0, sizeof(float) * params->max_num_timestep);
        for (i = 0; i < params->max_num_timestep; i++) {
            sigmas_index[i] = i;
        }
        interp(params->num_inf_timestep, scheduler->timesteps, params->max_num_timestep,
                sigmas_index, sigmas_ptr, scheduler->sigmas);
        scheduler->sigmas[params->num_inf_timestep] = sqrtf((1 -
                scheduler->alphas_cumprod[0]) / scheduler->alphas_cumprod[0]);
        scheduler->sigmas[params->num_inf_timestep] = sigmas_ptr[0];
        free(sigmas_ptr);
        free(sigmas_index);
    } while (0);

    if (rval < 0) {
        if (scheduler != NULL) {
            if (scheduler->betas != NULL) {
                free(scheduler->betas);
                scheduler->betas = NULL;
            }
            if (scheduler->alphas != NULL) {
                free(scheduler->alphas);
                scheduler->alphas = NULL;
            }
            if (scheduler->alphas_cumprod != NULL) {
                free(scheduler->alphas_cumprod);
                scheduler->alphas_cumprod = NULL;
            }
            if (scheduler->alpha_t != NULL) {
                free(scheduler->alpha_t);
                scheduler->alpha_t = NULL;
            }
            if (scheduler->sigma_t != NULL) {
                free(scheduler->sigma_t);
                scheduler->sigma_t = NULL;
            }
            if (scheduler->lambda_t != NULL) {
                free(scheduler->lambda_t);
                scheduler->lambda_t = NULL;
            }
            if (scheduler->sigmas != NULL) {
                free(scheduler->sigmas);
                scheduler->sigmas = NULL;
            }
            if (scheduler->timesteps != NULL) {
                free(scheduler->timesteps);
                scheduler->timesteps = NULL;
            }
            free(scheduler);
            scheduler = NULL;
        }
    }

    return scheduler;
}

void sigma_to_alpha_sigma_t(float sigma, float *sigma_t, float *alpha_t)
{
    *alpha_t = 1 / sqrtf((sigma * sigma + 1));
    *sigma_t = sigma * (*alpha_t);
}

static void deis_first_order_update(ea_sd_small_scheduler_t *scheduler,
        uint8_t *input, uint8_t *output,
        int index, const size_t *shape, uint32_t pitch)
{
    float sigma_t, sigma_s;
    float alpha_t, alpha_s;
    float lambda_t, lambda_s;
    float h_scale, scale;
    float *src, *out;
    uint32_t c, h, w;

    sigma_t = scheduler->sigmas[index + 1];
    sigma_s = scheduler->sigmas[index];
    sigma_to_alpha_sigma_t(sigma_t, &sigma_t, &alpha_t);
    sigma_to_alpha_sigma_t(sigma_s, &sigma_s, &alpha_s);
    lambda_t = logf(alpha_t) - logf(sigma_t);
    lambda_s = logf(alpha_s) - logf(sigma_s);
    h_scale = sigma_t * (exp(lambda_t - lambda_s) - 1);
    scale = alpha_t / alpha_s;

    for (c = 0; c < shape[EA_C]; c++) {
        for (h = 0; h < shape[EA_H]; h++) {
            src = (float *)(input + c * shape[EA_H] * pitch +
                    h * pitch);
            out = (float *)(output + c * shape[EA_H] * pitch +
                    h * pitch);

            for (w = 0; w < shape[EA_W]; w++) {
                src[w] = scale * src[w] - h_scale * out[w];
            }
        }
    }
}

static float coef_fn(float t, float b, float c)
{
    return t * (-logf(c) + logf(t) - 1) / (logf(b) - logf(c));
}

static void deis_second_order_update(ea_sd_small_scheduler_t *scheduler,
        uint8_t *input, int index, const size_t *shape, uint32_t pitch)
{
    float sigma_t, sigma_s0, sigma_s1;
    float alpha_t, alpha_s0, alpha_s1;
    float *src;
    float *m0, *m1;
    uint32_t c, h, w;
    float rho_t, rho_s0, rho_s1;
    float coef_1, coef_2;
    uint32_t size;

    sigma_t = scheduler->sigmas[index + 1];
    sigma_s0 = scheduler->sigmas[index];
    sigma_s1 = scheduler->sigmas[index - 1];
    sigma_to_alpha_sigma_t(sigma_t, &sigma_t, &alpha_t);
    sigma_to_alpha_sigma_t(sigma_s0, &sigma_s0, &alpha_s0);
    sigma_to_alpha_sigma_t(sigma_s1, &sigma_s1, &alpha_s1);

    rho_t = sigma_t / alpha_t;
    rho_s0 = sigma_s0 / alpha_s0;
    rho_s1 = sigma_s1 / alpha_s1;

    coef_1 = coef_fn(rho_t, rho_s0, rho_s1) -
        coef_fn(rho_s0, rho_s0, rho_s1);
    coef_2 = coef_fn(rho_t, rho_s1, rho_s0) -
        coef_fn(rho_s0, rho_s1, rho_s0);

    size = shape[EA_C] * shape[EA_H] * pitch;
    for (c = 0; c < shape[EA_C]; c++) {
        for (h = 0; h < shape[EA_H]; h++) {
            src = (float *)(input + c * shape[EA_H] * pitch +
                    h * pitch);
            m0 = (float *)((scheduler->output_cache +
                    (scheduler->solver_order - 1) * size) +
                    c * shape[EA_H] * pitch +
                    h * pitch);
            m1 = (float *)((scheduler->output_cache +
                    (scheduler->solver_order - 2) * size) +
                    c * shape[EA_H] * pitch +
                    h * pitch);

            for (w = 0; w < shape[EA_W]; w++) {
                src[w] = alpha_t * (src[w] / alpha_s0 +
                        coef_1 * m0[w] + coef_2 * m1[w]);
            }
        }
    }
}

static int ea_sd_small_scheduler_process(
        ea_sd_small_scheduler_t *scheduler, uint8_t *latents,
        uint8_t *noise_pred, const size_t *shape,
        uint16_t timestep_index, uint32_t pitch)
{
    int rval = 0;
    int lower_order_final = 0;
    int lower_order_second = 0;
    uint32_t size;
    uint32_t i;

    do {
        RVAL_ASSERT(scheduler != NULL);
        RVAL_ASSERT(latents != NULL);
        RVAL_ASSERT(noise_pred != NULL);
        RVAL_ASSERT(shape != NULL);

        if (timestep_index == scheduler->num_inf_timestep - 1 &&
                scheduler->num_inf_timestep < 15) {
            lower_order_final = 1;
        }
        if (timestep_index == scheduler->num_inf_timestep - 2 &&
                scheduler->num_inf_timestep < 15) {
            lower_order_second = 1;
        }
        size = shape[EA_C] * shape[EA_H] * pitch;
        for (i = 0; i < scheduler->solver_order - 1; i++) {
            memcpy(scheduler->output_cache + i * size,
                    scheduler->output_cache + (i + 1) * size,
                    size);
        }
        memcpy(scheduler->output_cache + size *
                (scheduler->solver_order - 1), noise_pred, size);
        if (scheduler->solver_order == 1 ||
                lower_order_final == 1 ||
                scheduler->lower_order_num < 1) {
            deis_first_order_update(scheduler, latents, noise_pred, timestep_index,
                    shape, pitch);
        } else if (scheduler->solver_order == 2 ||
                lower_order_second == 1 ||
                scheduler->lower_order_num < 2) {
            deis_second_order_update(scheduler, latents, timestep_index, shape, pitch);
        } else {
            EA_LOG_ERROR("only support solver_order less or equal to 2.");
            rval = -1;
        }
        if (scheduler->lower_order_num < scheduler->solver_order) {
            scheduler->lower_order_num++;
        }
    } while (0);

    return rval;
}

static void ea_sd_small_scheduler_deinit(
        ea_sd_small_scheduler_t *scheduler)
{
    if (scheduler != NULL) {
        if (scheduler->betas != NULL) {
            free(scheduler->betas);
            scheduler->betas = NULL;
        }
        if (scheduler->alphas != NULL) {
            free(scheduler->alphas);
            scheduler->alphas = NULL;
        }
        if (scheduler->alphas_cumprod != NULL) {
            free(scheduler->alphas_cumprod);
            scheduler->alphas_cumprod = NULL;
        }
        if (scheduler->alpha_t != NULL) {
            free(scheduler->alpha_t);
            scheduler->alpha_t = NULL;
        }
        if (scheduler->sigma_t != NULL) {
            free(scheduler->sigma_t);
            scheduler->sigma_t = NULL;
        }
        if (scheduler->lambda_t != NULL) {
            free(scheduler->lambda_t);
            scheduler->lambda_t = NULL;
        }
        if (scheduler->sigmas != NULL) {
            free(scheduler->sigmas);
            scheduler->sigmas = NULL;
        }
        if (scheduler->timesteps != NULL) {
            free(scheduler->timesteps);
            scheduler->timesteps = NULL;
        }
        free(scheduler);
        scheduler = NULL;
    }
}

static ea_sd_small_vae_t *
ea_sd_small_vae_init(ea_sd_small_vae_params_t *params)
{
    int rval = 0;

    ea_sd_small_vae_t *vae = NULL;
    ea_net_params_t net_params;

    do {
        vae = (ea_sd_small_vae_t *)
            malloc(sizeof(ea_sd_small_vae_t));
        RVAL_ASSERT(vae != NULL);
        memset(vae, 0, sizeof(*vae));
        memset(&net_params, 0, sizeof(ea_net_params_t));
        vae->net = ea_net_new(&net_params);
        RVAL_ASSERT(vae->net != NULL);

        RVAL_OK(ea_net_config_input(vae->net, params->input_name));
        RVAL_OK(ea_net_config_output(vae->net, params->output_name));
        RVAL_OK(ea_net_load(vae->net, EA_NET_LOAD_FILE,
                    (void *)params->model_path, 1));

        vae->input_tensor = ea_net_input(vae->net, params->input_name);
        RVAL_ASSERT(vae->input_tensor != NULL);

        vae->output_tensor = ea_net_output(vae->net, params->output_name);
        RVAL_ASSERT(vae->output_tensor != NULL);
        snprintf(vae->output_name, EA_SD_SMALL_MAX_STR_LEN,
                "%s", params->output_name);
        snprintf(vae->input_name, EA_SD_SMALL_MAX_STR_LEN,
                "%s", params->output_name);
    } while(0);

    if (rval < 0) {
        if (vae != NULL) {
            if (vae->net != NULL) {
                ea_net_free(vae->net);
                vae->net = NULL;
            }
            free(vae);
            vae = NULL;
        }
    }

    return vae;
}

static int ea_sd_small_vae_process(ea_sd_small_vae_t *vae)
{
    int rval = 0;

    do {
        RVAL_OK(ea_net_forward(vae->net, 1));
    } while (0);

    return rval;
}

static void ea_sd_small_vae_deinit(ea_sd_small_vae_t *vae)
{
    if (vae != NULL) {
        if (vae->net != NULL) {
            ea_net_free(vae->net);
            vae->net = NULL;
        }
        free(vae);
    }
}

#define PI 3.141592654
static double gaussrand()
{
    static double u, v;
    static int phase = 0;
    double z;

    if(phase == 0) {
        u = (double)rand() / (RAND_MAX+1.0);
        v = (double)rand() / (RAND_MAX+1.0);
        z = sqrt(-2.0 *log(u)) * sin(2.0 *PI * v);
    } else {
        z = sqrt(-2.0 *log(u)) * cos(2.0 * PI *v);
    }

    phase = 1 - phase;

    return z;
}

static int generate_gaussnoise(long seed, const size_t *shape,
        uint32_t pitch, uint8_t *data)
{
    int rval = 0;
    size_t c, h, w;
    float *tmp = NULL;

    do {
        if (seed < 0) {
            srand(time(NULL));
        } else {
            srand(seed);
        }
        for (c = 0; c < shape[EA_C]; c++) {
            for (h = 0; h < shape[EA_H]; h++) {
                tmp = (float *)(data + c * shape[EA_H] * pitch +
                        h * pitch);
                for (w = 0; w < shape[EA_W]; w++) {
                    tmp[w] = gaussrand();
                }
            }
        }
    } while (0);

    return rval;
}

ea_sd_small_ctx_t *ea_sd_small_init(ea_sd_small_params_t *params)
{
    int rval = 0;
    ea_sd_small_ctx_t *ctx = NULL;
    const size_t *shape = NULL;
    uint32_t size = 0;
    uint32_t pitch = 0;
    const ea_data_format_t *image_data_format = NULL;

    do {
        RVAL_ASSERT(params != NULL);
        ctx = (ea_sd_small_ctx_t *)malloc(sizeof(ea_sd_small_ctx_t));
        RVAL_ASSERT(ctx != NULL);
        memset(ctx, 0, sizeof(ea_sd_small_ctx_t));

        ctx->encoder = ea_sd_small_encoder_init(params->encoder_params);
        RVAL_ASSERT(ctx->encoder != NULL);
        ctx->unet = ea_sd_small_unet_init(params->unet_params);
        RVAL_ASSERT(ctx->unet != NULL);
        ctx->scheduler = ea_sd_small_scheduler_init(params->scheduler_params);
        RVAL_ASSERT(ctx->scheduler != NULL);
        ctx->vae = ea_sd_small_vae_init(params->vae_params);
        RVAL_ASSERT(ctx->vae != NULL);
        ctx->num_timestep = params->num_timestep;
        ctx->timesteps = ctx->scheduler->timesteps;
        RVAL_ASSERT(ctx->encoder->input_tensor != NULL);
        ctx->input_info.name = ctx->encoder->input_name;
        shape = ea_tensor_shape(ctx->encoder->input_tensor);
        ctx->input_info.shape[EA_N] = shape[EA_N];
        ctx->input_info.shape[EA_C] = shape[EA_C];
        ctx->input_info.shape[EA_H] = shape[EA_H];
        ctx->input_info.shape[EA_W] = shape[EA_W];
        ctx->input_info.dtype = ea_tensor_dtype(ctx->encoder->input_tensor);
        image_data_format =
            ea_tensor_data_format(ctx->encoder->input_tensor);
        ctx->input_info.data_format.sign = image_data_format->sign;
        ctx->input_info.data_format.datasize = image_data_format->datasize;
        ctx->input_info.data_format.exp_offset = image_data_format->exp_offset;
        ctx->input_info.data_format.exp_bits = image_data_format->exp_bits;
        ctx->input_info.pitch =
            ea_tensor_pitch(ctx->encoder->input_tensor);

        RVAL_ASSERT(ctx->vae->output_tensor != NULL);
        ctx->output_info.name = ctx->vae->output_name;
        shape = ea_tensor_shape(ctx->vae->output_tensor);
        ctx->output_info.shape[EA_N] = shape[EA_N];
        ctx->output_info.shape[EA_C] = shape[EA_C];
        ctx->output_info.shape[EA_H] = shape[EA_H];
        ctx->output_info.shape[EA_W] = shape[EA_W];
        ctx->output_info.dtype = ea_tensor_dtype(ctx->vae->output_tensor);
        image_data_format = ea_tensor_data_format(ctx->vae->output_tensor);
        ctx->output_info.data_format.sign = image_data_format->sign;
        ctx->output_info.data_format.datasize = image_data_format->datasize;
        ctx->output_info.data_format.exp_offset = image_data_format->exp_offset;
        ctx->output_info.data_format.exp_bits = image_data_format->exp_bits;
        ctx->output_info.pitch =
            ea_tensor_pitch(ctx->vae->output_tensor);
        shape = ea_tensor_shape(ctx->unet->output_tensor);
        pitch = ea_tensor_pitch(ctx->unet->output_tensor);
        size = shape[EA_C] * shape[EA_H] * pitch;

        ctx->scheduler->solver_order = 2;
        ctx->scheduler->output_cache = (uint8_t *)malloc(sizeof(uint8_t) *
                ctx->scheduler->solver_order * size);
        RVAL_ASSERT(ctx->scheduler->output_cache);
        ea_net_update_input(ctx->unet->net, ctx->unet->input_name[1],
                ctx->encoder->output_tensor);
        EA_LOG_SET_LOCAL(params->log_level);

    } while (0);

    if (rval < 0) {
        if (ctx != NULL) {
            if (ctx->encoder != NULL) {
                ea_sd_small_encoder_deinit(ctx->encoder);
            }
            if (ctx->unet != NULL) {
                ea_sd_small_unet_deinit(ctx->unet);
            }
            if (ctx->scheduler != NULL) {
                if (ctx->scheduler->output_cache) {
                    free(ctx->scheduler->output_cache);
                    ctx->scheduler->output_cache = NULL;
                }
                ea_sd_small_scheduler_deinit(ctx->scheduler);
            }
            if (ctx->vae != NULL) {
                ea_sd_small_vae_deinit(ctx->vae);
            }

            free(ctx);
            ctx = NULL;
        }
    }

    return ctx;
}

int ea_sd_small_inf(ea_sd_small_ctx_t *ctx,
        ea_tensor_t *tokens, ea_tensor_t *image)
{
    int rval = 0;
    const size_t *shape = NULL;
    uint8_t *latents = NULL;
    uint32_t unet_out_size = 0;
    uint32_t unet_out_pitch = 0;
    int16_t *timestep = NULL;
    uint8_t *noise_pred = NULL;
    uint8_t *vae_input = NULL;
    uint32_t i = 0;
    uint8_t *sample = NULL;
    uint32_t unet_input2_pitch = 0;
    uint32_t unet_input0_pitch = 0;
    uint32_t unet_input0_size = 0;
    ea_tensor_t *input_tensor = NULL;
    ea_tensor_t *output_tensor = NULL;
    float *tmp = NULL;

    do {
        RVAL_ASSERT(ctx != NULL);
        RVAL_ASSERT(image != NULL);
        RVAL_ASSERT(tokens != NULL);

        input_tensor = ea_tensor_new_from_other(tokens, 0);
        RVAL_ASSERT(input_tensor != NULL);
        output_tensor = ea_tensor_new_from_other(image, 0);
        RVAL_ASSERT(output_tensor != NULL);
        RVAL_OK(ea_tensor_sync_cache(input_tensor, EA_CPU, EA_VP));
        RVAL_OK(ea_net_update_input(ctx->encoder->net,
                    ctx->encoder->input_name, input_tensor));
        RVAL_OK(ea_sd_small_encoder_process(ctx->encoder));
        ea_tensor_free(input_tensor);
        sample = ctx->unet->sample;
        latents = (uint8_t *)ea_tensor_data(ctx->unet->input_tensor[0]);

        unet_out_pitch = ea_tensor_pitch(ctx->unet->output_tensor);
        shape = ea_tensor_shape(ctx->unet->output_tensor);
        unet_out_size = shape[EA_C] * shape[EA_H] * unet_out_pitch;

        unet_input0_pitch = ea_tensor_pitch(ctx->unet->input_tensor[0]);
        unet_input0_size = shape[EA_C] * shape[EA_H] * unet_input0_pitch;

        noise_pred = (uint8_t *)ea_tensor_data(ctx->unet->output_tensor);
        noise_pred = noise_pred + unet_out_size;
        ctx->scheduler->lower_order_num = 0;

        for (i = 0; i < ctx->num_timestep; i++)
        {
            if (i == 0) {
                generate_gaussnoise(ctx->seed, shape, unet_out_pitch, sample);
                fp32_to_fp16((float *)sample, (__fp16 *)latents,
                        ctx->unet->sample_size / sizeof(float));
            }
            memcpy(latents + unet_input0_size, latents, unet_input0_size);
            ea_tensor_sync_cache(ctx->unet->input_tensor[0], EA_CPU, EA_VP);
            timestep = (int16_t *)ea_tensor_data(ctx->unet->input_tensor[2]);
            unet_input2_pitch = ea_tensor_pitch(ctx->unet->input_tensor[2]);
            *timestep = (int16_t)ctx->timesteps[i];
            *(timestep + unet_input2_pitch / sizeof(int16_t)) =
                (int16_t)ctx->timesteps[i];
            ea_tensor_sync_cache(ctx->unet->input_tensor[2], EA_CPU, EA_VP);
            ea_sd_small_unet_process(ctx->unet);
            ea_sd_small_scheduler_process(ctx->scheduler, sample,
                    noise_pred, shape, i, unet_out_pitch);
            if (i == ctx->num_timestep - 1) {
                break;
            } else {
                fp32_to_fp16((float *)sample, (__fp16 *)latents,
                        ctx->unet->sample_size / sizeof(float));
            }
        }

        for (uint32_t i = 0; i < shape[EA_C]; i++) {
            for (uint32_t j = 0; j < shape[EA_H]; j++) {
                tmp = (float *)(sample + i * shape[EA_H] * unet_out_pitch
                        + j * unet_out_pitch);
                for (uint32_t k = 0; k < shape[EA_W]; k++) {
                    tmp[k] = tmp[k] / 0.18215;
                }
            }
        }

        vae_input = (uint8_t *)ea_tensor_data(ctx->vae->input_tensor);
        fp32_to_fp16((float *)sample, (__fp16 *)vae_input,
                ctx->unet->sample_size / sizeof(float));
        ea_tensor_sync_cache(ctx->vae->input_tensor, EA_CPU, EA_VP);

        ea_net_update_output(ctx->vae->net, ctx->vae->output_name, output_tensor);
        ea_sd_small_vae_process(ctx->vae);
        ea_tensor_sync_cache(output_tensor, EA_VP, EA_CPU);
        ea_tensor_free(output_tensor);
    } while (0);

    return rval;
}

void ea_sd_small_deinit(ea_sd_small_ctx_t *ctx)
{
    if (ctx != NULL) {
        if (ctx->encoder != NULL) {
            ea_sd_small_encoder_deinit(ctx->encoder);
        }
        if (ctx->unet != NULL) {
            ea_sd_small_unet_deinit(ctx->unet);
        }
        if (ctx->vae != NULL) {
            ea_sd_small_vae_deinit(ctx->vae);
        }
        if (ctx->scheduler != NULL) {
            if (ctx->scheduler->output_cache) {
                free(ctx->scheduler->output_cache);
                ctx->scheduler->output_cache = NULL;
            }
            ea_sd_small_scheduler_deinit(ctx->scheduler);
        }
        free(ctx);
    }
}

