/*******************************************************************************
 * test_whisper.cpp
 *
 * History:
 *  2024/04/22  - [Yang Cao] created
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

#ifdef AMBA_AMYOC_BUILD
#include <board_config.h>
#else
#include <config.h>
#endif

#include <vector>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <getopt.h>
#include <dirent.h>
#include <ctype.h>
#include <pthread.h>
#include <eazyai.h>

#include <eazyai_inf.h>
#include <eazyai_io.h>

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

#define ENCODER_INPUT_NAME "mel"
#define ENCODER_OUTPUT_NAME_0 "n_layer_cross_k"
#define ENCODER_OUTPUT_NAME_1 "n_layer_cross_v"

#define DECODER_ATTN_BLOCK_INPUT_NAME_0 "input"
#define DECODER_ATTN_BLOCK_INPUT_NAME_1 "attn_input"
#define DECODER_ATTN_BLOCK_INPUT_NAME_2 "cross_k"
#define DECODER_ATTN_BLOCK_INPUT_NAME_3 "cross_v"
#define DECODER_ATTN_BLOCK_OUTPUT_NAME "output"

#define DECODER_ATTN_QKV_INPUT_NAME "attention_input"
#define DECODER_ATTN_QKV_OUTPUT_NAME "qkv"

#define DECODER_BACKBONE_INPUT_NAME "input"
#define DECODER_BACKBONE_OUTPUT_NAME "logits"

#define AUDIO_SAMPLE_RATE_16KHZ 16000
#define AUDIO_BUFFER_MAX_LEN_MS 30000

#define WAV_FORMAT_RIFF "RIFF"
#define WAV_FORMAT_WAVE_FMT "WAVEfmt"

#define WHISPER_MAX_TEXT_LENGTH 256

enum run_model_e {
    RUN_FILE_MODEL,
    RUN_LIVE_MODEL,
};

#define NO_ARG 0
#define HAS_ARG 1

typedef struct live_params_s {
    int run_model;
    const char *cavalry_dir;
    const char *model_type;
    int n_mel;

    const char *encoder_input_name;
    const char *encoder_output_name[2];

    const char *decoder_attn_block_input_name[4];
    const char *decoder_attn_block_output_name;
    const char *decoder_backbone_input_name;
    const char *decoder_backbone_output_name;
    const char *decoder_attn_qkv_input_name;
    const char *decoder_attn_qkv_output_name;
    int beam_size;

    int layer_num;

    int n_text_ctx;

    int n_text_state;
    int n_text_head;
    const char *mel_filter_path;
    const char *vocab_path;
    int n_vocab;

    const char *position_embedding_path;
    const char *tokens_embedding_path;

    const char *audio;
    int log_level;
    float no_speech_threshold;
    const char *capture_device_name;
    const char *language;
} live_params_t;

typedef struct live_ctx_s {
    int sig_flag;
    ea_whisper_ctx_t *whisper_ctx;
    live_params_t params;
    ea_io_audio_t *capture;
    pthread_t key_thread;
    int key_thread_created;
    int start_speaking;
    int end_speaking;
    char *text;
} live_ctx_t;

live_ctx_t live_ctx;

enum numeric_short_options {
    SPECIFY_CAVALRY_PATH,
    SPECIFY_ENCODER_INPUT_NAME,
    SPECIFY_ENCODER_OUTPUT_NAME_0,
    SPECIFY_ENCODER_OUTPUT_NAME_1,
    SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_0,
    SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_1,
    SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_2,
    SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_3,
    SPECIFY_DECODER_ATTN_BLOCK_OUTPUT_NAME,
    SPECIFY_DECODER_BACKBONE_INPUT_NAME,
    SPECIFY_DECODER_BACKBONE_OUTPUT_NAME,
    SPECIFY_DECODER_ATTN_QKV_INPUT_NAME,
    SPECIFY_DECODER_ATTN_QKV_OUTPUT_NAME,
    SPECIFY_BEAM_SIZE,
    SPECIFY_LAYER_NUM,
    SPECIFY_TEXT_CTX_NUM,
    SPECIFY_STATE_NUM,
    SPECIFY_ATTN_HEAD_NUM,
    SPECIFY_MEL_FILTER_PATH,
    SPECIFY_VOCAB_PATH,
    SPECIFY_VOCAB_NUM,
    SPECIFY_POSITION_EMBEDDING_PATH,
    SPECIFY_TOKENS_EMBEDDING_PATH,
    SPECIFY_AUDIO_PATH,
    SPECIFY_NO_SPEECH_THRESHOLD,
    SPECIFY_CAPTURE_DEVICE_NAME,
    SPECIFY_LANGUAGE,
};

struct wav_header_s {
    char riff[4];
    char reserved1[4];
    char wave_fmt[8];
    char reserved2[28];
};

static struct option long_options[] = {
    {"run_model", HAS_ARG, 0, 'r'},
    {"cavalry_dir", HAS_ARG, 0, SPECIFY_CAVALRY_PATH},
    {"type", HAS_ARG, 0, 't'},
    {"mel", HAS_ARG, 0, 'm'},
    {"enc_in_name", HAS_ARG, 0, SPECIFY_ENCODER_INPUT_NAME},
    {"enc_out_name_0", HAS_ARG, 0, SPECIFY_ENCODER_OUTPUT_NAME_0},
    {"enc_out_name_1", HAS_ARG, 0, SPECIFY_ENCODER_OUTPUT_NAME_1},
    {"dec_attn_block_in_name_0", HAS_ARG, 0, SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_0},
    {"dec_attn_block_in_name_1", HAS_ARG, 0, SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_1},
    {"dec_attn_block_in_name_2", HAS_ARG, 0, SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_2},
    {"dec_attn_block_in_name_3", HAS_ARG, 0, SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_3},
    {"dec_attn_block_out_name", HAS_ARG, 0, SPECIFY_DECODER_ATTN_BLOCK_OUTPUT_NAME},
    {"dec_backbone_in_name", HAS_ARG, 0, SPECIFY_DECODER_BACKBONE_INPUT_NAME},
    {"dec_backbone_out_name", HAS_ARG, 0, SPECIFY_DECODER_BACKBONE_OUTPUT_NAME},
    {"beam_size", HAS_ARG, 0, SPECIFY_BEAM_SIZE},
    {"layer_num", HAS_ARG, 0, SPECIFY_LAYER_NUM},
    {"state_num", HAS_ARG, 0, SPECIFY_STATE_NUM},
    {"attn_head", HAS_ARG, 0, SPECIFY_ATTN_HEAD_NUM},
    {"mel_filter_path", HAS_ARG, 0, SPECIFY_MEL_FILTER_PATH},
    {"vocab_path", HAS_ARG, 0, SPECIFY_VOCAB_PATH},
    {"vocab_num", HAS_ARG, 0, SPECIFY_VOCAB_NUM},
    {"pos_embed_path", HAS_ARG, 0, SPECIFY_POSITION_EMBEDDING_PATH},
    {"tok_embed_path", HAS_ARG, 0, SPECIFY_TOKENS_EMBEDDING_PATH},
    {"audio", HAS_ARG, 0, SPECIFY_AUDIO_PATH},
    {"log", HAS_ARG, 0, 'l'},
    {"no_speech_thres", HAS_ARG, 0, SPECIFY_NO_SPEECH_THRESHOLD},
    {"cap_dev", HAS_ARG, 0, SPECIFY_CAPTURE_DEVICE_NAME},
    {"language", HAS_ARG, 0, SPECIFY_LANGUAGE},
    {0, 0, 0, 0},
};

static const char *short_options = "r:t:m:l:";

struct hint_s {
    const char *arg;
    const char *str;
};

static const struct hint_s hint[] = {
    {"", "\t\t\tSpecify run model, 0 file, 1 live."},
    {"", "\t\tSpecify the path to folder containing model cavalry binary."},
    {"", "\t\t\tSpecify model type, support whisper tiny, base, small, tiny_en, base_en and small_en models."},
    {"", "\t\t\tSpecify log mel number."},
    {"", "\t\tSpecify input name of encoder model ."},
    {"", "\t\tSpecify the first output name of encoder model."},
    {"", "\t\tSpecify the second output name of encoder model."},
    {"", "\tSpecify the first input name of the attention block part of decoder model."},
    {"", "\tSpecify the second input name of the attention block part of decoder model."},
    {"", "\tSpecify the third input name of the attention block part of decoder model."},
    {"", "\tSpecify the fourth input name of the attention block part of decoder model."},
    {"", "\tSpecify the output name of the attention block part of decoder model."},
    {"", "\tSpecify the input name of the backbone part of decoder model."},
    {"", "\tSpecify the output name of the backbone part of decoder model."},
    {"", "\t\t\tSpecify beam size."},
    {"", "\t\t\tSpecify layer number."},
    {"", "\t\t\tSpecify state number."},
    {"", "\t\t\tSpecify attention head number."},
    {"", "\t\tSpecify the path of mel filter file."},
    {"", "\t\t\tSpecify the path of vocab."},
    {"", "\t\t\tSpecify vocab number."},
    {"", "\t\tSpecify the path of postion embedding file."},
    {"", "\t\tSpecify the path of tokens embedding file."},
    {"", "\t\t\tSpecify the path of WAV file in file mode."},
    {"", "\t\t\tSpecify the log level."},
    {"", "\t\tSpecify the threshold of no speech."},
    {"", "\t\t\tSpecify the audio device name of capture in live mode."},
    {"", "\t\t\tSpecify the language, can be set to chinese or english. Default is english."},
};

static void usage(void)
{
    printf("test_whisper usage:\n");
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

static uint8_t *whisper_read_file(const char *path, long unsigned int *len)
{
    int rval = 0;
    FILE *file = NULL;
    uint8_t *buffer = NULL;
    long unsigned int file_size = 0;
    int offset = 0;
    int read_ret = 0;

    do {
        file = fopen(path, "rb+");
        RVAL_ASSERT(file != NULL);
        fseek(file, 0, SEEK_END);
        file_size = ftell(file);
        *len = file_size;
        buffer = (uint8_t *)malloc(file_size);
        RVAL_ASSERT(buffer != NULL);

        fseek(file, 0, SEEK_SET);
        do {
            read_ret = fread(buffer + offset, 1, file_size, file);
            RVAL_ASSERT(read_ret >= 0);
            offset += read_ret;
            file_size -= read_ret;
        } while (file_size > 0);

    } while (0);

    if (rval < 0) {
        if (buffer != NULL) {
            free(buffer);
            buffer = NULL;
        }
    }

    if (file != NULL) {
        fclose(file);
    }

    return buffer;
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

    do {
        opterr = 0;
        while ((ch = getopt_long(argc, argv, short_options, long_options, &option_index)) != -1) {
        switch (ch) {
            case 'r':
                params->run_model = atoi(optarg);
                if (params->run_model < 0 || params->run_model > 1) {
                    printf("the value of run model is invalid.\n");
                    return -1;
                }
                break;
            case SPECIFY_CAVALRY_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("cavalry_dir is empty\n");
                    rval = -1;
                    break;
                }
                params->cavalry_dir = optarg;
                break;
            case 't':
                value = strlen(optarg);
                if (value == 0) {
                    printf("type is empty\n");
                    rval = -1;
                    break;
                }
                params->model_type = optarg;
                break;
            case 'm':
                params->n_mel = atoi(optarg);
                if (params->n_mel != 80) {
                    printf("output_dir is empty\n");
                    rval = -1;
                    break;
                }
                break;
            case SPECIFY_ENCODER_INPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("cavalry_dir is empty\n");
                    rval = -1;
                    break;
                }
                params->encoder_input_name = optarg;
                break;
            case SPECIFY_ENCODER_OUTPUT_NAME_0:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the first input name of encoder is empty\n");
                    rval = -1;
                    break;
                }
                params->encoder_output_name[0] = optarg;
                break;
            case SPECIFY_ENCODER_OUTPUT_NAME_1:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the second input name of encoder is empty\n");
                    rval = -1;
                    break;
                }
                params->encoder_output_name[1] = optarg;
                break;
            case SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_0:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the first input name of the attention block part of decoder model is empty.\n");
                    rval = -1;
                    break;
                }
                params->decoder_attn_block_input_name[0] = optarg;
                break;
            case SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_1:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the second input name of the attention block part of decoder model is empty.\n");
                    rval = -1;
                    break;
                }
                params->decoder_attn_block_input_name[1] = optarg;
                break;
            case SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_2:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the third input name of the attention block part of decoder model is empty.\n");
                    rval = -1;
                    break;
                }
                params->decoder_attn_block_input_name[2] = optarg;
                break;
            case SPECIFY_DECODER_ATTN_BLOCK_INPUT_NAME_3:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the fourth input name of the attention block part of decoder model is empty.\n");
                    rval = -1;
                    break;
                }
                params->decoder_attn_block_input_name[3] = optarg;
                break;
            case SPECIFY_DECODER_ATTN_BLOCK_OUTPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the output name of the attention block part of decoder model is empty.\n");
                    rval = -1;
                    break;
                }
                params->decoder_attn_block_output_name = optarg;
                break;
            case SPECIFY_DECODER_BACKBONE_INPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the input name of the backbone part of decoder model is empty.\n");
                    rval = -1;
                    break;
                }
                params->decoder_backbone_input_name = optarg;
                break;
            case SPECIFY_DECODER_BACKBONE_OUTPUT_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the output name of the backbone part of decoder model is empty.\n");
                    rval = -1;
                    break;
                }
                params->decoder_backbone_output_name = optarg;
                break;
            case SPECIFY_BEAM_SIZE:
                params->beam_size = atoi(optarg);
                if (params->beam_size <= 0) {
                    printf("beam size is wrong, %d\n", params->beam_size);
                    rval = -1;
                    break;
                }
                break;
            case SPECIFY_LAYER_NUM:
                params->layer_num = atoi(optarg);
                if (params->layer_num != 4) {
                    printf("only support tiny model with 4 layers.\n");
                    rval = -1;
                    break;
                }
                break;
            case SPECIFY_STATE_NUM:
                params->n_text_state = atoi(optarg);
                if (params->n_text_state != 384) {
                    printf("only support tiny model with state 384.\n");
                    rval = -1;
                    break;
                }
                break;
            case SPECIFY_ATTN_HEAD_NUM:
                params->n_text_head = atoi(optarg);
                if (params->n_text_head != 6) {
                    printf("only support tiny model with 6 attention heads.\n");
                    rval = -1;
                    break;
                }
                break;
            case SPECIFY_MEL_FILTER_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of mel filter file is empty\n");
                    rval = -1;
                    break;
                }

                params->mel_filter_path = optarg;
                break;
            case SPECIFY_VOCAB_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of vocab file is empty\n");
                    rval = -1;
                    break;
                }
                params->vocab_path = optarg;
                break;
            case SPECIFY_VOCAB_NUM:
                params->n_vocab = atoi(optarg);
                if (params->n_vocab != 51865) {
                    printf("only support tiny model with 51865 vocab.\n");
                    rval = -1;
                    break;
                }
                break;
            case SPECIFY_POSITION_EMBEDDING_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of position embedding file is empty\n");
                    rval = -1;
                    break;
                }

                params->position_embedding_path = optarg;
                break;
            case SPECIFY_TOKENS_EMBEDDING_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of tokens embedding path is empty\n");
                    rval = -1;
                    break;
                }

                params->tokens_embedding_path = optarg;
                break;
            case SPECIFY_AUDIO_PATH:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the path of audio is empty\n");
                    rval = -1;
                    break;
                }

                params->audio = optarg;
                break;
            case 'l':
                params->log_level = atoi(optarg);
                if (params->log_level < EA_LOG_LEVEL_NONE || params->log_level > EA_LOG_LEVEL_VERBOSE) {
                    printf("log level is wrong, %d\n", params->log_level);
                    return -1;
                }
                break;
            case SPECIFY_NO_SPEECH_THRESHOLD:
                params->no_speech_threshold = atof(optarg);
                break;
            case SPECIFY_CAPTURE_DEVICE_NAME:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the device name of capturing audio is empty.\n");
                    rval = -1;
                    break;
                }
                params->capture_device_name = optarg;
                break;
            case SPECIFY_LANGUAGE:
                value = strlen(optarg);
                if (value == 0) {
                    printf("the language is empty.\n");
                    rval = -1;
                    break;
                }
                params->language = optarg;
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

    params->model_type = "tiny";
    params->n_mel = 80;

    params->encoder_input_name = ENCODER_INPUT_NAME;
    params->encoder_output_name[0] = ENCODER_OUTPUT_NAME_0;
    params->encoder_output_name[1] = ENCODER_OUTPUT_NAME_1;

    params->decoder_attn_block_input_name[0] = DECODER_ATTN_BLOCK_INPUT_NAME_0;
    params->decoder_attn_block_input_name[1] = DECODER_ATTN_BLOCK_INPUT_NAME_1;
    params->decoder_attn_block_input_name[2] = DECODER_ATTN_BLOCK_INPUT_NAME_2;
    params->decoder_attn_block_input_name[3] = DECODER_ATTN_BLOCK_INPUT_NAME_3;
    params->decoder_attn_block_output_name = DECODER_ATTN_BLOCK_OUTPUT_NAME;

    params->decoder_backbone_input_name = DECODER_BACKBONE_INPUT_NAME;
    params->decoder_backbone_output_name = DECODER_BACKBONE_OUTPUT_NAME;

    params->decoder_attn_qkv_input_name = DECODER_ATTN_QKV_INPUT_NAME;
    params->decoder_attn_qkv_output_name = DECODER_ATTN_QKV_OUTPUT_NAME;

    params->beam_size = 5;


    params->log_level = EA_LOG_LEVEL_NOTICE;

    params->no_speech_threshold = 0.6f;
    params->capture_device_name = "default";
    params->language = "english";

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
        if (strncmp(params->model_type, "tiny", strlen(params->model_type)) == 0) {
            params->layer_num = 4;
            params->n_text_ctx = 448;
            params->n_text_state = 384;
            params->n_text_head = 6;
            params->n_vocab = 51865;
        } else if (strncmp(params->model_type, "base", strlen(params->model_type)) == 0) {
            params->layer_num = 6;
            params->n_text_ctx = 448;
            params->n_text_state = 512;
            params->n_text_head = 8;
            params->n_vocab = 51865;
        } else if (strncmp(params->model_type, "small", strlen(params->model_type)) == 0) {
            printf("model type = %s\n", params->model_type);
            params->layer_num = 12;
            params->n_text_ctx = 448;
            params->n_text_state = 768;
            params->n_text_head = 12;
            params->n_vocab = 51865;
        } else if (strncmp(params->model_type, "tiny_en", strlen(params->model_type)) == 0) {
            params->layer_num = 4;
            params->n_text_ctx = 448;
            params->n_text_state = 384;
            params->n_text_head = 6;
            params->n_vocab = 51864;
        } else if (strncmp(params->model_type, "base_en", strlen(params->model_type)) == 0) {
            params->layer_num = 6;
            params->n_text_ctx = 448;
            params->n_text_state = 512;
            params->n_text_head = 8;
            params->n_vocab = 51864;
        } else if (strncmp(params->model_type, "small_en", strlen(params->model_type)) == 0) {
            printf("model type = %s\n", params->model_type);
            params->layer_num = 12;
            params->n_text_ctx = 448;
            params->n_text_state = 768;
            params->n_text_head = 12;
            params->n_vocab = 51864;
        } else {
            EA_LOG_ERROR("only support tiny, base, small, tiny_en, base_en and small_en model.\n");
            rval = -1;
        }

        EA_LOG_SET_LOCAL(params->log_level);
    } while (0);

    return rval;
}

static int get_model_path(const char *cavalry_dir, char *model_keyword, char *buf)
{
    int rval = 0;
    DIR *dirp;
    struct dirent *dir_item;
    int complete = 0;

    int len = 0;

    do {
        RVAL_ASSERT(cavalry_dir != NULL);
        dirp = opendir(cavalry_dir);
        len = strlen(cavalry_dir);
        RVAL_ASSERT(dirp != NULL);
        while((dir_item = readdir(dirp)) != NULL) {
            if (strstr(dir_item->d_name, model_keyword) != NULL) {
                if (cavalry_dir[len - 1] == '/') {
                    snprintf(buf, EA_WHISPER_MAX_STR_LEN, "%s%s", cavalry_dir, dir_item->d_name);
                } else {
                    snprintf(buf, EA_WHISPER_MAX_STR_LEN, "%s/%s", cavalry_dir, dir_item->d_name);
                }
                complete = 1;
                break;
            }
        }
        closedir(dirp);
        if (complete != 1) {
            EA_LOG_ERROR("cannot find cavalry binary file with keyword %s under %s folder.\n",
                    model_keyword, cavalry_dir);
            rval = -1;
        }
    } while (0);

    return rval;
}

static void *key_func(void *arg)
{
    live_ctx_t *live_ctx = NULL;
    char ch;
    do {
        if (arg == NULL) {
            break;
        }
        live_ctx = (live_ctx_t *)arg;

        while (live_ctx->sig_flag == 0) {
            ea_io_get_char_from_terminal(&ch);
            if (ch == 's') {
                live_ctx->start_speaking = 1;
                live_ctx->end_speaking = 0;
            } else if (ch == 'e') {
                live_ctx->start_speaking = 0;
                live_ctx->end_speaking = 1;
            } else if (ch == 'q') {
                live_ctx->sig_flag = 1;
            } else {
                live_ctx->start_speaking = 0;
                live_ctx->end_speaking = 0;
            }
        }
    } while (0);

    return NULL;
}

static int live_init(live_ctx_t *live_ctx)
{
    int rval = 0;
    live_params_t *params = &live_ctx->params;
    ea_whisper_params_t whisper_params;

    int i;
    char keyword[EA_WHISPER_MAX_STR_LEN + 1];

    ea_io_audio_params_t audio_params;

    do {
        RVAL_OK(cv_env_init());
        memset(&whisper_params, 0, sizeof(ea_whisper_params_t));

        RVAL_ASSERT(params->cavalry_dir != NULL);
        whisper_params.encoder_params.log_level = params->log_level;
        whisper_params.encoder_params.input_name = params->encoder_input_name;
        whisper_params.encoder_params.output_name[0] = params->encoder_output_name[0];
        whisper_params.encoder_params.output_name[1] = params->encoder_output_name[1];
        snprintf(keyword, EA_WHISPER_MAX_STR_LEN, "%s_encoder", params->model_type);
        RVAL_OK(get_model_path(params->cavalry_dir, keyword, whisper_params.encoder_params.model_path));

        whisper_params.decoder_params.log_level = params->log_level;
        whisper_params.decoder_params.layer_num = params->layer_num;

        whisper_params.decoder_params.position_embedding_path = params->position_embedding_path;
        whisper_params.decoder_params.tokens_embedding_path = params->tokens_embedding_path;

        whisper_params.decoder_params.attn_block_input_name[0] = params->decoder_attn_block_input_name[0];
        whisper_params.decoder_params.attn_block_input_name[1] = params->decoder_attn_block_input_name[1];
        whisper_params.decoder_params.attn_block_input_name[2] = params->decoder_attn_block_input_name[2];
        whisper_params.decoder_params.attn_block_input_name[3] = params->decoder_attn_block_input_name[3];

        whisper_params.decoder_params.attn_block_output_name = params->decoder_attn_block_output_name;

        whisper_params.decoder_params.decoder_backbone_input_name = params->decoder_backbone_input_name;
        whisper_params.decoder_params.decoder_backbone_output_name = params->decoder_backbone_output_name;

        whisper_params.decoder_params.attn_qkv_input_name = params->decoder_attn_qkv_input_name;
        whisper_params.decoder_params.attn_qkv_output_name = params->decoder_attn_qkv_output_name;

        whisper_params.decoder_params.beam_size = params->beam_size;
        whisper_params.decoder_params.max_candidate = params->beam_size;

        whisper_params.decoder_params.sample_len = 224;
        whisper_params.decoder_params.max_initial_timestamp_index = 50;

        whisper_params.decoder_params.n_vocab = params->n_vocab;
        whisper_params.decoder_params.n_text_ctx = 448;
        whisper_params.decoder_params.n_text_state = params->n_text_state;
        whisper_params.decoder_params.n_text_head = params->n_text_head;
        whisper_params.n_mel = params->n_mel;
        whisper_params.mel_filter_path = params->mel_filter_path;
        whisper_params.vocab_path = params->vocab_path;

        whisper_params.decoder_params.no_speech_threshold = params->no_speech_threshold;
        whisper_params.decoder_params.language = params->language;

        for (i = 0; i < params->layer_num; i++) {
            snprintf(keyword, EA_WHISPER_MAX_STR_LEN, "%s_decoder_block_%d", params->model_type, i);
            RVAL_OK(get_model_path(params->cavalry_dir, keyword, &whisper_params.decoder_params.model_block_path[i][0]));
        }
        RVAL_BREAK();

        for (i = 0; i < params->layer_num; i++) {
            snprintf(keyword, EA_WHISPER_MAX_STR_LEN, "%s_decoder_qkv_%d", params->model_type, i);
            RVAL_OK(get_model_path(params->cavalry_dir, keyword, &whisper_params.decoder_params.model_qkv_path[i][0]));
        }
        RVAL_BREAK();

        snprintf(keyword, EA_WHISPER_MAX_STR_LEN, "%s_decoder_backbone", params->model_type);
        RVAL_OK(get_model_path(params->cavalry_dir, keyword, whisper_params.decoder_params.model_backbone_path));

        live_ctx->whisper_ctx = ea_whisper_init(&whisper_params);
        RVAL_ASSERT(live_ctx->whisper_ctx != NULL);

        if (params->run_model == RUN_LIVE_MODEL) {
            audio_params.channels = 1;
            audio_params.format = EA_IO_AUDIO_FORMAT_S16;
            audio_params.sample_rate = AUDIO_SAMPLE_RATE_16KHZ;
            audio_params.device_name = params->capture_device_name;
            live_ctx->capture = ea_io_audio_init(&audio_params, EA_IO_AUDIO_TYPE_CAPTURE);
            RVAL_ASSERT(live_ctx->capture != NULL);
            RVAL_OK(ea_io_audio_pause(live_ctx->capture, 1));

            RVAL_OK(pthread_create(&live_ctx->key_thread, NULL, key_func, live_ctx));
            live_ctx->key_thread_created = 1;
        }
        live_ctx->text = (char *)malloc(sizeof(char) * WHISPER_MAX_TEXT_LENGTH);
        RVAL_ASSERT(live_ctx->text != NULL);
        memset(live_ctx->text, 0, sizeof(char) *WHISPER_MAX_TEXT_LENGTH);
    } while (0);

    return rval;
}

static int live_run_loop(live_ctx_t *live_ctx)
{
    int rval = 0;
    live_params_t *params = &live_ctx->params;

    long unsigned len ;
    long unsigned refine_len = 0;
    short *pcm = NULL;
    long unsigned int i = 0;
    float *pcm_f32 = NULL;
    long unsigned offset = 0;
    struct timeval start;
    struct timeval end;
    uint32_t count = 0;
    long unsigned max_len;
    struct wav_header_s header;

    do {
        if (live_ctx->params.run_model == RUN_FILE_MODEL) {
            pcm = (short *)whisper_read_file(params->audio, &len);
            RVAL_ASSERT(pcm != NULL);
            RVAL_ASSERT(sizeof(header) == 44);
            memset(&header, 0, sizeof(header));
            memcpy(&header, pcm, 44);

            if ((strncmp(header.riff, WAV_FORMAT_RIFF, strlen(WAV_FORMAT_RIFF)) == 0) &&
                (strncmp(header.wave_fmt, WAV_FORMAT_WAVE_FMT, strlen(WAV_FORMAT_WAVE_FMT)) == 0)) {
                refine_len = (len - 44) / sizeof(short) / EA_WHISPER_HOP_LENGTH * EA_WHISPER_HOP_LENGTH;
                offset = len / sizeof(short) - refine_len;

                pcm_f32 = (float *)malloc(sizeof(float) * refine_len);
                RVAL_ASSERT(pcm_f32 != NULL);
                for (i = 0; i < refine_len; i++) {
                    pcm_f32[i] = pcm[i+offset] / 32768.0;
                }

                gettimeofday(&start, NULL);
                ea_whisper_inf(live_ctx->whisper_ctx, refine_len, pcm_f32,
                    WHISPER_MAX_TEXT_LENGTH, live_ctx->text);
                gettimeofday(&end, NULL);
                if (strlen(live_ctx->text) != 0) {
                    printf("text = %s\n", live_ctx->text);
                } else {
                    printf("no speech.\n");
                }
                printf("total time = %f ms\n", (end.tv_sec - start.tv_sec) * 1000 + (float)(end.tv_usec - start.tv_usec) / 1000.0);
                break;
            } else {
                EA_LOG_ERROR("The format of audio file is not supported.\n");
                break;
            }
        } else {
            max_len = AUDIO_BUFFER_MAX_LEN_MS * AUDIO_SAMPLE_RATE_16KHZ * sizeof(short) / 1000;
            if (pcm == NULL) {
                pcm = (int16_t *)malloc(max_len);
            }

            len = 1000 * AUDIO_SAMPLE_RATE_16KHZ * sizeof(int16_t) / 1000;

            if (live_ctx->start_speaking == 1) {
                count = 0;
                printf("[Start speaking]\n");
                RVAL_OK(ea_io_audio_pause(live_ctx->capture, 0));
                while (live_ctx->end_speaking == 0) {
                    if (count + len >= max_len) {
                        live_ctx->start_speaking = 0;
                        break;
                    } else {
                        RVAL_OK(ea_io_audio_capture(live_ctx->capture, (int8_t *)pcm + count, len));
                        count += len;
                    }
                    if (live_ctx->sig_flag == 1) {
                        break;
                    }
                }
            } else {
                usleep(10000);
                continue;
            }
            printf("[End speaking]\n");
            RVAL_OK(ea_io_audio_pause(live_ctx->capture, 1));
            if (count == 0) {
                continue;
            }

            pcm_f32 = (float *)malloc(count / sizeof(int16_t) * sizeof(float));
            memset(pcm_f32, 0 , count / sizeof(int16_t) * sizeof(float));
            RVAL_ASSERT(pcm_f32 != NULL);

            for (i = 0; i < count / sizeof(int16_t); i++) {
                pcm_f32[i] = pcm[i] / 32768.0f;
            }

            ea_whisper_inf(live_ctx->whisper_ctx, count / sizeof(short),
                pcm_f32, WHISPER_MAX_TEXT_LENGTH, live_ctx->text);

            free(pcm_f32);
            pcm_f32 = NULL;

            if (strlen(live_ctx->text) != 0) {
                printf("%s\n", live_ctx->text);
            }
        }
    } while (live_ctx->sig_flag == 0);

    if (pcm_f32 != NULL) {
        free(pcm_f32);
    }

    if (pcm != NULL) {
        free(pcm);
    }

    return rval;
}

static void live_deinit(live_ctx_t *live_ctx)
{
    if (live_ctx->key_thread_created == 1) {
        live_ctx->sig_flag = 1;
        pthread_join(live_ctx->key_thread, NULL);
    }

    if (live_ctx->capture != NULL) {
        ea_io_audio_deinit(live_ctx->capture);
    }
    if (live_ctx->text != NULL) {
        free(live_ctx->text);
    }
    ea_whisper_deinit(live_ctx->whisper_ctx);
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
