#!/usr/bin/env bash
set -u
cd /home/quant/src/hokka-camp-w1
export DISPLAY=:99
RAW=docs/evidence/campaign-255/raw/after
./build/hokka-linux fixtures/living-document.html > "$RAW/hokka-after2.log" 2>&1 &
APP=$!
sleep 4
WIN=$(DISPLAY=:99 xdotool search --name "Hokka" | head -n1)
DISPLAY=:99 xdotool windowmove --sync "$WIN" 0 0
DISPLAY=:99 xdotool windowsize --sync "$WIN" 1280 800
sleep 1
DISPLAY=:99 xdotool windowactivate --sync "$WIN" 2>/dev/null || true
echo "window=$WIN pid=$APP geom:"
DISPLAY=:99 xdotool getwindowgeometry "$WIN"
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after2-00-topleft.png" >/dev/null 2>&1
# Scroll to controls
DISPLAY=:99 xdotool key Page_Down
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after2-01-controls.png" >/dev/null 2>&1
# Click Serif button: from prior captures Serif ~ (437..490, button row). Try clicking via Tab+mouse: move to estimated Serif center (460, 560?) - will verify by screenshot step: use keyboard instead already proven. Now mouse click at (470,590) region after seeing controls shot in next run; here click (470, 585)
DISPLAY=:99 xdotool mousemove 470 585 click 1
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after2-02-mouse-serif.png" >/dev/null 2>&1
# Pill test: click center bottom pill (640,760 windows coords approx; window at 0,0 so pill y ~720-760)
DISPLAY=:99 xdotool mousemove 640 740 click 1
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after2-03-pill-click.png" >/dev/null 2>&1
DISPLAY=:99 xdotool key Escape
sleep 0.5
# Text typing: scroll down to q-prop area via End then Page_Up x2
DISPLAY=:99 xdotool key End
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after2-04-end.png" >/dev/null 2>&1
DISPLAY=:99 xdotool key Page_Up Page_Up
sleep 1
ffmpeg -y -f x11grab -video_size 1280x800 -i :99 -frames:v 1 "$RAW/after2-05-textfields.png" >/dev/null 2>&1
ps -o pid,rss,vsz,pcpu,etime,comm -p "$APP" | tee -a "$RAW/after-metrics.txt"
kill "$APP" 2>/dev/null; sleep 1; kill -9 "$APP" 2>/dev/null || true
ls -lh "$RAW"/after2-*.png
