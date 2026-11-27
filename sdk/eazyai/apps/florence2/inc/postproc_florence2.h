/*******************************************************************************
 * postproc_florence2.h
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

#ifndef POSTPROC_FLORENCE2_H
#define POSTPROC_FLORENCE2_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct postproc_florence2_point_s {
	float x;
	float y;
} postproc_florence2_point_t;

typedef struct postproc_florence2_region_s {
	const char *label;
	const char *region_text;
	int point_num;
	postproc_florence2_point_t *points;
} postproc_florence2_region_t;

typedef struct postproc_florence2_regions_s {
	int region_num;
	postproc_florence2_region_t *regions;
} postproc_florence2_regions_t;

typedef struct postproc_florence2_s postproc_florence2_t;

typedef struct postproc_florence2_params_s {
	size_t bins_width;
	size_t bins_height;
} postproc_florence2_params_t;

postproc_florence2_t *postproc_florence2_new(const postproc_florence2_params_t *params);
void postproc_florence2_free(postproc_florence2_t *postproc);

const postproc_florence2_regions_t *
postproc_florence2_parse_bboxes(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height, int allow_empty_phrase);

const postproc_florence2_regions_t *
postproc_florence2_parse_ocr(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height);

const postproc_florence2_regions_t *
postproc_florence2_parse_polygons(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height, int allow_empty_phrase);

const postproc_florence2_regions_t *
postproc_florence2_parse_bboxes_or_polygons(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height);

const postproc_florence2_regions_t *
postproc_florence2_parse_phrase_grounding(postproc_florence2_t *postproc, const char *text,
	size_t image_width, size_t image_height);

#ifdef __cplusplus
}
#endif

#endif
