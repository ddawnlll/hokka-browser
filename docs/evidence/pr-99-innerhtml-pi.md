# #99 — processing instructions through `innerHTML`

Linux x86_64, Goose v2026.5, V8 136.0.0. Base `bafde7d` (after #166).

The core parser has emitted `NODE_PI` since the #161 parser slice, but the V8
host's `innerHTML` fragment parser treated `<?target data?>` as text. This
follow-up closes that gap:

- `set innerHTML` recognizes `<?…?>` and applies the core tokenizer's rules:
  a reserved target (`xml`, `xml-stylesheet`) or a missing delimiter becomes a
  bogus comment (`<!--?…?-->`), otherwise it creates a real
  `ProcessingInstruction` with target and data.
- `get innerHTML` serializes nodeType 7 back to `<?target data?>`.

`judges/m3_live_dom_judge.py` M3-9 sets
`<?xml-stylesheet …?><?pi  data ?>text`, asserts one bogus comment plus one PI,
round-trips the serialization twice, and checks the child count. It passes with
the rebuilt V8 host.

## Limits

- This is the existing minimal regex fragment parser, not a full HTML fragment
  parsing algorithm. `<template>`, table foster parenting and the rest of
  fragment parity remain open under #99.
- Only the V8 host path changed; the core parser was already correct.
