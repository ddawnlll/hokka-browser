/-!
# Damage.Core — Abstract Pixel & Incremental Evaluation Semantics

Defines actual damage `ActualDamage R S S'`, conservative computed damage
`SoundDamage R S S' Dhat`, incremental evaluation `evalIncremental`, union
closure, pointwise propagation, and generation-gated cache reuse.

No associativity of pixel compositing is assumed anywhere.
-/

namespace HokkaDamage

/-- Actual damage between scenes `S` and `S'` under canonical evaluator `R`:
    the set of pixels whose rendered value differs. -/
def ActualDamage {Scene P Color : Type} (R : Scene → P → Color)
    (S S' : Scene) : P → Prop :=
  fun p => R S p ≠ R S' p

/-- A computed damage predicate `Dhat` is sound if it conservatively contains
    every pixel in `ActualDamage R S S'`. -/
def SoundDamage {Scene P Color : Type} (R : Scene → P → Color)
    (S S' : Scene) (Dhat : P → Prop) : Prop :=
  ∀ p, ActualDamage R S S' p → Dhat p

/-- Set union of two pixel predicates. -/
def PredUnion {P : Type} (A B : P → Prop) : P → Prop :=
  fun p => A p ∨ B p

instance {P : Type} (A B : P → Prop) [DecidablePred A] [DecidablePred B] :
    DecidablePred (PredUnion A B) :=
  fun p => inferInstanceAs (Decidable (A p ∨ B p))

/-- Set intersection of two pixel predicates. -/
def PredInter {P : Type} (A B : P → Prop) : P → Prop :=
  fun p => A p ∧ B p

/-- Set complement of a pixel predicate. -/
def PredCompl {P : Type} (A : P → Prop) : P → Prop :=
  fun p => ¬ A p

/-- Pointwise incremental evaluation: recompute `R S' p` when `Dhat p` holds,
    otherwise preserve the retained buffer pixel `B p`. -/
def evalIncremental {Scene P Color : Type}
    (B : P → Color) (R : Scene → P → Color) (S' : Scene)
    (Dhat : P → Prop) [DecidablePred Dhat] (p : P) : Color :=
  if Dhat p then R S' p else B p

/-- Core soundness characterization: if `R S p = R S' p` whenever `¬ Dhat p`,
    then `Dhat` is a sound conservative damage bound (`ActualDamage ⊆ Dhat`). -/
theorem damage_sound {Scene P Color : Type}
    (R : Scene → P → Color) (S S' : Scene) (Dhat : P → Prop)
    (h_unchanged : ∀ p, ¬ Dhat p → R S p = R S' p) :
    SoundDamage R S S' Dhat := by
  intro p hdiff
  exact Classical.byContradiction fun hnd => hdiff (h_unchanged p hnd)

/-- Exactness of incremental evaluation: given a valid retained buffer
    (`∀ p, B p = R S p`) and a sound damage set `Dhat`, incremental evaluation
    produces the exact same pixel value as full evaluation for every `p`. -/
theorem incremental_exact {Scene P Color : Type}
    (B : P → Color) (R : Scene → P → Color) (S S' : Scene)
    (Dhat : P → Prop) [DecidablePred Dhat]
    (h_valid : ∀ p, B p = R S p)
    (h_sound : SoundDamage R S S' Dhat) :
    ∀ p, evalIncremental B R S' Dhat p = R S' p := by
  intro p
  unfold evalIncremental
  by_cases hp : Dhat p
  · simp [hp]
  · simp only [hp, ↓reduceIte]
    rw [h_valid p]
    exact Classical.byContradiction fun hneq => hp (h_sound p hneq)

/-- Monotonicity: enlarging a sound damage set preserves soundness. -/
theorem damage_monotone {Scene P Color : Type}
    (R : Scene → P → Color) (S S' : Scene) (D1 D2 : P → Prop)
    (h_sound : SoundDamage R S S' D1)
    (h_sub : ∀ p, D1 p → D2 p) :
    SoundDamage R S S' D2 := by
  intro p hdiff
  exact h_sub p (h_sound p hdiff)

/-- Full viewport (`fun _ => True`) is always a sound fallback damage set. -/
theorem full_repaint_sound {Scene P Color : Type}
    (R : Scene → P → Color) (S S' : Scene) :
    SoundDamage R S S' (fun _ => True) := by
  intro _ _
  trivial

/-- Sequential composition / union soundness: if `D1` soundly bounds `S → S1`
    and `D2` soundly bounds `S1 → S2`, then `D1 ∪ D2` soundly bounds `S → S2`. -/
theorem damage_union_sound {Scene P Color : Type}
    (R : Scene → P → Color) (S S1 S2 : Scene) (D1 D2 : P → Prop)
    (h1 : SoundDamage R S S1 D1)
    (h2 : SoundDamage R S1 S2 D2) :
    SoundDamage R S S2 (PredUnion D1 D2) := by
  intro p hdiff
  by_cases h01 : R S p = R S1 p
  · right
    apply h2 p
    intro h12
    exact hdiff (h01.trans h12)
  · left
    exact h1 p h01

/-- Pointwise propagation: if a pointwise operator changes only inside `D_op`
    and its input image changes only inside `D_in`, then the output image
    changes only inside `D_in ∪ D_op`. Works for arbitrary non-associative
    compositing operators and color spaces. -/
theorem pointwise_propagation {P Color : Type}
    (f g : P → Color → Color) (img1 img2 : P → Color)
    (D_in D_op : P → Prop)
    (h_in : ∀ p, ¬ D_in p → img1 p = img2 p)
    (h_op : ∀ p c, ¬ D_op p → f p c = g p c) :
    ∀ p, (f p (img1 p) ≠ g p (img2 p)) → PredUnion D_in D_op p := by
  intro p hneq
  exact Classical.byContradiction fun hnot => by
    have hn_in : ¬ D_in p := fun h => hnot (Or.inl h)
    have hn_op : ¬ D_op p := fun h => hnot (Or.inr h)
    have himg : img1 p = img2 p := h_in p hn_in
    have hop : f p (img2 p) = g p (img2 p) := h_op p (img2 p) hn_op
    rw [himg, hop] at hneq
    exact hneq rfl

/-- Resource generation and dependency-key cache soundness:
    if an evaluator `eval` on a region depends only on its declared dependency
    signature `(dep, gen)` (e.g. geometry/style hash + image/glyph generations),
    then reusing a cached value produced under `(dep, gen)` is exact whenever
    `dep' = dep ∧ gen' = gen`. -/
structure CacheEntry (Dep Gen Val : Type) where
  dep : Dep
  gen : Gen
  val : Val

theorem cache_generation_sound {State Dep Gen Val : Type}
    (extractDep : State → Dep)
    (extractGen : State → Gen)
    (eval : State → Val)
    (h_depends_only : ∀ s1 s2,
      extractDep s1 = extractDep s2 →
      extractGen s1 = extractGen s2 →
      eval s1 = eval s2)
    (s_cached s_cur : State)
    (entry : CacheEntry Dep Gen Val)
    (h_entry_valid : entry = ⟨extractDep s_cached, extractGen s_cached, eval s_cached⟩)
    (h_dep_match : extractDep s_cur = entry.dep)
    (h_gen_match : extractGen s_cur = entry.gen) :
    entry.val = eval s_cur := by
  subst h_entry_valid
  exact h_depends_only s_cached s_cur h_dep_match.symm h_gen_match.symm

end HokkaDamage
