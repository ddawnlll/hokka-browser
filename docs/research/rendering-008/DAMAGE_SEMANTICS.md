# Experiment 008 — Formal Damage Semantics (`DAMAGE_SEMANTICS.md`)

This document defines the mathematical model of incremental rendering damage used across Lean 4 verification (Phase 008.2), the minimal damage representation (Phase 008.3), backend integration (Phase 008.4), and bit-exact differential testing (Phase 008.5).

---

## 1. Core Definitions

Let:
- $P = \{0, \dots, W - 1\} \times \{0, \dots, H - 1\} \subset \mathbb{Z}^2$ be the finite output pixel domain for a viewport of physical dimensions $W \times H$.
- $C$ be the output pixel codomain (in concrete Hokka rendering, premultiplied `RGBA8` / `BGRA8` 4-tuples $\in \{0, \dots, 255\}^4$; in abstract proofs, an arbitrary color type $C$ with decidable equality).
- $\mathcal{S}$ be the space of renderable scenes, where a scene $S = (\text{bg}, \text{scroll}, \text{gen}, [e_0, \dots, e_{n-1}])$ consists of:
  - Canvas background color $\text{bg} \in C$,
  - Viewport scroll offset $\text{scroll} = (s_x, s_y) \in \mathbb{R}^2$ (with integer subset $\mathbb{Z}^2$),
  - Resource generation map $\text{gen} : \text{ResId} \to \mathbb{N}$ (covering image pixel buffers and font/glyph atlases),
  - An ordered list of scene primitives $e_0, \dots, e_{n-1}$ in **canonical paint order** (index $0$ painted first / backmost; index $n-1$ painted last / frontmost).
- $R : \mathcal{S} \times P \to C$ be the **canonical pixel evaluator**. $R$ evaluates primitives strictly in canonical paint order with exact declared integer/rounding semantics. We **do not** assume associativity of rounded `RGBA8` compositing.

### 1.1 Actual Damage
Given two consecutive frames with scenes $S$ (previous) and $S'$ (next), the **actual damage set** is:

$$D(S, S') = \{ p \in P \mid R(S, p) \neq R(S', p) \}$$

### 1.2 Conservative Computed Damage & Soundness Invariant
A damage analyzer $\hat{D} : \mathcal{S} \times \mathcal{S} \to \mathcal{P}(P)$ is **sound** if and only if:

$$\forall S, S' \in \mathcal{S}, \quad D(S, S') \subseteq \hat{D}(S, S')$$

Equivalently, for every pixel $p \notin \hat{D}(S, S')$, $R(S, p) = R(S', p)$.

### 1.3 Incremental Evaluation Exactness
Given a valid previous framebuffer $B : P \to C$ satisfying the **buffer validity precondition** $\forall p \in P,\; B(p) = R(S, p)$, the incremental evaluator $R_{\text{inc}}(B, S', \hat{D})$ is defined pointwise by:

$$R_{\text{inc}}(B, S', \hat{D})(p) = \begin{cases} R(S', p) & \text{if } p \in \hat{D} \\ B(p) & \text{if } p \notin \hat{D} \end{cases}$$

**Theorem (`incremental_exact`):** If $B = R(S, \cdot)$ and $D(S, S') \subseteq \hat{D}$, then:

$$\forall p \in P, \quad R_{\text{inc}}(B, S', \hat{D})(p) = R(S', p)$$

**Critical Boundary Condition:** When rendering a damaged pixel $p \in \hat{D}$, $R(S', p)$ evaluates **all primitives in $S'$ whose visual support intersects $p$**, in **canonical paint order**, starting from $\text{bg}'$ — never merely the mutated primitive alone.

---

## 2. Visual Support and Effect Expansion

Every primitive $e$ has:
- **Base geometry bounds** $\text{geom}(e) \subseteq \mathbb{Z}^2$ (the integer pixel bounding box covering the primitive's layout box, border stroke, glyph overhang, or rounded corner AA halo, intersected with its active clip rect $\text{clip}(e)$).
- **Effect expansion radius** $\rho(e) \in \mathbb{N}$:
  - Axis-aligned solid/bordered rect, text, image, mask: $\rho = 0$ (AA/stroke/overhang already included in conservative $\text{geom}(e)$).
  - Box shadow with blur radius $r$ and spread $\sigma$ and offset $(\delta_x, \delta_y)$: expands visual bounds by offset + $\lceil |\sigma| + 3r \rceil$ (or exact kernel radius $k$).
  - Local blur/convolution filter with finite kernel radius $k \in \mathbb{N}$: expands visual bounds by Minkowski dilation $\oplus B_\infty(k)$, where $(x, y) \in A \oplus B_\infty(k) \iff \exists (x', y') \in A,\; |x - x'| \le k \land |y - y'| \le k$.
- **Effective visual support:** $\text{supp}(e) = (\text{geom}(e) \oplus B_\infty(\rho(e))) \cap \text{clip}(e) \cap P$.

Outside $\text{supp}(e)$, primitive $e$ acts as the exact identity operator at pixel $p$.

---

## 3. Damage Propagation Rules Across All 12 Operation Classes

Let $\text{valid\_surface} \in \{\text{true}, \text{false}\}$ denote whether the retained target buffer is proven to hold $R(S, \cdot)$. If $\text{valid\_surface} = \text{false}$ (first frame, resize, DPR change, surface loss/recreation, or unverified swapchain image), then:

$$\hat{D}(S, S') = P \quad (\text{mandatory full repaint})$$

Otherwise, let $\hat{D}$ accumulate the union of conservative damage regions from each rule below:

| # | Mutation / Feature | Conservative Damage Rule | Why Naive Shortcuts Fail |
|---|---|---|---|
| **1** | **Primitive insertion** ($e$ added in $S'$) | $\text{supp}(e)$ | Must redraw all pixels under $e$'s new support in canonical order. |
| **2** | **Primitive deletion** ($e$ removed from $S$) | $\text{supp}(e)$ | Omitting deleted-object bounds leaves ghost pixels from $S$. |
| **3** | **Geometry change** ($e \to e'$: position, size, radius, border) | $\text{supp}(e) \cup \text{supp}(e')$ | **New bounds only** misses newly uncovered pixels in $\text{supp}(e) \setminus \text{supp}(e')$. |
| **4** | **Color & opacity change** ($e \to e'$, same geometry) | $\text{supp}(e) \cup \text{supp}(e') = \text{supp}(e)$ | Pointwise change affects every pixel in $\text{supp}(e)$ (and any downstream filter/backdrop reading $\text{supp}(e)$). |
| **5** | **Paint-order / z-order change** (permutation of indices) | $\bigcup_{i \text{ reordered}} \text{supp}(e_i)$ (or pairwise overlap $\text{supp}(e_i) \cap \text{supp}(e_j)$ for inverted pairs $(i,j)$) | Swapping two overlapping primitives changes pixels in their intersection even if neither primitive's attributes changed. |
| **6** | **Clip change** ($\text{clip}(e) \to \text{clip}(e')$) | $\text{supp}_{\text{old}}(e) \cup \text{supp}_{\text{new}}(e')$ (tightly: $(\text{geom}(e) \cap (\text{clip} \triangle \text{clip}'))$ if geometry unchanged) | Expanding clip exposes new pixels; shrinking clip uncovers background. |
| **7** | **Integer & fractional transforms** | **Integer translation** $(\Delta x, \Delta y) \in \mathbb{Z}^2$: $\text{supp}(e) \cup \text{supp}(T_{\Delta}(e))$. **Fractional translation, scale, rotation, skew, or subpixel DPR**: conservatively expand $\text{supp}$ to integer-snapped outer pixel hull $\lfloor x_{\min} \rfloor \dots \lceil x_{\max} \rceil$ and **disallow** pixel-blit reuse across fractional shifts. | Fractional shifts resample anti-aliased edges and subpixel glyphs; treating them as integer copies causes silent pixel drift. |
| **8** | **Scroll offsets** ($\Delta s = s' - s$) | **Exact integer physical pixel shift** $(\Delta x, \Delta y) \in \mathbb{Z}^2$ with identical scene & no unshifted fixed/sticky mismatch: translate retained pixels by $(-\Delta x, -\Delta y)$ on overlap $O = P \cap (P - \Delta)$, mark newly exposed strip $P \setminus O$ damaged, plus old & new bounds of any fixed/sticky overlays and any mutated items. **Fractional physical pixel shift** ($\Delta s \cdot \text{dpr} \notin \mathbb{Z}^2$): **fallback to full viewport damage $P$**. | Subpixel scroll shifts sampling phase everywhere; fixed/sticky overlays leave ghost trails at their old translated position if not damaged in both old-translated and new positions. |
| **9** | **Image & glyph resource generation changes** ($\text{gen}(r) \neq \text{gen}'(r)$) | For every primitive $e$ referencing resource $r$ with $\text{gen}(r) \neq \text{gen}'(r)$: add $\text{supp}(e)$. If a global font/fallback table generation bumps: conservatively mark all text primitives (or $P$). | Pointer equality on `rgba_ptr` can alias after free/realloc; monotonic generation counters prevent stale cache reuse. |
| **10** | **Isolated compositing groups** ($G_\alpha(X)$) | Pointwise isolated opacity group: damage inside $X$ propagates pointwise to $\hat{D}_{\text{inner}} \cap \text{bounds}(G)$. If group opacity $\alpha$ or group clip/bounds changes: damage $\text{bounds}_{\text{old}}(G) \cup \text{bounds}_{\text{new}}(G)$. Any pixel inside $\hat{D}$ that hits $G$ re-evaluates the **entire** group $G$ at that pixel. | Cannot incrementally re-composite a single child over an already-flattened group pixel without violating non-distributivity of group opacity. |
| **11** | **Masks** ($M \otimes X$) | Mask change damages $\text{supp}(M) \cup \text{supp}(M')$ intersected with group bounds; content change inside masked group propagates pointwise within $\text{supp}(M')$ (conservatively $\text{supp}(X_{\text{old}}) \cup \text{supp}(X_{\text{new}})$). | Changing mask alpha alters visibility of underlying masked children even when children are unchanged. |
| **12** | **Filters, shadows, and backdrop dependencies** | **Local filter / blur / drop-shadow** with kernel radius $k$: any input damage $D_{\text{in}}$ entering the filter's input domain dilates to $(D_{\text{in}} \oplus B_\infty(k)) \cap \text{clip}(F)$. **Backdrop-filter** ($B_k$) reading framebuffer below it: any damage $D_{\text{below}}$ intersecting $\text{bounds}(B_k) \oplus B_\infty(k)$ dilates through $k$ onto $\text{bounds}(B_k)$: $\hat{D} \mathrel{\cup}= ((D_{\text{below}} \oplus B_\infty(k)) \cap \text{bounds}(B_k))$. **Global / unbounded / unsupported effects** (e.g., unknown SVG filter graph, arbitrary shader, non-local blend): **fail closed to full viewport damage $P$**. | Without dilation by $k$, blur tails outside the mutated primitive stay stale; without backdrop propagation, frosted-glass overlays retain stale blurred content when background moves. |

---

## 4. Scroll-Reuse Theorem Semantics

When the scroll offset changes by an **exact integer physical pixel vector** $\delta = (d_x, d_y) \in \mathbb{Z}^2$:
Let the **scroll-equivariant overlap region** be:

$$O(\delta) = \{ p \in P \mid p + \delta \in P \}$$

If a scene decomposes cleanly (or for every $p \in O(\delta) \setminus \hat{D}_{\text{local}}$) such that:
1. Retained buffer $B$ satisfies $B(q) = R(S, q)$ for all $q \in P$,
2. Every pixel $p \in O(\delta) \setminus \hat{D}_{\text{local}}$ satisfies translation equivariance $R(S', p) = R(S, p + \delta)$ (which holds when all primitives affecting $p$ in $S'$ and $p + \delta$ in $S$ are identical scrolling primitives shifted by $-\delta$, with identical resource generations, identical canvas background, and no fixed/sticky/backdrop/filter mismatch crossing $p$),

Then setting:

$$B_{\text{scroll}}(p) = \begin{cases} B(p + \delta) & \text{if } p \in O(\delta) \setminus \hat{D}_{\text{local}} \\ R(S', p) & \text{otherwise (exposed strip } P \setminus O(\delta) \text{ or } \hat{D}_{\text{local}}\text{)} \end{cases}$$

yields $B_{\text{scroll}}(p) = R(S', p)$ for **all** $p \in P$.

Notice how **fixed and sticky overlays** fit naturally into $\hat{D}_{\text{local}}$:
- A fixed overlay at screen rectangle $F$ does **not** move by $-\delta$.
- After blitting the old framebuffer by $-\delta$, the old fixed overlay pixels were mistakenly moved to $F - \delta$, while the new fixed overlay must appear at $F$.
- Therefore $\hat{D}_{\text{local}}$ **must** include $(F - \delta) \cup F$ (intersected with $P$). Both the old translated ghost location and the new location are redrawn cleanly in canonical paint order!

---

## 5. Conservative Fallback Contract (Never Silently Underestimate)

Whenever **any** of the following holds, the damage engine emits $\hat{D} = P$ (`FULL_REPAINT`) with an explicit reason code:
1. Retained surface invalid / uninitialized / resized / DPR changed / surface lost.
2. Canvas background color changed (`bg != bg'`).
3. Fractional physical-pixel scroll delta ($\Delta s \cdot \text{dpr} \notin \mathbb{Z}^2$).
4. Unsupported primitive kind, non-local filter, or unknown transform/effect.
5. Damage representation capacity exceeded (or damage coverage $q > q_{\text{fallback}}$, empirically calibrated to $q \ge 0.40$ in Phase 008.6 where partial redraw overhead approaches full repaint).
6. Scene diff budget exceeded (if scene structure changed too globally to diff cheaply in bounded time).

---

## 6. Supported Formalized Fragment vs Out-of-Scope Operations

**Formalized in Lean 4 (Phase 008.2):**
- Abstract pixel domain $P$, arbitrary color space $C$, and concrete 2D integer pixel lattice $\mathbb{Z}^2$ with integer rectangles and Chebyshev $L_\infty$ neighborhoods.
- Non-associative concrete rounded `RGBA8` compositing (explicitly **not** assuming associativity).
- Core soundness, incremental exactness, union closure, move support (`old ∪ new`), pointwise propagation, bounded-radius local filter propagation, integer scroll reuse over overlap + exposed strip, generation-gated resource cache reuse, and 8 explicit machine-checked counterexamples for unsafe rules.

**Explicitly Out of Formal Proof Scope (Fail-Closed in Runtime):**
- Continuous floating-point IEEE-754 rounding discrepancies between CoreGraphics and WGSL shaders.
- Subpixel text hinting/kerning differences across OS font rasterizers (CoreText vs DirectWrite vs FreeType).
- Arbitrary non-local SVG filter graphs or CSS 3D perspective transforms (always fail closed to full repaint $\hat{D} = P$).
