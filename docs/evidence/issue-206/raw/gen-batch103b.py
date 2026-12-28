#!/usr/bin/env python3
# Generate judges/multidoc/fnatb_route_doc_test.c (batch 103, op 225)
# from judges/multidoc/fbdec_route_doc_test.c (batch 102, op 224).
# Strategy: keep the batch-102 file, retitle header to batch 103,
# add op-225 define + one op-225 check after each op-224 check block
# (10 new legs), and extend the pinned-op lists. Expected op-225
# values are probe-verified in raw/probe-batch103.log:
#   fresh 0; adopted-control 0; failed nat5x5 dec3x7 img9: 100;
#   img0 nat9x1: 0; nat0x5: 0 (zero term); nat5x0: 0;
#   dec0x9 nat5x5: 100; dec3x0: 100; idx0 restamp failed: 900;
#   chrome nat4x4 dec2x6: 64; reset 0; reload 0.
import pathlib, re

src = pathlib.Path('judges/multidoc/fbdec_route_doc_test.c').read_text()
s = src

# --- 1. Header retitle (first block only) ---
s = s.replace(
    "// judges/multidoc/fbdec_route_doc_test.c — the per-document\n"
    "//            failed-with-img_id decoded-image BYTES resolve\n"
    "//            in the named document (batch 102)",
    "// judges/multidoc/fnatb_route_doc_test.c — the per-document\n"
    "//            failed-with-img_id natural-image BYTES resolve\n"
    "//            in the named document (batch 103)", 1)

# --- 2. WHY: append batch-103 twin paragraph after op-224 slot line ---
old = ("//   Numeric op 224 is the next free slot after numeric op 223\n"
       "//   (failed-with-img_id decoded-image count, batch 101); numeric ops\n"
       "//   0-223 keep their exact semantics (pinned here for ops\n"
       "//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223).")
new = ("//   Batch 102 routed op 224 (failed-with-img_id DECODED bytes:\n"
       "//   failed+img_id gate charging dec_w*dec_h*4), and batch 103\n"
       "//   routes its NATURAL-dims twin beside it: sum of\n"
       "//   nat_w*nat_h*4 over records with `failed != 0` AND\n"
       "//   `img_id != 0` — NO dec term, NO nat-nonzero term (a zero\n"
       "//   natural dim charges a zero term, exactly as ops 214/220\n"
       "//   charge it). Until op 225 a host auditing a failed decode's\n"
       "//   footprint could weigh the failed natural records (op 214),\n"
       "//   weigh the failed∩adopted natural records (op 220), weigh\n"
       "//   the failed-with-img_id decoded records (op 224) and count\n"
       "//   the failed-with-img_id records (op 222) yet never how many\n"
       "//   NATURAL bytes the failed records carrying BOTH an adopted\n"
       "//   identity stand at, because op 214 charges a failed record\n"
       "//   at img_id 0 indistinguishably (no `img_id` term), op 220\n"
       "//   additionally demands both nat dims nonzero (a\n"
       "//   failed-with-img_id record at nat_w 0 charges a zero term\n"
       "//   here while falling out of op 220), and op 224 weighs the\n"
       "//   same records at decoded dims (the twins separate only\n"
       "//   when nat != dec — every stamp below keeps them apart on\n"
       "//   purpose; probe-verified). The figure rides the batch-16\n"
       "//   numeric document-state multiplex as one new op (no new\n"
       "//   export, no widening of any pinned op, no signature\n"
       "//   change), keyed by nothing (arg1/arg2/arg_bytes unused —\n"
       "//   the op-92/op-190 precedent):\n"
       "//       numeric op 225 -> the failed-with-img_id natural-image\n"
       "//                         BYTES of the document `doc_id` names\n"
       "//                         (sum of nat_w*nat_h*4 over records\n"
       "//                         with `failed != 0` AND `img_id != 0`\n"
       "//                         — the EXACT `failed_image_count` gate\n"
       "//                         op 211 counts by PLUS the single\n"
       "//                         `img_id` term; NO dec term, NO\n"
       "//                         nat-nonzero term — a zero natural dim\n"
       "//                         charges a zero term, exactly as ops\n"
       "//                         214/220 charge it; the natural-dims\n"
       "//                         byte twin of batch-102 op 224,\n"
       "//                         exactly as op 220 twins op 221 on the\n"
       "//                         intersection)\n"
       "//   Numeric op 225 is the next free slot after numeric op 224\n"
       "//   (failed-with-img_id decoded-image bytes, batch 102);\n"
       "//   numeric ops 0-224 keep their exact semantics (pinned here\n"
       "//   for ops\n"
       "//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224).")
assert old in s, "why-old not found"
s = s.replace(old, new, 1)

# purity sentence
old = ("//   The read is PURE (never a decode, restamp, format, or dirty\n"
       "//   stamp — op 224 sums the standing `failed`/`img_id`/`dec_w`/\n"
       "//   `dec_h` words exactly as ops 117/112/115/116 report them).")
new = ("//   The read is PURE (never a decode, restamp, format, or dirty\n"
       "//   stamp — op 225 sums the standing `failed`/`img_id`/`nat_w`/\n"
       "//   `nat_h` words exactly as ops 117/112/113/114 report them).")
assert old in s, "purity-old not found"
s = s.replace(old, new, 1)

# contrast list
old = ("//   Op 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223\n"
       "//   contrast is pinned throughout:")
new = ("//   Op 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224\n"
       "//   contrast is pinned throughout:")
assert old in s, "contrast-old not found"
s = s.replace(old, new, 1)

# Lifecycle ref
s = s.replace("raw/probe-batch102.c/.log", "raw/probe-batch103.c/.log", 1)
s = s.replace("(probe-verified in raw/probe-batch102.c/.log)", "(probe-verified in raw/probe-batch103.c/.log)", 1)

# WHAT section extensions
s = s.replace(
    "//   - fresh-load pin: no record stamped into yet, op 224 answers 0\n"
    "//     in BOTH documents (op 223/222/221/220/219/218/217/216/211/209",
    "//   - fresh-load pin: no record stamped into yet, op 224 AND op 225 answer 0\n"
    "//     in BOTH documents (op 223/222/221/220/219/218/217/216/211/209", 1)
s = s.replace(
    "//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/\n"
    "//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223",
    "//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/\n"
    "//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224", 1)

# --- 3. Defines ---
old = ("// Batch-102 failed-with-img_id decoded-image bytes.\n"
       "#define DOC_IMAGE_FAILED_ID_DEC_BYTES 224u")
new = ("// Batch-102 failed-with-img_id decoded-image bytes (pinned\n"
       "// predecessor in this judge).\n"
       "#define DOC_IMAGE_FAILED_ID_DEC_BYTES 224u\n\n"
       "// Batch-103 failed-with-img_id natural-image bytes.\n"
       "#define DOC_IMAGE_FAILED_ID_NAT_BYTES 225u")
assert old in s, "define-old not found"
s = s.replace(old, new, 1)
s = s.replace(
    "// failed-id dec count.\n#define DOC_IMAGE_FAILED_ID_DEC_COUNT 223u",
    "// failed-id dec count, 224 failed-id dec bytes (batch 102).\n#define DOC_IMAGE_FAILED_ID_DEC_COUNT 223u", 1)

# --- 4. Insert one op-225 check after each op-224 check block. ---
# Each old block ends with its closing '");' line. We anchor on the
# unique message string of each op-224 leg and append the twin leg
# right after the enclosing check(...) statement's closing line.
def add_twin_after(message_anchor, twin_code):
    global s
    idx = s.find(message_anchor)
    assert idx >= 0, f"anchor not found: {message_anchor[:60]}"
    end = s.find('");\n', idx)
    assert end >= 0
    insert_at = end + len('");\n')
    s = s[:insert_at] + twin_code + s[insert_at:]

# Leg A: fresh loads (inside section 1, third check)
add_twin_after(
    "fresh loads: op 224 answers 0 in both documents (no failed record carries an img_id)",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"fresh loads: op 225 answers 0 in both documents (no failed record carries an img_id)\");\n")

# Leg B: selection independence page (section 2 tail)
add_twin_after(
    "op 224 identical from page selection (selection-independent)",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n"
    "              \"op 225 identical from page selection (selection-independent)\");\n")

# Leg C: adopted control (section 3 tail)
add_twin_after(
    "page idx 0 adopted not-failed: op 224 stays 0 (failed-term control), op 212 160",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page idx 0 adopted not-failed: op 225 stays 0 (failed-term control), op 214 0\");\n")

# Leg D1: overlap failed nat5x5 dec3x7 img9 -> 225 = 100 (=5*5*4)
add_twin_after(
    "page idx 1 failed nat5x5 dec3x7 img9: op 224 page 84 (failed-with-img_id decoded bytes)",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n"
    "              \"page idx 1 failed nat5x5 dec3x7 img9: op 225 page 100 (failed-with-img_id natural bytes)\");\n")

# Leg D2: img0 nat9x1 dec2x3 -> 225 = 0, op214 pinned 36
add_twin_after(
    "page idx 1 failed img0 nat9x1 dec2x3: op 224 stays 0, op 215 pinned 24 (img_id separation)",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page idx 1 failed img0 nat9x1 dec2x3: op 225 stays 0, op 214 pinned 36 (img_id separation)\");\n")

# Leg D3: nat0x5 -> 225 = 0 zero term, op224 pinned 84, op220 pinned 0
add_twin_after(
    "page idx 1 failed img4 nat0x5 dec3x7: op 224 climbs to 84, op 221 pinned 0 (nat separation, NO nat term)",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,\n"
    "              \"page idx 1 failed img4 nat0x5 dec3x7: op 225 charge is 0 (zero natural dim), op 224 pinned 84 (nat separation, NO nat-nonzero term)\");\n")

# Leg D4: nat5x0 -> 225 = 0 zero term
add_twin_after(
    "page idx 1 failed nat5x0: op 224 stays 84 (nat_h 0 likewise), op 221 pinned 0",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,\n"
    "              \"page idx 1 failed nat5x0: op 225 stays 0 (nat_h 0 likewise), op 224 pinned 84\");\n")

# Leg D5: dec0x9 nat5x5 -> 225 = 100 stands, op224 pinned 0 (dec separation)
add_twin_after(
    "page idx 1 failed img4 nat5x5 dec0x9: op 224 charge is 0 (zero decoded dim), ops 220/222 (dec separation)",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,\n"
    "              \"page idx 1 failed img4 nat5x5 dec0x9: op 225 stays 100 (NO dec term), op 224 pinned 0 (dec separation)\");\n")

# Leg D6: dec3x0 nat5x5 -> 225 = 100 stands
add_twin_after(
    "page idx 1 failed img4 nat5x5 dec3x0: op 224 stays 0 (dec_h 0 likewise), op 222 pinned 1",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page idx 1 failed img4 nat5x5 dec3x0: op 225 stays 100 (dec_h 0 likewise, NO dec term)\");\n")

# Leg E: idx0 restamp failed -> 225 = 900 (800 + 100)
add_twin_after(
    "page idx 0 restamped failed: op 224 page 160, op 215/221 pinned 160",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,\n"
    "              \"page idx 0 restamped failed: op 225 page 900, op 224 pinned 160 (nat/dec twin separation)\");\n")

# Leg F1: chrome failed -> 225 chrome 64, page pinned 900
add_twin_after(
    "chrome idx 0 failed nat4x4 dec2x6: op 224 chrome 48, page pinned 160",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n"
    "              \"chrome idx 0 failed nat4x4 dec2x6: op 225 chrome 64, page pinned 900\");\n")

# Leg F2: OOR stamp moves nothing (op 225 page 900 / chrome 64)
add_twin_after(
    "out-of-range failed stamp (idx 99) moves no failed-with-img_id decoded bytes",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,\n"
    "              \"out-of-range failed stamp (idx 99) moves no failed-with-img_id natural bytes\");\n")

# Leg F3: cross-selection + far args (op 225 page 900)
add_twin_after(
    "nonzero op 224 identical from chrome selection (far args ignored)",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,\n"
    "              \"nonzero op 225 identical from chrome selection (far args ignored)\");\n")

# Leg F4: pure reads
add_twin_after(
    "pure reads: op 224/counts/bytes/out_buf unmoved (page selection)",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,\n"
    "              \"pure reads: op 225/counts/bytes/out_buf unmoved (page selection)\");\n")

# Leg G1: reset
add_twin_after(
    "page reset: op 224 falls to 0 with cleared records, chrome pinned 48",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n"
    "              \"page reset: op 225 falls to 0 with cleared records, chrome pinned 64\");\n")

# Leg G2: reload
add_twin_after(
    "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224 0); chrome pinned 48",
    "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,\n"
    "              \"page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225 0); chrome pinned 64\");\n")

# --- 5. Section 8 refusals for op 225 ---
old = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n"
       "              \"op 224 with unknown doc_id answers 0\");")
new = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n"
       "              \"op 224 with unknown doc_id answers 0\");\n"
       "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n"
       "              \"op 225 with unknown doc_id answers 0\");")
assert old in s, "unknown-doc anchor not found"
s = s.replace(old, new, 1)

# far-args leg for 225 + standing-figure capture
old = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_bytes,\n"
       "              \"arg1/arg2/arg_bytes ignored for op 224: far-out-of-range args still answer standing figures\");")
new = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_bytes,\n"
       "              \"arg1/arg2/arg_bytes ignored for op 224: far-out-of-range args still answer standing figures\");\n"
       "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_bytes,\n"
       "              \"arg1/arg2/arg_bytes ignored for op 225: far-out-of-range args still answer standing figures\");")
assert old in s, "far-args anchor not found"
s = s.replace(old, new, 1)

# capture standing 225 figures before the unknown-doc legs
old = ("        const uint64_t page_failed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);\n"
       "        const uint64_t chrome_failed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);")
new = ("        const uint64_t page_failed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);\n"
       "        const uint64_t chrome_failed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);\n"
       "        const uint64_t page_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0);\n"
       "        const uint64_t chrome_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0);")
assert old in s, "capture anchor not found"
s = s.replace(old, new, 1)

# final no-mutation leg: add op-225 terms
old = ("              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_bytes &&")
new = ("              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_bytes &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_bytes &&")
assert old in s, "final-leg anchor not found"
s = s.replace(old, new, 1)

# --- 6. Chrome-selection independence leg for 225 (section 2) ---
old = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
       "              \"op 224 identical from chrome selection (fresh figures)\");")
new = ("        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
       "              \"op 224 identical from chrome selection (fresh figures)\");\n"
       "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
       "              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n"
       "              \"op 225 identical from chrome selection (fresh figures)\");")
assert old in s, "chrome-sel anchor not found"
s = s.replace(old, new, 1)

pathlib.Path('judges/multidoc/fnatb_route_doc_test.c').write_text(s)
print('written', len(s), 'op225 refs:', s.count('FAILED_ID_NAT_BYTES'))
