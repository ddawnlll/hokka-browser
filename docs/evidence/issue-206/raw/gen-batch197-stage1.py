#!/usr/bin/env python3
"""Batch197 stage1: transpose fownbothnb judge (op 316 FAILED owned both natural
bytes) -> uownbothnb (op 319 UNFAILED owned both-gated NATURAL BYTES).
Token/define/fixture/scan-name swaps only; numeric expectations retargeted in
stage2 by probe-batch197 values. Probe-verified (0 MISMATCH):
op319+op316==op310 and op319+unfailedBgBothNat==op262 on every stamp.
Fresh cores page 1589 / chrome 1494 (same 319 titles)."""
import pathlib

src = pathlib.Path("judges/multidoc/fownbothnb_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/uownbothnb_route_doc_test.c")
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

repall("fownbothnb_route_doc_test.c", "uownbothnb_route_doc_test.c")
repall("probe-batch194", "probe-batch197")
for a, b in [("cbg316.png", "cbg319.png"), ("page-bg316", "page-bg319"),
             ("chrome-bg316", "chrome-bg319"), ("bg316.png", "bg319.png"),
             ("page2-316.png", "page2-319.png"), ("page316.png", "page319.png"),
             ("chrome316.png", "chrome319.png")]:
    repall(a, b)

# scan fns: target scan = unfailed scan body; partition scans swap roles
repall("unfailed_owned_both_nat_scan", "@@@USCAN@@@")
repall("failed_owned_both_nat_scan", "@@@FSCAN@@@")
repall("failed_bg_both_nat_scan", "@@@BSCAN@@@")
s = s.replace("@@@FSCAN@@@", "unfailed_owned_both_nat_scan")
s = s.replace("@@@USCAN@@@", "failed_owned_both_nat_scan")
s = s.replace("@@@BSCAN@@@", "unfailed_bg_both_nat_scan")

# scan bodies flip failed word: unfailed_owned (was failed_owned body after swap? no:
# renaming only; bodies keep their conditions, now under swapped names)
# After name swap: function named unfailed_owned_both_nat_scan has body failed!=0 (wrong).
# Fix by swapping the two scan DEFINITION bodies wholesale below via signatures comments.
# Simpler: flip conditions per function by anchored replacements.
rep("""// Failed owned both-gated natural bytes by per-record scan — cross-check of op 316.
static uint64_t unfailed_owned_both_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&""",
"""// Unfailed owned both-gated natural bytes by per-record scan — cross-check of op 319.
static uint64_t unfailed_owned_both_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&""")
rep("""// Unfailed owned both-gated natural bytes by per-record scan — partition twin
// vs op 310 (op 316 + this scan == op 310).
static uint64_t failed_owned_both_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&""",
"""// Failed owned both-gated natural bytes by per-record scan — partition twin
// vs op 310 (op 319 + this scan == op 310).
static uint64_t failed_owned_both_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&""")
rep("""// Failed background both-gated natural bytes by per-record scan — partition twin
// vs op 233 (op 316 + this scan == op 233; the scan is op 313's gate).
static uint64_t unfailed_bg_both_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&""",
"""// Unfailed background both-gated natural bytes by per-record scan — partition twin
// vs op 262 (op 319 + this scan == op 262).
static uint64_t unfailed_bg_both_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&""")

# header WHY/WHAT rewritten in stage3; here token swaps for target op
repall("DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES", "DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES")
rep("""#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u""",
"""#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u
#define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 262u""")
rep("""// Batch-194 failed owned both-gated natural bytes.
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES 316u""",
"""// Batch-194 failed owned both-gated natural bytes (op 316, partition twin).
#define DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES 316u

// Batch-196 unfailed owned both-gated count (op 318, count twin).
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT 318u

// Batch-197 unfailed owned both-gated natural bytes.
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES 319u""")

dst.write_text(s)
print("wrote", dst, len(s))
