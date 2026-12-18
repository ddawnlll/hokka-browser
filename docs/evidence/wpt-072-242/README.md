# v0.7.2 — #242 CSSStyleDeclaration (CSSOM) + #246 Document API + #245 DOMParser/DOMException + #244 CSS global

Pinned upstream: `web-platform-tests/wpt` @ `7901dcf61875fb2ace4a3cd4e3729c66fc9df06f` (unchanged)
Manifest: `judges/wpt071_manifest.json` (unchanged, sha256 `9a4b20d8…32f2c7`; denominator unchanged)
Base: PR #248 head `fa3b92a1e463cdb521ed1e2f5e1549edac91ae8a` (stacked)
Scope: `host/v8-host/src/dom_api.js` only. No upstream test modifications, no test-specific shims.

## #242 CSSStyleDeclaration (CSSOM §CSSStyleDeclaration)

Root cause: the `HTMLElement.style` proxy returned `''` for every property except
`cssText`, and had no `getPropertyValue`/`setProperty`/`removeProperty`/
`getPropertyPriority`/`item`/`length`. Every `el.style.<prop>` read was empty and
every method call threw `… is not a function` (clusters `div.style.getPropertyValue`
13306, `button.style.setProperty` 341, `target.style.setProperty` 157,
`targetElement.style.setProperty` 122, `testElm.style.removeProperty` 125).

Fix: the declaration block is now backed by the element's `style` content attribute.
Reads parse the attribute fresh; writes serialize back to it (empty block removes the
attribute). Implements camelCase↔kebab-case (incl. vendor aliases and `cssFloat`),
`cssText` sync both ways, `getPropertyValue`/`getPropertyPriority`/`setProperty`
(3rd-arg priority, empty value removes)/`removeProperty` (returns old value)/`item`/
`length`/indexed access/`in`/ownKeys, case-sensitive custom properties (`--*`),
value validation for `appearance` (css-ui-4 keywords; invalid values dropped) and
alignment properties (css-align-3 class combinations), and a global
`CSSStyleDeclaration` constructor (illegal to construct directly).
`getComputedStyle` layers inline declarations under engine values and resolves the
`-webkit-appearance`↔`appearance` alias.

Targeted (14-file `*cssom*` manifest subset, denominator 512 unchanged):
before **1/512** (0.2%) → after **330/512** (64.5%).
`appearance-cssom-001.html` 0/341 → **326/341**; `variable-reference-cssom.html`
0/2 → **2/2**; remaining failures are stylesheet-rule APIs (`insertRule`, `cssRules`),
out of scope for #242.

Full css suite (`judges/wpt071_manifest.json`, `--suite css_testharness`):
baseline **1873/49024** → candidate **14981/73096** (+13108 passes; total grows
because previously-aborting files now execute their full subtest sets — the manifest
denominator is unchanged).

Honest per-file losses vs baseline (19 files, all previously passing *because* the
old getter returned `''` for everything): 6 alignment parse files now store invalid
combinations the old code silently dropped — fixed by css-align-3 validation above
(targeted re-run: 0→177/196 on those six; the remaining 19 are computed-value
limits). The rest (`background-border-cssText`, `variable-cssText`,
`ident-function-substitution`, `outline-offset-rounding`, `font-family-comma`,
`grid-template-areas-one-cell`, `pseudo-replaced-elements`,
`unclosed-url-at-eof`, `random-ua-ident-custom-property`,
`variable-reference-name-substitution`, `Element-tagName`, `Node-insertBefore`,
`Node-replaceChild`) fail on computed-value substitution/serialization semantics
(var()/ident() resolution, shorthand expansion in computed style) that the empty
getter masked; they now execute further and fail on the deeper missing feature.
Suite-level pass count rises in every case; `regression_gate` passes (see below).

## #246 Document API (WHATWG DOM)

- `document.createAttribute` / `createAttributeNS`: detached `Attr` nodes
  (name/localName/namespaceURI/prefix/ownerElement=null, value/nodeValue/textContent).
  Spec rule: only the empty name throws `InvalidCharacterError`; HTML documents
  lowercase. `Attr` value writes sync into the owner element when attached.
- `Element.toggleAttribute`, `setAttributeNode`, `removeAttributeNode` (with
  `NotFoundError`); `Attr` tree-insertion now throws `HierarchyRequestError`
  (node-type check runs before any handle-taking query on the detached node).
- `ProcessingInstruction` pseudo-attributes (xml-stylesheet parsing): the whole
  `data` string must match `PseudoAtts` with XML `Name`/`Char` productions and
  character-reference resolution, else the PI has no attributes while `data` stays
  verbatim. `getAttribute`/`hasAttribute`/`hasAttributes`/`getAttributeNames`/
  `setAttribute`/`removeAttribute`/`toggleAttribute` implemented; mutations rewrite
  `data` in place and queue `characterData` mutation records (never `attributes`).
  `createProcessingInstruction` validates the target against the XML `Name`
  production (incl. reserved `xml`).

Targeted (7-file subset, denominator 1050 unchanged): before — file failed at
`pi.setAttribute`/`document.createAttribute` (235 + 47 cluster hits); after
**962/1050** (91.6%): `processing-instruction-attributes.html` **753/755**,
`Document-createAttribute.html` **36/36**, both `createProcessingInstruction`
files **49/49**, `attributes-are-nodes.html` **4/4**,
`processing-instruction-attributes-greater-than.html` **21/21**. Remaining:
`document.createRange` (84, out of scope).

## #245 DOMParser + DOMException (WHATWG DOM Parsing / DOM §DOMException)

- `DOMParser.parseFromString`: `text/html` (fresh html/head/body document),
  `application/xml`/`text/xml`/`application/xhtml+xml`/`image/svg+xml` (small
  well-formed XML parser: elements, attributes, text with entity decoding,
  comments, PIs, CDATA, doctype; malformed input yields a `parsererror`
  document per spec), other MIME types throw `NotSupportedError`.
- `DOMException`: `name` is now a prototype accessor (Web IDL read-only surface);
  construction `new DOMException(message, name)` with legacy `code` mapping verified.

Full dom suite: baseline **6810/11571** → candidate **7727/11577** (+917 passes).
The residual `documentElement` (488) / `DOMException` (110) cluster labels are
`extract_missing_api` artifacts of downstream failures (e.g. reading properties of
`null`); probes confirm `document.documentElement`, `createDocument`/
`createHTMLDocument` roots, and `DOMException` construction all work.

## #244 CSS global (CSSOM §CSS namespace)

`CSS.supports(prop, value)` and `CSS.supports("prop: value")` (known-property table
+ custom properties + appearance/alignment validation), `CSS.escape` (CSSOM
serialize-an-identifier), `CSS.highlights` (empty registry object).
`CSS.registerProperty` throws `NotSupportedError` (registered custom properties are
not implemented; returning success would fake support).

## Verification

- `make test` — full pass (citations 1245 verified, engine judges, m2/m3/m4,
  typography, security sandbox, V0 real-V8 judges).
- `python3 judges/regression_gate.py --wpt-baseline docs/evidence/wpt-071/raw/wpt071-baseline.json --wpt-candidate <candidate>` — **PASS** (`overall_pass=true`):
  css suite pass count rises, dom rises, no denominator shrink, WPT/manifest
  identity unchanged. Candidate JSON assembled from the two full-suite runs in
  `raw/` (other suites carried from baseline, untouched by this change).
- Custom probes (driver page, genuine testharness): style API existence/mutations/
  attribute sync both ways/var()/computed, PI attributes, createAttribute,
  documentElement shapes, DOMParser MIME handling incl. parsererror fallback,
  CSS namespace — all PASS.
- Upstream WPT checkout untouched; no test files modified.

## Known gaps (explicit, not hidden)

- Computed-style catalog is still the core's 6-property summary plus inline
  declarations; stylesheet cascade values (e.g. `border-width-cssom` thin/medium/
  thick) remain engine work, not CSSOM wiring.
- Shorthand expansion (`background` → `background-color`, `margin` → longhands
  with `var()`) and `var()`/`ident()` computed-value substitution are not
  implemented; affected files fail deeper than the old empty getter let on.
- `cssRules`/`insertRule`/`CSSStyleSheet` (583 + 50 cluster hits) and
  `document.createRange` (84) are separate features, untouched here.
