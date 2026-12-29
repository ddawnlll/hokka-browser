#!/usr/bin/env python3
"""Batch197 stage3: header rewrite for uownbothnb judge (op 319)."""
import pathlib
p = pathlib.Path("judges/multidoc/uownbothnb_route_doc_test.c")
s = p.read_text()
def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:180]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:140]
    s = s.replace(old, new, cnt)

rep("""// uownbothnb_route_doc_test.c — the per-document FAILED owned-image
//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 194)""",
"""// uownbothnb_route_doc_test.c — the per-document UNFAILED owned-image
//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 197)""")

rep("""//   #206 stage 1: op 233 (batch 112) weighs the FAILED records
//   at BOTH dims by natural bytes without the owner split,
//   op 310 (batch 188) weighs the owned records at BOTH dims
//   by natural bytes without the failed split, and op 315
//   (batch 193) counts the FAILED owned records at BOTH dims
//   without weighing them, but no aggregate weighs the FAILED
//   owned records at BOTH dims by natural bytes. A host
//   auditing failed element resources could not weigh how
//   many NATURAL BYTES of them stand fully sized without
//   per-record op-117/118 scans. This sum resolves
//   op 316 + unfailedOwnedBothNat == op 310 and op 316 +
//   op 313 == op 233 on EVERY stamp (pinned 100+0==100
//   beside op 310 at 100 / 0+800==800 / 100+800==900 at the
//   owned-failed stamp, 100+36==136 at the background stamp,
//   64+0==64 in chrome, and falls at the failed-owned
//   dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 restamps beside
//   op 297/op 303 — the gates below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 310 (batch 188) weighs the owned records
//   at BOTH dims by natural bytes without the failed split,
//   op 316 (batch 194) weighs the FAILED owned records at
//   BOTH dims by natural bytes, op 262 weighs the unfailed
//   records at BOTH dims by natural bytes without the owner
//   split, and op 318 (batch 196) counts the UNFAILED owned
//   records at BOTH dims without weighing them, but no
//   aggregate weighs the UNFAILED owned records at BOTH
//   dims by natural bytes. A host auditing live element
//   resources could not weigh how many NATURAL BYTES of
//   them stand fully sized and unfailed without per-record
//   op-117/118 scans. This sum resolves
//   op 319 + op 316 == op 310 and op 319 +
//   unfailedBgBothNat == op 262 on EVERY stamp (pinned
//   800+100==900 / 800+0==800 at the owned-failed stamp,
//   800+36==836 at the background-adopted stamp, 0+64==64 /
//   0+72==72 in chrome, and falls at the owned idx0 dec_w 0 /
//   dec_h 0 / nat_w 0 / nat_h 0 restamps beside op 297/op 303
//   — the gates below). Pure, keyed by nothing.""")

rep("""//       numeric op 316 -> the FAILED OWNED both-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (records with
//                         failed != 0 AND dom_dense !=
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         charging nat_w*nat_h*4 — NO
//                         img_id term — the natural-bytes
//                         twin of `failed_owned_both_image_count`
//                         op 315 on the charge, exactly as
//                         `failed_background_both_natural_image_bytes`
//                         op 313 twins `failed_background_both_image_count`
//                         op 312 on the charge and this sum
//                         twins op 233 on the owned gate;
//                         this sum partitions op 310 with the
//                         unfailed-owned scan and op 233
//                         with op 313)
//   Numeric op 316 is the next free slot after numeric op 315
//   (failed owned both-gated count, batch 193); numeric ops
//   0-315 keep their exact semantics.""",
"""//       numeric op 319 -> the UNFAILED OWNED both-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (records with
//                         failed == 0 AND dom_dense !=
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         charging nat_w*nat_h*4 — NO
//                         img_id term — the natural-bytes
//                         twin of `unfailed_owned_both_image_count`
//                         op 318 on the charge, exactly as
//                         `failed_owned_both_natural_image_bytes`
//                         op 316 twins `failed_owned_both_image_count`
//                         op 315 on the charge and this sum
//                         twins op 316 on the failed word —
//                         the unfailed-owned twin of op 310;
//                         this sum partitions op 310 with
//                         op 316 and op 262 with the
//                         unfailed-ownerless scan)
//   Numeric op 319 is the next free slot after numeric op 318
//   (unfailed owned both-gated count, batch 196); numeric ops
//   0-318 keep their exact semantics.""")

# companion list: append op318/319/316/262 mentions textually (keep short)
rep("op 315 failed owned both-gated count, op 233 failed both-gated",
    "op 315 failed owned both-gated count, op 316 failed owned both-gated natural bytes, op 317 failed owned both-gated decoded bytes, op 318 unfailed owned both-gated count, op 262 unfailed both-gated natural bytes, op 233 failed both-gated")

p.write_text(s)
print("stage3 ok")
