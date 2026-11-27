###########################################################
## History:
##    2025/11/26 [Yang Yu] - Created
##
## Copyright (c) 2025 Ambarella International LP
##
## This library is free software; you can redistribute it and/or
## modify it under the terms of the GNU Library General Public
## License as published by the Free Software Foundation; either
## version 2 of the License, or (at your option) any later version.
##
## This library is distributed in the hope that it will be useful,
## but WITHOUT ANY WARRANTY; without even the implied warranty of
## MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
## Library General Public License for more details.
##
## You should have received a copy of the GNU Library General Public
## License along with this library; if not, write to the
## Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
## Boston, MA 02110-1301, USA.
##
###########################################################

#DEPS(amba.mk) amba-gst-helper-test(jobserver): unselect libamba-gst-helper

PACKAGE_NAME = amba-gst-helper-test
PACKAGE_DEPS = generic-header ambvideo-header lua ambaimg-header libimgflow libeazy-dds

PACKAGE_DEPS += libamba-gst-helper

.PHONY: all clean install

all:
	@echo "Build $(PACKAGE_NAME) Done."


include $(ENV_MAKE_DIR)/inc.app.mk

test-venccap-rtsp-loop-record-srcs = test_venccap_rtsp_loop_record.c
test-vod-rtsp-srcs = test_vod_rtsp.c
test-uri-dec-inference-srcs = test_uri_dec_inference.c
test-multi-ai-process-srcs = test_multi_ai_process.c
test-camera-service-srcs = test_camera_service.c camera_config.c
test-camera-service-by-codex-srcs = test_camera_service_by_codex.c camera_config.c
iv-system-manager-srcs = iv_system_manager.c iv_system_misc.c camera_config.c
uvc-mjpeg-bridge-srcs = uvc_mjpeg_bridge.c

## general flags
ambagsthelpertest-cflags := -O3 -Wall -I../include
ambagsthelpertest-ldflags += -lpthread -lrt -lm -lgstapp-1.0

ifeq ($(ENV_BUILD_MODE), yocto)
ambagsthelpertest-cflags += -I $(ENV_DEP_ROOT)/usr/include/gstreamer-1.0
ambagsthelpertest-cflags += -I $(ENV_DEP_ROOT)/usr/include/glib-2.0 -I $(ENV_DEP_ROOT)/usr/include/gio-unix-2.0
ambagsthelpertest-cflags += -I $(ENV_DEP_ROOT)/usr/lib/glib-2.0/include
ambagsthelpertest-ldflags += -L $(ENV_DEP_ROOT)/usr/lib/gstreamer-1.0
else
ambagsthelpertest-cflags += -I $(ENV_GLO_SYSROOT_DIR)/usr/include/gstreamer-1.0
ambagsthelpertest-cflags += -I $(ENV_GLO_SYSROOT_DIR)/usr/include/glib-2.0 -I $(ENV_GLO_SYSROOT_DIR)/usr/include/gio-unix-2.0
ambagsthelpertest-cflags += -I $(ENV_GLO_SYSROOT_DIR)/usr/lib64/glib-2.0/include/
ambagsthelpertest-ldflags += -L $(ENV_GLO_SYSROOT_DIR)/usr/lib64/gstreamer-1.0
endif

ambagsthelpertest-ldflags += -lgobject-2.0 -lglib-2.0 -lgmodule-2.0 -lgio-2.0
ambagsthelpertest-ldflags += -lgstreamer-1.0 -lgstbase-1.0 -lgstaudio-1.0 -lgstvideo-1.0

##### rtsp related
ambagsthelpertest-rtsp-cflags := $(ambagsthelpertest-cflags)
ambagsthelpertest-rtsp-ldflags := $(ambagsthelpertest-ldflags) -lgstrtspserver-1.0

##### libsoup related (for HTTP server)
ambagsthelpertest-soup-cflags := $(ambagsthelpertest-rtsp-cflags)
ambagsthelpertest-soup-ldflags := $(ambagsthelpertest-rtsp-ldflags) -lsoup-2.4

##### system manager related (uses libsoup + json-glib)
# 说明：
# - 在 iv_system_manager.c 中我们复用了与 test_camera_service 相同的 SoupServer 机制，
#   因此这里的 system CFLAGS/LDFLAGS 需要包含 libsoup（与 ambagsthelpertest-soup-* 相同），
#   再额外叠加 json-glib 的头文件和库。
ambagsthelpertest-system-cflags := $(ambagsthelpertest-soup-cflags)
ambagsthelpertest-system-ldflags := $(ambagsthelpertest-soup-ldflags)

ifeq ($(ENV_BUILD_MODE), yocto)
ambagsthelpertest-rtsp-ldflags += -L $(ENV_DEP_ROOT)/usr/lib -lamba_gst_helper
ambagsthelpertest-soup-cflags += -I $(ENV_DEP_ROOT)/usr/include/libsoup-2.4
ambagsthelpertest-soup-ldflags += -L $(ENV_DEP_ROOT)/usr/lib -lamba_gst_helper -limg_flow_cv75
ambagsthelpertest-system-cflags += -I $(ENV_DEP_ROOT)/usr/include/json-glib-1.0
ambagsthelpertest-system-ldflags += -L $(ENV_DEP_ROOT)/usr/lib -ljson-glib-1.0
else
ambagsthelpertest-rtsp-ldflags += -L $(ENV_GLO_SYSROOT_DIR)/usr/lib64 -lamba_gst_helper
ambagsthelpertest-soup-cflags += -I $(ENV_GLO_SYSROOT_DIR)/usr/include/libsoup-2.4
ambagsthelpertest-soup-ldflags += -L $(ENV_GLO_SYSROOT_DIR)/usr/lib64 -lamba_gst_helper -limg_flow_cv75
ambagsthelpertest-system-cflags += -I $(ENV_GLO_SYSROOT_DIR)/usr/include/json-glib-1.0
ambagsthelpertest-system-ldflags += -L $(ENV_GLO_SYSROOT_DIR)/usr/lib64 -ljson-glib-1.0
endif

$(call set_flags,CFLAGS,$(test-venccap-rtsp-loop-record-srcs),$(ambagsthelpertest-rtsp-cflags))
$(eval $(call add-bin-build,test-venccap-rtsp-loop-record,$(test-venccap-rtsp-loop-record-srcs),$(ambagsthelpertest-rtsp-ldflags)))

$(call set_flags,CFLAGS,$(test-vod-rtsp-srcs),$(ambagsthelpertest-rtsp-cflags))
$(eval $(call add-bin-build,test-vod-rtsp,$(test-vod-rtsp-srcs),$(ambagsthelpertest-rtsp-ldflags)))

$(call set_flags,CFLAGS,$(test-uri-dec-inference-srcs),$(ambagsthelpertest-rtsp-cflags))
$(eval $(call add-bin-build,test-uri-dec-inference,$(test-uri-dec-inference-srcs),$(ambagsthelpertest-rtsp-ldflags)))

$(call set_flags,CFLAGS,$(test-multi-ai-process-srcs),$(ambagsthelpertest-rtsp-cflags))
$(eval $(call add-bin-build,test-multi-ai-process,$(test-multi-ai-process-srcs),$(ambagsthelpertest-rtsp-ldflags)))

$(call set_flags,CFLAGS,$(test-camera-service-srcs),$(ambagsthelpertest-soup-cflags))
$(eval $(call add-bin-build,test-camera-service,$(test-camera-service-srcs),$(ambagsthelpertest-soup-ldflags)))

$(call set_flags,CFLAGS,$(test-camera-service-by-codex-srcs),$(ambagsthelpertest-soup-cflags))
$(eval $(call add-bin-build,test-camera-service-by-codex,$(test-camera-service-by-codex-srcs),$(ambagsthelpertest-soup-ldflags)))

$(call set_flags,CFLAGS,$(iv-system-manager-srcs),$(ambagsthelpertest-soup-cflags))
$(eval $(call add-bin-build,iv-system-manager,$(iv-system-manager-srcs),$(ambagsthelpertest-soup-ldflags)))

$(call set_flags,CFLAGS,$(uvc-mjpeg-bridge-srcs),$(ambagsthelpertest-rtsp-cflags))
$(eval $(call add-bin-build,uvc-mjpeg-bridge,$(uvc-mjpeg-bridge-srcs),$(ambagsthelpertest-rtsp-ldflags)))

all: $(BIN_TARGETS)

clean: clean_objs
	@-rm -f $(BIN_TARGETS)
	@echo "Clean $(PACKAGE_NAME) Done."

install: install_bins

