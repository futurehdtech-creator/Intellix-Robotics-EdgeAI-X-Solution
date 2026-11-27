/*!
 * @file eazyai_inf.h
 * @brief The public interfaces of EazyAI Core framwork.
 *
 * History:
 *  2024/04/24 - [Ying-Jie Xue] created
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

#ifndef _EAZYAI_INF_H_
#define _EAZYAI_INF_H_

#define EAZYAI_INF_VERSION_MAJOR 0
#define EAZYAI_INF_VERSION_MINOR 1
#define EAZYAI_INF_VERSION_PATCH 4
#define EAZYAI_INF_VERSION_VERSION \
	((EAZYAI_INF_VERSION_MAJOR << 16) | \
	(EAZYAI_INF_VERSION_MINOR << 8)  | \
	EAZYAI_INF_VERSION_PATCH)


#include "ea_bevdet_inf.h"
#include "ea_clip_inf.h"
#include "ea_whisper_inf.h"
#include "ea_owlvit_inf.h"
#include "ea_yolo_world_inf.h"
#include "ea_sd_small_inf.h"
#include "ea_clipseg_inf.h"
#include "ea_semantic_seg_inf.h"
#include "ea_xclip_inf.h"
#include "ea_openvoice_inf.h"

#endif
