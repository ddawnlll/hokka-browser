
# ============================================================================
# Makefile — Reproducible build, test, and benchmark entry point for Hokka
# ============================================================================

CC        ?= cc
UNAME_S   := $(shell uname -s)
BUILD_DIR := build
CORE_SRCS := $(wildcard core/*.goose)

ifeq ($(UNAME_S),Darwin)
  SHAPER_CFLAGS :=
  SHAPER_LIBS   := -framework CoreText -framework CoreGraphics -framework CoreFoundation -framework ImageIO -framework AppKit -lz
  IMAGE_CFLAGS  := -x objective-c
  IMAGE_LIBS    := -framework AppKit
else
  HB_CFLAGS := $(shell pkg-config --cflags harfbuzz freetype2 2>/dev/null)
  HB_LIBS   := $(shell pkg-config --libs harfbuzz freetype2 2>/dev/null)
  ifneq ($(HB_LIBS),)
    SHAPER_CFLAGS := -DHOKKA_USE_HARFBUZZ $(HB_CFLAGS)
    SHAPER_LIBS   := $(HB_LIBS)
  else
    $(error harfbuzz and freetype2 are required for native Linux builds (#46))
  endif

  PNG_CFLAGS := $(shell pkg-config --cflags libpng 2>/dev/null)
  PNG_LIBS   := $(shell pkg-config --libs libpng 2>/dev/null)
  ifneq ($(PNG_LIBS),)
    IMAGE_CFLAGS := -DHOKKA_USE_LIBPNG $(PNG_CFLAGS)
    IMAGE_LIBS   := $(PNG_LIBS)
  else
    IMAGE_CFLAGS :=
    IMAGE_LIBS   :=
  endif

  JPEG_CFLAGS := $(shell pkg-config --cflags libjpeg 2>/dev/null)
  JPEG_LIBS   := $(shell pkg-config --libs libjpeg 2>/dev/null)
  ifneq ($(JPEG_LIBS),)
    IMAGE_CFLAGS += -DHOKKA_USE_LIBJPEG $(JPEG_CFLAGS)
    IMAGE_LIBS   += $(JPEG_LIBS)
  endif
endif

CFLAGS ?= -O2 -Wall -Wextra -I$(BUILD_DIR) -Ihost -Icore
NET_LIBS := -lcurl
V8_LIB := $(BUILD_DIR)/libhokka_v8.a

ifeq ($(UNAME_S),Darwin)
  V8_SYS_LIBS := -lc++
else
  V8_SYS_LIBS := -lstdc++ -lpthread -ldl
endif

.PHONY: all core v8-lib cli v8-judge encoding-lexbor-test \
        memory-history-test pointer-selection-test \
        form-input-test image-transient-test \
        h0 test run benchmark citations evidence-validate \
        image-mem-judge image-mem-charts \
        image-display-judge image-display-charts \
        clean macos-app linux-app ucd-conformance fuzz-font

all: core v8-lib cli

core: $(BUILD_DIR)/libhokka_core.a

# Vendored Lexbor Encoding (#176, pinned in third_party/lexbor/PIN) + Hokka's leaf bridge.
LEXBOR_CFLAGS := -O2 -std=c99 -w -Ithird_party/lexbor/source
LEXBOR_SRCS   := $(wildcard third_party/lexbor/source/lexbor/encoding/*.c) \
                 third_party/lexbor/source/lexbor/core/shs.c \
                 third_party/lexbor/compat/lexbor_str_compat.c
LEXBOR_OBJS   := $(addprefix $(BUILD_DIR)/lexbor/,$(notdir $(LEXBOR_SRCS:.c=.o)))

$(BUILD_DIR)/lexbor/%.o: third_party/lexbor/source/lexbor/encoding/%.c
	@mkdir -p $(BUILD_DIR)/lexbor
	$(CC) $(LEXBOR_CFLAGS) -c $< -o $@
$(BUILD_DIR)/lexbor/%.o: third_party/lexbor/source/lexbor/core/%.c
	@mkdir -p $(BUILD_DIR)/lexbor
	$(CC) $(LEXBOR_CFLAGS) -c $< -o $@
$(BUILD_DIR)/lexbor/%.o: third_party/lexbor/compat/%.c
	@mkdir -p $(BUILD_DIR)/lexbor
	$(CC) $(LEXBOR_CFLAGS) -c $< -o $@

$(BUILD_DIR)/encoding_lexbor.o: core/encoding_lexbor.c third_party/lexbor/PIN
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -Wall -Wextra -Ithird_party/lexbor/source -c core/encoding_lexbor.c -o $@

$(BUILD_DIR)/libhokka_core.a: $(CORE_SRCS) core/shaper.c core/image.c core/encoding_lexbor.c $(LEXBOR_SRCS) $(LEXBOR_OBJS) $(BUILD_DIR)/encoding_lexbor.o toolchain/goose-version.txt
	@mkdir -p $(BUILD_DIR)
	@GOOSE="$$(./scripts/install-goose.sh)" && \
	 "$$GOOSE" --standalone --header $(BUILD_DIR)/hokka_core.h -o $(BUILD_DIR)/hokka_core.c core/hokka.goose
	# SKIP: -fno-ipa-sra works around a GCC 14.2 internal compiler error (ipa-sra.cc:3898)
	# on the Goose-generated file after the per-document Engine change (#206).
	$(CC) -O2 -fno-ipa-sra -c $(BUILD_DIR)/hokka_core.c -o $(BUILD_DIR)/hokka_core.o
	$(CC) -O2 -Wall -Wextra $(SHAPER_CFLAGS) -c core/shaper.c -o $(BUILD_DIR)/shaper.o
	$(CC) -O2 -Wall -Wextra $(IMAGE_CFLAGS) -c core/image.c -o $(BUILD_DIR)/image.o
	ar rcs $(BUILD_DIR)/libhokka_core.a $(BUILD_DIR)/hokka_core.o $(BUILD_DIR)/shaper.o $(BUILD_DIR)/image.o $(BUILD_DIR)/encoding_lexbor.o $(LEXBOR_OBJS)

v8-lib: $(V8_LIB)

$(V8_LIB): host/v8-host/src/lib.rs host/v8-host/src/dom_api.js host/v8-host/src/url_api.rs host/js_prims.c host/js_prims.h host/hokka_js_v8.c host/hokka_js_abi.h host/hokka_v8.h host/v8-host/build.rs host/v8-host/Cargo.toml toolchain/v8-version.txt | $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	@if [ -n "$$HOKKA_V8_PREBUILT_LIB" ]; then \
	  ./scripts/install-v8.sh >/dev/null; \
	  cp "$$HOKKA_V8_PREBUILT_LIB" $(V8_LIB); \
	else \
	  V8_ARCH="$$(./scripts/install-v8.sh)"; \
	  RUSTY_V8_ARCHIVE="$$V8_ARCH" cargo build --manifest-path host/v8-host/Cargo.toml --release --lib; \
	  V8_TARGET="$$(cargo metadata --manifest-path host/v8-host/Cargo.toml --format-version 1 --no-deps | python3 -c 'import sys,json; print(json.load(sys.stdin)["target_directory"])')"; \
	  cp "$$V8_TARGET/release/libhokka_v8.a" $(V8_LIB); \
	fi

cli: $(BUILD_DIR)/hokka

$(BUILD_DIR)/hokka: $(BUILD_DIR)/libhokka_core.a $(V8_LIB) cli/hokka_cli.c host/net_broker.c host/net_broker.h host/scene_painter.c host/scene_painter.h host/devtools_core.c host/devtools_core.h host/devtools_ui.c host/devtools_ui.h host/hokka_v8.h host/hokka_js_abi.h
	$(CC) $(CFLAGS) $(SHAPER_CFLAGS) -DHOKKA_WITH_V8 cli/hokka_cli.c host/net_broker.c host/scene_painter.c host/devtools_core.c host/devtools_ui.c $(V8_LIB) $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) $(NET_LIBS) $(V8_SYS_LIBS) -lm -o $(BUILD_DIR)/hokka

citations:
	python3 scripts/check-citations.py

evidence-validate:
	python3 judges/evidence_contract.py --self-test
	python3 judges/evidence_contract.py --all docs/evidence/examples

h0: all
	python3 judges/h0_runner.py

v8-judge: $(BUILD_DIR)/libhokka_core.a
	cd host/v8-host && cargo run --release

memory-history-test: $(BUILD_DIR)/memory_history_test
	./$(BUILD_DIR)/memory_history_test

$(BUILD_DIR)/memory_history_test: judges/memory_history_test.c macos/HokkaMemoryHistory.c macos/HokkaMemoryHistory.h
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -Wall -Wextra -Imacos judges/memory_history_test.c macos/HokkaMemoryHistory.c -o $(BUILD_DIR)/memory_history_test

pointer-selection-test: $(BUILD_DIR)/pointer_selection_test
	./$(BUILD_DIR)/pointer_selection_test

$(BUILD_DIR)/pointer_selection_test: judges/pointer_selection_judge.c host/page_pointer.c host/page_pointer.h $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/pointer_selection_judge.c host/page_pointer.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/pointer_selection_test

entities-test: core
	@GOOSE="$$(./scripts/install-goose.sh)" && \
	 "$$GOOSE" build -O1 -o $(BUILD_DIR)/entities_test core/entities_test.goose
	$(BUILD_DIR)/entities_test

encoding-lexbor-test: $(BUILD_DIR)/encoding_lexbor_test
	./$(BUILD_DIR)/encoding_lexbor_test

$(BUILD_DIR)/encoding_lexbor_test: tests/encoding_lexbor_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) -O1 -Wall -Wextra tests/encoding_lexbor_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/encoding_lexbor_test

encoding-transport-test: $(BUILD_DIR)/encoding_transport_test
	./$(BUILD_DIR)/encoding_transport_test

$(BUILD_DIR)/encoding_transport_test: tests/encoding_transport_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) tests/encoding_transport_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/encoding_transport_test

form-input-test: $(BUILD_DIR)/form_input_test
	./$(BUILD_DIR)/form_input_test

$(BUILD_DIR)/form_input_test: judges/form_input_judge.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/form_input_judge.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/form_input_test

image-transient-test: core
	$(CC) -O1 -g -fsanitize=address,undefined -Wall -Wextra $(IMAGE_CFLAGS) -Icore judges/image_transient_test.c core/image.c $(SHAPER_LIBS) $(IMAGE_LIBS) -lpthread -o $(BUILD_DIR)/image_transient_test
	./$(BUILD_DIR)/image_transient_test

test: all citations entities-test encoding-lexbor-test encoding-transport-test memory-history-test pointer-selection-test form-input-test image-transient-test
	python3 judges/run_judges.py
	python3 judges/select_control_judge.py
	python3 judges/message_channel_judge.py
	python3 judges/h0_runner.py
	python3 judges/m2_net_judge.py
	python3 judges/m3_live_dom_judge.py
	python3 judges/m4_lifecycle_judge.py
	python3 judges/security_sandbox_judge.py
	python3 judges/devtools_judge.py
	python3 tests/encoding_entities_test.py
	$(MAKE) v8-judge

run: all
	./$(BUILD_DIR)/hokka --semantic fixtures/welcome.html

benchmark: all
	./$(BUILD_DIR)/hokka --bench fixtures/welcome.html

image-mem-judge: cli
	python3 judges/image_memory_judge.py

image-mem-charts:
	python3 scripts/gen-image-mem-charts.py

image-display-judge: cli
	python3 judges/image_display_decode_judge.py

image-display-charts:
	python3 scripts/gen-image-display-charts.py

macos-app: core v8-lib
	./macos/build-macos-app.sh

linux-app: core v8-lib
	./linux/build-linux-app.sh

ucd-conformance:
	python3 tools/ucd_conformance.py

fuzz-font: core
	python3 tools/fuzz_font.py --max-iters 1000

clean:
	rm -rf $(BUILD_DIR)
