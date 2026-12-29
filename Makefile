
# ============================================================================
# Makefile — Reproducible build, test, and benchmark entry point for Hokka
# ============================================================================

CC        ?= cc
UNAME_S   := $(shell uname -s)
BUILD_DIR := build

# Pure build goals compile in parallel by default; test/judge goals stay serial because
# their prerequisites run binaries and memory measurements that must not overlap.
ifeq ($(filter-out all core v8-lib cli,$(or $(MAKECMDGOALS),all)),)
  MAKEFLAGS += -j$(shell nproc 2>/dev/null || sysctl -n hw.ncpu)
endif
# Every Goose source under src/, at any depth. Goose emits no depfile
# (`goose help c`), so the stamp depends on all module files: a safe
# superset of the import closure that also reflects renames immediately.
# The previous fixed-depth wildcard missed modules nested deeper (#279).
CORE_SRCS := $(sort $(shell find src -name '*.goose' -type f -print))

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

CFLAGS ?= -O2 -Wall -Wextra -I$(BUILD_DIR) -Isrc -Idependencies/wgpu_native/include
# SKIP: -fno-ipa-sra works around a GCC 14.2 internal compiler error (ipa-sra.cc:3898)
# on the Goose-generated file after the per-document Engine change (#206); clang rejects it.
IPA_SRA_FLAG := $(shell $(CC) -fno-ipa-sra -x c -c /dev/null -o /dev/null 2>/dev/null && echo -fno-ipa-sra)
NET_LIBS := -lcurl
V8_LIB := $(BUILD_DIR)/libhokka_v8.a

ifeq ($(UNAME_S),Darwin)
  V8_SYS_LIBS := -lc++
else
  V8_SYS_LIBS := -lstdc++ -lpthread -ldl
endif

.PHONY: all core v8-lib cli v8-judge encoding-lexbor-test \
        memory-history-test pointer-selection-test \
        form-input-test image-transient-test page-click-test \
        h0 test run semantic benchmark citations evidence-validate boundaries \
        image-mem-judge image-mem-charts \
        image-display-judge image-display-charts \
        clean macos-app linux-app ucd-conformance fuzz-font \
        l10n l10n-check l10n-test hardcoded-strings-check \
        wpt071-manifest wpt071-baseline wpt071-smoke wpt071-cluster wpt071-queue

all: core v8-lib cli

core: $(BUILD_DIR)/libhokka_core.a

# Vendored Lexbor Encoding (#176, pinned in dependencies/lexbor/PIN) + Hokka's leaf bridge.
LEXBOR_CFLAGS := -O2 -std=c99 -w -Idependencies/lexbor/source
LEXBOR_SRCS   := $(wildcard dependencies/lexbor/source/lexbor/encoding/*.c) \
                 dependencies/lexbor/source/lexbor/core/shs.c \
                 dependencies/lexbor/compat/lexbor_str_compat.c
LEXBOR_OBJS   := $(addprefix $(BUILD_DIR)/lexbor/,$(notdir $(LEXBOR_SRCS:.c=.o)))

$(BUILD_DIR)/lexbor/%.o: dependencies/lexbor/source/lexbor/encoding/%.c
	@mkdir -p $(BUILD_DIR)/lexbor
	$(CC) $(LEXBOR_CFLAGS) -c $< -o $@
$(BUILD_DIR)/lexbor/%.o: dependencies/lexbor/source/lexbor/core/%.c
	@mkdir -p $(BUILD_DIR)/lexbor
	$(CC) $(LEXBOR_CFLAGS) -c $< -o $@
$(BUILD_DIR)/lexbor/%.o: dependencies/lexbor/compat/%.c
	@mkdir -p $(BUILD_DIR)/lexbor
	$(CC) $(LEXBOR_CFLAGS) -c $< -o $@

$(BUILD_DIR)/encoding_lexbor.o: src/base/character_encoding/lexbor_bridge.c dependencies/lexbor/PIN
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -Wall -Wextra -Idependencies/lexbor/source -c src/base/character_encoding/lexbor_bridge.c -o $@

# One rule per object so an edit rebuilds only what it touches; `make -j` runs them in parallel.
# -MMD writes header dependencies to .d files, included at the end of this file.
CORE_OBJS := $(BUILD_DIR)/hokka_core.o $(BUILD_DIR)/hokka_l10n.o $(BUILD_DIR)/shaper.o $(BUILD_DIR)/image.o $(BUILD_DIR)/encoding_lexbor.o $(LEXBOR_OBJS)

$(BUILD_DIR)/libhokka_core.a: $(CORE_OBJS)
	rm -f $@
	ar rcs $@ $(CORE_OBJS)

# Goose output is deterministic: the stamp replaces hokka_core.c/.h only when they change,
# so comment-only Goose edits skip the ~12 s C compile of the generated file.
$(BUILD_DIR)/hokka_core.stamp: $(CORE_SRCS) toolchain/goose-version.txt
	@mkdir -p $(BUILD_DIR)
	@GOOSE="$$(./tools/install-goose.sh)" && \
	 "$$GOOSE" --standalone --header $(BUILD_DIR)/hokka_core.h.new -o $(BUILD_DIR)/hokka_core.c.new src/app.goose
	@for f in hokka_core.c hokka_core.h; do \
	  cmp -s $(BUILD_DIR)/$$f.new $(BUILD_DIR)/$$f && rm $(BUILD_DIR)/$$f.new || mv $(BUILD_DIR)/$$f.new $(BUILD_DIR)/$$f; \
	done
	@touch $@

$(BUILD_DIR)/hokka_core.c $(BUILD_DIR)/hokka_core.h: $(BUILD_DIR)/hokka_core.stamp
	@:

# Version header from VERSION (#278): re-run every build; the generator
# rewrites build/hokka_version.h only when its content changes, so a
# VERSION-only edit (or a new commit changing the build number) refreshes
# consumers without spurious rebuilds.
.PHONY: force-version-generation
force-version-generation:

$(BUILD_DIR)/hokka_version.h: force-version-generation VERSION tools/gen_version.py
	@mkdir -p $(BUILD_DIR)
	python3 tools/gen_version.py --out $@

$(BUILD_DIR)/hokka_core.o: $(BUILD_DIR)/hokka_core.c
	$(CC) -O2 $(IPA_SRA_FLAG) -c $< -o $@

$(BUILD_DIR)/shaper.o: src/engine/text/shaper.c
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -Wall -Wextra -MMD -MP $(SHAPER_CFLAGS) -c $< -o $@

$(BUILD_DIR)/image.o: src/engine/images/decoder.c
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -Wall -Wextra -MMD -MP $(IMAGE_CFLAGS) -c $< -o $@

# Portable C99 localization core (#238): generated tables are committed;
# `make l10n-check` (in `make test`) fails when catalogs and tables drift.
$(BUILD_DIR)/hokka_l10n.o: src/base/localization/localization.c src/base/localization/localization.h src/base/localization/tables.h resources/localization/catalogs/en-US.json resources/localization/catalogs/tr-TR.json resources/localization/catalogs/de-DE.json
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -std=c99 -Wall -Wextra -c $< -o $@

l10n:
	python3 tools/gen-l10n-tables.py

l10n-check:
	python3 tools/gen-l10n-tables.py --check

l10n-test: $(BUILD_DIR)/l10n_test
	./$(BUILD_DIR)/l10n_test

$(BUILD_DIR)/l10n_test: tests/unit/localization/l10n_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) -O1 -Wall -Wextra -I$(BUILD_DIR) -Isrc -Idependencies/wgpu_native/include tests/unit/localization/l10n_test.c src/base/localization/settings.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -lpthread -o $(BUILD_DIR)/l10n_test

hardcoded-strings-check:
	python3 tools/check-hardcoded-strings.py

v8-lib: $(V8_LIB)

# No dependency on libhokka_core.a: the staticlib links it with -bundle off, so cargo can
# build in parallel with the Goose core under `make -j`.
$(V8_LIB): src/services/javascript/v8_host/src/lib.rs src/services/javascript/v8_host/src/dom_api_core.js src/services/javascript/v8_host/src/dom_api_exceptions_events.js src/services/javascript/v8_host/src/dom_api_observers.js src/services/javascript/v8_host/src/dom_api_tree.js src/services/javascript/v8_host/src/dom_api_nodes.js src/services/javascript/v8_host/src/dom_api_element.js src/services/javascript/v8_host/src/dom_api_selection.js src/services/javascript/v8_host/src/dom_api_document.js src/services/javascript/v8_host/src/dom_api_cssom.js src/services/javascript/v8_host/src/dom_api_globals.js src/services/javascript/v8_host/src/url_api.rs src/services/javascript/primitives.c src/services/javascript/primitives.h src/services/javascript/v8_abi.c src/services/javascript/js_abi.h src/services/javascript/v8_runtime.h src/services/javascript/v8_host/build.rs src/services/javascript/v8_host/Cargo.toml toolchain/v8-version.txt
	@mkdir -p $(BUILD_DIR)
	@if [ -n "$$HOKKA_V8_PREBUILT_LIB" ]; then \
	  ./tools/install-v8.sh >/dev/null; \
	  cp "$$HOKKA_V8_PREBUILT_LIB" $(V8_LIB); \
	else \
	  V8_ARCH="$$(./tools/install-v8.sh)"; \
	  RUSTY_V8_ARCHIVE="$$V8_ARCH" cargo build --manifest-path src/services/javascript/v8_host/Cargo.toml --release --lib; \
	  V8_TARGET="$$(cargo metadata --manifest-path src/services/javascript/v8_host/Cargo.toml --format-version 1 --no-deps | python3 -c 'import sys,json; print(json.load(sys.stdin)["target_directory"])')"; \
	  cp "$$V8_TARGET/release/libhokka_v8.a" $(V8_LIB); \
	fi

cli: $(BUILD_DIR)/hokka

CLI_OBJS := $(addprefix $(BUILD_DIR)/cli/,cli.o net_broker.o scene_painter.o devtools_core.o devtools_ui.o)

# Every CLI object waits for the generated header, which some of them include.
$(BUILD_DIR)/cli/cli.o: src/apps/cli.c $(BUILD_DIR)/hokka_core.h $(BUILD_DIR)/hokka_version.h
	@mkdir -p $(BUILD_DIR)/cli
	$(CC) $(CFLAGS) -MMD -MP $(SHAPER_CFLAGS) -DHOKKA_WITH_V8 -c $< -o $@
$(BUILD_DIR)/cli/net_broker.o: src/services/networking/broker.c $(BUILD_DIR)/hokka_core.h $(BUILD_DIR)/hokka_version.h
	@mkdir -p $(BUILD_DIR)/cli
	$(CC) $(CFLAGS) -MMD -MP $(SHAPER_CFLAGS) -DHOKKA_WITH_V8 -c $< -o $@
$(BUILD_DIR)/cli/scene_painter.o: src/render/rasterization/cpu/scene_painter.c $(BUILD_DIR)/hokka_core.h
	@mkdir -p $(BUILD_DIR)/cli
	$(CC) $(CFLAGS) -MMD -MP $(SHAPER_CFLAGS) -DHOKKA_WITH_V8 -c $< -o $@
$(BUILD_DIR)/cli/devtools_core.o: src/devtools/core.c $(BUILD_DIR)/hokka_core.h
	@mkdir -p $(BUILD_DIR)/cli
	$(CC) $(CFLAGS) -MMD -MP $(SHAPER_CFLAGS) -DHOKKA_WITH_V8 -c $< -o $@
$(BUILD_DIR)/cli/devtools_ui.o: src/devtools/ui.c $(BUILD_DIR)/hokka_core.h
	@mkdir -p $(BUILD_DIR)/cli
	$(CC) $(CFLAGS) -MMD -MP $(SHAPER_CFLAGS) -DHOKKA_WITH_V8 -c $< -o $@

$(BUILD_DIR)/hokka: $(CLI_OBJS) $(BUILD_DIR)/libhokka_core.a $(V8_LIB)
	$(CC) $(CLI_OBJS) $(V8_LIB) $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) $(NET_LIBS) $(V8_SYS_LIBS) -lm -o $@

citations:
	python3 tools/check-citations.py

# Foundation module boundaries (#280): Goose imports, C includes, semantic links.
boundaries:
	python3 tools/check_module_boundaries.py

# v0.7.1 WPT foundation (pinned 7901dcf; see docs/evidence/wpt-071/README.md)
wpt071-manifest:
	python3 tests/web_platform/wpt_manifest_gen.py

wpt071-smoke: cli
	python3 tests/web_platform/wpt_runner.py --hokka-only --suite encoding_testharness \
		--manifest tests/web_platform/wpt071_manifest.json --out build/wpt071-smoke.json

wpt071-baseline: cli
	python3 tests/web_platform/wpt_runner.py --hokka-only --suite all \
		--manifest tests/web_platform/wpt071_manifest.json --out build/wpt071-baseline.json

wpt071-cluster:
	python3 tests/web_platform/wpt_cluster.py build/wpt071-baseline.json --out-dir build/wpt071

wpt071-queue:
	python3 tests/web_platform/wpt_queue.py build/wpt071/wpt-queue.json --next 15

evidence-validate:
	python3 tests/judges/evidence_contract.py --self-test
	python3 tests/judges/evidence_contract.py --all docs/evidence/examples

h0: all
	python3 tests/judges/h0_runner.py

v8-judge: $(BUILD_DIR)/libhokka_core.a
	cd src/services/javascript/v8_host && cargo run --release

memory-history-test: $(BUILD_DIR)/memory_history_test
	./$(BUILD_DIR)/memory_history_test

$(BUILD_DIR)/memory_history_test: tests/judges/memory_history_test.c src/platform/cocoa/HokkaMemoryHistory.c src/platform/cocoa/HokkaMemoryHistory.h
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -Wall -Wextra -Isrc tests/judges/memory_history_test.c src/platform/cocoa/HokkaMemoryHistory.c -o $(BUILD_DIR)/memory_history_test

pointer-selection-test: $(BUILD_DIR)/pointer_selection_test
	./$(BUILD_DIR)/pointer_selection_test

$(BUILD_DIR)/pointer_selection_test: tests/judges/pointer_selection_judge.c src/browser/input/page_pointer.c src/browser/input/page_pointer.h $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) tests/judges/pointer_selection_judge.c src/browser/input/page_pointer.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/pointer_selection_test

entities-test: core
	@python3 -c 'import shutil, pathlib; src_root = pathlib.Path("src"); d = pathlib.Path("$(BUILD_DIR)/entities_test_src"); shutil.rmtree(d, ignore_errors=True); [d.joinpath(p.relative_to(src_root)).parent.mkdir(parents=True, exist_ok=True) for p in src_root.rglob("*.goose")]; [shutil.copy(p, d.joinpath(p.relative_to(src_root))) for p in src_root.rglob("*.goose")]; shutil.copy("tests/unit/html/entities_test.goose", d/"entities_test.goose")'  # stage every module at any depth so moves cannot strand staging (#279)
	@GOOSE="$$(./tools/install-goose.sh)" && \
	 "$$GOOSE" build -O1 -o $(BUILD_DIR)/entities_test $(BUILD_DIR)/entities_test_src/entities_test.goose
	$(BUILD_DIR)/entities_test

encoding-lexbor-test: $(BUILD_DIR)/encoding_lexbor_test
	./$(BUILD_DIR)/encoding_lexbor_test

$(BUILD_DIR)/encoding_lexbor_test: tests/unit/character_encoding/lexbor_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) -O1 -Wall -Wextra tests/unit/character_encoding/lexbor_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/encoding_lexbor_test

encoding-transport-test: $(BUILD_DIR)/encoding_transport_test
	./$(BUILD_DIR)/encoding_transport_test

$(BUILD_DIR)/encoding_transport_test: tests/unit/character_encoding/transport_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) tests/unit/character_encoding/transport_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/encoding_transport_test

form-input-test: $(BUILD_DIR)/form_input_test
	./$(BUILD_DIR)/form_input_test

$(BUILD_DIR)/form_input_test: tests/judges/form_input_judge.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) tests/judges/form_input_judge.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/form_input_test

page-click-test: $(BUILD_DIR)/page_click_test
	./$(BUILD_DIR)/page_click_test

$(BUILD_DIR)/page_click_test: tests/judges/page_click_test.c src/browser/input/page_pointer.c src/browser/input/page_pointer.h src/browser/ui/ui_shell.c src/browser/ui/ui_document.c $(BUILD_DIR)/libhokka_v8.a $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) -O1 -g -Wall -Wextra -DHOKKA_WITH_V8 -I$(BUILD_DIR) -Isrc -Idependencies/wgpu_native/include tests/judges/page_click_test.c src/browser/input/page_pointer.c src/browser/ui/ui_shell.c src/browser/ui/ui_document.c src/base/localization/settings.c src/platform/posix/locale_detect.c $(BUILD_DIR)/libhokka_v8.a $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) $(NET_LIBS) $(V8_SYS_LIBS) -lm -o $(BUILD_DIR)/page_click_test

image-transient-test: core
	$(CC) -O1 -g -fsanitize=address,undefined -Wall -Wextra $(IMAGE_CFLAGS) -Isrc tests/judges/image_transient_test.c src/engine/images/decoder.c $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -lpthread -o $(BUILD_DIR)/image_transient_test
	./$(BUILD_DIR)/image_transient_test

test: all citations boundaries l10n-check l10n-test hardcoded-strings-check entities-test encoding-lexbor-test encoding-transport-test memory-history-test pointer-selection-test form-input-test image-transient-test page-click-test
	python3 tests/judges/run_judges.py
	python3 tests/judges/select_control_judge.py
	python3 tests/judges/message_channel_judge.py
	python3 tests/judges/h0_runner.py
	python3 tests/judges/m2_net_judge.py
	python3 tests/judges/m3_live_dom_judge.py
	python3 tests/judges/m4_lifecycle_judge.py
	python3 tests/judges/security_sandbox_judge.py
	python3 tests/judges/devtools_judge.py
	python3 tests/unit/html/encoding_entities_test.py
	$(MAKE) v8-judge

semantic: all
	./$(BUILD_DIR)/hokka --semantic tests/fixtures/welcome.html

ifeq ($(UNAME_S),Darwin)
run: macos-app
	open ./$(BUILD_DIR)/Hokka.app
else
run: linux-app
	./$(BUILD_DIR)/hokka-linux tests/fixtures/welcome.html
endif

benchmark: all
	./$(BUILD_DIR)/hokka --bench tests/fixtures/welcome.html

image-mem-judge: cli
	python3 tests/judges/image_memory_judge.py

image-mem-charts:
	python3 tools/gen-image-mem-charts.py

image-display-judge: cli
	python3 tests/judges/image_display_decode_judge.py

image-display-charts:
	python3 tools/gen-image-display-charts.py

macos-app: core v8-lib
	./src/platform/cocoa/build-macos-app.sh

linux-app: core v8-lib
	./src/platform/linux/build-linux-app.sh

ucd-conformance:
	python3 tools/ucd_conformance.py

fuzz-font: core
	python3 tools/fuzz_font.py --max-iters 1000

clean:
	rm -rf $(BUILD_DIR)

-include $(wildcard $(BUILD_DIR)/*.d $(BUILD_DIR)/cli/*.d)
