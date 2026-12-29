#!/usr/bin/env python3
"""Append chrome-adopted leg + prose swaps to generated fbgbothidnb judge.
Run AFTER fix-gen-batch209.py. Figures: probe-batch209.log chrome adopted
img5 -> op331 0, op228 64, op325 72."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/fbgbothidnb_route_doc_test.c"
s = p.read_text()

def rep(old, new):
    global s
    assert s.count(old) == 1, (old[:90], s.count(old))
    s = s.replace(old, new)

anchor = '''        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) ==
                  failed_bg_id_both_nat_scan(DOC_CHROME),
              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
    }
'''
adopted_leg = '''        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) ==
                  failed_bg_id_both_nat_scan(DOC_CHROME),
              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
        stamp_image(DOC_CHROME, 1, 0, 5, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) +
                  failed_owned_id_both_nat_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) ==
                  failed_bg_id_both_nat_scan(DOC_CHROME),
              "chrome idx1 bg adopted img5 nat6x3 dec2x1: op 331 chrome 0 (failed gate holds the bg record out here; op 325 weighs 72, op 313 falls to 0), op 330 chrome 0, partition 0+64==64 chrome");
    }
'''
rep(anchor, adopted_leg)

prose_pairs = [
 ('"fresh loads: op 330 page 0 / chrome 0 (no both dims yet), op 227 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"',
  '"fresh loads: op 331 page 0 / chrome 0 (no both dims yet), op 228 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"'),
 ('"op 330 identical from chrome selection (fresh figures)"',
  '"op 331 identical from chrome selection (fresh figures)"'),
 ('"op 330 identical from page selection (selection-independent)"',
  '"op 331 identical from page selection (selection-independent)"'),
 ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 330 page 0 still (owned record never weighs here; op 227 holds at 0), op 253 pinned 1, partition 0+0==0"',
  '"page idx0 owned adopted img7 nat20x10 dec5x8: op 331 page 0 still (owned record never weighs here; op 228 holds at 0), op 253 pinned 1, partition 0+0==0"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x7: op 330 page 0 still (failed owned record never weighs here; op 227 counts 1, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0+1==1"',
  '"page idx1 owned failed img9 nat5x5 dec3x7: op 331 page 0 still (failed owned record never weighs here; op 228 weighs 100, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0+100==100"'),
 ('"page idx2 bg failed img0 nat9x1 dec2x3: op 330 page 0 still (img_id gate drops the bg record here while op 312 counts 1; op 227 holds at 1), op 253 pinned 3, partition 0+1==1"',
  '"page idx2 bg failed img0 nat9x1 dec2x3: op 331 page 0 still (img_id gate drops the bg record here while op 313 weighs 36; op 228 holds at 100), op 253 pinned 3, partition 0+100==100"'),
 ('"page idx2 bg adopted img77 not-failed: op 330 page 0 still (failed gate holds the bg record out here; op 312 falls to 0, op 324 counts 1), partition 0+1==1"',
  '"page idx2 bg adopted img77 not-failed: op 331 page 0 still (failed gate holds the bg record out here; op 313 falls to 0, op 325 weighs 36), partition 0+100==100"'),
 ('"page idx2 bg adopted img0 not-failed: op 330 page 0 still (failed gate holds the bg record out here while op 321 still counts 1; op 227 holds at 1), partition 0+1==1"',
  '"page idx2 bg adopted img0 not-failed: op 331 page 0 still (failed gate holds the bg record out here while op 321 still counts 1; op 228 holds at 100), partition 0+100==100"'),
 ('"page idx2 bg adopted img77 again: op 330 page 0 still (failed gate holds the bg record out here; op 324 counts 1, op 312 falls to 0), partition 0+1==1"',
  '"page idx2 bg adopted img77 again: op 331 page 0 still (failed gate holds the bg record out here; op 325 weighs 36, op 313 falls to 0), partition 0+100==100"'),
 ('"page idx2 bg failed img77: op 330 page 1 (failed bg record with img_id weighs here; op 312 counts 1, op 227 counts 2), partition 1+1==2"',
  '"page idx2 bg failed img77: op 331 page 36 (failed bg record with img_id weighs here by natural bytes; op 313 weighs 36, op 330 counts 1, op 228 weighs 136), partition 36+100==136"'),
 ('"page idx2 bg failed img0 nat9x1 dec2x3 (img_id gate re-pin): op 330 page 0 still (img_id gate drops the bg record here while op 312 still counts 1; op 227 counts 1), partition 0+1==1"',
  '"page idx2 bg failed img0 nat9x1 dec2x3 (img_id gate re-pin): op 331 page 0 still (img_id gate drops the bg record here while op 313 still weighs 36; op 228 weighs 100), partition 0+100==100"'),
 ('"page idx2 bg restored-failed nat9x1 dec2x3: op 330 page 0 still (img_id gate holds the bg record out here; op 312 back to 1, op 289 pinned 36), partition 0+1==1"',
  '"page idx2 bg restored-failed nat9x1 dec2x3: op 331 page 0 still (img_id gate holds the bg record out here; op 313 back to 36, op 289 pinned 36), partition 0+100==100"'),
 ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img5 nat6x3 dec2x1: op 330 chrome 0 (failed gate holds the bg record out here; op 227 chrome 1 owned-side, op 324 counts 1), op 330 page 0 still, partition 0+1==1 chrome"',
  '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 331 chrome 72 (failed bg record with img_id weighs here by natural bytes; op 313 chrome 72, op 330 chrome 1, op 228 chrome 136), op 331 page 0 still, partition 72+64==136 chrome"'),
 ('"out-of-range stamp moves nothing; op 330 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0"',
  '"out-of-range stamp moves nothing; op 331 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0"'),
 ('"page reset: op 330 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"',
  '"page reset: op 331 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"'),
 ('"page reload: op 330 page 0 restored (records re-registered unstamped at load), partition 0+0==0"',
  '"page reload: op 331 page 0 restored (records re-registered unstamped at load), partition 0+0==0"'),
 ('"pure-read control: repeated op 330 reads move nothing"',
  '"pure-read control: repeated op 331 reads move nothing"'),
]
for a, b in prose_pairs:
    rep(a, b)

s = s.replace("op 330 page 0 still (bg zero-dec stamp", "op 331 page 0 still (bg zero-dec stamp")
s = s.replace("op 330 page 0 still (bg dec_h zero stamp", "op 331 page 0 still (bg dec_h zero stamp")
s = s.replace("op 330 page 0 still (bg nat zero stamp", "op 331 page 0 still (bg nat zero stamp")
s = s.replace("op 330 page 0 still (bg nat_h zero stamp", "op 331 page 0 still (bg nat_h zero stamp")
s = s.replace("op 330 page 0 still (owned stamps move nothing here; op 227 holds at 1 beside it)",
              "op 331 page 0 still (owned stamps move nothing here; op 228 holds at 100 beside it)")
s = s.replace("op 330 page 0 still (owned stamps move nothing here)", "op 331 page 0 still (owned stamps move nothing here)")
s = s.replace("op 330 page 0 still (owned restored moves nothing here)", "op 331 page 0 still (owned restored moves nothing here)")
s = s.replace("op 330 page 0 still (owned stamps move nothing here; op 227 falls to 0 beside it)",
              "op 331 page 0 still (owned stamps move nothing here; op 228 falls to 0 beside it)")
s = s.replace('"page idx1 owned failed restored nat5x5 dec3x7: op 330 page 0 still, partition 0+1==1"',
              '"page idx1 owned failed restored nat5x5 dec3x7: op 331 page 0 still, partition 0+100==100"')
s = s.replace('"page idx1 owned failed restored2 nat5x5 dec3x7: op 330 page 0 still, partition 0+1==1"',
              '"page idx1 owned failed restored2 nat5x5 dec3x7: op 331 page 0 still, partition 0+100==100"')
s = s.replace("// 1. Fresh loads: op 330 0/0 (no record at both dims), op 227 0/0,",
              "// 1. Fresh loads: op 331 0/0 (no record at both dims), op 228 0/0,")
s = s.replace("// 3. Owned adopted stamp: op 330 holds at 0 (owned),",
              "// 3. Owned adopted stamp: op 331 holds at 0 (owned),")
s = s.replace("//    op 253 to 1, op 227 holds at 0 (no failed adopted",
              "//    op 253 to 1, op 228 holds at 0 (no failed adopted")
s = s.replace("// 4. Owned failed stamp: op 330 holds at 0, op 253 climbs to 2,",
              "// 4. Owned failed stamp: op 331 holds at 0, op 253 climbs to 2,")
s = s.replace("//    op 227 counts the failed twin at 1.",
              "//    op 228 weighs the failed twin at 100.")
s = s.replace("// 5. Background stamp (failed, img 0): op 330 holds at 0 (failed",
              "// 5. Background stamp (failed, img 0): op 331 holds at 0 (failed")
s = s.replace("// 6. Pinning restamps: bg adopted img77 (op 330 holds at 0 —",
              "// 6. Pinning restamps: bg adopted img77 (op 331 holds at 0 —")
s = s.replace("//    (op 330 chrome 0 — the failed gate; op 324 counts 1).",
              "//    (op 331 chrome 72 at bg failed, then 0 adopted; op 325 weighs 72 adopted).")
s = s.replace("//    (op 330 page 0 / chrome 0).", "//    (op 331 page 0 / chrome 0).")
s = s.replace("//    fresh (op 330 page 0 -> 0 -> 0).", "//    fresh (op 331 page 0 -> 0 -> 0).")
s = s.replace("// 10. Pure-read control (op 330 reads move nothing).",
              "// 10. Pure-read control (op 331 reads move nothing).")
p.write_text(s)
print("fixed judge; len", len(s), "op330 strings left:", s.count("op 330"))
