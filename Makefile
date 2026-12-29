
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
        form-input-test image-transient-test page-click-test multidoc-test \
        h0 test run semantic benchmark citations evidence-validate \
        image-mem-judge image-mem-charts \
        image-display-judge image-display-charts \
        clean macos-app linux-app ucd-conformance fuzz-font \
        l10n l10n-check l10n-test hardcoded-strings-check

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
	@GOOSE="$$(./scripts/install-goose.sh)" && \
	 "$$GOOSE" --standalone --header $(BUILD_DIR)/hokka_core.h.new -o $(BUILD_DIR)/hokka_core.c.new core/hokka.goose
	@for f in hokka_core.c hokka_core.h; do \
	  cmp -s $(BUILD_DIR)/$$f.new $(BUILD_DIR)/$$f && rm $(BUILD_DIR)/$$f.new || mv $(BUILD_DIR)/$$f.new $(BUILD_DIR)/$$f; \
	done
	@touch $@

$(BUILD_DIR)/hokka_core.c $(BUILD_DIR)/hokka_core.h: $(BUILD_DIR)/hokka_core.stamp
	@:

$(BUILD_DIR)/hokka_core.o: $(BUILD_DIR)/hokka_core.c
	$(CC) -O2 $(IPA_SRA_FLAG) -c $< -o $@

$(BUILD_DIR)/shaper.o: core/shaper.c
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -Wall -Wextra -MMD -MP $(SHAPER_CFLAGS) -c $< -o $@

$(BUILD_DIR)/image.o: core/image.c
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -Wall -Wextra -MMD -MP $(IMAGE_CFLAGS) -c $< -o $@

# Portable C99 localization core (#238): generated tables are committed;
# `make l10n-check` (in `make test`) fails when catalogs and tables drift.
$(BUILD_DIR)/hokka_l10n.o: core/hokka_l10n.c core/hokka_l10n.h core/hokka_l10n_tables.h i18n/catalogs/en-US.json i18n/catalogs/tr-TR.json i18n/catalogs/de-DE.json
	@mkdir -p $(BUILD_DIR)
	$(CC) -O2 -std=c99 -Wall -Wextra -c $< -o $@

l10n:
	python3 scripts/gen-l10n-tables.py

l10n-check:
	python3 scripts/gen-l10n-tables.py --check

l10n-test: $(BUILD_DIR)/l10n_test
	./$(BUILD_DIR)/l10n_test

$(BUILD_DIR)/l10n_test: tests/l10n_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) -O1 -Wall -Wextra -I$(BUILD_DIR) -Ihost -Icore tests/l10n_test.c host/l10n_settings.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -lpthread -o $(BUILD_DIR)/l10n_test

hardcoded-strings-check:
	python3 scripts/check-hardcoded-strings.py

v8-lib: $(V8_LIB)

# No dependency on libhokka_core.a: the staticlib links it with -bundle off, so cargo can
# build in parallel with the Goose core under `make -j`.
$(V8_LIB): host/v8-host/src/lib.rs host/v8-host/src/dom_api.js host/v8-host/src/url_api.rs host/js_prims.c host/js_prims.h host/hokka_js_v8.c host/hokka_js_abi.h host/hokka_v8.h host/v8-host/build.rs host/v8-host/Cargo.toml toolchain/v8-version.txt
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

CLI_OBJS := $(addprefix $(BUILD_DIR)/cli/,hokka_cli.o net_broker.o scene_painter.o devtools_core.o devtools_ui.o)

# Every CLI object waits for the generated header, which some of them include.
$(BUILD_DIR)/cli/%.o: cli/%.c $(BUILD_DIR)/hokka_core.h
	@mkdir -p $(BUILD_DIR)/cli
	$(CC) $(CFLAGS) -MMD -MP $(SHAPER_CFLAGS) -DHOKKA_WITH_V8 -c $< -o $@
$(BUILD_DIR)/cli/%.o: host/%.c $(BUILD_DIR)/hokka_core.h
	@mkdir -p $(BUILD_DIR)/cli
	$(CC) $(CFLAGS) -MMD -MP $(SHAPER_CFLAGS) -DHOKKA_WITH_V8 -c $< -o $@

$(BUILD_DIR)/hokka: $(CLI_OBJS) $(BUILD_DIR)/libhokka_core.a $(V8_LIB)
	$(CC) $(CLI_OBJS) $(V8_LIB) $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) $(NET_LIBS) $(V8_SYS_LIBS) -lm -o $@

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

page-click-test: $(BUILD_DIR)/page_click_test
	./$(BUILD_DIR)/page_click_test

$(BUILD_DIR)/page_click_test: judges/page_click_test.c host/page_pointer.c host/page_pointer.h host/chrome_shell.c host/browser_ui.c $(BUILD_DIR)/libhokka_v8.a $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) -O1 -g -Wall -Wextra -DHOKKA_WITH_V8 -I$(BUILD_DIR) -Ihost -Icore judges/page_click_test.c host/page_pointer.c host/chrome_shell.c host/browser_ui.c host/l10n_settings.c host/l10n_detect_posix.c $(BUILD_DIR)/libhokka_v8.a $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) $(NET_LIBS) $(V8_SYS_LIBS) -lm -o $(BUILD_DIR)/page_click_test

image-transient-test: core
	$(CC) -O1 -g -fsanitize=address,undefined -Wall -Wextra $(IMAGE_CFLAGS) -Icore judges/image_transient_test.c core/image.c $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -lpthread -o $(BUILD_DIR)/image_transient_test
	./$(BUILD_DIR)/image_transient_test

# Multi-document judge (#206): page and chrome documents live side by side;
# closing one leaves the other unchanged and returns its memory. The same
# judge runs on Windows (psapi private bytes) and on Linux (/proc smaps).
multidoc-test: $(BUILD_DIR)/two_docs_test $(BUILD_DIR)/scene_doc_id_test $(BUILD_DIR)/ledger_doc_bytes_test $(BUILD_DIR)/node_doc_id_test $(BUILD_DIR)/sem_doc_id_test $(BUILD_DIR)/node_info_doc_test $(BUILD_DIR)/node_read_doc_test $(BUILD_DIR)/node_write_doc_test $(BUILD_DIR)/handle_route_doc_test $(BUILD_DIR)/dispatch_route_doc_test $(BUILD_DIR)/dispatch_teardown_doc_test $(BUILD_DIR)/doc_query_route_doc_test $(BUILD_DIR)/doc_state_route_doc_test $(BUILD_DIR)/pointer_route_doc_test $(BUILD_DIR)/doc_lifecycle_route_doc_test $(BUILD_DIR)/scene_route_doc_test $(BUILD_DIR)/residue_route_doc_test $(BUILD_DIR)/stage_timings_route_doc_test $(BUILD_DIR)/content_height_route_doc_test $(BUILD_DIR)/root_mint_route_doc_test $(BUILD_DIR)/create_node2_route_doc_test $(BUILD_DIR)/append_css_width_route_doc_test $(BUILD_DIR)/image_full_route_doc_test $(BUILD_DIR)/viewport_height_route_doc_test $(BUILD_DIR)/image_dims_route_doc_test $(BUILD_DIR)/viewport_route_doc_test $(BUILD_DIR)/root_font_size_route_doc_test $(BUILD_DIR)/doc_mode_route_doc_test $(BUILD_DIR)/preferred_dark_route_doc_test $(BUILD_DIR)/semantic_epoch_route_doc_test $(BUILD_DIR)/budget_bytes_route_doc_test $(BUILD_DIR)/sandbox_limits_route_doc_test $(BUILD_DIR)/doc_meta_route_doc_test $(BUILD_DIR)/doc_charset_route_doc_test $(BUILD_DIR)/canvas_bg_node_route_doc_test $(BUILD_DIR)/hover_node_route_doc_test $(BUILD_DIR)/focused_node_route_doc_test $(BUILD_DIR)/selection_active_route_doc_test $(BUILD_DIR)/hover_rules_route_doc_test $(BUILD_DIR)/dirty_flags_route_doc_test $(BUILD_DIR)/selection_endpoint_route_doc_test $(BUILD_DIR)/trampoline_counters_route_doc_test $(BUILD_DIR)/dispatch_counters_route_doc_test $(BUILD_DIR)/collection_counts_route_doc_test $(BUILD_DIR)/storage_lengths_route_doc_test $(BUILD_DIR)/secondary_lengths_route_doc_test $(BUILD_DIR)/transient_route_doc_test $(BUILD_DIR)/doc_meta_stamps_route_doc_test $(BUILD_DIR)/doc_residue_route_doc_test $(BUILD_DIR)/listener_record_route_doc_test $(BUILD_DIR)/frame_record_route_doc_test $(BUILD_DIR)/image_record_route_doc_test $(BUILD_DIR)/css_rule_record_route_doc_test $(BUILD_DIR)/doctype_record_route_doc_test $(BUILD_DIR)/attr_record_route_doc_test $(BUILD_DIR)/attr_pool_record_route_doc_test $(BUILD_DIR)/css_var_window_route_doc_test $(BUILD_DIR)/dispatch_path_route_doc_test $(BUILD_DIR)/slot_record_route_doc_test $(BUILD_DIR)/free_slot_value_route_doc_test $(BUILD_DIR)/image_src_range_route_doc_test $(BUILD_DIR)/atom_bucket_route_doc_test $(BUILD_DIR)/semantic_record_route_doc_test $(BUILD_DIR)/style_record_route_doc_test $(BUILD_DIR)/node_record_route_doc_test $(BUILD_DIR)/tab_record_route_doc_test $(BUILD_DIR)/css_rule_text_route_doc_test $(BUILD_DIR)/doctype_text_route_doc_test $(BUILD_DIR)/style_text_route_doc_test $(BUILD_DIR)/attr_text_route_doc_test $(BUILD_DIR)/remaining_slice_route_doc_test $(BUILD_DIR)/semantic_text_route_doc_test $(BUILD_DIR)/varsub_route_doc_test $(BUILD_DIR)/decoded_route_doc_test $(BUILD_DIR)/stress_route_doc_test $(BUILD_DIR)/outbuf_route_doc_test $(BUILD_DIR)/semarena_route_doc_test $(BUILD_DIR)/textbuf_route_doc_test $(BUILD_DIR)/cssbuf_route_doc_test $(BUILD_DIR)/gridbuf_route_doc_test $(BUILD_DIR)/atombuf_route_doc_test $(BUILD_DIR)/scriptflags_route_doc_test $(BUILD_DIR)/viewportwidth_route_doc_test $(BUILD_DIR)/ledger_docs_route_doc_test $(BUILD_DIR)/attrdirected_route_doc_test $(BUILD_DIR)/semcount_route_doc_test $(BUILD_DIR)/ledgercore_route_doc_test $(BUILD_DIR)/tabgpu_route_doc_test $(BUILD_DIR)/decimg_route_doc_test $(BUILD_DIR)/failimg_route_doc_test $(BUILD_DIR)/faildec_route_doc_test $(BUILD_DIR)/failnat_route_doc_test $(BUILD_DIR)/bothimg_route_doc_test $(BUILD_DIR)/bothdec_route_doc_test $(BUILD_DIR)/bothnat_route_doc_test $(BUILD_DIR)/bothdecg_route_doc_test $(BUILD_DIR)/fimgid_route_doc_test $(BUILD_DIR)/fdecid_route_doc_test $(BUILD_DIR)/fbdec_route_doc_test $(BUILD_DIR)/fnatb_route_doc_test $(BUILD_DIR)/fnatc_route_doc_test $(BUILD_DIR)/fnatd_route_doc_test $(BUILD_DIR)/fnate_route_doc_test $(BUILD_DIR)/fnatf_route_doc_test $(BUILD_DIR)/adonatb_route_doc_test $(BUILD_DIR)/adodedb_route_doc_test $(BUILD_DIR)/fbothc_route_doc_test $(BUILD_DIR)/fbothn_route_doc_test $(BUILD_DIR)/fbothd_route_doc_test $(BUILD_DIR)/fdecnat_route_doc_test $(BUILD_DIR)/fdecdec_route_doc_test $(BUILD_DIR)/fnatdec_route_doc_test $(BUILD_DIR)/fiddecnat_route_doc_test $(BUILD_DIR)/fiddecdec_route_doc_test $(BUILD_DIR)/fidnatdec_route_doc_test $(BUILD_DIR)/fnatnatb_route_doc_test $(BUILD_DIR)/fidnatnatb_route_doc_test $(BUILD_DIR)/imgidcnt_route_doc_test $(BUILD_DIR)/idnatb_route_doc_test $(BUILD_DIR)/iddecb_route_doc_test $(BUILD_DIR)/iddecc_route_doc_test $(BUILD_DIR)/iddecnat_route_doc_test $(BUILD_DIR)/iddecdec_route_doc_test $(BUILD_DIR)/totalnatb_route_doc_test $(BUILD_DIR)/totaldecb_route_doc_test $(BUILD_DIR)/totaldecc_route_doc_test $(BUILD_DIR)/totalnatc_route_doc_test $(BUILD_DIR)/totalbothc_route_doc_test $(BUILD_DIR)/totalbothb_route_doc_test $(BUILD_DIR)/totalbothd_route_doc_test $(BUILD_DIR)/unfailedc_route_doc_test $(BUILD_DIR)/unfailednb_route_doc_test $(BUILD_DIR)/unfaileddecb_route_doc_test $(BUILD_DIR)/unfaileddecc_route_doc_test $(BUILD_DIR)/unfailednatc_route_doc_test $(BUILD_DIR)/unfailedbothc_route_doc_test $(BUILD_DIR)/unfailedbothnb_route_doc_test $(BUILD_DIR)/unfailedbothdb_route_doc_test $(BUILD_DIR)/unfaileddecnatb_route_doc_test $(BUILD_DIR)/unfaileddecdedb_route_doc_test $(BUILD_DIR)/unfailednatdecb_route_doc_test $(BUILD_DIR)/unfailednatnatb_route_doc_test $(BUILD_DIR)/unfailedidnatb_route_doc_test $(BUILD_DIR)/unfailediddecb_route_doc_test $(BUILD_DIR)/unfailedidcnt_route_doc_test $(BUILD_DIR)/unfailediddec_route_doc_test $(BUILD_DIR)/unfailedidnatdecb_route_doc_test $(BUILD_DIR)/unfailediddecdecb_route_doc_test $(BUILD_DIR)/unfailedidnatnatb_route_doc_test $(BUILD_DIR)/unfailedidbothnatb_route_doc_test $(BUILD_DIR)/unfailedidbothdecb_route_doc_test $(BUILD_DIR)/unfailedidbothcntb_route_doc_test $(BUILD_DIR)/unfailedidnatdecb_route_doc_test $(BUILD_DIR)/unfailedidnatcnt_route_doc_test $(BUILD_DIR)/totaldecnatb_route_doc_test $(BUILD_DIR)/totaldecdecb_route_doc_test $(BUILD_DIR)/totalnatnatb_route_doc_test $(BUILD_DIR)/totalnatdecb_route_doc_test $(BUILD_DIR)/totalimgcntb_route_doc_test $(BUILD_DIR)/idnatcntb_route_doc_test $(BUILD_DIR)/idnatb2_route_doc_test $(BUILD_DIR)/idnatb3_route_doc_test $(BUILD_DIR)/bgimgcnt_route_doc_test $(BUILD_DIR)/bgnatb_route_doc_test $(BUILD_DIR)/bgdecb_route_doc_test $(BUILD_DIR)/ownimgcnt_route_doc_test $(BUILD_DIR)/ownnatb_route_doc_test $(BUILD_DIR)/owndecb_route_doc_test $(BUILD_DIR)/bgdecc_route_doc_test $(BUILD_DIR)/bgdecnat_route_doc_test $(BUILD_DIR)/bgdecdec_route_doc_test $(BUILD_DIR)/owndecc_route_doc_test $(BUILD_DIR)/owndecnat_route_doc_test $(BUILD_DIR)/owndecdec_route_doc_test $(BUILD_DIR)/bgnatc_route_doc_test $(BUILD_DIR)/ownnatc_route_doc_test $(BUILD_DIR)/ownnatb2_route_doc_test $(BUILD_DIR)/ownnatdecb_route_doc_test $(BUILD_DIR)/bgbothc_route_doc_test $(BUILD_DIR)/bgbothnb_route_doc_test $(BUILD_DIR)/bgbothdb_route_doc_test $(BUILD_DIR)/ownbothc_route_doc_test $(BUILD_DIR)/ownbothnb_route_doc_test $(BUILD_DIR)/ownbothdb_route_doc_test $(BUILD_DIR)/fbgbothc_route_doc_test $(BUILD_DIR)/fbgbothnb_route_doc_test $(BUILD_DIR)/fbgbothdb_route_doc_test $(BUILD_DIR)/fownbothc_route_doc_test $(BUILD_DIR)/fownbothnb_route_doc_test $(BUILD_DIR)/fownbothdb_route_doc_test $(BUILD_DIR)/uownbothc_route_doc_test $(BUILD_DIR)/uownbothnb_route_doc_test $(BUILD_DIR)/uownbothdb_route_doc_test $(BUILD_DIR)/ubgbothc_route_doc_test $(BUILD_DIR)/ubgbothnb_route_doc_test $(BUILD_DIR)/ubgbothdb_route_doc_test $(BUILD_DIR)/unfailedbgidbothc_route_doc_test $(BUILD_DIR)/ubgidbothnb_route_doc_test $(BUILD_DIR)/ubgidbothdb_route_doc_test $(BUILD_DIR)/uownidbothc_route_doc_test $(BUILD_DIR)/uownidbothnb_route_doc_test $(BUILD_DIR)/uownidbothdb_route_doc_test $(BUILD_DIR)/fbgbothidc_route_doc_test $(BUILD_DIR)/fbgbothidnb_route_doc_test $(BUILD_DIR)/fbgbothidb_route_doc_test $(BUILD_DIR)/fownbothidc_route_doc_test $(BUILD_DIR)/fownbothidnb_route_doc_test $(BUILD_DIR)/fownbothidb_route_doc_test $(BUILD_DIR)/bgidbothc_route_doc_test $(BUILD_DIR)/bgidbothnb_route_doc_test $(BUILD_DIR)/bgidbothdb_route_doc_test $(BUILD_DIR)/ownidbothc_route_doc_test $(BUILD_DIR)/ownidbothnb_route_doc_test $(BUILD_DIR)/ownidbothdb_route_doc_test $(BUILD_DIR)/ownidcnt_route_doc_test $(BUILD_DIR)/ownidnatb_route_doc_test $(BUILD_DIR)/owniddecb_route_doc_test $(BUILD_DIR)/bgidcnt_route_doc_test $(BUILD_DIR)/bgidnatb_route_doc_test $(BUILD_DIR)/bgiddecb_route_doc_test $(BUILD_DIR)/fbgidcnt_route_doc_test $(BUILD_DIR)/fbgidnatb_route_doc_test $(BUILD_DIR)/fbgiddecb_route_doc_test $(BUILD_DIR)/fownidcnt_route_doc_test $(BUILD_DIR)/fownidnatb_route_doc_test $(BUILD_DIR)/fowniddecb_route_doc_test $(BUILD_DIR)/uownidcnt_route_doc_test $(BUILD_DIR)/core_snapshot $(BUILD_DIR)/v8_forged_handle_test
	./$(BUILD_DIR)/two_docs_test fixtures/welcome.html
	./$(BUILD_DIR)/scene_doc_id_test fixtures/welcome.html
	./$(BUILD_DIR)/ledger_doc_bytes_test fixtures/welcome.html
	./$(BUILD_DIR)/node_doc_id_test fixtures/welcome.html
	./$(BUILD_DIR)/sem_doc_id_test fixtures/welcome.html
	./$(BUILD_DIR)/node_info_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/node_read_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/node_write_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/handle_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/dispatch_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/dispatch_teardown_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doc_query_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doc_state_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/pointer_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doc_lifecycle_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/scene_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/residue_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/stage_timings_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/content_height_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/root_mint_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/create_node2_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/append_css_width_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/image_full_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/viewport_height_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/image_dims_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/viewport_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/root_font_size_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doc_mode_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/preferred_dark_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/semantic_epoch_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/budget_bytes_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/sandbox_limits_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doc_meta_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doc_charset_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/canvas_bg_node_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/hover_node_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/focused_node_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/selection_active_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/hover_rules_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/dirty_flags_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/selection_endpoint_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/trampoline_counters_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/dispatch_counters_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/collection_counts_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/storage_lengths_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/secondary_lengths_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/transient_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doc_meta_stamps_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doc_residue_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/listener_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/frame_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/image_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/css_rule_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doctype_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/attr_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/attr_pool_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/css_var_window_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/dispatch_path_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/slot_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/free_slot_value_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/image_src_range_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/atom_bucket_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/semantic_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/style_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/node_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/tab_record_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/css_rule_text_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/doctype_text_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/style_text_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/attr_text_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/remaining_slice_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/semantic_text_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/varsub_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/decoded_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/stress_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/outbuf_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/semarena_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/textbuf_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/cssbuf_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/gridbuf_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/atombuf_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/scriptflags_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/viewportwidth_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ledger_docs_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/attrdirected_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/semcount_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ledgercore_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/tabgpu_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/decimg_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/failimg_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/faildec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/failnat_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bothimg_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bothdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bothnat_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bothdecg_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fimgid_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fdecid_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fnatc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fnatd_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fnate_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fnatf_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/adonatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/adodedb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbothn_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbothd_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fdecnat_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fdecdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fnatdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fiddecnat_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fiddecdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fidnatdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fnatnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fidnatnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/imgidcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/idnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/iddecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/iddecc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/iddecnat_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/iddecdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totalnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totaldecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totaldecc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totalnatc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totalbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totalbothb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totalbothd_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailednb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfaileddecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfaileddecc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailednatc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfaileddecnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfaileddecdedb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailednatdecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailednatnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedidnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailediddecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedidcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailediddec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailediddecdecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedidnatnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedidbothnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedidbothdecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedidbothcntb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedidnatdecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedidnatcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totaldecnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totaldecdecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totalnatnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totalnatdecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/totalimgcntb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/idnatcntb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/idnatb2_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/idnatb3_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgimgcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgdecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownimgcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/owndecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgdecc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgdecnat_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgdecdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/owndecc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/owndecnat_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/owndecdec_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgnatc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownnatc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownnatb2_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownnatdecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fownbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fownbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fownbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/uownbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/uownbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/uownbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ubgbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ubgbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ubgbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/unfailedbgidbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ubgidbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ubgidbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/uownidbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/uownidbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/uownidbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgbothidc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgbothidnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgbothidb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fownbothidc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fownbothidnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fownbothidb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgidbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgidbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgidbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownidbothc_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownidbothnb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownidbothdb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownidcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/ownidnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/owniddecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgidcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgidnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/bgiddecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgidcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgidnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fbgiddecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fownidcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fownidnatb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/fowniddecb_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/uownidcnt_route_doc_test fixtures/welcome.html
	./$(BUILD_DIR)/core_snapshot fixtures/welcome.html
	./$(BUILD_DIR)/v8_forged_handle_test

$(BUILD_DIR)/two_docs_test: judges/multidoc/two_docs_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/two_docs_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/two_docs_test

$(BUILD_DIR)/scene_doc_id_test: judges/multidoc/scene_doc_id_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/scene_doc_id_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/scene_doc_id_test

$(BUILD_DIR)/ledger_doc_bytes_test: judges/multidoc/ledger_doc_bytes_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ledger_doc_bytes_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ledger_doc_bytes_test

$(BUILD_DIR)/node_doc_id_test: judges/multidoc/node_doc_id_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/node_doc_id_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/node_doc_id_test

$(BUILD_DIR)/sem_doc_id_test: judges/multidoc/sem_doc_id_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/sem_doc_id_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/sem_doc_id_test

$(BUILD_DIR)/node_info_doc_test: judges/multidoc/node_info_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/node_info_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/node_info_doc_test

$(BUILD_DIR)/node_read_doc_test: judges/multidoc/node_read_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/node_read_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/node_read_doc_test

$(BUILD_DIR)/node_write_doc_test: judges/multidoc/node_write_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/node_write_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/node_write_doc_test

$(BUILD_DIR)/handle_route_doc_test: judges/multidoc/handle_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/handle_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/handle_route_doc_test

$(BUILD_DIR)/dispatch_route_doc_test: judges/multidoc/dispatch_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/dispatch_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/dispatch_route_doc_test

$(BUILD_DIR)/dispatch_teardown_doc_test: judges/multidoc/dispatch_teardown_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/dispatch_teardown_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/dispatch_teardown_doc_test

$(BUILD_DIR)/doc_query_route_doc_test: judges/multidoc/doc_query_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doc_query_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doc_query_route_doc_test

$(BUILD_DIR)/doc_state_route_doc_test: judges/multidoc/doc_state_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doc_state_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doc_state_route_doc_test

$(BUILD_DIR)/pointer_route_doc_test: judges/multidoc/pointer_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/pointer_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/pointer_route_doc_test

$(BUILD_DIR)/doc_lifecycle_route_doc_test: judges/multidoc/doc_lifecycle_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doc_lifecycle_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doc_lifecycle_route_doc_test

$(BUILD_DIR)/scene_route_doc_test: judges/multidoc/scene_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/scene_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/scene_route_doc_test

$(BUILD_DIR)/residue_route_doc_test: judges/multidoc/residue_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/residue_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/residue_route_doc_test

$(BUILD_DIR)/stage_timings_route_doc_test: judges/multidoc/stage_timings_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/stage_timings_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/stage_timings_route_doc_test

$(BUILD_DIR)/content_height_route_doc_test: judges/multidoc/content_height_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/content_height_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/content_height_route_doc_test

$(BUILD_DIR)/root_mint_route_doc_test: judges/multidoc/root_mint_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/root_mint_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/root_mint_route_doc_test

$(BUILD_DIR)/create_node2_route_doc_test: judges/multidoc/create_node2_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/create_node2_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/create_node2_route_doc_test

$(BUILD_DIR)/append_css_width_route_doc_test: judges/multidoc/append_css_width_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/append_css_width_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/append_css_width_route_doc_test

$(BUILD_DIR)/image_full_route_doc_test: judges/multidoc/image_full_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/image_full_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/image_full_route_doc_test

$(BUILD_DIR)/viewport_height_route_doc_test: judges/multidoc/viewport_height_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/viewport_height_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/viewport_height_route_doc_test

$(BUILD_DIR)/image_dims_route_doc_test: judges/multidoc/image_dims_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/image_dims_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/image_dims_route_doc_test

$(BUILD_DIR)/viewport_route_doc_test: judges/multidoc/viewport_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/viewport_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/viewport_route_doc_test

$(BUILD_DIR)/root_font_size_route_doc_test: judges/multidoc/root_font_size_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/root_font_size_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/root_font_size_route_doc_test

$(BUILD_DIR)/doc_mode_route_doc_test: judges/multidoc/doc_mode_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doc_mode_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doc_mode_route_doc_test

$(BUILD_DIR)/preferred_dark_route_doc_test: judges/multidoc/preferred_dark_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/preferred_dark_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/preferred_dark_route_doc_test

$(BUILD_DIR)/semantic_epoch_route_doc_test: judges/multidoc/semantic_epoch_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/semantic_epoch_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/semantic_epoch_route_doc_test

$(BUILD_DIR)/budget_bytes_route_doc_test: judges/multidoc/budget_bytes_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/budget_bytes_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/budget_bytes_route_doc_test

$(BUILD_DIR)/sandbox_limits_route_doc_test: judges/multidoc/sandbox_limits_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/sandbox_limits_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/sandbox_limits_route_doc_test

$(BUILD_DIR)/doc_meta_route_doc_test: judges/multidoc/doc_meta_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doc_meta_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doc_meta_route_doc_test

$(BUILD_DIR)/doc_charset_route_doc_test: judges/multidoc/doc_charset_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doc_charset_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doc_charset_route_doc_test

$(BUILD_DIR)/canvas_bg_node_route_doc_test: judges/multidoc/canvas_bg_node_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/canvas_bg_node_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/canvas_bg_node_route_doc_test

$(BUILD_DIR)/hover_node_route_doc_test: judges/multidoc/hover_node_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/hover_node_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/hover_node_route_doc_test

$(BUILD_DIR)/focused_node_route_doc_test: judges/multidoc/focused_node_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/focused_node_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/focused_node_route_doc_test

$(BUILD_DIR)/selection_active_route_doc_test: judges/multidoc/selection_active_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/selection_active_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/selection_active_route_doc_test

$(BUILD_DIR)/hover_rules_route_doc_test: judges/multidoc/hover_rules_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/hover_rules_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/hover_rules_route_doc_test

$(BUILD_DIR)/dirty_flags_route_doc_test: judges/multidoc/dirty_flags_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/dirty_flags_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/dirty_flags_route_doc_test

$(BUILD_DIR)/selection_endpoint_route_doc_test: judges/multidoc/selection_endpoint_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/selection_endpoint_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/selection_endpoint_route_doc_test

$(BUILD_DIR)/trampoline_counters_route_doc_test: judges/multidoc/trampoline_counters_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/trampoline_counters_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/trampoline_counters_route_doc_test

$(BUILD_DIR)/dispatch_counters_route_doc_test: judges/multidoc/dispatch_counters_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/dispatch_counters_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/dispatch_counters_route_doc_test

$(BUILD_DIR)/collection_counts_route_doc_test: judges/multidoc/collection_counts_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/collection_counts_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/collection_counts_route_doc_test

$(BUILD_DIR)/storage_lengths_route_doc_test: judges/multidoc/storage_lengths_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/storage_lengths_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/storage_lengths_route_doc_test

$(BUILD_DIR)/secondary_lengths_route_doc_test: judges/multidoc/secondary_lengths_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/secondary_lengths_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/secondary_lengths_route_doc_test

$(BUILD_DIR)/transient_route_doc_test: judges/multidoc/transient_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/transient_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/transient_route_doc_test

$(BUILD_DIR)/doc_meta_stamps_route_doc_test: judges/multidoc/doc_meta_stamps_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doc_meta_stamps_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doc_meta_stamps_route_doc_test

$(BUILD_DIR)/doc_residue_route_doc_test: judges/multidoc/doc_residue_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doc_residue_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doc_residue_route_doc_test

$(BUILD_DIR)/listener_record_route_doc_test: judges/multidoc/listener_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/listener_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/listener_record_route_doc_test

$(BUILD_DIR)/frame_record_route_doc_test: judges/multidoc/frame_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/frame_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/frame_record_route_doc_test

$(BUILD_DIR)/image_record_route_doc_test: judges/multidoc/image_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/image_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/image_record_route_doc_test

$(BUILD_DIR)/css_rule_record_route_doc_test: judges/multidoc/css_rule_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/css_rule_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/css_rule_record_route_doc_test

$(BUILD_DIR)/doctype_record_route_doc_test: judges/multidoc/doctype_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doctype_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doctype_record_route_doc_test

$(BUILD_DIR)/attr_record_route_doc_test: judges/multidoc/attr_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/attr_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/attr_record_route_doc_test

$(BUILD_DIR)/attr_pool_record_route_doc_test: judges/multidoc/attr_pool_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/attr_pool_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/attr_pool_record_route_doc_test

$(BUILD_DIR)/css_var_window_route_doc_test: judges/multidoc/css_var_window_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/css_var_window_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/css_var_window_route_doc_test

$(BUILD_DIR)/dispatch_path_route_doc_test: judges/multidoc/dispatch_path_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/dispatch_path_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/dispatch_path_route_doc_test

$(BUILD_DIR)/slot_record_route_doc_test: judges/multidoc/slot_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/slot_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/slot_record_route_doc_test

$(BUILD_DIR)/free_slot_value_route_doc_test: judges/multidoc/free_slot_value_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/free_slot_value_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/free_slot_value_route_doc_test

$(BUILD_DIR)/image_src_range_route_doc_test: judges/multidoc/image_src_range_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/image_src_range_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/image_src_range_route_doc_test

$(BUILD_DIR)/atom_bucket_route_doc_test: judges/multidoc/atom_bucket_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/atom_bucket_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/atom_bucket_route_doc_test

$(BUILD_DIR)/semantic_record_route_doc_test: judges/multidoc/semantic_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/semantic_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/semantic_record_route_doc_test

$(BUILD_DIR)/style_record_route_doc_test: judges/multidoc/style_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/style_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/style_record_route_doc_test

$(BUILD_DIR)/node_record_route_doc_test: judges/multidoc/node_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/node_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/node_record_route_doc_test

$(BUILD_DIR)/tab_record_route_doc_test: judges/multidoc/tab_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/tab_record_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/tab_record_route_doc_test

$(BUILD_DIR)/css_rule_text_route_doc_test: judges/multidoc/css_rule_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/css_rule_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/css_rule_text_route_doc_test

$(BUILD_DIR)/doctype_text_route_doc_test: judges/multidoc/doctype_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/doctype_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/doctype_text_route_doc_test

$(BUILD_DIR)/style_text_route_doc_test: judges/multidoc/style_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/style_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/style_text_route_doc_test

$(BUILD_DIR)/attr_text_route_doc_test: judges/multidoc/attr_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/attr_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/attr_text_route_doc_test

$(BUILD_DIR)/remaining_slice_route_doc_test: judges/multidoc/remaining_slice_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/remaining_slice_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/remaining_slice_route_doc_test

$(BUILD_DIR)/semantic_text_route_doc_test: judges/multidoc/semantic_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/semantic_text_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/semantic_text_route_doc_test

$(BUILD_DIR)/varsub_route_doc_test: judges/multidoc/varsub_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/varsub_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/varsub_route_doc_test

$(BUILD_DIR)/decoded_route_doc_test: judges/multidoc/decoded_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/decoded_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/decoded_route_doc_test

$(BUILD_DIR)/v8_forged_handle_test: judges/multidoc/v8_forged_handle_test.c $(BUILD_DIR)/libhokka_v8.a $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) -O1 -g -Wall -Wextra -DHOKKA_WITH_V8 -I$(BUILD_DIR) -Ihost -Icore judges/multidoc/v8_forged_handle_test.c $(BUILD_DIR)/libhokka_v8.a $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) $(NET_LIBS) $(V8_SYS_LIBS) -lm -o $(BUILD_DIR)/v8_forged_handle_test

$(BUILD_DIR)/unfailedbothdb_route_doc_test: judges/multidoc/unfailedbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedbothdb_route_doc_test

$(BUILD_DIR)/unfaileddecnatb_route_doc_test: judges/multidoc/unfaileddecnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfaileddecnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfaileddecnatb_route_doc_test

$(BUILD_DIR)/unfaileddecdedb_route_doc_test: judges/multidoc/unfaileddecdedb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfaileddecdedb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfaileddecdedb_route_doc_test

$(BUILD_DIR)/unfailednatdecb_route_doc_test: judges/multidoc/unfailednatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailednatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailednatdecb_route_doc_test

$(BUILD_DIR)/unfailednatnatb_route_doc_test: judges/multidoc/unfailednatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailednatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailednatnatb_route_doc_test

$(BUILD_DIR)/unfailedidnatb_route_doc_test: judges/multidoc/unfailedidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidnatb_route_doc_test

$(BUILD_DIR)/unfailediddecb_route_doc_test: judges/multidoc/unfailediddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailediddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailediddecb_route_doc_test

$(BUILD_DIR)/unfailedidcnt_route_doc_test: judges/multidoc/unfailedidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidcnt_route_doc_test

$(BUILD_DIR)/unfailediddec_route_doc_test: judges/multidoc/unfailediddec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailediddec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailediddec_route_doc_test

$(BUILD_DIR)/unfailediddecdecb_route_doc_test: judges/multidoc/unfailediddecdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailediddecdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailediddecdecb_route_doc_test

$(BUILD_DIR)/unfailedidnatnatb_route_doc_test: judges/multidoc/unfailedidnatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedidnatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidnatnatb_route_doc_test

$(BUILD_DIR)/unfailedidbothnatb_route_doc_test: judges/multidoc/unfailedidbothnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedidbothnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidbothnatb_route_doc_test

$(BUILD_DIR)/unfailedidbothdecb_route_doc_test: judges/multidoc/unfailedidbothdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedidbothdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidbothdecb_route_doc_test

$(BUILD_DIR)/unfailedidbothcntb_route_doc_test: judges/multidoc/unfailedidbothcntb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedidbothcntb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidbothcntb_route_doc_test

$(BUILD_DIR)/unfailedidnatdecb_route_doc_test: judges/multidoc/unfailedidnatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedidnatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidnatdecb_route_doc_test

$(BUILD_DIR)/unfailedidnatcnt_route_doc_test: judges/multidoc/unfailedidnatcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedidnatcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidnatcnt_route_doc_test

$(BUILD_DIR)/totaldecnatb_route_doc_test: judges/multidoc/totaldecnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totaldecnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totaldecnatb_route_doc_test

$(BUILD_DIR)/totaldecdecb_route_doc_test: judges/multidoc/totaldecdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totaldecdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totaldecdecb_route_doc_test

$(BUILD_DIR)/totalnatnatb_route_doc_test: judges/multidoc/totalnatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totalnatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totalnatnatb_route_doc_test

$(BUILD_DIR)/totalnatdecb_route_doc_test: judges/multidoc/totalnatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totalnatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totalnatdecb_route_doc_test

$(BUILD_DIR)/totalimgcntb_route_doc_test: judges/multidoc/totalimgcntb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totalimgcntb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totalimgcntb_route_doc_test

$(BUILD_DIR)/idnatcntb_route_doc_test: judges/multidoc/idnatcntb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/idnatcntb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/idnatcntb_route_doc_test

$(BUILD_DIR)/idnatb2_route_doc_test: judges/multidoc/idnatb2_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/idnatb2_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/idnatb2_route_doc_test

$(BUILD_DIR)/idnatb3_route_doc_test: judges/multidoc/idnatb3_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/idnatb3_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/idnatb3_route_doc_test

$(BUILD_DIR)/bgimgcnt_route_doc_test: judges/multidoc/bgimgcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgimgcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgimgcnt_route_doc_test

$(BUILD_DIR)/bgnatb_route_doc_test: judges/multidoc/bgnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgnatb_route_doc_test

$(BUILD_DIR)/bgdecb_route_doc_test: judges/multidoc/bgdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgdecb_route_doc_test

$(BUILD_DIR)/ownimgcnt_route_doc_test: judges/multidoc/ownimgcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownimgcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownimgcnt_route_doc_test

$(BUILD_DIR)/ownnatb_route_doc_test: judges/multidoc/ownnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownnatb_route_doc_test

$(BUILD_DIR)/owndecb_route_doc_test: judges/multidoc/owndecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/owndecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/owndecb_route_doc_test

$(BUILD_DIR)/bgdecc_route_doc_test: judges/multidoc/bgdecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgdecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgdecc_route_doc_test

$(BUILD_DIR)/bgdecnat_route_doc_test: judges/multidoc/bgdecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgdecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgdecnat_route_doc_test

$(BUILD_DIR)/bgdecdec_route_doc_test: judges/multidoc/bgdecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgdecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgdecdec_route_doc_test

$(BUILD_DIR)/owndecc_route_doc_test: judges/multidoc/owndecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/owndecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/owndecc_route_doc_test

$(BUILD_DIR)/owndecnat_route_doc_test: judges/multidoc/owndecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/owndecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/owndecnat_route_doc_test

$(BUILD_DIR)/owndecdec_route_doc_test: judges/multidoc/owndecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/owndecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/owndecdec_route_doc_test

$(BUILD_DIR)/bgnatc_route_doc_test: judges/multidoc/bgnatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgnatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgnatc_route_doc_test

$(BUILD_DIR)/ownnatc_route_doc_test: judges/multidoc/ownnatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownnatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownnatc_route_doc_test

$(BUILD_DIR)/ownnatb2_route_doc_test: judges/multidoc/ownnatb2_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownnatb2_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownnatb2_route_doc_test

$(BUILD_DIR)/ownnatdecb_route_doc_test: judges/multidoc/ownnatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownnatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownnatdecb_route_doc_test

$(BUILD_DIR)/bgbothc_route_doc_test: judges/multidoc/bgbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgbothc_route_doc_test

$(BUILD_DIR)/bgbothnb_route_doc_test: judges/multidoc/bgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgbothnb_route_doc_test

$(BUILD_DIR)/bgbothdb_route_doc_test: judges/multidoc/bgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgbothdb_route_doc_test

$(BUILD_DIR)/ownbothc_route_doc_test: judges/multidoc/ownbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownbothc_route_doc_test

$(BUILD_DIR)/ownbothnb_route_doc_test: judges/multidoc/ownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownbothnb_route_doc_test

$(BUILD_DIR)/ownbothdb_route_doc_test: judges/multidoc/ownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownbothdb_route_doc_test

$(BUILD_DIR)/fbgbothc_route_doc_test: judges/multidoc/fbgbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothc_route_doc_test

$(BUILD_DIR)/fbgbothnb_route_doc_test: judges/multidoc/fbgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothnb_route_doc_test

$(BUILD_DIR)/fbgbothdb_route_doc_test: judges/multidoc/fbgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothdb_route_doc_test

$(BUILD_DIR)/fownbothc_route_doc_test: judges/multidoc/fownbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fownbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothc_route_doc_test

$(BUILD_DIR)/fownbothnb_route_doc_test: judges/multidoc/fownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothnb_route_doc_test

$(BUILD_DIR)/fownbothdb_route_doc_test: judges/multidoc/fownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothdb_route_doc_test

$(BUILD_DIR)/uownbothc_route_doc_test: judges/multidoc/uownbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/uownbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownbothc_route_doc_test

$(BUILD_DIR)/uownbothnb_route_doc_test: judges/multidoc/uownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/uownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownbothnb_route_doc_test

$(BUILD_DIR)/uownbothdb_route_doc_test: judges/multidoc/uownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/uownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownbothdb_route_doc_test

$(BUILD_DIR)/ubgbothc_route_doc_test: judges/multidoc/ubgbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ubgbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgbothc_route_doc_test

$(BUILD_DIR)/ubgbothnb_route_doc_test: judges/multidoc/ubgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ubgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgbothnb_route_doc_test

$(BUILD_DIR)/ubgbothdb_route_doc_test: judges/multidoc/ubgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ubgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgbothdb_route_doc_test

$(BUILD_DIR)/unfailedbgidbothc_route_doc_test: judges/multidoc/unfailedbgidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedbgidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedbgidbothc_route_doc_test

$(BUILD_DIR)/ubgidbothnb_route_doc_test: judges/multidoc/ubgidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ubgidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgidbothnb_route_doc_test

$(BUILD_DIR)/ubgidbothdb_route_doc_test: judges/multidoc/ubgidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ubgidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgidbothdb_route_doc_test

$(BUILD_DIR)/uownidbothc_route_doc_test: judges/multidoc/uownidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/uownidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownidbothc_route_doc_test

$(BUILD_DIR)/uownidbothnb_route_doc_test: judges/multidoc/uownidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/uownidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownidbothnb_route_doc_test

$(BUILD_DIR)/uownidbothdb_route_doc_test: judges/multidoc/uownidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/uownidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownidbothdb_route_doc_test

$(BUILD_DIR)/fbgbothidc_route_doc_test: judges/multidoc/fbgbothidc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgbothidc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothidc_route_doc_test

$(BUILD_DIR)/fbgbothidnb_route_doc_test: judges/multidoc/fbgbothidnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgbothidnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothidnb_route_doc_test

$(BUILD_DIR)/fbgbothidb_route_doc_test: judges/multidoc/fbgbothidb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgbothidb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothidb_route_doc_test

$(BUILD_DIR)/fownbothidc_route_doc_test: judges/multidoc/fownbothidc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fownbothidc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothidc_route_doc_test

$(BUILD_DIR)/fownbothidnb_route_doc_test: judges/multidoc/fownbothidnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fownbothidnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothidnb_route_doc_test

$(BUILD_DIR)/fownbothidb_route_doc_test: judges/multidoc/fownbothidb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fownbothidb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothidb_route_doc_test

$(BUILD_DIR)/bgidbothc_route_doc_test: judges/multidoc/bgidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgidbothc_route_doc_test

$(BUILD_DIR)/bgidbothnb_route_doc_test: judges/multidoc/bgidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgidbothnb_route_doc_test

$(BUILD_DIR)/bgidbothdb_route_doc_test: judges/multidoc/bgidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgidbothdb_route_doc_test

$(BUILD_DIR)/ownidbothc_route_doc_test: judges/multidoc/ownidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownidbothc_route_doc_test

$(BUILD_DIR)/ownidbothnb_route_doc_test: judges/multidoc/ownidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownidbothnb_route_doc_test

$(BUILD_DIR)/ownidbothdb_route_doc_test: judges/multidoc/ownidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownidbothdb_route_doc_test

$(BUILD_DIR)/ownidcnt_route_doc_test: judges/multidoc/ownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownidcnt_route_doc_test

$(BUILD_DIR)/ownidnatb_route_doc_test: judges/multidoc/ownidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ownidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownidnatb_route_doc_test

$(BUILD_DIR)/owniddecb_route_doc_test: judges/multidoc/owniddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/owniddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/owniddecb_route_doc_test

$(BUILD_DIR)/bgidcnt_route_doc_test: judges/multidoc/bgidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgidcnt_route_doc_test

$(BUILD_DIR)/bgidnatb_route_doc_test: judges/multidoc/bgidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgidnatb_route_doc_test

$(BUILD_DIR)/bgiddecb_route_doc_test: judges/multidoc/bgiddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bgiddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgiddecb_route_doc_test

$(BUILD_DIR)/fbgidcnt_route_doc_test: judges/multidoc/fbgidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgidcnt_route_doc_test

$(BUILD_DIR)/fbgidnatb_route_doc_test: judges/multidoc/fbgidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgidnatb_route_doc_test

$(BUILD_DIR)/fbgiddecb_route_doc_test: judges/multidoc/fbgiddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbgiddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgiddecb_route_doc_test

$(BUILD_DIR)/fownidcnt_route_doc_test: judges/multidoc/fownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownidcnt_route_doc_test

$(BUILD_DIR)/fownidnatb_route_doc_test: judges/multidoc/fownidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fownidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownidnatb_route_doc_test

$(BUILD_DIR)/fowniddecb_route_doc_test: judges/multidoc/fowniddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fowniddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fowniddecb_route_doc_test

$(BUILD_DIR)/uownidcnt_route_doc_test: judges/multidoc/uownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/uownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownidcnt_route_doc_test

$(BUILD_DIR)/core_snapshot: judges/multidoc/core_snapshot.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/core_snapshot.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/core_snapshot

test: all citations l10n-check l10n-test hardcoded-strings-check entities-test encoding-lexbor-test encoding-transport-test memory-history-test pointer-selection-test form-input-test image-transient-test page-click-test multidoc-test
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

semantic: all
	./$(BUILD_DIR)/hokka --semantic fixtures/welcome.html

ifeq ($(UNAME_S),Darwin)
run: macos-app
	open ./$(BUILD_DIR)/Hokka.app
else
run: linux-app
	./$(BUILD_DIR)/hokka-linux fixtures/welcome.html
endif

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

-include $(wildcard $(BUILD_DIR)/*.d $(BUILD_DIR)/cli/*.d)

$(BUILD_DIR)/stress_route_doc_test: judges/multidoc/stress_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/stress_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/stress_route_doc_test

$(BUILD_DIR)/outbuf_route_doc_test: judges/multidoc/outbuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/outbuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/outbuf_route_doc_test

$(BUILD_DIR)/semarena_route_doc_test: judges/multidoc/semarena_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/semarena_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/semarena_route_doc_test

$(BUILD_DIR)/textbuf_route_doc_test: judges/multidoc/textbuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/textbuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/textbuf_route_doc_test

$(BUILD_DIR)/cssbuf_route_doc_test: judges/multidoc/cssbuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/cssbuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/cssbuf_route_doc_test

$(BUILD_DIR)/gridbuf_route_doc_test: judges/multidoc/gridbuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/gridbuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/gridbuf_route_doc_test

$(BUILD_DIR)/atombuf_route_doc_test: judges/multidoc/atombuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/atombuf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/atombuf_route_doc_test

$(BUILD_DIR)/scriptflags_route_doc_test: judges/multidoc/scriptflags_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/scriptflags_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/scriptflags_route_doc_test

$(BUILD_DIR)/viewportwidth_route_doc_test: judges/multidoc/viewportwidth_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/viewportwidth_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/viewportwidth_route_doc_test

$(BUILD_DIR)/ledger_docs_route_doc_test: judges/multidoc/ledger_docs_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ledger_docs_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ledger_docs_route_doc_test

$(BUILD_DIR)/attrdirected_route_doc_test: judges/multidoc/attrdirected_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/attrdirected_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/attrdirected_route_doc_test

$(BUILD_DIR)/semcount_route_doc_test: judges/multidoc/semcount_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/semcount_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/semcount_route_doc_test

$(BUILD_DIR)/ledgercore_route_doc_test: judges/multidoc/ledgercore_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/ledgercore_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ledgercore_route_doc_test

$(BUILD_DIR)/tabgpu_route_doc_test: judges/multidoc/tabgpu_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/tabgpu_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/tabgpu_route_doc_test

$(BUILD_DIR)/decimg_route_doc_test: judges/multidoc/decimg_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/decimg_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/decimg_route_doc_test

$(BUILD_DIR)/failimg_route_doc_test: judges/multidoc/failimg_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/failimg_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/failimg_route_doc_test

$(BUILD_DIR)/faildec_route_doc_test: judges/multidoc/faildec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/faildec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/faildec_route_doc_test

$(BUILD_DIR)/failnat_route_doc_test: judges/multidoc/failnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/failnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/failnat_route_doc_test

$(BUILD_DIR)/bothimg_route_doc_test: judges/multidoc/bothimg_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bothimg_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bothimg_route_doc_test

$(BUILD_DIR)/bothdec_route_doc_test: judges/multidoc/bothdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bothdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bothdec_route_doc_test

$(BUILD_DIR)/bothnat_route_doc_test: judges/multidoc/bothnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bothnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bothnat_route_doc_test

$(BUILD_DIR)/bothdecg_route_doc_test: judges/multidoc/bothdecg_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/bothdecg_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bothdecg_route_doc_test

$(BUILD_DIR)/fimgid_route_doc_test: judges/multidoc/fimgid_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fimgid_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fimgid_route_doc_test

$(BUILD_DIR)/fdecid_route_doc_test: judges/multidoc/fdecid_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fdecid_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fdecid_route_doc_test

$(BUILD_DIR)/fbdec_route_doc_test: judges/multidoc/fbdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbdec_route_doc_test

$(BUILD_DIR)/fnatb_route_doc_test: judges/multidoc/fnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fnatb_route_doc_test

$(BUILD_DIR)/fnatc_route_doc_test: judges/multidoc/fnatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fnatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fnatc_route_doc_test

$(BUILD_DIR)/fnatd_route_doc_test: judges/multidoc/fnatd_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fnatd_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fnatd_route_doc_test

$(BUILD_DIR)/fnate_route_doc_test: judges/multidoc/fnate_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fnate_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fnate_route_doc_test

$(BUILD_DIR)/fbothc_route_doc_test: judges/multidoc/fbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbothc_route_doc_test

$(BUILD_DIR)/fbothn_route_doc_test: judges/multidoc/fbothn_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbothn_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbothn_route_doc_test

$(BUILD_DIR)/fbothd_route_doc_test: judges/multidoc/fbothd_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fbothd_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbothd_route_doc_test

$(BUILD_DIR)/fdecnat_route_doc_test: judges/multidoc/fdecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fdecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fdecnat_route_doc_test

$(BUILD_DIR)/fdecdec_route_doc_test: judges/multidoc/fdecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fdecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fdecdec_route_doc_test

$(BUILD_DIR)/fnatdec_route_doc_test: judges/multidoc/fnatdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fnatdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fnatdec_route_doc_test

$(BUILD_DIR)/fiddecnat_route_doc_test: judges/multidoc/fiddecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fiddecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fiddecnat_route_doc_test

$(BUILD_DIR)/fiddecdec_route_doc_test: judges/multidoc/fiddecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fiddecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fiddecdec_route_doc_test

$(BUILD_DIR)/fidnatdec_route_doc_test: judges/multidoc/fidnatdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fidnatdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fidnatdec_route_doc_test

$(BUILD_DIR)/fnatnatb_route_doc_test: judges/multidoc/fnatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fnatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fnatnatb_route_doc_test

$(BUILD_DIR)/fidnatnatb_route_doc_test: judges/multidoc/fidnatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fidnatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fidnatnatb_route_doc_test

$(BUILD_DIR)/imgidcnt_route_doc_test: judges/multidoc/imgidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/imgidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/imgidcnt_route_doc_test

$(BUILD_DIR)/idnatb_route_doc_test: judges/multidoc/idnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/idnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/idnatb_route_doc_test

$(BUILD_DIR)/iddecb_route_doc_test: judges/multidoc/iddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/iddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/iddecb_route_doc_test

$(BUILD_DIR)/iddecc_route_doc_test: judges/multidoc/iddecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/iddecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/iddecc_route_doc_test

$(BUILD_DIR)/iddecnat_route_doc_test: judges/multidoc/iddecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/iddecnat_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/iddecnat_route_doc_test

$(BUILD_DIR)/adodedb_route_doc_test: judges/multidoc/adodedb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/adodedb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/adodedb_route_doc_test

$(BUILD_DIR)/adonatb_route_doc_test: judges/multidoc/adonatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/adonatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/adonatb_route_doc_test

$(BUILD_DIR)/fnatf_route_doc_test: judges/multidoc/fnatf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/fnatf_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fnatf_route_doc_test

$(BUILD_DIR)/iddecdec_route_doc_test: judges/multidoc/iddecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/iddecdec_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/iddecdec_route_doc_test

$(BUILD_DIR)/totalnatb_route_doc_test: judges/multidoc/totalnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totalnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totalnatb_route_doc_test

$(BUILD_DIR)/totaldecb_route_doc_test: judges/multidoc/totaldecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totaldecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totaldecb_route_doc_test

$(BUILD_DIR)/totaldecc_route_doc_test: judges/multidoc/totaldecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totaldecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totaldecc_route_doc_test

$(BUILD_DIR)/totalnatc_route_doc_test: judges/multidoc/totalnatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totalnatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totalnatc_route_doc_test

$(BUILD_DIR)/totalbothc_route_doc_test: judges/multidoc/totalbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totalbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totalbothc_route_doc_test

$(BUILD_DIR)/totalbothb_route_doc_test: judges/multidoc/totalbothb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totalbothb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totalbothb_route_doc_test

$(BUILD_DIR)/totalbothd_route_doc_test: judges/multidoc/totalbothd_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/totalbothd_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/totalbothd_route_doc_test

$(BUILD_DIR)/unfailedc_route_doc_test: judges/multidoc/unfailedc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedc_route_doc_test

$(BUILD_DIR)/unfailednb_route_doc_test: judges/multidoc/unfailednb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailednb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailednb_route_doc_test

$(BUILD_DIR)/unfaileddecb_route_doc_test: judges/multidoc/unfaileddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfaileddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfaileddecb_route_doc_test

$(BUILD_DIR)/unfaileddecc_route_doc_test: judges/multidoc/unfaileddecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfaileddecc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfaileddecc_route_doc_test

$(BUILD_DIR)/unfailednatc_route_doc_test: judges/multidoc/unfailednatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailednatc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailednatc_route_doc_test

$(BUILD_DIR)/unfailedbothc_route_doc_test: judges/multidoc/unfailedbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedbothc_route_doc_test

$(BUILD_DIR)/unfailedbothnb_route_doc_test: judges/multidoc/unfailedbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) judges/multidoc/unfailedbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedbothnb_route_doc_test
