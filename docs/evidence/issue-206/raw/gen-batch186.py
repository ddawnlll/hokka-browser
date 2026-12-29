#!/usr/bin/env python3
"""Batch186: transpose bgbothnb (op 307 natural bytes) judge -> bgbothdb (op 308 decoded bytes).

Op 308 = background both-gated DECODED bytes:
  sum(dec_w*dec_h*4 for records dom_dense==NONE && nat!=0 && dec!=0);
decoded-bytes twin of op 255 on the ownerless gate. Partitions op 255
with owned-both-decoded-bytes scan, mirroring batch 185 (op307 + owned
scan == op254). Probe-verified (probe-batch186.log, 0 MISMATCH):
  fresh 0+0==0; owned adopted 0 (op255=160); owned failed 0 (op255=244);
  bg stamp-failed 24+244==268 (op255=268, op307=36, op306=1, op302=24,
  op296=24, op290=24); bg dec_w0/dec_h0: 0+244==244 beside op301=36;
  bg nat_w0/nat_h0: 0 beside op296/op290 holding 24 (nat separation);
  owned dec_w0/dec_h0/nat_w0/nat_h0: 24 held beside op255 falling to 108;
  chrome bg 8+48==56 (op255=56, op307=72).
Run once; kept in raw as the generation record.
"""
import pathlib

src = pathlib.Path("judges/multidoc/bgbothnb_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/bgbothdb_route_doc_test.c")
s = src.read_text()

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

# ---- identifiers: target NAT_BYTES(307) -> DEC_BYTES(308); keep 307 companion define ----
repall("DOC_IMAGE_BG_BOTH_NAT_BYTES", "DOC_IMAGE_BG_BOTH_DEC_BYTES")
rep("owned_both_nat_bytes_scan", "owned_both_dec_bytes_scan")
repall("owned_both_nat_bytes_scan", "owned_both_dec_bytes_scan")
repall("bg_both_nat_bytes_scan", "bg_both_dec_bytes_scan")
# define restore: "#define DOC_IMAGE_BG_BOTH_DEC_BYTES 307u" came from the 307 define
rep("#define DOC_IMAGE_BG_BOTH_DEC_BYTES 307u",
    "#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u\n\n// Batch-186 background both-gated decoded bytes.\n#define DOC_IMAGE_BG_BOTH_DEC_BYTES 308u")
# scan bodies: natural charge -> decoded charge (exactly the two scan functions)
n = repall("sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *\n"
           "                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;",
           "sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *\n"
           "                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;")
assert n == 2, n
rep("// Owned both-gated natural bytes by per-record scan — partition twin vs op 254.",
    "// Owned both-gated decoded bytes by per-record scan — partition twin vs op 255.")
rep("// Background both-gated natural bytes by per-record scan — cross-check of op 307.",
    "// Background both-gated decoded bytes by per-record scan — cross-check of op 308.")

# ---- fixtures / titles: 307 -> 308 (fixture tokens only) ----
for a, b in [("cbg307.png", "cbg308.png"), ("page-bg307", "page-bg308"),
             ("bg307.png", "bg308.png"), ("page307.png", "page308.png"),
             ("page2-307.png", "page2-308.png"),
             ("chrome-bg307", "chrome-bg308"),
             ("chrome307.png", "chrome308.png")]:
    repall(a, b)
repall("probe-batch185", "probe-batch186")

# ---- target expected values: page 36 -> 24, chrome 72 -> 8 ----
c1 = repall("DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36",
            "DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24")
c2 = repall("DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72",
            "DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8")
rep("page_bg_both == 36 && chrome_bg_both == 72", "page_bg_both == 24 && chrome_bg_both == 8")
print("page36->24:", c1, "chrome72->8:", c2)

# ---- partitions vs op255: scan RHS values ----
for a, b in [("owned_both_dec_bytes_scan(DOC_PAGE) == 800", "owned_both_dec_bytes_scan(DOC_PAGE) == 160"),
             ("owned_both_dec_bytes_scan(DOC_PAGE) == 900", "owned_both_dec_bytes_scan(DOC_PAGE) == 244"),
             ("owned_both_dec_bytes_scan(DOC_PAGE) == 936", "owned_both_dec_bytes_scan(DOC_PAGE) == 268"),
             ("owned_both_dec_bytes_scan(DOC_PAGE) == 136", "owned_both_dec_bytes_scan(DOC_PAGE) == 108"),
             ("owned_both_dec_bytes_scan(DOC_CHROME) == 136", "owned_both_dec_bytes_scan(DOC_CHROME) == 56")]:
    assert a in s, "MISSING partition: " + a
    s = s.replace(a, b)
# partition RHS op254 -> op255 (leg1 + leg5 two-line form)
n = s.count("owned_both_dec_bytes_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&")
assert n >= 1, n
s = s.replace("owned_both_dec_bytes_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&",
              "owned_both_dec_bytes_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&")
print("partition RHS op254->op255:", n)

# ---- op number in prose: op 307 -> op 308 (all remaining are target mentions) ----
repall("op 307", "op 308")
# header title / batch
rep("bgbothnb_route_doc_test.c — the per-document background-image\n//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 185)",
    "bgbothdb_route_doc_test.c — the per-document background-image\n//            BOTH-GATED DECODED BYTES resolve in the named document (batch 186)")

# WHY block rewrite (target sentences)
rep("""//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) with no dims gate, op 306 (batch 184)
//   counts the ownerless records at BOTH dims and op 254 weighs
//   every record at both dims without the owner split, but no
//   aggregate weighs the ownerless records at both dims by
//   natural pixels. A host auditing background resources could
//   not weigh how many natural bytes of them stand fully sized
//   without an op-118 scan. This sum resolves
//   op 308 + ownedBothGatedNaturalBytes == op 254 on EVERY
//   stamp (pinned 36+900==936 page / 72+64==136 chrome; it falls
//   at bg dec_w 0 / dec_h 0 beside op 254 while op 301 holds
//   at 36 — the both-gate separation — and at bg nat_w 0 /
//   nat_h 0 beside op 289 charging a zero term; held at owned
//   dec/nat stamps beside op 254 falling — the separations
//   below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) with no dims gate, op 307 (batch 185)
//   weighs the ownerless records at BOTH dims by natural pixels
//   and op 255 weighs every record at both dims at decoded dims
//   without the owner split, but no aggregate weighs the
//   ownerless records at both dims by DECODED pixels. A host
//   auditing background resources could not weigh how many
//   decoded bytes of them stand fully sized without an op-118
//   scan. This sum resolves
//   op 308 + ownedBothGatedDecodedBytes == op 255 on EVERY
//   stamp (pinned 24+244==268 page / 8+48==56 chrome; it falls
//   at bg dec_w 0 / dec_h 0 beside op 255 while op 301 holds
//   at 36 — the both-gate separation — and at bg nat_w 0 /
//   nat_h 0 beside op 296 holding at 24 — the nat separation;
//   held at owned dec/nat stamps beside op 255 falling — the
//   separations below). Pure, keyed by nothing.""")

# WHAT op description rewrite
rep("""//       numeric op 308 -> the BACKGROUND both-gated NATURAL
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense == NONE_U32
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO failed term, NO img_id
//                         term — each charging nat_w*nat_h*4 —
//                         the both-gated natural-bytes twin of
//                         `total_both_natural_image_bytes`
//                         op 254 on the ownerless gate; this
//                         sum and the owned both-gated scan
//                         partition op 254)
//   Numeric op 308 is the next free slot after numeric op 306
//   (background both-gated count, batch 184); numeric ops
//   0-306 keep their exact semantics.""",
"""//       numeric op 308 -> the BACKGROUND both-gated DECODED
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense == NONE_U32
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO failed term, NO img_id
//                         term — each charging dec_w*dec_h*4 —
//                         the both-gated decoded-bytes twin of
//                         `total_both_decoded_image_bytes`
//                         op 255 on the ownerless gate; this
//                         sum and the owned both-gated scan
//                         partition op 255)
//   Numeric op 308 is the next free slot after numeric op 307
//   (background both-gated natural bytes, batch 185); numeric
//   ops 0-307 keep their exact semantics.""")

rep("""//   then requires, from EITHER selection, on every stamp:
//   op 308 page/chrome figures, op 254 read as the partition
//   parent, op 253/op 255 read as the both-gated count and
//   decoded-charge twins,""",
"""//   then requires, from EITHER selection, on every stamp:
//   op 308 page/chrome figures, op 255 read as the partition
//   parent, op 253/op 254/op 307 read as the both-gated count
//   and natural-charge twins,""")

# companion list: append op 307 both-gated natural bytes after op 306 mention
rep("""//   gated decoded bytes, op 306 ownerless both-gated count,""",
"""//   gated decoded bytes, op 306 ownerless both-gated count,
//   op 307 ownerless both-gated natural bytes,""")

# ---- message-string value fixes (prose only; checks above are authoritative) ----
for a, b in [
    ("partition 0+800==800", "partition 0+160==160"),
    ("partition 0+900==900", "partition 0+244==244"),
    ("partition 36+900==936", "partition 24+244==268"),
    ("partition 36+100==136", "partition 24+84==108"),
    ("partition 72+64==136 chrome / 36+900==936 page", "partition 8+48==56 chrome / 24+244==268 page"),
    ("op 308 ignores arg1/arg2/arg_bytes (36/72)", "op 308 ignores arg1/arg2/arg_bytes (24/8)"),
]:
    if a in s:
        s = s.replace(a, b)
    else:
        print("note: prose pattern absent:", a)

# leg comments with old values
rep("    // 1. Fresh loads: op 308 0/0 (no record at both dims), op 254 0/0,",
    "    // 1. Fresh loads: op 308 0/0 (no record at both dims), op 255 0/0,")
rep("    // 3. Owned adopted stamp: op 308 holds 0, op 254 climbs to 800.",
    "    // 3. Owned adopted stamp: op 308 holds 0, op 255 climbs to 160.")
rep("    // 4. Owned failed stamp: op 308 holds 0, op 254 climbs to 900 (NO failed term on parent).",
    "    // 4. Owned failed stamp: op 308 holds 0, op 255 climbs to 244 (NO failed term on parent).")
rep("""    // 5. Background stamp (failed, img 0): op 308 climbs to 36 (NO failed term
    //    here), op 254 to 936, op 306/289/290/294/295/296/300/301 climb beside it.""",
"""    // 5. Background stamp (failed, img 0): op 308 climbs to 24 (NO failed term
    //    here), op 255 to 268, op 307/306/289/290/294/295/296/300/301 climb beside it.""")
rep("""    // 6. Pinning restamps: owned img0 (holds 36), bg adopted img77 (holds 36),
    //    bg dec_w 0 (falls to 0 beside op 254; op 301 holds at 36 — both-gate
    //    separation, op 306 falls to 0), bg dec_h 0 (holds 0), bg nat_w 0
    //    (holds 0 beside op 294 holding at 1; op 289 charges a zero term),
    //    bg nat_h 0 (holds 0), bg restored (36), owned dec_w 0 (holds 36
    //    beside op 254 falling to 136; op 297 falls to 1), owned dec_h 0
    //    (holds), owned restored, owned nat_w 0 (holds 36 beside op 254
    //    falling to 136), owned nat_h 0 (holds), owned restored.""",
"""    // 6. Pinning restamps: owned img0 (holds 24), bg adopted img77 (holds 24),
    //    bg dec_w 0 (falls to 0 beside op 255; op 301 holds at 36 — both-gate
    //    separation, op 306 falls to 0), bg dec_h 0 (holds 0), bg nat_w 0
    //    (holds 0 beside op 296 holding at 24), bg nat_h 0 (holds 0),
    //    bg restored (24), owned dec_w 0 (holds 24 beside op 255 falling
    //    to 108; op 297 falls to 1), owned dec_h 0 (holds), owned restored,
    //    owned nat_w 0 (holds 24 beside op 255 falling to 108), owned
    //    nat_h 0 (holds), owned restored.""")

# ---- companion pins: op 307 (natural twin) + decoded-gated decoded sums ----
# Leg 1: pin op 307 fresh 0 beside op 308.
rep("""              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&""")
# Leg 5: pin op 307=36, op 290=24, op 296=24, op 302=24 beside op 308=24.
rep("""              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""")
# Leg 6.5 (bg nat_w 0): op 290/op 296 hold at 24 while op 308 falls (nat separation).
rep("""              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&""")
# Leg 7: pin op 307 chrome 72.
rep("""              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&""")

dst.write_text(s)
print("wrote", dst)
print("BG_BOTH_DEC_BYTES refs:", s.count("DOC_IMAGE_BG_BOTH_DEC_BYTES"))
print("BG_BOTH_NAT_BYTES refs:", s.count("DOC_IMAGE_BG_BOTH_NAT_BYTES"))
print("stale 'op 307 page 36' strings:", s.count("op 307 page 36"))
print("stale owned_both_nat refs:", s.count("owned_both_nat"))
print("stale bg307 refs:", s.count("307.png"), s.count("bg307"))
