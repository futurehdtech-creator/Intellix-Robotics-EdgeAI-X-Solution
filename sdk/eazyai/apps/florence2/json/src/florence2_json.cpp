/*******************************************************************************
 * florence2_json.cpp
 *
 * History:
 *  2025/03/24 - [Ying-Jie Xue] created file.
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <eazyai.h>
#include "cJSON.h"
#include "florence2_json.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int extract_json_msg(cJSON *node, florence2_recv_msg_t *recv_data)
{
	int rval = EA_SUCCESS;
	size_t length = 0;

	do {
		if (strcmp(node->string, FLORENCE_JSON_NODE_SEQ_NUM) == 0) {
			EA_R_ASSERT(node->type == cJSON_Number);
			recv_data->seq_num = node->valueint;
		} else if (strcmp(node->string, FLORENCE_JSON_NODE_PROMPT_ID) == 0) {
			EA_R_ASSERT(node->type == cJSON_Number);
			recv_data->prompt_id = node->valueint;
		} else if (strcmp(node->string, FLORENCE_JSON_NODE_PROMPT) == 0) {
			EA_R_ASSERT(node->type == cJSON_String);
			length = strlen(node->valuestring);
			if (length >= MAX_PROMPT_LEN) {
				length = MAX_PROMPT_LEN - 1;
				EA_LOG_ERROR("length of model name exceed buf size: %d.\n", MAX_PROMPT_LEN);
			}
			strncpy(recv_data->prompt, node->valuestring, length);
			recv_data->prompt[length] = '\0';
		} else if (strcmp(node->string, FLORENCE_JSON_NODE_IMAGE_PATH) == 0) {
			EA_R_ASSERT(node->type == cJSON_String);
			length = strlen(node->valuestring);
			if (length >= MAX_PATH_STRLEN) {
				length = MAX_PATH_STRLEN - 1;
				EA_LOG_ERROR("length of img path exceed buf size: %d.\n", MAX_PATH_STRLEN);
			}
			strncpy(recv_data->image_path, node->valuestring, length);
			recv_data->image_path[length] = '\0';
		} else if (strcmp(node->string, FLORENCE_JSON_NODE_IMAGE_WIDTH) == 0) {
			EA_R_ASSERT(node->type == cJSON_Number);
			// recv_data->image_width = node->valueint;
		} else if (strcmp(node->string, FLORENCE_JSON_NODE_IMAGE_HEIGHT) == 0) {
			EA_R_ASSERT(node->type == cJSON_Number);
			// recv_data->image_height = node->valueint;
		} else if (strcmp(node->string, FLORENCE_JSON_NODE_IMAGE_PITCH) == 0) {
			EA_R_ASSERT(node->type == cJSON_Number);
			// recv_data->image_pitch = node->valueint;
		} else {
			EA_LOG_ERROR("Get unknow key of json:%s \n",node->string);
		}
	} while (0);

	return rval;
}

int florence2_parse_json_from_client(const char *json_data, florence2_recv_msg_t *recv_data)
{
	int rval = EA_SUCCESS;
	cJSON *root = NULL;
	cJSON *childNode = NULL;
	int i = 0, node_size = 0;

	do {
		EA_R_ASSERT(json_data != NULL);

		root = cJSON_Parse(json_data);
		EA_R_ASSERT(root != NULL);

		node_size = cJSON_GetArraySize(root);
		for (i = 0; i < node_size; i++) {
			childNode = cJSON_GetArrayItem(root, i);
			if (childNode == NULL) {
				continue;
			}
			EA_R_OK(extract_json_msg(childNode, recv_data));
		}
	} while (0);

	cJSON_Delete(root);

	return rval;
}

// Used to create a JSON array containing two double precision floating-point numbers
static cJSON* cJSON_CreateDoubleArray(double x, double y) {
	// creat a JSON array
	cJSON *array = cJSON_CreateArray();

	// Add x and y as double precision floating-point numbers to the array
	cJSON_AddItemToArray(array, cJSON_CreateNumber(x));
	cJSON_AddItemToArray(array, cJSON_CreateNumber(y));

	return array;
}

int florence2_creat_json_to_client(char **json_buf, florence2_send_msg_t *send_data)
{
	int rval = EA_SUCCESS;
	cJSON *root = NULL;

	do {
		root = cJSON_CreateObject();
		EA_R_ASSERT(root != NULL);

		cJSON_AddNumberToObject(root, FLORENCE_JSON_NODE_SEQ_NUM, send_data->seq_num);
		cJSON_AddNumberToObject(root, FLORENCE_JSON_NODE_PROMPT_ID, send_data->prompt_id);
		cJSON_AddStringToObject(root, FLORENCE_JSON_NODE_PROMPT, send_data->prompt);
		cJSON_AddStringToObject(root, FLORENCE_JSON_NODE_LABEL, send_data->label);

		if (send_data->florence2_info != NULL) {
			// creat regions Array
			cJSON *regions = cJSON_CreateArray();
			EA_R_ASSERT(regions != NULL);
			for (int i = 0; i < send_data->florence2_info->region_num; i++) {
				// creat region_json object
				cJSON *region_json  = cJSON_CreateObject();
				EA_R_ASSERT(regions != NULL);
				cJSON_AddStringToObject(region_json, FLORENCE_JSON_NODE_LABEL, send_data->florence2_info->regions[i].label);
				cJSON_AddStringToObject(region_json, FLORENCE_JSON_NODE_REGION_TEXT, send_data->florence2_info->regions[i].region_text);
				cJSON_AddNumberToObject(region_json, FLORENCE_JSON_NODE_POINT_NUM, send_data->florence2_info->regions[i].point_num);
				// creat points Array
				cJSON *points = cJSON_CreateArray();
				for (int j = 0; j < send_data->florence2_info->regions[i].point_num; j++) {
					// Create and add point groups to points
					cJSON_AddItemToArray(points, cJSON_CreateDoubleArray(send_data->florence2_info->regions[i].points[j].x,
										send_data->florence2_info->regions[i].points[j].y));
				}
				//  Add the points array to the region object
				cJSON_AddItemToObject(region_json, FLORENCE_JSON_NODE_POINTS, points);
				// Add the region object to the regions array
				cJSON_AddItemToArray(regions, region_json);
			}
			// Add regions array to root object
			cJSON_AddItemToObject(root, FLORENCE_JSON_NODE_REGIONS, regions);
		}

		*json_buf = cJSON_Print(root);

		cJSON_Delete(root);
	} while (0);

	if (rval < 0) {
		cJSON_Delete(root);
	}

	return rval;
}
