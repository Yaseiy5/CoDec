# demo Makefile

CC := gcc
CFLAGS := -std=c11 -D_POSIX_C_SOURCE=199309L -D_DEFAULT_SOURCE -Wall -Wextra -O2 -DLOG -Iinclude -I../libdif/include

BUILD_DIR ?= ../build
OUT := $(BUILD_DIR)/demo
LIB := $(BUILD_DIR)/libdif

SRCS := src/main.c src/cli.c
OBJS := $(OUT)/main.o $(OUT)/cli.o

.PHONY: all clean

all: $(OUT)/difcodec

$(OUT)/difcodec: $(OBJS) $(LIB)/libdif.so
	$(CC) -o $@ $(OBJS) -L$(LIB) -Wl,-rpath,'$$ORIGIN/../libdif' -ldif

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $(OUT)

clean:
	rm -rf $(OUT)
