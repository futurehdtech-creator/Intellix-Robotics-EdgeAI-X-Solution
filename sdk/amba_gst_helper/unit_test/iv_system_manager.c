/*
 * iv_system_manager.c - System Manager Application
 *
 * This application manages the camera system lifecycle:
 * - Starts initialization scripts
 * - Manages and monitors processes (test-camera-service, iv_aaa_service)
 * - Provides TCP server for system configuration from frontend
 * - Handles WiFi configuration (AP mode, AP name, password)
 * - Firmware upgrade management
 * - SD card capacity query
 * - Factory reset functionality
 * - Button handling for factory reset
 *
 * History:
 *   2025/01/XX - Created
 *
 * Copyright (C) 2025 Ambarella International LP
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <libsoup/soup.h>

#include "camera_config.h"
#include "iv_system_misc.h"

#define DEFAULT_TCP_PORT 10001
#define DEFAULT_HTTP_PORT 10002   /* 独立于 camera_service 的 HTTP 端口 */
#define DEFAULT_CONFIG_FILE "/etc/camera_config.json"
#define FACTORY_CONFIG_FILE "/etc/camera_config.json"  /* Factory default */
#define BUTTON_GPIO_PATH "/sys/class/gpio/gpio%d/value"  /* Adjust GPIO number as needed */
#define MONITOR_INTERVAL_SEC 5
#define MAX_CMD_LINE 4096
#define MAX_RESPONSE_SIZE 8192

/* Process management structure */
typedef struct {
    pid_t pid;
    gchar *name;
    gchar *command;
    gchar **argv;
    gboolean auto_restart;
    time_t last_restart;
    gint restart_count;
    gboolean running;
} managed_process_t;

/* Global state */
static managed_process_t *camera_service_proc = NULL;
static managed_process_t *aaa_service_proc = NULL;
static GList *managed_processes = NULL;
static gboolean running = TRUE;
static pthread_mutex_t process_mutex = PTHREAD_MUTEX_INITIALIZER;
static camera_config_t *system_config = NULL;

/* TCP server thread */
static pthread_t tcp_server_thread = 0;
static gint tcp_server_port = DEFAULT_TCP_PORT;

/* HTTP (SoupServer) for system/wifi/OTA management */
static pthread_t http_server_thread = 0;
static guint http_server_port = DEFAULT_HTTP_PORT;
static GMainLoop *http_main_loop = NULL;

/* Button monitoring thread */
static pthread_t button_thread = 0;
static gint factory_reset_gpio = -1;  /* -1 means disabled */

/* Forward declarations */
static void* tcp_server_thread_proc(void* arg);
static void* process_monitor_thread_proc(void* arg);
static void* button_monitor_thread_proc(void* arg);
static int handle_tcp_request(int client_fd, const char* request, char* response, int response_size);
static managed_process_t* create_managed_process(const gchar* name, const gchar* command, gboolean auto_restart);
static int start_process(managed_process_t* proc);
static void stop_process(managed_process_t* proc);
static int restart_process(managed_process_t* proc);
static void factory_reset(void);

/* Wrapper so HTTP handlers in iv_system_misc can call handle_tcp_request */
static int request_handler_for_http(const char *request, char *response, int response_size)
{
    return handle_tcp_request(-1, request, response, response_size);
}

static void* http_server_thread_proc(void *arg);

/* Create a managed process structure */
static managed_process_t* create_managed_process(const gchar* name, const gchar* command, gboolean auto_restart)
{
    managed_process_t* proc = g_malloc0(sizeof(managed_process_t));
    proc->name = g_strdup(name);
    proc->command = g_strdup(command);
    proc->auto_restart = auto_restart;
    proc->pid = -1;
    proc->running = FALSE;
    proc->restart_count = 0;
    proc->last_restart = 0;
    
    /* Parse command into argv */
    g_shell_parse_argv(command, NULL, &proc->argv, NULL);
    
    return proc;
}

/* Free managed process structure */
static void free_managed_process(managed_process_t* proc)
{
    if (!proc) return;
    
    stop_process(proc);
    g_free(proc->name);
    g_free(proc->command);
    if (proc->argv) {
        g_strfreev(proc->argv);
    }
    g_free(proc);
}

/* Start a managed process */
static int start_process(managed_process_t* proc)
{
    if (!proc) return -1;
    
    if (proc->pid > 0) {
        /* Process already running */
        return 0;
    }
    
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork failed");
        return -1;
    }
    
    if (pid == 0) {
        /* Child process */
        execvp(proc->argv[0], proc->argv);
        perror("execvp failed");
        exit(1);
    }
    
    /* Parent process */
    proc->pid = pid;
    proc->running = TRUE;
    proc->last_restart = time(NULL);
    proc->restart_count++;
    
    printf("[SYSTEM] Started process '%s' with PID %d\n", proc->name, pid);
    return 0;
}

/* Stop a managed process */
static void stop_process(managed_process_t* proc)
{
    if (!proc || proc->pid <= 0) return;
    
    printf("[SYSTEM] Stopping process '%s' (PID %d)\n", proc->name, proc->pid);
    
    /* Send SIGTERM first */
    kill(proc->pid, SIGTERM);
    
    /* Wait up to 5 seconds for graceful shutdown */
    int status;
    int wait_count = 0;
    while (wait_count < 50) {  /* 50 * 0.1s = 5s */
        pid_t ret = waitpid(proc->pid, &status, WNOHANG);
        if (ret == proc->pid) {
            /* Process exited */
            break;
        } else if (ret < 0 && errno == ECHILD) {
            /* Process already exited */
            break;
        }
        usleep(100000);  /* 0.1s */
        wait_count++;
    }
    
    /* Force kill if still running */
    if (waitpid(proc->pid, &status, WNOHANG) != proc->pid) {
        kill(proc->pid, SIGKILL);
        waitpid(proc->pid, &status, 0);
    }
    
    proc->pid = -1;
    proc->running = FALSE;
    printf("[SYSTEM] Process '%s' stopped\n", proc->name);
}

/* Restart a managed process */
static int restart_process(managed_process_t* proc)
{
    if (!proc) return -1;
    
    stop_process(proc);
    usleep(500000);  /* 0.5s delay before restart */
    return start_process(proc);
}

/* Check if process is still running */
static gboolean is_process_running(managed_process_t* proc)
{
    if (!proc || proc->pid <= 0) return FALSE;
    
    int status;
    pid_t ret = waitpid(proc->pid, &status, WNOHANG);
    
    if (ret == 0) {
        /* Process still running */
        return TRUE;
    } else if (ret == proc->pid) {
        /* Process exited */
        printf("[SYSTEM] Process '%s' (PID %d) exited with status %d\n", 
               proc->name, proc->pid, WEXITSTATUS(status));
        proc->pid = -1;
        proc->running = FALSE;
        return FALSE;
    } else {
        /* Error or process doesn't exist */
        proc->pid = -1;
        proc->running = FALSE;
        return FALSE;
    }
}

/* Process monitor thread */
static void* process_monitor_thread_proc(void* arg)
{
    (void)arg;
    
    printf("[SYSTEM] Process monitor thread started\n");
    
    while (running) {
        pthread_mutex_lock(&process_mutex);
        
        GList *l;
        for (l = managed_processes; l != NULL; l = l->next) {
            managed_process_t* proc = (managed_process_t*)l->data;
            
            if (!is_process_running(proc) && proc->auto_restart) {
                printf("[SYSTEM] Process '%s' died, attempting restart (count: %d)\n", 
                       proc->name, proc->restart_count);
                
                /* Limit restart attempts */
                if (proc->restart_count < 10) {
                    start_process(proc);
                } else {
                    printf("[SYSTEM] Process '%s' restart limit reached, stopping auto-restart\n", 
                           proc->name);
                    proc->auto_restart = FALSE;
                }
            }
        }
        
        pthread_mutex_unlock(&process_mutex);
        
        sleep(MONITOR_INTERVAL_SEC);
    }
    
    printf("[SYSTEM] Process monitor thread stopped\n");
    return NULL;
}

/* 简化版 TCP 请求处理：不再依赖 json-glib，只通过关键字匹配实现几个固定动作 */
static int handle_tcp_request(int client_fd, const char* request, char* response, int response_size)
{
    (void)client_fd;
    if (!request || !response || response_size <= 0) return -1;

    /* 纯字符串匹配 action，格式假定为 {"action":"xxx",...} */
    if (strstr(request, "\"action\"") && strstr(request, "get_wifi")) {
        /* Get WiFi configuration */
        const char *ap = "";
        const char *pwd = "";
        if (system_config && system_config->wifi) {
            if (system_config->wifi->ap_name)
                ap = system_config->wifi->ap_name;
            if (system_config->wifi->default_password)
                pwd = system_config->wifi->default_password;
        }
        g_snprintf(response, response_size,
                   "{\"status\":\"success\",\"ap_name\":\"%s\",\"password\":\"%s\"}",
                   ap, pwd);
        return 0;
    }

    if (strstr(request, "\"action\"") && strstr(request, "set_wifi")) {
        /* 粗略解析 ap_name/password（仅支持简单双引号值，不做完整 JSON 解析） */
        const char *ap_key = "\"ap_name\"";
        const char *pw_key = "\"password\"";
        const char *p;
        char ap_buf[128] = {0};
        char pw_buf[128] = {0};

        p = strstr(request, ap_key);
        if (p) {
            p = strchr(p, ':');
            if (p) {
                p++;
                while (*p == ' ' || *p == '\t') p++;
                if (*p == '\"') {
                    p++;
                    const char *start = p;
                    while (*p && *p != '\"' && (p - start) < (int)sizeof(ap_buf) - 1) p++;
                    g_strlcpy(ap_buf, start, p - start + 1);
                }
            }
        }

        p = strstr(request, pw_key);
        if (p) {
            p = strchr(p, ':');
            if (p) {
                p++;
                while (*p == ' ' || *p == '\t') p++;
                if (*p == '\"') {
                    p++;
                    const char *start = p;
                    while (*p && *p != '\"' && (p - start) < (int)sizeof(pw_buf) - 1) p++;
                    g_strlcpy(pw_buf, start, p - start + 1);
                }
            }
        }

        if (ap_buf[0] == '\0' || pw_buf[0] == '\0') {
            g_snprintf(response, response_size,
                       "{\"error\":\"Missing 'ap_name' or 'password' field\"}");
            return -1;
        }

        if (system_config && system_config->wifi) {
            g_free(system_config->wifi->ap_name);
            g_free(system_config->wifi->default_password);
            system_config->wifi->ap_name = g_strdup(ap_buf);
            system_config->wifi->default_password = g_strdup(pw_buf);
        }

        g_snprintf(response, response_size,
                   "{\"status\":\"success\",\"message\":\"WiFi configuration updated\"}");
        return 0;
    }

    if (strstr(request, "\"action\"") && strstr(request, "get_sd_capacity")) {
        const char *mount_point = "/sdcard/mmcblk0p7";
        struct statvfs vfs;
        if (statvfs(mount_point, &vfs) == 0) {
            unsigned long long total = (unsigned long long)vfs.f_blocks * vfs.f_frsize;
            unsigned long long free_b = (unsigned long long)vfs.f_bavail * vfs.f_frsize;
            unsigned long long used = total - free_b;

            g_snprintf(response, response_size,
                       "{\"status\":\"success\",\"total_bytes\":%llu,\"used_bytes\":%llu,"
                       "\"free_bytes\":%llu,\"total_gb\":%.2f,\"free_gb\":%.2f}",
                       total, used, free_b,
                       total / (1024.0 * 1024.0 * 1024.0),
                       free_b / (1024.0 * 1024.0 * 1024.0));
        } else {
            g_snprintf(response, response_size,
                       "{\"error\":\"Failed to get SD card info: %s\"}", strerror(errno));
        }
        return 0;
    }

    if (strstr(request, "\"action\"") && strstr(request, "firmware_upgrade")) {
        g_snprintf(response, response_size,
                   "{\"status\":\"success\",\"message\":\"Firmware upgrade initiated. System will reboot.\"}");
        sleep(2);
        system("reboot");
        return 0;
    }

    if (strstr(request, "\"action\"") && strstr(request, "factory_reset")) {
        factory_reset();
        g_snprintf(response, response_size,
                   "{\"status\":\"success\",\"message\":\"Factory reset completed. System will reboot.\"}");
        sleep(2);
        system("reboot");
        return 0;
    }

    if (strstr(request, "\"action\"") && strstr(request, "get_process_status")) {
        GString *s = g_string_new("{\"status\":\"success\",\"processes\":[");
        gboolean first = TRUE;

        pthread_mutex_lock(&process_mutex);
        GList *l;
        for (l = managed_processes; l != NULL; l = l->next) {
            managed_process_t* proc = (managed_process_t*)l->data;
            if (!first) g_string_append_c(s, ',');
            first = FALSE;
            g_string_append_printf(s,
                "{\"name\":\"%s\",\"pid\":%d,\"running\":%s,\"auto_restart\":%s,\"restart_count\":%d}",
                proc->name ? proc->name : "",
                proc->pid,
                proc->running ? "true" : "false",
                proc->auto_restart ? "true" : "false",
                proc->restart_count);
        }
        pthread_mutex_unlock(&process_mutex);

        g_string_append_c(s, ']');
        g_string_append_c(s, '}');

        g_strlcpy(response, s->str, response_size);
        g_string_free(s, TRUE);
        return 0;
    }

    g_snprintf(response, response_size, "{\"error\":\"Unknown or unsupported action\"}");
    return -1;
}

/* TCP server thread */
static void* tcp_server_thread_proc(void* arg)
{
    (void)arg;
    
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[4096];
    char response[MAX_RESPONSE_SIZE];
    int n;
    
    /* Create socket */
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket failed");
        return NULL;
    }
    
    /* Set socket options */
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        close(server_fd);
        return NULL;
    }
    
    /* Bind socket */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(tcp_server_port);
    
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind failed");
        close(server_fd);
        return NULL;
    }
    
    /* Listen */
    if (listen(server_fd, 5) < 0) {
        perror("listen failed");
        close(server_fd);
        return NULL;
    }
    
    printf("[SYSTEM] TCP server started on port %d for system management\n", tcp_server_port);
    
    while (running) {
        /* Accept connection */
        client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) {
            if (running) {
                perror("accept failed");
            }
            continue;
        }
        
        printf("[SYSTEM] TCP client connected from %s:%d\n", 
               inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
        
        /* Read request */
        memset(buffer, 0, sizeof(buffer));
        n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0) {
            printf("[SYSTEM] Failed to receive data from client\n");
            close(client_fd);
            continue;
        }
        
        buffer[n] = '\0';
        printf("[SYSTEM] TCP request: %s\n", buffer);
        
        /* Handle request */
        memset(response, 0, sizeof(response));
        if (handle_tcp_request(client_fd, buffer, response, sizeof(response)) < 0) {
            snprintf(response, sizeof(response), "{\"error\":\"Failed to process request\"}");
        }
        
        /* Send response */
        n = send(client_fd, response, strlen(response), 0);
        if (n < 0) {
            perror("send failed");
        } else {
            printf("[SYSTEM] TCP response sent: %s\n", response);
        }
        
        close(client_fd);
    }
    
    close(server_fd);
    printf("[SYSTEM] TCP server stopped\n");
    return NULL;
}

/* HTTP server (SoupServer) thread */
static void* http_server_thread_proc(void *arg)
{
    (void)arg;

    GError *err = NULL;
    SoupServer *server = soup_server_new(SOUP_SERVER_SERVER_HEADER, "iv_system_manager", NULL);
    if (!server) {
        g_printerr("[SYSTEM][HTTP] Failed to create SoupServer\n");
        return NULL;
    }

    /* Register system/wifi/OTA handlers (implemented in iv_system_misc); user_data = request_handler_for_http */
    soup_server_add_handler(server, "/system/wifi/get",      iv_system_misc_http_system_wifi_get,       (gpointer)request_handler_for_http, NULL);
    soup_server_add_handler(server, "/system/wifi/set",      iv_system_misc_http_system_wifi_set,       (gpointer)request_handler_for_http, NULL);
    soup_server_add_handler(server, "/system/sd/capacity",   iv_system_misc_http_system_sd_capacity,    (gpointer)request_handler_for_http, NULL);
    soup_server_add_handler(server, "/system/firmware/upgrade", iv_system_misc_http_system_firmware_upgrade, (gpointer)request_handler_for_http, NULL);
    soup_server_add_handler(server, "/system/factory_reset", iv_system_misc_http_system_factory_reset,  (gpointer)request_handler_for_http, NULL);
    soup_server_add_handler(server, "/system/process/status", iv_system_misc_http_system_process_status, (gpointer)request_handler_for_http, NULL);

    g_print("[SYSTEM][HTTP] Starting HTTP server on port %u\n", http_server_port);
    soup_server_listen_all(server, http_server_port, 0, &err);
    if (err) {
        g_printerr("[SYSTEM][HTTP] Failed to listen on port %u: %s\n",
                   http_server_port, err->message);
        g_error_free(err);
        g_object_unref(server);
        return NULL;
    }

    http_main_loop = g_main_loop_new(NULL, FALSE);
    g_print("[SYSTEM][HTTP] HTTP server started successfully on port %u\n", http_server_port);
    g_main_loop_run(http_main_loop);

    g_print("[SYSTEM][HTTP] HTTP main loop exited, cleaning up\n");
    g_main_loop_unref(http_main_loop);
    http_main_loop = NULL;
    g_object_unref(server);
    return NULL;
}

/* Button monitor thread for factory reset */
static void* button_monitor_thread_proc(void* arg)
{
    (void)arg;
    
    if (factory_reset_gpio < 0) {
        printf("[SYSTEM] Button monitoring disabled (GPIO not configured)\n");
        return NULL;
    }
    
    char gpio_path[256];
    snprintf(gpio_path, sizeof(gpio_path), BUTTON_GPIO_PATH, factory_reset_gpio);
    
    printf("[SYSTEM] Button monitor thread started, monitoring GPIO %d\n", factory_reset_gpio);
    
    time_t button_press_start = 0;
    const int RESET_HOLD_TIME = 5;  /* Hold button for 5 seconds to reset */
    
    while (running) {
        FILE *fp = fopen(gpio_path, "r");
        if (fp) {
            int value;
            if (fscanf(fp, "%d", &value) == 1) {
                if (value == 0) {  /* Button pressed (assuming active low) */
                    if (button_press_start == 0) {
                        button_press_start = time(NULL);
                        printf("[SYSTEM] Factory reset button pressed, hold for %d seconds...\n", 
                               RESET_HOLD_TIME);
                    } else {
                        time_t now = time(NULL);
                        if (now - button_press_start >= RESET_HOLD_TIME) {
                            printf("[SYSTEM] Factory reset button held for %d seconds, triggering reset\n", 
                                   RESET_HOLD_TIME);
                            factory_reset();
                            button_press_start = 0;  /* Reset to prevent multiple triggers */
                        }
                    }
                } else {
                    button_press_start = 0;  /* Button released */
                }
            }
            fclose(fp);
        }
        
        usleep(100000);  /* 0.1s polling interval */
    }
    
    printf("[SYSTEM] Button monitor thread stopped\n");
    return NULL;
}

/* Factory reset function */
static void factory_reset(void)
{
    printf("[SYSTEM] Performing factory reset...\n");
    
    /* 1. Stop all managed processes */
    pthread_mutex_lock(&process_mutex);
    GList *l;
    for (l = managed_processes; l != NULL; l = l->next) {
        managed_process_t* proc = (managed_process_t*)l->data;
        stop_process(proc);
    }
    pthread_mutex_unlock(&process_mutex);
    
    /* 2. Restore factory configuration */
    if (g_file_test(FACTORY_CONFIG_FILE, G_FILE_TEST_EXISTS)) {
        /* Copy factory config to active config location */
        const gchar *active_config = DEFAULT_CONFIG_FILE;
        gchar *cmd = g_strdup_printf("cp -f %s %s", FACTORY_CONFIG_FILE, active_config);
        system(cmd);
        g_free(cmd);
        printf("[SYSTEM] Factory configuration restored\n");
    }
    
    /* 3. Reload configuration */
    if (system_config) {
        camera_config_free(system_config);
    }
    system_config = camera_config_load(DEFAULT_CONFIG_FILE);
    if (!system_config) {
        system_config = camera_config_get_default();
    }
    
    /* 4. Clear user data (optional - be careful with this!) */
    /* TODO: Implement data clearing if needed */
    
    /* 5. Restart processes with new configuration */
    pthread_mutex_lock(&process_mutex);
    for (l = managed_processes; l != NULL; l = l->next) {
        managed_process_t* proc = (managed_process_t*)l->data;
        if (proc->auto_restart) {
            start_process(proc);
        }
    }
    pthread_mutex_unlock(&process_mutex);
    
    printf("[SYSTEM] Factory reset completed\n");
}

/* Signal handler */
static void signal_handler(int sig)
{
    (void)sig;
    printf("\n[SYSTEM] Received signal, shutting down...\n");
    running = FALSE;
    if (http_main_loop) {
        g_main_loop_quit(http_main_loop);
    }
}

/* Main function */
int main(int argc, char **argv)
{
    int i;
    
    /* Parse command line arguments */
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--tcp-port") == 0 && i + 1 < argc) {
            tcp_server_port = atoi(argv[i + 1]);
            i++;
        } else if (strcmp(argv[i], "--factory-reset-gpio") == 0 && i + 1 < argc) {
            factory_reset_gpio = atoi(argv[i + 1]);
            i++;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [OPTIONS]\n", argv[0]);
            printf("Options:\n");
            printf("  --tcp-port PORT          TCP server port (default: %d)\n", DEFAULT_TCP_PORT);
            printf("  --factory-reset-gpio N   GPIO number for factory reset button (default: disabled)\n");
            printf("  --help, -h               Show this help message\n");
            return 0;
        }
    }
    
    /* Setup signal handlers */
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    printf("[SYSTEM] System Manager starting...\n");
    
    /* Load configuration */
    system_config = camera_config_load(DEFAULT_CONFIG_FILE);
    if (!system_config) {
        printf("[SYSTEM] Warning: Failed to load config from %s, using defaults\n", DEFAULT_CONFIG_FILE);
        system_config = camera_config_get_default();
    }
    
    /* Start initialization scripts */
    iv_system_misc_start_init_scripts();
    
    /* Create managed processes */
    /* Camera service - auto restart enabled */
    camera_service_proc = create_managed_process(
        "test-camera-service",
        "test-camera-service --http-port 8080 --rtsp-port 8554 --vod-rtsp-port 8555",
        TRUE
    );
    managed_processes = g_list_append(managed_processes, camera_service_proc);
    
    /* ISP AAA service - auto restart enabled */
    aaa_service_proc = create_managed_process(
        "iv_aaa_service",
        "iv_aaa_service -t",
        TRUE
    );
    managed_processes = g_list_append(managed_processes, aaa_service_proc);
    
    /* Start all managed processes */
    printf("[SYSTEM] Starting managed processes...\n");
    pthread_mutex_lock(&process_mutex);
    GList *l;
    for (l = managed_processes; l != NULL; l = l->next) {
        managed_process_t* proc = (managed_process_t*)l->data;
        start_process(proc);
        usleep(500000);  /* 0.5s delay between starts */
    }
    pthread_mutex_unlock(&process_mutex);
    
    /* Start process monitor thread */
    pthread_t monitor_thread;
    if (pthread_create(&monitor_thread, NULL, process_monitor_thread_proc, NULL) != 0) {
        perror("Failed to create process monitor thread");
        return 1;
    }
    
    /* Start TCP server thread */
    if (pthread_create(&tcp_server_thread, NULL, tcp_server_thread_proc, NULL) != 0) {
        perror("Failed to create TCP server thread");
        return 1;
    }

    /* Start HTTP (SoupServer) thread for system/wifi/OTA */
    if (pthread_create(&http_server_thread, NULL, http_server_thread_proc, NULL) != 0) {
        perror("Failed to create HTTP server thread");
        return 1;
    }
    
    /* Start button monitor thread if GPIO configured */
    if (factory_reset_gpio >= 0) {
        if (pthread_create(&button_thread, NULL, button_monitor_thread_proc, NULL) != 0) {
            perror("Failed to create button monitor thread");
            /* Continue without button monitoring */
        }
    }
    
    printf("[SYSTEM] System Manager started successfully\n");
    
    /* Main loop */
    while (running) {
        sleep(1);
    }
    
    /* Shutdown */
    printf("[SYSTEM] Shutting down...\n");
    
    running = FALSE;
    
    /* Wait for threads */
    pthread_join(monitor_thread, NULL);
    pthread_join(tcp_server_thread, NULL);
    if (http_server_thread) {
        pthread_join(http_server_thread, NULL);
    }
    if (button_thread) {
        pthread_join(button_thread, NULL);
    }
    
    /* Stop all processes */
    pthread_mutex_lock(&process_mutex);
    for (l = managed_processes; l != NULL; l = l->next) {
        managed_process_t* proc = (managed_process_t*)l->data;
        stop_process(proc);
        free_managed_process(proc);
    }
    g_list_free(managed_processes);
    managed_processes = NULL;
    pthread_mutex_unlock(&process_mutex);
    
    /* Free configuration */
    if (system_config) {
        camera_config_free(system_config);
    }
    
    printf("[SYSTEM] System Manager stopped\n");
    return 0;
}
