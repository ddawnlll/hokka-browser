#!/usr/bin/env python3
"""Batch192 probe generator: transpose probe-batch191.c -> probe-batch192.c.
Predicted op314 = sum(dec_w*dec_h*4 for records failed!=0 && dom_dense==NONE
&& nat!=0 && dec!=0) -- decoded-bytes twin of op313 on the charge, failed
twin of background_both_decoded_image_bytes op308 on the failed word.
Partitions: op314+unfailed_bg_both_dec_scan==op308;
op314+failed_owned_both_dec_scan==op234.
Run once; kept as generation record."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
s = (RAW / "probe-batch191.c").read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:160]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:120]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:160]
    s = s.replace(old, new)

rep("""// probe-batch191.c -- failed ownerless BOTH-GATED NATURAL BYTES discriminator (batch 191, #206)
// Predicted op313 = sum(nat_w*nat_h*4 for records failed!=0 && dom_dense==NONE && nat!=0 && dec!=0)
// (failed + ownerless + both-gated ONLY; NO img_id term) -- failed twin of
// background_both_natural_image_bytes op307 on the failed word; partitions op307 with
// the unfailed-ownerless-both natural scan and op233 with the failed-owned-both natural scan.""",
"""// probe-batch192.c -- failed ownerless BOTH-GATED DECODED BYTES discriminator (batch 192, #206)
// Predicted op314 = sum(dec_w*dec_h*4 for records failed!=0 && dom_dense==NONE && nat!=0 && dec!=0)
// (failed + ownerless + both-gated ONLY; NO img_id term) -- failed twin of
// background_both_decoded_image_bytes op308 on the failed word; partitions op308 with
// the unfailed-ownerless-both decoded scan and op234 with the failed-owned-both decoded scan.""")

for a, b in [("cbg313.png", "cbg314.png"), ("page-bg313", "page-bg314"),
             ("bg313.png", "bg314.png"), ("page313.png", "page314.png"),
             ("page2-313.png", "page2-314.png"),
             ("chrome-bg313", "chrome-bg314"),
             ("chrome313.png", "chrome314.png")]:
    repall(a, b)

rep("""static uint64_t fbg_both_nb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(rec_failed(doc,(uint32_t)i) && bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t unfbg_both_nb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!rec_failed(doc,(uint32_t)i) && bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t fown_both_nb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(rec_failed(doc,(uint32_t)i) && !bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}""",
"""static uint64_t fbg_both_db(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(rec_failed(doc,(uint32_t)i) && bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t unfbg_both_db(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!rec_failed(doc,(uint32_t)i) && bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t fown_both_db(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(rec_failed(doc,(uint32_t)i) && !bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}""")

rep("""    uint64_t fbg=fbg_both_nb(doc), ufbg=unfbg_both_nb(doc), fown=fown_both_nb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu FBGBOTHNB: fbgBothNB=%llu unfbgNB=%llu fownNB=%llu part307=%s op307=%llu part233=%s op233=%llu op313?=%llu op306=%llu op312=%llu op253=%llu op254=%llu op255=%llu op261=%llu op262=%llu op263=%llu op233=%llu op234=%llu op227=%llu op228=%llu op288=%llu op289=%llu op301=%llu op291=%llu 211=%llu 256=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)fbg,(unsigned long long)ufbg,(unsigned long long)fown,
      fbg+ufbg==R(307,doc)?"OK":"MISMATCH",(unsigned long long)R(307,doc),
      fbg+fown==R(233,doc)?"OK":"MISMATCH",(unsigned long long)R(233,doc),
      (unsigned long long)R(313,doc),(unsigned long long)R(306,doc),
      (unsigned long long)R(312,doc),
      (unsigned long long)R(253,doc),(unsigned long long)R(254,doc),(unsigned long long)R(255,doc),
      (unsigned long long)R(261,doc),(unsigned long long)R(262,doc),(unsigned long long)R(263,doc),
      (unsigned long long)R(233,doc),(unsigned long long)R(234,doc),
      (unsigned long long)R(227,doc),(unsigned long long)R(228,doc),""",
"""    uint64_t fbg=fbg_both_db(doc), ufbg=unfbg_both_db(doc), fown=fown_both_db(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu FBGBOTHDB: fbgBothDB=%llu unfbgDB=%llu fownDB=%llu part308=%s op308=%llu part234=%s op234=%llu op314?=%llu op306=%llu op312=%llu op313=%llu op253=%llu op254=%llu op255=%llu op261=%llu op262=%llu op263=%llu op233=%llu op227=%llu op228=%llu op288=%llu op289=%llu op301=%llu op291=%llu 211=%llu 256=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)fbg,(unsigned long long)ufbg,(unsigned long long)fown,
      fbg+ufbg==R(308,doc)?"OK":"MISMATCH",(unsigned long long)R(308,doc),
      fbg+fown==R(234,doc)?"OK":"MISMATCH",(unsigned long long)R(234,doc),
      (unsigned long long)R(314,doc),(unsigned long long)R(306,doc),
      (unsigned long long)R(312,doc),(unsigned long long)R(313,doc),
      (unsigned long long)R(253,doc),(unsigned long long)R(254,doc),(unsigned long long)R(255,doc),
      (unsigned long long)R(261,doc),(unsigned long long)R(262,doc),(unsigned long long)R(263,doc),
      (unsigned long long)R(233,doc),
      (unsigned long long)R(227,doc),(unsigned long long)R(228,doc),""")

rep("""printf("unknown op313=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(313,9u,0,0,0),(unsigned long long)hokka_doc_state_op(313,DOC_PAGE,4242u,7u,99ULL));""",
"""printf("unknown op314=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(314,9u,0,0,0),(unsigned long long)hokka_doc_state_op(314,DOC_PAGE,4242u,7u,99ULL));""")

(RAW / "probe-batch192.c").write_text(s)

def pc_libs(*pkgs):
    r = subprocess.run(["pkg-config", "--libs", *pkgs], capture_output=True, text=True)
    return r.stdout.split() if r.returncode == 0 else []
libs = pc_libs("harfbuzz", "freetype2") + pc_libs("libpng") + pc_libs("libjpeg")
cmd = ["cc", "-O2", "-Wall", "-Wextra", "-Ibuild", "-Ihost", "-Icore",
       "docs/evidence/issue-206/raw/probe-batch192.c", "build/libhokka_core.a"] + libs + ["-lm", "-o", "build/probe-batch192"]
print("CC:", " ".join(cmd), flush=True)
r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
print(r.stdout); print(r.stderr, file=sys.stderr)
if r.returncode != 0:
    print("BUILD FAIL", r.returncode); sys.exit(r.returncode)
r = subprocess.run(["./build/probe-batch192", "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True, timeout=300)
log = (r.stdout or "") + (r.stderr or "")
(RAW / "probe-batch192.log").write_text(log)
print(f"probe exit {r.returncode} MISMATCH={log.count('MISMATCH')}")
for line in log.splitlines():
    if "FBGBOTHDB" in line or line.startswith("after-") or "unknown" in line:
        print(line)
