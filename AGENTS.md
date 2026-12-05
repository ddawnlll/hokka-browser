# AGENTS.md — How we write Hokka

> Read this once, top to bottom. It takes ten minutes.
> It applies to every agent and every human working in this repo.

Hokka is a low-RAM web browser written in **Goose** (pinned to **Goose `v2026.5`** in `toolchain/goose-version.txt`, verified via `scripts/install-goose.sh`). It uses V8 for
JavaScript and owns everything else: DOM, style, layout, Scene IR,
Semantic IR, and rendering.
The design lives in **`docs/monograph.md`** (the *monograph*). This file
tells you how to write code that fits that design.

Our philosophy is **wu wei** (無為): do what fits the nature of the thing,
and nothing more. Simplicity is a result, not a lack.

---

## 0 · Before you write anything

**Load the Ponytail skill at the start of every task, in `full` mode.**
You do not need to be asked. If it is not installed, follow its ladder
by hand. Stop at the first rung that answers the question:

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
| Before every commit          | `/ponytail-review` |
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
| —    | Persistent state lives in global `root struct`s. Multiple documents share arrays and are told apart by `doc_id`. | A root struct cannot be an array element. |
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
    guard node_alive(target) else { return 0; }

    // 1. Freeze the path, target → root, before any listener can run.
    let start = eng.path.len;
    build_path(target);

    // 2. Push the frame that next() will walk.
    eng.frames.push(Frame { path_start: start, kind: kind, cursor: 0, .. });
    eng.frames.len
}

// True if `id` names a node that has not been removed.
fn node_alive(id: u32) -> bool { id < eng.nodes.len && !eng.nodes[id].dead }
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

- It fits on one screen (≈ 40 lines). If it doesn't, it does two things.
- Guards come first, then the work, then the result.
  Use `guard … else { return …; }` to keep the happy path flat.
- Nesting goes at most three levels deep.
- The last expression is the result. Use an early `return` only for
  guards and errors.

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
fn next_listener(f: Frame&) -> u32? {
    while f.cursor < f.limit {
        let l .= eng.listeners[f.cursor];
        f.cursor++;
        if l.removed { continue; }   // removed mid-dispatch: skip
        if l.kind == f.kind { return l.id; }
    }
    null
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
- CI checks that every `[M:…]` tag exists in `docs/monograph.md`.
  A broken citation breaks the build.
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

## 8 · The loop, for agents

```
1. Read the file header, then the monograph tags it cites.
2. Load Ponytail. Walk the ladder.
3. Change the least code that works.
4. Update the function and file comments you made untrue.
5. Build and test:   make && make test        (one command each)
6. /ponytail-review
7. Commit. Say what you skipped and why.
```

## 9 · Done means

- [ ] It builds, and the tests pass.
- [ ] Every new file has a header; every new function has a comment.
- [ ] No comment is now false.
- [ ] Every `[M:…]` citation resolves.
- [ ] No `extern fn` calls back into Goose [M:Y8].
- [ ] Shortcuts are marked `SKIP:` and logged in the debt ledger.
- [ ] Nothing was added that the ladder said already exists.

---

*Write less. Make it obvious. Leave it true.*
