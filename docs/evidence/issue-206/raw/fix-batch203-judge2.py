#!/usr/bin/env python3
"""Phase2: headline figures 1->36 page / 72 chrome, oob pin 0/1->0/72,
reset chrome 1->72, header/message prose to natural-bytes. From probe-batch203."""
import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/ubgidbothnb_route_doc_test.c"
s = p.read_text()

# headline page adopted img77: ==1 page -> ==36 (2 occurrences in sec6)
# use targeted context replaces
def rep(old, new, cnt=None):
    global s
    c = s.count(old)
    assert c >= 1, f"missing {old[:80]!r}"
    if cnt is not None:
        assert c == cnt, f"{old[:60]!r} count {c} != {cnt}"
    s = s.replace(old, new); print(f"x{c}: {old.strip()[:70]!r}")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 77 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 77 &&""", 1)

rep("""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 2 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""", 1)

# chrome headline 1 -> 72
rep("""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&""", 1)

# chrome partition stanza: op275 chrome ==72 exists? current reads op277==1 renamed to NAT_BYTES==1 -> fix to 72
rep("hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&",
    "hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&", 1)

# sec8 oob: chrome_bg_id_both == 1 -> 72 ; section var names carry _nat_ already? names: page_bg_id_both_nat? check
s = s.replace("chrome_bg_id_both_nat == 1", "chrome_bg_id_both_nat == 72")
s = s.replace("chrome_bg_id_both == 1", "chrome_bg_id_both == 72")
s = s.replace("op 325 ignores arg1/arg2/arg_bytes (0/1)", "op 325 ignores arg1/arg2/arg_bytes (0/72)")

# sec9 reset: chrome ==1 -> 72 (two places)
rep("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&",
    "hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&", 1)
rep("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&",
    "hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&", 1)
s = s.replace("chrome 1 still", "chrome 72 still")

# header prose: count -> natural bytes, partition op277->op275
s = s.replace("unfailedbgidbothc_route_doc_test.c — the per-document UNFAILED\n//            background image IMG_ID+BOTH-GATED COUNT resolves in the",
              "ubgidbothnb_route_doc_test.c — the per-document UNFAILED\n//            background image IMG_ID+BOTH-GATED NATURAL BYTES\n//            resolves in the")
s = s.replace("op 277 counts the unfailed adopted records at BOTH dims\n//   without the owner split, op 306 counts the background",
              "op 322 weighs the unfailed ownerless records at BOTH dims\n//   by natural bytes without the img_id split, op 276 weighs\n//   the unfailed adopted records at BOTH dims by decoded bytes\n//   without the owner split, op 306 counts the background")
s = s.replace("op 324 + (unfailed owned\n//   img_id+both-gated scan) == op 277 on EVERY stamp (pinned\n//   0+0==0 fresh, 0+1==1 at the owned stamps, 1+1==2 with the\n//   background record adopted at img_id 77, 0+1==1 with the",
              "op 325 + (unfailed owned\n//   img_id+both-gated natural scan) == op 275 on EVERY stamp\n//   (pinned 0+0==0 fresh, 0+800==800 at the owned stamps,\n//   36+800==836 with the background record adopted at img_id 77,\n//   0+800==800 with the")
s = s.replace("drops it here while op 321 still counts it — 1+0==1 in\n//   chrome with the background record adopted at img_id 5).",
              "weighs it here while op 322 still weighs it — 72+0==72 in\n//   chrome with the background record adopted at img_id 5).")
s = s.replace("//   op 325 also sits inside op 321 (every counted record is an\n//   unfailed background both-gated record): pinned 1<=1 at the\n//   background-adopted stamp, 0<=1 at the img_id-0 stamp. Pure,",
              "//   op 325 also sits inside op 322 (every weighed record is an\n//   unfailed background both-gated record): pinned 36<=36 at the\n//   background-adopted stamp, 0<=36 at the img_id-0 stamp. Pure,")
s = s.replace("//       numeric op 325 -> the UNFAILED background img_id+both-gated\n//                         COUNT of the document `doc_id` names\n//                         (records with failed == 0 AND\n//                         dom_dense == NONE_U32 AND img_id != 0\n//                         AND nat_w/nat_h AND dec_w/dec_h all\n//                         nonzero, each counting 1 — the count\n//                         twin of op 321 (batch 199) on the\n//                         img_id term; this count twins\n//                         `unfailed_id_nat_dec_image_count`\n//                         op 277 (batch 155) on the owner gate;\n//                         this count partitions op 277 with\n//                         the unfailed owned img_id+both-gated\n//                         scan)",
              "//       numeric op 325 -> the UNFAILED background img_id+both-gated\n//                         NATURAL BYTES of the document `doc_id` names\n//                         (nat_w*nat_h*4 over records with failed == 0\n//                         AND dom_dense == NONE_U32 AND img_id != 0\n//                         AND nat_w/nat_h AND dec_w/dec_h all\n//                         nonzero — the natural-bytes twin of\n//                         op 324 (batch 202) on the charge; this sum\n//                         twins `unfailed_background_both_natural_\n//                         image_bytes` op 322 (batch 200) on the\n//                         img_id term and\n//                         `unfailed_id_nat_dec_natural_image_bytes`\n//                         op 275 (batch 154) on the owner gate;\n//                         this sum partitions op 275 with the\n//                         unfailed owned img_id+both-gated scan)")
s = s.replace("//   Numeric op 325 is the next free slot after numeric op 323\n//   (unfailed background both-gated decoded bytes, batch 201);\n//   numeric ops 0-323 keep their exact semantics.",
              "//   Numeric op 325 is the next free slot after numeric op 324\n//   (unfailed background img_id+both-gated count, batch 202);\n//   numeric ops 0-324 keep their exact semantics.")
p.write_text(s)
print("phase2 done")
