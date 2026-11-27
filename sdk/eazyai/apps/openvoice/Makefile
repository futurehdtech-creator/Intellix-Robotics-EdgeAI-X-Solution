CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGET        := test_openvoice

LOCAL_SRCS          := test_openvoice.cpp
LOCAL_SRCS          += $(LOCAL_PATH)/../../inference/src/openvoice/ea_openvoice_inf.c
LOCAL_SRCS          += $(shell find $(LOCAL_PATH)/../../io/src -type f -name "*.c")
LOCAL_SRCS          += $(shell find $(LOCAL_PATH)/../../io/src -type f -name "*.cpp")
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

COMMON_CFLAGS       := $(SYSROOT_CFLAGS) \
                       -pthread \
                       -DAMBA_AMYOC_BUILD \
                       -DAMBA_SOC_N1 \
                       -D_GLIBCXX_USE_PTHREAD_COND_CLOCKWAIT=0 \
                       -I$(SYSROOT)/usr/include/ambcavalry-header \
                       -I$(SYSROOT)/usr/include/opencv4 \
                       -I$(SYSROOT_ALT)/usr/include \
                       -I$(SYSROOT_ALT)/usr/include/ambcavalry-header \
                       -I$(SYSROOT_ALT)/usr/include/generic-header \
                       -I$(SYSROOT_ALT)/usr/include/ambvideo-header \
                       -I$(SYSROOT_ALT)/usr/include/board \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                        -I$(LOCAL_PATH)/../../inference/inc \
                       -I$(LOCAL_PATH)/../../io/inc \
                       -I$(LOCAL_PATH)/../../io/src \
                       -I./

COMMON_LDFLAGS      := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,--unresolved-symbols=ignore-in-object-files \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils \
                       -lopencv_core -lopencv_imgproc -lopencv_imgcodecs \
                       -lsndfile \
                       -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc -pthread

#############################################################################################################

default:            all
all: $(LOCAL_TARGET)

%.o: %.c
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

%.o: %.cpp
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

$(LOCAL_TARGET): $(LOCAL_OBJS)
					$(CXX) -o $(LOCAL_TARGET) $(LOCAL_OBJS) $(COMMON_LDFLAGS)

install:
					mkdir -p $(DESTDIR)$(BIN_DIR)
					install -s -m0755 $(LOCAL_TARGET)  $(DESTDIR)$(BIN_DIR)

clean:
					rm -f $(LOCAL_TARGET)  $(LOCAL_OBJS)

.PHONY:             all clean