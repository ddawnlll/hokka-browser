#!/usr/bin/env bash
set -u
cd /home/quant/src/hokka-camp-w1
export DISPLAY=:99
RAW=docs/evidence/campaign-255/raw/after
./build/hokka-linux fixtures/living-document.html > "$RAW/hokka-after3.log" 2>&1 &
APP=$!
sleep 4
WIN=$(DISPLAY=:99 xdotool search --name "Hokka" | head -n1)
DISPLAY=:99 xdotool windowmove --sync "$WIN" 0 0
DISPLAY=:99 xdotool windowsize --sync "$WIN" 1280 800
sleep 1
DISPLAY=:99 xdotool windowactivate --sync "$WIN" 2>/dev/null || true
DISPLAY=:99 xdotool key Page_Down
sleep 1
# Mouse click Serif center (428,672), then Sans (502,672) for contrast
DISPLAY=:99 xdotool mousemove 428 672 click 1
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after3-01-mouse-serif.png" >/dev/null 2>&1
DISPLAY=:99 xdotool mousemove 502 672 click 1
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after3-02-mouse-sans.png" >/dev/null 2>&1
# Click pill center (779,758): expect flyout opens
DISPLAY=:99 xdotool mousemove 779 758 click 1
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after3-03-pill-open.png" >/dev/null 2>&1
DISPLAY=:99 xdotool key Escape
sleep 1
# Click page BELOW pill y: Declaration text area (900,720) on page (not pill x range? pill x ~490-1070) y 720 is below pill top 738 -> page dispatch, pill stays closed
DISPLAY=:99 xdotool mousemove 900 710 click 1
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after3-04-below-pill.png" >/dev/null 2>&1
# Text typing: End -> Page_Up x2 lands q-words visible; click into Your sentence field (~786,650 est from prior shot scaled) then type ZX
DISPLAY=:99 xdotool key End
sleep 1
DISPLAY=:99 xdotool key Page_Up Page_Up
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after3-05-textfields.png" >/dev/null 2>&1
ps -o pid,rss,vsz,pcpu,etime,comm -p "$APP" | tee -a "$RAW/after-metrics.txt"
kill "$APP" 2>/dev/null; sleep 1; kill -9 "$APP" 2>/dev/null || true
ls -lh "$RAW"/after3-*.png
