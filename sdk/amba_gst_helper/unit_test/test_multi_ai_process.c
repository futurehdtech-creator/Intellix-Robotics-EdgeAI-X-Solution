/*
 * test_multi_ai_process.c
 *
 * Comprehensive test for multi-input inference and detection result output:
 * multiple sources (URI, file, camera), per-source NN model, and output via
 * callback, JSON file, log file, and/or network.
 *
 * Copyright (C) 2025 Ambarella International LP
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 */

#include <signal.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <gst/gst.h>
#include <glib.h>

#include "amba_gst_helper_if.h"

#define MAX_CLASS_ID 256
#define MAX_SOURCES   AMBA_GST_MULTI_SRC_MAX

static char *uri1 = NULL;
static char *uri2 = NULL;
static char *file1 = NULL;
static char *model = NULL;
static char *model2 = NULL;
static char *label = NULL;
static char *label2 = NULL;
static char *scaled_size = NULL;
static gint scaled_w = 416;
static gint scaled_h = 416;
static char *tensor_filter_custom = NULL;
static char *postp_type = NULL;
static char *json_file = NULL;
static char *log_file = NULL;
static char *network_addr = NULL;  /* HOST:PORT */

static void *multi_ctx = NULL;
static volatile gboolean g_running = TRUE;

static guint frame_count[MAX_SOURCES];
static guint det_count[MAX_SOURCES];
static guint class_count[MAX_SOURCES][MAX_CLASS_ID];

static amba_gst_detection_network_config_t s_net_config;
static amba_gst_detection_log_config_t s_log_config;
static char s_network_host[256];

static GOptionEntry entries[] = {
    {"uri1", 'u', 0, G_OPTION_ARG_STRING, &uri1,
        "First source URI (rtsp:// or file://)", "URI"},
    {"uri2", 0, 0, G_OPTION_ARG_STRING, &uri2,
        "Second source URI (optional)", "URI"},
    {"file1", 'f', 0, G_OPTION_ARG_STRING, &file1,
        "First source as local file path (optional; use with demux)", "PATH"},
    {"model", 'm', 0, G_OPTION_ARG_STRING, &model,
        "NN model path (used for all sources if model2 not set)", "PATH"},
    {"model2", 0, 0, G_OPTION_ARG_STRING, &model2,
        "Second source model path (optional)", "PATH"},
    {"label", 'l', 0, G_OPTION_ARG_STRING, &label,
        "Label file path", "PATH"},
    {"label2", 0, 0, G_OPTION_ARG_STRING, &label2,
        "Second source label path (optional)", "PATH"},
    {"scaled-size", 's', 0, G_OPTION_ARG_STRING, &scaled_size,
        "Scaled size W:H (default 416:416)", "W:H"},
    {"tensor-filter-custom", 'T', 0, G_OPTION_ARG_STRING, &tensor_filter_custom,
        "tensor_filter custom (e.g. in_name:images,out_name:output)", "VALUE"},
    {"postp-type", 'P', 0, G_OPTION_ARG_STRING, &postp_type,
        "Post-processing type (e.g. amba_yolov5)", "TYPE"},
    {"json-file", 0, 0, G_OPTION_ARG_STRING, &json_file,
        "Append JSON lines to file (NDJSON)", "PATH"},
    {"log-file", 0, 0, G_OPTION_ARG_STRING, &log_file,
        "Write human-readable log to file", "PATH"},
    {"network", 'n', 0, G_OPTION_ARG_STRING, &network_addr,
        "Send JSON to HOST:PORT (TCP)", "HOST:PORT"},
    {NULL}
};

static void fill_nn_result(nn_result_t *out, det_bbox_t *p_det, unsigned int num_det)
{
    unsigned int i;
    memset(out, 0, sizeof(nn_result_t));
    out->valid_det_count = num_det;
    if (num_det > DMAX_OUT_BBOX_NUM)
        num_det = DMAX_OUT_BBOX_NUM;
    for (i = 0; i < num_det && p_det; i++)
        out->detections[i] = p_det[i];
}

static int multi_src_callback(void *p_ctx,
    int source_id,
    det_bbox_t *p_det_box,
    unsigned int num_det_box,
    unsigned char *p_seg,
    unsigned int seg_width,
    unsigned int seg_height)
{
    nn_result_t result;
    unsigned long long frame_id;
    (void)p_ctx;
    (void)p_seg;
    (void)seg_width;
    (void)seg_height;

    if (!g_running)
        return 0;
    if (source_id < 0 || source_id >= MAX_SOURCES)
        return 0;

    frame_count[source_id]++;
    det_count[source_id] += num_det_box;
    frame_id = (unsigned long long)frame_count[source_id];

    if (p_det_box) {
        unsigned int i;
        for (i = 0; i < num_det_box; i++) {
            int cid = p_det_box[i].class_id;
            if (cid >= 0 && cid < MAX_CLASS_ID)
                class_count[source_id][cid]++;
        }
    }

    fill_nn_result(&result, p_det_box, num_det_box);

    if (json_file)
        amba_gst_detection_result_to_json_file(&result, source_id, frame_id, json_file);
    if (log_file) {
        s_log_config.file_path = log_file;
        s_log_config.verbose = 1;
        amba_gst_detection_result_log(&result, source_id, frame_id, &s_log_config);
    }
    if (network_addr && s_net_config.host && s_net_config.port > 0)
        amba_gst_detection_result_send_network(&result, source_id, frame_id, &s_net_config);

    return 0;
}

static void signal_handler(int signum)
{
    g_print("\nSignal %d, quitting...\n", signum);
    g_running = FALSE;
    if (multi_ctx)
        quit_gst_pipeline_multi_src_inference(multi_ctx);
}

static void print_examples(void)
{
    g_print("\nExamples:\n");
    g_print("  # Two URIs (e.g. RTSP + file), one model, log to file:\n");
    g_print("  %s -u rtsp://192.168.1.100:554/stream -n file:///path/to/video.mp4 \\\n", "test-multi-ai-process");
    g_print("      -m /path/to/model.bin -T \"in_name:images,out_name:output\" -P amba_yolov5 \\\n");
    g_print("      --log-file /tmp/det.log\n\n");
    g_print("  # URI + local file (demux), JSON output:\n");
    g_print("  %s -u file:///path/to/video.mp4 -f /path/to/other.mp4 \\\n", "test-multi-ai-process");
    g_print("      -m /path/to/model.bin -m2 /path/to/model2.bin \\\n");
    g_print("      -T \"in_name:images,out_name:output\" -P amba_yolov5 --json-file /tmp/det.json\n\n");
    g_print("  # Send detection JSON to TCP server:\n");
    g_print("  %s -u rtsp://host/stream -m /path/to/model.bin \\\n", "test-multi-ai-process");
    g_print("      -T \"in_name:images,out_name:output\" -P amba_yolov5 --network 127.0.0.1:9000\n\n");
}

int main(int argc, char *argv[])
{
    pipeline_multi_src_inference_params_t params = {0};
    GOptionContext *optctx;
    GError *error = NULL;
    int ret = 0;
    int i, j;

    memset(frame_count, 0, sizeof(frame_count));
    memset(det_count, 0, sizeof(det_count));
    memset(class_count, 0, sizeof(class_count));
    memset(&s_net_config, 0, sizeof(s_net_config));
    s_net_config.use_tcp = 1;
    memset(&s_log_config, 0, sizeof(s_log_config));

    optctx = g_option_context_new("- Multi-input inference and detection output test\n\n"
        "Runs multiple sources (URI, file) each with its own pipeline and optional NN model;\n"
        "outputs results via callback and optionally JSON file, log file, or network.\n");
    g_option_context_add_main_entries(optctx, entries, NULL);
    g_option_context_add_group(optctx, gst_init_get_option_group());
    if (!g_option_context_parse(optctx, &argc, &argv, &error)) {
        g_printerr("Parse error: %s\n", error->message);
        g_option_context_free(optctx);
        g_clear_error(&error);
        return -1;
    }
    g_option_context_free(optctx);

    if (!uri1 && !file1) {
        g_printerr("Error: at least one of --uri1 or --file1 is required\n");
        print_examples();
        return -1;
    }
    if (!model && !model2) {
        g_printerr("Warning: no model path; inference may fail\n");
    }
    if (scaled_size && sscanf(scaled_size, "%d:%d", &scaled_w, &scaled_h) != 2) {
        g_printerr("Error: invalid --scaled-size '%s', use W:H\n", scaled_size);
        return -1;
    }
    if (network_addr) {
        char *colon = strchr(network_addr, ':');
        if (colon) {
            size_t len = (size_t)(colon - network_addr);
            if (len >= sizeof(s_network_host))
                len = sizeof(s_network_host) - 1;
            memcpy(s_network_host, network_addr, len);
            s_network_host[len] = '\0';
            s_net_config.host = s_network_host;
            s_net_config.port = atoi(colon + 1);
        }
        if (!s_net_config.host || s_net_config.port <= 0) {
            g_printerr("Error: --network must be HOST:PORT\n");
            return -1;
        }
    }
    if (!tensor_filter_custom)
        tensor_filter_custom = (char *)"in_name:images,out_name:output";
    if (!postp_type)
        postp_type = (char *)"amba_yolov5";

    params.num_sources = 0;
    if (uri1) {
        params.configs[params.num_sources].src_type = AMBA_GST_SRC_URI;
        params.configs[params.num_sources].uri = uri1;
        params.configs[params.num_sources].video_convert_element_name = "videoconvert";
        params.configs[params.num_sources].nn_model_path = model ? model : model2;
        params.configs[params.num_sources].nn_model_label_path = label ? label : label2;
        params.configs[params.num_sources].scaled_width = scaled_w;
        params.configs[params.num_sources].scaled_height = scaled_h;
        params.configs[params.num_sources].tensor_filter_custom_value = tensor_filter_custom;
        params.configs[params.num_sources].tensor_decoder_mode_value = "bounding_boxes_ori";
        params.configs[params.num_sources].tensor_decoder_option1_value = postp_type;
        params.num_sources++;
    }
    if (uri2) {
        params.configs[params.num_sources].src_type = AMBA_GST_SRC_URI;
        params.configs[params.num_sources].uri = uri2;
        params.configs[params.num_sources].video_convert_element_name = "videoconvert";
        params.configs[params.num_sources].nn_model_path = model2 ? model2 : model;
        params.configs[params.num_sources].nn_model_label_path = label2 ? label2 : label;
        params.configs[params.num_sources].scaled_width = scaled_w;
        params.configs[params.num_sources].scaled_height = scaled_h;
        params.configs[params.num_sources].tensor_filter_custom_value = tensor_filter_custom;
        params.configs[params.num_sources].tensor_decoder_mode_value = "bounding_boxes_ori";
        params.configs[params.num_sources].tensor_decoder_option1_value = postp_type;
        params.num_sources++;
    }
    if (file1) {
        params.configs[params.num_sources].src_type = AMBA_GST_SRC_FILE;
        params.configs[params.num_sources].media_file_name = file1;
        params.configs[params.num_sources].demuxer_element_name = "qtdemux";
        params.configs[params.num_sources].codec_parser_element_name = "h264parse";
        params.configs[params.num_sources].decoder_element_name = "avdec_h264";
        params.configs[params.num_sources].nn_model_path = (params.num_sources == 1 && model2) ? model2 : (model ? model : model2);
        params.configs[params.num_sources].nn_model_label_path = (params.num_sources == 1 && label2) ? label2 : (label ? label : label2);
        params.configs[params.num_sources].scaled_width = scaled_w;
        params.configs[params.num_sources].scaled_height = scaled_h;
        params.configs[params.num_sources].tensor_filter_custom_value = tensor_filter_custom;
        params.configs[params.num_sources].tensor_decoder_mode_value = "bounding_boxes_ori";
        params.configs[params.num_sources].tensor_decoder_option1_value = postp_type;
        params.num_sources++;
    }

    if (params.num_sources == 0) {
        g_printerr("Error: no valid source configured\n");
        return -1;
    }

    params.f_multi_src_app_sink_callback = multi_src_callback;
    params.p_app_sink_callback_ctx = NULL;
    params.param_argc = argc;
    params.param_argv = argv;

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    g_print("\n=== Multi-input AI process test ===\n");
    g_print("Sources: %d\n", params.num_sources);
    if (uri1) g_print("  [0] URI: %s\n", uri1);
    if (uri2) g_print("  [%d] URI: %s\n", uri1 ? 1 : 0, uri2);
    if (file1) g_print("  [%d] FILE: %s\n", (uri1 ? 1 : 0) + (uri2 ? 1 : 0), file1);
    g_print("Model(s): %s%s%s\n", model ? model : "(none)", model2 ? ", " : "", model2 ? model2 : "");
    if (json_file) g_print("JSON file: %s\n", json_file);
    if (log_file) g_print("Log file: %s\n", log_file);
    if (s_net_config.host) g_print("Network: %s:%d\n", s_net_config.host, s_net_config.port);
    g_print("\nPress Ctrl+C to stop\n\n");

    multi_ctx = create_gst_pipeline_multi_src_inference(&params);
    if (!multi_ctx) {
        g_printerr("Failed to create multi_src pipeline\n");
        return -1;
    }

    ret = run_gst_pipeline_multi_src_inference(multi_ctx);
    if (ret != 0)
        g_printerr("Pipeline run returned %d\n", ret);

    g_print("\n=== Summary ===\n");
    for (i = 0; i < params.num_sources; i++) {
        g_print("Source %d: frames %u, detections %u\n", i, frame_count[i], det_count[i]);
        for (j = 0; j < MAX_CLASS_ID; j++) {
            if (class_count[i][j] > 0)
                g_print("  class %d: %u\n", j, class_count[i][j]);
        }
    }

    destroy_gst_pipeline_multi_src_inference(multi_ctx);
    multi_ctx = NULL;

    return ret;
}
