CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGETS       := test_florence2 florence2d

TEST_FLORENCE2_SRCS := test_florence2.cpp \
                       src/text_generation.cpp \
                       src/decoder_layers.cpp \
                       src/postproc_florence2.cpp
TEST_FLORENCE2_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_FLORENCE2_SRCS)))

FLORENCE2D_SRCS     := florence2d_main.cpp \
                       src/causal_lm.cpp \
                       src/decoder_layers.cpp \
                       src/postproc_florence2.cpp \
                       json/src/florence2_json.cpp \
                       socket/src/florence2_socket.cpp
FLORENCE2D_OBJS     := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(FLORENCE2D_SRCS)))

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
                       -D_GLIBCXX_USE_PTHREAD_COND_CLOCKWAIT=0 \
                       -I$(SYSROOT)/usr/include/ambcavalry-header \
                       -I$(SYSROOT)/usr/include/opencv4 \
                       -I$(SYSROOT_ALT)/usr/include \
                       -I$(SYSROOT_ALT)/usr/include/generic-header \
                       -I$(SYSROOT_ALT)/usr/include/ambvideo-header \
                       -I$(SYSROOT_ALT)/usr/include/board \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                       -I$(SYSROOT)/usr/include/tokenizers \
                       -I$(SYSROOT)/usr/include/cjson \
                       -I./inc -I./json/inc -I./socket/inc

COMMON_LDFLAGS      := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,--unresolved-symbols=ignore-in-object-files \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils \
                       -lcavalry_mem -lnnctrl \
                       -lopencv_core -lopencv_imgproc -lopencv_imgcodecs \
                       -ltokenizers-cpp \
                       -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc -pthread

TEST_FLORENCE2_LDFLAGS := $(COMMON_LDFLAGS)
FLORENCE2D_LDFLAGS      := $(COMMON_LDFLAGS) -lcjson

#############################################################################################################

default:            all
all: $(LOCAL_TARGETS)

%.o: %.c
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

%.o: %.cpp
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

test_florence2: $(TEST_FLORENCE2_OBJS)
					$(CXX) -o $@ $(TEST_FLORENCE2_OBJS) $(TEST_FLORENCE2_LDFLAGS)

florence2d: $(FLORENCE2D_OBJS)
					$(CXX) -o $@ $(FLORENCE2D_OBJS) $(FLORENCE2D_LDFLAGS)

install:
					mkdir -p $(DESTDIR)$(BIN_DIR)
					install -s -m0755 $(LOCAL_TARGETS)  $(DESTDIR)$(BIN_DIR)

clean:
					rm -f $(LOCAL_TARGETS) $(TEST_FLORENCE2_OBJS) $(FLORENCE2D_OBJS)

.PHONY:             all clean