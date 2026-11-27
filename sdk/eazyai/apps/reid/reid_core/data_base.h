/*******************************************************************************
 * data_base.h
 *
 * History:
 *  2024/01/24 - [Sikun Liu] create file
 *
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

#ifndef _REID_DATA_BASE_H_
#define _REID_DATA_BASE_H_

#include "reid.h"

#ifdef __cplusplus
extern "C" {
#endif

#define REID_MAX_NAME_LEN (32)
#define REID_MAX_QUERY_NUM (64)
#define REID_MAX_DATA_PATH (1024)

typedef struct feature_data_s{
	int valid;
	char name[REID_MAX_NAME_LEN];
	float vector[REID_FEATURE_SIZE];
	ea_16_colors_t box_color;
} feature_data_t;

#define REID_RECORD_ON (1)
#define REID_RECORD_OFF (0)

typedef struct database_s{
	int record_process;
	char cur_record_person_name[REID_MAX_NAME_LEN];
	int num_data;
	feature_data_t data[REID_MAX_QUERY_NUM];
	char data_path[REID_MAX_DATA_PATH];  //absolute file address
} database_t;

int database_init(database_t *database, const char *data_path, reid_backbone_t *reid_backbone);
int match_person(database_t *database, float *feature_data, char *label, float *score_reid, ea_16_colors_t *color);
int loop_person_database_record(reid_backbone_t *reid_backbone, int detect_num, database_t *database);
void database_deinit(database_t *database);


#ifdef __cplusplus
}
#endif

#endif