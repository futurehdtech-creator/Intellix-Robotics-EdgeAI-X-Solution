TOOLCHAIN_DIR ?= /opt/cortex-a76-2023.04-gcc12.2-linux5.15
CROSS_COMPILE ?= $(TOOLCHAIN_DIR)/bin/aarch64-linux-gnu-
SYSROOT ?= $(TOOLCHAIN_DIR)/aarch64-linux-gnu/sysroot
SDK_INCLUDE_ROOT ?= $(SYSROOT)/sysroot/usr/include

CC := $(CROSS_COMPILE)gcc
TARGET := vin_fb0
SOURCES := vin_fb0.c
OBJECTS := $(SOURCES:.c=.o)

CPPFLAGS += -I$(SDK_INCLUDE_ROOT)/generic-header
CPPFLAGS += -I$(SDK_INCLUDE_ROOT)/board
CPPFLAGS += -I$(SDK_INCLUDE_ROOT)/ambvideo-header
CFLAGS ?= -O3 -Wall -Wextra -Werror
CFLAGS += -std=gnu11
LDLIBS += -lrt

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

clean:
	$(RM) $(TARGET) $(OBJECTS)
