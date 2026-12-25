PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk

CC    := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
STRIP := $(PS5_PAYLOAD_SDK)/bin/prospero-strip

TARGET := ctrnf120.elf
SRCS   := \
	src/main.c \
	src/config.c \
	src/notify.c \
	src/patches.c \
	src/proc.c \
	src/videoout.c \
	src/webui.c

CFLAGS  := -O2 -Wall -Wextra -std=gnu11 -D__PROSPERO__ -Isrc
LDFLAGS := -pthread

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)
	$(STRIP) --strip-unneeded $(TARGET)

homebrew: $(TARGET)
	mkdir -p homebrew/CTRNF-120Hz
	cp $(TARGET) homebrew/CTRNF-120Hz/eboot.elf

clean:
	rm -f $(TARGET) homebrew/CTRNF-120Hz/eboot.elf

.PHONY: all homebrew clean
