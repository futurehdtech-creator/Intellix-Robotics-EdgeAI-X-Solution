/*!
 * @file vout_fb.h
 * @brief The interface of EazyAI VOUT OSD (on VOUT screen display).
 *
 * History:
 *  2024/01/19 - [Qiangqiang Zhang] created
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

#ifndef _VOUT_FB_H_
#define _VOUT_FB_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vout_fb_properties_s {
	int resolution_width;						/*!< The width of screen. */
	int resolution_height;						/*!< The height of screen. */
	uint32_t bits_per_pixel;
} vout_fb_properties_t;

typedef struct vout_fb_area_buffer_s {
	uint8_t *buf;					/*!< The buffer address. */
	uint32_t width;					/*!< The pixel width of the area. */
	uint32_t height;				/*!< The pixel height of the area. */
	uint32_t pitch;					/*!< The line pitch of the buffer which means how many bytes in a line with padding. */
} vout_fb_area_buffer_t;

typedef struct vout_fb_s vout_fb_t;

vout_fb_t *vout_fb_new(int frame_buffer_id);

void vout_fb_free(vout_fb_t *vout_fb);

vout_fb_properties_t *vout_fb_get_properties(vout_fb_t *vout_fb);

const vout_fb_area_buffer_t *vout_fb_current_buffer(vout_fb_t *vout_fb);

int vout_fb_refresh(vout_fb_t *vout_fb);


#ifdef __cplusplus
}
#endif

#endif
