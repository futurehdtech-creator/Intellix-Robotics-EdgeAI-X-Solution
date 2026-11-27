/*******************************************************************************
 * params_parser.c
 *
 * History:
 *  2023/02/24  - [Yang Cao] created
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
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

#include "params_parser.h"

#define PARAMS_MAX_STR_LEN 256

int parse_roi_info(int *x, int *y, int *h, int *w, char *str)
{
	int rval = 0;
	char *ptr;
	int value;
	int len;
	do {
		if (!x || !y || !h || !w) {
			rval = -1;
			break;
		}

		ptr = strchr(str, ':');
		if (ptr == NULL) {
			rval = -1;
			break;
		}

		len = ptr - str;
		if (len != 1) {
			rval = -1;
			break;
		}

		if (*str != 'r') {
			break;
		}
		str = ptr + 1;
		value = sscanf(str, "%d,%d,%d,%d",
			x, y, h, w);
		if (value != 4) {
			rval = -1;
			break;
		}
		if ((*x < 0) || (*y < 0) || (*h < 0) || (*w < 0)) {
			rval = -1;
			break;
		}
	} while (0);

	return rval;
}

int parse_device_info(int *device, char *str)
{
	int rval = 0;
	char *ptr;
	int len;
	do {
		ptr = strchr(str, ':');
		if (ptr == NULL) {
			rval = -1;
			break;
		}

		len = ptr - str;
		if (len != 1) {
			rval = -1;
			break;
		}

		if (*str != 'd') {
			break;
		}
		str = ptr + 1;
		len = strlen(str);
		if (len == 3 && strcmp(str, "cpu") == 0) {
			*device = 2;
		} else if (len == 2 && strcmp(str, "vp") == 0) {
			*device = 0;
		} else {
			rval = -1;
		}
	} while (0);

	return rval;
}

int parse_input_info(char *port_name, char *input_dir, char *str)
{
	int rval = 0;
	char *ptr;
	int len;

	do {
		ptr = strchr(str, ':');
		if (ptr == NULL) {
			rval = -1;
			break;
		}

		len = ptr - str;
		if (len != 1) {
			rval = -1;
			break;
		}

		if (*str != 'i') {
			break;
		}
		str = ptr + 1;
		ptr = strchr(str, '=');
		if (ptr == NULL) {
			rval = -1;
			break;
		}

		len = ptr - str;
		if (len <= 0) {
			rval = -1;
			break;
		}

		strncpy(port_name, str, len);
		str = ptr + 1;
		if (strlen(str) == 0) {
			rval = -1;
			break;
		}

		strncpy(input_dir, str, PARAMS_MAX_STR_LEN);
	} while (0);

	return rval;
}

int parse_color_type(int *color, char *str)
{
	int rval = 0;
	char *ptr;
	int len;
	do {
		ptr = strchr(str, ':');
		if (ptr == NULL) {
			rval = -1;
			break;
		}

		len = ptr - str;
		if (len != 1) {
			rval = -1;
			break;
		}

		if (str[0] != 'c') {
			break;
		}
		str = ptr + 1;
		len = strlen(str);
		if (len != 3 && len != 4) {
			rval = -1;
			break;
		}

		if (strcmp(str, "rgb") == 0) {
			*color = 1;
		} else if (strcmp(str, "bgr") == 0) {
			*color = 0;
		} else if (strcmp(str, "gray") == 0) {
			*color = 2;
		} else {
			rval = -1;
		}
	} while (0);

	return rval;
}

static int upper_to_lower(char *src)
{
	uint32_t len = 0;
	uint32_t i = 0;
	int rval = 0;

	do {
		if (src == NULL) {
			rval = -1;
			break;
		}
		if (strlen(src) == 0) {
			rval = -1;
			break;
		}

		len = strlen(src);
		for (i = 0; i < len; ++i) {
			src[i] = tolower(src[i]);
		}
	} while (0);

	return rval;
}

int parse_file_type(int *file_type, char *str)
{
	int rval = 0;
	char *ptr;
	int len;
	do {
		ptr = strchr(str, ':');
		if (ptr == NULL) {
			rval = -1;
			break;
		}

		len = ptr - str;
		if (len != 1) {
			rval = -1;
			break;
		}

		if (str[0] != 't') {
			break;
		}
		str = ptr + 1;
		if (upper_to_lower(str) < 0) {
			rval = -1;
			break;
		}
		len = strlen(str);
		if (len == 3) {
			if (strncmp(str, "raw", len) == 0) {
				*file_type = FILE_RAW;
			} else if (strncmp(str, "jpg", len) == 0 ||
					strncmp(str, "png", len) == 0) {
				if (strncmp(str, "jpg", len) == 0) {
					*file_type = FILE_JPG;
				} else {
					*file_type = FILE_PNG;
				}
			} else {
				rval = -1;
			}
		} else if (len == 4 &&
			strncmp(str, "jpeg", len) == 0) {
			*file_type = FILE_JPEG;
		} else {
			rval = -1;
		}
	} while (0);

	return rval;
}
