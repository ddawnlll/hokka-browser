#!/usr/bin/env python3
"""Batch199 stage2: fix scan placeholders, add failed_bg scan, retarget
numeric op321 expectations to probe-batch199 values. Probe (0 MISMATCH):
fresh 0/0, owned-adopted ubg 0, owned-failed ubg 0, bg-failed ubg 0,
bg-adopted ubg 1 (op306 1, op261 2), bg dec/nat zero restamps ubg 0,
bg restored-failed ubg 0, owned zero restamps ubg 0, chrome bg ubg 1,
reset 0, reload 0. Partitions: op321+op312==op306, op321+op318==op261."""
import pathlib

p = pathlib.Path("judges/multidoc/ubgbothc_route_doc_test.c")
s = p.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:220]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:160]
    s = s.replace(old, new, cnt)

# 1. Fix placeholders left by stage1 (scan definitions).
rep("static uint64_t @@@UOSCAN@@@(uint32_t doc_id)", "static uint64_t unfailed_owned_both_cnt_scan(uint32_t doc_id)")
rep("static uint64_t @@@FOSCAN@@@(uint32_t doc_id)", "static uint64_t failed_owned_both_cnt_scan(uint32_t doc_id)")
# All call sites were also replaced with placeholders; restore them.
s = s.replace("@@@UOSCAN@@@", "unfailed_owned_both_cnt_scan")
s = s.replace("@@@FOSCAN@@@", "failed_owned_both_cnt_scan")

# 2. Add failed_bg_both_cnt_scan after unfailed_bg scan definition.
old_tail = """// Unfailed background both-gated count by per-record scan — cross-check of op 321.
// (also partition twin vs op 261: op 321 + op 318 == op 261).
"""
assert old_tail in s
# insert failed scan before int main
rep("\nint main(int argc, char **argv) {",
"""\n// Failed background both-gated count by per-record scan — partition twin
// vs op 306 (op 321 + this scan == op 306; the scan is op 312's gate).
static uint64_t failed_bg_both_cnt_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

int main(int argc, char **argv) {""")

p.write_text(s)
print("stage2a ok", len(s))
