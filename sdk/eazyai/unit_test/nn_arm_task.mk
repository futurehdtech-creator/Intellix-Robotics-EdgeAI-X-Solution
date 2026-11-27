###########################################################
## History:
##    2022/08/29 - [Qiangqiang Zhang] Create
##
## Copyright (c) 2022 Ambarella International LP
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


PACKAGE_NAME = libeazyai-arm-postprocess
PACKAGE_DEPS = generic-header ambvideo-header board libeazyai libeazyai-utils lua opencv4 eigen3 libeazyai-postprocess

BOARD_CONFIG ?= $(ENV_DEP_ROOT)/usr/include/board/board_config
include $(BOARD_CONFIG)

.PHONY: all clean install

all:
	@echo "Build $(PACKAGE_NAME) Done."

STRICT = n
include $(ENV_MAKE_DIR)/inc.app.mk


NN_ARM_VER_PREFIX = NN_ARM_VERSION
NN_ARM_VERSION_FILE = nn_arm_task/nn_arm.h
NN_ARM_SO_VER_MAJOR  := $(shell awk '/define $(NN_ARM_VER_PREFIX)_MAJOR/{print $$3}' $(NN_ARM_VERSION_FILE))
NN_ARM_SO_VER_MINOR  := $(shell awk '/define $(NN_ARM_VER_PREFIX)_MINOR/{print $$3}' $(NN_ARM_VERSION_FILE))
NN_ARM_SO_VER_PATCH  := $(shell awk '/define $(NN_ARM_VER_PREFIX)_PATCH/{print $$3}' $(NN_ARM_VERSION_FILE))

libso_eazyai_arm_postprocess = libeazyai_arm_postprocess.so $(NN_ARM_SO_VER_MAJOR) $(NN_ARM_SO_VER_MINOR) $(NN_ARM_SO_VER_PATCH)
INSTALL_HEADERS = nn_arm_task/nn_arm.h

libeazyai_arm_postprocess-srcs	= nn_arm_task/nn_arm.c \
	nn_arm_task/common/nn_lua.c \
	nn_arm_task/common/nn_arm_show_result.cpp \
	nn_arm_task/save_cvflow_out_to_file/save_cvflow_out_to_file.c

libeazyai_arm_postprocess-ldflags := -lpthread -lm -llua -leazyai -leazyai_utils -lopencv_core -lopencv_imgproc -lopencv_imgcodecs -leazyai_postprocess

libeazyai_arm_postprocess-cflags = -Wall -O3 -fvisibility=hidden \
	-Inn_arm_task -Inn_arm_task/common \
	-Inn_arm_task/save_cvflow_out_to_file


### Network related, users may add their own
ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV6), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolov6/yolov6.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolov6
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_DET), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolov8/yolov8_det.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolov8
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV8_SEG), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolov8/yolov8_seg.cpp
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolov8
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV10), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolov10/yolov10.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolov10
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLO11_DET), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolo11/yolo11_det.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolo11
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLO11_SEG), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolo11/yolo11_seg.cpp
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolo11
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEEPLABV3), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/deeplabv3/deeplabv3.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/deeplabv3
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_CENTERNET), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/centernet/centernet.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/centernet
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOX), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolox/yolox.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolox
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RETINAFACE), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/face/retinaface/retinaface.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/face/retinaface
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_LFFD), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/face/lffd/lffd.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/face/lffd
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FGFD), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/face/fd_blur/fgfd.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/face/fd_blur
endif

# Merge yolov5 and yolov3
ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV3), y)
EAZYAI_NN_ARM_TASK_YOLO_DET_COMMON	:= y
else ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOV5), y)
EAZYAI_NN_ARM_TASK_YOLO_DET_COMMON	:= y
else
EAZYAI_NN_ARM_TASK_YOLO_DET_COMMON	:=
endif
ifeq ($(EAZYAI_NN_ARM_TASK_YOLO_DET_COMMON), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolo_det_common/yolo_det_common.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolo_det_common
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_SSD), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/ssd/ssd.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/ssd
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_MOBILENETV2_NV12), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/mobilenetv2_nv12/mobilenetv2_nv12.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/mobilenetv2_nv12
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_OPENNET), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/opennet/opennet.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/opennet
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_HFNET), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/hfnet/hfnet.cpp
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/hfnet
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_BISENET), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/bisenet/bisenet.cpp
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/bisenet
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_DEPTH_ANYTHING), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/depth_anything/depth_anything.cpp
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/depth_anything
libeazyai_arm_postprocess-ldflags	+= -lopencv_objdetect
endif # BUILD_CONFIG_NN_ARM_TASK_DEPTH_ANYTHING

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FAIRMOT), y)

libeazyai_arm_postprocess-srcs	+= nn_arm_task/fairmot/fairmot.cpp \
	$(wildcard nn_arm_task/fairmot/multi_tracking/*/*.c) \
	$(wildcard nn_arm_task/fairmot/multi_tracking/*/*.cpp)

libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/fairmot -Inn_arm_task/fairmot/multi_tracking/inc \
	-Inn_arm_task/fairmot/multi_tracking/thirdparty
endif   # BUILD_CONFIG_NN_ARM_TASK_FAIRMOT

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_QRCODE), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/qrcode/qrcode.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/qrcode
libeazyai_arm_postprocess-ldflags	+= -lopencv_objdetect
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_YOLOP), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/yolop/yolop.cpp
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/yolop
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_U2NET), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/u2net/u2net.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/u2net
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_FASTSAM), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/fastsam/fastsam.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/fastsam
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_CLASSIFICATION), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/classification/classification.cpp
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/classification
endif

ifeq ($(BUILD_AMBARELLA_CONFIG_EAZYAI_NN_ARM_TASK_RT_DETR), y)
libeazyai_arm_postprocess-srcs	+= nn_arm_task/rt_detr/rt_detr.c
libeazyai_arm_postprocess-cflags	+= -Inn_arm_task/rt_detr
endif

$(call set_flags,CFLAGS,$(libeazyai_arm_postprocess-srcs),$(libeazyai_arm_postprocess-cflags))
$(eval $(call add-libso-build,$(libso_eazyai_arm_postprocess),$(libeazyai_arm_postprocess-srcs),$(libeazyai_arm_postprocess-ldflags)))


ifneq ($(LIB_TARGETS), )
all: $(LIB_TARGETS)

clean: clean_objs
	@-rm -f $(LIB_TARGETS)
	@echo "Clean $(PACKAGE_NAME) Done."

install: install_libs install_hdrs

%: $(OUT_PATH)/%
	@echo "Build $@ Done."
else

clean: clean_objs
	@echo "Clean $(PACKAGE_NAME) Done."

install:
	@
endif

