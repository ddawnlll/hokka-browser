#!/usr/bin/env python3
"""Batch187: probe for owned BOTH-GATED COUNT (op 309) + assign gh.

Post an assignment comment on #206 (antigravity) first, then build+run probe.
Probe verifies partition op309+bgBothCount == op253 on every stamp.
Fixtures identical pattern to batch186 but titles bg309.
"""
import json, os, pathlib, subprocess, sys, urllib.request
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"

# 1. Assignment comment (AGENTS.md: post when starting an issue)
tok = os.environ.get("GH_TOKEN", "")
if tok:
    body = ("Batch 187 (#206): op 309 — owned both-gated count "
            "resolve in named document. antigravity assigned; continuing the "
            "both-gated family after batch 186 (op 308). Probe + RED judge "
            "first, then the smallest core fix. #206 stays OPEN.")
    req = urllib.request.Request(
        "https://api.github.com/repos/ddawnlll/hokka-browser/issues/206/comments",
        data=json.dumps({"body": body}).encode(),
        headers={"Authorization": f"Bearer {tok}",
                 "Accept": "application/vnd.github+json",
                 "Content-Type": "application/json"}, method="POST")
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            d = json.loads(r.read())
            print("assign comment id", d.get("id"), d.get("html_url"), flush=True)
    except Exception as e:
        print("ASSIGN ERR", type(e).__name__, str(e)[:200], flush=True)
else:
    print("no GH_TOKEN, skipping assign comment", flush=True)

# 2. Transpose probe-batch186.c (decoded-bytes charge) -> probe-batch187.c (count)
src = (RAW / "probe-batch186.c").read_text()
s = src

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:160]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:160]
    n = s.count(old)
    s = s.replace(old, new)
    return n

rep("""// probe-batch186.c -- background BOTH-GATED DECODED BYTES discriminator (batch 186, #206)
// Predicted op308 = sum(dec_w*dec_h*4 for records dom_dense==NONE && nat!=0 && dec!=0)
// (ownerless + both-gated ONLY; NO failed/img_id terms) -- decoded-bytes twin of op255
// on the ownerless gate; partition vs owned-both-decbytes scan on op255 (total both
// decoded bytes 255), mirroring batch185 (bgbothNB 307 + owned scan == op254).""",
"""// probe-batch187.c -- owned BOTH-GATED COUNT discriminator (batch 187, #206)
// Predicted op309 = count(records dom_dense!=NONE && nat!=0 && dec!=0)
// (owned + both-gated ONLY; NO failed/img_id terms) -- count twin of op253
// on the owned gate; partition vs bg-both-count scan on op253 (total both
// count 253), mirroring batch184 (bgbothC 306 + owned scan == op253).""")

for a, b in [("cbg308.png", "cbg309.png"), ("page-bg308", "page-bg309"),
             ("bg308.png", "bg309.png"), ("page308.png", "page309.png"),
             ("page2-308.png", "page2-309.png"),
             ("chrome-bg308", "chrome-bg309"),
             ("chrome308.png", "chrome309.png")]:
    repall(a, b)

rep("""static uint64_t bgbothdb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}""",
"""static uint64_t bgbothc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += 1;
  return s;
}""")

rep("""static uint64_t ownbothdb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}""",
"""static uint64_t ownbothc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += 1;
  return s;
}""")

rep("""    uint64_t bdb=bgbothdb(doc), odb=ownbothdb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu BOTHDB: bgbothDB=%llu ownbothDB=%llu part255=%s op255=%llu op308?=%llu op307=%llu op254=%llu op253=%llu op306=%llu op290=%llu op296=%llu op302=%llu op289=%llu op301=%llu 211=%llu 256=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)bdb,(unsigned long long)odb,
      bdb+odb==R(255,doc)?"OK":"MISMATCH",
      (unsigned long long)R(255,doc),(unsigned long long)R(308,doc),
      (unsigned long long)R(307,doc),(unsigned long long)R(254,doc),
      (unsigned long long)R(253,doc),(unsigned long long)R(306,doc),
      (unsigned long long)R(290,doc),(unsigned long long)R(296,doc),
      (unsigned long long)R(302,doc),(unsigned long long)R(289,doc),
      (unsigned long long)R(301,doc),(unsigned long long)R(211,doc),
      (unsigned long long)R(256,doc));""",
"""    uint64_t oc=ownbothc(doc), bc=bgbothc(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu BOTHc: ownbothC=%llu bgbothC=%llu part253=%s op253=%llu op309?=%llu op306=%llu op307=%llu op308=%llu op254=%llu op255=%llu op303=%llu op297=%llu op291=%llu 211=%llu 256=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)oc,(unsigned long long)bc,
      oc+bc==R(253,doc)?"OK":"MISMATCH",
      (unsigned long long)R(253,doc),(unsigned long long)R(309,doc),
      (unsigned long long)R(306,doc),(unsigned long long)R(307,doc),
      (unsigned long long)R(308,doc),(unsigned long long)R(254,doc),
      (unsigned long long)R(255,doc),(unsigned long long)R(303,doc),
      (unsigned long long)R(297,doc),(unsigned long long)R(291,doc),
      (unsigned long long)R(211,doc),(unsigned long long)R(256,doc));""")

rep("""printf("unknown op308=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(308,9u,0,0,0),(unsigned long long)hokka_doc_state_op(308,DOC_PAGE,4242u,7u,99ULL));""",
"""printf("unknown op309=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(309,9u,0,0,0),(unsigned long long)hokka_doc_state_op(309,DOC_PAGE,4242u,7u,99ULL));""")

(RAW / "probe-batch187.c").write_text(s)

def pc_libs(*pkgs):
    r = subprocess.run(["pkg-config", "--libs", *pkgs], capture_output=True, text=True)
    return r.stdout.split() if r.returncode == 0 else []
libs = pc_libs("harfbuzz", "freetype2") + pc_libs("libpng") + pc_libs("libjpeg")
cmd = ["cc", "-O2", "-Wall", "-Wextra", "-Ibuild", "-Ihost", "-Icore",
       "docs/evidence/issue-206/raw/probe-batch187.c", "build/libhokka_core.a"] + libs + ["-lm", "-o", "build/probe-batch187"]
print("CC:", " ".join(cmd), flush=True)
r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
print(r.stdout); print(r.stderr, file=sys.stderr)
if r.returncode != 0:
    print("BUILD FAIL", r.returncode); sys.exit(r.returncode)
r = subprocess.run(["./build/probe-batch187", "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True, timeout=300)
log = (r.stdout or "") + (r.stderr or "")
(RAW / "probe-batch187.log").write_text(log)
mism = log.count("MISMATCH")
print(f"probe exit {r.returncode} MISMATCH={mism}")
# print the BOTHc lines
for line in log.splitlines():
    if "BOTHc" in line or "after-" in line or "unknown" in line:
        print(line)
