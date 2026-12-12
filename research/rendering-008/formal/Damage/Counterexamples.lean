import Damage.Core
import Damage.Integer
import Damage.Propagation

/-!
# Damage.Counterexamples — Machine-Checked Counterexamples for Unsafe Rules

Produces explicit constructive Lean 4 counterexamples proving why each of the
eight unsafe incremental rendering shortcuts fails:
1. `new_bounds_only_counterexample`
2. `missing_deleted_object_counterexample`
3. `incorrect_occlusion_counterexample`
4. `blur_without_expansion_counterexample`
5. `fractional_scroll_counterexample`
6. `changed_backdrop_counterexample`
7. `stale_cached_resource_counterexample`
8. `invalid_swapchain_counterexample`
-/

namespace HokkaDamage

/-- Helper: solid rect operator over `RGBA8`. -/
def solidRectOp (r : IRect) (col : RGBA8) : SupportedOp RGBA8 where
  supp := inRect r
  apply := fun p dst => if inRect r p then overRGBA8 col dst else dst
  id_outside := fun p dst h => by simp [h]

private def bgWhite : Pixel → RGBA8 := fun _ => whiteRGBA8
private def red8 : RGBA8 := ⟨255, 0, 0, 255⟩
private def semiBlue8 : RGBA8 := ⟨0, 0, 128, 128⟩
private def green8 : RGBA8 := ⟨0, 255, 0, 255⟩

/-- 1. Counterexample: New bounds only.
    Moving a red rect from `[0, 10) × [0, 10)` to `[20, 30) × [0, 10)` and only
    damaging the new rect fails `SoundDamage` at pixel `(0, 0)`. -/
theorem new_bounds_only_counterexample :
    let oldR : IRect := ⟨0, 0, 10, 10⟩
    let newR : IRect := ⟨20, 0, 30, 10⟩
    let S  := [solidRectOp oldR red8]
    let S' := [solidRectOp newR red8]
    ¬ SoundDamage (fun ops => evalOps bgWhite ops) S S' (inRect newR) := by
  intro oldR newR S S' hsound
  have hdiff : ActualDamage (fun ops => evalOps bgWhite ops) S S' (0, 0) := by
    simp only [ActualDamage, S, S', oldR, newR, evalOps, solidRectOp, bgWhite, red8, whiteRGBA8,
               inRect, overRGBA8, overChan8]
    decide
  have hin : inRect newR (0, 0) := hsound (0, 0) hdiff
  simp only [inRect, newR] at hin
  omega

/-- 2. Counterexample: Missing deleted-object damage.
    Deleting a red rect at `[0, 10) × [0, 10)` with empty damage `fun _ => False`
    fails `SoundDamage` at `(0, 0)`. -/
theorem missing_deleted_object_counterexample :
    let r : IRect := ⟨0, 0, 10, 10⟩
    let S  := [solidRectOp r red8]
    let S' : List (SupportedOp RGBA8) := []
    ¬ SoundDamage (fun ops => evalOps bgWhite ops) S S' (fun _ => False) := by
  intro r S S' hsound
  have hdiff : ActualDamage (fun ops => evalOps bgWhite ops) S S' (0, 0) := by
    simp only [ActualDamage, S, S', r, evalOps, solidRectOp, bgWhite, red8, whiteRGBA8,
               inRect, overRGBA8, overChan8]
    decide
  exact hsound (0, 0) hdiff

/-- 3. Counterexample: Incorrect occlusion elimination.
    A semi-transparent foreground rect (`alpha = 128 < 255`) covering `[0, 10) × [0, 10)`
    does NOT occlude changes to an underlying rect; suppressing damage to `False`
    produces the wrong pixel at `(0, 0)`. -/
theorem incorrect_occlusion_counterexample :
    let r : IRect := ⟨0, 0, 10, 10⟩
    let S  := [solidRectOp r red8, solidRectOp r semiBlue8]
    let S' := [solidRectOp r green8, solidRectOp r semiBlue8]
    ¬ SoundDamage (fun ops => evalOps bgWhite ops) S S' (fun _ => False) := by
  intro r S S' hsound
  have hdiff : ActualDamage (fun ops => evalOps bgWhite ops) S S' (0, 0) := by
    simp only [ActualDamage, S, S', r, evalOps, solidRectOp, bgWhite, red8, green8, semiBlue8,
               whiteRGBA8, inRect, overRGBA8, overChan8]
    decide
  exact hsound (0, 0) hdiff

/-- 4. Counterexample: Blur damage without support expansion.
    A 1D radius-1 box blur (`(img(x-1,y) + img(x,y) + img(x+1,y)) / 3`) applied
    after mutating a single pixel `(5, 5)` changes pixel `(6, 5)` outside `{(5, 5)}`. -/
def boxBlur1 (img : Pixel → Nat) (p : Pixel) : Nat :=
  (img (p.1 - 1, p.2) + img p + img (p.1 + 1, p.2)) / 3

theorem blur_without_expansion_counterexample :
    let img1 : Pixel → Nat := fun _ => 0
    let img2 : Pixel → Nat := fun p => if p = (5, 5) then 255 else 0
    let D_unexpanded : Pixel → Prop := fun p => p = (5, 5)
    ¬ SoundDamage (fun img p => boxBlur1 img p) img1 img2 D_unexpanded := by
  intro img1 img2 D_unexpanded hsound
  have hdiff : ActualDamage (fun img p => boxBlur1 img p) img1 img2 (6, 5) := by
    simp only [ActualDamage, boxBlur1, img1, img2]
    decide
  have hin : D_unexpanded (6, 5) := hsound (6, 5) hdiff
  cases hin

/-- 5. Counterexample: Fractional scroll treated as integer translation.
    Model a step edge at half-pixel coordinates (in 2× subpixel units, `edge = 2`):
    pixel `x` covers `[2x, 2x+2)`. At `scroll = 0` (0 subpixels), pixel `x=0` has
    coverage 0 (0%) and pixel `x=1` has coverage 2 (100%). At fractional scroll
    `scroll = 0.5 px` (`1` subpixel), pixel `x=0` has coverage 1 (50% = 128),
    which matches neither integer-shifted `x=0` (0) nor `x=1` (255). -/
def edgeSampleHalfPx (scrollHalfPx : Int) (x : Int) : Nat :=
  let s := 2 * x + scrollHalfPx
  if s + 2 ≤ 2 then 0
  else if 2 ≤ s then 255
  else 128

theorem fractional_scroll_counterexample :
    ∀ k : Int, edgeSampleHalfPx 1 0 ≠ edgeSampleHalfPx 0 (0 + k) := by
  intro k
  simp only [edgeSampleHalfPx, Int.zero_add, Int.add_zero]
  by_cases h1 : 2 * k + 2 ≤ 2
  · simp [h1]
  · by_cases h2 : 2 ≤ 2 * k
    · simp [h1, h2]
    · omega

/-- 6. Counterexample: Changed backdrop.
    A frosted-glass backdrop blur over `[0, 10) × [0, 10)` reads the background beneath it.
    Changing the background at `(5, 5)` without marking the backdrop overlay pixel `(6, 5)`
    as damaged fails `SoundDamage`. -/
def backdropBoxBlur1 : LocalFilter Nat 1 where
  eval := boxBlur1
  local_dep := fun img1 img2 p h => by
    unfold boxBlur1
    have hL := h (p.1 - 1, p.2) (by unfold inNeighborhood; show p.1 - 1 ≤ p.1 - 1 ∧ p.1 - 1 ≤ p.1 + 1 ∧ p.2 - 1 ≤ p.2 ∧ p.2 ≤ p.2 + 1; omega)
    have hC := h p (by unfold inNeighborhood; show p.1 - 1 ≤ p.1 ∧ p.1 ≤ p.1 + 1 ∧ p.2 - 1 ≤ p.2 ∧ p.2 ≤ p.2 + 1; omega)
    have hR := h (p.1 + 1, p.2) (by unfold inNeighborhood; show p.1 - 1 ≤ p.1 + 1 ∧ p.1 + 1 ≤ p.1 + 1 ∧ p.2 - 1 ≤ p.2 ∧ p.2 ≤ p.2 + 1; omega)
    rw [hL, hC, hR]

theorem changed_backdrop_counterexample :
    let bounds : IRect := ⟨0, 0, 10, 10⟩
    let bg1 : Pixel → Nat := fun _ => 0
    let bg2 : Pixel → Nat := fun p => if p = (5, 5) then 255 else 0
    let D_no_backdrop_prop : Pixel → Prop := fun p => p = (5, 5)
    ¬ SoundDamage (fun bg p => applyBackdropFilter bounds backdropBoxBlur1 bg p)
        bg1 bg2 D_no_backdrop_prop := by
  intro bounds bg1 bg2 D_no_backdrop_prop hsound
  have hdiff : ActualDamage (fun bg p => applyBackdropFilter bounds backdropBoxBlur1 bg p)
      bg1 bg2 (6, 5) := by
    simp only [ActualDamage, applyBackdropFilter, backdropBoxBlur1, boxBlur1, inRect,
               bounds, bg1, bg2]
    decide
  have hin : D_no_backdrop_prop (6, 5) := hsound (6, 5) hdiff
  cases hin

/-- 7. Counterexample: Stale cached resource.
    Reusing a cached image pixel rendered at resource generation `gen = 1`
    after the image slot was replaced at `gen = 2` (same `img_id = 1`, same rect)
    produces the wrong pixel value. -/
theorem stale_cached_resource_counterexample :
    let evalImg := fun (gen : Nat) (_ : Pixel) => if gen = 1 then red8 else green8
    let cachedVal := evalImg 1 (0, 0)
    cachedVal ≠ evalImg 2 (0, 0) := by
  decide

/-- 8. Counterexample: Invalid or undefined swapchain contents.
    Even when `S = S'` and `D_hat = False` is trivially sound (`ActualDamage = ∅`),
    incremental evaluation into an uninitialized/stale swapchain buffer `B`
    (`B (0,0) = clearRGBA8 ≠ whiteRGBA8 = R S (0,0)`) produces wrong output. -/
theorem invalid_swapchain_counterexample :
    let S : List (SupportedOp RGBA8) := []
    let R := fun (ops : List (SupportedOp RGBA8)) => evalOps bgWhite ops
    let B_stale : Pixel → RGBA8 := fun _ => clearRGBA8
    let Dhat : Pixel → Prop := fun _ => False
    SoundDamage R S S Dhat ∧
      evalIncremental B_stale R S Dhat (0, 0) ≠ R S (0, 0) := by
  refine ⟨?_, ?_⟩
  · intro p hdiff
    exact hdiff rfl
  · simp only [evalIncremental, evalOps, bgWhite, clearRGBA8, whiteRGBA8]
    decide

end HokkaDamage
