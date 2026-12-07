# Hokka — Antigravity Workspace Instructions

`AGENTS.md` is already auto-loaded as the shared architecture and coding rulebook. Do not duplicate it; treat this file as the Antigravity-specific layer on top of `AGENTS.md`.

## Session Startup & Skills

1. **Load `ponytail` in `full` mode once per session** and apply the ladder to each task, per `AGENTS.md` §0.
2. Load the project skill `hokka-dev` once per session if installed; otherwise follow `AGENTS.md`. Do not block on an unavailable optional skill.
3. Run `/ponytail-review` for the changed batch at integration; log intentional shortcuts with `SKIP:` / `shortcut:` comments.
4. Follow AGENTS.md local-first policy: incremental build, targeted local tests, batch regression/review; never trigger or wait for GitHub Actions.

## Current Repo Map

- **Monograph:** `docs/monograph.md` (Hokka 0.5.2; distributed as `hokka-monograph-0.5.2.md` before being placed at the canonical path). Verify `[M:…]` tags against this file before citing them.
- **V0 smoke harness:** `hokka-v0-smoke/` — Goose core (`smoke.goose`), C trampoline (`host.c`, `smoke_c.h`), and Rust V8 host (`hokka-v0-smoke/v8-host/`, using the `v8` crate).

## Modular Rules (`.agents/rules/`)

- `goose-core.md` — activates automatically on `**/*.goose` files.
- `host-boundary.md` — activates automatically on C/header and Rust V8 host boundary files.

## Antigravity Tooling Notes

- Prefer targeted file reads and grep over reading the full monograph into context; search specific sections (`§…`) or tags (`[M:…]`).
- Never bypass `Y8` or mock away runtime checks to make tests pass.
- Report what was skipped, what was not verified, and any risk in 1–2 closing lines.
