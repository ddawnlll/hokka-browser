#!/usr/bin/env python3
"""Batch186: probe for background BOTH-GATED DECODED bytes (op 308) + assign gh.

Post an assignment comment on #206 (antigravity) first, then build+run probe.
Probe verifies partition op308+ownedBothDecodedBytes == op255 on every stamp.
Fixtures identical pattern to batch185 but titles bg308.
"""
import json, os, pathlib, subprocess, sys, urllib.request
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"

# 1. Assignment comment (AGENTS.md: post when starting an issue)
tok = os.environ.get("GH_TOKEN", "")
if tok:
    body = ("Batch 186 (#206): op 308 — background both-gated decoded bytes "
            "resolve in named document. antigravity assigned; continuing the "
            "both-gated family after batch 185 (op 307). Probe + RED judge "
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

# 2. Write probe C (transposed from probe-batch185, decoded charge)
probe = r'''// probe-batch186.c -- background BOTH-GATED DECODED BYTES discriminator (batch 186, #206)
// Predicted op308 = sum(dec_w*dec_h*4 for records dom_dense==NONE && nat!=0 && dec!=0)
// (ownerless + both-gated ONLY; NO failed/img_id terms) -- decoded-bytes twin of op255
// on the ownerless gate; partition vs owned-both-decbytes scan on op255 (total both
// decoded bytes 255), mirroring batch185 (bgbothNB 307 + owned scan == op254).
// Fixture: page <style> bg + 2 <img> (bg idx2); chrome <style> bg + 1 <img> (bg idx1).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-bg308</title><style>body{background-image:url(bg308.png)}</style></head><body><p id=pageone>hi</p><img src=page308.png><img src=page2-308.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-bg308</title><style>body{background-image:url(cbg308.png)}</style></head><body><p id=chromex>z</p><img src=chrome308.png></body></html>";
static uint64_t R(uint32_t op, uint32_t doc){ return hokka_doc_state_op(op,doc,0,0,0); }
static int bg_ownerless(uint32_t doc, uint32_t i){ return hokka_doc_state_op(118,doc,i,0,0)==4294967295ULL; }
static int nat_gated(uint32_t doc, uint32_t i){ return hokka_doc_state_op(113,doc,i,0,0)!=0 && hokka_doc_state_op(114,doc,i,0,0)!=0; }
static int dec_gated(uint32_t doc, uint32_t i){ return hokka_doc_state_op(115,doc,i,0,0)!=0 && hokka_doc_state_op(116,doc,i,0,0)!=0; }
static uint64_t bgbothdb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t ownbothdb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}
static void show(const char *tag){
  printf("%s\n", tag);
  for (uint32_t doc=0; doc<2; doc++){
    uint64_t bdb=bgbothdb(doc), odb=ownbothdb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu BOTHDB: bgbothDB=%llu ownbothDB=%llu part255=%s op255=%llu op308?=%llu op307=%llu op254=%llu op253=%llu op306=%llu op290=%llu op296=%llu op302=%llu op289=%llu op301=%llu 211=%llu 256=%llu\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)bdb,(unsigned long long)odb,
      bdb+odb==R(255,doc)?"OK":"MISMATCH",
      (unsigned long long)R(255,doc),(unsigned long long)R(308,doc),
      (unsigned long long)R(307,doc),(unsigned long long)R(254,doc),
      (unsigned long long)R(253,doc),(unsigned long long)R(306,doc),
      (unsigned long long)R(290,doc),(unsigned long long)R(296,doc),
      (unsigned long long)R(302,doc),(unsigned long long)R(289,doc),
      (unsigned long long)R(301,doc),(unsigned long long)R(211,doc),
      (unsigned long long)R(256,doc));
    uint64_t n=R(5,doc);
    for(uint64_t i=0;i<n && i<6;i++){
      printf("    rec%llu img=%llu nat=%llux%llu dec=%llux%llu failed=%llu dom_dense=%llu\n",
        (unsigned long long)i,(unsigned long long)hokka_doc_state_op(112,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(113,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(114,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(115,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(116,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(117,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(118,doc,(uint32_t)i,0,0));
    }
  }
}
static uint32_t dims_arg1(uint32_t idx, uint32_t failed){ return (failed?0x80000000u:0u)|(idx&0x7FFFFFFFu); }
static void stamp(uint32_t doc,uint32_t idx,uint32_t failed,uint32_t img_id,uint32_t nat_w,uint32_t nat_h,uint32_t dec_w,uint32_t dec_h){
  uint32_t arg2=(nat_w<<16)|nat_h; uint64_t arg_bytes=((uint64_t)img_id<<32)|((uint64_t)dec_w<<16)|dec_h;
  printf("imgop4 doc=%u idx=%u failed=%u img=%u nat=%ux%u dec=%ux%u ret=%llu\n",doc,idx,failed,img_id,nat_w,nat_h,dec_w,dec_h,
    (unsigned long long)hokka_image_op(4,doc,dims_arg1(idx,failed),arg2,arg_bytes));
}
int main(int argc,char**argv){
  goose_init(argc,argv);
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  (void)hokka_doc_select(DOC_CHROME); hokka_doc_reset(); (void)hokka_load_html(slice_of(kChrome),1024.0f);
  (void)hokka_doc_select(DOC_PAGE);
  show("after-loads:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-adopted-nat20x10-dec5x8:");
  stamp(DOC_PAGE,1,1, 9,5,5,3,7); show("after-page-rec1-owned-failed-img9-nat5x5-dec3x7:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,3); show("after-page-rec2-bg-failed-img0-nat9x1-dec2x3:");
  stamp(DOC_PAGE,1,1, 0,5,5,3,7); show("after-page-rec1-restamp-img0:");
  stamp(DOC_PAGE,2,0, 77,9,1,2,3); show("after-page-rec2-bg-adopted-img77:");
  stamp(DOC_PAGE,2,1, 0,9,1,0,3); show("after-page-rec2-bg-decw0-nat9x1:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,0); show("after-page-rec2-bg-dech0-nat9x1:");
  stamp(DOC_PAGE,2,1, 0,0,1,2,3); show("after-page-rec2-bg-natw0-dec2x3:");
  stamp(DOC_PAGE,2,1, 0,9,0,2,3); show("after-page-rec2-bg-nath0-dec2x3:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,3); show("after-page-rec2-bg-restored:");
  stamp(DOC_PAGE,0,1, 7,20,10,0,8); show("after-page-rec0-owned-decw0-nat20x10-dec0x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,0); show("after-page-rec0-owned-dech0-nat20x10-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-restored:");
  stamp(DOC_PAGE,0,1, 7,0,10,5,8); show("after-page-rec0-owned-natw0-nat0x10-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,0,5,8); show("after-page-rec0-owned-nath0-nat20x0-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-restored2:");
  stamp(DOC_CHROME,0,1, 11,4,4,2,6); stamp(DOC_CHROME,1,0, 0,6,3,2,1); show("after-chrome-rec0-failed-nat4x4-dec2x6+bg-nat6x3-dec2x1:");
  printf("life-reset page=%llu\n",(unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload:");
  printf("unknown op308=%llu farargs-page=%llu (expect 0 pre-fix)\n",(unsigned long long)hokka_doc_state_op(308,9u,0,0,0),(unsigned long long)hokka_doc_state_op(308,DOC_PAGE,4242u,7u,99ULL));
  return 0;
}
'''
(RAW / "probe-batch186.c").write_text(probe)

def pc_libs(*pkgs):
    r = subprocess.run(["pkg-config", "--libs", *pkgs], capture_output=True, text=True)
    return r.stdout.split() if r.returncode == 0 else []
libs = pc_libs("harfbuzz", "freetype2") + pc_libs("libpng") + pc_libs("libjpeg")
cmd = ["cc", "-O2", "-Wall", "-Wextra", "-Ibuild", "-Ihost", "-Icore",
       "docs/evidence/issue-206/raw/probe-batch186.c", "build/libhokka_core.a"] + libs + ["-lm", "-o", "build/probe-batch186"]
print("CC:", " ".join(cmd), flush=True)
r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
print(r.stdout); print(r.stderr, file=sys.stderr)
if r.returncode != 0:
    print("BUILD FAIL", r.returncode); sys.exit(r.returncode)
r = subprocess.run(["./build/probe-batch186", "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True, timeout=300)
log = (r.stdout or "") + (r.stderr or "")
(RAW / "probe-batch186.log").write_text(log)
mism = log.count("MISMATCH")
print(f"probe exit {r.returncode} MISMATCH={mism}")
# print the BOTHDB lines
for line in log.splitlines():
    if "BOTHDB" in line or "after-" in line or "unknown" in line:
        print(line)
