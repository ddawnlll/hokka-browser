# Hokka evidence contract (#70)

This is the contract every non-trivial change follows before it is reviewed
or merged. It turns the old conventions into files a validator can check.

```sh
make evidence-validate          # self-test + all committed examples
python3 judges/evidence_contract.py docs/evidence/issue-<n>
python3 judges/evidence_contract.py --no-review docs/evidence/issue-<n>
```

The validator exits `0` only when every manifest is accepted. It never edits
evidence, never uploads anything and never uses the network.

## Where evidence lives

Put one directory per issue beside the code:

```
docs/evidence/issue-<n>/
  manifest.json           # the contract object described below
  raw/...                 # logs, traces, CSV/JSON, full screenshots
  crops/...               # original-resolution crops of raw screenshots
  charts/...              # generated SVG/PNG charts
```

Artifacts are content-addressed: the manifest records each file's SHA-256 and
byte count, and the validator recomputes both. Re-running a command must not
silently change a reviewed artifact; regenerate, update the manifest, and get
a fresh review instead.

## Manifest shape

```jsonc
{
  "schema": "hokka.evidence/v1",
  "issue": 70,
  "title": "Short human title",
  "change_kind": "visual",              // visual | performance | nonvisual
  "base_sha": "40 lowercase hex",
  "head_sha": "40 lowercase hex",
  "author": "implementation-session",
  "platform": {
    "os": "linux",
    "arch": "x86_64",
    "runtime": "native",                 // native | headless
    "device": "optional hardware description"
  },
  "commands": ["exact command", "..."],
  "gate": {
    "inputs": [
      { "path": "judges/run_judges.py", "sha256": "..." }
    ],
    "hash": "sha256 of sorted path+sha pairs"
  },
  "artifacts": [
    {
      "path": "raw/before.png",
      "kind": "image",                   // image | data
      "role": "full",                    // full | crop | chart | data | log
      "stage": "before",                 // before | after | reference | candidate
      "sha256": "...", "bytes": 1234,
      "width": 900, "height": 700,
      "source_sha": "base_sha for before; head_sha for after/candidate",
      "capture": "hokka --render-ppm + converter"
    },
    {
      "path": "crops/before-heading.png",
      "kind": "image", "role": "crop", "stage": "before",
      "sha256": "...", "bytes": 456,
      "width": 320, "height": 90,
      "source": "raw/before.png",
      "crop": { "x": 40, "y": 60, "w": 320, "h": 90 }
    },
    {
      "path": "raw/summary.json",
      "kind": "data", "role": "data", "stage": "candidate",
      "sha256": "...", "bytes": 789
    }
  ],
  "metrics": [                          // required for change_kind=performance
    { "name": "peak_rss", "unit": "MiB", "baseline": 63.2, "candidate": 61.9 }
  ],
  "tests": {
    "changed": false,
    "reviewed": true,
    "reviewer": "independent-session",
    "note": "why tests changed, if they did"
  },
  "review": {
    "verdict": "PASS",                  // PASS | FAIL | BLOCKED
    "reviewer": "independent-session",
    "reviewer_session": "clean run id",
    "independent_of_author": true,
    "permissions": "read-only",
    "base_sha": "...",
    "head_sha": "...",
    "gate_hash": "...",
    "evidence_sha256": "digest of the artifact path+sha set",
    "vision_read": ["raw/before.png", "raw/after.png", "crops/before-heading.png"],
    "reviewed_at": "2026-12-07T00:00:00Z"
  }
}
```

### Per-kind minimum

| Kind | Minimum evidence |
|---|---|
| `visual` | before and after full PNGs from `base_sha`/`head_sha`, at least one differing pair, at least one original-resolution crop, every full image and crop listed in `review.vision_read` |
| `performance` | non-empty `metrics`, plus raw data and/or a chart artifact; the 20-run rule still applies when the issue demands it |
| `nonvisual` | a machine-readable trace/log/data artifact; commands and platform must be explicit |

### What the validator rejects

- missing or malformed `base_sha` / `head_sha`, base equal to head, or either
  one not a commit object in this repository;
- missing/generic platform, missing commands, missing gate binding, a gate
  input outside the repository (including via symlink), or a gate that binds
  no `judges/` file;
- any artifact whose file is missing, has a different size or SHA-256, or
  resolves outside its evidence directory (absolute, `..`, or symlink);
- a full image whose `source_sha` is not the matching base/head (stale or
  copied-forward screenshot);
- a flat, all-one-colour placeholder image;
- a crop that is scaled, outside its source bounds, from another stage, or
  whose pixels do not match the claimed source region;
- a requested manifest path that does not exist (never silently skipped);
  malformed manifests fail closed, one `[FAIL]` line per file;
- a visual change with identical before/after images;
- a performance change without measured metrics;
- an unreviewed test change;
- a review that is the author, not bound to the current head, gate hash or
  evidence digest, or that did not read every visual full image and crop.

## Independent review

The reviewer runs in a separate clean session with read access to the
candidate tree and evidence, and no implementation role. `permissions` is
`read-only`; a reviewer with write access to the implementation is not
independent. The verdict names
the exact `base_sha`, `head_sha`, `gate_hash` and `evidence_sha256` it
reviewed. Any push, artifact change or gate/test edit invalidates the verdict;
re-review and update the manifest instead of carrying the old PASS forward.
`FAIL` and `BLOCKED` are never merged or converted into PASS by omission.

For visual work the reviewer opens the original full-resolution images and
the original-resolution crops with vision, then lists them in
`vision_read`. Site-only inspection, thumbnails and diff screenshots do not
count.

## Automatic upload and failure recovery

- **Check:** `make evidence-validate` runs the contract self-test and every
  committed example. It is the check the owner's manual-only workflow can
  call before publishing a mirror artifact; #70 itself does not modify CI.
- **Durable route:** commit evidence under `docs/evidence/issue-<n>/` in the
  PR. This is the source of truth and is content-addressed by the manifest.
- **Mirror route:** the owner's manual-only cross-platform workflow uploads
  evidence directories as build artifacts, but its paths are hardcoded today
  (`docs/evidence/issue-126` and `docs/evidence/issue-127` in
  `.github/workflows/ci.yml`). To mirror a new issue, add its directory to
  the workflow's upload steps in the same PR. A mirror is convenience only;
  a PR is not accepted because an ephemeral artifact link exists.
- **Redaction:** never commit credentials, cookies, tokens, personal data or
  private page content. Crop or redact before hashing, then record the
  redaction in `commands` or a note.
- **Missing or stale artifact:** regenerate it with the recorded command,
  update `sha256`/`bytes`/dimensions, and re-review. Do not hand-edit pixels.
- **Missing platform:** report `BLOCKED` for that platform. A missing runtime
  is not a pass.
- **Validator failure:** fix the manifest or the evidence; do not relax the
  check. If a rule is genuinely wrong, change this contract and the validator
  together in a reviewed PR.

## Templates and examples

- `.github/ISSUE_TEMPLATE/evidence-change.md`
- `.github/pull_request_template.md`
- `docs/evidence/examples/visual/manifest.json`
- `docs/evidence/examples/performance/manifest.json`
- `docs/evidence/examples/nonvisual/manifest.json`

The examples are validated by `make evidence-validate`; they are illustrative
and use synthetic artifacts, not claims about a real candidate.
