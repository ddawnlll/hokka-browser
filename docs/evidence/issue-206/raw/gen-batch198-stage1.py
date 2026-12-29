#!/usr/bin/env python3
"""Batch198 stage1: transpose fownbothdb judge (op 317 FAILED owned both decoded
bytes) -> uownbothdb (op 320 UNFAILED owned both-gated DECODED BYTES).
Token/define/fixture/scan-name swaps only; numeric expectations retargeted in
stage2 by probe-batch198 values. Probe-verified (0 MISMATCH):
op320+op317==op311 and op320+unfailedBgBothDec==op263 on every stamp.
Fresh cores page 1589 / chrome 1494 (same 320 titles)."""
import pathlib

src = pathlib.Path("judges/multidoc/fownbothdb_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/uownbothdb_route_doc_test.c")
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

repall("fownbothdb_route_doc_test.c", "uownbothdb_route_doc_test.c")
repall("probe-batch195", "probe-batch198")
for a, b in [("cbg317.png", "cbg320.png"), ("page-bg317", "page-bg320"),
             ("chrome-bg317", "chrome-bg320"), ("bg317.png", "bg320.png"),
             ("page2-317.png", "page2-320.png"), ("page317.png", "page320.png"),
             ("chrome317.png", "chrome320.png")]:
    repall(a, b)

# scan fns: target scan = unfailed scan body; partition scans swap roles
repall("unfailed_owned_both_dec_scan", "@@@USCAN@@@")
repall("failed_owned_both_dec_scan", "@@@FSCAN@@@")
repall("failed_bg_both_dec_scan", "@@@BSCAN@@@")
s = s.replace("@@@FSCAN@@@", "unfailed_owned_both_dec_scan")
s = s.replace("@@@USCAN@@@", "failed_owned_both_dec_scan")
s = s.replace("@@@BSCAN@@@", "unfailed_bg_both_dec_scan")

# After name swap: function named unfailed_owned_both_dec_scan has body failed!=0 (wrong).
# Fix by swapping the two scan DEFINITION bodies wholesale below via signatures comments.
rep("""// Failed owned both-gated decoded bytes by per-record scan — cross-check of op 317.
static uint64_t unfailed_owned_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&""",
"""// Unfailed owned both-gated decoded bytes by per-record scan — cross-check of op 320.
static uint64_t unfailed_owned_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&""")
rep("""// Unfailed owned both-gated decoded bytes by per-record scan — partition twin
// vs op 311 (op 317 + this scan == op 311).
static uint64_t failed_owned_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&""",
"""// Failed owned both-gated decoded bytes by per-record scan — partition twin
// vs op 311 (op 320 + this scan == op 311).
static uint64_t failed_owned_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&""")
rep("""// Failed background both-gated decoded bytes by per-record scan — partition twin
// vs op 234 (op 317 + this scan == op 234; the scan is op 314's gate).
static uint64_t unfailed_bg_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&""",
"""// Unfailed background both-gated decoded bytes by per-record scan — partition twin
// vs op 263 (op 320 + this scan == op 263).
static uint64_t unfailed_bg_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&""")

# header WHY/WHAT rewritten in stage3; here token swaps for target op
repall("DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES", "DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES")
rep("""#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u""",
"""#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u
#define DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES 263u""")
rep("""// Batch-195 failed owned both-gated decoded bytes.
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES 317u""",
"""// Batch-195 failed owned both-gated decoded bytes (op 317, partition twin).
#define DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES 317u

// Batch-197 unfailed owned both-gated natural bytes (op 319, charge twin).
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES 319u

// Batch-198 unfailed owned both-gated decoded bytes.
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES 320u""")

dst.write_text(s)
print("wrote", dst, len(s))
