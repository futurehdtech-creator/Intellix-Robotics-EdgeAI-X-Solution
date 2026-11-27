/*
 * camera_config.c - Camera Configuration Implementation
 *
 * This file implements the configuration loading functions for
 * reading camera settings from camera_config.json file.
 *
 * History:
 *   2025/01/XX - Created
 *
 * Copyright (C) 2025 Ambarella International LP
 */

#include "camera_config.h"
#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>
#include <stdlib.h>

/* Helper function to find a JSON section and return pointer to opening brace */
/* Uses simple string search instead of regex to avoid dependency issues */
static const gchar *find_json_section(const gchar *json, const gchar *section)
{
    if (!json || !section) return NULL;
    
    gchar *search_key = g_strdup_printf("\"%s\"", section);
    const gchar *key_pos = strstr(json, search_key);
    g_free(search_key);
    
    if (!key_pos) return NULL;
    
    /* Skip past the key and find the colon */
    const gchar *colon = strchr(key_pos, ':');
    if (!colon) return NULL;
    
    /* Skip whitespace after colon */
    const gchar *brace = colon + 1;
    while (*brace == ' ' || *brace == '\t' || *brace == '\n' || *brace == '\r') {
        brace++;
    }
    
    /* Check if next char is '{' */
    if (*brace == '{') {
        return brace;
    }
    
    return NULL;
}

/* Helper function to extract integer value from JSON section */
/* Uses simple string search and parsing instead of regex */
static gint extract_int_from_section(const gchar *section, const gchar *key)
{
    if (!section || !key) return 0;
    
    gchar *search_key = g_strdup_printf("\"%s\"", key);
    const gchar *key_pos = strstr(section, search_key);
    g_free(search_key);
    
    if (!key_pos) return 0;
    
    /* Find colon after key */
    const gchar *colon = strchr(key_pos, ':');
    if (!colon) return 0;
    
    /* Skip whitespace */
    const gchar *value_start = colon + 1;
    while (*value_start == ' ' || *value_start == '\t' || *value_start == '\n' || *value_start == '\r') {
        value_start++;
    }
    
    /* Parse integer */
    return atoi(value_start);
}

/* Helper function to extract string value from JSON section */
/* Uses simple string search and parsing instead of regex */
static gchar *extract_string_from_section(const gchar *section, const gchar *key)
{
    if (!section || !key) return NULL;
    
    gchar *search_key = g_strdup_printf("\"%s\"", key);
    const gchar *key_pos = strstr(section, search_key);
    g_free(search_key);
    
    if (!key_pos) return NULL;
    
    /* Find colon after key */
    const gchar *colon = strchr(key_pos, ':');
    if (!colon) return NULL;
    
    /* Skip whitespace */
    const gchar *value_start = colon + 1;
    while (*value_start == ' ' || *value_start == '\t' || *value_start == '\n' || *value_start == '\r') {
        value_start++;
    }
    
    /* Check if value is a string (starts with quote) */
    if (*value_start != '"') return NULL;
    value_start++; /* Skip opening quote */
    
    /* Find closing quote */
    const gchar *value_end = strchr(value_start, '"');
    if (!value_end) return NULL;
    
    /* Extract string value */
    gsize len = value_end - value_start;
    return g_strndup(value_start, len);
}

/* Helper function to extract boolean value from JSON section */
/* Uses simple string search and parsing instead of regex */
static gboolean extract_bool_from_section(const gchar *section, const gchar *key)
{
    if (!section || !key) return FALSE;
    
    gchar *search_key = g_strdup_printf("\"%s\"", key);
    const gchar *key_pos = strstr(section, search_key);
    g_free(search_key);
    
    if (!key_pos) return FALSE;
    
    /* Find colon after key */
    const gchar *colon = strchr(key_pos, ':');
    if (!colon) return FALSE;
    
    /* Skip whitespace */
    const gchar *value_start = colon + 1;
    while (*value_start == ' ' || *value_start == '\t' || *value_start == '\n' || *value_start == '\r') {
        value_start++;
    }
    
    /* Check for "true" or "false" */
    if (strncmp(value_start, "true", 4) == 0) {
        return TRUE;
    } else if (strncmp(value_start, "false", 5) == 0) {
        return FALSE;
    }
    
    return FALSE;
}

/* Create default configuration */
camera_config_t *camera_config_get_default(void)
{
    camera_config_t *config = g_new0(camera_config_t, 1);

    /* Network defaults */
    config->network = g_new0(camera_network_config_t, 1);
    config->network->ip_address = g_strdup("10.0.0.2");
    config->network->subnet_mask = g_strdup("255.255.255.0");
    config->network->gateway = g_strdup("10.0.0.1");
    config->network->http_port = 8080;
    config->network->rtsp_port = 8554;
    config->network->vod_rtsp_port = 8555;

    /* WiFi defaults */
    config->wifi = g_new0(camera_wifi_config_t, 1);
    config->wifi->ap_name = g_strdup("SmartCamera_AP");
    config->wifi->default_password = g_strdup("12345678");

    /* Camera defaults */
    config->camera = g_new0(camera_settings_t, 1);
    config->camera->resolutions = g_array_new(FALSE, FALSE, sizeof(camera_resolution_t));
    config->camera->encoders = g_array_new(FALSE, FALSE, sizeof(camera_encoder_t));
    config->camera->framerates = g_array_new(FALSE, FALSE, sizeof(guint));
    
    config->camera->default_settings = g_new0(camera_default_settings_t, 1);
    config->camera->default_settings->resolution = g_strdup("720p30");
    config->camera->default_settings->width = 1280;
    config->camera->default_settings->height = 720;
    config->camera->default_settings->encoder = g_strdup("h264");
    config->camera->default_settings->bitrate = 4000000;
    config->camera->default_settings->fps = 30;
    config->camera->default_settings->stream_type = g_strdup("rtsp");

    config->camera->snapshot_settings = g_new0(camera_snapshot_settings_t, 1);
    config->camera->snapshot_settings->resolution = g_strdup("8M");
    config->camera->snapshot_settings->width = 3840;
    config->camera->snapshot_settings->height = 2160;
    config->camera->snapshot_settings->encoder = g_strdup("mjpeg");
    config->camera->snapshot_settings->fps = 5;
    config->camera->snapshot_settings->format = g_strdup("jpg");

    /* Audio defaults */
    config->audio = g_new0(camera_audio_config_t, 1);
    config->audio->encoder = g_strdup("opus");
    config->audio->enabled = FALSE;

    /* Storage defaults */
    config->storage = g_new0(camera_storage_config_t, 1);
    config->storage->sd_card = g_new0(camera_sd_card_t, 1);
    config->storage->sd_card->mount_point = g_strdup("/sdcard/mmcblk0p7");
    config->storage->sd_card->capacity_gb = 32;
    config->storage->directories = g_new0(camera_directories_t, 1);
    config->storage->directories->photo_dir = g_strdup("/sdcard/mmcblk0p7/DCIM/PHOTO");
    config->storage->directories->video_dir = g_strdup("/sdcard/mmcblk0p7/DCIM/VIDEO");

    /* Streaming defaults */
    config->streaming = g_new0(camera_streaming_config_t, 1);
    config->streaming->rtsp = g_new0(camera_rtsp_config_t, 1);
    config->streaming->rtsp->enabled = TRUE;
    config->streaming->rtsp->port = 8554;
    config->streaming->rtsp->mount_point = g_strdup("/live");
    config->streaming->rtsp->url_template = g_strdup("rtsp://{ip}:{port}{mount_point}");
    config->streaming->vod_rtsp = g_new0(camera_vod_rtsp_config_t, 1);
    config->streaming->vod_rtsp->enabled = TRUE;
    config->streaming->vod_rtsp->port = 8555;
    config->streaming->vod_rtsp->mount_point_prefix = g_strdup("/vod_");
    config->streaming->vod_rtsp->url_template = g_strdup("rtsp://{ip}:{port}{mount_point}");
    config->streaming->rtmp_enabled = FALSE;

    /* Recording defaults */
    config->recording = g_new0(camera_recording_config_t, 1);
    config->recording->default_bitrate = 80000000;
    config->recording->max_files = 10;
    config->recording->max_file_duration_minutes = 5;
    config->recording->loop_recording = TRUE;
    config->recording->video_format = g_strdup("mp4");
    config->recording->max_resolution = g_strdup("4Kp30");
    config->recording->encoder = g_strdup("h264");

    /* Max config defaults */
    config->max_config = g_new0(camera_stream_config_t, 1);
    config->max_config->recording = g_new0(camera_stream_config_item_t, 1);
    config->max_config->recording->stream = 0;
    config->max_config->recording->width = 3840;
    config->max_config->recording->height = 2160;
    config->max_config->recording->fps = 30;
    config->max_config->recording->bitrate = 200000000;
    config->max_config->recording->encoder = g_strdup("h264");
    config->max_config->recording->format = g_strdup("mp4");
    
    config->max_config->preview_streaming = g_new0(camera_stream_config_item_t, 1);
    config->max_config->preview_streaming->stream = 1;
    config->max_config->preview_streaming->width = 1920;
    config->max_config->preview_streaming->height = 1080;
    config->max_config->preview_streaming->fps = 30;
    config->max_config->preview_streaming->bitrate = 8000000;
    config->max_config->preview_streaming->encoder = g_strdup("h264");
    config->max_config->preview_streaming->format = NULL;
    
    config->max_config->snapshot = g_new0(camera_stream_config_item_t, 1);
    config->max_config->snapshot->stream = 2;
    config->max_config->snapshot->width = 3840;
    config->max_config->snapshot->height = 2160;
    config->max_config->snapshot->fps = 5;
    config->max_config->snapshot->bitrate = 0;
    config->max_config->snapshot->encoder = g_strdup("mjpeg");
    config->max_config->snapshot->format = g_strdup("jpg");

    /*
     * current_config defaults
     *
     * 默认情况下，将 current_config 初始化为与 max_config 相同的值，
     * 这样即使 JSON 中没有提供 current_config，小机也能安全使用。
     * 如果 camera_config.json 中存在 current_config 段，后续在
     * camera_config_load() 中会覆盖这些值。
     */
    config->current_config = g_new0(camera_stream_config_t, 1);

    /* recording 当前配置默认等于 max_config->recording */
    config->current_config->recording = g_new0(camera_stream_config_item_t, 1);
    config->current_config->recording->stream  = config->max_config->recording->stream;
    config->current_config->recording->width   = config->max_config->recording->width;
    config->current_config->recording->height  = config->max_config->recording->height;
    config->current_config->recording->fps     = config->max_config->recording->fps;
    config->current_config->recording->bitrate = config->max_config->recording->bitrate;
    config->current_config->recording->encoder = g_strdup(config->max_config->recording->encoder);
    config->current_config->recording->format  = g_strdup(config->max_config->recording->format);

    /* preview_streaming 当前配置默认等于 max_config->preview_streaming */
    config->current_config->preview_streaming = g_new0(camera_stream_config_item_t, 1);
    config->current_config->preview_streaming->stream  = config->max_config->preview_streaming->stream;
    config->current_config->preview_streaming->width   = config->max_config->preview_streaming->width;
    config->current_config->preview_streaming->height  = config->max_config->preview_streaming->height;
    config->current_config->preview_streaming->fps     = config->max_config->preview_streaming->fps;
    config->current_config->preview_streaming->bitrate = config->max_config->preview_streaming->bitrate;
    if (config->max_config->preview_streaming->encoder) {
        config->current_config->preview_streaming->encoder =
            g_strdup(config->max_config->preview_streaming->encoder);
    }
    if (config->max_config->preview_streaming->format) {
        config->current_config->preview_streaming->format =
            g_strdup(config->max_config->preview_streaming->format);
    }

    /* snapshot 当前配置默认等于 max_config->snapshot */
    config->current_config->snapshot = g_new0(camera_stream_config_item_t, 1);
    config->current_config->snapshot->stream  = config->max_config->snapshot->stream;
    config->current_config->snapshot->width   = config->max_config->snapshot->width;
    config->current_config->snapshot->height  = config->max_config->snapshot->height;
    config->current_config->snapshot->fps     = config->max_config->snapshot->fps;
    config->current_config->snapshot->bitrate = config->max_config->snapshot->bitrate;
    config->current_config->snapshot->encoder = g_strdup(config->max_config->snapshot->encoder);
    config->current_config->snapshot->format  = g_strdup(config->max_config->snapshot->format);

    return config;
}

/* Load configuration from JSON file */
camera_config_t *camera_config_load(const gchar *config_file)
{
    gchar *contents = NULL;
    gsize length = 0;
    GError *error = NULL;
    camera_config_t *config = NULL;

    /* Try to load from file, if fails, use defaults */
    if (config_file && g_file_get_contents(config_file, &contents, &length, &error)) {
        g_print("[INFO] Loading camera configuration from: %s\n", config_file);
        
        /* Start with defaults */
        config = camera_config_get_default();
        
        /* Parse network section */
        const gchar *network_section = find_json_section(contents, "network");
        if (network_section) {
            guint http_port = extract_int_from_section(network_section, "http_port");
            if (http_port > 0) config->network->http_port = http_port;
            
            guint rtsp_port = extract_int_from_section(network_section, "rtsp_port");
            if (rtsp_port > 0) config->network->rtsp_port = rtsp_port;
            
            guint vod_rtsp_port = extract_int_from_section(network_section, "vod_rtsp_port");
            if (vod_rtsp_port > 0) config->network->vod_rtsp_port = vod_rtsp_port;

            gchar *ip_addr = extract_string_from_section(network_section, "ip_address");
            if (ip_addr) {
                g_free(config->network->ip_address);
                config->network->ip_address = ip_addr;
            }
        }

        /* Parse camera.default section */
        const gchar *camera_section = find_json_section(contents, "camera");
        if (camera_section) {
            /* Find "default" section within camera section */
            const gchar *default_section = find_json_section(camera_section, "default");
            
            if (default_section && *default_section == '{') {
                gchar *def_res = extract_string_from_section(default_section, "resolution");
                guint def_width = extract_int_from_section(default_section, "width");
                guint def_height = extract_int_from_section(default_section, "height");
                gchar *def_encoder = extract_string_from_section(default_section, "encoder");
                guint def_bitrate = extract_int_from_section(default_section, "bitrate");
                guint def_fps = extract_int_from_section(default_section, "fps");

                if (def_width > 0) config->camera->default_settings->width = def_width;
                if (def_height > 0) config->camera->default_settings->height = def_height;
                if (def_bitrate > 0) config->camera->default_settings->bitrate = def_bitrate;
                if (def_fps > 0) config->camera->default_settings->fps = def_fps;
                if (def_encoder) {
                    g_free(config->camera->default_settings->encoder);
                    config->camera->default_settings->encoder = def_encoder;
                }
                if (def_res) {
                    g_free(config->camera->default_settings->resolution);
                    config->camera->default_settings->resolution = def_res;
                }
            }
        }

        /* Parse audio section */
        const gchar *audio_section = find_json_section(contents, "audio");
        if (audio_section) {
            config->audio->enabled = extract_bool_from_section(audio_section, "enabled");
            gchar *audio_enc = extract_string_from_section(audio_section, "encoder");
            if (audio_enc) {
                g_free(config->audio->encoder);
                config->audio->encoder = audio_enc;
            }
        }

        /* Parse recording section */
        const gchar *recording_section = find_json_section(contents, "recording");
        if (recording_section) {
            guint rec_bitrate = extract_int_from_section(recording_section, "default_bitrate");
            if (rec_bitrate > 0) config->recording->default_bitrate = rec_bitrate;
            
            guint max_files = extract_int_from_section(recording_section, "max_files");
            if (max_files > 0) config->recording->max_files = max_files;
            
            guint max_duration = extract_int_from_section(recording_section, "max_file_duration_minutes");
            if (max_duration > 0) config->recording->max_file_duration_minutes = max_duration;
            
            config->recording->loop_recording = extract_bool_from_section(recording_section, "loop_recording");
            
            gchar *rec_format = extract_string_from_section(recording_section, "video_format");
            if (rec_format) {
                g_free(config->recording->video_format);
                config->recording->video_format = rec_format;
            }
            
            gchar *rec_encoder = extract_string_from_section(recording_section, "encoder");
            if (rec_encoder) {
                g_free(config->recording->encoder);
                config->recording->encoder = rec_encoder;
            }
        }

        /* Parse max_config section */
        const gchar *max_config_section = find_json_section(contents, "max_config");
        if (max_config_section) {
            /* Parse recording max config */
            const gchar *recording_max_section = find_json_section(max_config_section, "recording");
            if (recording_max_section && *recording_max_section == '{') {
                guint stream = extract_int_from_section(recording_max_section, "stream");
                guint width = extract_int_from_section(recording_max_section, "width");
                guint height = extract_int_from_section(recording_max_section, "height");
                guint fps = extract_int_from_section(recording_max_section, "fps");
                guint bitrate = extract_int_from_section(recording_max_section, "bitrate");
                gchar *encoder = extract_string_from_section(recording_max_section, "encoder");
                gchar *format = extract_string_from_section(recording_max_section, "format");
                
                if (width > 0) config->max_config->recording->width = width;
                if (height > 0) config->max_config->recording->height = height;
                if (fps > 0) config->max_config->recording->fps = fps;
                if (bitrate > 0) config->max_config->recording->bitrate = bitrate;
                config->max_config->recording->stream = stream;  /* stream can be 0, so check if >= 0 */
                if (encoder) {
                    g_free(config->max_config->recording->encoder);
                    config->max_config->recording->encoder = encoder;
                }
                if (format) {
                    g_free(config->max_config->recording->format);
                    config->max_config->recording->format = format;
                }
            }
            
            /* Parse preview_streaming max config */
            const gchar *preview_max_section = find_json_section(max_config_section, "preview_streaming");
            if (preview_max_section && *preview_max_section == '{') {
                guint stream = extract_int_from_section(preview_max_section, "stream");
                guint width = extract_int_from_section(preview_max_section, "width");
                guint height = extract_int_from_section(preview_max_section, "height");
                guint fps = extract_int_from_section(preview_max_section, "fps");
                guint bitrate = extract_int_from_section(preview_max_section, "bitrate");
                gchar *encoder = extract_string_from_section(preview_max_section, "encoder");
                gchar *format = extract_string_from_section(preview_max_section, "format");
                
                if (width > 0) config->max_config->preview_streaming->width = width;
                if (height > 0) config->max_config->preview_streaming->height = height;
                if (fps > 0) config->max_config->preview_streaming->fps = fps;
                if (bitrate > 0) config->max_config->preview_streaming->bitrate = bitrate;
                config->max_config->preview_streaming->stream = stream;
                if (encoder) {
                    g_free(config->max_config->preview_streaming->encoder);
                    config->max_config->preview_streaming->encoder = encoder;
                }
                if (format) {
                    g_free(config->max_config->preview_streaming->format);
                    config->max_config->preview_streaming->format = format;
                }
            }
            
            /* Parse snapshot max config */
            const gchar *snapshot_max_section = find_json_section(max_config_section, "snapshot");
            if (snapshot_max_section && *snapshot_max_section == '{') {
                guint stream = extract_int_from_section(snapshot_max_section, "stream");
                guint width = extract_int_from_section(snapshot_max_section, "width");
                guint height = extract_int_from_section(snapshot_max_section, "height");
                guint fps = extract_int_from_section(snapshot_max_section, "fps");
                guint bitrate = extract_int_from_section(snapshot_max_section, "bitrate");
                gchar *encoder = extract_string_from_section(snapshot_max_section, "encoder");
                gchar *format = extract_string_from_section(snapshot_max_section, "format");
                
                if (width > 0) config->max_config->snapshot->width = width;
                if (height > 0) config->max_config->snapshot->height = height;
                if (fps > 0) config->max_config->snapshot->fps = fps;
                if (bitrate > 0) config->max_config->snapshot->bitrate = bitrate;
                config->max_config->snapshot->stream = stream;
                if (encoder) {
                    g_free(config->max_config->snapshot->encoder);
                    config->max_config->snapshot->encoder = encoder;
                }
                if (format) {
                    g_free(config->max_config->snapshot->format);
                    config->max_config->snapshot->format = format;
                }
            }
        }

        /*
         * Parse current_config section
         *
         * 结构与 max_config 相同：recording / preview_streaming / snapshot
         * 使用与 max_config 相同的解析逻辑，但写入 config->current_config。
         */
        const gchar *current_config_section = find_json_section(contents, "current_config");
        if (current_config_section && config->current_config) {
            /* recording current config */
            const gchar *recording_cur_section = find_json_section(current_config_section, "recording");
            if (recording_cur_section && *recording_cur_section == '{') {
                guint stream = extract_int_from_section(recording_cur_section, "stream");
                guint width  = extract_int_from_section(recording_cur_section, "width");
                guint height = extract_int_from_section(recording_cur_section, "height");
                guint fps    = extract_int_from_section(recording_cur_section, "fps");
                guint bitrate = extract_int_from_section(recording_cur_section, "bitrate");
                gchar *encoder = extract_string_from_section(recording_cur_section, "encoder");
                gchar *format  = extract_string_from_section(recording_cur_section, "format");

                if (width > 0)  config->current_config->recording->width  = width;
                if (height > 0) config->current_config->recording->height = height;
                if (fps > 0)    config->current_config->recording->fps    = fps;
                if (bitrate > 0) config->current_config->recording->bitrate = bitrate;
                config->current_config->recording->stream = stream; /* stream 可以为 0 */
                if (encoder) {
                    g_free(config->current_config->recording->encoder);
                    config->current_config->recording->encoder = encoder;
                }
                if (format) {
                    g_free(config->current_config->recording->format);
                    config->current_config->recording->format = format;
                }
            }

            /* preview_streaming current config */
            const gchar *preview_cur_section = find_json_section(current_config_section, "preview_streaming");
            if (preview_cur_section && *preview_cur_section == '{') {
                guint stream = extract_int_from_section(preview_cur_section, "stream");
                guint width  = extract_int_from_section(preview_cur_section, "width");
                guint height = extract_int_from_section(preview_cur_section, "height");
                guint fps    = extract_int_from_section(preview_cur_section, "fps");
                guint bitrate = extract_int_from_section(preview_cur_section, "bitrate");
                gchar *encoder = extract_string_from_section(preview_cur_section, "encoder");
                gchar *format  = extract_string_from_section(preview_cur_section, "format");

                if (width > 0)  config->current_config->preview_streaming->width  = width;
                if (height > 0) config->current_config->preview_streaming->height = height;
                if (fps > 0)    config->current_config->preview_streaming->fps    = fps;
                if (bitrate > 0) config->current_config->preview_streaming->bitrate = bitrate;
                config->current_config->preview_streaming->stream = stream;
                if (encoder) {
                    g_free(config->current_config->preview_streaming->encoder);
                    config->current_config->preview_streaming->encoder = encoder;
                }
                if (format) {
                    g_free(config->current_config->preview_streaming->format);
                    config->current_config->preview_streaming->format = format;
                }
            }

            /* snapshot current config */
            const gchar *snapshot_cur_section = find_json_section(current_config_section, "snapshot");
            if (snapshot_cur_section && *snapshot_cur_section == '{') {
                guint stream = extract_int_from_section(snapshot_cur_section, "stream");
                guint width  = extract_int_from_section(snapshot_cur_section, "width");
                guint height = extract_int_from_section(snapshot_cur_section, "height");
                guint fps    = extract_int_from_section(snapshot_cur_section, "fps");
                guint bitrate = extract_int_from_section(snapshot_cur_section, "bitrate");
                gchar *encoder = extract_string_from_section(snapshot_cur_section, "encoder");
                gchar *format  = extract_string_from_section(snapshot_cur_section, "format");

                if (width > 0)  config->current_config->snapshot->width  = width;
                if (height > 0) config->current_config->snapshot->height = height;
                if (fps > 0)    config->current_config->snapshot->fps    = fps;
                if (bitrate > 0) config->current_config->snapshot->bitrate = bitrate;
                config->current_config->snapshot->stream = stream;
                if (encoder) {
                    g_free(config->current_config->snapshot->encoder);
                    config->current_config->snapshot->encoder = encoder;
                }
                if (format) {
                    g_free(config->current_config->snapshot->format);
                    config->current_config->snapshot->format = format;
                }
            }
        }

        /* Parse storage section */
        const gchar *storage_section = find_json_section(contents, "storage");
        if (storage_section) {
            /* Find "directories" section within storage section */
            const gchar *directories_section = find_json_section(storage_section, "directories");
            
            if (directories_section && *directories_section == '{') {
                gchar *photo_dir = extract_string_from_section(directories_section, "photo");
                gchar *video_dir = extract_string_from_section(directories_section, "video");
                if (photo_dir) {
                    g_free(config->storage->directories->photo_dir);
                    config->storage->directories->photo_dir = photo_dir;
                }
                if (video_dir) {
                    g_free(config->storage->directories->video_dir);
                    config->storage->directories->video_dir = video_dir;
                }
            }
        }

        g_free(contents);
        g_print("[INFO] Camera configuration loaded successfully\n");
    } else {
        if (error) {
            g_printerr("[WARNING] Failed to load config file %s: %s. Using defaults.\n", 
                      config_file ? config_file : "(null)", error->message);
            g_error_free(error);
        }
        config = camera_config_get_default();
        g_print("[INFO] Using default camera configuration\n");
    }

    return config;
}

/* Free configuration structure */
void camera_config_free(camera_config_t *config)
{
    if (!config) return;

    if (config->network) {
        g_free(config->network->ip_address);
        g_free(config->network->subnet_mask);
        g_free(config->network->gateway);
        g_free(config->network);
    }

    if (config->wifi) {
        g_free(config->wifi->ap_name);
        g_free(config->wifi->default_password);
        g_free(config->wifi);
    }

    if (config->camera) {
        if (config->camera->resolutions) {
            g_array_free(config->camera->resolutions, TRUE);
        }
        if (config->camera->encoders) {
            g_array_free(config->camera->encoders, TRUE);
        }
        if (config->camera->framerates) {
            g_array_free(config->camera->framerates, TRUE);
        }
        if (config->camera->default_settings) {
            g_free(config->camera->default_settings->resolution);
            g_free(config->camera->default_settings->encoder);
            g_free(config->camera->default_settings->stream_type);
            g_free(config->camera->default_settings);
        }
        if (config->camera->snapshot_settings) {
            g_free(config->camera->snapshot_settings->resolution);
            g_free(config->camera->snapshot_settings->encoder);
            g_free(config->camera->snapshot_settings->format);
            g_free(config->camera->snapshot_settings);
        }
        if (config->camera->max_resolution) {
            g_free(config->camera->max_resolution->name);
            g_free(config->camera->max_resolution);
        }
        g_free(config->camera);
    }

    if (config->audio) {
        g_free(config->audio->encoder);
        g_free(config->audio);
    }

    if (config->storage) {
        if (config->storage->sd_card) {
            g_free(config->storage->sd_card->mount_point);
            g_free(config->storage->sd_card);
        }
        if (config->storage->directories) {
            g_free(config->storage->directories->photo_dir);
            g_free(config->storage->directories->video_dir);
            g_free(config->storage->directories);
        }
        g_free(config->storage);
    }

    if (config->streaming) {
        if (config->streaming->rtsp) {
            g_free(config->streaming->rtsp->mount_point);
            g_free(config->streaming->rtsp->url_template);
            g_free(config->streaming->rtsp);
        }
        if (config->streaming->vod_rtsp) {
            g_free(config->streaming->vod_rtsp->mount_point_prefix);
            g_free(config->streaming->vod_rtsp->url_template);
            g_free(config->streaming->vod_rtsp);
        }
        g_free(config->streaming);
    }

    if (config->recording) {
        g_free(config->recording->video_format);
        g_free(config->recording->max_resolution);
        g_free(config->recording->encoder);
        g_free(config->recording);
    }

    if (config->max_config) {
        if (config->max_config->recording) {
            g_free(config->max_config->recording->encoder);
            g_free(config->max_config->recording->format);
            g_free(config->max_config->recording);
        }
        if (config->max_config->preview_streaming) {
            g_free(config->max_config->preview_streaming->encoder);
            g_free(config->max_config->preview_streaming->format);
            g_free(config->max_config->preview_streaming);
        }
        if (config->max_config->snapshot) {
            g_free(config->max_config->snapshot->encoder);
            g_free(config->max_config->snapshot->format);
            g_free(config->max_config->snapshot);
        }
        g_free(config->max_config);
    }

    if (config->current_config) {
        if (config->current_config->recording) {
            g_free(config->current_config->recording->encoder);
            g_free(config->current_config->recording->format);
            g_free(config->current_config->recording);
        }
        if (config->current_config->preview_streaming) {
            g_free(config->current_config->preview_streaming->encoder);
            g_free(config->current_config->preview_streaming->format);
            g_free(config->current_config->preview_streaming);
        }
        if (config->current_config->snapshot) {
            g_free(config->current_config->snapshot->encoder);
            g_free(config->current_config->snapshot->format);
            g_free(config->current_config->snapshot);
        }
        g_free(config->current_config);
    }

    g_free(config->sw_version);
    g_free(config->sw_last_updated);
    g_free(config->sdk_version);
    g_free(config->isp_version);
    g_free(config->cvflow_version);
    g_free(config->hw_version);

    g_free(config);
}

/* Helper: print a single stream item (recording / preview / snapshot) */
static void print_stream_item(const camera_stream_config_item_t *item, const gchar *name)
{
    if (!item) return;
    g_print("    %s:\n", name);
    g_print("      stream=%u width=%u height=%u fps=%u bitrate=%u\n",
            item->stream, item->width, item->height, item->fps, item->bitrate);
    g_print("      encoder=%s format=%s\n",
            item->encoder ? item->encoder : "(null)",
            item->format ? item->format : "(null)");
}

/**
 * camera_config_print_stream_config - Print stream config for debugging
 * @stream_cfg: stream config (recording / preview_streaming / snapshot), may be NULL
 * @label: optional label (e.g. "Max", "Current", "Runtime"); if NULL, "Stream Config" is used
 */
void camera_config_print_stream_config(const camera_stream_config_t *stream_cfg, const gchar *label)
{
    const gchar *title = label && label[0] ? label : "Stream Config";
    g_print("[Stream Config] %s\n", title);
    if (!stream_cfg) {
        g_print("  (null)\n");
        return;
    }
    print_stream_item(stream_cfg->recording,         "recording");
    print_stream_item(stream_cfg->preview_streaming, "preview_streaming");
    print_stream_item(stream_cfg->snapshot,          "snapshot");
}

void camera_config_print(const camera_config_t *config)
{
    if (!config) {
        g_print("Camera configuration is NULL\n");
        return;
    }

    g_print("Camera Configuration:\n");
    /* Network */
    if (config->network) {
        g_print("  Network:\n");
        g_print("    IP Address: %s\n",   config->network->ip_address);
        g_print("    Subnet Mask: %s\n", config->network->subnet_mask);
        g_print("    Gateway: %s\n",     config->network->gateway);
        g_print("    HTTP Port: %u\n",   config->network->http_port);
        g_print("    RTSP Port: %u\n",   config->network->rtsp_port);
        g_print("    VOD RTSP Port: %u\n", config->network->vod_rtsp_port);
    }

    /* WiFi */
    if (config->wifi) {
        g_print("  WiFi:\n");
        g_print("    AP Name: %s\n",          config->wifi->ap_name);
        g_print("    Default Password: %s\n", config->wifi->default_password);
    }

    /* Camera default settings */
    if (config->camera && config->camera->default_settings) {
        g_print("  Camera Default:\n");
        g_print("    Resolution: %s (%ux%u)\n",
                config->camera->default_settings->resolution,
                config->camera->default_settings->width,
                config->camera->default_settings->height);
        g_print("    Encoder: %s\n",    config->camera->default_settings->encoder);
        g_print("    Bitrate: %u\n",    config->camera->default_settings->bitrate);
        g_print("    FPS: %u\n",        config->camera->default_settings->fps);
        g_print("    Stream Type: %s\n", config->camera->default_settings->stream_type);
    }

    /* Audio */
    if (config->audio) {
        g_print("  Audio:\n");
        g_print("    Enabled: %s\n", config->audio->enabled ? "Yes" : "No");
        if (config->audio->enabled && config->audio->encoder) {
            g_print("    Encoder: %s\n", config->audio->encoder);
        }
    }

    /* Storage */
    if (config->storage) {
        g_print("  Storage:\n");
        g_print("    SD Card Mount Point: %s\n",
                (config->storage->sd_card && config->storage->sd_card->mount_point)
                    ? config->storage->sd_card->mount_point : "N/A");
        if (config->storage->sd_card) {
            g_print("    SD Card Capacity: %u GB\n", config->storage->sd_card->capacity_gb);
        }
        if (config->storage->directories) {
            g_print("    Photo Directory: %s\n", config->storage->directories->photo_dir);
            g_print("    Video Directory: %s\n", config->storage->directories->video_dir);
        }
    }

    /* Max / Current stream config (reuse dedicated print for debugging) */
    if (config->max_config)
        camera_config_print_stream_config(config->max_config, "Max Config");
    if (config->current_config)
        camera_config_print_stream_config(config->current_config, "Current Config");
}