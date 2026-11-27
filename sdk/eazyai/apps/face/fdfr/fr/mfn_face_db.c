/*******************************************************************************
 * mfn_face_db.c
 *
 * History:
 *  2019/09/24 - [Zhi He] create file
 *
 *
 * Copyright (C) 2019 Ambarella International LP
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

#include "fixed_binary_db.h"
#include "mfn_face_db.h"

void *setup_mfn_face_db(unsigned int max_item_num)
{
	return setup_binary_db(max_item_num, sizeof(mfn_face_t));
}

void destroy_mfn_face_db(void *db)
{
	destroy_binary_db(db);
}

int mfn_face_update_name(mfn_face_t *face, char *name)
{
	if (face && name) {
		if (strlen(name) < sizeof(face->name)) {
			memset(face->name, 0, sizeof(face->name));
			snprintf(face->name, sizeof(face->name), "%s", name);
			return 0;
		}
		printf("name too long\n");
		return (-2);
	}
	printf("null params\n");
	return (-1);
}

int mfn_face_insert_eigenvalue(mfn_face_t *face, float *ev)
{
	if (face && ev) {
		if (face->cur_num < (D_MFN_FACE_EV_NUM)) {
			memcpy(face->eigenvalue[face->cur_num], ev, sizeof(float) * D_MFN_FACE_EV_LEN);
			face->cur_num ++;
			return 0;
		}
		printf("already reach max number\n");
		return (-2);
	}
	printf("null params\n");
	return (-1);
}

const char *mfn_find_most_similar_face(void *db, float *ev, float *most_similarity, tf_similarity func)
{
	if (db && ev && func) {
		unsigned int i = 0, j = 0, num = 0;
		mfn_face_t *face = NULL;

		if (!query_binary_db_info(db, &num, NULL)) {
			//unsigned int cur_face_index = 0, cur_eigen_index = 0;
			float m_similarity = 0, cur_similarity = 0;
			const char *cur_name = NULL;

			for (i = 0; i < num; i ++) {
				face = (mfn_face_t *) iterate_item(db, i);
				for (j = 0; j < face->cur_num; j ++) {
					cur_similarity = func(face->eigenvalue[j], ev, D_MFN_FACE_EV_LEN);
					if (cur_similarity > m_similarity) {
						//cur_face_index = i;
						//cur_eigen_index = j;
						m_similarity = cur_similarity;
						cur_name = face->name;
					}
				}
			}

			if (most_similarity) {
				most_similarity[0] = m_similarity;
			}
			return cur_name;
		} else {
			printf("query db fail?\n");
		}
	} else {
		printf("null params\n");
	}

	return NULL;
}
