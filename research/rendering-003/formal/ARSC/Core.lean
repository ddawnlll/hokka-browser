import Mathlib.Data.Real.Basic
import Mathlib.Tactic.Ring
import Mathlib.Tactic.Linarith
import Mathlib.Tactic.NormNum

/-! Exact-real, single-channel reference semantics. Apply pointwise to
RGB channels with a shared transmittance. No floating-point claims. -/
namespace ARSC
noncomputable section

@[ext] structure Transfer where
  c : ℝ
  tau : ℝ

def identity : Transfer := ⟨0, 1⟩
def compose (front back : Transfer) : Transfer :=
  ⟨front.c + front.tau * back.c, front.tau * back.tau⟩
def applyTransfer (a : Transfer) (bg : ℝ) : ℝ := a.c + a.tau * bg
def opacity (a : ℝ) (g : Transfer) : Transfer :=
  ⟨a * g.c, 1 - a * (1 - g.tau)⟩
def primitive (rgb alpha coverage : ℝ) : Transfer :=
  ⟨rgb * (alpha * coverage), 1 - alpha * coverage⟩

-- Physical SDR domain for one premultiplied color channel.
def Valid (x : Transfer) : Prop :=
  0 ≤ x.tau ∧ x.tau ≤ 1 ∧ 0 ≤ x.c ∧ x.c ≤ 1 - x.tau

theorem compose_assoc (a b c : Transfer) :
    compose (compose a b) c = compose a (compose b c) := by
  ext <;> simp [compose] <;> ring

@[simp] theorem identity_left (a : Transfer) : compose identity a = a := by
  ext <;> simp [compose, identity]

@[simp] theorem identity_right (a : Transfer) : compose a identity = a := by
  ext <;> simp [compose, identity]

theorem apply_compose (a b : Transfer) (x : ℝ) :
    applyTransfer (compose a b) x = applyTransfer a (applyTransfer b x) := by
  simp [applyTransfer, compose] <;> ring

theorem opaque_absorbs (a b : Transfer) (h : a.tau = 0) :
    compose a b = a := by
  ext <;> simp [compose, h]

@[simp] theorem opacity_zero (g : Transfer) : opacity 0 g = identity := by
  ext <;> simp [opacity, identity]

@[simp] theorem opacity_one (g : Transfer) : opacity 1 g = g := by
  ext <;> simp [opacity] <;> ring

@[simp] theorem opacity_identity (a : ℝ) : opacity a identity = identity := by
  ext <;> simp [opacity, identity]

theorem opacity_nested (a b : ℝ) (g : Transfer) :
    opacity a (opacity b g) = opacity (a * b) g := by
  ext <;> simp [opacity] <;> ring

-- Valid under disjoint support at the sample: one child is identity.
theorem flatten_disjoint (a : ℝ) (f b : Transfer)
    (h : f = identity ∨ b = identity) :
    opacity a (compose f b) = compose (opacity a f) (opacity a b) := by
  rcases h with h | h <;> simp [h]

-- Do not distribute group opacity over overlapping children.
theorem flatten_overlap_counterexample :
    opacity (1/2) (compose ⟨1, 0⟩ ⟨1, 0⟩) ≠
      compose (opacity (1/2) ⟨1, 0⟩) (opacity (1/2) ⟨1, 0⟩) := by
  intro h
  have hc := congrArg Transfer.c h
  norm_num [opacity, compose] at hc

-- A single varying isolated-group opacity, fixed contents and backdrop.
def coefficientK (above below : Transfer) (bg : ℝ) : ℝ :=
  applyTransfer above (applyTransfer below bg)
def coefficientV (above group below : Transfer) (bg : ℝ) : ℝ :=
  above.tau * (group.c - (1 - group.tau) * applyTransfer below bg)

theorem parametric_exact (above group below : Transfer) (bg a : ℝ) :
    applyTransfer (compose above (compose (opacity a group) below)) bg =
      coefficientK above below bg + a * coefficientV above group below bg := by
  simp [applyTransfer, compose, opacity, coefficientK, coefficientV] <;> ring

-- Ordered stack, front first. No commutativity assumption.
def evalStack : List Transfer → Transfer
  | [] => identity
  | x :: xs => compose x (evalStack xs)

theorem stack_append (xs ys : List Transfer) :
    evalStack (xs ++ ys) = compose (evalStack xs) (evalStack ys) := by
  induction xs with
  | nil => simp [evalStack]
  | cons x xs ih =>
    simp only [List.cons_append, evalStack, ih, compose_assoc]

-- A valid premultiplied channel remains bounded when placed over an SDR backdrop.
theorem apply_bounds (a : Transfer) (x : ℝ) (ha : Valid a)
    (hx0 : 0 ≤ x) (hx1 : x ≤ 1) :
    0 ≤ applyTransfer a x ∧ applyTransfer a x ≤ 1 := by
  rcases ha with ⟨ht0, ht1, hc0, hc1⟩
  unfold applyTransfer
  constructor
  · exact add_nonneg hc0 (mul_nonneg ht0 hx0)
  · have h := mul_le_mul_of_nonneg_left hx1 ht0
    linarith

-- Region-wise exact occlusion: the premise must hold at every sample.
theorem region_occlusion {P : Type} (R : Set P)
    (front back : P → Transfer)
    (h : ∀ x ∈ R, (front x).tau = 0) :
    ∀ x ∈ R, compose (front x) (back x) = front x := by
  intro x hx
  exact opaque_absorbs (front x) (back x) (h x hx)

-- Region-wise group flattening requires sample-level disjointness.
theorem region_flatten {P : Type} (R : Set P) (a : ℝ)
    (front back : P → Transfer)
    (h : ∀ x ∈ R, front x = identity ∨ back x = identity) :
    ∀ x ∈ R, opacity a (compose (front x) (back x)) =
      compose (opacity a (front x)) (opacity a (back x)) := by
  intro x hx
  exact flatten_disjoint a (front x) (back x) (h x hx)

end
end ARSC
