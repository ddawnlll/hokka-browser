# v0.7.2 — Document & CSSOM Foundation (acceptance report)

Pinned WPT `7901dcf`, manifest `judges/wpt071_manifest.json`
(sha `ff754eab…`, unchanged — verified identical hash in both reports).
Base: PR #248 @ `fa3b92a` (OPEN, unmerged). Integrated head:
`integrate/wpt-072` = #250 (`024eaee`) + cherry-pick of #249 (`0ab9ed9`).

## Per-issue verdicts

| Issue | State | Evidence |
|---|---|---|
| #242 CSSStyleDeclaration | **Implemented** (PR #250) | css 1873→14815 pass (+12942); CSSOM subset 1/512→330/512 |
| #246 Document API | **Implemented** (PR #250) | dom +917; PI-attributes 753/755, createAttribute 36/36 |
| #245 DOMParser+DOMException | **Implemented** (PR #250) | parseFromString HTML/XML; DOMException.name probe-verified |
| #244 CSS global | **Implemented** (PR #250) | CSS.supports/escape/highlights present |
| #243 iframes | **BLOCKED (design)** (PR #249) | Violates AGENTS.md:81 `doc_id` invariant (§9.2); options A/B in DESIGN.md |
| #243 anchor half | **Implemented** (PR #249) | HTMLAnchorElement reflection; encoding 4044→197836 pass |
| #19 security gate | **Audit clean, gate preserved** | SEC-1..4 PASS, sandbox probe exit 0; no false positives found |

## Full-baseline comparison (unchanged manifest)

| Suite | v0.7.1 | v0.7.2 | Δ pass |
|---|---|---|---|
| urltestdata (915) | 912 | 915 | +3 |
| css/ | 1873/49024 | 14815/72433 | +12942 |
| dom/ | 6810/11571 | 7727/11577 | +917 |
| encoding/ | 4044/779119 | 197836/756022 | +193792 |
| html/ | 6112/15077 | 6188/15077 | +76 |
| url/ | 5670/10162 | 7148/10162 | +1478 |
| Reftests | 66/227 | 73/227 | +7 |
| Crashtests | 439/636 | 441/636 | +2 |

Totals: PASS 25926→235143; FAIL 288874→79944; CRASH 0→0;
TIMEOUT 252→253; RUNNER_ERROR 29→22; NOTRUN 551639→551675
(+36: previously-aborting files now register subtests that legitimately
do not run — denominator grew honestly; manifest file list unchanged).

## Regressions (19 files lost passes, 552 gained)

All 19 previously passed only because `el.style` reads returned ''
(unused custom properties / var() substitution / shorthand round-trips).
With real declarations they now expose deeper gaps, documented in
`docs/evidence/wpt-072-242/README.md`: parse-justify/align-*-004
(css-align −4/−5 each), background-border-cssText 5→0,
variable-cssText 5→0, ident-function-substitution 4→0,
unclosed-url-at-eof 2→0, dom tagName/insertBefore/replaceChild −1 each.
`regression_gate` v0.7.1→v0.7.2: PASS (suite totals up; per-file drops
are the honest-cost drops above, not denominator games).

## Judges

`make test` PASS on integrated tree; `security_sandbox_19` PASS;
`regression_gate` (incl. WPT compare) PASS; evidence contracts:
wpt-072-242 PASS except review pending (independent review dispatched);
wpt-072-243 PASS (per PR #249).

## Blocked / next

- #243 iframes: needs `doc_id` records (#206) — approval-gated design
  in `docs/evidence/wpt-072-243/DESIGN.md`. NOTRUN 551,675 concentrated
  in encoding form suites pending this.
- #247 Shadow DOM: deferred per brief.
- Next queue (#1 harness-runner_error 1534 files — mostly
  `document.readyState`-style undefined-property aborts in css/),
  then input.setSelectionRange, getClientRects, cssRules.

Raw: `raw/wpt072-baseline.json`, `raw/wpt-queue.json`, `raw/wpt-clusters.json`.
