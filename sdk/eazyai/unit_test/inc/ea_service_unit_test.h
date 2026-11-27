/*!
 * @file ea_service_unit_test.h
 * @brief The common header for the server part and the client part.
 *
 * History:
 *  2025/04/25 - [Junshuai ZHU] created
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

#ifndef _EA_SERVICE_UNIT_TEST_H_
#define _EA_SERVICE_UNIT_TEST_H_

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @addtogroup eazyai-service-unit-test-helper
 * @{
 */

typedef struct {
	char *name;
	char *check_str;
} data_check_t;

typedef struct tensor_info_s {
	ea_data_format_t format;
	uint32_t shape[4];
	uint32_t pitch;
	char *name;
} tensor_info_t;

typedef struct frame_config_s {
	int client_id;     	        /*!< Client ID */
	uint32_t loop_num;			/*!< The loop time for a given frame*/
	uint32_t nvp_affinity;		/*!< A map to choose the NVP to run */
	uint32_t batch_size;			/*!< The batch size of the current frame*/
	int priority;				/*!< Priority of the current frame */
	uint8_t check_crc;		/*!< Check the md5sum of the output port */
} frame_config_t;

typedef struct frame_ack_s {
	float vp_time_us;           /*!< The loop time for a given frame */
	float vp_exec_time_us;      /*!< The VP execution time for a given frame */
	int32_t status;             /*!< The status of the current frame */
} frame_ack_t;

typedef struct task_config_params_s {
	int client_id;     	            /*!< Client ID */
	uint32_t max_batch_size; 		/*!< The max batch of the task */
	int disable_output_fp32_from_fp16_on_non_fp32_arch;
} task_config_params_t;

typedef struct task_config_s {
	task_config_params_t params;
} task_config_t;

typedef struct task_ack_params_s {
	int32_t status;
	unsigned long net_mem_total;
	unsigned long bandwidth_total;
	uint32_t inport_num;		/*!< Input port number */
	uint32_t outport_num;		/*!< Output port number */
} task_ack_params_t;

typedef struct task_ack_s {	/*!< Output port number */
	task_ack_params_t params;
	const char* info;
	tensor_info_t *in_list;	/*!< Optional */
	tensor_info_t *out_list;	/*!< Optional */
} task_ack_t;

/*! @} */ // End of eazyai-service-helper

/*!
 * @addtogroup eazyai-service-unit-test-details
 * @{
 */

/*! @} */ // End of eazyai-service-unit-test-details

#ifdef __cplusplus
}
#endif

#endif
