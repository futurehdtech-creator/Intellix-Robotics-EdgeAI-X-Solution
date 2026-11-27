/*******************************************************************************
 * test_api_eazyai_draw.c
 *
 * History:
 *  2024/10/17 - [Qiangqiang Zhang] create file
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <signal.h>
#include <getopt.h>
#include <stdarg.h>

#include "core/eazyai_core.h"
#include "draw/eazyai_draw.h"

#define MAX_STR_LEN            (256)
#define TEST_DRAW_API_LOOP     (100)
#define TEST_DRAW_TEXT_STRING "AambaGgHhYy" // AambarellaGgHhYy
#define TEST_DRAW_ENGLISH_FONT_PATH    "/usr/share/fonts/DroidSans.ttf"
#define TEST_DRAW_DEFAULT_LOCALE       ""

#define TEST_DRAW_MAX(a, b) (((a) > (b)) ? (a) : (b))
#define TEST_DRAW_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define TEST_DRAW_CLAMP(val, min, max)    TEST_DRAW_MAX(TEST_DRAW_MIN((val), (max)), (min))


typedef struct test_draw_ctx_s {
	int fb_id;
	ea_osd_t *osd;
	int env_ret;
	ea_draw_text_acce_t *text_acce;
	FILE *report_file;
	char output_dir[MAX_STR_LEN];
	char arch_name[MAX_STR_LEN];
} test_draw_ctx_t;

static test_draw_ctx_t test_draw_ctx;

EA_LOG_DEFINE_LOCAL_IN_FILE(EA_LOG_LEVEL_NOTICE);


#define	NO_ARG	0
#define	HAS_ARG	1
static struct option long_options[] = {
	{"output_dir", HAS_ARG, 0, 'o'},
	{"fb_id", HAS_ARG, 0, 'f'},

	{"help", NO_ARG, 0, 'h'},
	{0, 0, 0, 0}
};

static const char *short_options = "o:f:h";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tThe path of folder saving output files."},
	{"", "\t\tSpecify the frame buffer id."},

	{"", "\t\tShow detailed help information."},
};

static void usage(void)
{
	printf("test_api_eazyai_draw usage:\n");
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

	printf("\nExample:\n"
		   "    # eazyai_video.sh --stream_A 1080p --hdmi 1080p --fb_res 1920x1080 \n"
		   "    # test_api_eazyai_draw -o out/ \n"
	);
}

static int parse_param(int argc, char **argv, test_draw_ctx_t *test_draw_ctx)
{
	int rval = 0;
	int ch, tmp = 0, value = 0;
	int option_index = 0;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
			case 'o':
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("output_dir is empty\n");
					rval = -1;
					break;
				}

				if (value > MAX_STR_LEN) {
					EA_LOG_ERROR("output_dir[%s] should be no more than %d characters\n", optarg, MAX_STR_LEN);
					rval = -1;
					break;
				}

				if (optarg[value - 1] != '/') {
					snprintf(test_draw_ctx->output_dir, sizeof(test_draw_ctx->output_dir), "%s/", optarg);
				} else {
					snprintf(test_draw_ctx->output_dir, sizeof(test_draw_ctx->output_dir), "%s", optarg);
				}
				break;
			case 'f':
				tmp = atoi(optarg);
				if (tmp < 0) {
					EA_LOG_ERROR("The frame buffer id[%d] can not be less than 0\n", tmp);
					rval = -1;
					break;
				}
				test_draw_ctx->fb_id = tmp;
				EA_LOG_NOTICE("The input frame buffer id is %d\n", test_draw_ctx->fb_id);
				break;
			case 'h':
				usage();
				exit(0);
			default:
				printf("unknown option found: %d, %c\n", ch, ch);
				rval = -1;
				break;
			}
		}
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

		if (yes_or_no != 'y') {
			rval = -1;
			break;
		}

		do {
			EA_R_OK(scanf("%c", &yes_or_no)); // eat the mistaken-typing words like "yy".
		} while (yes_or_no != '\n');
	} while (0);

	return rval;
}

static int get_evk_hdmi_fb_id(int *fb_id)
{
	int rval = 0;
	ea_env_arch_t env_arch = EA_ENV_ARCH_INVALID;

	do {
		env_arch = ea_env_arch();
		EA_R_ASSERT((env_arch != EA_ENV_ARCH_SIMULATOR) && (env_arch != EA_ENV_ARCH_INVALID));

		switch(env_arch) {
		case EA_ENV_ARCH_CV2:
		case EA_ENV_ARCH_CV22:
		case EA_ENV_ARCH_CV25:
			*fb_id = 1;
			break;
		case EA_ENV_ARCH_CV28:
			*fb_id = 0;
			break;
		case EA_ENV_ARCH_CV5:
		case EA_ENV_ARCH_CV52:
		case EA_ENV_ARCH_CV72:
		case EA_ENV_ARCH_N1:
			*fb_id = 2;
			break;
		case EA_ENV_ARCH_CV75:
			*fb_id = 0;
			break;
		default:
			EA_LOG_ERROR("Unsupported ea_env_arch %d !\n", env_arch);
			rval = -1;
			break;
		}
		EA_R_BREAK();

		EA_LOG_NOTICE("For ARCH[%d], the frame buffer ID is %d \n", env_arch, *fb_id);
	} while (0);

	return rval;
}

static int get_arch_name(test_draw_ctx_t *test_draw_ctx)
{
	int rval = 0;
	ea_env_arch_t env_arch = EA_ENV_ARCH_INVALID;

	do {
		env_arch = ea_env_arch();
		EA_R_ASSERT((env_arch != EA_ENV_ARCH_SIMULATOR) && (env_arch != EA_ENV_ARCH_INVALID));

		switch(env_arch) {
		case EA_ENV_ARCH_CV2:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "CV2");
			break;
		case EA_ENV_ARCH_CV22:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "CV22");
			break;
		case EA_ENV_ARCH_CV25:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "CV25");
			break;
		case EA_ENV_ARCH_CV28:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "CV28");
			break;
		case EA_ENV_ARCH_CV5:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "CV5");
			break;
		case EA_ENV_ARCH_CV52:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "CV52");
			break;
		case EA_ENV_ARCH_CV72:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "CV72");
			break;
		case EA_ENV_ARCH_CV75:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "CV75");
			break;
		case EA_ENV_ARCH_N1:
			snprintf(test_draw_ctx->arch_name, MAX_STR_LEN, "%s", "N1");
			break;
		default:
			EA_LOG_ERROR("Unsupported ea_env_arch %d !\n", env_arch);
			rval = -1;
			break;
		}
		EA_R_BREAK();
	} while (0);

	return rval;
}

static int init_param(int argc, char **argv, test_draw_ctx_t *test_draw_ctx)
{
	int rval = 0;

	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			rval = parse_param(argc, argv, test_draw_ctx);
			if (rval < 0) {
				break;
			}
		}

		EA_LOG_NOTICE("Draw parameters:\n");
		EA_LOG_NOTICE("\toutput_dir: %s \n", test_draw_ctx->output_dir);
	} while (0);

	return rval;
}

static int init_report_file(int argc, char **argv, test_draw_ctx_t *test_draw_ctx)
{
	int rval = 0, i = 0;
	char out_path[3 * MAX_STR_LEN] = {0};

	do {
		snprintf(out_path, 3 * MAX_STR_LEN, "%stest_ea_draw_api_report.txt", test_draw_ctx->output_dir);

		test_draw_ctx->report_file = fopen(out_path, "w");
		if (test_draw_ctx->report_file == NULL) {
			perror("Open report file error: ");
			rval = -1;
			EA_LOG_ERROR("Open report file [%s] failed.", out_path);
			break;
		}

		fprintf(test_draw_ctx->report_file, "%s", "The CMD is # ");
		for (i = 0; i < argc; i++) {
			fprintf(test_draw_ctx->report_file, "%s ", argv[i]);
		}
		fprintf(test_draw_ctx->report_file, "\n\n");
	} while (0);

	if (rval < 0) {
		if (test_draw_ctx->report_file) {
			fclose(test_draw_ctx->report_file);
			test_draw_ctx->report_file = NULL;
		}
	}

	return rval;
}

static void deinit_report_file(test_draw_ctx_t *test_draw_ctx)
{
	if (test_draw_ctx->report_file) {
		fclose(test_draw_ctx->report_file);
		test_draw_ctx->report_file = NULL;
	}
}

static int init_draw_env(test_draw_ctx_t *test_draw_ctx, ea_osd_type_t ea_osd_type)
{
	int rval = 0;

	do {
		if (ea_osd_type == EA_OSD_VOUT) {
			test_draw_ctx->env_ret = ea_env_open(EA_ENV_ENABLE_OSD_VOUT);
			EA_R_ASSERT(test_draw_ctx->env_ret >= 0);
			if (test_draw_ctx->fb_id < 0) {
				EA_R_OK(get_evk_hdmi_fb_id(&test_draw_ctx->fb_id));
				EA_LOG_NOTICE("\tget_evk_hdmi_fb_id: %d \n", test_draw_ctx->fb_id);
			}
			test_draw_ctx->osd = ea_osd_new(EA_OSD_VOUT, test_draw_ctx->fb_id, NULL);
			EA_R_ASSERT(test_draw_ctx->osd != NULL);
		} else if (ea_osd_type == EA_OSD_STREAM) {
			test_draw_ctx->env_ret = ea_env_open(EA_ENV_ENABLE_OSD_STREAM);
			EA_R_ASSERT(test_draw_ctx->env_ret >= 0);
			test_draw_ctx->osd = ea_osd_new(EA_OSD_STREAM, 0, NULL);
			EA_R_ASSERT(test_draw_ctx->osd != NULL);
		} else {
			EA_LOG_ERROR("Unknown ea_osd_type !\n");
			rval = -1;
			break;
		}

		// Or ea_osd_area_set_color_table_rgba(osd, 0/*local_area_id*/, color_table, color_num);
		EA_R_OK(ea_osd_area_set_default_16_color_table(test_draw_ctx->osd, 0/*local_area_id*/));

		// after ea_env_open(), for report file
		EA_R_OK(get_arch_name(test_draw_ctx));
	} while (0);

	if (rval < 0) {
		if (test_draw_ctx->osd) {
			ea_osd_free(test_draw_ctx->osd);
			test_draw_ctx->osd = NULL;
		}
		if (test_draw_ctx->env_ret >= 0){
			ea_env_close();
			test_draw_ctx->env_ret = -1;
		}
	}

	return rval;
}

static void deinit_draw_env(test_draw_ctx_t *test_draw_ctx)
{
	if (test_draw_ctx->text_acce) {
		ea_draw_text_acce_free(test_draw_ctx->text_acce);
		test_draw_ctx->text_acce = NULL;
	}
	if (test_draw_ctx->osd) {
		ea_osd_free(test_draw_ctx->osd);
		test_draw_ctx->osd = NULL;
	}
	if (test_draw_ctx->env_ret >= 0){
		ea_env_close();
		test_draw_ctx->env_ret = -1;
	}
}

static int test_ea_draw_line(test_draw_ctx_t *test_draw_ctx)
{
	int rval = 0;
	ea_osd_area_buffer_t *osd_buffer = NULL;
	int i = 0, api_loop = TEST_DRAW_API_LOOP;
	unsigned long s_time = 0;
	ea_draw_line_t line;

	do {
		osd_buffer = (ea_osd_area_buffer_t *)ea_osd_area_current_buffer(test_draw_ctx->osd, 0, NULL);
		EA_R_ASSERT(osd_buffer != NULL);
		EA_R_ASSERT(osd_buffer->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);   // uint8 color index pixel

		memset(&line, 0, sizeof(ea_draw_line_t));
		line.buffer.addr = osd_buffer->buf;
		line.buffer.width = osd_buffer->width;
		line.buffer.height = osd_buffer->height;
		line.buffer.pitch = osd_buffer->pitch;
		line.start_x = TEST_DRAW_CLAMP(20, 0, osd_buffer->width - 1);
		line.start_y = TEST_DRAW_CLAMP(20, 0, osd_buffer->height - 1);
		line.end_x = TEST_DRAW_CLAMP(400, 0, osd_buffer->width - 1);
		line.end_y = TEST_DRAW_CLAMP(400, 0, osd_buffer->height - 1);
		line.thickness = 2;
		line.color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_BLUE, 255);
		s_time = ea_gettime_us();
		for (i = 0; i < api_loop; i++) {
			EA_R_OK(ea_draw_line(&line));

			line.end_x = 20; line.end_y = 400;
			EA_R_OK(ea_draw_line(&line));

			line.end_x = 400; line.end_y = 20;
			EA_R_OK(ea_draw_line(&line));
		}
		EA_R_BREAK();
		EA_LOG_NOTICE("For ea_draw_line(Horizontal, vertical, diagonal lines), "
			"the average time for %d loops is [%lu us] \n", api_loop, (ea_gettime_us() - s_time) / api_loop);

		EA_R_OK(ea_osd_refresh(test_draw_ctx->osd, NULL));
	} while (0);

	if (rval < 0) {
		fprintf(test_draw_ctx->report_file, "%s ", "test_ea_draw_line return fail\n");
	}

	return rval;
}

static int test_ea_draw_bbox(test_draw_ctx_t *test_draw_ctx)
{
	int rval = 0;
	ea_osd_area_buffer_t *osd_buffer = NULL;
	int i = 0, api_loop = TEST_DRAW_API_LOOP;
	unsigned long s_time = 0;
	ea_draw_bbox_t bbox;

	do {
		osd_buffer = (ea_osd_area_buffer_t *)ea_osd_area_current_buffer(test_draw_ctx->osd, 0, NULL);
		EA_R_ASSERT(osd_buffer != NULL);
		EA_R_ASSERT(osd_buffer->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);   // uint8 color index pixel

		memset(&bbox, 0, sizeof(ea_draw_bbox_t));
		bbox.buffer.addr = osd_buffer->buf;
		bbox.buffer.width = osd_buffer->width;
		bbox.buffer.height = osd_buffer->height;
		bbox.buffer.pitch = osd_buffer->pitch;
		bbox.start_x = TEST_DRAW_CLAMP(20, 0, osd_buffer->width - 1);
		bbox.start_y = TEST_DRAW_CLAMP(20, 0, osd_buffer->height - 1);
		bbox.end_x = TEST_DRAW_CLAMP(400, 0, osd_buffer->width - 1);
		bbox.end_y = TEST_DRAW_CLAMP(400, 0, osd_buffer->height - 1);
		bbox.color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_BLUE, 255);
		bbox.has_bg = 1;
		bbox.bg_color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_GRAY, 255);
		bbox.thickness = 2;
		s_time = ea_gettime_us();
		for (i = 0; i < api_loop; i++) {
			EA_R_OK(ea_draw_bbox(&bbox));
		}
		EA_R_BREAK();
		EA_LOG_NOTICE("For ea_draw_bbox, the average time for %d loops is [%lu us] \n",
			api_loop, (ea_gettime_us() - s_time) / api_loop);

		EA_R_OK(ea_osd_refresh(test_draw_ctx->osd, NULL));
	} while (0);

	if (rval < 0) {
		fprintf(test_draw_ctx->report_file, "%s ", "test_ea_draw_bbox return fail\n");
	}

	return rval;
}

static int test_ea_draw_circle(test_draw_ctx_t *test_draw_ctx)
{
	int rval = 0;
	ea_osd_area_buffer_t *osd_buffer = NULL;
	int i = 0, api_loop = TEST_DRAW_API_LOOP;
	unsigned long s_time = 0;
	ea_draw_circle_t circle;

	do {
		osd_buffer = (ea_osd_area_buffer_t *)ea_osd_area_current_buffer(test_draw_ctx->osd, 0, NULL);
		EA_R_ASSERT(osd_buffer != NULL);
		EA_R_ASSERT(osd_buffer->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);   // uint8 color index pixel

		memset(&circle, 0, sizeof(ea_draw_circle_t));
		circle.buffer.addr = osd_buffer->buf;
		circle.buffer.width = osd_buffer->width;
		circle.buffer.height = osd_buffer->height;
		circle.buffer.pitch = osd_buffer->pitch;
		circle.center_x = TEST_DRAW_CLAMP(200, 0, osd_buffer->width - 1);
		circle.center_y = TEST_DRAW_CLAMP(200, 0, osd_buffer->height - 1);
		circle.radius = 100;
		circle.color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_BLUE, 255);
		circle.thickness = 2;
		circle.has_bg = 1;
		circle.bg_color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_GRAY, 255);
		s_time = ea_gettime_us();
		for (i = 0; i < api_loop; i++) {
			EA_R_OK(ea_draw_circle(&circle));
		}
		EA_R_BREAK();
		EA_LOG_NOTICE("For ea_draw_circle, the average time for %d loops is [%lu us] \n",
			api_loop, (ea_gettime_us() - s_time) / api_loop);

		EA_R_OK(ea_osd_refresh(test_draw_ctx->osd, NULL));
	} while (0);

	if (rval < 0) {
		fprintf(test_draw_ctx->report_file, "%s ", "test_ea_draw_circle return fail\n");
	}

	return rval;
}

static int test_ea_draw_text(test_draw_ctx_t *test_draw_ctx, unsigned long *avg_time_us)
{
	int rval = 0;
	ea_osd_area_buffer_t *osd_buffer = NULL;
	int i = 0, api_loop = TEST_DRAW_API_LOOP;
	unsigned long s_time = 0;
	ea_draw_text_t text;

	do {
		osd_buffer = (ea_osd_area_buffer_t *)ea_osd_area_current_buffer(test_draw_ctx->osd, 0, NULL);
		EA_R_ASSERT(osd_buffer != NULL);
		EA_R_ASSERT(osd_buffer->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);   // uint8 color index pixel

		memset(&text, 0, sizeof(ea_draw_text_t));
		text.buffer.addr = osd_buffer->buf;
		text.buffer.width = osd_buffer->width;
		text.buffer.height = osd_buffer->height;
		text.buffer.pitch = osd_buffer->pitch;
		snprintf(text.text, EA_DRAW_MAX_TEXT_SIZE, "%s", TEST_DRAW_TEXT_STRING);
		text.locale = TEST_DRAW_DEFAULT_LOCALE;
		text.font_path = TEST_DRAW_ENGLISH_FONT_PATH;
		text.start_x = 1700;
		text.start_y = 900;
		text.color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_BLUE, 255);
		text.font_size = 50;
		text.line_height = 0;  // default is 1.5*font_size
		text.bold = 1;
		text.italic = 5;
		text.line_wrap = 1;
		text.has_bg = 1;
		text.bg_color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_GRAY, 255);
		s_time = ea_gettime_us();
		for (i = 0; i < api_loop; i++) {
			EA_R_OK(ea_draw_text(&text));
		}
		EA_R_BREAK();
		*avg_time_us = (ea_gettime_us() - s_time) / api_loop;
		EA_LOG_NOTICE("For ea_draw_text, the average time for %d loops is [%lu us] \n",
			api_loop, *avg_time_us);

		EA_R_OK(ea_osd_refresh(test_draw_ctx->osd, NULL));
	} while (0);

	if (rval < 0) {
		fprintf(test_draw_ctx->report_file, "%s ", "test_ea_draw_text return fail\n");
	}

	return rval;
}

static int test_ea_draw_text_acce(test_draw_ctx_t *test_draw_ctx, unsigned long *avg_time_us)
{
	int rval = 0;
	ea_osd_area_buffer_t *osd_buffer = NULL;
	int i = 0, api_loop = TEST_DRAW_API_LOOP;
	unsigned long s_time = 0;
	ea_draw_text_t text;

	do {
		osd_buffer = (ea_osd_area_buffer_t *)ea_osd_area_current_buffer(test_draw_ctx->osd, 0, NULL);
		EA_R_ASSERT(osd_buffer != NULL);
		EA_R_ASSERT(osd_buffer->type == EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP);   // uint8 color index pixel

		test_draw_ctx->text_acce = ea_draw_text_acce_new();
		EA_R_ASSERT(test_draw_ctx->text_acce != NULL);

		memset(&text, 0, sizeof(ea_draw_text_t));
		text.buffer.addr = osd_buffer->buf;
		text.buffer.width = osd_buffer->width;
		text.buffer.height = osd_buffer->height;
		text.buffer.pitch = osd_buffer->pitch;
		snprintf(text.text, EA_DRAW_MAX_TEXT_SIZE, "%s", TEST_DRAW_TEXT_STRING);
		text.locale = TEST_DRAW_DEFAULT_LOCALE;
		text.font_path = TEST_DRAW_ENGLISH_FONT_PATH;
		text.start_x = 1700;
		text.start_y = 900;
		text.color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_BLUE, 255);
		text.font_size = 50;
		text.line_height = 0;  // default is 1.5*font_size
		text.bold = 1;
		text.italic = 5;
		text.line_wrap = 1;
		text.has_bg = 1;
		text.bg_color = EA_OSD_GET_DEFAULT_16_COLOR_INDEX(EA_OSD_16_COLORS_GRAY, 255);

		s_time = ea_gettime_us();
		for (i = 0; i < api_loop; i++) {
			EA_R_OK(ea_draw_text_acce(test_draw_ctx->text_acce, &text));
		}
		EA_R_BREAK();
		*avg_time_us = (ea_gettime_us() - s_time) / api_loop;
		EA_LOG_NOTICE("For ea_draw_text_acce, the average time for %d loops is [%lu us] \n",
			api_loop, *avg_time_us);

		if (test_draw_ctx->text_acce) {
			ea_draw_text_acce_free(test_draw_ctx->text_acce);
			test_draw_ctx->text_acce = NULL;
		}

		EA_R_OK(ea_osd_refresh(test_draw_ctx->osd, NULL));
	} while (0);

	if (rval < 0) {
		fprintf(test_draw_ctx->report_file, "%s ", "test_ea_draw_text_acce return fail\n");
	}

	return rval;
}

static int test_ea_draw_api_auto(test_draw_ctx_t *test_draw_ctx)
{
	int rval = 0;
	char *display_type = NULL;
	int current_loop = 0;
	int ret_draw_text = 0, ret_draw_text_acce = 0;
	unsigned long avg_time_us = 0, acce_avg_time_us = 0;

	while (current_loop < 2) {
		if (current_loop == 0) {
			EA_R_OK(init_draw_env(test_draw_ctx, EA_OSD_VOUT));
			display_type = "VOUT";
			fprintf(test_draw_ctx->report_file, "%s %s\n", "\n# Start test ea_draw_api on VOUT for",
				test_draw_ctx->arch_name);
			printf("Start test ea_draw_api on VOUT ...\n\n");
		} else if (current_loop == 1) {
			EA_R_OK(init_draw_env(test_draw_ctx, EA_OSD_STREAM));
			display_type = "Stream";
			fprintf(test_draw_ctx->report_file, "%s %s\n", "\n# Start test ea_draw_api on Stream for",
				test_draw_ctx->arch_name);
			printf("Start test ea_draw_api on rtsp://10.0.0.2/stream1 ...\n\n");
		} else {
			EA_LOG_ERROR("The current_loop exceeds the range !\n");
			rval = -1;
			break;
		}

		// ### For ea_draw_line
		EA_R_OK(test_ea_draw_line(test_draw_ctx));
		rval = manual_confirm("### Did you see the three blue lines(Horizontal, vertical, diagonal lines) "
			"starting from the same starting point on %s ?", display_type);
		if (rval < 0) {
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_line() failed");
		} else {
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_line() successful");
		}

		// ### For ea_draw_bbox
		EA_R_OK(test_ea_draw_bbox(test_draw_ctx));
		rval = manual_confirm("### Did you see a blue box with a gray background on %s ?", display_type);
		if (rval < 0) {
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_bbox() failed");
		} else {
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_bbox() successful");
		}

		// ### For ea_draw_circle
		EA_R_OK(test_ea_draw_circle(test_draw_ctx));
		rval = manual_confirm("### Did you see a blue circle with a gray background on %s ?", display_type);
		if (rval < 0) {
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_circle() failed");
		} else {
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_circle() successful");
		}

		// ### For ea_draw_text
		EA_R_OK(test_ea_draw_text(test_draw_ctx, &avg_time_us));
		rval = manual_confirm("### Did you see blue text called [%s] with a gray background "
			"in the bottom right corner on %s ?", TEST_DRAW_TEXT_STRING, display_type);
		if (rval < 0) {
			ret_draw_text = 0;
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_text() failed");
		} else {
			ret_draw_text = 1;
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_text() successful");
		}

		// ### For ea_draw_text_acce
		EA_R_OK(test_ea_draw_text_acce(test_draw_ctx, &acce_avg_time_us));
		rval = manual_confirm("### Did you see blue text called [%s] with a gray background "
			"in the bottom right corner on %s ?", TEST_DRAW_TEXT_STRING, display_type);
		if (rval < 0) {
			ret_draw_text_acce = 0;
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_text_acce() failed");
		} else {
			ret_draw_text_acce = 1;
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test ea_draw_text_acce() successful");
		}

		// ### test time for ea_draw_text() and ea_draw_text_acce()
		if ((ret_draw_text == 1) && (ret_draw_text_acce == 1) && (acce_avg_time_us < avg_time_us)) {
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test the time of ea_draw_text()"
				" and ea_draw_text_acce() successful");
		} else {
			fprintf(test_draw_ctx->report_file, "  For %s, %s\n", display_type, "test the time of ea_draw_text() "
				"and ea_draw_text_acce() failed");
			EA_LOG_NOTICE("### Test the time of ea_draw_text() and ea_draw_text_acce() failed \n");
		}

		deinit_draw_env(test_draw_ctx);
		// count
		current_loop ++;
	}

	if (rval < 0) {
		deinit_draw_env(test_draw_ctx);
	}

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	deinit_report_file(&test_draw_ctx);
	deinit_draw_env(&test_draw_ctx);
	exit(0);
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	do {
		memset(&test_draw_ctx, 0, sizeof(test_draw_ctx_t));
		test_draw_ctx.fb_id = -1;
		test_draw_ctx.env_ret = -1;

		EA_R_OK(init_param(argc, argv, &test_draw_ctx));

		EA_R_OK(init_report_file(argc, argv, &test_draw_ctx));

		EA_R_OK(test_ea_draw_api_auto(&test_draw_ctx));
	} while (0);

	deinit_report_file(&test_draw_ctx);

	return rval;
}

