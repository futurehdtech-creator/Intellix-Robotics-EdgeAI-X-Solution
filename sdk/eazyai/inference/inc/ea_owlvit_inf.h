/*******************************************************************************
 * ea_owlvit_inf.h
 *
 * History:
 *  2024/04/29  - [Ying-Jie Xue] created
 *  2025/06/25  - [Ying-Jie Xue] modified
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


#ifndef _EA_OWLVIT_INF_H_
#define _EA_OWLVIT_INF_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <eazyai.h>

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

#define EA_OWLVIT_TEXT_EMBEDDING_HEIGHT  (49408)

/*!
 * @brief OWLViT image encoder network initialization parameters
 */
typedef struct ea_owlvit_image_params_s {
	const char *model_path;			/*!< Path to the OWLViT image encoder model file */
	const char *pixel_in_name;		/*!< Name of the image input tensor in the network */
	const char *embeds_out_name;	/*!< Name of the image embedding features output tensor */
	const char *boxes_out_name;		/*!< Name of the bounding boxes output tensor, only used when disable_bbox_graph is 0 */
	uint8_t disable_bbox_graph;		/*!< Flag to control bbox graph section transfer to predictor.
										When set to 1, the bbox graph part has been moved to predictor and boxes_out_name is ignored.
										Compatible with OWLv2 and v1 models. For compatibility with previous versions only. */
	int log_level;					/*!< Log level for the image encoder network library */
	uint32_t max_batch_num;			/*!< Maximum batch size for loading the network */
} ea_owlvit_image_params_t;

/*!
 * @brief OWLViT text encoder network initialization parameters
 */
typedef struct ea_owlvit_text_params_s {
	const char *model_path;					/*!< Path to the OWLViT text encoder model file */
	const char *token_embed_weight_path;	/*!< Path to the token embedding weight file (float32 format bin file) */
	const char *token_in_name;				/*!< Name of the text token input tensor in the network */
	const char *att_mask_in_name;			/*!< Name of the attention mask input tensor in the network */
	const char *token_embed_in_name;		/*!< Name of the token embedding input tensor in the network */
	const char *text_features_out_name;		/*!< Name of the text features output tensor in the network */
	int log_level;							/*!< Log level for the text encoder network library */
	uint32_t max_batch_num;					/*!< Maximum batch size for loading the network */
} ea_owlvit_text_params_t;

/*!
 * @brief OWLViT predictor network initialization parameters
 */
typedef struct ea_owlvit_nms_params_s {
	const char *model_path;					/*!< Path to the OWLViT predictor model file */
	const char *image_embeds_in_name;		/*!< Name of the image embedding features input tensor in the network */
	const char *token_in_name;				/*!< Name of the text token index input tensor in the network */
	const char *text_features_in_name;		/*!< Name of the text features input tensor in the network */
	const char *logits_out_name;			/*!< Name of the logits output tensor in the network */
	const char *boxes_out_name;				/*!< Name of the bounding boxes output tensor in the network, only used when enable_bbox_graph is 1. */
	uint8_t enable_bbox_graph;				/*!< Flag to control bbox graph section transfer to predictor.
												When set to 1, the bbox graph part has been moved to predictor and boxes_out_name takes effect.
												Compatible with OWLv2 and v1 models. For compatibility with previous versions only. */
	int log_level;							/*!< Log level for the predictor network library */
} ea_owlvit_nms_params_t;

/*!
 * @brief Tensor message structure representing a OWLViT network port
 *
 * This structure contains metadata information about a tensor port in the OWLViT network,
 * including its name, data type, format, shape, and memory layout details.
 */
typedef struct ea_owlvit_port_msg_s {
	char name[128];					/*!< Name of the tensor representing the OWLViT network port */
	ea_data_type_t dtype;			/*!< Data type of the tensor */
	ea_data_format_t data_format;	/*!< Data format of the tensor */
	size_t shape[EA_DIM];			/*!< Shape of the tensor in NCHW order: [batch, channels, height, width] */
	size_t pitch;					/*!< Byte stride between consecutive rows in the tensor */
} ea_owlvit_port_msg_t;

/*!
 * @brief Structure representing the OWLViT image encoder network information
 */
typedef struct ea_owlvit_image_enc_s {
	ea_net_t *net;					/*!< Pointer to the OWLViT image encoder network */
	ea_owlvit_port_msg_t *in_info;	/*!< Input tensor metadata info for the OWLViT image encoder network.
											Used to create input tensors with proper specifications */
	ea_owlvit_port_msg_t *out_info;	/*!< Output tensor metadata info for the OWLViT image encoder network.
											Used to create output tensors with proper specifications */
	uint64_t inf_vp_time;			/*!< Inference time for VP to execute the network (microseconds) */
} ea_owlvit_image_enc_t;

/*!
 * @brief Structure representing the OWLViT text encoder network information
 */
typedef struct ea_owlvit_text_enc_s {
	ea_net_t *net;							/*!< Pointer to the OWLViT text encoder network */
	ea_tensor_t *att_mask_in_tensor;		/*!< Attention mask input tensor for the OWLViT text encoder.
											Internal implementation detail - users need not manage this */
	ea_tensor_t *token_embed_in_tensor;		/*!< Token embedding input tensor for the OWLViT text encoder.
											Internal implementation detail - users need not manage this */
	ea_tensor_t *token_embed_weight;		/*!< Token embedding weight tensor for the OWLViT text encoder.
											Internal implementation detail - users need not manage this */

	ea_owlvit_port_msg_t *in_info;			/*!< Input tensor metadata info for the OWLViT text encoder network.
											Used to create input tensors with proper specifications */
	ea_owlvit_port_msg_t *out_info;			/*!< Output tensor metadata info for the OWLViT text encoder network.
											Used to create output tensors with proper specifications */
	uint64_t inf_vp_time;					/*!< Inference time for VP to execute the network (microseconds) */
} ea_owlvit_text_enc_t;

/*!
 * @brief Structure representing the OWLViT predictor network information
 */
typedef struct ea_owlvit_nms_s {
	ea_net_t *net;					/*!< Pointer to the OWLViT predictor network */
	ea_owlvit_port_msg_t *in_info;	/*!< Input tensor metadata info for the OWLViT predictor network.
										Used to create input tensors with proper specifications */
	ea_owlvit_port_msg_t *out_info;	/*!< Output tensor metadata info for the OWLViT predictor network.
										Used to create output tensors with proper specifications */
	uint64_t inf_vp_time;			/*!< Inference time for VP to execute the network (microseconds) */
} ea_owlvit_nms_t;

/*!
 * @brief Structure representing a model input or output port
 *
 * This structure encapsulates the port name and tensor pointer for a single
 * input or output port of an OWLViT model. Users are responsible for
 * maintaining the input and output information based on their specific model
 * configuration.
 */
typedef struct ea_owlvit_port_s {
	char port_name[128];		/*!< Port name identifier */
	ea_tensor_t *port;			/*!< Pointer to the tensor containing input/output data */
} ea_owlvit_port_t;

/*! @} */ // End of eazyai-inf-helper


/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * @brief Initializes the OWLViT image encoder network
 *
 * Creates and configures an OWLViT image encoder network instance with the specified
 * parameters. This function allocates memory for the network context and loads the
 * model from the provided path.
 *
 * @param params Pointer to the OWLViT image encoder initialization parameters
 *
 * @return Pointer to the initialized OWLViT image encoder context structure.
 *         Returns NULL if initialization fails.
 *
 * @note The caller is responsible for freeing the returned context using
 *       ea_owlvit_image_enc_deinit() when no longer needed.
 */
AMBA_API ea_owlvit_image_enc_t *ea_owlvit_image_enc_init(ea_owlvit_image_params_t *params);

/*!
 * @brief Performs inference on the OWLViT image encoder network
 *
 * Executes the forward pass of the OWLViT image encoder network to process input
 * image data and generate corresponding embeddings and bboxes.
 * @note When using ea_owlvit_image_enc_init_extra(), the ONNX model requires the bbox graph section
 *       to be transferred to the predictor section. This interface exclusively stores embeddings.
 *
 * @param ctx Pointer to the OWLViT image encoder context structure
 * @param input Pointer to the input tensor containing image data
 * @param output Pointer to the output tensor for storing embeddings and bboxes.
 * @param batch_num Number of batches to process (must be > 0 and <= max_batch_num)
 *
 * @return int ::EA_SUCCESS on success, ::EA_FAIL on error
 * @note The input tensor should contain preprocessed image data in the format
 *       expected by the OWLViT model. The output tensor will contain both
 *       image embeddings and predicted bounding boxes. Bounding boxes are only generated when using ea_owlvit_image_enc_init().
 *       When using ea_owlvit_image_enc_init_extra(), only embeddings are stored.
 */
AMBA_API int ea_owlvit_image_enc_inf(ea_owlvit_image_enc_t *ctx, ea_owlvit_port_t *input, ea_owlvit_port_t *output, uint32_t batch_num);

/*!
 * @brief Deinitializes and frees the OWLViT image encoder network resources
 *
 * Releases all allocated memory and resources associated with the OWLViT image
 * encoder context, including the network, input/output information structures,
 * and the context itself.
 *
 * @param ctx Pointer to the OWLViT image encoder context structure to deinitialize.
 *            If NULL, the function returns without performing any operations.
 *
 * @note This function is safe to call with a NULL pointer.
 */
AMBA_API void ea_owlvit_image_enc_deinit(ea_owlvit_image_enc_t *ctx);

/*!
 * The initialization function of OWLViT text encoder network.
 *
 * @param params The structure to represents the OWLViT text encoder network init params.
 *
 * @return ea_owlvit_text_enc_t * A pointer of the structure which holds the OWLViT Text encoder model.
 */
AMBA_API ea_owlvit_text_enc_t *ea_owlvit_text_enc_init(ea_owlvit_text_params_t *params);

/*!
 * @brief Performs inference on the OWLViT text encoder network
 *
 * Executes the forward pass of the OWLViT text encoder network to process input
 * text data and generate corresponding text embeddings.
 *
 * @param ctx Pointer to the OWLViT text encoder context structure
 * @param input Pointer to the input tensor containing text data
 * @param output Pointer to the output tensor for storing text embeddings
 * @param batch_num Number of batches to process (must be > 0 and <= max_batch_num)
 *
 * @return int ::EA_SUCCESS on success, ::EA_FAIL on error
 * @note The input tensor should contain preprocessed text data in the format
 *       expected by the OWLViT model. The output tensor will contain the
 *       corresponding text embeddings.
 */
AMBA_API int ea_owlvit_text_enc_inf(ea_owlvit_text_enc_t *ctx, ea_owlvit_port_t *input, ea_owlvit_port_t *output, uint32_t batch_num);

/*!
 * @brief Deinitializes and frees the OWLViT text encoder network resources
 *
 * Releases all allocated memory and resources associated with the OWLViT text
 * encoder context, including the network, input/output information structures,
 * and the context itself.
 *
 * @param ctx Pointer to the OWLViT text encoder context structure to deinitialize.
 *            If NULL, the function returns without performing any operations.
 *
 * @note This function is safe to call with a NULL pointer.
 */
AMBA_API void ea_owlvit_text_enc_deinit(ea_owlvit_text_enc_t *ctx);

/*!
 * @brief Initializes the OWLViT predictor network
 *
 * Creates and configures the OWLViT predictor network for object detection
 * and localization based on the provided parameters.
 *
 * @param params Pointer to the structure containing OWLViT predictor network
 *               initialization parameters
 *
 * @return ea_owlvit_nms_t * Pointer to the initialized OWLViT predictor model
 *                          structure. Returns NULL on failure.
 *
 * @note This function allocates memory for the network context and should be
 *       paired with ea_owlvit_nms_deinit() to prevent memory leaks.
 */
AMBA_API ea_owlvit_nms_t *ea_owlvit_nms_init(ea_owlvit_nms_params_t *params);

/*!
 * @brief Performs inference using the OWLViT predictor network
 *
 * Executes the forward pass through the OWLViT predictor network to generate
 * object detection predictions based on the provided input tensors.
 *
 * @param ctx Pointer to the OWLViT predictor network context structure
 * @param input Pointer to an array of input port structures containing
 *              the input tensors for the predictor network
 * @param output Pointer to an array of output port structures where
 *               the prediction results will be stored
 *
 * @return int Returns ::EA_SUCCESS on successful inference execution,
 *             ::EA_FAIL on error
 *
 * @note The input and output arrays must contain the correct number of
 *       ports as configured during network initialization.
 */
AMBA_API int ea_owlvit_nms_inf(ea_owlvit_nms_t *ctx, ea_owlvit_port_t *input, ea_owlvit_port_t *output);

/*!
 * @brief Deinitializes and frees resources for the OWLViT predictor network
 *
 * Performs cleanup operations for the OWLViT predictor network context,
 * including freeing allocated memory and releasing network resources.
 * This function should be called when the predictor network is no longer
 * needed to prevent memory leaks.
 *
 * @param ctx Pointer to the OWLViT predictor network context structure
 *            to be deinitialized. If NULL, the function returns without
 *            performing any operations.
 *
 * @note This function is the cleanup counterpart to ea_owlvit_nms_init()
 *       and ea_owlvit_nms_init_extra(). Always call this function after
 *       you are done using the predictor network to ensure proper
 *       resource management.
 */
AMBA_API void ea_owlvit_nms_deinit(ea_owlvit_nms_t *ctx);

/*! @} */ // End of eazyai-inf-details
#ifdef __cplusplus
}
#endif

#endif
