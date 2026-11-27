CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGET        := test_clipseg

LOCAL_SRCS          := test_clipseg.cpp \
                       tokenizer/src/clipseg_tokenizer.cpp \
                       /home/ant/toolchain/eazyai/inference/src/clipseg/ea_clipseg_inf.c \
                       /home/ant/toolchain/eazyai/inference/src/clip/ea_clip_inf.c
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
                       -I$(SYSROOT)/usr/include/ambcavalry-header \
                       -I$(SYSROOT)/usr/include/opencv4 \
                       -I$(SYSROOT_ALT)/usr/include \
                       -I$(SYSROOT_ALT)/usr/include/generic-header \
                       -I$(SYSROOT_ALT)/usr/include/ambvideo-header \
                       -I$(SYSROOT_ALT)/usr/include/board \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-comm \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-accl \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-postprocess \
                       -I/home/ant/toolchain/eazyai/inference/inc \
                       -I$(SYSROOT)/usr/include/tokenizers \
                       -I./tokenizer/inc \
                       -I./ -I./src/

LOCAL_LDFLAGS       := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils \
                       -lopencv_core -lopencv_imgproc -lopencv_imgcodecs \
                       -ltokenizers-cpp \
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