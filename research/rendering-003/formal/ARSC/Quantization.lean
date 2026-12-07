import ARSC.Core

namespace ARSC
noncomputable section

-- Upper and lower bounds after a front-to-back prefix. The unknown tail
-- is a channel in [0,1], and transmittance is nonnegative.
theorem remaining_bounds (c t tail : ℝ) (ht : 0 ≤ t)
    (h0 : 0 ≤ tail) (h1 : tail ≤ 1) :
    c ≤ c + t * tail ∧ c + t * tail ≤ c + t := by
  constructor
  · have h := mul_nonneg ht h0
    linarith
  · have h := mul_le_mul_of_nonneg_left h1 ht
    linarith

-- For any monotone scalar output encoding, equal endpoint codes certify
-- equality throughout the interval. No assumption about half-step size.
theorem quantized_interval (q : ℝ → ℕ) (hq : Monotone q)
    (lo hi x : ℝ) (hl : lo ≤ x) (hu : x ≤ hi)
    (he : q lo = q hi) : q x = q lo := by
  apply le_antisymm
  · calc
      q x ≤ q hi := hq hu
      _ = q lo := he.symm
  · exact hq hl

theorem certified_early_exit (q : ℝ → ℕ) (hq : Monotone q)
    (c t tail : ℝ) (ht : 0 ≤ t) (h0 : 0 ≤ tail) (h1 : tail ≤ 1)
    (he : q c = q (c + t)) : q (c + t * tail) = q c := by
  obtain ⟨hl, hu⟩ := remaining_bounds c t tail ht h0 h1
  exact quantized_interval q hq c (c + t) (c + t * tail) hl hu he

-- Local model of the 127/128 boundary in round-to-nearest UNORM8.
-- Other quantization boundaries are irrelevant to this counterexample.
def boundaryCode (x : ℚ) : ℕ := if x < 1/2 then 127 else 128

theorem half_step_counterexample :
    (1/1000 : ℚ) < 1/512 ∧
    boundaryCode (999/2000) ≠ boundaryCode (999/2000 + 1/1000) := by
  norm_num [boundaryCode]

end
end ARSC
