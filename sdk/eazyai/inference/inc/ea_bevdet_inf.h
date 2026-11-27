/*******************************************************************************
 * ea_bevdet_inf.h
 *
 * History:
 *    2024/01/09  - [Qiangqiang Zhang] created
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


#ifndef _EA_BEVDET_INF_H_
#define _EA_BEVDET_INF_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "eazyai.h"

/*!
 * @addtogroup eazyai-inf-helper
 * @{
 */

#ifndef EA_BEVDET_MAX_STR_LEN
#define EA_BEVDET_MAX_STR_LEN			(128)		/*!< The maximum length of string. */
#endif

#ifndef EA_BEVDET_MAX_TASK_NUM
#define EA_BEVDET_MAX_TASK_NUM			(10)		/*!< The maximum number of task. */
#endif

#ifndef EA_BEVDET_OUTPUT_NUM_PER_TASK
#define EA_BEVDET_OUTPUT_NUM_PER_TASK		(8)		/*!< The output number for each task. */
#endif

#ifndef EA_BEVDET_MAX_OUTPUT_NUM
#define EA_BEVDET_MAX_OUTPUT_NUM  ((EA_BEVDET_MAX_TASK_NUM) * (EA_BEVDET_OUTPUT_NUM_PER_TASK)) /*!< The maximum output number. */
#endif

#ifndef EA_BEVDET_MAX_DETECT_NUM
#define EA_BEVDET_MAX_DETECT_NUM			(100)		/*!< The maximum number of detections for BEVDet. */
#endif


/*!
 * The configure parameters for BEVDet.
 */
typedef struct ea_bevdet_cfg_s {
	int camera_num;							/*!< The number of cameras for BEVDet input. */
	int src_width;							/*!< The width of images in the dataset. */
	int src_height;							/*!< The height of images in the dataset. */
	int input_width;						/*!< The width of network input. */
	int input_height;						/*!< The height of network input. */
	int pts_bbox_head_task_num;				/*!< The number of tasks that can be detected. */
	int pts_bbox_head_task_output_num;		/*!< The number of outputs per task. */

	int bev_encoder_input_width;			/*!< The width of the input for BEV Encoder. */
	int bev_encoder_input_height;			/*!< The height of the input for BEV Encoder. */
	int bev_encoder_input_channel;			/*!< The channel of the input for BEV Encoder. */

	float grid_config_depth_min;			/*!< The minimum depth of frustum. */
	float grid_config_depth_max;			/*!< The maximum depth of frustum. */
	int grid_config_depth_num;				/*!< The depth number for frustum. */

	float bbox_coder_post_center_range_x_min;	/*!< The minimum value in the x direction within the valid range. */
	float bbox_coder_post_center_range_y_min;	/*!< The minimum value in the y direction within the valid range. */
	float bbox_coder_post_center_range_z_min;	/*!< The minimum value in the z direction within the valid range. */
	float bbox_coder_post_center_range_x_max;	/*!< The maximum value in the x direction within the valid range. */
	float bbox_coder_post_center_range_y_max;	/*!< The maximum value in the y direction within the valid range. */
	float bbox_coder_post_center_range_z_max;	/*!< The maximum value in the z direction within the valid range. */

	char pts_nms_type[EA_BEVDET_MAX_STR_LEN];					/*!< The type of NMS. */
	float pts_min_radius[EA_BEVDET_MAX_TASK_NUM];				/*!< The minimum radius for circle NMS. */
	float pts_nms_thr[EA_BEVDET_MAX_TASK_NUM];					/*!< The threshold for rotate NMS. */
	int pts_bbox_head_task_class_num[EA_BEVDET_MAX_TASK_NUM];	/*!< The class number for each task. */
	float pts_nms_rescale_factor[EA_BEVDET_MAX_TASK_NUM * 2];	/*!< The rescale factor for rotate NMS. */

	// For bevdet_backbone
	char image_view_encoder_input_name[EA_BEVDET_MAX_STR_LEN];				/*!< The input name for backbone. */
	char image_view_encoder_output_feature_name[EA_BEVDET_MAX_STR_LEN];		/*!< The output name of bev_feature for backbone. */
	char depth_classification_output_name[EA_BEVDET_MAX_STR_LEN];			/*!< The output name of depth for backbone. */

	// For bevdet_pool
	char bev_pool_v2_input_depth_indices_name[EA_BEVDET_MAX_STR_LEN];		/*!< The input name of depth_indices for bevdet_pool. */
	char bev_pool_v2_input_depth_name[EA_BEVDET_MAX_STR_LEN];				/*!< The input name of depth for bevdet_pool. */
	char bev_pool_v2_input_feature_indices_name[EA_BEVDET_MAX_STR_LEN];		/*!< The input name of feature_indices for bevdet_pool. */
	char bev_pool_v2_input_feature_name[EA_BEVDET_MAX_STR_LEN];				/*!< The input name of feature for bevdet_pool. */
	char bev_pool_v2_input_height_name[EA_BEVDET_MAX_STR_LEN];				/*!< The input name of height for bevdet_pool. */
	char bev_pool_v2_output_bev_feature_name[EA_BEVDET_MAX_STR_LEN];		/*!< The output name for bevdet_pool. */

	// For bevdet_head
	char bev_encoder_input_name[EA_BEVDET_MAX_STR_LEN];				/*!< The input name for bevdet_head. */
	char pts_bbox_head_task_output_name[EA_BEVDET_MAX_OUTPUT_NUM][EA_BEVDET_MAX_STR_LEN]; /*!< The output name for bevdet_head. */
						/*!< Please configure them in the order of (reg_x, reg_y, height, dim, rot, vel, score, class) * task_num. */
} ea_bevdet_cfg_t;

/*!
 * The input parameters for BEVDet.
 */
typedef struct ea_bevdet_params_s {
	ea_bevdet_cfg_t bevdet_cfg;			/*!< The configure parameters for BEVDet. */

	char backbone_model_path[EA_BEVDET_MAX_STR_LEN];			/*!< The pointer which represents the path of backbone_model. */
	char pool_model_path[EA_BEVDET_MAX_STR_LEN];				/*!< The pointer which represents the path of pool_model. */
	char head_model_path[EA_BEVDET_MAX_STR_LEN];				/*!< The pointer which represents the path of head_model. */

	char pool_depth_indices_path[EA_BEVDET_MAX_STR_LEN];	/*!< The file path of depth_indices for the input of pool_model. */
	char pool_feature_indices_path[EA_BEVDET_MAX_STR_LEN];	/*!< The file path of feature_indices for the input of pool_model. */
	char pool_group_height_path[EA_BEVDET_MAX_STR_LEN];		/*!< The file path of height for the input of pool_model. */

	float score_threshold;				/*!< The threshold for bevdet_inf_arm. */
	int log_level;						/*!< The log level. */
} ea_bevdet_params_t;

/*!
 * The input parameters for BEVDet.
 */
typedef struct ea_bevdet_box_s {
	float x;				/*!< The x-coordinate of box. */
	float y;				/*!< The y-coordinate of box. */
	float z;				/*!< The z-coordinate of box. */
	float x_size;			/*!< The length in the x direction of box. */
	float y_size;			/*!< The length in the y direction of box. */
	float z_size;			/*!< The length in the z direction of box. */
	float theta;			/*!< The rotation angle of box. */
	float del_mask;			/*!< The invalid box. */

	float score;			/*!< The score for box. */
	uint8_t cls;			/*!< The class index for per task. */
} ea_bevdet_box_t;

/*!
 * The inference results of BEVDet.
 */
typedef struct ea_bevdet_result_s {
	ea_bevdet_box_t pred_box[EA_BEVDET_MAX_DETECT_NUM];	/*!< The information for detected box. */
	int det_num;								/*!< The detected number. */

	unsigned long inf_cvflow_time;				/*!< The run time on CVFlow. */
	unsigned long inf_arm_time;					/*!< The run time on ARM. */
} ea_bevdet_result_t;

/*!
 * The context for BEVDet backbone.
 */
typedef struct ea_bevdet_backbone_s {
	ea_net_t *net;								/*!< The pointer which represents the network. */

	char input_name[EA_BEVDET_MAX_STR_LEN];		/*!< The input name for backbone. */
	int camera_num;								/*!< The number of cameras for BEVDet input. */
	size_t input_dim[4];						/*!< An array which represents input's dimension in order of NxCxHxW. */
	size_t input_pitch;							/*!< The pitch of input. */
	ea_data_format_t input_df;					/*!< The data format of input. */
} ea_bevdet_backbone_t;

/*!
 * The context for BEVDet pool.
 */
typedef struct ea_bevdet_pool_s {
	ea_net_t *net;		/*!< The pointer which represents the network. */
	ea_tensor_t *file_depth_indices_tensor;		/*!< A tensor pointer which represents the depth_indices file. */
	ea_tensor_t *file_feature_indices_tensor;	/*!< A tensor pointer which represents the feature_indices file. */
	ea_tensor_t *file_group_height_tensor;		/*!< A tensor pointer which represents the group_height file. */
} ea_bevdet_pool_t;

/*!
 * The context for BEVDet head.
 */
typedef struct ea_bevdet_head_s {
	ea_net_t *net;					/*!< The pointer which represents the network. */
	ea_tensor_t **output_tensor;	/*!< A tensor pointer which represents the output. */
} ea_bevdet_head_t;

/*!
 * The context for BEVDet ARM postprocess.
 */
typedef struct ea_bevdet_arm_s {
	float score_threshold;						/*!< The threshold for ARM postprocess.*/
	int pts_bbox_head_task_num;					/*!< The number of tasks that can be detected. */
	float bbox_coder_post_center_range_x_min;	/*!< The minimum value in the x direction within the valid range. */
	float bbox_coder_post_center_range_y_min;	/*!< The minimum value in the y direction within the valid range. */
	float bbox_coder_post_center_range_z_min;	/*!< The minimum value in the z direction within the valid range. */
	float bbox_coder_post_center_range_x_max;	/*!< The maximum value in the x direction within the valid range. */
	float bbox_coder_post_center_range_y_max;	/*!< The maximum value in the y direction within the valid range. */
	float bbox_coder_post_center_range_z_max;	/*!< The maximum value in the z direction within the valid range. */

	ea_bevdet_box_t *bboxes_topk;				/*!< The buffer for storing bbox. */
	char (*nms_type)[EA_BEVDET_MAX_STR_LEN];	/*!< The buffer for storing pts_nms_type. */
	float *min_radius;							/*!< Pointer to pts_min_radius. */
	float *nms_thr;								/*!< Pointer to pts_nms_thr. */
	int *cls_offset;							/*!< The buffer for storing class offset. */
	float (*nms_rescale_factor)[2];				/*!< Pointer to pts_nms_rescale_factor. */
} ea_bevdet_arm_t;

/*!
 * The context for BEVDet.
 */
typedef struct ea_bevdet_s {
	ea_bevdet_backbone_t backbone;		/*!< The context of backbone. */
	ea_bevdet_pool_t pool;				/*!< The context of pool. */
	ea_bevdet_head_t head;				/*!< The context of head. */
	ea_bevdet_arm_t arm;					/*!< The context of ARM postprocess. */

	uint32_t log_level;				/*!< The log level. */
} ea_bevdet_t;


/*! @} */ // End of eazyai-inf-helper


/*!
 * @addtogroup eazyai-inf-details
 * @{
 */

/*!
 * The initialization function for bevdet_inf.
 *
 * @param params The pointer to the structure representing ea_bevdet_params_t.
 *
 * @return ea_bevdet_t * The pointer which represents the context of BEVDet. NULL will be returned if failed.
 */
AMBA_API ea_bevdet_t *ea_bevdet_init(ea_bevdet_params_t *params);

/*!
 * The deinitialize function for bevdet_inf.
 *
 * @param ctx The pointer to the context of BEVDet.
 *
 */
AMBA_API void ea_bevdet_deinit(ea_bevdet_t *ctx);

/*!
 * The inference function for bevdet_inf.
 *
 * @param ctx The pointer to the context of BEVDet.
 * @param input_tensor A pointer which represents a input tensor.
 * Please place the input data in the order of front_left, front, front_right, back_left, back, back_right.
 * @param result The pointer to the structure representing the result of bevdet_inf.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_bevdet_inf(ea_bevdet_t *ctx, ea_tensor_t *input_tensor, ea_bevdet_result_t *result);


/*! @} */ // End of eazyai-inf-details


#ifdef __cplusplus
}
#endif

#endif

