# CoDec Master Makefile

.PHONY: all clean libdif demo

BUILD_DIR := build

all: libdif demo

libdif:
	@mkdir -p $(BUILD_DIR)/libdif
	$(MAKE) -C libdif BUILD_DIR=$(CURDIR)/$(BUILD_DIR)

demo: libdif
	@mkdir -p $(BUILD_DIR)/demo
	$(MAKE) -C demo BUILD_DIR=$(CURDIR)/$(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR)
