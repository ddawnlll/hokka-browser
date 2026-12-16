#!/usr/bin/env bash
set -u
cd /home/quant/src/hokka-camp-w1
export DISPLAY=:99
RAW=docs/evidence/campaign-255/raw/after
rm -f "$RAW"/*.png
./build/hokka-linux fixtures/living-document.html > "$RAW/hokka-after.log" 2>&1 &
APP=$!
sleep 4
WIN=$(DISPLAY=:99 xdotool search --name "Hokka" | head -n1)
echo "window=$WIN pid=$APP"
DISPLAY=:99 xdotool windowactivate --sync "$WIN" 2>/dev/null || true
DISPLAY=:99 xdotool mousemove 640 400
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after-01-initial.png" >/dev/null 2>&1
ps -o pid,rss,vsz,pcpu,comm -p "$APP" | tee "$RAW/after-metrics.txt"
# Scroll to controls first (keyboard PageDown + wheel over page)
DISPLAY=:99 xdotool key Page_Down
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after-02-scrolled.png" >/dev/null 2>&1
# Tab to first range (ctl-size). Tab x1 focuses it with ring.
DISPLAY=:99 xdotool key Tab
sleep 0.6
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after-03-tab1-focus.png" >/dev/null 2>&1
# Arrow right x5 on range: 17 -> 22, fires input -> manuscript font-size + readout
DISPLAY=:99 xdotool key Right Right Right Right Right
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after-04-range-arrows.png" >/dev/null 2>&1
# Tab x3 to Measure range (leading, tracking, measure), arrows x2: 620 -> 640
DISPLAY=:99 xdotool key Tab Tab Tab
sleep 0.6
DISPLAY=:99 xdotool key Right Right
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after-05-measure640.png" >/dev/null 2>&1
# Tab to Serif button (align select, then Serif): Tab x2 after measure -> select, Serif. Space activates.
DISPLAY=:99 xdotool key Tab Tab
sleep 0.6
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after-06-serif-focus.png" >/dev/null 2>&1
DISPLAY=:99 xdotool key space
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after-07-serif-space.png" >/dev/null 2>&1
# Type into a text field: Tab to q-prop (Sans,Mono,Quiet,Reset,Add,Rename,Prune,parse...,q-prop: many tabs) - instead click second text field after scrolling down
DISPLAY=:99 xdotool key Page_Down Page_Down
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after-08-scrolled2.png" >/dev/null 2>&1
ps -o pid,rss,vsz,pcpu,etime,comm -p "$APP" | tee -a "$RAW/after-metrics.txt"
kill "$APP" 2>/dev/null; sleep 1; kill -9 "$APP" 2>/dev/null || true
ls -lh "$RAW"/after-*.png
