# ============================================================================
# Makefile — Reproducible build, test, and benchmark entry point for Hokka
# ============================================================================

CC        ?= cc
UNAME_S   := $(shell uname -s)
BUILD_DIR := build
CORE_SRCS := $(wildcard core/*.goose)

ifeq ($(UNAME_S),Darwin)
  SHAPER_CFLAGS :=
  SHAPER_LIBS   := -framework CoreText -framework CoreFoundation
else
  HB_CFLAGS := $(shell pkg-config --cflags harfbuzz freetype2 2>/dev/null)
  HB_LIBS   := $(shell pkg-config --libs harfbuzz freetype2 2>/dev/null)
  ifneq ($(HB_LIBS),)
    SHAPER_CFLAGS := -DHOKKA_USE_HARFBUZZ $(HB_CFLAGS)
    SHAPER_LIBS   := $(HB_LIBS)
  else
    SHAPER_CFLAGS :=
    SHAPER_LIBS   :=
  endif
endif

CFLAGS ?= -O2 -Wall -Wextra -I$(BUILD_DIR) -Ihost
NET_LIBS := -lcurl

.PHONY: all core cli v8-judge h0 test run benchmark citations clean macos-app

all: core cli

core: $(BUILD_DIR)/libhokka_core.a

$(BUILD_DIR)/libhokka_core.a: $(CORE_SRCS) core/shaper.c toolchain/goose-version.txt
	@mkdir -p $(BUILD_DIR)
	@GOOSE="$$(./scripts/install-goose.sh)" && \
	 "$$GOOSE" --standalone --header $(BUILD_DIR)/hokka_core.h -o $(BUILD_DIR)/hokka_core.c core/hokka.goose
	$(CC) -O2 -c $(BUILD_DIR)/hokka_core.c -o $(BUILD_DIR)/hokka_core.o
	$(CC) -O2 -Wall -Wextra $(SHAPER_CFLAGS) -c core/shaper.c -o $(BUILD_DIR)/shaper.o
	ar rcs $(BUILD_DIR)/libhokka_core.a $(BUILD_DIR)/hokka_core.o $(BUILD_DIR)/shaper.o

cli: $(BUILD_DIR)/hokka

$(BUILD_DIR)/hokka: $(BUILD_DIR)/libhokka_core.a cli/hokka_cli.c host/net_broker.c host/net_broker.h
	$(CC) $(CFLAGS) cli/hokka_cli.c host/net_broker.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(NET_LIBS) -lm -o $(BUILD_DIR)/hokka

citations:
	python3 scripts/check-citations.py

h0: all
	python3 judges/h0_runner.py

v8-judge: $(BUILD_DIR)/libhokka_core.a
	cd host/v8-host && cargo run --release

test: all citations
	python3 judges/run_judges.py
	python3 judges/h0_runner.py
	python3 judges/m2_net_judge.py
	$(MAKE) v8-judge

run: all
	./$(BUILD_DIR)/hokka --semantic fixtures/welcome.html

benchmark: all
	./$(BUILD_DIR)/hokka --bench fixtures/welcome.html

macos-app: core
	./macos/build-macos-app.sh

clean:
	rm -rf $(BUILD_DIR)
