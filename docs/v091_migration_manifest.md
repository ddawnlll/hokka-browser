# Hokka v0.9.1 Repository Migration Manifest

- **Baseline commit:** `92a18b9` (`origin/main`)
- **Branch:** `refactor/v0.9.1-repository-architecture`
- **Original tracked files:** 1748 (393 moved, 1,355 retained in place)
- **Deleted original files:** 0
- **Naming collisions:** 0
- **Added documentation files:** `research/README.md`, `docs/v091_migration_manifest.md`

## Top-level distribution (before vs after)

| Directory / file | Before (`92a18b9`) | After (v0.9.1) |
|---|---:|---:|
| `.gitattributes` | 1 | 1 |
| `.github` | 4 | 4 |
| `.gitignore` | 1 | 1 |
| `AGENTS.md` | 1 | 1 |
| `CHANGELOG.md` | 1 | 1 |
| `CLAUDE.md` | 1 | 1 |
| `CONTRIBUTING.md` | 1 | 1 |
| `DESIGN.md` | 1 | 0 |
| `GEMINI.md` | 1 | 1 |
| `MORNING_REPORT.md` | 1 | 0 |
| `Makefile` | 1 | 1 |
| `README.md` | 1 | 1 |
| `STYLE.md` | 1 | 1 |
| `bench` | 11 | 0 |
| `benchmarks` | 0 | 11 |
| `cli` | 1 | 0 |
| `core` | 50 | 0 |
| `dependencies` | 0 | 44 |
| `docs` | 888 | 890 |
| `fixtures` | 52 | 0 |
| `hokka-site` | 61 | 0 |
| `host` | 55 | 0 |
| `i18n` | 3 | 0 |
| `judges` | 46 | 0 |
| `linux` | 2 | 0 |
| `macos` | 18 | 0 |
| `research` | 440 | 440 |
| `resources` | 0 | 4 |
| `scripts` | 14 | 0 |
| `src` | 0 | 143 |
| `tests` | 15 | 114 |
| `third_party` | 38 | 0 |
| `toolchain` | 3 | 3 |
| `tools` | 10 | 24 |
| `ui` | 1 | 0 |
| `website` | 0 | 61 |
| `windows` | 24 | 0 |

## Relocated files (393 moves)

| Existing path | Target path | Responsibility | Action | Dependencies | Verification |
|---|---|---|---|---|---|
| `DESIGN.md` | `docs/design_principles.md` | Auxiliary root documentation | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `MORNING_REPORT.md` | `docs/reports/MORNING_REPORT.md` | Auxiliary root documentation | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/_blank.html` | `benchmarks/results/_blank.html` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/gpu_host_gate1_hokka.jsonl` | `benchmarks/results/gpu_host_gate1_hokka.jsonl` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/gpu_host_gates.jsonl` | `benchmarks/results/gpu_host_gates.jsonl` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/step0_chrome_cdp.json` | `benchmarks/results/step0_chrome_cdp.json` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/step0_hokka_baseline.json` | `benchmarks/results/step0_hokka_baseline.json` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/stepA_dx12_perf.jsonl` | `benchmarks/results/stepA_dx12_perf.jsonl` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/stepB_dx12_memusage.jsonl` | `benchmarks/results/stepB_dx12_memusage.jsonl` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/stepB_vmmap_breakdown.jsonl` | `benchmarks/results/stepB_vmmap_breakdown.jsonl` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/stepC_gate1_ab.jsonl` | `benchmarks/results/stepC_gate1_ab.jsonl` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/stepD_composite_ring.txt` | `benchmarks/results/stepD_composite_ring.txt` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `bench/results/stepE_cmd_ring.jsonl` | `benchmarks/results/stepE_cmd_ring.jsonl` | Benchmark data / results | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `cli/hokka_cli.c` | `src/cli.c` | Headless CLI entry point | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/a11y_format.goose` | `src/accessibility/format.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/a11y_roles.goose` | `src/accessibility/roles.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/a11y_tree.goose` | `src/accessibility/tree.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/atoms.goose` | `src/document/atoms.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css.goose` | `src/css/cascade.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_apply.goose` | `src/css/apply.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_color.goose` | `src/css/color.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_keywords.goose` | `src/css/keywords.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_length.goose` | `src/css/length.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_parser.goose` | `src/css/parser.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_shorthands.goose` | `src/css/shorthands.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_style.goose` | `src/css/style.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_style_types.goose` | `src/css/style_types.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_tokens.goose` | `src/css/tokenizer.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/css_values.goose` | `src/css/values.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/dispatch.goose` | `src/events/dispatch.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/dom.goose` | `src/dom/tree.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/encoding.goose` | `src/character_encoding/decoding.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/encoding_lexbor.c` | `src/character_encoding/lexbor_bridge.c` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/entities.goose` | `src/html/entities.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/entities_test.goose` | `tests/unit/html/entities_test.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `core/foreign.goose` | `src/html/foreign_content.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/form.goose` | `src/html/forms.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/hokka.goose` | `src/app.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/hokka_l10n.c` | `src/localization/localization.c` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/hokka_l10n.h` | `src/localization/localization.h` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/hokka_l10n_tables.h` | `src/localization/tables.h` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/html.goose` | `src/html/parser.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/html_dom.goose` | `src/html/dom.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/html_dump.goose` | `src/html/dump.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/image.c` | `src/images/decoder.c` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/image.h` | `src/images/decoder.h` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/l10n.goose` | `src/localization/bridge.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/layout.goose` | `src/layout/engine.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/lifecycle.goose` | `src/document/lifecycle.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/limits.goose` | `src/limits.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/pointer.goose` | `src/input/pointer.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/selector_matcher.goose` | `src/css/selector_matcher.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/selector_parser.goose` | `src/css/selector_parser.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/semantic.goose` | `src/semantics/tree.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/semantic_names.goose` | `src/semantics/names.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/shaper.c` | `src/text/shaper.c` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/shaper.h` | `src/text/shaper.h` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/tags.goose` | `src/html/tags.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/tb_state.goose` | `src/html/tree_builder_state.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/tokenizer.goose` | `src/html/tokenizer.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/tree_builder.goose` | `src/html/tree_builder.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/types.goose` | `src/document/types.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/url.goose` | `src/url.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `core/utf8.goose` | `src/character_encoding/utf8.goose` | Goose engine core / portable C leaf | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `fixtures/bdi_inline.html` | `tests/fixtures/bdi_inline.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/cern_home.html` | `tests/fixtures/cern_home.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/cern_project.html` | `tests/fixtures/cern_project.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/css_cases.json` | `tests/fixtures/css_cases.json` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/demos.html` | `tests/fixtures/demos.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/google_font_demo.html` | `tests/fixtures/google_font_demo.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/google_font_demo_dark.html` | `tests/fixtures/google_font_demo_dark.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/google_search_static.html` | `tests/fixtures/google_search_static.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/html5lib_cases.json` | `tests/fixtures/html5lib_cases.json` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/exif_4000x3000_rot.jpg` | `tests/fixtures/image_display/exif_4000x3000_rot.jpg` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/exif_hero.html` | `tests/fixtures/image_display/exif_hero.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/manifest.json` | `tests/fixtures/image_display/manifest.json` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/reference/exif_rot_400x300.ppm` | `tests/fixtures/image_display/reference/exif_rot_400x300.ppm` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/reference/hero_jpeg.ppm` | `tests/fixtures/image_display/reference/hero_jpeg.ppm` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/reference/hero_jpeg_2x.ppm` | `tests/fixtures/image_display/reference/hero_jpeg_2x.ppm` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/reference/hero_png.ppm` | `tests/fixtures/image_display/reference/hero_png.ppm` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/reference/hero_png_2x.ppm` | `tests/fixtures/image_display/reference/hero_png_2x.ppm` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/scroll_100.html` | `tests/fixtures/image_display/scroll_100.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_display/width_only.html` | `tests/fixtures/image_display/width_only.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/alpha.html` | `tests/fixtures/image_memory/alpha.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/alpha_800x600.png` | `tests/fixtures/image_memory/alpha_800x600.png` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/hero_4000x3000.jpg` | `tests/fixtures/image_memory/hero_4000x3000.jpg` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/hero_4000x3000.png` | `tests/fixtures/image_memory/hero_4000x3000.png` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/hero_jpeg.html` | `tests/fixtures/image_memory/hero_jpeg.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/hero_png.html` | `tests/fixtures/image_memory/hero_png.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/manifest.json` | `tests/fixtures/image_memory/manifest.json` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/offscreen_1200x900.png` | `tests/fixtures/image_memory/offscreen_1200x900.png` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/offscreen_1600x1200.png` | `tests/fixtures/image_memory/offscreen_1600x1200.png` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/offscreen_many.html` | `tests/fixtures/image_memory/offscreen_many.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/repeated.html` | `tests/fixtures/image_memory/repeated.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/scroll.html` | `tests/fixtures/image_memory/scroll.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/sprite.html` | `tests/fixtures/image_memory/sprite.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/sprite_1024x1024.png` | `tests/fixtures/image_memory/sprite_1024x1024.png` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/text_only.html` | `tests/fixtures/image_memory/text_only.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/image_memory/tile_512x512.png` | `tests/fixtures/image_memory/tile_512x512.png` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/layout_box_model.html` | `tests/fixtures/layout_box_model.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/living-document.html` | `tests/fixtures/living-document.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/message_channel.html` | `tests/fixtures/message_channel.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/select_control.html` | `tests/fixtures/select_control.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/table-combined-spans.html` | `tests/fixtures/table-combined-spans.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/table-spans.html` | `tests/fixtures/table-spans.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/text_tr_iso8859_9.html` | `tests/fixtures/text_tr_iso8859_9.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/text_tr_utf8.html` | `tests/fixtures/text_tr_utf8.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/text_tr_windows1254.html` | `tests/fixtures/text_tr_windows1254.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/text_unicode_edge.html` | `tests/fixtures/text_unicode_edge.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/web_bench_docs.html` | `tests/fixtures/web_bench_docs.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/web_bench_live_app.html` | `tests/fixtures/web_bench_live_app.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/welcome.html` | `tests/fixtures/welcome.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/white_space_inherit.html` | `tests/fixtures/white_space_inherit.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/wikipedia_portal.assets.sha256` | `tests/fixtures/wikipedia_portal.assets.sha256` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/wikipedia_portal.html` | `tests/fixtures/wikipedia_portal.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `fixtures/wikipedia_wu_wei.html` | `tests/fixtures/wikipedia_wu_wei.html` | HTML/CSS/image test fixture | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/BLOG-README.md` | `website/BLOG-README.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/EDITORIAL-NOTES.md` | `website/EDITORIAL-NOTES.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/LOCALIZATION.md` | `website/LOCALIZATION.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/README.md` | `website/README.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/algebra.css` | `website/blog/algebra.css` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/algebra.js` | `website/blog/algebra.js` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/data/README.md` | `website/blog/data/README.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/data/algebra-of-damage-figures.csv` | `website/blog/data/algebra-of-damage-figures.csv` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/data/algebra-of-pixels-figures.csv` | `website/blog/data/algebra-of-pixels-figures.csv` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/data/algebra-of-pixels-figures.json` | `website/blog/data/algebra-of-pixels-figures.json` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/data/experiment-003-summary.csv` | `website/blog/data/experiment-003-summary.csv` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/editorial.css` | `website/blog/editorial.css` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/editorial.js` | `website/blog/editorial.js` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/index.de.html` | `website/blog/index.de.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/index.html` | `website/blog/index.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/index.tr.html` | `website/blog/index.tr.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/language.js` | `website/blog/language.js` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/llms.txt` | `website/blog/llms.txt` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/pixels-as-programs.html` | `website/blog/pixels-as-programs.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/research.css` | `website/blog/research.css` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/research.js` | `website/blog/research.js` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/rethinking-web-rendering.html` | `website/blog/rethinking-web-rendering.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-damage.de.html` | `website/blog/the-algebra-of-damage.de.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-damage.de.md` | `website/blog/the-algebra-of-damage.de.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-damage.html` | `website/blog/the-algebra-of-damage.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-damage.md` | `website/blog/the-algebra-of-damage.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-damage.tr.html` | `website/blog/the-algebra-of-damage.tr.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-damage.tr.md` | `website/blog/the-algebra-of-damage.tr.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-pixels.de.html` | `website/blog/the-algebra-of-pixels.de.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-pixels.de.md` | `website/blog/the-algebra-of-pixels.de.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-pixels.html` | `website/blog/the-algebra-of-pixels.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-pixels.md` | `website/blog/the-algebra-of-pixels.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-pixels.tr.html` | `website/blog/the-algebra-of-pixels.tr.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/the-algebra-of-pixels.tr.md` | `website/blog/the-algebra-of-pixels.tr.md` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/wpt-073.de.html` | `website/blog/wpt-073.de.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/wpt-073.html` | `website/blog/wpt-073.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/blog/wpt-073.tr.html` | `website/blog/wpt-073.tr.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/brand/hokka-mark-acik.svg` | `website/brand/hokka-mark-acik.svg` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/brand/hokka-mark-gece.svg` | `website/brand/hokka-mark-gece.svg` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/brand/hokka-mark-murekkep.svg` | `website/brand/hokka-mark-murekkep.svg` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/brand/hokka-mark.svg` | `website/brand/hokka-mark.svg` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/favicon.svg` | `website/favicon.svg` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/fonts/3y9K6as8bTXq_nANBjzKo3IeZx8z6up5BeSl9D4dj_x9PpZBMlGGInHWVyNJtvI.woff2` | `website/fonts/3y9K6as8bTXq_nANBjzKo3IeZx8z6up5BeSl9D4dj_x9PpZBMlGGInHWVyNJtvI.woff2` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/fonts/3y9K6as8bTXq_nANBjzKo3IeZx8z6up5BeSl9D4dj_x9PpZBMlGHInHWVyNJtvI.woff2` | `website/fonts/3y9K6as8bTXq_nANBjzKo3IeZx8z6up5BeSl9D4dj_x9PpZBMlGHInHWVyNJtvI.woff2` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/fonts/3y9K6as8bTXq_nANBjzKo3IeZx8z6up5BeSl9D4dj_x9PpZBMlGIInHWVyNJ.woff2` | `website/fonts/3y9K6as8bTXq_nANBjzKo3IeZx8z6up5BeSl9D4dj_x9PpZBMlGIInHWVyNJ.woff2` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/fonts/fonts.css` | `website/fonts/fonts.css` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-context-light.png` | `website/img/macos-context-light.png` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-context-light.webp` | `website/img/macos-context-light.webp` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-memory-light.png` | `website/img/macos-memory-light.png` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-memory-light.webp` | `website/img/macos-memory-light.webp` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-palette-light.png` | `website/img/macos-palette-light.png` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-palette-light.webp` | `website/img/macos-palette-light.webp` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-window-dark.png` | `website/img/macos-window-dark.png` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-window-dark.webp` | `website/img/macos-window-dark.webp` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-window-light.png` | `website/img/macos-window-light.png` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/img/macos-window-light.webp` | `website/img/macos-window-light.webp` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/index.html` | `website/index.html` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/og.png` | `website/og.png` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/tools/vendor.py` | `website/tools/vendor.py` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/vendor/ScrollTrigger.min.js` | `website/vendor/ScrollTrigger.min.js` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `hokka-site/vendor/gsap.min.js` | `website/vendor/gsap.min.js` | Website / research blog static artifact | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `host/ar_scc.c` | `src/compositing/ar_scc.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/ar_scc.h` | `src/compositing/ar_scc.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/chrome_doc.c` | `src/browser_interface/chrome_document.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/chrome_doc.h` | `src/browser_interface/chrome_document.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/chrome_shell.c` | `src/browser_interface/chrome_shell.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/chrome_shell.h` | `src/browser_interface/chrome_shell.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/damage.c` | `src/compositing/damage.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/damage.h` | `src/compositing/damage.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/devtools_core.c` | `src/developer_tools/core.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/devtools_core.h` | `src/developer_tools/core.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/devtools_host.c` | `src/developer_tools/host.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/devtools_host.h` | `src/developer_tools/host.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/devtools_html.c` | `src/developer_tools/html_view.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/devtools_html.h` | `src/developer_tools/html_view.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/devtools_ui.c` | `src/developer_tools/ui.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/devtools_ui.h` | `src/developer_tools/ui.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/hokka_backend.c` | `src/gpu/backend.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/hokka_backend.h` | `src/gpu/backend.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/hokka_js_abi.h` | `src/javascript/js_abi.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/hokka_js_v8.c` | `src/javascript/v8_abi.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/hokka_platform.h` | `src/operating_systems/platform_abi.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/hokka_v8.h` | `src/javascript/v8_runtime.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/js_prims.c` | `src/javascript/primitives.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/js_prims.h` | `src/javascript/primitives.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/l10n_detect_posix.c` | `src/operating_systems/posix/locale_detect.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/l10n_detect_posix.h` | `src/operating_systems/posix/locale_detect.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/l10n_settings.c` | `src/localization/settings.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/l10n_settings.h` | `src/localization/settings.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/net_broker.c` | `src/networking/broker.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/net_broker.h` | `src/networking/broker.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/page_menu.c` | `src/browser_interface/page_menu.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/page_menu.h` | `src/browser_interface/page_menu.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/page_pointer.c` | `src/input/page_pointer.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/page_pointer.h` | `src/input/page_pointer.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/scc_compiler.c` | `src/compositing/scc_compiler.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/scc_compiler.h` | `src/compositing/scc_compiler.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/scene_painter.c` | `src/rasterization/cpu/scene_painter.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/scene_painter.h` | `src/rasterization/cpu/scene_painter.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/shell_input.c` | `src/input/shell_input.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/shell_input.h` | `src/input/shell_input.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/v8-host/Cargo.lock` | `src/javascript/v8_host/Cargo.lock` | Rust V8 host staticlib crate | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/v8-host/Cargo.toml` | `src/javascript/v8_host/Cargo.toml` | Rust V8 host staticlib crate | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/v8-host/build.rs` | `src/javascript/v8_host/build.rs` | Rust V8 host staticlib crate | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/v8-host/src/dom_api.js` | `src/javascript/v8_host/src/dom_api.js` | Rust V8 host staticlib crate | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/v8-host/src/lib.rs` | `src/javascript/v8_host/src/lib.rs` | Rust V8 host staticlib crate | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/v8-host/src/main.rs` | `src/javascript/v8_host/src/main.rs` | Rust V8 host staticlib crate | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/v8-host/src/url_api.rs` | `src/javascript/v8_host/src/url_api.rs` | Rust V8 host staticlib crate | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/wgpu-native-418b61e8/PROVENANCE.txt` | `dependencies/wgpu_native/PROVENANCE.txt` | Vendored pinned wgpu-native dependency | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `host/wgpu-native-418b61e8/SHA256SUMS` | `dependencies/wgpu_native/SHA256SUMS` | Vendored pinned wgpu-native dependency | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `host/wgpu-native-418b61e8/include/webgpu/webgpu.h` | `dependencies/wgpu_native/include/webgpu/webgpu.h` | Vendored pinned wgpu-native dependency | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `host/wgpu-native-418b61e8/include/webgpu/wgpu.h` | `dependencies/wgpu_native/include/webgpu/wgpu.h` | Vendored pinned wgpu-native dependency | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `host/wgpu-native-418b61e8/lib/wgpu_native.dll` | `dependencies/wgpu_native/lib/wgpu_native.dll` | Vendored pinned wgpu-native dependency | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `host/wgpu-native-418b61e8/lib/wgpu_native.dll.lib` | `dependencies/wgpu_native/lib/wgpu_native.dll.lib` | Vendored pinned wgpu-native dependency | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `host/wgpu_present.c` | `src/gpu/wgpu_present.c` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `host/wgpu_present.h` | `src/gpu/wgpu_present.h` | Shared host C subsystem | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `i18n/catalogs/de-DE.json` | `resources/localization/catalogs/de-DE.json` | Localization catalog resource | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `i18n/catalogs/en-US.json` | `resources/localization/catalogs/en-US.json` | Localization catalog resource | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `i18n/catalogs/tr-TR.json` | `resources/localization/catalogs/tr-TR.json` | Localization catalog resource | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `judges/bench_browsers.py` | `tests/judges/bench_browsers.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/chrome_doc/chrome_doc_test.c` | `tests/judges/chrome_doc/chrome_doc_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/css_correctness_wpt_manifest.json` | `tests/web_platform/css_correctness_wpt_manifest.json` | Web Platform Tests runner / manifest | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `judges/devtools_html/devtools_html_test.c` | `tests/judges/devtools_html/devtools_html_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/devtools_judge.py` | `tests/judges/devtools_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/discovery.py` | `tests/judges/discovery.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/discovery_test.py` | `tests/judges/discovery_test.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/evidence_contract.py` | `tests/judges/evidence_contract.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/form_input_judge.c` | `tests/judges/form_input_judge.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/gpu_cmd_ring_test.cpp` | `tests/judges/gpu_cmd_ring_test.cpp` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/gpu_composite_test.cpp` | `tests/judges/gpu_composite_test.cpp` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/gpu_host_bench.cpp` | `tests/judges/gpu_host_bench.cpp` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/gpu_ondemand_test.cpp` | `tests/judges/gpu_ondemand_test.cpp` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/h0_runner.py` | `tests/judges/h0_runner.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/image_display_decode_judge.py` | `tests/judges/image_display_decode_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/image_memory_judge.py` | `tests/judges/image_memory_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/image_transient_test.c` | `tests/judges/image_transient_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/input_trace/input_trace_win_test.c` | `tests/judges/input_trace/input_trace_win_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/input_trace/script.golden` | `tests/judges/input_trace/script.golden` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/m2_net_judge.py` | `tests/judges/m2_net_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/m3_live_dom_judge.py` | `tests/judges/m3_live_dom_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/m4_lifecycle_judge.py` | `tests/judges/m4_lifecycle_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/memory_history_test.c` | `tests/judges/memory_history_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/memory_panel/memory_panel_test.c` | `tests/judges/memory_panel/memory_panel_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/message_channel_judge.py` | `tests/judges/message_channel_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/multidoc/core_snapshot.c` | `tests/judges/multidoc/core_snapshot.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/multidoc/two_docs_test.c` | `tests/judges/multidoc/two_docs_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/page_click_test.c` | `tests/judges/page_click_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/pointer_selection_judge.c` | `tests/judges/pointer_selection_judge.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/portal_chrome_reference.mjs` | `tests/judges/portal_chrome_reference.mjs` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/portal_native_window.swift` | `tests/judges/portal_native_window.swift` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/portal_visual_judge.py` | `tests/judges/portal_visual_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/regression_gate.py` | `tests/judges/regression_gate.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/run_judges.py` | `tests/judges/run_judges.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/security_sandbox_judge.py` | `tests/judges/security_sandbox_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/select_control_judge.py` | `tests/judges/select_control_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/shell_frame/shell_frame_test.c` | `tests/judges/shell_frame/shell_frame_test.c` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/tier_pixel_judge.py` | `tests/judges/tier_pixel_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/typography_judge.py` | `tests/judges/typography_judge.py` | Verification judge / harness | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `judges/v062_wpt_manifest.json` | `tests/web_platform/v062_wpt_manifest.json` | Web Platform Tests runner / manifest | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `judges/wpt071_manifest.json` | `tests/web_platform/wpt071_manifest.json` | Web Platform Tests runner / manifest | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `judges/wpt_cluster.py` | `tests/web_platform/wpt_cluster.py` | Web Platform Tests runner / manifest | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `judges/wpt_manifest.json` | `tests/web_platform/wpt_manifest.json` | Web Platform Tests runner / manifest | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `judges/wpt_manifest_gen.py` | `tests/web_platform/wpt_manifest_gen.py` | Web Platform Tests runner / manifest | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `judges/wpt_queue.py` | `tests/web_platform/wpt_queue.py` | Web Platform Tests runner / manifest | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `judges/wpt_runner.py` | `tests/web_platform/wpt_runner.py` | Web Platform Tests runner / manifest | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `linux/build-linux-app.sh` | `src/operating_systems/linux/build-linux-app.sh` | Linux X11/Cairo platform adapter | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `linux/hokka_linux.c` | `src/operating_systems/linux/main.c` | Linux X11/Cairo platform adapter | move | Updated imports/includes/build paths | Clean Linux build + test matrix |
| `macos/HokkaCommandLine.h` | `src/operating_systems/cocoa/HokkaCommandLine.h` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaCommandLine.m` | `src/operating_systems/cocoa/HokkaCommandLine.m` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaDevToolsView.h` | `src/operating_systems/cocoa/HokkaDevToolsView.h` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaDevToolsView.m` | `src/operating_systems/cocoa/HokkaDevToolsView.m` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaMemoryHistory.c` | `src/operating_systems/cocoa/HokkaMemoryHistory.c` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaMemoryHistory.h` | `src/operating_systems/cocoa/HokkaMemoryHistory.h` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaMemoryPanel.h` | `src/operating_systems/cocoa/HokkaMemoryPanel.h` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaMemoryPanel.m` | `src/operating_systems/cocoa/HokkaMemoryPanel.m` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaShellLayer.h` | `src/operating_systems/cocoa/HokkaShellLayer.h` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaShellLayer.m` | `src/operating_systems/cocoa/HokkaShellLayer.m` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaSidebar.h` | `src/operating_systems/cocoa/HokkaSidebar.h` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaSidebar.m` | `src/operating_systems/cocoa/HokkaSidebar.m` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/HokkaTheme.h` | `src/operating_systems/cocoa/HokkaTheme.h` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/Info.plist` | `src/operating_systems/cocoa/Info.plist` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/build-macos-app.sh` | `src/operating_systems/cocoa/build-macos-app.sh` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/main.m` | `src/operating_systems/cocoa/main.m` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/wgpu_renderer.h` | `src/operating_systems/cocoa/wgpu_renderer.h` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `macos/wgpu_renderer.m` | `src/operating_systems/cocoa/wgpu_renderer.m` | macOS Cocoa/Metal platform adapter | move | Updated imports/includes/build paths | NOT RUN (no macOS host) |
| `scripts/check-citations.py` | `tools/check-citations.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/check-hardcoded-strings.py` | `tools/check-hardcoded-strings.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/gen-charts.py` | `tools/gen-charts.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/gen-image-corpus.py` | `tools/gen-image-corpus.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/gen-image-display-charts.py` | `tools/gen-image-display-charts.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/gen-image-mem-charts.py` | `tools/gen-image-mem-charts.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/gen-l10n-tables.py` | `tools/gen-l10n-tables.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/gen-text-fixtures.py` | `tools/gen-text-fixtures.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/import_anser.py` | `tools/import_anser.py` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/install-goose.ps1` | `tools/install-goose.ps1` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/install-goose.sh` | `tools/install-goose.sh` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/install-v8.ps1` | `tools/install-v8.ps1` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/install-v8.sh` | `tools/install-v8.sh` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `scripts/wpt071-run-baseline.sh` | `tools/wpt071-run-baseline.sh` | Build, codegen, or check script | move | Updated imports/includes/build paths | Executed via Makefile targets |
| `tests/anser_a11y_test.goose` | `tests/unit/anser/anser_a11y_test.goose` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/anser_css_cascade_test.goose` | `tests/unit/anser/anser_css_cascade_test.goose` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/anser_css_parser_test.goose` | `tests/unit/anser/anser_css_parser_test.goose` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/anser_css_values_test.goose` | `tests/unit/anser/anser_css_values_test.goose` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/anser_entities_test.goose` | `tests/unit/anser/anser_entities_test.goose` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/anser_selector_test.goose` | `tests/unit/anser/anser_selector_test.goose` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/anser_tokenizer_test.goose` | `tests/unit/anser/anser_tokenizer_test.goose` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/anser_tree_builder_test.goose` | `tests/unit/anser/anser_tree_builder_test.goose` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/encoding_entities_test.py` | `tests/unit/html/encoding_entities_test.py` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/encoding_lexbor_test.c` | `tests/unit/character_encoding/lexbor_test.c` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/encoding_transport_test.c` | `tests/unit/character_encoding/transport_test.c` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/l10n_test.c` | `tests/unit/localization/l10n_test.c` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `tests/semantic_integration.html` | `tests/integration/semantic_integration.html` | Unit or integration test | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `tests/semantic_integration.py` | `tests/integration/semantic_integration.py` | Unit or integration test | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `tests/semantic_refs_test.c` | `tests/unit/semantics/refs_test.c` | Unit or integration test | move | Updated imports/includes/build paths | Executed (see PR verification matrix) |
| `third_party/anser/LICENSE` | `dependencies/anser/LICENSE` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/anser/NOTICE` | `dependencies/anser/NOTICE` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/anser/PIN` | `dependencies/anser/PIN` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/LICENSE` | `dependencies/lexbor/LICENSE` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/NOTICE` | `dependencies/lexbor/NOTICE` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/PIN` | `dependencies/lexbor/PIN` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/compat/lexbor_str_compat.c` | `dependencies/lexbor/compat/lexbor_str_compat.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/array.h` | `dependencies/lexbor/source/lexbor/core/array.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/base.h` | `dependencies/lexbor/source/lexbor/core/base.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/bst.h` | `dependencies/lexbor/source/lexbor/core/bst.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/def.h` | `dependencies/lexbor/source/lexbor/core/def.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/dobject.h` | `dependencies/lexbor/source/lexbor/core/dobject.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/lexbor.h` | `dependencies/lexbor/source/lexbor/core/lexbor.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/mem.h` | `dependencies/lexbor/source/lexbor/core/mem.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/mraw.h` | `dependencies/lexbor/source/lexbor/core/mraw.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/shs.c` | `dependencies/lexbor/source/lexbor/core/shs.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/shs.h` | `dependencies/lexbor/source/lexbor/core/shs.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/str.h` | `dependencies/lexbor/source/lexbor/core/str.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/str_res.h` | `dependencies/lexbor/source/lexbor/core/str_res.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/types.h` | `dependencies/lexbor/source/lexbor/core/types.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/core/utils.h` | `dependencies/lexbor/source/lexbor/core/utils.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/base.h` | `dependencies/lexbor/source/lexbor/encoding/base.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/config.cmake` | `dependencies/lexbor/source/lexbor/encoding/config.cmake` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/const.h` | `dependencies/lexbor/source/lexbor/encoding/const.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/decode.c` | `dependencies/lexbor/source/lexbor/encoding/decode.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/decode.h` | `dependencies/lexbor/source/lexbor/encoding/decode.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/encode.c` | `dependencies/lexbor/source/lexbor/encoding/encode.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/encode.h` | `dependencies/lexbor/source/lexbor/encoding/encode.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/encoding.c` | `dependencies/lexbor/source/lexbor/encoding/encoding.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/encoding.h` | `dependencies/lexbor/source/lexbor/encoding/encoding.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/multi.h` | `dependencies/lexbor/source/lexbor/encoding/multi.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/multi_res.c` | `dependencies/lexbor/source/lexbor/encoding/multi_res.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/range.h` | `dependencies/lexbor/source/lexbor/encoding/range.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/range_res.c` | `dependencies/lexbor/source/lexbor/encoding/range_res.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/res.c` | `dependencies/lexbor/source/lexbor/encoding/res.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/res.h` | `dependencies/lexbor/source/lexbor/encoding/res.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/single.h` | `dependencies/lexbor/source/lexbor/encoding/single.h` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `third_party/lexbor/source/lexbor/encoding/single_res.c` | `dependencies/lexbor/source/lexbor/encoding/single_res.c` | Vendored third-party dependency | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `ui/chrome/chrome.html` | `resources/chrome/chrome.html` | Privileged Hokka UI HTML resource | move | Updated imports/includes/build paths | Git rename + SHA-256 preserved |
| `windows/build-windows-app.ps1` | `src/operating_systems/win32/build-windows-app.ps1` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/chrome_uia.cpp` | `src/operating_systems/win32/chrome_uia.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/chrome_uia.h` | `src/operating_systems/win32/chrome_uia.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/devtools_win.cpp` | `src/operating_systems/win32/devtools_win.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/devtools_win.h` | `src/operating_systems/win32/devtools_win.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/gpu_canvas_ring.cpp` | `src/operating_systems/win32/gpu_canvas_ring.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/gpu_canvas_ring.h` | `src/operating_systems/win32/gpu_canvas_ring.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/gpu_cmd_ring.h` | `src/operating_systems/win32/gpu_cmd_ring.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/gpu_host.cpp` | `src/operating_systems/win32/gpu_host.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/gpu_host.h` | `src/operating_systems/win32/gpu_host.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/hokka_theme.h` | `src/operating_systems/win32/hokka_theme.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/hokka_ui.cpp` | `src/operating_systems/win32/hokka_ui.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/hokka_ui.h` | `src/operating_systems/win32/hokka_ui.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/image_win.cpp` | `src/operating_systems/win32/image_win.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/input_win.c` | `src/operating_systems/win32/input_win.c` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/input_win.h` | `src/operating_systems/win32/input_win.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/l10n_detect_win.cpp` | `src/operating_systems/win32/l10n_detect_win.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/l10n_detect_win.h` | `src/operating_systems/win32/l10n_detect_win.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/main.cpp` | `src/operating_systems/win32/main.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/shaper_win.cpp` | `src/operating_systems/win32/shaper_win.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/wgpu_renderer.cpp` | `src/operating_systems/win32/wgpu_renderer.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/wgpu_renderer.h` | `src/operating_systems/win32/wgpu_renderer.h` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/win-text-trace.cpp` | `src/operating_systems/win32/win-text-trace.cpp` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |
| `windows/win-text-trace.ps1` | `src/operating_systems/win32/win-text-trace.ps1` | Windows Win32/DX12 platform adapter | move | Updated imports/includes/build paths | NOT RUN (no Windows host) |

## Retained files summary (1,355 files kept in place)

| Path prefix | Count | Responsibility | Action |
|---|---:|---|---|
| `.gitattributes` | 1 | Repository root configuration / documentation | keep |
| `.github/ISSUE_TEMPLATE` | 1 | CI/Pages workflow or template | keep |
| `.github/pull_request_template.md` | 1 | CI/Pages workflow or template | keep |
| `.github/workflows` | 2 | CI/Pages workflow or template | keep |
| `.gitignore` | 1 | Repository root configuration / documentation | keep |
| `AGENTS.md` | 1 | Repository root configuration / documentation | keep |
| `CHANGELOG.md` | 1 | Repository root configuration / documentation | keep |
| `CLAUDE.md` | 1 | Repository root configuration / documentation | keep |
| `CONTRIBUTING.md` | 1 | Repository root configuration / documentation | keep |
| `GEMINI.md` | 1 | Repository root configuration / documentation | keep |
| `Makefile` | 1 | Repository root configuration / documentation | keep |
| `README.md` | 1 | Repository root configuration / documentation | keep |
| `STYLE.md` | 1 | Repository root configuration / documentation | keep |
| `docs/CAPABILITY_MATRIX.md` | 1 | Documentation / monograph / archive | keep |
| `docs/DEBT.md` | 1 | Documentation / monograph / archive | keep |
| `docs/PORTING.md` | 1 | Documentation / monograph / archive | keep |
| `docs/charts` | 4 | Documentation / monograph / archive | keep |
| `docs/evidence` | 590 | Documentation / monograph / archive | keep |
| `docs/monograph-0.7.0.md` | 1 | Documentation / monograph / archive | keep |
| `docs/monograph.md` | 1 | Documentation / monograph / archive | keep |
| `docs/provenance` | 1 | Documentation / monograph / archive | keep |
| `docs/research` | 261 | Documentation / monograph / archive | keep |
| `docs/screenshots` | 27 | Documentation / monograph / archive | keep |
| `research/backend-tiers` | 61 | Research code / raw experiment artifact | keep |
| `research/rendering-001` | 30 | Research code / raw experiment artifact | keep |
| `research/rendering-002` | 109 | Research code / raw experiment artifact | keep |
| `research/rendering-003` | 75 | Research code / raw experiment artifact | keep |
| `research/rendering-004` | 73 | Research code / raw experiment artifact | keep |
| `research/rendering-008` | 75 | Research code / raw experiment artifact | keep |
| `research/state-006` | 17 | Research code / raw experiment artifact | keep |
| `toolchain/SHA256SUMS` | 1 | Pinned toolchain version / checksums | keep |
| `toolchain/goose-version.txt` | 1 | Pinned toolchain version / checksums | keep |
| `toolchain/v8-version.txt` | 1 | Pinned toolchain version / checksums | keep |
| `tools/font_fuzz_shim.c` | 1 | Developer / conformance tool | keep |
| `tools/font_fuzz_target.goose` | 1 | Developer / conformance tool | keep |
| `tools/fuzz_font.py` | 1 | Developer / conformance tool | keep |
| `tools/gen_ucd_tables.py` | 1 | Developer / conformance tool | keep |
| `tools/html5lib.py` | 1 | Developer / conformance tool | keep |
| `tools/ucd_conformance.py` | 1 | Developer / conformance tool | keep |
| `tools/ucd_helpers.goose` | 1 | Developer / conformance tool | keep |
| `tools/ucd_runner.goose` | 1 | Developer / conformance tool | keep |
| `tools/unicode.goose` | 1 | Developer / conformance tool | keep |
| `tools/unicode_data.goose` | 1 | Developer / conformance tool | keep |

## Intentionally deferred architectural changes

1. **Single-Goose-application entry migration:** `src/app.goose` is the Goose core root compilation unit, but native hosts (`src/operating_systems/{linux/main.c,cocoa/main.m,win32/main.cpp}`) and `src/cli.c` still host `main()` and drive the core ABI. Moving ownership of `main` into Goose requires behavioral/runtime changes deferred beyond repository reorganization.
2. **Splitting oversized files:** `src/developer_tools/{core.c,ui.c}`, `src/layout/engine.goose`, `src/css/{cascade.goose,style.goose}`, `src/document/types.goose`, and the native shell entry points (`win32/main.cpp`, `cocoa/main.m`, `linux/main.c`) were relocated intact to preserve struct layouts, SoA organization, ABI, allocations, ordering, and macOS/Windows compatibility where no native compiler is available in this environment.
3. **Unimplemented target directories:** `scheduling/`, `workers/`, `scene/`, `rasterization/gpu/shaders/`, `agent/`, `storage/`, `security/`, `media/`, `canvas/`, `svg/`, `webgl/`, `webgpu/`, `mods/`, `processes/`, `operating_systems/{freedesktop,x11,wayland}/`, `src/memory_budget.goose`, `src/geometry.goose`, `src/command_line.goose`, and `src/operating_systems/platform_abi.goose` were intentionally NOT created as empty scaffolding.
4. **GPU-native rasterizer & unified rendering contract:** Not implemented in this reorganization PR.
5. **Global `memory_budget.goose` / `processes/shared_memory.goose`:** Not implemented in this reorganization PR.
6. **License file:** No repository-wide license has been selected by the project owner; no `LICENSE` file was invented.

## Pre-existing baseline failures (unchanged by reorganization)

1. `tests/judges/run_judges.py:45`: asserts title `"Hokka v0.7.0 — Developer Preview"`, actual fixture `tests/fixtures/welcome.html` title is `"Hokka v0.7.3 — Developer Preview"`.
2. `tests/judges/devtools_judge.py`: `UnicodeDecodeError: 'utf-8' codec can't decode byte 0xe2` when reading subprocess output in Python 3.13.
3. macOS and Windows native builds/tests: `NOT RUN` (no macOS or Windows runtime available on this Linux host).
