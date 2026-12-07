# Hokka Rendering Experiment 002 — Pixels as Programs

## Status and scope

This is a standalone, initial native Metal microbenchmark, **not a Hokka renderer integration**. It compares the execution of one synthetic family of nested, isolated source-over opacity groups, with overlapping colored rectangles above and below the child group. It does not implement arbitrary CSS, a spatial index, or a general compiler. The fused kernel is the simplest lowering of this particular group chain into a per-pixel program.

Validated in Linux: three CPU semantics tests, Swift syntax parsing, shell syntax parsing. Metal compilation, GPU readback parity and performance have **not** been run. No GPU results are supplied. Do not treat this prototype as production-ready.

## Run on the same physical Apple Silicon Mac used for Experiment 001

With Xcode Command Line Tools installed, Python 3 available, on AC power and with other workloads closed:

```sh
./run.sh
```

Or run one configuration:

```sh
swiftc -O main.swift -o scc
./scc scc.metal 1280 800 8 30 > trial.json 2> trial.log
python3 summarize.py trial.json
```

`run.sh` generates the environment manifest, shader/source hashes, per-pair raw JSON, error/correctness logs, and medians/IQR/p95. A failed correctness check exits nonzero and no final JSON is accepted. Preserve logs even on failure. Do not use incomplete `.tmp` files as results.

## Controlled comparison

Both modes use the same Metal device, source-over function, group opacity, scene, resolution, float32 intermediate precision, final color format, command-buffer completion and readback gate. The multipass mode runs one compute dispatch per group, reusing at most two full-size intermediate textures. The fused mode runs one dispatch and accumulates the group colors in local values. It is not guaranteed that the compiler will keep these values in registers. Both render the full viewport; the prototype intentionally does not measure culling or partial updates.

All output channels are compared across both GPU paths, and 257 deterministic positions are checked against an independent Swift scalar implementation; the Python tests separately check semantics. Initial and final parity are required. Six warm-up pairs, 30 measured pairs by default, alternating backend order; pipeline compilation, readback and allocation are outside the frame timing. Report GPU command-buffer duration and wall time separately. Depth 1 is a control with no intermediate surfaces. Do not extrapolate from a synthetic nested chain to production CSS or compare the timings directly with browsers.

Logical scratch bytes are the exact requested texture payload size at RGBA32Float (not physical footprint, allocation alignment, GPU residency, or total app memory). Both paths' resources coexist in this process; GPU timestamp measurements are valid for this harness only, not independent process memory. Shared textures are used for straightforward readback on Apple Silicon; measure private textures with staging readback outside the timed region as a sensitivity study. RGBA8/16 precision and color space must be treated separately. The multipass baseline is a reasonable compute control, not a state-of-the-art fixed-function renderer or a proxy for Chrome/Firefox/Safari. An optimized render-pass/attachment baseline and a region-aware reference are required before claiming competitiveness.

## Next stages

See AGENT.md for the integration, stronger baselines, actual memory measurement, cross-browser protocol, and publication gate. No product code or GitHub branch is modified by this archive.
