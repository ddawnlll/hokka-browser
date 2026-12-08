#!/usr/bin/env python3
"""Cross-browser native GUI memory (footprint -j) & screenshot comparison on macOS."""
import csv
import functools
import http.server
import json
import os
import socketserver
import subprocess
import tempfile
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
HOKKA_BIN = ROOT / "build" / "Hokka.app" / "Contents" / "MacOS" / "Hokka"
CHROME_BIN = Path("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
FIREFOX_BIN = Path("/Applications/Firefox.app/Contents/MacOS/firefox")
FIX_DIR = ROOT / "research" / "rendering-001" / "fixtures"
RAW_DIR = ROOT / "docs" / "research" / "rendering-001" / "raw"
SHOTS_DIR = ROOT / "docs" / "research" / "rendering-001" / "screenshots"
RAW_DIR.mkdir(parents=True, exist_ok=True)
SHOTS_DIR.mkdir(parents=True, exist_ok=True)


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, format, *args):
        pass


def start_server():
    handler = functools.partial(QuietHandler, directory=str(FIX_DIR))
    httpd = socketserver.TCPServer(("127.0.0.1", 0), handler)
    port = httpd.server_address[1]
    t = threading.Thread(target=httpd.serve_forever, daemon=True)
    t.start()
    return httpd, port


def get_descendant_pids(root_pid: int) -> list[int]:
    out = subprocess.check_output(["ps", "-axo", "pid=,ppid="], text=True)
    children = {}
    all_pids = set()
    for line in out.splitlines():
        parts = line.split()
        if len(parts) < 2:
            continue
        pid, ppid = int(parts[0]), int(parts[1])
        all_pids.add(pid)
        children.setdefault(ppid, []).append(pid)
    if root_pid not in all_pids:
        return []
    res, stack, seen = [], [root_pid], set()
    while stack:
        p = stack.pop()
        if p in seen:
            continue
        seen.add(p)
        res.append(p)
        stack.extend(children.get(p, []))
    return res


def get_safari_webkit_pids() -> set[int]:
    out = subprocess.check_output(["ps", "-axo", "pid=,comm="], text=True)
    pids = set()
    for line in out.splitlines():
        parts = line.strip().split(None, 1)
        if len(parts) < 2:
            continue
        pid, comm = int(parts[0]), parts[1]
        if any(k in comm for k in ("Safari", "com.apple.WebKit.WebContent", "com.apple.WebKit.GPU", "com.apple.WebKit.Networking")):
            pids.add(pid)
    return pids


def measure_pids_footprint(pids: list[int], tmp_json: Path) -> dict:
    if not pids:
        return {"proc_count": 0, "footprint_bytes": 0, "rss_kib": 0}
    cmd = ["footprint", "-j", str(tmp_json)]
    for p in pids:
        cmd.extend(["-p", str(p)])
    total_fp = 0
    proc_count = 0
    try:
        subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=15)
        if tmp_json.exists():
            data = json.loads(tmp_json.read_text())
            for pr in data.get("processes", []):
                total_fp += pr.get("footprint", 0)
                proc_count += 1
    except Exception:
        pass
    rss_kib = 0
    try:
        ps_out = subprocess.check_output(["ps", "-o", "rss=", "-p", ",".join(str(p) for p in pids)], text=True)
        for line in ps_out.splitlines():
            line = line.strip()
            if line.isdigit():
                rss_kib += int(line)
    except Exception:
        pass
    return {"proc_count": proc_count or len(pids), "footprint_bytes": total_fp, "rss_kib": rss_kib}


def run_trial(browser: str, case_id: str, fname: str, port: int, trial_idx: int, take_shot: bool) -> dict:
    url = f"http://127.0.0.1:{port}/{fname}"
    tmp_dir = tempfile.mkdtemp(prefix=f"hokka_r001_{browser}_")
    fp_json = Path(tmp_dir) / "fp.json"
    proc = None
    pre_safari = set()
    try:
        if browser == "hokka":
            env = os.environ.copy()
            env.pop("HOKKA_JS", None)
            proc = subprocess.Popen([str(HOKKA_BIN), "--url", url], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)
            time.sleep(3.5)
            pids = get_descendant_pids(proc.pid)
        elif browser == "hokka_js":
            env = os.environ.copy()
            env["HOKKA_JS"] = "1"
            proc = subprocess.Popen([str(HOKKA_BIN), "--url", url], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)
            time.sleep(3.5)
            pids = get_descendant_pids(proc.pid)
        elif browser == "chrome":
            prof = str(Path(tmp_dir) / "profile")
            proc = subprocess.Popen(
                [str(CHROME_BIN), f"--user-data-dir={prof}", "--no-first-run", "--no-default-browser-check", "--window-size=1280,800", url],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            )
            time.sleep(4.5)
            pids = get_descendant_pids(proc.pid)
        elif browser == "firefox":
            prof = Path(tmp_dir) / "ff_profile"
            prof.mkdir()
            proc = subprocess.Popen(
                [str(FIREFOX_BIN), "-profile", str(prof), "-no-remote", "-width", "1280", "-height", "800", url],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            )
            time.sleep(4.5)
            pids = get_descendant_pids(proc.pid)
        elif browser == "safari":
            subprocess.run(["osascript", "-e", 'tell application "Safari" to quit'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(1.0)
            pre_safari = get_safari_webkit_pids()
            subprocess.run(["open", "-a", "Safari", url], check=True)
            time.sleep(4.5)
            post_safari = get_safari_webkit_pids()
            pids = sorted(post_safari - pre_safari) or sorted(post_safari)
        else:
            raise ValueError(browser)

        mem = measure_pids_footprint(pids, fp_json)
        if take_shot:
            shot_path = SHOTS_DIR / f"{case_id}_{browser}.png"
            subprocess.run(["screencapture", "-x", str(shot_path)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        return {
            "case_id": case_id,
            "fixture": fname,
            "browser": browser,
            "trial": trial_idx,
            "proc_count": mem["proc_count"],
            "footprint_bytes": mem["footprint_bytes"],
            "footprint_mib": round(mem["footprint_bytes"] / (1024 * 1024), 2),
            "rss_kib": mem["rss_kib"],
            "rss_mib": round(mem["rss_kib"] / 1024, 2),
        }
    finally:
        if proc is not None:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
        if browser == "safari":
            subprocess.run(["osascript", "-e", 'tell application "Safari" to quit'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(0.8)
        subprocess.run(["rm", "-rf", tmp_dir], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main() -> None:
    httpd, port = start_server()
    cases = [
        ("R01_empty", "r01_empty.html", ["hokka", "chrome", "firefox", "safari"]),
        ("R02_typo_10k", "r02_typo_10k.html", ["hokka", "chrome", "firefox", "safari"]),
        ("R05_scroll_text", "r05_scroll_text.html", ["hokka", "chrome", "firefox", "safari"]),
        ("R06_small_inv", "r06_small_invalidation.html", ["hokka_js", "chrome", "firefox", "safari"]),
        ("R10_images", "r10_images.html", ["hokka", "chrome", "firefox", "safari"]),
    ]
    rows = []
    try:
        for cid, fname, browsers in cases:
            for trial in range(3):
                rotated = browsers[trial % len(browsers):] + browsers[:trial % len(browsers)]
                for b in rotated:
                    row = run_trial(b, cid, fname, port, trial, take_shot=(trial == 0))
                    rows.append(row)
                    print(f"{cid:16s} {b:9s} t={trial} procs={row['proc_count']:2d} fp={row['footprint_mib']:7.2f}MiB rss={row['rss_mib']:7.2f}MiB")
    finally:
        httpd.shutdown()

    (RAW_DIR / "gui_cross_browser.json").write_text(json.dumps(rows, indent=2) + "\n")
    with (RAW_DIR / "gui_cross_browser.csv").open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["case_id", "fixture", "browser", "trial", "proc_count", "footprint_bytes", "footprint_mib", "rss_kib", "rss_mib"])
        w.writeheader()
        w.writerows(rows)


if __name__ == "__main__":
    main()
