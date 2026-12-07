#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
[[ $(uname -s) == Darwin && $(uname -m) == arm64 ]] || { echo 'Requires Apple Silicon macOS with Metal and Xcode Command Line Tools' >&2; exit 1; }
mkdir -p results
python3 oracle.py
swiftc -O main.swift -o scc
{ date -u; sw_vers; sysctl -n hw.model hw.memsize; pmset -g batt; pmset -g; xcrun swiftc --version; shasum -a 256 main.swift scc.metal oracle.py; } > results/environment.txt
for size in '640 400' '1280 800' '2560 1600'; do
    read -r w h <<< "$size"
    for depth in 1 2 4 8 16 32; do
        stem="results/${w}x${h}-d${depth}"
        ./scc scc.metal "$w" "$h" "$depth" 30 > "$stem.tmp" 2> "$stem.log"
        mv "$stem.tmp" "$stem.json"
    done
done
python3 summarize.py results/*.json | tee results/summary.txt
