/*
 * GstAmbaDetectionOutput - custom GStreamer sink element for detection result output
 *
 * Consumes buffers in nn_result_t layout and outputs via JSON file, network, or log.
 *
 * Copyright (C) 2025 Ambarella International LP
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gst/gst.h>
#include <gst/base/gstbasesink.h>

#include "amba_gst_helper_if.h"

GST_DEBUG_CATEGORY_STATIC(amba_detection_output_debug);
#define GST_CAT_DEFAULT amba_detection_output_debug

#define AMBA_DETECTION_OUTPUT_MODE_JSON_FILE  (1)
#define AMBA_DETECTION_OUTPUT_MODE_NETWORK    (2)
#define AMBA_DETECTION_OUTPUT_MODE_LOG        (3)

typedef struct _GstAmbaDetectionOutput {
    GstBaseSink base_sink;
    int output_mode;           /* 1=json_file, 2=network, 3=log */
    char *json_file_path;
    char *network_host;
    int network_port;
    int use_tcp;
    char *log_file_path;
    int log_verbose;
    int source_id;
    unsigned long long frame_id;
} GstAmbaDetectionOutput;

typedef struct _GstAmbaDetectionOutputClass {
    GstBaseSinkClass parent_class;
} GstAmbaDetectionOutputClass;

#define GST_TYPE_AMBA_DETECTION_OUTPUT  (gst_amba_detection_output_get_type())
#define GST_AMBA_DETECTION_OUTPUT(obj)  (G_TYPE_CHECK_INSTANCE_CAST((obj), GST_TYPE_AMBA_DETECTION_OUTPUT, GstAmbaDetectionOutput))
#define GST_AMBA_DETECTION_OUTPUT_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), GST_TYPE_AMBA_DETECTION_OUTPUT, GstAmbaDetectionOutputClass))
#define GST_IS_AMBA_DETECTION_OUTPUT(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GST_TYPE_AMBA_DETECTION_OUTPUT))
#define GST_IS_AMBA_DETECTION_OUTPUT_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE((klass), GST_TYPE_AMBA_DETECTION_OUTPUT))

static GType gst_amba_detection_output_get_type(void);

static GstStaticPadTemplate sink_template = GST_STATIC_PAD_TEMPLATE("sink",
    GST_PAD_SINK,
    GST_PAD_ALWAYS,
    GST_STATIC_CAPS_ANY);

enum {
    PROP_0,
    PROP_OUTPUT_MODE,
    PROP_JSON_FILE_PATH,
    PROP_NETWORK_HOST,
    PROP_NETWORK_PORT,
    PROP_USE_TCP,
    PROP_LOG_FILE_PATH,
    PROP_LOG_VERBOSE,
    PROP_SOURCE_ID,
};

static void gst_amba_detection_output_set_property(GObject *object, guint prop_id,
    const GValue *value, GParamSpec *pspec);
static void gst_amba_detection_output_get_property(GObject *object, guint prop_id,
    GValue *value, GParamSpec *pspec);
static GstFlowReturn gst_amba_detection_output_render(GstBaseSink *sink, GstBuffer *buffer);

G_DEFINE_TYPE(GstAmbaDetectionOutput, gst_amba_detection_output, GST_TYPE_BASE_SINK);

static void gst_amba_detection_output_init(GstAmbaDetectionOutput *self)
{
    self->output_mode = 0;
    self->json_file_path = NULL;
    self->network_host = NULL;
    self->network_port = 9000;
    self->use_tcp = 1;
    self->log_file_path = NULL;
    self->log_verbose = 0;
    self->source_id = 0;
    self->frame_id = 0;
}

static void gst_amba_detection_output_finalize(GObject *object)
{
    GstAmbaDetectionOutput *self = GST_AMBA_DETECTION_OUTPUT(object);
    g_free(self->json_file_path);
    g_free(self->network_host);
    g_free(self->log_file_path);
    G_OBJECT_CLASS(gst_amba_detection_output_parent_class)->finalize(object);
}

static void gst_amba_detection_output_set_property(GObject *object, guint prop_id,
    const GValue *value, GParamSpec *pspec)
{
    GstAmbaDetectionOutput *self = GST_AMBA_DETECTION_OUTPUT(object);

    switch (prop_id) {
    case PROP_OUTPUT_MODE:
        self->output_mode = g_value_get_int(value);
        break;
    case PROP_JSON_FILE_PATH:
        g_free(self->json_file_path);
        self->json_file_path = g_value_dup_string(value);
        break;
    case PROP_NETWORK_HOST:
        g_free(self->network_host);
        self->network_host = g_value_dup_string(value);
        break;
    case PROP_NETWORK_PORT:
        self->network_port = g_value_get_int(value);
        break;
    case PROP_USE_TCP:
        self->use_tcp = g_value_get_boolean(value) ? 1 : 0;
        break;
    case PROP_LOG_FILE_PATH:
        g_free(self->log_file_path);
        self->log_file_path = g_value_dup_string(value);
        break;
    case PROP_LOG_VERBOSE:
        self->log_verbose = g_value_get_boolean(value) ? 1 : 0;
        break;
    case PROP_SOURCE_ID:
        self->source_id = g_value_get_int(value);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
        break;
    }
}

static void gst_amba_detection_output_get_property(GObject *object, guint prop_id,
    GValue *value, GParamSpec *pspec)
{
    GstAmbaDetectionOutput *self = GST_AMBA_DETECTION_OUTPUT(object);

    switch (prop_id) {
    case PROP_OUTPUT_MODE:
        g_value_set_int(value, self->output_mode);
        break;
    case PROP_JSON_FILE_PATH:
        g_value_set_string(value, self->json_file_path);
        break;
    case PROP_NETWORK_HOST:
        g_value_set_string(value, self->network_host);
        break;
    case PROP_NETWORK_PORT:
        g_value_set_int(value, self->network_port);
        break;
    case PROP_USE_TCP:
        g_value_set_boolean(value, self->use_tcp ? TRUE : FALSE);
        break;
    case PROP_LOG_FILE_PATH:
        g_value_set_string(value, self->log_file_path);
        break;
    case PROP_LOG_VERBOSE:
        g_value_set_boolean(value, self->log_verbose ? TRUE : FALSE);
        break;
    case PROP_SOURCE_ID:
        g_value_set_int(value, self->source_id);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
        break;
    }
}

static GstFlowReturn gst_amba_detection_output_render(GstBaseSink *sink, GstBuffer *buffer)
{
    GstAmbaDetectionOutput *self = GST_AMBA_DETECTION_OUTPUT(sink);
    GstMapInfo map;
    nn_result_t *result;
    unsigned long long fid = self->frame_id++;

    if (!gst_buffer_map(buffer, &map, GST_MAP_READ))
        return GST_FLOW_ERROR;

    if (map.size < sizeof(nn_result_t)) {
        gst_buffer_unmap(buffer, &map);
        return GST_FLOW_OK;
    }

    result = (nn_result_t *)map.data;

    switch (self->output_mode) {
    case AMBA_DETECTION_OUTPUT_MODE_JSON_FILE:
        if (self->json_file_path)
            amba_gst_detection_result_to_json_file(result, self->source_id, fid, self->json_file_path);
        break;
    case AMBA_DETECTION_OUTPUT_MODE_NETWORK:
        if (self->network_host && self->network_port > 0) {
            amba_gst_detection_network_config_t net = {
                .host = self->network_host,
                .port = self->network_port,
                .use_tcp = self->use_tcp,
            };
            amba_gst_detection_result_send_network(result, self->source_id, fid, &net);
        }
        break;
    case AMBA_DETECTION_OUTPUT_MODE_LOG: {
        amba_gst_detection_log_config_t log_cfg = {
            .file_path = self->log_file_path,
            .verbose = self->log_verbose,
        };
        amba_gst_detection_result_log(result, self->source_id, fid, &log_cfg);
        break;
    }
    default:
        break;
    }

    gst_buffer_unmap(buffer, &map);
    return GST_FLOW_OK;
}

static void gst_amba_detection_output_class_init(GstAmbaDetectionOutputClass *klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS(klass);
    GstElementClass *gstelement_class = GST_ELEMENT_CLASS(klass);
    GstBaseSinkClass *gstbasesink_class = GST_BASE_SINK_CLASS(klass);

    gobject_class->set_property = gst_amba_detection_output_set_property;
    gobject_class->get_property = gst_amba_detection_output_get_property;
    gobject_class->finalize = gst_amba_detection_output_finalize;

    g_object_class_install_property(gobject_class, PROP_OUTPUT_MODE,
        g_param_spec_int("output-mode", "Output mode",
            "1=json_file, 2=network, 3=log", 0, 3, 0,
            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    g_object_class_install_property(gobject_class, PROP_JSON_FILE_PATH,
        g_param_spec_string("json-file-path", "JSON file path",
            "Append JSON lines to this file (output-mode=1)", NULL,
            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    g_object_class_install_property(gobject_class, PROP_NETWORK_HOST,
        g_param_spec_string("network-host", "Network host",
            "Host to send JSON to (output-mode=2)", NULL,
            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    g_object_class_install_property(gobject_class, PROP_NETWORK_PORT,
        g_param_spec_int("network-port", "Network port",
            "Port for network output", 1, 65535, 9000,
            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    g_object_class_install_property(gobject_class, PROP_USE_TCP,
        g_param_spec_boolean("use-tcp", "Use TCP",
            "Use TCP (true) or UDP for network output", TRUE,
            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    g_object_class_install_property(gobject_class, PROP_LOG_FILE_PATH,
        g_param_spec_string("log-file-path", "Log file path",
            "Log file path (NULL=stderr) for output-mode=3", NULL,
            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    g_object_class_install_property(gobject_class, PROP_LOG_VERBOSE,
        g_param_spec_boolean("log-verbose", "Log verbose",
            "Include bbox details in log", FALSE,
            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    g_object_class_install_property(gobject_class, PROP_SOURCE_ID,
        g_param_spec_int("source-id", "Source ID",
            "Source ID tag in output", -1, 32767, 0,
            G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    gst_element_class_set_static_metadata(gstelement_class,
        "Amba detection result output",
        "Sink/Video",
        "Output NN detection results as JSON file, network, or log",
        "Ambarella");

    gst_element_class_add_pad_template(gstelement_class,
        gst_static_pad_template_get(&sink_template));

    gstbasesink_class->render = gst_amba_detection_output_render;
}

void amba_gst_register_detection_output_element(void)
{
    GST_DEBUG_CATEGORY_INIT(amba_detection_output_debug, "ambadetectionoutput", 0, "Amba detection output");

    if (!gst_element_register(NULL, "ambadetectionoutput", GST_RANK_NONE, GST_TYPE_AMBA_DETECTION_OUTPUT))
        GST_WARNING("Failed to register ambadetectionoutput element");
}
