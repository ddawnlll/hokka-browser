# Proven Theorem Inventory (`rendering-003`)

All declarations below were kernel-checked by **Lean `v4.19.0`** (`lake build` + `Audit.lean`) with zero `sorryAx` and zero custom axioms.

## 1. Scalar Affine Transmittance (`ARSC/Core.lean`)
- `compose_assoc`: `compose (compose a b) c = compose a (compose b c)`
- `identity_left` / `identity_right`: `compose identity a = a` and `compose a identity = a`
- `apply_compose`: `applyTransfer (compose a b) x = applyTransfer a (applyTransfer b x)`
- `opaque_absorbs`: `a.tau = 0 → compose a b = a`
- `opacity_zero` / `opacity_one` / `opacity_identity` / `opacity_nested` (`G_a(G_b(g)) = G_{a*b}(g)`)
- `flatten_disjoint`: `f = identity ∨ b = identity → opacity a (compose f b) = compose (opacity a f) (opacity a b)`
- `flatten_overlap_counterexample`: `opacity (1/2) (compose ⟨1,0⟩ ⟨1,0⟩) ≠ compose (opacity (1/2) ⟨1,0⟩) (opacity (1/2) ⟨1,0⟩)`
- `parametric_exact`: `applyTransfer (compose above (compose (opacity a group) below)) bg = K + a * V`
- `stack_append`: `evalStack (xs ++ ys) = compose (evalStack xs) (evalStack ys)`
- `apply_bounds`: `Valid a → 0 ≤ x ≤ 1 → 0 ≤ applyTransfer a x ≤ 1`
- `region_occlusion` / `region_flatten`: region-wise lifted occlusion and disjoint flattening.

## 2. Scene Expression Optimizer (`ARSC/Compiler.lean`)
- `foldOver_sound` / `foldGroup_sound` / `reduce_sound`: `eval s p (reduce e) = eval s p e`
- `skip_equal_output`: conditional dependency equivalence
- `prune_empty_sample`: conditional sample pruning (`s i = identity`)

## 3. Quantization & Certified Early Exit (`ARSC/Quantization.lean`)
- `remaining_bounds`: `0 ≤ t → 0 ≤ tail ≤ 1 → c ≤ c + t * tail ≤ c + t`
- `quantized_interval` / `certified_early_exit`: `Monotone q → q c = q (c + t) → q (c + t * tail) = q c`
- `half_step_counterexample`: `(1/1000 : ℚ) < 1/512 ∧ boundaryCode (999/2000) ≠ boundaryCode (999/2000 + 1/1000)`

## 4. Vector RGBA, Bytecode Equivalence & Monoid Tree (`ARSC/VectorAndTree.lean`)
- `composeRGBA_assoc`, `identityRGBA_left`, `identityRGBA_right`, `opaqueRGBA_absorbs`, `opacityRGBA_nested`
- `exec_compileExpr`: `execProgram s p (compileExpr e) stk = eval s p e :: stk` (flat paint-order stack-machine equivalence)
- `treeEval_eq_evalStack`: `treeEval t = evalStack (treeLeaves t)` (balanced monoid tree equals sequential paint-order evaluation)
