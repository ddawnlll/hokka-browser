# Contributing to Hokka

Read [STYLE.md](STYLE.md) (Hokka Normal Form), [DESIGN.md](DESIGN.md), [AGENTS.md](AGENTS.md), and the relevant sections of [the monograph](docs/monograph.md) before changing source. The same standards apply to human and agent contributions.

## Scope

- Search existing issues, tests and implementation first. Follow the existing release-train coordination and assignment rules in AGENTS.md.
- Use a topic branch; keep changes focused on one root cause or compatible subsystem batch. Avoid unrelated formatting churn and unrequested dependencies.
- Keep readability-only refactors separate from behavior changes. Preserve public ABI, architecture and acceptance criteria unless the change explicitly proposes a design revision.
- Write clear commit subjects; link relevant issue IDs. Update comments and documentation when their contracts change.

## Build and validate locally

Use the pinned Goose toolchain and existing Makefile targets. Follow the local-first development and integration policy in AGENTS.md; do not trigger or wait for CI as part of the development loop, and do not bypass branch protection.

Reproduce the issue, make the smallest correct change, run targeted tests, then run affected regression/WPT tests at batch integration. For code refactors demonstrate unchanged behavior, including relevant edge cases. For rendering changes attach before/after screenshots with comparable inputs and reference output when required. For performance-sensitive changes attach comparable measurements and raw logs; do not substitute smoke tests for required benchmarks or full acceptance gates.

Documentation-only changes require inspection of the diff, links, examples and consistency with the existing contracts. Runtime build and benchmark evidence is not required when no runtime code changes; state that explicitly.

Native validation not performed is NOT RUN or BLOCKED, never PASS. Do not close issues based on unverified claims. Full release gates remain unchanged.

## Pull request

Include:

- Purpose, scope and issue IDs (if applicable).
- Before/after evidence: screenshots for visual changes, relevant run logs or equivalent observable tests for code changes, and a diff for documentation-only changes.
- Exact tested revision, environment, commands and results; distinguish PASS, FAIL, NOT RUN and BLOCKED.
- Behavior, memory, performance, security and compatibility impact where relevant.
- Remaining limitations, follow-up work and intentional shortcuts.

Review for correctness first, then clarity, architecture, memory cost and evidence. Follow AGENTS.md for independent review and integration gates. Do not merge merely because an automated check is green. Use the established reviewer and release process.

## Readability checklist

- [ ] Control flow and returns are explicit; any special syntax earns its place.
- [ ] Names and constants reveal intent; casts are necessary and consistent. All first-party languages follow mandatory STYLE.md §3; no avoidable ambiguous abbreviations or single-letter object names in new or meaningfully modified code.
- [ ] No avoidable repetition, gratuitous abstraction or hidden allocation.
- [ ] Comments explain contracts and reasons; module headers and monograph references remain true.
- [ ] Behavior, lifetime, validation and safety invariants remain intact.
- [ ] Applicable local evidence is attached; missing validation is disclosed.

The human readability checklist is an integration requirement, not optional feedback. Reject violations in changed code. Apply it through the existing review process; do not introduce a new judge or linter solely for this policy.
