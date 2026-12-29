#!/usr/bin/env python3
"""Batch196 stage2: rewrite comments/messages of uownbothc judge from op317
failed-owned decoded-bytes to op318 unfailed-owned both-gated COUNT.
Target-value map (target op318 per stamp, from probe-batch196):
 fresh 0/0; adopted idx0 1; idx1 failed 1; bg failed 1; bg adopted 1;
 bg gates hold 1; idx0 decw0-failed 0, dech0-adopted 0, restored 1,
 natw0-failed 0, nath0-adopted 0, restored2 1; idx1 failed gates hold 1;
 chrome 0 (page 1). Partitions: op318+op315==op309 and
 op318+unfailedBgBothCnt==op261."""
import pathlib
p = pathlib.Path("judges/multidoc/uownbothc_route_doc_test.c")
s = p.read_text()
def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:140]
    s = s.replace(old, new, cnt)
def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    s = s.replace(old, new)

# ---- header ----
rep("""// fownbothdb_route_doc_test.c — the per-document FAILED owned-image
//            BOTH-GATED DECODED BYTES resolve in the named document (batch 195)""",
"""// uownbothc_route_doc_test.c — the per-document UNFAILED owned-image
//            BOTH-GATED COUNT resolve in the named document (batch 196)""")
rep("""//   #206 stage 1: op 234 (failed both-gated decoded bytes,
//   ungated by owner) and op 311 (batch 189) weigh the owned
//   records at BOTH dims by decoded bytes without the failed
//   split, op 316 (batch 194) weighs the FAILED owned records
//   at BOTH dims by natural bytes, but no aggregate weighs
//   the FAILED owned records at BOTH dims by decoded bytes.
//   A host auditing failed element resources could not weigh
//   how many DECODED BYTES of them stand fully sized without
//   per-record op-117/118 scans. This sum resolves
//   op 317 + unfailedOwnedBothDec == op 311 and op 317 +
//   op 314 == op 234 on EVERY stamp (pinned 84+160==244 /
//   84+0==84 at the owned-failed stamp, 84+24==108 /
//   84+24==108 at the background stamp, 48+0==48 in chrome,
//   and falls at the failed-owned dec_w 0 / dec_h 0 /
//   nat_w 0 / nat_h 0 restamps beside op 297/op 303 — the
//   gates below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 309 (batch 187) counts the owned records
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
//   keyed by nothing.""")
rep("""//       numeric op 317 -> the FAILED OWNED both-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         failed != 0 AND dom_dense !=
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         charging dec_w*dec_h*4 — NO
//                         img_id term — the decoded-bytes
//                         twin of `failed_owned_both_natural_image_bytes`
//                         op 316 on the charge, exactly as
//                         `failed_background_both_decoded_image_bytes`
//                         op 314 twins `failed_background_both_natural_image_bytes`
//                         op 313 on the charge and this sum
//                         twins op 234 on the owned gate;
//                         this sum partitions op 311 with the
//                         unfailed-owned scan and op 234
//                         with op 314)""",
"""//       numeric op 318 -> the UNFAILED OWNED both-gated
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
//                         unfailed-ownerless scan)""")
rep("""//   Numeric op 317 is the next free slot after numeric op 316
//   (failed owned both-gated natural bytes, batch 194); numeric ops
//   0-316 keep their exact semantics.""",
"""//   Numeric op 318 is the next free slot after numeric op 317
//   (failed owned both-gated decoded bytes, batch 195); numeric ops
//   0-317 keep their exact semantics.""")
repall("op 317", "op 318")
# companion list: add op 317/op 261/op 309 context if present patterns below handled specifically
rep("""op 311 owned both-gated decoded bytes, op 314 failed background both-gated decoded bytes, op 316 failed owned both-gated natural bytes, op 315 failed owned both-gated count, op 233 failed both-gated""",
"""op 309 owned both-gated count, op 315 failed owned both-gated count, op 317 failed owned both-gated decoded bytes, op 261 unfailed both-gated count, op 311 owned both-gated decoded bytes, op 314 failed background both-gated decoded bytes, op 316 failed owned both-gated natural bytes, op 233 failed both-gated""")

p.write_text(s)
print(f"stage2-header wrote {p} bytes={len(s)}")
