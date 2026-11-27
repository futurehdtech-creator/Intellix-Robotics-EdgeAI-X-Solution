/*******************************************************************************
 * eazyai_helper_json_parse.cpp
 *
 * History:
 *  2025/07/16  - [Qiangqiang Zhang] created
 *
 * Copyright (C) 2025 Ambarella International LP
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
#include <string.h>

#include "eazyai.h"
#include "cJSON.h"
#include "eazyai_helper_socket.h"
#include "eazyai_helper_json_parse.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define SEND_JSON_START "[amba_json_start]"
#define SEND_JSON_END "[amba_json_end]"

static int fill_in_struct(cJSON *node, eazyai_helper_json_ctx_t *eazyai_helper_json_ctx)
{
	int rval = EA_SUCCESS;
	size_t len =0;

	do {
		if (strcmp(node->string, "topic_id") == 0) {
			EA_R_ASSERT(node->type == cJSON_Number);
			eazyai_helper_json_ctx->topic_id = node->valueint;
			printf("get topic_id:%d \n", eazyai_helper_json_ctx->topic_id);
		} else if (strcmp(node->string, "prompt") == 0) {
			EA_R_ASSERT(node->type == cJSON_String);
			len = strlen(node->valuestring);
			if (len >= EAZYAI_HELPER_MAX_PROMPT_LENGTH) {
				len = EAZYAI_HELPER_MAX_PROMPT_LENGTH - 1;
				printf("Error: length of prompt exceed buf size.\n");
			}
			strncpy(eazyai_helper_json_ctx->prompt, node->valuestring, len);
			eazyai_helper_json_ctx->prompt[len] = '\0';
			printf("get prompt: [%s] \n", eazyai_helper_json_ctx->prompt);
		} else {
			printf("Get unknow key of json:%s \n", node->string);
		}
	} while (0);
	return rval;
}

static void refresh_eazyai_helper_json(eazyai_helper_json_ctx_t *eazyai_helper_json_ctx)
{
	eazyai_helper_json_ctx->topic_id = -1;
	memset(eazyai_helper_json_ctx->prompt, 0, EAZYAI_HELPER_MAX_PROMPT_LENGTH);
}

int eazyai_helper_parse_json(eazyai_helper_json_ctx_t *eazyai_helper_json_ctx, const char *str)
{
	int rval = EA_SUCCESS;
	int node_size = 0;
	cJSON *root = NULL;
	cJSON *childNode = NULL;
	int i = 0;

	do {
		refresh_eazyai_helper_json(eazyai_helper_json_ctx);
		root = cJSON_Parse(str);
		if(root == NULL)
		{
			printf("json pack into cjson error...\n");
			const char *error_ptr = cJSON_GetErrorPtr();
			if (error_ptr != NULL)
			{
				printf("Parse json failed before: [%s]\n", error_ptr);
			}
			rval = EA_FAIL;
			break;
		} else {
			node_size = cJSON_GetArraySize(root);
			for (i = 0; i < node_size; ++i) {
				childNode = cJSON_GetArrayItem(root, i);
				if (childNode == NULL) {
					continue;
				}
				fill_in_struct(childNode, eazyai_helper_json_ctx);
			}
		}
	} while (0);
	if (root) {
		cJSON_Delete(root);
	}

	return rval;
}

//dump json str to char *send_buf
int eazyai_helper_compose_json(char *send_buf, int topic_id, char *answer_words, char *repeat, int is_answer_complete)
{
	int rval = EA_SUCCESS;
	cJSON *root = NULL;
	int len = 0;

	do {
		root=cJSON_CreateObject();
		if (!root)
		{
			printf("Error before: [%s]\n",cJSON_GetErrorPtr());
			rval = EA_FAIL;
			break;
		} else {
			strncpy(send_buf, SEND_JSON_START, strlen(SEND_JSON_START) + 1);
			cJSON_AddNumberToObject(root, "topic_id", topic_id);
			cJSON_AddStringToObject(root, "answer", answer_words);
			if (repeat) {
				cJSON_AddStringToObject(root, "error_msg", repeat);
			}
			cJSON_AddNumberToObject(root, "is_answer_complete", is_answer_complete);
			if(cJSON_PrintPreallocated(root, send_buf + strlen(SEND_JSON_START), EAZYAI_HELPER_SOCKET_BUFF_SIZE - strlen(SEND_JSON_START) - 1, 1) == 0) {
				printf("dump json fail.\n");
				rval = EA_FAIL;
				break;
			}
			len = strlen(send_buf);
			if (len + strlen(SEND_JSON_END) >= EAZYAI_HELPER_SOCKET_BUFF_SIZE) {
				printf("Warning, The piece send is too long, exceed buffer size, the piece output is incomplete!!!\n");
				strncpy(send_buf + len - strlen(SEND_JSON_END) - 1, SEND_JSON_END, strlen(SEND_JSON_END) + 1);
			} else {
				strncpy(send_buf + len, SEND_JSON_END, strlen(SEND_JSON_END) + 1);
			}
		}
		if (root) {
			cJSON_Delete(root);
		}
	} while (0);
	return rval;
}