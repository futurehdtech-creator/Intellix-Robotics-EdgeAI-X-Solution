/*******************************************************************************
 * data_base.c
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <termios.h>
#include <eazyai.h>
#include "data_base.h"
#include "fixed_image_db.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

enum {
	RECORD_PROCESS_OFF = 0,
	RECORD_PROCESS_ON = 1,
};

typedef struct feature_database_ctx_s {
	int has_init;
	int log_level;
	float similarity;

	struct termios kb_init_settings;
	struct termios kb_new_settings;
	char database_dir[TA_DATABASE_MAX_PATH_STRLEN];
	uint8_t *database;
	uint32_t database_size;
	int total_malloc_size;

	pdb_item_t recording_feature;
	int recording_feature_len; // cnt

	int record_status;
	int stored_log_level;
} feature_database_ctx_t;

static feature_database_ctx_t feature_database_ctx;

static int feature_update_name(pdb_item_t *feature, char *name)
{
	if (feature && name) {
		if (strlen(name) < sizeof(feature->name)) {
			memset(feature->name, 0, sizeof(feature->name));
			snprintf(feature->name, sizeof(feature->name), "%s", name);
			return 0;
		}
		printf("name too long\n");
		return (-2);
	}
	printf("null params\n");
	return (-1);
}

static int feature_db_insert_eigenvalue(pdb_item_t *feature, float *ev)
{
	if (feature && ev) {
		if (feature->cur_num < TA_DATABASE_MAX_EV_NUM) {
			memcpy(feature->feature[feature->cur_num], ev, sizeof(float) * feature_database_ctx.recording_feature_len);
			feature->cur_num++;
			return 0;
		}
		printf("Reach max feature number.");
		return (-2);
	}

	return (-1);
}

static const char *find_most_similar_feature(void *db, float *ev, float *most_similarity, int *feature_id, cal_similarity func)
{
	if (db && ev && func) {
		unsigned int i = 0, j = 0, num = 0;
		pdb_item_t *feature = NULL;
		int top_id = 0;

		if (!query_image_db_info(db, &num, NULL)) {
			float m_similarity = 0, cur_similarity = 0;
			const char *cur_name = NULL;
			// return most similarity view from all recorded feature views
			for (i = 0; i < num; i++) {
				feature = (pdb_item_t *)iterate_item(db, i);
				for (j = 0; j < feature->cur_num; j++) {
					cur_similarity = func(feature->feature[j], ev, feature_database_ctx.recording_feature_len);
					// printf("cur_similarity: %f\n", cur_similarity);
					if (cur_similarity > m_similarity) {
						m_similarity = cur_similarity;
						cur_name = feature->name;
						top_id = i;
					}
				}
			}
			if (most_similarity) {
				most_similarity[0] = m_similarity;
				feature_id[0] = top_id;
			}
			return cur_name;
		} else {
			printf("Fail to query db!\n");
		}
	}

	printf("NULL params\n");
	return NULL;
}

static float cosine_similarity_quadratic(float *data_1, float *data_2, int len)
{
	int i = 0;
	float sum1 = 0;
	float sum2 = 0;
	float sum3 = 0;

	for (i = 0; i < len; i ++) {
		sum1 += data_1[i] * data_1[i];
		sum2 += data_2[i] * data_2[i];
		sum3 += data_1[i] * data_2[i];
	}

	if (0 > sum3) {
		return 0;
	}
	return sqrt((sum3 * sum3) / (sum1 * sum2));
}

static void feature_database_init_keyboard(feature_database_ctx_t *feature_database_ctx)
{
	tcgetattr(STDIN_FILENO, &feature_database_ctx->kb_init_settings);
	feature_database_ctx->kb_new_settings = feature_database_ctx->kb_init_settings;
	feature_database_ctx->kb_new_settings.c_lflag &= ~ICANON;
	feature_database_ctx->kb_new_settings.c_lflag &= ~ECHO;
	feature_database_ctx->kb_new_settings.c_cc[VMIN] = 1;
	feature_database_ctx->kb_new_settings.c_cc[VTIME] = 0;
	tcsetattr(0, TCSANOW, &feature_database_ctx->kb_new_settings);
}

static void feature_database_close_keyboard(feature_database_ctx_t *feature_database_ctx)
{
	tcsetattr(STDIN_FILENO, TCSANOW, &feature_database_ctx->kb_init_settings);
}

static int feature_database_scan_keyboard_hit(feature_database_ctx_t *feature_database_ctx, char *ch)
{
	fd_set rfds;
	struct timeval tv;
	int rval = 0;

	feature_database_init_keyboard(feature_database_ctx);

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

	feature_database_close_keyboard(feature_database_ctx);

	return rval;
}

static int feature_database_show_info(feature_database_ctx_t *feature_database_ctx)
{
	unsigned int rval = 0;
	unsigned int max_item_num;
	unsigned int db_size;
	pdb_item_t *feature = NULL;

	do {
		RVAL_OK(query_image_db_info(feature_database_ctx->database, &max_item_num, &db_size));
		printf("Data base size: %d\nItem number: %d\n", db_size, max_item_num);
		printf("Names:\n");
		for (unsigned int i = 0; i < max_item_num; i++)
		{
			feature = (pdb_item_t *)iterate_item(feature_database_ctx->database, i);
			printf("%u. %s\n", i + 1, feature->name);
		}
	} while (0);

	return rval;
}

static int feature_database_is_name_exist(feature_database_ctx_t *feature_database_ctx, const char *name, int *is_exist)
{
	unsigned int rval = 0;
	unsigned int max_item_num;
	unsigned int db_size;
	pdb_item_t *feature = NULL;

	do {
		if (is_exist == NULL) {
			EA_LOG_ERROR("is_exist is NULL\n");
			rval = -1;
			break;
		}

		*is_exist = 0;
		RVAL_OK(query_image_db_info(feature_database_ctx->database, &max_item_num, &db_size));
		for (unsigned int i = 0; i < max_item_num; i++)
		{
			feature = (pdb_item_t *)iterate_item(feature_database_ctx->database, i);
			if (strcmp(feature->name, name) == 0) {
				*is_exist = 1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int feature_database_add_instance(feature_database_ctx_t *feature_database_ctx, pdb_item_t *new_instance)
{
	unsigned int rval = 0;
	unsigned int max_item_num;
	unsigned int db_size;
	pdb_item_t *instance_pos = NULL;
	int new_database_size;
	uint8_t *new_database = NULL;

	do {
		RVAL_OK(query_image_db_info(feature_database_ctx->database, &max_item_num, &db_size));
		for (unsigned int i = 0; i < max_item_num; i++) {
			pdb_item_t *instance = (pdb_item_t *)iterate_item(feature_database_ctx->database, i);
			if (strcmp(instance->name, new_instance->name) == 0) {
				instance_pos = instance;
				break;
			}
		}

		if (instance_pos) {
			memcpy(instance_pos, new_instance, sizeof(pdb_item_t));
		} else {
			fixed_image_db_header_t *header = (fixed_image_db_header_t *)feature_database_ctx->database;
			header->max_item_num++;
			new_database_size = feature_database_ctx->database_size + sizeof(pdb_item_t);
			new_database = (uint8_t *)malloc(new_database_size);
			if (new_database == NULL) {
				EA_LOG_ERROR("malloc() failed\n");
				rval = -1;
				break;
			}

			feature_database_ctx->total_malloc_size += new_database_size;
			memcpy(new_database, feature_database_ctx->database, feature_database_ctx->database_size);
			memcpy(new_database + feature_database_ctx->database_size, new_instance, sizeof(pdb_item_t));

			free(feature_database_ctx->database);
			feature_database_ctx->total_malloc_size -= feature_database_ctx->database_size;

			feature_database_ctx->database = new_database;
			feature_database_ctx->database_size = new_database_size;
		}
	} while (0);

	return rval;
}

static int feature_database_remove_instance(feature_database_ctx_t *feature_database_ctx, const char *feature_name)
{
	unsigned int rval = 0;
	unsigned int max_item_num;
	unsigned int db_size;
	pdb_item_t *instance_pos = NULL;
	pdb_item_t *instance = NULL;

	do {
		RVAL_OK(query_image_db_info(feature_database_ctx->database, &max_item_num, &db_size));
		for (unsigned int i = 0; i < max_item_num; i++) {
			instance = (pdb_item_t *)iterate_item(feature_database_ctx->database, i);
			if (strcmp(instance->name, feature_name) == 0) {
				instance_pos = (pdb_item_t *)remove_item(feature_database_ctx->database, i);
				break;
			}
		}

		if (instance_pos == NULL) {
			rval = -1;
		}

	} while (0);

	return rval;
}

static int write_database_file(feature_database_ctx_t *feature_database_ctx)
{
	int rval = 0;
	FILE *fp = NULL;
	char database_path[TA_DATABASE_MAX_PATH_STRLEN + 1] = {0};
	size_t num;

	do {
		snprintf(database_path, sizeof(database_path), "%s", feature_database_ctx->database_dir);
		strncat(database_path, TA_DATABASE_FILE_NAME, TA_DATABASE_MAX_PATH_STRLEN - strlen(database_path));
		printf("database path: %s\n", database_path);
		fp = fopen(database_path, "wb");
		if (fp == NULL) {
			EA_LOG_ERROR("fopen() failed\n");
			rval = -1;
			break;
		}

		num = fwrite((uint8_t *)feature_database_ctx->database, 1,
			feature_database_ctx->database_size, fp);
		if (num == feature_database_ctx->database_size) {
			printf("\nfeature database saved in %s.\n", database_path);
		} else {
			EA_LOG_ERROR("fwrite failed\n");
			fclose(fp);
			rval = -1;
			break;
		}

		fclose(fp);
	} while (0);

	return rval;
}

// initialize database from NULL or the existed db bin file.
// input_dir: fwrite(input_dir)
int feature_database_init(const char *input_dir, int feature_len, int log_level)
{
	int rval = 0;
	uint32_t file_size;
	char database_path[TA_DATABASE_MAX_PATH_STRLEN + 1] = {0};
	FILE *fp;
	size_t num;

	EA_LOG_SET_LOCAL(log_level);
	memset(&feature_database_ctx, 0, sizeof(feature_database_ctx_t));

	feature_database_ctx.has_init = 1;
	feature_database_ctx.log_level = log_level;
	feature_database_ctx.record_status = RECORD_PROCESS_OFF;
	feature_database_ctx.recording_feature_len = feature_len;
	snprintf(feature_database_ctx.database_dir, sizeof(feature_database_ctx.database_dir), "%s", input_dir);

	do {
		snprintf(database_path, sizeof(database_path), "%s", feature_database_ctx.database_dir);
		strncat(database_path, TA_DATABASE_FILE_NAME, TA_DATABASE_MAX_PATH_STRLEN - strlen(database_path));// max num of len to copy

		fp = fopen(database_path, "rb");
		if (fp == NULL) {
			EA_LOG_NOTICE("%s is not existed. Creating an empty database.\n", database_path);
			feature_database_ctx.database = (uint8_t *)malloc(sizeof(fixed_image_db_header_t));
			if (feature_database_ctx.database == NULL) {
				EA_LOG_ERROR("malloc() failed\n");
				printf("1\n");
				rval = -1;
				break;
			}

			feature_database_ctx.total_malloc_size += sizeof(fixed_image_db_header_t);
			feature_database_ctx.database_size = sizeof(fixed_image_db_header_t);
			fixed_image_db_header_t *header = (fixed_image_db_header_t *)feature_database_ctx.database;
			header->version_magic = 0xcaac85f0;
			header->max_item_num = 0;
			header->item_size = sizeof(pdb_item_t);

			fp = fopen(database_path, "wb");
			if (fp == NULL) {
				EA_LOG_ERROR("fopen() failed\n");
				printf("2\n");
				rval = -1;
				break;
			}

			num = fwrite((uint8_t *)feature_database_ctx.database, 1,
				feature_database_ctx.database_size, fp);
			if (num == feature_database_ctx.database_size) {
				EA_LOG_NOTICE("face database saved in %s\n", database_path);
			} else {
				EA_LOG_NOTICE("fwrite failed\n");
				printf("3\n");
				fclose(fp);
				rval = -1;
				break;
			}

			fclose(fp);
			break;
		}

		if (fseek(fp, 0, SEEK_END) < 0) {
			EA_LOG_ERROR("fseek() failed, %s\n", database_path);
			printf("4\n");
			fclose(fp);
			rval = -1;
			break;
		}

		file_size = ftell(fp);

		if (fseek(fp, 0, SEEK_SET) < 0) {
			EA_LOG_ERROR("fseek() failed, %s\n", database_path);
			fclose(fp);
			printf("5\n");
			rval = -1;
			break;
		}

		feature_database_ctx.database = (uint8_t *)malloc(file_size);
		if (feature_database_ctx.database == NULL) {
			EA_LOG_ERROR("malloc failed\n");
			printf("6\n");
			rval = -1;
			break;
		}

		feature_database_ctx.total_malloc_size += file_size;
		feature_database_ctx.database_size = file_size;

		num = fread(feature_database_ctx.database, 1, file_size, fp);
		if (num == file_size) {
			EA_LOG_NOTICE("read database image from %s\n", database_path);
		} else {
			EA_LOG_ERROR("fread() failed, %s\n", database_path);
			fclose(fp);
			printf("7\n");
			rval = -1;
			break;
		}

		fclose(fp);
		EA_LOG_NOTICE("feature_database malloc total %d bytes\n", feature_database_ctx.total_malloc_size);
	} while (0);

	return rval;
}

void feature_database_deinit()
{
	if (feature_database_ctx.has_init) {
	}
	EA_LOG_NOTICE("feature_database_deinit_context\n");
}

const char *feature_database_check(float *feature_vector, float *similarity, int *feature_id)
{
	int rval = 0;
	const char *most_similar_name = NULL;
	int i;

	do {
		RVAL_ASSERT(feature_vector != NULL);
		RVAL_ASSERT(similarity != NULL);
		if (feature_database_ctx.database) {
			most_similar_name = find_most_similar_feature(feature_database_ctx.database, feature_vector, similarity, feature_id, cosine_similarity_quadratic);
		}
	} while(0);

	if (rval < 0) {
		most_similar_name = NULL;
		*similarity = 0.0f;
	}

	return most_similar_name;
}

int feature_database_record(float feature_vector[TA_DATABASE_MAX_EV_LEN], int feature_num)
{
	int rval = 0;
	char ch;
	int choice;
	char name[TA_DATABASE_EV_NAME_LEN];
	char answer;
	int is_exist;
	do {
		RVAL_OK(feature_database_scan_keyboard_hit(&feature_database_ctx, &ch));
		if (ch == '\0') {
			break;
		}

		switch (ch) {
			case 'f':
				if (feature_database_ctx.record_status == RECORD_PROCESS_OFF) {
					feature_database_ctx.stored_log_level = EA_LOG_GET_GLOBAL();
					EA_LOG_SET_GLOBAL(EA_LOG_LEVEL_ERROR);
					do {
						printf("\nAnything to do on the feature database?\n");
						printf("1. Show database information.\n");
						printf("2. Record an instance in database.\n");
						printf("3. Remove an instance record\n");
						rval = scanf("%d", &choice);
						while (getchar() != '\n');
						if (rval != 1 || (choice != 1 && choice != 2 && choice != 3)) {
							printf("Wrong choice.\n");
						} else {
							break;
						}
					} while (1);

					if (choice == 1) {
						feature_database_show_info(&feature_database_ctx);
						EA_LOG_SET_GLOBAL(feature_database_ctx.stored_log_level);
					} else if (choice == 2) {
						do {
							printf("Start recording instance from current frame [%s]\n", feature_database_ctx.database_dir);
							printf("Input name no more than %d ('q' to exit):\n", TA_DATABASE_EV_NAME_LEN - 1);
							rval = scanf("%s", name);
							while (getchar() != '\n');
							if (rval != 1 || strlen(name) > TA_DATABASE_EV_NAME_LEN - 1) {
								printf("Wrong name.\n");
							} else {
								RVAL_OK(feature_database_is_name_exist(&feature_database_ctx, name, &is_exist));
								if (is_exist) {
									do {
										printf("%s is already in database. Overwrite?(y/n)\n", name);
										rval = scanf("%c", &answer);
										while (getchar() != '\n');
										if (rval != 1 || (answer != 'y' && answer != 'n')) {
											printf("Wrong choice.\n");
										} else {
											break;
										}
									} while (1);

									if (answer == 'y') {
										break;
									}
								} else {
									break;
								}
							}
						} while (1);

						if (strcmp(name , "q") == 0) {
							EA_LOG_SET_GLOBAL(feature_database_ctx.stored_log_level);
						} else {
							feature_database_ctx.recording_feature.cur_num = 0;
							RVAL_OK(feature_update_name(&feature_database_ctx.recording_feature, name));
							feature_database_ctx.record_status = RECORD_PROCESS_ON;
							printf("\n => Type 'r' to record object from current frame. ");
							printf("Make sure only one object is in the view.\n");
						}
					} else {
						do {
							printf("Input name to remove, no more than %d ('q' to exit):\n", TA_DATABASE_EV_NAME_LEN - 1);
							rval = scanf("%s", name);
							while (getchar() != '\n');
							if (rval != 1 || strlen(name) > TA_DATABASE_EV_NAME_LEN - 1) {
								printf("Wrong name.\n");
							} else {
								if (strcmp(name, "q") == 0) {
									EA_LOG_SET_GLOBAL(feature_database_ctx.stored_log_level);
									break;
								}

								RVAL_OK(feature_database_is_name_exist(&feature_database_ctx, name, &is_exist));
								if (is_exist) {
									RVAL_OK(feature_database_remove_instance(&feature_database_ctx, name));
									feature_database_ctx.database_size -= sizeof(pdb_item_t);
									RVAL_OK(write_database_file(&feature_database_ctx));
									printf("%s is removed from database.\n", name);
								} else {
									printf("%s is not in database.\n", name);
								}
							}
						} while (1);
					}
				}
				break;
			case 'r':
				if (feature_database_ctx.record_status == RECORD_PROCESS_ON) {
					if (feature_num == 1) {
						if (feature_database_ctx.recording_feature.cur_num < TA_DATABASE_MAX_EV_NUM) {
							RVAL_OK(feature_db_insert_eigenvalue(&feature_database_ctx.recording_feature, feature_vector));
						}
						printf("\n Type 'r' to record view, cur num %d (max %d, 'q' to exit)\n",
							feature_database_ctx.recording_feature.cur_num,
							TA_DATABASE_MAX_EV_NUM);
					} else {
						printf("\n[WARNING] Make sure one and only one object is detected.\n");
					}
				}
				break;
			case 'q':
				if (feature_database_ctx.record_status == RECORD_PROCESS_ON) {
					RVAL_OK(feature_database_add_instance(&feature_database_ctx, &feature_database_ctx.recording_feature));
					RVAL_OK(write_database_file(&feature_database_ctx));
					EA_LOG_SET_GLOBAL(feature_database_ctx.stored_log_level);
					feature_database_ctx.record_status = RECORD_PROCESS_OFF;
				}
				break;
			default:
				break;
		}

		if (rval < 0) {
			break;
		}
	} while (0);

	return rval;
}

int feature_database_record_file_mode(float feature_vector[TA_DATABASE_MAX_EV_LEN], int feature_num)
{
	int rval = 0;
	int choice;
	char name[TA_DATABASE_EV_NAME_LEN];
	char answer;
	int is_exist;

	do {
		do {
			if (feature_database_ctx.record_status == RECORD_PROCESS_OFF) {
				feature_database_ctx.stored_log_level = EA_LOG_GET_GLOBAL();
				EA_LOG_SET_GLOBAL(EA_LOG_LEVEL_ERROR);
				do {
					printf("\nAnything to do on the feature database?\n");
					printf("1. Show database information.\n");
					printf("2. Record an instance in database.\n");
					printf("3. Remove an instance record\n");
					printf("4. exit \n");
					rval = scanf("%d", &choice);
					while (getchar() != '\n');
					if (rval != 1 || (choice != 1 && choice != 2 && choice != 3 && choice != 4)) {
						printf("Wrong choice.\n");
					} else {
						break;
					}
				} while (1);

				if (choice == 1) {
					feature_database_show_info(&feature_database_ctx);
					EA_LOG_SET_GLOBAL(feature_database_ctx.stored_log_level);
				} else if (choice == 2) {
					do {
						printf("Start recording instance from current frame [%s]\n", feature_database_ctx.database_dir);
						printf("Input name no more than %d ('q' to exit):\n", TA_DATABASE_EV_NAME_LEN - 1);
						rval = scanf("%s", name);
						while (getchar() != '\n');
						if (rval != 1 || strlen(name) > TA_DATABASE_EV_NAME_LEN - 1) {
							printf("Wrong name.\n");
						} else {
							RVAL_OK(feature_database_is_name_exist(&feature_database_ctx, name, &is_exist));
							if (is_exist) {
								do {
									printf("%s is already in database. Overwrite?(y/n)\n", name);
									rval = scanf("%c", &answer);
									while (getchar() != '\n');
									if (rval != 1 || (answer != 'y' && answer != 'n')) {
										printf("Wrong choice.\n");
									} else {
										break;
									}
								} while (1);

								if (answer == 'y') {
									break;
								}
							} else {
								break;
							}
						}
					} while (1);

					if (strcmp(name , "q") == 0) {
						EA_LOG_SET_GLOBAL(feature_database_ctx.stored_log_level);
						feature_database_ctx.record_status = RECORD_PROCESS_OFF;
						rval = -1;
						break;
					} else {
						feature_database_ctx.recording_feature.cur_num = 0;
						RVAL_OK(feature_update_name(&feature_database_ctx.recording_feature, name));
						feature_database_ctx.record_status = RECORD_PROCESS_ON;
						continue;
					}
				} else if (choice == 3) {
					do {
						printf("Input name to remove, no more than %d ('q' to exit):\n", TA_DATABASE_EV_NAME_LEN - 1);
						rval = scanf("%s", name);
						while (getchar() != '\n');
						if (rval != 1 || strlen(name) > TA_DATABASE_EV_NAME_LEN - 1) {
							printf("Wrong name.\n");
						} else {
							if (strcmp(name, "q") == 0) {
								EA_LOG_SET_GLOBAL(feature_database_ctx.stored_log_level);
								feature_database_ctx.record_status = RECORD_PROCESS_OFF;
								rval = -1;
								break;
							}

							RVAL_OK(feature_database_is_name_exist(&feature_database_ctx, name, &is_exist));
							if (is_exist) {
								RVAL_OK(feature_database_remove_instance(&feature_database_ctx, name));
								feature_database_ctx.database_size -= sizeof(pdb_item_t);
								RVAL_OK(write_database_file(&feature_database_ctx));
								printf("%s is removed from database.\n", name);
							} else {
								printf("%s is not in database.\n", name);
							}
						}
					} while (1);
					if (rval < 0) {
						break;
					}
				} else {
					EA_LOG_SET_GLOBAL(feature_database_ctx.stored_log_level);
					feature_database_ctx.record_status == RECORD_PROCESS_OFF;
					rval = -1;
					break;
				}
			}

			if (feature_database_ctx.record_status == RECORD_PROCESS_ON) {
				if (feature_num == 1) {
					if (feature_database_ctx.recording_feature.cur_num < TA_DATABASE_MAX_EV_NUM) {
						RVAL_OK(feature_db_insert_eigenvalue(&feature_database_ctx.recording_feature, feature_vector));
						RVAL_OK(feature_database_add_instance(&feature_database_ctx, &feature_database_ctx.recording_feature));
						RVAL_OK(write_database_file(&feature_database_ctx));
						printf("\n Record views from custom folder, cur num %d (max %d, exit while all the files are recorded or reach cnt limit)\n",
							feature_database_ctx.recording_feature.cur_num,
							TA_DATABASE_MAX_EV_NUM);
						break;
					}
				} else {
					printf("\n[WARNING] Skipped as mutli objects are detected.\n");
				}
			}
		} while (1);

	} while (0);

	return rval;
}
