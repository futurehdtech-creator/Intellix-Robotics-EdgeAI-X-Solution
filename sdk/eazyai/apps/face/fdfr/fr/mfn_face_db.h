/*******************************************************************************
 * mfn_face_db.h
 *
 * History:
 *  2019/09/24 - [Zhi He] create file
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

#ifndef __MFN_FACE_DB_H__
#define __MFN_FACE_DB_H__

#ifdef __cplusplus
extern "C" {
#endif

#define D_MFN_FACE_NAME_LEN 32
#define D_MFN_FACE_EV_NUM 9
#define D_MFN_FACE_EV_LEN 128

typedef struct {
	char name[D_MFN_FACE_NAME_LEN];
	unsigned int cur_num;
	float eigenvalue[D_MFN_FACE_EV_NUM][D_MFN_FACE_EV_LEN];
} mfn_face_t;

void *setup_mfn_face_db(unsigned int max_item_num);
void destroy_mfn_face_db(void *db);

int mfn_face_update_name(mfn_face_t *face, char *name);
int mfn_face_insert_eigenvalue(mfn_face_t *face, float *ev);

typedef float (*tf_similarity)(float *vec_1, float *vec_2, int vec_length);

const char *mfn_find_most_similar_face(void *db, float *ev, float *most_similarity, tf_similarity func);

#ifdef __cplusplus
}
#endif

#endif
