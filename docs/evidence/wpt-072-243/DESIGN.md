# #243 — subdocument (iframe) design_status: BLOCKED pending approval

> Worker 1 (Architecture & Security), Hokka v0.7.2, worktree
> `/home/quant/src/hokka-w072-w1`, branch `feat/243-iframe-design`
> stacked on PR #248 `fa3b92a` (base `feat/wpt-foundation-071`).
> Pinned WPT `7901dcf61875fb2ace4a3cd4e3729c66fc9df06f`, denominator
> `judges/wpt071_manifest.json` unchanged.

## Verdict

**Subdocuments cannot be implemented invariant-clean today. This is a
BLOCKED report, not a design to build from.** True same-origin iframes
require variable documents, and the locked invariant (AGENTS.md §1,
monograph §9.2) reserves variable documents for *records in shared arrays
told apart by `doc_id`* — machinery that does not exist yet. Building the
minimal slice on the two existing fixed engines would violate that
invariant, and building it properly is a multi-subsystem change
(Goose doc records + V8 multi-realm lifecycle + origin broker), not a
smallest-correct-change patch.

What *was* implemented in this branch is the independent half of the
`missing-api:substr` cluster: `HTMLAnchorElement` URL reflection with
document-encoding query serialisation. That half needs no subdocument,
violates no invariant, and is verified below. The iframe half stays
blocked pending the approval-gated change named in §5.

---

## 1. #19 audit (security judges + subdocument-relevant boundaries)

**Finding: no false-positive security judges. Nothing was weakened; #19
stays open.**

Evidence (Linux, this worktree, `build/hokka` from `make -j3`):

| Check | Result |
|---|---|
| `python3 judges/security_sandbox_judge.py` | SEC-1..SEC-4 PASS, exit 0 |
| `./build/hokka --sandbox-probe` | `{"sandbox_applied":true,"blocked_read_passwd":true,"blocked_write_tmp":true}`, exit 0 |
| `javascript:` / `ftp:` / `data:` via `--semantic` | each rejected: `blocked URL scheme (only http, https, file allowed)`, non-zero |

Boundaries inspected:

- `judges/security_sandbox_judge.py` — SEC-1 (disposable Landlock/sandbox
  probe, strict `probe_status` validation incl. duplicate-key rejection),
  SEC-2 (scheme rejection), SEC-3 (1500-deep host HTML + NUL survives),
  SEC-4 (macOS default JS-off posture). All four test real denials; none
  fails on spec-compliant behaviour:
  - SEC-2 rejects `data:` only as a *top-level navigation* target through
    the CLI broker. That is the broker's documented policy
    (`host/net_broker.h`: "Only http://, https://, and file:// (when
    permitted) are allowed"), not a judge bug. `data:` documents are a
    navigation feature to add in the broker with origin rules — weakening
    SEC-2 to admit them would weaken a real boundary.
  - SEC-4 asserts `self.jsEnabled = YES` never appears in the first 1500
    chars after `applicationDidFinishLaunching`. Verified against
    `macos/main.m`: the launch path only calls `applyJudgeJSEnv`
    (itself gated on `HOKKA_JS=1` and `!g_no_js`); the runtime default
    remains off. Spec-compliant with the "no site isolation yet" posture.
- `cli/hokka_cli.c` — `--sandbox-probe` proves read/write succeed before
  restricting, then requires `EACCES`/`EPERM` denials (`probe_denied`);
  net policy flows through `host/net_broker.c` (scheme allowlist,
  per-hop `LOCAL_ONLY` re-checks, `CURLOPT_PROTOCOLS_STR http,https`).
  No false positive here.
- `host/js_prims.c` `hk_js_check_cors` / `hk_js_broker_fetch` — remote
  documents never reach `file://`; cross-origin requires
  `Access-Control-Allow-Origin: *` or the document origin. Correct.
- `host/v8-host/src/lib.rs` — one `ActiveVm` (isolate + context) and one
  `RealmState` per process; timers/modules keyed by that single realm.

`make test` (full gate) passes with this branch, including
`security_sandbox_judge.py`. **#19 is not closed and its gate is
unchanged.**

## 2. The entangled cluster, split (#243 repro)

Baseline (v0.7.1 raw): encoding `4044/779119` (225000 FAIL, 550057
NOTRUN), html `6112/15077`. Cluster `missing-api:substr` (216930 traces)
mixes **two independent defects**:

### 2a. `HTMLAnchorElement.search` — independent, FIXED in this branch

Repro (before): `a.href="https://example.com/?XabX"` → `a.search ===
undefined`, `a.search.substr(1)` throws
`TypeError: Cannot read properties of undefined (reading 'substr')`;
`getAttribute("href")` stayed `null` (plain JS expando, never reflected).
`HTMLAnchorElement` was `class … extends HTMLElement {}` — no URL
reflection at all (`host/v8-host/src/dom_api.js`).

This is **not** iframe-caused. Proven on pinned WPT before the fix:
`encoding/big5-encoder.html` 0/13 PASS, `iso-2022-jp-encoder.html` 0/12,
`eucjp-encode-href.html` 0/7392 — every subtest failing on
`a.search.substr`, none touching an iframe.

Fix (this PR): full WHATWG URL reflection on `HTMLAnchorElement`
(`href` reflects the content attribute; `origin/protocol/username/
password/host/hostname/port/pathname/search/hash` parse against the
document base; setters re-serialise), with the query serialised in the
**document encoding** per URL §5.5:

- `core/types.goose` + `core/encoding.goose` + `core/html.goose` +
  `core/dom.goose` + `core/hokka.goose`: the sniffed encoding (BOM →
  transport → `<meta>` prescan → UTF-8) is now persisted per document
  (`Engine.doc_encoding`, exported via `hokka_doc_encoding()`) instead of
  being discarded after decode. `dom_reset` clears it; both parse paths
  restore the just-sniffed value.
- `core/encoding_lexbor.c`: new leaf `hokka_encoding_encode_bytes()`
  (Lexbor encode, bounded window, stuck-encoder guard).
- `host/js_prims.{c,h}`: new `hk_js_encode_query()` — UTF-8 decode →
  per-codepoint mappability probe → whole-array encode per mappable run
  (ISO-2022-JP state stays continuous) → `&#NNNN;` replacements for
  unmappable points → percent-escape (C0 set + space/`"`/`#`/`<`/`>` for
  real bytes; `&`/`#`/`;` additionally escaped inside replacements).
- `host/v8-host/src/lib.rs`: `__hk_encode_query` callback (encoding id
  from the selected Goose document).
- `host/v8-host/src/url_api.rs`: `decodeForm` no longer uses
  `decodeURIComponent` (throws `URIError` on non-UTF-8 percent bytes such
  as Big5 `%A4%40`); WHATWG urlencoded parsing percent-decodes to bytes
  and reads UTF-8 with replacement, never throws.
- `judges/wpt_runner.py`: the local WPT server no longer sends
  `charset=utf-8` on `.html` (upstream wptserve doesn't either). The old
  header overrode every `<meta charset>` — for legacy-encoding suites
  that *is* the test ("test breaks if the server overrides this").
  Transport charset is step 2 of sniffing and `<meta>` is step 3, so
  Hokka behaved correctly; the harness lied. This is a runner-honesty
  fix in the v0.7.1 pattern, no denominator change.

After: `big5-encoder.html` **13/13 PASS**, `eucjp-encode-href.html`
**7392/7392 PASS**, `iso-2022-jp-encoder.html` **7/12 PASS** (5 residual
ISO-2022-JP escape-ordering failures around replacements — see §6).
UTF-8 probe: `a.search === "?XabX"`, snowman → `?%E2%98%83`.

### 2b. Iframe `contentWindow.location.search` — BLOCKED (see §3–§5)

`encode-form-common.js` creates `<iframe>`s, submits a `<form target>`
into them, and reads `iframe.contentWindow.location.search.substr(1)`
in `onload`. Today `HTMLIFrameElement` is an empty stub:
`contentWindow`, `contentDocument`, `src` are all `undefined`, no
navigation ever happens, `load` never fires for the frame. All 46 form
files stay NOTRUN (`RUNNER_TIMEOUT`, 0 PASS executed) — that part of the
216930 estimate genuinely needs subdocuments.

## 3. Why subdocuments are blocked: the exact invariants

1. **AGENTS.md §1 (locked, line 81) + monograph §9.2 [M:EXPORT_CONTRACT]:**
   "Each fixed document (page, chrome) owns a whole `Engine`; … A variable
   number of documents (iframes, `DOMParser`) will be records in shared
   arrays told apart by `doc_id`." Today there are exactly two engines:
   `eng_page`, `eng_chrome`, `DOC_COUNT = 2`, `hokka_doc_select` refuses
   anything else (`core/types.goose:618-623`, `core/hokka.goose:83`).
   An iframe is a *variable* document. There is no `doc_id` record array,
   no per-record node/slot/text/style storage, no free-list recycling.
   Implementing iframes in the page engine's arrays would let one
   document name another's nodes — precisely what #206 forbids ("Separate
   storage means no index from one document is valid in another (I9)").
   Reusing `eng_chrome` for iframes would corrupt the privileged chrome
   document and break its isolation. Both are invariant violations, not
   shortcuts.
2. **Monograph §6.1 + §9.2 one-way flow [M:Y8]:** one V8 isolate/context
   and one realm per document thread today (`ActiveVm`, `RealmState`,
   single `DOC_URL`, single `DOC_EPOCH` in `host/v8-host/src/lib.rs`).
   A same-origin iframe needs a second realm (its own `window`,
   `document`, `location`, timers, microtask queue) whose scripts run
   without re-entering Goose mid-dispatch. `install_dom_bindings` assumes
   exactly one global; `__hk_*` primitives resolve nodes in the *selected*
   engine only. Multi-realm here means: per-realm `DOC_URL`/epoch/timers,
   cross-realm wrapper identity rules (§5.1), and origin checks on every
   cross-realm property access. That is a host-runtime redesign, gated by
   #19's site-isolation requirement (§7: "Cross-site iframes … need
   dedicated tests"; "Being a different origin under the same site never
   grants automatic DOM access").
3. **Monograph §7.1 release gate:** subdocument navigation is network
   authority. Every iframe `src` crosses the broker, which binds origin
   to the navigation epoch and rejects IPC for stale epochs. A
   same-origin slice still needs epoch-bound navigation, sandbox
   attribute handling, and `srcdoc` policy — none of which exist. Shipping
   a fetch-without-epoch iframe would weaken the #19 boundary this task
   is forbidden to weaken.

## 4. Minimal design (for when approval lands)

Kept small on purpose; each item names its owner so the approval is of
scope, not of vibes.

- **Document ownership (Goose):** `doc_id` records in one shared array
  beside the two fixed engines. Each record owns its node/slot/text/
  style/attr ranges (slices into per-record arrays, or one arena with
  per-record free lists — to be measured, I8). `hokka_doc_select` grows
  to accept `doc_id >= 2`; exports dispatch on the record. Closing a
  record returns its slots to the free list and trims (I1). Handle tag
  gains a `doc_id` field (generation currently carries `DOC_CHROME_TAG`;
  widen deliberately, measure once). This is the bulk of the work and
  the reason this is approval-gated: it touches every `Engine&` consumer.
- **Navigation lifecycle (host trampoline):** `<iframe src>` /
  `srcdoc` / form-target submission creates a record, fetches through
  the broker under the *parent* document's origin + a fresh epoch,
  parses into the record, creates a V8 realm for it, fires `load` on the
  element then the inner `window`. `contentWindow`/`contentDocument`
  return the realm's window/document; cross-origin returns a restricted
  `WindowProxy` surface only (per HTML §7.3 cross-origin access list) —
  never the document. Removal of the element destroys the record.
- **Location:** per-realm `location` object bound to the record's URL;
  `search`/`pathname` reads are pure serialisation (reuse this PR's
  `hk_js_encode_query` with the *child* document's encoding).
- **Origin checks:** same-origin = scheme+host+port equal *and* both
  origins non-opaque (`about:blank` inherits the creator's origin;
  `srcdoc` inherits; sandboxed without `allow-same-origin` is opaque).
  Check happens in the broker/native registry, never trusted from the
  realm (§7). Cross-origin `contentDocument`/`location` access throws
  `SecurityError`.
- **Cleanup / memory bounds:** record count capped (start: 16 live
  subdocuments per top document); each record charged to the §6.3 ledger
  as its own owner; nested iframes count against the same cap; closing
  order arbitrary (destroy is generation-checked, §5.1). Exceeding the
  cap refuses the navigation (empty document), never evicts a live one.

## 5. Smallest approval-gated change

Approve **one** of:

- **(A) `doc_id` records in Goose (recommended first step):** land the
  record array + `hokka_doc_select(doc_id)` + handle-tag widening with
  *no* V8 multi-realm yet (records exist, parse, and dump; JS still sees
  one realm). Independently reviewable, ratchet-safe (§4a rule 1), and
  every later step composes on it.
- **(B) Full subdocument slice (A + multi-realm V8 + broker epochs):**
  one PR, much larger review surface, couples the Goose change to the
  #19 broker change.

Either approval should name the record-cap number and the handle-tag
layout, since both become hard to change once persisted in handles.

Explicitly **not** proposed: faking `contentWindow.location.search`
without a real subdocument. The encoding form suites would still need
real form submission/navigation semantics, and a fake would either lie
about the URL or grow a shadow navigation system — both worse than
BLOCKED.

## 6. Residuals and honest gaps

- `iso-2022-jp-encoder.html` 7/12: the 5 failures are escape-ordering
  around unmappable codepoints (SO/SI/ESC and U+FFFD in Roman state):
  expected `%26%2365533%3B` contiguous with the preceding `%1B(J~`, got
  an `%1B(B` reset interposed; and `\x0E/\x0F/\x1B` serialise as their
  codepoints (`%26%2314%3B…`) where the spec's ISO-2022-JP error handler
  emits the U+FFFD replacement. Root cause is the fresh-context probe in
  `hk_js_encode_query`: mappability is judged without encoder state.
  Fixing needs stateful probing (probe inside the run's own encoder
  context) — follow-up, not a blocker for the href families.
- Form-encoded suites (46 files) remain NOTRUN until §5 lands. Their
  subtests (`encode-form-common.js`) also need form-target navigation,
  which is part of the same subdocument work.
- No full encoding-suite before/after delta is claimed in this PR
  beyond the three files above; the suite run must be read from the
  raw report in `manifest.json` (denominator unchanged).

## 7. Commands and results (this PR)

```
make -j3
./build/hokka inspect konsol <probe> --js --json          # anchor/iframe repro
python3 judges/security_sandbox_judge.py                  # SEC-1..4 PASS
./build/hokka --sandbox-probe                             # all true, exit 0
# pinned WPT single files via judges/wpt_runner.py WptServer:
#   encoding/big5-encoder.html            0/13  -> 13/13 PASS
#   encoding/iso-2022-jp-encoder.html     0/12  -> 7/12 PASS
#   legacy-mb-japanese/.../eucjp-encode-href.html 0/7392 -> 7392/7392 PASS
#   legacy-mb-japanese/.../eucjp-encode-form.html RUNNER_TIMEOUT (iframe-blocked)
make encoding-lexbor-test                                 # incl. new encode vectors PASS
make test                                                 # full gate PASS
```

Regression gate: `make test` exit 0 (citations, l10n, hardcoded-strings,
entities, lexbor/transport encoding tests, judges incl. security, V8
judge). WPT diff: href families above; denominator
`judges/wpt071_manifest.json` untouched (sha256 in manifest). RAM/perf:
no measurement claimed (no new retained structures; per-document
encoding is one `i32` in the existing engine record; probe buffers are
transient and freed).
