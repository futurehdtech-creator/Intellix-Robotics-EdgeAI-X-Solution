/*
 * iv_system_misc.h - Misc utilities for iv_system_manager
 *
 * Copyright (C) 2025 Ambarella International LP
 */

#ifndef IV_SYSTEM_MISC_H
#define IV_SYSTEM_MISC_H

#include <glib.h>
#include <libsoup/soup.h>

/* JSON string escape for use in JSON values (caller frees result) */
gchar *iv_system_misc_json_escape_string(const char *str);

/* HTTP helpers for SoupServer (CORS and JSON response) */
void iv_system_misc_add_cors_headers(SoupMessage *msg);
void iv_system_misc_handle_options_request(SoupMessage *msg, const char *path);
void iv_system_misc_http_send_json(SoupMessage *msg, const char *json);

/* Run system init scripts (e.g. S10network, S20camera) */
void iv_system_misc_start_init_scripts(void);

/*
 * HTTP system handlers (SoupServer path handlers).
 * user_data is IvSystemRequestHandler: given a JSON request string, fill response and return 0 on success.
 */
typedef int (*IvSystemRequestHandler)(const char *request, char *response, int response_size);

void iv_system_misc_http_system_wifi_get(SoupServer *server, SoupMessage *msg,
                                         const char *path, GHashTable *query,
                                         SoupClientContext *client, gpointer user_data);
void iv_system_misc_http_system_wifi_set(SoupServer *server, SoupMessage *msg,
                                         const char *path, GHashTable *query,
                                         SoupClientContext *client, gpointer user_data);
void iv_system_misc_http_system_sd_capacity(SoupServer *server, SoupMessage *msg,
                                            const char *path, GHashTable *query,
                                            SoupClientContext *client, gpointer user_data);
void iv_system_misc_http_system_firmware_upgrade(SoupServer *server, SoupMessage *msg,
                                                 const char *path, GHashTable *query,
                                                 SoupClientContext *client, gpointer user_data);
void iv_system_misc_http_system_factory_reset(SoupServer *server, SoupMessage *msg,
                                              const char *path, GHashTable *query,
                                              SoupClientContext *client, gpointer user_data);
void iv_system_misc_http_system_process_status(SoupServer *server, SoupMessage *msg,
                                               const char *path, GHashTable *query,
                                               SoupClientContext *client, gpointer user_data);

#endif /* IV_SYSTEM_MISC_H */
