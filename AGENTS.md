# AGENTS.md — How we write Hokka

> Read once per session. This is the shared engineering contract.
> Local-first execution policy below supersedes older workflow instructions and the previous master prompt; technical acceptance and architectural rules remain intact.

Hokka is a low-RAM web browser written in **Goose** (pinned to **Goose `v2026.5`** in `toolchain/goose-version.txt`, verified via `scripts/install-goose.sh`). It uses V8 for
JavaScript and owns everything else: DOM, style, layout, Scene IR,
Semantic IR, and rendering.
The design lives in **`docs/monograph.md`** (the *monograph*). This file
tells you how to write code that fits that design.

Our philosophy is **wu wei** (無為): do what fits the nature of the thing,
and nothing more. Simplicity is a result, not a lack.

Read [STYLE.md](STYLE.md) (Hokka Normal Form), [DESIGN.md](DESIGN.md), and
[CONTRIBUTING.md](CONTRIBUTING.md). They apply to humans and agents alike;
the monograph and existing safety and acceptance rules remain authoritative.

**Mandatory human readability:** STYLE.md §3 (Names) applies to every first-party language, not only Goose. Agents must use descriptive identifiers and reject avoidable abbreviations (e.g. `smd`, `bgld`, `rpd`, `stex`, `wcb`, `ctx`, or `s` for a surface). Use the full meaningful name; preserve external APIs and ABI. Conventional mathematical names and established domain terms remain allowed as specified in STYLE.md. Do not sacrifice correctness, memory or performance for aesthetics.

---

## Execution policy — local-first, maximum throughput

**Goal:** finish the complete #134 release train and make real Google Search work. Do not stop after a PR or a prerelease. The local repository, compiler and judges are the development environment. GitHub is for source control, concise issue evidence and integration — not a compute or waiting queue.

- **No CI in the development loop.** Do not trigger, poll, retry or wait for GitHub Actions. The cross-platform workflow is manual-only for an explicitly requested owner run. Do not wait for a remote check to start another task. Do not bypass branch protections if any remain; use a local integration branch and report the blocker.
- Read #134 and the open issue inventory once at startup, then cache the dependency order locally. Refresh only after integration or a meaningful change. Resume from existing work, not another planning pass.
- **Issue assignment comment:** Whenever starting work on an issue, post a brief comment on that GitHub issue identifying `antigravity` as assigned so other agents know not to duplicate work.
- Use the current checkout and warm incremental builds. Never clean/reinstall the toolchain, rebuild an unchanged V8 dependency from scratch, or recreate existing fixtures without a demonstrated need. Select existing Makefile targets with grep; do not invent new infrastructure just for this policy.
- **Inner loop:** reproduce → smallest fix → incremental build if needed → targeted test → repeat only on failure or a relevant input change. No full suite, repeated benchmarking, charts, screenshot reports, PR polling or separate reviewer session on every edit.
- **Integration loop:** group compatible fixes by root cause or subsystem, retain issue IDs in commits, run affected regression/WPT tests and a concise independent diff review for the batch, then locally integrate. Reuse evidence for identical relevant source/build/fixture inputs; invalidate it when dependencies change. Do not re-run a passing test just to obtain another PASS. Separate independent worktrees for concurrent writers; one integration owner.
- **Acceptance/release loop:** run the mandatory full regression gate once on the integrated candidate per release wave, plus issue-specific benchmarks/visual/native tests where required. A 20-run benchmark is required only for issues whose acceptance explicitly requires it, not every commit or unrelated issue. Run it once per relevant baseline/candidate configuration, serialize physical-memory measurements, preserve raw results, and rerun only when relevant changes invalidate evidence. Generate existing charts once if required. Do not relax acceptance or claim PASS from a smoke test.
- Bundle related issues into a small number of PRs instead of one PR per micro-fix. Keep PR notes short: issue IDs, exact SHA, tests/results, evidence path, genuine gaps. Attach required before/after/reference evidence for visual changes; no redundant prose or artifacts. No waiting on GitHub CI.
- **Proof of work (mandatory):** When opening an issue or PR, use `.github/ISSUE_TEMPLATE/evidence-change.md` or `.github/pull_request_template.md` respectively, including when creating them through `gh` or the API. Include actual comparable before/after screenshots for visual changes, logs/tests/metrics for nonvisual changes, or a diff for documentation-only changes. At issue creation, After may be pending; before closure or merge, attach or link actual required evidence. Never fabricate evidence or claim PASS when required proof is missing; mark it BLOCKED. Reuse existing valid evidence; no new judge or redundant reporting is required.
- A missing macOS/Windows runtime is BLOCKED for that platform, not PASS. Continue local implementation and independent later waves whenever their technical dependencies are ready. Native acceptance may be reconciled later on authorized native machines; blocked validation cannot be silently converted into closure or full release approval.
- Start with one persistent implementation worker for sequential core changes and one independent worker if there is disjoint work. Increase to at most four active worker/reviewer slots only when useful and RAM permits; retain at least 3 GiB MemAvailable before dispatch. Avoid agents that only relay messages or write reports. No recursive swarms. Keep independent review risk-proportionate; batch it rather than spawning one agent per trivial commit.
- Read relevant AvenoxBeyin notes from ~/Beyin once per subsystem using the installed skill or documented CLI. Coordinator writes one short checkpoint per completed batch or blocker, with issue IDs, SHA, evidence and next action; no redundant memory writes. Use Ponytail continuously, not a long ritual.
- Prefer execution over status reports. On two failed attempts, inspect new evidence or escalate; continue other ready work rather than looping or ending the mission. Keep all original security, constitutional, provenance, and issue acceptance requirements, including #19 and #41.

---

## 0 · Before you write anything

**Load the Ponytail skill in `full` mode once per session, and apply its ladder to every task.**
Do not reload or repeat it unless the session changes. If it is not installed, follow its ladder by hand. Stop at the first rung that answers the question:

```
1. Does this need to exist at all?
2. Is it already in this codebase?        → grep before you write
3. Does the Goose standard library do it?
4. Does the platform do it?               (OS, V8, GPU driver)
5. Does a dependency we already have do it?
6. Can it be one line?
7. Only now: write the least code that works.
```

Ponytail commands we use:

| When                         | Command            |
|------------------------------|--------------------|
| Before integrating a batch   | `/ponytail-review` (review changed code, not the whole tree) |
| You skipped something on purpose | add it to the debt ledger (`/ponytail-debt`) |
| Once a week, on the whole tree | `/ponytail-audit` |

**Simplicity never removes safety.** Validation, error handling, security
checks, and accessibility are never "simplified away".

---

## 1 · The rules that shape the architecture

These come from the monograph. Breaking one is a design change, not a code
change: stop and ask.

| Tag  | Rule | Why |
|------|------|-----|
| `Y8` | **Goose never calls the outside world. The outside world calls Goose.** | A C function called from Goose may not re-enter a Goose export (Goose spec §7.11). |
| —    | `extern fn` is for **leaf** C functions only: they compute and return, and never call back. | Same reason as Y8. |
| —    | The C/Rust **trampoline** drives everything: `hokka_step` returns an *intent*, and the host does it. | Keeps control flow one-way and testable. |
| —    | Persistent state lives in global `root struct`s. Each fixed document (page, chrome) owns a whole `Engine`; exports act on the one `doc_cur` selects and internal code receives it as `eng: Engine&`. A variable number of documents (iframes, `DOMParser`) will be records in shared arrays told apart by `doc_id`. | A root struct cannot be an array element; separate engines keep documents from naming each other's nodes (#206). |
| —    | Every export is called on the `goose_init` thread. | Runtime contract. |
| —    | Errors cross the boundary as **status codes**, never as unwinding. | C cannot catch Goose unwinding. |
| —    | Memory goes back to the OS by **compacting, then `trim_memory()`**. A process exit is the strongest release. | Trim frees only pages past the stack tops. |

---

## 2 · Every file opens with a header

The first screen of a file must tell a cold reader (human or agent):
**why the file exists, what it does, where it sits, which rules it obeys,
and where the monograph explains it.**

```goose
// ============================================================================
// dispatch.goose — DOM event dispatch as a resumable state machine
// ============================================================================
//
// WHY
//   Dispatch naively needs Goose → V8 → Goose re-entry, which Goose forbids
//   [M:Y8]. So dispatch is split into begin / next / end steps, and the
//   C trampoline drives the loop.
//
// WHAT
//   Builds the propagation path, walks listeners one at a time, and hands
//   each one back to the host to run in V8.
//
// WHERE
//   host trampoline ──calls──▶ hokka_dispatch_*   (this file)
//                                │ reads  eng.nodes, eng.listeners
//                                │ owns   eng.path,  eng.frames
//   V8 listener ──calls──▶ other hokka_* exports  (allowed: one-way)
//
// INVARIANTS
//   - The path is frozen at begin(). DOM changes during dispatch don't move it.
//   - Removed listeners are skipped. Added listeners are not invoked.
//   - Every trampoline exit path calls abort_to(depth).
//
// MONOGRAPH   [M:Y8] [M:0.5.1§9.2] [M:V0_EVIDENCE]
// ============================================================================
```

Keep the header **true**. A commit that changes what a file is responsible
for also updates its header, in the same commit. A wrong header is worse
than none, because agents trust it.

---

## 3 · Every function says what it does

**Each function gets a comment above it.** A one-line function gets one
line. Exports and non-trivial functions get the full contract:

```goose
// Starts a dispatch: freezes the propagation path and pushes a frame.
//
// Called by   host trampoline only — never by a listener.
// Returns     frame depth; pass it to abort_to() on any abnormal exit.
// Fails       returns 0 if `target` is not a live node.
// Cost        O(tree depth).
// See         [M:0.5.1§9.2]
export fn hokka_dispatch_begin(target: u32, kind: u32) -> u32 {
    if !node_alive(target) {
        return 0;
    }

    // 1. Freeze the path, target → root, before any listener can run.
    let start = eng.path.len;
    build_path(target);

    // 2. Push the frame that next() will walk.
    eng.frames.push(Frame { path_start: start, kind: kind, cursor: 0, .. });
    return eng.frames.len;
}

// True if `id` names a node that has not been removed.
fn node_alive(id: u32) -> bool {
    return id < eng.nodes.len && !eng.nodes[id].dead;
}
```

Inside a function, comment **steps** (`// 1. …`, `// 2. …`) and **reasons**
(`// skip: listener removed mid-dispatch`). Don't narrate single lines that
already read as English:

```goose
count += 1;   // increment count        ✗  says nothing
count += 1;   // listeners added mid-dispatch are not counted [M:Y8]   ✓
```

Mark deliberate shortcuts so the next reader knows they are on purpose:

```goose
// SKIP: no retry on GPU device loss yet — add when it shows up in the field.
```

---

## 4 · How a Goose function should look

**Shape**

- Follow [Hokka Normal Form](STYLE.md). Aim for one screen (≈ 40 lines)
  and shallow nesting; do not fragment a coherent algorithm to meet a quota.
- Preconditions come first, then the work, then the result. Prefer ordinary
  `if` and early returns; use `guard` where narrowing or clarity warrants it.
- Use explicit `return` for non-void functions, including the final result.
- Use meaningful names as required by STYLE.md §3, consistent casts and visible memory costs.

**Names**

- Exports: `hokka_<area>_<verb>`, e.g. `hokka_dispatch_begin` or
  `hokka_text_append`.
- Internal functions: `<verb>_<noun>`, e.g. `build_path` or `node_alive`.
- Types: `PascalCase`. Everything else: `snake_case`.
- Names are **unique and greppable**. Don't reuse `handle`, `process`, or `data`.
- Don't build names from strings or generate them at runtime. Grep must
  always find the definition.

**Data**

- Data comes first. Design the struct and the array, and the code follows.
- Use plain structs and plain arrays. `T[>..]` is the default.
  Use `T[>..<]` only when the array really shrinks.
- Refer to things by index (`u32` ids), not by long-lived references.
- State machines are explicit: a `Frame` in an array, not a hidden call stack.
- Copy with `copy(…)` on purpose, never by accident.

**Errors**

- Two outcomes: return a `bool`, or an optional `T?`.
- More outcomes: return a status `enum`.
- At an export: always a status code.
- `return E from f` stays **inside one file**. It never crosses an export.
- Use `assert` for programmer mistakes, never for bad input from the web.
  The web is hostile; validate it.

**Dependencies**

- Every `import` must earn its place. Note why in the file header.
- A new third-party library needs a line in the monograph. Ask first.

---

## 5 · Good and bad, side by side

```goose
// ✗  Layers nobody asked for
fn make_listener_invoker(reg: ListenerRegistry&) -> Invoker { … }
fn invoke_all(inv: Invoker&, ev: Event) { inv.strategy.run(inv, ev); }
```

```goose
// ✓  One function, one array, one loop
// Returns the next listener to run in the top frame, or null when done.
fn next_listener(frame: Frame&) -> u32? {
    while frame.cursor < frame.limit {
        let listener .= eng.listeners[frame.cursor];
        frame.cursor += 1;
        if listener.removed {
            continue;
        }
        if listener.kind == frame.kind {
            return listener.id;
        }
    }
    return null;
}
```

The second version is shorter. More importantly, everything it touches is on
screen, and grep finds all of it.

---

## 6 · Citing the monograph

Code links to the monograph so you can always find *why*.

- **Stable tags** are preferred: `[M:Y8]`, `[M:E14]`, `[M:V0_EVIDENCE]`.
  They survive renumbering.
- **Section numbers** must carry the version: `[M:0.5.1§9.2]`.
  A bare `§9.2` is not allowed; sections move.
- Run `make citations` locally when citations change and at the integration gate.
  A broken citation blocks integration.
- If the code needs a rule the monograph doesn't have, the monograph is
  missing something. Propose the addition; don't invent the rule in a
  comment.

---

## 7 · Tests

Test in proportion to risk. These get one small test each:

- parsers and tokenizers;
- every state machine (dispatch, parser resume, the CEReactions queue);
- anything touching memory release (compaction, trim);
- security boundaries and origin checks.

Trivial getters stay untested.

A test reads like a spec, one fact per test:

```goose
// Listeners added during dispatch must not run in that dispatch [M:0.5.1§9.2].
fn test_added_listener_is_not_invoked() { … assert(ran == 1); }
```

---

## 7b · User-visible strings — always through the catalog (#238)

No hardcoded human-language literals in Goose or host code. Every menu,
dialog, tooltip, title, and settings label is a semantic ID resolved by
`core/hokka_l10n.{h,c}` from `i18n/catalogs/{en-US,tr-TR,de-DE}.json`
through the generated `core/hokka_l10n_tables.h` (`make l10n` regenerates;
`make l10n-check` fails on drift). Rules:

- Add the ID to all three catalogs in the same commit (identical
  placeholders and plural categories, validated by the generator).
  English is the fallback; unknown IDs resolve to English, then the name.
- Parameters use `{name}`; counts use `{name, plural, one {...} other {...}}`
  with `#`. Never concatenate translated fragments or format with
  `printf` verbs inside UI code — format through `hokka_l10n_format`.
- Switching is runtime-only: `hokka_ui_locale_set` + persist
  (`host/l10n_settings.c`) + chrome reset. Never reload the page document
  or restart to change language.
- Goose reaches tables only via the leaf bridge in `core/l10n.goose`
  [M:Y8]; keep its ID mirror in sync with the generated header.
- `make hardcoded-strings-check` (in `make test`) gates migrated files.
  New surfaces join its file list when migrated; unmigrated text is
  debt in `docs/DEBT.md`, never silently grandfathered.
- Platform adapters (`host/l10n_detect_posix.c`,
  `windows/l10n_detect_win.cpp`) detect the system tag only. The core is
  UTF-8 on every platform, Windows 95 included; legacy ANSI conversion
  happens at the presentation edge, never in the catalog.

---

## 8 · The loop, for agents

```
1. Read the file header, then the monograph tags it cites.
2. Apply the already-loaded Ponytail ladder.
3. Change the least code that works.
4. Update the function and file comments you made untrue.
5. Incrementally build and run the smallest relevant local test.
6. Commit with issue IDs; continue ready work without waiting on GitHub.
7. At batch integration: affected regression, Ponytail review, independent review.
8. At release boundary: full local gate and required outstanding evidence.
```

## 9 · Done means

- [ ] It builds, and applicable local acceptance tests pass; unresolved required evidence stays BLOCKED.
- [ ] Every new source file has a header; every new function has a comment.
- [ ] New and meaningfully modified code follows Hokka Normal Form; no unrelated style churn.
- [ ] Human readability gate: no avoidable ambiguous abbreviations; names expose intent and units/ownership where relevant; control flow, allocation and resource lifetime are visible; no gratuitous abstraction. Reject violations during existing review before integration.
- [ ] Readability-only refactors preserve behavior, public ABI and safety invariants, with applicable before/after evidence.
- [ ] No comment is now false.
- [ ] Every `[M:…]` citation resolves.
- [ ] No `extern fn` calls back into Goose [M:Y8].
- [ ] Shortcuts are marked `SKIP:` and logged in the debt ledger.
- [ ] Nothing was added that the ladder said already exists.

---

*Write less. Make it obvious. Leave it true.*
