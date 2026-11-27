/*******************************************************************************
 * yolo_world.h
 *
 * History:
 *  2024/10/24 - [Wei Liu] create file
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

#ifndef __TRACK_ANYTHING_YOLO_WORLD_H__
#define __TRACK_ANYTHING_YOLO_WORLD_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <eazyai_io.h>
#include <eazyai_inf.h>

#define MAX_PATH_STRLEN      (256)
#define MAX_TOKEN_LENGTH     (77)
#define MAX_PORT_STRLEN      (128)
#define MAX_STR_LEN          (256)
#define MAX_LABEL_COUNT      (200)

#define YOLO_WORLD_TEXT_FEATURE_IN_NAME   "text_feature"
#define YOLO_WORLD_IMAGE_IN_NAME          "image"
#define YOLO_WORLD_BBOXES_SCORES_NAME     "bboxes_scores"

typedef struct yolo_world_params_s {
	const char *clip_text_enc_model_path;
	const char *clip_text_enc_vocab_path;
	const char *clip_text_enc_embedded_weight_path;
	const char *yolo_world_model_path;

	float conf_threshold;
	float nms_threshold;
	uint32_t nvp_affinity;
	int top_k;
	int log_level;
} yolo_world_params_t;

typedef struct yolo_world_ctx_s {
	yolo_world_params_t params;
	ea_clip_text_enc_t *clip_text_enc;
	ea_clip_port_t *clip_text_in;
	ea_clip_port_t *clip_text_out;
	ea_io_clip_bpe_t bpe;
	char clip_text_enc_vocab_path[MAX_PATH_STRLEN];

	char labels[MAX_LABEL_COUNT][MAX_STR_LEN];
	int label_num;

	ea_yolo_world_t *yolo_world;
	ea_yolo_world_port_t *text_feature_in;
	ea_yolo_world_port_t *image_in;
	ea_yolo_world_det_result_t result;
} yolo_world_ctx_t;

int yolo_world_text_encoder_init(yolo_world_ctx_t *ctx);
int yolo_world_text_encoder_vp_forward(yolo_world_ctx_t *ctx, int batch_num);
void yolo_world_text_encoder_deinit(yolo_world_ctx_t *ctx);

int yolo_world_backbone_init(yolo_world_ctx_t *ctx);
int yolo_world_backbone_vp_forward(yolo_world_ctx_t *ctx, int batch_num);
void yolo_world_backbone_deinit(yolo_world_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif
