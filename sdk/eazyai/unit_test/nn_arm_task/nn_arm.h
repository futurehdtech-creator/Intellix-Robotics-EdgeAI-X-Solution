/*******************************************************************************
 * nn_arm.h
 *
 * History:
 *  2022/05/10  - [Yang Cao] created
 *
 *
 * Copyright (c) 2022 Ambarella International LP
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

#ifndef __NN_ARM_H
#define __NN_ARM_H

#ifndef AMBA_API
#define AMBA_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @addtogroup eazyai_arm_postprocess-helper
 * @{
 */

#define NN_ARM_VERSION_MAJOR 0
#define NN_ARM_VERSION_MINOR 2
#define NN_ARM_VERSION_PATCH 6
#define NN_ARM_VERSION_VERSION ((NN_ARM_VERSION_MAJOR << 16) | (NN_ARM_VERSION_MINOR << 8)  | NN_ARM_VERSION_PATCH)

#define MAX_STR_LEN 256

#if defined(AMBA_SOC_CV5) || defined(AMBA_SOC_CV52)
#define MAX_CORE_NUMBER	2
#else
#define MAX_CORE_NUMBER	4
#endif

/*!
 *@brief The definition of nn arm running mode.
*/
typedef enum nn_arm_run_mode_e {
	NN_ARM_RUN_LIVE_MODE	= 0,      /*!< Live mode. */
	NN_ARM_RUN_FILE_MODE	= 1,      /*!< File mode. */
	NN_ARM_MAX_RUN_MODE,
} nn_arm_run_mode_t;

/*!
 * @brief The information of one vp output.
 */
typedef struct out_info_s {
	const char *tensor_name;    /*!< Name of vp output. */
	ea_tensor_t *out;           /*!< A pointer to represent the tensor which shares the output data. */
} out_info_t;

/*!
 * @brief The network label information.
 */
typedef struct nn_label_s {
	char label[MAX_STR_LEN];    /*!< Name of class label. */
} nn_label_t;
typedef nn_label_t nn_task_name_t;    /*!< A type definition of ::nn_label_t. */

/*!
 * @brief The inference results of a network.
 */
typedef struct vp_output_s {
	out_info_t *out;                /*!< A pointer array to hold output. */
	uint64_t seq;                        /*!< The sequence number of result. */
	unsigned long timestamp_us;     /*!< The timestamp of result. */
	void *arg;                      /*!< The private data. */
	int out_num;                    /*!< The number of network port. */
} vp_output_t;

struct nn_arm_type_s;

/*!
 * @brief The runtime context of post-processing.
 */
typedef struct nn_arm_context_s {
	ea_display_t *display;             /*!< A pointer which represents a display. */
	struct nn_arm_type_s *arm_task;    /*!< A pointer which includes post-processing functions. */
	vp_output_t *vp_output;            /*!< A pointer which represents vp output. */
	uint64_t dsp_pts;                  /*!< DSP PTS if the image data is from IAV. */
	void *nn_arm_config;               /*!< The configuration of post-processing. */
	void *result;                      /*!< The result of post-processing. */
	ea_tensor_t *input;                /*!< A tensor pointer to network input. */
	int in_mode;                       /*!< Running mode, 0 is live mode, 1 is file mode. */
	char *file_path;                   /*!< The image file path if image data is from a file. */
	char *output_dir;                  /*!< The output folder to save file if needed. */
	char *extra_input;                 /*!< The extra input path for post-processing. */
	ea_roi_t *roi;                     /*!< The roi information of image. */
	uint64_t mono_pts;                 /*!< The Mono PTS if the image data is from IAV. */
	ea_tensor_t *cur_me0_tensor;       /*!< A tensor pointer to me0 data. */
	ea_tensor_t *cur_me1_tensor;       /*!< A tensor pointer to me1 data. */
	ea_tensor_t *bgr;                  /*!< A tensor pointer to bgr image data converted from yuv data. */
	int f_result;                      /*!< The id of opening txt file which is used to save result. */
	int label_count;                   /*!< The number of labels. */
} nn_arm_context_t;

/*!
 * @brief The information of post-processing.
 */
typedef struct nn_arm_type_s {
	char *nn_arm_name;    /*!< The name of post-processing. */
	int (*nn_arm_init)(nn_arm_context_t *ctx, const char *lua_file);    /*!< The initialization function of post-processing. */
	void (*nn_arm_deinit)(nn_arm_context_t *ctx);    /*!< The recovery function of post-processing. */
	int (*nn_arm_post_process)(nn_arm_context_t *ctx, vp_output_t *output, nn_label_t *labels, int label_count);    /*!< The process function of post-processing. */
	int (*nn_arm_show_result)(nn_arm_context_t *ctx, const ea_tensor_t *tensor);    /*!< The show result function of post-processing. */
	void *reserve[8];    /*!< The reserved field. */
} nn_arm_type_t;

 /*! @}*/ //End of eazyai_arm_postprocess-helper

/*!
 * @addtogroup eazyai_arm_postprocess-api-details
 * @{
 */

/*! Get the post-processing by name.
 *
 * @param name A pointer to represent the name of post-processing.
 * @return nn_arm_type_t * The pointer which represents the information of post-processing. NULL will be returned if failed.
 */
AMBA_API nn_arm_type_t *nn_arm_task_get(const char *name);

/*! Get post-processing name list supported in library.
 *
 * @param nn_task_name Hold post-processing names.
 * @return 0 is no post-processing, positive number is the number of support post-processing.
 */
AMBA_API int nn_arm_task_get_support_list(nn_task_name_t **nn_task_name);

/*!
 * Get result of post-processing.
 *
 * The definition of network result structure should be defined in nn_arm_result.h
 * if below API needs to be used to get the network result.
 *
 * @param ctx A pointer of the runtime context of post-processing.
 * @return void* The pointer which represents the result of post-processing.
 */
AMBA_API void *nn_arm_get_result(nn_arm_context_t *ctx);

 /*! @} */ //End of eazyai_arm_postprocess-api-details

#ifdef __cplusplus
}
#endif

#endif
