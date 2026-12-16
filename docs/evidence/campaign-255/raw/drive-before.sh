#!/usr/bin/env bash
set -u
cd /home/quant/src/hokka-camp-w1
export DISPLAY=:99
RAW=docs/evidence/campaign-255/raw/before
rm -f "$RAW"/*.png
./build/hokka-linux fixtures/living-document.html > "$RAW/hokka-before.log" 2>&1 &
APP=$!
sleep 4
WIN=$(DISPLAY=:99 xdotool search --name "Hokka" | head -n1)
echo "window=$WIN"
DISPLAY=:99 xdotool windowactivate --sync "$WIN" 2>/dev/null || true
DISPLAY=:99 xdotool mousemove 640 400
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/before-01-initial.png" >/dev/null 2>&1
ps -o pid,rss,vsz,pcpu,comm -p "$APP" | tee "$RAW/before-metrics-1.txt"
# click at page point overlapping bottom pill area: window (640,740) -> page cmd-bar zone; and a Serif-area click attempt
DISPLAY=:99 xdotool mousemove 640 745 click 1
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/before-02-pill-or-click.png" >/dev/null 2>&1
DISPLAY=:99 xdotool key Escape
sleep 1
# Tab navigation (no visible focus expected)
for i in 1 2 3 4; do DISPLAY=:99 xdotool key Tab; sleep 0.4; done
DISPLAY=:99 xdotool key space
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/before-03-tab-space.png" >/dev/null 2>&1
DISPLAY=:99 xdotool type "22"
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/before-04-typed.png" >/dev/null 2>&1
DISPLAY=:99 xdotool key Right Right Right
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/before-05-arrows.png" >/dev/null 2>&1
ps -o pid,rss,vsz,pcpu,etime,comm -p "$APP" | tee -a "$RAW/before-metrics-1.txt"
kill "$APP" 2>/dev/null; sleep 1; kill -9 "$APP" 2>/dev/null || true
ls -lh "$RAW"/before-*.png
