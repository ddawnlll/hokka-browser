#!/usr/bin/env bash
set -u
cd /home/quant/src/hokka-camp-w1
export DISPLAY=:99
RAW=docs/evidence/campaign-255/raw/after
./build/hokka-linux fixtures/living-document.html > "$RAW/hokka-after4.log" 2>&1 &
APP=$!
sleep 4
WIN=$(DISPLAY=:99 xdotool search --name "Hokka" | head -n1)
DISPLAY=:99 xdotool windowmove --sync "$WIN" 0 0
DISPLAY=:99 xdotool windowsize --sync "$WIN" 1280 800
sleep 1
DISPLAY=:99 xdotool windowactivate --sync "$WIN" 2>/dev/null || true
DISPLAY=:99 xdotool key End
sleep 1
DISPLAY=:99 xdotool key Page_Up Page_Up
sleep 1
# Identifier field center approx (780,98) in 1280x800 (vision norm 608/1000*1280=778, 122/1000*800=98)
DISPLAY=:99 xdotool mousemove 778 98 click 1
sleep 0.6
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after4-01-ident-focused.png" >/dev/null 2>&1
DISPLAY=:99 xdotool type "Z"
sleep 0.6
DISPLAY=:99 xdotool key BackSpace
sleep 0.6
DISPLAY=:99 xdotool type "Q"
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after4-02-typed-Q.png" >/dev/null 2>&1
# Your sentence field center (778, 717)
DISPLAY=:99 xdotool mousemove 778 717 click 1
sleep 0.6
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after4-03-words-focused.png" >/dev/null 2>&1
DISPLAY=:99 xdotool type "!"
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after4-04-typed-bang.png" >/dev/null 2>&1
ps -o pid,rss,vsz,pcpu,etime,comm -p "$APP" | tee -a "$RAW/after-metrics.txt"
kill "$APP" 2>/dev/null; sleep 1; kill -9 "$APP" 2>/dev/null || true
ls -lh "$RAW"/after4-*.png
