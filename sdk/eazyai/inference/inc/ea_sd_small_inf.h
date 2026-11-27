/*******************************************************************************
 * ea_sd_small_inf.h
 *
 * History:
 *  2024/09/25  - [Yang Cao] created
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

#ifndef __EA_SD_SMALL_H
#define __EA_SD_SMALL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <eazyai.h>

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

#define EA_SD_SMALL_MAX_STR_LEN 512                    /*!< The max length of string. */

/*!
 * Tensor message which represents a network port.
 */
typedef struct ea_sd_small_port_msg_s {
    char *name;                     /*!< tensor name which represents a network port. */
    ea_data_type_t dtype;           /*!< the data type of a tensor. */
    ea_data_format_t data_format;   /*!< data format of a tensor */
    size_t shape[EA_DIM];           /*!< shape of a tensor, order of arrangement: NCHW */
    size_t pitch;                   /*!< byte step of a row */
} ea_sd_small_port_msg_t;

/*!
 * The structure to represent the parameters of encoder model.
 */
typedef struct ea_sd_small_encoder_params_s {
    char model_path[EA_SD_SMALL_MAX_STR_LEN + 1];  /*!< The path of encoder cavalry binary. */
    const char *input_name;                 /*!< A pointer which represents the input name of encoder model. */
    const char *output_name;                /*!< A pointer which represents the output names of encoder model. */
} ea_sd_small_encoder_params_t;

/*!
 * The structure to represent the parameters of unet model.
 */
typedef struct ea_sd_small_unet_params_s {
    char model_path[EA_SD_SMALL_MAX_STR_LEN + 1];  /*!< The path of unet cavalry binary. */
    const char *input_name[3];     /*!< A pointer array which represents the input names of unet model. */
    const char *output_name;       /*!< A pointer which represents the output name of unet model. */
    float guidance_scale;          /*!< the guidance scale for unet postprocess. */
} ea_sd_small_unet_params_t;

/*!
 * The structure to represents the parameters of vae model.
 */
typedef struct ea_sd_small_vae_params_s {
    char model_path[EA_SD_SMALL_MAX_STR_LEN + 1];  /*!< The path of unet cavalry binary. */
    const char *input_name;                 /*!< A pointer which represents the input name of unet model. */
    const char *output_name;                /*!< A pointer which represents the output name of unet model. */
} ea_sd_small_vae_params_t;


/*!
 * The structure to represents the parameters of scheduler.
 */
typedef struct ea_sd_small_scheduler_params_s {
    float beta_start;                       /*!< The starting value of beta for sheduler. */
    float beta_end;                         /*!< The end value of beta for sheduler. */
    uint32_t max_num_timestep;              /*!< The max number of time steps. */
    uint32_t num_inf_timestep;              /*!< The inference time steps. */
} ea_sd_small_scheduler_params_t;

typedef struct ea_sd_small_encoder_s ea_sd_small_encoder_t;
typedef struct ea_sd_small_unet_s ea_sd_small_unet_t;
typedef struct ea_sd_small_scheduler_s ea_sd_small_scheduler_t;
typedef struct ea_sd_small_vae_s ea_sd_small_vae_t;

/*
 * The structure to represent SD-Small context.
 */
typedef struct ea_sd_small_ctx_s {
    ea_sd_small_encoder_t *encoder;       /*!< A pointer which represents encoder model. */
    ea_sd_small_unet_t *unet;             /*!< A pointer which represents unet model. */
    ea_sd_small_vae_t *vae;               /*!< A pointer which represents vae model. */
    ea_sd_small_scheduler_t *scheduler;   /*!< A pointer which represents scheduler. */
    ea_sd_small_port_msg_t input_info;    /*!< The input info for SD-Small. */
    ea_sd_small_port_msg_t output_info;   /*!< The output info for SD-Small. */
    float *timesteps;                     /*!< A pointer which represents time step. */
    uint32_t num_timestep;                /*!< The number of time step. */
    long seed;                            /*!< The random seed. */
} ea_sd_small_ctx_t;

/*
 * The structure to represent the parameters of SD-Small.
 */
typedef struct ea_sd_small_params_s {
    int log_level;                             /*!< Log level. */
    ea_sd_small_encoder_params_t *encoder_params;  /*!< The parameters of encoder model. */
    ea_sd_small_unet_params_t *unet_params;  /*!< The parameters of unet mdoel. */
    ea_sd_small_scheduler_params_t *scheduler_params;  /*!< The parameters of unet mdoel. */
    ea_sd_small_vae_params_t *vae_params;  /*!< The parameters of vae mdoel. */
    uint32_t num_timestep;          /*!< The number of time step. */
    uint32_t max_num_timestep;      /*!< The max number of time step. */
} ea_sd_small_params_t;

/*! @} */ // End of eazyai-inf-helper

/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function of SD-Small model.
 *
 * @param params The structure to represents initialization parameters of SD-Small.
 *
 * @return ea_sd_small_ctx_t * A pointer of the structure which holds the SD-Small context.
 */
AMBA_API ea_sd_small_ctx_t *ea_sd_small_init(ea_sd_small_params_t *params);

/*!
 * The inference function of SD-Small model.
 *
 * @param ctx A pointer to represents the SD-Small context.
 * @param tokens A pointer to represents the token ID of negative prompt and prompt text as input.
 * @param image A pointer to hold image as output.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_sd_small_inf(ea_sd_small_ctx_t *ctx, ea_tensor_t *tokens,
        ea_tensor_t *image);

/*!
 * The recovery function of SD-Small model.
 *
 * @param ctx A pointer to represents the SD-Small model.
 *
 */
AMBA_API void ea_sd_small_deinit(ea_sd_small_ctx_t *ctx);

/*! @} */ // End of eazyai-inf-details

#ifdef __cplusplus
}
#endif
#endif

