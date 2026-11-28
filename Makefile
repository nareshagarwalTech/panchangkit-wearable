# PanchangKit - convenience wrapper for the C core. No CMake required.
#   make          build build/libpanchang.a
#   make test     build and run build/test_panchang
#   make cli      build build/panchang-cli (day view, JSON / BLE export)
#   make samples  regenerate ble-spec/sample/*
#   make size     print per-object code size
#   make clean

CC      ?= cc
AR      ?= ar
CFLAGS  ?= -O2
STRICT  := -std=c99 -pedantic -Wall -Wextra -Werror
BUILD   := build

SRC := $(wildcard core-c/src/*.c)
OBJ := $(patsubst core-c/src/%.c,$(BUILD)/%.o,$(SRC))
LIB := $(BUILD)/libpanchang.a
TEST := $(BUILD)/test_panchang
CLI  := $(BUILD)/panchang-cli

.PHONY: all test size clean cli samples

all: $(LIB) $(CLI)

$(BUILD)/%.o: core-c/src/%.c core-c/include/panchang.h core-c/src/pk_internal.h | $(BUILD)
	$(CC) $(STRICT) $(CFLAGS) -Icore-c/include -Icore-c/src -c $< -o $@

$(LIB): $(OBJ)
	$(AR) rcs $@ $^

$(TEST): tests/test_panchang.c tests/reference_data.h ble-spec/panchang_ble_decoder.h $(LIB)
	$(CC) -std=c99 -Wall -Wextra -Werror $(CFLAGS) -Icore-c/include -Icore-c/src -Itests -Ible-spec $< $(LIB) -lm -o $@

cli: $(CLI)

$(CLI): tools/panchang_cli.c $(LIB)
	$(CC) -std=c99 -Wall -Wextra -Werror $(CFLAGS) -Icore-c/include $< $(LIB) -lm -o $@

# Regenerates the sample payloads referenced by docs/OEM_BLE_SPEC.md.
samples: $(CLI)
	$(CLI) ble  28.6139 77.2090 330 2025-06-01 30 ble-spec/sample/new_delhi_2025-06-01_30d.bin purnimanta
	$(CLI) json 28.6139 77.2090 330 2025-06-01 30 purnimanta > ble-spec/sample/new_delhi_2025-06-01_30d.json

test: $(TEST)
	./$(TEST)

size: $(LIB)
	size $(LIB)

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)
