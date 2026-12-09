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

## Evidence plan

- Change kind: <!-- visual | performance | nonvisual -->
- Base SHA:
- Candidate SHA (once known):
- Platforms available:
- Platforms genuinely BLOCKED and why:
- Commands that regenerate every artifact:

## Acceptance

- [ ] `docs/evidence/issue-<n>/manifest.json` validates
- [ ] Visual: before + after full images, original-resolution crops, vision review
- [ ] Performance: metrics + raw data/chart; 20-run rule if required
- [ ] Nonvisual: trace/log/test output with timings and geometry/allocation data
- [ ] Independent reviewer separate from the author, verdict bound to base + head + gate + evidence
- [ ] No credentials, personal data or ephemeral-only links
