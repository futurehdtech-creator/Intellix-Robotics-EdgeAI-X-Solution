/*******************************************************************************
 * fixture.h
 *
 * History:
 *  2023/01/05  - [Du You] created
 *
 *
 * Copyright (c) 2023 Ambarella International LP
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

#ifndef _FIXTURE_H_
#define _FIXTURE_H_

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_PATH_STRLEN	256

#define TEST_DECLARE() \
	extern int test_total; \
	extern int test_ok; \
	extern int test_failed; \
	extern int test_break_when_failed; \
	extern const char *test_case_prefix; \
	extern const char *test_func_name; \
	extern FILE *test_report_file

#define TEST_DEFINE() \
	int test_total = 0; \
	int test_ok = 0; \
	int test_failed = 0; \
	int test_break_when_failed = 0; \
	const char *test_case_prefix = NULL; \
	const char *test_func_name = NULL; \
	FILE *test_report_file = NULL

#define TEST_BEGIN(to_break, case_prefix, report_file) \
	test_total = 0; \
	test_ok = 0; \
	test_failed = 0; \
	test_break_when_failed = to_break; \
	test_case_prefix = case_prefix; \
	test_report_file = report_file

#define TEST_CASE(call) \
	test_func_name = #call; \
	if (test_func_name == strstr(test_func_name, "pxx") \
		|| (strlen(test_case_prefix) != 0 && test_func_name == strstr(test_func_name, test_case_prefix))) \
	{ \
		test_total++; \
		printf("[TEST %03d] %s\n", test_total, test_func_name); \
		fprintf(test_report_file, "[TEST %03d] %s\n", test_total, test_func_name); \
		extern int call; \
		rval = call; \
		if (rval < 0) { \
			test_failed++; \
			printf("FAILED\n"); \
			fprintf(test_report_file, "FAILED\n"); \
			if (test_break_when_failed) { \
				break; \
			} \
		} \
		else { \
			test_ok++; \
			printf("OK\n"); \
			fprintf(test_report_file, "OK\n"); \
		} \
	}

#define TEST_MODULE(call) \
	extern int call; \
	rval = call; \
	if (rval < 0) { \
		if (test_break_when_failed) { \
			break; \
		} \
	}

#define TEST_END() \
	printf("TOTAL %d, OK %d, FAILED %d\n", test_total, test_ok, test_failed); \
	fprintf(test_report_file, "TOTAL %d, OK %d, FAILED %d\n", test_total, test_ok, test_failed); \
	rval = 0

TEST_DECLARE();

const char *test_api_common_dir();
const char *test_api_arch_dir();
const char *test_api_output_dir();
int file_binary_compare_equal(const char *file_path_1, const char *file_path_2);
int tensor_data_compare_equal(ea_tensor_t *tensor_1, ea_tensor_t *tensor_2);
int tensor_data_f16_f32_compare_equal(ea_tensor_t *f16_tensor, ea_tensor_t *f32_tensor);
int manual_confirm(const char * question_format, ...);

typedef struct clock_time_pair_s {
	unsigned long clock_hz;
	unsigned long time_us;
} clock_time_pair_t;

typedef struct arch_clock_time_pairs_s {
	clock_time_pair_t cv2;
	clock_time_pair_t cv22;
	clock_time_pair_t cv28;
	clock_time_pair_t cv5;
} arch_clock_time_pairs_t;

int vp_time_is_in_span(const arch_clock_time_pairs_t *pairs, int actual_time_us);

#ifdef __cplusplus
}
#endif

#endif
