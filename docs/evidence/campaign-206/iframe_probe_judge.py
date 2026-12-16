#!/usr/bin/env python3
"""#206 failing-first probe: does a same-origin <iframe> expose a second document?

Exit 0 = iframe slice WORKS (contentWindow/contentDocument/location.search
readable, load fires). Exit 1 = blocked (the expected verdict on base ddfc270).

Run:  ./build/hokka inspect konsol docs/evidence/campaign-206/probe-iframe.html --js --json
      python3 docs/evidence/campaign-206/iframe_probe_judge.py
"""
import json, subprocess, sys, pathlib

ROOT = pathlib.Path(__file__).resolve().parents[3]
HTML = ROOT / "docs/evidence/campaign-206/probe-iframe.html"
BIN = ROOT / "build/hokka"

def main() -> int:
    if not BIN.exists():
        print("FAIL: build/hokka missing (run make -j3 first)"); return 1
    out = subprocess.run([str(BIN), "inspect", "konsol", str(HTML), "--js", "--json"],
                         capture_output=True, text=True, timeout=120, cwd=str(ROOT))
    try:
        text = json.loads(out.stdout)["text"]
    except Exception as e:
        print(f"FAIL: cannot parse inspect JSON: {e}\n{out.stdout[:500]}"); return 1
    line = next((l for l in text.splitlines() if "PROBE " in l), "")
    print(line.strip())
    ok = ('"contentWindow":"object"' in line and '"contentDocument":"object"' in line
          and '"locationSearch":"?x=' in line and '"loadFiredSyncWindow":"true"' in line)
    print("PASS: same-origin iframe slice works" if ok else
          "FAIL (expected, #206 blocked): no second document — see DESIGN-SPIKE.md")
    return 0 if ok else 1

if __name__ == "__main__":
    sys.exit(main())
