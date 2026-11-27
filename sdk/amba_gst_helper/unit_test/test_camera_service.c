/*
 * test_camera_service.c - Enhanced Camera Service Application
 *
 * This application provides comprehensive camera management features:
 * - Camera parameter configuration (format, resolution, bitrate, stream_id)
 * - Multiple stream recording management
 * - Multiple live RTSP streaming management
 * - Snapshot capture with photo management (list, download, preview)
 * - VOD RTSP streaming for recorded videos
 *
 * History:
 *   2025/01/XX - Enhanced version with multi-stream support and VOD
 *
 * Copyright (C) 2025 Ambarella International LP
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <dirent.h>
#include <time.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <gst/gst.h>
#include <gst/rtsp-server/rtsp-server.h>
#include <libsoup/soup.h>
#include <sys/statvfs.h>
// #include <gst/pbutils/pbutils.h>
#include <sys/wait.h>

#include <iav_ioctl.h>
#include "img_flow_api.h"

#include "amba_gst_helper_if.h"
#include "camera_config.h"


typedef struct {
    gint stream_id;
    const gchar *format;
    gint width;
    gint height;
    gint bitrate;
    gint fps;
    gint quality;
    gint chan_id;
    gint srcbuf_id;
    gint canvas_id;
    gint srcbuf_input_offset_x;
    gint srcbuf_input_offset_y;
    gint srcbuf_input_width;
    gint srcbuf_input_height;
    gint srcbuf_output_offset_x;
    gint srcbuf_output_offset_y;
    gint srcbuf_output_width;
    gint srcbuf_output_height;
    gint stream_output_offset_x;
    gint stream_output_offset_y;
    gint stream_output_width;
    gint stream_output_height;
    gint stop_before_start;
    gint idr_interval;
    gint gop;
    gint m;
    gint n;
    gboolean ucRetartPipeline;
    gboolean ucflagResolutionChange;
    gboolean ucJustUpdateParams;
    const gchar *frame_factor;
    const gchar *bc;
    const gchar *vbr_bitrate;
    const gchar *interpipe_name;
    gboolean use_enc_property;
    const gchar *source_name;
} video_pipeline_cfg_t;

#define MAX_RECORD_STREAMS 32
#define MAX_LIVE_STREAMS 16
#define MAX_SNAPSHOT_ID_LEN 64
#define DEFAULT_SNAPSHOT_DIR "/sdcard/mmcblk0p7/DCIM/PHOTO/"
#define DEFAULT_RECORD_DIR "/sdcard/mmcblk0p7/DCIM/VIDEO/"
#define DEFAULT_INTERPIPE_VIDEO_NAME "video_pipe"
#define DEFAULT_INTERPIPE_AUDIO_NAME "audio_pipe"
#define CAMERA_CONFIG_FILE "camera_config.json"

/* Runtime-configurable directories (can be overridden by config file) */
static gchar *snapshot_dir = NULL;
static gchar *record_dir = NULL;

#define SNAPSHOT_DIR (snapshot_dir ? snapshot_dir : DEFAULT_SNAPSHOT_DIR)
#define RECORD_DIR (record_dir ? record_dir : DEFAULT_RECORD_DIR)

static guint rtsp_port = 8554;
static guint vod_rtsp_port = 8555;  // Different port for VOD RTSP server
static guint http_port = 8080;
static const char* isp_service_host = "127.0.0.1";
static guint isp_service_port = 10000;
static const char* system_manager_host = "127.0.0.1";
static guint system_manager_port = 10001;
GstRTSPMediaFactory *g_factory = NULL;
GstRTSPServer       *g_server  = NULL;

/* video parameters exposed via HTTP */
static gchar *video_format = NULL; /* h264, h265, mjpeg */
static gint video_width = 1920;
static gint video_height = 1080;
static gint video_bitrate = 800000; /* bits per second */
static gint video_stream_id = 0;
static gint video_fps = 30; /* frames per second */
static gint video_gop = 30; /* GOP size (Group of Pictures) */
static gchar *video_profile = NULL; /* H264/H265 profile (baseline, main, high) */
static gchar *video_level = NULL; /* H264/H265 level (3.0, 3.1, 4.0, etc.) */
static gint video_quality = 80; /* MJPEG quality (0-100) */
static gint video_idr_interval = 0; /* IDR interval (0 = use default) */
static gint video_m = 0; /* M for M/N GOP (dynamic) */
static gint video_n = 0; /* N for M/N GOP (dynamic) */
static const char *interpipe_video_name = DEFAULT_INTERPIPE_VIDEO_NAME;
static const char *interpipe_audio_name = DEFAULT_INTERPIPE_AUDIO_NAME;

#define MAX_VIDEO_STREAMS 8
static video_pipeline_cfg_t g_astVideo_stream_configs[MAX_VIDEO_STREAMS] = {0};
/* 前端目标 video stream 参数临时保存；pipeline 创建/重启时从此读取，GET /params 从此返回 */
static video_pipeline_cfg_t g_stVideo_stream_configs = {0};

camera_config_t *g_pstConfig = NULL;

/**
 * 将当前静态变量同步到 g_stVideo_stream_configs，供 GET /params 返回及 pipeline 创建使用
 */
static void sync_static_vars_to_video_stream_config(void)
{
    g_stVideo_stream_configs.stream_id = video_stream_id;
    g_stVideo_stream_configs.format = video_format ? video_format : "h264";
    g_stVideo_stream_configs.width = video_width;
    g_stVideo_stream_configs.height = video_height;
    g_stVideo_stream_configs.fps = video_fps;
    g_stVideo_stream_configs.bitrate = video_bitrate;
    g_stVideo_stream_configs.gop = video_gop;
    g_stVideo_stream_configs.quality = video_quality;
    g_stVideo_stream_configs.idr_interval = video_idr_interval;
    g_stVideo_stream_configs.m = video_m;
    g_stVideo_stream_configs.n = video_n;
}

/* audio parameters */
static gboolean audio_enabled = FALSE;
static gchar *audio_format = NULL; /* opus, aac */
static const char *audio_source_element = "alsasrc";
static const char *audio_encoder = "opusenc";

/* gst objects for venccap-based pipeline */
static GstElement *video_source_pipeline = NULL;
static GstElement *video_source_element = NULL; /* amba_venccap2 element for dynamic property updates */
static GstElement *audio_source_pipeline = NULL;
static GstRTSPMediaFactory *factory = NULL;
static GstRTSPServer *rtsp_server = NULL;
static GHashTable *live_stream_factories = NULL; /* mount -> factory mapping */
guint rtsp_source_id = 0;

//video_pipeline0 stream0的管道
static GstElement *video0_source_pipeline = NULL;
static GstElement *video0_source_element = NULL; 
static char*video0_format = NULL;

static GMainLoop *main_loop;

/* Multiple recording streams */
typedef struct {
    gchar *id;              /* unique ID for this recording */
    GstElement *pipeline;
    gchar *file_path;
    gint stream_id;
    gchar *format;
    int MaxFile; /* maximum number of files */
    unsigned long long MaxSizeTime; /* maximum size in time (minutes)*/
    time_t start_time;
    time_t end_time;
} record_stream_t;

/* RTMP streaming streams */
typedef struct {
    gchar *id;              /* unique ID for this stream */
    GstElement *pipeline;
    gchar *rtmp_url;        /* RTMP push URL */
    gint video_stream_id;   /* video stream ID */
    gboolean audio_enabled; /* whether audio is enabled */
    gchar *video_format;    /* video format */
    gchar *audio_format;    /* audio format */
    time_t start_time;
} rtmp_stream_t;

static GHashTable *record_streams = NULL; /* id -> record_stream_t */
static pthread_mutex_t record_lock = PTHREAD_MUTEX_INITIALIZER;
static gint record_counter = 0;

static GHashTable *rtmp_streams = NULL; /* id -> rtmp_stream_t */
static pthread_mutex_t rtmp_lock = PTHREAD_MUTEX_INITIALIZER;
static gint rtmp_counter = 0;

/* VOD RTSP server context */
static void *vod_rtsp_ctx = NULL;

// Simple bus message handler
static void on_bus_message(GstBus * bus, GstMessage * message, gpointer user_data)
{
    (void)bus;
    GstElement *pipeline = GST_ELEMENT(user_data);
    const gchar *pipeline_name = GST_OBJECT_NAME(pipeline);

    switch (GST_MESSAGE_TYPE(message)) {
        case GST_MESSAGE_ERROR: {
            GError *err;
            gchar *debug;
            gst_message_parse_error(message, &err, &debug);
            g_printerr("%s: Error: %s\n", pipeline_name, err->message);
            g_error_free(err);
            g_free(debug);
            break;
        }
        case GST_MESSAGE_WARNING: {
            GError *err;
            gchar *debug;
            gst_message_parse_warning(message, &err, &debug);
            g_printerr("%s: Warning: %s\n", pipeline_name, err->message);
            g_error_free(err);
            g_free(debug);
            break;
        }
        case GST_MESSAGE_EOS:
            g_print("%s: End of stream\n", pipeline_name);
            break;
        default:
            break;
    }
}

// Helpers for parsers / payloaders
static const char * get_video_parser(const char * format)
{
    if (!format || strcmp(format, "h264") == 0) return "h264parse";
    if (strcmp(format, "h265") == 0 || strcmp(format, "hevc") == 0) return "h265parse";
    if (strcmp(format, "mjpeg") == 0 || strcmp(format, "jpeg") == 0) return "identity";
    return "h264parse";
}

static const char * get_video_payloader(const char * format)
{
    if (!format || strcmp(format, "h264") == 0) return "rtph264pay";
    if (strcmp(format, "h265") == 0 || strcmp(format, "hevc") == 0) return "rtph265pay";
    if (strcmp(format, "mjpeg") == 0 || strcmp(format, "jpeg") == 0) return "rtpjpegpay";
    return "rtph264pay";
}

// Helper functions for audio parsers / payloaders
static const char * get_audio_parser(const char * format, const char * encoder)
{
    if (format) {
        if (strcmp(format, "opus") == 0) return "opusparse";
        if (strcmp(format, "aac") == 0) return "aacparse";
    }
    if (encoder) {
        if (strstr(encoder, "opus")) return "opusparse";
        if (strstr(encoder, "aac")) return "aacparse";
    }
    return "opusparse";  // default
}

static const char * get_audio_payloader(const char * format, const char * encoder)
{
    if (format) {
        if (strcmp(format, "opus") == 0) return "rtpopuspay";
        if (strcmp(format, "aac") == 0) return "rtpmp4apay";
    }
    if (encoder) {
        if (strstr(encoder, "opus")) return "rtpopuspay";
        if (strstr(encoder, "aac")) return "rtpmp4apay";
    }
    return "rtpopuspay";  // default
}

static const gchar * normalize_video_format(const gchar *fmt)
{
    if (!fmt || !*fmt) {
        return "h264";
    }
    if (g_strcmp0(fmt, "hevc") == 0) {
        return "h265";
    }
    if (g_strcmp0(fmt, "jpeg") == 0) {
        return "mjpeg";
    }
    return fmt;
}

static gchar * build_video_caps_string(const gchar *fmt, gint fps)
{
    const gchar *format = normalize_video_format(fmt);
    gint effective_fps = fps > 0 ? fps : 30;

    if (g_strcmp0(format, "h265") == 0) {
        return g_strdup_printf("video/x-h265, stream-format=byte-stream, alignment=nal, framerate=%d/1",
            effective_fps);
    }
    if (g_strcmp0(format, "h264") == 0) {
        return g_strdup_printf("video/x-h264, stream-format=byte-stream, alignment=nal, framerate=%d/1",
            effective_fps);
    }

    /* MJPEG or unknown format keeps raw bitstream without explicit caps */
    return g_strdup("");
}

static gchar * build_single_enc_clause(const video_pipeline_cfg_t *cfg)
{
    GString *enc = NULL;
    const gchar *format = NULL;
    const gchar *frame_factor = NULL;

    if (!cfg) {
        return NULL;
    }

    format = normalize_video_format(cfg->format);
    frame_factor = cfg->frame_factor;
    enc = g_string_new(NULL);

    g_string_append_printf(enc,
        "stream_id:%d,stop:%d,canvas-id:%d,type:%s,stream-output:0.0.%d.%d",
        cfg->stream_id,
        cfg->stop_before_start,
        cfg->canvas_id,
        format,
        cfg->width,
        cfg->height);

    if (cfg->bc && *cfg->bc) {
        g_string_append_printf(enc, ",bc:%s", cfg->bc);
        if (cfg->vbr_bitrate && *cfg->vbr_bitrate) {
            g_string_append_printf(enc, ",vbr_bitrate:%s", cfg->vbr_bitrate);
        }
    } else if (cfg->bitrate > 0) {
        g_string_append_printf(enc, ",bitrate:%d", cfg->bitrate);
    }

    if (frame_factor && *frame_factor) {
        g_string_append_printf(enc, ",frame_factor:%s", frame_factor);
    } else if (cfg->fps > 0) {
        g_string_append_printf(enc, ",frame_factor:1/%d", cfg->fps);
    }

    if (cfg->idr_interval > 0) {
        g_string_append_printf(enc, ",idr_interval:%d", cfg->idr_interval);
    }
    if (cfg->m > 0) {
        g_string_append_printf(enc, ",M:%d", cfg->m);
    }
    if (cfg->n > 0) {
        g_string_append_printf(enc, ",N:%d", cfg->n);
    }

    if (g_strcmp0(format, "mjpeg") == 0) {
        g_string_append_printf(enc, ",quality:%d", cfg->quality);
    }

    g_string_append(enc, ",start:1");
    return g_string_free(enc, FALSE);
}

static gchar * build_multi_enc_string(const video_pipeline_cfg_t *cfgs, guint count)
{
    GString *enc = NULL;
    guint i = 0;

    if (!cfgs || count == 0) {
        return NULL;
    }

    enc = g_string_new(NULL);
    for (i = 0; i < count; ++i) {
        gchar *clause = build_single_enc_clause(&cfgs[i]);
        if (!clause) {
            continue;
        }
        if (enc->len > 0) {
            g_string_append(enc, ",\\\n");
        }
        g_string_append(enc, clause);
        g_free(clause);
    }

    if (enc->len == 0) {
        g_string_free(enc, TRUE);
        return NULL;
    }

    return g_string_free(enc, FALSE);
}

static gchar * build_video_source_launch_line(const video_pipeline_cfg_t *cfg)
{
    gchar *caps_str = NULL;
    gchar *enc = NULL;
    gchar *launch_line = NULL;
    const gchar *source_name = NULL;
    const gchar *interpipe_name = NULL;

    if (!cfg) {
        return NULL;
    }

    source_name = (cfg->source_name && *cfg->source_name) ? cfg->source_name : "venccap";
    interpipe_name = (cfg->interpipe_name && *cfg->interpipe_name) ? cfg->interpipe_name : DEFAULT_INTERPIPE_VIDEO_NAME;

    caps_str = build_video_caps_string(cfg->format, cfg->fps);
    if (cfg->use_enc_property) {
        video_pipeline_cfg_t single_cfg[1];
        memset(single_cfg, 0, sizeof(single_cfg));
        single_cfg[0] = *cfg;
        enc = build_multi_enc_string(single_cfg, 1);
    }

    if (enc && *enc) {
        if (caps_str && *caps_str) {
            launch_line = g_strdup_printf(
                "amba_venccap2 name=%s stream-id=%d enc=%s ! %s ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",
                source_name, cfg->stream_id, enc, caps_str, interpipe_name);
        } else {
            launch_line = g_strdup_printf(
                "amba_venccap2 name=%s stream-id=%d enc=%s ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",
                source_name, cfg->stream_id, enc, interpipe_name);
        }
    } else {
        if (caps_str && *caps_str) {
            launch_line = g_strdup_printf(
                "amba_venccap2 name=%s stream-id=%d ! %s ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",
                source_name, cfg->stream_id, caps_str, interpipe_name);
        } else {
            launch_line = g_strdup_printf(
                "amba_venccap2 name=%s stream-id=%d ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",
                source_name, cfg->stream_id, interpipe_name);
        }
    }

    g_free(caps_str);
    g_free(enc);
    return launch_line;
}

/* Build enc string compatible with amba_venccap2 with extended parameters */
/* gst-launch-1.0 -v -e amba_venccap stream-id=0 enc=stream_id:0,stop:1,canvas-id:0,type:h265,stream-output:0.0.1920.1080,frame_factor:1/15,idr_interval:1,M:1,N:30,start:1 */
/* gst-launch-1.0 -v -e amba_venccap2 stream-id=0 enc=stream_id:1,stop:1,chan-id:0,canvas-id:1,srcbuf-id:2,srcbuf-input:0.0.3840.2160,srcbuf-output:0.0.1280.720,type:h264,stream-output:0.0.1280.720,start:1 */
static gchar * build_enc_string(gint stream_id, const char *fmt, gint w, gint h, gint br)
{
    /* Basic format: stream_id:%d,type:%s,stream-output:0.0.W.H,bitrate:%d,start:1
     * Extended format can include: fps, gop, profile, level, quality
     */
    GString *enc_str = g_string_new(NULL);
    
    g_string_append_printf(enc_str, "stream_id:%d,type:%s,stream-output:0.0.%d.%d,bitrate:%d",
        stream_id, fmt ? fmt : "h264", w, h, br);
    
    /* Add frame_factor if set */
    if (video_fps > 0) {
        g_string_append_printf(enc_str, ",frame_factor:%d/%d", video_fps, video_fps);
    }

    #if 0
    /* Add GOP size if set M:1,N:30 */
    if (video_gop > 0) {
        g_string_append_printf(enc_str, ",gop:%d", video_gop);
    }
    
    /* Add profile for H264/H265 */
    if (video_profile && (strcmp(fmt, "h264") == 0 || strcmp(fmt, "h265") == 0)) {
        g_string_append_printf(enc_str, ",profile:%s", video_profile);
    }
    
    /* Add level for H264/H265 */
    if (video_level && (strcmp(fmt, "h264") == 0 || strcmp(fmt, "h265") == 0)) {
        g_string_append_printf(enc_str, ",level:%s", video_level);
    }
    #endif
    
    /* Add quality for MJPEG */
    if (strcmp(fmt, "mjpeg") == 0 || strcmp(fmt, "jpeg") == 0) {
        g_string_append_printf(enc_str, ",quality:%d", video_quality);
    }
    
    g_string_append(enc_str, ",start:1");
    
    gchar *result = g_strdup(enc_str->str);
    g_string_free(enc_str, TRUE);
    return result;
}

/* gst-launch-1.0 -v -e amba_venccap2 stream-id=0 enc=stream_id:1,stop:1,chan-id:0,canvas-id:1,srcbuf-id:2,srcbuf-input:0.0.3840.2160,srcbuf-output:0.0.1280.720,type:h264,stream-output:0.0.1280.720,start:1 */
static gchar * build_enc_string_ex(gint stream_id, const char *fmt, gint sw, gint sh, gint w, gint h, gint br)
{
    /* Basic format: stream_id:%d,type:%s,stream-output:0.0.W.H,bitrate:%d,start:1
     * Extended format can include: fps, gop, profile, level, quality
     */
    GString *enc_str = g_string_new(NULL);
    
    g_string_append_printf(enc_str, "stream_id:%d,stop:1,type:%s,chan-id:0,canvas-id:1,srcbuf-id:2,srcbuf-input:0.0.%d.%d,srcbuf-output:0.0.%d.%d,stream-output:0.0.%d.%d,bitrate:%d",
        stream_id, fmt ? fmt : "h264", sw, sh,w, h, w, h, br);
    
    /* Add frame_factor if set */
    if (video_fps > 0) {
        g_string_append_printf(enc_str, ",frame_factor:%d/%d", video_fps, video_fps);
    }

    #if 0
    /* Add GOP size if set M:1,N:30 */
    if (video_gop > 0) {
        g_string_append_printf(enc_str, ",gop:%d", video_gop);
    }
    
    /* Add profile for H264/H265 */
    if (video_profile && (strcmp(fmt, "h264") == 0 || strcmp(fmt, "h265") == 0)) {
        g_string_append_printf(enc_str, ",profile:%s", video_profile);
    }
    
    /* Add level for H264/H265 */
    if (video_level && (strcmp(fmt, "h264") == 0 || strcmp(fmt, "h265") == 0)) {
        g_string_append_printf(enc_str, ",level:%s", video_level);
    }
    #endif
    
    /* Add quality for MJPEG */
    if (strcmp(fmt, "mjpeg") == 0 || strcmp(fmt, "jpeg") == 0) {
        g_string_append_printf(enc_str, ",quality:%d", video_quality);
    }
    
    g_string_append(enc_str, ",start:1");
    
    gchar *result = g_strdup(enc_str->str);
    g_string_free(enc_str, TRUE);
    return result;
}

/* Update encoding parameters dynamically using g_object_set */
static int update_video_encoding_params_ex(int stream_id, video_pipeline_cfg_t *pStreatmCfg)
{
    // 步骤1：校验输入参数非空
    if (!pStreatmCfg) {
        g_printerr("[ERROR] Invalid input: pStreatmCfg is NULL\n");
        return -1;
    }

    pStreatmCfg->stream_id = stream_id;
    // 步骤2：获取 venccap 元件
    if (!video_source_element) {
        /* Try to get element from pipeline if it exists */
        if (video_source_pipeline) {
            video_source_element = gst_bin_get_by_name(GST_BIN(video_source_pipeline), "venccap");
            if (!video_source_element) {
                g_printerr("[WARNING] Could not find venccap element in pipeline, will recreate pipeline\n");
                return -1;
            }
        } else {
            g_printerr("[WARNING] Video source pipeline not created yet\n");
            return -1;
        }
    }
     // 步骤3：校验元件和管道有效性
    if (!GST_IS_ELEMENT(video_source_element) || !GST_IS_ELEMENT(video_source_pipeline)) {
        g_printerr("[ERROR] Invalid GStreamer element/pipeline\n");
        return -1;
    }

    // 步骤4：核心参数修改
    GString *enc = g_string_new(NULL);
    enc = build_single_enc_clause(pStreatmCfg);
    g_print("[DEBUG] enc = %s\n",enc->str);

    // 步骤3：配置 enc 复合属性（传递 GString 的 str 成员，获取 C 风格字符串）
    g_object_set(GST_OBJECT(video_source_element), "enc", enc->str, NULL);

    // 3. 回读属性值（使用 g_object_get）
    gchar *actual_enc_config = NULL; // 用于存储回读的属性值
    g_object_get(GST_OBJECT(video_source_element),
                 "enc", &actual_enc_config, // 传入变量地址，用于接收属性值
                 NULL);

    g_print("[DEBUG] actual_enc_config = %s\n",actual_enc_config);

    // 5. 释放回读得到的字符串资源（避免内存泄漏，g_object_get 会自动分配内存）
    if (actual_enc_config) {
        g_free(actual_enc_config);
    }

    // 步骤4：释放 GString（使用专属释放函数，第二个参数为 FALSE 表示同时释放内部字符串）
    g_string_free(enc, TRUE);
    enc = NULL; // 置空避免野指针

    // 步骤10：打印完整当前配置
    g_print("[INFO] Current full config: stream_id=%d, format=%s, resolution=%dx%d, bitrate=%d, fps=%d, gop=%d\n",
        stream_id,( video_format ? video_format : "h264"), video_width, video_height, video_bitrate, video_fps, video_gop);
    
    return 0;
}

/* Update encoding parameters dynamically using g_object_set */
static int update_video_encoding_params(int stream_id, const char*key,const char*valstr)
{
    // 步骤1：校验输入参数非空
    if (!key || !valstr) {
        g_printerr("[ERROR] Invalid input: key or valstr is NULL\n");
        return -1;
    }

    // 步骤2：获取 venccap 元件
    if (!video_source_element) {
        /* Try to get element from pipeline if it exists */
        if (video_source_pipeline) {
            video_source_element = gst_bin_get_by_name(GST_BIN(video_source_pipeline), "venccap");
            if (!video_source_element) {
                g_printerr("[WARNING] Could not find venccap element in pipeline, will recreate pipeline\n");
                return -1;
            }
        } else {
            g_printerr("[WARNING] Video source pipeline not created yet\n");
            return -1;
        }
    }
     // 步骤3：校验元件和管道有效性
    if (!GST_IS_ELEMENT(video_source_element) || !GST_IS_ELEMENT(video_source_pipeline)) {
        g_printerr("[ERROR] Invalid GStreamer element/pipeline\n");
        return -1;
    }

    // 步骤4：核心参数修改
    GString *enc = g_string_new(NULL);
    if(strcmp(key,"fps")==0){
        g_string_append_printf(enc, "stream_id:%d,%s:%s/%s",stream_id,"frame_factor",valstr,"30");
    }else{
        g_string_append_printf(enc, "stream_id:%d,%s:%s",stream_id,key,valstr);
    }
    

    g_print("[DEBUG] enc = %s\n",enc->str);

    // 步骤3：配置 enc 复合属性（传递 GString 的 str 成员，获取 C 风格字符串）
    g_object_set(GST_OBJECT(video_source_element), "enc", enc->str, NULL);

    // 3. 回读属性值（使用 g_object_get）
    gchar *actual_enc_config = NULL; // 用于存储回读的属性值
    g_object_get(GST_OBJECT(video_source_element),
                 "enc", &actual_enc_config, // 传入变量地址，用于接收属性值
                 NULL);

    g_print("[DEBUG] actual_enc_config = %s\n",actual_enc_config);

    // 5. 释放回读得到的字符串资源（避免内存泄漏，g_object_get 会自动分配内存）
    if (actual_enc_config) {
        g_free(actual_enc_config);
    }

    // 步骤4：释放 GString（使用专属释放函数，第二个参数为 FALSE 表示同时释放内部字符串）
    g_string_free(enc, TRUE);
    enc = NULL; // 置空避免野指针

    // 步骤10：打印完整当前配置
    g_print("[INFO] Current full config: stream_id=%d, format=%s, resolution=%dx%d, bitrate=%d, fps=%d, gop=%d\n",
        stream_id,( video_format ? video_format : "h264"), video_width, video_height, video_bitrate, video_fps, video_gop);
    
    return 0;
}


static int create_video_source_pipeline_with_stream_info(int stream_id, int flag, const char *video_format, int video_width, int video_height, int bitrate)
{
    GstBus *bus;
    gchar* caps_str = NULL;
    gchar *enc = NULL;
    gchar *launch_line = NULL;
    if(flag == 1) //restart the encode
    {
         enc = build_enc_string_ex(stream_id, video_format, 3840, 2160, video_width, video_height, bitrate);
    }
    else
    {
         enc = build_enc_string(stream_id, video_format, video_width, video_height, video_bitrate);
    }

    const char *interpipe_name = interpipe_video_name ? interpipe_video_name : DEFAULT_INTERPIPE_VIDEO_NAME;

    #if 1
    // build launch line: amba_venccap2 name=venccap stream-id={id} enc={enc} ! queue ! interpipesink
    if (g_strcmp0(video_format, "h265") == 0) {
        caps_str = g_strdup("video/x-h265, stream-format=byte-stream, alignment=nal, framerate=30/1");
    } else if (g_strcmp0(video_format, "h264") == 0) {
        // 同理：移除末尾的 ! 符号
        caps_str = g_strdup("video/x-h264, stream-format=byte-stream, alignment=nal, framerate=30/1");
    } else {
        // 其他格式默认无 caps
        caps_str = g_strdup("");
    }
    #endif

    // 拼接逻辑优化：仅在 caps_str 非空时添加 ! 分隔符
    if (enc && strlen(enc) > 0) {
        if (strlen(caps_str) > 0) {
            // 有 enc 且有 caps：enc ! caps ! queue
            launch_line = g_strdup_printf (
                "amba_venccap2 name=venccap stream-id=%d enc=%s ! %s ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",  // 补充同步参数
                stream_id, enc, caps_str, interpipe_name);
        } else {
            // 有 enc 但无 caps：enc ! queue
            launch_line = g_strdup_printf (
                "amba_venccap2 name=venccap stream-id=%d enc=%s ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",
                stream_id, enc, interpipe_name);
        }
    } else {
        if (strlen(caps_str) > 0) {
            // 无 enc 但有 caps：! caps ! queue
            launch_line = g_strdup_printf (
                "amba_venccap2 stream-id=%d ! %s ! queue ! "
                "interpipesink name=%s max-buffers=0",
                stream_id, caps_str, interpipe_name);
        } else {
            // 无 enc 且无 caps：直接 ! queue
            launch_line = g_strdup_printf (
                "amba_venccap2 stream-id=%d ! queue ! "
                "interpipesink name=%s max-buffers=0",
                stream_id, interpipe_name);
        }
    }

    g_print("[DEBUG] create_video_source_pipeline of launch_line = %s\n",launch_line);
    g_free(enc);  // Free enc string after use


    if (video_source_pipeline) {
        if (video_source_element && GST_IS_OBJECT(video_source_element)) {
            gst_object_unref(video_source_element);
            video_source_element = NULL;
        }
        gst_element_set_state(video_source_pipeline, GST_STATE_NULL);
        if (GST_IS_OBJECT(video_source_pipeline)) {
            gst_object_unref(video_source_pipeline);
        }
        video_source_pipeline = NULL;
    }

    video_source_pipeline = gst_parse_launch(launch_line, NULL);
    g_free(launch_line);

    if (!video_source_pipeline) {
        g_printerr("Failed to create video source pipeline\n");
        return -1;
    }


    /* Get reference to amba_venccap2 element for dynamic property updates */
    video_source_element = gst_bin_get_by_name(GST_BIN(video_source_pipeline), "venccap");
    if (!video_source_element) {
        g_printerr("[WARNING] Could not find venccap element in pipeline\n");
        /* Continue anyway, pipeline will work but dynamic updates won't */
    }

    bus = gst_pipeline_get_bus(GST_PIPELINE(video_source_pipeline));
    gst_bus_add_signal_watch(bus);
    g_signal_connect(bus, "message", G_CALLBACK(on_bus_message), video_source_pipeline);
    g_object_unref(bus);

    gst_element_set_state(video_source_pipeline, GST_STATE_PLAYING);
    return 0;
}

static int create_video_source_pipeline(void)
{
    GstBus *bus;
    gchar *launch_line = NULL;
    gchar *enc = build_enc_string(video_stream_id, video_format, video_width, video_height, video_bitrate);
    const char *interpipe_name = interpipe_video_name ? interpipe_video_name : DEFAULT_INTERPIPE_VIDEO_NAME;

    // build launch line: amba_venccap2 name=venccap stream-id={id} enc={enc} ! queue ! interpipesink
    gchar* caps_str = NULL;
    if (g_strcmp0(video_format, "h265") == 0) {
        caps_str = g_strdup("video/x-h265, stream-format=byte-stream, alignment=nal, framerate=30/1");
    } else if (g_strcmp0(video_format, "h264") == 0) {
        // 同理：移除末尾的 ! 符号
        caps_str = g_strdup("video/x-h264, stream-format=byte-stream, alignment=nal, framerate=30/1");
    } else {
        // 其他格式默认无 caps
        caps_str = g_strdup("");
    }

    // 拼接逻辑优化：仅在 caps_str 非空时添加 ! 分隔符
    if (enc && strlen(enc) > 0) {
        if (strlen(caps_str) > 0) {
            // 有 enc 且有 caps：enc ! caps ! queue
            launch_line = g_strdup_printf (
                "amba_venccap2 name=venccap stream-id=%d enc=%s ! %s ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",  // 补充同步参数
                video_stream_id, enc, caps_str, interpipe_name);
        } else {
            // 有 enc 但无 caps：enc ! queue
            launch_line = g_strdup_printf (
                "amba_venccap2 name=venccap stream-id=%d enc=%s ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",
                video_stream_id, enc, interpipe_name);
        }
    } else {
        if (strlen(caps_str) > 0) {
            // 无 enc 但有 caps：! caps ! queue
            launch_line = g_strdup_printf (
                "amba_venccap2 stream-id=%d ! %s ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",
                video_stream_id, caps_str, interpipe_name);
        } else {
            // 无 enc 且无 caps：直接 ! queue
            launch_line = g_strdup_printf (
                "amba_venccap2 stream-id=%d ! queue ! "
                "interpipesink name=%s max-buffers=0 sync=false async=false",
                video_stream_id, interpipe_name);
        }
    }

   
    g_print("[DEBUG] create_video_source_pipeline of launch_line = %s\n",launch_line);
    g_free(enc);  // Free enc string after use


    if (video_source_pipeline) {
        if (video_source_element && GST_IS_OBJECT(video_source_element)) {
            gst_object_unref(video_source_element);
            video_source_element = NULL;
        }
        gst_element_set_state(video_source_pipeline, GST_STATE_NULL);
        if (GST_IS_OBJECT(video_source_pipeline)) {
            gst_object_unref(video_source_pipeline);
        }
        video_source_pipeline = NULL;
    }

    video_source_pipeline = gst_parse_launch(launch_line, NULL);
    g_free(launch_line);

    if (!video_source_pipeline) {
        g_printerr("Failed to create video source pipeline\n");
        return -1;
    }


    /* Get reference to amba_venccap2 element for dynamic property updates */
    video_source_element = gst_bin_get_by_name(GST_BIN(video_source_pipeline), "venccap");
    if (!video_source_element) {
        g_printerr("[WARNING] Could not find venccap element in pipeline\n");
        /* Continue anyway, pipeline will work but dynamic updates won't */
    }

    bus = gst_pipeline_get_bus(GST_PIPELINE(video_source_pipeline));
    gst_bus_add_signal_watch(bus);
    g_signal_connect(bus, "message", G_CALLBACK(on_bus_message), video_source_pipeline);
    g_object_unref(bus);

    gst_element_set_state(video_source_pipeline, GST_STATE_PLAYING);
    return 0;
}


static int create_video0_source_pipeline(void)
{
    GstBus *bus;
    gchar *launch_line = NULL;

    const char *interpipe_name = "video0_pipe";

    

    // build launch line: amba_venccap2 name=venccap stream-id={id} enc={enc} ! queue ! interpipesink
    gchar* caps_str = NULL;
    if (g_strcmp0(video0_format, "h265") == 0) {
        caps_str = g_strdup("video/x-h265, stream-format=byte-stream, alignment=nal, framerate=30/1");
    } else if (g_strcmp0(video0_format, "h264") == 0) {
        // 同理：移除末尾的 ! 符号
        caps_str = g_strdup("video/x-h264, stream-format=byte-stream, alignment=nal, framerate=30/1");
    } else {
        // 其他格式默认无 caps
        caps_str = g_strdup("");
    }

    if (strlen(caps_str) > 0) {
         // 无 enc 但有 caps：! caps ! queue
        launch_line = g_strdup_printf (
            "amba_venccap2 stream-id=%d ! %s ! queue ! "
            "interpipesink name=%s max-buffers=0 sync=false async=false",
             0, caps_str, interpipe_name);
    } else {
        // 无 enc 且无 caps：直接 ! queue
        launch_line = g_strdup_printf (
            "amba_venccap2 stream-id=%d ! queue ! "
            "interpipesink name=%s max-buffers=0 sync=false async=false",
             0, interpipe_name);
    }
    

   
    g_print("[DEBUG] create_video0_source_pipeline of launch_line = %s\n",launch_line);


    if (video0_source_pipeline) {
        if (video0_source_element && GST_IS_OBJECT(video0_source_element)) {
            gst_object_unref(video0_source_element);
            video0_source_element = NULL;
        }
        gst_element_set_state(video0_source_pipeline, GST_STATE_NULL);
        if (GST_IS_OBJECT(video0_source_pipeline)) {
            gst_object_unref(video0_source_pipeline);
        }
        video0_source_pipeline = NULL;
    }

    video0_source_pipeline = gst_parse_launch(launch_line, NULL);
    g_free(launch_line);

    if (!video0_source_pipeline) {
        g_printerr("Failed to create video source pipeline\n");
        return -1;
    }


    /* Get reference to amba_venccap2 element for dynamic property updates */
    video0_source_element = gst_bin_get_by_name(GST_BIN(video0_source_pipeline), "venccap");
    if (!video0_source_pipeline) {
        g_printerr("[WARNING] Could not find venccap element in pipeline\n");
        /* Continue anyway, pipeline will work but dynamic updates won't */
    }

    bus = gst_pipeline_get_bus(GST_PIPELINE(video0_source_pipeline));
    gst_bus_add_signal_watch(bus);
    g_signal_connect(bus, "message", G_CALLBACK(on_bus_message), video0_source_pipeline);
    g_object_unref(bus);

    gst_element_set_state(video0_source_pipeline, GST_STATE_PLAYING);
    return 0;
}


static int create_audio_source_pipeline(void)
{
    GstBus *bus;
    gchar *launch_line = NULL;
    const char *interpipe_name = interpipe_audio_name ? interpipe_audio_name : DEFAULT_INTERPIPE_AUDIO_NAME;
    const char *encoder = audio_encoder ? audio_encoder : "opusenc";

    // build launch line: {audio_source} ! queue ! {encoder} ! interpipesink
    launch_line = g_strdup_printf("%s ! queue ! %s ! interpipesink name=%s max-buffers=0",
        audio_source_element, encoder, interpipe_name);

    if (audio_source_pipeline) {
        gst_element_set_state(audio_source_pipeline, GST_STATE_NULL);
        gst_object_unref(audio_source_pipeline);
        audio_source_pipeline = NULL;
    }

    audio_source_pipeline = gst_parse_launch(launch_line, NULL);

    g_print(" [DEBUG] create_audio_source_pipeline of launch_line = %s\n",launch_line);

    g_free(launch_line);

    if (!audio_source_pipeline) {
        g_printerr("Failed to create audio source pipeline\n");
        return -1;
    }

    bus = gst_pipeline_get_bus(GST_PIPELINE(audio_source_pipeline));
    gst_bus_add_signal_watch(bus);
    g_signal_connect(bus, "message", G_CALLBACK(on_bus_message), audio_source_pipeline);
    g_object_unref(bus);

    gst_element_set_state(audio_source_pipeline, GST_STATE_PLAYING);
    return 0;
}


/* 销毁当前 RTSP server，释放端口和所有 mount/factory 资源 */
static void destroy_rtsp_server(const gchar *mount_path)
{
    if (!rtsp_server && !live_stream_factories && !factory) {
        return;
    }

    /* 1. 停止监听并释放端口 */
    if (rtsp_server && rtsp_source_id > 0) {
        g_source_remove(rtsp_source_id);
        rtsp_source_id = 0;
    }

    /* 2. 从 mount points 中移除所有已经注册的 factory */
    if (rtsp_server) {
        GstRTSPMountPoints *mounts = gst_rtsp_server_get_mount_points(rtsp_server);
        if (mounts) {
            if (live_stream_factories) {
                GHashTableIter iter;
                gpointer key, value;
                g_hash_table_iter_init(&iter, live_stream_factories);
                while (g_hash_table_iter_next(&iter, &key, &value)) {
                    gchar *path = (gchar *)key;
                    gst_rtsp_mount_points_remove_factory(mounts, path);
                }
            } else if (mount_path) {
                /* 在没有哈希表记录的情况下，按给定挂载点尝试移除一次 */
                gst_rtsp_mount_points_remove_factory(mounts, mount_path);
            }
            g_object_unref(mounts);
        }

        /* 3. 释放 RTSP 服务器对象 */
        gst_object_unref(rtsp_server);
        rtsp_server = NULL;
    }

    #if 0
    /* 3. remove factory */
    if(factory){
        gst_object_unref(factory);
        factory = NULL;
    }
    #endif

    /* 4. 销毁工厂哈希表 */
    if (live_stream_factories) {
        g_hash_table_destroy(live_stream_factories);
        live_stream_factories = NULL;
    }
}

/*
 * 通用 RTSP server 创建函数
 *
 * 参数：
 *  - port:      RTSP 监听端口
 *  - mount_path:/live 等挂载点路径
 *  - video_fmt: 当前编码格式（h264/h265/mjpeg）
 *  - enable_audio: 是否启用音频
 *  - audio_fmt:   音频格式（如 opus/aac），可为 NULL 表示使用默认
 *
 * 注意：调用前如果有旧的 server，请先调用 destroy_rtsp_server()。
 */
static int create_rtsp_server(guint port,
                              const gchar *mount_path,
                              const gchar *video_fmt,
                              gboolean enable_audio,
                              const gchar *audio_fmt)
{
    GstRTSPMountPoints *mounts = NULL;
    //GstRTSPMediaFactory *factory = NULL;
    gchar *rtsp_launch_line = NULL;
    gchar *port_str = NULL;

    const gchar *vf = video_fmt ? video_fmt : (video_format ? video_format : "h264");
    const gchar *af = audio_fmt ? audio_fmt : (audio_format ? audio_format : "opus");

    /* Create server instance */
    rtsp_server = gst_rtsp_server_new();
    if (!rtsp_server) {
        g_printerr("Failed to create RTSP server\n");
        return -1;
    }
    
    /* Set service port (must be string) */
    port_str = g_strdup_printf("%u", port);
    g_object_set(rtsp_server, "service", port_str, NULL);
    g_free(port_str);

    /* Get mount points */
    mounts = gst_rtsp_server_get_mount_points(rtsp_server);
    if (!mounts) {
        g_printerr("Failed to get RTSP mount points\n");
        gst_object_unref(rtsp_server);
        rtsp_server = NULL;
        return -1;
    }

    /* Get parsers and payloaders based on format */
    const char *video_parser   = get_video_parser(vf);
    const char *video_payloader = get_video_payloader(vf);
    const char *audio_parser   = get_audio_parser(af, audio_encoder);
    const char *audio_payloader = get_audio_payloader(af, audio_encoder);

    g_print("[DEBUG] create_rtsp_server: port=%u mount=%s video_fmt=%s audio_enabled=%d audio_fmt=%s\n",
            port,
            mount_path ? mount_path : "/live",
            vf,
            enable_audio,
            af ? af : "(null)");
    g_print("        video_parser=%s video_payloader=%s audio_parser=%s audio_payloader=%s\n",
            video_parser, video_payloader, audio_parser, audio_payloader);


    // g_print("[DEBUG] rtsp_launch_line = %s\n",rtsp_launch_line);
    // Create factory

    // 第一步：仍保留 H265 caps 约束（核心不能丢）
    gchar* video_caps_str = g_strdup("");
    if (g_strcmp0(vf, "h265") == 0) {
        video_caps_str = g_strdup("video/x-h265, stream-format=byte-stream, alignment=nal ! ");
    } else if (g_strcmp0(vf, "h264") == 0) {
        video_caps_str = g_strdup("video/x-h264, stream-format=byte-stream, alignment=nal ! ");
    }

    // Build RTSP launch line
    if (enable_audio) {
        // Video + Audio RTSP stream
        if (strcmp(video_parser, "identity") == 0) {
            rtsp_launch_line = g_strdup_printf(
                "( "
                // 关键：改回 listen-to，保留 caps 约束
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! %s"
                "queue ! "
                "%s name=pay0 pt=96 "
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "%s name=pay1 pt=97 "
                ")",
                interpipe_video_name, video_caps_str,
                video_payloader,
                interpipe_audio_name, audio_parser, audio_payloader);
        } else {
            rtsp_launch_line = g_strdup_printf(
                "( "
                // 关键：改回 listen-to，保留 caps 约束
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! %s"
                "queue ! %s ! "
                "%s name=pay0 pt=96 "
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "%s name=pay1 pt=97 "
                ")",
                interpipe_video_name, video_caps_str,
                video_parser, video_payloader,
                interpipe_audio_name, audio_parser, audio_payloader);
        }
    } else {
        // Video only RTSP stream（你的场景）
        if (strcmp(video_parser, "identity") == 0) {
            rtsp_launch_line = g_strdup_printf(
                "( "
                // 关键：改回 listen-to，保留 caps 约束
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! %s"
                "queue ! "
                "%s name=pay0 pt=96 "
                ")",
                interpipe_video_name, video_caps_str,
                video_payloader);
        } else {
            rtsp_launch_line = g_strdup_printf(
                "( "
                // 关键：改回 listen-to，保留 caps 约束
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! %s"
                "queue ! %s ! "
                "%s name=pay0 pt=96 "
                ")",
                interpipe_video_name, video_caps_str,
                video_parser, video_payloader);
        }
    }

    // 释放内存
    g_free(video_caps_str);
    // 打印验证
    g_print("[DEBUG] Final rtsp_launch_line: %s\n", rtsp_launch_line);



    factory = gst_rtsp_media_factory_new();
    if (!factory) {
        g_printerr("Failed to create RTSP media factory\n");
        g_object_unref(mounts);
        g_object_unref(rtsp_server);
        rtsp_server = NULL;
        g_free(rtsp_launch_line);
        return -1;
    }
    
    // Set launch line and shared flag
    gst_rtsp_media_factory_set_launch(factory, rtsp_launch_line);
    g_free(rtsp_launch_line);
    gst_rtsp_media_factory_set_shared(factory, TRUE);
    
    // Attach factory to mount point
    gst_rtsp_mount_points_add_factory(mounts, mount_path ? mount_path : "/live", factory);
    
    // Store factory in hash table for management
    // Note: gst_rtsp_mount_points_add_factory will take ownership of the factory reference
    // So we need to add a ref for our hash table
    if (!live_stream_factories) {
        live_stream_factories = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
    }
    g_object_ref(factory);  // Add ref for hash table
    g_hash_table_insert(live_stream_factories,
                        g_strdup(mount_path ? mount_path : "/live"),
                        factory);

    // Don't need the ref to mounts anymore
    g_object_unref(mounts);
    mounts = NULL;

    // Attach server to default maincontext

    // 启动RTSP服务器的代码
    if (rtsp_server) {
        // 绑定端口并保存source_id
        rtsp_source_id = gst_rtsp_server_attach(rtsp_server, NULL);
        if (rtsp_source_id == 0) {
            g_printerr("Failed to attach RTSP server\n");
            /* 失败时销毁当前 server，释放端口和 mount */
            destroy_rtsp_server(mount_path);
            return -1;
        }
    }

    g_print("RTSP server started at rtsp://127.0.0.1:%u%s\n",
            port, mount_path ? mount_path : "/live");

    return 0;
}

/* 兼容旧接口：使用全局参数启动 RTSP server */
static int start_rtsp_server(void)
{
    /* 确保之前的 RTSP server 与挂载全部清理干净 */
    destroy_rtsp_server(NULL);

    const gchar *vf = video_format ? video_format : "h264";
    const gchar *af = audio_format ? audio_format : "opus";

    return create_rtsp_server(rtsp_port, "/live", vf, audio_enabled, af);
}


int create_rtsp_server_v2(char*path, char*port, char*launchline)
{
  GstRTSPMountPoints  *mounts  = NULL;
  GError              *error   = NULL;
  char temp_buffer[256]        = {0};
  int index = 0;

  g_server = gst_rtsp_server_new ();
  g_object_set (g_server, "service", port, NULL);
  /* get the mount points for this server, every server has a default object
   * that be used to map uri mount points to media factories */
  mounts = gst_rtsp_server_get_mount_points (g_server);
  for (index = 0; index < 1; index++) 
  {
    /* make a media factory for a test stream. The default media factory can use
     * gst-launch syntax to create pipelines.
     * any launch line works as long as it contains elements named pay%d. Each
     * element with pay%d names will be a stream */
    g_factory = gst_rtsp_media_factory_new ();
    gst_rtsp_media_factory_set_launch (g_factory, launchline);
    //gst_rtsp_media_factory_set_shared (g_factory, TRUE);
    //gst_rtsp_media_factory_set_enable_rtcp (g_factory, !disable_rtcp);
    snprintf(temp_buffer, sizeof(temp_buffer) - 1, "%s%d", path, index);
    /* attach the test factory to the /test url */
    gst_rtsp_mount_points_add_factory (mounts, temp_buffer, g_factory);

    g_print ("stream ready at rtsp://127.0.0.1:%s%s\n", port, temp_buffer);
  }

  /* don't need the ref to the mapper anymore */
  g_object_unref (mounts);
  /* attach the server to the default maincontext */
  gst_rtsp_server_attach (g_server, NULL);

  return 0;
}


void destroy_rtsp_server_v2(GstRTSPServer *server, GstRTSPMediaFactory *factory)
{
    if (server) {
        gst_object_unref(server);
        server = NULL;
    }

    if(factory)
    {
        gst_object_unref(factory);
        factory = NULL;
    }
}


/* Date folder format configuration (default: YYYY-MM-DD) */
static gchar *date_folder_format = NULL;
#define DEFAULT_DATE_FORMAT "%Y-%m-%d"

/* Storage threshold: when free space is below this percentage, start deleting old files */
#define STORAGE_THRESHOLD_PERCENT 10  /* 10% free space threshold */

/* Generate date folder name based on format */
static gchar* get_date_folder_name(const gchar *format)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    gchar date_str[256];
    
    if (!format) format = DEFAULT_DATE_FORMAT;
    strftime(date_str, sizeof(date_str), format, tm_info);
    return g_strdup(date_str);
}

/* Get full path with date folder */
static gchar* get_date_folder_path(const gchar *base_dir, const gchar *format)
{
    gchar *date_folder = get_date_folder_name(format);
    gchar *full_path = g_build_filename(base_dir, date_folder, NULL);
    g_free(date_folder);
    return full_path;
}

/* Check storage space and return free space percentage */
static double get_storage_free_percent(const gchar *path)
{
    struct statvfs vfs;
    if (statvfs(path, &vfs) != 0) {
        g_printerr("[WARNING] Failed to get storage info for %s: %s\n", path, strerror(errno));
        return 100.0;  /* Assume enough space if can't check */
    }
    
    unsigned long long total = (unsigned long long)vfs.f_blocks * vfs.f_frsize;
    unsigned long long free = (unsigned long long)vfs.f_bavail * vfs.f_frsize;
    
    if (total == 0) return 0.0;
    return (double)free * 100.0 / (double)total;
}

/* Compare function for sorting files by modification time (oldest first) */
static gint compare_file_mtime(gconstpointer a, gconstpointer b)
{
    const gchar *file_a = *(const gchar**)a;
    const gchar *file_b = *(const gchar**)b;
    struct stat st_a, st_b;
    
    if (stat(file_a, &st_a) != 0) return 1;
    if (stat(file_b, &st_b) != 0) return -1;
    
    if (st_a.st_mtime < st_b.st_mtime) return -1;
    if (st_a.st_mtime > st_b.st_mtime) return 1;
    return 0;
}

/* Compare function for sorting directories by name (oldest first, assuming date format) */
static gint compare_dir_name(gconstpointer a, gconstpointer b)
{
    const gchar *dir_a = *(const gchar**)a;
    const gchar *dir_b = *(const gchar**)b;
    return strcmp(dir_a, dir_b);
}

/* Delete oldest files in a directory until free space is above threshold */
static void cleanup_old_files(const gchar *base_dir, gboolean is_video)
{
    double free_percent = get_storage_free_percent(base_dir);
    
    if (free_percent > STORAGE_THRESHOLD_PERCENT) {
        return;  /* Enough free space */
    }
    
    g_print("[INFO] Storage space low (%.2f%% free), cleaning up old files...\n", free_percent);
    
    /* First, try to delete old date folders */
    DIR *dir = opendir(base_dir);
    if (!dir) return;
    
    GList *date_dirs = NULL;
    struct dirent *entry;
    
    /* Collect all date folders */
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.') continue;
        gchar *full_path = g_build_filename(base_dir, entry->d_name, NULL);
        struct stat st;
        if (stat(full_path, &st) == 0 && S_ISDIR(st.st_mode)) {
            date_dirs = g_list_append(date_dirs, full_path);
        } else {
            g_free(full_path);
        }
    }
    closedir(dir);
    
    /* Sort directories by name (oldest first) */
    date_dirs = g_list_sort(date_dirs, compare_dir_name);
    
    /* Delete oldest folders until we have enough space */
    GList *l = date_dirs;
    while (l && free_percent <= STORAGE_THRESHOLD_PERCENT) {
        gchar *dir_path = (gchar*)l->data;
        
        /* Try to delete all files in this directory */
        DIR *subdir = opendir(dir_path);
        if (subdir) {
            GList *files = NULL;
            struct dirent *subentry;
            
            while ((subentry = readdir(subdir)) != NULL) {
                if (subentry->d_name[0] == '.') continue;
                gchar *file_path = g_build_filename(dir_path, subentry->d_name, NULL);
                struct stat st;
                if (stat(file_path, &st) == 0 && S_ISREG(st.st_mode)) {
                    files = g_list_append(files, file_path);
                } else {
                    g_free(file_path);
                }
            }
            closedir(subdir);
            
            /* Sort files by modification time (oldest first) */
            files = g_list_sort(files, compare_file_mtime);
            
            /* Delete files one by one */
            GList *f = files;
            while (f && free_percent <= STORAGE_THRESHOLD_PERCENT) {
                gchar *file_path = (gchar*)f->data;
                if (unlink(file_path) == 0) {
                    g_print("[INFO] Deleted old file: %s\n", file_path);
                }
                g_free(file_path);
                f = f->next;
                
                free_percent = get_storage_free_percent(base_dir);
            }
            
            g_list_free(files);
        }
        
        /* Check if directory is now empty, if so, remove it */
        DIR *checkdir = opendir(dir_path);
        if (checkdir) {
            gboolean empty = TRUE;
            struct dirent *checkentry;
            while ((checkentry = readdir(checkdir)) != NULL) {
                if (checkentry->d_name[0] != '.') {
                    empty = FALSE;
                    break;
                }
            }
            closedir(checkdir);
            
            if (empty) {
                if (rmdir(dir_path) == 0) {
                    g_print("[INFO] Removed empty directory: %s\n", dir_path);
                }
            }
        }
        
        l = l->next;
        free_percent = get_storage_free_percent(base_dir);
    }
    
    /* Free directory list */
    g_list_free_full(date_dirs, g_free);
    
    /* If still not enough space, delete files in root directory (non-date-folder files) */
    if (free_percent <= STORAGE_THRESHOLD_PERCENT) {
        dir = opendir(base_dir);
        if (dir) {
            GList *root_files = NULL;
            while ((entry = readdir(dir)) != NULL) {
                if (entry->d_name[0] == '.') continue;
                gchar *file_path = g_build_filename(base_dir, entry->d_name, NULL);
                struct stat st;
                if (stat(file_path, &st) == 0 && S_ISREG(st.st_mode)) {
                    root_files = g_list_append(root_files, file_path);
                } else {
                    g_free(file_path);
                }
            }
            closedir(dir);
            
            root_files = g_list_sort(root_files, compare_file_mtime);
            
            GList *f = root_files;
            while (f && free_percent <= STORAGE_THRESHOLD_PERCENT) {
                gchar *file_path = (gchar*)f->data;
                if (unlink(file_path) == 0) {
                    g_print("[INFO] Deleted old root file: %s\n", file_path);
                }
                g_free(file_path);
                f = f->next;
                free_percent = get_storage_free_percent(base_dir);
            }
            
            g_list_free(root_files);
        }
    }
    
    g_print("[INFO] Cleanup completed. Free space: %.2f%%\n", get_storage_free_percent(base_dir));
}

/* Forward declaration */
static gchar *json_escape_string(const char *str);

/* Helper function to update a JSON value in a section - returns new string */
static gchar* update_json_value_in_section(const gchar *contents, const gchar *section_name, 
                                           const gchar *key, const gchar *new_value, gboolean is_string)
{
    /* Find the section */
    const gchar *section_start = strstr(contents, section_name);
    if (!section_start) return NULL;
    
    /* Find the opening brace of the section */
    section_start = strchr(section_start, '{');
    if (!section_start) return NULL;
    
    /* Find the key */
    const gchar *key_pos = strstr(section_start, key);
    if (!key_pos) return NULL;
    
    /* Find the value after the colon */
    const gchar *value_start = strchr(key_pos, ':');
    if (!value_start) return NULL;
    value_start++;  /* Skip colon */
    
    /* Skip whitespace */
    while (*value_start == ' ' || *value_start == '\t') value_start++;
    
    /* Find the end of the value */
    const gchar *value_end = value_start;
    if (is_string) {
        if (*value_end == '"') {
            value_end++;  /* Skip opening quote */
            while (*value_end && *value_end != '"') {
                if (*value_end == '\\') value_end++;  /* Skip escaped characters */
                value_end++;
            }
            if (*value_end == '"') value_end++;  /* Skip closing quote */
        } else {
            return NULL;
        }
    } else {
        /* Number or boolean */
        while (*value_end && *value_end != ',' && *value_end != '}' && *value_end != '\n') {
            value_end++;
        }
    }
    
    /* Build new string with replaced value */
    gsize prefix_len = value_start - contents;
    gsize suffix_len = strlen(value_end);
    
    GString *new_contents = g_string_new_len(contents, prefix_len);
    if (is_string) {
        gchar *escaped = json_escape_string(new_value);
        g_string_append_printf(new_contents, "\"%s\"", escaped);
        g_free(escaped);
    } else {
        g_string_append(new_contents, new_value);
    }
    g_string_append_len(new_contents, value_end, suffix_len);
    
    gchar *result = g_string_free(new_contents, FALSE);
    return result;
}

/* Helper: update a key inside current_config.<section> (section: "recording" / "preview_streaming" / "snapshot") */
static gchar* update_stream_value_in_current_config(const gchar *contents,
                                                    const gchar *section,      /* e.g. "recording" */
                                                    const gchar *key,          /* e.g. "\"width\"" */
                                                    const gchar *new_value,
                                                    gboolean is_string)
{
    if (!contents || !section || !key || !new_value) return NULL;

    /* 1. 定位到 "current_config" 段，避免误匹配 max_config.recording */
    const gchar *cc_start = strstr(contents, "\"current_config\"");
    if (!cc_start) return NULL;

    /* 2. 在 current_config 内找到指定的子 section（recording / preview_streaming / snapshot） */
    gchar section_name_buf[64];
    g_snprintf(section_name_buf, sizeof(section_name_buf), "\"%s\"", section);
    const gchar *section_start = strstr(cc_start, section_name_buf);
    if (!section_start) return NULL;

    /* 3. 找到该 section 对象的 '{' */
    section_start = strchr(section_start, '{');
    if (!section_start) return NULL;

    /* 4. 以该 section 为起点寻找 key，与 update_json_value_in_section 相同逻辑 */
    const gchar *key_pos = strstr(section_start, key);
    if (!key_pos) return NULL;

    const gchar *value_start = strchr(key_pos, ':');
    if (!value_start) return NULL;
    value_start++;  /* Skip colon */

    while (*value_start == ' ' || *value_start == '\t') value_start++;

    const gchar *value_end = value_start;
    if (is_string) {
        if (*value_end == '"') {
            value_end++;
            while (*value_end && *value_end != '"') {
                if (*value_end == '\\') value_end++;
                value_end++;
            }
            if (*value_end == '"') value_end++;
        } else {
            return NULL;
        }
    } else {
        while (*value_end && *value_end != ',' && *value_end != '}' && *value_end != '\n') {
            value_end++;
        }
    }

    gsize prefix_len = value_start - contents;
    gsize suffix_len = strlen(value_end);

    GString *new_contents = g_string_new_len(contents, prefix_len);
    if (is_string) {
        gchar *escaped = json_escape_string(new_value);
        g_string_append_printf(new_contents, "\"%s\"", escaped);
        g_free(escaped);
    } else {
        g_string_append(new_contents, new_value);
    }
    g_string_append_len(new_contents, value_end, suffix_len);

    return g_string_free(new_contents, FALSE);
}


/* Save encoding configuration to camera_config.json */
static void save_encoding_config_to_file(gchar* section, camera_stream_config_item_t *config)
{
    if (!section || !config) {
        g_printerr("[ERROR] save_encoding_config_to_file: invalid args\n");
        return;
    }

    const gchar *config_file = CAMERA_CONFIG_FILE;
    gchar *contents = NULL;
    gsize length = 0;
    GError *error = NULL;
    gchar value_buf[64];
    
    /* Read existing config file */
    if (!g_file_get_contents(config_file, &contents, &length, &error)) {
        g_printerr("[WARNING] Failed to read config file %s: %s. Skipping config save.\n", 
                   config_file, error ? error->message : "unknown error");
        if (error) g_error_free(error);
        return;
    }
    
    /* Update values in current_config.<section> */
    gchar *new_contents = g_strdup(contents);
    gchar *temp_contents = NULL;
    gboolean updated = FALSE;

    /* encoder (字符串) */
    if (config->encoder) {
        temp_contents = update_stream_value_in_current_config(new_contents, section,
                                                              "\"encoder\"", config->encoder, TRUE);
        if (temp_contents) {
            g_free(new_contents);
            new_contents = temp_contents;
            updated = TRUE;
        }
    }

    /* width / height / fps / bitrate (整数) */
    g_snprintf(value_buf, sizeof(value_buf), "%u", config->width);
    temp_contents = update_stream_value_in_current_config(new_contents, section,
                                                          "\"width\"", value_buf, FALSE);
    if (temp_contents) {
        g_free(new_contents);
        new_contents = temp_contents;
        updated = TRUE;
    }
    
    g_snprintf(value_buf, sizeof(value_buf), "%u", config->height);
    temp_contents = update_stream_value_in_current_config(new_contents, section,
                                                          "\"height\"", value_buf, FALSE);
    if (temp_contents) {
        g_free(new_contents);
        new_contents = temp_contents;
        updated = TRUE;
    }
    
    g_snprintf(value_buf, sizeof(value_buf), "%u", config->fps);
    temp_contents = update_stream_value_in_current_config(new_contents, section,
                                                          "\"fps\"", value_buf, FALSE);
    if (temp_contents) {
        g_free(new_contents);
        new_contents = temp_contents;
        updated = TRUE;
    }
    
    g_snprintf(value_buf, sizeof(value_buf), "%u", config->bitrate);
    temp_contents = update_stream_value_in_current_config(new_contents, section,
                                                          "\"bitrate\"", value_buf, FALSE);
    if (temp_contents) {
        g_free(new_contents);
        new_contents = temp_contents;
        updated = TRUE;
    }
    
    /* Write back to file */
    if (updated) {
        if (!g_file_set_contents(config_file, new_contents, strlen(new_contents), &error)) {
            g_printerr("[WARNING] Failed to write config file %s: %s\n",
                       config_file, error ? error->message : "unknown error");
            if (error) g_error_free(error);
        } else {
            g_print("[INFO] Stream config (%s) saved to %s\n", section, config_file);
        }
    }
    
    g_free(new_contents);
    g_free(contents);
}

static void save_stream_pipeline_config_to_file(video_pipeline_cfg_t *cfg)
{
    if (!cfg) {
        g_printerr("[ERROR] Invalid video pipeline config\n");
        return;
    }

    if (!g_pstConfig) {
        g_printerr("[WARNING] camera_config is NULL, cannot save stream config\n");
        return;
    }

    if (!g_pstConfig->current_config) {
        g_printerr("[WARNING] camera_config->current_config is NULL, cannot save stream config\n");
        return;
    }

    camera_stream_config_item_t *item = NULL;
    const char *stream_name = NULL;

    /* 根据 stream_id 选择写入 recording / preview_streaming / snapshot */
    switch (cfg->stream_id) {
    case 0:
        item = g_pstConfig->current_config->recording;
        stream_name = "recording";
        break;
    case 1:
        item = g_pstConfig->current_config->preview_streaming;
        stream_name = "preview_streaming";
        break;
    case 2:
        item = g_pstConfig->current_config->snapshot;
        stream_name = "snapshot";
        break;
    default:
        g_printerr("[WARNING] save_stream_pipeline_config_to_file: unsupported stream_id=%d, ignore\n",
                   cfg->stream_id);
        return;
    }

    if (!item) {
        item = g_new0(camera_stream_config_item_t, 1);
        if (cfg->stream_id == 0)
            g_pstConfig->current_config->recording = item;
        else if (cfg->stream_id == 1)
            g_pstConfig->current_config->preview_streaming = item;
        else
            g_pstConfig->current_config->snapshot = item;
    }

    /* 将 video_pipeline_cfg_t 中的关键编码参数写入 current_config 对应条目 */
    item->stream  = cfg->stream_id;
    item->width   = cfg->width;
    item->height  = cfg->height;
    item->fps     = cfg->fps;
    item->bitrate = cfg->bitrate;

    if (cfg->format) {
        g_free(item->encoder);
        item->encoder = g_strdup(cfg->format);   /* encoder 使用 cfg->format (h264/h265/mjpeg) */
    }

    /* format（容器类型，如 mp4/jpg）在 pipeline cfg 中没有对应字段，保持原值不变 */

    g_print("[INFO] save_stream_pipeline_config_to_file: updated current_config.%s "
            "(stream=%d, %ux%u@%d, bitrate=%d, encoder=%s)\n",
            stream_name,
            item->stream,
            item->width,
            item->height,
            item->fps,
            item->bitrate,
            item->encoder ? item->encoder : "NULL");

    /* 可选：调试打印完整 current_config */
    camera_config_print_stream_config(g_pstConfig->current_config, "Current Config (after save_stream)");

    /* 将 current_config.<section> 写回 camera_config.json */
    if (stream_name && item) {
        save_encoding_config_to_file((gchar *)stream_name, item);
    }
}


// Initialize directories
static void init_directories(void)
{
    g_mkdir_with_parents(SNAPSHOT_DIR, 0755);
    g_mkdir_with_parents(RECORD_DIR, 0755);
}

// Add CORS headers to response
static void add_cors_headers(SoupMessage *msg)
{
    soup_message_headers_replace(msg->response_headers, "Access-Control-Allow-Origin", "*");
    soup_message_headers_replace(msg->response_headers, "Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    soup_message_headers_replace(msg->response_headers, "Access-Control-Allow-Headers", "Content-Type");
}

// Handle OPTIONS preflight request
static void handle_options_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;
    
    g_print("[DEBUG] OPTIONS request for path: %s\n", path ? path : "(null)");
    add_cors_headers(msg);
    soup_message_set_status(msg, SOUP_STATUS_OK);
}

// Helper to get HTTP method name
static const char *get_method_name(SoupMessage *msg)
{
    // In libsoup 2.4, method is a const char* field in SoupMessage struct
    if (!msg || !msg->method) return "UNKNOWN";
    return msg->method;
}

// Debug helper: log request info
static void log_request_info(const char *method, const char *path, GHashTable *query)
{
    g_print("[DEBUG] %s request: %s", method, path ? path : "(null)");
    if (query && g_hash_table_size(query) > 0) {
        g_print(" [query:");
        GHashTableIter iter;
        gpointer key, value;
        g_hash_table_iter_init(&iter, query);
        while (g_hash_table_iter_next(&iter, &key, &value)) {
            g_print(" %s=%s", (char *)key, (char *)value);
        }
        g_print("]");
    }
    g_print("\n");
}

// Simple JSON string escape function
static gchar *json_escape_string(const char *str)
{
    if (!str) return g_strdup("");
    GString *escaped = g_string_new("");
    for (const char *p = str; *p; p++) {
        switch (*p) {
            case '"': g_string_append(escaped, "\\\""); break;
            case '\\': g_string_append(escaped, "\\\\"); break;
            case '\b': g_string_append(escaped, "\\b"); break;
            case '\f': g_string_append(escaped, "\\f"); break;
            case '\n': g_string_append(escaped, "\\n"); break;
            case '\r': g_string_append(escaped, "\\r"); break;
            case '\t': g_string_append(escaped, "\\t"); break;
            default:
                if (*p < 0x20) {
                    g_string_append_printf(escaped, "\\u%04x", (unsigned char)*p);
                } else {
                    g_string_append_c(escaped, *p);
                }
                break;
        }
    }
    return g_string_free(escaped, FALSE);
}

// Snapshot handler with support for listing and downloading
static void snapshot_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    // Check if this is a list request
    if (strcmp(path, "/snapshot/list") == 0) {
        GString *json_str = g_string_new("{\"snapshots\":[");
        gboolean first = TRUE;

        DIR *dir = opendir(SNAPSHOT_DIR);
        if (dir) {
            struct dirent *entry;
            while ((entry = readdir(dir)) != NULL) {
                if (entry->d_name[0] == '.') continue;
                gchar *sub_path = g_build_filename(SNAPSHOT_DIR, entry->d_name, NULL);
                struct stat st;
                if (stat(sub_path, &st) == 0 && S_ISDIR(st.st_mode)) {
                    DIR*sub_dir = opendir(sub_path);
                    if(sub_dir){
                        struct dirent*sub_entry;
                         while((sub_entry = readdir(sub_dir))!=NULL){
                            if(sub_entry->d_name[0]=='.')continue;
                            gchar*full_path = g_build_filename(sub_path,sub_entry->d_name,NULL);
                            struct stat sub_st;
                            if(stat(full_path,&sub_st)==0&&S_ISREG(sub_st.st_mode)){
                                if (!first) g_string_append(json_str, ",");
                                first = FALSE;
                                // Escape filename for JSON
                                char full_name[50]={0};
                                strcpy(full_name,entry->d_name);
                                strcat(full_name,"/");
                                strcat(full_name,sub_entry->d_name);
                                gchar *escaped_name = json_escape_string(full_name);
                                g_string_append_printf(json_str, "{\"name\":\"%s\",\"size\":%ld,\"mtime\":%ld}",
                                    escaped_name, (long)sub_st.st_size, (long)sub_st.st_mtime);
                                g_free(escaped_name);
                            }
                            g_free(full_path);
                         }
                        closedir(sub_dir);
                    }
                }
                g_free(sub_path);
            }
            closedir(dir);
        }

        g_string_append(json_str, "]}");

        soup_message_set_status(msg, SOUP_STATUS_OK);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json_str->str, json_str->len);
        g_string_free(json_str, TRUE);
        return;
    }

    // Check if this is a download request: /snapshot/download/<filename>
    if (g_str_has_prefix(path, "/snapshot/download/")) {
        const char *filename = path + strlen("/snapshot/download/");
        gchar *file_path = g_build_filename(SNAPSHOT_DIR, filename, NULL);
        
        struct stat st;
        if (stat(file_path, &st) == 0 && S_ISREG(st.st_mode)) {
            GError *err = NULL;
            GByteArray *data = g_byte_array_new();
            GFile *f = g_file_new_for_path(file_path);
            GFileInputStream *stream = g_file_read(f, NULL, &err);
            if (stream && !err) {
                GInputStream *is = G_INPUT_STREAM(stream);
                char buf[4096];
                gssize r;
                while ((r = g_input_stream_read(is, buf, sizeof(buf), NULL, &err)) > 0) {
                    g_byte_array_append(data, (guint8*)buf, r);
                }
                soup_message_set_status(msg, SOUP_STATUS_OK);
                soup_message_headers_set_content_type(msg->response_headers, "image/jpeg", NULL);
                soup_message_headers_set_content_length(msg->response_headers, data->len);
                {
                    gchar *disposition = g_strdup_printf("attachment; filename=\"%s\"", filename);
                    soup_message_headers_replace(msg->response_headers, "Content-Disposition", disposition);
                    g_free(disposition);
                }
                soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, data->data, data->len);
            } else {
                soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
            }
            if (stream) g_object_unref(stream);
            if (f) g_object_unref(f);
            g_byte_array_free(data, TRUE);
        } else {
            soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
        }
        g_free(file_path);
        return;
    }

    // Regular snapshot capture
    // Check storage and cleanup if needed
    cleanup_old_files(SNAPSHOT_DIR, FALSE);
    
    // Get date folder path
    gchar *date_folder_path = get_date_folder_path(SNAPSHOT_DIR, date_folder_format);
    g_mkdir_with_parents(date_folder_path, 0755);
    
    gchar *filename = g_strdup_printf("snapshot_%ld.jpg", time(NULL));
    gchar *out = g_build_filename(date_folder_path, filename, NULL);
    g_free(date_folder_path);
    gchar *pipeline_desc = NULL;
    const char *fmt = video_format ? video_format : "h264";

    // if (strcmp(fmt, "mjpeg") == 0 || strcmp(fmt, "jpeg") == 0) {
    //     pipeline_desc = g_strdup_printf("amba_venccap2 stream-id=%d num-buffers=1 ! queue ! jpegparse ! filesink location=%s",
    //         video_stream_id, out);
    // } else if (strcmp(fmt, "h265") == 0 || strcmp(fmt, "hevc") == 0) {
    //     pipeline_desc = g_strdup_printf("amba_venccap2 stream-id=%d num-buffers=1 ! queue ! h265parse ! avdec_h265 ! videoconvert ! jpegenc ! filesink location=%s",
    //         video_stream_id, out);
    // } else {
    //     /* default h264 */
    //     pipeline_desc = g_strdup_printf("amba_venccap2 stream-id=%d num-buffers=1 ! queue ! h264parse ! avdec_h264 ! videoconvert ! jpegenc ! filesink location=%s",
    //         video_stream_id, out);
    // }

    pipeline_desc = g_strdup_printf("amba_venccap2 stream-id=%d num-buffers=1 ! queue ! jpegparse ! filesink location=%s",
            2, out);

    GstElement *p = gst_parse_launch(pipeline_desc, NULL);
    g_free(pipeline_desc);
    if (!p) {
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        g_free(out);
        g_free(filename);
        return;
    }

    GstBus *bus = gst_element_get_bus(p);
    gst_element_set_state(p, GST_STATE_PLAYING);
    GstMessage *msgb = gst_bus_timed_pop_filtered(bus, GST_CLOCK_TIME_NONE, GST_MESSAGE_EOS | GST_MESSAGE_ERROR);
    if (msgb) {
        if (GST_MESSAGE_TYPE(msgb) == GST_MESSAGE_ERROR) {
            soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
            gst_message_unref(msgb);
            gst_element_set_state(p, GST_STATE_NULL);
            gst_object_unref(bus);
            gst_object_unref(p);
            g_free(out);
            g_free(filename);
            return;
        }
        gst_message_unref(msgb);
    }
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(bus);
    gst_object_unref(p);

    struct stat st;
    if (stat(out, &st) == 0) {
        GError *err = NULL;
        GByteArray *data = g_byte_array_new();
        GFile *f = g_file_new_for_path(out);
        GFileInputStream *stream = g_file_read(f, NULL, &err);
        if (stream && !err) {
            GInputStream *is = G_INPUT_STREAM(stream);
            char buf[4096];
            gssize r;
            while ((r = g_input_stream_read(is, buf, sizeof(buf), NULL, &err)) > 0) {
                g_byte_array_append(data, (guint8*)buf, r);
            }
            soup_message_set_status(msg, SOUP_STATUS_OK);
            soup_message_headers_set_content_type(msg->response_headers, "image/jpeg", NULL);
            soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, data->data, data->len);
        } else {
            soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        }
        if (stream) g_object_unref(stream);
        if (f) g_object_unref(f);
        g_byte_array_free(data, TRUE);
    } else {
        soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
    }
    g_free(out);
    g_free(filename);
}

// Video files request handler with support for listing and downloading
static void videos_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    // Check if this is a list request
    if (strcmp(path, "/videos/list") == 0) {
        GString *json_str = g_string_new("{\"videos\":[");
        gboolean first = TRUE;

        /* Helper function to list files in a directory (recursively for date folders) */
        void list_files_recursive(const gchar *dir_path, const gchar *relative_path) {
            DIR *dir = opendir(dir_path);
            if (!dir) return;
            
            struct dirent *entry;
            while ((entry = readdir(dir)) != NULL) {
                if (entry->d_name[0] == '.') continue;
                
                gchar *full_path = g_build_filename(dir_path, entry->d_name, NULL);
                gchar *rel_path = relative_path ? 
                    g_build_filename(relative_path, entry->d_name, NULL) : 
                    g_strdup(entry->d_name);
                struct stat st;
                
                if (stat(full_path, &st) == 0) {
                    if (S_ISDIR(st.st_mode)) {
                        /* Recursively list files in subdirectory */
                        list_files_recursive(full_path, rel_path);
                    } else if (S_ISREG(st.st_mode)) {
                        if (!first) g_string_append(json_str, ",");
                        first = FALSE;
                        gchar *escaped_name = json_escape_string(rel_path);
                        g_string_append_printf(json_str, "{\"name\":\"%s\",\"size\":%ld,\"mtime\":%ld}",
                            escaped_name, (long)st.st_size, (long)st.st_mtime);
                        g_free(escaped_name);
                    }
                }
                g_free(full_path);
                g_free(rel_path);
            }
            closedir(dir);
        }
        
        list_files_recursive(RECORD_DIR, NULL);

        g_string_append(json_str, "]}");

        soup_message_set_status(msg, SOUP_STATUS_OK);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json_str->str, json_str->len);
        g_string_free(json_str, TRUE);
        return;
    }

    // Check if this is a download request: /videos/download/<filename>
    if (g_str_has_prefix(path, "/videos/download/")) {
        const char *filename = path + strlen("/videos/download/");
        gchar *file_path = g_build_filename(RECORD_DIR, filename, NULL);
        
        struct stat st;
        if (stat(file_path, &st) == 0 && S_ISREG(st.st_mode)) {
            GError *err = NULL;
            GByteArray *data = g_byte_array_new();
            GFile *f = g_file_new_for_path(file_path);
            GFileInputStream *stream = g_file_read(f, NULL, &err);
            if (stream && !err) {
                GInputStream *is = G_INPUT_STREAM(stream);
                char buf[4096];
                gssize r;
                while ((r = g_input_stream_read(is, buf, sizeof(buf), NULL, &err)) > 0) {
                    g_byte_array_append(data, (guint8*)buf, r);
                }
                soup_message_set_status(msg, SOUP_STATUS_OK);
                soup_message_headers_set_content_type(msg->response_headers, "video/mp4", NULL);
                soup_message_headers_set_content_length(msg->response_headers, data->len);
                {
                    gchar *disposition = g_strdup_printf("attachment; filename=\"%s\"", filename);
                    soup_message_headers_replace(msg->response_headers, "Content-Disposition", disposition);
                    g_free(disposition);
                }
                soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, data->data, data->len);
            } else {
                soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
            }
            if (stream) g_object_unref(stream);
            if (f) g_object_unref(f);
            g_byte_array_free(data, TRUE);
        } else {
            soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
        }
        g_free(file_path);
        return;
    }

    soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
}

// Free record stream structure
static void free_record_stream(gpointer data)
{
    record_stream_t *rs = (record_stream_t *)data;
    if (rs) {
        if (rs->pipeline) {
            gst_element_set_state(rs->pipeline, GST_STATE_NULL);
            gst_object_unref(rs->pipeline);
        }
        g_free(rs->id);
        g_free(rs->file_path);
        g_free(rs->format);
        g_free(rs);
    }
}

// Free RTMP stream structure
static void free_rtmp_stream(gpointer data)
{
    rtmp_stream_t *rs = (rtmp_stream_t *)data;
    if (rs) {
        if (rs->pipeline) {
            gst_element_set_state(rs->pipeline, GST_STATE_NULL);
            gst_object_unref(rs->pipeline);
        }
        g_free(rs->id);
        g_free(rs->rtmp_url);
        g_free(rs->video_format);
        g_free(rs->audio_format);
        g_free(rs);
    }
}

/* Create a record (loop) video pipeline with parameters.
 * Returns newly allocated record_stream_t on success, or NULL on failure.
 * Caller is responsible for inserting it into any hash table and for
 * eventually calling destroy_video() to stop and free it.
 *
 * This function is non-static so that other C files can call it
 * (they can declare it as extern when needed).
 */
record_stream_t *record_video(const gchar *id,
                              gint stream_id,
                              const gchar *format,
                              gint max_files,
                              guint64 max_size_time_ns)
{
    if (!id || !format) {
        return NULL;
    }

    int MaxFile = (max_files > 0) ? max_files : 10;
    guint64 MaxSizeTime = (max_size_time_ns > 0)
                          ? max_size_time_ns
                          : 5ULL * 60ULL * 1000000000ULL; /* 5 minutes */

    /* Check encoder format matches the configured encoder for the stream */
    int video_format_is_cmp = 0;
    if (stream_id == 0) {
        if (video0_format && strcmp(format, video0_format) == 0) {
            video_format_is_cmp = 1;
        }
    } else if (stream_id == 1) {
        if (video_format && strcmp(format, video_format) == 0) {
            video_format_is_cmp = 1;
        }
    }

    if (!video_format_is_cmp) {
        return NULL;
    }

    /* Check storage and cleanup if needed */
    cleanup_old_files(RECORD_DIR, TRUE);

    /* Get date folder path */
    gchar *date_folder_path = get_date_folder_path(RECORD_DIR, date_folder_format);
    g_mkdir_with_parents(date_folder_path, 0755);

    gchar *filename = g_strdup_printf("record_%s_%ld.mp4", id, time(NULL));
    gchar *fname = g_build_filename(date_folder_path, filename, NULL);

    g_printf("[DEBUG] filepath = %s\n", fname);

    record_stream_t *rs = g_new0(record_stream_t, 1);
    rs->id = g_strdup(id);
    rs->file_path = fname;
    rs->stream_id = stream_id;
    rs->format = g_strdup(format);
    rs->start_time = time(NULL);

    const char *video_parser = get_video_parser(format);
    const char *audio_parser = get_audio_parser(audio_format, audio_encoder);
    gchar *desc = NULL;

    gchar *effective_filename = g_strdup_printf("%s_%ld", rs->id, time(NULL));

    char *interpipe_name = NULL;
    if (stream_id == 1) {
        interpipe_name = interpipe_video_name;
    } else if (stream_id == 0) {
        interpipe_name = (char *)"video0_pipe";
    }

    if (audio_enabled) {
        if (strcmp(video_parser, "identity") == 0) {
            desc = g_strdup_printf(
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! "
                "mux.video "
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "opusdec ! audioconvert ! audioresample ! amba_aac_enc ! "
                "mux.audio_0 "
                "msplitmuxsink name=mux muxer=qtmux max-files=%d max-size-time=%llu location=%s/%s_%%08d.mp4",
                interpipe_name,
                interpipe_audio_name, audio_parser,
                MaxFile, MaxSizeTime, date_folder_path, effective_filename);
        } else {
            desc = g_strdup_printf(
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "mux.video "
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "opusdec ! audioconvert ! audioresample ! amba_aac_enc ! "
                "mux.audio_0 "
                "msplitmuxsink name=mux muxer=qtmux max-files=%d max-size-time=%llu location=%s/%s_%%08d.mp4",
                interpipe_name, video_parser,
                interpipe_audio_name, audio_parser,
                MaxFile, MaxSizeTime, date_folder_path, effective_filename);
        }
    } else {
        if (strcmp(video_parser, "identity") == 0) {
            desc = g_strdup_printf(
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! "
                "msplitmuxsink name=mux muxer=qtmux max-files=%d max-size-time=%llu location=%s/%s_%%08d.mp4",
                interpipe_name,
                MaxFile, MaxSizeTime, date_folder_path, effective_filename);
        } else {
            desc = g_strdup_printf(
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "msplitmuxsink name=mux muxer=qtmux max-files=%d max-size-time=%llu location=%s/%s_%%08d.mp4",
                interpipe_name, video_parser,
                MaxFile, MaxSizeTime, date_folder_path, effective_filename);
        }
    }

    g_print("[DEBUG] create record pipeline of desc = %s\n", desc);

    g_free(effective_filename);
    g_free(filename);
    g_free(date_folder_path);

    rs->pipeline = gst_parse_launch(desc, NULL);
    g_free(desc);

    if (!rs->pipeline) {
        free_record_stream(rs);
        return NULL;
    }

    gst_element_set_state(rs->pipeline, GST_STATE_PLAYING);
    return rs;
}

/* Destroy record video pipeline created by record_video() */
void destroy_video(record_stream_t *rs)
{
    free_record_stream(rs);
}

// Start recording with ID
static void start_record_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)client;
    (void)user_data;

    int MaxFile = 10;  //10 files with loop recording
    long MaxSizeTime = 5ULL * 60ULL * 1000000000; //5 mininuts per file

    

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    const char *stream_id_str = NULL;
    const char *format_str = NULL;
    gchar *id = NULL;
    const char *MaxFile_str = NULL;
    const char *MaxSizeTime_str = NULL;

    if (query) {
        stream_id_str = g_hash_table_lookup(query, "stream_id");
        format_str = g_hash_table_lookup(query, "format");
        const char *id_str = g_hash_table_lookup(query, "id");
        MaxFile_str = g_hash_table_lookup(query, "max_files");
        MaxSizeTime_str = g_hash_table_lookup(query, "max_size_time");
        if (id_str) id = g_strdup(id_str);
        g_printf("[DEBUG] Req record request: stream_id=%s, format=%s, id=%s, max_files=%s, max_size_time=%s\n",
            stream_id_str,
            format_str ,
            id ? id : "auto",
            MaxFile_str ? MaxFile_str : "default",
            MaxSizeTime_str ? MaxSizeTime_str : "default");
    }

    gint stream_id = stream_id_str ? atoi(stream_id_str) : video_stream_id;
    const char *format = format_str ? format_str : (video_format ? video_format : "h264");
    if (MaxFile_str) {
        MaxFile = atoi(MaxFile_str);
        if (MaxFile <= 0) MaxFile = 10;
    }
    if (MaxSizeTime_str) {
        MaxSizeTime = atoll(MaxSizeTime_str) * 1000000000ULL; // convert to nanoseconds
        if (MaxSizeTime <= 0) MaxSizeTime = 5ULL * 60ULL * 1000000000ULL;
    }

    // 判断传入格式是否和便格式匹配
    int video_format_is_cmp = 0;
    if(stream_id == 0){
        //格式一样
        if(strcmp(format,video0_format)==0){
            video_format_is_cmp = 1;
        }
    }else if(stream_id == 1){
        if(strcmp(format,video_format)==0){
            video_format_is_cmp = 1;
        }
    }else{
        
    }

    if(!video_format_is_cmp){
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        return;
    }

    pthread_mutex_lock(&record_lock);
    if (!id) {
        id = g_strdup_printf("record_%d", ++record_counter);
    }

    // Check if ID already exists
    if (g_hash_table_lookup(record_streams, id)) {
        soup_message_set_status(msg, SOUP_STATUS_CONFLICT);
        g_free(id);
        pthread_mutex_unlock(&record_lock);
        return;
    }

    // Check storage and cleanup if needed
    cleanup_old_files(RECORD_DIR, TRUE);
    
    // Get date folder path
    gchar *date_folder_path = get_date_folder_path(RECORD_DIR, date_folder_format);
    g_mkdir_with_parents(date_folder_path, 0755);
    
    gchar *filename = g_strdup_printf("record_%s_%ld.mp4", id, time(NULL));
    gchar *fname = g_build_filename(date_folder_path, filename, NULL);
    // g_free(filename);

    g_printf("[DEBUG] filepath = %s\n",fname);
    

    record_stream_t *rs = g_new0(record_stream_t, 1);
    rs->id = g_strdup(id);
    rs->file_path = fname;
    rs->stream_id = stream_id;
    rs->format = g_strdup(format);
    rs->start_time = time(NULL);

    const char *video_parser = get_video_parser(format);
    gchar *desc = NULL;
    gchar *pipe_name = g_strdup_printf("video_pipe_%d", stream_id);

    const char * audio_parser = get_audio_parser(audio_format, audio_encoder);

    // For different stream IDs, we need different interpipe sources
    // For simplicity, using main pipe for now, but should be enhanced for multi-stream
    // Video only record pipeline (audio disabled)
    gchar *effective_filename = (char*)g_strdup_printf("%s_%ld",rs->id, time(NULL));

    
    // build launch line for record pipeline
    char*interpipe_name = NULL;
    if(stream_id == 1){
        interpipe_name = interpipe_video_name;
    }else if(stream_id == 0) {
        interpipe_name = "video0_pipe";
    }

    if (audio_enabled) {
        // Video + Audio record pipeline
        // For MJPEG, identity element can be skipped, but we keep it for consistency
        if (strcmp(video_parser, "identity") == 0) {
            desc = g_strdup_printf (
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! "
                "mux.video "
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "opusdec ! audioconvert ! audioresample ! amba_aac_enc ! "  // 使用安霸硬件编码器
                "mux.audio_0 "
                "msplitmuxsink name=mux muxer=qtmux max-files=%d max-size-time=%llu location=%s/%s_%%08d.mp4",
                interpipe_name,
                interpipe_audio_name, audio_parser,
                MaxFile, MaxSizeTime, date_folder_path, effective_filename);
        } else {
            desc = g_strdup_printf (
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "mux.video "
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "opusdec ! audioconvert ! audioresample ! amba_aac_enc ! "  // 使用安霸硬件编码器
                "mux.audio_0 "
                "msplitmuxsink name=mux muxer=qtmux max-files=%d max-size-time=%llu location=%s/%s_%%08d.mp4",
                interpipe_name, video_parser,
                interpipe_audio_name, audio_parser,
                MaxFile, MaxSizeTime, date_folder_path, effective_filename);
        }
    }else{
        if (strcmp(video_parser, "identity") == 0) {
            desc = g_strdup_printf (
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! "
                "msplitmuxsink name=mux muxer=qtmux max-files=%d max-size-time=%llu location=%s/%s_%%08d.mp4",
                interpipe_name,
                MaxFile, MaxSizeTime, date_folder_path,effective_filename);
        } else {

            desc = g_strdup_printf (
                "interpipesrc listen-to=%s is-live=true do-timestamp=true stream-sync=0 ! "
                "queue ! %s ! "
                "msplitmuxsink name=mux muxer=qtmux max-files=%d max-size-time=%llu location=%s/%s_%%08d.mp4",
                interpipe_name, video_parser,
                MaxFile, MaxSizeTime,date_folder_path,effective_filename);
        }
    }

    g_print(" [DEBUG} create record pipeline of desc = %s\n",desc);

    g_free(effective_filename);
    g_free(filename);
    g_free(pipe_name);
    g_free(date_folder_path);  // Free after using in pipeline description

    rs->pipeline = gst_parse_launch(desc, NULL);
    g_free(desc);

    if (!rs->pipeline) {
        free_record_stream(rs);
        g_free(id);
        pthread_mutex_unlock(&record_lock);
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        return;
    }

    gst_element_set_state(rs->pipeline, GST_STATE_PLAYING);
    g_hash_table_insert(record_streams, g_strdup(id), rs);
    pthread_mutex_unlock(&record_lock);

    // Return JSON with recording ID
    gchar *json = g_strdup_printf("{\"id\": \"%s\", \"file\": \"%s\", \"stream_id\": %d, \"format\": \"%s\"}",
        id, fname, stream_id, format);
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
    g_free(json);
    g_free(id);
}

// Stop recording by ID
static void stop_record_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    const char *id = NULL;
    if (query) id = g_hash_table_lookup(query, "id");

    if (!id) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "Missing 'id' parameter", 20);
        return;
    }

    pthread_mutex_lock(&record_lock);
    record_stream_t *rs = g_hash_table_lookup(record_streams, id);
    if (!rs) {
        soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
        pthread_mutex_unlock(&record_lock);
        return;
    }

    /* send EOS and wait briefly to finalize mp4 */
    if (rs->pipeline && gst_element_send_event(rs->pipeline, gst_event_new_eos())) {
        GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(rs->pipeline));
        GstMessage *m = gst_bus_timed_pop_filtered(bus, 3 * GST_SECOND, GST_MESSAGE_EOS | GST_MESSAGE_ERROR);
        if (m) gst_message_unref(m);
        gst_object_unref(bus);
    }

    gchar *file_path = g_strdup(rs->file_path);
    g_hash_table_remove(record_streams, id);
    pthread_mutex_unlock(&record_lock);

    gchar *json = g_strdup_printf("{\"id\": \"%s\", \"file\": \"%s\"}", id, file_path);
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
    g_free(json);
    g_free(file_path);
}

// // Stop recording by ID
// static void stop_record_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
// {
//     (void)server;
//     (void)path;
//     (void)client;
//     (void)user_data;

//     const char *method = get_method_name(msg);
//     if (strcmp(method, "OPTIONS") == 0) {
//         log_request_info("OPTIONS", path, query);
//         handle_options_request(server, msg, path, query, client, user_data);
//         return;
//     }

//     log_request_info(method, path, query);
//     add_cors_headers(msg);

//     const char *id = NULL;
//     if (query) id = g_hash_table_lookup(query, "id");

//     if (!id) {
//         soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
//         soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "Missing 'id' parameter", 20);
//         return;
//     }

//     pthread_mutex_lock(&record_lock);
//     record_stream_t *rs = g_hash_table_lookup(record_streams, id);
//     if (!rs) {
//         soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
//         pthread_mutex_unlock(&record_lock);
//         return;
//     }

//     /* send EOS and wait briefly to finalize mp4 */
//     if (rs->pipeline && gst_element_send_event(rs->pipeline, gst_event_new_eos())) {
//         GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(rs->pipeline));
//         GstMessage *m = gst_bus_timed_pop_filtered(bus, 3 * GST_SECOND, GST_MESSAGE_EOS | GST_MESSAGE_ERROR);
//         if (m) gst_message_unref(m);
//         gst_object_unref(bus);
//     }

//     gchar *file_path = g_strdup(rs->file_path);
//     g_hash_table_remove(record_streams, id);
//     pthread_mutex_unlock(&record_lock);

//     gchar *json = g_strdup_printf("{\"id\": \"%s\", \"file\": \"%s\"}", id, file_path);
//     soup_message_set_status(msg, SOUP_STATUS_OK);
//     soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
//     soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
//     g_free(json);
//     g_free(file_path);
// }

// List all active recordings
static void list_recordings_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    GString *json_str = g_string_new("{\"recordings\":[");
    gboolean first = TRUE;

    pthread_mutex_lock(&record_lock);
    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, record_streams);
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        record_stream_t *rs = (record_stream_t *)value;
        if (!first) g_string_append(json_str, ",");
        first = FALSE;
        gchar *escaped_id = json_escape_string(rs->id);
        gchar *escaped_file = json_escape_string(rs->file_path);
        gchar *escaped_format = json_escape_string(rs->format);
        g_string_append_printf(json_str,
            "{\"id\":\"%s\",\"file\":\"%s\",\"stream_id\":%d,\"format\":\"%s\",\"start_time\":%ld,\"duration\":%ld}",
            escaped_id, escaped_file, rs->stream_id, escaped_format, (long)rs->start_time, (long)(time(NULL) - rs->start_time));
        g_free(escaped_id);
        g_free(escaped_file);
        g_free(escaped_format);
    }
    pthread_mutex_unlock(&record_lock);

    g_string_append(json_str, "]}");

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json_str->str, json_str->len);
    g_string_free(json_str, TRUE);
}


/**
 * @brief 完整停止音视频编码（GStreamer框架+IAV底层双层保障）
 * 功能：1. 停止GStreamer音视频管道 2. 释放框架层资源 3. 兜底释放IAV硬件编码资源
 * 无参数，直接兼容你的全局管道变量，调用即可生效
 * @return 0：整体成功，1：部分失败（不影响后续配置更新）
 */
int stop_complete_encoding(void) {
    int result = 0;
    GstStateChangeReturn gst_ret;

    // ---------------------- 第一步：停止视频编码（核心）----------------------
    if (video_source_pipeline) {
        g_print("\nStarting to stop video encoding pipeline...\n");

        // 1. 切换视频管道到NULL状态，停止编码（GStreamer核心操作）
        gst_ret = gst_element_set_state(video_source_pipeline, GST_STATE_NULL);
        if (gst_ret != GST_STATE_CHANGE_SUCCESS && gst_ret != GST_STATE_CHANGE_ASYNC) {
            g_printerr("Failed to change video pipeline state to NULL, encoding may remain residual\n");
            result = 1;
        } else {
            // 2. 等待异步切换完成，确保彻底停止
            if (gst_ret == GST_STATE_CHANGE_ASYNC) {
                gst_element_get_state(video_source_pipeline, NULL, NULL, GST_CLOCK_TIME_NONE);
                g_print("Video pipeline switched to NULL state asynchronously, stopped successfully\n");
            } else {
                g_print("Video pipeline switched to NULL state synchronously, stopped successfully\n");
            }
        }

        // 3. 释放video_source_element资源
        if (video_source_element && GST_IS_OBJECT(video_source_element)) {
            gst_object_unref(video_source_element);
            video_source_element = NULL;
            g_print("Video source element resource released successfully\n");
        }

        // 4. 释放视频管道资源
        if (GST_IS_OBJECT(video_source_pipeline)) {
            gst_object_unref(video_source_pipeline);
            g_print("Video encoding pipeline resource released successfully\n");
        }
        video_source_pipeline = NULL;

    }

    // ---------------------- 第二步：停止音频编码（配套）----------------------
    if (audio_source_pipeline) {
        g_print("\nStarting to stop audio encoding pipeline...\n");

        // 1. 切换音频管道到NULL状态，停止音频编码
        gst_ret = gst_element_set_state(audio_source_pipeline, GST_STATE_NULL);
        if (gst_ret != GST_STATE_CHANGE_SUCCESS && gst_ret != GST_STATE_CHANGE_ASYNC) {
            g_printerr("Failed to change audio pipeline state to NULL\n");
            result = 1;
        } else {
            // 2. 等待异步切换完成
            if (gst_ret == GST_STATE_CHANGE_ASYNC) {
                gst_element_get_state(audio_source_pipeline, NULL, NULL, GST_CLOCK_TIME_NONE);
                g_print("Audio pipeline switched to NULL state asynchronously, stopped successfully\n");
            } else {
                g_print("Audio pipeline switched to NULL state synchronously, stopped successfully\n");
            }
        }

        // 3. 释放音频管道资源
        if (GST_IS_OBJECT(audio_source_pipeline)) {
            gst_object_unref(audio_source_pipeline);
            g_print("Audio encoding pipeline resource released successfully\n");
        }
        audio_source_pipeline = NULL;
    }

    // ---------------------- 第三步：执行结果汇总 ----------------------
    if (result == 0) {
        g_print("\nAudio and video encoding have been completely stopped, all resources released. You can update configurations and restart encoding\n");
    } else {
        g_print("\nPartial failure occurred when stopping audio and video encoding, but core resources have been released. It is recommended to check the pipeline before updating configurations\n");
    }

    return result;
}

/**
 * params_request - 参数管理：GET 返回 g_stVideo_stream_configs，SET 先写入再按需重启或动态更新
 *
 * 策略：
 * - 需重启 pipeline：编码类型(format)、编码分辨率(width/height)、编码帧率(fps)、stream_id、音频(audio_enabled/audio_format)
 * - 仅动态更新：bitrate、GOP、idr_interval、M、N、profile、level、quality（不重建 source pipeline）
 */
static void params_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    /* 打印当前收到的来自前端 web 的消息 */
    g_print("[params_request] Incoming request: %s %s", method, path ? path : "(null)");
    if (query && g_hash_table_size(query) > 0) {
        g_print(" | query:");
        GHashTableIter iter;
        gpointer k, v;
        g_hash_table_iter_init(&iter, query);
        while (g_hash_table_iter_next(&iter, &k, &v)) {
            g_print(" %s=%s", (const char *)k, (const char *)v);
        }
    }
    g_print("\n");

    const char *set = NULL;
    if (query) set = g_hash_table_lookup(query, "set");
    if (set) {
        gboolean need_restart = FALSE;
        gchar **tokens = g_strsplit(set, ",", 0);
        if (!tokens || !tokens[0]) {
            if (tokens) g_strfreev(tokens);
            g_print("[params_request] Failed to parse set: set=\"%s\"\n", set);
            soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
            return;
        }

        for (gchar **p = tokens; *p; p++) {
            char key[64];
            char valstr[128];
            if (sscanf(*p, "%63[^:]:%127s", key, valstr) != 2)
                continue;
            g_print("[params_request] Frontend set param: key=%s value=%s\n", key, valstr);

            if (strcmp(key, "format") == 0) {
                g_free(video_format);
                video_format = g_strdup(valstr);
                need_restart = TRUE;
            } else if (strcmp(key, "width") == 0) {
                video_width = atoi(valstr);
                need_restart = TRUE;
            } else if (strcmp(key, "height") == 0) {
                video_height = atoi(valstr);
                need_restart = TRUE;
            } else if (strcmp(key, "fps") == 0) {
                video_fps = atoi(valstr);
                if (video_fps <= 0) video_fps = 30;
                need_restart = TRUE;
            } else if (strcmp(key, "stream_id") == 0) {
                video_stream_id = atoi(valstr);
                need_restart = TRUE;
            } else if (strcmp(key, "audio_enabled") == 0) {
                gboolean new_audio = (strcmp(valstr, "true") == 0 || strcmp(valstr, "1") == 0);
                if (audio_enabled != new_audio) {
                    audio_enabled = new_audio;
                    need_restart = TRUE;
                }
            } else if (strcmp(key, "audio_format") == 0) {
                g_free(audio_format);
                audio_format = g_strdup(valstr);
                if (audio_enabled) need_restart = TRUE;
            } else if (strcmp(key, "bitrate") == 0) {
                video_bitrate = atoi(valstr);
            } else if (strcmp(key, "idr_interval") == 0) {
                video_idr_interval = atoi(valstr);
                if (video_idr_interval < 0) video_idr_interval = 0;
            } else if (strcmp(key, "M") == 0) {
                video_m = atoi(valstr);
            } else if (strcmp(key, "N") == 0) {
                video_n = atoi(valstr);
            } else if (strcmp(key, "quality") == 0) {
                video_quality = atoi(valstr);
                if (video_quality < 0) video_quality = 0;
                if (video_quality > 100) video_quality = 100;
            } else {
                g_print("[DEBUG] params_request: Unknown parameter key '%s'\n", key);
            }
        }
        g_strfreev(tokens);

        sync_static_vars_to_video_stream_config();

        if (need_restart) {
            stop_complete_encoding();
            #if 0
            if (video_source_pipeline) {
                if (video_source_element && GST_IS_OBJECT(video_source_element)) {
                    gst_object_unref(video_source_element);
                    video_source_element = NULL;
                }
                gst_element_set_state(video_source_pipeline, GST_STATE_NULL);
                if (GST_IS_OBJECT(video_source_pipeline))
                    gst_object_unref(video_source_pipeline);
                video_source_pipeline = NULL;
            }
            if (audio_source_pipeline) {
                gst_element_set_state(audio_source_pipeline, GST_STATE_NULL);
                if (GST_IS_OBJECT(audio_source_pipeline))
                    gst_object_unref(audio_source_pipeline);
                audio_source_pipeline = NULL;
            }
            #endif
            destroy_rtsp_server("/live");
            create_rtsp_server(8554, "/live", video_format, audio_enabled, audio_format);
            
            g_print("[INFO] Restarting pipelines with new configurations...\n");
            //destroy_rtsp_server("/live");
            //destroy_rtsp_server_v2(g_server, g_factory);
            create_video_source_pipeline_with_stream_info(video_stream_id, 1, video_format, video_width, video_height, video_bitrate);
            //create_rtsp_server(8554, "/live", video_format, audio_enabled, audio_format);
            #if 0
            if(strcmp(video_format,"h264") == 0){
                create_rtsp_server_v2("/live", "8554", "( amba_venccap2 stream-id=1 ! queue ! h264parse ! rtph264pay name=pay0 pt=96 )");
            }else if(strcmp(video_format,"h265") == 0){
                create_rtsp_server_v2("/live", "8554", "( amba_venccap2 stream-id=1 ! queue ! h265parse ! rtph265pay name=pay0 pt=96 )");
            }else{
                g_print("[WARNING] Unsupported video format '%s' for RTSP server, defaulting to /live\n", video_format);
            }
            #endif
            save_stream_pipeline_config_to_file(&g_stVideo_stream_configs);
        }
        else {
                g_print("[INFO] No need to restart pipeline, attempting dynamic update of encoding parameters...\n");
                if(update_video_encoding_params_ex(video_stream_id, &g_stVideo_stream_configs) == 0)
                {
                    g_print("[INFO] Encoding parameters updated dynamically (no pipeline restart)\n");
                    save_stream_pipeline_config_to_file(&g_stVideo_stream_configs);
                } 
                else 
                {
                    #if 0
                    g_print("[WARNING] Dynamic update failed, recreating pipeline\n");
                    if (video_source_pipeline) {
                        if (video_source_element && GST_IS_OBJECT(video_source_element)) {
                            gst_object_unref(video_source_element);
                            video_source_element = NULL;
                        }
                        gst_element_set_state(video_source_pipeline, GST_STATE_NULL);
                        if (GST_IS_OBJECT(video_source_pipeline))
                            gst_object_unref(video_source_pipeline);
                        video_source_pipeline = NULL;
                    }
                    if (create_video_source_pipeline() != 0) {
                        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
                        return;
                    }
                    if (start_rtsp_server() != 0) {
                        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
                        return;
                    }
                    save_stream_pipeline_config_to_file(&g_stVideo_stream_configs);
                    #endif
                }
        }

        soup_message_set_status(msg, SOUP_STATUS_OK);
        return;
    }

    /* GET：从 g_stVideo_stream_configs 与静态变量返回当前目标参数 */
    sync_static_vars_to_video_stream_config();

    GString *json_str = g_string_new("{");
    g_string_append_printf(json_str, "\"format\":\"%s\"", g_stVideo_stream_configs.format ? g_stVideo_stream_configs.format : "h264");
    g_string_append_printf(json_str, ",\"width\":%d", g_stVideo_stream_configs.width);
    g_string_append_printf(json_str, ",\"height\":%d", g_stVideo_stream_configs.height);
    g_string_append_printf(json_str, ",\"bitrate\":%d", g_stVideo_stream_configs.bitrate);
    g_string_append_printf(json_str, ",\"stream_id\":%d", g_stVideo_stream_configs.stream_id);
    g_string_append_printf(json_str, ",\"fps\":%d", g_stVideo_stream_configs.fps);
    g_string_append_printf(json_str, ",\"gop\":%d", g_stVideo_stream_configs.gop);
    g_string_append_printf(json_str, ",\"idr_interval\":%d", g_stVideo_stream_configs.idr_interval);
    g_string_append_printf(json_str, ",\"m\":%d", g_stVideo_stream_configs.m);
    g_string_append_printf(json_str, ",\"n\":%d", g_stVideo_stream_configs.n);
    if (video_profile) {
        gchar *escaped = json_escape_string(video_profile);
        g_string_append_printf(json_str, ",\"profile\":\"%s\"", escaped);
        g_free(escaped);
    }
    if (video_level) {
        gchar *escaped = json_escape_string(video_level);
        g_string_append_printf(json_str, ",\"level\":\"%s\"", escaped);
        g_free(escaped);
    }
    g_string_append_printf(json_str, ",\"quality\":%d", g_stVideo_stream_configs.quality);
    g_string_append_printf(json_str, ",\"audio_enabled\":%s", audio_enabled ? "true" : "false");
    if (audio_format) {
        gchar *escaped = json_escape_string(audio_format);
        g_string_append_printf(json_str, ",\"audio_format\":\"%s\"", escaped);
        g_free(escaped);
    } else {
        g_string_append(json_str, ",\"audio_format\":\"opus\"");
    }
    g_string_append(json_str, "}");

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json_str->str, json_str->len);
    g_string_free(json_str, TRUE);
}

// Audio enable/disable request
static void audio_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    const char *action = NULL;
    if (query) action = g_hash_table_lookup(query, "action");

    if (!action) {
        // Return current audio status
        gchar *json = g_strdup_printf("{\"audio_enabled\": %s, \"audio_format\": \"%s\"}",
            audio_enabled ? "true" : "false", audio_format ? audio_format : "opus");
        soup_message_set_status(msg, SOUP_STATUS_OK);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
        g_free(json);
        return;
    }

    gboolean new_audio_enabled = audio_enabled;
    if (strcmp(action, "enable") == 0) {
        new_audio_enabled = TRUE;
    } else if (strcmp(action, "disable") == 0) {
        new_audio_enabled = FALSE;
    } else {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        return;
    }

    if (audio_enabled == new_audio_enabled) {
        gchar *json = g_strdup_printf("{\"audio_enabled\": %s, \"message\": \"already %s\"}",
            audio_enabled ? "true" : "false", audio_enabled ? "enabled" : "disabled");
        soup_message_set_status(msg, SOUP_STATUS_OK);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
        g_free(json);
        return;
    }

    audio_enabled = new_audio_enabled;

    // Restart pipelines
    if (video_source_pipeline) {
        gst_element_set_state(video_source_pipeline, GST_STATE_NULL);
        gst_object_unref(video_source_pipeline);
        video_source_pipeline = NULL;
    }
    if (audio_source_pipeline) {
        gst_element_set_state(audio_source_pipeline, GST_STATE_NULL);
        gst_object_unref(audio_source_pipeline);
        audio_source_pipeline = NULL;
    }

    if (create_video_source_pipeline() != 0) {
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        return;
    }
    if (audio_enabled && create_audio_source_pipeline() != 0) {
        g_printerr("Failed to create audio source pipeline\n");
        audio_enabled = FALSE;
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        return;
    }
    if (start_rtsp_server() != 0) {
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        return;
    }

    gchar *json = g_strdup_printf("{\"audio_enabled\": %s, \"message\": \"audio %s\"}",
        audio_enabled ? "true" : "false", audio_enabled ? "enabled" : "disabled");
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
    g_free(json);
}

// 定义存储媒体信息的结构体（按需扩展）
typedef struct {
    gchar *video_codec;  // 视频编码（如H.264）
    gchar *audio_codec;  // 音频编码（如AAC）
    gint video_width;    // 视频宽度
    gint video_height;   // 视频高度
    gint audio_sample_rate; // 音频采样率
} MediaInfo;

/**
 * @brief 初始化MediaInfo结构体
 */
MediaInfo* media_info_new() {
    MediaInfo *info = g_malloc0(sizeof(MediaInfo));
    info->video_codec = g_strdup("unknown");
    info->audio_codec = g_strdup("unknown");
    info->video_width = 0;
    info->video_height = 0;
    info->audio_sample_rate = 0;
    return info;
}

/**
 * @brief 释放MediaInfo结构体
 */
void media_info_free(MediaInfo *info) {
    if (info) {
        g_free(info->video_codec);
        g_free(info->audio_codec);
        g_free(info);
    }
}

/**
 * @brief 执行gst-discoverer-1.0命令，解析输出获取媒体信息
 * @param file_path 视频文件路径（如record_1_1769509986_00000000.mp4）
 * @return 解析后的MediaInfo，失败返回NULL
 */
MediaInfo* get_media_info_by_cmd(const gchar *file_path) {
    if (!file_path || strlen(file_path) == 0) {
        g_printerr("文件路径为空！\n");
        return NULL;
    }

    // 1. 拼接命令（使用绝对路径，确保执行成功）
    gchar *cmd = g_strdup_printf(
        "/usr/bin/gst-discoverer-1.0 %s",
        file_path
    );
    g_print("执行命令：%s\n", cmd);

    // 2. 打开管道执行命令，捕获stdout输出
    FILE *pipe = popen(cmd, "r");
    if (!pipe) {
        g_printerr("执行命令失败：%s\n", cmd);
        g_free(cmd);
        return NULL;
    }

    // 3. 初始化媒体信息结构体
    MediaInfo *info = media_info_new();
    char buffer[1024]; // 存储每行输出
    gboolean in_video_section = FALSE; // 标记是否在视频流解析段

    // 4. 逐行读取命令输出，解析关键参数（适配你的输出格式）
    while (fgets(buffer, sizeof(buffer), pipe) != NULL) {
        // 去除换行符和末尾空格
        buffer[strcspn(buffer, "\n")] = 0;
        g_strstrip(buffer); // 去除首尾空格（GLib函数，方便匹配）

        // ===== 解析视频编码：匹配 "video #数字: H.264 (High Profile)" =====
        if (g_str_has_prefix(buffer, "video #")) {
            in_video_section = TRUE; // 进入视频段，后续解析宽高
            // 提取冒号后到第一个括号前的内容（如"H.264"）
            char *colon_pos = strchr(buffer, ':');
            if (colon_pos) {
                char *codec_str = colon_pos + 2; // 跳过": "
                char *bracket_pos = strchr(codec_str, '(');
                if (bracket_pos) {
                    *bracket_pos = '\0'; // 截断括号后的内容
                }
                g_free(info->video_codec);
                info->video_codec = g_strdup(codec_str);
            }
        }

        // ===== 解析视频宽度：匹配 "Width: 1920"（仅在视频段内解析） =====
        else if (in_video_section && g_str_has_prefix(buffer, "Width:")) {
            sscanf(buffer, "Width: %d", &info->video_width);
        }

        // ===== 解析视频高度：匹配 "Height: 1080"（仅在视频段内解析） =====
        else if (in_video_section && g_str_has_prefix(buffer, "Height:")) {
            sscanf(buffer, "Height: %d", &info->video_height);
            in_video_section = FALSE; // 视频宽高解析完，退出视频段
        }

        // ===== 解析音频编码：匹配 "audio #数字: MPEG-4 AAC" =====
        else if (g_str_has_prefix(buffer, "audio #")) {
            char *colon_pos = strchr(buffer, ':');
            if (colon_pos) {
                g_free(info->audio_codec);
                info->audio_codec = g_strdup(colon_pos + 2); // 提取": "后的内容
            }
        }

        // ===== 解析音频采样率：匹配 "Sample rate: 48000" =====
        else if (g_str_has_prefix(buffer, "Sample rate:")) {
            sscanf(buffer, "Sample rate: %d", &info->audio_sample_rate);
        }
    }

    // 5. 关闭管道，检查命令执行状态
    int ret = pclose(pipe);
    if (WEXITSTATUS(ret) != 0) {
        g_printerr("gst-discoverer-1.0执行失败，返回码：%d\n", WEXITSTATUS(ret));
        media_info_free(info);
        info = NULL;
    }

    // 释放资源
    g_free(cmd);
    return info;
}

// VOD: Add file to VOD RTSP server
static void vod_add_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    g_print("[DEBUG] VOD add request: vod_rtsp_ctx = %p\n", vod_rtsp_ctx);

    const char *file = NULL;
    const char *mount = NULL;
    const char *video_format_param = NULL;
    const char *audio_format_param = NULL;
    const char *auto_detect_str = NULL;
    
    if (query) {
        file = g_hash_table_lookup(query, "file");
        mount = g_hash_table_lookup(query, "mount");
        video_format_param = g_hash_table_lookup(query, "video_format");
        audio_format_param = g_hash_table_lookup(query, "audio_format");
        auto_detect_str = g_hash_table_lookup(query, "auto_detect");
        g_print("[DEBUG] VOD add request: file=%s, mount=%s, video_format=%s, audio_format=%s\n",
            file ? file : "NULL",
            mount ? mount : "NULL",
            video_format_param ? video_format_param : "NULL",
            audio_format_param ? audio_format_param : "NULL");
    }

    if (!file) {
        g_print("[ERROR] VOD add request: Missing 'file' parameter\n");
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "Missing 'file' parameter", 24);
        return;
    }
    
    // Check if file exists and is readable
    struct stat st;
    if (stat(file, &st) != 0) {
        g_printerr("File does not exist or cannot be accessed: %s\n", file);
        soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
        gchar *error_msg = g_strdup_printf("File not found: %s", file);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_msg, strlen(error_msg));
        g_free(error_msg);
        return;
    }
    
    if (!S_ISREG(st.st_mode)) {
        g_printerr("Path is not a regular file: %s\n", file);
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "Path is not a regular file", 26);
        return;
    }

    MediaInfo*info = get_media_info_by_cmd(file);
    if(info){
        if(strstr(info->video_codec,"H.264")){
            strcpy(info->video_codec,"h264");
        }else if(strstr(info->video_codec,"H.265")){
            strcmp(info->video_codec,"h265");
        }else if(strstr(info->video_codec,"unknown")){
            strcmp(info->video_codec,"unknown");
        }else{
            strcmp(info->video_codec,"mjpeg");
        }

        if(strstr(info->audio_codec,"AAC")){
            strcpy(info->audio_codec,"aac");
        }else if(strstr(info->audio_codec,"unknown")){
            strcmp(info->audio_codec,"unknown");
        }else{
            strcmp(info->audio_codec,"opus");
        }
        
        g_print("\n=== MediaInfo ===\n");
        g_print("video_codec: %s\n", info->video_codec);
        g_print("video_width_height: %dx%d\n", info->video_width, info->video_height);
        g_print("audio_codec: %s\n", info->audio_codec);
        g_print("audio_sample_rate: %d Hz\n", info->audio_sample_rate);
       

        //视频原来格式和传入格式不匹配
        if(strcmp(video_format_param,info->video_codec)!=0){
            soup_message_set_status(msg,SOUP_STATUS_BAD_REQUEST);
            return;
        }

        if(audio_format_param&&strcmp(audio_format_param,info->audio_codec)!=0){
            soup_message_set_status(msg,SOUP_STATUS_BAD_REQUEST);
            return;
        }

        media_info_free(info);
    }

    


    
    if (!vod_rtsp_ctx) {
        g_print("[DEBUG] VOD add: vod_rtsp_ctx is NULL, creating new VOD RTSP server on port %u\n", vod_rtsp_port);
        pipeline_vod_rtsp_params_t params = {0};
        gchar *port_str = g_strdup_printf("%u", vod_rtsp_port);
        params.rtsp_port = port_str;
        params.param_argc = 0;
        params.param_argv = NULL;
        g_print("[DEBUG] VOD add: calling create_gst_pipeline_vod_rtsp with port=%s\n", port_str);
        vod_rtsp_ctx = create_gst_pipeline_vod_rtsp(&params);
        if (!vod_rtsp_ctx) {
            g_free(port_str);
            g_printerr("[ERROR] Failed to create VOD RTSP server context\n");
            soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
            soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "Failed to create VOD RTSP server (port may be in use)", 54);
            return;
        }
        g_print("[DEBUG] VOD add: created vod_rtsp_ctx = %p\n", vod_rtsp_ctx);
        // Note: port_str is owned by the library after create_gst_pipeline_vod_rtsp succeeds
        g_print("[DEBUG] VOD add: calling run_gst_pipeline_vod_rtsp\n");
        int run_ret = run_gst_pipeline_vod_rtsp(vod_rtsp_ctx);
        if (run_ret != 0) {
            g_printerr("[ERROR] Failed to run VOD RTSP server (port %u may be in use), return code: %d\n", vod_rtsp_port, run_ret);
            destroy_gst_pipeline_vod_rtsp(vod_rtsp_ctx);
            vod_rtsp_ctx = NULL;
            soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
            soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "Failed to start VOD RTSP server (port conflict)", 43);
            return;
        }
        g_print("[DEBUG] VOD RTSP server started successfully on port %u, vod_rtsp_ctx = %p\n", vod_rtsp_port, vod_rtsp_ctx);
    } else {
        g_print("[DEBUG] VOD add: vod_rtsp_ctx already exists: %p\n", vod_rtsp_ctx);
    }

    vod_rtsp_file_config_t file_config = {0};
    file_config.file_path = file;
    
    // Generate mount point: use provided mount or generate from filename
    if (mount) {
        file_config.mount_point = mount;
    } else {
        // Extract filename without path and extension, sanitize for mount point
        const char *filename = g_path_get_basename(file);
        gchar *mount_name = g_strdup(filename);
        // Remove extension
        gchar *dot = strrchr(mount_name, '.');
        if (dot) *dot = '\0';
        // Replace invalid characters with underscore, ensure it starts with /
        gchar *sanitized = g_strdup_printf("/vod_%s", mount_name);
        // Replace any remaining invalid chars
        for (gchar *p = sanitized; *p; p++) {
            if (*p != '/' && *p != '_' && *p != '-' && 
                !((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || 
                  (*p >= '0' && *p <= '9'))) {
                *p = '_';
            }
        }
        file_config.mount_point = sanitized;
        g_free(mount_name);
    }
    
    // Determine format detection mode
    // If video_format is provided, use manual format specification
    // Otherwise, try auto-detection first, but fallback to manual if it fails
    gboolean use_manual_format = (video_format_param != NULL && strlen(video_format_param) > 0);
    
    if (use_manual_format) {
        // Manual format specification
        file_config.auto_detect_format = 1;
        file_config.video_format = video_format_param;
        file_config.audio_format = audio_format_param;  // Can be NULL
        g_print("[DEBUG] Using manual format specification: video=%s, audio=%s\n",
            video_format_param, audio_format_param ? audio_format_param : "none");
    } else if (auto_detect_str && (strcmp(auto_detect_str, "true") == 0 || strcmp(auto_detect_str, "1") == 0)) {
        // Explicit auto-detection
        file_config.auto_detect_format = 0;
        file_config.video_format = NULL;
        file_config.audio_format = NULL;
        g_print("[DEBUG] Using auto format detection\n");
    } else {
        // Default: try auto-detection, but we'll handle timeout gracefully
        // For now, default to manual with h264 (most common format)
        file_config.auto_detect_format = 1;
        file_config.video_format = "h264";  // Default to h264
        file_config.audio_format = NULL;    // No audio by default
        g_print("[DEBUG] Using default format (h264) to avoid detection timeout\n");
    }

    g_print("[DEBUG] VOD add: calling add_file_to_vod_rtsp with file=%s, mount=%s, video_format=%s, audio_format=%s\n",
        file_config.file_path, file_config.mount_point,
        file_config.video_format ? file_config.video_format : "NULL",
        file_config.audio_format ? file_config.audio_format : "NULL");
    int ret = add_file_to_vod_rtsp(vod_rtsp_ctx, &file_config);
    g_print("[DEBUG] VOD add: add_file_to_vod_rtsp returned %d\n", ret);
    gboolean mount_allocated = (mount == NULL);  // Track if we allocated mount_point
    
    if (ret == 0) {
        gchar *rtsp_url = g_strdup_printf("rtsp://127.0.0.1:%u%s", vod_rtsp_port, file_config.mount_point);
        gchar *json = g_strdup_printf("{\"file\": \"%s\", \"mount\": \"%s\", \"rtsp_url\": \"%s\"}", 
            file, file_config.mount_point, rtsp_url);
        g_print("[DEBUG] Added file to VOD RTSP: %s -> %s (RTSP: %s)\n", file, file_config.mount_point, rtsp_url);
        g_print("[DEBUG] VOD add: vod_rtsp_ctx after add = %p\n", vod_rtsp_ctx);
        soup_message_set_status(msg, SOUP_STATUS_OK);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
        g_free(json);
        g_free(rtsp_url);
    } else {
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        g_printerr("[ERROR] Failed to add file to VOD RTSP: %s (error code: %d)\n", file, ret);
        g_print("[DEBUG] VOD add: vod_rtsp_ctx after failed add = %p\n", vod_rtsp_ctx);
        
        // Provide more detailed error message
        gchar *error_msg = NULL;
        if (ret == -1) {
            error_msg = g_strdup_printf("Format detection failed or timeout. Try specifying video_format parameter (e.g., video_format=h264). File: %s", file);
        } else {
            error_msg = g_strdup_printf("Failed to add file to VOD RTSP (error code: %d). File: %s", ret, file);
        }
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_msg, strlen(error_msg));
        g_free(error_msg);
    }

    // Free mount_point only if we allocated it (when mount was NULL)
    if (mount_allocated && file_config.mount_point) {
        g_free((gchar*)file_config.mount_point);
    }
}

// VOD: Remove file from VOD RTSP server
static void vod_remove_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    const char *mount = NULL;
    if (query) mount = g_hash_table_lookup(query, "mount");

    if (!mount || !vod_rtsp_ctx) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        return;
    }

    // Get file path before removing from RTSP server
    gchar *file_path = NULL;
    int count = get_vod_rtsp_stream_count(vod_rtsp_ctx);
    for (int i = 0; i < count; i++) {
        vod_rtsp_stream_info_t info;
        if (get_vod_rtsp_stream_info(vod_rtsp_ctx, i, &info) == 0) {
            if (strcmp(info.mount_point, mount) == 0) {
                file_path = g_strdup(info.file_path);
                free_vod_rtsp_stream_info(&info);
                break;
            }
            free_vod_rtsp_stream_info(&info);
        }
    }

    int ret = remove_file_from_vod_rtsp(vod_rtsp_ctx, mount);
    if (ret == 0) {
        // Optionally delete the file from filesystem
        const char *delete_file = NULL;
        if (query) delete_file = g_hash_table_lookup(query, "delete");
        if (delete_file && (strcmp(delete_file, "true") == 0 || strcmp(delete_file, "1") == 0)) {
            if (file_path && unlink(file_path) == 0) {
                g_print("Deleted VOD file: %s\n", file_path);
            }
        }
        gchar *json = g_strdup_printf("{\"mount\": \"%s\", \"file\": \"%s\", \"removed\": true}",
            mount, file_path ? file_path : "unknown");
        soup_message_set_status(msg, SOUP_STATUS_OK);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
        g_free(json);
    } else {
        soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
    }
    g_free(file_path);
}

// VOD: Download file
static void vod_download_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    const char *mount = NULL;
    if (query) mount = g_hash_table_lookup(query, "mount");

    if (!mount || !vod_rtsp_ctx) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        return;
    }

    // Find file path by mount point
    gchar *file_path = NULL;
    int count = get_vod_rtsp_stream_count(vod_rtsp_ctx);
    for (int i = 0; i < count; i++) {
        vod_rtsp_stream_info_t info;
        if (get_vod_rtsp_stream_info(vod_rtsp_ctx, i, &info) == 0) {
            if (strcmp(info.mount_point, mount) == 0) {
                file_path = g_strdup(info.file_path);
                free_vod_rtsp_stream_info(&info);
                break;
            }
            free_vod_rtsp_stream_info(&info);
        }
    }

    if (!file_path) {
        soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
        return;
    }

    // Check if file exists
    struct stat st;
    if (stat(file_path, &st) == 0 && S_ISREG(st.st_mode)) {
        GError *err = NULL;
        GByteArray *data = g_byte_array_new();
        GFile *f = g_file_new_for_path(file_path);
        GFileInputStream *stream = g_file_read(f, NULL, &err);
        if (stream && !err) {
            GInputStream *is = G_INPUT_STREAM(stream);
            char buf[4096];
            gssize r;
            while ((r = g_input_stream_read(is, buf, sizeof(buf), NULL, &err)) > 0) {
                g_byte_array_append(data, (guint8*)buf, r);
            }
            soup_message_set_status(msg, SOUP_STATUS_OK);
            soup_message_headers_set_content_type(msg->response_headers, "video/mp4", NULL);
            soup_message_headers_set_content_length(msg->response_headers, data->len);
            {
                gchar *filename = g_path_get_basename(file_path);
                gchar *disposition = g_strdup_printf("attachment; filename=\"%s\"", filename);
                soup_message_headers_replace(msg->response_headers, "Content-Disposition", disposition);
                g_free(disposition);
                g_free(filename);
            }
            soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, data->data, data->len);
        } else {
            soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        }
        if (stream) g_object_unref(stream);
        if (f) g_object_unref(f);
        g_byte_array_free(data, TRUE);
    } else {
        soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
    }
    g_free(file_path);
}

// VOD: List all VOD streams
static void vod_list_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    GString *json_str = g_string_new("{\"streams\":[");
    gboolean first = TRUE;

    g_print("[DEBUG] VOD list request: vod_rtsp_ctx = %p\n", vod_rtsp_ctx);
    
    if (!vod_rtsp_ctx) {
        g_print("[WARNING] VOD list request: vod_rtsp_ctx is NULL. This means no VOD RTSP server has been created yet.\n");
        g_print("[WARNING] VOD list request: You need to add at least one VOD file using /vod/add before listing streams.\n");
    }
    
    if (vod_rtsp_ctx) {
        int count = get_vod_rtsp_stream_count(vod_rtsp_ctx);
        g_print("[DEBUG] VOD list request: found %d active streams\n", count);
        
        if (count > 0) {
            for (int i = 0; i < count; i++) {
                vod_rtsp_stream_info_t info;
                g_print("[DEBUG] VOD list: getting stream info for index %d\n", i);
                if (get_vod_rtsp_stream_info(vod_rtsp_ctx, i, &info) == 0) {
                    g_print("[DEBUG] VOD list: stream %d - mount=%s, file=%s, video=%s, audio=%s\n",
                        i, info.mount_point ? info.mount_point : "NULL",
                        info.file_path ? info.file_path : "NULL",
                        info.video_format ? info.video_format : "NULL",
                        info.audio_format ? info.audio_format : "NULL");
                    
                    // Check if file still exists
                    struct stat st;
                    gboolean file_exists = (stat(info.file_path, &st) == 0 && S_ISREG(st.st_mode));
                    if (!file_exists) {
                        g_print("[WARNING] VOD stream file does not exist: %s (mount: %s)\n", 
                            info.file_path, info.mount_point);
                    }
                    
                    if (!first) g_string_append(json_str, ",");
                    first = FALSE;
                    gchar *escaped_mount = json_escape_string(info.mount_point);
                    gchar *escaped_file = json_escape_string(info.file_path);
                    const char *vf = info.video_format ? info.video_format : "auto";
                    const char *af = info.audio_format ? info.audio_format : "none";
                    gchar *escaped_vf = json_escape_string(vf);
                    gchar *escaped_af = json_escape_string(af);
                    // Include RTSP URL in response
                    gchar *rtsp_url = g_strdup_printf("rtsp://127.0.0.1:%u%s", vod_rtsp_port, info.mount_point);
                    gchar *escaped_rtsp_url = json_escape_string(rtsp_url);
                    g_string_append_printf(json_str,
                        "{\"mount\":\"%s\",\"file\":\"%s\",\"video_format\":\"%s\",\"audio_format\":\"%s\",\"rtsp_url\":\"%s\",\"file_exists\":%s}",
                        escaped_mount, escaped_file, escaped_vf, escaped_af, escaped_rtsp_url, file_exists ? "true" : "false");
                    g_free(escaped_rtsp_url);
                    g_free(rtsp_url);
                    g_free(escaped_mount);
                    g_free(escaped_file);
                    g_free(escaped_vf);
                    g_free(escaped_af);
                    free_vod_rtsp_stream_info(&info);
                } else {
                    g_print("[WARNING] VOD list: failed to get stream info for index %d\n", i);
                }
            }
        } else {
            g_print("[DEBUG] VOD list request: no active streams (count = 0)\n");
        }
    } else {
        g_print("[DEBUG] VOD list request: vod_rtsp_ctx is NULL\n");
    }

    g_string_append(json_str, "]}");
    
    g_print("[DEBUG] VOD list response JSON: %s\n", json_str->str);

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json_str->str, json_str->len);
    g_string_free(json_str, TRUE);
}

// RTMP: Start RTMP streaming
static void rtmp_start_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    const char *rtmp_url = NULL;
    const char *stream_id_str = NULL;
    const char *audio_str = NULL;
    const char *video_format_str = NULL;
    const char *audio_format_str = NULL;
    gchar *id = NULL;

    if (query) {
        rtmp_url = g_hash_table_lookup(query, "url");
        stream_id_str = g_hash_table_lookup(query, "stream_id");
        audio_str = g_hash_table_lookup(query, "audio");
        video_format_str = g_hash_table_lookup(query, "video_format");
        audio_format_str = g_hash_table_lookup(query, "audio_format");
        const char *id_str = g_hash_table_lookup(query, "id");
        if (id_str) id = g_strdup(id_str);
    }

    if (!rtmp_url) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "Missing 'url' parameter", 22);
        g_free(id);
        return;
    }

    gint video_stream_id = stream_id_str ? atoi(stream_id_str) : video_stream_id;
    gboolean audio_enabled = audio_str ? (strcmp(audio_str, "true") == 0 || strcmp(audio_str, "1") == 0) : FALSE;
    const char *vf = video_format_str ? video_format_str : (video_format ? video_format : "h264");
    const char *af = audio_format_str ? audio_format_str : (audio_format ? audio_format : "opus");

    pthread_mutex_lock(&rtmp_lock);
    if (!id) {
        id = g_strdup_printf("rtmp_%d", ++rtmp_counter);
    }

    // Check if ID already exists
    if (g_hash_table_lookup(rtmp_streams, id)) {
        soup_message_set_status(msg, SOUP_STATUS_CONFLICT);
        g_free(id);
        pthread_mutex_unlock(&rtmp_lock);
        return;
    }

    rtmp_stream_t *rs = g_new0(rtmp_stream_t, 1);
    rs->id = g_strdup(id);
    rs->rtmp_url = g_strdup(rtmp_url);
    rs->video_stream_id = video_stream_id;
    rs->audio_enabled = audio_enabled;
    rs->video_format = g_strdup(vf);
    rs->audio_format = g_strdup(af);
    rs->start_time = time(NULL);

    // Build RTMP push pipeline
    // For RTMP, we need to use flvmux to combine video and audio
    const char *video_parser = get_video_parser(vf);
    const char *audio_parser = get_audio_parser(af, audio_encoder);
    const char *encoder = audio_encoder ? audio_encoder : "opusenc";
    gchar *enc = build_enc_string(video_stream_id, vf, video_width, video_height, video_bitrate);
    gchar *pipeline_desc = NULL;

    if (audio_enabled) {
        // Video + Audio RTMP stream
        // Create video source using amba_venccap2 for the specified stream_id
        if (strcmp(video_parser, "identity") == 0) {
            pipeline_desc = g_strdup_printf(
                "amba_venccap2 stream-id=%d enc=%s ! queue ! "
                "flvmux name=mux streamable=true "
                "%s ! queue ! %s ! %s ! mux.audio "
                "mux. ! rtmpsink location=%s",
                video_stream_id, enc, audio_source_element, encoder, audio_parser, rtmp_url);
        } else {
            pipeline_desc = g_strdup_printf(
                "amba_venccap2 stream-id=%d enc=%s ! queue ! %s ! "
                "flvmux name=mux streamable=true "
                "%s ! queue ! %s ! %s ! mux.audio "
                "mux. ! rtmpsink location=%s",
                video_stream_id, enc, video_parser,
                audio_source_element, encoder, audio_parser, rtmp_url);
        }
    } else {
        // Video only RTMP stream
        if (strcmp(video_parser, "identity") == 0) {
            pipeline_desc = g_strdup_printf(
                "amba_venccap2 stream-id=%d enc=%s ! queue ! "
                "flvmux streamable=true ! rtmpsink location=%s",
                video_stream_id, enc, rtmp_url);
        } else {
            pipeline_desc = g_strdup_printf(
                "amba_venccap2 stream-id=%d enc=%s ! queue ! %s ! "
                "flvmux streamable=true ! rtmpsink location=%s",
                video_stream_id, enc, video_parser, rtmp_url);
        }
    }
    g_free(enc);

    rs->pipeline = gst_parse_launch(pipeline_desc, NULL);
    g_free(pipeline_desc);

    if (!rs->pipeline) {
        free_rtmp_stream(rs);
        g_free(id);
        pthread_mutex_unlock(&rtmp_lock);
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        return;
    }

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(rs->pipeline));
    gst_bus_add_signal_watch(bus);
    g_signal_connect(bus, "message", G_CALLBACK(on_bus_message), rs->pipeline);
    g_object_unref(bus);

    gst_element_set_state(rs->pipeline, GST_STATE_PLAYING);
    g_hash_table_insert(rtmp_streams, g_strdup(id), rs);
    pthread_mutex_unlock(&rtmp_lock);

    // Return JSON with streaming ID
    gchar *json = g_strdup_printf("{\"id\": \"%s\", \"url\": \"%s\", \"video_stream_id\": %d, \"audio_enabled\": %s, \"video_format\": \"%s\", \"audio_format\": \"%s\"}",
        id, rtmp_url, video_stream_id, audio_enabled ? "true" : "false", vf, af);
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
    g_free(json);
    g_free(id);
}

// RTMP: Stop RTMP streaming
static void rtmp_stop_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    const char *id = NULL;
    if (query) id = g_hash_table_lookup(query, "id");

    if (!id) {
        g_print("[DEBUG] rtmp_stop_request: Missing 'id' parameter\n");
        add_cors_headers(msg);
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "Missing 'id' parameter", 22);
        return;
    }

    pthread_mutex_lock(&rtmp_lock);
    rtmp_stream_t *rs = g_hash_table_lookup(rtmp_streams, id);
    if (!rs) {
        g_print("[DEBUG] rtmp_stop_request: Stream ID '%s' not found\n", id);
        add_cors_headers(msg);
        soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
        pthread_mutex_unlock(&rtmp_lock);
        return;
    }

    gchar *rtmp_url = g_strdup(rs->rtmp_url);
    g_hash_table_remove(rtmp_streams, id);
    pthread_mutex_unlock(&rtmp_lock);

    gchar *json = g_strdup_printf("{\"id\": \"%s\", \"url\": \"%s\", \"stopped\": true}", id, rtmp_url);
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
    g_free(json);
    g_free(rtmp_url);
}

// RTMP: List all RTMP streams
static void rtmp_list_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    GString *json_str = g_string_new("{\"streams\":[");
    gboolean first = TRUE;

    pthread_mutex_lock(&rtmp_lock);
    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, rtmp_streams);
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        rtmp_stream_t *rs = (rtmp_stream_t *)value;
        if (!first) g_string_append(json_str, ",");
        first = FALSE;
        gchar *escaped_id = json_escape_string(rs->id);
        gchar *escaped_url = json_escape_string(rs->rtmp_url);
        gchar *escaped_vf = json_escape_string(rs->video_format);
        gchar *escaped_af = json_escape_string(rs->audio_format);
        g_string_append_printf(json_str,
            "{\"id\":\"%s\",\"url\":\"%s\",\"video_stream_id\":%d,\"audio_enabled\":%s,\"video_format\":\"%s\",\"audio_format\":\"%s\",\"start_time\":%ld,\"duration\":%ld}",
            escaped_id, escaped_url, rs->video_stream_id, rs->audio_enabled ? "true" : "false",
            escaped_vf, escaped_af, (long)rs->start_time, (long)(time(NULL) - rs->start_time));
        g_free(escaped_id);
        g_free(escaped_url);
        g_free(escaped_vf);
        g_free(escaped_af);
    }
    pthread_mutex_unlock(&rtmp_lock);

    g_string_append(json_str, "]}");

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json_str->str, json_str->len);
    g_string_free(json_str, TRUE);
}

// Forward declaration
static gchar* tcp_client_request_to_host(const gchar* request_json, const gchar* host, guint port);

// TCP client to communicate with ISP service
static gchar* tcp_client_request(const gchar* request_json)
{
    return tcp_client_request_to_host(request_json, isp_service_host, isp_service_port);
}

// Generic TCP client to communicate with any TCP server
static gchar* tcp_client_request_to_host(const gchar* request_json, const gchar* host, guint port)
{
    int sockfd;
    struct sockaddr_in serv_addr;
    char buffer[8192] = {0};
    int n;

    // Create socket
    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        g_printerr("[ERROR] TCP socket creation failed: %s\n", strerror(errno));
        return NULL;
    }

    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);

    // Convert IP address
    if (inet_pton(AF_INET, host, &serv_addr.sin_addr) <= 0) {
        g_printerr("[ERROR] Invalid address/Address not supported: %s\n", host);
        close(sockfd);
        return NULL;
    }

    // Connect to server
    if (connect(sockfd, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        g_printerr("[ERROR] TCP connection failed to %s:%u: %s\n", host, port, strerror(errno));
        close(sockfd);
        return NULL;
    }

    // Send request
    n = send(sockfd, request_json, strlen(request_json), 0);
    if (n < 0) {
        g_printerr("[ERROR] TCP send failed: %s\n", strerror(errno));
        close(sockfd);
        return NULL;
    }

    // Receive response (may need multiple recv calls for large responses)
    GString *response_str = g_string_new(NULL);
    while ((n = recv(sockfd, buffer, sizeof(buffer) - 1, 0)) > 0) {
        buffer[n] = '\0';
        g_string_append(response_str, buffer);
        // Check if we received complete JSON (simple check)
        if (n < (int)sizeof(buffer) - 1) {
            break;  // Likely complete response
        }
    }
    
    if (n < 0) {
        g_printerr("[ERROR] TCP recv failed: %s\n", strerror(errno));
        g_string_free(response_str, TRUE);
        close(sockfd);
        return NULL;
    }

    close(sockfd);
    
    gchar *result = g_string_free(response_str, FALSE);
    return result;
}

// ISP parameters: Get ISP settings
static void isp_get_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    // Default channel ID (can be made configurable)
    u8 channel_id = 0;
    const char *channel_str = NULL;
    if (query) channel_str = g_hash_table_lookup(query, "channel");
    if (channel_str) channel_id = (u8)atoi(channel_str);

    g_print("[DEBUG] ISP get: channel_id=%d, connecting to TCP server %s:%d\n", channel_id, isp_service_host, isp_service_port);

    // Build request JSON
    gchar *request_json = g_strdup_printf("{\"action\":\"get\",\"channel\":%d}", channel_id);

    // Send TCP request to ISP service
    gchar *response_json = tcp_client_request(request_json);
    g_free(request_json);

    if (!response_json) {
        gchar *error_json = g_strdup_printf("{\"error\":\"Failed to connect to ISP service at %s:%d. Make sure iv_aaa_service is running with -t option.\",\"channel_count\":0}", 
            isp_service_host, isp_service_port);
        soup_message_set_status(msg, SOUP_STATUS_SERVICE_UNAVAILABLE);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_json, strlen(error_json));
        g_free(error_json);
        return;
    }

    g_print("[DEBUG] ISP get response: %s\n", response_json);

    // Return response from TCP server
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json, strlen(response_json));
    g_free(response_json);
}

// ISP parameters: Set ISP settings
static void isp_set_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    if (!query) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        return;
    }

    // Default channel ID
    u8 channel_id = 0;
    const char *channel_str = g_hash_table_lookup(query, "channel");
    if (channel_str) channel_id = (u8)atoi(channel_str);

    g_print("[DEBUG] ISP set: channel_id=%d, connecting to TCP server %s:%d\n", channel_id, isp_service_host, isp_service_port);

    // Build request JSON with all parameters from query
    GString *request_json = g_string_new("{");
    g_string_append_printf(request_json, "\"action\":\"set\",\"channel\":%d", channel_id);

    // Add all parameters from query to request JSON
    const char *sharpening_str = g_hash_table_lookup(query, "sharpening");
    if (sharpening_str) {
        g_string_append_printf(request_json, ",\"sharpening\":%s", sharpening_str);
    }
    const char *contrast_str = g_hash_table_lookup(query, "contrast");
    if (contrast_str) {
        g_string_append_printf(request_json, ",\"contrast\":%s", contrast_str);
    }
    const char *hue_str = g_hash_table_lookup(query, "hue");
    if (hue_str) {
        g_string_append_printf(request_json, ",\"hue\":%s", hue_str);
    }
    const char *saturation_str = g_hash_table_lookup(query, "saturation");
    if (saturation_str) {
        g_string_append_printf(request_json, ",\"saturation\":%s", saturation_str);
    }
    const char *brightness_str = g_hash_table_lookup(query, "brightness");
    if (brightness_str) {
        g_string_append_printf(request_json, ",\"brightness\":%s", brightness_str);
    }
    const char *ae_enabled_str = g_hash_table_lookup(query, "ae_enabled");
    if (ae_enabled_str) {
        g_string_append_printf(request_json, ",\"ae_enabled\":%s", 
            (strcmp(ae_enabled_str, "true") == 0 || strcmp(ae_enabled_str, "1") == 0) ? "true" : "false");
    }
    const char *ae_target_ratio_str = g_hash_table_lookup(query, "ae_target_ratio");
    if (ae_target_ratio_str) {
        g_string_append_printf(request_json, ",\"ae_target_ratio\":%s", ae_target_ratio_str);
    }
    const char *awb_enabled_str = g_hash_table_lookup(query, "awb_enabled");
    if (awb_enabled_str) {
        g_string_append_printf(request_json, ",\"awb_enabled\":%s", 
            (strcmp(awb_enabled_str, "true") == 0 || strcmp(awb_enabled_str, "1") == 0) ? "true" : "false");
    }
    const char *awb_mode_str = g_hash_table_lookup(query, "awb_mode");
    if (awb_mode_str) {
        g_string_append_printf(request_json, ",\"awb_mode\":%s", awb_mode_str);
    }

    g_string_append(request_json, "}");

    g_print("[DEBUG] ISP set request JSON: %s\n", request_json->str);

    // Send TCP request to ISP service
    gchar *response_json = tcp_client_request(request_json->str);
    g_string_free(request_json, TRUE);

    if (!response_json) {
        gchar *error_json = g_strdup_printf("{\"error\":\"Failed to connect to ISP service at %s:%d. Make sure iv_aaa_service is running with -t option.\"}", 
            isp_service_host, isp_service_port);
        soup_message_set_status(msg, SOUP_STATUS_SERVICE_UNAVAILABLE);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_json, strlen(error_json));
        g_free(error_json);
        return;
    }

    g_print("[DEBUG] ISP set response: %s\n", response_json);

    // Return response from TCP server
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json, strlen(response_json));
    g_free(response_json);
}

// System management: Get WiFi configuration
static void system_get_wifi_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    gchar *request_json = g_strdup("{\"action\":\"get_wifi\"}");
    gchar *response_json = tcp_client_request_to_host(request_json, system_manager_host, system_manager_port);
    g_free(request_json);

    if (!response_json) {
        gchar *error_json = g_strdup_printf("{\"error\":\"Failed to connect to system manager at %s:%u. Make sure iv-system-manager is running.\"}", 
            system_manager_host, system_manager_port);
        soup_message_set_status(msg, SOUP_STATUS_SERVICE_UNAVAILABLE);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_json, strlen(error_json));
        g_free(error_json);
        return;
    }

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json, strlen(response_json));
    g_free(response_json);
}

// System management: Set WiFi configuration
static void system_set_wifi_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    if (!query) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        return;
    }

    const char *ap_name = g_hash_table_lookup(query, "ap_name");
    const char *password = g_hash_table_lookup(query, "password");
    const char *mode = g_hash_table_lookup(query, "mode");

    if (!ap_name || !password) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "{\"error\":\"Missing 'ap_name' or 'password' parameter\"}", 52);
        return;
    }

    gchar *escaped_ap_name = json_escape_string(ap_name);
    gchar *escaped_password = json_escape_string(password);
    gchar *request_json = NULL;
    
    if (mode) {
        gchar *escaped_mode = json_escape_string(mode);
        request_json = g_strdup_printf("{\"action\":\"set_wifi\",\"ap_name\":\"%s\",\"password\":\"%s\",\"mode\":\"%s\"}", 
            escaped_ap_name, escaped_password, escaped_mode);
        g_free(escaped_mode);
    } else {
        request_json = g_strdup_printf("{\"action\":\"set_wifi\",\"ap_name\":\"%s\",\"password\":\"%s\"}", 
            escaped_ap_name, escaped_password);
    }
    
    g_free(escaped_ap_name);
    g_free(escaped_password);

    gchar *response_json = tcp_client_request_to_host(request_json, system_manager_host, system_manager_port);
    g_free(request_json);

    if (!response_json) {
        gchar *error_json = g_strdup_printf("{\"error\":\"Failed to connect to system manager at %s:%u. Make sure iv-system-manager is running.\"}", 
            system_manager_host, system_manager_port);
        soup_message_set_status(msg, SOUP_STATUS_SERVICE_UNAVAILABLE);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_json, strlen(error_json));
        g_free(error_json);
        return;
    }

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json, strlen(response_json));
    g_free(response_json);
}

// System management: Get SD card capacity
static void system_get_sd_capacity_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    gchar *request_json = g_strdup("{\"action\":\"get_sd_capacity\"}");
    gchar *response_json = tcp_client_request_to_host(request_json, system_manager_host, system_manager_port);
    g_free(request_json);

    if (!response_json) {
        gchar *error_json = g_strdup_printf("{\"error\":\"Failed to connect to system manager at %s:%u. Make sure iv-system-manager is running.\"}", 
            system_manager_host, system_manager_port);
        soup_message_set_status(msg, SOUP_STATUS_SERVICE_UNAVAILABLE);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_json, strlen(error_json));
        g_free(error_json);
        return;
    }

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json, strlen(response_json));
    g_free(response_json);
}

// System management: Factory reset
static void system_factory_reset_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    if (strcmp(method, "POST") != 0) {
        soup_message_set_status(msg, SOUP_STATUS_METHOD_NOT_ALLOWED);
        return;
    }

    gchar *request_json = g_strdup("{\"action\":\"factory_reset\"}");
    gchar *response_json = tcp_client_request_to_host(request_json, system_manager_host, system_manager_port);
    g_free(request_json);

    if (!response_json) {
        gchar *error_json = g_strdup_printf("{\"error\":\"Failed to connect to system manager at %s:%u. Make sure iv-system-manager is running.\"}", 
            system_manager_host, system_manager_port);
        soup_message_set_status(msg, SOUP_STATUS_SERVICE_UNAVAILABLE);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_json, strlen(error_json));
        g_free(error_json);
        return;
    }

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json, strlen(response_json));
    g_free(response_json);
}

// System management: Firmware upgrade
static void system_firmware_upgrade_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    if (strcmp(method, "POST") != 0) {
        soup_message_set_status(msg, SOUP_STATUS_METHOD_NOT_ALLOWED);
        return;
    }

    if (!query) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "{\"error\":\"Missing query parameters\"}", 34);
        return;
    }

    const char *firmware_file = g_hash_table_lookup(query, "firmware_file");
    if (!firmware_file) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, "{\"error\":\"Missing 'firmware_file' parameter\"}", 47);
        return;
    }

    gchar *escaped_file = json_escape_string(firmware_file);
    gchar *request_json = g_strdup_printf("{\"action\":\"firmware_upgrade\",\"firmware_file\":\"%s\"}", escaped_file);
    g_free(escaped_file);

    gchar *response_json = tcp_client_request_to_host(request_json, system_manager_host, system_manager_port);
    g_free(request_json);

    if (!response_json) {
        gchar *error_json = g_strdup_printf("{\"error\":\"Failed to connect to system manager at %s:%u. Make sure iv-system-manager is running.\"}", 
            system_manager_host, system_manager_port);
        soup_message_set_status(msg, SOUP_STATUS_SERVICE_UNAVAILABLE);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_json, strlen(error_json));
        g_free(error_json);
        return;
    }

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json, strlen(response_json));
    g_free(response_json);
}

// System management: Get firmware info
static void system_get_firmware_info_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    // Get firmware info from camera_config
    camera_config_t *config = NULL;
    gchar *config_file = g_strdup("camera_config.json");
    config = camera_config_load(config_file);
    g_free(config_file);

    // Build JSON response using GString
    GString *json_str = g_string_new("{");
    g_string_append(json_str, "\"status\":\"success\"");
    
    if (config) {
        if (config->sw_version) {
            gchar *escaped = json_escape_string(config->sw_version);
            g_string_append_printf(json_str, ",\"sw_version\":\"%s\"", escaped);
            g_free(escaped);
        }
        if (config->sw_last_updated) {
            gchar *escaped = json_escape_string(config->sw_last_updated);
            g_string_append_printf(json_str, ",\"sw_last_updated\":\"%s\"", escaped);
            g_free(escaped);
        }
        if (config->sdk_version) {
            gchar *escaped = json_escape_string(config->sdk_version);
            g_string_append_printf(json_str, ",\"sdk_version\":\"%s\"", escaped);
            g_free(escaped);
        }
        if (config->isp_version) {
            gchar *escaped = json_escape_string(config->isp_version);
            g_string_append_printf(json_str, ",\"isp_version\":\"%s\"", escaped);
            g_free(escaped);
        }
        if (config->cvflow_version) {
            gchar *escaped = json_escape_string(config->cvflow_version);
            g_string_append_printf(json_str, ",\"cvflow_version\":\"%s\"", escaped);
            g_free(escaped);
        }
        if (config->hw_version) {
            gchar *escaped = json_escape_string(config->hw_version);
            g_string_append_printf(json_str, ",\"hw_version\":\"%s\"", escaped);
            g_free(escaped);
        }
        
        camera_config_free(config);
    }
    
    g_string_append(json_str, "}");

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json_str->str, json_str->len);
    g_string_free(json_str, TRUE);
}



// System management: Get process status
static void system_get_process_status_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data)
{
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    gchar *request_json = g_strdup("{\"action\":\"get_process_status\"}");
    gchar *response_json = tcp_client_request_to_host(request_json, system_manager_host, system_manager_port);
    g_free(request_json);

    if (!response_json) {
        gchar *error_json = g_strdup_printf("{\"error\":\"Failed to connect to system manager at %s:%u. Make sure iv-system-manager is running.\"}", 
            system_manager_host, system_manager_port);
        soup_message_set_status(msg, SOUP_STATUS_SERVICE_UNAVAILABLE);
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, error_json, strlen(error_json));
        g_free(error_json);
        return;
    }

    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json, strlen(response_json));
    g_free(response_json);
}

//获取文件和文件夹列表
static void get_dirs_files_request(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data){
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    //1、跨域处理
    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    char*dirpath=NULL;
    //2、获取根目录路径
    if(query){
        dirpath = g_hash_table_lookup(query,"path");
    }

    //3、判断路径是否为空
    if(!dirpath){
       soup_message_set_status(msg,SOUP_STATUS_BAD_REQUEST);
       return; 
    }

     // 4、打开文件夹
    DIR* dir = opendir(dirpath);
    if(!dir) {
        soup_message_set_status(msg, SOUP_STATUS_NOT_FOUND);
        GString* json_str = g_string_new("{");
        g_string_append_printf(json_str, "\"msg\":\"打开文件夹失败\",\"root_directory\":{}");
        g_string_append(json_str, "}");
        soup_message_headers_set_content_type(msg->response_headers,"application/json",NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json_str->str, json_str->len);
        g_string_free(json_str, TRUE); // 修正：添加TRUE释放内部缓冲区
        dir = NULL;
        return;
    }

    // 5、遍历子文件（夹）
    struct dirent* entry;
    GSList* dir_list = NULL;
    GSList* file_list = NULL;
    while((entry = readdir(dir)) != NULL) {
        // 修正：strcmp比较的是字符串，不是单个字符
        if(entry->d_name[0] == '.') continue; // 跳过.和..开头的隐藏文件/目录
        gchar* name = g_strdup(entry->d_name);
        // 判断子文件类型 文件/目录
        if(entry->d_type == DT_DIR) {
            // 目录：修正：g_slist_append返回新链表头，必须赋值
            dir_list = g_slist_append(dir_list, name);
        } else if(entry->d_type == DT_REG) {
            // 文件：修正：g_slist_append返回新链表头，必须赋值
            file_list = g_slist_append(file_list, name);
        }
    }
    closedir(dir); // 补充：遍历完成后关闭目录

    // 6、封装响应格式
    // 6.1 初始化JSON根结构
    GString* json = g_string_new("{");
    g_string_append_printf(json, "\"msg\":\"查找成功\",\"root_directory\":{\"path\":\"%s\",", dirpath);

    // 6.2 拼接目录列表（dirs数组）
    g_string_append(json, "\"dirs\":[");
    gboolean is_first_dir = TRUE;
    for (GSList *iter = dir_list; iter != NULL; iter = iter->next) {
        const gchar *dirname = (const gchar *)iter->data;
        if (!is_first_dir) {
            g_string_append(json, ","); // 非第一个元素添加逗号分隔
        }
        g_string_append_printf(json, "\"%s\"", dirname); // 拼接目录名（带双引号）
        is_first_dir = FALSE;
    }
    g_string_append(json, "],");

    // 6.3 拼接文件列表（files数组）
    g_string_append(json, "\"files\":[");
    gboolean is_first_file = TRUE;
    for (GSList *iter = file_list; iter != NULL; iter = iter->next) {
        const gchar *filename = (const gchar *)iter->data;
        if (!is_first_file) {
            g_string_append(json, ","); // 非第一个元素添加逗号分隔
        }
        g_string_append_printf(json, "\"%s\"", filename); // 拼接文件名（带双引号）
        is_first_file = FALSE;
    }
    g_string_append(json, "]");

    // 6.4 闭合JSON结构
    g_string_append(json, "}}");
    
    //7、设置响应格式
    soup_message_set_status(msg,SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers,"application/json",NULL);
    soup_message_body_append(msg->response_body,SOUP_MEMORY_COPY,json->str,json->len);

    //8、释放资源
    g_print("[DEBUG] query files and dirs success,json = %s\n",json->str);

    g_string_free(json,TRUE);
    g_slist_free_full(dir_list,g_free);
    g_slist_free_full(file_list,g_free);

}

//上传文件
static void upload_file(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data) {
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    // GLib 相关变量
    GFile *file = NULL;
    GFileOutputStream *stream = NULL;
    gboolean result = FALSE;
    GError *error = NULL;
    gsize bytes_written = 0;
    
    // 原有变量
    char* filepath = NULL;
    SoupBuffer *buffer = NULL;
    GString *response_json = NULL;
    char *json_str = NULL;  // 用于存储格式化后的JSON字符串

    // 1、跨域处理
    const char *method = get_method_name(msg);
    if (strcmp(method, "OPTIONS") == 0) {
        log_request_info("OPTIONS", path, query);
        handle_options_request(server, msg, path, query, client, user_data);
        return;
    }

    log_request_info(method, path, query);
    add_cors_headers(msg);

    // 2、获取文件路径和二进制数据
    if (query) {
        filepath = g_hash_table_lookup(query, "filepath");
    }
    if (!filepath || strlen(filepath) == 0) {
        g_printerr("[DEBUG] Not Find filepath\n");
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        
        // 使用 g_string_new 替代 g_string_new_printf
        response_json = g_string_new("{\"msg\":\"缺少文件路径参数\",\"filepath\":\"\"}");
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json->str, response_json->len);
        g_string_free(response_json, TRUE);
        return;
    }

    buffer = soup_message_body_flatten(msg->request_body);
    if (buffer == NULL || buffer->length == 0) {
        g_printerr("[DEBUG] Not Find request body data\n");
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        
        response_json = g_string_new("{\"msg\":\"请求体为空\",\"filepath\":\"\"}");
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json->str, response_json->len);
        g_string_free(response_json, TRUE);
        return;
    }

    // 3. 使用 GLib 写入文件
    file = g_file_new_for_path(filepath);
    if (!file) {
        g_printerr("[DEBUG] Failed to create GFile for path: %s\n", filepath);
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        
        response_json = g_string_new("{\"msg\":\"创建文件对象失败\",\"filepath\":\"\"}");
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json->str, response_json->len);
        g_string_free(response_json, TRUE);
        goto cleanup;
    }

    // 替换文件（覆盖模式）
    stream = g_file_replace(file, NULL, FALSE, G_FILE_CREATE_REPLACE_DESTINATION, NULL, &error);
    if (error) {
        g_printerr("[DEBUG] Failed to create file stream: %s\n", error->message);
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        
        // 使用 g_strdup_printf 替代 g_string_new_printf
        json_str = g_strdup_printf("{\"msg\":\"创建文件流失败\",\"filepath\":\"%s\",\"error\":\"%s\"}",
                                   filepath, error->message);
        response_json = g_string_new(json_str);
        g_free(json_str);
        
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json->str, response_json->len);
        g_string_free(response_json, TRUE);
        g_error_free(error);
        goto cleanup;
    }

    // 使用 write_all 确保完整写入
    result = g_output_stream_write_all(G_OUTPUT_STREAM(stream),
                                      buffer->data,
                                      buffer->length,
                                      &bytes_written,
                                      NULL,
                                      &error);
    
    if (!result || error) {
        g_printerr("[DEBUG] Failed to write file: %s\n", error ? error->message : "Unknown error");
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        
        const char *error_msg = error ? error->message : "未知错误";
        // 使用 g_strdup_printf
        json_str = g_strdup_printf("{\"msg\":\"文件写入失败\",\"filepath\":\"%s\",\"error\":\"%s\"}",
                                   filepath, error_msg);
        response_json = g_string_new(json_str);
        g_free(json_str);
        
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json->str, response_json->len);
        g_string_free(response_json, TRUE);
        if (error) g_error_free(error);
        goto cleanup;
    }

    // 检查是否全部写入
    if (bytes_written != buffer->length) {
        g_printerr("[DEBUG] File write incomplete: %s, written %lu bytes, expected %lu bytes\n",
                  filepath, (unsigned long)bytes_written, (unsigned long)buffer->length);
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        
        // 修复：使用 %lu 而不是 %zu
        json_str = g_strdup_printf("{\"msg\":\"文件写入不完整\",\"filepath\":\"%s\",\"written\":%lu,\"expected\":%lu}",
                                   filepath, (unsigned long)bytes_written, (unsigned long)buffer->length);
        response_json = g_string_new(json_str);
        g_free(json_str);
        
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json->str, response_json->len);
        g_string_free(response_json, TRUE);
        goto cleanup;
    }

    // 关闭流
    if (!g_output_stream_close(G_OUTPUT_STREAM(stream), NULL, &error)) {
        g_printerr("[DEBUG] Failed to close file stream: %s\n", error ? error->message : "Unknown error");
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        
        const char *error_msg = error ? error->message : "未知错误";
        json_str = g_strdup_printf("{\"msg\":\"文件关闭失败\",\"filepath\":\"%s\",\"error\":\"%s\"}",
                                   filepath, error_msg);
        response_json = g_string_new(json_str);
        g_free(json_str);
        
        soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json->str, response_json->len);
        g_string_free(response_json, TRUE);
        if (error) g_error_free(error);
        goto cleanup;
    }

    // 写入成功
    // 修复：使用 %lu 而不是 %zu
    json_str = g_strdup_printf("{\"msg\":\"文件上传成功\",\"filepath\":\"%s\",\"size\":%lu}",
                               filepath, (unsigned long)bytes_written);
    response_json = g_string_new(json_str);
    g_free(json_str);
    
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_json->str, response_json->len);
    g_string_free(response_json, TRUE);

cleanup:
    // 资源释放
    if (buffer) {
        soup_buffer_free(buffer);
    }
    if (stream) {
        g_object_unref(stream);
    }
    if (file) {
        g_object_unref(file);
    }
}

/**
 * @brief 按":"分割字符串，转为exec函数所需的char* args[]数组（NULL结尾）
 * @param input 待分割的字符串（如"-t:-a:10"）
 * @param args 输出参数：指向char*数组的指针（需调用者最终free）
 * @return int 成功返回参数个数（不含NULL），失败返回-1
 */
int split_to_exec_args(const char *input, char ***args) {
    // 1. 入参校验
    if (!input || !args) {
        fprintf(stderr, "[ERROR] 入参为空\n");
        return -1;
    }
    if (strlen(input) == 0) {
        fprintf(stderr, "[ERROR] 输入字符串为空\n");
        return -1;
    }

    // 2. 第一步：统计":"的个数，确定参数个数
    int colon_count = 0;
    for (const char *p = input; *p != '\0'; p++) {
        if (*p == ':') {
            colon_count++;
        }
    }
    int arg_count = colon_count + 1; // 分割后的参数个数（如1个: → 2个参数）
    if (arg_count == 0) {
        fprintf(stderr, "[ERROR] 无有效参数\n");
        return -1;
    }

    // 3. 分配char*数组内存（+1 用于存储末尾的NULL）
    *args = (char **)malloc((arg_count + 1) * sizeof(char *));
    if (!*args) {
        fprintf(stderr, "[ERROR] 分配args数组内存失败：%s\n", strerror(errno));
        return -1;
    }

    // 4. 第二步：按":"分割字符串，逐个复制到args数组
    const char *start = input;
    int idx = 0;
    for (const char *p = input; *p != '\0'; p++) {
        if (*p == ':') {
            // 计算当前子串长度
            size_t len = p - start;
            // 分配子串内存（+1 用于存储\0）
            (*args)[idx] = (char *)malloc(len + 1);
            if (!(*args)[idx]) {
                fprintf(stderr, "[ERROR] 分配子串内存失败：%s\n", strerror(errno));
                // 内存泄漏防护：释放已分配的内存
                for (int i = 0; i < idx; i++) {
                    free((*args)[i]);
                }
                free(*args);
                *args = NULL;
                return -1;
            }
            // 复制子串并添加\0结尾
            strncpy((*args)[idx], start, len);
            (*args)[idx][len] = '\0';
            idx++;
            start = p + 1; // 移动到下一个子串的起始位置
        }
    }

    // 处理最后一个子串（循环结束后，start指向最后一个子串开头）
    size_t last_len = strlen(start);
    (*args)[idx] = (char *)malloc(last_len + 1);
    if (!(*args)[idx]) {
        fprintf(stderr, "[ERROR] 分配最后一个子串内存失败：%s\n", strerror(errno));
        for (int i = 0; i < idx; i++) {
            free((*args)[i]);
        }
        free(*args);
        *args = NULL;
        return -1;
    }
    strcpy((*args)[idx], start);
    idx++;

    // 5. 添加NULL结尾（exec函数要求）
    (*args)[idx] = NULL;

    // 6. 返回参数个数（不含NULL）
    return arg_count;
}

/**
 * @brief 释放split_to_exec_args分配的内存
 * @param args 由split_to_exec_args生成的char*数组
 */
void free_exec_args(char ***args) {
    if (!args || !*args) {
        return;
    }
    // 逐个释放子串内存
    for (int i = 0; (*args)[i] != NULL; i++) {
        free((*args)[i]);
        (*args)[i] = NULL;
    }
    // 释放数组本身
    free(*args);
    *args = NULL;
}

// 辅助函数：安全关闭管道
static void close_pipes(int stdout_pipe[2], int stderr_pipe[2]) {
    if (stdout_pipe[0] >= 0) close(stdout_pipe[0]);
    if (stdout_pipe[1] >= 0) close(stdout_pipe[1]);
    if (stderr_pipe[0] >= 0) close(stderr_pipe[0]);
    if (stderr_pipe[1] >= 0) close(stderr_pipe[1]);
    
    stdout_pipe[0] = stdout_pipe[1] = -1;
    stderr_pipe[0] = stderr_pipe[1] = -1;
}

static void execute_file(SoupServer *server, SoupMessage *msg, const char *path, 
                                GHashTable *query, SoupClientContext *client, gpointer user_data) {
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    g_print("[DEBUG] === execute_file started ===\n");

    // 基础防护
    if (!msg) {
        g_print("[ERROR] msg is NULL\n");
        return;
    }

    // 跨域处理
    add_cors_headers(msg);

    // 拿到参数
    const gchar* filepath = NULL;  // 改为 const，明确表示这是只读的
    gchar* response_str = NULL;
    char*args_str=NULL;
    int args_size=0;
    if(!query){
        g_print("[DEBUG] query is NULL");
        soup_message_set_status(msg,SOUP_STATUS_BAD_REQUEST);
        response_str = g_strdup("{\"msg\":\"Not Find filepath\"}");
        goto response;
    }

    filepath = g_hash_table_lookup(query,"filepath");
    if(!filepath){
        g_print("[DEBUG] query Not Find filepath");
        soup_message_set_status(msg,SOUP_STATUS_BAD_REQUEST);
        response_str = g_strdup("{\"msg\":\"Not Find filepath\"}");
        goto response;
    }
    args_str = g_hash_table_lookup(query,"args");

    g_print("[DEUBG] filepath = %s,args_str = %s\n",filepath,args_str?args_str:"NULL");
    
    // 声明exec_args（char** 类型）
    char **exec_args = NULL;

    // 修复点1：传递exec_args的地址（char***）给split_to_exec_args
    if (!args_str || split_to_exec_args(args_str, &exec_args) == -1) {
        g_print("[DEBUG] split_to_exec_args fail or args_str = NULL \n");
        
        // 修复点2：构建仅包含filepath的exec_args数组（正确的内存分配+字符串拷贝）
        // 步骤1：分配数组内存（2个元素：filepath + NULL）
        exec_args = (char**)malloc(sizeof(char*) * 2);
        if (!exec_args) { // 校验内存分配
            g_print("[ERROR] malloc exec_args failed: %s\n", strerror(errno));
            // 处理内存分配失败（比如返回错误）
            return; // 或其他错误处理逻辑
        }

        // 步骤2：分配filepath字符串的内存（长度=字符串实际长度+1，用于\0）
        size_t filepath_len = strlen(filepath);
        exec_args[0] = (char*)malloc(filepath_len + 1);
        if (!exec_args[0]) { // 校验内存分配
            g_print("[ERROR] malloc exec_args[0] failed: %s\n", strerror(errno));
            free(exec_args); // 释放已分配的数组内存
            exec_args = NULL;
            return;
        }

        // 步骤3：拷贝字符串并添加\0结尾（用strcpy，自动加\0）
        strcpy(exec_args[0], filepath);

        // 步骤4：设置NULL结尾（exec函数要求）
        exec_args[1] = NULL;
    }

    // 检查文件是否存在且可执行
    if (access(filepath, F_OK) != 0) {
        g_print("[ERROR] File does not exist: %s\n", filepath);
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        response_str = g_strdup_printf("{\"msg\":\"文件不存在: %s\"}", filepath);
        goto response;
    }
    
    // 如果文件不可执行，尝试添加执行权限
    if (access(filepath, X_OK) != 0) {
        g_print("[WARN] File not executable: %s, trying to add execute permission\n", filepath);
        
        if (chmod(filepath, S_IRUSR | S_IWUSR | S_IXUSR | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH) != 0) {
            g_print("[ERROR] Failed to add execute permission: %s\n", strerror(errno));
            soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
            response_str = g_strdup_printf("{\"msg\":\"文件不可执行，且无法添加执行权限: %s\"}", filepath);
            goto response;
        }
        
        g_print("[DEBUG] Added execute permission to: %s\n", filepath);
        
        // 再次检查权限
        if (access(filepath, X_OK) != 0) {
            g_print("[ERROR] File still not executable after chmod: %s\n", filepath);
            soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
            response_str = g_strdup_printf("{\"msg\":\"添加执行权限后文件仍不可执行: %s\"}", filepath);
            goto response;
        }
    }

    // ===== 执行命令并捕获输出 =====
    g_print("[DEBUG] Executing command: %s\n", filepath);
    
    // 创建管道用于捕获子进程输出
    int stdout_pipe[2] = {-1, -1};
    int stderr_pipe[2] = {-1, -1};
    
    if (pipe(stdout_pipe) < 0) {
        g_print("[ERROR] Failed to create stdout pipe: %s\n", strerror(errno));
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        response_str = g_strdup("{\"msg\":\"创建管道失败\"}");
        goto response;
    }
    
    if (pipe(stderr_pipe) < 0) {
        g_print("[ERROR] Failed to create stderr pipe: %s\n", strerror(errno));
        close_pipes(stdout_pipe, stderr_pipe);
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        response_str = g_strdup("{\"msg\":\"创建管道失败\"}");
        goto response;
    }

    // 创建子进程
    pid_t pid = fork();
    if (pid < 0) {
        // fork失败
        g_print("[ERROR] Fork failed: %s\n", strerror(errno));
        close_pipes(stdout_pipe, stderr_pipe);
        soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
        response_str = g_strdup("{\"msg\":\"创建子进程失败\"}");
        goto response;
    } else if (pid == 0) {
        // 子进程
        
        // 关闭父进程端的管道
        if (stdout_pipe[0] >= 0) close(stdout_pipe[0]);
        if (stderr_pipe[0] >= 0) close(stderr_pipe[0]);
        
        // 重定向标准输出到管道
        if (dup2(stdout_pipe[1], STDOUT_FILENO) < 0) {
            perror("dup2 stdout failed");
            _exit(EXIT_FAILURE);
        }
        
        // 重定向标准错误到管道
        if (dup2(stderr_pipe[1], STDERR_FILENO) < 0) {
            perror("dup2 stderr failed");
            _exit(EXIT_FAILURE);
        }
        
        // 关闭管道的写入端（已经复制到STDOUT/STDERR）
        if (stdout_pipe[1] >= 0) close(stdout_pipe[1]);
        if (stderr_pipe[1] >= 0) close(stderr_pipe[1]);
        
        g_print("[DEBUG] Child process executing: %s\n", filepath);
        
        // 使用execv执行命令
        execv(filepath, exec_args);
        
        // 如果execv失败
        perror("execv failed");
        _exit(EXIT_FAILURE);
    } else {
        // 父进程
        
        // 关闭子进程端的管道
        if (stdout_pipe[1] >= 0) close(stdout_pipe[1]);
        if (stderr_pipe[1] >= 0) close(stderr_pipe[1]);
        
        g_print("[DEBUG] Parent waiting for child PID: %d\n", pid);
        
        // 读取子进程输出
        char output_buffer[4096];
        ssize_t bytes_read;
        GString *stdout_output = g_string_new("");
        GString *stderr_output = g_string_new("");
        
        // 使用select同时读取stdout和stderr
        fd_set read_fds;
        int max_fd = (stdout_pipe[0] > stderr_pipe[0]) ? stdout_pipe[0] : stderr_pipe[0];
        
        int pipes_open = 2;  // 两个管道都打开
        
        while (pipes_open > 0) {
            FD_ZERO(&read_fds);
            if (stdout_pipe[0] >= 0) FD_SET(stdout_pipe[0], &read_fds);
            if (stderr_pipe[0] >= 0) FD_SET(stderr_pipe[0], &read_fds);
            
            // 设置超时（可选）
            struct timeval timeout;
            timeout.tv_sec = 5;  // 5秒超时
            timeout.tv_usec = 0;
            
            int ready = select(max_fd + 1, &read_fds, NULL, NULL, &timeout);
            
            if (ready < 0) {
                g_print("[ERROR] select failed: %s\n", strerror(errno));
                break;
            } else if (ready == 0) {
                g_print("[WARN] Timeout waiting for command output\n");
                break;
            }
            
            // 检查stdout是否有数据
            if (stdout_pipe[0] >= 0 && FD_ISSET(stdout_pipe[0], &read_fds)) {
                bytes_read = read(stdout_pipe[0], output_buffer, sizeof(output_buffer) - 1);
                if (bytes_read > 0) {
                    output_buffer[bytes_read] = '\0';
                    g_string_append(stdout_output, output_buffer);
                } else if (bytes_read == 0) {
                    // EOF，管道关闭
                    close(stdout_pipe[0]);
                    stdout_pipe[0] = -1;
                    pipes_open--;
                }
            }
            
            // 检查stderr是否有数据
            if (stderr_pipe[0] >= 0 && FD_ISSET(stderr_pipe[0], &read_fds)) {
                bytes_read = read(stderr_pipe[0], output_buffer, sizeof(output_buffer) - 1);
                if (bytes_read > 0) {
                    output_buffer[bytes_read] = '\0';
                    g_string_append(stderr_output, output_buffer);
                } else if (bytes_read == 0) {
                    // EOF，管道关闭
                    close(stderr_pipe[0]);
                    stderr_pipe[0] = -1;
                    pipes_open--;
                }
            }
        }
        
        // 等待子进程结束
        int status;
        waitpid(pid, &status, 0);
        
        // 确保所有管道都已关闭
        close_pipes(stdout_pipe, stderr_pipe);
        
        // 构建响应
        if (WIFEXITED(status)) {
            int exit_code = WEXITSTATUS(status);
            g_print("[DEBUG] Child exited with code: %d\n", exit_code);
            
            // 准备输出
            const char *stdout_str = stdout_output->str;
            const char *stderr_str = stderr_output->str;
            
            // 转义JSON特殊字符
            char *escaped_stdout = g_strescape(stdout_str, NULL);
            char *escaped_stderr = g_strescape(stderr_str, NULL);
            
            if (exit_code == 0) {
                soup_message_set_status(msg, SOUP_STATUS_OK);
                response_str = g_strdup_printf(
                    "{\"msg\":\"执行成功\", \"exit_code\":%d, \"stdout\":\"%s\", \"stderr\":\"%s\"}",
                    exit_code, escaped_stdout, escaped_stderr
                );
            } else {
                soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
                response_str = g_strdup_printf(
                    "{\"msg\":\"执行失败\", \"exit_code\":%d, \"stdout\":\"%s\", \"stderr\":\"%s\"}",
                    exit_code, escaped_stdout, escaped_stderr
                );
            }
            
            g_free(escaped_stdout);
            g_free(escaped_stderr);
        } else if (WIFSIGNALED(status)) {
            int sig = WTERMSIG(status);
            g_print("[DEBUG] Child killed by signal: %d\n", sig);
            
            const char *stdout_str = stdout_output->str;
            const char *stderr_str = stderr_output->str;
            char *escaped_stdout = g_strescape(stdout_str, NULL);
            char *escaped_stderr = g_strescape(stderr_str, NULL);
            
            soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
            response_str = g_strdup_printf(
                "{\"msg\":\"进程被信号终止\", \"signal\":%d, \"stdout\":\"%s\", \"stderr\":\"%s\"}",
                sig, escaped_stdout, escaped_stderr
            );
            
            g_free(escaped_stdout);
            g_free(escaped_stderr);
        } else {
            g_print("[DEBUG] Child terminated abnormally\n");
            soup_message_set_status(msg, SOUP_STATUS_INTERNAL_SERVER_ERROR);
            response_str = g_strdup("{\"msg\":\"执行异常\"}");
        }
        
        // 清理输出缓冲区
        g_string_free(stdout_output, TRUE);
        g_string_free(stderr_output, TRUE);
    }

response:
    // 确保响应JSON非空
    if (!response_str) {
        response_str = g_strdup("{\"msg\":\"未知错误\"}");
    }
    
    if(exec_args){
        free_exec_args(&exec_args);
    }

    // 发送响应
    g_print("[DEBUG] Response sent: %s\n", response_str);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_str, strlen(response_str));
    soup_message_body_complete(msg->response_body);
    
    // 释放资源
    g_free(response_str);
    
    g_print("[DEBUG] === execute_file finished ===\n");
}

static void delete_file(SoupServer *server, SoupMessage *msg, const char *path, GHashTable *query, SoupClientContext *client, gpointer user_data) {
    (void)server;
    (void)path;
    (void)query;
    (void)client;
    (void)user_data;

    g_print("[DEBUG] === delete_file ===\n");

    // 基础防护
    if (!msg) {
        g_print("[ERROR] msg is NULL\n");
        return;
    }

    // 跨域处理
    add_cors_headers(msg);

    // 拿到参数
    const gchar* filepath = NULL;  // 改为 const，明确表示这是只读的
    gchar* response_str = NULL;
    
    if(!query){
        g_print("[DEBUG] query is NULL");
        soup_message_set_status(msg,SOUP_STATUS_BAD_REQUEST);
        response_str = g_strdup("{\"msg\":\"Not Find filepath\"}");
        goto response;
    }

    filepath = g_hash_table_lookup(query,"filepath");
    if(!filepath){
        g_print("[DEBUG] query Not Find filepath");
        soup_message_set_status(msg,SOUP_STATUS_BAD_REQUEST);
        response_str = g_strdup("{\"msg\":\"Not Find filepath\"}");
        goto response;
    }

    g_print("[DEUBG] filepath = %s\n",filepath);


    //删除文件
    // 2. 检查目标类型（避免误删目录）
    struct stat file_stat;
    if (stat(filepath, &file_stat) == -1) {
        if (errno == ENOENT) { // 文件不存在
            soup_message_set_status(msg,SOUP_STATUS_NOT_FOUND);
            response_str = g_strdup("{\"msg\":\"文件不存在：\"}");
            goto response;
        } else { // 访问路径失败（比如权限不足）
            soup_message_set_status(msg,SOUP_STATUS_NOT_FOUND);
            response_str = g_strdup("{\"msg\":\"访问路径失败：\"}");
            goto response;
        }
    }

    // 3. 拒绝删除目录（unlink删目录会失败，提前校验更友好）
    if (S_ISDIR(file_stat.st_mode)) {
            soup_message_set_status(msg,SOUP_STATUS_NOT_FOUND);
            response_str = g_strdup("{\"msg\":\"目标是目录，unlink仅支持删除文件\"}");
            goto response;
    }

    // 4. 执行文件删除（核心：调用unlink()）
    if (unlink(filepath) == -1) {
        // 区分不同失败原因
        if (errno == EISDIR) { // 兜底：仍检测到是目录（避免stat和unlink之间的竞态）
            soup_message_set_status(msg,SOUP_STATUS_NOT_FOUND);
            response_str = g_strdup("{\"msg\":\"目标是目录，unlink仅支持删除文件\"}");
            goto response;
        } else if (errno == EACCES || errno == EPERM) { // 权限不足/文件锁定
            soup_message_set_status(msg,SOUP_STATUS_NOT_FOUND);
            response_str = g_strdup("{\"msg\":\"访问路径失败：\"}");
            goto response;
        } else { // 其他未知错误
            soup_message_set_status(msg,SOUP_STATUS_NOT_FOUND);
            response_str = g_strdup("{\"msg\":\"未知错误\"}");
            goto response;
        }
    }

    // 5. 删除成功
    soup_message_set_status(msg,SOUP_STATUS_OK);
    response_str = g_strdup("{\"msg\":\"删除文件成功\"}");

response:
    // 确保响应JSON非空
    if (!response_str) {
        response_str = g_strdup("{\"msg\":\"未知错误\"}");
    }
    
    // 发送响应
    g_print("[DEBUG] Response sent: %s\n", response_str);
    soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, response_str, strlen(response_str));
    soup_message_body_complete(msg->response_body);
    
    // 释放资源
    g_free(response_str);
    
    g_print("[DEBUG] === delete_file finished ===\n");

}

int main(int argc, char *argv[])
{
    gst_init(&argc, &argv);
    GError *err = NULL;
    gchar *config_file = NULL;
    gint stream_id = 0;

    g_print(" My LOG by Bob!\n");

    /* Parse command line arguments */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--rtsp-port") == 0 && i + 1 < argc) rtsp_port = atoi(argv[++i]);
        else if (strcmp(argv[i], "--vod-rtsp-port") == 0 && i + 1 < argc) vod_rtsp_port = atoi(argv[++i]);
        else if (strcmp(argv[i], "--http-port") == 0 && i + 1 < argc) http_port = atoi(argv[++i]);
        else if (strcmp(argv[i], "--stream-id") == 0 && i + 1 < argc) stream_id = atoi(argv[++i]);
        else if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            config_file = g_strdup(argv[++i]);
        }
    }

        //set loglevel
    if (!gst_debug_is_active()) {
        gst_debug_set_active(TRUE);
        gst_debug_set_default_threshold(GST_LEVEL_ERROR);
    }

    /* Use default config file if not specified via command line */
    if (!config_file) 
    {
        config_file = g_strdup(CAMERA_CONFIG_FILE);
    }

    /* Load camera configuration from file */
    g_print("[INFO] Loading configuration from: %s\n", config_file);
    g_pstConfig = camera_config_load(config_file);
    // g_print(" [DEBUG] config->max_config->recording->encoder = %s\n",);

    if (g_pstConfig) 
    {
        g_print("[INFO] Applying camera configuration...\n");

        rtsp_port = g_pstConfig->network->rtsp_port;
        vod_rtsp_port = g_pstConfig->network->vod_rtsp_port;
        http_port = g_pstConfig->network->http_port;

        /* Apply audio settings */
        if (g_pstConfig->audio) {
            if (!audio_format && g_pstConfig->audio->encoder) {
                audio_format = g_strdup(g_pstConfig->audio->encoder);
            }
            audio_enabled = g_pstConfig->audio->enabled;
        }
        
        /* Update directory paths from config */
        if (g_pstConfig->storage && g_pstConfig->storage->directories) {
            if (g_pstConfig->storage->directories->photo_dir) {
                g_free(snapshot_dir);
                snapshot_dir = g_strdup(g_pstConfig->storage->directories->photo_dir);
                /* Ensure trailing slash */
                if (snapshot_dir[strlen(snapshot_dir) - 1] != '/') {
                    gchar *tmp = g_strdup_printf("%s/", snapshot_dir);
                    g_free(snapshot_dir);
                    snapshot_dir = tmp;
                }
                g_print("[INFO] Photo directory: %s\n", snapshot_dir);
            }
            if (g_pstConfig->storage->directories->video_dir) {
                g_free(record_dir);
                record_dir = g_strdup(g_pstConfig->storage->directories->video_dir);
                /* Ensure trailing slash */
                if (record_dir[strlen(record_dir) - 1] != '/') {
                    gchar *tmp = g_strdup_printf("%s/", record_dir);
                    g_free(record_dir);
                    record_dir = tmp;
                }
                g_print("[INFO] Video directory: %s\n", record_dir);
            }
        }
        
        /* Initialize date folder format (can be configured later) */
        if (!date_folder_format) {
            date_folder_format = g_strdup(DEFAULT_DATE_FORMAT);
        }
        
        g_print("[INFO] Configuration applied successfully\n");
    }
    
    /* Ensure directory paths are initialized (use defaults if config not loaded) */
    if (!snapshot_dir) snapshot_dir = g_strdup(DEFAULT_SNAPSHOT_DIR);
    if (!record_dir) record_dir = g_strdup(DEFAULT_RECORD_DIR);
    if (!date_folder_format) {
        date_folder_format = g_strdup(DEFAULT_DATE_FORMAT);
    }

    /* printf the config file */
    if (g_pstConfig) {
        g_print("[DEBUG] Config file contents:\n");
        camera_config_print(g_pstConfig);
    }

    main_loop = g_main_loop_new(NULL, FALSE);

    // Initialize directories (use configured paths or defaults)
    if (!snapshot_dir) snapshot_dir = g_strdup(DEFAULT_SNAPSHOT_DIR);
    if (!record_dir) record_dir = g_strdup(DEFAULT_RECORD_DIR);
    init_directories();

    // Initialize record streams hash table
    record_streams = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, free_record_stream);
    
    // Initialize RTMP streams hash table
    rtmp_streams = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, free_rtmp_stream);

    if (!audio_format) {
        if (g_pstConfig && g_pstConfig->audio && g_pstConfig->audio->encoder) {
            audio_format = g_strdup(g_pstConfig->audio->encoder);
        } else {
            audio_format = g_strdup("opus");
        }
    }

    video_stream_id = g_pstConfig->current_config->preview_streaming->stream;
    video_format = g_strdup(g_pstConfig->current_config->preview_streaming->encoder);
    video_width = g_pstConfig->current_config->preview_streaming->width;
    video_height = g_pstConfig->current_config->preview_streaming->height;
    video_bitrate = g_pstConfig->current_config->preview_streaming->bitrate;
    g_print("video_format=%s, video_width=%u, video_height=%u, video_bitrate=%u, audio_format=%s\n",
            video_format ? video_format : "not set", video_width, video_height, video_bitrate, audio_format ? audio_format : "not set");

    memset(&g_astVideo_stream_configs, 0, sizeof(g_astVideo_stream_configs));
 
    if (create_video_source_pipeline_with_stream_info(video_stream_id, 1, video_format, video_width, video_height, video_bitrate)!= 0) 
    {
        g_printerr("Failed to create video source pipeline\n");
        return 1;
    }

    // Audio pipeline will be created only if audio_enabled is TRUE
    if (audio_enabled && create_audio_source_pipeline() != 0) {
        g_printerr("Failed to create audio source pipeline, continuing without audio\n");
        audio_enabled = FALSE;
    }

    g_printerr("Go to start rtsp serever!!!\n");
    create_rtsp_server(8554, "/live", video_format, audio_enabled, audio_format);

    #if 0
    if(strcmp(video_format,"h264") == 0)
    {
        create_rtsp_server_v2("/live", "8554", "( amba_venccap2 stream-id=1 ! queue ! h264parse ! rtph264pay name=pay0 pt=96 )");
    }else if(strcmp(video_format,"h265") == 0){
        create_rtsp_server_v2("/live", "8554", "( amba_venccap2 stream-id=1 ! queue ! h265parse ! rtph265pay name=pay0 pt=96 )");
    }else{
        g_print("[WARNING] Unsupported video format '%s' for RTSP server, defaulting to /live\n", video_format);
    }

    if (start_rtsp_server() != 0) {
        g_printerr("Failed to start RTSP server\n");
        return 1;
    }
    #endif
    
    g_printerr("Go to create soup server !!!\n");

    SoupServer *server = soup_server_new(SOUP_SERVER_SERVER_HEADER, "camera_service", NULL);
    if (!server) {
        g_printerr("[ERROR] Failed to create SoupServer\n");
        return 1;
    }
    
    g_print("[DEBUG] Starting HTTP server on port %u\n", http_port);
    soup_server_listen_all(server, http_port, 0, &err);
    if (err) {
        g_printerr("[ERROR] Failed to start HTTP server on port %u: %s\n", http_port, err->message);
        g_error_free(err);
        g_object_unref(server);
        return 1;
    }
    g_print("[DEBUG] HTTP server started successfully on port %u\n", http_port);

    // Register HTTP handlers
    soup_server_add_handler(server, "/snapshot", snapshot_request, NULL, NULL);
    soup_server_add_handler(server, "/snapshot/list", snapshot_request, NULL, NULL);
    soup_server_add_handler(server, "/snapshot/download", snapshot_request, NULL, NULL);
    soup_server_add_handler(server, "/videos/list", videos_request, NULL, NULL);
    soup_server_add_handler(server, "/videos/download", videos_request, NULL, NULL);
    soup_server_add_handler(server, "/start_record", start_record_request, NULL, NULL);
    soup_server_add_handler(server, "/stop_record", stop_record_request, NULL, NULL);
    soup_server_add_handler(server, "/list_recordings", list_recordings_request, NULL, NULL);
    soup_server_add_handler(server, "/params", params_request, NULL, NULL);
    soup_server_add_handler(server, "/audio", audio_request, NULL, NULL);
    soup_server_add_handler(server, "/vod/add", vod_add_request, NULL, NULL);
    soup_server_add_handler(server, "/vod/remove", vod_remove_request, NULL, NULL);
    soup_server_add_handler(server, "/vod/download", vod_download_request, NULL, NULL);
    soup_server_add_handler(server, "/vod/list", vod_list_request, NULL, NULL);
    soup_server_add_handler(server, "/rtmp/start", rtmp_start_request, NULL, NULL);
    soup_server_add_handler(server, "/rtmp/stop", rtmp_stop_request, NULL, NULL);
    soup_server_add_handler(server, "/rtmp/list", rtmp_list_request, NULL, NULL);
    soup_server_add_handler(server, "/isp/get", isp_get_request, NULL, NULL);
    soup_server_add_handler(server, "/isp/set", isp_set_request, NULL, NULL);
    soup_server_add_handler(server, "/system/wifi/get", system_get_wifi_request, NULL, NULL);
    soup_server_add_handler(server, "/system/wifi/set", system_set_wifi_request, NULL, NULL);
    soup_server_add_handler(server, "/system/sd/capacity", system_get_sd_capacity_request, NULL, NULL);
    soup_server_add_handler(server, "/system/factory_reset", system_factory_reset_request, NULL, NULL);
    soup_server_add_handler(server, "/system/firmware/info", system_get_firmware_info_request, NULL, NULL);
    soup_server_add_handler(server, "/system/firmware/upgrade", system_firmware_upgrade_request, NULL, NULL);
    soup_server_add_handler(server, "/system/process/status", system_get_process_status_request, NULL, NULL);
    soup_server_add_handler(server, "/dir/list", get_dirs_files_request, NULL, NULL);
    soup_server_add_handler(server, "/file/upload", upload_file, NULL, NULL);
    soup_server_add_handler(server, "/file/execute", execute_file, NULL, NULL);
    soup_server_add_handler(server, "/file/delete", delete_file, NULL, NULL);

    g_print("Camera Service started\n");
    g_print("HTTP API: http://localhost:%u\n", http_port);
    g_print("Live RTSP: rtsp://localhost:%u/live\n", rtsp_port);
    g_print("VOD RTSP: rtsp://localhost:%u (will be created on first VOD add)\n", vod_rtsp_port);
    g_print("\nAPI Endpoints:\n");
    g_print("  GET  /snapshot                    - Capture snapshot\n");
    g_print("  GET  /snapshot/list               - List all snapshots\n");
    g_print("  GET  /snapshot/download/<file>    - Download snapshot\n");
    g_print("  GET  /videos/list                 - List all recorded videos\n");
    g_print("  GET  /videos/download/<file>      - Download recorded video\n");
    g_print("  POST /start_record?id=<id>&stream_id=<sid>&format=<fmt> - Start recording\n");
    g_print("  POST /stop_record?id=<id>         - Stop recording\n");
    g_print("  GET  /list_recordings             - List active recordings\n");
    g_print("  GET  /params                      - Get camera parameters\n");
    g_print("  POST /params?set=<key>:<value>    - Set camera parameter\n");
    g_print("  GET  /audio                        - Get audio status\n");
    g_print("  POST /audio?action=enable          - Enable audio in RTSP stream\n");
    g_print("  POST /audio?action=disable         - Disable audio in RTSP stream\n");
    g_print("  POST /vod/add?file=<path>&mount=<mount> - Add file to VOD\n");
    g_print("  POST /vod/remove?mount=<mount>[&delete=true] - Remove VOD stream (optionally delete file)\n");
    g_print("  GET  /vod/download?mount=<mount>  - Download VOD video file\n");
    g_print("  GET  /vod/list                     - List VOD streams\n");
    g_print("  POST /rtmp/start?url=<rtmp_url>&stream_id=<sid>[&audio=true][&video_format=<fmt>][&audio_format=<fmt>] - Start RTMP push\n");
    g_print("  POST /rtmp/stop?id=<id>            - Stop RTMP push\n");
    g_print("  GET  /rtmp/list                     - List active RTMP streams\n");
    g_print("  GET  /isp/get[?channel=<id>]        - Get ISP parameters (sharpening, contrast, hue, saturation, brightness, AE, AWB)\n");
    g_print("  POST /isp/set?<param>=<value>[&channel=<id>] - Set ISP parameter (sharpening, contrast, hue, saturation, brightness, ae_enabled, ae_target_ratio, awb_enabled, awb_mode)\n");
    g_print("  GET  /dir/list                     - List dirs and fils\n");
    g_print("  POST /file/upload                  - upload file\n");
    g_print("  POST /file/execute                 - execute file\n");
    g_print("  POST /file/delete                 - delete file\n");
    g_main_loop_run(main_loop);

    g_printerr("After g_main_loop_run!!\n");

    // Cleanup
    if (vod_rtsp_ctx) {
        quit_gst_pipeline_vod_rtsp(vod_rtsp_ctx);
        destroy_gst_pipeline_vod_rtsp(vod_rtsp_ctx);
    }
    if (record_streams) {
        g_hash_table_destroy(record_streams);
    }
    if (rtmp_streams) {
        g_hash_table_destroy(rtmp_streams);
    }
    if (live_stream_factories) {
        g_hash_table_destroy(live_stream_factories);
    }
    if (video_source_pipeline) {
        gst_element_set_state(video_source_pipeline, GST_STATE_NULL);
        gst_object_unref(video_source_pipeline);
    }
    if (audio_source_pipeline) {
        gst_element_set_state(audio_source_pipeline, GST_STATE_NULL);
        gst_object_unref(audio_source_pipeline);
    }
    if (rtsp_server) {
        gst_object_unref(rtsp_server);
    }
    
    /* Free configuration and directory paths */
    if (g_pstConfig) {
        camera_config_free(g_pstConfig);
    }
    
    g_free(config_file);
    g_free(snapshot_dir);
    g_free(record_dir);
    /* Clean up video source element reference */
    if (video_source_element) {
        gst_object_unref(video_source_element);
        video_source_element = NULL;
    }
    
    g_free(video_format);
    g_free(audio_format);
    g_free(video_profile);
    g_free(video_level);
    g_free(date_folder_format);
    g_main_loop_unref(main_loop);

    return 0;
}
