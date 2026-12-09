## What changed

<!-- One paragraph. Issue IDs, user-visible effect, and why this is the smallest complete change. -->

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

<!-- PASS/FAIL/BLOCKED per platform. Link the manifest, not a screenshot folder. -->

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
- [ ] Evidence validates: `python3 judges/evidence_contract.py docs/evidence/issue-<n>`
- [ ] Deliberate skips are marked `SKIP:` and added to the debt ledger
