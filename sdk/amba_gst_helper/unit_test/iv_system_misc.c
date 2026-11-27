/*
 * iv_system_misc.c - Misc utilities for iv_system_manager
 *
 * Copyright (C) 2025 Ambarella International LP
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/statvfs.h>
#include "iv_system_misc.h"
#include "camera_config.h"

#define RESPONSE_MAX 8192
#ifndef WIFI_CONFIG_FILE
#define WIFI_CONFIG_FILE "/etc/camera_config.json"
#endif
/* Path to wifi_setup.sh (AP/STA mode); override at install time if needed */
#ifndef WIFI_SETUP_SCRIPT
#define WIFI_SETUP_SCRIPT "/usr/local/bin/wifi_setup.sh"
#endif
#define WIFI_DRIVER_DEFAULT "nl80211"
#define WIFI_AP_CHANNEL_DEFAULT 1
#define WIFI_AP_ENCRYPT_DEFAULT "wpa2"

/* Default candidates if /proc/mounts has no SD entry */
static const char *const sd_fallback_mounts[] = {
    "/sdcard/mmcblk0p7", "/sdcard", "/mnt/sdcard", "/media/sdcard", NULL
};

/* Find SD card mount point from /proc/mounts (device contains mmcblk or /dev/sd).
 * Returns newly allocated string or NULL; caller must g_free. */
static gchar *find_sd_mount_point(void)
{
    FILE *f = fopen("/proc/mounts", "r");
    if (!f) return NULL;
    char line[512];
    gchar *found = NULL;
    while (fgets(line, sizeof(line), f)) {
        char dev[256], mnt[256], rest[256];
        if (sscanf(line, "%255s %255s %255s", dev, mnt, rest) < 2) continue;
        if (strstr(dev, "mmcblk") || strstr(dev, "/dev/sd")) {
            /* Prefer mount path containing "sdcard" */
            if (!found || strstr(mnt, "sdcard"))
                found = g_strdup(mnt);
            if (found && strstr(mnt, "sdcard")) break;
        }
    }
    fclose(f);
    return found;
}

gchar *iv_system_misc_json_escape_string(const char *str)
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
                if ((unsigned char)*p < 0x20) {
                    g_string_append_printf(escaped, "\\u%04x", (unsigned char)*p);
                } else {
                    g_string_append_c(escaped, *p);
                }
                break;
        }
    }
    return g_string_free(escaped, FALSE);
}

void iv_system_misc_add_cors_headers(SoupMessage *msg)
{
    soup_message_headers_replace(msg->response_headers, "Access-Control-Allow-Origin", "*");
    soup_message_headers_replace(msg->response_headers, "Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    soup_message_headers_replace(msg->response_headers, "Access-Control-Allow-Headers", "Content-Type");
}

void iv_system_misc_handle_options_request(SoupMessage *msg, const char *path)
{
    (void)path;
    iv_system_misc_add_cors_headers(msg);
    soup_message_set_status(msg, SOUP_STATUS_OK);
}

void iv_system_misc_http_send_json(SoupMessage *msg, const char *json)
{
    soup_message_set_status(msg, SOUP_STATUS_OK);
    soup_message_headers_set_content_type(msg->response_headers, "application/json", NULL);
    if (json) {
        soup_message_body_append(msg->response_body, SOUP_MEMORY_COPY, json, strlen(json));
    }
}

void iv_system_misc_start_init_scripts(void)
{
    const gchar *init_scripts[] = {
        "/etc/init.d/S10network",
        "/etc/init.d/S20camera",
        NULL
    };
    int i;
    for (i = 0; init_scripts[i] != NULL; i++) {
        if (g_file_test(init_scripts[i], G_FILE_TEST_EXISTS | G_FILE_TEST_IS_EXECUTABLE)) {
            printf("[SYSTEM] Running init script: %s\n", init_scripts[i]);
            gchar *cmd = g_strdup_printf("%s start", init_scripts[i]);
            int ret = system(cmd);
            g_free(cmd);
            if (ret != 0) {
                printf("[SYSTEM] Warning: Init script %s returned %d\n", init_scripts[i], ret);
            }
        }
    }
}

/* Run wifi_setup.sh: mode "ap" or "sta", ssid and password (both required for script).
 * For AP with open network pass password "0" and encrypt "open".
 * Returns exit code of the script (0 = success).
 */
static int run_wifi_setup_script(const char *mode, const char *ssid, const char *password)
{
    gchar *q_ssid = g_shell_quote(ssid && ssid[0] ? ssid : "");
    gchar *q_pwd  = g_shell_quote(password && password[0] ? password : "0");
    gchar *cmd = NULL;
    int ret;

    if (g_strcmp0(mode, "sta") == 0) {
        /* STA: $0 sta nl80211 <SSID> <Password> */
        cmd = g_strdup_printf("%s sta %s %s %s 2>/dev/null",
                              WIFI_SETUP_SCRIPT, WIFI_DRIVER_DEFAULT, q_ssid, q_pwd);
    } else {
        /* AP (default): $0 ap nl80211 <SSID> <Password> [wpa2|open] <Channel> */
        const char *encrypt = (password && password[0]) ? WIFI_AP_ENCRYPT_DEFAULT : "open";
        const char *pwd_arg = (password && password[0]) ? password : "0";
        g_free(q_pwd);
        q_pwd = g_shell_quote(pwd_arg);
        cmd = g_strdup_printf("%s ap %s %s %s %s %d 2>/dev/null",
                              WIFI_SETUP_SCRIPT, WIFI_DRIVER_DEFAULT, q_ssid, q_pwd,
                              encrypt, WIFI_AP_CHANNEL_DEFAULT);
    }
    g_free(q_ssid);
    g_free(q_pwd);
    if (!cmd) return -1;
    ret = system(cmd);
    g_free(cmd);
    return WIFEXITED(ret) ? WEXITSTATUS(ret) : -1;
}

/* HTTP system path handlers; user_data is IvSystemRequestHandler */
static void run_handler(SoupMessage *msg, IvSystemRequestHandler handler, const char *req)
{
    char response[RESPONSE_MAX];
    response[0] = '\0';
    if (handler)
        handler(req, response, sizeof(response));
    iv_system_misc_http_send_json(msg, response);
}

/* Get WiFi: read ap_name and password from camera_config.json via camera_config API, return JSON to frontend. */
void iv_system_misc_http_system_wifi_get(SoupServer *server, SoupMessage *msg,
                                         const char *path, GHashTable *query,
                                         SoupClientContext *client, gpointer user_data)
{
    (void)server; (void)path; (void)query; (void)client; (void)user_data;
    const char *method = msg->method;
    if (g_strcmp0(method, "OPTIONS") == 0) {
        iv_system_misc_handle_options_request(msg, path);
        return;
    }
    iv_system_misc_add_cors_headers(msg);

    camera_config_t *config = camera_config_load(WIFI_CONFIG_FILE);
    if (!config)
        config = camera_config_get_default();
    if (!config) {
        iv_system_misc_http_send_json(msg, "{\"status\":\"error\",\"error\":\"Failed to load config\"}");
        return;
    }

    const char *ap = "";
    const char *pwd = "";
    if (config->wifi) {
        if (config->wifi->ap_name)
            ap = config->wifi->ap_name;
        if (config->wifi->default_password)
            pwd = config->wifi->default_password;
    }
    gchar *escaped_ap = iv_system_misc_json_escape_string(ap);
    gchar *escaped_pwd = iv_system_misc_json_escape_string(pwd);
    gchar *json = g_strdup_printf("{\"status\":\"success\",\"ap_name\":\"%s\",\"password\":\"%s\"}",
                                 escaped_ap ? escaped_ap : "", escaped_pwd ? escaped_pwd : "");
    camera_config_free(config);
    g_free(escaped_ap);
    g_free(escaped_pwd);
    iv_system_misc_http_send_json(msg, json);
    g_free(json);
}

/* Set WiFi: run wifi_setup.sh (AP or STA mode), then update config via handler. */
void iv_system_misc_http_system_wifi_set(SoupServer *server, SoupMessage *msg,
                                         const char *path, GHashTable *query,
                                         SoupClientContext *client, gpointer user_data)
{
    (void)server; (void)path; (void)client;
    IvSystemRequestHandler handler = (IvSystemRequestHandler)user_data;
    const char *method = msg->method;
    if (g_strcmp0(method, "OPTIONS") == 0) {
        iv_system_misc_handle_options_request(msg, path);
        return;
    }
    iv_system_misc_add_cors_headers(msg);
    const char *ap_name  = query ? g_hash_table_lookup(query, "ap_name")  : NULL;
    const char *password = query ? g_hash_table_lookup(query, "password") : NULL;
    const char *mode     = query ? g_hash_table_lookup(query, "mode")     : NULL;
    if (!ap_name || !ap_name[0]) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        iv_system_misc_http_send_json(msg, "{\"error\":\"Missing 'ap_name'\"}");
        return;
    }
    const char *mode_str = (mode && mode[0]) ? mode : "ap";
    if (strcmp(mode_str, "ap") != 0 && strcmp(mode_str, "sta") != 0) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        iv_system_misc_http_send_json(msg, "{\"error\":\"Invalid 'mode', use 'ap' or 'sta'\"}");
        return;
    }
    /* Stop current WiFi then start in requested mode (script uses interpipesrc etc.) */
    if (access(WIFI_SETUP_SCRIPT, X_OK) == 0) {
        system(WIFI_SETUP_SCRIPT " stop 2>/dev/null");
        int script_ret = run_wifi_setup_script(mode_str, ap_name, password ? password : "");
        if (script_ret != 0) {
            g_printerr("[SYSTEM] wifi_setup.sh exited with %d (mode=%s)\n", script_ret, mode_str);
            /* Still update config below; client can see wifi_setup_exit_code */
        }
    } else {
        g_printerr("[SYSTEM] wifi_setup.sh not found or not executable: " WIFI_SETUP_SCRIPT "\n");
    }

    /* Update config in manager (from config file / memory) and return same JSON as before */
    gchar *escaped_ap   = iv_system_misc_json_escape_string(ap_name);
    gchar *escaped_pwd  = iv_system_misc_json_escape_string(password ? password : "");
    gchar *escaped_mode = iv_system_misc_json_escape_string(mode_str);
    gchar *req = g_strdup_printf(
        "{\"action\":\"set_wifi\",\"ap_name\":\"%s\",\"password\":\"%s\",\"mode\":\"%s\"}",
        escaped_ap, escaped_pwd, escaped_mode);
    g_free(escaped_ap);
    g_free(escaped_pwd);
    g_free(escaped_mode);
    char response[RESPONSE_MAX];
    response[0] = '\0';
    if (handler)
        handler(req, response, sizeof(response));
    g_free(req);
    iv_system_misc_http_send_json(msg, response);
}

/* Get SD capacity: find SD mount via /proc/mounts (mmcblk or /dev/sd), then statvfs and return JSON. */
void iv_system_misc_http_system_sd_capacity(SoupServer *server, SoupMessage *msg,
                                            const char *path, GHashTable *query,
                                            SoupClientContext *client, gpointer user_data)
{
    (void)server; (void)path; (void)query; (void)client; (void)user_data;
    const char *method = msg->method;
    if (g_strcmp0(method, "OPTIONS") == 0) {
        iv_system_misc_handle_options_request(msg, path);
        return;
    }
    iv_system_misc_add_cors_headers(msg);

    gchar *mount_point = find_sd_mount_point();
    if (!mount_point) {
        for (int i = 0; sd_fallback_mounts[i]; i++) {
            if (access(sd_fallback_mounts[i], F_OK) == 0) {
                mount_point = g_strdup(sd_fallback_mounts[i]);
                break;
            }
        }
    }
    if (!mount_point) {
        iv_system_misc_http_send_json(msg,
            "{\"status\":\"error\",\"error\":\"SD card not found (no mmcblk/sd mount or fallback path)\"}");
        return;
    }

    struct statvfs vfs;
    if (statvfs(mount_point, &vfs) != 0) {
        gchar *err = g_strdup_printf("{\"status\":\"error\",\"error\":\"statvfs failed: %s\"}", strerror(errno));
        iv_system_misc_http_send_json(msg, err);
        g_free(err);
        g_free(mount_point);
        return;
    }

    unsigned long long total = (unsigned long long)vfs.f_blocks * vfs.f_frsize;
    unsigned long long free_b = (unsigned long long)vfs.f_bavail * vfs.f_frsize;
    unsigned long long used = total - free_b;
    double total_gb = total / (1024.0 * 1024.0 * 1024.0);
    double free_gb = free_b / (1024.0 * 1024.0 * 1024.0);

    gchar *escaped_mp = iv_system_misc_json_escape_string(mount_point);
    gchar *json = g_strdup_printf(
        "{\"status\":\"success\",\"mount_point\":\"%s\",\"total_bytes\":%llu,\"used_bytes\":%llu,"
        "\"free_bytes\":%llu,\"total_gb\":%.2f,\"free_gb\":%.2f}",
        escaped_mp ? escaped_mp : mount_point, total, used, free_b, total_gb, free_gb);
    g_free(escaped_mp);
    g_free(mount_point);
    iv_system_misc_http_send_json(msg, json);
    g_free(json);
}

void iv_system_misc_http_system_firmware_upgrade(SoupServer *server, SoupMessage *msg,
                                                 const char *path, GHashTable *query,
                                                 SoupClientContext *client, gpointer user_data)
{
    (void)server; (void)path; (void)client;
    IvSystemRequestHandler handler = (IvSystemRequestHandler)user_data;
    const char *method = msg->method;
    if (g_strcmp0(method, "OPTIONS") == 0) {
        iv_system_misc_handle_options_request(msg, path);
        return;
    }
    iv_system_misc_add_cors_headers(msg);
    const char *firmware_file = query ? g_hash_table_lookup(query, "firmware_file") : NULL;
    if (!firmware_file) {
        soup_message_set_status(msg, SOUP_STATUS_BAD_REQUEST);
        iv_system_misc_http_send_json(msg, "{\"error\":\"Missing 'firmware_file' parameter\"}");
        return;
    }
    gchar *escaped_file = iv_system_misc_json_escape_string(firmware_file);
    gchar *req = g_strdup_printf(
        "{\"action\":\"firmware_upgrade\",\"firmware_file\":\"%s\"}", escaped_file);
    g_free(escaped_file);
    char response[RESPONSE_MAX];
    response[0] = '\0';
    if (handler)
        handler(req, response, sizeof(response));
    g_free(req);
    iv_system_misc_http_send_json(msg, response);
}

void iv_system_misc_http_system_factory_reset(SoupServer *server, SoupMessage *msg,
                                              const char *path, GHashTable *query,
                                              SoupClientContext *client, gpointer user_data)
{
    (void)server; (void)path; (void)query; (void)client;
    IvSystemRequestHandler handler = (IvSystemRequestHandler)user_data;
    const char *method = msg->method;
    if (g_strcmp0(method, "OPTIONS") == 0) {
        iv_system_misc_handle_options_request(msg, path);
        return;
    }
    iv_system_misc_add_cors_headers(msg);
    run_handler(msg, handler, "{\"action\":\"factory_reset\"}");
}

void iv_system_misc_http_system_process_status(SoupServer *server, SoupMessage *msg,
                                               const char *path, GHashTable *query,
                                               SoupClientContext *client, gpointer user_data)
{
    (void)server; (void)path; (void)query; (void)client;
    IvSystemRequestHandler handler = (IvSystemRequestHandler)user_data;
    const char *method = msg->method;
    if (g_strcmp0(method, "OPTIONS") == 0) {
        iv_system_misc_handle_options_request(msg, path);
        return;
    }
    iv_system_misc_add_cors_headers(msg);
    run_handler(msg, handler, "{\"action\":\"get_process_status\"}");
}
