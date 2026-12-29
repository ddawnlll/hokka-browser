#!/usr/bin/env python3
"""Fix batch203 judge (transposed from batch202) to natural-bytes
semantics per probe-batch203.log: headline 36/72, partition vs op275,
inside op322, companion op324 pinned. Asserts every replacement."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/ubgidbothnb_route_doc_test.c"
s = p.read_text()
def rep(old, new, nmin=1):
    global s
    c = s.count(old)
    assert c >= nmin, f"missing {old[:70]!r} count={c}"
    s = s.replace(old, new)
    print(f"rep x{c}: {old.strip()[:60]!r}")

# --- defines: add op322/op324 companions ---
rep("#define DOC_IMAGE_UNFAILED_BG_BOTH_COUNT 321u",
    "#define DOC_IMAGE_UNFAILED_BG_BOTH_COUNT 321u\n"
    "// Batch-200 unfailed background both-gated natural bytes (op 322, inside parent).\n"
    "#define DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES 322u\n"
    "// Batch-202 unfailed background img_id+both-gated count (op 324, count twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT 324u")

# --- scans: count -> natural bytes ---
rep("static uint64_t unfailed_bg_id_both_nat_cnt_scan(uint32_t doc_id) {",
    "static uint64_t unfailed_bg_id_both_nat_scan(uint32_t doc_id) {")
rep("static uint64_t unfailed_owned_id_both_cnt_scan(uint32_t doc_id) {",
    "static uint64_t unfailed_owned_id_both_nat_scan(uint32_t doc_id) {")
# first scan body
rep("            sum += 1;\n        }\n    }\n    return sum;\n}\n\n// Unfailed owned",
    "            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *\n"
    "                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;\n"
    "        }\n    }\n    return sum;\n}\n\n// Unfailed owned")
# remaining two scan bodies (non-bg scan + any other sum+=1 in scans)
s = s.replace("            sum += 1;\n        }\n    }\n    return sum;",
              "            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *\n"
              "                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;\n"
              "        }\n    }\n    return sum;")
s = s.replace("unfailed_bg_id_both_nat_cnt_scan", "unfailed_bg_id_both_nat_scan")
s = s.replace("unfailed_owned_id_both_cnt_scan", "unfailed_owned_id_both_nat_scan")
assert "sum += 1" not in s, "count scan remnant"
assert "_cnt_scan" not in s

# --- partition parent op277 -> op275 ---
s = s.replace("DOC_IMAGE_UNFAILED_ID_BOTH_COUNT", "DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES")
# messages mentioning op 277 partition -> 275 (keep companion op277 pins where they
# assert op277==1/2 counts; those specific asserts keep op277 via count define? The
# count define was renamed; re-add count define for companion pins.)
rep("#define DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES 275u",
    "#define DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES 275u\n"
    "// Batch-155 unfailed img_id+both-dims count (op 277, partition parent's count twin).\n"
    "#define DOC_IMAGE_UNFAILED_ID_BOTH_COUNT 277u")
# partition checks: headline + owned scan == NAT bytes. Those lines now read
# ..._NAT_BYTES + unfailed_owned_id_both_nat_scan == ..._NAT_BYTES already after rename.

p.write_text(s)
print("phase1 done")
