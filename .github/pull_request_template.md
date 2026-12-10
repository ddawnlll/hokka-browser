## What changed

<!-- One paragraph. Issue IDs, user-visible effect, and why this is the smallest complete change. -->

## Proof of work (required)

<!-- Show what changed directly in this PR. Paste real screenshots in the table for visual changes (same fixture, viewport, DPI, scale and relevant state). For nonvisual changes, use actual run logs, failing/passing tests, measurements or observable traces. For docs-only changes, link the before/after diff. No fabricated or illustrative screenshots as proof. -->

| Before | After |
| --- | --- |
| <!-- Base screenshot, log excerpt, metric or diff link. --> | <!-- Head screenshot, comparable log excerpt, metric or diff link. --> |

- What the evidence demonstrates:
- Fixture / workload and relevant conditions:
- Full-resolution screenshots or raw logs:
- Missing evidence / BLOCKED (reason, if any):

<!-- A feature without a prior implementation may show the missing capability or unsupported baseline. For a behavior-preserving refactor, show equivalent outputs. A diff alone is not runtime proof. -->

## Evidence manifest

- Manifest: `docs/evidence/issue-<n>/manifest.json`
- Issue(s):
- Base SHA:
- Head SHA:
- Platform(s):

## Commands run

```sh
# exact commands, in order
```

## Results

<!-- PASS/FAIL/BLOCKED per platform. Link the manifest as well as the visible proof above. -->

- Regression gate:
- Issue-specific judge/benchmark:
- WPT diff (if touched):
- Performance/RAM delta (if measured):
- Visual before/after and original-resolution crops (if visual):

## Independent review

- Reviewer session:
- Verdict bound to head + base + gate hash:
- Unread/limited evidence or genuine gaps:

## Architecture / safety

- [ ] Goose `v2026.5`; no Y8 re-entry; no new runtime dependency
- [ ] Tests added or changed are reviewed; no test weakening
- [ ] Human readability gate: changed first-party code follows STYLE.md §3 (descriptive names, no ambiguous abbreviations), with explicit control flow, visible ownership/cost and no gratuitous abstraction; readability-only refactors preserve behavior and ABI (N/A for docs-only changes)
- [ ] Comparable before/after proof is visible in the PR; missing required evidence remains BLOCKED
- [ ] Evidence validates: `python3 judges/evidence_contract.py docs/evidence/issue-<n>`
- [ ] Deliberate skips are marked `SKIP:` and added to the debt ledger
