/*******************************************************************************
 * ea_io_image.h
 *
 * History:
 *  2023/11/02  - [Junshuai ZHU] created
 *  2024/07/03  - [Yang Cao] modified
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

#ifndef _EA_IMAGE_H_
#define _EA_IMAGE_H_

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

#define EA_IO_MAX_FILENAME_LENGTH    (255) // From limits.h
#define EA_IO_MAX_PATH_LENGTH    (4096) // From limits.h

/*! @} */ // End of eazyai-io-helper

// ------------------- Image resource related APIs -------------------

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * Get the image from file path.
 *
 * @param path A pointer to represents image file path.
 * @return ea_tensor_t * ::ea_tensor_t: OK, NULL: Error. The image tensor is in BGR color format. (ex, BBBBGGGGRRRR)
 */
AMBA_API ea_tensor_t *ea_io_get_tensor_from_image(const char *path);

/*!
 * Release the image tensor.
 *
 * @param src A poiner to represent image ea_tensor.
 */
AMBA_API void ea_io_release_tensor_from_image(ea_tensor_t *src);

typedef struct ea_io_canvas_s ea_io_canvas_t;

/*!
 * Init image resource from canvas.
 *
 * @param canvas_id Canvas id.
 * @return ea_io_canvas_t * ::ea_io_canvas_t.
 */
AMBA_API ea_io_canvas_t *ea_io_canvas_init(unsigned long canvas_id);

/*!
 * Release image resource from canvas.
 *
 * @param canvas ::ea_io_canvas_t: OK, NULL: Fail.
 */
AMBA_API void ea_io_canvas_deinit(ea_io_canvas_t *canvas);

/*!
 * Get the image from file path.
 *
 * @param canvas A pointer of the inited canvas.
 * @return ea_tensor_t * ::ea_tensor_t: OK, NULL: Error. The image tensor is in YUV_NV12 color format. (ex, YYYYUUVV)
 */
AMBA_API ea_tensor_t *ea_io_get_tensor_from_canvas(ea_io_canvas_t *canvas);

/*!
 * Release the tensor gotten from canvas.
 *
 * @param canvas A pointer of ea_io_canvas_t allocated.
 * @return int ::ea_tensor_t: OK, NULL: Error
 */
AMBA_API int ea_io_release_tensor_from_canvas(ea_io_canvas_t *canvas);

/*! @} */ // End of eazyai-io-details


// ------------------- Image processing related APIs -------------------

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

typedef struct ea_io_image_preprocess_s {
	ea_tensor_color_mode_t src_color;
	ea_tensor_color_mode_t dst_color;
	uint8_t crop_to_square;
	ea_device_t device;
} ea_io_image_preprocess_t;

/*! @} */ // End of eazyai-io-details

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * Processing the src image tensor, including resizing, crop_to_square and color converting.
 * The dst tensor should be allocated in the app side.
 * The resize feature is related to the src shape and the dst shape.
 * The color converting is related to the "src_color" and the "dst_color" of the ::ea_io_image_preprocess_t.
 * The crop feature is related to the "crop_to_square" field of the ::ea_io_image_preprocess_t.
 *
 * Attention: As ::EA_COLOR_RGB2YUV_NV12 and ::EA_COLOR_BGR2YUV_NV12 are not supported by CV28 ::EA_VP platform,
 * ::ea_io_image_preprocess can not support these transform neither. To do these transform on CV28, users can use ::EA_CPU as device for params instead.
 *
 * @param src A pointer of source tensor.
 * @param dst A pointer of destination tensor.
 * @param params A pointer of image processing parameter.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_image_preprocess(ea_tensor_t *src, ea_tensor_t *dst,
	ea_io_image_preprocess_t *params);

/*! @} */ // End of eazyai-io-details

// ------------------- OSD related APIs -------------------

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

typedef struct ea_io_bbox_s {
	float xmin;
	float ymin;
	float xmax;
	float ymax;
} ea_io_bbox_t;

typedef struct ea_io_draw_param_s {
	ea_tensor_color_mode_t img_color_type;
	int line_color;
	int thickness;
	const char *save_path;
	ea_device_t device;
} ea_io_draw_param_t;

/*! @} */ // End of eazyai-io-details

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * Set the color table of the OSD. This function MUST be called before the calling to ::ea_io_send_mask_via_osd.
 *
 * @param display A point of display.
 * @param alpha Number for transparency.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_set_osd_color_table(ea_display_t *display, uint8_t alpha);

/*!
 * Draw box to image tensor and save to image file.
 *
 * @param image A pointer of image tensor.
 * @param box_num The box number to draw.
 * @param bbox A pointer of represent bbox.
 * @param param A pointer of the ::ea_io_draw_param_t param that defines the color, thickness of the box, etc.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_draw_box_opencv(ea_tensor_t *image, uint32_t box_num, ea_io_bbox_t *bbox,
	ea_io_draw_param_t *param);

/*! @} */ // End of eazyai-io-details

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

typedef struct ea_io_show_mask_params_s {
	ea_tensor_t *mask;
	uint8_t clean_256_osd;
	uint8_t alpha;
	uint8_t is_normalized;  /* Whether the mask is normalized to 0~1 */
	uint32_t class_num;
	uint8_t binarization;  /* Let the mask be 0 or 1 */
	float binarization_thres;  /* Value larger than thres will be osd_color_idx */
	uint32_t osd_color_idx; /* Specify the color idx for binary = 1 mask*/
	ea_tensor_color_mode_t img_color_type;
	uint32_t dsp_pts;  /* For no-EFM stream, specify the overlay sync dts. For EFM stream, this param MUST be 0. */
	int transparent_idx;

	uint8_t crop_to_square;
	int box_color;
	int thickness;
} ea_io_show_mask_params_t;

/*! @} */ // End of eazyai-io-helper

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * Show 256 color mask via image file.
 *
 * @param image A pointer of image tensor.
 * @param path Image file path string.
 * @param param A pointer of the ::ea_io_show_mask_params_t param that defines the target mask to show, alpha of the mask, etc.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_send_mask_via_image(ea_tensor_t *image, const char *path,
	ea_io_show_mask_params_t *param);

/*!
 * Show 256 color mask via OSD. This function MUST be called after the calling to ::ea_io_send_mask_via_osd.
 *
 * @param display A pointer of display.
 * @param param A pointer ::ea_io_show_mask_params_t of param that defines the target mask to show, alpha of the mask, etc.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_send_mask_via_osd(ea_display_t *display, ea_io_show_mask_params_t *param);

/*! @} */ // End of eazyai-io-details

// ------------------- EFM related APIs -------------------

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

typedef struct ea_io_efm_params_s {
	ea_display_t *display;	/*!< Pointer to the display structure */
	const char *bg_path;	/*!< The background image to show after EFM is inited */
	uint8_t hold_frame;		/*!< Use hold frame feature to save sys resource if the EFM image doesn't need to be updated for each frame. For real-time frame-rate encoding, it is NOT suggested to use this hold frame feature, please set this var to 0. */
	int update_interval;	/*!< The time interval in ms between EFM update command. Set 0 to use self-adapted interval, set -1 for no interval. */
	uint32_t clip_frame_max_num;	/*!< The max frame number for showing video clip. */
	ea_device_t device;
} ea_io_efm_params_t;

typedef struct ea_io_efm_s ea_io_efm_t;

/*! @} */ // End of eazyai-io-helper

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * Init the EFM feature for the input ::ea_display_t display.
 *
 * ATTENTION: User should init display first and then init EFM
 * @param params A pointer of efm parameters.
 * @return ea_io_efm_t * ::ea_io_efm_t: OK, NULL: Error
 */
AMBA_API ea_io_efm_t *ea_io_init_efm(ea_io_efm_params_t *params);

/*!
 * Deinit the EFM feature.
 * ATTENTION: User should deinit EFM first and then deinit display
 *
 * @param ctx A pointer of ea_io_efm_t allocated.
 */
AMBA_API void ea_io_deinit_efm(ea_io_efm_t *ctx);

/*!
 * Set the image tensor to shown on EFM.
 * Attention: As ::EA_COLOR_RGB2YUV_NV12 and ::EA_COLOR_BGR2YUV_NV12 are not supported by CV28 ::EA_VP platform,
 * ::ea_io_set_efm_image can not support the transform from RGB/BGR to YUV_NV12 neither. To use EFM case on CV28, users can use ::EA_CPU as device for prep parameter instead.
 *
 * @param ctx A pointer of ea_io_efm_t allocated.
 * @param image A pointer of the target tensor to show
 * @param prep A pointer ::ea_io_image_preprocess_t, which defines the image processing for the input image tensor before sending to EFM.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_set_efm_image(ea_io_efm_t *ctx, ea_tensor_t *image, ea_io_image_preprocess_t *prep);

/*!
 * Set the image tensors representing a video clip to shown on EFM.
 * Attention: As ::EA_COLOR_RGB2YUV_NV12 and ::EA_COLOR_BGR2YUV_NV12 are not supported by CV28 ::EA_VP platform,
 * ::ea_io_set_efm_clip can not support the transform from RGB/BGR to YUV_NV12 neither. To use EFM case on CV28, users can use ::EA_CPU as device for prep parameter instead.
 *
 * @param ctx A pointer of ea_io_efm_t allocated.
 * @param frames A pointer of the target frame tensor array to show, this memory should be managed in the application side.
 * @param frame_num The frame number to show
 * @param prep A pointer ::ea_io_image_preprocess_t, which defines the image processing for the input image tensor before sending to EFM.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_set_efm_clip(ea_io_efm_t *ctx, ea_tensor_t **frames, uint32_t frame_num, ea_io_image_preprocess_t *prep);

/*!
 * Set the EFM run flag.
 *
 * @param ctx A pointer of ea_io_efm_t allocated.
 * @param run_flag Value flag to set.
 */
AMBA_API void ea_io_set_efm_run_flag(ea_io_efm_t *ctx, int run_flag);

/*! @} */ // End of eazyai-io-details

// ------------------- TEXT related APIs -------------------

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

enum ea_io_func_char_e {
	EA_IO_READABLE_CHAR = 0,
	EA_IO_F1 = 1,
	EA_IO_F2 = 2,
	EA_IO_F3 = 3,
	EA_IO_F4 = 4,
	EA_IO_F5 = 5,
	EA_IO_F6 = 6,
	EA_IO_F7 = 7,
	EA_IO_F8 = 8,
	EA_IO_F9 = 9,
	EA_IO_F10 = 10,
	EA_IO_F11 = 11,  // Not suggested to use this button in Lychee system
	EA_IO_F12 = 12,
	EA_IO_BACKSPACE = 13,
	EA_IO_ENTER = 14,
	EA_IO_EOS = 15,
	EA_IO_FUNC_CHAR_NUM,
	EA_IO_UNKNOWN_CHAR = 0xFFFF,
};

typedef enum ea_io_func_char_e ea_io_func_char_t;

/*! @} */ // End of eazyai-io-helper

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * Get the char from terminal, including F1~F12, backspace, enter and ordinary readable chars.
 *
 * @param out A pointer of the output char. Return 0 for functional char,
 * @return enum ::ea_io_func_char_e. It's an enum which indicate whether a char is a functional char.
 */
AMBA_API ea_io_func_char_t ea_io_get_char_from_terminal(char *out);

/*!
 * Get the char from terminal with non-blocking read from stdin, including F1~F12, backspace, enter and ordinary readable chars.
 * It returns '\0'(same as 0) immediatley, if there is no available input char in the stdin buffer.
 *
 * @param out A pointer of the output char. Return 0 for functional char,
 * @return enum ::ea_io_func_char_e. It's an enum which indicate whether a char is a functional char.
 */
AMBA_API ea_io_func_char_t ea_io_get_char_from_terminal_non_block(char *out);

#define EA_IO_UTF8_MAX_LEN (4)

typedef struct ea_io_utf8_params_s {
	char out[EA_IO_UTF8_MAX_LEN];	/*!< The buffer to store the output UTF8 character */
	uint8_t out_len;				/*!< The byte length of the output UTF8 character. */
	ea_io_func_char_e char_type;	/*!< The type of the output character.*/
} ea_io_utf8_params_t;

/*!
 * Get the utf8-4 chars from terminal, including F1~F12, backspace, enter and UTF-8_4 readable chars.
 * For more info: https://www.unicode.org/faq/utf_bom.html#UTF8
 * @param param An output pointer of type ::ea_io_utf8_params_t. Return out buffer as 0 for functional char.
 * @return enum ::ea_io_func_char_e. It's an enum which indicate whether a char is a functional char.
 */
AMBA_API ea_io_func_char_t ea_io_get_utf8_4_from_terminal(ea_io_utf8_params_t *param);

/*!
 * Get the readable text from terminal.
 *
 * @param txt_buf The input buffer for text storing.
 * @param buf_len Length of the input buffer.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_get_txt_from_terminal(char* txt_buf, uint32_t buf_len);

/*! @} */ // End of eazyai-io-details

/*!
 * @addtogroup eazyai-io-helper
 * @{
 */

// text_color includes 0: def, 30: black, 31: red, 32: green, 33: yellow, 34: blue, 35: purple, 36: cyan, 37: white
// bg_color includes 0: def, 40: black, 41: red, 42: green, 43: yellow, 44: blue, 45: purple, 46: cyan, 47: white
// style includes 0: def, 1: bold 2: dimmed 3: italic 4: underline, 7: reverse 9. strikethrough (Maybe not supported by some terminal)
typedef struct ea_io_terminal_text_s {
	uint8_t text_color;
	uint8_t bg_color;
	uint8_t style;
} ea_io_terminal_text_t;

/*!
 * @addtogroup eazyai-io-details
 * @{
 */

/*!
 * Search the image filename from the target folder. It recognizes the extensions that supported by openCV,
   including "jpeg", "jpg", "png", "bmp", "jpe", "dib", "jp2", "webp", "pbm", "pgm", "ppm", "sr", "ras", "tiff", "tif".
 *
 * @param string The target folder path.
 * @param uint32_t The maximum number of filename to look for. -1 to get all filenames.
 * @param string_array The output buffer for filenames, this memory should be managed in the application side,
 * each array element should be at least of size ::EA_IO_MAX_FILENAME_LENGTH. The output filenames are in alphabet order.
 * @param out_file_num The found filename number.
 * @param user_extension The target file extension, not sensitive to upper or lower case, and can be set as NULL to search all image type.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_get_image_names_from_folder(char *folderpath, uint32_t max_num, char **out_filenames, uint32_t *out_file_num, char *user_extension);

/*!
 * Generate gride image for image tensor array. Attention: sub-images should be in the same color space.
 *
 * @param images Source image tensor arrays.
 * @param num Number of the source images. Support 1 ~ 9.
 * @param out_image The generated gride image tensor, the memory should be managed in the app side.
 * @param param A pointer ::ea_io_image_preprocess_t, which defines the image processing for the input tensor array.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_generate_image_gride_from_tensor(ea_tensor_t **images, uint32_t num,
	ea_tensor_t *out_image, ea_io_image_preprocess_t *param);

/*!
 * Print text to stdout with text color background color and style.
 *
 * @param param A pointer which represents a text style structure. Can be NULL to use default value.
 * @param string_num Number of sub string.
 * @param ... Variable length char* array, the length of this array should equals to string_num.
 * ATTENTION: It's user's responsibility to ensure the input char or string is valid to print out.
 * @return int ::EA_SUCCESS: OK, ::EA_FAIL: Error
 */
AMBA_API int ea_io_send_text_via_terminal(ea_io_terminal_text_t *param, uint32_t string_num, ...);

/*! @} */ // End of eazyai-io-details
/*! @} */ // End of eazyai-io-helper

#ifdef __cplusplus
}
#endif

#endif
