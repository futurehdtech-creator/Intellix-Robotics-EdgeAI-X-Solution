/*******************************************************************************
 * moondream.h
 *
 * History:
 *  2025/03/13 - [Du You] created
 *  2025/04/17 - [Du You] modified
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

#ifndef MOONDREAM_H
#define MOONDREAM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MOONDREAM_COORDINATE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS   "cavalry,coordinate,encoder"
#define MOONDREAM_COORDINATE_DECODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS   "cavalry,coordinate,decoder"
#define MOONDREAM_SIZE_ENCODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS         "cavalry,size,encoder"
#define MOONDREAM_SIZE_DECODER_CAVALRY_BINARY_FILE_NAME_KEYWORDS         "cavalry,size,decoder"

typedef enum moondream_caption_type_e {
	MOONDREAM_CAPTION_SHORT,
	MOONDREAM_CAPTION_NORMAL,
	MOONDREAM_CAPTION_LONG,
} moondream_caption_type_t;

typedef struct moondream_point_s {
	float x;
	float y;
} moondream_point_t;

typedef struct moondream_detection_s {
	const char *label;
	int point_num;
	moondream_point_t *points;
} moondream_detection_t;

typedef struct moondream_detections_s {
	int detection_num;
	moondream_detection_t *detections;
} moondream_detections_t;

typedef struct moondream_s moondream_t;

typedef struct moondream_params_s {
	const char *dir_cavalry_binary;
	const char *dir_tensor;
	const char *path_tokenizer_json;
} moondream_params_t;

moondream_t *moondream_new(const moondream_params_t *params);
void moondream_free(moondream_t *model);

ea_tensor_t *moondream_image_tensor(moondream_t *model);
int moondream_encode_image(moondream_t *model);

int moondream_caption(moondream_t *model, moondream_caption_type_t caption_type);
int moondream_visual_query(moondream_t *model, const char *user_text, int continue_chat);
const char *moondream_text_output(moondream_t *model);
size_t moondream_remaining_positions(moondream_t *model);

const moondream_detections_t *moondream_detect_object(moondream_t *model, const char *object_name, int max_objects);
const moondream_detections_t *moondream_detect_point(moondream_t *model, const char *object_name, int max_objects);
const moondream_detection_t *moondream_detect_gaze(moondream_t *model, const moondream_detection_t *face, int max_objects); // TODO

typedef struct moondream_performance_s {
	unsigned long load_time_us;
	unsigned long image_encoder_time_us;
	unsigned long prefill_time_us;
	unsigned long decode_time_us;
	int prefill_token_num;
	int decode_token_num;
} moondream_performance_t;

const moondream_performance_t *moondream_performance(moondream_t *model);

#ifdef __cplusplus
}
#endif

#endif
