#!/usr/bin/env python3
"""Batch196: transpose fownbothdb judge (op 317 failed owned both decoded bytes)
-> uownbothc (op 318 UNFAILED owned both-gated COUNT). Probe-verified
(probe-batch196.log, 0 MISMATCH): uownC+op315==op309 and uownC+unfbgC==op261
on every stamp. Target values: fresh 0/0, page idx0 adopted 1, idx0 dec/nat
zero restamps 0, idx1 failed gates hold 1, chrome owned-failed 0.
Run once; kept as record."""
import pathlib

src = pathlib.Path("judges/multidoc/fownbothdb_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/uownbothc_route_doc_test.c")
s = src.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:140]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    s = s.replace(old, new)

# ---- fixtures 317 -> 318 ----
for a, b in [("cbg317.png", "cbg318.png"), ("page-bg317", "page-bg318"),
             ("bg317.png", "bg318.png"), ("page317.png", "page318.png"),
             ("page2-317.png", "page2-318.png"),
             ("chrome-bg317", "chrome-bg318"),
             ("chrome317.png", "chrome317.png"),
             ("probe-batch195", "probe-batch196")]:
    if a != b:
        repall(a, b)

# ---- token swaps (order matters) ----
repall("DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES", "@@@TGT@@@")
# scan fn names (unfailed name contains failed_ as substring — longest first)
repall("unfailed_owned_both_dec_scan", "@@@USCAN@@@")
repall("failed_owned_both_dec_scan", "@@@FSCAN@@@")
repall("failed_bg_both_dec_scan", "@@@BSCAN@@@")
s = s.replace("@@@FSCAN@@@", "unfailed_owned_both_cnt_scan")
s = s.replace("@@@USCAN@@@", "failed_owned_both_cnt_scan")
s = s.replace("@@@BSCAN@@@", "unfailed_bg_both_cnt_scan")
s = s.replace("@@@TGT@@@", "DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT")

# ---- add op 261 define (partition parent), retarget define ----
rep("""#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u
#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u""",
"""#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u
#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u
#define DOC_IMAGE_UNFAILED_BOTH_COUNT 261u""")
rep("""// Batch-195 failed owned both-gated decoded bytes.
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT 317u""",
"""// Batch-195 failed owned both-gated decoded bytes (op 317, count twin).
#define DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES 317u

// Batch-196 unfailed owned both-gated count.
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT 318u""")

# ---- scan bodies: counts (b+=1), drop dec_bytes_of usage and helper ----
rep("""// Failed owned both-gated decoded bytes by per-record scan — cross-check of op 317.
static uint64_t unfailed_owned_both_cnt_scan(uint32_t doc_id) {""",
"""// Unfailed owned both-gated count by per-record scan — cross-check of op 318.
static uint64_t unfailed_owned_both_cnt_scan(uint32_t doc_id) {""")
# first scan was failed_owned (failed!=0) -> now unfailed cnt scan: flip condition, count
rep("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += dec_bytes_of(doc_id, (uint32_t)i);
        }""",
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }""")
# second scan was unfailed_owned (failed==0, owned) -> now failed_owned cnt: flip, count
rep("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += dec_bytes_of(doc_id, (uint32_t)i);
        }""",
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }""")
# third scan was failed_bg -> now unfailed_bg cnt: flip condition, count
rep("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += dec_bytes_of(doc_id, (uint32_t)i);
        }""",
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }""")
rep("""// Unfailed owned both-gated decoded bytes by per-record scan — partition twin
// vs op 311 (op 317 + this scan == op 311).""",
"""// Failed owned both-gated count by per-record scan — partition twin
// vs op 309 (op 318 + this scan == op 309; the scan is op 315's gate).""")
rep("""// Failed background both-gated decoded bytes by per-record scan — partition twin
// vs op 234 (op 317 + this scan == op 234; the scan is op 314's gate).""",
"""// Unfailed background both-gated count by per-record scan — partition twin
// vs op 261 (op 318 + this scan == op 261).""")
# drop now-unused dec_bytes_of helper
rep("""static uint64_t dec_bytes_of(uint32_t doc_id, uint32_t i) {
    return hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, i, 0, 0) *
           hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, i, 0, 0) * 4ULL;
}

""", "")

# ---- partition parent swaps in assertion bodies ----
# op318 + failedOwnedBothCnt == op309 (was: op317 + unfailedOwnedBothDec == op311)
repall("hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)",
       "hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0)")
repall("hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)",
       "hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0)")
# op318 + unfailedBgBothCnt == op261 (was: op317 + failedBgBothDec == op234)
repall("""unfailed_bg_both_cnt_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)""",
"""unfailed_bg_both_cnt_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0)""")
repall("""unfailed_bg_both_cnt_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)""",
"""unfailed_bg_both_cnt_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0)""")

# ---- target golden values 84/48/0 -> counts 1/1(no, chrome 0)/... per stamp ----
# Step1/2 fresh target==0 stays. Step3 adopted: 0 -> 1 (page) only.
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
# Steps 4,5,6(char1) holds at 84 -> 1
repall("DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 84",
       "DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1")
# Step6 idx1 failed dec/nat zero restamps: target==0 stays 0 already.
# Step7 chrome + lifecycle (2): == 48 -> 0 everywhere for chrome
repall("DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 48",
       "DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0")
# far-args captures
rep("check(page_bg_both == 84 && chrome_bg_both == 48 &&",
    "check(page_bg_both == 1 && chrome_bg_both == 0 &&")
# lifecycle page==0 / chrome==48 already handled by repall above (3 occurrences
# included both lifecycle checks); nothing further needed here.

dst.write_text(s)
print(f"stage1 wrote {dst} bytes={len(s)}")
