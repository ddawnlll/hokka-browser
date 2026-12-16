# Campaign scheduler rule (corrected 2026-12-16)

Incident: the 7-hour campaign (19:43Z→02:43Z) checkpointed at ~3h22m
because the coordinator treated completion of the dispatched worker
batch + a written report as "done". Authorized work remained
(next WPT clusters, reviews, re-baseline).

Rule: **A campaign ends only when (a) the absolute deadline passes,
(b) the spending limit is hit, or (c) the durable queue is proven
empty by a fresh measurement (new cluster run + issue check) at that
moment.** Worker-batch completion, milestone completion, and report
writing are checkpoints, never termination conditions. At each
batch completion the coordinator MUST either dispatch the next
queue item or record why the queue is empty. Final-20-minutes
wind-down applies only inside the last 20 minutes before (a).
