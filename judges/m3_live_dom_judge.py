#!/usr/bin/env python3
# ============================================================================
# judges/m3_live_dom_judge.py — M3 Integrated V8 Live DOM, WASM & Flexbox Judge
# ============================================================================
#
# WHY
#   Verifies that real V8 is integrated directly into the main Hokka binary
#   (`build/hokka --js`), exercising DOM wrapper identity, live mutation,
#   CSSOM, detached-node lifetime, EventTarget dispatch via Goose Y8,
#   Promise/microtask/setTimeout ordering, WebAssembly execution, watchdog
#   termination, and CSS Flexbox layout [M:M3] [M:Y8] [M:I10].
#
# MONOGRAPH   [M:M3] [M:Y8] [M:HANDLE] [M:I10] [M:0.5.2§9.2]
# ============================================================================
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLI = ROOT / "build" / "hokka"


def run_js_html(html: str, mode: str = "--scene", expect_rc: int = 0) -> subprocess.CompletedProcess:
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        res = subprocess.run([str(CLI), mode, str(p), "--js", "--width", "800"],
                             capture_output=True, text=True)
        if res.returncode != expect_rc:
            raise AssertionError(
                f"hokka {mode} --js exited {res.returncode} (expected {expect_rc})\n"
                f"stderr: {res.stderr}\nstdout: {res.stdout[:300]}"
            )
        return res
    finally:
        p.unlink(missing_ok=True)


def test_wrapper_identity_mutation_cssom_and_detached():
    html = """<!doctype html><html lang="en"><head><title>M3 Live</title></head><body>
    <p id="msg">Initial</p>
    <p id="det">DetachedOriginal</p>
    <script>
      // 1. Wrapper identity: same Goose generational handle -> same JS object
      const a = document.getElementById('msg');
      const b = document.querySelector('#msg');
      if (a !== b) throw new Error('wrapper identity failed');
      if (a.tagName !== 'P') throw new Error('bad tagName: ' + a.tagName);

      // 2. Live textContent + CSSOM style mutation
      a.textContent = 'MutatedByV8';
      a.style.color = '#00aa00';

      // 3. Detached node stays alive, mutates, and re-inserts cleanly
      const d = document.getElementById('det');
      d.remove();
      d.textContent = 'ReinsertedDetached';
      document.body.appendChild(d);

      // 4. createElement + appendChild
      const created = document.createElement('p');
      created.textContent = 'CreatedElement';
      document.body.appendChild(created);
    </script></body></html>"""
    sc = json.loads(run_js_html(html, "--scene").stdout)
    by_txt = {it["text"]: it for it in sc["items"] if it["kind"] == "text"}
    assert "MutatedByV8" in by_txt, f"DOM text mutation missing: {list(by_txt)}"
    assert by_txt["MutatedByV8"]["color"] == 0xFF00AA00, "CSSOM style.color did not invalidate layout"
    assert "ReinsertedDetached" in by_txt, "detached node re-insertion failed"
    assert "CreatedElement" in by_txt, "createElement + appendChild failed"
    print("[PASS] M3-1: DOM wrapper identity, live mutation, CSSOM invalidation, detached lifetime, createElement")


def test_events_promises_timers_and_wasm():
    # Minimal valid WebAssembly module exporting add(i32, i32) -> i32
    html = """<!doctype html><html><body>
    <button id="btn">Click</button>
    <p id="log"></p>
    <p id="wasm-out"></p>
    <script>
      const order = [];
      const btn = document.getElementById('btn');
      btn.addEventListener('click', (ev) => { order.push('ev:' + ev.type); });
      btn.dispatchEvent(new Event('click'));

      setTimeout(() => {
        order.push('timer');
        document.getElementById('log').textContent = order.join(',');
      }, 0);
      queueMicrotask(() => order.push('micro'));
      Promise.resolve().then(() => order.push('promise'));
      order.push('sync');

      // Real WebAssembly module: (func (export "add") (param i32 i32) (result i32) local.get 0 local.get 1 i32.add)
      const wasmBytes = new Uint8Array([
        0x00,0x61,0x73,0x6d, 0x01,0x00,0x00,0x00,
        0x01,0x07,0x01,0x60,0x02,0x7f,0x7f,0x01,0x7f,
        0x03,0x02,0x01,0x00,
        0x07,0x07,0x01,0x03,0x61,0x64,0x64,0x00,0x00,
        0x0a,0x09,0x01,0x07,0x00,0x20,0x00,0x20,0x01,0x6a,0x0b
      ]);
      const mod = new WebAssembly.Module(wasmBytes);
      const inst = new WebAssembly.Instance(mod);
      document.getElementById('wasm-out').textContent = 'wasm=' + inst.exports.add(19, 23);
    </script></body></html>"""
    sem = json.loads(run_js_html(html, "--semantic").stdout)
    paras = [n["name"] for n in sem["nodes"] if n["role"] == "paragraph"]
    assert "ev:click,sync,micro,promise,timer" in paras, f"unexpected event/microtask/timer order: {paras}"
    assert "wasm=42" in paras, f"WebAssembly execution failed: {paras}"
    print("[PASS] M3-2: EventTarget Y8 dispatch, sync->microtask->Promise->setTimeout ordering, and real V8 WebAssembly")


def test_watchdog_termination():
    html = "<!doctype html><html><body><script>while (true) {}</script></body></html>"
    res = run_js_html(html, "--semantic", expect_rc=3)
    assert "terminated" in res.stderr.lower(), f"expected timeout termination message: {res.stderr}"
    print("[PASS] M3-3: Watchdog TerminateExecution safely interrupted runaway document <script>")


def test_flexbox_row_layout():
    html = """<!doctype html><html><head><style>
      .row { display: flex; gap: 20px; width: 620px; }
      .col { flex: 1; background-color: #dbeafe; padding: 10px; }
    </style></head><body>
      <div class="row">
        <div class="col"><p>ColLeft</p></div>
        <div class="col"><p>ColRight</p></div>
      </div>
    </body></html>"""
    sc = json.loads(run_js_html(html, "--scene").stdout)
    by_txt = {it["text"]: it for it in sc["items"] if it["kind"] == "text"}
    left = by_txt["ColLeft"]
    right = by_txt["ColRight"]
    assert abs(left["y"] - right["y"]) <= 1, f"flex row items not aligned: left.y={left['y']} right.y={right['y']}"
    assert right["x"] >= left["x"] + 250, f"flex row items did not lay out side-by-side: left.x={left['x']} right.x={right['x']}"
    print(f"[PASS] M3-4: CSS Flexbox row layout verified (ColLeft x={left['x']} y={left['y']}, ColRight x={right['x']} y={right['y']})")


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found", file=sys.stderr)
        return 1
    test_wrapper_identity_mutation_cssom_and_detached()
    test_events_promises_timers_and_wasm()
    test_watchdog_termination()
    test_flexbox_row_layout()
    print("ALL M3 INTEGRATED V8 + LIVE DOM + WASM + FLEXBOX JUDGES PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
