# Experiment 008 — Hardware Energy Analysis (`ENERGY.md`)

**Measurement Method:** Direct unprivileged Apple Silicon M3 Pro per-process hardware energy counters (`ri_energy_nj`, nanojoule resolution) and retired instruction counters (`ri_instructions`) read via `proc_pid_rusage(pid, RUSAGE_INFO_V6, &ri)` in `macos/main.m`, `econ_bench.m`, and `run_browsers_008.py`. No synthetic power models or extrapolated watt estimates were used.

---

## 1. Real-Web & Interactive Energy Reduction (7-Run Medians, Live `Hokka.app`)

| Category | Workload | Full Energy (mJ) | Damage Energy (mJ) | Reduction | Visual & Rate Equivalence |
|---|---|---:|---:|---:|---|
| Real Web | `F01_wikipedia_tr.html` (1.5s) | 2,051.7 | **1,023.5** | **-50.1%** | 120 Hz scroll, identical pixels |
| Real Web | `F02_docs_page.html` (1.5s) | 1,811.7 | **469.2** | **-74.1%** | 120 Hz scroll |
| Real Web | `F03_github_ui.html` (1.5s) | 3,622.7 | **1,710.2** | **-52.8%** | 120 Hz status badge tick |
| Real Web | `F04_news_images.html` (1.5s) | 1,861.3 | **683.6** | **-63.3%** | 120 Hz image-heavy scroll |
| Interactive | `F05_chat_app.html` (1.5s) | 1,779.1 | **333.7** | **-81.2%** | 120 Hz typing indicator |
| Interactive | `F06_long_scroll_doc.html` (1.5s) | 2,507.8 | **552.9** | **-78.0%** | 120 Hz scroll |
| Interactive | `F07_text_editor.html` (1.5s) | 1,807.5 | **692.0** | **-61.7%** | 120 Hz caret + active line |
| Interactive | `F08_hover_grid.html` (1.5s) | 2,526.3 | **342.4** | **-86.4%** | 120 Hz card hover swap |
| Interactive | `F09_sticky_nav.html` (1.5s) | 1,833.1 | **519.1** | **-71.7%** | 120 Hz sticky-header scroll |
| Synthetic | `F10_animated_opacity.html` (CG) | 3,851.4 | **573.1** | **-85.1%** | 30.8 FPS → 120 FPS (4× rate at 1/6.7 energy!) |
| Synthetic | `F10_animated_opacity.html` (GPU AR-SCC: `B→D` / `A→D`) | 336.0 (`B`) / 330.3 (`A`) | **221.1** (`D`) | **-34.2% vs `B` / -33.1% vs `A`** | 3.88× more frames (`299` vs `77`) on scissored Metal |
| Synthetic | `F11_shadows_filters.html` | 2,859.5 | **408.3** | **-85.7%** | 120 Hz translucent card |
| Worst-Case | `F12_rapid_layout_mut.html` | 990.6 | **883.4** | -10.8% | Full fallback (`q=1.0`) |
| Worst-Case | `F13_fullscreen_anim.html` | 700.9 | 716.3 | **+2.2%** | Full fallback (`q=1.0`) |
| Adversarial | `F14_adversarial_frag.html` | 1,409.5 | **1,325.4** | -6.0% | Fast collapse (`q=1.0`) |

---

## 2. 60-Second Active-Scroll Energy & Instruction Proof

| 60s Workload (`~7,194` frames @ 120 Hz) | Full Repaint | Incremental Damage | Savings | Average Power Draw (Full → Damage) |
|---|---:|---:|---:|---:|
| **`F06_long_scroll_doc.html`** | `97.85 J` (`293.2 B` instr) | **`19.96 J` (`59.9 B` instr)** | **`-79.6%` energy / `-79.6%` instr** | `1.63 W → 0.33 W` (`4.90×` lower!) |
| **`F01_wikipedia_tr.html`** | `55.94 J` (`176.0 B` instr) | **`18.31 J` (`59.5 B` instr)** | **`-67.3%` energy / `-66.2%` instr** | `0.93 W → 0.31 W` (`3.05×` lower!) |

Both 60-second runs maintained **`0` idle GPU submissions** during recovery (`idle_frames = 0`), preserving Hokka's strict draw-on-demand invariant `[M:I9]`.

---

## 3. Per-Frame Energy Scaling by Damage Coverage (`econ_bench.m`, Post-Fix Run)

On Wikipedia TR (`2880×1800` `@2x`, `19.78 MiB` framebuffer):
- Full repaint (`q=100%`): `5.442 mJ / frame`
- `q=0.1%, 0.5%, 1.0%`: `0.000 mJ` (quantized below one macOS kernel `ri_energy_nj` tick over 60 fast frames `< 3 ms`)
- `q=2%`: `0.863 mJ / frame` (**`-84.1%`**)
- `q=5%`: `0.498 mJ / frame` (**`-90.9%`**)
- `q=10%`: `0.822 mJ / frame` (**`-84.9%`**)
- `q=20%`: `1.128 mJ / frame` (**`-79.3%`**)
- `q=35%`: `1.851 mJ / frame` (**`-66.0%`**)
- `q=50%`: `2.686 mJ / frame` (**`-50.6%`**)
- `q=80%` (unconditional, no fallback): `5.830 mJ / frame` (**`+7.1%` WORSE!** — proving why the `q = 0.40` fallback threshold is essential for energy as well as latency).

![Hardware Energy Consumption](charts/energy_consumption.svg)
