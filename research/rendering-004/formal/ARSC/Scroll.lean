import ARSC.Core
import ARSC.Compiler
import ARSC.Quantization
import ARSC.VectorAndTree

/-! Scroll-dependent scene evaluation `F(p, θ)`, conditional soundness theorems
for translation equivariance, algebraic reduction preservation, region caching,
dependency invalidation, conservative spatial pruning, newly exposed regions,
and ordered monoid-tree updates, plus explicit counterexamples for unsafe reuse.

Exact-real model: proves semantic correctness within the modeled fragment;
does NOT establish GPU speed, floating-point identity, or browser performance. -/
namespace ARSC
noncomputable section
open Classical

abbrev Point2 := ℝ × ℝ

structure Rect where
  x0 : ℝ
  y0 : ℝ
  x1 : ℝ
  y1 : ℝ

def Rect.contains (r : Rect) (p : Point2) : Prop :=
  r.x0 ≤ p.1 ∧ p.1 < r.x1 ∧ r.y0 ≤ p.2 ∧ p.2 < r.y1

-- Dependency state θ: scroll offset, viewport, dynamic params, clip, resource gen, backdrop.
structure DepState where
  scrollX  : ℝ
  scrollY  : ℝ
  vw       : ℝ
  vh       : ℝ
  params   : Nat → ℝ
  vpClip   : Rect
  resGen   : Nat
  backdrop : Point2 → ℝ

def shiftScroll (θ : DepState) (dx dy : ℝ) : DepState :=
  { θ with scrollX := θ.scrollX + dx, scrollY := θ.scrollY + dy }

def translatePt (p : Point2) (dx dy : ℝ) : Point2 :=
  (p.1 + dx, p.2 + dy)

-- Scene expression distinguishing document-space vs viewport-fixed/sticky/clipped nodes.
inductive ScrollExpr where
  | lit         : Transfer → ScrollExpr
  | docSample   : (Point2 → Transfer) → ScrollExpr
  | fixedSample : (Point2 → Transfer) → ScrollExpr
  | stickySample : ℝ → (Point2 → Transfer) → ScrollExpr
  | docClip     : Rect → ScrollExpr → ScrollExpr
  | vpClip      : ScrollExpr → ScrollExpr
  | over        : ScrollExpr → ScrollExpr → ScrollExpr
  | group       : ℝ → ScrollExpr → ScrollExpr
  | groupParam  : Nat → ScrollExpr → ScrollExpr

-- Scene evaluation F(p, θ, e): output transfer at screen position `p` under state `θ`.
def evalScroll (p : Point2) (θ : DepState) : ScrollExpr → Transfer
  | .lit x => x
  | .docSample f => f (p.1 + θ.scrollX, p.2 + θ.scrollY)
  | .fixedSample f => f p
  | .stickySample minY f => f (p.1 + θ.scrollX, max minY (p.2 + θ.scrollY))
  | .docClip r e =>
      let dp := (p.1 + θ.scrollX, p.2 + θ.scrollY)
      if r.contains dp then evalScroll p θ e else identity
  | .vpClip e =>
      if θ.vpClip.contains p then evalScroll p θ e else identity
  | .over f b => compose (evalScroll p θ f) (evalScroll p θ b)
  | .group a e => opacity a (evalScroll p θ e)
  | .groupParam i e => opacity (θ.params i) (evalScroll p θ e)

-- Eligibility predicate: expression depends only on document-space coordinates
-- (no viewport-fixed, sticky, or viewport-relative clip nodes).
def ScrollEligible : ScrollExpr → Prop
  | .lit _ => True
  | .docSample _ => True
  | .fixedSample _ => False
  | .stickySample _ _ => False
  | .docClip _ e => ScrollEligible e
  | .vpClip _ => False
  | .over f b => ScrollEligible f ∧ ScrollEligible b
  | .group _ e => ScrollEligible e
  | .groupParam _ e => ScrollEligible e

-- ============================================================================
-- Theorem 1: Translation equivariance of eligible scene expressions
-- ============================================================================
theorem scroll_translation_equivariance (p : Point2) (θ : DepState) (dx dy : ℝ)
    (e : ScrollExpr) (helig : ScrollEligible e) :
    evalScroll p (shiftScroll θ dx dy) e =
      evalScroll (translatePt p dx dy) θ e := by
  induction e with
  | lit x => rfl
  | docSample f =>
      simp only [evalScroll, shiftScroll, translatePt]
      congr 1
      ext <;> ring
  | fixedSample _ => exact False.elim helig
  | stickySample _ _ => exact False.elim helig
  | docClip r e ih =>
      simp only [evalScroll, shiftScroll, translatePt]
      have hpt : (p.1 + (θ.scrollX + dx), p.2 + (θ.scrollY + dy)) =
                 (p.1 + dx + θ.scrollX, p.2 + dy + θ.scrollY) := by
        ext <;> ring
      rw [hpt]
      split_ifs
      · exact ih helig
      · rfl
  | vpClip _ => exact False.elim helig
  | over f b ihf ihb =>
      rcases helig with ⟨hf, hb⟩
      simp only [evalScroll, ihf hf, ihb hb]
  | group a e ih =>
      simp only [evalScroll, ih helig]
  | groupParam i e ih =>
      simp only [evalScroll]
      exact congrArg (opacity (θ.params i)) (ih helig)

-- ============================================================================
-- Theorem 2: Preservation of legal algebraic reductions across coordinate changes
-- ============================================================================
def foldScrollOver : ScrollExpr → ScrollExpr → ScrollExpr
  | .lit f, .lit b => .lit (compose f b)
  | f, b => .over f b

def foldScrollGroup (a : ℝ) : ScrollExpr → ScrollExpr
  | .lit g => .lit (opacity a g)
  | e => .group a e

def reduceScroll : ScrollExpr → ScrollExpr
  | .lit x => .lit x
  | .docSample f => .docSample f
  | .fixedSample f => .fixedSample f
  | .stickySample m f => .stickySample m f
  | .docClip r e => .docClip r (reduceScroll e)
  | .vpClip e => .vpClip (reduceScroll e)
  | .over f b => foldScrollOver (reduceScroll f) (reduceScroll b)
  | .group a e => foldScrollGroup a (reduceScroll e)
  | .groupParam i e => .groupParam i (reduceScroll e)

theorem foldScrollOver_sound (p : Point2) (θ : DepState) (a b : ScrollExpr) :
    evalScroll p θ (foldScrollOver a b) = compose (evalScroll p θ a) (evalScroll p θ b) := by
  cases a <;> cases b <;> rfl

theorem foldScrollGroup_sound (p : Point2) (θ : DepState) (a : ℝ) (e : ScrollExpr) :
    evalScroll p θ (foldScrollGroup a e) = opacity a (evalScroll p θ e) := by
  cases e <;> rfl

theorem reduceScroll_sound (p : Point2) (θ : DepState) (e : ScrollExpr) :
    evalScroll p θ (reduceScroll e) = evalScroll p θ e := by
  induction e with
  | lit _ => rfl
  | docSample _ => rfl
  | fixedSample _ => rfl
  | stickySample _ _ => rfl
  | docClip r e ih => simp only [reduceScroll, evalScroll, ih]
  | vpClip e ih => simp only [reduceScroll, evalScroll, ih]
  | over f b ihf ihb => simp only [reduceScroll, evalScroll, foldScrollOver_sound, ihf, ihb]
  | group a e ih => simp only [reduceScroll, evalScroll, foldScrollGroup_sound, ih]
  | groupParam i e ih => simp only [reduceScroll, evalScroll, ih]

theorem reduceScroll_equivariant (p : Point2) (θ : DepState) (dx dy : ℝ)
    (e : ScrollExpr) (helig : ScrollEligible e) :
    evalScroll p (shiftScroll θ dx dy) (reduceScroll e) =
      evalScroll (translatePt p dx dy) θ e := by
  rw [reduceScroll_sound, scroll_translation_equivariance p θ dx dy e helig]

-- ============================================================================
-- Theorem 3 & 4: Sound cached region reuse & dependency-aware invalidation
-- ============================================================================
def DepCompatible (θ₁ θ₂ : DepState) : Prop :=
  θ₁.params = θ₂.params ∧ θ₁.resGen = θ₂.resGen

theorem evalScroll_dep_invariant (p : Point2) (θ₁ θ₂ : DepState) (e : ScrollExpr)
    (helig : ScrollEligible e)
    (hscroll : θ₁.scrollX = θ₂.scrollX ∧ θ₁.scrollY = θ₂.scrollY)
    (hdep : DepCompatible θ₁ θ₂) :
    evalScroll p θ₁ e = evalScroll p θ₂ e := by
  rcases hscroll with ⟨hsx, hsy⟩
  rcases hdep with ⟨hp, _⟩
  induction e with
  | lit _ => rfl
  | docSample f => simp only [evalScroll, hsx, hsy]
  | fixedSample _ => exact False.elim helig
  | stickySample _ _ => exact False.elim helig
  | docClip r e ih =>
      simp only [evalScroll, hsx, hsy]
      split_ifs
      · exact ih helig
      · rfl
  | vpClip _ => exact False.elim helig
  | over f b ihf ihb =>
      rcases helig with ⟨hf, hb⟩
      simp only [evalScroll, ihf hf, ihb hb]
  | group a e ih => simp only [evalScroll, ih helig]
  | groupParam i e ih => simp only [evalScroll, hp, ih helig]

theorem cached_region_reuse_sound (R : Set Point2) (θ₁ θ₂ : DepState)
    (e : ScrollExpr) (helig : ScrollEligible e)
    (hdep : DepCompatible θ₁ θ₂) :
    ∀ p ∈ R,
      evalScroll p θ₂ e =
        evalScroll (translatePt p (θ₂.scrollX - θ₁.scrollX) (θ₂.scrollY - θ₁.scrollY)) θ₁ e := by
  intro p _
  let dx := θ₂.scrollX - θ₁.scrollX
  let dy := θ₂.scrollY - θ₁.scrollY
  have hshift : evalScroll p (shiftScroll θ₁ dx dy) e =
                evalScroll (translatePt p dx dy) θ₁ e :=
    scroll_translation_equivariance p θ₁ dx dy e helig
  rw [← hshift]
  apply evalScroll_dep_invariant p θ₂ (shiftScroll θ₁ dx dy) e helig
  · constructor <;> simp [shiftScroll, dx, dy]
  · exact ⟨hdep.1.symm, hdep.2.symm⟩

-- Dependency signature invalidation: cache lookup only hits when DepCompatible holds.
def evalWithCache (cached : Point2 → Transfer) (valid : Prop) [Decidable valid]
    (fallback : Point2 → Transfer) (p : Point2) : Transfer :=
  if valid then cached p else fallback p

theorem invalidation_sound (cached fallback : Point2 → Transfer)
    (valid : Prop) [Decidable valid]
    (hvalid : valid → ∀ p, cached p = fallback p) (p : Point2) :
    evalWithCache cached valid fallback p = fallback p := by
  unfold evalWithCache
  split_ifs with h
  · exact hvalid h p
  · rfl

-- ============================================================================
-- Theorem 5: Conservative spatial pruning
-- ============================================================================
def Viewport (θ : DepState) : Set Point2 :=
  { p | 0 ≤ p.1 ∧ p.1 < θ.vw ∧ 0 ≤ p.2 ∧ p.2 < θ.vh }

theorem conservative_spatial_pruning (θ : DepState) (e : ScrollExpr)
    (h_off : ∀ p ∈ Viewport θ, evalScroll p θ e = identity) :
    ∀ p ∈ Viewport θ, evalScroll p θ (.lit identity) = evalScroll p θ e := by
  intro p hp
  simp only [evalScroll]
  exact (h_off p hp).symm

-- ============================================================================
-- Theorem 6: Visibility changes and newly exposed regions
-- ============================================================================
theorem newly_exposed_region_exact (VP₁ VP₂ : Set Point2)
    (θ₁ θ₂ : DepState) (e : ScrollExpr) (helig : ScrollEligible e)
    (hdep : DepCompatible θ₁ θ₂)
    (p : Point2) (hp : p ∈ VP₂)
    [Decidable (p ∈ VP₁)] :
    (if p ∈ VP₁ then
       evalScroll (translatePt p (θ₂.scrollX - θ₁.scrollX) (θ₂.scrollY - θ₁.scrollY)) θ₁ e
     else
       evalScroll p θ₂ e) = evalScroll p θ₂ e := by
  split_ifs with h1
  · exact (cached_region_reuse_sound VP₂ θ₁ θ₂ e helig hdep p hp).symm
  · rfl

-- ============================================================================
-- Theorem 7: Ordered monoid-tree updates under valid cached summaries
-- ============================================================================
inductive TreePath where
  | here  : TreePath
  | left  : TreePath → TreePath
  | right : TreePath → TreePath

def updateTree : MonoidTree → TreePath → Transfer → MonoidTree
  | .leaf _, .here, v => .leaf v
  | .node l r, .left path, v => .node (updateTree l path v) r
  | .node l r, .right path, v => .node l (updateTree r path v)
  | t, _, _ => t

theorem monoid_tree_update_sound (t : MonoidTree) (path : TreePath) (v : Transfer) :
    treeEval (updateTree t path v) = evalStack (treeLeaves (updateTree t path v)) := by
  exact treeEval_eq_evalStack (updateTree t path v)

-- ============================================================================
-- Counterexamples for unsafe reuse
-- ============================================================================

-- Counterexample 1: Fractional/subpixel scroll changes sharp-edge pixel-center sampling
-- (integer-pixel cached blit cannot reproduce fractional scroll).
def edgeHalf (p : Point2) : Transfer :=
  if p.1 < 1 then ⟨1, 0⟩ else identity

theorem subpixel_scroll_counterexample :
    let θ₀ : DepState := ⟨0, 0, 10, 10, fun _ => 1, ⟨0, 0, 10, 10⟩, 0, fun _ => 0⟩
    let θ_sub : DepState := shiftScroll θ₀ (1/2) 0
    evalScroll (1/2, 0) θ₀ (.docSample edgeHalf) ≠
      evalScroll (1/2, 0) θ_sub (.docSample edgeHalf) := by
  intro θ₀ θ_sub h
  have hc := congrArg Transfer.c h
  simp only [evalScroll, shiftScroll, θ₀, θ_sub, edgeHalf, identity] at hc
  norm_num at hc

-- Counterexample 2: Changed viewport clip invalidates cached reuse.
theorem changed_clip_counterexample :
    let θ₁ : DepState := ⟨0, 0, 10, 10, fun _ => 1, ⟨0, 0, 10, 10⟩, 0, fun _ => 0⟩
    let θ₂ : DepState := { θ₁ with vpClip := ⟨0, 0, 1, 1⟩ }
    evalScroll (5, 5) θ₁ (.vpClip (.lit ⟨1, 0⟩)) ≠
      evalScroll (5, 5) θ₂ (.vpClip (.lit ⟨1, 0⟩)) := by
  intro θ₁ θ₂ h
  have hc := congrArg Transfer.c h
  dsimp only [θ₁, θ₂] at hc
  norm_num [evalScroll, Rect.contains, identity] at hc

-- Counterexample 3: Newly visible content after scrolling invalidates prior offscreen pruning.
def bandRect (p : Point2) : Transfer :=
  if 100 ≤ p.2 ∧ p.2 < 120 then ⟨1, 0⟩ else identity

theorem newly_visible_content_counterexample :
    let θ₁ : DepState := ⟨0, 0, 100, 100, fun _ => 1, ⟨0, 0, 100, 100⟩, 0, fun _ => 0⟩
    let θ₂ : DepState := shiftScroll θ₁ 0 50
    (∀ p ∈ Viewport θ₁, evalScroll p θ₁ (.docSample bandRect) = identity) ∧
    evalScroll (10, 60) θ₂ (.docSample bandRect) ≠ identity := by
  intro θ₁ θ₂
  constructor
  · intro p hp
    rcases hp with ⟨_, _, _, hy1⟩
    dsimp only [θ₁] at hy1
    simp only [evalScroll, θ₁, bandRect]
    split_ifs with h
    · linarith
    · rfl
  · intro h
    have hc := congrArg Transfer.c h
    dsimp only [θ₁, θ₂] at hc
    norm_num [evalScroll, shiftScroll, bandRect, identity] at hc

-- Counterexample 4a: Fixed/viewport-relative overlay breaks pure translation equivariance.
theorem fixed_overlay_not_equivariant :
    let θ : DepState := ⟨0, 0, 100, 100, fun _ => 1, ⟨0, 0, 100, 100⟩, 0, fun _ => 0⟩
    evalScroll (0, 0) (shiftScroll θ 2 10) (.fixedSample edgeHalf) ≠
      evalScroll (translatePt (0, 0) 2 10) θ (.fixedSample edgeHalf) := by
  intro θ h
  have hc := congrArg Transfer.c h
  simp only [evalScroll, shiftScroll, translatePt, θ, edgeHalf, identity] at hc
  norm_num at hc

-- Counterexample 4b: Changed backdrop invalidates cached composited output of translucent layer.
theorem changed_backdrop_counterexample :
    let layer : Transfer := ⟨1/2, 1/2⟩
    applyTransfer layer 0 ≠ applyTransfer layer 1 := by
  intro layer h
  norm_num [applyTransfer, layer] at h

-- Counterexample 5: Stale swapchain / changed dynamic parameter (DOM mutation) invalidates reuse.
theorem stale_swapchain_counterexample :
    let θ₁ : DepState := ⟨0, 0, 100, 100, fun _ => 1/4, ⟨0, 0, 100, 100⟩, 1, fun _ => 0⟩
    let θ₂ : DepState := ⟨0, 0, 100, 100, fun _ => 3/4, ⟨0, 0, 100, 100⟩, 2, fun _ => 0⟩
    evalScroll (0, 0) θ₁ (.groupParam 0 (.lit ⟨1, 0⟩)) ≠
      evalScroll (0, 0) θ₂ (.groupParam 0 (.lit ⟨1, 0⟩)) := by
  intro θ₁ θ₂ h
  have hc := congrArg Transfer.c h
  simp only [evalScroll, opacity, θ₁, θ₂] at hc
  norm_num at hc

end
end ARSC
