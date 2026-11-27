#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <getopt.h>
#include <ctype.h>

#include <eazyai.h>
#include <nn_arm.h>

#include "nn_common.h"
#include "params_parser.h"

#include "nn_input.h"
#include "nn_preprocess.h"
#include "nn_inference.h"
#include "utils.h"
#include "nn_show_results.h"
#include "test_eazyai_params.h"
#include "eazyai_ut_ver.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define MODIFIED_DATE "[Modified Date: 20250310]"

typedef enum test_eazyai_numeric_short_options_e {
	OPTION_MODEL_PATH,
	OPTION_LABEL_PATH,
	OPTION_OUTPUT_DIR,
	OPTION_LUA_FILE_PATH,
	OPTION_QUEUE_SIZE,
	OPTION_THREAD_NUM,
	OPTION_ADES_CMD_FILE,
	OPTION_ACINF_GPU_ID,
	OPTION_OVERLAY_BUF_OFFSET,
	OPTION_YUV,
	OPTION_MULTI_IN,
	OPTION_IN_ROI,
	OPTION_EXTRA_INPUT,
	OPTION_SUPPORT_LIST,
	OPTION_VOUT_ID,
	OPTION_FSYNC_OFF,
	OPTION_RESULT_TO_TXT,
	OPTION_HOLD_IMG,
	OPTION_DISABLE_AUTO_ODF_CONVERT,
	OPTION_NN_IN_COLOR_FORMAT,
	OPTION_INTERVAL_LOOP_COUNT,
	OPTION_NVP_ID,
	OPTION_CVFLOW_LOADING,
	OPTION_NVP_ID_MAP,
	OPTION_CVFLOW_BATCH,
	OPTION_CVFLOW_PRIORITY,
	OPTION_EA_STATS_CVFLOW,
	OPTION_EA_STATS_CPU,
	OPTION_EA_STATS_DDR,
} test_eazyai_numeric_short_options_t;

#define	NO_ARG	0
#define	HAS_ARG	1

#define APP_MODE_OPTIONS \
	{"mode", HAS_ARG, 0, 'm'}

#define LIVE_INPUT_OPTIONS \
	{"canvas_id", HAS_ARG, 0, 'c'}, \
	{"pyramid_id", HAS_ARG, 0, 'p'}

#define LIVE_PREPROCESS_OPTIONS \
	{"rgb", NO_ARG, 0, 'r'}, \
	{"roi", HAS_ARG, 0, OPTION_IN_ROI}, \
	{"yuv", NO_ARG, 0, OPTION_YUV}, \
	{"nn_in_cf", HAS_ARG, 0, OPTION_NN_IN_COLOR_FORMAT}

#define FILE_INPUT_AND_PREPROCESS_OPTIONS \
	{"isrc", HAS_ARG, 0, OPTION_MULTI_IN}

#define COMMON_INFERENCE_OPTIONS \
	{"model_path", HAS_ARG, 0, OPTION_MODEL_PATH}, \
	{"dis_auto_odfc", NO_ARG, 0, OPTION_DISABLE_AUTO_ODF_CONVERT}, \
	{"nvp_id", HAS_ARG, 0, OPTION_NVP_ID}, \
	{"nvp_id_map", HAS_ARG, 0, OPTION_NVP_ID_MAP}

#define FILE_INFERENCE_OPTIONS \
	{"ades_cmd_file", HAS_ARG, 0, OPTION_ADES_CMD_FILE}, \
	{"acinf_gpu_id", HAS_ARG, 0, OPTION_ACINF_GPU_ID}

#define COMMON_POSTPROCESS_OPTIONS \
	{"nn_arm_name", HAS_ARG, 0, 'n'}, \
	{"queue_size", HAS_ARG, 0, OPTION_QUEUE_SIZE}, \
	{"lua_file", HAS_ARG, 0, OPTION_LUA_FILE_PATH}, \
	{"thread_num", HAS_ARG, 0, OPTION_THREAD_NUM}, \
	{"extra_input", HAS_ARG, 0, OPTION_EXTRA_INPUT}, \
	{"label_path", HAS_ARG, 0, OPTION_LABEL_PATH}

#define LIVE_POSTPROCESS_OPTIONS \
	{"hold_img", NO_ARG, 0, OPTION_HOLD_IMG}

#define COMMON_SHOW_RESULT_OPTIONS \
	{"draw_mode", HAS_ARG, 0, 'd'}

#define LIVE_SHOW_RESULTS_OPTIONS \
	{"stream_id", HAS_ARG, 0, 's'}, \
	{"fsync_off", NO_ARG, 0, OPTION_FSYNC_OFF}, \
	{"stream_offset", HAS_ARG, 0, OPTION_OVERLAY_BUF_OFFSET}, \
	{"vout_id", HAS_ARG, 0, OPTION_VOUT_ID}

#define FILE_SHOW_RESULTS_OPTIONS \
	{"to_txt", HAS_ARG, 0, OPTION_RESULT_TO_TXT}, \
	{"output_dir", HAS_ARG, 0, OPTION_OUTPUT_DIR}

#define MISCELLANEOUS_OPTIONS \
	{"support", NO_ARG, 0, OPTION_SUPPORT_LIST}, \
	{"log_level", HAS_ARG, 0, 'v'}, \
	{"iter", HAS_ARG, 0, 't'}, \
	{"interval", HAS_ARG, 0, OPTION_INTERVAL_LOOP_COUNT}, \
	{"cavalry_load", HAS_ARG, 0, OPTION_CVFLOW_LOADING}, \
	{"batch", HAS_ARG, 0, OPTION_CVFLOW_BATCH}, \
	{"priority", HAS_ARG, 0, OPTION_CVFLOW_PRIORITY}

#define EA_STATS_OPTIONS \
	{"stats_cvflow", HAS_ARG, 0, OPTION_EA_STATS_CVFLOW}, \
	{"stats_cpu", NO_ARG, 0, OPTION_EA_STATS_CPU}, \
	{"stats_ddr", HAS_ARG, 0, OPTION_EA_STATS_DDR}, \
	{0, 0, 0, 0}


static struct option long_options[] = {
	APP_MODE_OPTIONS,
	LIVE_INPUT_OPTIONS,
	LIVE_PREPROCESS_OPTIONS,
	FILE_INPUT_AND_PREPROCESS_OPTIONS,
	COMMON_INFERENCE_OPTIONS,
	FILE_INFERENCE_OPTIONS,
	COMMON_POSTPROCESS_OPTIONS,
	LIVE_POSTPROCESS_OPTIONS,
	COMMON_SHOW_RESULT_OPTIONS,
	LIVE_SHOW_RESULTS_OPTIONS,
	FILE_SHOW_RESULTS_OPTIONS,
	MISCELLANEOUS_OPTIONS,
	EA_STATS_OPTIONS,
};

static const char *short_options = "m:v:d:n:rs:c:p:t:";

static const struct hint_s hint[] = {
	{"", "\t\tRun mode: (0 = live), (1 = file), (2 = dummy). Default is live mode."},
	{"", "\t\tCanvas ID. Default is 1."},
	{"", "\t\tPyramid ID."},
	{"", "\t\tSet color type to rgb_planar, default is bgr_planar. Only for live mode. It will be deprecated, suggest use option --nn_in_cf."},
	{"", "\t\tROI of image, default is full image, order of roi parameters: x,y,h,w. Only for live mode."},
	{"", "\t\tEnable YUV input from IAV. Default is disable. It will be deprecated, suggest use option --nn_in_cf."},
	{"", "\t\tSet color format of model, 0=bgr_planar, 1=rgb_planar, 2=grayscale, 3=yuv_nv12. Default is 0. Only for live mode."},
	{"", "\t\tMulti input, e.g. -isrc \"i:data=image|t:jpeg|c:rgb|r:0,0,0,0|d:cpu\". Only for file mode."},
	{"", "\t\tPath of Cavalry binary file."},
	{"", "\tDisable output float32 data from float16 data on non-float32 CVflow ARCH. Default is enable."},
	{"", "\t\tSpecify the NVP ID. Only valid for N1."},
	{"", "\t\tSpecify the NVP ID bitmap to set NVP affinity, the value can be in decimal, hexadecimal or octal. For example, 0x03 means to use NVP0 and NVP1. Only valid for N1."},
	{"", "\tEnable ADES with the ADES command file path, default will enable Acinference without this file."},
	{"", "\tAcinference GPU ID. Default is -1 (CPU). Only for Acinference."},
	{"", "\tNN Arm task name."},
	{"", "\t\tQueue size, test_eazyai is refined to use single thread, use test_eazyai_queue for this option."},
	{"", "\t\tLua file name."},
	{"", "\t\tThread number, test_eazyai is refined to use single thread, use test_eazyai_queue for this option."},
	{"", "\tExtra input for network."},
	{"", "\t\tPath of class names file."},
	{"", "\t\tEnable or disable to hold image data for postprocess. Default is disable. Only for live mode."},
	{"", "\t\tDraw mode, 0=draw bbox, 1=draw img."},
	{"", "\t\tStream ID to draw. Default is -1, means app doesn't use stream to draw."},
	{"", "\t\tEnable or disable frame sync, default is enable."},
	{"", "\tOverlay buffer offset for multi-stream display."},
	{"", "\t\tVOUT Id for display. Default is 1, means to use HDMI / CVBS."},
	{"", "\t\tSave detection results to txt file. Only for file mode."},
	{"", "\t\tPath to contain output file."},
	{"", "\t\tShow support list."},
	{"", "\t\tLog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
	{"", "\t\tIteration of running inference or postprocess, loop forever (0xffffffff) if set 0. Default is 1."},
	{"", "\t\tInterval loop count, should be less than or equal iteration count. Default is 1."},
	{"", "\tSpecify the percentage of Cavalry loading for dummy mode, ex. 0.5."},
	{"", "\t\tSpecify the batch of Cavalry for dummy mode, ex. 1."},
	{"", "\t\tSpecify network inference priority."},
	{"", "\tEnable CVFlow statistics with sampling interval in microseconds. ex. 100."},
	{"", "\t\tEnable CPU statistics"},
	{"", "\t\tEnable DDR statistics with sampling interval in milliseconds. ex. 10."},
};

static void print_pipeline()
{
	char *buf = NULL;
	pipeline_info_t live_pipeline_info[5];
	pipeline_info_t file_pipeline_info[4];
	buf = (char *)malloc(PRINT_ROW * ((ITEM_LEN + SEPARATOR_LEN) * PRINT_COLUMN));
	if (buf != NULL) {
		struct option live_input_opt[] = {LIVE_INPUT_OPTIONS};
		struct option live_preprocess_opt[] = {LIVE_PREPROCESS_OPTIONS};
		struct option live_inference_opt[] = {COMMON_INFERENCE_OPTIONS};
		struct option live_postprocess_opt[] = {COMMON_POSTPROCESS_OPTIONS, LIVE_POSTPROCESS_OPTIONS};
		struct option live_show_results_opt[] = {COMMON_SHOW_RESULT_OPTIONS, LIVE_SHOW_RESULTS_OPTIONS};
		live_pipeline_info[0].option = live_input_opt;
		live_pipeline_info[0].num = sizeof(live_input_opt) / sizeof(live_input_opt[0]);
		live_pipeline_info[1].option = live_preprocess_opt;
		live_pipeline_info[1].num = sizeof(live_preprocess_opt) / sizeof(live_preprocess_opt[0]);
		live_pipeline_info[2].option = live_inference_opt;
		live_pipeline_info[2].num = sizeof(live_inference_opt) / sizeof(live_inference_opt[0]);
		live_pipeline_info[3].option = live_postprocess_opt;
		live_pipeline_info[3].num = sizeof(live_postprocess_opt) / sizeof(live_postprocess_opt[0]);
		live_pipeline_info[4].option = live_show_results_opt;
		live_pipeline_info[4].num = sizeof(live_show_results_opt) / sizeof(live_show_results_opt[0]);
		generate_table("test_eazyai", live_pipeline_info, buf, "live", 5);
		printf("\ntest_eazyai live usage:\n");
		printf("test_eazyai -m 0 -s 0 -d 0 -r -n yolov3 "
			"--model_path onnx_yolov3_cavalry.bin --lua_file yolov3.lua "
			"--label_path label_coco_80.txt --fsync_off\n");

		struct option file_input_and_prep_opt[] = {FILE_INPUT_AND_PREPROCESS_OPTIONS};
		struct option file_inference_opt[] = {COMMON_INFERENCE_OPTIONS, FILE_INFERENCE_OPTIONS};
		struct option file_postprocess_opt[] = {COMMON_POSTPROCESS_OPTIONS};
		struct option file_show_results_opt[] = {COMMON_SHOW_RESULT_OPTIONS, FILE_SHOW_RESULTS_OPTIONS};
		file_pipeline_info[0].option = file_input_and_prep_opt;
		file_pipeline_info[0].num = sizeof(file_input_and_prep_opt) / sizeof(file_input_and_prep_opt[0]);
		file_pipeline_info[1].option = file_inference_opt;
		file_pipeline_info[1].num = sizeof(file_inference_opt) / sizeof(file_inference_opt[0]);
		file_pipeline_info[2].option = file_postprocess_opt;
		file_pipeline_info[2].num = sizeof(file_postprocess_opt) / sizeof(file_postprocess_opt[0]);
		file_pipeline_info[3].option = file_show_results_opt;
		file_pipeline_info[3].num = sizeof(file_show_results_opt) / sizeof(file_show_results_opt[0]);
		generate_table("test_eazyai", file_pipeline_info, buf, "file", 4);
		printf("\ntest_eazyai file usage:\n");
		printf("test_eazyai -m 1 -d 0 -n yolov3 "
			"--model_path onnx_yolov3_cavalry.bin --lua_file yolov3.lua --isrc "
			"i:input.1=in|t:jpg|c:rgb --label_path label_coco_80.txt --output_dir out/\n");
		printf("\ntest_eazyai file usage with Ades on PC:\n");
		printf("test_eazyai -m 1 -d 0 -n yolov3 "
			"--model_path <usr_path>/out_onnx_yolov3_parser/onnx_yolov3.json "
			"--lua_file yolov3.lua --isrc i:input.1=<usr_path>/dra_img|t:jpg|c:rgb "
			"--label_path <usr_path>/label_coco_80.txt "
			"--output_dir <usr_path>/yolov3/out --ades_cmd_file <usr_path>/ades_onnx_yolov3/onnx_yolov3_ades.cmd\n");
		printf("\ntest_eazyai file usage with Acinference on PC:\n");
		printf("test_eazyai -m 1 -d 0 -n yolov3 "
			"--model_path <usr_path>/out_onnx_yolov3_parser/onnx_yolov3.json "
			"--lua_file yolov3.lua --isrc i:data=<usr_path>/dra_img|t:jpg|c:rgb "
			"--label_path <usr_path>/label_coco_80.txt --output_dir <usr_path>/yolov3/out\n");
		printf("\ntest_eazyai dummy usage:\n");
		printf("test_eazyai -m 2 --model_path onnx_yolov3_cavalry.bin\n\n");
		free(buf);
	}
}

static int check_params(test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;
	do {
		if ((((params->out_type_map & (NN_OUT_DST_VOUT | NN_OUT_DST_STREAM)) ==
				(NN_OUT_DST_VOUT | NN_OUT_DST_STREAM)) ||
				(((params->out_type_map & (NN_OUT_DST_VOUT | NN_OUT_DST_STREAM)) == 0) &&
				(params->stream_id >= 0 && params->vout_id >= 0))) &&
				(params->mode == RUN_MODE_LIVE)) {
			EA_LOG_ERROR("Stream and Vout are set simultaneously. Only support one of them in live mode.\n");
			rval = EA_FAIL;
			break;
		}
		if (((params->in_type_map & (NN_IN_SRC_CANVAS_BUF | NN_IN_SRC_PYRAMID_BUF)) ==
				(NN_IN_SRC_CANVAS_BUF | NN_IN_SRC_PYRAMID_BUF)) &&
				params->mode == RUN_MODE_LIVE) {
			EA_LOG_ERROR("Canvas and Pyramid buffer are set simultaneously. Only support one of them in live mode.\n");
			rval = EA_FAIL;
			break;
		}
	} while (0);

	return rval;
}

static void usage(void)
{
	printf("test_eazyai [%d.%d.%d] %s usage:\n", EAZYAI_UT_VERSION_MAJOR, EAZYAI_UT_VERSION_MINOR, EAZYAI_UT_VERSION_PATCH, MODIFIED_DATE);
	for (size_t i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; i++) {
		if (isalpha(long_options[i].val)) {
			printf("-%c ", long_options[i].val);
		} else {
			printf("   ");
		}
		printf("--%s", long_options[i].name);
		if (hint[i].arg[0] != 0) {
			printf(" [%s]", hint[i].arg);
		}
		printf("\t%s\n", hint[i].str);
	}
	print_pipeline();
	support_list();
}

static int parse_param(int argc, char **argv, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;
	int ch;
	int option_index = 0;
	int value;
	long l_value;
	char *p_end = NULL;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
			case 'm':
				params->mode = atoi(optarg);
				if (params->mode < RUN_MODE_LIVE || params->mode >= RUN_MODE_NUM) {
					EA_LOG_ERROR("mode is wrong, %d\n", params->mode);
					rval = EA_FAIL;
					break;
				}
				break;
			case 'v':
				params->log_level = atoi(optarg);
				if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level >= EA_LOG_LEVEL_INVALID) {
					EA_LOG_ERROR("log_level is wrong, %d\n", params->log_level);
					rval = EA_FAIL;
					break;
				}
				break;
			case OPTION_OUTPUT_DIR:
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("output_dir is empty\n");
					rval = EA_FAIL;
					break;
				}
				if (value > MAX_STR_LEN) {
					EA_LOG_ERROR("output_dir should be no more than %d characters, %s\n", MAX_STR_LEN, optarg);
					rval = EA_FAIL;
					break;
				}
				strncpy(params->output_dir, optarg, MAX_STR_LEN);
				if (optarg[value - 1] != '/') {
					strncat(params->output_dir, "/", MAX_STR_LEN - strlen(params->output_dir));
				}
				break;
			case OPTION_EXTRA_INPUT:
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("path for extra input is empty\n");
					rval = EA_FAIL;
					break;
				}
				if (value > MAX_STR_LEN) {
					EA_LOG_ERROR("path for extra input should be no more than %d characters, %s\n", MAX_STR_LEN, optarg);
					rval = EA_FAIL;
					break;
				}
				strncpy(params->extra_input, optarg, MAX_STR_LEN);
				break;
			case OPTION_SUPPORT_LIST:
				params->support = 1;
				break;
			case 'd':
				value = atoi(optarg);
				if (value < DRAW_BBOX_TEXTBOX || value > DRAW_256_COLORS_IMAGE) {
					EA_LOG_ERROR("draw mode is wrong, %d\n", params->draw_mode);
					rval = EA_FAIL;
					break;
				}
				params->draw_mode = value;

				break;
			case 's':
				params->stream_id = atoi(optarg);
				if (params->stream_id < 0) {
					EA_LOG_ERROR("stream ID is wrong, %d\n", params->stream_id);
					rval = EA_FAIL;
					break;
				}
				params->out_type_map |= NN_OUT_DST_STREAM;
				break;
			case 'c':
				params->canvas_id = atoi(optarg);
				if (params->canvas_id < 0) {
					EA_LOG_ERROR("canvas ID is wrong, %d\n", params->canvas_id);
					rval = EA_FAIL;
					break;
				}
				params->in_type_map |= NN_IN_SRC_CANVAS_BUF;
				break;
			case 'p':
				value = sscanf(optarg, "%d,%d",
					&params->pyramid[0], &params->pyramid[1]);
				if (value != 2) {
					printf("pyramid parameters are wrong, %s\n", optarg);
					rval = EA_FAIL;
					break;
				}
				params->in_type_map |= NN_IN_SRC_PYRAMID_BUF;
				break;
			case OPTION_MULTI_IN:
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("multi in is empyt\n");
					rval = EA_FAIL;
					break;
				}
				strncpy(params->multi_in_params[params->multi_in_num],
					optarg, MAX_STR_LEN);
				params->multi_in_num++;
				if (params->multi_in_num > NN_MAX_PORT_NUM) {
					EA_LOG_ERROR("network input number more than %d\n", NN_MAX_PORT_NUM);
					rval = EA_FAIL;
					break;
				}
				break;
			case OPTION_MODEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("model_path is empty\n");
					rval = EA_FAIL;
					break;
				}
				params->model_path = optarg;
				break;
			case OPTION_LABEL_PATH:
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("label_path is empty\n");
					rval = EA_FAIL;
					break;
				}

				params->label_path = optarg;
				break;
			case 'n':
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("model name is empty\n");
					rval = EA_FAIL;
					break;
				}
				params->arm_nn_name = optarg;
				break;
			case 'r':
				params->nn_in_cf = RGB_PLANAR;
				break;
			case OPTION_NN_IN_COLOR_FORMAT:
				params->nn_in_cf = atoi(optarg);
				if (params->nn_in_cf < 0 || params->nn_in_cf >= COLOR_FORMAT_NUM) {
					EA_LOG_ERROR("color format is wrong, %d\n", params->nn_in_cf);
					rval = EA_FAIL;
					break;
				}
				break;
			case OPTION_LUA_FILE_PATH:
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("lua file is empty\n");
					rval = EA_FAIL;
					break;
				}
				params->lua_file_path = optarg;
				break;
			case OPTION_QUEUE_SIZE:
				EA_LOG_NOTICE("test_eazyai is refined to use single thread, please use test_eazyai_queue for this option.\n");
				break;
			case OPTION_THREAD_NUM:
				EA_LOG_NOTICE("test_eazyai is refined to use single thread, please use test_eazyai_queue for this option.\n");
				break;
			case OPTION_ADES_CMD_FILE:
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("ades command file is empty\n");
					rval = EA_FAIL;
					break;
				}
				params->ades_cmd_file = optarg;
				break;
			case OPTION_ACINF_GPU_ID:
				value = atoi(optarg);
				if (value < -1)  {
					EA_LOG_ERROR("acinf_gpu id should be >= -1");
					rval = EA_FAIL;
					break;
				}
				params->acinf_gpu_id = value;
				break;
			case OPTION_OVERLAY_BUF_OFFSET:
				params->overlay_buffer_offset = strtol(optarg, NULL, 0);
				break;
			case OPTION_YUV:
				params->nn_in_cf = YUV_NV12;
				break;
			case OPTION_FSYNC_OFF:
				params->enable_fsync_flag = 0;
				break;
			case OPTION_HOLD_IMG:
				params->enable_hold_img_flag = 1;
				break;
			case OPTION_IN_ROI:
				value = sscanf(optarg, "%d,%d,%d,%d",
					&(params->roi.x), &(params->roi.y),
					&(params->roi.h), &(params->roi.w));
				if (value != 4) {
					printf("roi parameters are wrong, %s\n", optarg);
					rval = EA_FAIL;
					break;
				}
				RVAL_ASSERT(params->roi.x >= 0 && params->roi.y >= 0 &&
					params->roi.h >= 0 && params->roi.w >= 0);
				break;
			case OPTION_VOUT_ID:
				value = atoi(optarg);
				if (value < EA_DISPLAY_DIGITAL_VOUT ||
					value >= EA_DISPLAY_VOUT_NUM)  {
					EA_LOG_ERROR("vout id parameter is wrong, %d\n", value);
					rval = EA_FAIL;
					break;
				}
				params->vout_id = value;
				params->out_type_map |= NN_OUT_DST_VOUT;
				break;
			case OPTION_RESULT_TO_TXT:
				value = strlen(optarg);
				if (value == 0) {
					EA_LOG_ERROR("The path of txt file to save result is empty\n");
					rval = EA_FAIL;
					break;
				}
				params->result_f_path = optarg;
				break;
			case OPTION_DISABLE_AUTO_ODF_CONVERT:
				params->disable_output_fp16_2_fp32 = 1;
				break;
			case 't':
				value = atoi(optarg);
				if (value == 0) {
					params->total_loop_count = ~0;
				} else {
					params->total_loop_count = value;
				}
				break;
			case OPTION_INTERVAL_LOOP_COUNT:
				value = atoi(optarg);
				if (value == 0) {
					params->interval_loop_count = 1;
				} else {
					params->interval_loop_count = value;
				}
				break;
			case OPTION_NVP_ID:
				value = atoi(optarg);
				if (value < 0) {
					EA_LOG_ERROR("NVP ID should be greater than or equal to 0.\n");
					rval = EA_FAIL;
					break;
				}
				params->nvp_id_map = 1 << value;
				break;
			case OPTION_NVP_ID_MAP:
				l_value = strtoll(optarg, &p_end, 0);
				if (p_end != (optarg + strlen(optarg))) {
					EA_LOG_ERROR("The parameter of nvp id map is wrong.\n");
					rval = EA_FAIL;
					break;
				}
				if (l_value < 0) {
					EA_LOG_ERROR("NVP ID bitmap should be greater than or equal to 0.\n");
					rval = EA_FAIL;
					break;
				}
				params->nvp_id_map = (unsigned long)l_value;
				break;
			case OPTION_CVFLOW_LOADING:
				params->cavalry_load_percent = atof(optarg);
				if (params->cavalry_load_percent <= 0 || params->cavalry_load_percent > 1) {
					EA_LOG_ERROR("The loading percent of cavalry should be in (0 ~ 1].\n");
					rval = EA_FAIL;
					break;
				}
				break;
			case OPTION_CVFLOW_BATCH:
				params->batch = atoi(optarg);
				if (params->batch <= 0) {
					EA_LOG_ERROR("The batch %d of cavalry is invalid.", params->batch);
					rval = EA_FAIL;
					break;
				}
				break;
			case OPTION_CVFLOW_PRIORITY:
				params->priority = atoi(optarg);
				if (params->priority < 0 || params->priority > 31) {
					EA_LOG_ERROR("The priority %d of cavalry is invalid.", params->priority);
					rval = EA_FAIL;
					break;
				}
				break;
			case OPTION_EA_STATS_CVFLOW:
				params->enable_ea_stats_cvflow = 1;
				if (!optarg || strlen(optarg) == 0) {
					EA_LOG_ERROR("--stats_cvflow requires interval parameter (e.g., --stats_cvflow 100)\n");
					rval = EA_FAIL;
					break;
				}
				params->ea_stats_cvflow_sample_interval_us = atoi(optarg);
				break;
			case OPTION_EA_STATS_CPU:
				params->enable_ea_stats_cpu = 1;
				break;
			case OPTION_EA_STATS_DDR:
				params->enable_ea_stats_ddr = 1;
				if (!optarg || strlen(optarg) == 0) {
					EA_LOG_ERROR("--stats_ddr requires interval parameter (e.g., --stats_ddr 10)\n");
					rval = EA_FAIL;
					break;
				}
				params->ea_stats_ddr_sample_interval_ms = atoi(optarg);
				break;
			default:
				EA_LOG_ERROR("unknown option found: %c\n", ch);
				rval = EA_FAIL;
				break;
			}
		}
	} while (0);

	return rval;
}

int test_eazyai_init_param(int argc, char **argv, test_eazyai_params_t *params)
{
	int rval = EA_SUCCESS;
	ea_env_arch_t arch = EA_ENV_ARCH_INVALID;
	const char *chip_name = NULL;

	memset(params, 0, sizeof(test_eazyai_params_t));

	params->mode = RUN_MODE_LIVE;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->draw_mode = DRAW_BBOX_TEXTBOX;
	params->nn_in_cf = BGR_PLANAR;

	params->enable_fsync_flag = 1;

	params->canvas_id = DEFAULT_CANVAS_ID;
	params->vout_id = DEFAULT_VOUT_ID;
	params->stream_id = DEFAULT_STREAM_ID;

	params->acinf_gpu_id = -1;
	params->overlay_buffer_offset = -1;

	params->total_loop_count = 1;
	params->interval_loop_count = 0;

	params->nvp_id_map = 0;
	params->cavalry_load_percent = 1;
	params->prep_device_id = EA_VP;
	params->batch = 1;
	params->priority = 0;

	/* EA Stats default values - all disabled by default */
	params->enable_ea_stats_cvflow = 0;              /* Default to disabled */
	params->enable_ea_stats_cpu = 0;                 /* Default to disabled */
	params->enable_ea_stats_ddr = 0;                 /* Default to disabled */

	/* EA Stats interval parameters - no default values */
	params->ea_stats_cvflow_sample_interval_us = 0;   /* Must be specified by user */
	params->ea_stats_ddr_sample_interval_ms = 0;      /* Must be specified by user */

	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			RVAL_OK(parse_param(argc, argv, params));
		}
		if (!!params->support) {
			support_list();
			exit(0);
		}

		RVAL_OK(check_params(params));
		if (params->mode == RUN_MODE_LIVE) {
			if (params->stream_id < 0) {
				params->out_type_map |= NN_OUT_DST_VOUT;
				if (params->vout_id < 0) {
					params->vout_id = EA_DISPLAY_ANALOG_VOUT;
				}
			} else if (params->stream_id >= 0 && params->vout_id < 0) {
				params->out_type_map |= NN_OUT_DST_STREAM;
			}

			if ((params->in_type_map & NN_IN_SRC_PYRAMID_BUF) != NN_IN_SRC_PYRAMID_BUF) {
				params->in_type_map |= NN_IN_SRC_CANVAS_BUF;
				if (params->canvas_id < 0) {
					params->canvas_id = 1;
				}
			}
		}

		EA_LOG_SET_LOCAL(params->log_level);
		EA_LOG_NOTICE("live parameters:\n");
		EA_LOG_NOTICE("\tmode: %d\n", params->mode);
		EA_LOG_NOTICE("\toutput_dir path: %s\n", params->output_dir);
		EA_LOG_NOTICE("\tlog level: %d\n", params->log_level);
		EA_LOG_NOTICE("\tdraw mode: %d\n", params->draw_mode);
		EA_LOG_NOTICE("\tstream ID: %d\n", params->stream_id);
		EA_LOG_NOTICE("\tVOUT ID: %d\n", params->vout_id);
		EA_LOG_NOTICE("\tmodel path: %s\n", params->model_path);
		EA_LOG_NOTICE("\tlabel path: %s\n", params->label_path);
		EA_LOG_NOTICE("\tmodel name: %s\n", params->arm_nn_name);
		EA_LOG_NOTICE("\tcolor format: %d\n", params->nn_in_cf);
		EA_LOG_NOTICE("\tcanvas id: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tfile name of saving result to txt: %s\n",
			params->result_f_path);
		EA_LOG_NOTICE("\tbatch: %d\n", params->batch);
		EA_LOG_NOTICE("\tpriority: %d\n", params->priority);
		EA_LOG_NOTICE("\tenable_ea_stats_cvflow: %d", params->enable_ea_stats_cvflow);
		if (params->enable_ea_stats_cvflow) {
			printf(" (interval: %uus)\n", params->ea_stats_cvflow_sample_interval_us);
		}
		EA_LOG_NOTICE("\tenable_ea_stats_cpu: %d\n", params->enable_ea_stats_cpu);
		EA_LOG_NOTICE("\tenable_ea_stats_ddr: %d", params->enable_ea_stats_ddr);
		if (params->enable_ea_stats_ddr) {
			printf(" (interval: %ums)\n", params->ea_stats_ddr_sample_interval_ms);
		}

		if (params->draw_mode == DRAW_BBOX_TEXTBOX) {
			params->draw_mode = EA_DISPLAY_BBOX_TEXTBOX;
		} else if (params->draw_mode == DRAW_256_COLORS_IMAGE) {
			params->draw_mode = EA_DISPLAY_256_COLORS;
		}

		params->interval_loop_count = params->interval_loop_count == 0 ? params->total_loop_count :
			params->interval_loop_count < params->total_loop_count ?
			params->interval_loop_count : params->total_loop_count;

		arch = get_chip_id();
		if (arch == EA_ENV_ARCH_INVALID) {
			printf("chip is not supported, please ask Ambarella support for detail.\n");
			print_supported_chips();
			rval = EA_FAIL;
			break;
		}
		chip_name = get_chip_name(arch);
		RVAL_ASSERT(chip_name != NULL);
		EA_LOG_NOTICE("\tcurrent chip: %s\n", chip_name);
		if (arch == EA_ENV_ARCH_INVALID) {
			params->prep_device_id = EA_CPU;
			EA_LOG_NOTICE("%s only support running preprocess on CPU.\n", chip_name);
		}
		if (params->batch > 1 && params->mode != RUN_MODE_DUMMY) {
			EA_LOG_ERROR("batch > 1 is only supported in dummy mode.\n");
			rval = EA_FAIL;
			break;
		}
		if (params->mode == RUN_MODE_DUMMY) {
			params->disable_output_fp16_2_fp32 = 1;
		}
	} while (0);

	return rval;
}
