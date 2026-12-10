---
name: Evidence-backed change
about: A change that must satisfy the #70 evidence contract
labels: correctness
---

## Problem

<!-- Expected vs actual, exact reproduction. -->

## Scope and dependencies

- Issue(s):
- Canonical issue / dependencies:
- Out of scope:

## Proof of work (before / after)

<!-- At issue creation, show the current behavior and define the expected result. Before closing, attach or link the implementing PR's actual after evidence. Never present an expected result as measured. -->

| Before (actual) | After (actual, required before closure) |
| --- | --- |
| <!-- Screenshot, log, test failure or measured baseline. --> | <!-- Pending implementation; replace with comparable evidence. --> |

- Expected result / acceptance target:
- Reproduction (fixture or URL, steps, platform, viewport/DPI if visual):
- Evidence links (if not embedded):

## Evidence plan

- Change kind: <!-- visual | performance | nonvisual -->
- Base SHA:
- Candidate SHA (once known):
- Platforms available:
- Platforms genuinely BLOCKED and why:
- Commands that regenerate every artifact:

## Acceptance

- [ ] Actual before/after proof attached or linked from the implementing PR; missing required evidence remains BLOCKED
- [ ] `docs/evidence/issue-<n>/manifest.json` validates
- [ ] Visual: before + after full images, original-resolution crops, vision review
- [ ] Performance: metrics + raw data/chart; 20-run rule if required
- [ ] Nonvisual: trace/log/test output with timings and geometry/allocation data
- [ ] Independent reviewer separate from the author, verdict bound to base + head + gate + evidence
- [ ] No credentials, personal data or ephemeral-only links
