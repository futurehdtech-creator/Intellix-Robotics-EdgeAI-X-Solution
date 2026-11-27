/*******************************************************************************
 * case_ea_env.c
 *
 * History:
 *  2023/01/05  - [Du You] created
 *  2024/08/06  - [Du You] modified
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>

#include <cavalry_mem.h>
#include <vproc.h>
#include <nnctrl.h>

#include <core/eazyai_core.h>
#include <utils/eazyai_utils.h>

#include "fixture.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

/**
 * Verifying arch when DSP ucode has been loaded in init.sh.
*/
int p00m_ea_env_01()
{
	int rval = 0;

	do {
		EA_R_OK(ea_env_open(0));

		switch (ea_env_arch()) {
		case EA_ENV_ARCH_CV22:
			printf("ARCH CV22\n");
			break;
		case EA_ENV_ARCH_CV2:
			printf("ARCH CV2\n");
			break;
		case EA_ENV_ARCH_CV25:
			printf("ARCH CV25\n");
			break;
		case EA_ENV_ARCH_CV28:
			printf("ARCH CV28\n");
			break;
		case EA_ENV_ARCH_CV5:
			printf("ARCH CV5\n");
			break;
		case EA_ENV_ARCH_CV52:
			printf("ARCH CV52\n");
			break;
		case EA_ENV_ARCH_CV72:
			printf("ARCH CV72\n");
			break;
		case EA_ENV_ARCH_CV75:
			printf("ARCH CV75\n");
			break;
		default :
			printf("ARCH invalid\n");
			break;
		}

		switch (ea_env_dsp_version()) {
		case EA_ENV_DSP_V5:
			printf("DSP V5\n");
			break;
		case EA_ENV_DSP_V6:
			printf("DSP V6\n");
			break;
		default :
			printf("DSP version invalid\n");
			break;
		}

		switch (ea_env_cvflow_version()) {
		case EA_ENV_CVFLOW_V2:
			printf("CVflow V2\n");
			break;
		case EA_ENV_CVFLOW_V3:
			printf("CVflow V3\n");
			break;
		default :
			printf("CVflow version invalid\n");
			break;
		}

		EA_R_OK(manual_confirm("Are the arch, DSP version and CVflow version correct?"));

		ea_env_close();
	} while (0);

	if (rval < 0) {
		ea_env_close();
	}

	return rval;
}

/**
 * Verifying arch when Cavalry ucode has been loaded with cavalry_load.
*/
int p01m_ea_env_02()
{
	int rval = 0;

	do {
		EA_R_OK(ea_env_open(0));

		switch (ea_env_arch()) {
		case EA_ENV_ARCH_CV22:
			printf("ARCH CV22\n");
			break;
		case EA_ENV_ARCH_CV2:
			printf("ARCH CV2\n");
			break;
		case EA_ENV_ARCH_CV25:
			printf("ARCH CV25\n");
			break;
		case EA_ENV_ARCH_CV28:
			printf("ARCH CV28\n");
			break;
		case EA_ENV_ARCH_CV5:
			printf("ARCH CV5\n");
			break;
		case EA_ENV_ARCH_CV52:
			printf("ARCH CV52\n");
			break;
		case EA_ENV_ARCH_CV72:
			printf("ARCH CV72\n");
			break;
		case EA_ENV_ARCH_CV75:
			printf("ARCH CV75\n");
			break;
		case EA_ENV_ARCH_N1:
			printf("ARCH N1\n");
			break;
		default :
			printf("ARCH invalid\n");
			break;
		}

		EA_R_OK(manual_confirm("Is the arch correct?"));

		ea_env_close();
	} while (0);

	if (rval < 0) {
		ea_env_close();
	}

	return rval;
}

/**
 * Verifying ea_env_overlay_buffer_size() and ea_env_set_overlay_buffer_offset().
*/
int p05a_ea_env_03()
{
	int rval = 0;
	int stream_id = 0;
	unsigned long cv2x_overlay_buffer_size = 0x011EFC00; // IAV return length is less then 0x01200000
	unsigned long cv5x_overlay_buffer_size = 0x011E7000; // IAV return length is less then 0x01200000
	unsigned long cv7x_overlay_buffer_size = 0x011DD000; // IAV return length is less then 0x01200000
	unsigned long overlay_buffer_offset;
	ea_osd_t *osd = NULL;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));
		switch (ea_env_arch()) {
		case EA_ENV_ARCH_CV22:
			EA_R_ASSERT(ea_env_overlay_buffer_size() == cv2x_overlay_buffer_size);
			overlay_buffer_offset = cv2x_overlay_buffer_size - EA_ENV_STREAM_OVERLAY_BUFFER_OFFSET_ALIGN;
			break;
		case EA_ENV_ARCH_CV2:
			EA_R_ASSERT(ea_env_overlay_buffer_size() == cv2x_overlay_buffer_size);
			overlay_buffer_offset = cv2x_overlay_buffer_size - EA_ENV_STREAM_OVERLAY_BUFFER_OFFSET_ALIGN;
			break;
		case EA_ENV_ARCH_CV25:
			EA_R_ASSERT(ea_env_overlay_buffer_size() == cv2x_overlay_buffer_size);
			overlay_buffer_offset = cv2x_overlay_buffer_size - EA_ENV_STREAM_OVERLAY_BUFFER_OFFSET_ALIGN;
			break;
		case EA_ENV_ARCH_CV28:
			EA_R_ASSERT(ea_env_overlay_buffer_size() == cv2x_overlay_buffer_size);
			overlay_buffer_offset = cv2x_overlay_buffer_size - EA_ENV_STREAM_OVERLAY_BUFFER_OFFSET_ALIGN;
			break;
		case EA_ENV_ARCH_CV5:
			EA_R_ASSERT(ea_env_overlay_buffer_size() == cv5x_overlay_buffer_size);
			overlay_buffer_offset = cv5x_overlay_buffer_size - EA_ENV_STREAM_OVERLAY_BUFFER_OFFSET_ALIGN;
			break;
		case EA_ENV_ARCH_CV52:
			EA_R_ASSERT(ea_env_overlay_buffer_size() == cv5x_overlay_buffer_size);
			overlay_buffer_offset = cv5x_overlay_buffer_size - EA_ENV_STREAM_OVERLAY_BUFFER_OFFSET_ALIGN;
			break;
		case EA_ENV_ARCH_CV72:
		case EA_ENV_ARCH_CV75:
			EA_R_ASSERT(ea_env_overlay_buffer_size() == cv7x_overlay_buffer_size);
			overlay_buffer_offset = cv7x_overlay_buffer_size - EA_ENV_STREAM_OVERLAY_BUFFER_OFFSET_ALIGN;
			break;
		default :
			EA_LOG_ERROR("ARCH is invalid: %d\n", ea_env_arch());
			rval = -1;
			break;
		}
		EA_R_BREAK();

		osd = ea_osd_new(EA_OSD_STREAM, stream_id, NULL);
		EA_R_ASSERT(osd != NULL);
		ea_osd_free(osd);
		ea_env_close();

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_OSD_STREAM));
		EA_R_OK(ea_env_set_overlay_buffer_offset(overlay_buffer_offset - EA_ENV_STREAM_OVERLAY_BUFFER_OFFSET_ALIGN));
		osd = ea_osd_new(EA_OSD_STREAM, stream_id, NULL);
		EA_R_ASSERT(osd == NULL);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		ea_env_close();
	}

	return rval;
}

static void *memory_leak_test_thread_func(void *arg)
{
	int rval = 0;
	int features = 0;
	int *quit_flag = (int *)arg;
	ea_tensor_t *tensor = NULL;
	size_t shape[EA_DIM];
	ea_img_resource_t *canvas_resource = NULL;
	ea_img_resource_t *pyramid_resource = NULL;
	int canvas_id = 0;
	ea_img_resource_data_t canvas_data[3];
	int channel_id = 0;
	ea_img_resource_data_t pyramid_data[3];
	ea_net_t *net = NULL;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};

	do {
		features = EA_ENV_ENABLE_IAV |
			EA_ENV_ENABLE_CAVALRY |
			EA_ENV_ENABLE_VPROC |
			EA_ENV_ENABLE_NNCTRL |
			EA_ENV_ENABLE_OSD_STREAM;
		EA_R_OK(ea_env_open(features));

		shape[EA_N] = 1;
		shape[EA_C] = 3;
		shape[EA_H] = (rand() % 1080) + 1;
		shape[EA_W] = (rand() % 1920) + 1;

		tensor = ea_tensor_new(EA_U8, shape, 0);
		RVAL_ASSERT(tensor != NULL);

		canvas_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)canvas_id);
		EA_R_ASSERT(canvas_resource != NULL);
		EA_R_OK(ea_img_resource_hold_data(canvas_resource, &canvas_data[0]));
		EA_R_OK(ea_img_resource_hold_data(canvas_resource, &canvas_data[1]));
		EA_R_OK(ea_img_resource_hold_data(canvas_resource, &canvas_data[2]));
		EA_R_OK(ea_img_resource_drop_data(canvas_resource, &canvas_data[0]));
		EA_R_OK(ea_img_resource_drop_data(canvas_resource, &canvas_data[1]));
		EA_R_OK(ea_img_resource_drop_data(canvas_resource, &canvas_data[2]));

		pyramid_resource = ea_img_resource_new(EA_PYRAMID, (void *)(unsigned long)channel_id);
		EA_R_ASSERT(pyramid_resource != NULL);
		EA_R_OK(ea_img_resource_hold_data(pyramid_resource, &pyramid_data[0]));
		EA_R_OK(ea_img_resource_hold_data(pyramid_resource, &pyramid_data[1]));
		EA_R_OK(ea_img_resource_hold_data(pyramid_resource, &pyramid_data[2]));
		EA_R_OK(ea_img_resource_drop_data(pyramid_resource, &pyramid_data[0]));
		EA_R_OK(ea_img_resource_drop_data(pyramid_resource, &pyramid_data[1]));
		EA_R_OK(ea_img_resource_drop_data(pyramid_resource, &pyramid_data[2]));

		net = ea_net_new(NULL);
		EA_R_ASSERT(net != NULL);

		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "onnx_fgfd_cavalry.bin");
		ea_net_config_input(net, "input");
		ea_net_config_output(net, "scores");
		ea_net_config_output(net, "boxes");
		EA_R_OK(ea_net_load(net, EA_NET_LOAD_FILE, in_path, 1));
		EA_R_OK(ea_net_forward(net, 1));

		ea_tensor_free(tensor);
		tensor = NULL;
		ea_img_resource_free(canvas_resource);
		canvas_resource = NULL;
		ea_img_resource_free(pyramid_resource);
		pyramid_resource = NULL;
		ea_net_free(net);
		net = NULL;
		ea_env_close();
	} while (*quit_flag == 0);

	if (rval < 0) {
		if (tensor) {
			ea_tensor_free(tensor);
		}

		if (canvas_resource) {
			ea_img_resource_free(canvas_resource);
		}

		if (pyramid_resource) {
			ea_img_resource_free(pyramid_resource);
		}

		if (net) {
			ea_net_free(net);
		}

		ea_env_close();
	}

	return (void *)(unsigned long)rval;
}

/**
 * Memory leak.
*/
int p05m_ea_env_04()
{
	int rval = 0;
	int quit_flag = 0;
	pthread_t test_thread;

	do {
		RVAL_OK(pthread_create(&test_thread, NULL, memory_leak_test_thread_func, &quit_flag));

		EA_R_OK(manual_confirm("Please open another shell to use the following command to monitor the memory usage of test_api_eazyai_core process.\n"
		"board # top\n"
		"Is the memory usage of test_api_eazyai_core waving without continuous increasing?"));

		quit_flag = 1;
		pthread_join(test_thread, NULL);
	} while (0);

	if (rval < 0) {
		quit_flag = 1;
		pthread_join(test_thread, NULL);
	}

	return rval;
}


/**
 * Manage the init and deinit(exit) of cavalry_mem, vproc, nnctrl libs outside the EazyAI lib.
*/
int p01a_ea_env_05()
{
	int rval = 0;
	ea_net_t *net = NULL;
	ea_tensor_t *tensor = NULL;
	ea_tensor_t *image_tensor = NULL;
	size_t shape[EA_DIM] = {1, 3, 128, 128};
	int fd_cavalry = -1;
	int verbose = 0;
	int cache_en = 1;
	uint32_t vproc_size;
	uint8_t *vproc_mem_virt;
	unsigned long vproc_mem_phys;
	unsigned long vproc_mem_size;
	char in_path[2 * MAX_PATH_STRLEN + 1] = {0};

	do {
		EA_R_ASSERT(strlen(test_api_common_dir()) != 0);
		EA_R_ASSERT(strlen(test_api_arch_dir()) != 0);

		EA_R_OK(ea_env_open(0));
		EA_R_ASSERT(ea_tensor_new(EA_U8, shape, 0) == NULL);
		ea_env_close();

		fd_cavalry = open("/dev/cavalry", O_RDWR, 0);
		EA_R_ASSERT(fd_cavalry >= 0);
		EA_R_OK(cavalry_mem_init(fd_cavalry, verbose));
		EA_R_OK(ea_env_open(0));
		tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(tensor != NULL);
		ea_tensor_free(tensor);
		tensor = NULL;
		ea_env_close();
		cavalry_mem_exit();
		close(fd_cavalry);
		fd_cavalry = -1;

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_common_dir(), "rgb_720x480.jpg");
		EA_R_OK(ea_utils_env_callbacks_register());
		image_tensor = ea_tensor_new_from_image(in_path);
		EA_R_ASSERT(image_tensor != NULL);
		tensor = ea_tensor_new(EA_U8, shape, 0);
		EA_R_ASSERT(tensor != NULL);
		rval = ea_cvt_color_resize(tensor, tensor, EA_COLOR_BGR2RGB, EA_VP);
		EA_R_ASSERT(rval < 0);
		EA_R_OK(vproc_init(EA_ENV_VPROC_BIN_PATH_DEFAULT, &vproc_size));
		vproc_mem_size = vproc_size;
		EA_R_OK(cavalry_mem_alloc(&vproc_mem_size, &vproc_mem_phys, (void **)&(vproc_mem_virt), cache_en));
		EA_R_OK(vproc_load(ea_env_fd_cavalry(), vproc_mem_virt, (cv_daddr_t)vproc_mem_phys, vproc_size));
		rval = ea_cvt_color_resize(image_tensor, tensor, EA_COLOR_BGR2RGB, EA_VP);
		EA_R_ASSERT(rval >= 0);
		vproc_exit();
		cavalry_mem_free(vproc_mem_size, vproc_mem_phys, vproc_mem_virt);
		ea_tensor_free(image_tensor);
		image_tensor = NULL;
		ea_tensor_free(tensor);
		tensor = NULL;
		ea_env_close();

		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));
		net = ea_net_new(NULL);
		EA_R_ASSERT(net != NULL);
		snprintf(in_path, 2 * MAX_PATH_STRLEN + 1, "%s%s", test_api_arch_dir(), "onnx_fgfd_cavalry.bin");
		rval = ea_net_load(net, EA_NET_LOAD_FILE, in_path, 1);
		EA_R_ASSERT(rval < 0);
		EA_R_OK(nnctrl_init(ea_env_fd_cavalry(), verbose));
		rval = ea_net_load(net, EA_NET_LOAD_FILE, in_path, 1);
		EA_R_ASSERT(rval >= 0);
		ea_net_free(net);
		net = NULL;
		nnctrl_exit();
		ea_env_close();
	} while (0);

	if (rval < 0) {
		if (net) {
			ea_net_free(net);
		}

		if (tensor) {
			ea_tensor_free(tensor);
		}

		if (image_tensor) {
			ea_tensor_free(image_tensor);
		}

		ea_env_close();
		nnctrl_exit();
		vproc_exit();
		cavalry_mem_exit();
		if (fd_cavalry >= 0) {
			close(fd_cavalry);
		}
	}

	return rval;
}

/**
 * Test all the cases in this module.
*/
int case_ea_env()
{
	int rval = 0;

	do {
		TEST_CASE(p00m_ea_env_01());
		TEST_CASE(p01m_ea_env_02());
		TEST_CASE(p05a_ea_env_03());
		TEST_CASE(p05m_ea_env_04());
		TEST_CASE(p01a_ea_env_05());
	} while (0);

	return rval;
}
