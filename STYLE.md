# Hokka Normal Form (HNF)

Hokka's source style is inspired by [OpenBSD KNF](https://man.openbsd.org/style.9), adapted to Goose and the native host languages. It is not OpenBSD's style verbatim.

Write ordinary code. A reader familiar with systems programming should be able to follow a function without knowing every feature of its language. Fewer lines are not necessarily simpler.

## 1. Layout

- Goose: four spaces, no tabs; braces on the same line as the declaration or condition. Follow the established formatter and conventions in other languages.
- Aim for 80 columns; wrap at semantic boundaries. Do not break identifiers, URLs or otherwise clear expressions just to meet the target.
- Use braces and multiline bodies for control flow. Keep one statement per line. Separate logical phases with a blank line.
- Prefer a short function with one responsibility; approximately one screen is a useful heuristic, not a mandatory line limit. Do not split a coherent algorithm merely to meet it.
- Group related operations; order declarations so a reader can follow the algorithm. Avoid decorative section banners beyond the required module header.

## 2. Explicit control flow

Use explicit `return` for non-void Goose functions, including the successful result. Prefer ordinary `if`, early return, `continue` and `break` over equivalent specialized syntax.

Avoid:

```goose
fn node_has_parent(i: u32) -> bool {
    guard (i as i64) < eng.nodes.len else { return false; }
    eng.nodes[i as i64].parent != NONE_U32
}
```

Prefer:

```goose
fn node_has_parent(node_index: u32) -> bool {
    if (node_index as i64) >= eng.nodes.len {
        return false;
    }

    return eng.nodes[node_index as i64].parent != NONE_U32;
}
```

Use `guard` when it supplies necessary language-level narrowing or makes a genuine precondition substantially clearer. Preserve its control-flow and type guarantees. Do not replace it mechanically. Do not introduce unnecessary else blocks after an unconditional return.

Split compound conditions when their checks represent distinct steps or require different handling. Keep simple combined predicates, particularly masks and hot-loop checks, when they are clearer together. Preserve short-circuit order and bounds checks.

## 3. Names

These mandatory rules apply to all first-party source code, including Goose, C, Rust, WGSL and Python. Human and agent contributions follow the same rules.

- Names must reveal purpose without requiring the reader to decode abbreviations. Do not shorten ordinary words merely to reduce typing or line length.
- Use `snake_case` for internal functions, variables, parameters and struct members; PascalCase for types and UPPER_SNAKE_CASE for constants where the language permits. Preserve external API names, public ABI, shader interface contracts and language-required naming conventions; exports follow `hokka_<area>_<verb>`.
- Established domain terms such as GPU, DOM, HTML, CSS, URL, RGB and ID are acceptable when used in their conventional sense. Local shorthands invented for convenience are not.
- Single-letter names are allowed only for conventional loop indices, coordinates and clearly scoped mathematical expressions. Do not shorten object or resource names to single letters. Avoid names that needlessly restate their context.
- Make units, ownership, state, resource lifetimes and distinctions such as dense indices versus stable handles explicit where they matter.

| Avoid | Use (when it describes the actual object) |
| --- | --- |
| `sid`, `gen`, `dense`, `p`, `fc` | `slot_id`, `generation`, `node_index`, `parent`, `first_child` |
| `smd`, `sm` | `shader_module_descriptor`, `shader_module` |
| `bgld`, `bglEntries` | `bind_group_layout_descriptor`, `bind_group_layout_entries` |
| `rpd`, `pl` | `render_pipeline_descriptor`, `pipeline_layout` |
| `stex`, `wcb`, `ctx` | `surface_texture`, `work_done_callback`, `context` |
| `s`, `targetView` | `surface`, `target_view` |

Reviewers must reject new or meaningfully modified code that contains avoidable ambiguous abbreviations. Optimize for reading, not typing.
- Use verbs that expose intent and cost: find, allocate, append, copy, unlink, destroy, compact. Boolean predicates should read as questions or facts.
- Make important semantic distinctions visible, such as exact versus ASCII case-insensitive matching. Renaming must not change matching behavior or public APIs.

## 4. Values, types and references

Name non-obvious limits, sentinels, masks and format-specific values. Use a named slot mask rather than a decimal 4294967295; use a named traversal bound rather than an unexplained 8192. Ordinary 0 and 1 do not need names. Use character literals where supported and clearer, or meaningful ASCII constants.

Use bit operations directly when understandable. Prefer a typed bitwise complement for clearing a flag when supported and proven equivalent; do not replace arithmetic masks blindly. Preserve width, signedness and other flag bits.

Keep casts at meaningful boundaries. Use consistent indexing where the pinned compiler permits it, but never widen stored indices or remove a required conversion just for style.

Use Goose reference binding (`.=`) when it removes repetitive indexing and makes a local operation clearer:

```goose
let node .= eng.nodes[node_index as i64];
node.parent = NONE_U32;
node.prev_sibling = NONE_U32;
node.next_sibling = NONE_U32;
```

Do not keep references across an operation that can invalidate them (growth, compaction or reset). Use a value copy intentionally when it must survive such an operation. Keep explicit types where inference obscures ownership, numeric width or cost.

## 5. Repetition and abstraction

Extract repeated operations that express the same invariant, not just similar-looking lines. For example:

```goose
fn mark_document_dirty() {
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
}
```

Use this helper only where all three flags really need invalidation. A helper for attribute name slices may clarify repeated range arithmetic; it must preserve bounds and lifetime checks. Do not collapse different attribute matching policies into one accidentally.

Prefer plain data, direct calls and simple loops. No gratuitous managers, factories, wrappers, generic frameworks or callback chains. Keep hot-path helpers allocation-free where possible and verify inlining or measured cost when relevant.

## 6. Comments

Keep the existing WHY / WHAT / WHERE / INVARIANTS / MONOGRAPH module headers accurate. Each function has a short contract comment; exports and non-trivial functions state relevant callers, return/failure semantics, side effects and cost.

Inside functions explain decisions and constraints, not the syntax:

```goose
// Invalidate old handles before reusing the slot.
slot.gen += 1;
```

Document ownership, lifetime, ordering, bounds, units and intentional limitations where they matter. Keep monograph references valid. Do not invent rationale or repeat obvious assignments.

## 7. Adoption

Apply HNF to new and meaningfully modified code. Do not bulk-reformat unrelated code, generated files or vendored dependencies. Keep behavior-preserving style changes separate from bug fixes and feature changes. Where existing syntax is required by the toolchain or a measured hot path, document the exception briefly. Review clarity rather than enforcing a line-count target. Naming and readability failures in changed code block integration; existing violations may be removed in focused, behavior-preserving subsystem refactors. Do not add tooling or layers merely to enforce this rule.

See [DESIGN.md](DESIGN.md) for engineering principles, [CONTRIBUTING.md](CONTRIBUTING.md) for validation and [AGENTS.md](AGENTS.md) for the shared execution contract.
