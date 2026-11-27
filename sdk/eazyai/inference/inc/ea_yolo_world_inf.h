/*******************************************************************************
 * ea_yolo_world_inf.h
 *
 * History:
 *  2024/07/09  - [Haopeng Wu] created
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


#ifndef _EA_YOLO_WORLD_INF_H_
#define _EA_YOLO_WORLD_INF_H_

#ifdef __cplusplus
extern "C" {
#endif

#define EA_YOLO_WORLD_MAX_OUT_NUM				(100)

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

/*!
 * The structure to represents the yolo world network init params.
 */
typedef struct ea_yolo_world_params_s {
	const char *model_path;				/*!< A pointer which represents the yolo world network path. */
	const char *text_feature_in_name;	/*!< A point which represents text feature input name of the yolo world network. */
	const char *image_in_name;			/*!< A point which represents image input name of the yolo world network. */
	const char *boxes_scores_out_name;	/*!< A point which represents image boxes_scores output name of the yolo world network. */
	int label_num;						/*!< The number of labels in the yolo world network. */
	float conf_threshold;				/*!< The confidence threshold of the yolo world network. */
	float nms_threshold;				/*!< The non-maximum suppression threshold of the yolo world network. */
	int top_k;							/*!< The top k results to be returned by the yolo world network. */
	uint32_t nvp_affinity;				/*!< The bitmap to set NVP affinity for multi-core CVflow platform. */
										/*!< Choose which NVP(s) to use by set bit0: NVP0, bit1: NVP1, bit2: NVP2, ... */
										/*!< If nvp_affinity is 0, the network will run on a NVP automatically. */
										/*!< If nvp_affinity is not 0, the network will always run on this NVP corresponding to the bit position. */
	uint32_t max_batch_num;				/*!< The maximum number of batches to load the yolo world network. */
	int log_level;						/*!< Set the global log level in the yolo world network Lib. */
} ea_yolo_world_params_t;

/*!
 * The structure to represents the input or output port of the yolo world network.
 */
typedef struct ea_yolo_world_port_msg_s {
	char name[128];						/*!< tensor name which represent a yolo world network port. */
	ea_data_type_t dtype;				/*!< the data type of a tensor. */
	ea_data_format_t data_format;		/*!< data format of a tensor */
	size_t shape[EA_DIM];				/*!< shape of a tensor, order of arrangement: NCHW */
	size_t pitch;						/*!< byte step of a row */
} ea_yolo_world_port_msg_t;

/*!
 * The structure to represents the yolo world network info.
 */
typedef struct ea_yolo_world_s {
	ea_net_t *net;										/*!< A pointer which represents the yolo world network. */
	ea_yolo_world_port_msg_t *text_feature_port_info;	/*!< A pointer which represents the text feature input ports of the yolo world network. */
	ea_yolo_world_port_msg_t *image_port_info;			/*!< A pointer which represents the image input ports of the yolo world network. */
	ea_yolo_world_port_msg_t *boxes_scores_port_info;	/*!< A pointer which represents the output ports of the yolo world network. */
	uint64_t inf_vp_time;								/*!< An unsigned long integer represents the inference time for VP to execute the network every time. Unit: us. */
	int label_num;										/*!< The number of labels in the yolo world network. */
	float conf_threshold;								/*!< The confidence threshold of the yolo world network. */
	float nms_threshold;								/*!< The non-maximum suppression threshold of the yolo world network. */
	int top_k;											/*!< The top k results to be returned by the yolo world network. */
} ea_yolo_world_t;

/*!
 * @brief The information of one model input or out put port, it requires users to maintain input and output information based on the model.
 */
typedef struct ea_yolo_world_port_s {
	char port_name[128];		/*!< Name of port. */
	ea_tensor_t *port;			/*!< A pointer to represent the tensor which shares the input or output data. */
} ea_yolo_world_port_t;

/*!
 * The structure to represents the yolo world network detected bounding box.
 */
typedef struct ea_yolo_world_bbox_result_s {
	float score;
	int id;
	float x_start;
	float y_start;
	float x_end;
	float y_end;
} ea_yolo_world_bbox_result_t;

/*!
 * The structure to represents the yolo world network detection result.
 */
typedef struct ea_yolo_world_det_result_s {
	ea_yolo_world_bbox_result_t detections[EA_YOLO_WORLD_MAX_OUT_NUM];
	int valid_det_count;
} ea_yolo_world_det_result_t;

/*! @} */ // End of eazyai-inf-helper


/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function of yolo world network.
 *
 * @param params The structure to represents the yolo world network init params.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API ea_yolo_world_t *ea_yolo_world_init(const ea_yolo_world_params_t *params);

/*!
 * The inference function of yolo world network.
 *
 * @param ctx The structure to represents the yolo world network info.
 * @param text_feature_input The text_feature input port of the yolo world network.
 * @param image_input The image input port of the yolo world network.
 * @param det_result The detection result of the yolo world network.
 * @param batch_num The current number of batches in the yolo world network inference,
 *					It should be less than the maximum number of batches and greater than 0.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_yolo_world_inf(ea_yolo_world_t *ctx, ea_yolo_world_port_t *text_feature_input, ea_yolo_world_port_t *image_input,
	ea_yolo_world_det_result_t *det_result, uint32_t batch_num);

/*!
 * The recovery function of yolo world network.
 *
 * @param ctx The structure to represents the yolo world network info.
 *
 */
AMBA_API void ea_yolo_world_deinit(ea_yolo_world_t *ctx);

/*! @} */ // End of eazyai-inf-details
#ifdef __cplusplus
}
#endif

#endif
