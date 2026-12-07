# Local release evidence (#70)

The manifest binds a review to a **full base SHA, full head SHA, and hashes of the gate and raw evidence**. Use a clean, trusted copy of the validator. The release operator supplies the required platforms and a trusted SSH allowed-signers file outside both the checkout and bundle. Only an independent reviewer should have the signing key.

## Bundle template

- Top level: `base`, `head`, `issues` (issue references), `commands` (exact reproductions), `verdict` (`PASS`), `test_changes_reviewed` (boolean), `visual` (boolean), and `platforms` (map keyed by `Linux`, `Darwin` or `Windows`).
- Platform entry: `status`, `environment` (OS/hardware/toolchain), `gate` (output of `judges/regression_gate.py` at `head`), and nonempty `baseline` and `candidate` artifact lists. Each artifact is `{"path":"relative/file","sha256":"..."}`. Keep the original commands, pinned corpus IDs, normative references, before/after results and WPT delta with the raw evidence.
- CSS visual: set `visual: true`. Each platform adds a `visual` entry with `visual_reviewed: true`, `viewport`, `dpr`, `backing_size: [width,height]`, `theme`, `locale`, `fonts`, `reference_version`, `before`, `after`, `reference`, and `crops`. Before/after artifacts also declare `revision`. Each crop declares `rect_px: [x,y,width,height]` plus `before`, `after`, and `reference` artifacts at those native pixel dimensions. Inspect the complete originals **and** crops before signing.
- Performance: put raw before/after samples, timings, physical memory/RSS and any required charts in the baseline and candidate lists. Record exact workload/fixture, sampling conditions and run count. Do not mix platforms or denominator changes.
- Nonvisual: put the reduced repro and baseline failure in `baseline`, and the passing replay, logs, regression deltas and allocation/geometry traces as applicable in `candidate`. Explicitly review any modified test or fixture.

## Sign and validate

```sh
ssh-keygen -Y sign -f "$REVIEWER_KEY" -n hokka-evidence "$BUNDLE/manifest.json"
python3 judges/evidence_manifest.py "$BUNDLE/manifest.json" \
  --base "$BASE" --head "$HEAD" --platform Linux --platform Darwin \
  --reviewer "$REVIEWER" --allowed-signers "$ALLOWED_SIGNERS"
```

The manifest must be signed after public-safe redaction. Hashes detect substitutions, not fabricated evidence. Do not sign a blocked platform or mark a manual visual inspection complete based on a decoder check. Stage and archive the complete signed bundle locally by the SHA-256 of `manifest.json`; publish only reviewed public-safe artifacts to the authorized durable evidence location. No CI or automatic release is needed. On failure retain raw measurements, replace only stale/missing artifacts, regenerate the manifest and obtain a fresh review. Never copy the signing key into the bundle.
