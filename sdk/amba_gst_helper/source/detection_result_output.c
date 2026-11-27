/*
 * detection_result_output.c
 *
 * Detection result output extensions: JSON, network, log.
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
#include <errno.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#include <glib.h>

#include "amba_gst_helper_if.h"

#define AMBA_GST_DETECTION_JSON_MAX_LEN  (64 * 1024)

static void append_bbox_json(GString *out, const det_bbox_t *b)
{
    g_string_append_printf(out,
        "{\"valid\":%d,\"class_id\":%d,\"x\":%.4f,\"y\":%.4f,"
        "\"width\":%.4f,\"height\":%.4f,\"prob\":%.4f}",
        b->valid, b->class_id, b->x, b->y, b->width, b->height, b->prob);
}

char * amba_gst_detection_result_to_json(const nn_result_t * result,
    int source_id,
    unsigned long long frame_id)
{
    GString *out;
    unsigned int i, n;
    if (!result) {
        return g_strdup("{\"source_id\":0,\"frame_id\":0,\"valid_det_count\":0,\"detections\":[]}");
    }
    out = g_string_sized_new(512);
    n = (unsigned int)result->valid_det_count;
    if (n > DMAX_OUT_BBOX_NUM)
        n = DMAX_OUT_BBOX_NUM;

    g_string_append_printf(out,
        "{\"source_id\":%d,\"frame_id\":%llu,\"valid_det_count\":%u,\"detections\":[",
        source_id, (unsigned long long)frame_id, n);

    for (i = 0; i < n; i++) {
        if (i)
            g_string_append_c(out, ',');
        append_bbox_json(out, &result->detections[i]);
    }
    g_string_append(out, "]}");

    if (out->len >= AMBA_GST_DETECTION_JSON_MAX_LEN) {
        g_string_free(out, TRUE);
        return NULL;
    }
    return g_string_free(out, FALSE);
}

int amba_gst_detection_result_to_json_file(const nn_result_t * result,
    int source_id,
    unsigned long long frame_id,
    const char * file_path)
{
    char *json;
    FILE *fp;
    if (!file_path || !result)
        return -1;
    json = amba_gst_detection_result_to_json(result, source_id, frame_id);
    if (!json)
        return -1;
    fp = fopen(file_path, "a");
    if (!fp) {
        g_free(json);
        return -1;
    }
    fprintf(fp, "%s\n", json);
    fclose(fp);
    g_free(json);
    return 0;
}

int amba_gst_detection_result_send_network(const nn_result_t * result,
    int source_id,
    unsigned long long frame_id,
    const amba_gst_detection_network_config_t * config)
{
    char *json;
    int fd = -1;
    struct sockaddr_in sa;
    size_t len;
    ssize_t sent;
    int ret = -1;

    if (!config || !config->host || config->port <= 0 || !result)
        return -1;

    json = amba_gst_detection_result_to_json(result, source_id, frame_id);
    if (!json)
        return -1;

    fd = socket(AF_INET, config->use_tcp ? SOCK_STREAM : SOCK_DGRAM, 0);
    if (fd < 0) {
        g_free(json);
        return -1;
    }

    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons((unsigned short)config->port);
    if (inet_pton(AF_INET, config->host, &sa.sin_addr) <= 0) {
        close(fd);
        g_free(json);
        return -1;
    }

    if (config->use_tcp && connect(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        close(fd);
        g_free(json);
        return -1;
    }

    len = strlen(json) + 1;
    sent = config->use_tcp ? send(fd, json, len, 0) : sendto(fd, json, len, 0, (struct sockaddr *)&sa, sizeof(sa));
    if (sent > 0 && (size_t)sent >= len)
        ret = 0;

    close(fd);
    g_free(json);
    return ret;
}

void amba_gst_detection_result_log(const nn_result_t * result,
    int source_id,
    unsigned long long frame_id,
    const amba_gst_detection_log_config_t * config)
{
    FILE *fp = stderr;
    unsigned int i, n;

    if (!result)
        return;
    if (config && config->file_path) {
        fp = fopen(config->file_path, "a");
        if (!fp)
            return;
    }

    n = (unsigned int)result->valid_det_count;
    if (n > DMAX_OUT_BBOX_NUM)
        n = DMAX_OUT_BBOX_NUM;

    fprintf(fp, "[det source_id=%d frame_id=%llu count=%u]",
        source_id, (unsigned long long)frame_id, n);

    if (config && config->verbose && n > 0) {
        fprintf(fp, " ");
        for (i = 0; i < n; i++) {
            const det_bbox_t *b = &result->detections[i];
            fprintf(fp, " [class=%d x=%.1f y=%.1f w=%.1f h=%.1f prob=%.2f]",
                b->class_id, b->x, b->y, b->width, b->height, b->prob);
        }
    }
    fprintf(fp, "\n");

    if (config && config->file_path && fp)
        fclose(fp);
}

void amba_gst_detection_result_dispatch(const nn_result_t * result,
    int source_id,
    unsigned long long frame_id,
    amba_gst_detection_output_format_t format,
    const char * json_file_path,
    const amba_gst_detection_network_config_t * network_config,
    const amba_gst_detection_log_config_t * log_config)
{
    if (!result)
        return;
    switch (format) {
    case AMBA_GST_DETECTION_OUTPUT_JSON_FILE:
        if (json_file_path)
            amba_gst_detection_result_to_json_file(result, source_id, frame_id, json_file_path);
        break;
    case AMBA_GST_DETECTION_OUTPUT_NETWORK:
        if (network_config && network_config->host && network_config->port > 0)
            amba_gst_detection_result_send_network(result, source_id, frame_id, network_config);
        break;
    case AMBA_GST_DETECTION_OUTPUT_LOG:
        amba_gst_detection_result_log(result, source_id, frame_id, log_config);
        break;
    default:
        break;
    }
}
