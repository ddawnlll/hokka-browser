# ============================================================================
# Makefile — Reproducible build, test, and benchmark entry point for Hokka
# ============================================================================
#
# Targets:
#   make            Build Goose core (libhokka_core.a) and headless CLI (build/hokka)
#   make test       Run citation check, engine judges, and real V8 V0 judge
#   make run        Render fixtures/welcome.html diagnostics via build/hokka
#   make benchmark  Run engine memory & timing benchmark on fixtures/welcome.html
#   make macos-app  (macOS only) Build native Hokka.app with webgpu.h + AppKit
#   make clean      Remove build artifacts (keeps pinned .toolchain/)
# ============================================================================

CC        ?= cc
CFLAGS    ?= -O2 -Wall -Wextra -Ibuild
BUILD_DIR := build
CORE_SRCS := $(wildcard core/*.goose)

.PHONY: all core cli v8-judge test run benchmark citations clean macos-app

all: core cli

core: $(BUILD_DIR)/libhokka_core.a

$(BUILD_DIR)/libhokka_core.a: $(CORE_SRCS) toolchain/goose-version.txt
	@mkdir -p $(BUILD_DIR)
	@GOOSE="$$(./scripts/install-goose.sh)" && \
	 "$$GOOSE" --standalone --header $(BUILD_DIR)/hokka_core.h -o $(BUILD_DIR)/hokka_core.c core/hokka.goose
	$(CC) -O2 -c $(BUILD_DIR)/hokka_core.c -o $(BUILD_DIR)/hokka_core.o
	ar rcs $(BUILD_DIR)/libhokka_core.a $(BUILD_DIR)/hokka_core.o

cli: $(BUILD_DIR)/hokka

$(BUILD_DIR)/hokka: $(BUILD_DIR)/libhokka_core.a cli/hokka_cli.c
	$(CC) $(CFLAGS) cli/hokka_cli.c $(BUILD_DIR)/libhokka_core.a -lm -o $(BUILD_DIR)/hokka

citations:
	python3 scripts/check-citations.py

v8-judge: $(BUILD_DIR)/libhokka_core.a
	cd host/v8-host && cargo run --release

test: all citations
	python3 judges/run_judges.py
	$(MAKE) v8-judge

run: all
	./$(BUILD_DIR)/hokka --semantic fixtures/welcome.html

benchmark: all
	./$(BUILD_DIR)/hokka --bench fixtures/welcome.html

macos-app: core
	./macos/build-macos-app.sh

clean:
	rm -rf $(BUILD_DIR)
