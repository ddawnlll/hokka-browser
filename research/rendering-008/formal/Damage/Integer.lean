/-!
# Damage.Integer — Concrete 2D Integer Lattice, Rectangles & Rounded RGBA8

Models exact integer pixel coordinates `Pixel := Int × Int`, half-open integer
rectangles `IRect = [x0, x1) × [y0, y1)`, Chebyshev L∞ dilation, and canonical
rounded premultiplied `RGBA8` compositing WITHOUT assuming associativity.

Explicitly proves `rgba8_over_not_associative` as a concrete witness showing
why canonical paint order and rounding boundaries must be preserved.
-/

namespace HokkaDamage

/-- 2D integer pixel coordinate. -/
abbrev Pixel := Int × Int

/-- Half-open integer rectangle `[x0, x1) × [y0, y1)`. Empty if `x0 ≥ x1 ∨ y0 ≥ y1`. -/
structure IRect where
  x0 : Int
  y0 : Int
  x1 : Int
  y1 : Int
  deriving DecidableEq, Repr

/-- Membership of pixel `p` in integer rectangle `r`. -/
def inRect (r : IRect) (p : Pixel) : Prop :=
  r.x0 ≤ p.1 ∧ p.1 < r.x1 ∧ r.y0 ≤ p.2 ∧ p.2 < r.y1

instance (r : IRect) : DecidablePred (inRect r) :=
  fun p => inferInstanceAs (Decidable (r.x0 ≤ p.1 ∧ p.1 < r.x1 ∧ r.y0 ≤ p.2 ∧ p.2 < r.y1))

/-- Conservative bounding-box union of two non-empty integer rectangles. -/
def rectUnion (a b : IRect) : IRect :=
  { x0 := min a.x0 b.x0
    y0 := min a.y0 b.y0
    x1 := max a.x1 b.x1
    y1 := max a.y1 b.y1 }

/-- Intersection of two integer rectangles. -/
def rectInter (a b : IRect) : IRect :=
  { x0 := max a.x0 b.x0
    y0 := max a.y0 b.y0
    x1 := min a.x1 b.x1
    y1 := min a.y1 b.y1 }

/-- Translate an integer rectangle by `(dx, dy)`. -/
def rectShift (r : IRect) (dx dy : Int) : IRect :=
  { x0 := r.x0 + dx
    y0 := r.y0 + dy
    x1 := r.x1 + dx
    y1 := r.y1 + dy }

/-- Dilate an integer rectangle by radius `k : Nat` in L∞ (Chebyshev) norm. -/
def rectDilate (r : IRect) (k : Nat) : IRect :=
  { x0 := r.x0 - Int.ofNat k
    y0 := r.y0 - Int.ofNat k
    x1 := r.x1 + Int.ofNat k
    y1 := r.y1 + Int.ofNat k }

/-- Chebyshev L∞ neighborhood predicate: `|p.1 - q.1| ≤ k ∧ |p.2 - q.2| ≤ k`. -/
def inNeighborhood (k : Nat) (p q : Pixel) : Prop :=
  p.1 - Int.ofNat k ≤ q.1 ∧ q.1 ≤ p.1 + Int.ofNat k ∧
  p.2 - Int.ofNat k ≤ q.2 ∧ q.2 ≤ p.2 + Int.ofNat k

/-- Dilate any pixel predicate `D` by L∞ radius `k : Nat`. -/
def dilatePred (D : Pixel → Prop) (k : Nat) : Pixel → Prop :=
  fun p => ∃ q, inNeighborhood k p q ∧ D q

/-- Soundness of bounding-box union: `inRect a p ∨ inRect b p → inRect (rectUnion a b) p`. -/
theorem rect_union_contains (a b : IRect) (p : Pixel) :
    (inRect a p ∨ inRect b p) → inRect (rectUnion a b) p := by
  intro h
  simp only [inRect, rectUnion] at *
  rcases h with ⟨h1, h2, h3, h4⟩ | ⟨h1, h2, h3, h4⟩ <;> omega

/-- Exactness of rectangle intersection. -/
theorem rect_inter_iff (a b : IRect) (p : Pixel) :
    inRect (rectInter a b) p ↔ inRect a p ∧ inRect b p := by
  simp only [inRect, rectInter]
  omega

/-- Soundness of integer rectangle dilation for Chebyshev neighborhood. -/
theorem rect_dilate_contains (r : IRect) (k : Nat) (p : Pixel) :
    dilatePred (inRect r) k p → inRect (rectDilate r k) p := by
  intro ⟨q, hnb, hq⟩
  simp only [inNeighborhood, inRect, rectDilate] at *
  omega

/-- Premultiplied 8-bit integer RGBA pixel (channels in 0..255). -/
structure RGBA8 where
  r : Nat
  g : Nat
  b : Nat
  a : Nat
  deriving DecidableEq, Repr

/-- Canonical rounded integer Porter-Duff source-over on one premultiplied channel:
    `out = min(255, src + round(dst * (255 - src_a) / 255))`. -/
def overChan8 (src dst srcA : Nat) : Nat :=
  let invA := 255 - min 255 srcA
  min 255 (src + (dst * invA + 127) / 255)

/-- Canonical rounded integer Porter-Duff source-over for `RGBA8` (`front` over `back`). -/
def overRGBA8 (front back : RGBA8) : RGBA8 :=
  { r := overChan8 front.r back.r front.a
    g := overChan8 front.g back.g front.a
    b := overChan8 front.b back.b front.a
    a := overChan8 front.a back.a front.a }

/-- Transparent identity pixel `(0, 0, 0, 0)`. -/
def clearRGBA8 : RGBA8 := ⟨0, 0, 0, 0⟩

/-- Opaque white pixel `(255, 255, 255, 255)`. -/
def whiteRGBA8 : RGBA8 := ⟨255, 255, 255, 255⟩

/-- Concrete witness proving that rounded `RGBA8` Porter-Duff `over` is NOT associative.
    Therefore canonical paint order and rounding boundaries MUST be preserved by any
    incremental evaluator. -/
theorem rgba8_over_not_associative :
    ∃ a b c : RGBA8, overRGBA8 (overRGBA8 a b) c ≠ overRGBA8 a (overRGBA8 b c) := by
  refine ⟨⟨1, 0, 0, 128⟩, ⟨1, 0, 0, 128⟩, ⟨255, 0, 0, 255⟩, ?_⟩
  decide

/-- Canonical left-to-right (back-to-front) paint-order fold over a list of pixel layers. -/
def evalPaintOrder {Color : Type} (blend : Color → Color → Color)
    (bg : Color) : List Color → Color
  | [] => bg
  | layer :: rest => evalPaintOrder blend (blend layer bg) rest

/-- Paint-order congruence: if two layer lists evaluate identically at pixel `p`
    and start from the same background, they produce the exact same final color
    regardless of whether `blend` is associative. -/
theorem evalPaintOrder_congr {Color : Type} (blend : Color → Color → Color)
    (bg1 bg2 : Color) (xs ys : List Color)
    (hbg : bg1 = bg2) (hl : xs = ys) :
    evalPaintOrder blend bg1 xs = evalPaintOrder blend bg2 ys := by
  subst hbg
  subst hl
  rfl

end HokkaDamage
