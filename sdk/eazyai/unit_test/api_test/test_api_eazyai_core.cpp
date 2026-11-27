/*******************************************************************************
 * test_api_eazyai_core.c
 *
 * History:
 *  2022/12/09  - [Du You] created
 *
 *
 * Copyright (c) 2022 Ambarella International LP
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
#include <stdarg.h>
#include <ctype.h>
#include <climits>
#include <math.h>

#include <unistd.h>
#include <getopt.h>
#include <sys/ioctl.h>

#include <cavalry_ioctl.h>
#include <core/eazyai_core.h>

#include "fixture.h"

typedef struct test_params_s {
	char input_dir[MAX_PATH_STRLEN + 1];
	char common_dir[2 * MAX_PATH_STRLEN + 1];
	char arch_dir[MAX_PATH_STRLEN + 1];
	char output_dir[MAX_PATH_STRLEN + 1];
	char case_prefix[MAX_PATH_STRLEN + 1];
	int log_level;
	int break_failed;
	int help;
} test_params_t;

static test_params_t test_params;
static long test_gclk_vision_hz;
static unsigned long test_cavalry_mem_init_used_length;
ea_env_arch_t test_arch;
ea_env_cvflow_version_t test_cvflow_version;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
TEST_DEFINE();

const char *test_api_common_dir()
{
	return test_params.common_dir;
}

const char *test_api_arch_dir()
{
	return test_params.arch_dir;
}

const char *test_api_output_dir()
{
	return test_params.output_dir;
}

int file_binary_compare_equal(const char *file_path_1, const char *file_path_2)
{
	int rval = 0;
	FILE *f1 = NULL;
	FILE *f2 = NULL;
	size_t f1_size;
	size_t f2_size;
	uint8_t *f1_data = NULL;
	uint8_t *f2_data = NULL;
	size_t bytes_read;

	do {
		f1 = fopen(file_path_1, "rb");
		EA_R_ASSERT(f1 != NULL);
		f2 = fopen(file_path_2, "rb");
		EA_R_ASSERT(f2 != NULL);

		fseek(f1, 0L, SEEK_END);
		f1_size = ftell(f1);
		fseek(f1, 0L, SEEK_SET);
		fseek(f2, 0L, SEEK_END);
		f2_size = ftell(f2);
		fseek(f2, 0L, SEEK_SET);
		EA_R_ASSERT(f1_size == f2_size);

		f1_data = (uint8_t *)malloc(f1_size);
		EA_R_ASSERT(f1_data != NULL);
		f2_data = (uint8_t *)malloc(f2_size);
		EA_R_ASSERT(f2_data != NULL);

		bytes_read = fread(f1_data, 1, f1_size, f1);
		EA_R_ASSERT(bytes_read == f1_size);

		bytes_read = fread(f2_data, 1, f2_size, f2);
		EA_R_ASSERT(bytes_read == f2_size);

		EA_R_ASSERT(memcmp(f1_data, f2_data, f1_size) == 0);

		fclose(f1);
		fclose(f2);
	} while (0);

	if (rval < 0) {
		if (f1) {
			fclose(f1);
		}

		if (f2) {
			fclose(f2);
		}

		if (f1_data) {
			free(f1_data);
		}

		if (f2_data) {
			free(f2_data);
		}
	}

	return rval;
}

int tensor_data_compare_equal(ea_tensor_t *tensor_1, ea_tensor_t *tensor_2)
{
	int rval = 0;
	int element_size = 0;
	uint8_t *data_1 = NULL;
	uint8_t *data_2 = NULL;
	size_t i;

	do {
		EA_R_ASSERT(ea_tensor_shape(tensor_1)[EA_N] == ea_tensor_shape(tensor_2)[EA_N]);
		EA_R_ASSERT(ea_tensor_shape(tensor_1)[EA_C] == ea_tensor_shape(tensor_2)[EA_C]);
		EA_R_ASSERT(ea_tensor_shape(tensor_1)[EA_H] == ea_tensor_shape(tensor_2)[EA_H]);
		EA_R_ASSERT(ea_tensor_shape(tensor_1)[EA_W] == ea_tensor_shape(tensor_2)[EA_W]);
		EA_R_ASSERT(ea_tensor_data_format(tensor_1)->sign == ea_tensor_data_format(tensor_2)->sign);
		EA_R_ASSERT(ea_tensor_data_format(tensor_1)->datasize == ea_tensor_data_format(tensor_2)->datasize);
		EA_R_ASSERT(ea_tensor_data_format(tensor_1)->exp_offset == ea_tensor_data_format(tensor_2)->exp_offset);
		EA_R_ASSERT(ea_tensor_data_format(tensor_1)->exp_bits == ea_tensor_data_format(tensor_2)->exp_bits);

		switch (ea_tensor_data_format(tensor_1)->datasize) {
		case 0:
			element_size = 1;
			break;
		case 1:
			element_size = 2;
			break;
		case 2:
			element_size = 4;
			break;
		default :
			break;
		}

		EA_R_ASSERT(element_size != 0);

		data_1 = (uint8_t *)ea_tensor_data_for_read(tensor_1, EA_CPU);
		data_2 = (uint8_t *)ea_tensor_data_for_read(tensor_2, EA_CPU);
		for (i = 0; i < ea_tensor_shape(tensor_1)[EA_N] * ea_tensor_shape(tensor_1)[EA_C] * ea_tensor_shape(tensor_1)[EA_H]; i++) {
			EA_R_ASSERT(memcmp(data_1, data_2, ea_tensor_shape(tensor_1)[EA_W] * element_size) == 0);
			data_1 += ea_tensor_pitch(tensor_1);
			data_2 += ea_tensor_pitch(tensor_2);
		}
		EA_R_BREAK();
	} while (0);

	return rval;
}

static float float16_in_uint16_to_float32(uint16_t f16_in_u16)
{
	typedef union {
		float f32;
		uint32_t u32;
	} f32_u32_union_t;

	f32_u32_union_t magic = {.u32 = (254UL - 15UL) << 23};
	f32_u32_union_t was_infnan = {.u32 = (127UL + 16UL) << 23};
	f32_u32_union_t out = {.u32 = (f16_in_u16 & 0x7FFFU) << 13};

	out.f32 *= magic.f32;

	if (out.f32 >= was_infnan.f32)
	{
		out.u32 |= 255UL << 23;
	}

	out.u32 |= (f16_in_u16 & 0x8000U) << 16;

	return out.f32;
}

static int float16_in_uint16_compare_float32_equal(uint16_t f16, float f32)
{
	int rval = 0;
	float to_f32 = float16_in_uint16_to_float32(f16);

	if (abs(to_f32 - f32) > 1e-6) {
		rval = -1;
	}

	return rval;
}

int tensor_data_f16_f32_compare_equal(ea_tensor_t *f16_tensor, ea_tensor_t *f32_tensor)
{
	int rval = 0;
	const size_t *shape = NULL;
	uint16_t *f16_data = NULL;
	float *f32_data = NULL;
	size_t i, k;

	do {
		EA_R_ASSERT(ea_tensor_shape(f16_tensor)[EA_N] == ea_tensor_shape(f32_tensor)[EA_N]);
		EA_R_ASSERT(ea_tensor_shape(f16_tensor)[EA_C] == ea_tensor_shape(f32_tensor)[EA_C]);
		EA_R_ASSERT(ea_tensor_shape(f16_tensor)[EA_H] == ea_tensor_shape(f32_tensor)[EA_H]);
		EA_R_ASSERT(ea_tensor_shape(f16_tensor)[EA_W] == ea_tensor_shape(f32_tensor)[EA_W]);
		EA_R_ASSERT(ea_tensor_data_format(f16_tensor)->sign == 1);
		EA_R_ASSERT(ea_tensor_data_format(f16_tensor)->datasize == 1);
		EA_R_ASSERT(ea_tensor_data_format(f16_tensor)->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(f16_tensor)->exp_bits == 4);
		EA_R_ASSERT(ea_tensor_data_format(f32_tensor)->sign == 1);
		EA_R_ASSERT(ea_tensor_data_format(f32_tensor)->datasize == 2);
		EA_R_ASSERT(ea_tensor_data_format(f32_tensor)->exp_offset == 0);
		EA_R_ASSERT(ea_tensor_data_format(f32_tensor)->exp_bits == 7);

		f16_data = (uint16_t *)ea_tensor_data_for_read(f16_tensor, EA_CPU);
		f32_data = (float *)ea_tensor_data_for_read(f32_tensor, EA_CPU);
		shape = ea_tensor_shape(f16_tensor);
		for (i = 0; i < shape[EA_N] * shape[EA_C] * shape[EA_H]; i++) {
			for (k = 0; k < shape[EA_W]; k++) {
				EA_R_OK(float16_in_uint16_compare_float32_equal(f16_data[k], f32_data[k]));
			}
			EA_R_BREAK();

			f16_data = (uint16_t *)((uint8_t *)f16_data + ea_tensor_pitch(f16_tensor));
			f32_data = (float *)((uint8_t *)f32_data + ea_tensor_pitch(f32_tensor));
		}
		EA_R_BREAK();
	} while (0);

	return rval;
}

int manual_confirm(const char * question_format, ...)
{
	int rval = 0;
	char yes_or_no = 'n';

	do {
		va_list args;
   		va_start(args, question_format);
		vprintf(question_format, args);
		va_end(args);
		printf(" (y/n)");
		do {
			EA_R_OK(scanf("%c", &yes_or_no));
		} while (yes_or_no == '\n');
		EA_R_BREAK();

		EA_R_ASSERT(yes_or_no == 'y');

		do {
			EA_R_OK(scanf("%c", &yes_or_no)); // eat the mistaken-typing words like "yy".
		} while (yes_or_no != '\n');
	} while (0);

	return rval;
}

static void calc_expected_time_span(const int expected_time_us, int *span_lower, int *span_upper)
{
	if (span_lower != NULL && span_upper != NULL) {
		if (expected_time_us < 10 * 1000) {
			*span_lower = expected_time_us - 2 * 1000;
			*span_upper = expected_time_us + 2 * 1000;
		} else if (expected_time_us < 50 * 1000) {
			*span_lower = expected_time_us - 5 * 1000;
			*span_upper = expected_time_us + 5 * 1000;
		} else if (expected_time_us < 100 * 1000) {
			*span_lower = expected_time_us - 10 * 1000;
			*span_upper = expected_time_us + 10 * 1000;
		} else {
			*span_lower = expected_time_us - 20 * 1000;
			*span_upper = expected_time_us + 20 * 1000;
		}
	}
}

int vp_time_is_in_span(const arch_clock_time_pairs_t *pairs, int actual_time_us)
{
	int rval = 0;
	int span_lower;
	int span_upper;
	int expected_time_us;

	do {
		switch (test_arch) {
		case EA_ENV_ARCH_CV22:
			expected_time_us = pairs->cv22.time_us * pairs->cv22.clock_hz / test_gclk_vision_hz;
			calc_expected_time_span(expected_time_us, &span_lower, &span_upper);
			if (actual_time_us < span_lower || actual_time_us > span_upper) {
				rval = -1;
			}
			break;
		case EA_ENV_ARCH_CV2:
			expected_time_us = pairs->cv2.time_us * pairs->cv2.clock_hz / test_gclk_vision_hz;
			calc_expected_time_span(expected_time_us, &span_lower, &span_upper);
			if (actual_time_us < span_lower || actual_time_us > span_upper) {
				rval = -1;
			}
			break;
		case EA_ENV_ARCH_CV25:
			expected_time_us = pairs->cv22.time_us * pairs->cv22.clock_hz / test_gclk_vision_hz;
			calc_expected_time_span(expected_time_us, &span_lower, &span_upper);
			if (actual_time_us < span_lower || actual_time_us > span_upper) {
				rval = -1;
			}
			break;
		case EA_ENV_ARCH_CV28:
			expected_time_us = pairs->cv28.time_us * pairs->cv28.clock_hz / test_gclk_vision_hz;
			calc_expected_time_span(expected_time_us, &span_lower, &span_upper);
			if (actual_time_us < span_lower || actual_time_us > span_upper) {
				rval = -1;
			}
			break;
		case EA_ENV_ARCH_CV5:
			expected_time_us = pairs->cv5.time_us * pairs->cv5.clock_hz / test_gclk_vision_hz;
			calc_expected_time_span(expected_time_us, &span_lower, &span_upper);
			if (actual_time_us < span_lower || actual_time_us > span_upper) {
				rval = -1;
			}
			break;
		case EA_ENV_ARCH_CV52:
			expected_time_us = pairs->cv5.time_us * pairs->cv5.clock_hz / test_gclk_vision_hz;
			calc_expected_time_span(expected_time_us, &span_lower, &span_upper);
			if (actual_time_us < span_lower || actual_time_us > span_upper) {
				rval = -1;
			}
			break;
		default :
			EA_LOG_ERROR("ARCH is invalid: %d\n", test_arch);
			rval = -1;
			break;
		}
		EA_R_BREAK();

	} while (0);

	return rval;
}

#define	NO_ARG	0
#define	HAS_ARG	1

static struct option long_options[] = {
	{"input_dir", HAS_ARG, 0, 'i'},
	{"arch_dir", HAS_ARG, 0, 'a'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"break_failed", HAS_ARG, 0, 'b'},
	{"case_prefix", HAS_ARG, 0, 's'},
	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0}
};

static const char *short_options = "i:a:o:l:b:s:h";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tpath of folder containing test materials."},
	{"", "\t\tpath of folder containing arch-specific test materials."},
	{"", "\t\tpath of folder saving output files."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\tbreak when failed. 0=non break, 1=break."},
	{"", "\tprefix of cases to test."},
	{"", "\t\tshow detailed help information."},
};

const char *help_info =
	"Preconditions:\n"
	"  p00: power on\n"
	"       input dir with test materials, output dir\n"
	"  p01: modprobe cavalry;cavalry_load -f /lib/firmware/cavalry.bin -r\n"
	"       input dir with test materials, output dir\n"
	"  p02: quick_ipc.sh --stream_A 1080p --reallocate_mem overlay,0x00A00000\n"
	"       input dir with test materials, output dir\n"
	"  p03: quick_ipc.sh --hdmi 720p\n"
	"       input dir with test materials, output dir\n"
	"  p04: quick_ipc.sh --stream_A 1080p --hdmi 720p --reallocate_mem overlay,0x00A00000\n"
	"       input dir with test materials, output dir\n"
	"  p05: quick_ipc.sh --stream_A 1080p --enc_dummy_latency 4 --reallocate_mem overlay,0x01200000 --pyramid_scale_type 2 --pyramid_layer_1_rescale_size 720x480 --pyramid_manual_map 0x03\n"
	"       input dir with test materials, output dir\n"
	"  p06: quick_ipc.sh --stream_A 1080p --stream_B 720p --reallocate_mem overlay,0x00A00000\n"
	"       input dir with test materials, output dir\n"
	"\n"
	"The function name of each test case:\n"
	"  Prefix pxxa: needing pxx precondition, with auto confirming.\n"
	"  Prefix pxxm: needing pxx precondition, with manual confirming.\n"
	"  Full name: pxx[a/m]_[module name]_[ID]\n"
	"\n"
	"Test steps:\n"
	"  1. Copy the material files to the board, and create an output folder.\n"
	"     e.g.\n"
	"       SD card: /sdcard/mmcblk1/api_test/material\n"
	"       SD card: /sdcard/mmcblk1/api_test/material/cv2x\n"
	"       SD card: /sdcard/mmcblk1/api_test/out\n"
	"  2. Launch the command of precondition pxx.\n"
	"     e.g. p02\n"
	"       board # quick_ipc.sh --stream_A 1080p\n"
	"  3. Test all the cases needed the launched precondition. (for QA)\n"
	"     e.g. precondition p02 on CV22.\n"
	"       board # test_api_eazyai_core -i /sdcard/mmcblk1/api_test/material -o /sdcard/mmcblk1/api_test/out -a /sdcard/mmcblk1/api_test/material/cv2x --case_prefix p02\n"
	"  4. Repeat step 2 and step 3 for all the preconditions\n"
	"     The test report is printed and also saved in e.g. /sdcard/mmcblk1/api_test/out/report_p02.txt.\n"
	"  5. Use advanced test commands. (for Debug)\n"
	"     e.g. with error message.\n"
	"       board # test_api_eazyai_core --log_level 1 ...\n"
	"     e.g. with precondition p02, all auto cases/all manual cases/all auto cases for ea_env/all manual cases for ea_env/only case p01m_ea_env_01.\n"
	"       test_api_eazyai_core --case_prefix p02a/p02m/p02a_ea_env/p02m_ea_env/p01m_ea_env_01\n"
	"     e.g. break at first failed case.\n"
	"       test_api_eazyai_core --break_failed 1\n";

static void usage(void)
{
	printf("Options:\n");
	for (size_t i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; i++) {
		if (isalpha(long_options[i].val)) {
			printf("-%c ", long_options[i].val);
		} else {
			printf("   ");
		}
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0)
			printf(" [%s]", hint[i].arg);
		printf("\t%s\n", hint[i].str);
	}
}

static int parse_param(int argc, char **argv, test_params_t *params)
{
	int rval = 0;
	int ch;
	int option_index = 0;
	int value;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
			case 'i':
				value = strlen(optarg);
				if (value == 0) {
					printf("input_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("input_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->input_dir, sizeof(params->input_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->input_dir, "/", MAX_PATH_STRLEN - strlen(params->input_dir));
				}
				break;
			case 'a':
				value = strlen(optarg);
				if (value == 0) {
					printf("arch_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("arch_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->arch_dir, sizeof(params->arch_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->arch_dir, "/", MAX_PATH_STRLEN - strlen(params->arch_dir));
				}
				break;
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					printf("output_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_PATH_STRLEN) {
					printf("output_dir should be no more than %d characters, %s\n", MAX_PATH_STRLEN, optarg);
					rval = -1;
					break;
				}

				snprintf(params->output_dir, sizeof(params->output_dir), "%s", optarg);
				if (optarg[value - 1] != '/') {
					strncat(params->output_dir, "/", MAX_PATH_STRLEN - strlen(params->output_dir));
				}
				break;
			case 'l':
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
					printf("log level is wrong, %d\n", params->log_level);
					return -1;
				}
				break;
			case 'b':
				params->break_failed = atoi(optarg);
				break;
			case 's':
				strncpy(params->case_prefix, optarg, MAX_PATH_STRLEN);
				break;
			case 'h':
				params->help = 1;
				break;
			default:
				printf("unknown option found: %c\n", ch);
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, test_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(test_params_t));

	params->log_level = EA_LOG_LEVEL_NONE;
	params->break_failed = 0;

	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			rval = parse_param(argc, argv, params);
			if (rval < 0) {
				break;
			}

			if (params->help) {
				usage();
				printf("%s\n", help_info);
				exit(0);
			}
		}

		EA_LOG_SET_LOCAL(params->log_level);

		EA_LOG_NOTICE("test parameters:\n");
		EA_LOG_NOTICE("\tinput_dir path: %s\n", params->input_dir);
		EA_LOG_NOTICE("\tarch_dir path: %s\n", params->arch_dir);
		EA_LOG_NOTICE("\toutput_dir path: %s\n", params->output_dir);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\tbreak when failed: %d\n", params->break_failed);
		EA_LOG_NOTICE("\tThe prefix of cases to test: %s\n", params->case_prefix);

		if (strlen(params->input_dir) == 0) {
			printf("The parameter --input_dir is necessary.\n");
			rval = -1;
			break;
		}

		if (strlen(params->arch_dir) == 0) {
			printf("The parameter --arch_dir is necessary.\n");
			rval = -1;
			break;
		}

		if (strlen(params->output_dir) == 0) {
			printf("The parameter --output_dir is necessary.\n");
			rval = -1;
			break;
		}

		if (strlen(params->case_prefix) == 0) {
			printf("The parameter --case_prefix is necessary.\n");
			rval = -1;
			break;
		}

		snprintf(params->common_dir, sizeof(params->common_dir), "%s%s", params->input_dir, "common/");
	} while (0);

	return rval;
}

static int get_cavalry_mem_init_used_length()
{
	struct cavalry_usage_mem usage;
	int rval = 0;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));
		memset(&usage, 0, sizeof(usage));
		EA_R_OK(ioctl(ea_env_fd_cavalry(), CAVALRY_GET_USAGE_MEM, &usage));
		test_cavalry_mem_init_used_length = usage.used_length;
		ea_env_close();
	} while (0);

	if (rval < 0) {
		ea_env_close();
	}

	return rval;
}

static int pxx_cavalry_mem_is_free()
{
	struct cavalry_usage_mem usage;
	int rval = 0;

	do {
		EA_R_OK(ea_env_open(EA_ENV_ENABLE_CAVALRY));
		memset(&usage, 0, sizeof(usage));
		EA_R_OK(ioctl(ea_env_fd_cavalry(), CAVALRY_GET_USAGE_MEM, &usage));
		EA_R_ASSERT(usage.used_length == test_cavalry_mem_init_used_length);
		ea_env_close();
	} while (0);

	if (rval < 0) {
		ea_env_close();
	}

	return rval;
}

static long get_proc_ambarella_clock(const char *name)
{
	int rval = 0;
	FILE *clock_file = NULL;
	long clock_hz = -1;
	char *name_start = NULL;
	char *colon = NULL;
	char *hz_start = NULL;
	char buf[MAX_PATH_STRLEN + 1];

	do {
		clock_file = fopen("/proc/ambarella/clock", "r");
		EA_R_ASSERT(clock_file != NULL);

		memset(buf, '\0', MAX_PATH_STRLEN + 1);
		while(fgets(buf, MAX_PATH_STRLEN + 1, clock_file)) {
			name_start = strstr(buf, name);
			if (name_start) {
				colon = strstr(name_start, ":");
				EA_R_ASSERT(colon != NULL);
				hz_start = strstr(colon, "Hz");
				EA_R_ASSERT(hz_start != NULL);
				clock_hz = strtol(colon + 1, NULL, 10);
				EA_R_ASSERT(clock_hz >= 0 && clock_hz != LONG_MAX && clock_hz != LONG_MIN);
				break;
			}
		}
		EA_R_BREAK();

		EA_R_ASSERT(name_start != NULL);

		fclose(clock_file);
	} while (0);

	if (rval < 0) {
		if (clock_file) {
			fclose(clock_file);
		}

		clock_hz = -1;
	}

	return clock_hz;
}

int main(int argc, char **argv)
{
	int rval = 0;
	FILE *report_file = NULL;
	int i;
	char out_path[3 * MAX_PATH_STRLEN + 1] = {0};

	do {
		rval = ea_env_open(0);
		if (rval < 0) {
			printf("Failed in main: ea_env_open.");
			break;
		}

		test_arch = ea_env_arch();
		if (test_arch == EA_ENV_ARCH_INVALID){
			rval = -1;
			printf("Failed in main: arch is invalid.");
			break;
		}

		test_cvflow_version = ea_env_cvflow_version();
		if (test_cvflow_version == EA_ENV_CVFLOW_VERSION_INVALID){
			rval = -1;
			printf("Failed in main: cvflow_version is invalid.");
			break;
		}

		if (test_cvflow_version == EA_ENV_CVFLOW_V2) {
			test_gclk_vision_hz = get_proc_ambarella_clock("gclk_vision");
		} else if (test_cvflow_version == EA_ENV_CVFLOW_V3) {
			test_gclk_vision_hz = get_proc_ambarella_clock("gclk_nvp");
		} else {
			rval = -1;
			printf("Failed in main: unkown cvflow_version %d.", test_cvflow_version);
			break;
		}

		if (test_gclk_vision_hz <= 0) {
			rval = -1;
			printf("Failed in main: test_gclk_vision_hz.");
			break;
		}

		ea_env_close();

		rval = get_cavalry_mem_init_used_length();
		if (rval < 0) {
			printf("Failed: get_cavalry_mem_init_used_length.");
			break;
		}

		rval = init_param(argc, argv, &test_params);
		if (rval < 0) {
			printf("Failed: init_param.");
			break;
		}

		EA_LOG_SET_GLOBAL(test_params.log_level);

		snprintf(out_path, 3 * MAX_PATH_STRLEN + 1, "%sreport_%s.txt", test_api_output_dir(), test_params.case_prefix);
		report_file = fopen(out_path, "w");
		if (report_file == NULL) {
			rval = -1;
			printf("Failed in main: Open report file [%s].", out_path);
			break;
		}

		for (i = 0; i < argc; i++) {
			fprintf(report_file, "%s ", argv[i]);
		}

		fprintf(report_file, "\n");

		TEST_BEGIN(test_params.break_failed, test_params.case_prefix, report_file);
		TEST_MODULE(case_ea_env());
		TEST_MODULE(case_ea_img_resource());
		TEST_MODULE(case_ea_net());
		TEST_MODULE(case_ea_osd());
		TEST_MODULE(case_ea_preprocess());
		TEST_MODULE(case_ea_tensor());
		TEST_CASE(pxx_cavalry_mem_is_free());
		TEST_END();

		if (test_failed == 0) {
			fprintf(report_file, "This test is passed.\n");
		} else {
			fprintf(report_file, "This test is failed!\n");
		}

		fclose(report_file);
	} while (0);

	if (rval < 0) {
		if (report_file != NULL) {
			fprintf(report_file, "This test is failed!\n");
			fclose(report_file);
		}
	}

	return rval;
}
