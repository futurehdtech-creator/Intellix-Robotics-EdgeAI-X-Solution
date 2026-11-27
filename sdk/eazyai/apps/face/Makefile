CHIP                ?= n1
LOCAL_PATH          := .

#############################################################################################################
LOCAL_TARGETS       := test_mtcnn test_face_align test_fdfr_v1 test_fdfr_v2

TEST_MTCNN_SRCS     := mtcnn/test_mtcnn.c mtcnn/mtcnn.c
TEST_MTCNN_OBJS     := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_MTCNN_SRCS)))

TEST_FACE_ALIGN_SRCS := face_alignment/test_face_align.c \
                        mtcnn/mtcnn.c \
                        face_alignment/face_landmarks_68.c
TEST_FACE_ALIGN_OBJS := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_FACE_ALIGN_SRCS)))

TEST_FDFR_V1_SRCS   := fdfr/test_fdfr_v1.c \
                       mtcnn/mtcnn.c \
                       fdfr/fr/mobilefacenets.c \
                       fdfr/fr/face_database.c \
                       fdfr/fr/fixed_binary_db.c \
                       fdfr/fr/mfn_face_db.c \
                       fdfr/fr/transform.c \
                       fdfr/fr/cosine_similarity.c
TEST_FDFR_V1_OBJS   := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_FDFR_V1_SRCS)))

TEST_FDFR_V2_SRCS   := fdfr/test_fdfr_v2.c \
                       fdfr/fd/retinaface.c \
                       fdfr/fr/mobilefacenets.c \
                       fdfr/fr/face_database.c \
                       fdfr/fr/fixed_binary_db.c \
                       fdfr/fr/mfn_face_db.c \
                       fdfr/fr/transform.c \
                       fdfr/fr/cosine_similarity.c
TEST_FDFR_V2_OBJS   := $(patsubst %.c, %.o, $(patsubst %.cpp, %.o, $(TEST_FDFR_V2_SRCS)))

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
                       -I$(SYSROOT_ALT)/usr/include \
                       -I$(SYSROOT_ALT)/usr/include/ambcavalry-header \
                       -I$(SYSROOT_ALT)/usr/include/generic-header \
                       -I$(SYSROOT_ALT)/usr/include/ambvideo-header \
                       -I$(SYSROOT_ALT)/usr/include/board \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai \
                       -I$(SYSROOT_ALT)/usr/include/libeazyai-utils \
                       -I./mtcnn \
                       -I./face_alignment \
                       -I./fdfr/fr \
                       -I./fdfr/fd

COMMON_LDFLAGS      := $(SYSROOT_LDFLAGS) \
                       $(addprefix $(RPATH_LINK_FLAG),$(RPATH_LINK_DIRS)) \
                       $(addprefix -L,$(LIB_DIRS)) \
                       -Wl,--unresolved-symbols=ignore-in-object-files \
                       -Wl,-l:libstdc++.so.6 \
                       -leazyai -leazyai_utils \
                       -lstdc++ -lpthread -ldl -lm -lrt -static-libgcc -pthread

#############################################################################################################

default:            all
all: $(LOCAL_TARGETS)

%.o: %.c
					$(CC) $(COMMON_CFLAGS) -c $< -o $@

%.o: %.cpp
					$(CXX) $(COMMON_CFLAGS) -c $< -o $@

test_mtcnn: $(TEST_MTCNN_OBJS)
					$(CXX) -o $@ $(TEST_MTCNN_OBJS) $(COMMON_LDFLAGS)

test_face_align: $(TEST_FACE_ALIGN_OBJS)
					$(CXX) -o $@ $(TEST_FACE_ALIGN_OBJS) $(COMMON_LDFLAGS)

test_fdfr_v1: $(TEST_FDFR_V1_OBJS)
					$(CXX) -o $@ $(TEST_FDFR_V1_OBJS) $(COMMON_LDFLAGS)

test_fdfr_v2: $(TEST_FDFR_V2_OBJS)
					$(CXX) -o $@ $(TEST_FDFR_V2_OBJS) $(COMMON_LDFLAGS)

install:
					mkdir -p $(DESTDIR)$(BIN_DIR)
					install -s -m0755 $(LOCAL_TARGETS)  $(DESTDIR)$(BIN_DIR)

clean:
					rm -f $(LOCAL_TARGETS) \
						$(TEST_MTCNN_OBJS) \
						$(TEST_FACE_ALIGN_OBJS) \
						$(TEST_FDFR_V1_OBJS) \
						$(TEST_FDFR_V2_OBJS)

.PHONY:             all clean