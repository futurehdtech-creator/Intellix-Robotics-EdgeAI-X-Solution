/*******************************************************************************
 * neon_cosine_distance_quadratic_m16.S
 *
 * History:
 *    2017/05/12 - [Zhi He] create file
 *
 * Copyright (c) 2015 Ambarella International LP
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

.text

//armv8 register allocation
//0-7 arg, 9 -15 er, 19 -29 ee
//8, 16 -18, 29 -30 special
//0-7 arg, 8 - 15 ee, 16 - 31 er

#define D_INPUT0                x0
#define D_INPUT1                x1
#define D_NUM                   w2
#define D_CNT                   w3

#define D0_0         v0
#define D0_1         v1
#define D0_2         v2
#define D0_3         v3

#define D1_0         v4
#define D1_1         v5
#define D1_2         v6
#define D1_3         v7

#define DACC_SUM0_0         v16
#define DACC_SUM0_1         v17
#define DACC_SUM0_2         v18
#define DACC_SUM0_3         v19

#define DACC_SUM1_0         v20
#define DACC_SUM1_1         v21
#define DACC_SUM1_2         v22
#define DACC_SUM1_3         v23

#define DACC_SUM2_0         v24
#define DACC_SUM2_1         v25
#define DACC_SUM2_2         v26
#define DACC_SUM2_3         v27

#define DF_0         s0
#define DF_1         s1
#define DF_2         s2
#define DF_3         s3

    .global asm_neon_consine_distance_float_m16
    .type   asm_neon_consine_distance_float_m16, %function
asm_neon_consine_distance_float_m16:

    lsr D_CNT, D_NUM, #4

    ld1 {D0_0.4s, D0_1.4s, D0_2.4s, D0_3.4s}, [D_INPUT0], #64
    ld1 {D1_0.4s, D1_1.4s, D1_2.4s, D1_3.4s}, [D_INPUT1], #64

    fmul DACC_SUM0_0.4s, D0_0.4s, D0_0.4s
    fmul DACC_SUM0_1.4s, D0_1.4s, D0_1.4s
    fmul DACC_SUM0_2.4s, D0_2.4s, D0_2.4s
    fmul DACC_SUM0_3.4s, D0_3.4s, D0_3.4s

    fmul DACC_SUM1_0.4s, D1_0.4s, D1_0.4s
    fmul DACC_SUM1_1.4s, D1_1.4s, D1_1.4s
    fmul DACC_SUM1_2.4s, D1_2.4s, D1_2.4s
    fmul DACC_SUM1_3.4s, D1_3.4s, D1_3.4s

    fmul DACC_SUM2_0.4s, D0_0.4s, D1_0.4s
    fmul DACC_SUM2_1.4s, D0_1.4s, D1_1.4s
    fmul DACC_SUM2_2.4s, D0_2.4s, D1_2.4s
    fmul DACC_SUM2_3.4s, D0_3.4s, D1_3.4s

    subs D_CNT, D_CNT, #1
    beq 2f

1:
    ld1 {D0_0.4s, D0_1.4s, D0_2.4s, D0_3.4s}, [D_INPUT0], #64
    ld1 {D1_0.4s, D1_1.4s, D1_2.4s, D1_3.4s}, [D_INPUT1], #64

    fmla DACC_SUM0_0.4s, D0_0.4s, D0_0.4s
    fmla DACC_SUM0_1.4s, D0_1.4s, D0_1.4s
    fmla DACC_SUM0_2.4s, D0_2.4s, D0_2.4s
    fmla DACC_SUM0_3.4s, D0_3.4s, D0_3.4s

    fmla DACC_SUM1_0.4s, D1_0.4s, D1_0.4s
    fmla DACC_SUM1_1.4s, D1_1.4s, D1_1.4s
    fmla DACC_SUM1_2.4s, D1_2.4s, D1_2.4s
    fmla DACC_SUM1_3.4s, D1_3.4s, D1_3.4s

    fmla DACC_SUM2_0.4s, D0_0.4s, D1_0.4s
    fmla DACC_SUM2_1.4s, D0_1.4s, D1_1.4s
    fmla DACC_SUM2_2.4s, D0_2.4s, D1_2.4s
    fmla DACC_SUM2_3.4s, D0_3.4s, D1_3.4s

    subs D_CNT, D_CNT, #1
    bgt 1b

2:
    fadd DACC_SUM0_0.4s, DACC_SUM0_0.4s, DACC_SUM0_1.4s
    fadd DACC_SUM1_0.4s, DACC_SUM1_0.4s, DACC_SUM1_1.4s
    fadd DACC_SUM2_0.4s, DACC_SUM2_0.4s, DACC_SUM2_1.4s
    fadd DACC_SUM0_2.4s, DACC_SUM0_2.4s, DACC_SUM0_3.4s
    fadd DACC_SUM1_2.4s, DACC_SUM1_2.4s, DACC_SUM1_3.4s
    fadd DACC_SUM2_2.4s, DACC_SUM2_2.4s, DACC_SUM2_3.4s
    fadd DACC_SUM0_0.4s, DACC_SUM0_0.4s, DACC_SUM0_2.4s
    fadd DACC_SUM1_0.4s, DACC_SUM1_0.4s, DACC_SUM1_2.4s
    fadd DACC_SUM2_0.4s, DACC_SUM2_0.4s, DACC_SUM2_2.4s

    faddp DACC_SUM0_0.4s, DACC_SUM0_0.4s, DACC_SUM0_0.4s
    faddp DACC_SUM1_0.4s, DACC_SUM1_0.4s, DACC_SUM1_0.4s
    faddp DACC_SUM2_0.4s, DACC_SUM2_0.4s, DACC_SUM2_0.4s

    faddp D0_1.4s, DACC_SUM0_0.4s, DACC_SUM0_0.4s
    faddp D0_2.4s, DACC_SUM1_0.4s, DACC_SUM1_0.4s
    faddp D0_0.4s, DACC_SUM2_0.4s, DACC_SUM2_0.4s

    fmov DF_3, WZR
    fmax DF_0, DF_0, DF_3

    fmul DF_0, DF_0, DF_0

    fmul DF_1, DF_1, DF_2
    fdiv DF_0, DF_0, DF_1

    ret


