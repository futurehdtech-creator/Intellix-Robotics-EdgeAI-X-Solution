/*******************************************************************************
 * eazyai_clip_inf.h
 *
 * History:
 *  2024/04/09  - [Ying-Jie Xue] created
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


#ifndef _EA_CLIP_INF_H_
#define _EA_CLIP_INF_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <eazyai.h>

typedef struct ea_tensor_s ea_tensor_t;

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

/*!
 * The structure to represents the CLIP image encoder network init params.
 */
typedef struct ea_clip_image_params_s {
	const char *model_path;				/*!< A pointer which represents the CLIP image encoder network path. */
	int disable_output_fp16_2_fp32;		/*!< Disable output float32 data from float16 data on non-float32 CVflow ARCH. Default is enable. */
	uint32_t nvp_affinity;				/*!< The bitmap to set NVP affinity for multi-core CVflow platform. */
										/*!< Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... */
										/*!< If nvp_affinity is 0, the network will run on a NVP automatically. */
										/*!< If nvp_affinity is not 0, the network will always run on this NVP corresponding to the bit position. */
	int log_level;						/*!< Set the global log level in the CLIP image encoder network Lib. */
	uint32_t max_batch_num;				/*!< The maximum number of batches to load the CLIP image encoder network. */
} ea_clip_image_params_t;

/*!
 * The structure to represents the CLIP Text encoder network init params.
 */
typedef struct ea_clip_text_params_s {
	const char *token_embedded_weight_path;	/*!< A pointer which represents the CLIP text encoder network token embedded weight path. It should store the data of float32. */
	const char *model_path;					/*!< A pointer which represents the CLIP text encoder network path. */
	int disable_output_fp16_2_fp32;			/*!< Disable output float32 data from float16 data on non-float32 CVflow ARCH. Default is enable. */
	uint32_t nvp_affinity;					/*!< The bitmap to set NVP affinity for multi-core CVflow platform. */
											/*!< Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... */
											/*!< If nvp_affinity is 0, the network will run on a NVP automatically. */
											/*!< If nvp_affinity is not 0, the network will always run on this NVP corresponding to the bit position. */
	int log_level;							/*!< Set the global log level in the CLIP image encoder or CLIP features matmul network Lib. */
	uint32_t max_batch_num;					/*!< The maximum number of batches to load the CLIP feature matmul network. */
} ea_clip_text_params_t;

/*!
 * Tensor message which represent a CLIP network port.
 *
 */
typedef struct ea_clip_port_msg_s {
	char name[128];					/*!< tensor name which represent a CLIP network port. */
	ea_data_type_t dtype;			/*!< the data type of a tensor. */
	ea_data_format_t data_format;	/*!< data format of a tensor */
	size_t shape[EA_DIM];			/*!< shape of a tensor, order of arrangement: NCHW */
	size_t pitch;					/*!< byte step of a row */
} ea_clip_port_msg_t;

/*!
 * The instance of ea_clip_image_enc_t is an object which represents a piece of memory holding a multidimensional array data.
 * The structure to represents the CLIP Image encoder network info.
 *
 */
typedef struct ea_clip_image_enc_s {
	ea_net_t *net;					/*!< A pointer which represents the CLIP Image encoder network. */
	ea_clip_port_msg_t *in_info;	/*!< Input tensor message which represent the CLIP Image encoder network.
									Users can create input tensor based on this information. */
	ea_clip_port_msg_t *out_info;	/*!< Output tensor message which represent the CLIP Image encoder network.
									Users can create output tensor based on this information. */
	uint64_t inf_vp_time;			/*!< An unsigned long integer represents the inference time for VP to execute the network every time. Unit: us. */
} ea_clip_image_enc_t;

/*!
 * The instance of ea_clip_text_enc_t is an object which represents a piece of memory holding a multidimensional array data.
 * The structure to represents the CLIP Text encoder network info.
 *
 */
typedef struct ea_clip_text_enc_s {
	ea_net_t *net;						/*!< A pointer which represents the CLIP Text encoder network. */
	ea_tensor_t *tokens_embedded;		/*!< A pointer which represents the CLIP Text encoder tokens embedded.
											The CLIP internal interface is completed, and users do not need relationships. */
	ea_tensor_t *token_embedded_weight;	/*!< A pointer which represents the CLIP Text encoder token embedding weight.
											The CLIP internal interface is completed, and users do not need relationships. */
	ea_clip_port_msg_t *in_info;		/*!< Input tensor message which represent the CLIP Text encoder network.
										Users can create input tensor based on this information. */
	ea_clip_port_msg_t *out_info;		/*!< Output tensor message which represent the CLIP Text encoder network.
										Users can create output tensor based on this information. */
	uint64_t inf_vp_time;				/*!< An unsigned long integer represents the inference time for VP to execute the network every time. Unit: us. */
} ea_clip_text_enc_t;

/*!
 * @brief The information of one model input or output port, it requires users to maintain input and output information based on the model.
 */
typedef struct ea_clip_port_s {
	char port_name[128];			/*!< Name of port. */
	ea_tensor_t *port;			/*!< A pointer to represent the tensor which shares the input or output data. */
} ea_clip_port_t;


/*! @} */ // End of eazyai-inf-helper

/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function of CLIP image encoder network.
 *
 * @param params The structure to represents the CLIP image encoder network init params.
 *
 * @return ea_clip_image_enc_t * A pointer of the structure which holds the CLIP image encoder model.
 */
AMBA_API ea_clip_image_enc_t *ea_clip_image_enc_init(const ea_clip_image_params_t *params);

/*!
 * The inference function of CLIP image encoder network.
 *
 * @param ctx A pointer of the structure to represents the CLIP Image encoder network info.
 * @param input A pointer which represents the CLIP Image encoder input tensor.
 * @param output A pointer which represents the CLIP Image encoder output tensor.
 * @param batch_num The current number of batches in the CLIP Image encoder network inference,
 *					It should be less than the maximum number of batches and greater than 0.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_clip_image_enc_inf(ea_clip_image_enc_t *ctx, ea_clip_port_t *input, ea_clip_port_t *output, uint32_t batch_num);

/*!
 * The recovery function of CLIP image encoder network.
 *
 * @param ctx The structure to represents the CLIP Image encoder network info.
 *
 */
AMBA_API void ea_clip_image_enc_deinit(ea_clip_image_enc_t *ctx);

/*!
 * The initialization function of CLIP text encoder network.
 *
 * @param params The structure to represents the CLIP text encoder network init params.
 *
 * @return ea_clip_text_enc_t * A pointer of the structure which holds the CLIP Text encoder model.
 */
AMBA_API ea_clip_text_enc_t *ea_clip_text_enc_init(const ea_clip_text_params_t *params);

/*!
 * The inference function of CLIP text encoder network.
 *
 * @param ctx The structure to represents the CLIP text encoder network info.
 * @param input A pointer which represents the CLIP text encoder input tensor.
 * @param output A pointer which represents the CLIP text encoder output tensor.
 * @param batch_num The current number of batches in the CLIP text encoder network inference,
 *					It should be less than the maximum number of batches and greater than 0.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_clip_text_enc_inf(ea_clip_text_enc_t *ctx, ea_clip_port_t *input, ea_clip_port_t *output, uint32_t batch_num);

/*!
 * The recovery function of CLIP text encoder network.
 *
 * @param ctx The structure to represents the CLIP text encoder network info.
 *
 */
AMBA_API void ea_clip_text_enc_deinit(ea_clip_text_enc_t *ctx);

/*! @} */ // End of eazyai-inf-details

#ifdef __cplusplus
}
#endif

#endif
