#!/usr/bin/env python3
# Generate judges/multidoc/fnatc_route_doc_test.c (batch 104, op 226)
# from judges/multidoc/fnatb_route_doc_test.c (batch 103, op 225).
# Strategy: keep the batch-103 file, retitle header to batch 104,
# add op-226 define + one op-226 check after each op-225 check block
# (10 new legs — same anchor pattern as gen-batch103b.py), and
# extend the pinned-op lists. Expected op-226 values are
# probe-verified in raw/probe-batch104.log (op226? column pre-fix 0;
# gate is failed!=0 && img_id!=0 && nat_w!=0 && nat_h!=0, NO dec term
# — equal to op 218's gate by construction, twin of op 223):
#   fresh 0; adopted-control 0; failed nat5x5 dec3x7 img9: 1;
#   img0 nat9x1: 0; nat0x5: 0; nat5x0: 0;
#   dec0x9 nat5x5: 1; dec3x0: 1; idx0 restamp failed: 2;
#   chrome nat4x4 dec2x6: 1; reset 0; reload 0.
import pathlib

src = pathlib.Path('judges/multidoc/fnatb_route_doc_test.c').read_text()
s = src

# --- 1. Header retitle (first block only) ---
s = s.replace(
    "// judges/multidoc/fnatb_route_doc_test.c — the per-document\n"
    "//            failed-with-img_id natural-image BYTES resolve\n"
    "//            in the named document (batch 103)",
    "// judges/multidoc/fnatc_route_doc_test.c — the per-document\n"
    "//            failed-with-img_id natural-image COUNT resolve\n"
    "//            in the named document (batch 104)", 1)

# --- 2. WHY: append batch-104 twin paragraph after op-225 slot line ---
old = ("//   Numeric op 225 is the next free slot after numeric op 224\n"
       "//   (failed-with-img_id decoded-image bytes, batch 102);\n"
       "//   numeric ops 0-224 keep their exact semantics (pinned here\n"
       "//   for ops\n"
       "//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224).")
new = ("//   Batch 103 routed op 225 (failed-with-img_id NATURAL bytes:\n"
       "//   failed+img_id gate charging nat_w*nat_h*4), and batch 104\n"
       "//   routes its natural-dims count twin beside it: count of\n"
       "//   records with `failed != 0` AND `img_id != 0` whose natural\n"
       "//   dims are BOTH nonzero — NO dec term (a zero decoded dim\n"
       "//   leaves the record standing here while op 223 falls).\n"
       "//   Until op 226 a host auditing a failed decode could count\n"
       "//   the failed-with-img_id records (op 222), count the\n"
       "//   failed-with-img_id decoded records (op 223), weigh the\n"
       "//   failed-with-img_id natural records (op 225) and count the\n"
       "//   failed-intersect-adopted records (op 218) yet never how\n"
       "//   many failed-with-img_id records stand at natural dims,\n"
       "//   because op 222 drops no record at nat 0 here-counted,\n"
       "//   op 223 additionally demands decoded pixels (a record at\n"
       "//   dec_w 0 falls out of op 223 while standing here), and\n"
       "//   op 218 is the same gate reached by intersection —\n"
       "//   pinned equality, never a substitute read. The figure\n"
       "//   rides the batch-16 numeric document-state multiplex as\n"
       "//   one new op (no new export, no widening of any pinned op,\n"
       "//   no signature change), keyed by nothing\n"
       "//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):\n"
       "//       numeric op 226 -> the failed-with-img_id natural-image\n"
       "//                         COUNT of the document `doc_id` names\n"
       "//                         (records with `failed != 0` AND\n"
       "//                         `img_id != 0` AND `nat_w != 0` AND\n"
       "//                         `nat_h != 0` — the EXACT\n"
       "//                         `failed_image_count` gate op 211\n"
       "//                         counts by PLUS the single `img_id`\n"
       "//                         term PLUS both natural-dims terms;\n"
       "//                         NO dec term; the natural-dims count\n"
       "//                         twin of batch-101 op 223, exactly as\n"
       "//                         op 217 twins op 216 on the failed\n"
       "//                         gate and op 218 stands beside both)\n"
       "//   Numeric op 226 is the next free slot after numeric op 225\n"
       "//   (failed-with-img_id natural-image bytes, batch 103);\n"
       "//   numeric ops 0-225 keep their exact semantics (pinned here\n"
       "//   for ops\n"
       "//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225).")
assert old in s, "why-old not found"
s = s.replace(old, new, 1)

old = ("//   The read is PURE (never a decode, restamp, format, or dirty\n"
       "//   stamp — op 225 sums the standing `failed`/`img_id`/`nat_w`/\n"
       "//   `nat_h` words exactly as ops 117/112/113/114 report them).")
new = ("//   The read is PURE (never a decode, restamp, format, or dirty\n"
       "//   stamp — op 226 counts the standing `failed`/`img_id`/\n"
       "//   `nat_w`/`nat_h` words exactly as ops 117/112/113/114 report\n"
       "//   them).")
assert old in s, "purity-old not found"
s = s.replace(old, new, 1)

old = ("//   Op 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224\n"
       "//   contrast is pinned throughout:")
new = ("//   Op 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225\n"
       "//   contrast is pinned throughout:")
assert old in s, "contrast-old not found"
s = s.replace(old, new, 1)

s = s.replace("raw/probe-batch103.c/.log", "raw/probe-batch104.c/.log", 1)
s = s.replace("(probe-verified in raw/probe-batch103.c/.log)", "(probe-verified in raw/probe-batch104.c/.log)", 1)

s = s.replace(
    "//   - fresh-load pin: no record stamped into yet, op 224 AND op 225 answer 0\n"
    "//     in BOTH documents (op 223/222/221/220/219/218/217/216/211/209",
    "//   - fresh-load pin: no record stamped into yet, op 224, op 225 AND op 226 answer 0\n"
    "//     in BOTH documents (op 223/222/221/220/219/218/217/216/211/209", 1)
s = s.replace(
    "//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/\n"
    "//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224",
    "//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/\n"
    "//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225", 1)

# --- 3. Defines ---
old = ("// Batch-103 failed-with-img_id natural-image bytes.\n"
       "#define DOC_IMAGE_FAILED_ID_NAT_BYTES 225u")
new = ("// Batch-103 failed-with-img_id natural-image bytes (pinned\n"
       "// predecessor in this judge).\n"
       "#define DOC_IMAGE_FAILED_ID_NAT_BYTES 225u\n\n"
       "// Batch-104 failed-with-img_id natural-image count.\n"
       "#define DOC_IMAGE_FAILED_ID_NAT_COUNT 226u")
assert old in s, "define-old not found"
s = s.replace(old, new, 1)
s = s.replace(
    "// failed-id dec count.\n#define DOC_IMAGE_FAILED_ID_DEC_COUNT 223u",
    "// failed-id dec count, 224 failed-id dec bytes (batch 102), 225\n// failed-id nat bytes (batch 103).\n#define DOC_IMAGE_FAILED_ID_DEC_COUNT 223u", 1)

# --- 4. Insert one op-226 check after each op-225 check block. ---
def add_twin_after(message_anchor, twin_code):
    global s
    idx = s.find(message_anchor)
    assert idx >= 0, f"anchor not found: {message_anchor[:60]}"
    end = s.find('");\n', idx)
    assert end >= 0
    insert_at = end + len('");\n')
    s = s[:insert_at] + twin_code + s[insert_at:]

NC = "DOC_IMAGE_FAILED_ID_NAT_COUNT"

# Leg A: fresh loads
add_twin_after(
    "fresh loads: op 225 answers 0 in both documents (no failed record carries an img_id)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"fresh loads: op 226 answers 0 in both documents (no failed record carries an img_id at natural dims)\");\n")

# Leg B: selection independence page
add_twin_after(
    "op 225 identical from page selection (selection-independent)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 0,\n"
    "              \"op 226 identical from page selection (selection-independent)\");\n")

# Leg C: adopted control
add_twin_after(
    "page idx 0 adopted not-failed: op 225 stays 0 (failed-term control), op 214 0",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page idx 0 adopted not-failed: op 226 stays 0 (failed-term control), op 217 0\");\n")

# Leg D1: overlap failed nat5x5 dec3x7 img9 -> 226 = 1
add_twin_after(
    "page idx 1 failed nat5x5 dec3x7 img9: op 225 page 100 (failed-with-img_id natural bytes)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 0,\n"
    "              \"page idx 1 failed nat5x5 dec3x7 img9: op 226 page 1 (failed-with-img_id natural count)\");\n")

# Leg D2: img0 nat9x1 dec2x3 -> 226 = 0, op217 pinned 1
add_twin_after(
    "page idx 1 failed img0 nat9x1 dec2x3: op 225 stays 0, op 214 pinned 36 (img_id separation)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page idx 1 failed img0 nat9x1 dec2x3: op 226 stays 0, op 217 pinned 1 (img_id separation)\");\n")

# Leg D3: nat0x5 -> 226 falls to 0 (both nat terms), op222 pinned 1, op223 pinned 1
add_twin_after(
    "page idx 1 failed img4 nat0x5 dec3x7: op 225 charge is 0 (zero natural dim), op 224 pinned 84 (nat separation, NO nat-nonzero term)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page idx 1 failed img4 nat0x5 dec3x7: op 226 falls to 0 (nat_w 0 drops the record), ops 222/223 pinned 1 (nat separation)\");\n")

# Leg D4: nat5x0 -> 226 stays 0
add_twin_after(
    "page idx 1 failed nat5x0: op 225 stays 0 (nat_h 0 likewise), op 224 pinned 84",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page idx 1 failed nat5x0: op 226 stays 0 (nat_h 0 likewise), op 222 pinned 1\");\n")

# Leg D5: dec0x9 nat5x5 -> 226 = 1 stands, op223 pinned 0 (dec separation, NO dec term)
add_twin_after(
    "page idx 1 failed img4 nat5x5 dec0x9: op 225 stays 100 (NO dec term), op 224 pinned 0 (dec separation)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,\n"
    "              \"page idx 1 failed img4 nat5x5 dec0x9: op 226 stays 1 (NO dec term), op 223 pinned 0 (dec separation)\");\n")

# Leg D6: dec3x0 -> 226 stays 1
add_twin_after(
    "page idx 1 failed img4 nat5x5 dec3x0: op 225 stays 100 (dec_h 0 likewise, NO dec term)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page idx 1 failed img4 nat5x5 dec3x0: op 226 stays 1 (dec_h 0 likewise, NO dec term)\");\n")

# Leg E: idx0 restamp failed -> 226 climbs to 2 (both nat nonzero), op223 pinned 1 (idx1 at dec_h 0)
add_twin_after(
    "page idx 0 restamped failed: op 225 page 900, op 224 pinned 160 (nat/dec twin separation)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 2 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2,\n"
    "              \"page idx 0 restamped failed: op 226 page 2 (idx 0 decoded, idx 1 at dec_h 0 only), op 223 pinned 1\");\n")

# Leg F1: chrome mirror
add_twin_after(
    "chrome idx 0 failed nat4x4 dec2x6: op 225 chrome 64, page pinned 900",
    f"        check(hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 2,\n"
    "              \"chrome idx 0 failed nat4x4 dec2x6: op 226 chrome 1, page pinned 2\");\n")

# Leg F2: out-of-range stamp moves nothing
add_twin_after(
    "out-of-range failed stamp (idx 99) moves no failed-with-img_id natural bytes",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 2 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,\n"
    "              \"out-of-range failed stamp (idx 99) moves no failed-with-img_id natural count\");\n")

# Leg F3: cross-selection nonzero
add_twin_after(
    "nonzero op 225 identical from chrome selection (far args ignored)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 2 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_PAGE, 4242u, 7u, 99ULL) == 2,\n"
    "              \"nonzero op 226 identical from chrome selection (far args ignored)\");\n")

# Leg F4: purity
add_twin_after(
    "pure reads: op 225/counts/bytes/out_buf unmoved (page selection)",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 2 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
    "              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,\n"
    "              \"pure reads: op 226/counts/bytes/out_buf unmoved (page selection)\");\n")

# Leg G1: reset
add_twin_after(
    "page reset: op 225 falls to 0 with cleared records, chrome pinned 64",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n"
    "              \"page reset: op 226 falls to 0 with cleared records, chrome pinned 1\");\n")

# Leg G2: reload
add_twin_after(
    "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225 0); chrome pinned 64",
    f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226 0); chrome pinned 1\");\n")

# --- 5. Section 8 refusals for op 226 ---
old = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n"
       "              \"op 225 with unknown doc_id answers 0\");")
new = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n"
       "              \"op 225 with unknown doc_id answers 0\");\n"
       f"        check(hokka_doc_state_op({NC}, DOC_UNKNOWN, 0, 0, 0) == 0,\n"
       "              \"op 226 with unknown doc_id answers 0\");")
assert old in s, "unknown-doc anchor not found"
s = s.replace(old, new, 1)

old = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_bytes,\n"
       "              \"arg1/arg2/arg_bytes ignored for op 225: far-out-of-range args still answer standing figures\");")
new = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_bytes,\n"
       "              \"arg1/arg2/arg_bytes ignored for op 225: far-out-of-range args still answer standing figures\");\n"
       f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_count &&\n"
       f"              hokka_doc_state_op({NC}, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_count,\n"
       "              \"arg1/arg2/arg_bytes ignored for op 226: far-out-of-range args still answer standing figures\");")
assert old in s, "far-args anchor not found"
s = s.replace(old, new, 1)

old = ("        const uint64_t page_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0);\n"
       "        const uint64_t chrome_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0);")
new = ("        const uint64_t page_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0);\n"
       "        const uint64_t chrome_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0);\n"
       f"        const uint64_t page_failed_id_nat_count = hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0);\n"
       f"        const uint64_t chrome_failed_id_nat_count = hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0);")
assert old in s, "capture anchor not found"
s = s.replace(old, new, 1)

old = ("              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_bytes &&")
new = ("              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_bytes &&\n"
       f"              hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_count &&\n"
       f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_count &&")
assert old in s, "final-leg anchor not found"
s = s.replace(old, new, 1)

# --- 6. Chrome-selection independence leg for 226 (section 2) ---
old = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
       "              \"op 225 identical from chrome selection (fresh figures)\");")
new = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
       "              \"op 225 identical from chrome selection (fresh figures)\");\n"
       f"        check(hokka_doc_state_op({NC}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
       f"              hokka_doc_state_op({NC}, DOC_CHROME, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,\n"
       "              \"op 226 identical from chrome selection (fresh figures)\");")
assert old in s, "chrome-sel anchor not found"
s = s.replace(old, new, 1)

pathlib.Path('judges/multidoc/fnatc_route_doc_test.c').write_text(s)
print('written', len(s), 'op226 refs:', s.count('FAILED_ID_NAT_COUNT'))
