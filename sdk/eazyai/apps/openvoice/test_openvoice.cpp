/*******************************************************************************
 * test_openvoice.cpp
 *
 * History:
 *  2025/02/10  - [Yang Cao] created
 *
 *
 * Copyright (c) 2025 Ambarella International LP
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <sndfile.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <getopt.h>
#include <dirent.h>
#include <ctype.h>
#include <eazyai.h>
#include <eazyai_io.h>
#include <eazyai_inf.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define TTS_MODEL0_INPUT_NAME_0 "x"
#define TTS_MODEL0_INPUT_NAME_1 "x_mask"
#define TTS_MODEL0_INPUT_NAME_2 "embed"
#define TTS_MODEL0_INPUT_NAME_3 "sdp_randn"

#define TTS_MODEL0_OUTPUT_NAME_0 "m_p"
#define TTS_MODEL0_OUTPUT_NAME_1 "logs_p"
#define TTS_MODEL0_OUTPUT_NAME_2 "w_ceil"

#define TTS_MODEL1_INPUT_NAME_0 "y_mask"
#define TTS_MODEL1_INPUT_NAME_1 "attn"
#define TTS_MODEL1_INPUT_NAME_2 "res_mask_0"
#define TTS_MODEL1_INPUT_NAME_3 "res_mask_1"
#define TTS_MODEL1_INPUT_NAME_4 "res_mask_2"
#define TTS_MODEL1_INPUT_NAME_5 "res_mask_3"
#define TTS_MODEL1_INPUT_NAME_6 "m_p"
#define TTS_MODEL1_INPUT_NAME_7 "logs_p"
#define TTS_MODEL1_INPUT_NAME_8 "randn"
#define TTS_MODEL1_INPUT_NAME_9 "embed"

#define TTS_MODEL1_OUTPUT_NAME "audio"
#define OUT_AUDIO_FILE "audio.wav"
#define NO_ARG 0
#define HAS_ARG 1

typedef struct live_params_s {
    const char *tts_model0_cavalry_bin;
    const char *tts_model1_cavalry_bin;

    const char *tts_model0_input_name[EA_OPENVOICE_TTS_MODEL0_INPUT_NUM];
    const char *tts_model0_output_name[EA_OPENVOICE_TTS_MODEL0_OUTPUT_NUM];
    const char *tts_model1_input_name[EA_OPENVOICE_TTS_MODEL1_INPUT_NUM];
    const char *tts_model1_output_name;
    const char *vocab_path;
    const char *text;
    const char *audio_file;
    const char *dict_path;
    const char *phonemes_path;
    const char *embed_path;
    int speaker_id;
    int log_level;
    int valid_len;
} live_params_t;

typedef struct live_ctx_s {
    ea_openvoice_tts_ctx_t *openvoice_tts_ctx;
    live_params_t params;
    ea_tensor_t *tokens;
    ea_tensor_t *embed;
    ea_tensor_t *mask;
    ea_tensor_t *audio;
    ea_tensor_t *randn;
    __fp16 *embed_value;
    ea_io_tts_tokenizer_t *tokenizer;
} live_ctx_t;

live_ctx_t live_ctx;

enum numeric_short_options {
    SPECIFY_TTS_MODEL0_CAVALRY_PATH,
    SPECIFY_TTS_MODEL1_CAVALRY_PATH,
    SPECIFY_VOCAB_PATH,
    SPECIFY_VALID_LEN,
    SPECIFY_DICT_PATH,
    SPECIFY_PHONES_PATH,
    SPECIFY_EMBED_PATH,
};

static struct option long_options[] = {
    {"tts0_cavalry_bin", HAS_ARG, 0, SPECIFY_TTS_MODEL0_CAVALRY_PATH},
    {"tts1_cavalry_bin", HAS_ARG, 0, SPECIFY_TTS_MODEL1_CAVALRY_PATH},
    {"log", HAS_ARG, 0, 'l'},
    {"text", HAS_ARG, 0, 't'},
    {"out", HAS_ARG, 0, 'o'},
    {"vocab", HAS_ARG, 0, SPECIFY_VOCAB_PATH},
    {"dict", HAS_ARG, 0, SPECIFY_DICT_PATH},
    {"phones", HAS_ARG, 0, SPECIFY_PHONES_PATH},
    {"embed", HAS_ARG, 0, SPECIFY_EMBED_PATH},
    {"speaker_id", HAS_ARG, 0, 'i'},
    {0, 0, 0, 0},
};

static const char *short_options = "l:t:o:i:";

struct hint_s {
    const char *arg;
    const char *str;
};

static const struct hint_s hint[] = {
    {"", "\tSpecify the first part of tts model cavalry binary."},
    {"", "\tSpecify the second part of tts model cavalry binary."},
    {"", "\t\tSpecify log level. 0=None, 1=Error, 2=Notice, 3=Debug, 4=Verbose."},
    {"", "\t\tSpecify text."},
    {"", "\t\tSpecify the out path of audio file."},
    {"", "\t\tSpecify the path of vocab file."},
    {"", "\t\tSpecify the path of dictory file."},
    {"", "\t\tSpecify the path of phonemes file."},
    {"", "\t\tSpecify the path of embed file."},
    {"", "\t\tSpecify the speaker ID (0~9)."},
};

static void usage(void)
{
    printf("test_openvoice usage:\n");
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

    do {
        opterr = 0;
        while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
            switch (ch) {
            case SPECIFY_TTS_MODEL0_CAVALRY_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of the fist part of tts model cavalry binary is empty\n");
                    rval = -1;
                    break;
                }
                params->tts_model0_cavalry_bin = optarg;
                break;
            case SPECIFY_TTS_MODEL1_CAVALRY_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of the fist part of tts model cavalry binary is empty\n");
                    rval = -1;
                    break;
                }
                params->tts_model1_cavalry_bin = optarg;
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
            case SPECIFY_DICT_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of dict file is empty.\n");
                    rval = -1;
                    break;
                }
                params->dict_path = optarg;
                break;
            case SPECIFY_PHONES_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of phonemes file is empty.\n");
                    rval = -1;
                    break;
                }
                params->phonemes_path = optarg;
                break;
            case 't':
                value = strlen(optarg);
                if (value == 0) {
                    printf("the text is empty.\n");
                    rval = -1;
                    break;
                }
                params->text = optarg;
                break;
            case 'l':
                params->log_level = atoi(optarg);
                if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
                    printf("log level is wrong, %d\n", params->log_level);
                    return -1;
                }
                break;
            case SPECIFY_VALID_LEN:
                params->valid_len = atoi(optarg);
                if (params->valid_len <=0) {
                    printf("valid length is invalid, %d\n", params->log_level);
                    return -1;
                }
                break;
            case 'i':
                params->speaker_id = atoi(optarg);
                if (params->speaker_id < 0 || params->speaker_id > 9) {
                    printf("speaker id %d is invalid, only support value 0~9.\n", params->speaker_id);
                    return -1;
                }
                break;
            case 'o':
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of audio file is empty.\n");
                    rval = -1;
                    break;
                }
                params->audio_file = optarg;
                break;
            case SPECIFY_EMBED_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of embedding file is empty.\n");
                    rval = -1;
                    break;
                }
                params->embed_path = optarg;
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

    params->tts_model0_input_name[0] = TTS_MODEL0_INPUT_NAME_0;
    params->tts_model0_input_name[1] = TTS_MODEL0_INPUT_NAME_1;
    params->tts_model0_input_name[2] = TTS_MODEL0_INPUT_NAME_2;
    params->tts_model0_input_name[3] = TTS_MODEL0_INPUT_NAME_3;
    params->tts_model0_output_name[0] = TTS_MODEL0_OUTPUT_NAME_0;
    params->tts_model0_output_name[1] = TTS_MODEL0_OUTPUT_NAME_1;
    params->tts_model0_output_name[2] = TTS_MODEL0_OUTPUT_NAME_2;

    params->tts_model1_input_name[0] = TTS_MODEL1_INPUT_NAME_0;
    params->tts_model1_input_name[1] = TTS_MODEL1_INPUT_NAME_1;
    params->tts_model1_input_name[2] = TTS_MODEL1_INPUT_NAME_2;
    params->tts_model1_input_name[3] = TTS_MODEL1_INPUT_NAME_3;
    params->tts_model1_input_name[4] = TTS_MODEL1_INPUT_NAME_4;
    params->tts_model1_input_name[5] = TTS_MODEL1_INPUT_NAME_5;
    params->tts_model1_input_name[6] = TTS_MODEL1_INPUT_NAME_6;
    params->tts_model1_input_name[7] = TTS_MODEL1_INPUT_NAME_7;
    params->tts_model1_input_name[8] = TTS_MODEL1_INPUT_NAME_8;
    params->tts_model1_input_name[9] = TTS_MODEL1_INPUT_NAME_9;
    params->tts_model1_output_name = TTS_MODEL1_OUTPUT_NAME;

    params->log_level = EA_LOG_LEVEL_NOTICE;
    params->audio_file = OUT_AUDIO_FILE;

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

static int read_file(const char *file_name, void *buffer, int len)
{
    int rval = 0;
    FILE *file = NULL;
    do {
        file = fopen(file_name, "rb");
        RVAL_ASSERT(file != NULL);
        rval = fread(buffer, 1, len, file);
        RVAL_ASSERT(rval == len);
        fclose(file);
    } while (0);

    return rval;
}

static int live_init(live_ctx_t *live_ctx)
{
    int rval = 0;
    live_params_t *params = &live_ctx->params;
    ea_openvoice_tts_params_t tts_params;
    ea_io_tts_tokenizer_params_t tokenizer_params;
    int i;
    const size_t *shape = NULL;
    int pitch = 0;
    uint8_t *ptr = NULL;
    size_t j;

    do {
        RVAL_OK(cv_env_init());
        memset(&tts_params, 0, sizeof(tts_params));
        RVAL_ASSERT(params->tts_model0_cavalry_bin != NULL);
        tts_params.model0_path = params->tts_model0_cavalry_bin;
        RVAL_ASSERT(params->tts_model1_cavalry_bin != NULL);
        tts_params.model1_path = params->tts_model1_cavalry_bin;

        for (i = 0; i < EA_OPENVOICE_TTS_MODEL0_INPUT_NUM; i++) {
            tts_params.model0_input_name[i] = params->tts_model0_input_name[i];
        }
        for (i = 0; i < EA_OPENVOICE_TTS_MODEL0_OUTPUT_NUM; i++) {
            tts_params.model0_output_name[i] = params->tts_model0_output_name[i];
        }
        for (i = 0; i < EA_OPENVOICE_TTS_MODEL1_INPUT_NUM; i++) {
            tts_params.model1_input_name[i] = params->tts_model1_input_name[i];
        }
        tts_params.model1_output_name = params->tts_model1_output_name;

        tts_params.log_level = params->log_level;

        live_ctx->openvoice_tts_ctx = ea_openvoice_tts_init(&tts_params);
        RVAL_ASSERT(live_ctx->openvoice_tts_ctx != NULL);

        ea_openvoice_port_msg_t *info = NULL;
        info = &live_ctx->openvoice_tts_ctx->input_info[0];
        live_ctx->tokens = ea_tensor_new(info->dtype, info->shape, info->pitch);
        RVAL_ASSERT(live_ctx->tokens != NULL);
        ea_tensor_set_data_format(live_ctx->tokens, &info->data_format);

        info = &live_ctx->openvoice_tts_ctx->input_info[1];
        live_ctx->mask = ea_tensor_new(info->dtype, info->shape, info->pitch);
        RVAL_ASSERT(live_ctx->mask != NULL);
        ea_tensor_set_data_format(live_ctx->mask, &info->data_format);

        info = &live_ctx->openvoice_tts_ctx->input_info[2];
        live_ctx->embed = ea_tensor_new(info->dtype, info->shape, info->pitch);
        RVAL_ASSERT(live_ctx->embed != NULL);
        ea_tensor_set_data_format(live_ctx->embed, &info->data_format);

        info = &live_ctx->openvoice_tts_ctx->input_info[3];
        live_ctx->randn = ea_tensor_new(info->dtype, info->shape, info->pitch);
        RVAL_ASSERT(live_ctx->randn != NULL);
        ea_tensor_set_data_format(live_ctx->randn, &info->data_format);

        info = &live_ctx->openvoice_tts_ctx->output_info;
        live_ctx->audio = ea_tensor_new(info->dtype, info->shape, info->pitch);
        RVAL_ASSERT(live_ctx->audio != NULL);

        tokenizer_params.dict_path = params->dict_path;
        tokenizer_params.phoneme_path = params->phonemes_path;
        tokenizer_params.vocab_path = params->vocab_path;
        tokenizer_params.log_level = params->log_level;
        live_ctx->tokenizer = ea_io_tts_tokenizer_init(&tokenizer_params);

        RVAL_ASSERT(live_ctx->tokenizer != NULL);
        srand(time(NULL));
        RVAL_ASSERT(params->embed_path != NULL);
        live_ctx->embed_value = (__fp16 *)malloc(10 * 256 * sizeof(__fp16));
        RVAL_ASSERT(live_ctx->embed_value != NULL);
        RVAL_OK(read_file(params->embed_path, live_ctx->embed_value, 10 * 256 * sizeof(__fp16)));
        shape = ea_tensor_shape(live_ctx->embed);
        pitch = ea_tensor_pitch(live_ctx->embed);
        ptr = (uint8_t *)ea_tensor_data(live_ctx->embed);
        __fp16 *embed = NULL;
        for (j = 0; j < shape[EA_H]; j++) {
            embed = (__fp16 *)(ptr + j * pitch);
            *embed = live_ctx->embed_value[params->speaker_id * 256 + j];
        }
        ea_tensor_sync_cache(live_ctx->embed, EA_CPU, EA_VP);
    } while (0);

    return rval;
}

static int live_run_loop(live_ctx_t *live_ctx)
{
    int rval = 0;
    uint16_t *x = NULL;
    __fp16 *x_mask = NULL;
    const size_t *shape = NULL;
    int pitch = 0;
    uint8_t *ptr = NULL;
    size_t i, j;
    live_params_t *params = &live_ctx->params;

    uint32_t len;
    uint32_t audio_len;
    float *audio_data = NULL;
    SF_INFO sfinfo;
    SNDFILE *outfile = NULL;
    int frames;

    do {
        EA_LOG_DEBUG("input text = %s\n", params->text);

        x = (uint16_t *)ea_tensor_data(live_ctx->tokens);
        memset(x, 0, ea_tensor_size(live_ctx->tokens));

        ea_io_tts_tokenizer(live_ctx->tokenizer, params->text, x, 512, &len);
        ea_tensor_sync_cache(live_ctx->tokens, EA_CPU, EA_VP);

        x_mask = (__fp16 *)ea_tensor_data(live_ctx->mask);
        memset(x_mask, 0, ea_tensor_size(live_ctx->mask));
        for (i = 0; i < len; i++) {
            x_mask[i] = 1;
        }
        ea_tensor_sync_cache(live_ctx->mask, EA_CPU, EA_VP);

        shape = ea_tensor_shape(live_ctx->randn);
        pitch = ea_tensor_pitch(live_ctx->randn);
        ptr = (uint8_t *)ea_tensor_data(live_ctx->randn);
        for (i = 0; i < shape[EA_H]; i++) {
            x_mask = (__fp16 *)(ptr + i * pitch);
            for (j = 0; j < shape[EA_W]; j++) {
                x_mask[j] = (__fp16)((double)rand() / (RAND_MAX+1.0));
            }
        }

        ea_tensor_sync_cache(live_ctx->randn, EA_CPU, EA_VP);

        RVAL_OK(ea_openvoice_tts_inf(live_ctx->openvoice_tts_ctx, live_ctx->tokens, live_ctx->mask,
                len, live_ctx->embed, live_ctx->randn, live_ctx->audio, &audio_len));

        ea_tensor_sync_cache(live_ctx->audio, EA_VP, EA_CPU);
        audio_data = (float *)ea_tensor_data(live_ctx->audio);

        memset(&sfinfo, 0, sizeof(sfinfo));
        sfinfo.channels= 1;
        frames = 256 * audio_len;
        sfinfo.frames = frames;
        sfinfo.samplerate = 22050;
        sfinfo.format = SF_FORMAT_WAV|SF_FORMAT_PCM_16;
        outfile = sf_open("sndfile_debug.wav", SFM_WRITE, &sfinfo);
        if (outfile == NULL) {
            printf("open snd file error.\n");
            puts(sf_strerror(NULL));
            rval = -1;
        }
        RVAL_BREAK();
        sf_write_float(outfile, audio_data, frames);
        sf_close(outfile);
    } while (0);

    return rval;
}

static void live_deinit(live_ctx_t *live_ctx)
{
    if (live_ctx != NULL) {
        ea_openvoice_tts_deinit(live_ctx->openvoice_tts_ctx);
        if (live_ctx->audio != NULL) {
            ea_tensor_free(live_ctx->audio);
            live_ctx->audio = NULL;
        }
        if (live_ctx->tokens != NULL) {
            ea_tensor_free(live_ctx->tokens);
            live_ctx->tokens = NULL;
        }
        if (live_ctx->mask != NULL) {
            ea_tensor_free(live_ctx->mask);
            live_ctx->mask = NULL;
        }
        if (live_ctx->randn != NULL) {
            ea_tensor_free(live_ctx->randn);
            live_ctx->randn = NULL;
        }
        if (live_ctx->embed != NULL) {
            ea_tensor_free(live_ctx->embed);
            live_ctx->embed = NULL;
        }

        if (live_ctx->tokenizer != NULL) {
            ea_io_tts_tokenizer_deinit(live_ctx->tokenizer);
            live_ctx->tokenizer = NULL;
        }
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
