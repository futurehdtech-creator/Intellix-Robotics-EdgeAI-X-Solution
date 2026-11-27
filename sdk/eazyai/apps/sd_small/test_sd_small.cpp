/*******************************************************************************
 * test_sd_small.cpp
 *
 * History:
 *  2024/10/09  - [Yang Cao] created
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

#include <opencv4/opencv2/imgproc.hpp>
#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <vector>
#include <string>
#include <fstream>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <getopt.h>
#include <dirent.h>
#include <ctype.h>
#include <eazyai.h>
#include <eazyai_io.h>
#include <opencv2/opencv.hpp>
#include <eazyai_inf.h>
using namespace std;
EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define ENCODER_INPUT_NAME "input_ids"
#define ENCODER_OUTPUT_NAME "2085"

#define UNET_INPUT_NAME_0 "sample"
#define UNET_INPUT_NAME_1 "encoder_hidden_states"
#define UNET_INPUT_NAME_2 "timestep"
#define UNET_OUTPUT_NAME "3638"

#define VAE_INPUT_NAME "latent_sample"
#define VAE_OUTPUT_NAME "893"

#define NO_ARG 0
#define HAS_ARG 1

#define OUT_JPE_FILE "out.jpg"

#define NEG_PROMPT_TEXT "(deformed iris, deformed pupils, semi-realistic, cgi, 3d, render, sketch, cartoon, drawing, anime:1.4), text, close up, cropped, out of frame, worst quality, low quality, jpeg artifacts, ugly, duplicate, morbid, mutilated, extra fingers, mutated hands, poorly drawn hands, poorly drawn face, mutation, deformed, blurry, dehydrated, bad anatomy, bad proportions, extra limbs, cloned face, disfigured, gross proportions, malformed limbs, missing arms, missing legs, extra arms, extra legs, fused fingers, too many fingers, long neck"

typedef struct live_params_s {
    const char *encoder_cavalry_bin;
    const char *unet_cavalry_bin;
    const char *vae_cavalry_bin;

    const char *encoder_input_name;
    const char *encoder_output_name;

    const char *unet_input_name[3];
    const char *unet_output_name;

    const char *vae_input_name;
    const char *vae_output_name;

    float beta_end;
    float beta_start;
    uint32_t max_timestep;
    uint32_t num_inf_timestep;
    float guidance_scale;
    char *vocab_path;
    const char *prompt;
    const char *neg_prompt;
    const char *jpg_file;
    long seed;
    int log_level;
} live_params_t;

typedef struct live_ctx_s {
    ea_sd_small_ctx_t *sd_small_ctx;
    live_params_t params;
    ea_io_clip_bpe_t bpe;
    ea_tensor_t *input;
    ea_tensor_t *image;
    uint32_t max_token_num;
} live_ctx_t;

live_ctx_t live_ctx;

enum numeric_short_options {
    SPECIFY_ENCODER_CAVALRY_PATH,
    SPECIFY_UNET_CAVALRY_PATH,
    SPECIFY_VAE_CAVALRY_PATH,
    SPECIFY_ENCODER_INPUT_NAME,
    SPECIFY_ENCODER_OUTPUT_NAME,
    SPECIFY_UNET_INPUT_NAME_0,
    SPECIFY_UNET_INPUT_NAME_1,
    SPECIFY_UNET_INPUT_NAME_2,
    SPECIFY_UNET_OUTPUT_NAME,
    SPECIFY_VAE_INPUT_NAME,
    SPECIFY_VAE_OUTPUT_NAME,
    SPECIFY_BETA_START,
    SPECIFY_BETA_END,
    SPECIFY_MAX_TIMESTEP,
    SPECIFY_NUM_INF_TIMESTEP,
    SPECIFY_VOCAB_PATH,
    SPECIFY_PROMPT,
    SPECIFY_NEG_PROMPT,
    SPECIFY_RANDNOM_SEED,
};

static struct option long_options[] = {
    {"enc_cavalry_bin", HAS_ARG, 0, SPECIFY_ENCODER_CAVALRY_PATH},
    {"unet_cavalry_bin", HAS_ARG, 0, SPECIFY_UNET_CAVALRY_PATH},
    {"vae_cavalry_bin", HAS_ARG, 0, SPECIFY_VAE_CAVALRY_PATH},
    {"input_ids", HAS_ARG, 0, SPECIFY_ENCODER_INPUT_NAME},
    {"enc_out", HAS_ARG, 0, SPECIFY_ENCODER_OUTPUT_NAME},
    {"sample", HAS_ARG, 0, SPECIFY_UNET_INPUT_NAME_0},
    {"timestep", HAS_ARG, 0, SPECIFY_UNET_INPUT_NAME_2},
    {"hidden_state", HAS_ARG, 0, SPECIFY_UNET_INPUT_NAME_1},
    {"unet_out", HAS_ARG, 0, SPECIFY_UNET_OUTPUT_NAME},
    {"vae_in", HAS_ARG, 0, SPECIFY_VAE_INPUT_NAME},
    {"vae_out", HAS_ARG, 0, SPECIFY_VAE_OUTPUT_NAME},
    {"beta_start", HAS_ARG, 0, SPECIFY_BETA_START},
    {"beta_end", HAS_ARG, 0, SPECIFY_BETA_END},
    {"max_timestep", HAS_ARG, 0, SPECIFY_MAX_TIMESTEP},
    {"steps", HAS_ARG, 0, SPECIFY_NUM_INF_TIMESTEP},
    {"vocab", HAS_ARG, 0, SPECIFY_VOCAB_PATH},
    {"prompt", HAS_ARG, 0, SPECIFY_PROMPT},
    {"neg_prompt", HAS_ARG, 0, SPECIFY_NEG_PROMPT},
    {"log", HAS_ARG, 0, 'l'},
    {"out", HAS_ARG, 0, 'o'},
    {"scale", HAS_ARG, 0, 's'},
    {"seed", HAS_ARG, 0, SPECIFY_RANDNOM_SEED},
    {0, 0, 0, 0},
};

static const char *short_options = "l:o:s:";

struct hint_s {
    const char *arg;
    const char *str;
};

static const struct hint_s hint[] = {
    {"", "\tSpecify the path of encoder cavalry binary."},
    {"", "\tSpecify the path of unet cavalry binary."},
    {"", "\tSpecify the path of vae cavalry binary."},
    {"", "\t\tSpecify input name of encoder model."},
    {"", "\t\tSpecify output name of encoder model."},
    {"", "\t\tSpecify the sample port name of unet model."},
    {"", "\t\tSpecify the timestep port name of unet model."},
    {"", "\tSpecify the hidden state port name of unet model."},
    {"", "\t\tSpecify the output name of unet model."},
    {"", "\t\tSpecify the input name of vae model."},
    {"", "\t\tSpecify the output name of vae model."},
    {"", "\t\tSpecify beta start."},
    {"", "\t\tSpecify beta end."},
    {"", "\tSpecify max timestep."},
    {"", "\t\tSpecify steps for inference."},
    {"", "\t\tSpecify vocab path."},
    {"", "\t\tSpecify prompt."},
    {"", "\t\tSpecify negative prompt."},
    {"", "\t\tSpecify log level."},
    {"", "\t\tSpecify the path of jpg file."},
    {"", "\t\tSpecify guidance scale."},
    {"", "\t\tSpecify the random seed, default uses system time as random seed."},
};

static void usage(void)
{
    printf("test_sd_small usage:\n");
    for (size_t i = 0; i < sizeof(long_options) / sizeof(long_options[0]) - 1; i++) {
        if (isalpha(long_options[i].val)) {
            printf("-%c ", long_options[i].val);
        } else {
            printf("   ");
        }
        printf("--%s", long_options[i].name);
        if (hint[i].arg[0] != 0)
            printf(" [%s]", hint[i].arg);
        printf("\t%s\n", hint[i].str);
    }
}

static int cv_env_init()
{
    int rval = 0;
    int features = 0;
    do {
        features = EA_ENV_ENABLE_CAVALRY
            | EA_ENV_ENABLE_VPROC
            | EA_ENV_ENABLE_NNCTRL;

        RVAL_OK(ea_env_open(features));
    } while(0);

    return rval;
}

void cv_env_deinit()
{
    ea_env_close();
}

static int parse_param(int argc, char **argv, live_params_t *params)
{
    int rval = 0;
    int ch;
    int option_index = 0;
    int value;
    float fvalue;
    long lvalue;

    do {
        opterr = 0;
        while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
            switch (ch) {
            case SPECIFY_ENCODER_CAVALRY_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of encoder cavalry binary is empty\n");
                    rval = -1;
                    break;
                }
                params->encoder_cavalry_bin = optarg;
                break;
            case SPECIFY_UNET_CAVALRY_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of unet cavalry binary is empty\n");
                    rval = -1;
                    break;
                }
                params->unet_cavalry_bin = optarg;
                break;
            case SPECIFY_VAE_CAVALRY_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of vae cavalry binary is empty\n");
                    rval = -1;
                    break;
                }
                params->vae_cavalry_bin = optarg;
                break;
            case SPECIFY_ENCODER_INPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("encoder input name is empty\n");
                    rval = -1;
                    break;
                }
                params->encoder_input_name = optarg;
                break;
            case SPECIFY_ENCODER_OUTPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("encoder output name is empty\n");
                    rval = -1;
                    break;
                }
                params->encoder_output_name = optarg;
                break;
            case SPECIFY_UNET_INPUT_NAME_0:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the first input name of unet is empty\n");
                    rval = -1;
                    break;
                }
                params->unet_input_name[0] = optarg;
                break;
            case SPECIFY_UNET_INPUT_NAME_1:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the second input name of unet is empty\n");
                    rval = -1;
                    break;
                }
                params->unet_input_name[1] = optarg;
                break;
            case SPECIFY_UNET_INPUT_NAME_2:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the third input name of unet is empty\n");
                    rval = -1;
                    break;
                }
                params->unet_input_name[2] = optarg;
                break;
            case SPECIFY_UNET_OUTPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the output name of unet is empty\n");
                    rval = -1;
                    break;
                }
                params->unet_output_name = optarg;
                break;
            case SPECIFY_VAE_INPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the input name of vae is empty.\n");
                    rval = -1;
                    break;
                }
                params->vae_input_name = optarg;
                break;
            case SPECIFY_VAE_OUTPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the output name of vae is empty.\n");
                    rval = -1;
                    break;
                }
                params->vae_output_name = optarg;
                break;
            case SPECIFY_BETA_END:
                fvalue = atof(optarg);
                if (fvalue < 0) {
                    printf("the value of beta_end parameter is invalid.\n");
                    rval = -1;
                    break;
                }
                params->beta_end = fvalue;
                break;
            case SPECIFY_BETA_START:
                fvalue = atof(optarg);
                if (fvalue < 0) {
                    printf("the value of beta_start parameter is invalid.\n");
                    rval = -1;
                    break;
                }
                params->beta_start = fvalue;
                break;
            case SPECIFY_MAX_TIMESTEP:
                value = atoi(optarg);
                if (value <= 0) {
                    printf("the value of the max timestep is invalid.\n");
                    rval = -1;
                    break;
                }
                params->max_timestep = value;
                break;
            case SPECIFY_NUM_INF_TIMESTEP:
                value = atoi(optarg);
                if (value <= 0) {
                    printf("the value of the number of inference timesteps is invalid.\n");
                    rval = -1;
                    break;
                }
                params->num_inf_timestep = value;
                break;
            case SPECIFY_VOCAB_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of vocab file is empty.\n");
                    rval = -1;
                    break;
                }
                params->vocab_path = optarg;
                break;
            case SPECIFY_PROMPT:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the prompt text is empty.\n");
                    rval = -1;
                    break;
                }
                params->prompt = optarg;
                break;

            case SPECIFY_NEG_PROMPT:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the negative prompt text is empty.\n");
                    rval = -1;
                    break;
                }
                params->neg_prompt = optarg;
                break;
            case 'l':
                params->log_level = atoi(optarg);
                if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
                    printf("log level is wrong, %d\n", params->log_level);
                    return -1;
                }
                break;
            case 'o':
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of jpg file is empty.\n");
                    rval = -1;
                    break;
                }
                params->jpg_file = optarg;
                break;
            case 's':
                fvalue = atof(optarg);
                if (fvalue < 0) {
                    printf("the value of scale is invalid.\n");
                    rval = -1;
                    break;
                }
                params->guidance_scale = fvalue;
                break;
            case SPECIFY_RANDNOM_SEED:
                lvalue = atol(optarg);
                if (lvalue < 0) {
                    printf("the value of seed is invalid, should be greater than or equal to 0.\n");
                    rval = -1;
                    break;
                }
                params->seed = lvalue;
                break;
            default:
                printf("unknown option found: %c\n", ch);
                rval = -1;
                break;
            }
        }
    } while (0);

    return rval;
}

static int init_param(int argc, char **argv, live_params_t *params)
{
    int rval = 0;

    memset(params, 0, sizeof(live_params_t));

    params->encoder_input_name = ENCODER_INPUT_NAME;
    params->encoder_output_name = ENCODER_OUTPUT_NAME;

    params->unet_input_name[0] = UNET_INPUT_NAME_0;
    params->unet_input_name[1] = UNET_INPUT_NAME_1;
    params->unet_input_name[2] = UNET_INPUT_NAME_2;
    params->unet_output_name = UNET_OUTPUT_NAME;

    params->vae_input_name = VAE_INPUT_NAME;
    params->vae_output_name = VAE_OUTPUT_NAME;

    params->max_timestep = 1000;
    params->num_inf_timestep = 10;
    params->beta_start = 0.00085f;
    params->beta_end = 0.012f;
    params->neg_prompt = NEG_PROMPT_TEXT;
    params->guidance_scale = 7.5;
    params->log_level = EA_LOG_LEVEL_NOTICE;
    params->jpg_file = OUT_JPE_FILE;
    params->seed = -1;

    do {
        if (argc < 2) {
            usage();
            exit(0);
        } else {
            rval = parse_param(argc, argv, params);
            if (rval < 0) {
                break;
            }
        }

        EA_LOG_SET_LOCAL(params->log_level);

    } while (0);

    return rval;
}

static int vocab_to_token_init(live_ctx_t *ctx)
{
    int rval = 0;
    int idx = 0;
    std::string s;
    std::ifstream infile;

    do {
        EA_R_ASSERT(ctx != NULL);
        EA_R_ASSERT(ctx->params.vocab_path != NULL);
        ctx->bpe.enable_adaptive_truncation = 1;
        ctx->bpe.enable_custom_padding = 1;
        ctx->bpe.padding_id = 49407;
        std::string tokenize(ctx->params.vocab_path);
        EA_LOG_DEBUG("The path of Vocab: %s\n", tokenize.c_str());

        infile.open(tokenize.data());
        if (!infile.good()) {
            EA_LOG_ERROR("Failed to open file.\n");
            rval = -1;
            break;
        }

        while (getline(infile, s)) {
            ctx->bpe.count++;
        }
        EA_LOG_DEBUG("The numbers of vocab root words: %d\n", ctx->bpe.count);

        ctx->bpe.bpe = (ea_io_clip_token_id_t *)malloc(ctx->bpe.count * sizeof(ea_io_clip_token_id_t));

        infile.clear();
        infile.seekg(0, std::ios::beg); // Move the file location pointer to the beginning of the file.

        while (getline(infile, s)) {
            ctx->bpe.bpe[idx].token = (char *)malloc((s.length() + 1) * sizeof(char));
            strcpy(ctx->bpe.bpe[idx].token, s.c_str());
            ctx->bpe.bpe[idx].token_id = idx;
            idx++;
        }
        infile.close();
        if (EA_LOG_GET_LOCAL() == EA_LOG_LEVEL_DEBUG) {
            for (int j = 0; j < ctx->bpe.count; j++) {
                printf("root: %s, token_id: %d, root length: %ld\n",
                        ctx->bpe.bpe[j].token, ctx->bpe.bpe[j].token_id, strlen(ctx->bpe.bpe[j].token));
            }
        }
    } while (0);

    if (rval < 0) {
        if (ctx) {
            if (ctx->bpe.bpe) {
                for (int i = 0; i < ctx->bpe.count; i++) {
                    free(ctx->bpe.bpe[i].token);
                    ctx->bpe.bpe[i].token = NULL;
                }
                free(ctx->bpe.bpe);
                ctx->bpe.bpe = NULL;
            }
        }
    }

    return rval;
}

static void vocab_to_token_deinit(live_ctx_t *ctx)
{
    int i = 0;

    if (ctx->bpe.bpe) {
        for (i = 0; i < ctx->bpe.count; i++) {
            free(ctx->bpe.bpe[i].token);
            ctx->bpe.bpe[i].token = NULL;
        }
        free(ctx->bpe.bpe);
        ctx->bpe.bpe = NULL;
    }
}

static int live_init(live_ctx_t *live_ctx)
{
    int rval = 0;
    live_params_t *params = &live_ctx->params;
    ea_sd_small_params_t sd_small_params;
    ea_sd_small_encoder_params_t encoder_params;
    ea_sd_small_unet_params_t unet_params;
    ea_sd_small_scheduler_params_t scheduler_params;
    ea_sd_small_vae_params_t vae_params;

    do {
        RVAL_OK(cv_env_init());
        memset(&encoder_params, 0, sizeof(encoder_params));
        memset(&unet_params, 0, sizeof(unet_params));
        memset(&scheduler_params, 0, sizeof(scheduler_params));
        memset(&vae_params, 0, sizeof(vae_params));

        RVAL_ASSERT(params->encoder_cavalry_bin != NULL);
        snprintf(encoder_params.model_path, EA_SD_SMALL_MAX_STR_LEN,
                "%s", params->encoder_cavalry_bin);
        encoder_params.input_name = params->encoder_input_name;
        encoder_params.output_name = params->encoder_output_name;

        RVAL_ASSERT(params->unet_cavalry_bin != NULL);
        snprintf(unet_params.model_path, EA_SD_SMALL_MAX_STR_LEN,
                "%s", params->unet_cavalry_bin);
        unet_params.input_name[0] = params->unet_input_name[0];
        unet_params.input_name[1] = params->unet_input_name[1];
        unet_params.input_name[2] = params->unet_input_name[2];
        unet_params.output_name = params->unet_output_name;
        unet_params.guidance_scale = params->guidance_scale;
        scheduler_params.beta_end = params->beta_end;
        scheduler_params.beta_start = params->beta_start;
        scheduler_params.max_num_timestep = params->max_timestep;
        scheduler_params.num_inf_timestep = params->num_inf_timestep;

        RVAL_ASSERT(params->vae_cavalry_bin != NULL);
        snprintf(vae_params.model_path, EA_SD_SMALL_MAX_STR_LEN,
                "%s", params->vae_cavalry_bin);
        vae_params.input_name = params->vae_input_name;
        vae_params.output_name = params->vae_output_name;

        sd_small_params.log_level = params->log_level;
        sd_small_params.encoder_params = &encoder_params;
        sd_small_params.unet_params = &unet_params;
        sd_small_params.scheduler_params = &scheduler_params;
        sd_small_params.vae_params = &vae_params;
        sd_small_params.num_timestep = params->num_inf_timestep;
        sd_small_params.max_num_timestep = params->max_timestep;

        live_ctx->sd_small_ctx = ea_sd_small_init(&sd_small_params);
        RVAL_ASSERT(live_ctx->sd_small_ctx != NULL);
        RVAL_OK(vocab_to_token_init(live_ctx));

        ea_sd_small_port_msg_t *info = NULL;
        info = &live_ctx->sd_small_ctx->input_info;

        live_ctx->input = ea_tensor_new(info->dtype, info->shape, info->pitch);
        RVAL_ASSERT(live_ctx->input != NULL);
        live_ctx->max_token_num = info->shape[EA_W];

        ea_tensor_set_data_format(live_ctx->input, &info->data_format);

        info = &live_ctx->sd_small_ctx->output_info;
        live_ctx->image = ea_tensor_new(info->dtype, info->shape, info->pitch);
        RVAL_ASSERT(live_ctx->image != NULL);
    } while (0);

    return rval;
}

static uint8_t denorm(float a)
{
    a = a / 2 + 0.5;
    if (a < 0) {
        a = 0;
    }
    if (a > 1) {
        a = 1;
    }
    a = a * 255;
    return (uint8_t)a;
}

static int live_run_loop(live_ctx_t *live_ctx)
{
    int rval = 0;
    live_params_t *params = &live_ctx->params;
    uint16_t *prompt_tokens = NULL;
    uint16_t *neg_prompt_tokens = NULL;
    const size_t *shape = NULL;
    uint32_t size = 0;
    uint32_t pitch = 0;
    struct timeval start;
    struct timeval end;
    uint8_t *image_data = NULL;
    float *r_ptr = NULL;
    float *g_ptr = NULL;
    float *b_ptr = NULL;
    uint32_t j, k;

    do {
        live_ctx->sd_small_ctx->seed = params->seed;
        shape = ea_tensor_shape(live_ctx->input);
        pitch = ea_tensor_pitch(live_ctx->input);
        neg_prompt_tokens = (uint16_t *)ea_tensor_data(live_ctx->input);
        size = shape[EA_C] * shape[EA_H] * pitch;
        prompt_tokens = neg_prompt_tokens + size / sizeof(uint16_t);
        ea_io_clip_tokenizer(&live_ctx->bpe, live_ctx->max_token_num,
                params->prompt, prompt_tokens);
        ea_io_clip_tokenizer(&live_ctx->bpe, live_ctx->max_token_num,
                params->neg_prompt, neg_prompt_tokens);
        gettimeofday(&start, NULL);
        ea_sd_small_inf(live_ctx->sd_small_ctx,
                live_ctx->input, live_ctx->image);
        gettimeofday(&end, NULL);
        printf("Iteration: %d, inference time(CPU+CVFLOW): %fms\n",
                params->num_inf_timestep, (end.tv_sec - start.tv_sec) * 1000 +
                (end.tv_usec - start.tv_usec) / 1000.0);
        image_data = (uint8_t *)ea_tensor_data(live_ctx->image);
        shape = ea_tensor_shape(live_ctx->image);
        pitch = ea_tensor_pitch(live_ctx->image);
        size = shape[EA_H] * pitch;
        cv::Mat mat_image(shape[EA_H], shape[EA_W],CV_8UC3);
        for (j = 0; j < shape[EA_H]; j++) {
            r_ptr = (float *)(image_data + 0 * shape[EA_H] * pitch + j * pitch);
            g_ptr = r_ptr + size / sizeof(float);
            b_ptr = r_ptr + size * 2 / sizeof(float);
            for (k = 0; k < shape[EA_W]; k++) {
                *(mat_image.ptr(j,k)) = denorm(b_ptr[k]);
                *(mat_image.ptr(j,k)+1) = denorm(g_ptr[k]);
                *(mat_image.ptr(j,k)+2) = denorm(r_ptr[k]);
            }
        }
        cv::imwrite(params->jpg_file, mat_image);
    } while (0);

    return rval;
}

static void live_deinit(live_ctx_t *live_ctx)
{
    if (live_ctx != NULL) {
        vocab_to_token_deinit(live_ctx);
        ea_sd_small_deinit(live_ctx->sd_small_ctx);
    }
    cv_env_deinit();

    EA_LOG_NOTICE("live_deinit\n");
}

int main(int argc, char **argv)
{
    int rval = 0;

    memset(&live_ctx, 0, sizeof(live_ctx_t));

    do {
        RVAL_OK(init_param(argc, argv, &live_ctx.params))
        RVAL_OK(live_init(&live_ctx));
        RVAL_OK(live_run_loop(&live_ctx));
    } while (0);

    live_deinit(&live_ctx);

    return rval;
}
