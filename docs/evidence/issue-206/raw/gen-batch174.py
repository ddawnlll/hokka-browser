#!/usr/bin/env python3
"""Generate bgdecdec judge (batch 174) from bgdecnat by twin-swap. Run once, then discarded logic kept in raw gen file."""
import pathlib
src = pathlib.Path("judges/multidoc/bgdecnat_route_doc_test.c").read_text()
s = src
# Header
s = s.replace(
"""// bgdecnat_route_doc_test.c — the per-document background-image
//            DECODED-GATED NATURAL BYTES resolve in the named document (batch 173)""",
"""// bgdecdec_route_doc_test.c — the per-document background-image
//            DECODED-GATED DECODED BYTES resolve in the named document (batch 174)""")
s = s.replace(
"""//   #206 stage 1: op 289 (batch 167) weighs ownerless records by
//   natural pixels with no dims gate and op 280 weighs every
//   record at decoded dims by natural pixels, but no aggregate
//   weighs the intersection: the ownerless records AT decoded
//   dims. A host auditing background resources could not weigh
//   how many natural bytes of them stand decoded without an
//   op-118 scan. This sum resolves op 295 + ownedDecGatedNatScan
//   == op 280 on EVERY stamp (pinned 36+900==936 page /
//   72+64==136 chrome; held at dec_w 0 and dec_h 0 where it
//   falls beside op 280, and at nat_w 0 where it charges its
//   zero term beside op 289 falling — the separations below).
//   Pure, keyed by nothing.""",
"""//   #206 stage 1: op 290 (batch 168) weighs ownerless records by
//   decoded pixels with no dims gate and op 281 weighs every
//   record at decoded dims by decoded pixels, but no aggregate
//   weighs the intersection: the ownerless records AT decoded
//   dims. A host auditing background resources could not weigh
//   how many decoded bytes of them stand decoded without an
//   op-118 scan. This sum resolves op 296 + ownedDecGatedDecScan
//   == op 281 on EVERY stamp (pinned 24+244==268 page /
//   8+48==56 chrome; held at dec_w 0 and dec_h 0 where it
//   falls beside op 281, and at nat_w 0 where it charges its
//   decoded term in full beside op 295 falling — the
//   separations below). Pure, keyed by nothing.""")
s = s.replace(
"""//       numeric op 295 -> the BACKGROUND decoded-gated NATURAL
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense == NONE_U32
//                         AND dec_w/dec_h both nonzero — NO
//                         failed term, NO img_id term, NO
//                         nat-nonzero terms — each charging
//                         nat_w*nat_h*4 — the natural-charge
//                         twin of `background_decoded_image_count`
//                         op 294 on the ownerless dec gate;
//                         this sum and the owned decoded-gated
//                         natural scan partition op 280)
//   Numeric op 295 is the next free slot after numeric op 294
//   (background decoded-gated count, batch 172); numeric ops
//   0-294 keep their exact semantics.""",
"""//       numeric op 296 -> the BACKGROUND decoded-gated DECODED
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense == NONE_U32
//                         AND dec_w/dec_h both nonzero — NO
//                         failed term, NO img_id term, NO
//                         nat terms — each charging
//                         dec_w*dec_h*4 — the decoded-charge
//                         twin of `background_decoded_natural_image_bytes`
//                         op 295 on the ownerless dec gate;
//                         this sum and the owned decoded-gated
//                         decoded scan partition op 281)
//   Numeric op 296 is the next free slot after numeric op 295
//   (background decoded-gated natural bytes, batch 173); numeric
//   ops 0-295 keep their exact semantics.""")
s = s.replace(
"""//   op 295 page/chrome figures, op 280 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 288
//   ownerless count, op 289 ownerless natural bytes, op 290
//   ownerless decoded bytes, op 291 owned count, op 292 owned
//   natural bytes, op 293 owned decoded bytes, op 294 ownerless
//   decoded-gated count, op 281 decoded-gated decoded bytes,
//   op 251 decoded-gated count, op 211 failed count, op 256
//   unfailed count), far-args identity, unknown-doc 0,
//   reset/reload lifecycle.""",
"""//   op 296 page/chrome figures, op 281 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 288
//   ownerless count, op 289 ownerless natural bytes, op 290
//   ownerless decoded bytes, op 291 owned count, op 292 owned
//   natural bytes, op 293 owned decoded bytes, op 294 ownerless
//   decoded-gated count, op 295 ownerless decoded-gated natural
//   bytes, op 280 decoded-gated natural bytes, op 251
//   decoded-gated count, op 211 failed count, op 256 unfailed
//   count), far-args identity, unknown-doc 0, reset/reload
//   lifecycle.""")
s = s.replace('#define DOC_IMAGE_BG_DEC_COUNT 294u\n',
              '#define DOC_IMAGE_BG_DEC_COUNT 294u\n#define DOC_IMAGE_BG_DEC_NAT_BYTES 295u\n')
s = s.replace("""// Batch-173 background decoded-gated natural bytes.
#define DOC_IMAGE_BG_DEC_NAT_BYTES 295u""",
"""// Batch-174 background decoded-gated decoded bytes.
#define DOC_IMAGE_BG_DEC_DEC_BYTES 296u""")
s = s.replace("probe-batch173.c", "probe-batch174.c")
s = s.replace("bg295", "bg296").replace("page295", "page296").replace("page2-295", "page2-296").replace("chrome295", "chrome296")
# scan helpers: natural -> decoded charge
s = s.replace("// Owned decoded-gated natural bytes by per-record scan — partition twin vs op 280.\nstatic uint64_t owned_dec_nat_scan",
              "// Owned decoded-gated decoded bytes by per-record scan — partition twin vs op 281.\nstatic uint64_t owned_dec_dec_scan")
s = s.replace("// Background decoded-gated natural bytes by per-record scan — cross-check of op 295.\nstatic uint64_t bg_dec_nat_scan",
              "// Background decoded-gated decoded bytes by per-record scan — cross-check of op 296.\nstatic uint64_t bg_dec_dec_scan")
s = s.replace("owned_dec_nat_scan", "owned_dec_dec_scan").replace("bg_dec_nat_scan", "bg_dec_dec_scan")
# scan bodies: swap NAT_W/NAT_H charge to DEC_W/DEC_H
s = s.replace("""            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;""",
"""            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;""")
# target op rename (longest first, after defines)
s = s.replace("DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE", "DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_PAGE")
s = s.replace("DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_CHROME", "DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_CHROME")
# partition parent 280 -> 281 in op reads (target section): DECGATED_NAT_BYTES reads for parent become DEC
s = s.replace("DOC_IMAGE_DECGATED_NAT_BYTES", "DOC_IMAGE_DECGATED_DEC_BYTES")
pathlib.Path("judges/multidoc/bgdecdec_route_doc_test.c").write_text(s)
print("written", len(s))
print("NAT_BYTES left:", s.count("NAT_BYTES"), "DEC_BYTES:", s.count("DEC_BYTES"))
print("295 refs:", s.count("295"), "296 refs:", s.count("296"))
