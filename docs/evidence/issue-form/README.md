# Form input + GET submit — Google Search stepping stone

## BEFORE (base a175ba8, 2026-12-07)
- `grep -rn hokka_form_submit\|hokka_input_ core/ cli/ host/` = 0
- `build/hokka --dom /tmp/search_form.html` rendered `<form>` as generic `<elem>`, no focus/value/submit API.
- Google live: `--semantic https://www.google.com/` showed input slot 55 but no interaction.

## AFTER (candidate SHA below)
- `make form-input-test`: 16 checks ALL PASS (focus, ASCII type, UTF-8 type, char-wise
  backspace, Enter GET `/search?q=hoka&gbv=1`, focus clear).
- `make pointer-selection-test`: RESULT all checks passed (no regression).
- `make citations`: 691 citations verified.
- `python3 judges/run_judges.py`: J1–J17 ALL ENGINE JUDGES PASSED.
- `python3 judges/h0_runner.py`: passed=23 failed=0.
- `python3 judges/m2_net_judge.py` + `m3_live_dom_judge.py`: ALL PASSED (M3-8 forms
  still passes: V8 forms are a separate layer, untouched).
- `<form>` now parses as `<form>` tag 45; layout already renders value/placeholder text.

Repro:
```
make form-input-test
./build/hokka --dom /tmp/search_form.html | grep form
```

## Remaining (BLOCKED / not in this batch)
- Native shell key forwarding (macOS keyDown, Windows WM_CHAR) — shell must call
  hokka_input_at/key and navigate to the returned URL. Core API is ready; no
  unisolated live-site JS execution claimed.
- method=post, form owner (`form=` attr), select/textarea editing, URL-encoding
  of query (raw name/value concatenation) — deferred.
- #129 byte-budget queue, #60 scroll profile, #20/#118 native verification:
  still open, independent batches.
