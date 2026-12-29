#!/usr/bin/env python3
"""Batch189: probe for owned BOTH-GATED DECODED BYTES (op 311).
Post assignment comment on #206 (antigravity), then transpose
probe-batch188.c (owned both nat bytes) -> probe-batch189.c (owned both
decoded bytes): charge dec_w*dec_h*4 (ops 115/116); partition parent op255
with bg twin op308. Fixtures bg311. Run once; kept as generation record.
"""
import json, os, pathlib, subprocess, sys, urllib.request
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"

tok = os.environ.get("GH_TOKEN", "")
if tok:
    body = ("Batch 189 (#206): op 311 — owned both-gated decoded bytes "
            "resolve in named document. antigravity assigned; continuing the "
            "both-gated family after batch 188 (op 310). Probe + RED judge "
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

s = (RAW / "probe-batch188.c").read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:160]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:120]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:160]
    s = s.replace(old, new)

rep("""// probe-batch188.c -- owned BOTH-GATED NATURAL BYTES discriminator (batch 188, #206)
// Predicted op310 = sum(nat_w*nat_h*4 for records dom_dense!=NONE && nat!=0 && dec!=0)
// (owned + both-gated ONLY; NO failed/img_id terms) -- natural-bytes twin of op254
// on the owned gate; partition vs bg-both-natbytes scan on op254 (total both
// natural bytes 254), mirroring batch185 (bgbothNB 307 + owned scan == op254).""",
"""// probe-batch189.c -- owned BOTH-GATED DECODED BYTES discriminator (batch 189, #206)
// Predicted op311 = sum(dec_w*dec_h*4 for records dom_dense!=NONE && nat!=0 && dec!=0)
// (owned + both-gated ONLY; NO failed/img_id terms) -- decoded-bytes twin of op255
// on the owned gate; partition vs bg-both-decbytes scan on op255 (total both
// decoded bytes 255), mirroring batch186 (bgbothDB 308 + owned scan == op255).""")

for a, b in [("cbg310.png", "cbg311.png"), ("page-bg310", "page-bg311"),
             ("bg310.png", "bg311.png"), ("page310.png", "page311.png"),
             ("page2-310.png", "page2-311.png"),
             ("chrome-bg310", "chrome-bg311"),
             ("chrome310.png", "chrome311.png")]:
    repall(a, b)

rep("""static uint64_t ownbothnb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}""",
"""static uint64_t ownbothdb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}""")

rep("""static uint64_t bgbothnb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}""",
"""static uint64_t bgbothdb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}""")

rep("""    uint64_t onb=ownbothnb(doc), bnb=bgbothnb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu BOTHNB: ownbothNB=%llu bgbothNB=%llu part254=%s op254=%llu op310?=%llu op307=%llu op306=%llu op308=%llu op253=%llu op255=%llu op303=%llu op304=%llu op298=%llu op292=%llu 211=%llu 256=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)onb,(unsigned long long)bnb,
      onb+bnb==R(254,doc)?"OK":"MISMATCH",
      (unsigned long long)R(254,doc),(unsigned long long)R(310,doc),
      (unsigned long long)R(307,doc),(unsigned long long)R(306,doc),
      (unsigned long long)R(308,doc),(unsigned long long)R(253,doc),
      (unsigned long long)R(255,doc),(unsigned long long)R(303,doc),
      (unsigned long long)R(304,doc),(unsigned long long)R(298,doc),
      (unsigned long long)R(292,doc),
      (unsigned long long)R(211,doc),(unsigned long long)R(256,doc));""",
"""    uint64_t odb=ownbothdb(doc), bdb=bgbothdb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu BOTHDB: ownbothDB=%llu bgbothDB=%llu part255=%s op255=%llu op311?=%llu op308=%llu op306=%llu op307=%llu op253=%llu op254=%llu op304=%llu op305=%llu op298=%llu op299=%llu op293=%llu 211=%llu 256=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)odb,(unsigned long long)bdb,
      odb+bdb==R(255,doc)?"OK":"MISMATCH",
      (unsigned long long)R(255,doc),(unsigned long long)R(311,doc),
      (unsigned long long)R(308,doc),(unsigned long long)R(306,doc),
      (unsigned long long)R(307,doc),(unsigned long long)R(253,doc),
      (unsigned long long)R(254,doc),(unsigned long long)R(304,doc),
      (unsigned long long)R(305,doc),(unsigned long long)R(298,doc),
      (unsigned long long)R(299,doc),(unsigned long long)R(293,doc),
      (unsigned long long)R(211,doc),(unsigned long long)R(256,doc));""")

rep("""printf("unknown op310=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(310,9u,0,0,0),(unsigned long long)hokka_doc_state_op(310,DOC_PAGE,4242u,7u,99ULL));""",
"""printf("unknown op311=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(311,9u,0,0,0),(unsigned long long)hokka_doc_state_op(311,DOC_PAGE,4242u,7u,99ULL));""")

(RAW / "probe-batch189.c").write_text(s)

def pc_libs(*pkgs):
    r = subprocess.run(["pkg-config", "--libs", *pkgs], capture_output=True, text=True)
    return r.stdout.split() if r.returncode == 0 else []
libs = pc_libs("harfbuzz", "freetype2") + pc_libs("libpng") + pc_libs("libjpeg")
cmd = ["cc", "-O2", "-Wall", "-Wextra", "-Ibuild", "-Ihost", "-Icore",
       "docs/evidence/issue-206/raw/probe-batch189.c", "build/libhokka_core.a"] + libs + ["-lm", "-o", "build/probe-batch189"]
print("CC:", " ".join(cmd), flush=True)
r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
print(r.stdout); print(r.stderr, file=sys.stderr)
if r.returncode != 0:
    print("BUILD FAIL", r.returncode); sys.exit(r.returncode)
r = subprocess.run(["./build/probe-batch189", "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True, timeout=300)
log = (r.stdout or "") + (r.stderr or "")
(RAW / "probe-batch189.log").write_text(log)
mism = log.count("MISMATCH")
print(f"probe exit {r.returncode} MISMATCH={mism}")
for line in log.splitlines():
    if "BOTHDB" in line or "after-" in line or "unknown" in line:
        print(line)
