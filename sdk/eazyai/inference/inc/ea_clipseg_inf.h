/*******************************************************************************
 * ea_clipseg_inf.h
 *
 * History:
 *  2024/10/24  - [Ying-Jie Xue] created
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


#ifndef _EA_CLIPSEG_INF_H_
#define _EA_CLIPSEG_INF_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <eazyai.h>

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

/*!
 * The structure to represents the CLIPSeg image segmention network init params.
 */
typedef struct ea_clipseg_image_params_s {
	const char *model_path;				/*!< A pointer which represents the CLIPSeg image segment network path. */
	int disable_output_fp16_2_fp32;		/*!< Disable output float32 data from float16 data on non-float32 CVflow ARCH. Default is enable. */
	uint32_t nvp_affinity;				/*!< The bitmap to set NVP affinity for multi-core CVflow platform. */
										/*!< Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... */
										/*!< If nvp_affinity is 0, the network will run on a NVP automatically. */
										/*!< If nvp_affinity is not 0, the network will always run on this NVP corresponding to the bit position. */
	int log_level;						/*!< Set the global log level in the CLIPSeg image segment network Lib. */
	uint32_t max_batch_num;				/*!< The maximum number of batches to load the CLIPSeg image segment network. */
} ea_clipseg_image_params_t;

/*!
 * The structure to represents the CLIPSeg decoder network init params.
 */
typedef struct ea_clipseg_decoder_params_s {
	const char *model_path;			/*!< A pointer which represents the CLIPSeg decoder network path. */
	int disable_output_fp16_2_fp32;	/*!< Disable output float32 data from float16 data on non-float32 CVflow ARCH. Default is enable. */
	uint32_t nvp_affinity;			/*!< The bitmap to set NVP affinity for multi-core CVflow platform. */
									/*!< Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... */
									/*!< If nvp_affinity is 0, the network will run on a NVP automatically. */
									/*!< If nvp_affinity is not 0, the network will always run on this NVP corresponding to the bit position. */
	int log_level;					/*!< Set the global log level in the CLIPSeg decoder network Lib. */
	uint32_t max_batch_num;			/*!< The maximum number of batches to load the CLIPSeg image segment network. */
} ea_clipseg_decoder_params_t;

/*!
 * Tensor message which represent a CLIPSeg network port.
 *
 */
typedef struct ea_clipseg_port_msg_s {
	char name[128];					/*!< tensor name which represent a CLIPSeg network port. */
	ea_data_type_t dtype;			/*!< the data type of a tensor. */
	ea_data_format_t data_format;	/*!< data format of a tensor */
	size_t shape[EA_DIM];			/*!< shape of a tensor, order of arrangement: NCHW */
	size_t pitch;					/*!< byte step of a row */
} ea_clipseg_port_msg_t;

/*!
 * The instance of ea_clipseg_image_enc_t is an object which represents a piece of memory holding a multidimensional array data.
 * The structure to represents the CLIPSeg Image segment network info.
 *
 */
typedef struct ea_clipseg_image_enc_s {
	ea_net_t *net;					/*!< A pointer which represents the CLIPSeg Image segment network. */
	ea_clipseg_port_msg_t *in_info;	/*!< Input tensor message which represent the CLIPSeg Image segment network.
									Users can create input tensor based on this information. */
	ea_clipseg_port_msg_t *out_info;/*!< Output tensor message which represent the CLIPSeg Image segment network.
									Users can create output tensor based on this information. */
	uint64_t inf_vp_time;			/*!< An unsigned long integer represents the inference time for VP to execute the network every time. Unit: us. */
} ea_clipseg_image_enc_t;

/*!
 * The structure to represents the CLIPSeg decoder network info.
 */
typedef struct ea_clipseg_decoder_s {
	ea_net_t *net;					/*!< A pointer which represents the CLIPSeg decoder network. */
	ea_clipseg_port_msg_t *in_info;	/*!< Token input tensor message which represent the CLIPSeg Image encoder network.
									Users can create input tensor based on this information. */
	ea_clipseg_port_msg_t *out_info;/*!< text features output tensor message which represent the CLIPSeg Image encoder network.
									Users can create output tensor based on this information. */
	uint64_t inf_vp_time;			/*!< An unsigned long integer represents the inference time for VP to execute the network every time. Unit: us. */
} ea_clipseg_decoder_t;

/*!
 * @brief The information of one model input or output port, it requires users to maintain input and output information based on the model.
 */
typedef struct ea_clipseg_port_s {
	char port_name[128];		/*!< Name of port. */
	ea_tensor_t *port;			/*!< A pointer to represent the tensor which shares the input or output data. */
} ea_clipseg_port_t;

/*! @} */ // End of eazyai-inf-helper

/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function of CLIPSeg image segment network.
 *
 * @param params The structure to represents the CLIPSeg image segment network init params.
 *
 * @return ea_clipseg_image_enc_t * A pointer of the structure which holds the CLIPSeg image segment model.
 */
AMBA_API ea_clipseg_image_enc_t *ea_clipseg_image_enc_init(const ea_clipseg_image_params_t *params);

/*!
 * The inference function of CLIPSeg image segment network.
 *
 * @param ctx A pointer of the structure to represents the CLIPSeg Image segment network info.
 * @param input A pointer which represents the CLIPSeg Image segment input tensor.
 * @param output A pointer which represents the CLIPSeg Image segment output tensor.
 * @param batch_num The current number of batches in the CLIPSeg Image segment network inference,
 *					It should be less than the maximum number of batches and greater than 0.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_clipseg_image_enc_inf(ea_clipseg_image_enc_t *ctx, ea_clipseg_port_t *input, ea_clipseg_port_t *output, uint32_t batch_num);

/*!
 * The recovery function of CLIPSeg image segment network.
 *
 * @param ctx The structure to represents the CLIPSeg Image segment network info.
 *
 */
AMBA_API void ea_clipseg_image_enc_deinit(ea_clipseg_image_enc_t *ctx);

/*!
 * The initialization function of CLIPSeg decoder network.
 *
 * @param params The structure to represents the CLIPSeg decoder network init params.
 *
 * @return ea_clipseg_decoder_t * A pointer of the structure which holds the CLIPSeg decoder model.
 */
AMBA_API ea_clipseg_decoder_t *ea_clipseg_decoder_init(ea_clipseg_decoder_params_t *params);

/*!
 * The inference function of CLIPSeg decoder network.
 *
 * @param ctx The structure to represents the CLIPSeg decoder network info.
 * @param input A pointer which represents the CLIPSeg decoder input tensor.
 * @param output A pointer which represents the CLIPSeg decoder output tensor.
 * @param batch_num The current number of batches in the CLIPSeg decoder network inference,
 *					It should be less than the maximum number of batches and greater than 0.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_clipseg_decoder_inf(ea_clipseg_decoder_t *ctx, ea_clipseg_port_t *input, ea_clipseg_port_t *output, uint32_t batch_num);

/*!
 * The recovery function of CLIPSeg decoder network.
 *
 * @param ctx The structure to represents the CLIPSeg decoder network info.
 *
 */
AMBA_API void ea_clipseg_decoder_deinit(ea_clipseg_decoder_t *ctx);

/*! @} */ // End of eazyai-inf-details

#ifdef __cplusplus
}
#endif

#endif
