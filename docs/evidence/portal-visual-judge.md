# Wikipedia portal native visual judge

This [M:I10] judge compares Hokka's macOS page canvas, not CLI Scene IR, to a Chrome frame of the same unchanged portal capture. The machine check uses the branding wordmark, puzzle globe, all ten language-link positions, search and language controls, and three first-row sister-project marks. Keep the judge, inputs, reference, and thresholds unchanged when evaluating an engine fix.

## Inputs and environment

- `fixtures/wikipedia_portal.html` is the supplied capture of `https://www.wikipedia.org/`. Its inline styles, scripts, and markup are unchanged. The page identifies its content license as CC BY-SA 4.0. `fixtures/wikipedia_portal.assets.sha256` identifies the HTML and byte-exact Wikimedia assets. The original relative asset paths are preserved, including normal and 2x images, the SVG sprite, and the portal scripts. The fixture is not repainted or reduced to a synthetic example.
- The scripts, sprite, and image files are fetched from their original `https://www.wikipedia.org/` paths and checked against the pinned hashes before either render. References to below-fold remote assets and outbound links are not rewritten. The Chrome oracle blocks HTTP(S) requests locally; it consumes only the staged files. No first-viewport asset in this capture requires a live HTTP request at render time.
- Native Hokka defaults to a 1280×800 pt AppKit window with its sidebar visible. The page rectangle begins at x=260 and is 1020×800 pt (2040×1600 px at 2x). Use light appearance, top of page, and a 2x macOS display with screen capture permission. The matching Chrome viewport also uses a 2x light headless context and en-US.

## Reproduce

Requires Python 3, ImageMagick (`magick`), Swift, Google Chrome, and Node.js. The app launch is visible. It starts a separate process and captures only that process's 1280×800 pt window, without shadows. Use a fresh output directory; do not write over the archived baseline.

```sh
set -eu
repo=$PWD
mkdir -p "$repo/build"
work=$(mktemp -d "$repo/build/portal.XXXXXX")
chrome='/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'
app="$repo/build/Hokka.app/Contents/MacOS/Hokka" # or an explicitly unpacked release

cp fixtures/wikipedia_portal.html "$work/"
awk 'NF == 2 && $2 ~ /^portal\// { print $2 }' fixtures/wikipedia_portal.assets.sha256 |
while IFS= read -r asset; do
    mkdir -p "$work/$(dirname "$asset")"
    curl --fail --silent --show-error --max-time 30 "https://www.wikipedia.org/$asset" -o "$work/$asset"
done
(cd "$work" && shasum -a 256 -c "$repo/fixtures/wikipedia_portal.assets.sha256")

node judges/portal_chrome_reference.mjs "$chrome" "$work/wikipedia_portal.html" "$work/chrome-viewport.png"
"$app" --appearance light --url "file://$work/wikipedia_portal.html" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
sleep 7
wid=$(swift judges/portal_native_window.swift "$pid")
screencapture -x -o -l "$wid" "$work/hokka-window.png"
python3 judges/portal_visual_judge.py "$work/hokka-window.png" "$work/chrome-viewport.png" "$work"
```

Judge exit codes are `0` for a pass, `1` for visual disagreement, and `2` for unusable inputs or tooling. Use the existing archived Chrome PNG instead of regenerating it if the browser is unavailable or a vendor update changes its output. `report.json` contains the input screenshot SHA-256s, page geometry, every component case, and each case limit. Each fixed region averages into approximately 6 pt tiles to tolerate antialiasing differences and compares RGB disagreement as a fraction of the combined ink, so white background cannot hide missing or mispositioned content. All cases must pass. The overall gate stops at y=740 to exclude Hokka's floating bottom bar; full evidence retains the bar. The crops are supplementary unscaled views, not registration or edits to either renderer.

## Rejected v0.6.1 baseline, December 6, 2026

Hokka was captured on macOS 26.1 (25B78) from the verified local `Hokka-v0.6.1-macos-arm64.zip` (`2e009b103b629fe8e8978639a7085a929ec9122bc19bf69871e1469fd6842c77`). The release tag is `1ef5a6ec9ca237b9c632fc95b36d44d8258dd6c2`, and the window's executable SHA-256 is `26e395fe6d4ebf2f696ae05c2d6fae08550acfe7221d822ecd1e1be75ca9d5e8`. The reference is Google Chrome `158.0.8127.108`. Both rendered the manifest-verified fixture. The Hokka frame shows stacked language links, missing branding and globe, a displaced search box, and an expanded language list where Chrome shows the sister-project grid.

| Region | Native v0.6.1 | Chrome |
| --- | --- | --- |
| Full captures | [AppKit window](portal-v061-judge/hokka-window.png), [page viewport](portal-v061-judge/hokka-viewport.png) | [Page viewport](portal-v061-judge/chrome-viewport.png) |
| Branding and globe | [Hokka](portal-v061-judge/hokka-branding.png) | [Chrome](portal-v061-judge/chrome-branding.png) |
| Languages | [Hokka](portal-v061-judge/hokka-languages.png) | [Chrome](portal-v061-judge/chrome-languages.png) |
| Search and language controls | [Hokka](portal-v061-judge/hokka-search.png) | [Chrome](portal-v061-judge/chrome-search.png) |
| Sister projects | [Hokka](portal-v061-judge/hokka-sister-projects.png) | [Chrome](portal-v061-judge/chrome-sister-projects.png) |

Replay the [baseline report](portal-v061-judge/report.json), expecting exit **1** (0/18 passed; overall ink error `0.958` against a maximum of `0.35`):

```sh
baseline=docs/evidence/portal-v061-judge
python3 judges/portal_visual_judge.py "$baseline/hokka-window.png" "$baseline/chrome-viewport.png" build/portal-replay
```

As controls, a correctly framed copy of the Chrome PNG passed all 18 cases; an all-white frame failed all 18. This is a single-viewport visual gate, not a check of interactions, mobile geometry, dark mode, or unrelated Wikipedia pages.
