/*******************************************************************************
 * data_base.c
 *
 * History:
 *  2024/01/24  - [Sikun Liu] created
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <libgen.h>

#include "core/ea_log.h"
#include "core/ea_tensor.h"
#include <eazyai.h>
#include "data_base.h"
#include "reid.h"
#include "reid_yolov3.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define REID_MAX(a, b) ((a) > (b) ? (a) : (b))

static float matmul_1d(float *a, float *b)
{
	float ret = 0.0;
	int i = 0;
	for (i = 0; i < REID_FEATURE_SIZE; ++i) {
		ret += a[i] * b[i];
	}
	return ret;
}

int match_person(database_t *database, float *feature_data, char *label, float *score_reid, ea_16_colors_t *color)
{
	int rval = EA_SUCCESS;
	feature_data_t *data_struct = NULL;
	int num_data = 0;
	int i = 0;
	int top_id = 0;
	float top_score = 0.0, temp_score = 0.0;

	do {
		RVAL_ASSERT(database);
		RVAL_ASSERT(feature_data);
		data_struct = database->data;
		num_data = database->num_data;
		for (i = 0; i < num_data; ++i) {
			temp_score = matmul_1d(feature_data, data_struct[i].vector);
			if (temp_score > top_score) {
				top_id = i;
				top_score = temp_score;
			}
		}
		RVAL_OK(snprintf(label, MAX_LABEL_LEN, "%s %.1f", data_struct[top_id].name, top_score));
		*color = data_struct[top_id].box_color;
		*score_reid = top_score;
	} while (0);

	return rval;
}

static int updata_database_struct(database_t *database)
{
	int rval = EA_SUCCESS;
	const char *database_path = NULL;
	DIR *dir = NULL, *dir_inter = NULL;
	struct dirent *entry = NULL, *entry_inter = NULL;
	int data_num = 0;
	feature_data_t *data_struct = NULL;
	size_t elements_read;
	ea_16_colors_t color_temp = EA_16_COLORS_BLUE;
	do {
		data_struct = database->data;
		database_path = database->data_path;
		RVAL_OK(access(database_path, F_OK));
		dir = opendir(database_path);
		RVAL_ASSERT(dir);
		RVAL_OK(chdir(database_path));
		FILE *f_bin_read = NULL;
		int one_person_data_num = 0;
		while ((entry = readdir(dir)) != NULL) {
			if (entry->d_type == DT_DIR) {
				if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
					printf("read %s's data\n", entry->d_name);
					RVAL_OK(chdir(database_path));
					dir_inter = opendir(entry->d_name);
					RVAL_ASSERT(dir_inter);
					RVAL_OK(chdir(entry->d_name));
					one_person_data_num = 0;
					while ((entry_inter = readdir(dir_inter)) != NULL) {
						if (entry_inter->d_type == DT_REG) {
							if (strstr(entry_inter->d_name, ".bin") == NULL) {
								continue;
							}
							if (++data_num > REID_MAX_QUERY_NUM) {
								printf("The maximum capacity of the database has been reached, and the data of %s has not been read.\n", entry->d_name);
								continue;
							}
							++one_person_data_num;
							strncpy(data_struct[data_num - 1].name, entry->d_name, REID_MAX_NAME_LEN);
							f_bin_read = fopen(entry_inter->d_name, "rb");
							RVAL_ASSERT(f_bin_read);
							elements_read = fread(data_struct[data_num - 1].vector, sizeof(float), REID_FEATURE_SIZE, f_bin_read);
							fclose(f_bin_read);
							data_struct[data_num - 1].box_color = color_temp;
						}
					}
					++color_temp;
					if (color_temp == EA_16_COLORS_MAX_NUM) {
						color_temp = EA_16_COLORS_BLUE;
					}
					printf("read %s's data num:%d \n", entry->d_name, one_person_data_num);
					closedir(dir_inter);
					dir_inter = NULL;
				}
			}
		}
		database->num_data = data_num;
		closedir(dir);
		dir = NULL;
	} while(0);
	if (dir) {
		closedir(dir);
	}
	if (dir_inter) {
		closedir(dir_inter);
	}
	return rval;
}

int database_init(database_t *database, const char *data_path, reid_backbone_t *reid_backbone)
{
	int rval = EA_SUCCESS;
	int len = 0;
	do {
		RVAL_ASSERT(data_path);
		RVAL_ASSERT(database);
		if (access(data_path, F_OK) != 0) {
			printf("create path:%s\n", data_path);
			RVAL_OK(mkdir(data_path, 0777));
		}
		RVAL_OK(chdir(data_path));
		RVAL_ASSERT(getcwd(database->data_path,REID_MAX_DATA_PATH));
		memset(database->data, 0, REID_MAX_QUERY_NUM * sizeof(feature_data_t));
		database->num_data = 0;
		database->record_process = REID_RECORD_OFF;
		RVAL_OK(updata_database_struct(database));
	} while(0);

	return rval;
}

static int person_database_scan_keyboard_hit(char *ch)
{
	fd_set rfds;
	struct timeval tv;
	int rval = EA_SUCCESS;

	do {
		FD_ZERO(&rfds);
		FD_SET(0, &rfds);

		tv.tv_sec = 0;
		tv.tv_usec = 0;

		rval = select(1, &rfds, NULL, NULL, &tv);
		if (rval < 0) {
			EA_LOG_ERROR("select() failed\n");
			*ch = '\0';
			break;
		} else if (rval > 0) {
			*ch = getchar();
			break;
		} else {
			*ch = '\0';
			break;
		}
	} while (0);

	return rval;
}

static int person_database_show_info(const char *data_path)
{
	int rval = EA_SUCCESS;
	int all_data_num = 0, person_num = 0, person_data_num = 0;
	DIR *dir = NULL, *dir_inter = NULL;
	struct dirent *entry = NULL, *entry_inter = NULL;

	do {
		RVAL_ASSERT(data_path);
		RVAL_OK(access(data_path, F_OK));
		dir = opendir(data_path);
		RVAL_ASSERT(dir);
		RVAL_OK(chdir(data_path));
		printf("database summery:\n");
		while ((entry = readdir(dir)) != NULL) {
			if (entry->d_type == DT_DIR) {
				if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
					dir_inter = opendir(entry->d_name);
					RVAL_ASSERT(dir_inter);
					person_data_num = 0;
					while ((entry_inter = readdir(dir_inter)) != NULL) {
						if (entry_inter->d_type == DT_REG) {
							if (strstr(entry_inter->d_name, ".bin") != NULL) {
								++person_data_num;
								++all_data_num;
							}
						}
					}
					++person_num;
					printf("person name:%s \t data num:%d \n", entry->d_name, person_data_num);
					closedir(dir_inter);
					dir_inter = NULL;
				}
			}
		}
		printf("all person num:%d \t all data num:%d \n", person_num, all_data_num);
		if (all_data_num > REID_MAX_QUERY_NUM) {
			printf("warnning!!! current data num is %d, exceed database's capacity %d\n", all_data_num, REID_MAX_QUERY_NUM);
			printf("warnning!!! recommend you to delete some data or change marco MAX_QUERY_NUM and recomplie this program\n");
		}
	} while (0);
	if (dir) {
		closedir(dir);
	}
	if (dir_inter) {
		closedir(dir_inter);
	}

	return rval;
}

static int is_numeric(const char *str) {
	int i = 0;
	while (str[i] != '\0') {
		if (str[i] < '0' || str[i] > '9') {
			return 0;
		}
		i++;
	}
	return 1;
}

static int record_one_pic(database_t *person_database_ctx, reid_backbone_t *reid_backbone)
{
	int rval = EA_SUCCESS;
	const char *dir = NULL, *file = NULL;
	char* extension_pos = NULL;
	char *path = NULL, *base_name = NULL;
	DIR *dir_ctx = NULL;
	struct dirent *entry = NULL;
	int path_size = 0;
	int save_file_name = 0;
	ea_tensor_t *input_tensor = NULL;
	FILE *f_bin_write = NULL;
	do {
		input_tensor = reid_backbone->input_tensor;
		dir = person_database_ctx->data_path;
		file = person_database_ctx->cur_record_person_name;
		path = (char *)malloc(125);
		RVAL_OK(chdir(person_database_ctx->data_path));
		if (access(file, F_OK) != 0) {
			printf("create path:%s/%s\n", dir, file);
			RVAL_OK(mkdir(file, 0777));
		}
		dir_ctx = opendir(file);
		RVAL_ASSERT(dir_ctx);
		while ((entry = readdir(dir_ctx)) != NULL) {
			if (entry->d_type == DT_REG) {
				extension_pos = strrchr(entry->d_name, '.');
				strncpy(path, entry->d_name, extension_pos - entry->d_name);
				path[extension_pos - entry->d_name] = '\0';
				if (is_numeric(path)) {
					save_file_name = REID_MAX(atoi(path),save_file_name);
				}
			}
		}
		++save_file_name;
		RVAL_OK(chdir(file));
		snprintf(path, 125, "%d.jpg", save_file_name);
		ea_utils_env_callbacks_register();
		ea_tensor_to_jpeg(input_tensor, EA_TENSOR_COLOR_MODE_RGB, path);
		printf("picture saved in path:${database_path}%s/%s\n", file, path);
		snprintf(path, 125, "%d.bin", save_file_name);
		f_bin_write = fopen(path, "wb");
		RVAL_ASSERT(f_bin_write);
		fwrite(reid_backbone->out_feature, sizeof(float), REID_FEATURE_SIZE, f_bin_write);
		fclose(f_bin_write);
		printf("bin file saved in path:${database_path}%s/%s\n", file, path);
	} while (0);
	if (path) {
		free(path);
	}
	if (dir_ctx) {
		closedir(dir_ctx);
	}

	return rval;
}

static int delete_person(const char *name, database_t *person_database_ctx)
{
	int rval = EA_SUCCESS;
	DIR *dir_ctx = NULL;
	struct dirent *entry = NULL;

	do {
		RVAL_ASSERT(name);
		RVAL_OK(chdir(person_database_ctx->data_path));
		if(access(name,F_OK) !=0) {
			printf("The data of person %s doesn't exit, nothing to delete.\n",name);
		} else {
			printf("Delete the data of person %s.\n",name);
			dir_ctx = opendir(name);
			RVAL_ASSERT(dir_ctx);
			RVAL_OK(chdir(name));
			while ((entry = readdir(dir_ctx)) != NULL) {
				if (entry->d_type == DT_REG) {
					RVAL_OK(remove(entry->d_name));
				}
			}
			closedir(dir_ctx);
			dir_ctx = NULL;
			RVAL_OK(chdir(person_database_ctx->data_path));
			RVAL_OK(rmdir(name));
		}
	} while (0);

	if (dir_ctx) {
		closedir(dir_ctx);
		dir_ctx = NULL;
	}

	return rval;
}

int loop_person_database_record(reid_backbone_t *reid_backbone, int detect_num, database_t *database)
{
	int rval = EA_SUCCESS;
	char ch = '\0';
	int choice = 0;
	static char name[REID_MAX_NAME_LEN];
	int valid_box_num = 0;
	int i = 0;
	ea_tensor_t *input_img = reid_backbone->input_tensor;

	do {
		RVAL_ASSERT(reid_backbone);
		RVAL_ASSERT(database);
		RVAL_OK(person_database_scan_keyboard_hit(&ch));
		if (ch == '\0') {
			break;
		}
		switch (ch) {
		case 'f':
			if (database->record_process == REID_RECORD_OFF) {
				do {
					printf("\nAnything to do on the person database?\n");
					printf("1. Show database information.\n");
					printf("2. Record a new person.\n");
					printf("3. Remove a person record.\n");
					rval = scanf("%d", &choice);
					while (getchar() != '\n');
					if (rval != 1 || (choice != 1 && choice != 2 && choice != 3)) {
						printf("Wrong choice.\n");
					} else {
						break;
					}
				} while (1);
				if (choice == 1) {  //Show database information
					person_database_show_info(database->data_path);
				} else if (choice == 2) {   //Record a new person
					printf("Start recording pictures of person.\n");
					printf("Input name no more than %d ('q' to exit):\n", REID_MAX_NAME_LEN - 1);
					rval = scanf("%s", name);
					while (getchar() != '\n');
					if (rval != 1 || strlen(name) > REID_MAX_NAME_LEN - 1) {
						printf("Wrong name.\n");
					} else {
						if (strcmp(name, "q") == 0) {
							break;
						}
						strncpy(database->cur_record_person_name, name, REID_MAX_NAME_LEN - 1);
						database->cur_record_person_name[REID_MAX_NAME_LEN - 1] = '\0';
						printf("recording pictures of %s.\n", database->cur_record_person_name);
						database->record_process = REID_RECORD_ON;
					}
					printf("press r to record, q to quit.\n");
				} else if (choice == 3) {   //Remove a person record
					printf("Input person name to be deleted:\n");
					printf("Input name no more than %d ('q' to exit):\n", REID_MAX_NAME_LEN - 1);
					rval = scanf("%s", name);
					while (getchar() != '\n');
					if (rval != 1 || strlen(name) > REID_MAX_NAME_LEN - 1) {
						printf("Wrong name.\n");
					} else {
						if (strcmp(name, "q") == 0) {
							break;
						}
						delete_person(name, database);
						RVAL_OK(updata_database_struct(database));
					}
				}
			}
			break;
		case 'r':
			if (database->record_process == REID_RECORD_ON) {
				if (detect_num == 1) {
					RVAL_OK(record_one_pic(database, reid_backbone));
					printf("Record one picture, press q to quit record.\n");
				} else {
					printf("Make sure one and only one person is detected.\n");
				}
			}
			break;
		case 'q':
			if (database->record_process = REID_RECORD_ON) {
				database->record_process = REID_RECORD_OFF;
				RVAL_OK(updata_database_struct(database));
			}
			break;
		default :
			break;
		}
	} while (0);

	return rval;
}

void database_deinit(database_t *database)
{
	EA_LOG_NOTICE("database_deinit\n");
}