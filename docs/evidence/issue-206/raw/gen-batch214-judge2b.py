#!/usr/bin/env python3
"""Stage 2b of gen-batch214: finish the transpose in
judges/multidoc/bgidbothc_route_doc_test.c (stage1+stage2a already ran:
header, scans, target value pins, inside-parent, scan renames).
Remaining: (a) partition equalities TARGET+unfailed_scan==op229 ->
op336 == op324 + op330 (+ scan cross-checks), (b) all non-pin TARGET
uses (far-args locals, pure-read, reset/reload pins) -> op336 with
values 0/1, (c) comments/messages op335->op336 with stamp truths,
(d) sec8 local values 84/48 -> 0/1."""
import pathlib, re

P = pathlib.Path("judges/multidoc/bgidbothc_route_doc_test.c")
s = P.read_text()

TARGET = "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES"
NEW = "DOC_IMAGE_BG_ID_BOTH_COUNT"

# (a) Partition equalities. Two indent variants exist; handle by regex.
# Pattern: hokka_doc_state_op(TARGET, DOC, 0,0,0) +\n<ws>unfailed...scan(DOC) ==\n<ws>hokka...FAILED_ID_BOTH_DEC_BYTES(DOC...)
pat = re.compile(
    r"hokka_doc_state_op\(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, (?P<doc>DOC_(?:PAGE|CHROME)), 0, 0, 0\) \+\n"
    r"(?P<ind1>[ ]*)unfailed_bg_id_both_count_scan\((?P=doc)\) ==\n"
    r"(?P<ind2>[ ]*)hokka_doc_state_op\(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, (?P=doc), 0, 0, 0\)")
def repl(m):
    doc = m.group("doc"); i1 = m.group("ind1"); i2 = m.group("ind2")
    # continuation indent for the += lines: align under hokka (i2 is op-call indent)
    return (f"hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) ==\n"
            f"{i2}hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) +\n"
            f"{i2}    hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) &&\n"
            f"{i2[:-2] if len(i2)>=2 else i2}hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) ==\n"
            f"{i1}unfailed_bg_id_both_count_scan({doc}) &&\n"
            f"{i2[:-2] if len(i2)>=2 else i2}hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) ==\n"
            f"{i1}failed_bg_id_both_count_scan({doc})")
s, n = pat.subn(repl, s)
print("partition rewrites:", n)

# (b) Remaining non-pin TARGET uses -> NEW (keep op335 value pins elsewhere
# untouched: those use TARGET macro name only in defines/companion pins of
# op335-as-companion. Companion pins of op335 in sec4/sec7 checks were
# episode values (335-as-companion ==84/==48); those MUST stay TARGET.
# Distinguish: target-role uses are (i) far-args locals/pass-throughs,
# (ii) pure-read block, (iii) reset/reload FIRST TWO pins of sec9 checks,
# (iv) scan cross-check RHS "TARGET == bg_id_both_count_scan(doc)".
# Companion-role uses: sec4 pin ==84 adjacent to op334==100 pin;
# sec7 pin ==48 adjacent to op334==64 pin (chrome) -- but sec7 page pin
# ==84-adjacent? chrome block first check pins TARGET_CHROME==48 then
# TARGET_PAGE==84: BOTH are companion-role (op335 pins as companions of
# the chrome stamps), NOT target. They stay TARGET.
# So: replace TARGET->NEW only in (i),(ii),(iv) and sec9 positionally.

# (ii)+(i): pure-read and far-args blocks: wholesale block replace.
old_far = """        const uint64_t page_fown_id_both_dec = hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_fown_id_both_dec = hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_fown_id_both_dec == 84 && chrome_fown_id_both_dec == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_fown_id_both_dec &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_fown_id_both_dec &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&"""
new_far = """        const uint64_t page_bg_id_both_count = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_id_both_count = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_bg_id_both_count == 0 && chrome_bg_id_both_count == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&"""
assert s.count(old_far) == 1
s = s.replace(old_far, new_far)

old_pure = """        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&"""
new_pure = """        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_now &&"""
assert s.count(old_pure) == 1
s = s.replace(old_pure, new_pure)

# (iv) scan cross-checks: TARGET == bg_id_both_count_scan -> NEW == ...
s = s.replace(f"hokka_doc_state_op({TARGET}, DOC_PAGE, 0, 0, 0) ==\n                  bg_id_both_count_scan(DOC_PAGE)",
              f"hokka_doc_state_op({NEW}, DOC_PAGE, 0, 0, 0) ==\n                  bg_id_both_count_scan(DOC_PAGE)")
s = s.replace(f"hokka_doc_state_op({TARGET}, DOC_CHROME, 0, 0, 0) ==\n                  bg_id_both_count_scan(DOC_CHROME)",
              f"hokka_doc_state_op({NEW}, DOC_CHROME, 0, 0, 0) ==\n                  bg_id_both_count_scan(DOC_CHROME)")

# (iii) sec9 reset/reload target-role pins: first two pins in each check.
# Reset check: TARGET_PAGE==0 && TARGET_CHROME==48 -> NEW_PAGE==0 && NEW_CHROME==1
s = s.replace(
  f"check(hokka_doc_state_op({TARGET}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
  f"              hokka_doc_state_op({TARGET}, DOC_CHROME, 0, 0, 0) == 48 &&\n"
  f"              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&",
  f"check(hokka_doc_state_op({NEW}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
  f"              hokka_doc_state_op({NEW}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
  f"              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&")
# Reload check: TARGET_PAGE==0 && TARGET_CHROME==48 -> NEW 0/1
s = s.replace(
  f"check(hokka_doc_state_op({TARGET}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
  f"              hokka_doc_state_op({TARGET}, DOC_CHROME, 0, 0, 0) == 48 &&\n"
  f"              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&",
  f"check(hokka_doc_state_op({NEW}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
  f"              hokka_doc_state_op({NEW}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
  f"              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")

P.write_text(s)
print("remaining TARGET refs:", s.count(TARGET), "(define + companion pins expected)")
print("NEW refs:", s.count(NEW))
