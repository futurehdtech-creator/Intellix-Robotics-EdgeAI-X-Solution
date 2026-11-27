/*******************************************************************************
 * data_base.h
 *
 * History:
 *  2024/10/24 - [Wei Liu] create file
 *
 * Copyright (c) 2024 Ambarella International LP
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

#ifndef _TRACK_ANYTHING_DB_H_
#define _TRACK_ANYTHING_DB_H_

#ifdef __cplusplus
extern "C" {
#endif

#define TA_DATABASE_FILE_NAME      "database.bin"
#define TA_DATABASE_EV_NAME_LEN     (32)
#define TA_DATABASE_MAX_EV_NUM      (9)
#define TA_DATABASE_MAX_EV_LEN      (1024)
#define TA_DATABASE_MAX_PATH_STRLEN (256)

typedef struct {
	char name[TA_DATABASE_EV_NAME_LEN];
	unsigned int cur_num;
	float feature[TA_DATABASE_MAX_EV_NUM][TA_DATABASE_MAX_EV_LEN];
} pdb_item_t;

typedef float (*cal_similarity)(float *vec_1, float *vec_2, int vec_length);

int feature_database_init(const char *input_dir, int feature_len, int log_level);
void feature_database_deinit();
const char *feature_database_check(float *feature_vector, float *similarity, int *feature_id);
int feature_database_record(float feature_vector[TA_DATABASE_MAX_EV_LEN], int feature_num);
int feature_database_record_file_mode(float feature_vector[TA_DATABASE_MAX_EV_LEN], int feature_num);

#ifdef __cplusplus
}
#endif

#endif
