# Google Search static fixture render (Batch 3)

Fixture: fixtures/google_search_static.html — same structure as the real
homepage (form box + submit), no scripts, deterministic. Content only,
not a pixel match for live Google (which uses var(), flex, Google Sans,
and JS app boot).

Command:
```
./build/hokka --scene fixtures/google_search_static.html --width 1280
./build/hokka --render-ppm fixtures/google_search_static.html /tmp/google_search.ppm --width 1280 --height 800
```
Result (2026-12-07, f34da43):
- 4 scene items, content_h 289.6, PPM written (1280x800).
- Form box rect 15,186 1250x36, submit button rect at 623,246 with
  "Google'da Ara" text 640,247.
- Live https://www.google.com/ scene: input slot 55 is hit-testable
  (form core hokka_input_at), semantic input role present.

Live results (https://www.google.com/search?q=...&gbv=1):
- Returns a JS redirect interstitial, 30 nodes, no result list in JS-off
  mode. Real results need JS app execution or the HTML results page,
  which Google no longer serves to non-browser UAs. Recorded BLOCKED,
  not faked.
