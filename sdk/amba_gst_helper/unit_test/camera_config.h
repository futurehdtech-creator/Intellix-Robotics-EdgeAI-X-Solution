/*
 * camera_config.h - Camera Configuration Header File
 *
 * This header file defines the configuration structure and functions
 * for loading camera settings from camera_config.json file.
 *
 * History:
 *   2025/01/XX - Created
 *
 * Copyright (C) 2025 Ambarella International LP
 */

#ifndef CAMERA_CONFIG_H
#define CAMERA_CONFIG_H

#include <glib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Network configuration */
typedef struct {
    gchar *ip_address;
    gchar *subnet_mask;
    gchar *gateway;
    guint http_port;
    guint rtsp_port;
    guint vod_rtsp_port;
} camera_network_config_t;

/* WiFi configuration */
typedef struct {
    gchar *ap_name;
    gchar *default_password;
} camera_wifi_config_t;

/* Camera resolution entry */
typedef struct {
    gchar *name;
    guint width;
    guint height;
    guint fps;  /* 0 if not specified */
} camera_resolution_t;

/* Camera encoder entry */
typedef struct {
    gchar *name;
    gchar *code;
} camera_encoder_t;

/* Default camera settings */
typedef struct {
    gchar *resolution;
    guint width;
    guint height;
    gchar *encoder;
    guint bitrate;
    guint fps;
    gchar *stream_type;
} camera_default_settings_t;

/* Snapshot settings */
typedef struct {
    gchar *resolution;
    guint width;
    guint height;
    gchar *encoder;
    guint fps;
    gchar *format;
} camera_snapshot_settings_t;

/* Max resolution settings */
typedef struct {
    gchar *name;
    guint width;
    guint height;
} camera_max_resolution_t;

/* Camera configuration */
typedef struct {
    GArray *resolutions;           /* Array of camera_resolution_t */
    GArray *encoders;              /* Array of camera_encoder_t */
    GArray *framerates;            /* Array of guint */
    camera_default_settings_t *default_settings;
    camera_snapshot_settings_t *snapshot_settings;
    camera_max_resolution_t *max_resolution;
} camera_settings_t;

/* Audio configuration */
typedef struct {
    gchar *encoder;
    gboolean enabled;
} camera_audio_config_t;

/* Storage configuration */
typedef struct {
    gchar *mount_point;
    guint capacity_gb;
} camera_sd_card_t;

typedef struct {
    gchar *photo_dir;
    gchar *video_dir;
} camera_directories_t;

typedef struct {
    camera_sd_card_t *sd_card;
    camera_directories_t *directories;
} camera_storage_config_t;

/* Streaming configuration */
typedef struct {
    gboolean enabled;
    guint port;
    gchar *mount_point;
    gchar *url_template;
} camera_rtsp_config_t;

typedef struct {
    gboolean enabled;
    guint port;
    gchar *mount_point_prefix;
    gchar *url_template;
} camera_vod_rtsp_config_t;

typedef struct {
    camera_rtsp_config_t *rtsp;
    camera_vod_rtsp_config_t *vod_rtsp;
    gboolean rtmp_enabled;
} camera_streaming_config_t;

/* Recording configuration */
typedef struct {
    guint default_bitrate;
    guint max_files;
    guint max_file_duration_minutes;
    gboolean loop_recording;
    gchar *video_format;
    gchar *max_resolution;
    gchar *encoder;
} camera_recording_config_t;

/* Max configuration */
typedef struct {
    guint stream;      /* Stream ID for encoding */
    guint width;
    guint height;
    guint fps;
    guint bitrate;
    gchar *encoder;
    gchar *format;
} camera_stream_config_item_t;

typedef struct {
    camera_stream_config_item_t *recording;
    camera_stream_config_item_t *preview_streaming;
    camera_stream_config_item_t *snapshot;
} camera_stream_config_t;

/* Complete camera configuration */
typedef struct {
    camera_wifi_config_t *wifi;
    camera_network_config_t *network;
    camera_settings_t *camera;
    camera_audio_config_t *audio;
    camera_storage_config_t *storage;
    camera_streaming_config_t *streaming;
    camera_recording_config_t *recording;
    camera_stream_config_t *max_config;
    camera_stream_config_t *current_config;
    
    /* Version information */
    gchar *sw_version;
    gchar *sw_last_updated;
    gchar *sdk_version;
    gchar *isp_version;
    gchar *cvflow_version;
    gchar *hw_version;
} camera_config_t;

/* Function prototypes */
camera_config_t *camera_config_load(const gchar *config_file);
void camera_config_free(camera_config_t *config);
camera_config_t *camera_config_get_default(void);
void camera_config_print(const camera_config_t *config);

/* Print stream config (recording / preview_streaming / snapshot) for debugging */
void camera_config_print_stream_config(const camera_stream_config_t *stream_cfg, const gchar *label);

#ifdef __cplusplus
}
#endif

#endif /* CAMERA_CONFIG_H */
