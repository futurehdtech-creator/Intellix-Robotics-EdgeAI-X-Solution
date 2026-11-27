CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGETS       := test_clip_image_classification test_clip_image_retrieval \
                       test_clip_image_search test_clip_live test_clip_web_portal

TEST_CLIP_CLASS_SRCS := test_clip_image_classification.cpp tokenizer/src/clip_tokenizer.cpp
TEST_CLIP_CLASS_SRCS += $(LOCAL_PATH)/../../inference/src/clip/ea_clip_inf.c
TEST_CLIP_CLASS_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_CLIP_CLASS_SRCS)))

TEST_CLIP_RETR_SRCS := test_clip_image_retrieval.cpp tokenizer/src/clip_tokenizer.cpp
TEST_CLIP_RETR_SRCS += $(LOCAL_PATH)/../../inference/src/clip/ea_clip_inf.c
TEST_CLIP_RETR_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_CLIP_RETR_SRCS)))

TEST_CLIP_SEARCH_SRCS := test_clip_image_search.cpp
TEST_CLIP_SEARCH_SRCS += $(LOCAL_PATH)/../../inference/src/clip/ea_clip_inf.c
TEST_CLIP_SEARCH_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_CLIP_SEARCH_SRCS)))

TEST_CLIP_LIVE_SRCS := test_clip_live.cpp tokenizer/src/clip_tokenizer.cpp
TEST_CLIP_LIVE_SRCS += $(LOCAL_PATH)/../../inference/src/clip/ea_clip_inf.c
TEST_CLIP_LIVE_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_CLIP_LIVE_SRCS)))

TEST_CLIP_PORTAL_SRCS := test_clip_web_portal.cpp
TEST_CLIP_PORTAL_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_CLIP_PORTAL_SRCS)))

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
                       -I$(SYSROOT)/usr/include/tokenizers \
                       -I$(SYSROOT_ALT)/usr/include \
                       -I$(SYSROOT_ALT)/usr/include/ambcavalry-header \
                       -I$(SYSROOT_ALT)/usr/include/generic-header \
                       -I$(SYSROOT_ALT)/usr/include/ambvideo-header \
                       -I$(SYSROOT_ALT)/usr/include/board \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-postprocess \
                       -I$(SYSROOT_ALT)/usr/include/libtokenizers-cpp \
                       -I$(LOCAL_PATH)/../../inference/inc \
                       -I./tokenizer/inc \
                       -I./

COMMON_LDFLAGS      := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,--unresolved-symbols=ignore-in-object-files \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils -leazyai_postprocess \
                       -lopencv_core -lopencv_imgproc -lopencv_imgcodecs \
                       -ltokenizers-cpp \
                       -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc -pthread

PORTAL_CFLAGS       := $(SYSROOT_CFLAGS) -std=c++17 -pthread
PORTAL_LDFLAGS      := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,-l:libstdc++.so.6 \
                       -lstdc++ -lpthread -static-libgcc

#############################################################################################################

default:            all
all: $(LOCAL_TARGETS)

%.o: %.c
					$(CC) $(COMMON_CFLAGS) -c $< -o $@

%.o: %.cpp
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

test_clip_image_classification: $(TEST_CLIP_CLASS_OBJS)
					$(CXX) -o $@ $(TEST_CLIP_CLASS_OBJS) $(COMMON_LDFLAGS)

test_clip_image_retrieval: $(TEST_CLIP_RETR_OBJS)
					$(CXX) -o $@ $(TEST_CLIP_RETR_OBJS) $(COMMON_LDFLAGS)

test_clip_image_search: $(TEST_CLIP_SEARCH_OBJS)
					$(CXX) -o $@ $(TEST_CLIP_SEARCH_OBJS) $(COMMON_LDFLAGS)

test_clip_live: $(TEST_CLIP_LIVE_OBJS)
					$(CXX) -o $@ $(TEST_CLIP_LIVE_OBJS) $(COMMON_LDFLAGS)

test_clip_web_portal: $(TEST_CLIP_PORTAL_OBJS)
	$(CXX) -o $@ $(TEST_CLIP_PORTAL_OBJS) $(PORTAL_LDFLAGS)

test_clip_web_portal.o: test_clip_web_portal.cpp
	$(CXX) $(PORTAL_CFLAGS) -c $< -o $@

install:
					mkdir -p $(DESTDIR)$(BIN_DIR)
					install -s -m0755 $(LOCAL_TARGETS)  $(DESTDIR)$(BIN_DIR)

clean:
					rm -f $(LOCAL_TARGETS) \
						$(TEST_CLIP_CLASS_OBJS) \
						$(TEST_CLIP_RETR_OBJS) \
						$(TEST_CLIP_SEARCH_OBJS) \
						$(TEST_CLIP_LIVE_OBJS) \
						$(TEST_CLIP_PORTAL_OBJS)

.PHONY:             all clean