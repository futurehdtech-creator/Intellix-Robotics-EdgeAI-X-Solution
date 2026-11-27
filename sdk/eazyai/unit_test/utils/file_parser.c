/*******************************************************************************
 * file_parser.c
 *
 * History:
 *  2023/04/06  - [Yingjie Xue] created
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

#include "file_parser.h"

int label_init(const char *label_path, char *label)
{
	int rval = 0;
	FILE *fp_label = NULL;
	char *tmp = NULL;
	char str[MAX_STR_LENGTH];
	char *ptr_start;
	char *ptr_end;
	char separator;
	int label_count = 0;

	do {
		fp_label = fopen(label_path, "r");
		if (fp_label == NULL) {
			printf("[Error]: can't open file %s ! \n", label_path);
			rval = -1;
			break;
		}

		while (fgets(str, MAX_STR_LENGTH - 1, fp_label) != NULL) {
			if (strlen(str) >= MAX_STR_LENGTH - 1) {
				printf("[Error]: Label string length is bigger than MAX_STR_LENGTH %d.\n", MAX_STR_LENGTH);
				rval = -1;
				break;
			}
			tmp = label + (label_count * MAX_STR_LENGTH);
			ptr_start = strchr(str, '\"');
			if (ptr_start != NULL) {
				separator = '\"';
			} else {
				ptr_start = strchr(str, '\'');
				if (ptr_start == NULL) {
					rval = -1;
					printf("[Error]: ptr_start != NULL failed\n");
					break;
				}
				separator = '\'';
			}
			ptr_end = strchr(ptr_start + 1, separator);
			if (ptr_end == NULL) {
				rval = -1;
				printf("[Error]: ptr_end != NULL failed\n");
				break;
			}
			*ptr_end = '\0';
			strncpy(tmp, ptr_start + 1, MAX_STR_LENGTH);
			tmp[MAX_STR_LENGTH - 1] = '\0';
			memset(str, 0 ,MAX_STR_LENGTH);
			label_count++;
		}

		if (rval < 0) {
			break;
		}
		rval = label_count;
	} while (0);

	if (fp_label) {
		fclose(fp_label);
		fp_label = NULL;
	}

	return rval;
}
