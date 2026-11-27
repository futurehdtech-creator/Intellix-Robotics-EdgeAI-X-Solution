/*******************************************************************************
 * test_eazyai_params.h
 *
 * History:
 *  2023/11/14  - [Yang Cao] created
 *
 *
 * Copyright (c) 2023 Ambarella International LP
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

#ifndef __TEST_EAYZAI_PARAMS_H
#define __TEST_EAYZAI_PARAMS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct test_eazyai_params_s {
	//Input parameters, include input from iav or jpg or raw file, run mode.
	int canvas_id;
	int pyramid[2];
	int mode;
	int multi_in_num;
	char multi_in_params[NN_MAX_PORT_NUM][MAX_STR_LEN + 1];
	int in_type_map;
	int out_type_map;

	//Preprocess parameters, include color conversion, roi.
	int nn_in_cf;
	ea_roi_t roi;
	ea_device_t prep_device_id;

	//Inference parameters, include model path, label path, inference device, etc.
	const char *model_path;
	const char *ades_cmd_file;
	int acinf_gpu_id;
	int disable_output_fp16_2_fp32;
	uint32_t nvp_id_map;

	//Model postprocessing parameters, include name, lua file path, etc.
	const char *arm_nn_name;
	const char *lua_file_path;
	char extra_input[MAX_STR_LEN + 1];
	const char *label_path;
	int enable_hold_img_flag;

	//Showing results parameters, include showing results on stream or jpg file, saving result to file.
	int stream_id;
	int enable_fsync_flag;
	int overlay_buffer_offset;
	char *result_f_path;
	int vout_id;
	int draw_mode;
	char output_dir[MAX_STR_LEN + 1];

	//Miscellaneous
	int support;
	int log_level;
	uint32_t total_loop_count;
	uint32_t interval_loop_count;
	float cavalry_load_percent;
	int batch;
	int priority;

	/* EA Stats parameters */
	int enable_ea_stats_cvflow;    /*!< Enable CVFlow statistics */
	int enable_ea_stats_cpu;       /*!< Enable CPU statistics */
	int enable_ea_stats_ddr;       /*!< Enable DDR statistics */

	/* CVFlow statistics parameters */
	uint32_t ea_stats_cvflow_sample_interval_us;  /*!< CVFlow sampling interval in microseconds */

	/* DDR statistics parameters */
	uint32_t ea_stats_ddr_sample_interval_ms;     /*!< DDR sampling interval in milliseconds */
} test_eazyai_params_t;

int test_eazyai_init_param(int argc, char **argv, test_eazyai_params_t *params);

#ifdef __cplusplus
}
#endif
#endif // __TEST_EAYZAI_PARAMS_H
