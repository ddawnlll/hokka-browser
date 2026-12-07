import ARSC.Core

/-! Reference expression IR and a small verified-by-construction target
for algebraic rewriting. Environments abstract geometry/material sampling;
spatial pruning needs a separate support-analysis soundness proof. -/
namespace ARSC
noncomputable section

inductive Expr where
  | lit : Transfer → Expr
  | sample : Nat → Expr
  | over : Expr → Expr → Expr
  | group : ℝ → Expr → Expr
  | groupParam : Nat → Expr → Expr

def eval (samples : Nat → Transfer) (params : Nat → ℝ) : Expr → Transfer
  | .lit x => x
  | .sample i => samples i
  | .over f b => compose (eval samples params f) (eval samples params b)
  | .group a e => opacity a (eval samples params e)
  | .groupParam i e => opacity (params i) (eval samples params e)

-- Constant folding; dynamic operands keep their original paint order.
def foldOver : Expr → Expr → Expr
  | .lit f, .lit b => .lit (compose f b)
  | f, b => .over f b

def foldGroup (a : ℝ) : Expr → Expr
  | .lit g => .lit (opacity a g)
  | e => .group a e

theorem foldOver_sound (s : Nat → Transfer) (p : Nat → ℝ) (a b : Expr) :
    eval s p (foldOver a b) = compose (eval s p a) (eval s p b) := by
  cases a <;> cases b <;> rfl

theorem foldGroup_sound (s : Nat → Transfer) (p : Nat → ℝ) (a : ℝ) (e : Expr) :
    eval s p (foldGroup a e) = opacity a (eval s p e) := by
  cases e <;> rfl

def reduce : Expr → Expr
  | .lit x => .lit x
  | .sample i => .sample i
  | .over a b => foldOver (reduce a) (reduce b)
  | .group a e => foldGroup a (reduce e)
  | .groupParam i e => .groupParam i (reduce e)

-- The central semantic preservation statement, over every input environment.
theorem reduce_sound (s : Nat → Transfer) (p : Nat → ℝ) (e : Expr) :
    eval s p (reduce e) = eval s p e := by
  induction e with
  | lit x => rfl
  | sample i => rfl
  | over a b ha hb => simp [reduce, eval, foldOver_sound, ha, hb]
  | group a e h => simp [reduce, eval, foldGroup_sound, h]
  | groupParam i e h => simp [reduce, eval, h]

-- Dependency equivalence can be supplied by a separately verified analysis.
theorem skip_equal_output (q : Transfer → Nat) (s₁ s₂ : Nat → Transfer)
    (p₁ p₂ : Nat → ℝ) (e : Expr)
    (h : eval s₁ p₁ e = eval s₂ p₂ e) :
    q (eval s₁ p₁ e) = q (eval s₂ p₂ e) := by
  rw [h]

-- Pruning a known empty sample is locally sound, without assuming how the
-- geometry analyzer established the premise.
theorem prune_empty_sample (s : Nat → Transfer) (p : Nat → ℝ) (i : Nat)
    (h : s i = identity) :
    eval s p (.sample i) = eval s p (.lit identity) := by
  simpa [eval] using h

end
end ARSC
