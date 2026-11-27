#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <getopt.h>

#include <eazyai.h>
#include <nn_arm.h>

#include "nn_common.h"
#include "params_parser.h"

#include "nn_input.h"
#include "nn_preprocess.h"
#include "nn_inference.h"
#include "utils.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static const char *support_chip_arch[] = {
	[EA_ENV_ARCH_SIMULATOR] = "simulator",
	[EA_ENV_ARCH_CV22] = "cv22",
	[EA_ENV_ARCH_CV2] = "cv2",
	[EA_ENV_ARCH_CV25] = "cv25",
	[EA_ENV_ARCH_CV28] = "cv28",
	[EA_ENV_ARCH_CV5] = "cv5",
	[EA_ENV_ARCH_CV52] = "cv52",
	[EA_ENV_ARCH_CV72] = "cv72",
	[EA_ENV_ARCH_CV75] = "cv75",
	[EA_ENV_ARCH_N1] = "n1",
	[EA_ENV_ARCH_N1_655] = "n1-655",
};

#define DUMMY_DATA_LENGTH	(256)
int dummy_input_generate_data(ea_tensor_t *tensor)
{
	int rval = EA_SUCCESS;
	int size = 0;
	uint8_t *data = NULL;
	uint32_t loop_num = 0;
	int i = 0, remainder = 0;
	uint32_t j = 0;
	uint8_t dummy_data[DUMMY_DATA_LENGTH];

	do {
		RVAL_ASSERT(tensor != NULL);
		data = (uint8_t *)ea_tensor_data(tensor);
		size = ea_tensor_size(tensor);
		for (i = 0; i < DUMMY_DATA_LENGTH; i++) {
			dummy_data[i] = i;
		}

		loop_num = size / DUMMY_DATA_LENGTH;
		remainder = size % DUMMY_DATA_LENGTH;

		for (j = 0; j < loop_num; j++) {
			memcpy(data, &dummy_data[0], DUMMY_DATA_LENGTH);
			data += DUMMY_DATA_LENGTH;
		}
		if (remainder) {
			memcpy(data, &dummy_data[0], remainder);
		}

		RVAL_OK(ea_tensor_sync_cache(tensor, EA_CPU, EA_VP));
	} while (0);

	return rval;
}

static int check_crop(const size_t *shape, ea_roi_t *roi, int *crop_flag)
{
	int rval = EA_SUCCESS;

	do {
		if (roi->x == 0 && roi->y == 0) {
			if (((size_t)roi->h == shape[EA_H] &&
				(size_t)roi->w == shape[EA_W]) ||
				(roi->h == 0 && roi->w == 0)) {
				*crop_flag = 0;
			} else {
				RVAL_ASSERT(roi->h > 0 && roi->w > 0);
				if ((size_t)roi->w > shape[EA_W]) {
					roi->w = shape[EA_W];
				}
				if ((size_t)roi->h > shape[EA_H]) {
					roi->h = shape[EA_H];
				}
				*crop_flag = 1;
			}
		} else {
			RVAL_ASSERT(roi->h > 0 && roi->w > 0 && roi->x >= 0 && roi->y >= 0);
			if ((size_t)(roi->x + roi->w) > shape[EA_W]) {
				roi->w = shape[EA_W] - roi->x;
			}
			if ((size_t)(roi->y + roi->h) > shape[EA_H]) {
				roi->h = shape[EA_H] - roi->y;
			}
			*crop_flag = 1;
		}
	} while (0);

	return rval;
}

int check_file_inference_port_info(nn_inference_t *nn_inf,
	nn_in_file_params_t *in_params)
{
	int rval = EA_SUCCESS;
	int i, j;

	do {
		if (nn_inf->in_num != in_params->multi_in_num) {
			rval = EA_FAIL;
			EA_LOG_ERROR("input source number isn't equal to network input number.\n");
			break;
		}

		for (i = 0; i < in_params->multi_in_num; i++) {
			for (j = 0; j < nn_inf->in_num; j++) {
				if (strcmp(ea_net_input_name(nn_inf->net, j),
					in_params->port_name[i]) == 0) {
					break;
				}
			}
			if (j >= nn_inf->in_num) {
				EA_LOG_ERROR("option --isrc is set with wrong input name of network.\n");
				rval = EA_FAIL;
				break;
			}
		}
	} while (0);

	return rval;
}

int check_live_inference_port_info(nn_inference_t *nn_inf, int nn_in_cf)
{
	int rval = EA_SUCCESS;

	do {
		if (nn_inf->in_num > 2) {
			rval = EA_FAIL;
			EA_LOG_ERROR("only support one input or yuv input");
			break;
		} else if (nn_inf->in_num == 2) {
			if (nn_in_cf != YUV_NV12) {
				rval = EA_FAIL;
				EA_LOG_ERROR("only support yuv input for network with two inputs.");
				break;
			}
		} else {
			if (nn_in_cf == YUV_NV12) {
				rval = EA_FAIL;
				EA_LOG_ERROR("Network only have one input node, yuv input doesn't support.\n");
				break;
			}
		}
	} while (0);

	return rval;
}

int get_inference_output(vp_output_t **vp_output, nn_inference_t *nn_inf)
{
	int rval = EA_SUCCESS;
	int i;

	do {
		RVAL_ASSERT(vp_output != NULL);
		*vp_output = (vp_output_t *)malloc(sizeof(vp_output_t));
		RVAL_ASSERT(*vp_output != NULL);
		memset(*vp_output, 0, sizeof(vp_output_t));
		(*vp_output)->out_num = nn_inf->out_num;
		(*vp_output)->out = (out_info_t *)malloc((*vp_output)->out_num * sizeof(out_info_t));
		for (i = 0; i < nn_inf->out_num; i++) {
			(*vp_output)->out[i].tensor_name = ea_net_output_name(nn_inf->net, i);
			(*vp_output)->out[i].out = ea_net_output_by_index(nn_inf->net, i);
		}
	} while (0);

	return rval;
}

ea_tensor_t *yuv_tensor_new(ea_net_t *net, int y_id)
{
	int rval = EA_SUCCESS;
	ea_tensor_t *ret = NULL;
	do {
		RVAL_ASSERT(net != NULL);
		ret =
			ea_tensor_new_from_iav_anon_mem(ea_tensor_shape(ea_net_input_by_index(net, y_id)));
		RVAL_ASSERT(ret != NULL)
	} while (0);

	if (rval < 0) {
		if (ret != NULL) {
			ea_tensor_free(ret);
			ret = NULL;
		}
	}

	return ret;
}

void yuv_tensor_free(ea_tensor_t *tensor)
{
	ea_tensor_free(tensor);
}

int get_y_uv_id_for_yuv_input(ea_net_t *net, int *y_id, int *uv_id)
{
	int rval = EA_SUCCESS;
	int y_size, uv_size;
	ea_tensor_t *y_tensor = NULL;
	ea_tensor_t *uv_tensor = NULL;

	do {
		RVAL_ASSERT(net != NULL);
		y_tensor = ea_net_input_by_index(net, 0);
		uv_tensor = ea_net_input_by_index(net, 1);
		y_size = ea_tensor_size(y_tensor);
		uv_size = ea_tensor_size(uv_tensor);
		RVAL_ASSERT((y_size == 2 * uv_size) || (2 * y_size == uv_size));
		*y_id = y_size > uv_size ? 0 : 1;
		*uv_id = y_size > uv_size ? 1: 0;
	} while (0);

	return rval;
}

int get_file_prep_type(ea_tensor_t *src, const size_t *dst_shape,
	nn_prep_params_t *preproc_params, int index, nn_prep_type_t *prep_type)
{
	int crop_flag = 0;
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(src != NULL);
		RVAL_OK(check_crop(ea_tensor_shape(src), &(preproc_params->roi[index]), &crop_flag));

		preproc_params->in_color_format[index] = BGR_PLANAR;
		RVAL_ASSERT(dst_shape != NULL);
		if (crop_flag) {
			if (preproc_params->out_color_format[index] == RGB_PLANAR && dst_shape[1] == 3) {
				*prep_type = NN_PREP_CROP_RGB;
			} else if (preproc_params->out_color_format[index] == GRAYSCALE || dst_shape[1] == 1) {
				*prep_type = NN_PREP_CROP_GRAY;
				preproc_params->out_color_format[index] = GRAYSCALE;
			} else {
				*prep_type = NN_PREP_CROP_BGR;
			}
		} else {
			if (preproc_params->out_color_format[index] == RGB_PLANAR && dst_shape[1] == 3) {
				*prep_type = NN_PREP_BGR2RGB;
			} else if (preproc_params->out_color_format[index] == GRAYSCALE || dst_shape[1] == 1) {
				*prep_type = NN_PREP_BGR2GRAY;
				preproc_params->out_color_format[index] = GRAYSCALE;
			} else {
				*prep_type = NN_PREP_BGR2BGR;
			}
		}
	} while (0);

	return rval;
}

int convert_yuv2bgr_data(int in_type_map,
	ea_img_resource_data_t *img, ea_tensor_t **bgr, int pyramid_id,
	ea_device_t dev_id)
{
	int rval = EA_SUCCESS;
	size_t shape[EA_DIM] = {0};
	int img_src_id = 0;

	do {
		if ((in_type_map & NN_IN_SRC_PYRAMID_BUF) == NN_IN_SRC_PYRAMID_BUF) {
			img_src_id = pyramid_id;
		}

		if (*bgr == NULL) {
			shape[EA_N] = ea_tensor_shape(img->tensor_group[img_src_id])[EA_N];
			shape[EA_C] = 3;
			shape[EA_H] = ea_tensor_shape(img->tensor_group[img_src_id])[EA_H];
			shape[EA_W] = ea_tensor_shape(img->tensor_group[img_src_id])[EA_W];
			if (ea_tensor_related(img->tensor_group[img_src_id]) == NULL) {
				shape[EA_H] = shape[EA_H] * 2 / 3;
			}
			*bgr = ea_tensor_new(EA_U8, shape, 0);
			RVAL_ASSERT(*bgr != NULL);
		}
		RVAL_OK(ea_cvt_color_resize(img->tensor_group[img_src_id],
			*bgr, EA_COLOR_YUV2BGR_NV12, dev_id));
	} while (0);

	return rval;
}

int get_index_by_name(nn_prep_params_t *params, const char *port_name)
{
	int rval = -1;
	int i;

	for (i = 0; i < params->multi_in_num; i++) {
		if (strcmp(params->port_name[i], port_name) == 0) {
			rval = i;
		}
	}

	return rval;
}

int get_live_prep_type(ea_tensor_t *src, const size_t *dst_shape,
	nn_prep_params_t *preproc_params, int index, nn_prep_type_t *prep_type)
{
	int crop_flag = 0;
	int rval = EA_SUCCESS;

	do {
		RVAL_ASSERT(src != NULL);
		RVAL_OK(check_crop(ea_tensor_shape(src), &(preproc_params->roi[index]), &crop_flag));

		preproc_params->in_color_format[index] = YUV_NV12;

		if (preproc_params->out_color_format[index] == YUV_NV12) {
			*prep_type = NN_PREP_YUV2YUV_NV12;
		} else if (preproc_params->out_color_format[index] == GRAYSCALE ||
			(dst_shape != NULL && dst_shape[1] == 1)) {
			*prep_type = NN_PREP_YUV2GRAY_NV12;
			preproc_params->out_color_format[index] = GRAYSCALE;
		} else if (preproc_params->out_color_format[index] == RGB_PLANAR) {
			if (crop_flag) {
				*prep_type = NN_PREP_CROP_RGB;
			} else {
				*prep_type = NN_PREP_YUV2RGB_NV12;
			}
		} else {
			if (crop_flag) {
				*prep_type = NN_PREP_CROP_BGR;
			} else {
				*prep_type = NN_PREP_YUV2BGR_NV12;
			}
		}
	} while (0);

	return rval;
}

static void sort(nn_task_name_t* array, int size)
{
	int j, i;
	char tmp[MAX_STR_LEN - 1];
	for (j = 0; j < (size - 1); j++) {
		for(i = 0; i < (size - j - 1); i++) {
			if(strncmp(array[i].label, array[i+1].label, strlen(array[i].label)) > 0) {
				strncpy(tmp, array[i].label, MAX_STR_LEN - 1);
				tmp[MAX_STR_LEN - 2] = '\0';
				strncpy(array[i].label, array[i+1].label, MAX_STR_LEN);
				array[i].label[MAX_STR_LEN - 1] = '\0';
				strncpy(array[i+1].label, tmp, MAX_STR_LEN - 1);
				array[i+1].label[MAX_STR_LEN - 1] = '\0';
			}
		}
	}
}

void support_list()
{
	int nn_arm_task_num;
	nn_task_name_t *nn_task = NULL;
	int j;
	nn_arm_task_num = nn_arm_task_get_support_list(&nn_task);
	if (nn_arm_task_num > 1) {
		for (j = 0; j < nn_arm_task_num; j++) {
			if (strcmp(nn_task[j].label, TO_FILE_POSTPROCESS_NAME) == 0) {
				break;
			}
		}
		if (j != 0) {
			strncpy(nn_task[j].label, nn_task[0].label, MAX_STR_LEN);
			nn_task[j].label[MAX_STR_LEN - 1] = '\0';
			strncpy(nn_task[0].label, TO_FILE_POSTPROCESS_NAME, MAX_STR_LEN);
			nn_task[0].label[MAX_STR_LEN - 1] = '\0';
		}
	}
	if (nn_arm_task_num > 1) {
		sort(&nn_task[1], nn_arm_task_num - 1);
	}
	printf("support %d arm postprocess tasks:\n", nn_arm_task_num);
	for (j = 0; j < nn_arm_task_num; j++) {
		printf("\t%s\n", nn_task[j].label);
	}
	printf("\n");
	free(nn_task);
	nn_task = NULL;

	print_supported_chips();
}

static void fill_print_buf(char *buf, struct option *opt, int n)
{
	char *tmp = buf;
	char str[ITEM_LEN] = {0};
	int i;

	for (i = 0; i < n; i++) {
		if (isalpha(opt[i].val)) {
			snprintf(str, 5, " -%c ", opt[i].val);
			memcpy(tmp, str, strlen(str));
		}
		snprintf(str, strlen(opt[i].name) + 3, "--%s", opt[i].name);
		memcpy(tmp + 4, str, strlen(str));
		tmp = tmp + (ITEM_LEN + SEPARATOR_LEN) * PRINT_COLUMN;
	}
}

static void print_equal_symbol()
{
	int i;
	for (i = 0; i < (ITEM_LEN + SEPARATOR_LEN) * PRINT_COLUMN; i++) {
		printf("=");
	}
	printf("\n");
}

static void print_vertical_symbol(char *buf)
{
	char *tmp = buf;
	int i;

	for (i = 0; i < PRINT_ROW; i++) {
		*tmp = '|';
		tmp = tmp + (ITEM_LEN + SEPARATOR_LEN) * PRINT_COLUMN;
	}
}

void generate_table(const char *app_name, pipeline_info_t *info, char *buf, char *mode, int num)
{
	int i = 0;
	char format_str[MAX_STR_LEN] = {0};
	char *tmp;
	int skip = 0;
	if (buf == NULL) {
		printf("generate pipeline info error\n");
	} else {
		memset(buf, ' ', PRINT_ROW * ((ITEM_LEN + SEPARATOR_LEN) * PRINT_COLUMN));
		printf("\n%s %s pipeline:\n", app_name, mode);
		snprintf(format_str, MAX_STR_LEN, "%%-%ds   %%-%ds==>%%-%ds==>%%-%ds==>%%-%ds==>%%-%ds\n",
			ITEM_LEN, ITEM_LEN, ITEM_LEN, ITEM_LEN, ITEM_LEN, ITEM_LEN);
		print_equal_symbol();
		printf(format_str, "Mode", "Input", "Preprocess", "Inference", "Postprocess", "Show_Results");
		print_equal_symbol();
		tmp = buf + 1;
		memcpy(tmp, mode, strlen(mode));
		for (i = 0; i < num; i++) {
			if (skip == 1) {
				tmp = buf + (ITEM_LEN + SEPARATOR_LEN) * (i + 2);
			} else {
				tmp = buf + (ITEM_LEN + SEPARATOR_LEN) * (i + 1);
			}
			fill_print_buf(tmp, info[i].option, info[i].num);
			if (skip == 0 && strcmp(mode, "file") == 0) {
				skip = 1;
			}
		}
		skip = 0;
		for (i = 1; i < PRINT_COLUMN; i++) {
			if (skip == 1 && ((i + 1) < PRINT_COLUMN)) {
				print_vertical_symbol(buf + (i + 1) * (ITEM_LEN + SEPARATOR_LEN));
			} else {
				if (skip == 0 && strcmp(mode, "file") == 0) {
					skip = 1;
				}
				print_vertical_symbol(buf + i * (ITEM_LEN + SEPARATOR_LEN));
			}
		}
		for (i = 0; i < PRINT_ROW; i++) {
			*(buf + (i + 1) * ((ITEM_LEN + SEPARATOR_LEN) * PRINT_COLUMN - 1)) = '\0';
			printf("%s\n", buf + i * (ITEM_LEN + SEPARATOR_LEN) * PRINT_COLUMN);
		}
		print_equal_symbol();
	}
}

void print_supported_chips()
{
	int i = 0;
	int len = sizeof(support_chip_arch) / sizeof(const char *);
	printf("support chip architecture: ");
	for (i = 0; i < len - 1; i++) {
		printf("%s, ", support_chip_arch[i]);
	}
	printf("%s.\n", support_chip_arch[i]);
}

const char *get_chip_name(unsigned int arch)
{
	int rval = EA_SUCCESS;
	const char *p_chip_name = NULL;

	do {
		RVAL_ASSERT(arch < sizeof(support_chip_arch) / sizeof(const char *));
		p_chip_name = support_chip_arch[arch];
	} while (0);

	if (rval < 0) {
		p_chip_name = NULL;
	}

	return p_chip_name;
}

int get_chip_id()
{
	int rval = EA_SUCCESS;
	int features;
	ea_env_arch_t arch = EA_ENV_ARCH_INVALID;

	do {
		features = EA_ENV_ENABLE_CAVALRY;
		RVAL_OK(ea_env_open(features));
		arch = ea_env_arch();
	} while (0);

	if (rval >= 0) {
		ea_env_close();
	}

	return arch;
}
