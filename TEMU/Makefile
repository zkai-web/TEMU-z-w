include loongarch_sc/src/Makefile.testcase

.PHONY: run clean

ifndef INCLUDE_DIR
INCLUDE_DIR := ./temu/include
endif
ifndef SRC_DIR
SRC_DIR := ./temu/src
endif
ifndef BUILD_DIR
BUILD_DIR := build/
endif
DEBUG := false

# Compilation flags
CC := gcc
CFLAGS := -I$(INCLUDE_DIR) -I$(INCLUDE_DIR)/cpu -I$(INCLUDE_DIR)/memory -I$(INCLUDE_DIR)/monitor -Wall -Werror
LDFLAGS := -lreadline

# Files to be compiled
SRCS := $(wildcard $(SRC_DIR)/*.c) $(wildcard $(SRC_DIR)/memory/*.c) $(wildcard $(SRC_DIR)/cpu/*.c) $(wildcard $(SRC_DIR)/monitor/*.c)

TEMU_TARGET := temu
GUI_TARGET := temu-gui

ifeq ($(DEBUG), true)
CFLAGS += -g
endif

# GTK3 graphical frontend (gui-zk branch). It reuses every core module and
# replaces only main.c and the readline monitor/ui.c.
GUI_SRCS := $(filter-out $(SRC_DIR)/main.c $(SRC_DIR)/monitor/ui.c,$(SRCS)) $(wildcard $(SRC_DIR)/gui/*.c)
GTK_CFLAGS := $(shell pkg-config --cflags gtk+-3.0)
GTK_LIBS := $(shell pkg-config --libs gtk+-3.0)

export	INCLUDE_DIR
export	SRC_DIR
export	BUILD_DIR

# ********************
# Rules of Compilation
# ********************

$(BUILD_DIR)$(TEMU_TARGET): $(SRCS)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS)

gui: $(BUILD_DIR)$(GUI_TARGET)

$(BUILD_DIR)$(GUI_TARGET): $(GUI_SRCS)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -o $@ $(GUI_SRCS) $(GTK_LIBS)

run-gui: $(BUILD_DIR)$(GUI_TARGET)
	@./$(BUILD_DIR)$(GUI_TARGET) $(USER_PROGRAM)

run: $(BUILD_DIR)$(TEMU_TARGET)
	@./$(BUILD_DIR)$(TEMU_TARGET) $(USER_PROGRAM)

clean-temu:
	rm -f -r $(BUILD_DIR)

clean:
	rm -f -r $(BUILD_DIR)
	rm -f -r ./loongarch_sc/build
	rm -f log.txt golden_trace.txt
	rm -f *.bin

