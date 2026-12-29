import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
def run(cmd, logname, timeout=1500):
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / logname).write_text(log)
    print(f"{logname}: exit={r.returncode} tail={log.strip().splitlines()[-1] if log.strip() else ''}")
    return r.returncode

rc = []
rc.append(run(["make", "multidoc-test"], "judges-batch232-multidoc.log", 1500))
rc.append(run(["make", "citations"], "judges-batch232-citations.log", 300))
rc.append(run(["python3", "judges/regression_gate.py", "--help"], "judges-batch232-rg-help.log", 120))
rc.append(run(["python3", "judges/regression_gate.py", "--self-test"], "judges-batch232-rg-selftest.log", 300))
rc.append(run(["make", "page-click-test"], "judges-batch232-page-click-test.log", 600))
rc.append(run(["make", "form-input-test"], "judges-batch232-form-input-test.log", 600))
rc.append(run(["make", "pointer-selection-test"], "judges-batch232-pointer-selection-test.log", 600))
rc.append(run(["make", "v8-judge"], "judges-batch232-v8-judge.log", 900))
rc.append(run(["python3", "judges/wpt_runner.py", "--hokka-only", "--suite", "url",
               "--out", "docs/evidence/issue-206/raw/judges-batch232-wpt.json"],
              "judges-batch232-wpt.log", 600))
print("ALL:", rc)
sys.exit(0 if all(x == 0 for x in rc) else 1)
