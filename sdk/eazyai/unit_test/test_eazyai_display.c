/*******************************************************************************
 * test_eazyai_display.c
 *
 * History:
 *  2022/12/20 - [Wei Liu] created
 *  2025/05/19 - [Wei Liu] modified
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include <getopt.h>
#include <unistd.h>
#include <core/eazyai_core.h>
#include <utils/ea_display.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define DISPLAY_MAX_STR_LEN					256
#define DISPLAY_DISABLE_STREAM_BLUR			-1
#define DISPLAY_DEFAULT_TRANSPARENCY 		255
static int exit_flag = 0;

enum {
	DRAW_MODE_VOUT = 0,
	DRAW_MODE_STREAM = 1,
};

typedef enum input_type_e {
    INPUT_TYPE_INT = 0,
    INPUT_TYPE_FLOAT = 1,
    INPUT_TYPE_STRING = 2,
} input_type_t;

typedef struct box_input_params_s {
	char text[DISPLAY_MAX_STR_LEN];
	float start_x;
	float start_y;
	float width;
	float height;
} box_input_params_t;

typedef struct line_input_params_s {
	float start_x;
	float start_y;
	float end_x;
	float end_y;
	ea_display_line_params_t params;
} line_input_params_t;

typedef struct circle_input_params_s {
	float center_x;
	float center_y;
	float radius;
	ea_display_circle_params_t params;
} circle_input_params_t;

typedef struct display_params_s {
	int mode;
	int opencv;
	int refresh;

	int bbox;
	float start_x;
	float start_y;
	float width;
	float height;
	int color;
	int box_bg_transparency;
	int text_color;
	int text_bg_color;
	int text_bg_transparency;
	int thickness;
	char string[DISPLAY_MAX_STR_LEN];
	int font_size;

	int textbox;
	int title_pos;
	int blur_strength;

	int line;
	float end_x;
	float end_y;

	int circle;
	float center_x;
	float center_y;
	float radius;
	int circle_bg_color;
	int circle_bg_transparency;
} display_params_t;

typedef struct display_ctx_s {
	int draw_mode;
	int stream_id;
	int enable_opencv;

	ea_display_t *display;
	box_input_params_t bbox_input;
	box_input_params_t textbox_input;
	line_input_params_t line_input;
	circle_input_params_t circle_input;
} display_ctx_t;

static display_ctx_t ctx;

static int input_value(void *out, input_type_t type)
{
	int rval = EA_SUCCESS;
	char buf[DISPLAY_MAX_STR_LEN];
	char *endptr;
	size_t len = 0;
	int val = 0;
	float fval = 0.0f;

	do {
		while (1) {
			if (!fgets(buf, sizeof(buf), stdin)) {
				printf("[Warning] Input error, try again:\n==> new input: ");
				continue;
			}

			len = strlen(buf);
			if (len > 0 && buf[len - 1] == '\n') {
				buf[len-1] = '\0';
			}

			if (buf[0] == '\0') {
				continue;
			}

			if (type == INPUT_TYPE_INT) {
				val = (int)strtol(buf, &endptr, 10);
				if (endptr == buf || *endptr != '\0') {
					printf("[Warning] Invalid integer input, please enter an integer:\n==> new input: ");
					continue;
				}
				*(int *)out = val;
				break;
			} else if (type == INPUT_TYPE_FLOAT) {
				fval = strtof(buf, &endptr);
				if (endptr == buf || *endptr != '\0') {
					printf("[Warning] Invalid float input, please enter a number:\n==> new input: ");
					continue;
				}
				*(float *)out = fval;
				break;
			} else if (type == INPUT_TYPE_STRING) {
				snprintf((char *)out, DISPLAY_MAX_STR_LEN, "%s", buf);
				return 0;
			} else {
				printf("[Error] Unknown input type.\n");
				rval = -1;
				break;
			}
		}
	} while (0);

	return rval;
}

#define NO_ARG 0
#define HAS_ARG 1

typedef enum display_short_options_e {
	OPTION_DRAW_BBOX,
	OPTION_DRAW_TEXTBOX,
	OPTION_DRAW_LINE,
	OPTION_DRAW_CIRCLE,

	OPTION_BBOX_BG_TRANSPARENCY,

	OPTION_TEXT_COLOR,
	OPTION_TEXT_BG_COLOR,
	OPTION_TEXT_BG_TRANSPARENCY,
	OPTION_TEXT_FONT_SIZE,
	OPTION_BBOX_BLUR_STRENGTH,

	OPTION_CIRCLE_BG_COLOR,
	OPTION_CIRCLE_BG_TRANSPARENCY,
} display_short_options_t;

static struct option long_options[] = {
	{"mode", HAS_ARG, 0, 'm'},
	{"opencv", NO_ARG, 0, 'O'},

	{"bbox", NO_ARG, 0, OPTION_DRAW_BBOX},
	{"textbox", NO_ARG, 0, OPTION_DRAW_TEXTBOX},
	{"line", NO_ARG, 0, OPTION_DRAW_LINE},
	{"circle", NO_ARG, 0, OPTION_DRAW_CIRCLE},

	{"start_x", HAS_ARG, 0, 'x'},
	{"start_y", HAS_ARG, 0, 'y'},
	{"width", HAS_ARG, 0, 'w'},
	{"height", HAS_ARG, 0, 'h'},

	{"color", HAS_ARG, 0, 'o'},
	{"box_bg_transparency", HAS_ARG, 0, OPTION_BBOX_BG_TRANSPARENCY},

	{"text_color", HAS_ARG, 0, OPTION_TEXT_COLOR},
	{"text_bg_color", HAS_ARG, 0, OPTION_TEXT_BG_COLOR},
	{"text_bg_transparency", HAS_ARG, 0, OPTION_TEXT_BG_TRANSPARENCY},

	{"thickness", HAS_ARG, 0, 't'},
	{"string", HAS_ARG, 0, 's'},
	{"font_size", HAS_ARG, 0, 'f'},

	{"title_pos", HAS_ARG, 0, 'p'},
	{"blur_strength", HAS_ARG, 0, OPTION_BBOX_BLUR_STRENGTH},

	{"end_x", HAS_ARG, 0, 'X'},
	{"end_y", HAS_ARG, 0, 'Y'},

	{"center_x", HAS_ARG, 0, 'c'},
	{"center_y", HAS_ARG, 0, 'C'},
	{"radius", HAS_ARG, 0, 'r'},

	{"circle_bg_color", HAS_ARG, 0, OPTION_CIRCLE_BG_COLOR},
	{"circle_bg_transparency", HAS_ARG, 0, 	OPTION_CIRCLE_BG_TRANSPARENCY},

	{"help", NO_ARG, 0, 'H'},
	{0, 0, 0, 0}
};

static const char *short_options = "m:Ox:y:w:h:o:t:s:f:p:X:Y:c:C:r:H";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\tDisplay mode, 0=vout,1=stream, default is vout."},
	{"", "\t\tSet flag to enable opencv."},
	{"", "\t\tSet flag to draw bbox."},
	{"", "\t\tSet flag to draw textbox."},
	{"", "\t\tSet flag to draw line."},
	{"", "\t\tSet flag to draw circle."},

	{"", "\t\tSet start x of bbox/textbox/line."},
	{"", "\t\tSet start y of bbox/textbox/line."},
	{"", "\t\tSet width of bbox/textbox."},
	{"", "\t\tSet height of bbox/textbox."},
	{"", "\t\tSet color of bbox/textbox/line/circle, support 16 colors. \n\t\t\t\t 16 colors: 0=aqua,1=black,2=blue,3=fuchsia,4=gray,5=green,6=lime,7=maroon,8=navy,9=olive,10=purple,11=red,12=silver,13=teal,14=white,15=yellow."},
	{"", "\tSet background transparency of bbox/textbox, valid range is 0~255, default is 255."},
	{"", "\t\t\tSet text color of bbox/textbox, support 16 colors."},
	{"", "\t\tSet text background color of bbox/textbox, support 16 colors."},
	{"", "\tSet text background transparency of bbox/textbox, valid range is 0~255, default is 255."},
	{"", "\t\tSet line thickness of bbox/textbox/line/circle, -1 is for solid."},
	{"", "\t\tSet text string of bbox/textbox."},
	{"", "\t\tSet text font size of bbox/textbox."},

	{"", "\t\tSet title position of bbox, 0=auto,1=above,2=below,3=left,4=right, default is auto."},
	{"", "\tSet stream blur strength of bbox, valid range is 0~2, default is -1 to disable blur."},

	{"", "\t\tSet end x of line."},
	{"", "\t\tSet end y of line."},

	{"", "\t\tSet center x of circle."},
	{"", "\t\tSet center y of circle."},
	{"", "\t\tSet radius of circle."},
	{"", "\t\tSet background color of circle, support 16 colors."},
	{"", "\tSet background transparency of circle, range is 0~255, default is 255."},
	{"", "\t\tPrint help info."},
};

static void usage(void)
{
	printf("\ntest_eazyai_display usage:\n");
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
	printf("\nExamples:\n"
			"\ntest_eazyai_display interactive usage:\n"
			" # test_eazyai_display\n"
			"\ntest_eazyai_display command line usage:\n"
			"\n1. Draw stream blur (enable blur env first):\n"
			" # test_eazyai_display -m 1 --bbox -x 10 -y 10 -w 100 -h 100 --blur_strength 2\n"
			"\n2. Draw bbox on vout:\n"
			" # test_eazyai_display -m 0 --bbox -x 10 -y 10 -w 200 -h 200 -o 2 -s \"ambarella\" -f 20 --text_color 10\n"
			"\n3. Draw textbox on vout:\n"
			" # test_eazyai_display -m 0 --textbox -x 10 -y 10 -w 200 -h 200 -o 2 -s \"ambarella\" -f 20 --text_color 10\n"
			"\n4. Draw line on vout:\n"
			" # test_eazyai_display -m 0 --line -x 10 -y 10 -X 200 -Y 200 \n"
			"\n5. Draw circle on vout:\n"
			" # test_eazyai_display -m 0 --circle -c 200 -C 200 -r 50 -o 2 --circle_bg_color 10 --circle_bg_transparency 255\n"
			"\n6. Draw circle with opencv on vout:\n"
			" # test_eazyai_display -m 0 --circle -c 200 -C 200 -r 50 -o 2 --circle_bg_color 10 --circle_bg_transparency 255 -O\n");
}

static int parse_param(int argc, char **argv, display_params_t *params)
{
	int rval = 0;
	int ch = 0;
	int option_index = 0;
	int value = 0;
	float fvalue = 0.00f;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
			switch (ch) {
			case 'H':
				usage();
				exit(0);
				break;
			case 'm':
				value = atoi(optarg);
				if (value < 0 || value > 1) {
					EA_LOG_ERROR("Wrong display mode %d.\n", value);
					rval = -1;
					break;
				}
				params->mode = value;
				break;
			case 'O':
				params->opencv = 1;
				break;
			case OPTION_DRAW_BBOX:
				params->bbox = 1;
				break;
			case 'x':
				fvalue = atof(optarg);
				params->start_x = fvalue;
				break;
			case 'y':
				fvalue = atof(optarg);
				params->start_y = fvalue;
				break;
			case 'w':
				fvalue = atof(optarg);
				params->width = fvalue;
				break;
			case 'h':
				fvalue = atof(optarg);
				params->height = fvalue;
				break;
			case 'o':
				value = atoi(optarg);
				if (value < 0 || value > 15) {
					EA_LOG_ERROR("Wrong color index %d.\n", value);
					rval = -1;
					break;
				}
				params->color = value;
				break;
			case OPTION_BBOX_BG_TRANSPARENCY:
				value = atoi(optarg);
				if (value < 0 || value > 255) {
					EA_LOG_ERROR("Wrong transparency value %d.\n", value);
					rval = -1;
					break;
				}
				params->box_bg_transparency = value;
				break;
			case OPTION_TEXT_COLOR:
				value = atoi(optarg);
				if (value < 0 || value > 15) {
					EA_LOG_ERROR("Wrong text color index %d.\n", value);
					rval = -1;
					break;
				}
				params->text_color = value;
				break;
			case OPTION_TEXT_BG_COLOR:
				value = atoi(optarg);
				if (value < 0 || value > 15) {
					EA_LOG_ERROR("Wrong text color index %d.\n", value);
					rval = -1;
					break;
				}
				params->text_bg_color = value;
				break;
			case OPTION_TEXT_BG_TRANSPARENCY:
				value = atoi(optarg);
				if (value < 0 || value > 255) {
					EA_LOG_ERROR("Wrong text background transparency %d.\n", value);
					rval = -1;
					break;
				}
				params->text_bg_transparency = value;
				break;
			case 't':
				value = atoi(optarg);
				params->thickness = value;
				break;
			case 's':
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("Input string is empty\n");
					rval = -1;
					break;
				}
				snprintf(params->string, DISPLAY_MAX_STR_LEN, "%s", optarg);
				break;
			case 'f':
				value = atoi(optarg);
				params->font_size = value;
				break;
			case OPTION_DRAW_TEXTBOX:
				params->textbox = 1;
				break;
			case 'p':
				value = atoi(optarg);
				if (value < 0 || value > 4) {
					EA_LOG_ERROR("Wrong bbox title position %d.\n", value);
					rval = -1;
					break;
				}
				params->title_pos = value;
				break;
			case OPTION_BBOX_BLUR_STRENGTH:
				value = atoi(optarg);
				if (value < -1 || value > 2) {
					EA_LOG_ERROR("Wrong blur strength %d.\n", value);
				}
				params->blur_strength = value;
				break;
			case OPTION_DRAW_LINE:
				params->line = 1;
				break;
			case 'X':
				fvalue = atof(optarg);
				params->end_x = fvalue;
				break;
			case 'Y':
				fvalue = atof(optarg);
				params->end_y = fvalue;
				break;
			case OPTION_DRAW_CIRCLE:
				params->circle = 1;
				break;
			case 'c':
				fvalue = atof(optarg);
				params->center_x = fvalue;
				break;
			case 'C':
				fvalue = atof(optarg);
				params->center_y = fvalue;
				break;
			case 'r':
				fvalue = atof(optarg);
				params->radius = fvalue;
				break;
			case OPTION_CIRCLE_BG_COLOR:
				value = atoi(optarg);
				if (value < 0 || value > 15) {
					EA_LOG_ERROR("Wrong text color index %d.\n", value);
					rval = -1;
					break;
				}
				params->circle_bg_color = value;
				break;
			case OPTION_CIRCLE_BG_TRANSPARENCY:
				value = atoi(optarg);
				if (value < 0 || value > 255) {
					EA_LOG_ERROR("Wrong circle background transparency %d.\n", value);
					rval = -1;
					break;
				}
				params->circle_bg_transparency = value;
				break;
			default:
				EA_LOG_ERROR("Unknown option found: %c\n", ch);
				rval = -1;
				break;
			}
		}

		if (optind < argc) {
			EA_LOG_ERROR("Unknown non-option argument: %s\n", argv[optind]);
			while (optind < argc) {
				printf("%s ", argv[optind++]);
			}
			printf("\n");
			rval = -1;
			break;
		}
	} while (0);

	return rval;
}

static void show_main_menu(void)
{
	printf("\n|---------------------------------|\n");
	printf("| Main Menu                       |\n");
	printf("| v - Display On Vout             |\n");
	printf("| s - Display On Stream           |\n");
	printf("| q - Quit                        |\n");
	printf("|---------------------------------|\n");
}

static int show_display_menu(int draw_mode)
{
	printf("\n|-----------------------------------------------------------|\n");
	if (draw_mode == DRAW_MODE_VOUT) {
		printf("|                      - Draw On Vout -                     |\n");
	} else if (draw_mode == DRAW_MODE_STREAM) {
		printf("|                      - Draw On Stream -                   |\n");
	}
	printf("|-----------------------------------------------------------|\n");
	printf("|  1 - Draw bbox (stream blur)                              |\n");
	printf("|  2 - Draw textbox                                         |\n");
	printf("|  3 - Draw line                                            |\n");
	printf("|  4 - Draw circle                                          |\n");
	printf("|  5 - Display refresh                                      |\n");
	printf("|  6 - Enable OpenCV (before above)                         |\n");
	printf("|  q - Back to Main Menu                                    |\n");
	printf("|-----------------------------------------------------------|\n");

	return 0;
}

static void enable_opencv_draw_mode(display_ctx_t *ctx)
{
	do {
		if (ctx->enable_opencv) {
			if (ea_display_obj_params(ctx->display)->blur_strength > 0) {
				printf("[Notice] Stream blur is not supported by OpenCV.\n");
			} else {
				printf("[Notice] Drawing with OpenCV.\n");
				ea_display_obj_params(ctx->display)->draw_with_opencv = !!ctx->enable_opencv;
			}
		}
		fflush(stdout);
	} while (0);
}

static int input_bbox_attr(display_ctx_t *ctx, box_input_params_t *input)
{
	int rval = EA_SUCCESS;
	int tmp_int = 0;
	float tmp_float = 0.0f;
	char tmp_str[DISPLAY_MAX_STR_LEN];
	ea_16_colors_t tmp_color = 0;
	ea_title_pos_type_t tmp_pos = 0;

	do {
		printf("\n** Input Function Attribution **\n");
		printf("\n==> Input start x: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->start_x = tmp_float;

		printf("\n==> Input start y: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->start_y = tmp_float;

		printf("\n==> Input width: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->width = tmp_float;

		printf("\n==> Input height: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->height = tmp_float;

		// Disable stream blur in default
		ea_display_obj_params(ctx->display)->blur_strength = DISPLAY_DISABLE_STREAM_BLUR;

		if (ctx->draw_mode == DRAW_MODE_STREAM) {
			printf("\n[Notice] Just for blur mode, valid range is '0~2', set '-1' to disable blur mode");
			printf("\n==> Input blur strength: ");
			RVAL_OK(input_value( &tmp_int, INPUT_TYPE_INT));

			if (tmp_int < -1 || tmp_int > 2) {
				printf("[Warning] [%d] out of range, strength '2' as default.\n", tmp_int);
			}
			ea_display_obj_params(ctx->display)->blur_strength = (tmp_int < -1 || tmp_int > 2) ? 2 : tmp_int;
		}

		// If stream blur is not enabled, input the other params for bbox
		if (ea_display_obj_params(ctx->display)->blur_strength == DISPLAY_DISABLE_STREAM_BLUR) {
			printf("\n[Notice] set '-1' to draw solid bbox.");
			printf("\n==> Input border thickness: ");
			RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
			ea_display_obj_params(ctx->display)->border_thickness = tmp_int;

			printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
			printf("8: navy, 9: olive, 10: purple, 11: red, 12: silver, 13: teal, 14: white, 15: yellow.");
			printf("\n==> Input bbox color(if solid bbox, will also be bg color): ");
			RVAL_OK(input_value((int *)&tmp_color, INPUT_TYPE_INT));
			if (tmp_color < 0 || tmp_color > 15) {
				printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_color);
			}
			ea_display_obj_params(ctx->display)->box_color = (tmp_color < 0 || tmp_color > 15) ? EA_16_COLORS_AQUA : tmp_color;

			if (ea_display_obj_params(ctx->display)->border_thickness != -1) {
				printf("\n[Notice] The background transparency of the bbox. min 0: transparent, max 255: non-transparent.");
				printf("\n==> Input bbox background transparency: ");
				RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
				if (tmp_int < 0 || tmp_int > 255) {
					printf("[Warning] [%d] out of range, non-transparent as default.\n", tmp_int);
				}
				ea_display_obj_params(ctx->display)->box_background_transparency = (tmp_int < 0 || tmp_int > 255) ? 255 : tmp_int;
			}

			printf("\n[Notice] 0: auto, 1: above, 2: below, 3: left, 4: right.");
			printf("\n==> Input title position: ");
			RVAL_OK(input_value((int *)&tmp_pos, INPUT_TYPE_INT));
			if (tmp_pos < 0 || tmp_pos > 4) {
				printf("[Warning] [%d] out of range, '0: auto' as default.\n", tmp_pos);
			}
			ea_display_obj_params(ctx->display)->title_pos = (tmp_pos < 0 || tmp_pos > 4) ? EA_TITLE_POS_AUTO : tmp_pos;

			printf("\n==> Input font size: ");
			RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
			ea_display_obj_params(ctx->display)->font_size = tmp_int;

			printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
			printf("8: navy, 9: olive, 10: purple, 11:red, 12: silver, 13: teal, 14: white, 15: yellow.");
			printf("\n==> Input text color: ");
			RVAL_OK(input_value((int *)&tmp_color, INPUT_TYPE_INT));
			if (tmp_color < 0 || tmp_color > 15) {
				printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_color);
			}
			ea_display_obj_params(ctx->display)->text_color = (tmp_color < 0 || tmp_color > 15) ? EA_16_COLORS_AQUA : tmp_color;

			printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
			printf("8: navy, 9: olive, 10: purple, 11:red, 12: silver, 13: teal, 14: white, 15: yellow.");
			printf("\n==> Input text background color: ");
			RVAL_OK(input_value((int *)&tmp_color, INPUT_TYPE_INT));
			if (tmp_color < 0 || tmp_color > 15) {
				printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_color);
			}
			ea_display_obj_params(ctx->display)->text_background_color = (tmp_color < 0 || tmp_color > 15) ? EA_16_COLORS_AQUA : tmp_color;

			printf("\n[Notice] The background transparency of the title or the text.");
			printf("min 0: transparent, max 255: non-transparent.");
			printf("\n==> Input text background transparency: ");
			RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
			if (tmp_int < 0 || tmp_int > 255) {
				printf("[Warning] [%d] out of range, non-transparent as default.\n", tmp_int);
			}
			ea_display_obj_params(ctx->display)->text_background_transparency = (tmp_int < 0 || tmp_int > 255) ? 255 : tmp_int;

			printf("\n==> Input text string(MAX len %d): ", DISPLAY_MAX_STR_LEN);
			RVAL_OK(input_value(tmp_str, INPUT_TYPE_STRING));
			snprintf(input->text, sizeof(tmp_str), "%s", tmp_str);
		}
	} while (0);

	return rval;
}

static int input_textbox_attr(display_ctx_t *ctx, box_input_params_t *input)
{
	int rval = EA_SUCCESS;
	int tmp_int = 0;
	float tmp_float = 0.0f;
	char tmp_str[DISPLAY_MAX_STR_LEN];
	ea_16_colors_t tmp_color = 0;

	do {
		printf("\n** Input Function Attribution **\n");
		printf("\n==> Input start x: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->start_x = tmp_float;

		printf("\n==> Input start y: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->start_y = tmp_float;

		printf("\n==> Input width: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->width = tmp_float;

		printf("\n==> Input height: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->height = tmp_float;

		printf("\n[Notice] set '-1' to draw solid textbox.");
		printf("\n==> Input border thickness: ");
		RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
		ea_display_obj_params(ctx->display)->border_thickness = tmp_int;

		printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
		printf("8: navy, 9: olive, 10: purple, 11: red, 12: silver, 13: teal, 14: white, 15: yellow.");
		printf("\n==> Input textbox color(if solid textbox, will also be bg color): ");
		RVAL_OK(input_value((int *)&tmp_color, INPUT_TYPE_INT));
		if (tmp_color < 0 || tmp_color > 15) {
			printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_color);
		}
		ea_display_obj_params(ctx->display)->box_color = (tmp_color < 0 || tmp_color > 15) ? EA_16_COLORS_AQUA : tmp_color;

		printf("\n[Notice] The background transparency of the textbox. min 0: transparent, max 255: non-transparent.");
		printf("\n==> Input box background transparency: ");
		RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
		if (tmp_int < 0 || tmp_int > 255) {
			printf("[Warning] [%d] out of range, non-transparent as default.\n", tmp_int);
		}
		ea_display_obj_params(ctx->display)->box_background_transparency = (tmp_int < 0 || tmp_int > 255) ? 255 : tmp_int;

		printf("\n==> Input font size: ");
		RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
		ea_display_obj_params(ctx->display)->font_size = tmp_int;

		printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
		printf("8: navy, 9: olive, 10: purple, 11:red, 12: silver, 13: teal, 14: white, 15: yellow.");
		printf("\n==> Input text color: ");
		RVAL_OK(input_value((int *)&tmp_color, INPUT_TYPE_INT));
		if (tmp_color < 0 || tmp_color > 15) {
			printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_color);
		}
		ea_display_obj_params(ctx->display)->text_color = (tmp_color < 0 || tmp_color > 15) ? EA_16_COLORS_AQUA : tmp_color;

		printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
		printf("8: navy, 9: olive, 10: purple, 11:red, 12: silver, 13: teal, 14: white, 15: yellow.");
		printf("\n==> Input text background color: ");
		RVAL_OK(input_value((int *)&tmp_color, INPUT_TYPE_INT));
		if (tmp_color < 0 || tmp_color > 15) {
			printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_color);
		}
		ea_display_obj_params(ctx->display)->text_background_color = (tmp_color < 0 || tmp_color > 15) ? EA_16_COLORS_AQUA : tmp_color;

		printf("\n[Notice] The background transparency of the title or the text.");
		printf("min 0: transparent, max 255: non-transparent.");
		printf("\n==> Input text background transparency: ");
		RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
		if (tmp_int < 0 || tmp_int > 255) {
			printf("[Warning] [%d] out of range, non-transparent as default.\n", tmp_int);
		}
		ea_display_obj_params(ctx->display)->text_background_transparency = (tmp_int < 0 || tmp_int > 255) ? 255 : tmp_int;

		printf("\n==> Input text string(MAX len %d): ", DISPLAY_MAX_STR_LEN);
		RVAL_OK(input_value(tmp_str, INPUT_TYPE_STRING));
		snprintf(input->text, sizeof(tmp_str), "%s", tmp_str);
	} while (0);

	return rval;
}

static int input_line_attr(line_input_params_t *input)
{
	int rval = EA_SUCCESS;
	int tmp_int = 0;
	float tmp_float = 0.0f;

	do {
		printf("\n** Input Function Attribution **\n");
		printf("\n==> Input start x: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->start_x = tmp_float;

		printf("\n==> Input start y: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->start_y = tmp_float;

		printf("\n==> Input end x: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->end_x = tmp_float;

		printf("\n==> Input end y: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->end_y = tmp_float;

		printf("\n==> Input line thickness: ");
		RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
		input->params.thickness = tmp_int;

		printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
		printf("8: navy, 9: olive, 10: purple, 11:red, 12: silver, 13: teal, 14: white, 15: yellow.");
		printf("\n==> Input line color: ");
		RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
		if (tmp_int < 0 || tmp_int > 15) {
			printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_int);
		}
		input->params.color = (tmp_int < 0 || tmp_int > 15) ? 0 : tmp_int;
	} while (0);

	return rval;
}

static int input_circle_attr(circle_input_params_t *input)
{
	int rval = EA_SUCCESS;
	int tmp_int = 0;
	float tmp_float = 0.0f;

	do {
		printf("\n** Input Function Attribution **\n");
		printf("\n==> Input center x: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->center_x = tmp_float;

		printf("\n==> Input center y: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->center_y = tmp_float;

		printf("\n==> Input radius: ");
		RVAL_OK(input_value(&tmp_float, INPUT_TYPE_FLOAT));
		input->radius = tmp_float;

		printf("\n[Notice] set '-1' to draw solid circle.");
		printf("\n==> Input thickness: ");
		RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
		input->params.thickness = tmp_int;

		printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
		printf("8: navy, 9: olive, 10: purple, 11:red, 12: silver, 13: teal, 14: white, 15: yellow.");
		printf("\n==> Input circle line color(if solid circle, will also be bg color): ");
		RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
		if (tmp_int < 0 || tmp_int > 15) {
			printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_int);
		}
		input->params.color = (tmp_int < 0 || tmp_int > 15) ? 0 : tmp_int;

		if (input->params.thickness != -1) {
			printf("\n[Notice] 0: aqua, 1: black, 2: blue, 3: fuchsia, 4: gray 5: green 6: lime, 7: maroon, ");
			printf("8: navy, 9: olive, 10: purple, 11:red, 12: silver, 13: teal, 14: white, 15: yellow.");
			printf("\n==> Input background color: ");
			RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
			if (tmp_int < 0 || tmp_int > 15) {
				printf("[Warning] [%d] out of range, '0: aqua' as default.\n", tmp_int);
			}
			input->params.bg_color = (tmp_int < 0 || tmp_int > 15) ? 0 : tmp_int;

			printf("\n[Notice] Background transparency. min 0: transparent, max 255: non-transparent.");
			printf("\n==> Input background transparency: ");
			RVAL_OK(input_value(&tmp_int, INPUT_TYPE_INT));
			if (tmp_int < 0 || tmp_int > 255) {
				printf("[Warning] [%d] out of range, non-transparent as default.\n", tmp_int);
			}
			input->params.bg_transparency = (tmp_int < 0 || tmp_int > 255) ? 255 : tmp_int;
		}
	} while (0);

	return rval;
}

static void set_obj_win_attr(display_ctx_t *ctx)
{
	do {
		printf("\n** OBJ Window Attribution **\n");
		printf("[Notice] OBJ window size: [%0.0fx%0.0f].\n", \
			ea_display_obj_params(ctx->display)->dis_win_w,
			ea_display_obj_params(ctx->display)->dis_win_h);

		ea_display_obj_params(ctx->display)->obj_win_w = \
			ea_display_obj_params(ctx->display)->dis_win_w;

		ea_display_obj_params(ctx->display)->obj_win_h = \
			ea_display_obj_params(ctx->display)->dis_win_h;
	} while (0);
}

static int init_display(display_ctx_t *ctx)
{
	int rval = EA_SUCCESS;
	int features = 0;

	do {
		features = EA_ENV_ENABLE_IAV;

		if (ctx->draw_mode == DRAW_MODE_VOUT) {
			features |= EA_ENV_ENABLE_OSD_VOUT;
		} else if (ctx->draw_mode == DRAW_MODE_STREAM) {
			features |= EA_ENV_ENABLE_OSD_STREAM;
		}

		RVAL_OK(ea_env_open(features));

		if (ctx->draw_mode == DRAW_MODE_VOUT) {
			ctx->display = ea_display_new(EA_DISPLAY_VOUT, EA_DISPLAY_ANALOG_VOUT, EA_DISPLAY_BBOX_TEXTBOX, NULL);
			// change to next frame buffer in default, sync with stream mode
			RVAL_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)0));
		} else if (ctx->draw_mode == DRAW_MODE_STREAM) {
			ctx->display = ea_display_new(EA_DISPLAY_STREAM, ctx->stream_id, EA_DISPLAY_BBOX_TEXTBOX, NULL);
		}

		set_obj_win_attr(ctx);
	} while (0);

	return rval;
}

static void display_deinit(display_ctx_t *ctx)
{
	if (ctx->display) {
		ea_display_free(ctx->display);
		ctx->display = NULL;
	}
	ea_env_close();
}

static int display_config(display_ctx_t *ctx)
{
	int rval = EA_SUCCESS;
	int back2main = 0;
	int scanf_rval = 0;
	char opt, input[16];
	uint32_t dsp_pts = 0;

	box_input_params_t *bbox_input = &ctx->bbox_input;
	box_input_params_t *textbox_input = &ctx->textbox_input;
	line_input_params_t *line_input = &ctx->line_input;
	circle_input_params_t *circle_input = &ctx->circle_input;

	do {
		RVAL_OK(init_display(ctx));

		while (back2main == 0) {
			show_display_menu(ctx->draw_mode);
			printf("\n** Sub Menu Choice **\n");
			printf("\n==> Input your choice: ");
			scanf_rval = scanf("%s", input);
			if (scanf_rval != 1) {
				printf("Input choice ERROR.");
				continue;
			}
			opt = tolower(input[0]);
			switch (opt) {
			case '1':
				RVAL_OK(input_bbox_attr(ctx, bbox_input));
				enable_opencv_draw_mode(ctx);
				RVAL_OK(ea_display_set_bbox(ctx->display, bbox_input->text, \
					bbox_input->start_x, bbox_input->start_y, bbox_input->width, bbox_input->height));
				break;
			case '2':
				RVAL_OK(input_textbox_attr(ctx, textbox_input));
				enable_opencv_draw_mode(ctx);
				RVAL_OK(ea_display_set_textbox(ctx->display, textbox_input->text, \
					textbox_input->start_x, textbox_input->start_y, textbox_input->width, textbox_input->height));
				break;
			case '3':
				RVAL_OK(input_line_attr(line_input));
				enable_opencv_draw_mode(ctx);
				RVAL_OK(ea_display_set_line(ctx->display, line_input->start_x, line_input->start_y, \
					line_input->end_x, line_input->end_y, &line_input->params));

				break;
			case '4':
				RVAL_OK(input_circle_attr(circle_input));
				enable_opencv_draw_mode(ctx);
				RVAL_OK(ea_display_set_circle(ctx->display, \
					circle_input->center_x, circle_input->center_y, circle_input->radius, &circle_input->params));

				break;
			case '5':
				RVAL_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)dsp_pts));
				printf("\n** Display Refreshed **\n");
				break;
			case '6':
				ctx->enable_opencv = 1;
				break;
			case 'q':
				display_deinit(ctx);
				back2main = 1;
				break;
			default:
				printf("Unknown option, try again\n");
				break;
			}
		}
	} while (0);

	if (rval == EA_FAIL) {
		display_deinit(ctx);
	}

	return rval;
}

static void stop_display(int sig_num)
{
	exit_flag = 1;
	(void)sig_num;
	display_deinit(&ctx);
	exit(0);
}

static int interactive_mode()
{
	int rval = EA_SUCCESS;
	int scanf_rval = 0;
	char opt, input[16];

	do {
		while (exit_flag == 0) {
			show_main_menu();
			printf("\n** Main Menu Choice **\n");
			printf("\n==> Input your choice: ");
			scanf_rval = scanf("%s", input);
			if (scanf_rval != 1) {
				printf("Input choice ERROR.");
				continue;
			}
			opt = tolower(input[0]);
			memset(&ctx, 0, sizeof(display_ctx_t));
			switch (opt) {
			case 'v':
				ctx.draw_mode = DRAW_MODE_VOUT;
				RVAL_OK(display_config(&ctx));
				break;
			case 's':
				ctx.draw_mode = DRAW_MODE_STREAM;
				RVAL_OK(display_config(&ctx));
				break;
			case 'q':
				exit_flag = 1;
				break;
			default:
				printf("Unknown option, try again");
				break;
			}
		}
	} while(0);

	return rval;
}

static int show_eazyai_display(display_ctx_t *ctx, display_params_t *params)
{
	int rval = EA_SUCCESS;
	box_input_params_t *bbox_input = &ctx->bbox_input;
	box_input_params_t *textbox_input = &ctx->textbox_input;
	line_input_params_t *line_input = &ctx->line_input;
	circle_input_params_t *circle_input = &ctx->circle_input;
	uint32_t dsp_pts = 0;

	do {
		if (params->bbox) {
			bbox_input->start_x = params->start_x;
			bbox_input->start_y = params->start_y;
			bbox_input->width = params->width;
			bbox_input->height = params->height;
			ea_display_obj_params(ctx->display)->blur_strength = DISPLAY_DISABLE_STREAM_BLUR;
			if (params->mode == DRAW_MODE_STREAM) {
				ea_display_obj_params(ctx->display)->blur_strength = params->blur_strength;
			}

			if (ea_display_obj_params(ctx->display)->blur_strength == DISPLAY_DISABLE_STREAM_BLUR) {
				ea_display_obj_params(ctx->display)->border_thickness = params->thickness;
				ea_display_obj_params(ctx->display)->box_color = params->color;
				if (ea_display_obj_params(ctx->display)->border_thickness != -1) {
					ea_display_obj_params(ctx->display)->box_background_transparency = params->box_bg_transparency;
				}
				ea_display_obj_params(ctx->display)->title_pos = (ea_title_pos_type_t)params->title_pos;
				ea_display_obj_params(ctx->display)->font_size = params->font_size;
				ea_display_obj_params(ctx->display)->text_color = params->text_color;
				ea_display_obj_params(ctx->display)->text_background_color = params->text_bg_color;
				ea_display_obj_params(ctx->display)->text_background_transparency = params->text_bg_transparency;
				snprintf(bbox_input->text, DISPLAY_MAX_STR_LEN, "%s", params->string);
			}

			enable_opencv_draw_mode(ctx);
			RVAL_OK(ea_display_set_bbox(ctx->display, bbox_input->text, \
				bbox_input->start_x, bbox_input->start_y, bbox_input->width, bbox_input->height));
		}

		if (params->textbox) {
			textbox_input->start_x = params->start_x;
			textbox_input->start_y = params->start_y;
			textbox_input->width = params->width;
			textbox_input->height = params->height;
			ea_display_obj_params(ctx->display)->border_thickness = params->thickness;
			ea_display_obj_params(ctx->display)->box_color = params->color;
			ea_display_obj_params(ctx->display)->box_background_transparency = params->box_bg_transparency;
			ea_display_obj_params(ctx->display)->font_size = params->font_size;
			ea_display_obj_params(ctx->display)->text_color = params->text_color;
			ea_display_obj_params(ctx->display)->text_background_color = params->text_bg_color;
			ea_display_obj_params(ctx->display)->text_background_transparency = params->text_bg_transparency;
			snprintf(textbox_input->text, DISPLAY_MAX_STR_LEN, "%s", params->string);

			enable_opencv_draw_mode(ctx);
			RVAL_OK(ea_display_set_textbox(ctx->display, textbox_input->text, \
				textbox_input->start_x, textbox_input->start_y, textbox_input->width, textbox_input->height));
		}

		if (params->line) {
			line_input->start_x = params->start_x;
			line_input->start_y = params->start_y;
			line_input->end_x = params->end_x;
			line_input->end_y = params->end_y;
			line_input->params.thickness = params->thickness;
			line_input->params.color = params->color;
			enable_opencv_draw_mode(ctx);
			RVAL_OK(ea_display_set_line(ctx->display, line_input->start_x, line_input->start_y, \
				line_input->end_x, line_input->end_y, &line_input->params));
		}

		if (params->circle) {
			circle_input->center_x = params->center_x;
			circle_input->center_y = params->center_y;
			circle_input->radius = params->radius;
			circle_input->params.thickness = params->thickness;
			circle_input->params.color = params->color;
			if (circle_input->params.thickness != -1) {
				circle_input->params.bg_color = params->circle_bg_color;
				circle_input->params.bg_transparency = params->circle_bg_transparency;
			}

			enable_opencv_draw_mode(ctx);
			RVAL_OK(ea_display_set_circle(ctx->display, \
				circle_input->center_x, circle_input->center_y, circle_input->radius, &circle_input->params));
		}

		RVAL_OK(ea_display_refresh(ctx->display, (void *)(unsigned long)dsp_pts));

		while(!exit_flag) {
			sleep(10);
		}
	} while (0);

	return rval;
}

static int init_params(int argc, char **argv, display_ctx_t *ctx,  display_params_t *params)
{
	int rval = EA_SUCCESS;
	memset(params, 0, sizeof(display_params_t));
	memset(ctx, 0, sizeof(display_ctx_t));

	// default options
	params->mode = DRAW_MODE_VOUT;
	params->box_bg_transparency = DISPLAY_DEFAULT_TRANSPARENCY;
	params->text_bg_transparency = DISPLAY_DEFAULT_TRANSPARENCY;
	params->thickness = 10;
	params->blur_strength = DISPLAY_DISABLE_STREAM_BLUR;
	params->circle_bg_transparency = DISPLAY_DEFAULT_TRANSPARENCY;

	do {
		RVAL_OK(parse_param(argc, argv, params));
		ctx->draw_mode = params->mode;
		ctx->enable_opencv = params->opencv;
	} while(0);

	return rval;
}

static int command_line_mode(int argc, char **argv)
{
	int rval = EA_SUCCESS;
	display_params_t params;

	do {
		RVAL_OK(init_params(argc, argv, &ctx, &params));
		RVAL_OK(init_display(&ctx));
		RVAL_OK(show_eazyai_display(&ctx, &params));
	} while (0);

	if (rval == EA_FAIL) {
		display_deinit(&ctx);
	}

	return rval;
}

int main(int argc, char **argv)
{
	int rval = EA_SUCCESS;

	signal(SIGINT, stop_display);
	signal(SIGTERM, stop_display);
	signal(SIGQUIT, stop_display);

	do {
		if (argc == 1) {
			RVAL_OK(interactive_mode());
		} else {
			RVAL_OK(command_line_mode(argc, argv));
		}
	} while (0);

	return rval;
}
