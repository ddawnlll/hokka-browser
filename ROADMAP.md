# Hokka roadmap

The latest tagged developer preview is [v0.7.3](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.7.3).
[VERSION](VERSION) tracks the development line. The [0.9.1 monograph](docs/monograph.md)
and [repository migration](docs/v091_migration_manifest.md) describe the architectural baseline.

| Target | Work | Exit condition |
| --- | --- | --- |
| [0.10.0 Foundation](docs/proposals/010-foundation.md) | Unify version reporting, clarify source ownership and make builds reproducible after moves | Platform builds, compatibility checks and before/after measurements meet the RFC criteria |
| 0.10.x stabilization | Fix regressions found during migration | Reproduce each reported failure and retain its regression test |
| [0.11.0 Renderer](docs/proposals/011-sdl3-gpu-renderer.md) | Investigate SDL3 GPU behind Hokka's rendering interface | Publish native measurements and keep CPU as default until the promotion gates pass |

[PR #273](https://github.com/ddawnlll/hokka-browser/pull/273) originally targeted 0.10.0
for the renderer. Foundation goes first so the GPU experiment can use stable module
boundaries and a measured CPU baseline. The renderer schedule makes no promise
about when GPU rendering will become the default.

These targets do not authorize a public release. Existing release requirements,
including [site isolation](https://github.com/ddawnlll/hokka-browser/issues/19), still apply.
