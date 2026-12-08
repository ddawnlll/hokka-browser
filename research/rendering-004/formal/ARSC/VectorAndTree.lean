import ARSC.Core
import ARSC.Compiler

/-! Vector RGBA transfer with shared transmittance, flat stack-machine bytecode
equivalence, and balanced monoid reduction tree soundness. -/
namespace ARSC
noncomputable section

-- 1. Vector RGBA transfer (3 RGB channels + shared transmittance tau)
@[ext] structure TransferRGBA where
  r : ℝ
  g : ℝ
  b : ℝ
  tau : ℝ

def identityRGBA : TransferRGBA := ⟨0, 0, 0, 1⟩

def composeRGBA (f back : TransferRGBA) : TransferRGBA :=
  ⟨f.r + f.tau * back.r,
   f.g + f.tau * back.g,
   f.b + f.tau * back.b,
   f.tau * back.tau⟩

def applyRGBA (a : TransferRGBA) (bg : TransferRGBA) : TransferRGBA :=
  composeRGBA a bg

def opacityRGBA (a : ℝ) (x : TransferRGBA) : TransferRGBA :=
  ⟨a * x.r, a * x.g, a * x.b, 1 - a * (1 - x.tau)⟩

def ValidRGBA (x : TransferRGBA) : Prop :=
  0 ≤ x.tau ∧ x.tau ≤ 1 ∧
  0 ≤ x.r ∧ x.r ≤ 1 - x.tau ∧
  0 ≤ x.g ∧ x.g ≤ 1 - x.tau ∧
  0 ≤ x.b ∧ x.b ≤ 1 - x.tau

theorem composeRGBA_assoc (x y z : TransferRGBA) :
    composeRGBA (composeRGBA x y) z = composeRGBA x (composeRGBA y z) := by
  ext <;> simp [composeRGBA] <;> ring

theorem identityRGBA_left (x : TransferRGBA) : composeRGBA identityRGBA x = x := by
  ext <;> simp [composeRGBA, identityRGBA]

theorem identityRGBA_right (x : TransferRGBA) : composeRGBA x identityRGBA = x := by
  ext <;> simp [composeRGBA, identityRGBA]

theorem opaqueRGBA_absorbs (x y : TransferRGBA) (h : x.tau = 0) :
    composeRGBA x y = x := by
  ext <;> simp [composeRGBA, h]

theorem opacityRGBA_nested (a b : ℝ) (x : TransferRGBA) :
    opacityRGBA a (opacityRGBA b x) = opacityRGBA (a * b) x := by
  ext <;> simp [opacityRGBA] <;> ring

-- 2. Flat paint-order stack-machine bytecode equivalence
inductive Instr where
  | pushLit : Transfer → Instr
  | pushSample : Nat → Instr
  | applyOver : Instr
  | applyGroup : ℝ → Instr
  | applyGroupParam : Nat → Instr

def execInstr (s : Nat → Transfer) (p : Nat → ℝ) (stk : List Transfer) : Instr → List Transfer
  | .pushLit x => x :: stk
  | .pushSample i => s i :: stk
  | .applyOver =>
      match stk with
      | f :: b :: rest => compose f b :: rest
      | _ => stk
  | .applyGroup a =>
      match stk with
      | g :: rest => opacity a g :: rest
      | _ => stk
  | .applyGroupParam i =>
      match stk with
      | g :: rest => opacity (p i) g :: rest
      | _ => stk

def execProgram (s : Nat → Transfer) (p : Nat → ℝ) (prog : List Instr) (stk : List Transfer) : List Transfer :=
  prog.foldl (execInstr s p) stk

theorem execProgram_append (s : Nat → Transfer) (p : Nat → ℝ)
    (p1 p2 : List Instr) (stk : List Transfer) :
    execProgram s p (p1 ++ p2) stk = execProgram s p p2 (execProgram s p p1 stk) := by
  simp [execProgram, List.foldl_append]

def compileExpr : Expr → List Instr
  | .lit x => [.pushLit x]
  | .sample i => [.pushSample i]
  | .over f b => compileExpr b ++ compileExpr f ++ [.applyOver]
  | .group a e => compileExpr e ++ [.applyGroup a]
  | .groupParam i e => compileExpr e ++ [.applyGroupParam i]

theorem exec_compileExpr (s : Nat → Transfer) (p : Nat → ℝ) (e : Expr) (stk : List Transfer) :
    execProgram s p (compileExpr e) stk = eval s p e :: stk := by
  induction e generalizing stk with
  | lit x => rfl
  | sample i => rfl
  | over f b hf hb =>
      rw [compileExpr, execProgram_append, execProgram_append, hb, hf]
      rfl
  | group a e he =>
      rw [compileExpr, execProgram_append, he]
      rfl
  | groupParam i e he =>
      rw [compileExpr, execProgram_append, he]
      rfl

-- 3. Balanced Monoid Reduction Tree (R9)
inductive MonoidTree where
  | leaf : Transfer → MonoidTree
  | node : MonoidTree → MonoidTree → MonoidTree

def treeEval : MonoidTree → Transfer
  | .leaf x => x
  | .node l r => compose (treeEval l) (treeEval r)

def treeLeaves : MonoidTree → List Transfer
  | .leaf x => [x]
  | .node l r => treeLeaves l ++ treeLeaves r

theorem treeEval_eq_evalStack (t : MonoidTree) :
    treeEval t = evalStack (treeLeaves t) := by
  induction t with
  | leaf x => simp [treeEval, treeLeaves, evalStack]
  | node l r hl hr =>
      simp [treeEval, treeLeaves, stack_append, hl, hr]

end
end ARSC
