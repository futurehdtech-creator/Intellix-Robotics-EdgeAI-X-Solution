/*******************************************************************************
 * face_database.c
 *
 * History:
 *  2020/07/23 - [Du You] create file
 *
 * Copyright (c) 2020 Ambarella International LP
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
#include <ctype.h>

#include <signal.h>
#include <unistd.h>
#include <linux/fb.h>
#include <getopt.h>
#include <termios.h>

#include <eazyai.h>

#include "calc.h"
#include "mfn_face_db.h"
#include "fixed_binary_db.h"
#include "face_database.h"

#define MAX_PATH_STRLEN	256

enum {
	FACE_RECORD_STEP_STOP,
	FACE_RECORD_STEP_START,
	FACE_RECORD_STEP_RECORDING,
};

typedef struct face_database_ctx_s {
	int has_init;
	int log_level;
	float similarity;

	struct termios kb_init_settings;
	struct termios kb_new_settings;
	char database_dir[MAX_PATH_STRLEN + 1];
	uint8_t *database;
	uint32_t database_size;
	int total_malloc_size;

	mfn_face_t recording_face;
	int record_step;
	int stored_log_level;
} face_database_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static face_database_ctx_t face_database_ctx;

static void face_database_init_keyboard(face_database_ctx_t *face_database_ctx)
{
	tcgetattr(STDIN_FILENO, &face_database_ctx->kb_init_settings);
	face_database_ctx->kb_new_settings = face_database_ctx->kb_init_settings;
	face_database_ctx->kb_new_settings.c_lflag &= ~ICANON;
	face_database_ctx->kb_new_settings.c_lflag &= ~ECHO;
	face_database_ctx->kb_new_settings.c_cc[VMIN] = 1;
	face_database_ctx->kb_new_settings.c_cc[VTIME] = 0;
	tcsetattr(0, TCSANOW, &face_database_ctx->kb_new_settings);
}

static void face_database_close_keyboard(face_database_ctx_t *face_database_ctx)
{
	tcsetattr(STDIN_FILENO, TCSANOW, &face_database_ctx->kb_init_settings);
}

static int face_database_scan_keyboard_hit(face_database_ctx_t *face_database_ctx, char *ch)
{
	fd_set rfds;
	struct timeval tv;
	int rval = 0;

	face_database_init_keyboard(face_database_ctx);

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

	face_database_close_keyboard(face_database_ctx);

	return rval;
}

static int face_database_show_info(face_database_ctx_t *face_database_ctx)
{
	int rval = 0;
	unsigned int max_item_num;
	unsigned int db_size;
	mfn_face_t *face = NULL;

	do {
		RVAL_OK(query_binary_db_info(face_database_ctx->database, &max_item_num, &db_size));
		printf("Data base size: %d\nItem number: %d\n", db_size, max_item_num);
		printf("Names:\n");
		for (unsigned int i = 0; i < max_item_num; i++)
		{
			face = (mfn_face_t *)iterate_item(face_database_ctx->database, i);
			printf("%u. %s\n", i + 1, face->name);
		}
	} while (0);

	return rval;
}

static int face_database_is_name_exist(face_database_ctx_t *face_database_ctx, const char *name, int *is_exist)
{
	int rval = 0;
	unsigned int max_item_num;
	unsigned int db_size;
	mfn_face_t *face = NULL;

	do {
		if (is_exist == NULL) {
			EA_LOG_ERROR("is_exist is NULL\n");
			rval = -1;
			break;
		}

		*is_exist = 0;
		RVAL_OK(query_binary_db_info(face_database_ctx->database, &max_item_num, &db_size));
		for (unsigned int i = 0; i < max_item_num; i++)
		{
			face = (mfn_face_t *)iterate_item(face_database_ctx->database, i);
			if (strcmp(face->name, name) == 0) {
				*is_exist = 1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int face_database_add_face(face_database_ctx_t *face_database_ctx, mfn_face_t *new_face)
{
	int rval = 0;
	unsigned int max_item_num;
	unsigned int db_size;
	mfn_face_t *face_pos = NULL;
	int new_database_size;
	uint8_t *new_database = NULL;

	do {
		RVAL_OK(query_binary_db_info(face_database_ctx->database, &max_item_num, &db_size));
		for (unsigned int i = 0; i < max_item_num; i++)
		{
			mfn_face_t *face = (mfn_face_t *)iterate_item(face_database_ctx->database, i);
			if (strcmp(face->name, new_face->name) == 0) {
				face_pos = face;
				break;
			}
		}

		if (face_pos) {
			memcpy(face_pos, new_face, sizeof(mfn_face_t));
		} else {
			fixed_binary_db_header_t *header = (fixed_binary_db_header_t *)face_database_ctx->database;
			header->max_item_num++;
			new_database_size = face_database_ctx->database_size + sizeof(mfn_face_t);
			new_database = (uint8_t *)malloc(new_database_size);
			if (new_database == NULL) {
				EA_LOG_ERROR("malloc() failed\n");
				rval = -1;
				break;
			}

			face_database_ctx->total_malloc_size += new_database_size;
			memcpy(new_database, face_database_ctx->database, face_database_ctx->database_size);
			memcpy(new_database + face_database_ctx->database_size, new_face, sizeof(mfn_face_t));

			free(face_database_ctx->database);
			face_database_ctx->total_malloc_size -= face_database_ctx->database_size;

			face_database_ctx->database = new_database;
			face_database_ctx->database_size = new_database_size;
		}
	} while (0);

	return rval;
}

static int face_database_remove_face(face_database_ctx_t *face_database_ctx, const char *face_name)
{
	int rval = 0;
	unsigned int max_item_num;
	unsigned int db_size;
	mfn_face_t *face_pos = NULL;
	mfn_face_t *face = NULL;

	do {
		RVAL_OK(query_binary_db_info(face_database_ctx->database, &max_item_num, &db_size));
		for (unsigned int i = 0; i < max_item_num; i++)
		{
			face = (mfn_face_t *)iterate_item(face_database_ctx->database, i);
			if (strcmp(face->name, face_name) == 0) {
				face_pos = (mfn_face_t *)remove_item(face_database_ctx->database, i);
				break;
			}
		}

		if (face_pos == NULL) {
			rval = -1;
		}

	} while (0);

	return rval;
}

static int write_database_file(face_database_ctx_t *face_database_ctx)
{
	int rval = 0;
	FILE *fp = NULL;
	char database_path[MAX_PATH_STRLEN + 1] = {0};
	size_t num;

	do {
		snprintf(database_path, sizeof(database_path), "%s", face_database_ctx->database_dir);
		strncat(database_path, DATABASE_FILE_NAME, MAX_PATH_STRLEN - strlen(database_path));

		fp = fopen(database_path, "wb");
		if (fp == NULL) {
			EA_LOG_ERROR("fopen() failed\n");
			rval = -1;
			break;
		}

		num = fwrite((uint8_t *)face_database_ctx->database, 1,
			face_database_ctx->database_size, fp);
		if (num == face_database_ctx->database_size) {
			printf("\nface database saved in %s.\n", database_path);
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

int face_database_init(const char *input_dir, int log_level)
{
	int rval = 0;
	uint32_t file_size;
	char database_path[MAX_PATH_STRLEN + 1] = {0};
	FILE *fp;
	size_t num;

	EA_LOG_SET_LOCAL(log_level);
	memset(&face_database_ctx, 0, sizeof(face_database_ctx_t));

	face_database_ctx.has_init = 1;
	face_database_ctx.log_level = log_level;
	face_database_ctx.record_step = FACE_RECORD_STEP_STOP;
	snprintf(face_database_ctx.database_dir, sizeof(face_database_ctx.database_dir), "%s", input_dir);

	do {
		snprintf(database_path, sizeof(database_path), "%s", face_database_ctx.database_dir);
		strncat(database_path, DATABASE_FILE_NAME, MAX_PATH_STRLEN - strlen(database_path));

		fp = fopen(database_path, "rb");
		if (fp == NULL) {
			EA_LOG_NOTICE("%s is not existed. Creating an empty database.\n", database_path);
			face_database_ctx.database = (uint8_t *)malloc(sizeof(fixed_binary_db_header_t));
			if (face_database_ctx.database == NULL) {
				EA_LOG_ERROR("malloc() failed\n");
				rval = -1;
				break;
			}

			face_database_ctx.total_malloc_size += sizeof(fixed_binary_db_header_t);
			face_database_ctx.database_size = sizeof(fixed_binary_db_header_t);

			fixed_binary_db_header_t *header = (fixed_binary_db_header_t *)face_database_ctx.database;
			header->version_magic = 0xcaac85f0;
			header->max_item_num = 0;
			header->item_size = sizeof(mfn_face_t);

			fp = fopen(database_path, "wb");
			if (fp == NULL) {
				EA_LOG_ERROR("fopen() failed\n");
				rval = -1;
				break;
			}

			num = fwrite((uint8_t *)face_database_ctx.database, 1,
				face_database_ctx.database_size, fp);
			if (num == face_database_ctx.database_size) {
				EA_LOG_NOTICE("face database saved in %s\n", database_path);
			} else {
				EA_LOG_ERROR("fwrite failed\n");
				fclose(fp);
				rval = -1;
				break;
			}

			fclose(fp);
			break;
		}

		if (fseek(fp, 0, SEEK_END) < 0) {
			EA_LOG_ERROR("fseek() failed, %s\n", database_path);
			fclose(fp);
			rval = -1;
			break;
		}

		file_size = ftell(fp);

		if (fseek(fp, 0, SEEK_SET) < 0) {
			EA_LOG_ERROR("fseek() failed, %s\n", database_path);
			fclose(fp);
			rval = -1;
			break;
		}

		face_database_ctx.database = (uint8_t *)malloc(file_size);
		if (face_database_ctx.database == NULL) {
			EA_LOG_ERROR("malloc() failed\n");
			rval = -1;
			break;
		}

		face_database_ctx.total_malloc_size += file_size;
		face_database_ctx.database_size = file_size;

		num = fread(face_database_ctx.database, 1, file_size, fp);
		if (num == file_size) {
			EA_LOG_NOTICE("read database binary from %s\n", database_path);
		} else {
			EA_LOG_ERROR("fread() failed, %s\n", database_path);
			fclose(fp);
			rval = -1;
			break;
		}

		fclose(fp);

		EA_LOG_NOTICE("face_database malloc total %d bytes\n", face_database_ctx.total_malloc_size);
	} while (0);

	return rval;
}

void face_database_deinit()
{
	if (face_database_ctx.has_init) {
	}

	EA_LOG_NOTICE("face_database_deinit_context\n");
}

const char *face_database_check(float *feature_vector, float *similarity)
{
	int rval = 0;
	const char *most_similar_name = NULL;
	int i;

	do {
		RVAL_ASSERT(feature_vector != NULL);
		RVAL_ASSERT(similarity != NULL);

		EA_LOG_DEBUG("feature map %d numbers\n", D_MFN_FACE_EV_LEN);
		if (face_database_ctx.log_level >= EA_LOG_LEVEL_DEBUG) {
			for (i = 0; i < D_MFN_FACE_EV_LEN; i++) {
				if (i > 0 && (i % 8) == 0) {
					printf("\n");
				}
				printf("%f", feature_vector[i]);
			}

			printf("\n");
		}

		if (face_database_ctx.database) {
			most_similar_name = mfn_find_most_similar_face(face_database_ctx.database, feature_vector, similarity, cosine_similarity_quadratic);
		}
	} while (0);

	if (rval < 0) {
		most_similar_name = NULL;
		*similarity = 0.0f;
	}

	return most_similar_name;
}

int face_database_record(float feature_vectors[][D_MFN_FACE_EV_LEN], int count)
{
	int rval = 0;
	char ch;
	int choice;
	char answer;
	char name[D_MFN_FACE_NAME_LEN];
	int is_exist;

	do {
		RVAL_OK(face_database_scan_keyboard_hit(&face_database_ctx, &ch));
		if (ch == '\0') {
			break;
		}

		switch (ch) {
		case 'f':
			if (face_database_ctx.record_step == FACE_RECORD_STEP_STOP) {
				face_database_ctx.stored_log_level = EA_LOG_GET_GLOBAL();
				EA_LOG_SET_GLOBAL(EA_LOG_LEVEL_ERROR);

				do {
					printf("\nAnything to do on the face database?\n");
					printf("1. Show database information.\n");
					printf("2. Record a new face.\n");
					printf("3. Remove a face record.\n");
					rval = scanf("%d", &choice);
					while (getchar() != '\n');
					if (rval != 1 || (choice != 1 && choice != 2 && choice != 3)) {
						printf("Wrong choice.\n");
					} else {
						break;
					}
				} while (1);

				if (choice == 1) {
					face_database_show_info(&face_database_ctx);
					EA_LOG_SET_GLOBAL(face_database_ctx.stored_log_level);
				} else if (choice == 2) {
					do {
						printf("Start recording 9 views of a person's face.\n");
						printf("Input name no more than %d ('q' to exit):\n", D_MFN_FACE_NAME_LEN - 1);
						rval = scanf("%s", name);
						while (getchar() != '\n');
						if (rval != 1 || strlen(name) > D_MFN_FACE_NAME_LEN - 1) {
							printf("Wrong name.\n");
						} else {
							RVAL_OK(face_database_is_name_exist(&face_database_ctx, name, &is_exist));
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

					if (strcmp(name, "q") == 0) {
						EA_LOG_SET_GLOBAL(face_database_ctx.stored_log_level);
					} else {
						face_database_ctx.recording_face.cur_num = 0;
						RVAL_OK(mfn_face_update_name(&face_database_ctx.recording_face, name));

						face_database_ctx.record_step = FACE_RECORD_STEP_RECORDING;
						printf("\nType 'r' to record view %d in %d of %s\n",
							face_database_ctx.recording_face.cur_num + 1, D_MFN_FACE_EV_NUM, face_database_ctx.recording_face.name);
					}
				} else {
					do {
						printf("Input name to remove, no more than %d ('q' to exit):\n", D_MFN_FACE_NAME_LEN - 1);
						rval = scanf("%s", name);
						while (getchar() != '\n');
						if (rval != 1 || strlen(name) > D_MFN_FACE_NAME_LEN - 1) {
							printf("Wrong name.\n");
						} else {
							if (strcmp(name, "q") == 0) {
								EA_LOG_SET_GLOBAL(face_database_ctx.stored_log_level);
								break;
							}

							RVAL_OK(face_database_is_name_exist(&face_database_ctx, name, &is_exist));
							if (is_exist) {
								RVAL_OK(face_database_remove_face(&face_database_ctx, name));
								face_database_ctx.database_size -= sizeof(mfn_face_t);
								RVAL_OK(write_database_file(&face_database_ctx));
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
			if (face_database_ctx.record_step == FACE_RECORD_STEP_RECORDING) {
				if (count == 1) {
					if (face_database_ctx.recording_face.cur_num < D_MFN_FACE_EV_NUM) {
						// face_database_ctx.recording_face.cur_num is updated inside mfn_face_insert_eigenvalue()
						RVAL_OK(mfn_face_insert_eigenvalue(&face_database_ctx.recording_face, feature_vectors[0]));
					}

					if (face_database_ctx.recording_face.cur_num < D_MFN_FACE_EV_NUM) {
						printf("\nType 'r' to record view %d in %d of %s\n",
							face_database_ctx.recording_face.cur_num + 1, D_MFN_FACE_EV_NUM, face_database_ctx.recording_face.name);
					} else {
						RVAL_OK(face_database_add_face(&face_database_ctx, &face_database_ctx.recording_face));
						RVAL_OK(write_database_file(&face_database_ctx));

						EA_LOG_SET_GLOBAL(face_database_ctx.stored_log_level);
						face_database_ctx.record_step = FACE_RECORD_STEP_STOP;
					}
				} else {
					printf("\nMake sure one and only one face is detected.\n");
					printf("\nType 'r' to record view %d in %d of %s\n",
						face_database_ctx.recording_face.cur_num + 1, D_MFN_FACE_EV_NUM, face_database_ctx.recording_face.name);
				}
			}
			break;
		default :
			break;
		}

		if (rval < 0) {
			break;
		}
	} while (0);

	return rval;
}
