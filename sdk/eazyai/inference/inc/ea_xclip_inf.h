/*******************************************************************************
 * ea_xclip_inf.h
 *
 * History:
 *  2025/03/10  - [Ying-Jie Xue] created
 *
 *
 * Copyright (c) 2025 Ambarella International LP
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

#ifndef _EA_XCLIP_INF_H_
#define _EA_XCLIP_INF_H_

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
 * The structure to represents the XCLIP video encoder network init params.
 */
typedef struct ea_xclip_video_params_s {
	const char *model_path;				/*!< A pointer which represents the XCLIP video encoder network path. */
	uint32_t nvp_affinity;				/*!< The bitmap to set NVP affinity for multi-core CVflow platform. */
										/*!< Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... */
										/*!< If nvp_affinity is 0, the network will run on a NVP automatically. */
										/*!< If nvp_affinity is not 0, the network will always run on this NVP corresponding to the bit position. */
	int log_level;						/*!< Set the global log level in the XCLIP video encoder network Lib. */
	uint32_t max_batch_num;				/*!< The maximum number of batches to load the XCLIP video encoder network. */
} ea_xclip_video_params_t;

/*!
 * The structure to represents the XCLIP Text encoder network init params.
 */
typedef struct ea_xclip_text_params_s {
	const char *token_embedded_weight_path;	/*!< A pointer which represents the XCLIP text encoder network token embedded weight path. It should store the data of float32. */
	ea_data_type_t token_embedded_weight_dtype;	/*!< The data type of token embedded weight. Supported data type: float32 or float16. */
	const char *model_path;					/*!< A pointer which represents the XCLIP text encoder network path. */
	uint32_t nvp_affinity;					/*!< The bitmap to set NVP affinity for multi-core CVflow platform. */
											/*!< Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... */
											/*!< If nvp_affinity is 0, the network will run on a NVP automatically. */
											/*!< If nvp_affinity is not 0, the network will always run on this NVP corresponding to the bit position. */
	int log_level;							/*!< Set the global log level in the XCLIP video encoder or XCLIP features matmul network Lib. */
	uint32_t max_batch_num;					/*!< The maximum number of batches to load the XCLIP feature matmul network. */
} ea_xclip_text_params_t;

/*!
 * The structure to represents the XCLIP postprocess network init params.
 */
typedef struct ea_xclip_post_params_s {
	const char *model_path;					/*!< A pointer which represents the XCLIP postprocess network path. */
	int log_level;							/*!< Set the global log level in the XCLIP postprocess network Lib. */
} ea_xclip_post_params_t;

/*!
 * Tensor message which represent a XCLIP network port.
 *
 */
typedef struct ea_xclip_port_msg_s {
	char name[128];					/*!< tensor name which represent a XCLIP network port. */
	ea_data_type_t dtype;			/*!< the data type of a tensor. */
	ea_data_format_t data_format;	/*!< data format of a tensor */
	size_t shape[EA_DIM];			/*!< shape of a tensor, order of arrangement: NCHW */
	size_t pitch;					/*!< byte step of a row */
} ea_xclip_port_msg_t;

/*!
 * The instance of ea_clip_video_enc_t is an object which represents a piece of memory holding a multidimensional array data.
 * The structure to represents the XCLIP video encoder network info.
 *
 */
typedef struct ea_xclip_video_enc_s {
	ea_net_t *net;					/*!< A pointer which represents the XCLIP video encoder network. */
	ea_xclip_port_msg_t *in_info;	/*!< Input tensor message which represent the XCLIP video encoder network.
									Users can create input tensor based on this information. */
	ea_xclip_port_msg_t *out_info;	/*!< Output tensor message which represent the XCLIP video encoder network.
									Users can create output tensor based on this information. */
	uint64_t inf_vp_time;			/*!< An unsigned long integer represents the inference time for VP to execute the network every time. Unit: us. */
} ea_xclip_video_enc_t;

/*!
 * The instance of ea_clip_text_enc_t is an object which represents a piece of memory holding a multidimensional array data.
 * The structure to represents the XCLIP Text encoder network info.
 *
 */
typedef struct ea_xclip_text_enc_s {
	ea_net_t *net;						/*!< A pointer which represents the XCLIP Text encoder network. */
	ea_tensor_t *att_mask;				/*!< A pointer which represents the XCLIP Text encoder attention mask input.
											The XCLIP internal interface is completed, and users do not need relationships. */
	ea_tensor_t *token_embedded;		/*!< A pointer which represents the XCLIP Text encoder tokens embedded.
											The XCLIP internal interface is completed, and users do not need relationships. */
	ea_tensor_t *token_embedded_weight;	/*!< A pointer which represents the XCLIP Text encoder token embedding weight.
											The XCLIP internal interface is completed, and users do not need relationships. */
	ea_xclip_port_msg_t *in_info;		/*!< Input tensor message which represent the XCLIP Text encoder network.
										Users can create input tensor based on this information. */
	ea_xclip_port_msg_t *out_info;		/*!< Output tensor message which represent the XCLIP Text encoder network.
										Users can create output tensor based on this information. */
	uint64_t inf_vp_time;				/*!< An unsigned long integer represents the inference time for VP to execute the network every time. Unit: us. */
} ea_xclip_text_enc_t;

/*!
 * The structure to represents the XCLIP postprocess network info.
 */
typedef struct ea_xclip_post_enc_s {
	ea_net_t *net;					/*!< A pointer which represents the XCLIP postprocess network. */
	ea_xclip_port_msg_t *in_info;	/*!< Token input tensor message which represent the XCLIP Image encoder network.
										Users can create input tensor based on this information. */
	ea_xclip_port_msg_t *out_info;	/*!< text features output tensor message which represent the XCLIP Image encoder network.
										Users can create output tensor based on this information. */
	uint64_t inf_vp_time;			/*!< An unsigned long integer represents the inference time for VP to execute the network every time. Unit: us. */
} ea_xclip_post_enc_t;

/*!
 * @brief The information of model input or output tensor, it requires users to maintain input and output data based on the model.
 */
typedef struct ea_xclip_port_s {
	char port_name[128];			/*!< Name of port. */
	ea_tensor_t *port;				/*!< A pointer to represent the tensor which shares the input or output data. */
} ea_xclip_port_t;

/*! @} */ // End of eazyai-inf-helper

/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function of XCLIP video encoder network.
 *
 * @param params The structure to represents the XCLIP video encoder network init params.
 *
 * @return ea_clip_video_enc_t * A pointer of the structure which holds the XCLIP video encoder model.
 */
AMBA_API ea_xclip_video_enc_t *ea_xclip_video_enc_init(const ea_xclip_video_params_t *params);

/*!
 * The inference function of XCLIP video encoder network.
 *
 * @param ctx A pointer of the structure to represents the XCLIP video encoder network info.
 * @param input A pointer which represents the XCLIP video encoder input tensor.
 * @param output A pointer which represents the XCLIP video encoder output tensor.
 * @param batch_num The current number of batches in the XCLIP video encoder network inference,
 *					It should be less than the maximum number of batches and greater than 0.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_xclip_video_enc_inf(ea_xclip_video_enc_t *ctx, ea_xclip_port_t *input, ea_xclip_port_t *output, uint32_t batch_num);

/*!
 * The recovery function of XCLIP video encoder network.
 *
 * @param ctx The structure to represents the XCLIP video encoder network info.
 *
 */
AMBA_API void ea_xclip_video_enc_deinit(ea_xclip_video_enc_t *ctx);

/*!
 * The initialization function of XCLIP text encoder network.
 *
 * @param params The structure to represents the XCLIP text encoder network init params.
 *
 * @return ea_clip_text_enc_t * A pointer of the structure which holds the XCLIP Text encoder model.
 */
AMBA_API ea_xclip_text_enc_t *ea_xclip_text_enc_init(const ea_xclip_text_params_t *params);

/*!
 * The inference function of XCLIP text encoder network.
 *
 * @param ctx The structure to represents the XCLIP text encoder network info.
 * @param input A pointer which represents the XCLIP text encoder input tensor.
 * @param output A pointer which represents the XCLIP text encoder output tensor.
 * @param batch_num The current number of batches in the XCLIP text encoder network inference,
 *					It should be less than the maximum number of batches and greater than 0.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_xclip_text_enc_inf(ea_xclip_text_enc_t *ctx, ea_xclip_port_t *input, ea_xclip_port_t *output, uint32_t batch_num);

/*!
 * The recovery function of XCLIP text encoder network.
 *
 * @param ctx The structure to represents the XCLIP text encoder network info.
 *
 */
AMBA_API void ea_xclip_text_enc_deinit(ea_xclip_text_enc_t *ctx);

/*!
 * The initialization function of XCLIP postprocess network.
 *
 * @param params The structure to represents the XCLIP postprocess network init params.
 *
 * @return ea_xclip_post_enc_t * A pointer of the structure which holds the XCLIP postprocess model.
 */
AMBA_API ea_xclip_post_enc_t *ea_xclip_post_init(ea_xclip_post_params_t *params);

/*!
 * The inference function of XCLIP postprocess network.
 *
 * @param ctx The structure to represents the XCLIP postprocess network info.
 * @param input A pointer which represents the XCLIP postprocess input tensor.
 * @param output A pointer which represents the XCLIP postprocess output tensor.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_xclip_post_inf(ea_xclip_post_enc_t *ctx, ea_xclip_port_t *input, ea_xclip_port_t *output);

/*!
 * The recovery function of XCLIP postprocess network.
 *
 * @param ctx The structure to represents the XCLIP postprocess network info.
 *
 */
AMBA_API void ea_xclip_post_deinit(ea_xclip_post_enc_t *ctx);

/*! @} */ // End of eazyai-inf-details

#ifdef __cplusplus
}
#endif

#endif
