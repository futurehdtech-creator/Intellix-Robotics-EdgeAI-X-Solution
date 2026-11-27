/*******************************************************************************
 * calc.h
 *
 * History:
 *  2019/10/30 - [Du You] create file
 *
 *  This file is interface of optimzation implementation of some Ambarella Smartcam algos.
 *  It's based on c/c++ version algos from Zhenwu and Richard Ren.
 *  This implementation might include multi-thread parallelize and SIMD optimization.
 *  Current supportted algos include caffe face lib from Zhenwu, and mtcnn lib from Richard.
 *
 * Copyright (C) 2019 Ambarella International LP
 *
 * This file and its contents ("Software") are protected by intellectual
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

#ifndef __CALC_H__
#define __CALC_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef int TInteger;
typedef float TFloat;
typedef int TSI32;
typedef short TSI16;
typedef signed char TSI8;
typedef unsigned int TUI32;
typedef unsigned short TUI16;
typedef unsigned char TUI8;
typedef unsigned short TFbinary16;

/*! @struct img_tool_similarity_transform_t
 *  @brief similarity transform context: the transform formular is
 *  x' = sc * x + ss * y + tx
 *  y' = sc * y - ss * x + ty
 *  @param tranform transform's context
 *  @param cur_dim current landmarks
 *  @param fixed_dim current landmarks
 */
typedef struct {
	TFloat sc, ss, tx, ty;
} img_tool_similarity_transform_t;

/*! @function img_tool_setup_similarity_transform_5
 *  @brief setup similarity transform, input are fixed landmark and current landmark
 *			each have five pairs of [x, y]
 *  @param tranform transform's context
 *  @param cur_dim current landmarks
 *  @param fixed_dim current landmarks
 */
void img_tool_setup_similarity_transform_5(img_tool_similarity_transform_t *tranform,
	TFloat *cur_dim, TFloat *fixed_dim);

/*! @function img_tool_similarity_transform
 *  @brief do similarity transform
 *  @param tranform transform's context
 *  @param input input buffer
 *  @param output output buffer
 *  @param input_width input width
 *  @param input_height input height
 *  @param output_width output width
 *  @param output_height output height
 */
void img_tool_similarity_transform(img_tool_similarity_transform_t *tranform,
	TFloat *input, TFloat *output,
	TInteger input_width, TInteger input_height,
	TInteger output_width, TInteger output_height);


/*! @function img_tool_similarity_transform
 *  @brief do similarity transform
 *  @param tranform transform's context
 *  @param input input buffer
 *  @param output output buffer
 *  @param input_width input width
 *  @param input_height input height
 *  @param output_width output width
 *  @param output_height output height
 *  @param input_pitch input pitch
 *  @param output_pitch output pitch
 */
void img_tool_similarity_transform_u8(img_tool_similarity_transform_t *tranform,
	TUI8 *input, TUI8 *output,
	TInteger input_width, TInteger input_height,
	TInteger output_width, TInteger output_height,
	TInteger input_pitch, TInteger output_pitch);


/*! @function cosine_similarity_quadratic
 *  @brief calculate quadratic of cosine similarity.
 *	 if user want cosine similarity, they can get sqrt(this result).
 *  @param vec_1: vector 1
 *  @param vec_2: vector 2
 *  @param vec_length: vector length
 */
TFloat cosine_similarity_quadratic(TFloat *vec_1, TFloat *vec_2, TInteger vec_length);

#ifdef __cplusplus
}
#endif

#endif
