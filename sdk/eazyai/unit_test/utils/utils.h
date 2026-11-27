/*******************************************************************************
 * utils.h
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

#ifndef __UTILS_H
#define __UTILS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct pipeline_info_e {
	struct option *option;
	int num;
} pipeline_info_t;

struct hint_s {
	const char *arg;
	const char *str;
};

#define PRINT_ROW 8
#define PRINT_COLUMN 6
#define SEPARATOR_LEN 3
#define ITEM_LEN 20

#define INTERVAL_PRINT_PROCESS_TIME 30
#define TO_FILE_POSTPROCESS_NAME "to_file"
#define DEFAULT_FPS_COUNT_PERIOD 100

#define CANVAS
#ifdef CANVAS
#define DEFAULT_CANVAS_ID 1
#else
#define DEFAULT_CANVAS_ID -1
#endif

#define VOUT
#ifdef VOUT
#define DEFAULT_VOUT_ID EA_DISPLAY_ANALOG_VOUT
#else
#define DEFAULT_VOUT_ID -1
#endif

#ifdef STREAM
#define DEFAULT_STREAM_ID 0
#else
#define DEFAULT_STREAM_ID -1
#endif

int dummy_input_generate_data(ea_tensor_t *tensor);

int check_file_inference_port_info(nn_inference_t *nn_inf, nn_in_file_params_t *in_params);
int check_live_inference_port_info(nn_inference_t *nn_inf, int nn_in_cf);

int get_inference_output(vp_output_t **vp_output, nn_inference_t *nn_inf);
int get_index_by_name(nn_prep_params_t *params, const char *port_name);

ea_tensor_t *yuv_tensor_new(ea_net_t *net, int y_id);
void yuv_tensor_free(ea_tensor_t *tensor);
int get_y_uv_id_for_yuv_input(ea_net_t *net, int *y_id, int *uv_id);
int convert_yuv2bgr_data(int in_type_map,
	ea_img_resource_data_t *img, ea_tensor_t **bgr, int pyramid_id, ea_device_t dev_id);

int get_live_prep_type(ea_tensor_t *src, const size_t *dst_shape,
	nn_prep_params_t *preproc_params, int index, nn_prep_type_t *prep_type);
int get_file_prep_type(ea_tensor_t *src, const size_t *dst_shape,
	nn_prep_params_t *preproc_params, int index, nn_prep_type_t *prep_type);

void support_list();
void generate_table(const char *app_name, pipeline_info_t *info, char *buf, char *mode, int num);
void print_supported_chips();
const char *get_chip_name(unsigned int arch);
int get_chip_id();

#ifdef __cplusplus
}
#endif
#endif // __UTILS_H
