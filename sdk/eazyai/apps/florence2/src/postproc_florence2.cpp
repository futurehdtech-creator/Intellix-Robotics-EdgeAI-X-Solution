/*******************************************************************************
 * postproc_florence2.cpp
 *
 * History:
 *  2024/10/29 - [Du You] created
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
#include <ctype.h>
#include <wchar.h>

#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <regex>
#include <iostream>

#include <core/eazyai_core.h>
#include <postproc_florence2.h>

#define REPLACEMENT_CHAR "\xef\xbf\xbd"

static std::vector<std::string> s_black_list_of_phrase_grounding = {
	"it", "I", "me", "mine",
	"you", "your", "yours",
	"he", "him", "his",
	"she", "her", "hers",
	"they", "them", "their", "theirs",
	"one", "oneself",
	"we", "us", "our", "ours",
	"you", "your", "yours",
	"they", "them", "their", "theirs",
	"mine", "yours", "his", "hers", "its",
	"ours", "yours", "theirs",
	"myself", "yourself", "himself", "herself", "itself",
	"ourselves", "yourselves", "themselves",
	"this", "that",
	"these", "those",
	"who", "whom", "whose", "which", "what",
	"who", "whom", "whose", "which", "that",
	"all", "another", "any", "anybody", "anyone", "anything",
	"each", "everybody", "everyone", "everything",
	"few", "many", "nobody", "none", "one", "several",
	"some", "somebody", "someone", "something",
	"each other", "one another",
	"myself", "yourself", "himself", "herself", "itself",
	"ourselves", "yourselves", "themselves",
	"the image", "image", "images", "the", "a", "an", "a group",
	"other objects", "lots", "a set",
};

struct postproc_florence2_s {
	size_t bins_width;
	size_t bins_height;

	std::vector<std::pair<std::vector<std::string>, std::vector<postproc_florence2_point_t>>> regions;
	postproc_florence2_regions_t out_regions;

	postproc_florence2_s() {
		memset(&out_regions, 0, sizeof(postproc_florence2_regions_t));
	}
};
typedef struct postproc_florence2_s postproc_florence2_t;

// EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

postproc_florence2_t *postproc_florence2_new(const postproc_florence2_params_t *params)
{
	int rval = 0;
	postproc_florence2_t *postproc = NULL;

	do {
		postproc = new postproc_florence2_t;

		postproc->bins_width = params->bins_width;
		postproc->bins_height = params->bins_height;
	} while (0);

	if (rval < 0) {
		if (postproc) {
			delete postproc;
			postproc = NULL;
		}
	}

	return postproc;
}

void postproc_florence2_free(postproc_florence2_t *postproc)
{
	if (postproc) {
		if (postproc->out_regions.regions) {
			delete[] postproc->out_regions.regions;
			postproc->out_regions.regions = NULL;
		}

		delete postproc;
	}
}

const postproc_florence2_regions_t *
postproc_florence2_parse_bboxes(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height, int allow_empty_phrase)
{
	std::string s(text);
	std::regex pattern;
	std::vector<std::string> phrases;

	postproc->regions.clear();
	if (postproc->out_regions.regions) {
		delete[] postproc->out_regions.regions;
		postproc->out_regions.regions = NULL;
	}

	s = std::regex_replace(s, std::regex("<s>"), "");
	s = std::regex_replace(s, std::regex("</s>"), "");
	s = std::regex_replace(s, std::regex("<pad>"), "");
	// s = std::regex_replace(s, std::regex("CCTV footage of "), "");

	if (allow_empty_phrase) {
		pattern = "(?:(?:<loc_\\d+>){4,})";
	} else {
		pattern = "([^<]+(?:<loc_\\d+>){4,})";
	}

	auto phrase_begin =
		std::sregex_iterator(s.begin(), s.end(), pattern);
	auto phrase_end = std::sregex_iterator();

	for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i)
	{
		std::smatch match = *i;
		phrases.push_back(match.str());
	}

	std::regex text_pattern("^\\s*(.*?)(?=<od>|</od>|<box>|</box>|<bbox>|</bbox>|<loc_)");
	std::regex box_pattern("<loc_(\\d+)><loc_(\\d+)><loc_(\\d+)><loc_(\\d+)>");

	float size_per_bin_w = (float)image_width / postproc->bins_width;
	float size_per_bin_h = (float)image_height / postproc->bins_height;

	for (auto &phrase_text : phrases) {
		std::string phrase_text_strip = std::regex_replace(phrase_text, std::regex("<ground>"), "", std::regex_constants::format_first_only);
		phrase_text_strip = std::regex_replace(phrase_text_strip, std::regex("<obj>"), "", std::regex_constants::format_first_only);

		std::string phrase;
		if (phrase_text_strip.empty()) {
			if (!allow_empty_phrase) {
				continue;
			}

			phrase = "";
		} else {
			std::smatch match;
			if (!std::regex_search(phrase_text_strip, match, text_pattern)) {
				continue;
			}

			phrase = match[1];
		}

		auto phrase_begin =
			std::sregex_iterator(phrase_text.begin(), phrase_text.end(), box_pattern);
		auto phrase_end = std::sregex_iterator();

		for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i)
		{
			std::smatch match = *i;
			std::vector<postproc_florence2_point_t> bbox(4);

			bbox[0].x = (std::stoi(match[1]) + 0.5) * size_per_bin_w;
			bbox[0].y = (std::stoi(match[2]) + 0.5) * size_per_bin_h;
			bbox[2].x = (std::stoi(match[3]) + 0.5) * size_per_bin_w;
			bbox[2].y = (std::stoi(match[4]) + 0.5) * size_per_bin_h;

			bbox[0].x = std::min(std::max(0.0f, bbox[0].x), (float)image_width - 1.0f);
			bbox[0].y = std::min(std::max(0.0f, bbox[0].y), (float)image_height - 1.0f);
			bbox[2].x = std::min(std::max(bbox[0].x, bbox[2].x), (float)image_width);
			bbox[2].y = std::min(std::max(bbox[0].y, bbox[2].y), (float)image_height);

			bbox[1].x = bbox[2].x;
			bbox[1].y = bbox[0].y;
			bbox[3].x = bbox[0].x;
			bbox[3].y = bbox[2].y;

			if (phrase.empty()) {
				postproc->regions.push_back({{"", match[0]}, bbox});
			} else {
				postproc->regions.push_back({{phrase, match[0]}, bbox});
			}
		}
	}

	postproc->out_regions.region_num = postproc->regions.size();
	postproc->out_regions.regions = new postproc_florence2_region_t[postproc->regions.size()];
	for (size_t i = 0; i < postproc->regions.size(); ++i) {
		postproc->out_regions.regions[i].label = postproc->regions[i].first[0].c_str();
		postproc->out_regions.regions[i].region_text = postproc->regions[i].first[1].c_str();
		postproc->out_regions.regions[i].points = postproc->regions[i].second.data();
		postproc->out_regions.regions[i].point_num = (int)postproc->regions[i].second.size();
	}

	return &postproc->out_regions;
}

static int is_exist_replacement_character(std::string &ocr_content) {
	size_t pos = 0;
	int ret = 0;
	pos = ocr_content.find(REPLACEMENT_CHAR);

	if (pos == std::string::npos) {
		ret =  0;
	} else {
		ret =  1;
	}

	return ret;
}

const postproc_florence2_regions_t *
postproc_florence2_parse_ocr(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height)
{
	std::string s(text);
	std::regex pattern;
	std::vector<std::smatch> parsed;

	postproc->regions.clear();
	if (postproc->out_regions.regions) {
		delete[] postproc->out_regions.regions;
		postproc->out_regions.regions = NULL;
	}

	s = std::regex_replace(s, std::regex("<s>"), "");

	pattern = "(.+?)<loc_(\\d+)><loc_(\\d+)><loc_(\\d+)><loc_(\\d+)><loc_(\\d+)><loc_(\\d+)><loc_(\\d+)><loc_(\\d+)>";

	auto phrase_begin =
		std::sregex_iterator(s.begin(), s.end(), pattern);
	auto phrase_end = std::sregex_iterator();

	for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i)
	{
		std::smatch match = *i;
		parsed.push_back(match);
	}

	float size_per_bin_w = (float)image_width / postproc->bins_width;
	float size_per_bin_h = (float)image_height / postproc->bins_height;

	for (auto &ocr_line : parsed) {
		std::string ocr_content = ocr_line[1];
		//Filter out text with garbled characters
		if (is_exist_replacement_character(ocr_content)) {
			continue;
		}

		std::vector<postproc_florence2_point_t> bbox(4);

		for (int i = 0; i < 4; ++i) {
			bbox[i].x = (std::stoi(ocr_line[2 + 2 * i]) + 0.5) * size_per_bin_w;
			bbox[i].y = (std::stoi(ocr_line[2 + 2 * i + 1]) + 0.5) * size_per_bin_h;
			bbox[i].x = std::min(std::max(0.0f, bbox[i].x), (float)image_width - 1.0f);
			bbox[i].y = std::min(std::max(0.0f, bbox[i].y), (float)image_height - 1.0f);
		}

		postproc->regions.push_back({{ocr_content, ""}, bbox});
	}

	postproc->out_regions.region_num = postproc->regions.size();
	postproc->out_regions.regions = new postproc_florence2_region_t[postproc->regions.size()];
	for (size_t i = 0; i < postproc->regions.size(); ++i) {
		postproc->out_regions.regions[i].label = postproc->regions[i].first[0].c_str();
		postproc->out_regions.regions[i].region_text = postproc->regions[i].first[1].c_str();
		postproc->out_regions.regions[i].points = postproc->regions[i].second.data();
		postproc->out_regions.regions[i].point_num = (int)postproc->regions[i].second.size();
	}

	return &postproc->out_regions;
}

const postproc_florence2_regions_t *
postproc_florence2_parse_polygons(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height, int allow_empty_phrase)
{
	std::string s(text);
	std::regex pattern;
	std::vector<std::string> phrases;

	postproc->regions.clear();
	if (postproc->out_regions.regions) {
		delete[] postproc->out_regions.regions;
		postproc->out_regions.regions = NULL;
	}

	s = std::regex_replace(s, std::regex("<s>"), "");
	s = std::regex_replace(s, std::regex("</s>"), "");
	s = std::regex_replace(s, std::regex("<pad>"), "");

	if (allow_empty_phrase) {
		pattern = "(?:(?:<loc_\\d+>|<sep>|<poly>|</poly>){4,})";
	} else {
		pattern = "([^<]+(?:<loc_\\d+>|<sep>|<poly>|</poly>){4,})";
	}

	auto phrase_begin =
		std::sregex_iterator(s.begin(), s.end(), pattern);
	auto phrase_end = std::sregex_iterator();

	for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i)
	{
		std::smatch match = *i;
		phrases.push_back(match.str());
	}

	std::regex phrase_string_pattern("^\\s*(.*?)(?=<od>|</od>|<box>|</box>|<bbox>|</bbox>|<loc_|<poly>)");
	std::regex box_pattern("((?:<loc_\\d+>)+)(?:<sep>|$)");
	std::regex polygons_instance_pattern("<poly>(.*?)</poly>");

	float size_per_bin_w = (float)image_width / postproc->bins_width;
	float size_per_bin_h = (float)image_height / postproc->bins_height;

	for (auto &phrase_text : phrases) {
		std::string phrase_text_strip = std::regex_replace(phrase_text, std::regex("^loc_\\d+>"), "", std::regex_constants::format_first_only);

		std::string phrase;
		if (phrase_text_strip.empty()) {
			if (!allow_empty_phrase) {
				continue;
			}

			phrase = "";
		} else {
			std::smatch match;
			if (!std::regex_search(phrase_text_strip, match, phrase_string_pattern)) {
				continue;
			}

			phrase = match[1];
		}

		std::vector<std::string> polygons_instances_parsed;

		if (phrase_text.find("<poly>") != std::string::npos && phrase_text.find("</poly>") != std::string::npos) {
			auto phrase_begin =
				std::sregex_iterator(phrase_text.begin(), phrase_text.end(), polygons_instance_pattern);
			auto phrase_end = std::sregex_iterator();

			for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i)
			{
				std::smatch match = *i;
				polygons_instances_parsed.push_back(match[1]);
			}
		} else {
			polygons_instances_parsed.push_back(phrase_text);
		}

		for (auto &_polygons_instances_parsed : polygons_instances_parsed) {
			auto phrase_begin =
				std::sregex_iterator(_polygons_instances_parsed.begin(), _polygons_instances_parsed.end(), box_pattern);
			auto phrase_end = std::sregex_iterator();

			for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i)
			{
				std::smatch match = *i; // match[1] = <loc_\d+>...</loc_\d+>
				{
					std::vector<int> _polygon;
					std::vector<postproc_florence2_point_t> bbox;
					std::regex pattern("<loc_(\\d+)>");
					std::string searched_str = match[1].str();
					auto phrase_begin =
						std::sregex_iterator(searched_str.begin(), searched_str.end(), pattern);
					auto phrase_end = std::sregex_iterator();
					for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i) {
						std::smatch match = *i;
						_polygon.push_back(std::stoi(match[1]));
					}

					if (_polygon.size() % 2 == 1) {
						_polygon.pop_back();
					}

					bbox.resize(_polygon.size() / 2);
					for (size_t i = 0; i < _polygon.size() / 2; ++i) {
						bbox[i].x = (_polygon[2 * i] + 0.5) * size_per_bin_w;
						bbox[i].y = (_polygon[2 * i + 1] + 0.5) * size_per_bin_h;
						bbox[i].x = std::min(std::max(0.0f, bbox[i].x), (float)image_width - 1.0f);
						bbox[i].y = std::min(std::max(0.0f, bbox[i].y), (float)image_height - 1.0f);
					}

					postproc->regions.push_back({{phrase, ""}, bbox});
				}
			}
		}
	}

	postproc->out_regions.region_num = postproc->regions.size();
	postproc->out_regions.regions = new postproc_florence2_region_t[postproc->regions.size()];
	for (size_t i = 0; i < postproc->regions.size(); ++i) {
		postproc->out_regions.regions[i].label = postproc->regions[i].first[0].c_str();
		postproc->out_regions.regions[i].region_text = postproc->regions[i].first[1].c_str();
		postproc->out_regions.regions[i].points = postproc->regions[i].second.data();
		postproc->out_regions.regions[i].point_num = (int)postproc->regions[i].second.size();
	}

	return &postproc->out_regions;
}

const postproc_florence2_regions_t *
postproc_florence2_parse_bboxes_or_polygons(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height)
{
	if (std::string(text).find("<poly>") != std::string::npos) {
		return postproc_florence2_parse_polygons(postproc, text, image_width, image_height, 0);
	} else {
		return postproc_florence2_parse_bboxes(postproc, text, image_width, image_height, 0);
	}
}

const postproc_florence2_regions_t *
postproc_florence2_parse_phrase_grounding(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height)
{
	std::string s(text);
	std::regex pattern;
	std::vector<std::string> phrases;

	postproc->regions.clear();
	if (postproc->out_regions.regions) {
		delete[] postproc->out_regions.regions;
		postproc->out_regions.regions = NULL;
	}

	s = std::regex_replace(s, std::regex("<s>"), "");
	s = std::regex_replace(s, std::regex("</s>"), "");
	s = std::regex_replace(s, std::regex("<pad>"), "");

	pattern = "([^<]+(?:<loc_\\d+>){4,})";

	auto phrase_begin =
		std::sregex_iterator(s.begin(), s.end(), pattern);
	auto phrase_end = std::sregex_iterator();

	for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i)
	{
		std::smatch match = *i;
		phrases.push_back(match.str());
	}

	std::regex text_pattern("^\\s*(.*?)(?=<od>|</od>|<box>|</box>|<bbox>|</bbox>|<loc_)");
	std::regex box_pattern("<loc_(\\d+)><loc_(\\d+)><loc_(\\d+)><loc_(\\d+)>");

	float size_per_bin_w = (float)image_width / postproc->bins_width;
	float size_per_bin_h = (float)image_height / postproc->bins_height;

	for (auto &phrase_text : phrases) {
		std::string phrase_text_strip = std::regex_replace(phrase_text, std::regex("<ground>"), "", std::regex_constants::format_first_only);
		phrase_text_strip = std::regex_replace(phrase_text_strip, std::regex("<obj>"), "", std::regex_constants::format_first_only);

		if (phrase_text_strip.empty()) {
			continue;
		}

		std::smatch match;
		if (!std::regex_search(phrase_text_strip, match, text_pattern)) {
			continue;
		}

		std::string phrase = match[1];

		if (std::find(s_black_list_of_phrase_grounding.begin(),
			s_black_list_of_phrase_grounding.end(),
			phrase) != s_black_list_of_phrase_grounding.end()) {
			continue;
		}

		auto phrase_begin =
			std::sregex_iterator(phrase_text.begin(), phrase_text.end(), box_pattern);
		auto phrase_end = std::sregex_iterator();

		for (std::sregex_iterator i = phrase_begin; i != phrase_end; ++i)
		{
			std::smatch match = *i;
			std::vector<postproc_florence2_point_t> bbox(4);

			bbox[0].x = (std::stoi(match[1]) + 0.5) * size_per_bin_w;
			bbox[0].y = (std::stoi(match[2]) + 0.5) * size_per_bin_h;
			bbox[2].x = (std::stoi(match[3]) + 0.5) * size_per_bin_w;
			bbox[2].y = (std::stoi(match[4]) + 0.5) * size_per_bin_h;

			bbox[0].x = std::min(std::max(0.0f, bbox[0].x), (float)image_width - 1.0f);
			bbox[0].y = std::min(std::max(0.0f, bbox[0].y), (float)image_height - 1.0f);
			bbox[2].x = std::min(std::max(bbox[0].x, bbox[2].x), (float)image_width);
			bbox[2].y = std::min(std::max(bbox[0].y, bbox[2].y), (float)image_height);

			bbox[1].x = bbox[2].x;
			bbox[1].y = bbox[0].y;
			bbox[3].x = bbox[0].x;
			bbox[3].y = bbox[2].y;

			postproc->regions.push_back({{phrase, match[0]}, bbox});
		}
	}

	postproc->out_regions.region_num = postproc->regions.size();
	postproc->out_regions.regions = new postproc_florence2_region_t[postproc->regions.size()];
	for (size_t i = 0; i < postproc->regions.size(); ++i) {
		postproc->out_regions.regions[i].label = postproc->regions[i].first[0].c_str();
		postproc->out_regions.regions[i].region_text = postproc->regions[i].first[1].c_str();
		postproc->out_regions.regions[i].points = postproc->regions[i].second.data();
		postproc->out_regions.regions[i].point_num = (int)postproc->regions[i].second.size();
	}

	return &postproc->out_regions;
}
