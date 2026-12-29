#!/usr/bin/env python3
"""Fix judge228 v2: inside-parent legs. The gen sweep renamed BG_NAT_BYTES(289)
-> BG_DEC_BYTES(290) EVERYWHERE, including literal companion pins of op289
(36/72 nat) -- those must stay op289 ==36/==72 (they are not inside-parent <=
legs; the <= legs legitimately become op290). Restore the three literal pins
by unique context, and fix their check texts (op 289 pinned 36 stays correct).
Also chrome leg: second BG_DEC_BYTES ==8 is the true op290 pin (was BG_NAT
==72 in 227 alongside... verify: 227 chrome had BG_NAT==72 only; the ==8 leg
in 228 came from sweep? No -- 227 line 926 had BG_DEC==8 already (op290).
So 228 chrome needs BOTH: op289==72 (restored) and op290==8 (existing)."""
import pathlib
p = pathlib.Path("judges/multidoc/fbgiddecb_route_doc_test.c")
s = p.read_text()
fixes = [
 ("hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==\n                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE) &&\n                hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==\n                  failed_bg_id_nogate_dec_scan(DOC_PAGE) &&\n              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD",
  "hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==\n                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE) &&\n                hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==\n                  failed_bg_id_nogate_dec_scan(DOC_PAGE) &&\n              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD"),
 ("hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936",
  "hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936"),
 ("hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&",
  "hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&"),
]
for a, b in fixes:
    n = s.count(a)
    print("fix count", n, a[:70].replace("\n", " "))
    assert n == 1
    s = s.replace(a, b)
p.write_text(s)
print("op289 literal pins restored:", s.count("DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36"),
      s.count("DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72"))
print("op290 pin:", s.count("DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8"))
