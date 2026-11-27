/*
 * multi_src_inference.c
 *
 * Multiple input sources (camera, RTSP/URI, local file) each with independent
 * pipeline and NN model; each pipeline runs in its own thread.
 *
 * Copyright (C) 2025 Ambarella International LP
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <gst/gst.h>
#include <gst/video/video.h>
#include <glib.h>

#include "amba_gst_helper_if.h"

typedef struct _multi_src_ctx multi_src_ctx_t;

typedef struct _branch_ctx {
    int source_id;
    multi_src_ctx_t *parent;
    GstElement *pipeline;
    GstElement *app_sink;
    GstBus *bus;
    GMainLoop *main_loop;
    GThread *thread;
    volatile int running;
} branch_ctx_t;

struct _multi_src_ctx {
    int num_sources;
    branch_ctx_t branches[AMBA_GST_MULTI_SRC_MAX];
    f_multi_src_app_sink_callback_t f_callback;
    void *p_callback_ctx;
    int param_argc;
    char **param_argv;
};

static void apply_settings_string(GstElement *element, const char *settings)
{
    if (!settings || !element) return;
    gchar **pairs = g_strsplit(settings, " ", -1);
    for (int i = 0; pairs[i]; i++) {
        if (strlen(pairs[i]) == 0) continue;
        gchar **kv = g_strsplit(pairs[i], "=", 2);
        if (kv[0] && kv[1]) {
            GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(element), kv[0]);
            if (pspec)
                gst_util_set_object_arg(G_OBJECT(element), kv[0], kv[1]);
        }
        g_strfreev(kv);
    }
    g_strfreev(pairs);
}

static GstFlowReturn branch_output_sample_cb(GstElement *sink, branch_ctx_t *branch)
{
    GstSample *sample = NULL;
    GstBuffer *buffer;
    GstMapInfo map;

    g_signal_emit_by_name(sink, "pull-sample", &sample);
    if (!sample) return GST_FLOW_ERROR;

    buffer = gst_sample_get_buffer(sample);
    if (!buffer) {
        gst_sample_unref(sample);
        return GST_FLOW_ERROR;
    }
    if (!gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        gst_sample_unref(sample);
        return GST_FLOW_ERROR;
    }

    if (branch->parent && branch->parent->f_callback) {
        if (map.data && map.size >= sizeof(nn_result_t)) {
            nn_result_t *result = (nn_result_t *)map.data;
            branch->parent->f_callback(branch->parent->p_callback_ctx,
                branch->source_id, result->detections, (unsigned int)result->valid_det_count,
                NULL, 0, 0);
        } else {
            branch->parent->f_callback(branch->parent->p_callback_ctx,
                branch->source_id, NULL, 0, NULL, 0, 0);
        }
    }

    gst_buffer_unmap(buffer, &map);
    gst_sample_unref(sample);
    return GST_FLOW_OK;
}

static void branch_error_cb(GstBus *bus, GstMessage *msg, branch_ctx_t *branch)
{
    (void)bus;
    GError *err = NULL;
    gchar *dbg = NULL;
    gst_message_parse_error(msg, &err, &dbg);
    g_printerr("multi_src source_id=%d error: %s\n", branch->source_id, err ? err->message : "");
    g_clear_error(&err);
    g_free(dbg);
    if (branch->main_loop)
        g_main_loop_quit(branch->main_loop);
}

static void branch_eos_cb(GstBus *bus, GstMessage *msg, branch_ctx_t *branch)
{
    (void)bus;
    (void)msg;
    if (branch->main_loop)
        g_main_loop_quit(branch->main_loop);
}

static void on_source_setup_uri(GstElement *uridecodebin, GstElement *source, gpointer data)
{
    (void)uridecodebin;
    const char *settings = (const char *)data;
    if (settings)
        apply_settings_string(source, settings);
}

static void on_pad_added_file(GstElement *element, GstPad *pad, gpointer data)
{
    (void)element;
    GstElement *sink_el = (GstElement *)data;  /* demux_queue: link demuxer pad to queue sink */
    GstPad *sinkpad = gst_element_get_static_pad(sink_el, "sink");
    if (sinkpad) {
        gst_pad_link(pad, sinkpad);
        gst_object_unref(sinkpad);
    }
}

static int build_uri_branch(branch_ctx_t *branch, const multi_src_single_config_t *cfg)
{
    GError *error = NULL;
    GString *s = g_string_new(NULL);
    int sw = cfg->scaled_width > 0 ? cfg->scaled_width : 416;
    int sh = cfg->scaled_height > 0 ? cfg->scaled_height : 416;
    const char *vc = (cfg->video_convert_element_name && cfg->video_convert_element_name[0])
        ? cfg->video_convert_element_name : "videoconvert";
    const char *dec_mode = cfg->tensor_decoder_mode_value ? cfg->tensor_decoder_mode_value : "bounding_boxes_ori";

    g_string_append_printf(s, "uridecodebin name=uridec uri=\"%s\" ", cfg->uri ? cfg->uri : "file:///dev/null");
    if (cfg->uridecodebin_settings)
        g_string_append_printf(s, "%s ", cfg->uridecodebin_settings);
    g_string_append(s, "! ");
    g_string_append_printf(s, "%s ! video/x-raw,format=NV12 ! ", vc);
    g_string_append_printf(s, "videoscale ! video/x-raw,width=%d,height=%d ! ", sw, sh);
    g_string_append(s, "tensor_converter ! tensor_filter framework=amba_cvflow ");
    if (cfg->nn_model_path)
        g_string_append_printf(s, "model=\"%s\" ", cfg->nn_model_path);
    if (cfg->tensor_filter_custom_value)
        g_string_append_printf(s, "custom=\"%s\" ", cfg->tensor_filter_custom_value);
    g_string_append(s, "! tensor_decoder ");
    g_string_append_printf(s, "mode=%s ", dec_mode);
    if (cfg->tensor_decoder_option1_value)
        g_string_append_printf(s, "option1=%s ", cfg->tensor_decoder_option1_value);
    if (cfg->nn_model_label_path)
        g_string_append_printf(s, "option2=\"%s\" ", cfg->nn_model_label_path);
    if (cfg->tensor_decoder_option4_value)
        g_string_append_printf(s, "option4=%s ", cfg->tensor_decoder_option4_value);
    if (cfg->tensor_decoder_option5_value)
        g_string_append_printf(s, "option5=%s ", cfg->tensor_decoder_option5_value);
    g_string_append(s, "! queue max-size-buffers=2 leaky=downstream ! appsink name=appsink emit-signals=true sync=false max-buffers=1 drop=true");

    branch->pipeline = gst_parse_launch(s->str, &error);
    g_string_free(s, TRUE);
    if (error) {
        g_printerr("multi_src URI branch parse failed: %s\n", error->message);
        g_error_free(error);
        return -1;
    }
    if (!branch->pipeline) return -1;

    branch->app_sink = gst_bin_get_by_name(GST_BIN(branch->pipeline), "appsink");
    if (!branch->app_sink) {
        gst_object_unref(branch->pipeline);
        branch->pipeline = NULL;
        return -1;
    }
    g_signal_connect(branch->app_sink, "new-sample", G_CALLBACK(branch_output_sample_cb), branch);

    if (cfg->source_settings && cfg->source_settings[0]) {
        GstElement *uridec = gst_bin_get_by_name(GST_BIN(branch->pipeline), "uridec");
        if (uridec) {
            g_signal_connect(uridec, "source-setup", G_CALLBACK(on_source_setup_uri), (gpointer)cfg->source_settings);
            gst_object_unref(uridec);
        }
    }

    branch->bus = gst_element_get_bus(branch->pipeline);
    gst_bus_add_signal_watch(branch->bus);
    g_signal_connect(G_OBJECT(branch->bus), "message::error", G_CALLBACK(branch_error_cb), branch);
    g_signal_connect(G_OBJECT(branch->bus), "message::eos", G_CALLBACK(branch_eos_cb), branch);
    return 0;
}

static int build_file_branch(branch_ctx_t *branch, const multi_src_single_config_t *cfg)
{
    GstElement *filesrc = NULL, *demuxer = NULL, *demux_queue = NULL, *parser = NULL, *decoder = NULL;
    GstElement *tensor_conv = NULL, *tensor_filter = NULL, *tensor_dec = NULL, *app_queue = NULL;
    const char *demux = cfg->demuxer_element_name ? cfg->demuxer_element_name : "qtdemux";
    const char *codec_parser = cfg->codec_parser_element_name ? cfg->codec_parser_element_name : "h264parse";
    const char *dec = cfg->decoder_element_name ? cfg->decoder_element_name : "avdec_h264";
    int sw = cfg->scaled_width > 0 ? cfg->scaled_width : 416;
    int sh = cfg->scaled_height > 0 ? cfg->scaled_height : 416;
    const char *dec_mode = cfg->tensor_decoder_mode_value ? cfg->tensor_decoder_mode_value : "bounding_boxes_ori";
    gboolean use_scale = (sw > 0 && sh > 0);
    GstElement *videoconvert = NULL, *videoconvert_cap = NULL, *videoscale = NULL, *videoscale_cap = NULL;
    gboolean ret_bool;

    filesrc = gst_element_factory_make("filesrc", "file_src");
    demuxer = gst_element_factory_make(demux, "demuxer");
    demux_queue = gst_element_factory_make("queue", "demuxer_queue");
    parser = gst_element_factory_make(codec_parser, "codec_parser");
    decoder = gst_element_factory_make(dec, "decoder");
    tensor_conv = gst_element_factory_make("tensor_converter", "tensor_converter");
    tensor_filter = gst_element_factory_make("tensor_filter", "tensor_filter_cvflow");
    tensor_dec = gst_element_factory_make("tensor_decoder", "tensor_decoder");
    app_queue = gst_element_factory_make("queue", "app_queue");
    branch->app_sink = gst_element_factory_make("appsink", "app_sink");
    branch->pipeline = gst_pipeline_new("multi-src-file-inference");

    if (!filesrc || !demuxer || !demux_queue || !parser || !decoder || !tensor_conv || !tensor_filter || !tensor_dec || !app_queue || !branch->app_sink || !branch->pipeline) {
        if (branch->pipeline) gst_object_unref(branch->pipeline);
        if (branch->app_sink) gst_object_unref(branch->app_sink);
        return -1;
    }

    g_object_set(filesrc, "location", cfg->media_file_name ? cfg->media_file_name : "", NULL);
    g_object_set(tensor_filter, "framework", "amba_cvflow", "model", cfg->nn_model_path, "custom", cfg->tensor_filter_custom_value, NULL);
    g_object_set(tensor_dec, "mode", dec_mode, "option1", cfg->tensor_decoder_option1_value, "option2", cfg->nn_model_label_path, "option4", cfg->tensor_decoder_option4_value, "option5", cfg->tensor_decoder_option5_value, NULL);
    g_object_set(branch->app_sink, "emit-signals", TRUE, "sync", FALSE, NULL);
    g_signal_connect(branch->app_sink, "new-sample", G_CALLBACK(branch_output_sample_cb), branch);

    if (use_scale) {
        videoconvert = gst_element_factory_make("videoconvert", "videoconvert");
        videoconvert_cap = gst_element_factory_make("capsfilter", "videoconvert_cap");
        videoscale = gst_element_factory_make("videoscale", "videoscale");
        videoscale_cap = gst_element_factory_make("capsfilter", "videoscale_cap");
        if (videoconvert && videoconvert_cap && videoscale && videoscale_cap) {
            GstCaps *cap0 = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "RGBP", NULL);
            GstCaps *cap1 = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "RGBP", "width", G_TYPE_INT, sw, "height", G_TYPE_INT, sh, NULL);
            g_object_set(videoconvert_cap, "caps", cap0, NULL);
            g_object_set(videoscale_cap, "caps", cap1, NULL);
            gst_caps_unref(cap0);
            gst_caps_unref(cap1);
        } else
            use_scale = FALSE;
    }

    if (!use_scale) {
        gst_bin_add_many(GST_BIN(branch->pipeline), filesrc, demuxer, demux_queue, parser, decoder, tensor_conv, tensor_filter, tensor_dec, app_queue, branch->app_sink, NULL);
        gst_element_link(filesrc, demuxer);
        ret_bool = gst_element_link_many(demux_queue, parser, decoder, tensor_conv, tensor_filter, tensor_dec, app_queue, branch->app_sink, NULL);
        g_signal_connect(demuxer, "pad-added", G_CALLBACK(on_pad_added_file), demux_queue);
    } else {
        gst_bin_add_many(GST_BIN(branch->pipeline), filesrc, demuxer, demux_queue, parser, decoder, videoconvert, videoconvert_cap, videoscale, videoscale_cap, tensor_conv, tensor_filter, tensor_dec, app_queue, branch->app_sink, NULL);
        gst_element_link(filesrc, demuxer);
        ret_bool = gst_element_link_many(demux_queue, parser, decoder, videoconvert, videoconvert_cap, videoscale, videoscale_cap, tensor_conv, tensor_filter, tensor_dec, app_queue, branch->app_sink, NULL);
        g_signal_connect(demuxer, "pad-added", G_CALLBACK(on_pad_added_file), demux_queue);
    }
    if (!ret_bool) {
        gst_object_unref(branch->pipeline);
        branch->pipeline = NULL;
        branch->app_sink = NULL;
        return -1;
    }

    branch->bus = gst_element_get_bus(branch->pipeline);
    gst_bus_add_signal_watch(branch->bus);
    g_signal_connect(G_OBJECT(branch->bus), "message::error", G_CALLBACK(branch_error_cb), branch);
    g_signal_connect(G_OBJECT(branch->bus), "message::eos", G_CALLBACK(branch_eos_cb), branch);
    return 0;
}

static int build_cam_branch(branch_ctx_t *branch, const multi_src_single_config_t *cfg)
{
    const char *cam_el = cfg->cam_element_name ? cfg->cam_element_name : "amba_camsrc";
    int sw = cfg->scaled_width > 0 ? cfg->scaled_width : 416;
    int sh = cfg->scaled_height > 0 ? cfg->scaled_height : 416;
    const char *dec_mode = cfg->tensor_decoder_mode_value ? cfg->tensor_decoder_mode_value : "bounding_boxes_ori";
    gboolean use_scale = (sw > 0 && sh > 0);
    GstElement *cam_src = NULL, *videoconvert = NULL, *videoconvert_cap = NULL, *videoscale = NULL, *videoscale_cap = NULL;
    GstElement *tensor_conv = NULL, *tensor_filter = NULL, *tensor_dec = NULL, *app_queue = NULL;
    gboolean ret_bool;

    cam_src = gst_element_factory_make(cam_el, "cam_src");
    tensor_conv = gst_element_factory_make("tensor_converter", "tensor_converter");
    tensor_filter = gst_element_factory_make("tensor_filter", "tensor_filter_cvflow");
    tensor_dec = gst_element_factory_make("tensor_decoder", "tensor_decoder");
    app_queue = gst_element_factory_make("queue", "app_queue");
    branch->app_sink = gst_element_factory_make("appsink", "app_sink");
    branch->pipeline = gst_pipeline_new("multi-src-cam-inference");

    if (!cam_src || !tensor_conv || !tensor_filter || !tensor_dec || !app_queue || !branch->app_sink || !branch->pipeline) {
        if (branch->pipeline) gst_object_unref(branch->pipeline);
        if (branch->app_sink) gst_object_unref(branch->app_sink);
        return -1;
    }

    g_object_set(cam_src, "buf-id", cfg->cam_src_id, NULL);
    g_object_set(tensor_filter, "framework", "amba_cvflow", "model", cfg->nn_model_path, "custom", cfg->tensor_filter_custom_value, NULL);
    g_object_set(tensor_dec, "mode", dec_mode, "option1", cfg->tensor_decoder_option1_value, "option2", cfg->nn_model_label_path, "option4", cfg->tensor_decoder_option4_value, "option5", cfg->tensor_decoder_option5_value, NULL);
    g_object_set(branch->app_sink, "emit-signals", TRUE, "sync", FALSE, NULL);
    g_signal_connect(branch->app_sink, "new-sample", G_CALLBACK(branch_output_sample_cb), branch);

    if (use_scale) {
        videoconvert = gst_element_factory_make("videoconvert", "videoconvert");
        videoconvert_cap = gst_element_factory_make("capsfilter", "videoconvert_cap");
        videoscale = gst_element_factory_make("videoscale", "videoscale");
        videoscale_cap = gst_element_factory_make("capsfilter", "videoscale_cap");
        if (videoconvert && videoconvert_cap && videoscale && videoscale_cap) {
            GstCaps *cap1 = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "NV12", "width", G_TYPE_INT, sw, "height", G_TYPE_INT, sh, NULL);
            g_object_set(videoscale_cap, "caps", cap1, NULL);
            gst_caps_unref(cap1);
        } else
            use_scale = FALSE;
    }

    if (!use_scale) {
        gst_bin_add_many(GST_BIN(branch->pipeline), cam_src, tensor_conv, tensor_filter, tensor_dec, app_queue, branch->app_sink, NULL);
        ret_bool = gst_element_link_many(cam_src, tensor_conv, tensor_filter, tensor_dec, app_queue, branch->app_sink, NULL);
    } else {
        gst_bin_add_many(GST_BIN(branch->pipeline), cam_src, videoscale, videoscale_cap, videoconvert, videoconvert_cap, tensor_conv, tensor_filter, tensor_dec, app_queue, branch->app_sink, NULL);
        ret_bool = gst_element_link_many(cam_src, videoscale, videoscale_cap, videoconvert, videoconvert_cap, tensor_conv, tensor_filter, tensor_dec, app_queue, branch->app_sink, NULL);
    }
    if (!ret_bool) {
        gst_object_unref(branch->pipeline);
        branch->pipeline = NULL;
        branch->app_sink = NULL;
        return -1;
    }

    branch->bus = gst_element_get_bus(branch->pipeline);
    gst_bus_add_signal_watch(branch->bus);
    g_signal_connect(G_OBJECT(branch->bus), "message::error", G_CALLBACK(branch_error_cb), branch);
    g_signal_connect(G_OBJECT(branch->bus), "message::eos", G_CALLBACK(branch_eos_cb), branch);
    return 0;
}

static gpointer branch_thread_entry(gpointer data)
{
    branch_ctx_t *branch = (branch_ctx_t *)data;
    if (!branch || !branch->pipeline) return NULL;
    branch->main_loop = g_main_loop_new(NULL, FALSE);
    gst_element_set_state(branch->pipeline, GST_STATE_PLAYING);
    branch->running = 1;
    g_main_loop_run(branch->main_loop);
    branch->running = 0;
    return NULL;
}

void * create_gst_pipeline_multi_src_inference(pipeline_multi_src_inference_params_t * p_param)
{
    multi_src_ctx_t *ctx;
    int i, ret;

    if (!p_param || p_param->num_sources <= 0 || p_param->num_sources > AMBA_GST_MULTI_SRC_MAX)
        return NULL;

    ctx = (multi_src_ctx_t *)calloc(1, sizeof(multi_src_ctx_t));
    if (!ctx) return NULL;

    ctx->num_sources = p_param->num_sources;
    ctx->f_callback = p_param->f_multi_src_app_sink_callback;
    ctx->p_callback_ctx = p_param->p_app_sink_callback_ctx;
    ctx->param_argc = p_param->param_argc;
    ctx->param_argv = p_param->param_argv;

    if (!gst_is_initialized())
        gst_init(&p_param->param_argc, &p_param->param_argv);

    for (i = 0; i < p_param->num_sources; i++) {
        branch_ctx_t *b = &ctx->branches[i];
        const multi_src_single_config_t *c = &p_param->configs[i];
        b->source_id = i;
        b->parent = ctx;
        b->main_loop = NULL;
        b->thread = NULL;
        b->running = 0;

        switch (c->src_type) {
        case AMBA_GST_SRC_URI:
            ret = build_uri_branch(b, c);
            break;
        case AMBA_GST_SRC_FILE:
            ret = build_file_branch(b, c);
            break;
        case AMBA_GST_SRC_CAMERA:
            ret = build_cam_branch(b, c);
            break;
        default:
            ret = -1;
            break;
        }
        if (ret != 0) {
            destroy_gst_pipeline_multi_src_inference(ctx);
            return NULL;
        }
    }
    return ctx;
}

int run_gst_pipeline_multi_src_inference(void * p_ctx)
{
    multi_src_ctx_t *ctx = (multi_src_ctx_t *)p_ctx;
    int i;

    if (!ctx) return -1;

    for (i = 0; i < ctx->num_sources; i++) {
        branch_ctx_t *b = &ctx->branches[i];
        b->thread = g_thread_new("multi_src_branch", branch_thread_entry, b);
        if (!b->thread) {
            quit_gst_pipeline_multi_src_inference(ctx);
            return -1;
        }
    }

    for (i = 0; i < ctx->num_sources; i++) {
        g_thread_join(ctx->branches[i].thread);
        ctx->branches[i].thread = NULL;
    }
    return 0;
}

int quit_gst_pipeline_multi_src_inference(void * p_ctx)
{
    multi_src_ctx_t *ctx = (multi_src_ctx_t *)p_ctx;
    int i;

    if (!ctx) return -1;
    for (i = 0; i < ctx->num_sources; i++) {
        if (ctx->branches[i].main_loop)
            g_main_loop_quit(ctx->branches[i].main_loop);
    }
    return 0;
}

void destroy_gst_pipeline_multi_src_inference(void * p_ctx)
{
    multi_src_ctx_t *ctx = (multi_src_ctx_t *)p_ctx;
    int i;

    if (!ctx) return;

    quit_gst_pipeline_multi_src_inference(ctx);
    for (i = 0; i < ctx->num_sources; i++) {
        branch_ctx_t *b = &ctx->branches[i];
        if (b->thread) {
            g_thread_join(b->thread);
            b->thread = NULL;
        }
        if (b->pipeline) {
            gst_element_set_state(b->pipeline, GST_STATE_NULL);
            gst_object_unref(b->pipeline);
            b->pipeline = NULL;
        }
        if (b->app_sink) {
            gst_object_unref(b->app_sink);
            b->app_sink = NULL;
        }
        if (b->bus) {
            gst_object_unref(b->bus);
            b->bus = NULL;
        }
        if (b->main_loop) {
            g_main_loop_unref(b->main_loop);
            b->main_loop = NULL;
        }
    }
    free(ctx);
}
