###########################################################
## History:
##    2022/08/29 - [Qiangqiang Zhang] Create
##    2023/11/13 - [Du You] Modify
##
## Copyright (c) 2023 Ambarella International LP
##
## This file and its contents ("Software") are protected by intellectual
## property rights including, without limitation, U.S. and/or foreign
## copyrights. This Software is also the confidential and proprietary
## information of Ambarella International LP and its licensors. You may not use, reproduce,
## disclose, distribute, modify, or otherwise prepare derivative works of this
## Software or any portion thereof except pursuant to a signed license agreement
## or nondisclosure agreement with Ambarella International LP or its authorized affiliates.
## In the absence of such an agreement, you agree to promptly notify and return
## this Software to Ambarella International LP
##
## THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
## INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF NON-INFRINGEMENT,
## MERCHANTABILITY, AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
## IN NO EVENT SHALL AMBARELLA INTERNATIONAL LP OR ITS AFFILIATES BE LIABLE FOR ANY DIRECT,
## INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
## (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
## LOSS OF USE, DATA, OR PROFITS; COMPUTER FAILURE OR MALFUNCTION; OR BUSINESS
## INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
## CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
## ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
## POSSIBILITY OF SUCH DAMAGE.
###########################################################

#DEPS(amba.mk) eazyai-unit-test(jobserver): nokconfig AMBA_SOC!=s6lm &&?generic-header board &&?ambvideo-header \
	&&??libeazyai &&??libeazyai-accl &&??libeazyai-comm &&??libeazyai-utils &&??libeazyai-draw \
	&&??libeazyai-arm-postprocess &&?ambcavalry-header &&??libcavalrymem &&??libvproc &&??prebuild-opencv &&??prebuild-openssl
#DEPS(nn_arm_task.mk) libeazyai-arm-postprocess(jobserver): AMBA_SOC!=s6lm \
	&&?generic-header &&?ambvideo-header board \
	&&??libeazyai &&??libeazyai-utils &&??||prebuild-lua &&??prebuild-opencv &&??prebuild-eigen &&??libeazyai-postprocess &&??prebuild-openssl
#DEPS(eazyai_video.mk) eazyai-video(jobserver): nokconfig
#DEPS(cnngui.mk) cnngui(jobserver): nokconfig

PACKAGE_NAME = eazyai-unit-test
PACKAGE_DEPS = generic-header board ambvideo-header libeazyai libeazyai-accl libeazyai-comm libeazyai-utils \
	libeazyai-draw libeazyai-arm-postprocess ambcavalry-header libcavalrymem libvproc libnnctrl opencv4 openssl

BOARD_CONFIG ?= $(ENV_DEP_ROOT)/usr/include/board/board_config
include $(BOARD_CONFIG)

.PHONY: all clean install

all:

include $(ENV_MAKE_DIR)/inc.app.mk

### For test_eazyai
test_eazyai-srcs := test_eazyai.c \
	nn_input/nn_input.c \
	nn_preprocess/nn_preprocess.c \
	nn_inference/nn_inference.c \
	nn_postprocess/nn_postprocess.c \
	nn_show_results/nn_show_results.c \
	utils/file_parser.c \
	utils/params_parser.c \
	utils/test_eazyai_params.c \
	utils/utils.c

test_eazyai-ldflags = -lpthread -lm -leazyai -leazyai_utils -leazyai_comm -leazyai_arm_postprocess

test_eazyai-cflags = -Inn_input -Inn_preprocess -Inn_inference -Inn_postprocess -Inn_show_results -Inn_arm_task -Iutils -I.
$(call set_flags,CFLAGS,$(test_eazyai-srcs),$(test_eazyai-cflags))

$(eval $(call add-bin-build,test_eazyai,$(test_eazyai-srcs),$(test_eazyai-ldflags)))

# The prefix is /usr/share
INSTALL_DATAS_lua = resource/lua/*.lua /ambarella/eazyai/lua


### For test_eazyai_display
test_eazyai_display-srcs := test_eazyai_display.c

test_eazyai_display-ldflags = -leazyai -leazyai_utils

$(eval $(call add-bin-build,test_eazyai_display,$(test_eazyai_display-srcs),$(test_eazyai_display-ldflags)))

### For test_eazyai_nn_stress
test_eazyai_nn_stress-srcs := test_eazyai_nn_stress.cpp

test_eazyai_nn_stress-ldflags  := -lpthread -leazyai

$(call set_flags,CFLAGS,$(test_eazyai_nn_stress-srcs),$(test_eazyai_nn_stress-cflags))
$(eval $(call add-bin-build,test_eazyai_nn_stress,$(test_eazyai_nn_stress-srcs),$(test_eazyai_nn_stress-ldflags)))

### For test_api_eazyai_core
test_api_eazyai_core-srcs := api_test/test_api_eazyai_core.cpp \
	api_test/case_ea_env.cpp \
	api_test/case_ea_img_resource.cpp \
	api_test/case_ea_net.cpp \
	api_test/case_ea_osd.cpp \
	api_test/case_ea_preprocess.cpp \
	api_test/case_ea_tensor.cpp

test_api_eazyai_core-ldflags = -lm -lpthread -leazyai -leazyai_utils -lcavalry_mem -lvproc -lnnctrl -lopencv_core -lopencv_imgproc -lopencv_imgcodecs

test_api_eazyai_core-cflags = -Iapi_test
$(call set_flags,CFLAGS,$(test_api_eazyai_core-srcs),$(test_api_eazyai_core-cflags))

$(eval $(call add-bin-build,test_api_eazyai_core,$(test_api_eazyai_core-srcs),$(test_api_eazyai_core-ldflags)))


### For test_api_eazyai_draw
test_api_eazyai_draw-srcs := api_test/test_api_eazyai_draw.c

test_api_eazyai_draw-ldflags = -leazyai -leazyai_draw

test_api_eazyai_draw-cflags = -Iapi_test
$(call set_flags,CFLAGS,$(test_api_eazyai_draw-srcs),$(test_api_eazyai_draw-cflags))

$(eval $(call add-bin-build,test_api_eazyai_draw,$(test_api_eazyai_draw-srcs),$(test_api_eazyai_draw-ldflags)))

### For test_ea_orb_extractor
test_ea_orb_extractor-srcs := accl/test_ea_orb_extractor.cpp

test_ea_orb_extractor-ldflags = -lm -leazyai -leazyai_accl -leazyai_utils -lcavalry_mem -lvproc -lopencv_core -lopencv_imgproc -lopencv_imgcodecs -lopencv_features2d

test_ea_orb_extractor-cflags =
$(call set_flags,CFLAGS,$(test_ea_orb_extractor-srcs),$(test_ea_orb_extractor-cflags))

$(eval $(call add-bin-build,test_ea_orb_extractor,$(test_ea_orb_extractor-srcs),$(test_ea_orb_extractor-ldflags)))

### For test_ea_socket_send
test_ea_socket_send-srcs := comm/test_ea_socket_send.cpp

test_ea_socket_send-ldflags = -lm -lcrypto -leazyai -leazyai_comm
test_ea_socket_send-cflags =
$(call set_flags,CFLAGS,$(test_ea_socket_send-srcs),$(test_ea_socket_send-cflags))

$(eval $(call add-bin-build,test_ea_socket_send,$(test_ea_socket_send-srcs),$(test_ea_socket_send-ldflags)))

### For test_ea_socket_recv
test_ea_socket_recv-srcs := comm/test_ea_socket_recv.cpp

test_ea_socket_recv-ldflags = -lm -lcrypto -leazyai -leazyai_comm

test_ea_socket_recv-cflags =
$(call set_flags,CFLAGS,$(test_ea_socket_recv-srcs),$(test_ea_socket_recv-cflags))

$(eval $(call add-bin-build,test_ea_socket_recv,$(test_ea_socket_recv-srcs),$(test_ea_socket_recv-ldflags)))

### For test_ea_topic
test_ea_topic-srcs := comm/test_ea_topic.cpp

test_ea_topic-ldflags = -lm -leazyai -leazyai_comm -leazyai_utils -lcavalry_mem -lvproc -lopencv_core -lopencv_imgproc -lopencv_imgcodecs

test_ea_topic-cflags =
$(call set_flags,CFLAGS,$(test_ea_topic-srcs),$(test_ea_topic-cflags))

$(eval $(call add-bin-build,test_ea_topic,$(test_ea_topic-srcs),$(test_ea_topic-ldflags)))

### For comm unit_test test_ea_service_server
test_ea_service_server-srcs := comm/test_ea_service_server.cpp

test_ea_service_server-ldflags = -lm -leazyai -leazyai_comm

test_ea_service_server-cflags =
$(call set_flags,CFLAGS,$(test_ea_service_server-srcs),$(test_ea_service_server-cflags))

$(eval $(call add-bin-build,test_ea_service_server,$(test_ea_service_server-srcs),$(test_ea_service_server-ldflags)))

### For comm unit_test test_ea_service_client
test_ea_service_client-srcs := comm/test_ea_service_client.cpp

test_ea_service_client-ldflags = -lm -leazyai -leazyai_comm

test_ea_service_client-cflags =
$(call set_flags,CFLAGS,$(test_ea_service_client-srcs),$(test_ea_service_client-cflags))

$(eval $(call add-bin-build,test_ea_service_client,$(test_ea_service_client-srcs),$(test_ea_service_client-ldflags)))

### For test_ea_server
test_ea_server-srcs := test_eazyai_server.cpp

test_ea_server-ldflags = -lm -leazyai -leazyai_comm -leazyai_utils

test_ea_server-cflags = -I inc
$(call set_flags,CFLAGS,$(test_ea_server-srcs),$(test_ea_server-cflags))

$(eval $(call add-bin-build,test_ea_server,$(test_ea_server-srcs),$(test_ea_server-ldflags)))

### For test_ea_client
test_ea_client-srcs := test_eazyai_client.cpp

test_ea_client-ldflags = -lm -leazyai -leazyai_comm

test_ea_client-cflags = -I inc
$(call set_flags,CFLAGS,$(test_ea_client-srcs),$(test_ea_client-cflags))

$(eval $(call add-bin-build,test_ea_client,$(test_ea_client-srcs),$(test_ea_client-ldflags)))

# for api_script
API_TEST_SCRIPT = api_test/script/test_api_eazyai_core_all.sh api_test/script/test_api_eazyai_core_upgrade_cavalry_bin.sh
API_TEST_SCRIPT_OBJ_PATH = $(OUT_PATH)/api_test/script
API_TEST_SCRIPT_OBJ_PATH_SRCS = $(patsubst %,$(OUT_PATH)/%, $(API_TEST_SCRIPT))

# object -> sysroot
INSTALL_BINARIES += $(API_TEST_SCRIPT_OBJ_PATH_SRCS)


ifneq ($(BIN_TARGETS), )
all: $(BIN_TARGETS)
	@mkdir -p $(API_TEST_SCRIPT_OBJ_PATH)
	@cp -drfp $(API_TEST_SCRIPT) $(API_TEST_SCRIPT_OBJ_PATH)
	@chmod +x $(API_TEST_SCRIPT_OBJ_PATH_SRCS)
	@echo "Build $(PACKAGE_NAME) Done."

clean: clean_objs
	@-rm -f $(BIN_TARGETS)
	@echo "Clean $(PACKAGE_NAME) Done."

install: install_bins install_datas_lua

%: $(OUT_PATH)/%
	@echo "Build $@ Done."
else

clean: clean_objs
	@echo "Clean $(PACKAGE_NAME) Done."

install:
	@
endif
