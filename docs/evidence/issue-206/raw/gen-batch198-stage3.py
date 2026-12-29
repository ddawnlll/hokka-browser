#!/usr/bin/env python3
"""Batch198 stage3: header rewrite for uownbothdb judge (op 320)."""
import pathlib
p = pathlib.Path("judges/multidoc/uownbothdb_route_doc_test.c")
s = p.read_text()
def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:180]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:140]
    s = s.replace(old, new, cnt)

rep("""// uownbothdb_route_doc_test.c — the per-document FAILED owned-image
//            BOTH-GATED DECODED BYTES resolve in the named document (batch 195)""",
"""// uownbothdb_route_doc_test.c — the per-document UNFAILED owned-image
//            BOTH-GATED DECODED BYTES resolve in the named document (batch 198)""")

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
"""//   #206 stage 1: op 311 (batch 189) weighs the owned records
//   at BOTH dims by decoded bytes without the failed split,
//   op 317 (batch 195) weighs the FAILED owned records at
//   BOTH dims by decoded bytes, op 263 weighs the unfailed
//   records at BOTH dims by decoded bytes without the owner
//   split, and op 319 (batch 197) weighs the UNFAILED owned
//   records at BOTH dims by natural bytes, but no aggregate
//   weighs the UNFAILED owned records at BOTH dims by decoded
//   bytes. A host auditing live element resources could not
//   weigh how many DECODED BYTES of them stand fully sized
//   and unfailed without per-record op-117/118 scans. This
//   sum resolves op 320 + op 317 == op 311 and op 320 +
//   unfailedBgBothDec == op 263 on EVERY stamp (pinned
//   160+84==244 / 160+0==160 at the owned-failed stamp,
//   160+24==184 at the background-adopted stamp, 0+48==48 /
//   0+8==8 in chrome, and falls at the owned idx0 dec_w 0 /
//   dec_h 0 / nat_w 0 / nat_h 0 restamps beside op 297/op 303
//   — the gates below). Pure, keyed by nothing.""")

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
//                         with op 314)
//   Numeric op 317 is the next free slot after numeric op 316
//   (failed owned both-gated natural bytes, batch 194); numeric ops
//   0-316 keep their exact semantics.""",
"""//       numeric op 320 -> the UNFAILED OWNED both-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         failed == 0 AND dom_dense !=
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         charging dec_w*dec_h*4 — NO
//                         img_id term — the decoded-bytes
//                         twin of `unfailed_owned_both_natural_image_bytes`
//                         op 319 on the charge, exactly as
//                         `failed_owned_both_decoded_image_bytes`
//                         op 317 twins `failed_owned_both_natural_image_bytes`
//                         op 316 on the charge and this sum
//                         twins op 317 on the failed word —
//                         the unfailed-owned twin of op 311;
//                         this sum partitions op 311 with
//                         op 317 and op 263 with the
//                         unfailed-ownerless scan)
//   Numeric op 320 is the next free slot after numeric op 319
//   (unfailed owned both-gated natural bytes, batch 197); numeric ops
//   0-319 keep their exact semantics.""")

# companion list: append op318/319/317/263 mentions textually (keep short)
rep("op 316 failed owned both-gated natural bytes, op 315 failed owned both-gated count, op 233 failed both-gated",
    "op 316 failed owned both-gated natural bytes, op 315 failed owned both-gated count, op 317 failed owned both-gated decoded bytes, op 318 unfailed owned both-gated count, op 319 unfailed owned both-gated natural bytes, op 263 unfailed both-gated decoded bytes, op 233 failed both-gated")

p.write_text(s)
print("stage3 ok")
