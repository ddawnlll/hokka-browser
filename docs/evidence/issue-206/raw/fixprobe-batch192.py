import pathlib
old = "      (unsigned long long)R(233,doc),(unsigned long long)R(234,doc),\n"
new = "      (unsigned long long)R(233,doc),\n"
for path in ["docs/evidence/issue-206/raw/buildprobe-batch192.py",
             "docs/evidence/issue-206/raw/probe-batch192.c"]:
    p = pathlib.Path(path); t = p.read_text()
    assert t.count(old) == 1, path
    p.write_text(t.replace(old, new)); print("patched", path)
