# Hokka research blog — The Algebra of Pixels

## Preview

From this directory run `python3 -m http.server 8080`, then open `http://localhost:8080/blog/the-algebra-of-pixels.html` or `/blog/`.

The homepage and research index feature the new English article. Earlier drafts remain accessible at their original URLs. The previous Pixels as Programs draft is explicitly archived.

## Data and design

Nine native HTML/CSS/SVG figures, four interactive mathematical demonstrations/calculators, dark mode, mobile layout, sticky desktop contents, progress indicator, numbered references, and downloadable `blog/data/experiment-003-summary.csv` (a transcription of the published summary, not raw per-frame samples). No chart library or generated image is required. The blog inherits the existing optional web font import; system fallbacks remain available. The new article body and chart labels use native fonts.

Editorial inspiration: Anthropic Economic Index (https://www.anthropic.com/research/the-anthropic-economic-index) and the existing Hokka research design. Original brand and homepage layout retained.

Sources: PR #114, #122, #123 and pinned Experiment 003 commit `20ea01de50db378c933751ebe766a193a3aeb5d0`. The article separates reported measurements, exact-math proofs, exploratory comparisons and unmeasured hypotheses. No browser superiority, energy reduction or sparse-coefficient measurement is asserted. Benchmarks/Lean were not rerun as part of this website revision.

## Validation

- Local blog links/anchors and unique IDs: checked.
- JavaScript syntax: checked with Node.
- Chromium rendered the same HTML/CSS/JS inline (local navigation blocked by environment policy); inspected desktop hero, chart and mobile screenshot, verified no horizontal overflow at 1440 and 390 CSS pixels, tested opacity, quantization boundary, coefficient calculator, tree operation counts and theme toggle; no page errors. The optional remote font was omitted in the inline visual check.
- Real URL navigation and deployment smoke test are still required on the user's machine.

## Deployment

Copy the contents of `hokka-site/` into your GitHub Pages publishing directory. The new page and blog index remain marked `noindex` pending publication approval; remove the meta tag from those pages when ready to publish. Noindex is not access control. This package has not been deployed. The source homepage's missing local font assets are unchanged; its existing fallback is preserved.

## December 12, 2026 — The Algebra of Damage

The new featured article has English, Turkish and German HTML and Markdown editions. The Algebra of Pixels remains at its original URLs and in the archive. The new article separates historical v1 macOS and v2 Linux harness evidence from post-review verification; it makes no cross-browser superiority or total CPU/RAM reduction claim. The CSV is a transcription of cited report values, not raw benchmark data. The existing noindex policy is retained pending publication approval. No benchmark rerun or deployment is part of the editorial change.
