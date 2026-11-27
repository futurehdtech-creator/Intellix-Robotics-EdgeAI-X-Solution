/*******************************************************************************
 * ea_io_audio.h
 *
 * History:
 *  2024/07/03  - [Yang Cao] created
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

#ifndef _EA_AUDIO_H_
#define _EA_AUDIO_H_

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

/*
 * The enumeration of audio format.
*/
typedef enum ea_io_audio_format_e {
	EA_IO_AUDIO_FORMAT_S8 = 0,
	EA_IO_AUDIO_FORMAT_U8 = 1,
	EA_IO_AUDIO_FORMAT_S16 = 2,
	EA_IO_AUDIO_FORMAT_U16 = 3,
	EA_IO_AUDIO_FORMAT_S32 = 4,
	EA_IO_AUDIO_FORMAT_U32 = 5,
	EA_IO_AUDIO_FORMAT_LAST = EA_IO_AUDIO_FORMAT_U32,
} ea_io_audio_format_t;

/*
 * The enumeration of audio type.
 */
typedef enum ea_io_audio_type_e {
	EA_IO_AUDIO_TYPE_CAPTURE = 0,
	EA_IO_AUDIO_TYPE_PLAYBACK = 1,
} ea_io_audio_type_t;

typedef struct ea_io_audio_params_s {
	uint32_t sample_rate;                  /*!< The sample rate of audio. */
	int channels;                          /*!< The channel number of audio. */
	ea_io_audio_format_t format;           /*!< The format of audio. */
	const char *device_name;               /*!< The name of audio device. */
} ea_io_audio_params_t;

typedef struct ea_io_audio_s ea_io_audio_t;

/*! @} */ // End of eazyai-io-helper

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * Init an audio device.
 *
 * @param params The parameters for creating an audio device.
 * @param type The stream type of audio.
 * @return ea_io_audio_t A pointer to represent the audio device.
 */
AMBA_API ea_io_audio_t *ea_io_audio_init(ea_io_audio_params_t *params, ea_io_audio_type_t type);

/*!
 * The function of capturing audio data from audio device.
 *
 * @param audio A pointer to represent the audio device.
 * @param buf A pointer to represent the buffer of holding audio data.
 * @param len The size of capturing audio data in bytes.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_audio_capture(ea_io_audio_t *audio, int8_t *buf, int len);

/*!
 * The function of playback on audio device.
 *
 * @param audio A pointer to represent the audio device.
 * @param buf A pointer to represent the buffer of audio data.
 * @param len The size of audio data in bytes.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_audio_playback(ea_io_audio_t *audio, int8_t *buf, int len);

/*!
 * The function to pause or resume audio stream.
 *
 * @param audio A pointer to represent the audio device.
 * @param enable Pause or resume audio stream.
 *
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
*/
AMBA_API int ea_io_audio_pause(ea_io_audio_t *audio, int enable);

/*!
 * Deinit an audio device.
 *
 * @param audio A pointer to represent the audio device.
 */
AMBA_API void ea_io_audio_deinit(ea_io_audio_t *audio);
/*! @} */ // End of eazyai-io-details

#ifdef __cplusplus
}
#endif

#endif
