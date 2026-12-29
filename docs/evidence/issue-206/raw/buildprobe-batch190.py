#!/usr/bin/env python3
"""Batch190 probe generator: transpose probe-batch189.c -> probe-batch190.c.
Predicted op312 = count(failed!=0 && dom_dense==NONE && nat!=0 && dec!=0).
Partitions: op312+unfailed_bg_both_scan==op306; op312+failed_owned_both_scan==op232.
Run once; kept as generation record."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
s = (RAW / "probe-batch189.c").read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:160]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:120]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:160]
    s = s.replace(old, new)

rep("""// probe-batch189.c -- owned BOTH-GATED DECODED BYTES discriminator (batch 189, #206)
// Predicted op311 = sum(dec_w*dec_h*4 for records dom_dense!=NONE && nat!=0 && dec!=0)
// (owned + both-gated ONLY; NO failed/img_id terms) -- decoded-bytes twin of op255
// on the owned gate; partition vs bg-both-decbytes scan on op255 (total both
// decoded bytes 255), mirroring batch186 (bgbothDB 308 + owned scan == op255).""",
"""// probe-batch190.c -- failed ownerless BOTH-GATED COUNT discriminator (batch 190, #206)
// Predicted op312 = count(records failed!=0 && dom_dense==NONE && nat!=0 && dec!=0)
// (failed + ownerless + both-gated ONLY; NO img_id term) -- failed twin of
// background_both_image_count op306 on the failed word; partitions op306 with
// the unfailed-ownerless-both scan and op232 with the failed-owned-both scan.""")

for a, b in [("cbg311.png", "cbg312.png"), ("page-bg311", "page-bg312"),
             ("bg311.png", "bg312.png"), ("page311.png", "page312.png"),
             ("page2-311.png", "page2-312.png"),
             ("chrome-bg311", "chrome-bg312"),
             ("chrome311.png", "chrome312.png")]:
    repall(a, b)

# add failed helpers + scans after dec_gated
rep("""static uint64_t bgbothdb(uint32_t doc){""",
"""static int rec_failed(uint32_t doc, uint32_t i){ return hokka_doc_state_op(117,doc,i,0,0)!=0; }
static uint64_t fbg_both_count(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(rec_failed(doc,(uint32_t)i) && bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s++;
  return s;
}
static uint64_t unfbg_both_count(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!rec_failed(doc,(uint32_t)i) && bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s++;
  return s;
}
static uint64_t fown_both_count(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(rec_failed(doc,(uint32_t)i) && !bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s++;
  return s;
}
static uint64_t bgbothdb(uint32_t doc){""")

rep("""    uint64_t odb=ownbothdb(doc), bdb=bgbothdb(doc);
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
      (unsigned long long)R(211,doc),(unsigned long long)R(256,doc));""",
"""    uint64_t odb=ownbothdb(doc), bdb=bgbothdb(doc);
    uint64_t fbg=fbg_both_count(doc), ufbg=unfbg_both_count(doc), fown=fown_both_count(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu FBGBOTH: fbgBothC=%llu unfbg=%llu fown=%llu part306=%s op306=%llu part232=%s op232=%llu op312?=%llu op253=%llu op254=%llu op255=%llu op261=%llu op262=%llu op263=%llu op233=%llu op234=%llu op227=%llu op228=%llu op288=%llu op289=%llu op291=%llu 211=%llu 256=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)fbg,(unsigned long long)ufbg,(unsigned long long)fown,
      fbg+ufbg==R(306,doc)?"OK":"MISMATCH",(unsigned long long)R(306,doc),
      fbg+fown==R(232,doc)?"OK":"MISMATCH",(unsigned long long)R(232,doc),
      (unsigned long long)R(312,doc),
      (unsigned long long)R(253,doc),(unsigned long long)R(254,doc),(unsigned long long)R(255,doc),
      (unsigned long long)R(261,doc),(unsigned long long)R(262,doc),(unsigned long long)R(263,doc),
      (unsigned long long)R(233,doc),(unsigned long long)R(234,doc),
      (unsigned long long)R(227,doc),(unsigned long long)R(228,doc),
      (unsigned long long)R(288,doc),(unsigned long long)R(289,doc),(unsigned long long)R(291,doc),
      (unsigned long long)R(211,doc),(unsigned long long)R(256,doc));""")

rep("""printf("unknown op311=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(311,9u,0,0,0),(unsigned long long)hokka_doc_state_op(311,DOC_PAGE,4242u,7u,99ULL));""",
"""printf("unknown op312=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(312,9u,0,0,0),(unsigned long long)hokka_doc_state_op(312,DOC_PAGE,4242u,7u,99ULL));""")

(RAW / "probe-batch190.c").write_text(s)

def pc_libs(*pkgs):
    r = subprocess.run(["pkg-config", "--libs", *pkgs], capture_output=True, text=True)
    return r.stdout.split() if r.returncode == 0 else []
libs = pc_libs("harfbuzz", "freetype2") + pc_libs("libpng") + pc_libs("libjpeg")
cmd = ["cc", "-O2", "-Wall", "-Wextra", "-Ibuild", "-Ihost", "-Icore",
       "docs/evidence/issue-206/raw/probe-batch190.c", "build/libhokka_core.a"] + libs + ["-lm", "-o", "build/probe-batch190"]
print("CC:", " ".join(cmd), flush=True)
r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
print(r.stdout); print(r.stderr, file=sys.stderr)
if r.returncode != 0:
    print("BUILD FAIL", r.returncode); sys.exit(r.returncode)
r = subprocess.run(["./build/probe-batch190", "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True, timeout=300)
log = (r.stdout or "") + (r.stderr or "")
(RAW / "probe-batch190.log").write_text(log)
print(f"probe exit {r.returncode} MISMATCH={log.count('MISMATCH')}")
for line in log.splitlines():
    if "FBGBOTH" in line or line.startswith("after-") or "unknown" in line:
        print(line)
