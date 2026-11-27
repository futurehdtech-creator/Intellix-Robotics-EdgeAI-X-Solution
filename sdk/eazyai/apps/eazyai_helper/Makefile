CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGETS       := test_eazyai_helper eazyai_helper

TEST_EAZYAI_HELPER_SRCS := test_eazyai_helper.cpp \
                          src/text_generation.cpp \
                          src/decoder_layers.cpp
TEST_EAZYAI_HELPER_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_EAZYAI_HELPER_SRCS)))

EAZYAI_HELPER_SRCS := eazyai_helper_main.cpp \
                      src/text_generation.cpp \
                      src/decoder_layers.cpp \
                      src/eazyai_helper_json_parse.cpp \
                      src/eazyai_helper_socket.cpp
EAZYAI_HELPER_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(EAZYAI_HELPER_SRCS)))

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
                       -I$(SYSROOT_ALT)/usr/include \
                       -I$(SYSROOT_ALT)/usr/include/generic-header \
                       -I$(SYSROOT_ALT)/usr/include/board \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                       -I$(SYSROOT)/usr/include/tokenizers \
                       -I$(SYSROOT)/usr/include/editline \
                       -I$(SYSROOT)/usr/include/cjson \
                       -I./inc

COMMON_LDFLAGS      := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,--unresolved-symbols=ignore-in-object-files \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils \
                       -ltokenizers-cpp \
                       -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc -pthread

TEST_EAZYAI_HELPER_LDFLAGS := $(COMMON_LDFLAGS) -ledit
EAZYAI_HELPER_LDFLAGS      := $(COMMON_LDFLAGS) -lcjson

#############################################################################################################

default:            all
all: $(LOCAL_TARGETS)

%.o: %.c
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

%.o: %.cpp
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

test_eazyai_helper: $(TEST_EAZYAI_HELPER_OBJS)
					$(CXX) -o $@ $(TEST_EAZYAI_HELPER_OBJS) $(TEST_EAZYAI_HELPER_LDFLAGS)

eazyai_helper: $(EAZYAI_HELPER_OBJS)
					$(CXX) -o $@ $(EAZYAI_HELPER_OBJS) $(EAZYAI_HELPER_LDFLAGS)

install:
					mkdir -p $(DESTDIR)$(BIN_DIR)
					install -s -m0755 $(LOCAL_TARGETS)  $(DESTDIR)$(BIN_DIR)

clean:
					rm -f $(LOCAL_TARGETS) $(TEST_EAZYAI_HELPER_OBJS) $(EAZYAI_HELPER_OBJS)

.PHONY:             all clean