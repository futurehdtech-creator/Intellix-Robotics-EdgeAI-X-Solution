CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGETS       := test_hand_landmark test_gesture

TEST_HAND_LANDMARK_SRCS := hand_landmark/test_hand_landmark.cpp \
                           $(shell find $(LOCAL_PATH)/hand_landmark/src/ -type f -name "*.c") \
                           $(shell find $(LOCAL_PATH)/hand_landmark/src/ -type f -name "*.cpp")
TEST_HAND_LANDMARK_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_HAND_LANDMARK_SRCS)))

TEST_GESTURE_SRCS   := gesture/test_gesture.c \
                       gesture/src/hand_detection.c \
                       gesture/src/gesture_classification.c
TEST_GESTURE_OBJS   := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_GESTURE_SRCS)))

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
                        -I$(SYSROOT_ALT)/usr/include/libvproc \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                        -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                        -I./hand_landmark/include \
                        -I./hand_landmark/src \
                        -I./gesture/include

COMMON_LDFLAGS      := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,--unresolved-symbols=ignore-in-object-files \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils \
                       -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc -pthread

TEST_HAND_LANDMARK_CFLAGS := $(COMMON_CFLAGS)
TEST_GESTURE_CFLAGS       := $(COMMON_CFLAGS)

TEST_HAND_LANDMARK_LDFLAGS := $(COMMON_LDFLAGS) -lvproc -lcavalry_mem -lopencv_core -lopencv_imgproc -lopencv_imgcodecs
TEST_GESTURE_LDFLAGS       := $(COMMON_LDFLAGS)

#############################################################################################################

default:            all
all: $(LOCAL_TARGETS)

%.o: %.c
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

%.o: %.cpp
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

test_hand_landmark: $(TEST_HAND_LANDMARK_OBJS)
					$(CXX) -o $@ $(TEST_HAND_LANDMARK_OBJS) $(TEST_HAND_LANDMARK_LDFLAGS)

test_gesture: $(TEST_GESTURE_OBJS)
					$(CXX) -o $@ $(TEST_GESTURE_OBJS) $(TEST_GESTURE_LDFLAGS)

install:
					mkdir -p $(DESTDIR)$(BIN_DIR)
					install -s -m0755 $(LOCAL_TARGETS)  $(DESTDIR)$(BIN_DIR)

clean:
					rm -f $(LOCAL_TARGETS) $(TEST_HAND_LANDMARK_OBJS) $(TEST_GESTURE_OBJS)

.PHONY:             all clean