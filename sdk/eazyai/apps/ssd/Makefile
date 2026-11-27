CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGETS       := test_fgfd_ssd_live test_ssd_lpr

TEST_FGFD_SRCS      := ssd_fgfd/test_fgfd_ssd_live.c \
                       ssd_fgfd/fgfd/fgfd.c \
                       ssd/ssd.c \
                       ssd_fgfd/multi_vin/ssd_for_multi_vin.c \
                       ssd_fgfd/multi_vin/fgfd_for_multi_vin.c
TEST_FGFD_OBJS      := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_FGFD_SRCS)))

TEST_SSD_LPR_SRCS   := ssd_lpr/test_ssd_lpr.cpp \
                       ssd_lpr/lpr_third_party/src/FineMapping.cpp \
                       ssd_lpr/lpr_third_party/src/FastDeskew.cpp \
                       ssd_lpr/lpr_third_party/src/Pipeline.cpp \
                       ssd/ssd.c \
                       $(wildcard ssd_lpr/src/*.cpp) \
                       $(wildcard ssd_lpr/src/*.c)
TEST_SSD_LPR_OBJS   := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_SSD_LPR_SRCS)))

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
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-postprocess \
                       -Issd -Issd_fgfd/fgfd -Issd_fgfd/multi_vin \
                       -Issd_lpr/include -Issd_lpr/lpr_third_party/include -Issd/

COMMON_LDFLAGS      := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,--unresolved-symbols=ignore-in-object-files \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils -leazyai_postprocess \
                       -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc -pthread

TEST_FGFD_LDFLAGS   := $(COMMON_LDFLAGS)
TEST_SSD_LPR_LDFLAGS := $(COMMON_LDFLAGS) -lopencv_core -lopencv_imgproc -lopencv_imgcodecs

#############################################################################################################

default:            all
all: $(LOCAL_TARGETS)

%.o: %.c
					$(CC) $(COMMON_CFLAGS) -c $< -o $@

%.o: %.cpp
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

test_fgfd_ssd_live: $(TEST_FGFD_OBJS)
					$(CXX) -o $@ $(TEST_FGFD_OBJS) $(TEST_FGFD_LDFLAGS)

test_ssd_lpr: $(TEST_SSD_LPR_OBJS)
					$(CXX) -o $@ $(TEST_SSD_LPR_OBJS) $(TEST_SSD_LPR_LDFLAGS)

install:
					mkdir -p $(DESTDIR)$(BIN_DIR)
					install -s -m0755 $(LOCAL_TARGETS)  $(DESTDIR)$(BIN_DIR)

clean:
					rm -f $(LOCAL_TARGETS) \
						$(TEST_FGFD_OBJS) \
						$(TEST_SSD_LPR_OBJS)

.PHONY:             all clean