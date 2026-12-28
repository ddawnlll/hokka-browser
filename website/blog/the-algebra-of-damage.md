# The Algebra of Damage

*Why the fastest pixel is the one we never redraw.*

December 12, 2026 · Hokka Engineering

## We were optimizing the wrong unit

When you scroll a long article, the letters do not become different letters. Most of the page simply moves up. Yet in our earlier renderer we could end up rasterizing the entire visible page and uploading the result again. We were doing the right work, far too often.

In The Algebra of Pixels, we asked whether a final pixel could be computed with fewer compositing operations. We found useful transformations, especially in synthetic scenes with nested opacity. But text-heavy pages offered little opportunity for those reductions. The lesson was not that the algebra was useless. It was that we had chosen the wrong bottleneck for much of the web.

Experiment 008 asks a different question: which pixels need to be evaluated at all? Damage tracking is a well-established idea in graphics. Our contribution is an investigation of how small, predictable and verifiable its implementation can be in Hokka.

## The old frame is useful information

Imagine a button moves from one side of a page to the other. Repainting only its new position leaves the old button behind. Both old and new visual bounds matter. So do the clip, paint order, text overhang and the effects of any enclosing compositing group.

We call the set of actually changed pixels D. Computing D exactly would require rendering both frames, which defeats the purpose. Instead we compute a conservative region D̂ that contains D. Outside that region the previous image may be reused, as long as it is valid. Within it we redraw the relevant contributors in their original order, not just the changed object.

Scrolling is a particularly useful case. With an exact physical-pixel translation and compatible rasterization, we can shift the overlapping part of the retained image and redraw the exposed strip. Fractional motion, changes in dependencies or an invalid backing surface can force a repaint. A newly acquired swapchain image is not assumed to contain the previous frame.

D ⊆ D̂

## What changed on the Mac

We tested full repaint against incremental repaint in the native Hokka application on an Apple M3 Pro. In the 60-second long-document scroll fixture, the incremental path repainted just 3.1% of the baseline pixel count. Process energy fell from 97.85 J to 19.96 J, a 79.6% reduction in this trace.

In the chat fixture, the CoreGraphics ablation reduced rendering wall time from 2.127 ms to 0.526 ms and process energy from 2,802 mJ to 556 mJ. In the animated-opacity WebGPU fixture, GPU timing fell from 58.41 ms to 7.76 ms in the combined damage and AR-SCC configuration. Damage alone reached 7.86 ms: most of the improvement there came from drawing less, rather than reducing each pixel's expression.

These numbers are comparisons within Hokka, using pinned fixtures and the original v1 experiment. The primary ablation used seven runs per configuration. They are not browser-wide CPU utilization, battery-life claims or proof that Hokka beats Chrome or Firefox.

## Finding damage should not become the bottleneck

Our first implementation was wasteful in its own way. It hashed text even outside the viewport and compared scene items by their positions in a list. Inserting one item could make the remaining items look different. Long documents could exceed the snapshot capacity and force a full repaint.

V2 retains visible paint tokens, mixes text eight bytes at a time and matches tokens in paint order using a bounded search. Selection and inspection highlights become ordinary overlay tokens. A fixed list of sixteen rectangles merges regions when the extra painted area is worth the saved setup work. The current tracker is 64,040 bytes, with roughly 22 KiB of temporary stack in analysis and no heap allocations by the analyzer.

On the Linux reference painter, long-document analysis fell from 76.0 to 8.8 microseconds. Selection dragging went from repainting the whole viewport to 1.4%. A second experimental idea copies content that has moved by a whole number of pixels; it remains disabled in native renderers. These are distinct from the Mac v1 energy measurements.

| Workload | Analysis time (µs) | Painted area, v1 → v2 |
|---|---:|---:|
| Wikipedia TR | 54.3 → 17.6 | 9.0% → 9.0% |
| Long document / Uzun doküman / Langes Dokument | 76.0 → 8.8 | 9.0% → 9.0% |
| Selection / Seçim / Auswahl | 35.5 → 9.6 | 100% → 1.4% |
| 2,401 items / öğe / Elemente | — → 26.7 | 100% → 9.0% |
| 64 cells / hücre / Zellen | 3.1 → 5.7 | 100% → 20.7% |

Linux x86-64 VM; 1020 × 800, scale 1; median of five analysis passes per frame, 24 frames per workload. These are the original v2 results, before post-review fixes. They are not native GPU timings.

## Correctness before speed

A faster renderer is not useful if old pixels remain on the screen. Lean checked 29 declarations for the v1 abstract model, including the incremental-update theorem and counterexamples to unsafe rules. The original v1 suite reported zero byte mismatches over 14,126 transitions; v2 reported zero in 27,000 randomized frames in its Linux harness.

These results have a boundary. Proofs cover the modeled semantics, not all C code, all CSS or GPU hardware. Rounded 8-bit alpha compositing is not generally associative. A token hash can collide, and v2 matching is not yet kernel-verified.

Independent review found real problems: text descenders could be missed and floating-point coordinates could cause a one-row error on scroll. The fixes widen bounds and refuse reuse when the modeled pixel edges do not translate exactly. The post-review Mac harness passed 58 live scene steps without mismatches. The safety gate raised painted area in some scroll fixtures from 9.0% to 12.9%. We accept that cost; byte equality for all antialiased CoreGraphics output is not claimed.

## The cost of doing less

Retaining pixels is not free. On the original Metal UMA experiment the additional viewport surface increased peak physical footprint by 12.1–15.3 MiB. Damage analysis also costs time. When much of the screen changes, it is cheaper to repaint everything; we use a conservative 40% coverage fallback based on the v1 sweep. Global reflow and fullscreen animation were regressions in the original experiment.

The implementation has been merged, but damage rendering remains experimental and opt-in (HOKKA_DAMAGE=1). Native Windows and Linux shell validation and comparable native v2 energy results are still missing from the cited experiments. We have not rerun the complete v1 benchmark matrix on the merged head.

The next question is how to avoid even the unnecessary analysis. A trustworthy scene revision signal could help when the scene has not changed. That is a direction for future work, not a measured gain.

## A smaller amount of work

The Algebra of Pixels and The Algebra of Damage belong together. One asks how to evaluate a necessary pixel more economically. The other asks whether that pixel needs evaluating again. Neither requires a second scene graph or a new browser architecture.

For Hokka, progress is not simply a higher frame rate. It is the ability to reach the same visible result with less computation, while making the cost of memory, correctness and energy explicit. We would rather draw less than draw more quickly.

## Sources and reproduction

- [Experiment 008 — PR #215](https://github.com/ddawnlll/hokka-browser/pull/215)
- [Damage v2 — PR #216](https://github.com/ddawnlll/hokka-browser/pull/216)
- [Experiment 008 v1 — results](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/RESULTS.md)
- [Damage v2 — results & post-review fixes](https://github.com/ddawnlll/hokka-browser/blob/ed08e4b73cc23048eeddd8e6fffb8c79b8cb1256/docs/research/rendering-008/DAMAGE_V2.md)
- [Lean audit (v1)](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/PROOF_AUDIT.md)
- [Reproduction (v1)](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/REPRODUCE.md)
- [Implementation](https://github.com/ddawnlll/hokka-browser/blob/ed08e4b73cc23048eeddd8e6fffb8c79b8cb1256/host/damage.c)
