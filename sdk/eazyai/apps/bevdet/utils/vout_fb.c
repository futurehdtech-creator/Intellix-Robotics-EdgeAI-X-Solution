/*!
 * @file vout_fb.c
 * @brief The implementation of EazyAI VOUT OSD (on VOUT screen display).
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

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <fcntl.h>

#include <eazyai.h>
#include "vout_fb.h"

#define VOUT_FB_MAX_AREA_NUM				(1)
#define MAX_VOUT_FRAME_BUFFER_NUM			(9)
#define VOUT_FB_TRANSPARENT_COLOR_INDEX		(0)	/*<! The color index used to clear the area buffers. */


EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);


struct vout_fb_s {
	int frame_buffer_id;
	int fd_frame_buffer;
	struct fb_var_screeninfo fb_var_screeninfo;
	struct fb_fix_screeninfo fb_fix_screeninfo;
	uint8_t *fb_mem;
	int area_num;
	vout_fb_area_buffer_t area_current_buffer[VOUT_FB_MAX_AREA_NUM];
	vout_fb_properties_t properties;
	int cleared;
};

vout_fb_t *vout_fb_new(int frame_buffer_id)
{
	int rval = EA_SUCCESS;
	vout_fb_t *vout_fb = NULL;
	char fb_path[] = "/dev/fb0";

	do {
		EA_R_ASSERT(frame_buffer_id >= 0 && frame_buffer_id <= MAX_VOUT_FRAME_BUFFER_NUM);
		snprintf(fb_path, sizeof(fb_path), "/dev/fb%d", frame_buffer_id);

		vout_fb = (vout_fb_t *)malloc(sizeof(vout_fb_t));
		EA_R_ASSERT(vout_fb != NULL);
		memset(vout_fb, 0, sizeof(vout_fb_t));
		vout_fb->fd_frame_buffer = -1;
		vout_fb->frame_buffer_id = frame_buffer_id;
		vout_fb->area_num = 1;

		vout_fb->fd_frame_buffer = open(fb_path, O_RDWR);
		EA_R_ASSERT(vout_fb->fd_frame_buffer >= 0);

		EA_R_OK(ioctl(vout_fb->fd_frame_buffer, FBIOGET_VSCREENINFO, &vout_fb->fb_var_screeninfo));
		EA_R_OK(ioctl(vout_fb->fd_frame_buffer, FBIOGET_FSCREENINFO, &vout_fb->fb_fix_screeninfo));

		//EA_R_ASSERT(vout_fb->fb_var_screeninfo.bits_per_pixel == 16);	// only support CLUT 8BPP

		vout_fb->fb_mem = (uint8_t *)mmap(NULL, vout_fb->fb_fix_screeninfo.smem_len,
			PROT_WRITE, MAP_SHARED, vout_fb->fd_frame_buffer, 0);
		EA_R_ASSERT(vout_fb->fb_mem != NULL && vout_fb->fb_mem != MAP_FAILED);

		vout_fb->fb_var_screeninfo.yoffset = 0;
		memset(vout_fb->fb_mem, VOUT_FB_TRANSPARENT_COLOR_INDEX, vout_fb->fb_fix_screeninfo.smem_len);
		vout_fb->cleared = 1;
		EA_R_OK(ioctl(vout_fb->fd_frame_buffer, FBIOPAN_DISPLAY, &vout_fb->fb_var_screeninfo));

		//vout_fb->area_current_buffer[0].type = EA_OSD_AREA_BUFFER_TYPE_CLUT_8BPP;
		vout_fb->area_current_buffer[0].buf = vout_fb->fb_mem;
		vout_fb->area_current_buffer[0].width = vout_fb->fb_var_screeninfo.xres;
		vout_fb->area_current_buffer[0].height = vout_fb->fb_var_screeninfo.yres;
		vout_fb->area_current_buffer[0].pitch = vout_fb->fb_fix_screeninfo.line_length;

		vout_fb->properties.resolution_width = vout_fb->fb_var_screeninfo.xres;
		vout_fb->properties.resolution_height = vout_fb->fb_var_screeninfo.yres;
		vout_fb->properties.bits_per_pixel = vout_fb->fb_var_screeninfo.bits_per_pixel;
	} while (0);

	if (rval < 0) {
		if (vout_fb) {
			if (vout_fb->fd_frame_buffer >= 0) {
				close(vout_fb->fd_frame_buffer);
			}

			free(vout_fb);
			vout_fb = NULL;
		}
	}

	return vout_fb;
}

void vout_fb_free(vout_fb_t *vout_fb)
{
	if (vout_fb) {
		if (vout_fb->fd_frame_buffer >= 0) {
			if (vout_fb->fb_mem != NULL && vout_fb->fb_mem != MAP_FAILED) {
				memset(vout_fb->fb_mem, VOUT_FB_TRANSPARENT_COLOR_INDEX, vout_fb->fb_fix_screeninfo.smem_len);
				ioctl(vout_fb->fd_frame_buffer, FBIOPAN_DISPLAY, &vout_fb->fb_var_screeninfo);
				munmap(vout_fb->fb_mem, vout_fb->fb_fix_screeninfo.smem_len);
			}

			ioctl(vout_fb->fd_frame_buffer, FBIOBLANK, FB_BLANK_NORMAL);
			close(vout_fb->fd_frame_buffer);
		}

		free(vout_fb);
	}
}

vout_fb_properties_t *vout_fb_get_properties(vout_fb_t *vout_fb)
{
	int rval = EA_SUCCESS;
	vout_fb_properties_t *properties = NULL;

	do {
		EA_R_ASSERT(vout_fb != NULL);
		properties = &vout_fb->properties;
	} while (0);

	(void)rval;

	return properties;
}

const vout_fb_area_buffer_t *vout_fb_current_buffer(vout_fb_t *vout_fb)
{
	int rval = EA_SUCCESS;
	vout_fb_area_buffer_t *area_buffer = NULL;

	do {
		EA_R_ASSERT(vout_fb != NULL);
		area_buffer = &vout_fb->area_current_buffer[0];

		if (vout_fb->cleared == 0) {
			memset(vout_fb->area_current_buffer[0].buf, VOUT_FB_TRANSPARENT_COLOR_INDEX,
				vout_fb->fb_var_screeninfo.yres * vout_fb->fb_fix_screeninfo.line_length);
			vout_fb->cleared = 1;
		}

	} while (0);

	(void)rval;

	return area_buffer;
}

int vout_fb_refresh(vout_fb_t *vout_fb)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(vout_fb != NULL);
		EA_R_OK(ioctl(vout_fb->fd_frame_buffer, FBIOPAN_DISPLAY, &vout_fb->fb_var_screeninfo));

		if (vout_fb->fb_var_screeninfo.yoffset + vout_fb->fb_var_screeninfo.yres
			>= vout_fb->fb_var_screeninfo.yres_virtual) {
			vout_fb->fb_var_screeninfo.yoffset = 0;
		}
		else {
			vout_fb->fb_var_screeninfo.yoffset += vout_fb->fb_var_screeninfo.yres;
		}

		vout_fb->area_current_buffer[0].buf = vout_fb->fb_mem +
			vout_fb->fb_var_screeninfo.yoffset * vout_fb->fb_fix_screeninfo.line_length;
		vout_fb->cleared = 0;
	} while (0);

	return rval;
}
