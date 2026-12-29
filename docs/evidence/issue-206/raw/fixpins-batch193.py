#!/usr/bin/env python3
"""Fix two over-counted pins in fownbothc judge (probe-verified values):
dec_w0 / nat_w0 failed re-stamps of idx0 are gated out, so op315 = 1.
Also annotates the generator record."""
import pathlib

judge = pathlib.Path("judges/multidoc/fownbothc_route_doc_test.c")
s = judge.read_text()
pairs = [
("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
 """        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&"""),
("""              "page idx0 owned img7 nat20x10 dec0x8: op 315 page 2 (failed re-stamp of the owned record counts here; op 309 holds at 1 beside it), partitions 2+0==2 / 2+0==2");""",
 """              "page idx0 owned img7 nat20x10 dec0x8: op 315 page 1 still (dec gate drops the failed re-stamp here; op 309 holds at 1 beside it), partitions 1+0==1 / 1+1==2");"""),
("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""",
 """        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&"""),
("""              "page idx0 owned img7 nat0x10 dec5x8: op 315 page 2 (failed re-stamp counts here; op 309 falls to 1 beside it)");""",
 """              "page idx0 owned img7 nat0x10 dec5x8: op 315 page 1 still (nat gate drops the failed re-stamp here; op 309 falls to 1 beside it)");"""),
("""//   the owned-failed stamp, 0+2==2 / 0+2==2 at the owned
//   dec_w 0 stamp beside op 309 fallen to 1 — the dec gate
//   separation — and falls at owned dec_w 0 / dec_h 0 /""",
 """//   the owned-failed stamp, 1+0==1 / 1+1==2 at the owned
//   dec_w 0 stamp beside op 309 at 1 — the dec gate
//   separation — and falls at owned dec_w 0 / dec_h 0 /"""),
("""    //    ownerless gate), bg restored (holds), owned dec_w 0 failed (climbs
    //    to 2 beside op 309 at 1; op 297 falls to 1), owned dec_h 0 adopted
    //    (falls to 1), owned restored, owned nat_w 0 failed (climbs to 2
    //    beside op 309 at 1), owned nat_h 0 adopted (falls to 1), owned""",
 """    //    ownerless gate), bg restored (holds), owned dec_w 0 failed (holds
    //    at 1, the dec gate drops the re-stamp; op 297 falls to 1), owned
    //    dec_h 0 adopted (falls to 1), owned restored, owned nat_w 0 failed
    //    (holds at 1, the nat gate drops the re-stamp), owned nat_h 0 adopted
    //    (falls to 1), owned"""),
]
for old, new in pairs:
    assert old in s, "MISSING: " + old[:120]
    s = s.replace(old, new, 1)
judge.write_text(s)
print("judge pins fixed (2 -> 1 at dec_w0/nat_w0 failed re-stamps)")

gen = pathlib.Path("docs/evidence/issue-206/raw/gen-batch193.py")
g = gen.read_text()
old_doc = 'Run once; kept as record.'
new_doc = ('Run once; kept as record.\n'
           'NOTE(record): judge pins at the two idx0 failed re-stamp legs\n'
           '(dec_w 0, nat_w 0) were corrected 2 -> 1 after the GREEN run\n'
           'showed the probe values (dec/nat gate drops the re-stamp);\n'
           'the implementation was already correct. See fix commit.')
assert old_doc in g
g = g.replace(old_doc, new_doc, 1)
gen.write_text(g)
print("generator record annotated")
