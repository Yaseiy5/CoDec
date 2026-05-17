# libdif Makefile

CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -fPIC -O2 -DLOG -Iinclude
LDFLAGS := -lm

BUILD_DIR ?= ../build
OUT := $(BUILD_DIR)/libdif

SRCS := src/dif.c src/logger.c
OBJS := $(OUT)/dif.o $(OUT)/logger.o

.PHONY: all clean

all: $(OUT)/libdif.so $(OUT)/libdif.a

$(OUT)/libdif.so: $(OBJS)
	$(CC) -shared -o $@ $^ $(LDFLAGS)

$(OUT)/libdif.a: $(OBJS)
	$(AR) rcs $@ $^

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $(OUT)

clean:
	rm -rf $(OUT)
