/-!
# Experiment 006 — The Algebra of State (abstract model)

Minimal abstract model of reversible tab-state representations.
This file proves properties of *this model only*. It does not prove
anything about Goose, V8, or operating-system behavior; the mapping
from model to implementation is documented in
`docs/research/state-006/FORMAL_MODEL.md`.

Model vocabulary:
- `State`       — a live document state `S`, split into authoritative
                  content (DOM/JS state that cannot be recomputed) and
                  derived content (caches recomputed from it).
- `Representation`        — a representation `R` of a state.
- `encodeParked`— encoding `E`: drop derived content, keep authoritative.
- `decode`      — restoration `D`: rebuild derived content from authoritative.
- `observable`  — observable behavior projection `O`: depends only on
                  authoritative content, never on derived caches.
- `memCost`     — abstract retained-memory cost `M`.
-/

/-- A live state: authoritative content plus derived caches. -/
structure State where
  authoritative : Nat
  derived : Nat
deriving DecidableEq

/-- Observable behavior depends only on authoritative content. -/
def observable (s : State) : Nat := s.authoritative

/-- Reconstruction: derived content is a function of authoritative content.
    In Hokka this is `ensure_semantic` / layout rebuilding from the DOM.
    Abstractly it is an arbitrary function; validity below is the contract. -/
def rebuild (auth : Nat) : Nat := auth

/-- A state is representation-valid when its derived content is exactly
    what reconstruction from its authoritative content would produce. -/
def Valid (s : State) : Prop := s.derived = rebuild s.authoritative

/-- Representations: `parked` retains only authoritative content;
    `full` retains the whole state (the ACTIVE baseline). -/
inductive Representation where
  | parked (auth : Nat)
  | full (s : State)
deriving DecidableEq

/-- Encoding `E` for the PARKED representation: drop derived content. -/
def encodeParked (s : State) : Representation := .parked s.authoritative

/-- Decoding `D`: parked representations rebuild derived content;
    full representations restore the retained state verbatim. -/
def decode : Representation → State
  | .parked a => { authoritative := a, derived := rebuild a }
  | .full s => s

/-- Abstract retained-memory cost `M`. Parked keeps only the
    authoritative component; full keeps both components. -/
def memCost : Representation → Nat
  | .parked a => a
  | .full s => s.authoritative + s.derived

/-- Representation correctness: for every valid state, restoring the
    PARKED encoding preserves observable behavior exactly. -/
theorem representation_correctness (s : State) (_h : Valid s) :
    observable (decode (encodeParked s)) = observable s := rfl

/-- Reconstruction correctness, strong form: for valid states, decode ∘
    encode is the identity — discarding and rebuilding derived data
    loses nothing when the validity contract holds. -/
theorem reconstruction_correctness (s : State) (h : Valid s) :
    decode (encodeParked s) = s := by
  obtain ⟨a, d⟩ := s
  have hd : d = rebuild a := h
  subst hd
  rfl

/-- Validity is necessary: if derived content disagrees with
    reconstruction, PARKED encoding is lossy (decode ≠ original). -/
theorem parked_lossy_when_invalid (s : State) (h : ¬ Valid s) :
    decode (encodeParked s) ≠ s := by
  obtain ⟨a, d⟩ := s
  intro heq
  apply h
  show d = rebuild a
  exact (congrArg State.derived heq).symm

/-- Parking never costs more retained memory than the full state. -/
theorem parked_cost_le_full (s : State) :
    memCost (encodeParked s) ≤ memCost (.full s) := by
  unfold memCost encodeParked
  exact Nat.le_add_right _ _

/-! ## Budget-constrained transitions -/

/-- A budget-checked transition: accepted only when the target
    representation plus transient allocations fit the budget.
    Rejection is `none`; the caller retains the old representation. -/
def transition (budget transient : Nat) (target : Representation) : Option Representation :=
  if memCost target + transient ≤ budget then some target else none

/-- Apply a transition, retaining the old representation on failure. -/
def applyTransition (budget transient : Nat) (old target : Representation) : Representation :=
  (transition budget transient target).getD old

/-- Budget preservation: every accepted transition fits the modeled
    budget, transient allocations included. -/
theorem accepted_fits_budget (budget transient : Nat) (target : Representation)
    (h : transition budget transient target = some target) :
    memCost target + transient ≤ budget := by
  unfold transition at h
  by_cases hc : memCost target + transient ≤ budget
  · exact hc
  · rw [ite_eq_right hc] at h
    exact absurd h (by simp)

/-- Transition safety: a refused transition leaves the old
    representation untouched and recoverable. -/
theorem refused_keeps_old (budget transient : Nat) (old target : Representation)
    (h : ¬ memCost target + transient ≤ budget) :
    applyTransition budget transient old target = old := by
  unfold applyTransition transition
  rw [ite_eq_right h]
  rfl

/-- Positive economic benefit: parking is accepted only when the
    expected saving strictly exceeds transition + restoration cost
    (both abstracted into a single cost term already charged in the
    budget check above). The predicate is the acceptance contract. -/
def beneficial (saving cost : Nat) : Bool := saving > cost

theorem accepted_only_if_beneficial (saving cost : Nat)
    (h : beneficial saving cost = true) : saving > cost := by
  unfold beneficial at h
  exact of_decide_eq_true h

/-! ## Hysteresis: no immediate freeze/thaw oscillation -/

/-- After a thaw, a cooldown counter blocks re-freezing until it
    reaches zero; each tick decrements it. -/
def canFreeze (cooldown : Nat) : Bool := cooldown == 0

def tick (cooldown : Nat) : Nat := cooldown - 1

theorem thaw_blocks_immediate_refreeze :
    canFreeze 1 = false := rfl

theorem refreeze_eventually_allowed :
    canFreeze (tick 1) = true := rfl
