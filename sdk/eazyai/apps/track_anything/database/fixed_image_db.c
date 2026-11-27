/*******************************************************************************
 * fixed_image_db.c
 *
 * History:
 *  2019/09/24 - [Zhi He] create file
 *  2024/10/24 - [Wei Liu] modify file
 *
 * Copyright (C) 2024 Ambarella International LP
 *
 * This file and its contents ("Software") are protected by intellectual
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
#include <stdlib.h>
#include <string.h>
#include "fixed_image_db.h"

void *setup_image_db(unsigned int max_item_num, unsigned int item_size)
{
	unsigned int tot_size =
		sizeof(fixed_image_db_header_t) + max_item_num * item_size;
	void *db = (void *) malloc(tot_size);

	if (db) {
		fixed_image_db_header_t *header = (fixed_image_db_header_t *) db;
		memset(db, 0x0, tot_size);
		header->version_magic = 0xcaac85f0;
		header->max_item_num = max_item_num;
		header->item_size = item_size;
	} else {
		printf("error: no memory, request size %d\n", tot_size);
		return NULL;
	}

	return db;
}

void destroy_image_db(void *db)
{
	if (db) {
		free(db);
		db = NULL;
	}
}

int query_image_db_info(void *db, unsigned int *max_item_num, unsigned int *db_size)
{
	if (db) {
		fixed_image_db_header_t *header =
			(fixed_image_db_header_t *) db;
		if (db_size) {
			db_size[0] = sizeof(fixed_image_db_header_t) +
				header->max_item_num * header->item_size;
		}
		if (max_item_num) {
			max_item_num[0] = header->max_item_num;
		}
		return 0;
	}

	printf("error: null db\n");
	return (-1);
}

void *iterate_item(void *db, unsigned int index)
{
	if (db) {
		fixed_image_db_header_t *header = (fixed_image_db_header_t *) db;
		if (index < header->max_item_num) {
			unsigned char *p = ((unsigned char *) db) + sizeof(fixed_image_db_header_t);
			p += index * header->item_size;
			return (void *) p;
		} else {
			printf("error: bad index %d\n", index);
			return NULL;
		}
	}
	printf("error: null db\n");
	return NULL;
}

void *remove_item(void *db, unsigned int index)
{
	if (db) {
		fixed_image_db_header_t *header = (fixed_image_db_header_t *) db;
		if (index < header->max_item_num) {
			unsigned char *p = ((unsigned char *) db) + sizeof(fixed_image_db_header_t);
			p += index * header->item_size;
			memcpy(p, p + header->item_size, (header->max_item_num - index - 1) * header->item_size);
			header->max_item_num--;
			return (void *) p;
		} else {
			printf("error: bad index %d\n", index);
			return NULL;
		}
	}
	printf("error: null db\n");
	return NULL;
}
