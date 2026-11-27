/*******************************************************************************
 * utils.h
 *
 * History:
 *    2020/12/09  - [Junshuai ZHU] created
 *
 * Copyright (c) 2020 Ambarella International LP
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

#ifndef __BODYPIX_UTILS_H__
#define __BODYPIX_UTILS_H__

#ifdef __cplusplus
extern "C" {
#endif

#define TIME_MEASURE_START(flag) \
	if ((flag) >= TIME_LEVEL) { \
		debug_time = ea_gettime_us(); \
	}

#define TIME_MEASURE_END(str, flag) \
	if ((flag) >= TIME_LEVEL) { \
		EA_LOG_NOTICE("%s: %lu ms (%lu us)\n", (str), \
		(ea_gettime_us() - (debug_time)) / 1000, (ea_gettime_us() - (debug_time))); \
	}

#define SAVE_TENSOR_IN_DEBUG_MODE(filename, tensor, flag) \
	if ((flag) == DEBUG_LEVEL) { \
		RVAL_OK(ea_tensor_to_jpeg(tensor, EA_TENSOR_COLOR_MODE_BGR, (filename))); \
	}

enum bodypix_debug_config {
	NONE_LEVEL,
	TIME_LEVEL,
	INFO_LEVEL,
	DEBUG_LEVEL,
	MAX_DEBUG_NUM
};

typedef struct bodypix_point_s {
	float x;
	float y;
} bodypix_point_t;

#ifdef __cplusplus
}
#endif

#endif

