# Hokka 0.10 — Foundation

**Status** · Proposed for 0.10.0

## Decision requested

Adopt the module boundaries and migration sequence below before adding the
[SDL3 renderer](011-sdl3-gpu-renderer.md). This RFC adds a development version
marker and records the plan. Source moves and build integration follow in
separately reviewable changes.

The [0.9.1 migration](../v091_migration_manifest.md) moved 393 files. Keep its
history and reuse the modules that already have clear responsibilities. Move a
file when its destination clarifies who may depend on it. Create directories
only when they have an implementation.

## Source ownership

All paths in this table are relative to `src/`.

| Target | Responsibility and first candidates |
| --- | --- |
| `base/` | Shared encoding, URL and limit utilities from `character_encoding/`, `url.goose` and `limits.goose` |
| `engine/` | HTML, DOM, CSS, layout, document lifecycle, events, accessibility, semantics and authoritative Scene IR |
| `render/` | Damage planning, compositing, CPU rasterization, GPU interfaces and existing wgpu presentation |
| `browser/` | Shared navigation, tab lifecycle, commands, settings and input routing |
| `browser/ui/` | Browser controls, menus and visual tab strip from `browser_interface/` |
| `platform/` | Native windows, events, IME, accessibility bridges and OS services from `operating_systems/` |
| `services/` | Network broker and JavaScript runtime implementations behind existing interfaces |
| `devtools/` | Inspection and debugging from `developer_tools/` |
| `apps/` | Thin CLI and desktop entry points that connect the modules |

Keep shared shaping and glyph metrics available to layout without a GPU.
Classify image decoding and text code by their callers before moving them.
Preserve the Goose core entry point until its exports and build consumers have
been mapped. Keep OS-specific process startup in the platform adapter.

## Dependency rules

- The engine owns Scene IR. Rendering consumes it in paint order. Never create
  a second persistent scene or require a window to produce semantic output.
- Keep tabs and navigation usable without UI. The UI observes browser state and
  issues commands. Native widgets and OS callbacks stay behind platform interfaces.
- Keep OS, graphics and V8 headers out of portable engine interfaces. Pass
  services through the existing ABI. Preserve public symbols and data layouts.
- Use `ui` for first-party browser controls. Migrate internal `chrome_document`
  and `chrome_shell` names with their callers. Preserve externally required names,
  web compatibility strings and historical evidence.
- Check imports, includes and linked targets locally. Record existing exceptions
  with a reason and removal condition. Reject new forbidden edges. Include a
  negative fixture that proves the check catches a platform import in engine code.

## Implementation order

1. **Capture a baseline.** Pin the parent commit, toolchain, assets, fixtures,
   hardware and commands. Record clean builds, exported ABI, deterministic CPU
   output, WPT outcomes by test, startup time, scrolling and peak/idle memory.
   Set measurement tolerances before changing code.
2. **Unify version reporting.** Read the single line in [VERSION](../../VERSION)
   during the build. Reject malformed or missing input. Generate CLI and About
   output, package names, Windows metadata, macOS short version and network
   product tokens from it. Use the numeric core where required, provide a
   separate numeric build number and retain the development suffix in display
   strings. Keep toolchain pins and historical release links independent.
   Check that a release tag matches the full release version before packaging.
3. **Make moves safe.** Keep the root Makefile and existing commands. Factor
   shared rules into `buildsys/` where useful. Replace the fixed-depth Goose
   wildcard with tracked module dependencies. Verify that touching a deeply
   nested module or VERSION rebuilds affected outputs. Update platform scripts,
   test fixture copies, tooling and documentation in the same change as each move.
4. **Migrate one boundary at a time.** Start with browser UI and its native
   bridges. Follow with engine, rendering and service boundaries. Keep mechanical
   moves separate from behavioral edits. Record old and new paths and check
   imports on case-sensitive filesystems. Preserve archived measurements.
5. **Split by responsibility.** Extract shared command routing from native entry
   points where behavior matches. Separate DOM bindings by API family and layout
   helpers by algorithm. Preserve initialization order, object lifetime and
   paint order. Add focused tests before extracting each unit.

## Completion and handoff

Each implementation PR records commands, platform, before/after results and
unverified cases. Revert a failing batch independently. Never relax judges or
replace reference output to make a migration pass.

| Check | Required evidence |
| --- | --- |
| Builds | Clean and incremental CLI and desktop builds on supported native hosts, with version and package metadata checked |
| Compatibility | Unchanged ABI, deterministic CPU fixtures and no new failures on the pinned WPT set |
| Isolation | Dependency checks pass and semantic-only runs initialize no window or GPU |
| Cost | Same-machine startup, scrolling and memory measurements stay within the predeclared tolerances |
| Handoff | Record the accepted Foundation commit and repeatable CPU measurements for Renderer Stage 0 |

Mark missing native validation as blocked. Keep the CPU renderer and the
[monograph](../monograph.md) contracts in force. SDL3 admission, a new GPU
helper and changes to the pixel contract are outside Foundation.
