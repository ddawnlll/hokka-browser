# Campaign cssRules + container surface — evidence

Base: `3f39755` · Branch: `campaign/cssrules-fonts` · WPT pinned
`7901dcf6` (v0.7.1 manifest `judges/wpt071_manifest.json`, unchanged —
denominator manifest untouched, verified by `git status`).

## Queue clusters triaged (exact repro)

Targeted set = the 94 `css_testharness` files whose WPT source mentions
`cssRules` or `styleSheets` (subset manifest in `build/target-manifest.json`,
same file list before/after). Before-run (`3f39755` binary) reproduces the
queue numbers exactly:

- `missing-api:cssRules` **583** — real: `document.styleSheets` and
  `<style>.sheet` were `undefined`, so `.cssRules` reads threw
  `Cannot read properties of undefined (reading 'cssRules')`
  (e.g. `conditional-CSSGroupingRule.html`, harness RUNNER_ERROR, 0 subtests).
- `missing-api:1` **1119** — runner artifact: 1116 of them are
  `test_font_family_parsing.html` subtests failing with
  `Cannot read properties of undefined (reading '1')` from
  `document.styleSheets[1]` (sheet list undefined → numeric index read).
  There is no API named `1`. Same shape for `missing-api:0` (262,
  `document.styleSheets[0].cssRules[0]` in `anb-parsing.html` etc.).
- `container` **819** (queue estimate) — `@container` *matching* already
  exists in Goose (`core/css_parser.goose` `css_parse_container_prelude` /
  `eval_container_query`, `core/css_style.goose` container context);
  what was missing is the CSSOM surface
  (`CSSContainerRule.containerName/containerQuery/conditions/conditionText`).
  `container-rule-cssom.html` aborted at `style_elm is not defined`
  (named window access also missing) before the fix.

## Picked fix (option a + c)

1. **CSSOM stylesheet surface** (`host/v8-host/src/dom_api.js` only):
   `document.styleSheets` (live `StyleSheetList`), `<style>.sheet` /
   `<link>.sheet` (`CSSStyleSheet` with `cssRules`/`insertRule`/
   `deleteRule`, href/type/disabled/ownerNode), `CSSRuleList`, and rule
   classes `CSSStyleRule` (selectorText/style), `CSSGroupingRule`
   (+ `CSSMediaRule.media`, `CSSSupportsRule.conditionText`),
   `CSSContainerRule` (containerName/containerQuery/conditionText/
   conditions — CSS Conditional 5), `CSSLayerBlockRule.name`,
   `CSSLayerStatementRule.nameList`, `CSSImportRule`
   (href/layerName/supportsText/media), `CSSNamespaceRule`,
   `CSSFontFaceRule`, `CSSKeyframesRule`/`CSSKeyframeRule`,
   `CSSPageRule`, `CSSCounterStyleRule`, `CSSFontFeatureValuesRule`,
   `CSSPropertyRule`, `CSSStyleDeclaration`
   (cssText/length/item/getPropertyValue/getPropertyPriority/setProperty/
   removeProperty + camelCase accessors), `CSSRule` type constants.
   insertRule enforces single-rule SyntaxError, IndexSizeError and
   HierarchyRequestError (Chromium-verified). Style element text is read
   live; insert/delete write back to the `<style>` text so the Goose
   engine observes mutations. Also: HTML named window access for `id`
   elements (setup-time install; `style_elm`, `testStyle` bare globals),
   `HTMLStyleElement`/`HTMLLinkElement` constructors, and a queued
   `load` event on stylesheet-element insertion (layer-cssom tests await it).
   Known subset limits (honest, deferred): external `<link>` sheets parse
   as empty (no fetch in JS CSSOM); selectorText setter does not yet
   validate An+B grammar (8/67 on anb-parsing, was 0/67); declaration
   validation is whitespace/`0px`-normalisation only (font `src:` validity
   and `el.style.fontFamily` setter parsing remain Goose-side gaps).
2. **Runner extractor fix** (`judges/wpt_runner.py`):
   `extract_missing_api` now drops purely numeric captures (`reading '1'`,
   `1 is not a function`), strips leading dots, and keeps the last dotted
   segment (`s.cssRules is not a function` → `cssRules`, was `s.cssRules`;
   `.cssRules …` → `cssRules`, was `.cssRules`). Unit evidence in
   `raw/extractor-check.txt`. This removes the phantom `missing-api:1`/
   `missing-api:0` clusters from future queue runs; the underlying
   failures they hid are the real cssRules surface above.

## Results (unchanged `wpt071_manifest.json` denominator)

Targeted 94-file cssRules/styleSheets set, before (`3f39755`) vs after:

- Before: **414/3793 (10.9%)**, missing APIs
  `[1:1119, cssRules:583, 0:262, insertRule:81, CSSStyleSheet:44, …]`
  — `raw/wpt-cssrules-before.json`
- After: **1882/4429 (42.5%)**, missing APIs
  `[previousElementSibling:31, cloneNode:27, conditionText:26, CSS:14, …]`
  — `missing-api:1`, `missing-api:0` and `cssRules` gone from top clusters
  — `raw/wpt-cssrules-after.json`
- **+1468 passing subtests across 41 gaining files, 0 losing files**
  (per-file table: `raw/wpt-cssrules-diff.tsv`). Largest:
  `test_font_family_parsing.html` 304→1116 (+812; remaining 1116 are
  `el.style.fontFamily`/`font` setter parsing — pre-existing inline-style
  gap, not CSSOM), `test_font_feature_values_parsing.html` 0→221,
  `attribute-case/cssom.html` 0→96 (40/40 files now fully passing include
  `001.html` 10/10, `conditional-CSSGroupingRule.html` 34/34,
  `supports-import-parsing.html` 24/24, `layer-rules-cssom.html` 9/9,
  `container-rule-cssom.html` 8/8).
- Denominator +636 because formerly RUNNER_ERROR files (0 subtests) now
  report real subtests; manifest file list unchanged.

Judge: `make test` green (exit 0; all judges + V8 judges pass).

## Not chosen

- (b) Container-query *matching*: already implemented in Goose; the
  missing piece was the CSSOM rule surface, delivered above. Remaining
  container failures (e.g. `at-container-serialization.html`) gate on
  `CSS.supports`/`CSSStyleSheet` constructor (`new CSSStyleSheet()` +
  `replaceSync`) in `cq-testcommon.js` — a separate surface, repro:
  `ReferenceError: CSS is not defined` at setup.
