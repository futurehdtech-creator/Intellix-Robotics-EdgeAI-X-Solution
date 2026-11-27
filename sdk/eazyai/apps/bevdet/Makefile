CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGET        := test_bevdet

LOCAL_SRCS          := test_bevdet.c \
                       src/bevdet_get_lua_cfg.c \
                       src/bevdet_prepare_data.cpp \
                       src/bevdet_draw.cpp \
                       /home/ant/toolchain/eazyai/inference/src/bevdet/ea_bevdet_inf.c \
                       /home/ant/toolchain/eazyai/inference/src/bevdet/bevdet_inf_arm.c \
                       /home/ant/toolchain/eazyai/inference/src/bevdet/bevdet_inf_cvflow.c \
                       utils/vout_fb.c
LOCAL_OBJS          := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(LOCAL_SRCS)))

# Cross toolchain
CROSS_COMPILE       ?= /opt/cortex-a76-2023.04-gcc12.2-linux5.15/bin/aarch64-linux-gnu-
SYSROOT_BASE        ?= /opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/sysroot
SYSROOT             ?= $(SYSROOT_BASE)/global-sysroot/cortex-a76
SYSROOT_LIBC        ?= /opt/cortex-a76-2023.04-gcc12.2-linux5.15/aarch64-linux-gnu/libc
SYSROOT_ALT         ?= $(SYSROOT_BASE)/sysroot
LIB_DIRS            ?= $(SYSROOT)/lib64 \
                       $(SYSROOT)/lib \
                       $(SYSROOT)/usr/lib64 \
                       $(SYSROOT)/usr/lib \
                       $(SYSROOT_ALT)/usr/lib \
                       $(SYSROOT_LIBC)/usr/lib \
                       $(SYSROOT_LIBC)/lib
RPATH_LINK_DIRS     ?= $(LIB_DIRS)
RPATH_LINK_FLAG     := -Wl,-rpath-link=

CC                  := $(CROSS_COMPILE)gcc
CXX                 := $(CROSS_COMPILE)g++

HDF5_LDFLAGS        ?= -Wl,-l:libhdf5.so.200 -Wl,-l:libhdf5_hl.so.200
LIBGCC_S_LDFLAGS    ?= -Wl,-l:libgcc_s.so.1
LIBSTDCPP_SO        ?= -Wl,-l:libstdc++.so.6

# Common flags
SYSROOT_CFLAGS      := --sysroot=$(SYSROOT)
SYSROOT_LDFLAGS     := --sysroot=$(SYSROOT)

LOCAL_CFLAGS        := $(SYSROOT_CFLAGS) \
                       -I$(SYSROOT)/usr/include/ambcavalry-header \
                       -I$(SYSROOT)/usr/include/opencv4 \
                       -I$(SYSROOT)/usr/include/eigen3 \
                       -I$(SYSROOT_ALT)/usr/include \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-comm \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-accl \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-postprocess \
                       -I/home/ant/toolchain/eazyai/inference/inc \
                       -I./ -I./src/ -I./utils/

LOCAL_LDFLAGS       := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       $(LIBGCC_S_LDFLAGS) \
                       $(LIBSTDCPP_SO) \
                       -leazyai -leazyai_utils -leazyai_comm -leazyai_accl -leazyai_postprocess -leazyai_draw \
                       -lnnctrl -lvproc -lcavalry_mem \
                       -lopencv_gapi -lopencv_stitching -lopencv_alphamat -lopencv_aruco -lopencv_bgsegm \
                       -lopencv_bioinspired -lopencv_ccalib -lopencv_dnn_objdetect -lopencv_dnn_superres \
                       -lopencv_dpm -lopencv_face -lopencv_freetype -lopencv_fuzzy -lopencv_hdf -lopencv_hfs \
                       -lopencv_img_hash -lopencv_intensity_transform -lopencv_line_descriptor -lopencv_mcc \
                       -lopencv_quality -lopencv_rapid -lopencv_reg -lopencv_rgbd -lopencv_saliency -lopencv_shape \
                       -lopencv_stereo -lopencv_structured_light -lopencv_phase_unwrapping -lopencv_superres \
                       -lopencv_optflow -lopencv_surface_matching -lopencv_tracking -lopencv_highgui \
                       -lopencv_datasets -lopencv_text -lopencv_plot -lopencv_ml -lopencv_videostab \
                       -lopencv_videoio -lopencv_wechat_qrcode -lopencv_ximgproc -lopencv_video \
                       -lopencv_xobjdetect -lopencv_objdetect -lopencv_calib3d -lopencv_imgcodecs \
                       -lopencv_features2d -lopencv_dnn -lopencv_flann -lopencv_xphoto -lopencv_photo \
                       -lopencv_imgproc -lopencv_core \
                       $(HDF5_LDFLAGS) \
                       -lprotobuf -ltbb -lpng16 -ljpeg -lfreetype -lharfbuzz -lz \
                       -llua -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc

#############################################################################################################

default:            all
all: $(LOCAL_TARGET)

%.o: %.c
					$(CXX) $(LOCAL_CFLAGS) -c $< -o $@

%.o: %.cpp
					$(CXX) $(LOCAL_CFLAGS) -c $< -o $@

$(LOCAL_TARGET): $(LOCAL_OBJS)
					$(CXX) -o $(LOCAL_TARGET) $(LOCAL_OBJS) $(LOCAL_LDFLAGS)

install:
					mkdir -p $(DESTDIR)$(BIN_DIR)
					install -s -m0755 $(LOCAL_TARGET)  $(DESTDIR)$(BIN_DIR)

clean:
					rm -f $(LOCAL_TARGET)  $(LOCAL_OBJS)

.PHONY:             all clean