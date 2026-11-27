/*******************************************************************************
 * florence2_json.h
 *
 * History:
 *  2025/03/04  - [Ying-Jie Xue] created
 *
 *
 * Copyright (c) 2025 Ambarella International LP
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

#ifndef __FLORENCE_JSON_H__
#define __FLORENCE_JSON_H__

#ifdef __cplusplus
extern "C" {
#endif

#define FLORENCE_JSON_NODE_SEQ_NUM               "seq_num"
#define FLORENCE_JSON_NODE_PROMPT                "prompt"
#define FLORENCE_JSON_NODE_PROMPT_ID             "prompt_id"
#define FLORENCE_JSON_NODE_LABEL                 "label"
#define FLORENCE_JSON_NODE_REGION_TEXT           "region_text"
#define FLORENCE_JSON_NODE_POINT_NUM             "point_num"
#define FLORENCE_JSON_NODE_POINTS                "points"
#define FLORENCE_JSON_NODE_REGIONS               "regions"

#define FLORENCE_JSON_NODE_IMAGE_PATH            "image_path"
#define FLORENCE_JSON_NODE_IMAGE_WIDTH           "image_width"
#define FLORENCE_JSON_NODE_IMAGE_HEIGHT          "image_height"
#define FLORENCE_JSON_NODE_IMAGE_PITCH           "image_pitch"

#define FLORENCE_JSON_START_TOKEN                "[amba_json_start]"
#define FLORENCE_JSON_END_TOKEN                  "[amba_json_end]"

#define MAX_PROMPT_LEN       (1024)
#define MAX_PATH_STRLEN      (256)

typedef struct florence2_recv_msg_s {
	int seq_num;
	int prompt_id;
	char prompt[MAX_PROMPT_LEN];
	char image_path[MAX_PATH_STRLEN];
} florence2_recv_msg_t;

typedef struct florence2_point_s {
	float x;
	float y;
} florence2_point_t;

typedef struct florence2_region_s {
	char label[MAX_PROMPT_LEN];
	char region_text[MAX_PROMPT_LEN];
	int point_num;
	florence2_point_t *points;
} florence2_region_t;

typedef struct florence2_regions_s {
	int region_num;
	florence2_region_t *regions;
} florence2_regions_t;

typedef struct florence2_send_msg_s {
	int seq_num;
	int prompt_id;
	char prompt[MAX_PROMPT_LEN];
	char label[MAX_PROMPT_LEN];
	florence2_regions_t *florence2_info;
} florence2_send_msg_t;


int florence2_parse_json_from_client(const char *json_data, florence2_recv_msg_t* recv_data);
int florence2_creat_json_to_client(char **json_buf, florence2_send_msg_t *send_data);

#ifdef __cplusplus
}
#endif

#endif
