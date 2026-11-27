/*******************************************************************************
 * ea_semantic_seg_inf.h
 *
 * History:
 *    2024/11/25  - [Qiangqiang Zhang] created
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


#ifndef _EA_SEMANTIC_SEG_INF_H_
#define _EA_SEMANTIC_SEG_INF_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "eazyai.h"

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

#ifndef EA_SEMANTIC_SEG_MAX_STR_LEN
#define EA_SEMANTIC_SEG_MAX_STR_LEN			(128)		/*!< The maximum length of string. */
#endif

/*!
 * The input parameters for semantic segmentation.
 */
typedef struct ea_semantic_seg_params_s {
	char *input_name;					/*!< The input name of network. */
	char *output_name;					/*!< The output name of network. */
	char *model_path;					/*!< The pointer which represents the path of model. */

	int log_level;						/*!< The log level. */
} ea_semantic_seg_params_t;

/*!
 * The port information of network.
 */
typedef struct ea_semantic_seg_port_info_s {
	char name[EA_SEMANTIC_SEG_MAX_STR_LEN];	/*!< The port name of network. */
	ea_data_type_t data_type;				/*!< The data type of port, such as: EA_U8/EA_OTHER_8BIT. */
	ea_data_format_t data_format;			/*!< The data format of port, such as: 0,0,0,0. */
	size_t shape[EA_DIM];					/*!< The shape of port, the order is: NCHW. */
	size_t pitch;							/*!< The bytes.*/
} ea_semantic_seg_port_info_t;

/*!
 * The context for semantic segmentation.
 */
typedef struct ea_semantic_seg_s {
	ea_net_t *net;								/*!< The pointer which represents the network. */
	ea_semantic_seg_port_info_t input_info;		/*!< The input information of network. */
	ea_semantic_seg_port_info_t output_info;	/*!< The output information of network. */

	uint32_t log_level;							/*!< The log level. */
} ea_semantic_seg_t;

/*! @} */ // End of eazyai-inf-helper


/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function for semantic segmentation.
 *
 * @param params The pointer to the structure representing ea_semantic_seg_params_t.
 *
 * @return ea_semantic_seg_t * The pointer which represents the context of semantic segmentation.
 * NULL will be returned if failed.
 */
AMBA_API ea_semantic_seg_t *ea_semantic_seg_init(ea_semantic_seg_params_t *params);

/*!
 * The deinitialize function for semantic segmentation.
 *
 * @param semantic_seg_ctx The pointer to the context of semantic segmentation.
 *
 */
AMBA_API void ea_semantic_seg_deinit(ea_semantic_seg_t *semantic_seg_ctx);

/*!
 * The inference function for semantic segmentation.
 *
 * @param semantic_seg_ctx The pointer to the context of semantic segmentation.
 * @param input_tensor A pointer which represents a input tensor of network.
 * @param output_tensor A pointer which represents a output tensor of network.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_semantic_seg_inf(ea_semantic_seg_t *semantic_seg_ctx, ea_tensor_t *input_tensor, ea_tensor_t *output_tensor);

/*! @} */ // End of eazyai-inf-details


#ifdef __cplusplus
}
#endif

#endif

