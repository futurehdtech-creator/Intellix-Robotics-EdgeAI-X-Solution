/*******************************************************************************
 * test_ea_orb_extractor.cpp
 *
 * History:
 *  2023/11/08  - [Du You] created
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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <wchar.h>
#include <string>
#include <numeric>

#include <signal.h>
#include <unistd.h>
#include <getopt.h>

#include <opencv2/opencv.hpp>

#include <core/eazyai_core.h>
#include <accl/eazyai_accl.h>
#include <utils/eazyai_utils.h>

#define MAX_PATH_STRLEN			256
#define IMAGE_FILE_EXTENSION	"png"
#define MATCH_TO				"_MATCH_TO_"

#ifndef DUNUSED
#define DUNUSED(x) (void)x
#endif

typedef struct app_params_s {
	int mode;
	int canvas_id;
	int stream_id;
	char input_dir[MAX_PATH_STRLEN + 1];
	char output_dir[MAX_PATH_STRLEN + 1];
	const char *fast_path;			// path that can find the file directly
	const char *angle_path;			// path that can find the file directly
	const char *blur_path;			// path that can find the file directly
	const char *brief_path;			// path that can find the file directly
	int log_level;
	int fast_patch_size;
	int orb_patch_size;
	int orb_patch_radius;
	int fast_threshold;
	int min_area;
	int distance_threshold;
	int match_win_size;
	int cpu_bitmap;
	int second_cpu_bitmap;
} app_params_t;

enum {
	LIVE_MODE = 0,
	FILE_SEQUENCE_MATCHING_MODE = 1,
	FILE_CPU_BITMAP_COMPARE_MODE = 2,
};

typedef struct app_ctx_s {
	int sig_flag;
	app_params_t params;

	ea_img_resource_t *img_resource;
	ea_osd_t *osd;

	ea_orb_extractor_t *orb_extractor;
	ea_orb_extractor_t *second_orb_extractor;
} app_ctx_t;

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);
static app_ctx_t app_ctx;

#define	NO_ARG	0
#define	HAS_ARG	1

enum {
	OPTION_FAST_PATH,
	OPTION_ANGLE_PATH,
	OPTION_BLUR_PATH,
	OPTION_BRIEF_PATH,
	OPTION_FAST_PATCH_SIZE,
	OPTION_ORB_PATCH_SIZE,
	OPTION_ORB_PATCH_RADIUS,
	OPTION_FAST_THRESHOLD,
	OPTION_MIN_AREA,
	OPTION_DISTANCE_THRESHOLD,
	OPTION_MATCH_WIN_SIZE,
	OPTION_CPU_BITMAP,
	OPTION_SECOND_CPU_BITMAP,
};

static struct option long_options[] = {
	{"mode", HAS_ARG, 0, 'm'},
	{"canvas_id", HAS_ARG, 0, 'b'},
	{"stream_id", HAS_ARG, 0, 's'},
	{"input_dir", HAS_ARG, 0, 'i'},
	{"output_dir", HAS_ARG, 0, 'o'},
	{"log_level", HAS_ARG, 0, 'l'},
	{"fast_path", HAS_ARG, 0, OPTION_FAST_PATH},
	{"angle_path", HAS_ARG, 0, OPTION_ANGLE_PATH},
	{"blur_path", HAS_ARG, 0, OPTION_BLUR_PATH},
	{"brief_path", HAS_ARG, 0, OPTION_BRIEF_PATH},
	{"fast_patch_size", HAS_ARG, 0, OPTION_FAST_PATCH_SIZE},
	{"orb_patch_size", HAS_ARG, 0, OPTION_ORB_PATCH_SIZE},
	{"orb_patch_radius", HAS_ARG, 0, OPTION_ORB_PATCH_RADIUS},
	{"fast_threshold", HAS_ARG, 0, OPTION_FAST_THRESHOLD},
	{"min_area", HAS_ARG, 0, OPTION_MIN_AREA},
	{"distance_threshold", HAS_ARG, 0, OPTION_DISTANCE_THRESHOLD},
	{"match_win_size", HAS_ARG, 0, OPTION_MATCH_WIN_SIZE},
	{"cpu_bitmap", HAS_ARG, 0, OPTION_CPU_BITMAP},
	{"second_cpu_bitmap", HAS_ARG, 0, OPTION_SECOND_CPU_BITMAP},
	{0, 0, 0, 0}
};

static const char *short_options = "m:b:s:i:o:l:";

struct hint_s {
	const char *arg;
	const char *str;
};

static const struct hint_s hint[] = {
	{"", "\t\trunning mode. 0: live mode by matching to the first frame, 1: file mode by image-sequence left-right matching, "\
		"2: file mode by different cpu_bitmap matching."},
	{"", "\t\tID of the canvas buffer in live mode. Default is 1."},
	{"", "\t\tID of the stream to draw in live mode. Default is 0."},
	{"", "\t\tpath to folder containing PNG images. The images will be fetched in name order. "\
		"The image names should not have \"MATCH_TO\" inside."},
	{"", "\t\tpath to folder saving output files."},
	{"", "\t\tlog level 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose. Default is Notice."},
	{"", "\t\tpath of fast cavalry binary file."},
	{"", "\t\tpath of angle cavalry binary file."},
	{"", "\t\tpath of blur cavalry binary file."},
	{"", "\t\tpath of brief cavalry binary file."},
	{"", "\tFAST patch size. Default is 7."},
	{"", "\tORB patch size. It's usually 31."},
	{"", "\tORB patch radius. It's usually 19 to cover the 256 ORB point pairs."},
	{"", "\tFAST threshold. Default is 20."},
	{"", "\t\tminimum area to choose a max-response corner inside. 0 (default) means doesn't use grid distribution."},
	{"", "\tHamming distance threshold. Default is 50."},
	{"", "\tThe size of matching window according to the input size of FAST cavalry binary. Default is 100."},
	{"", "\t\tbitmap to use CPU for bit0: FAST, bit1: angle, bit2: brief. In mode 2, it's compared with --second_cpu_bitmap. Default is all 0."},
	{"", "\tbitmap to use CPU in mode 2 for bit0: FAST, bit1: angle, bit2: brief. In mode 2, it's compared with --cpu_bitmap. Default is all 1."},
};

static void usage(void)
{
	printf("test_ea_orb_extractor:\n");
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

static int parse_param(int argc, char **argv, app_params_t *params)
{
	int rval = 0;
	int ch;
	int option_index = 0;
	int value;

	do {
		opterr = 0;
		while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
		switch (ch) {
			case 'm':
				params->mode = atoi(optarg);
				if (params->mode != LIVE_MODE
					&& params->mode != FILE_CPU_BITMAP_COMPARE_MODE
					&& params->mode != FILE_SEQUENCE_MATCHING_MODE) {
					printf("mode is wrong, %d\n", params->mode);
					return -1;
				}
				break;
			case 'b':
				params->canvas_id = atoi(optarg);
				if (params->canvas_id < 0) {
					printf("canvas_id is wrong, %d\n", params->canvas_id);
					return -1;
				}
				break;
			case 's':
				params->stream_id = atoi(optarg);
				if (params->stream_id < 0) {
					printf("stream_id is wrong, %d\n", params->stream_id);
					return -1;
				}
				break;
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
			case OPTION_FAST_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("fast_path is empty\n");
					rval = -1;
					break;
				}

				params->fast_path = optarg;
				break;
			case OPTION_ANGLE_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("angle_path is empty\n");
					rval = -1;
					break;
				}

				params->angle_path = optarg;
				break;
			case OPTION_BLUR_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("blur_path is empty\n");
					rval = -1;
					break;
				}

				params->blur_path = optarg;
				break;
			case OPTION_BRIEF_PATH:
				value = strlen(optarg);
				if (value == 0) {
					printf("brief_path is empty\n");
					rval = -1;
					break;
				}

				params->brief_path = optarg;
				break;
			case OPTION_FAST_PATCH_SIZE:
				params->fast_patch_size = atoi(optarg);
				if (params->fast_patch_size <= 0) {
					printf("fast_patch_size is wrong, %d\n", params->fast_patch_size);
					rval = -1;
					break;
				}
				break;
			case OPTION_ORB_PATCH_SIZE:
				params->orb_patch_size = atoi(optarg);
				if (params->orb_patch_size <= 0) {
					printf("orb_patch_size is wrong, %d\n", params->orb_patch_size);
					rval = -1;
					break;
				}
				break;
			case OPTION_ORB_PATCH_RADIUS:
				params->orb_patch_radius = atoi(optarg);
				if (params->orb_patch_radius <= 0) {
					printf("orb_patch_radius is wrong, %d\n", params->orb_patch_radius);
					rval = -1;
					break;
				}
				break;
			case OPTION_FAST_THRESHOLD:
				params->fast_threshold = atoi(optarg);
				if (params->fast_threshold <= 0) {
					printf("fast_threshold is wrong, %d\n", params->fast_threshold);
					rval = -1;
					break;
				}
				break;
			case OPTION_MIN_AREA:
				params->min_area = atoi(optarg);
				if (params->min_area < 0) {
					printf("min_area is wrong, %d\n", params->min_area);
					rval = -1;
					break;
				}
				break;
			case OPTION_DISTANCE_THRESHOLD:
				params->distance_threshold = atoi(optarg);
				if (params->distance_threshold <= 0) {
					printf("distance_threshold is wrong, %d\n", params->distance_threshold);
					rval = -1;
					break;
				}
				break;
			case OPTION_MATCH_WIN_SIZE:
				params->match_win_size = atoi(optarg);
				if (params->match_win_size <= 0) {
					printf("match_win_size is wrong, %d\n", params->match_win_size);
					rval = -1;
					break;
				}
				break;
			case OPTION_CPU_BITMAP:
				params->cpu_bitmap = atoi(optarg);
				if (params->cpu_bitmap < 0) {
					printf("cpu_bitmap is wrong, %d\n", params->cpu_bitmap);
					rval = -1;
					break;
				}
				break;
			case OPTION_SECOND_CPU_BITMAP:
				params->second_cpu_bitmap = atoi(optarg);
				if (params->second_cpu_bitmap < 0) {
					printf("second_cpu_bitmap is wrong, %d\n", params->second_cpu_bitmap);
					rval = -1;
					break;
				}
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

static int init_param(int argc, char **argv, app_params_t *params)
{
	int rval = 0;

	memset(params, 0, sizeof(app_params_t));

	params->mode = LIVE_MODE;
	params->canvas_id = 1;
	params->stream_id = 0;
	params->log_level = EA_LOG_LEVEL_NOTICE;
	params->fast_patch_size = 7;
	params->orb_patch_size = 31;
	params->orb_patch_radius = 19;
	params->fast_threshold = 20;
	params->min_area = 0;
	params->distance_threshold = 50;
	params->match_win_size = 100;
	params->cpu_bitmap = 0;
	params->second_cpu_bitmap = 7;
	params->fast_path = "";
	params->angle_path = "";
	params->blur_path = "";
	params->brief_path = "";

	do {
		if (argc < 2) {
			usage();
			exit(0);
		} else {
			rval = parse_param(argc, argv, params);
			if (rval < 0) {
				break;
			}
		}

		EA_LOG_SET_LOCAL(params->log_level);

		EA_LOG_NOTICE("parameters:\n");
		EA_LOG_NOTICE("\tmode: %d\n", params->mode);
		EA_LOG_NOTICE("\tcanvas_id: %d\n", params->canvas_id);
		EA_LOG_NOTICE("\tstream_id: %d\n", params->stream_id);
		EA_LOG_NOTICE("\tinput_dir path: %s\n", params->input_dir);
		EA_LOG_NOTICE("\toutput_dir path: %s\n", params->output_dir);
		EA_LOG_NOTICE("\tlog level: %d (0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose)\n", params->log_level);
		EA_LOG_NOTICE("\tfast path: %s\n", params->fast_path);
		EA_LOG_NOTICE("\tangle path: %s\n", params->angle_path);
		EA_LOG_NOTICE("\tblur path: %s\n", params->blur_path);
		EA_LOG_NOTICE("\tbrief path: %s\n", params->brief_path);
		EA_LOG_NOTICE("\tfast patch size: %d\n", params->fast_patch_size);
		EA_LOG_NOTICE("\torb patch size: %d\n", params->orb_patch_size);
		EA_LOG_NOTICE("\torb patch radius: %d\n", params->orb_patch_radius);
		EA_LOG_NOTICE("\tfast threshold: %d\n", params->fast_threshold);
		EA_LOG_NOTICE("\tmin area: %d\n", params->min_area);
		EA_LOG_NOTICE("\tdistance threshold: %d\n", params->distance_threshold);
		EA_LOG_NOTICE("\tmatch win size: %d\n", params->match_win_size);
		EA_LOG_NOTICE("\tcpu bitmap: %d\n", params->cpu_bitmap);
		EA_LOG_NOTICE("\tsecond cpu bitmap: %d\n", params->second_cpu_bitmap);

		if (params->mode != LIVE_MODE) {
			EA_R_ASSERT(strlen(params->input_dir) > 0);
			EA_R_ASSERT(strlen(params->output_dir) > 0);
		}
		EA_R_ASSERT(strlen(params->fast_path) > 0);
		EA_R_ASSERT(strlen(params->angle_path) > 0);
		EA_R_ASSERT(strlen(params->brief_path) > 0);
	} while (0);

	return rval;
}

static std::string base_name(std::string const &path, std::string const &delims = "/\\")
{
	return path.substr(path.find_last_of(delims) + 1);
}

static std::string remove_extension(std::string const &filename)
{
	std::string::size_type const p(filename.find_last_of('.'));
	return p > 0 && p != std::string::npos ? filename.substr(0, p) : filename;
}

static int save_extractor_result_to_text_file(ea_orb_extractor_t *orb_extractor, int cpu_bitmap,
	const char *output_dir, const char *input_file_path)
{
	int rval = 0;
	const ea_corner_arrays_t *pyramid_corners = NULL;
	std::vector<std::pair<cv::KeyPoint, cv::Mat>> key_points;
	uint8_t level;
	size_t i;
	int k;
	FILE *file = NULL;
	std::string file_path;

	do {
		pyramid_corners = ea_orb_extractor_pyramid_corners(orb_extractor);

		for (level = 0; level < pyramid_corners->size; level++) {
			file_path = remove_extension(base_name(std::string(input_file_path)));
			file_path = std::string(output_dir) +
				file_path + "_level_" + std::to_string(level) + "_extractor_" +
				"fast_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
				"angle_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
				"brief_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp") +
				".txt";
			file = fopen(file_path.c_str(), "w");
			EA_R_ASSERT(file != NULL);

			file = fopen(file_path.c_str(), "w");
			EA_R_ASSERT(file != NULL);

			key_points.clear();

			for (i = 0; i < pyramid_corners->arrays[level].size; i++) {
				key_points.push_back(
					std::pair<cv::KeyPoint, cv::Mat>(cv::KeyPoint(pyramid_corners->arrays[level].data[i].pt.x,
						pyramid_corners->arrays[level].data[i].pt.y,
						pyramid_corners->arrays[level].data[i].size,
						pyramid_corners->arrays[level].data[i].angle,
						pyramid_corners->arrays[level].data[i].response,
						pyramid_corners->arrays[level].data[i].octave),
						cv::Mat(1, sizeof(pyramid_corners->arrays[level].data[i].descriptor),
							CV_8UC1, pyramid_corners->arrays[level].data[i].descriptor)));
			}

			fprintf(file, "level %d, point_num %lu\n", level, key_points.size());

			if (key_points.size() > 0) {
				std::sort(key_points.begin(), key_points.end(),
					[](auto &a, auto &b){
						return a.first.octave < b.first.octave;
					});

				auto it_start = key_points.begin();
				int cur_octave = key_points[0].first.octave;
				auto it = key_points.begin();
				while (1) {
					it++;
					if (it == key_points.end()) {
						if (it_start < it) {
							std::sort(it_start, it,
								[](auto &a, auto &b){
									return a.first.pt.y < b.first.pt.y;
								});
						}

						break;
					}

					if ((*it).first.octave != cur_octave) {
						std::sort(it_start, it,
								[](auto &a, auto &b){
									return a.first.pt.y < b.first.pt.y;
								});
						it_start = it;
						cur_octave = (*it).first.octave;
					}
				}

				fprintf(file, "octave\tx\ty\tangle\t\tresponse\tsize\n");
				for (i = 0; i < key_points.size(); i++) {
					fprintf(file, "%d\t\t%d\t%d\t%f\t%f\t%f\n",
						key_points[i].first.octave,
						(int)key_points[i].first.pt.x,
						(int)key_points[i].first.pt.y,
						key_points[i].first.angle,
						key_points[i].first.response,
						key_points[i].first.size);

					fprintf(file, "\t\tdescriptor ");
					for (k = 0; k < key_points[i].second.cols; k++) {
						fprintf(file, "%02X", key_points[i].second.at<uint8_t>(k));
					}

					fprintf(file, "\n");
				}
			}

			fclose(file);
			file = NULL;
		}
	} while (0);

	if (rval < 0) {
		if (file) {
			fclose(file);
		}
	}

	return rval;
}

static int save_key_points_and_descriptors_to_binary_file(ea_orb_extractor_t *orb_extractor, int cpu_bitmap,
	const char *output_dir, const char *image_path,
	const std::vector<cv::KeyPoint> &key_points, const std::vector<cv::Mat> &descriptors)
{
	int rval = 0;
	FILE *key_points_file = NULL;
	std::string key_points_file_path;
	FILE *descriptors_file = NULL;
	std::string descriptors_file_path;
	float value;

	DUNUSED(orb_extractor);

	do {
		key_points_file_path = remove_extension(base_name(std::string(image_path)));
		key_points_file_path = std::string(output_dir) +
			key_points_file_path + "_key_points_" +
			"fast_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
			"angle_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
			"brief_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp") +
			".bin";
		key_points_file = fopen(key_points_file_path.c_str(), "wb");
		EA_R_ASSERT(key_points_file != NULL);

		descriptors_file_path = remove_extension(base_name(std::string(image_path)));
		descriptors_file_path = std::string(output_dir) +
			descriptors_file_path + "_descriptors_" +
			"fast_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
			"angle_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
			"brief_" + (cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp") +
			".bin";
		descriptors_file = fopen(descriptors_file_path.c_str(), "wb");
		EA_R_ASSERT(descriptors_file != NULL);

		for (auto &kp : key_points) {
			value = kp.pt.x;
			fwrite(&value, sizeof(float), 1, key_points_file);
			value = kp.pt.y;
			fwrite(&value, sizeof(float), 1, key_points_file);
			value = kp.size;
			fwrite(&value, sizeof(float), 1, key_points_file);
			value = kp.angle;
			fwrite(&value, sizeof(float), 1, key_points_file);
			value = kp.response;
			fwrite(&value, sizeof(float), 1, key_points_file);
			value = kp.octave;
			fwrite(&value, sizeof(float), 1, key_points_file);
		}

		for (auto &desc : descriptors) {
			fwrite(desc.data, sizeof(uint8_t), desc.cols, descriptors_file);
		}

		fclose(key_points_file);
		key_points_file = NULL;
		fclose(descriptors_file);
		descriptors_file = NULL;
	} while (0);

	if (rval < 0) {
		if (key_points_file) {
			fclose(key_points_file);
		}

		if (descriptors_file) {
			fclose(descriptors_file);
		}
	}

	return rval;
}

static std::vector<size_t> get_key_point_in_area(const std::vector<cv::KeyPoint> &key_points,
	float x, float y, int win_size, uint8_t min_level, uint8_t max_level)
{
	std::vector<size_t> indices;

	for (size_t i = 0; i < key_points.size(); i++) {
		if (key_points[i].octave < min_level || key_points[i].octave > max_level
			|| abs(key_points[i].pt.x - x) > win_size / 2
			|| abs(key_points[i].pt.y - y) > win_size / 2) {
			continue;
		}

		indices.push_back(i);
	}

	return indices;
}

static void search_left_right_matches(app_ctx_t *app_ctx, const std::vector<cv::KeyPoint> &key_points_left,
	const std::vector<cv::Mat> &descriptors_left,
	const std::vector<cv::KeyPoint> &key_points_right,
	const std::vector<cv::Mat> &descriptors_right,
	const float ratio,
	std::vector<cv::DMatch> &matches_left_to_right)
{
	app_params_t *params = &app_ctx->params;
	int matched_num = 0;
	std::vector<int> matches_l_r(key_points_left.size(), -1);
	std::vector<int> matched_distance_r(key_points_right.size(), INT_MAX);
	std::vector<int> matches_r_l(key_points_right.size(), -1);

	for(size_t il = 0, i_end_left = key_points_left.size(); il < i_end_left; il++) {
		std::vector<size_t> indices_right =
			get_key_point_in_area(key_points_right,
				key_points_left[il].pt.x, key_points_left[il].pt.y, params->match_win_size,
				0, ea_orb_extractor_pyramid_corners(app_ctx->orb_extractor)->size);

		if(indices_right.empty()) {
			continue;
		}

		cv::Mat desc_left = descriptors_left[il];

		int best_dist = INT_MAX;
		int best_dist2 = INT_MAX;
		int best_right = -1;

		for(auto it = indices_right.begin(); it != indices_right.end(); it++)
		{
			size_t ir = *it;

			cv::Mat desc_right = descriptors_right[ir];

			int dist = cv::norm(desc_left, desc_right, cv::NORM_HAMMING);

			if (dist >= matched_distance_r[ir]) {
				continue;
			}

			if(dist < best_dist) {
				best_dist2 = best_dist;
				best_dist = dist;
				best_right = ir;
			} else if(dist < best_dist2) {
				best_dist2 = dist;
			}
		}

		if(best_dist <= params->distance_threshold)
		{
			if(best_dist <= (float)best_dist2 * ratio) {
				if (matches_r_l[best_right] >= 0) {
					matches_l_r[matches_r_l[best_right]] = -1;
					matched_num--;
				}

				matches_l_r[il] = best_right;
				matches_r_l[best_right] = il;
				matched_distance_r[best_right] = best_dist;
				matched_num++;
			}
		}
	}

	matches_left_to_right.clear();
	for (size_t il = 0; il < matches_l_r.size(); il++) {
		if (matches_l_r[il] >= 0) {
			cv::DMatch match;
			match.queryIdx = il;
			match.trainIdx = matches_l_r[il];
			match.distance = matched_distance_r[matches_l_r[il]];
			matches_left_to_right.push_back(match);
		}
	}
}

static int draw_sequence_left_right_matches(app_ctx_t *app_ctx,
	const char *image_path_left,
	const std::vector<cv::KeyPoint> &key_points_left, const std::vector<cv::Mat> &descriptors_left,
	const char *image_path_right,
	const std::vector<cv::KeyPoint> &key_points_right, const std::vector<cv::Mat> &descriptors_right)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	cv::Mat query_descriptors, train_descriptors;
	std::vector<cv::DMatch> matches;
	cv::Mat left_image, right_image, out_image;
	FILE *matches_text_file = NULL;
	FILE *matches_bin_file = NULL;
	std::string matches_text_file_path;
	std::string matches_bin_file_path;
	std::string image_file_path;
	float value;
	std::string bitmap_str;

	do {
		matches_text_file_path = remove_extension(base_name(std::string(image_path_left))) +
			std::string(MATCH_TO) + remove_extension(base_name(std::string(image_path_right)));
		matches_text_file_path = std::string(params->output_dir) +
			matches_text_file_path + "_matches_" +
			"fast_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
			"angle_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
			"brief_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp") +
			".txt";
		matches_text_file = fopen(matches_text_file_path.c_str(), "w");
		EA_R_ASSERT(matches_text_file != NULL);

		matches_bin_file_path = remove_extension(base_name(std::string(image_path_left))) +
			std::string(MATCH_TO) + remove_extension(base_name(std::string(image_path_right)));
		matches_bin_file_path = std::string(params->output_dir) +
			matches_bin_file_path + "_matches_" +
			"fast_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
			"angle_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
			"brief_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp") +
			".bin";
		matches_bin_file = fopen(matches_bin_file_path.c_str(), "wb");
		EA_R_ASSERT(matches_bin_file != NULL);

		image_file_path = remove_extension(base_name(std::string(image_path_left))) +
			std::string(MATCH_TO) + remove_extension(base_name(std::string(image_path_right)));
		image_file_path = std::string(params->output_dir) +
			image_file_path + "_matches_" +
			"fast_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
			"angle_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
			"brief_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp") +
			".png";

		cv::vconcat(descriptors_left, query_descriptors);
		cv::vconcat(descriptors_right, train_descriptors);

		search_left_right_matches(app_ctx, key_points_left,
			descriptors_left,
			key_points_right,
			descriptors_right, 0.6,
			matches);

		std::sort(matches.begin(), matches.end(),
			[](auto &a, auto &b){
				return a.distance < b.distance;
			});

		EA_LOG_NOTICE("LEFT: %lu, RIGHT: %lu, LEFT->RIGHT matched: %lu\n",
			key_points_left.size(), key_points_right.size(), matches.size());

		fprintf(matches_text_file, "LEFT: %lu, RIGHT: %lu, LEFT->RIGHT matched: %lu\n",
			key_points_left.size(), key_points_right.size(), matches.size());

		if (matches.size() == 0) {
			EA_LOG_NOTICE("no matches\n");
			break;
		}

		EA_LOG_NOTICE("distance min: %f, max: %f, avg: %f\n",
			std::min_element(matches.begin(), matches.end(),
				[](auto &a, auto &b){
					return a.distance < b.distance;
				})->distance,
			std::max_element(matches.begin(), matches.end(),
				[](auto &a, auto &b){
					return a.distance < b.distance;
				})->distance,
			std::accumulate(matches.begin(), matches.end(), 0.0,
				[&](auto &a, auto &b){
					return a + b.distance / matches.size();
				}));

		fprintf(matches_text_file, "distance min: %f, max: %f, avg: %f\n",
			std::min_element(matches.begin(), matches.end(),
				[](auto &a, auto &b){
					return a.distance < b.distance;
				})->distance,
			std::max_element(matches.begin(), matches.end(),
				[](auto &a, auto &b){
					return a.distance < b.distance;
				})->distance,
			std::accumulate(matches.begin(), matches.end(), 0.0,
				[&](auto &a, auto &b){
					return a + b.distance / matches.size();
				}));

		for (auto it = matches.begin(); it != matches.end(); it++) {
			fprintf(matches_text_file, "LEFT queryIdx:%d octave:%d xy:%d\t%d, "
				"RIGHT trainIdx:%d octave:%d xy:%d\t%d, distance %f\n",
				it->queryIdx,
				key_points_left[it->queryIdx].octave,
				cvRound(key_points_left[it->queryIdx].pt.x),
				cvRound(key_points_left[it->queryIdx].pt.y),
				it->trainIdx,
				key_points_right[it->trainIdx].octave,
				cvRound(key_points_right[it->trainIdx].pt.x),
				cvRound(key_points_right[it->trainIdx].pt.y),
				it->distance);

			for (int i = 0; i < descriptors_left[it->queryIdx].cols; i++) {
				fprintf(matches_text_file, "%02X", descriptors_left[it->queryIdx].at<uint8_t>(i));
			}

			fprintf(matches_text_file, "\n");

			for (int i = 0; i < descriptors_right[it->trainIdx].cols; i++) {
				fprintf(matches_text_file, "%02X", descriptors_right[it->trainIdx].at<uint8_t>(i));
			}

			fprintf(matches_text_file, "\n");

			value = it->queryIdx;
			fwrite(&value, sizeof(float), 1, matches_bin_file);
			value = it->trainIdx;
			fwrite(&value, sizeof(float), 1, matches_bin_file);
			value = it->distance;
			fwrite(&value, sizeof(float), 1, matches_bin_file);
		}

		left_image = cv::imread(image_path_left, cv::IMREAD_COLOR);
		right_image = cv::imread(image_path_right, cv::IMREAD_COLOR);
		cv::drawMatches(left_image, key_points_left, right_image, key_points_right, matches, out_image);

		bitmap_str = std::string() +
			"fast_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
			"angle_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
			"brief_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp");
		cv::putText(out_image(cv::Rect(0, 0, left_image.cols, left_image.rows)), bitmap_str.c_str(),
			cv::Point(5, 20),
			cv::FONT_HERSHEY_COMPLEX, 0.75,
			cv::Scalar(0, 0, 255),
			1);
		cv::line(out_image, cv::Point(left_image.cols, 0), cv::Point(left_image.cols, left_image.rows),
			cv::Scalar(0, 0, 0), 1);
		cv::imwrite(image_file_path, out_image);

		fclose(matches_text_file);
		matches_text_file = NULL;
		fclose(matches_bin_file);
		matches_bin_file = NULL;
	} while (0);

	if (rval < 0) {
		if (matches_text_file) {
			fclose(matches_text_file);
		}

		if (matches_bin_file) {
			fclose(matches_bin_file);
		}
	}

	return rval;
}

static int draw_live_left_right_matches(app_ctx_t *app_ctx,
	const std::vector<cv::KeyPoint> &key_points_left, const std::vector<cv::Mat> &descriptors_left,
	const std::vector<cv::KeyPoint> &key_points_right, const std::vector<cv::Mat> &descriptors_right)
{
	int rval = 0;
	cv::Mat query_descriptors, train_descriptors;
	std::vector<std::vector<cv::DMatch>> radius_matches;
	std::vector<cv::DMatch> raw_matches;
	std::vector<cv::DMatch> matches;
	cv::Mat draw_image;
	const size_t *shape = NULL;
	float x_scale, y_scale;
	const ea_osd_area_buffer_t *area_buffer = NULL;

	do {
		area_buffer = ea_osd_area_current_buffer(app_ctx->osd, 0, NULL);
		EA_R_ASSERT(area_buffer != NULL);
		shape = ea_tensor_shape(ea_orb_extractor_input_tensor(app_ctx->orb_extractor));
		x_scale = (float)(area_buffer->width) / (float)(shape[EA_W]);
		y_scale = (float)(area_buffer->height) / (float)(shape[EA_H]);

		draw_image = cv::Mat(area_buffer->height, area_buffer->width, CV_8UC1, area_buffer->buf, area_buffer->pitch);

		for (auto &kp : key_points_right) {
			cv::circle(draw_image,
				cv::Point(cvRound(kp.pt.x * x_scale), cvRound(kp.pt.y * y_scale)),
				3, cv::Scalar(EA_OSD_16_COLORS_GREEN * 16 + 15), 2);
		}

		for (auto &kp : key_points_left) {
			cv::circle(draw_image,
				cv::Point(cvRound(kp.pt.x * x_scale), cvRound(kp.pt.y * y_scale)),
				3, cv::Scalar(EA_OSD_16_COLORS_WHITE * 16 + 15), 1);
		}

		cv::vconcat(descriptors_left, query_descriptors);
		cv::vconcat(descriptors_right, train_descriptors);

		search_left_right_matches(app_ctx, key_points_left,
			descriptors_left,
			key_points_right,
			descriptors_right, 0.6,
			matches);

		std::sort(matches.begin(), matches.end(),
			[](auto &a, auto &b){
				return a.distance < b.distance;
			});

		EA_LOG_NOTICE("LEFT: %lu, RIGHT: %lu, LEFT->RIGHT matched: %lu\n",
			key_points_left.size(), key_points_right.size(), matches.size());

		if (matches.size() > 0) {
			EA_LOG_NOTICE("distance min: %f, max: %f, avg: %f\n",
				std::min_element(matches.begin(), matches.end(),
					[](auto &a, auto &b){
						return a.distance < b.distance;
					})->distance,
				std::max_element(matches.begin(), matches.end(),
					[](auto &a, auto &b){
						return a.distance < b.distance;
					})->distance,
				std::accumulate(matches.begin(), matches.end(), 0.0,
					[&](auto &a, auto &b){
						return a + b.distance / matches.size();
					}));

			for (auto it = matches.begin(); it != matches.end(); it++) {
				cv::line(draw_image,
					cv::Point(cvRound(key_points_left[it->queryIdx].pt.x * x_scale),
						cvRound(key_points_left[it->queryIdx].pt.y * y_scale)),
					cv::Point(cvRound(key_points_right[it->trainIdx].pt.x * x_scale),
						cvRound(key_points_right[it->trainIdx].pt.y * y_scale)),
					cv::Scalar(EA_OSD_16_COLORS_YELLOW * 16 + 15), 1);
				cv::circle(draw_image,
					cv::Point(cvRound(key_points_right[it->trainIdx].pt.x * x_scale),
						cvRound(key_points_right[it->trainIdx].pt.y * y_scale)),
					3, cv::Scalar(EA_OSD_16_COLORS_RED * 16 + 15), 2);
			}
		} else {
			EA_LOG_NOTICE("no matches\n");
		}

		EA_R_OK(ea_osd_refresh(app_ctx->osd, NULL));
	} while (0);

	return rval;
}


static int draw_compare_matches(app_ctx_t *app_ctx, ea_tensor_t *input_bgr_tensor, const char *input_file_path)
{
	int rval = 0;
	const app_params_t *params = &app_ctx->params;
	const ea_corner_arrays_t *pyramid_corners_first = NULL;
	const ea_corner_arrays_t *pyramid_corners_second = NULL;
	std::vector<cv::KeyPoint> key_points_first, key_points_second;
	std::vector<cv::Mat> descriptors_first, descriptors_second;
	cv::Mat query_descriptors, train_descriptors;
	std::vector<cv::DMatch> matches;
	uint8_t level;
	size_t i;
	const size_t *shape;
	size_t bgr_mat_tensor_shape[EA_DIM];
	ea_tensor_t *bgr_mat_tensor = NULL;
	cv::Mat input_image;
	cv::Mat out_image;
	FILE *matches_text_file = NULL;
	std::string matches_text_file_path;
	std::string image_file_path;
	std::string bitmap_str;

	do {
		shape = ea_tensor_shape(input_bgr_tensor);
		bgr_mat_tensor_shape[EA_N] = 1;
		bgr_mat_tensor_shape[EA_C] = 1;
		bgr_mat_tensor_shape[EA_H] = shape[EA_H];
		bgr_mat_tensor_shape[EA_W] = shape[EA_W] * 3;
		bgr_mat_tensor = ea_tensor_new(EA_U8, bgr_mat_tensor_shape, 0);
		EA_R_ASSERT(bgr_mat_tensor != NULL);

		EA_R_OK(ea_cvt_color_resize(input_bgr_tensor, bgr_mat_tensor, EA_COLOR_TRANSPOSE, EA_VP));

		input_image = cv::Mat(shape[EA_H], shape[EA_W], CV_8UC3,
			ea_tensor_data_for_read(bgr_mat_tensor, EA_CPU),
			ea_tensor_pitch(bgr_mat_tensor));

		pyramid_corners_first = ea_orb_extractor_pyramid_corners(app_ctx->orb_extractor);
		pyramid_corners_second = ea_orb_extractor_pyramid_corners(app_ctx->second_orb_extractor);

		for (level = 0; level < pyramid_corners_first->size; level++) {
			matches_text_file_path = remove_extension(base_name(std::string(input_file_path)));
			matches_text_file_path = std::string(params->output_dir) +
				matches_text_file_path + "_level_" + std::to_string(level) + "_compare_matches_" +
				"first_fast_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
				"angle_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
				"brief_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu_" : "vp_") +
				"second_fast_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
				"angle_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
				"brief_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp") +
				".txt";
			matches_text_file = fopen(matches_text_file_path.c_str(), "w");
			EA_R_ASSERT(matches_text_file != NULL);

			image_file_path = remove_extension(base_name(std::string(input_file_path)));
			image_file_path = std::string(params->output_dir) +
				image_file_path + "_level_" + std::to_string(level) + "_compare_matches_" +
				"first_fast_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
				"angle_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
				"brief_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu_" : "vp_") +
				"second_fast_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
				"angle_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
				"brief_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp") +
				".png";

			matches_text_file = fopen(matches_text_file_path.c_str(), "w");
			EA_R_ASSERT(matches_text_file != NULL);

			key_points_first.clear();
			descriptors_first.clear();
			key_points_second.clear();
			descriptors_second.clear();
			matches.clear();

			for (i = 0; i < pyramid_corners_first->arrays[level].size; i++) {
				key_points_first.push_back(
					cv::KeyPoint(pyramid_corners_first->arrays[level].data[i].pt.x,
						pyramid_corners_first->arrays[level].data[i].pt.y,
						pyramid_corners_first->arrays[level].data[i].size,
						pyramid_corners_first->arrays[level].data[i].angle,
						pyramid_corners_first->arrays[level].data[i].response,
						pyramid_corners_first->arrays[level].data[i].octave));

				descriptors_first.push_back(
					cv::Mat(1, sizeof(pyramid_corners_first->arrays[level].data[i].descriptor),
							CV_8UC1, pyramid_corners_first->arrays[level].data[i].descriptor));
			}

			for (i = 0; i < pyramid_corners_second->arrays[level].size; i++) {
				key_points_second.push_back(
					cv::KeyPoint(pyramid_corners_second->arrays[level].data[i].pt.x,
						pyramid_corners_second->arrays[level].data[i].pt.y,
						pyramid_corners_second->arrays[level].data[i].size,
						pyramid_corners_second->arrays[level].data[i].angle,
						pyramid_corners_second->arrays[level].data[i].response,
						pyramid_corners_second->arrays[level].data[i].octave));

				descriptors_second.push_back(
					cv::Mat(1, sizeof(pyramid_corners_second->arrays[level].data[i].descriptor),
							CV_8UC1, pyramid_corners_second->arrays[level].data[i].descriptor)
				);
			}

			cv::vconcat(descriptors_first, query_descriptors);
			cv::vconcat(descriptors_second, train_descriptors);

			search_left_right_matches(app_ctx, key_points_first,
				descriptors_first,
				key_points_second,
				descriptors_second, 1.0,
				matches);

			std::sort(matches.begin(), matches.end(),
				[](auto &a, auto &b){
					return a.distance < b.distance;
				});

			EA_LOG_NOTICE("level %d First: %lu, Second: %lu, First->Second matched: %lu\n",
				level,
				key_points_first.size(), key_points_second.size(), matches.size());

			fprintf(matches_text_file, "level %d First: %lu, Second: %lu, First->Second matched: %lu\n",
				level,
				key_points_first.size(), key_points_second.size(), matches.size());

			if (matches.size() == 0) {
				EA_LOG_NOTICE("no matches\n");
				continue;
			}

			EA_LOG_NOTICE("level %d distance min: %f, max: %f, avg: %f\n",
				level,
				std::min_element(matches.begin(), matches.end(),
					[](auto &a, auto &b){
						return a.distance < b.distance;
					})->distance,
				std::max_element(matches.begin(), matches.end(),
					[](auto &a, auto &b){
						return a.distance < b.distance;
					})->distance,
				std::accumulate(matches.begin(), matches.end(), 0.0,
					[&](auto &a, auto &b){
						return a + b.distance / matches.size();
					}));

			fprintf(matches_text_file, "level %d distance min: %f, max: %f, avg: %f\n",
				level,
				std::min_element(matches.begin(), matches.end(),
					[](auto &a, auto &b){
						return a.distance < b.distance;
					})->distance,
				std::max_element(matches.begin(), matches.end(),
					[](auto &a, auto &b){
						return a.distance < b.distance;
					})->distance,
				std::accumulate(matches.begin(), matches.end(), 0.0,
					[&](auto &a, auto &b){
						return a + b.distance / matches.size();
					}));

			for (auto it = matches.begin(); it != matches.end(); it++) {
				fprintf(matches_text_file, "First\t%d\t%d, Second\t%d\t%d, distance\t%f\n",
					cvRound(key_points_first[it->queryIdx].pt.x),
					cvRound(key_points_first[it->queryIdx].pt.y),
					cvRound(key_points_second[it->trainIdx].pt.x),
					cvRound(key_points_second[it->trainIdx].pt.y),
					it->distance);

				for (i = 0; i < (size_t)descriptors_first[it->queryIdx].cols; i++) {
					fprintf(matches_text_file, "%02X", descriptors_first[it->queryIdx].at<uint8_t>(i));
				}

				fprintf(matches_text_file, "\n");

				for (i = 0; i < (size_t)descriptors_second[it->trainIdx].cols; i++) {
					fprintf(matches_text_file, "%02X", descriptors_second[it->trainIdx].at<uint8_t>(i));
				}

				fprintf(matches_text_file, "\n");
			}

			cv::drawMatches(input_image, key_points_first, input_image, key_points_second, matches, out_image);

			bitmap_str = std::string() +
				"fast_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
				"angle_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
				"brief_" + (params->cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp");
			cv::putText(out_image(cv::Rect(0, 0, input_image.cols, input_image.rows)), bitmap_str.c_str(),
				cv::Point(5, 20),
				cv::FONT_HERSHEY_COMPLEX, 0.75,
				cv::Scalar(0, 0, 255),
				1);
			bitmap_str = std::string() +
				"fast_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_FAST ? "cpu_" : "vp_") +
				"angle_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_ANGLE ? "cpu_" : "vp_") +
				"brief_" + (params->second_cpu_bitmap & EA_ORB_EXTRACTOR_CPU_BITMAP_BRIEF ? "cpu" : "vp");
			cv::putText(out_image(cv::Rect(input_image.cols, 0, input_image.cols, input_image.rows)), bitmap_str.c_str(),
				cv::Point(5, 20),
				cv::FONT_HERSHEY_COMPLEX, 0.75,
				cv::Scalar(0, 0, 255),
				1);
			cv::line(out_image, cv::Point(input_image.cols, 0), cv::Point(input_image.cols, input_image.rows),
				cv::Scalar(0, 0, 0), 1);
			cv::imwrite(image_file_path, out_image);

			fclose(matches_text_file);
			matches_text_file = NULL;
		}
		EA_R_BREAK();

		EA_LOG_NOTICE("\n");
		ea_tensor_free(bgr_mat_tensor);
		bgr_mat_tensor = NULL;
	} while (0);

	if (rval < 0) {
		if (matches_text_file) {
			fclose(matches_text_file);
		}

		if (bgr_mat_tensor) {
			ea_tensor_free(bgr_mat_tensor);
		}
	}

	return rval;
}

static int cv_env_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	int features = 0;
	app_params_t *params = &app_ctx->params;
	ea_img_resource_file_info_t file_info;

	memset(&file_info, 0, sizeof(file_info));
	do {
		features = EA_ENV_ENABLE_CAVALRY
			| EA_ENV_ENABLE_VPROC
			| EA_ENV_ENABLE_NNCTRL;

		if (params->mode == LIVE_MODE) {
			features |= EA_ENV_ENABLE_IAV;
			features |= EA_ENV_ENABLE_OSD_STREAM;
		}

		EA_R_OK(ea_env_open(features));
		ea_utils_env_callbacks_register();

		if (params->mode == LIVE_MODE) {
			app_ctx->img_resource = ea_img_resource_new(EA_CANVAS, (void *)(unsigned long)params->canvas_id);
			RVAL_ASSERT(app_ctx->img_resource != NULL);
			app_ctx->osd = ea_osd_new(EA_OSD_STREAM, params->stream_id, NULL);
			EA_R_ASSERT(app_ctx->osd != NULL);
			EA_R_OK(ea_osd_area_set_default_16_color_table(app_ctx->osd, 0));
		} else {
			app_ctx->img_resource = ea_img_resource_new(EA_IMAGE_FOLDER, (void *)params->input_dir);
			RVAL_ASSERT(app_ctx->img_resource != NULL);
			memset(&file_info, 0, sizeof(ea_img_resource_file_info_t));
			file_info.filename_extension = IMAGE_FILE_EXTENSION;
			EA_R_OK(ea_img_resource_set_file_info(app_ctx->img_resource, &file_info));
		}
	} while(0);

	if (rval < 0) {
		if (app_ctx->img_resource) {
			ea_img_resource_free(app_ctx->img_resource);
			app_ctx->img_resource = NULL;
		}

		if (app_ctx->osd) {
			ea_osd_free(app_ctx->osd);
			app_ctx->osd = NULL;
		}
	}

	return rval;
}

static void cv_env_deinit(app_ctx_t *app_ctx)
{
	ea_img_resource_free(app_ctx->img_resource);
	app_ctx->img_resource = NULL;
	ea_osd_free(app_ctx->osd);
	app_ctx->osd = NULL;
	ea_env_close();
}

static int app_init(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	ea_orb_extractor_params_t orb_extractor_params;

	do {
		EA_R_OK(cv_env_init(app_ctx));

		memset(&orb_extractor_params, 0, sizeof(ea_orb_extractor_params_t));
		orb_extractor_params.fast_cavalry_binary_path = params->fast_path;
		orb_extractor_params.angle_cavalry_binary_path = params->angle_path;
		orb_extractor_params.blur_cavalry_binary_path = params->blur_path;
		orb_extractor_params.brief_cavalry_binary_path = params->brief_path;
		orb_extractor_params.fast_patch_size = params->fast_patch_size;
		orb_extractor_params.orb_patch_size = params->orb_patch_size;
		orb_extractor_params.orb_patch_radius = params->orb_patch_radius;
		orb_extractor_params.min_area = params->min_area;
		orb_extractor_params.cpu_bitmap = params->cpu_bitmap;
		app_ctx->orb_extractor = ea_orb_extractor_new(&orb_extractor_params);
		EA_R_ASSERT(app_ctx->orb_extractor != NULL);

		if (params->mode == FILE_CPU_BITMAP_COMPARE_MODE) {
			memset(&orb_extractor_params, 0, sizeof(ea_orb_extractor_params_t));
			orb_extractor_params.fast_cavalry_binary_path = params->fast_path;
			orb_extractor_params.angle_cavalry_binary_path = params->angle_path;
			orb_extractor_params.blur_cavalry_binary_path = params->blur_path;
			orb_extractor_params.brief_cavalry_binary_path = params->brief_path;
			orb_extractor_params.fast_patch_size = params->fast_patch_size;
			orb_extractor_params.orb_patch_size = params->orb_patch_size;
			orb_extractor_params.orb_patch_radius = params->orb_patch_radius;
			orb_extractor_params.min_area = params->min_area;
			orb_extractor_params.cpu_bitmap = params->second_cpu_bitmap;
			app_ctx->second_orb_extractor = ea_orb_extractor_new(&orb_extractor_params);
			EA_R_ASSERT(app_ctx->second_orb_extractor != NULL);
		}
	} while (0);

	return rval;
}

static void app_deinit(app_ctx_t *app_ctx)
{
	if (app_ctx->orb_extractor) {
		ea_orb_extractor_free(app_ctx->orb_extractor);
	}

	if (app_ctx->second_orb_extractor) {
		ea_orb_extractor_free(app_ctx->second_orb_extractor);
	}

	cv_env_deinit(app_ctx);

	memset(app_ctx, 0, sizeof(app_ctx_t));
	EA_LOG_NOTICE("app_deinit\n");
}

static int run_live_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	ea_img_resource_data_t data;
	ea_img_resource_data_t data_left;
	ea_img_resource_data_t data_right;
	ea_tensor_t *tensor_left = NULL;
	ea_tensor_t *tensor_right = NULL;
	ea_tensor_t *tensor_input = NULL;
	const ea_corner_arrays_t *pyramid_corners_vp = NULL;
	std::vector<cv::KeyPoint> key_points_vp_left, key_points_vp_right;
	std::vector<cv::Mat> descriptors_vp_left, descriptors_vp_right;
	uint8_t level;
	size_t i;
	EA_MEASURE_TIME_DECLARE();

	do {
		EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
		if (data.tensor_group == NULL) {
			if (tensor_left) {
				EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data_left));
			}

			EA_R_ASSERT(data.tensor_group != NULL);
		}

		if (tensor_left == NULL) {
			tensor_left = data.tensor_group[0];
			data_left = data;
			EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
			if (data.tensor_group == NULL) {
				EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data_left));
				EA_R_ASSERT(data.tensor_group != NULL);
			}

			tensor_right = data.tensor_group[0];
			data_right = data;
		} else {
			tensor_right = data.tensor_group[0];
			data_right = data;
		}

		if (key_points_vp_left.size() == 0) {
			tensor_input = ea_orb_extractor_input_tensor(app_ctx->orb_extractor);
			EA_R_OK(ea_crop_resize(&tensor_left, 1, &tensor_input, 1, NULL, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
			EA_MEASURE_TIME_START();
			EA_R_OK(ea_orb_extractor_detect(app_ctx->orb_extractor, params->fast_threshold));
			EA_LOG_NOTICE("cpu_bitmap 0x%02X, extract time: %lu us\n", params->cpu_bitmap, EA_MEASURE_TIME_US());
			pyramid_corners_vp = ea_orb_extractor_pyramid_corners(app_ctx->orb_extractor);
			key_points_vp_left.clear();
			descriptors_vp_left.clear();
			for (level = 0; level < pyramid_corners_vp->size; level++) {
				for (i = 0; i < pyramid_corners_vp->arrays[level].size; i++) {
					key_points_vp_left.push_back(
						cv::KeyPoint(pyramid_corners_vp->arrays[level].data[i].pt.x,
							pyramid_corners_vp->arrays[level].data[i].pt.y,
							pyramid_corners_vp->arrays[level].data[i].size,
							pyramid_corners_vp->arrays[level].data[i].angle,
							pyramid_corners_vp->arrays[level].data[i].response,
							pyramid_corners_vp->arrays[level].data[i].octave));

					descriptors_vp_left.push_back(
						cv::Mat(1, sizeof(pyramid_corners_vp->arrays[level].data[i].descriptor),
								CV_8UC1, pyramid_corners_vp->arrays[level].data[i].descriptor).clone());
				}
			}
		}

		tensor_input = ea_orb_extractor_input_tensor(app_ctx->orb_extractor);
		EA_R_OK(ea_crop_resize(&tensor_right, 1, &tensor_input, 1, NULL, EA_TENSOR_COLOR_MODE_GRAY, EA_VP));
		EA_MEASURE_TIME_START();
		EA_R_OK(ea_orb_extractor_detect(app_ctx->orb_extractor, params->fast_threshold));
		EA_LOG_NOTICE("cpu_bitmap 0x%02X, extract time: %lu us\n", params->cpu_bitmap, EA_MEASURE_TIME_US());

		pyramid_corners_vp = ea_orb_extractor_pyramid_corners(app_ctx->orb_extractor);
		key_points_vp_right.clear();
		descriptors_vp_right.clear();
		for (level = 0; level < pyramid_corners_vp->size; level++) {
			for (i = 0; i < pyramid_corners_vp->arrays[level].size; i++) {
				key_points_vp_right.push_back(
					cv::KeyPoint(pyramid_corners_vp->arrays[level].data[i].pt.x,
						pyramid_corners_vp->arrays[level].data[i].pt.y,
						pyramid_corners_vp->arrays[level].data[i].size,
						pyramid_corners_vp->arrays[level].data[i].angle,
						pyramid_corners_vp->arrays[level].data[i].response,
						pyramid_corners_vp->arrays[level].data[i].octave));

				descriptors_vp_right.push_back(
					cv::Mat(1, sizeof(pyramid_corners_vp->arrays[level].data[i].descriptor),
							CV_8UC1, pyramid_corners_vp->arrays[level].data[i].descriptor).clone());
			}
		}

		EA_R_OK(draw_live_left_right_matches(app_ctx,
			key_points_vp_left, descriptors_vp_left,
			key_points_vp_right, descriptors_vp_right));

		EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data_right));

		if (app_ctx->sig_flag) {
			EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data_left));
			break;
		}
	} while (1);

	return rval;
}

static int run_sequence_matching_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	ea_img_resource_data_t data;
	ea_img_resource_data_t data_left;
	ea_img_resource_data_t data_right;
	ea_tensor_t *tensor_left = NULL;
	ea_tensor_t *tensor_right = NULL;
	const ea_corner_arrays_t *pyramid_corners_vp = NULL;
	std::vector<cv::KeyPoint> key_points_vp_left, key_points_vp_right;
	std::vector<cv::Mat> descriptors_vp_left, descriptors_vp_right;
	uint8_t level;
	size_t i;
	EA_MEASURE_TIME_DECLARE();

	do {
		EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
		if (data.tensor_group == NULL) {
			if (tensor_right) {
				EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data_right));
			}

			EA_LOG_NOTICE("All files are handled\n");
			break;
		}

		if (tensor_left == NULL) {
			tensor_left = data.tensor_group[0];
			data_left = data;
			EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
			if (data.tensor_group == NULL) {
				EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data_left));
				EA_LOG_NOTICE("All files are handled\n");
				break;
			}

			tensor_right = data.tensor_group[0];
			data_right = data;

			EA_R_ASSERT(ea_tensor_shape(tensor_left)[EA_H] ==
				ea_tensor_shape(ea_orb_extractor_input_tensor(app_ctx->orb_extractor))[EA_H]
				&& ea_tensor_shape(tensor_left)[EA_W] ==
				ea_tensor_shape(ea_orb_extractor_input_tensor(app_ctx->orb_extractor))[EA_W]);
		} else {
			tensor_left = tensor_right;
			data_left = data_right;
			tensor_right = data.tensor_group[0];
			data_right = data;
			key_points_vp_left = key_points_vp_right;
			descriptors_vp_left = descriptors_vp_right;
		}

		if (key_points_vp_left.size() == 0) {
			EA_R_OK(ea_cvt_color_resize(tensor_left,
				ea_orb_extractor_input_tensor(app_ctx->orb_extractor), EA_COLOR_BGR2GRAY, EA_CPU));
			EA_MEASURE_TIME_START();
			EA_R_OK(ea_orb_extractor_detect(app_ctx->orb_extractor, params->fast_threshold));
			EA_LOG_NOTICE("cpu_bitmap 0x%02X, extract time: %lu us\n", params->cpu_bitmap, EA_MEASURE_TIME_US());

			pyramid_corners_vp = ea_orb_extractor_pyramid_corners(app_ctx->orb_extractor);
			key_points_vp_left.clear();
			descriptors_vp_left.clear();
			for (level = 0; level < pyramid_corners_vp->size; level++) {
				for (i = 0; i < pyramid_corners_vp->arrays[level].size; i++) {
					key_points_vp_left.push_back(
						cv::KeyPoint(pyramid_corners_vp->arrays[level].data[i].pt.x,
							pyramid_corners_vp->arrays[level].data[i].pt.y,
							pyramid_corners_vp->arrays[level].data[i].size,
							pyramid_corners_vp->arrays[level].data[i].angle,
							pyramid_corners_vp->arrays[level].data[i].response,
							pyramid_corners_vp->arrays[level].data[i].octave));

					descriptors_vp_left.push_back(
						cv::Mat(1, sizeof(pyramid_corners_vp->arrays[level].data[i].descriptor),
								CV_8UC1, pyramid_corners_vp->arrays[level].data[i].descriptor).clone());
				}
			}

			EA_R_OK(save_key_points_and_descriptors_to_binary_file(app_ctx->orb_extractor, params->cpu_bitmap,
				params->output_dir, data_left.file_path, key_points_vp_left, descriptors_vp_left));
		}

		EA_R_ASSERT(ea_tensor_shape(tensor_right)[EA_H] ==
			ea_tensor_shape(ea_orb_extractor_input_tensor(app_ctx->orb_extractor))[EA_H]
			&& ea_tensor_shape(tensor_right)[EA_W] ==
			ea_tensor_shape(ea_orb_extractor_input_tensor(app_ctx->orb_extractor))[EA_W]);

		EA_R_OK(ea_cvt_color_resize(tensor_right,
			ea_orb_extractor_input_tensor(app_ctx->orb_extractor), EA_COLOR_BGR2GRAY, EA_CPU));
		EA_MEASURE_TIME_START();
		EA_R_OK(ea_orb_extractor_detect(app_ctx->orb_extractor, params->fast_threshold));
		EA_LOG_NOTICE("cpu_bitmap 0x%02X, extract time: %lu us\n", params->cpu_bitmap, EA_MEASURE_TIME_US());

		pyramid_corners_vp = ea_orb_extractor_pyramid_corners(app_ctx->orb_extractor);
		key_points_vp_right.clear();
		descriptors_vp_right.clear();
		for (level = 0; level < pyramid_corners_vp->size; level++) {
			for (i = 0; i < pyramid_corners_vp->arrays[level].size; i++) {
				key_points_vp_right.push_back(
					cv::KeyPoint(pyramid_corners_vp->arrays[level].data[i].pt.x,
						pyramid_corners_vp->arrays[level].data[i].pt.y,
						pyramid_corners_vp->arrays[level].data[i].size,
						pyramid_corners_vp->arrays[level].data[i].angle,
						pyramid_corners_vp->arrays[level].data[i].response,
						pyramid_corners_vp->arrays[level].data[i].octave));

				descriptors_vp_right.push_back(
					cv::Mat(1, sizeof(pyramid_corners_vp->arrays[level].data[i].descriptor),
							CV_8UC1, pyramid_corners_vp->arrays[level].data[i].descriptor).clone());
			}
		}

		EA_R_OK(save_key_points_and_descriptors_to_binary_file(app_ctx->orb_extractor, params->cpu_bitmap,
				params->output_dir, data_right.file_path, key_points_vp_right, descriptors_vp_right));

		EA_R_OK(draw_sequence_left_right_matches(app_ctx,
			data_left.file_path, key_points_vp_left, descriptors_vp_left,
			data_right.file_path, key_points_vp_right, descriptors_vp_right));

		EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data_left));

		if (app_ctx->sig_flag) {
			EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data_right));
			break;
		}
	} while (1);

	return rval;
}

static int run_cpu_bitmap_compare_mode(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;
	ea_img_resource_data_t data;
	EA_MEASURE_TIME_DECLARE();

	do {
		EA_R_OK(ea_img_resource_hold_data(app_ctx->img_resource, &data));
		if (data.tensor_group == NULL) {
			EA_LOG_NOTICE("All files are handled\n");
			break;
		}

		EA_R_ASSERT(ea_tensor_shape(data.tensor_group[0])[EA_H] ==
			ea_tensor_shape(ea_orb_extractor_input_tensor(app_ctx->orb_extractor))[EA_H]
			&& ea_tensor_shape(data.tensor_group[0])[EA_W] ==
			ea_tensor_shape(ea_orb_extractor_input_tensor(app_ctx->orb_extractor))[EA_W]);

		EA_R_OK(ea_cvt_color_resize(data.tensor_group[0],
			ea_orb_extractor_input_tensor(app_ctx->orb_extractor), EA_COLOR_BGR2GRAY, EA_CPU));

		EA_MEASURE_TIME_START();
		EA_R_OK(ea_orb_extractor_detect(app_ctx->orb_extractor, params->fast_threshold));
		EA_LOG_NOTICE("cpu_bitmap 0x%02X, extract time: %lu us\n", params->cpu_bitmap, EA_MEASURE_TIME_US());

		EA_R_OK(ea_cvt_color_resize(data.tensor_group[0],
			ea_orb_extractor_input_tensor(app_ctx->second_orb_extractor), EA_COLOR_BGR2GRAY, EA_CPU));

		EA_MEASURE_TIME_START();
		EA_R_OK(ea_orb_extractor_detect(app_ctx->second_orb_extractor, params->fast_threshold));
		EA_LOG_NOTICE("cpu_bitmap 0x%02X, extract time: %lu us\n", params->second_cpu_bitmap, EA_MEASURE_TIME_US());

		EA_R_OK(save_extractor_result_to_text_file(app_ctx->orb_extractor, params->cpu_bitmap,
			params->output_dir, data.file_path));
		EA_R_OK(save_extractor_result_to_text_file(app_ctx->second_orb_extractor, params->second_cpu_bitmap,
			params->output_dir, data.file_path));
		draw_compare_matches(app_ctx, data.tensor_group[0], data.file_path);

		EA_R_OK(ea_img_resource_drop_data(app_ctx->img_resource, &data));

		if (app_ctx->sig_flag) {
			break;
		}
	} while (1);

	return rval;
}

static int app_run_loop(app_ctx_t *app_ctx)
{
	int rval = 0;
	app_params_t *params = &app_ctx->params;

	do {
		if (params->mode == LIVE_MODE) {
			EA_R_OK(run_live_mode(app_ctx));
		} else if (params->mode == FILE_SEQUENCE_MATCHING_MODE) {
			EA_R_OK(run_sequence_matching_mode(app_ctx));
		} else {
			EA_R_OK(run_cpu_bitmap_compare_mode(app_ctx));
		}
	} while (0);

	return rval;
}

static void sig_stop(int a)
{
	(void)a;
	app_ctx.sig_flag = 1;
}

int main(int argc, char **argv)
{
	int rval = 0;

	signal(SIGINT, sig_stop);
	signal(SIGQUIT, sig_stop);
	signal(SIGTERM, sig_stop);

	memset(&app_ctx, 0, sizeof(app_ctx_t));

	do {
		rval = init_param(argc, argv, &app_ctx.params);
		if (rval < 0) {
			break;
		}

		EA_R_OK(app_init(&app_ctx));
		EA_R_OK(app_run_loop(&app_ctx));
	} while (0);

	app_deinit(&app_ctx);

	return rval;
}
