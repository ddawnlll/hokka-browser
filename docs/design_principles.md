# Hokka engineering principles

Human first. Machine efficient.

These principles describe how to implement Hokka, not a new architecture. The authoritative design remains [the monograph](docs/monograph.md); [AGENTS.md](AGENTS.md) defines the shared architecture and execution contract. Hokka Normal Form ([STYLE.md](STYLE.md)) describes the source-level expression of these principles.

## Local reasoning

Make the important behavior visible within a function and its immediate contracts. Prefer explicit data flow, state transitions, ownership, failure paths and side effects. Keep related invariants together. A reader should not need to navigate multiple layers to understand one operation.

## Data first

Choose the data layout before designing abstractions. Prefer plain structs and contiguous arrays where appropriate; preserve stable identity separately from movable storage. Keep indices, handles and lifetimes distinct. Do not introduce long-lived references into storage that can relocate. Maintain existing DOM invariants, including unlink versus destroy and generation retirement.

## Predictable cost

Make allocations, copying, memory growth, reclamation and expensive traversals visible. Prefer existing storage, bounded work and intentional copies. Do not widen data types, retain extra surfaces or add heap allocations to make code look simpler. Preserve memory-first and locality goals without assuming every low-level rewrite is faster.

## Minimal abstraction

Extract a helper when it expresses a shared operation or invariant. Do not introduce layers solely for aesthetics, generic reuse or line count. Keep dependencies minimal; reuse existing functionality before writing new infrastructure. Use language features when they improve safety, clarity or efficiency, not merely because they exist.

## Correctness before elegance

Preserve validation, short-circuit ordering, bounds checks, integer widths, lifetime guarantees, thread and FFI contracts, security checks, accessibility and web-platform semantics. A style change must not silently change case sensitivity, sentinel behavior, recursion limits, or error handling. Never trade away a required safety property for lower RAM or fewer lines.

## Evidence over assumptions

Distinguish a readability change from a performance optimization. Use the pinned compiler and applicable local tests to verify behavior. Measure representative time, memory and allocations for material hot-path changes; inspect generated code when relevant. Compare equivalent configurations and report gaps honestly. The existing release and platform acceptance gates remain binding.

## Wu wei

Remove unnecessary complexity, not necessary work. Prefer the smallest understandable solution that satisfies the contract. Simplicity is measured by what the next maintainer must understand, not by how few characters are typed.
