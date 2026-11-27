/*******************************************************************************
 * ea_io_audio.c
 *
 * History:
 *  2024/07/03  - [Yang Cao] created
 *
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

#include <alsa/asoundlib.h>

#include "eazyai.h"
#include "ea_io_audio.h"

#define EA_AUDIO_BUFFER_TIME (500000)

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

struct ea_io_audio_s {
	snd_pcm_t *pcm;
	uint32_t bytes_per_frame;
	ea_io_audio_params_t params;
	unsigned int buffer_time;
	unsigned int period_time;
	snd_pcm_uframes_t period_frames;
	int can_pause;
	ea_io_audio_type_t type;
};


static int ea_io_audio_set_params(ea_io_audio_t *audio)
{
	int rval = 0;

	snd_pcm_hw_params_t *hw_params = NULL;
	snd_pcm_sw_params_t *sw_params = NULL;
	snd_pcm_format_t format;

	snd_pcm_uframes_t period_size = 0;
	snd_pcm_uframes_t buffer_size = 0;

	do {
		RVAL_ASSERT(audio != NULL);
		snd_pcm_hw_params_alloca(&hw_params);
		rval = snd_pcm_hw_params_any(audio->pcm, hw_params);
		if (rval < 0) {
			EA_LOG_ERROR("Get hardware configuration failed.\n");
			break;
		}

		switch(audio->params.format) {
		case EA_IO_AUDIO_FORMAT_S8:
			format = SND_PCM_FORMAT_U8;
			break;
		case EA_IO_AUDIO_FORMAT_U8:
			format = SND_PCM_FORMAT_S8;
			break;
		case EA_IO_AUDIO_FORMAT_S16:
			format = SND_PCM_FORMAT_S16;
			break;
		case EA_IO_AUDIO_FORMAT_U16:
			format = SND_PCM_FORMAT_U16;
			break;
		case EA_IO_AUDIO_FORMAT_S32:
			format = SND_PCM_FORMAT_S32;
			break;
		case EA_IO_AUDIO_FORMAT_U32:
			format = SND_PCM_FORMAT_U32;
			break;
		default:
			EA_LOG_ERROR("No support for format %d\n", audio->params.format);
			rval = -1;
			break;
		}

		RVAL_BREAK();

		rval = snd_pcm_hw_params_set_access(audio->pcm, hw_params, SND_PCM_ACCESS_RW_INTERLEAVED);
		if (rval < 0) {
			EA_LOG_ERROR("Set access failed.\n");
			break;
		}

		rval = snd_pcm_hw_params_set_format(audio->pcm, hw_params, format);
		if (rval < 0) {
			EA_LOG_ERROR("Set format failed.\n");
			break;
		}

		rval = snd_pcm_hw_params_set_channels(audio->pcm, hw_params, audio->params.channels);
		if (rval < 0) {
			EA_LOG_ERROR("Set channels failed.\n");
			break;
		}

		rval = snd_pcm_hw_params_set_rate_near(audio->pcm, hw_params, &(audio->params.sample_rate), NULL);
		if (rval < 0) {
			EA_LOG_ERROR("Set sample rate failed.\n");
			break;
		}

		rval = snd_pcm_hw_params_get_buffer_time_max(hw_params, &audio->buffer_time, 0);
		if (rval < 0) {
			EA_LOG_ERROR("Get buffer time failed.\n");
			break;
		}
		if (audio->buffer_time > 500000) {
			audio->buffer_time = 500000;
		}

		audio->period_time = audio->buffer_time / 4;
		if (audio->period_time > 0) {
			rval = snd_pcm_hw_params_set_period_time_near(audio->pcm, hw_params, &audio->period_time ,0);
			if (rval < 0) {
				EA_LOG_ERROR("Set period time failed.\n");
				break;
			}
		} else {
			rval = snd_pcm_hw_params_set_period_size_near(audio->pcm, hw_params, &audio->period_frames, 0);
			if (rval < 0) {
				EA_LOG_ERROR("Set period size failed.\n");
				break;
			}
		}

		audio->can_pause = snd_pcm_hw_params_can_pause(hw_params);

		rval = snd_pcm_hw_params(audio->pcm, hw_params);
		if (rval < 0) {
			EA_LOG_ERROR("Set hardware params failed.\n");
			break;
		}

		snd_pcm_hw_params_get_period_size(hw_params, &period_size, 0);
		snd_pcm_hw_params_get_buffer_size(hw_params, &buffer_size);
		if (period_size == buffer_size) {
			rval = -1;
			EA_LOG_ERROR("Period size %ld cannot equal to buffer size %ld.\n", period_size, buffer_size);
			break;
		}

		snd_pcm_sw_params_alloca(&sw_params);
		rval = snd_pcm_sw_params_current(audio->pcm, sw_params);
		if (rval < 0) {
			EA_LOG_ERROR("Get software params failed.\n");
			break;
		}

		rval = snd_pcm_sw_params_set_avail_min(audio->pcm, sw_params, period_size);
		if (rval < 0) {
			EA_LOG_ERROR("Set available min failed.\n");
			break;
		}

		rval = snd_pcm_sw_params_set_start_threshold(audio->pcm, sw_params, 1);
		if (rval < 0) {
			EA_LOG_ERROR("Set start threshold failed.\n");
			break;
		}

		rval = snd_pcm_sw_params_set_stop_threshold(audio->pcm, sw_params, buffer_size);
		if (rval < 0) {
			EA_LOG_ERROR("Set stop threshold failed.\n");\
			break;
		}

		rval = snd_pcm_sw_params(audio->pcm, sw_params);
		if (rval < 0) {
			EA_LOG_ERROR("Set software params failed.\n");
			break;
		}
		rval = snd_pcm_prepare(audio->pcm);
		if (rval < 0) {
			EA_LOG_ERROR("snd pcm prepare failed.\n");
			break;
		}
		audio->bytes_per_frame = snd_pcm_format_physical_width(format) * audio->params.channels / 8;
		rval = snd_pcm_start(audio->pcm);
		if (rval < 0) {
			EA_LOG_ERROR("snd pcm start failed.\n");
			break;
		}
	} while (0);

	return rval;
}

ea_io_audio_t *ea_io_audio_init(ea_io_audio_params_t *params, ea_io_audio_type_t type)
{
	int rval = 0;

	ea_io_audio_t *audio = NULL;

	do {
		RVAL_ASSERT(params != NULL);
		RVAL_ASSERT(params->sample_rate >= 2000 &&
					params->sample_rate <= 768000);
		RVAL_ASSERT(params->format >= EA_IO_AUDIO_FORMAT_S8 &&
					params->format <= EA_IO_AUDIO_FORMAT_LAST);

		audio = (ea_io_audio_t *)malloc(sizeof(ea_io_audio_t));
		RVAL_ASSERT(audio != NULL);
		memset(audio, 0, sizeof(*audio));
		audio->type = type;
		memcpy(&audio->params, params, sizeof(*params));

		if (type == EA_IO_AUDIO_TYPE_CAPTURE) {
			RVAL_OK(snd_pcm_open(&audio->pcm, params->device_name, SND_PCM_STREAM_CAPTURE, SND_PCM_NONBLOCK));
		} else if (type == EA_IO_AUDIO_TYPE_PLAYBACK) {
			RVAL_OK(snd_pcm_open(&audio->pcm, params->device_name, SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK));
		} else {
			EA_LOG_ERROR("the type of audio is invalid.\n");
			rval = -1;
			break;
		}

		RVAL_OK(ea_io_audio_set_params(audio));
	} while (0);

	if (rval < 0) {
		if (audio != NULL) {
			if (audio->pcm != NULL) {
				snd_pcm_close(audio->pcm);
				audio->pcm = NULL;
			}

			free(audio);
			audio = NULL;
		}
	}

	return audio;
}

int ea_io_audio_capture(ea_io_audio_t *audio, int8_t *buf, int len)
{
	int rval = 0;
	snd_pcm_sframes_t total_frames = 0;
	snd_pcm_sframes_t rc;
	int count = 0;

	do {
		RVAL_ASSERT(audio != NULL);
		RVAL_ASSERT(buf != NULL);
		RVAL_ASSERT((len % audio->bytes_per_frame) == 0);
		total_frames = len / audio->bytes_per_frame;

		while (total_frames > 0) {
			rc = snd_pcm_readi(audio->pcm, buf, total_frames);
			if (rc < 0) {
				if (rc == -EAGAIN) {
					snd_pcm_wait(audio->pcm, 100);
				} else {
					rval = -1;
					EA_LOG_ERROR("Capture data failed. rc = %ld\n", rc);
					break;
				}
			} else {
				buf += rc * audio->bytes_per_frame;
				count += rc * audio->bytes_per_frame;
				total_frames -= rc;
			}
		}
		RVAL_ASSERT(count == len);
	} while (0);

	return rval;
}

int ea_io_audio_pause(ea_io_audio_t *audio, int enable)
{
	int rval = 0;

	do {
		RVAL_ASSERT(audio != NULL);
		if (audio->can_pause == 1) {
			RVAL_OK(snd_pcm_pause(audio->pcm, !!enable));
		} else {
			if (!!enable) {
				RVAL_OK(snd_pcm_drop(audio->pcm))
			} else {
				RVAL_OK(snd_pcm_prepare(audio->pcm))
			}
		}
	} while (0);

	return rval;
}

int ea_io_audio_playback(ea_io_audio_t *audio, int8_t *buf, int len)
{
	int rval = 0;
	snd_pcm_sframes_t total_frames = 0;
	snd_pcm_sframes_t rc;
	int count = 0;

	do {
		RVAL_ASSERT(audio != NULL);
		RVAL_ASSERT(buf != NULL);
		RVAL_ASSERT((len % audio->bytes_per_frame) == 0);
		total_frames = len / audio->bytes_per_frame;

		while (total_frames > 0) {
			rc = snd_pcm_writei(audio->pcm, buf, total_frames);
			if (rc < 0) {
				if (rc == -EAGAIN) {
					snd_pcm_wait(audio->pcm, 100);
				} else {
					rval = -1;
					EA_LOG_ERROR("Capture data failed. rc = %ld\n", rc);
					break;
				}
			} else {
				buf += rc * audio->bytes_per_frame;
				count += rc * audio->bytes_per_frame;
				total_frames -= rc;
			}
		}
		RVAL_ASSERT(count == len);
	} while (0);

	return rval;
}

void ea_io_audio_deinit(ea_io_audio_t *audio)
{
	if (audio != NULL) {
		if (audio->pcm != NULL) {
			snd_pcm_close(audio->pcm);
			audio->pcm = NULL;
		}
		free(audio);
	}
}
