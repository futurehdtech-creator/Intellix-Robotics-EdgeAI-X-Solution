CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGET        := test_bytetrack

LOCAL_SRCS          := test_bytetrack.cpp \
                       bytetrack_backbone.c \
                       multi_tracking/src/mot.cpp \
                       multi_tracking/src/multi_tracker.cpp \
                       multi_tracking/src/s_track.cpp \
                       multi_tracking/src/kalman_filter.cpp \
                       multi_tracking/src/hungarian_wrap.cpp \
                       multi_tracking/src/tracking_log.cpp \
                       multi_tracking/thirdparty/Hungarian.cpp \
                       fd/retinaface.c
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

# Common flags
SYSROOT_CFLAGS      := --sysroot=$(SYSROOT)
SYSROOT_LDFLAGS     := --sysroot=$(SYSROOT)

LOCAL_CFLAGS        := $(SYSROOT_CFLAGS) \
                       -DAMBA_AMYOC_BUILD \
                       -I$(SYSROOT)/usr/include/ambcavalry-header \
                       -I$(SYSROOT)/usr/include/eigen3 \
                       -I$(SYSROOT_ALT)/usr/include \
                       -I$(SYSROOT_ALT)/usr/include/generic-header \
                       -I$(SYSROOT_ALT)/usr/include/ambvideo-header \
                       -I$(SYSROOT_ALT)/usr/include/board \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                       -I./ -I./multi_tracking/inc -I./multi_tracking/thirdparty -I./fd

LOCAL_LDFLAGS       := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils \
                       -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc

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