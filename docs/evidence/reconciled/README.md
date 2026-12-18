# Post-Campaign Reconciliation — full stack

## What diverged

`campaign/integrate-1` was branched from `fa3b92a` (v0.7.1, PR #248)
while v0.7.2 was integrated in parallel on `integrate/wpt-072`.
Common ancestor: `fa3b92a`. The campaign tree therefore lacked the
seven v0.7.2 commits (anchor encoding #249, CSSOM/DOMParser/CSS
#250, Living Document #254) — its "final" numbers were measured on a
tree without v0.7.2. That baseline is retained as history only and
must not be quoted as a release result.

## Reconciliation (this branch)

`reconcile/full-stack` = `integrate/wpt-072` (`0ee95db`, v0.7.2) +
merge of `campaign/integrate-1` (`ed57c8c`) + merge of
`feat/living-document` (`34c8453`) + one semantic fix (`ef5f9bd`).
Both merges were conflict-free at the text level; one semantic
collision was found by `make test` and fixed: duplicate
`class CSSStyleDeclaration` (v0.7.2 illegal-constructor global vs
campaign rule-style class) — rule styles now use the internal
`CSSRuleStyleDeclaration`, global binding unchanged.

Verified present in the merged tree (grep + behavior):
v0.7.2 — `HTMLAnchorElement.search` reflection, CSSStyleDeclaration
(get/set/removeProperty), DOMParser, CSS global, encoding pipeline;
campaign — native pill routing + focus/Tab/caret/range editing,
geometry freshness + inline fragments, range track/thumb,
setSelectionRange/select/setRangeText, FontFaceSet.ready +
readystatechange, stylesheet cssRules surface, runner extractor fix.

## Exact-HEAD results (`145802f`, manifest ff754eab unchanged)

`make test` PASS. Full pinned baseline at this HEAD
(`build/wpt-reconciled.json`):

| Suite | v0.7.2 PASS | reconciled PASS | Δ |
|---|---|---|---|
| urltestdata | 915/915 | 915/915 | 0 |
| css/ | 14815/72433 | 20061/82863 | +5246 |
| dom/ | 7727/11577 | 7730/11631 | +3 |
| encoding/ | 197836/756022 | 197836/756022 | 0 |
| html/ | 6188/15077 | 7304/15146 | +1116 |
| url/ | 7148/10162 | 7148/10162 | 0 |
| Reftests | 73/227 | 80/227 | +7 |
| Crashtests | 441/636 | 543/636 | +102 |

Totals: PASS 235,143 → **241,617**; FAIL 79,944 → 84,286 (growth =
newly registered subtests from un-aborted files; selected
866,731 → 877,602, executed 877,597); CRASH 0; TIMEOUT 253→260;
RUNNER_ERROR 22→10; NOTRUN 551,675→551,417; ledger 106 unchanged.
(v0.7.1 for reference: PASS 25,926. Deltas from different branches
were never summed; every number above is from this one HEAD.)

## Native re-verification (Living Document, Xvfb, XTest)

`raw/recon-native-0*.png`: initial load; PageDown reveals controls;
Measure slider shows track+thumb with blue focus ring; arrows move
620→650 and the declaration readout/trace update live
(`font-size: 22px; max-width: 650px`). RSS 61–62 MB. #252/#253
confirmed fixed natively; #255/#256 behavior retained.

## Scheduler correction (campaign ended at 3h22m of 7h)

Root cause: the coordinator treated "all dispatched workers complete
+ report written" as campaign completion. The durable queue still
held authorized work (next clusters, #206 decision path, full
re-baseline), but no rule forced re-dispatch. Correction recorded
in `SCHEDULER.md` (this directory): a campaign ends ONLY at its
absolute deadline, spending limit, or a queue proven empty by a
fresh cluster run — never on worker-batch completion. Future
campaign prompts must state the deadline rule explicitly (the
7-hour prompt did; execution violated it by checkpointing at the
first lull).

## Gates

#19 OPEN (production blocked). #206/#243 approval-gated (blocked
design in `docs/evidence/campaign-206/`). No merges/tags/releases
performed by this reconciliation.
