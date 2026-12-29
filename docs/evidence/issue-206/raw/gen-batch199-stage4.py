#!/usr/bin/env python3
"""Batch199 stage4: rewrite header WHY/WHAT + labels in ubgbothc judge.
Header mirrors batch-196 header transposed to background gate; labels
carry probe-batch199 op321 values (bg-adopted 1, chrome 1, far 0/1)."""
import pathlib

p = pathlib.Path("judges/multidoc/ubgbothc_route_doc_test.c")
s = p.read_text()
def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:260]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:180]
    s = s.replace(old, new, cnt)

rep("""// ubgbothc_route_doc_test.c — the per-document UNFAILED owned-image
//            BOTH-GATED COUNT resolve in the named document (batch 196)""",
"""// ubgbothc_route_doc_test.c — the per-document UNFAILED background-image
//            BOTH-GATED COUNT resolve in the named document (batch 199)""")
rep("""//   #206 stage 1: op 309 (batch 187) counts the owned records
//   at BOTH dims without the failed split, op 315 (batch 193)
//   counts the FAILED owned records at BOTH dims, and op 261
//   counts the unfailed records at BOTH dims without the owner
//   split, but no aggregate counts the UNFAILED owned records
//   at BOTH dims. A host auditing live element resources could
//   not count how many of them stand fully sized and unfailed
//   without per-record op-117/118 scans. This count resolves
//   op 318 + op 315 == op 309 and op 318 +
//   unfailedBgBothCnt == op 261 on EVERY stamp (pinned
//   1+1==2 at the owned-failed stamp, 1+0==1 at the
//   background stamp, 0+1==1 in chrome, and falls at the
//   owned idx0 dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed
//   restamps beside op 297/op 303 — the gates below). Pure,
//   keyed by nothing.""",
"""//   #206 stage 1: op 306 (batch 184) counts the background records
//   at BOTH dims without the failed split, op 312 (batch 190)
//   counts the FAILED background records at BOTH dims, op 261
//   counts the unfailed records at BOTH dims without the owner
//   split, and op 318 (batch 196) counts the unfailed OWNED
//   records at BOTH dims, but no aggregate counts the UNFAILED
//   background records at BOTH dims. A host auditing live
//   element resources could not count how many of them stand
//   fully sized and unfailed without per-record op-117/118
//   scans. This count resolves op 321 + op 312 == op 306 and
//   op 321 + op 318 == op 261 on EVERY stamp (pinned 0+0==0
//   fresh and at the owned stamps, 0+1==1 at the background-
//   failed stamp, 1+0==1 at the background-adopted stamp with
//   1+1==2 vs op 261, 1+0==1 in chrome, and falls at the bg
//   idx2 dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed restamps
//   beside op 300/op 294 — the gates below). Pure, keyed by
//   nothing.""")
rep("""//       numeric op 318 -> the UNFAILED OWNED both-gated
//                         COUNT of the document
//                         `doc_id` names (records with
//                         failed == 0 AND dom_dense !=
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero — NO
//                         img_id term — the unfailed-owned
//                         count twin of `owned_both_image_count`
//                         op 309 on the failed word, exactly as
//                         `failed_owned_both_image_count` op 315
//                         twins op 309 on the failed word and
//                         this count twins op 315 on the failed
//                         word; this count partitions op 309
//                         with op 315 and op 261 with the
//                         unfailed-ownerless scan)
//   Numeric op 318 is the next free slot after numeric op 317
//   (failed owned both-gated decoded bytes, batch 195); numeric ops
//   0-317 keep their exact semantics.""",
"""//       numeric op 321 -> the UNFAILED background both-gated
//                         COUNT of the document
//                         `doc_id` names (records with
//                         failed == 0 AND dom_dense ==
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero — NO
//                         img_id term — the unfailed-background
//                         count twin of `background_both_image_count`
//                         op 306 on the failed word, exactly as
//                         `failed_background_both_image_count` op 312
//                         twins op 306 on the failed word and
//                         this count twins `unfailed_owned_both_image_count`
//                         op 318 (batch 196) on the owner gate;
//                         this count partitions op 306 with op 312
//                         and op 261 with op 318)
//   Numeric op 321 is the next free slot after numeric op 320
//   (unfailed owned both-gated decoded bytes, batch 198); numeric ops
//   0-320 keep their exact semantics.""")
rep("""//   op 251 decoded-gated count, op 280 decoded-gated natural
//   bytes, op 281 decoded-gated decoded bytes, op 309 owned both-gated count, op 310 owned both-gated natural bytes, op 306 background both-gated count, op 307 background both-gated natural bytes, op 312 failed background both-gated count, op 313 failed background both-gated natural bytes, op 309 owned both-gated count, op 315 failed owned both-gated count, op 317 failed owned both-gated decoded bytes, op 261 unfailed both-gated count, op 311 owned both-gated decoded bytes, op 314 failed background both-gated decoded bytes, op 316 failed owned both-gated natural bytes, op 233 failed both-gated
//   natural bytes, op 234 failed both-gated decoded bytes, op 232 failed both-gated count, op 211
//   failed count, op 256 unfailed count), far-args identity,""",
"""//   op 251 decoded-gated count, op 280 decoded-gated natural
//   bytes, op 281 decoded-gated decoded bytes, op 309 owned both-gated count, op 310 owned both-gated natural bytes, op 306 background both-gated count, op 307 background both-gated natural bytes, op 312 failed background both-gated count, op 313 failed background both-gated natural bytes, op 309 owned both-gated count, op 315 failed owned both-gated count, op 317 failed owned both-gated decoded bytes, op 261 unfailed both-gated count, op 311 owned both-gated decoded bytes, op 314 failed background both-gated decoded bytes, op 316 failed owned both-gated natural bytes, op 233 failed both-gated
//   natural bytes, op 234 failed both-gated decoded bytes, op 232 failed both-gated count, op 211
//   failed count, op 256 unfailed count, op 318 unfailed owned both-gated count, op 319 unfailed owned both-gated natural bytes, op 320 unfailed owned both-gated decoded bytes), far-args identity,""")
# companion list: append op318/319/320 mentions is descriptive only; keep pins in code.

# scan comment above unfailed_owned scan stays (partition scan). Fix failed_bg scan comment already ok.

# ---- labels ----
pairs = [
 ('    // 3. Owned adopted stamp: op 318 climbs to 1, op 253 climbs to 1.',
  '    // 3. Owned adopted stamp: op 321 holds at 0 (owned), op 253 climbs to 1, op 318 to 1.'),
 ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 318 page 1 (unfailed owned record counts here; op 315 holds at 0), op 253 pinned 1, partitions 1+0==1 / 1+0==1"',
  '"page idx0 owned adopted img7 nat20x10 dec5x8: op 321 page 0 still (owned record never counts here; op 318 counts 1), op 253 pinned 1, partitions 0+0==0 / 0+1==1"'),
 ('    // 4. Owned failed stamp: op 318 holds at 1, op 253 climbs to 2 (NO failed term on parent).',
  '    // 4. Owned failed stamp: op 321 holds at 0, op 253 climbs to 2.'),
 ('"page idx1 owned failed img9 nat5x5 dec3x7: op 318 page 1 still (failed owned record never counts here; op 309 holds at 2, op 315 counts 1, op 317 weighs 84), op 253 pinned 2, op 211 pinned 1, partitions 1+1==2 / 1+0==1"',
  '"page idx1 owned failed img9 nat5x5 dec3x7: op 321 page 0 still (owned records never count here; op 318 holds at 1, op 309 holds at 2, op 315 counts 1), op 253 pinned 2, op 211 pinned 1, partitions 0+0==0 / 0+1==1"'),
 ('''    // 5. Background stamp (failed, img 0): op 318 holds at 1 (ownerless record
    //    never weighs here), op 253 to 3, op 289/290/294/295/296/300 climb beside it.''',
  '''    // 5. Background stamp (failed, img 0): op 321 holds at 0 (failed word
    //    drops it here), op 253 to 3, op 312 counts 1 beside it.'''),
 ('"page idx2 bg failed img0 nat9x1 dec2x3: op 318 page 1 still (ownerless record never counts here), op 253 pinned 3, partitions 1+1==2 / 1+0==1"',
  '"page idx2 bg failed img0 nat9x1 dec2x3: op 321 page 0 still (failed gate drops the bg record here; op 312 counts 1), op 253 pinned 3, partitions 0+1==1 / 0+1==1"'),
 ('"page idx1 restamped img0: op 318 page 1 still (img_id stamps move nothing here), partition 1+1==2"',
  '"page idx1 restamped img0: op 321 page 0 still (img_id stamps move nothing here), partitions 0+0==0 / 0+1==1"'),
 ('"page idx2 bg adopted img77 not-failed: op 318 page 1 still (bg stamp moves nothing here; op 309 holds at 2), partitions 1+1==2 / 1+1==2"',
  '"page idx2 bg adopted img77 not-failed: op 321 page 1 (unfailed bg record counts here; op 312 falls to 0, op 318 holds at 1), partitions 1+0==1 / 1+1==2"'),
 ('"page idx2 bg failed img0 nat9x1 dec0x3: op 318 page 1 still (ownerless record never counts here; op 300 holds at 1 beside it, op 294 falls), partition 1+1==2"',
  '"page idx2 bg failed img0 nat9x1 dec0x3: op 321 page 0 (dec gate drops the failed re-stamp here; op 300 holds at 1 beside it, op 294 falls), partitions 0+0==0 / 0+1==1"'),
 ('"page idx2 bg failed img0 nat9x1 dec2x0: op 318 page 1 still (ownerless record never counts here; op 300 holds at 1)"',
  '"page idx2 bg failed img0 nat9x1 dec2x0: op 321 page 0 still (dec_h gate drops the failed re-stamp here; op 300 holds at 1)"'),
 ('"page idx2 bg failed img0 nat0x1 dec2x3: op 318 page 1 still (ownerless record never counts here; op 288 holds at 1, op 294 holds at 1), partition 1+1==2"',
  '"page idx2 bg failed img0 nat0x1 dec2x3: op 321 page 0 still (nat gate drops the failed re-stamp here; op 288 holds at 1, op 294 holds at 1), partitions 0+0==0 / 0+1==1"'),
 ('"page idx2 bg failed img0 nat9x0 dec2x3: op 318 page 1 still (ownerless record never counts here)"',
  '"page idx2 bg failed img0 nat9x0 dec2x3: op 321 page 0 still (nat_h gate drops the failed re-stamp here)"'),
 ('"page idx2 bg restored nat9x1 dec2x3: op 318 page 1 still, op 289 pinned 36"',
  '"page idx2 bg restored nat9x1 dec2x3: op 321 page 0 still (failed stamp stands), op 289 pinned 36, partitions 0+1==1 / 0+1==1"'),
 ('"page idx0 owned img7 nat20x10 dec0x8: op 318 page 0 (dec gate drops the failed re-stamp here; op 309 falls to 1 beside it; op 317 holds at 84), partitions 0+1==1 / 0+0==0"',
  '"page idx0 owned img7 nat20x10 dec0x8: op 321 page 0 still (owned stamps move nothing here; op 318 falls to 0, op 309 falls to 1), partitions 0+1==1 / 0+0==0"'),
 ('"page idx0 owned img7 nat20x10 dec5x0: op 318 page 0 still (adopted re-stamp drops the owned record here; op 309 holds at 1)"',
  '"page idx0 owned img7 nat20x10 dec5x0: op 321 page 0 still (owned stamps move nothing here; op 309 holds at 1)"'),
 ('"page idx0 owned restored nat20x10 dec5x8: op 318 page 1 restored (unfailed owned record counts here)"',
  '"page idx0 owned restored nat20x10 dec5x8: op 321 page 0 still (owned restored counts in op 318, not here)"'),
 ('"page idx0 owned img7 nat0x10 dec5x8: op 318 page 0 (nat gate drops the failed re-stamp here; op 309 falls to 1 beside it)"',
  '"page idx0 owned img7 nat0x10 dec5x8: op 321 page 0 still (owned stamps move nothing here; op 309 falls to 1 beside it)"'),
 ('"page idx0 owned img7 nat20x0 dec5x8: op 318 page 0 still (adopted re-stamp drops the owned record here; op 309 holds at 1)"',
  '"page idx0 owned img7 nat20x0 dec5x8: op 321 page 0 still (owned stamps move nothing here; op 309 holds at 1)"'),
 ('"page idx0 owned restored2 nat20x10 dec5x8: op 318 page 1 restored, op 253 pinned 3"',
  '"page idx0 owned restored2 nat20x10 dec5x8: op 321 page 0 still, op 253 pinned 3"'),
 ('"page idx1 owned failed img9 nat5x5 dec0x7: op 318 page 1 still (dec gate drops the failed record itself, which never counted here; op 304 holds at 900 beside it), partitions 1+0==1 / 1+0==1"',
  '"page idx1 owned failed img9 nat5x5 dec0x7: op 321 page 0 still (owned stamps move nothing here; op 304 holds at 900 beside it), partitions 0+1==1 / 0+1==1"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x0: op 318 page 1 still (dec_h gate drops the failed record itself; op 304 holds at 900)"',
  '"page idx1 owned failed img9 nat5x5 dec3x0: op 321 page 0 still (owned stamps move nothing here; op 304 holds at 900)"'),
 ('"page idx1 owned failed restored nat5x5 dec3x7: op 318 page 1 still, partition 1+1==2"',
  '"page idx1 owned failed restored nat5x5 dec3x7: op 321 page 0 still, partitions 0+1==1 / 0+1==1"'),
 ('"page idx1 owned failed img9 nat0x5 dec3x7: op 318 page 1 still (nat gate drops the failed record itself), partitions 1+0==1 / 1+0==1"',
  '"page idx1 owned failed img9 nat0x5 dec3x7: op 321 page 0 still (owned stamps move nothing here), partitions 0+1==1 / 0+1==1"'),
 ('"page idx1 owned failed img9 nat5x0 dec3x7: op 318 page 1 still (nat_h gate drops the failed record itself)"',
  '"page idx1 owned failed img9 nat5x0 dec3x7: op 321 page 0 still (owned stamps move nothing here)"'),
 ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 318 page 1 still, partitions 1+1==2 / 1+0==1"',
  '"page idx1 owned failed restored2 nat5x5 dec3x7: op 321 page 0 still, partitions 0+1==1 / 0+1==1"'),
 ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 318 chrome 0 (failed owned record never counts here; op 309 holds at 1, op 315 counts 1, op 317 weighs 48) / page 1 still, partitions 0+1==1 / 0+1==1 chrome"',
  '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 321 chrome 1 (unfailed bg record counts here; op 318 chrome 0, op 309 holds at 1, op 315 counts 1), op 321 page 0 still, partitions 1+0==1 / 1+0==1 chrome"'),
 ('"out-of-range stamp moves nothing; op 318 ignores arg1/arg2/arg_bytes (1/0); unknown doc answers 0"',
  '"out-of-range stamp moves nothing; op 321 ignores arg1/arg2/arg_bytes (0/1); unknown doc answers 0"'),
 ('"page reset: op 318 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"',
  '"page reset: op 321 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32"'),
 ('"page reload: op 318 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0"',
  '"page reload: op 321 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0"'),
 ('"pure-read control: repeated op 318 reads move nothing"',
  '"pure-read control: repeated op 321 reads move nothing"'),
 ('"fresh loads: op 309 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partitions 0+0==0 / 0+0==0"',
  '"fresh loads: op 321 page 0 / chrome 0 (no both dims yet), op 306 pinned 0/0, op 318 pinned 0/0, partitions 0+0==0 / 0+0==0 and 0+0==0"'),
]
for old, new in pairs:
    rep(old, new)

# Block 6 header comment
rep("""    // 6. Pinning restamps: owned img0 (holds at 1), bg adopted img77 (holds
    //    at 1), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 1 — the
    //    ownerless gate), bg restored (holds), owned idx0 dec_w 0 failed
    //    (falls to 0, the dec gate drops the re-stamp; op 297 falls to 1),
    //    owned dec_h 0 adopted (holds), owned restored, owned nat_w 0 failed
    //    (holds, the nat gate drops the re-stamp), owned nat_h 0 adopted
    //    (holds), owned restored, then the failed-owned idx1 dec/nat zero
    //    restamps (fall to 0 — the gates drop the record itself) + restores.""",
"""    // 6. Pinning restamps: owned img0 (holds at 0), bg adopted img77 (climbs
    //    to 1 — the unfailed bg record counts here; op 312 falls to 0),
    //    bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed (fall to 0 — the
    //    gates drop the re-stamp), bg restored-failed (holds at 0), owned
    //    idx0 dec/nat zero restamps (hold at 0 — owned stamps move nothing
    //    here; op 318 falls to 0 beside it), owned restores (hold), then
    //    the failed-owned idx1 dec/nat zero restamps (hold) + restores.""")

# Fresh block partition: ensure op261 line present (transform 1 gave op321+op318==op261
# only where the source had op321+scan==op261; fresh block had op309-partition ->
# now op306-partition; add op261 check by extending fresh check)
rep(f"""              hokka_doc_state_op({T.__class__.__name__}, DOC_PAGE, 0, 0, 0)""",
    f"""              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0)""") if False else None

p.write_text(s)
print("stage4 labels/header ok")
