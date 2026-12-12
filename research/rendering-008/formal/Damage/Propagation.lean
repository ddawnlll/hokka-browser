import Damage.Core
import Damage.Integer

/-!
# Damage.Propagation — Move, Order, Clip, Filter, Backdrop, and Scroll Theorems

Proves conservative damage propagation for the supported semantic fragment:
- `move_damage_sound`: old ∪ new support conservatively covers movement/mutation.
- `insert_damage_sound` and `delete_damage_sound`.
- `zorder_swap_damage_sound`: swapping two adjacent layers damages at most their intersection.
- `clip_change_damage_sound`: changing a primitive clip damages at most old ∪ new clipped support.
- `local_filter_propagation`: bounded-support radius-k filter dilates damage by k.
- `backdrop_propagation_sound`: backdrop effect reading radius k propagates damage to its bounds.
- `scroll_reuse_sound`: valid integer-translated content is exact on the overlap region.
- `fixed_overlay_scroll_sound`: fixed overlays require damaging both old-translated and new bounds.
-/

namespace HokkaDamage

/-- An abstract layer operator `op : Pixel → Color → Color` with declared conservative
    support `supp : Pixel → Prop`: outside `supp`, `op` is the exact identity function. -/
structure SupportedOp (Color : Type) where
  supp : Pixel → Prop
  apply : Pixel → Color → Color
  id_outside : ∀ p c, ¬ supp p → apply p c = c

/-- Canonical back-to-front evaluation of a list of supported operators over a background. -/
def evalOps {Color : Type} (bg : Pixel → Color) : List (SupportedOp Color) → Pixel → Color
  | [], p => bg p
  | op :: rest, p => evalOps (fun q => op.apply q (bg q)) rest p

/-- Helper: if two background images agree at `p`, running identical ops yields the same pixel at `p`. -/
theorem evalOps_bg_congr_at {Color : Type} (ops : List (SupportedOp Color))
    (bg1 bg2 : Pixel → Color) (p : Pixel) (h : bg1 p = bg2 p) :
    evalOps bg1 ops p = evalOps bg2 ops p := by
  induction ops generalizing bg1 bg2 with
  | nil => exact h
  | cons op rest ih =>
    apply ih
    simp [h]

/-- Movement / replacement damage soundness: replacing a single primitive `oldOp` at any
    position inside a paint-ordered list `prefix ++ [oldOp] ++ suffix` with `newOp`
    damages at most `oldOp.supp ∪ newOp.supp` (covers movement, geometry change,
    color/opacity change, and clip change). -/
theorem move_damage_sound {Color : Type}
    (bg : Pixel → Color)
    (pre suf : List (SupportedOp Color))
    (oldOp newOp : SupportedOp Color) :
    SoundDamage (fun ops => evalOps bg ops)
      (pre ++ oldOp :: suf) (pre ++ newOp :: suf)
      (PredUnion oldOp.supp newOp.supp) := by
  apply damage_sound
  intro p hnot
  have hno : ¬ oldOp.supp p := fun h => hnot (Or.inl h)
  have hnn : ¬ newOp.supp p := fun h => hnot (Or.inr h)
  induction pre generalizing bg with
  | nil =>
    simp only [List.nil_append, evalOps]
    apply evalOps_bg_congr_at
    rw [oldOp.id_outside p (bg p) hno, newOp.id_outside p (bg p) hnn]
  | cons hd tl ih =>
    simp only [List.cons_append, evalOps]
    exact ih (fun q => hd.apply q (bg q))

/-- Primitive insertion damage soundness: inserting `op` at any position in paint order
    damages at most `op.supp`. -/
theorem insert_damage_sound {Color : Type}
    (bg : Pixel → Color)
    (pre suf : List (SupportedOp Color))
    (op : SupportedOp Color) :
    SoundDamage (fun ops => evalOps bg ops)
      (pre ++ suf) (pre ++ op :: suf) op.supp := by
  apply damage_sound
  intro p hno
  induction pre generalizing bg with
  | nil =>
    simp only [List.nil_append, evalOps]
    apply evalOps_bg_congr_at
    exact (op.id_outside p (bg p) hno).symm
  | cons hd tl ih =>
    simp only [List.cons_append, evalOps]
    exact ih (fun q => hd.apply q (bg q))

/-- Primitive deletion damage soundness: deleting `op` from any position in paint order
    damages at most `op.supp`. -/
theorem delete_damage_sound {Color : Type}
    (bg : Pixel → Color)
    (pre suf : List (SupportedOp Color))
    (op : SupportedOp Color) :
    SoundDamage (fun ops => evalOps bg ops)
      (pre ++ op :: suf) (pre ++ suf) op.supp := by
  apply damage_sound
  intro p hno
  induction pre generalizing bg with
  | nil =>
    simp only [List.nil_append, evalOps]
    apply evalOps_bg_congr_at
    exact op.id_outside p (bg p) hno
  | cons hd tl ih =>
    simp only [List.cons_append, evalOps]
    exact ih (fun q => hd.apply q (bg q))

/-- Adjacent z-order swap damage soundness: swapping two adjacent operators `a` and `b`
    in canonical paint order damages at most their support intersection `a.supp ∩ b.supp`. -/
theorem zorder_swap_damage_sound {Color : Type}
    (bg : Pixel → Color)
    (pre suf : List (SupportedOp Color))
    (a b : SupportedOp Color) :
    SoundDamage (fun ops => evalOps bg ops)
      (pre ++ a :: b :: suf) (pre ++ b :: a :: suf)
      (PredInter a.supp b.supp) := by
  apply damage_sound
  intro p hnot
  induction pre generalizing bg with
  | nil =>
    simp only [List.nil_append, evalOps]
    apply evalOps_bg_congr_at
    by_cases ha : a.supp p
    · have hb : ¬ b.supp p := fun hb => hnot ⟨ha, hb⟩
      rw [b.id_outside p _ hb, b.id_outside p _ hb]
    · rw [a.id_outside p _ ha, a.id_outside p _ ha]
  | cons hd tl ih =>
    simp only [List.cons_append, evalOps]
    exact ih (fun q => hd.apply q (bg q))

/-- Clip a supported operator to an integer clip rectangle `clip`. -/
def clipOp {Color : Type} (clip : IRect) (op : SupportedOp Color) : SupportedOp Color where
  supp := PredInter op.supp (inRect clip)
  apply := fun p c => if inRect clip p then op.apply p c else c
  id_outside := fun p c hnot => by
    by_cases hc : inRect clip p
    · have ho : ¬ op.supp p := fun ho => hnot ⟨ho, hc⟩
      simp [hc, op.id_outside p c ho]
    · simp [hc]

/-- Clip change damage soundness: changing a primitive's clip from `c1` to `c2`
    damages at most `(op.supp ∩ c1) ∪ (op.supp ∩ c2)`. -/
theorem clip_change_damage_sound {Color : Type}
    (bg : Pixel → Color)
    (pre suf : List (SupportedOp Color))
    (op : SupportedOp Color) (c1 c2 : IRect) :
    SoundDamage (fun ops => evalOps bg ops)
      (pre ++ clipOp c1 op :: suf) (pre ++ clipOp c2 op :: suf)
      (PredUnion (PredInter op.supp (inRect c1)) (PredInter op.supp (inRect c2))) :=
  move_damage_sound bg pre suf (clipOp c1 op) (clipOp c2 op)

/-- A local (bounded-support) filter of Chebyshev radius `k : Nat`:
    its output at pixel `p` depends only on input pixels `q` in `inNeighborhood k p`. -/
structure LocalFilter (Color : Type) (k : Nat) where
  eval : (Pixel → Color) → Pixel → Color
  local_dep : ∀ (img1 img2 : Pixel → Color) (p : Pixel),
    (∀ q, inNeighborhood k p q → img1 q = img2 q) →
    eval img1 p = eval img2 p

/-- Local filter damage propagation: if input images `img1` and `img2` agree outside `D_in`,
    then a radius-`k` local filter produces identical output outside `dilatePred D_in k`. -/
theorem local_filter_propagation {Color : Type} {k : Nat}
    (flt : LocalFilter Color k)
    (img1 img2 : Pixel → Color)
    (D_in : Pixel → Prop)
    (h_in : ∀ q, ¬ D_in q → img1 q = img2 q) :
    ∀ p, flt.eval img1 p ≠ flt.eval img2 p → dilatePred D_in k p := by
  intro p hneq
  exact Classical.byContradiction fun hnd => by
    apply hneq
    apply flt.local_dep img1 img2 p
    intro q hnb
    apply h_in q
    intro hdin
    exact hnd ⟨q, hnb, hdin⟩

/-- Backdrop-filter propagation: a backdrop filter `flt` of radius `k` active only inside
    `bounds` (and passing through `img p` outside `bounds`) propagates input damage `D_below`
    to `D_below ∪ (dilatePred D_below k ∩ bounds)`. -/
def applyBackdropFilter {Color : Type} {k : Nat}
    (bounds : IRect) (flt : LocalFilter Color k)
    (img : Pixel → Color) (p : Pixel) : Color :=
  if inRect bounds p then flt.eval img p else img p

theorem backdrop_propagation_sound {Color : Type} {k : Nat}
    (bounds : IRect) (flt : LocalFilter Color k)
    (img1 img2 : Pixel → Color)
    (D_below : Pixel → Prop)
    (h_below : ∀ q, ¬ D_below q → img1 q = img2 q) :
    ∀ p, applyBackdropFilter bounds flt img1 p ≠ applyBackdropFilter bounds flt img2 p →
      PredUnion D_below (PredInter (dilatePred D_below k) (inRect bounds)) p := by
  intro p hneq
  unfold applyBackdropFilter at hneq
  by_cases hb : inRect bounds p
  · simp only [hb, ↓reduceIte] at hneq
    right
    exact ⟨local_filter_propagation flt img1 img2 D_below h_below p hneq, hb⟩
  · simp only [hb, ↓reduceIte] at hneq
    left
    exact Classical.byContradiction fun hnd => hneq (h_below p hnd)

/-- Exact integer scroll translation helper on pixels: `shiftPixel p (dx, dy) = (p.1 + dx, p.2 + dy)`. -/
def shiftPixel (p : Pixel) (delta : Int × Int) : Pixel :=
  (p.1 + delta.1, p.2 + delta.2)

/-- Overlap region of viewport `V` under integer scroll delta `δ`:
    pixels `p ∈ V` whose source pixel `p + δ` also lies inside `V`. -/
def scrollOverlap (V : IRect) (delta : Int × Int) : Pixel → Prop :=
  fun p => inRect V p ∧ inRect V (shiftPixel p delta)

instance (V : IRect) (delta : Int × Int) : DecidablePred (scrollOverlap V delta) :=
  fun p => inferInstanceAs (Decidable (inRect V p ∧ inRect V (shiftPixel p delta)))

/-- Incremental scroll evaluator: on pixels in `scrollOverlap V delta \ D_local`,
    reuse `B (p + delta)`; on the newly exposed strip and `D_local`, evaluate `R S' p`. -/
def evalScrollIncremental {Scene Color : Type}
    (V : IRect) (delta : Int × Int)
    (B : Pixel → Color) (R : Scene → Pixel → Color) (S' : Scene)
    (D_local : Pixel → Prop) [DecidablePred D_local] (p : Pixel) : Color :=
  if scrollOverlap V delta p ∧ ¬ D_local p then
    B (shiftPixel p delta)
  else
    R S' p

/-- Scroll reuse soundness: if retained buffer `B` equals `R S` on viewport `V`,
    and `S'` is translation-equivariant with `S` on `scrollOverlap V delta \ D_local`
    (i.e. `R S' p = R S (p + delta)`), then `evalScrollIncremental` is exact at every `p ∈ V`. -/
theorem scroll_reuse_sound {Scene Color : Type}
    (V : IRect) (delta : Int × Int)
    (B : Pixel → Color) (R : Scene → Pixel → Color) (S S' : Scene)
    (D_local : Pixel → Prop) [DecidablePred D_local]
    (h_valid : ∀ q, inRect V q → B q = R S q)
    (h_equiv : ∀ p, scrollOverlap V delta p → ¬ D_local p → R S' p = R S (shiftPixel p delta)) :
    ∀ p, inRect V p → evalScrollIncremental V delta B R S' D_local p = R S' p := by
  intro p hp
  unfold evalScrollIncremental
  by_cases hcond : scrollOverlap V delta p ∧ ¬ D_local p
  · simp only [hcond, ↓reduceIte]
    rcases hcond with ⟨hov, hnd⟩
    rw [h_valid (shiftPixel p delta) hov.2]
    exact (h_equiv p hov hnd).symm
  · simp only [hcond, ↓reduceIte]

/-- Fixed/sticky overlay scroll soundness: when a scene paints a translation-equivariant
    scrolling body followed by a fixed overlay at screen rect `F`, choosing
    `D_local = inRect (rectShift F (-dx) (-dy)) ∪ inRect F` guarantees exact scroll reuse. -/
theorem fixed_overlay_scroll_sound {Color : Type}
    (V F : IRect) (delta : Int × Int)
    (body body' : Pixel → Color)
    (overlay : SupportedOp Color)
    (h_overlay_supp : ∀ p, overlay.supp p → inRect F p)
    (h_body_equiv : ∀ p, scrollOverlap V delta p → body' p = body (shiftPixel p delta))
    (B : Pixel → Color)
    (h_valid : ∀ q, inRect V q → B q = overlay.apply q (body q)) :
    let R := fun (pair : (Pixel → Color) × SupportedOp Color) p => pair.2.apply p (pair.1 p)
    let D_local := PredUnion (inRect (rectShift F (-delta.1) (-delta.2))) (inRect F)
    ∀ p, inRect V p →
      evalScrollIncremental V delta B R (body', overlay) D_local p = R (body', overlay) p := by
  intro R D_local
  apply scroll_reuse_sound V delta B R (body, overlay) (body', overlay) D_local h_valid
  intro p hov hnd
  have hn_old : ¬ inRect (rectShift F (-delta.1) (-delta.2)) p := fun h => hnd (Or.inl h)
  have hn_new : ¬ inRect F p := fun h => hnd (Or.inr h)
  have hn_supp_p : ¬ overlay.supp p := fun hs => hn_new (h_overlay_supp p hs)
  have hn_F_shifted : ¬ inRect F (shiftPixel p delta) := by
    intro hfs
    apply hn_old
    simp only [inRect, rectShift, shiftPixel] at *
    omega
  have hn_supp_shifted : ¬ overlay.supp (shiftPixel p delta) :=
    fun hs => hn_F_shifted (h_overlay_supp (shiftPixel p delta) hs)
  change overlay.apply p (body' p) = overlay.apply (shiftPixel p delta) (body (shiftPixel p delta))
  rw [overlay.id_outside p _ hn_supp_p]
  rw [overlay.id_outside (shiftPixel p delta) _ hn_supp_shifted]
  exact h_body_equiv p hov

end HokkaDamage
