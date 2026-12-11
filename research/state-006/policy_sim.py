#!/usr/bin/env python3
"""Experiment 006 resource-policy regret simulation (SYNTHETIC instances).

Model per tab i and representation j in {ACTIVE, PARKED, DISCARDED}:
  m_ij  retained KiB, l_ij latency ms, c_ij transition+restore cost (KiB-eq)
  p_i   probability of near-term activation (from recency age)
Benefit of choosing j for tab i (expected, KiB-equivalent):
  benefit = (m_i,ACTIVE - m_ij) - c_ij - p_i * restore_penalty_j
  restore_penalty: latency_ms * 100 KiB-eq per ms, paid with probability p_i
Caveats: p_i is a deterministic function of age (LRU order ~ density order
by construction); the shared walk applies each tab's benefit-best downgrade,
i.e. policies are oracle-assisted orderings, not implementable estimators.
Constraint: sum_j m_ij <= budget; PARKED requires l <= 100 ms.
Policies: LRU downgrade, fixed age thresholds, benefit-density greedy.
Optimum: exact Pareto-frontier DP (no discretization).
This measures policy regret on synthetic small cases only; it is not a
claim about real workloads or about greedy optimality in general.
"""
import csv, json, random, statistics
from pathlib import Path

HERE = Path(__file__).resolve().parent
N_INSTANCES, N_TABS = 300, 12
SEED = 20260811


def gen_instance(rng):
    tabs = []
    for _ in range(N_TABS):
        active = rng.randint(4_000, 60_000)          # KiB retained when ACTIVE
        age_min = rng.expovariate(1 / 30.0)           # minutes since activation
        p = max(0.02, min(0.95, 2.5 ** (-age_min / 20.0)))  # decays with age
        parked_mem = int(active * rng.uniform(0.55, 0.9))   # V8+DOM retained
        lat_parked = rng.randint(5, 60)        # ms, within 100 ms target
        lat_discarded = rng.randint(300, 1500) # ms, full reload
        # Restoration penalty: latency valued at 100 KiB-equivalent per ms,
        # paid in expectation with probability p (near-term activation).
        tabs.append({
            "age": age_min, "p": p,
            "ACTIVE":    {"m": active,     "l": 0,           "c": 0,   "pen": 0},
            "PARKED":    {"m": parked_mem, "l": lat_parked,
                          "c": rng.randint(50, 800), "pen": lat_parked * 100},
            "DISCARDED": {"m": 0,          "l": lat_discarded,
                          "c": rng.randint(200, 2000), "pen": lat_discarded * 100},
        })
    total = sum(t["ACTIVE"]["m"] for t in tabs)
    return tabs, total


def benefit(tab, rep):
    a = tab["ACTIVE"]["m"]
    return (a - tab[rep]["m"]) - tab[rep]["c"] - tab["p"] * tab[rep]["pen"]


def feasible(tab, rep):
    return rep != "PARKED" or tab[rep]["l"] <= 100


def objective(tabs, choice):
    return sum(benefit(t, r) for t, r in zip(tabs, choice))


def mem(tabs, choice):
    return sum(t[r]["m"] for t, r in zip(tabs, choice))


def optimal(tabs, budget):
    """Exact optimum via Pareto frontier: states are (mem, benefit) pairs,
    pruned to nondominated ones (lower mem and higher benefit wins).
    No discretization: this is the true optimum of the stated objective."""
    frontier = [(0, 0.0)]
    for t in tabs:
        cand = []
        for m, b in frontier:
            for rep in ("ACTIVE", "PARKED", "DISCARDED"):
                if not feasible(t, rep): continue
                cand.append((m + t[rep]["m"], b + benefit(t, rep)))
        cand.sort(key=lambda x: (x[0], -x[1]))
        pruned, best_b = [], float("-inf")
        for m, b in cand:
            if b > best_b:
                pruned.append((m, b)); best_b = b
        frontier = pruned
    feasible_b = [b for m, b in frontier if m <= budget]
    return max(feasible_b) if feasible_b else None


def greedy_walk(tabs, budget, order, eligible=None):
    # Maximize-benefit formulation (same objective as the DP optimum):
    # apply every improving downgrade in priority order, then force-discard
    # in the same order until the memory budget is met.
    choice = ["ACTIVE"] * len(tabs)
    for i in order:
        if eligible is not None and i not in eligible: continue
        opts = [r for r in ("PARKED", "DISCARDED") if feasible(tabs[i], r)]
        if not opts: continue
        best = max(opts, key=lambda r: benefit(tabs[i], r))
        if benefit(tabs[i], best) > benefit(tabs[i], "ACTIVE"):
            choice[i] = best
    for i in order:
        if mem(tabs, choice) <= budget: break
        if choice[i] in ("ACTIVE", "PARKED") and feasible(tabs[i], "DISCARDED"):
            choice[i] = "DISCARDED"
    return choice if mem(tabs, choice) <= budget else None


def policy_lru(tabs, budget):
    order = sorted(range(len(tabs)), key=lambda i: -tabs[i]["age"])
    return greedy_walk(tabs, budget, order)


def policy_threshold(tabs, budget):
    order = sorted(range(len(tabs)), key=lambda i: -tabs[i]["age"])
    eligible = {i for i in range(len(tabs)) if tabs[i]["age"] > 10}
    return greedy_walk(tabs, budget, order, eligible=eligible)


def policy_density(tabs, budget):
    def density(i):
        t = tabs[i]
        opts = [r for r in ("PARKED", "DISCARDED") if feasible(t, r)]
        if not opts: return float("-inf")
        best = max(opts, key=lambda r: benefit(t, r) - benefit(t, "ACTIVE"))
        saved = max(t["ACTIVE"]["m"] - t[best]["m"], 1)
        return (benefit(t, best) - benefit(t, "ACTIVE")) / saved
    order = sorted(range(len(tabs)), key=lambda i: -density(i))
    return greedy_walk(tabs, budget, order)


def main():
    rng = random.Random(SEED)
    policies = {"lru": policy_lru, "threshold10min": policy_threshold, "density": policy_density}
    rows = []
    agg = {name: {"regret_pct": [], "optimal_hits": 0, "infeasible": 0} for name in policies}
    for inst in range(N_INSTANCES):
        tabs, total = gen_instance(rng)
        budget = int(total * rng.choice([0.25, 0.4, 0.55]))
        opt = optimal(tabs, budget)
        row = {"instance": inst, "budget_kib": budget, "optimal_benefit": opt}
        for name, fn in policies.items():
            ch = fn(tabs, budget)
            val = objective(tabs, ch) if ch else None
            row[name + "_benefit"] = val
            if val is None:
                agg[name]["infeasible"] += 1
            elif opt is not None and opt > 0:
                regret = max(0.0, (opt - val) / opt * 100.0)
                agg[name]["regret_pct"].append(regret)
                if regret < 1e-6: agg[name]["optimal_hits"] += 1
        rows.append(row)

    summary = {}
    for name, a in agg.items():
        r = a["regret_pct"]
        absr = [row["optimal_benefit"] - row[name + "_benefit"] for row in rows
                if row[name + "_benefit"] is not None and row["optimal_benefit"] is not None]
        summary[name] = {
            "n_feasible": len(r), "infeasible": a["infeasible"],
            "optimal_hits": a["optimal_hits"],
            "mean_regret_pct": round(statistics.mean(r), 3) if r else None,
            "p95_regret_pct": round(sorted(r)[int(0.95 * len(r)) - 1], 3) if r else None,
            "max_regret_pct": round(max(r), 3) if r else None,
            "median_regret_pct": round(statistics.median(r), 3) if r else None,
            "mean_abs_regret_kib": round(statistics.mean(absr), 1) if absr else None,
            "median_abs_regret_kib": round(statistics.median(absr), 1) if absr else None,
        }
    out_csv = HERE / "raw" / "policy_regret.csv"
    with out_csv.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0].keys())); w.writeheader(); w.writerows(rows)
    out_json = HERE / "raw" / "policy_summary.json"
    out_json.write_text(json.dumps({"seed": SEED, "instances": N_INSTANCES, "tabs": N_TABS,
                                    "summary": summary}, indent=2))
    print(json.dumps(summary, indent=2))
    print("wrote", out_csv, out_json)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
