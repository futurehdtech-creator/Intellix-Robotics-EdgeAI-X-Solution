default: all

CC := /opt/cortex-a76-2023.04-gcc12.2-linux5.15/bin/aarch64-linux-gnu-gcc

SYSROOT_FLAGS := --sysroot=/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76
CPPFLAGS += $(SYSROOT_FLAGS)
LDFLAGS += $(SYSROOT_FLAGS)

LDFLAGS += -static-libgcc
LDFLAGS += -Wl,-rpath-link,/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/lib
LDFLAGS += -Wl,-rpath-link,/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/lib64

test-camera-service_src := test_camera_service.c camera_config.c
test-venccap-rtsp-loop-record_src := test_venccap_rtsp_loop_record.c
test-venccap-rtsp-loop-record-multilane_src := test_venccap_rtsp_loop_record_multilane.c
test-vod-rtsp_src := test_vod_rtsp.c
test-uri-dec-inference_src := test_uri_dec_inference.c
test-multi-ai-process_src := test_multi_ai_process.c
test-camera-service-by-codex_src := test_camera_service_by_codex.c camera_config.c
iv-system-manager_src := iv_system_manager.c iv_system_misc.c camera_config.c
uvc-mjpeg-bridge_src := uvc_mjpeg_bridge.c

COMPONENT_SRC := $(test-venccap-rtsp-loop-record_src) $(test-vod-rtsp_src) $(test-uri-dec-inference_src) $(test-multi-ai-process_src) $(test-camera-service_src) $(test-camera-service-by-codex_src) $(iv-system-manager_src) $(uvc-mjpeg-bridge_src) $(test-venccap-rtsp-loop-record-multilane_src)
COMPONENT_OBJ := $(COMPONENT_SRC:.c=.o)

COMPONENT_INC += -I../include -I../amba_gst_helper/include $(EXTERN_LIB_GST_INC) $(EXTERN_LIB_GST_PLUGIN_BASE_INC) $(EXTERN_LIB_GST_RTSP_INC)
# Add libsoup include path if available
# Note: img_flow_api.h is provided by ambaimg-header package, no need for explicit -I path

ifeq ($(strip $(EXTERN_LIB_GST_INC)$(EXTERN_LIB_GST_PLUGIN_BASE_INC)$(EXTERN_LIB_GST_RTSP_INC)),)
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/include/gstreamer-1.0
endif

COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/include/libsoup-2.4
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/include/glib-2.0
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/lib64/glib-2.0/include
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/include/ambvideo-header
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/include/generic-header
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/include
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/include/board
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/include/ambaimg-header
COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/config

EXECUTABLE_FILES := test-venccap-rtsp-loop-record test-venccap-rtsp-loop-record-multilane test-vod-rtsp test-uri-dec-inference test-multi-ai-process test-camera-service test-camera-service-by-codex iv-system-manager uvc-mjpeg-bridge


UT_LDFLAGS := $(EXTERN_LIB_GST_LIB) $(EXTERN_LIB_GST_PLUGIN_BASE_LIB) $(EXTERN_LIB_GST_RTSP_LIB)
UT_LDFLAGS += -L/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/lib -lamba_gst_helper
UT_LDFLAGS += -lgio-2.0 -lgobject-2.0 -lglib-2.0

ifneq ($(strip $(INTERNAL_LIB_DIR)),)
UT_LDFLAGS += -L$(INTERNAL_LIB_DIR)
endif

ifeq ($(strip $(EXTERN_LIB_GST_LIB)$(EXTERN_LIB_GST_PLUGIN_BASE_LIB)$(EXTERN_LIB_GST_RTSP_LIB)),)
UT_LDFLAGS += -L/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/lib64 -lgstreamer-1.0 -lgstbase-1.0 -lgstrtspserver-1.0 -lgstapp-1.0 -lgstvideo-1.0 -lgstpbutils-1.0
endif

UT_SOUP_LDFLAGS := $(UT_LDFLAGS) -L/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/lib64 -lsoup-2.4 -L/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/sysroot/usr/lib -limg_flow_cv75
UT_SYSTEM_LDFLAGS := $(UT_LDFLAGS) -L/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/lib64 -lsoup-2.4 -ljson-glib-1.0

COMPONENT_INC += -I/opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot/global-sysroot/cortex-a76/usr/include/json-glib-1.0

test-camera-service_obj := $(test-camera-service_src:.c=.o)
test-camera-service_ldflag := $(UT_SOUP_LDFLAGS) -ljson-glib-1.0 -lgio-2.0 -lgobject-2.0 -lglib-2.0

test-venccap-rtsp-loop-record_obj := $(test-venccap-rtsp-loop-record_src:.c=.o)
test-venccap-rtsp-loop-record_ldflag := $(UT_LDFLAGS)

test-venccap-rtsp-loop-record-multilane_obj := $(test-venccap-rtsp-loop-record-multilane_src:.c=.o)
test-venccap-rtsp-loop-record-multilane_ldflag := $(UT_LDFLAGS)

test-vod-rtsp_obj := $(test-vod-rtsp_src:.c=.o)
test-vod-rtsp_ldflag := $(UT_LDFLAGS)

test-uri-dec-inference_obj := $(test-uri-dec-inference_src:.c=.o)
test-uri-dec-inference_ldflag := $(UT_LDFLAGS)

test-multi-ai-process_obj := $(test-multi-ai-process_src:.c=.o)
test-multi-ai-process_ldflag := $(UT_LDFLAGS)

test-camera-service-by-codex_obj := $(test-camera-service-by-codex_src:.c=.o)
test-camera-service-by-codex_ldflag := $(UT_SOUP_LDFLAGS)

iv-system-manager_obj := $(iv-system-manager_src:.c=.o)
iv-system-manager_ldflag := $(UT_SYSTEM_LDFLAGS)

uvc-mjpeg-bridge_obj := $(uvc-mjpeg-bridge_src:.c=.o)
uvc-mjpeg-bridge_ldflag := $(UT_LDFLAGS)

.INTERMEDIATE: $(COMPONENT_OBJ)
.SECONDEXPANSION:
.PHONY: all clean

all: $(EXECUTABLE_FILES)

# Generic link rule for each executable target defined above.
$(EXECUTABLE_FILES): %: $$($$@_obj)
	$(CC) $(LDFLAGS) -o $@ $^ $($@_ldflag)

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(COMPONENT_INC) -c $< -o $@

clean:
	rm -f $(COMPONENT_OBJ) $(EXECUTABLE_FILES)
