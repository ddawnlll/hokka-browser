#!/usr/bin/env python3
"""Surgical fixes to generated uownidbothdb judge (batch207 transpose).
Figures from probe-batch207.log (0 MISMATCH): op329 page pred =
0 fresh, 160 at owned stamps (sec3/4/5, bg stamps hold 160),
0 at owned idx0 dec/nat-zero stamps, 160 restored; chrome 0.
Partition: op329 + bg_scan == op276. Inside: op329 <= op320."""
import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/uownidbothdb_route_doc_test.c"
s = p.read_text()
orig = s
HEAD = "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES"

prose = [
    ("// 1. Fresh loads: op 325 0/0 (no record at both dims), op 277 0/0,",
     "// 1. Fresh loads: op 329 0/0 (no record at both dims), op 276 0/0,"),
    ('"fresh loads: op 326 page 0 / chrome 0 (no both dims yet), op 276 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"',
     '"fresh loads: op 329 page 0 / chrome 0 (no both dims yet), op 276 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"'),
    ('"op 326 identical from chrome selection (fresh figures)"', '"op 329 identical from chrome selection (fresh figures)"'),
    ('"op 326 identical from page selection (selection-independent)"', '"op 329 identical from page selection (selection-independent)"'),
    ("// 3. Owned adopted stamp: op 325 holds at 0 (owned), op 253 to 1,\n    //    op 277 to 1 (owned idx0 carries the img_id+both count).",
     "// 3. Owned adopted stamp: op 329 climbs to 160 (owned idx0\n    //    weighs here by decoded bytes), op 253 to 1, op 276 to\n    //    160 (owned idx0 carries the img_id+both decoded bytes)."),
    ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 326 page 0 still (owned record never weighs here; op 276 weighs 160 owned), op 253 pinned 1, partition 0+160==160"',
     '"page idx0 owned adopted img7 nat20x10 dec5x8: op 329 page 160 (owned record with img_id weighs here by decoded bytes; op 326 holds at 0), op 253 pinned 1, partition 160+0==160"'),
    ("// 4. Owned failed stamp: op 325 holds at 0, op 253 climbs to 2,",
     "// 4. Owned failed stamp: op 329 holds at 160, op 253 climbs to 2,"),
    ('"page idx1 owned failed img9 nat5x5 dec3x7: op 326 page 0 still (owned records never weigh here; op 276 holds at 160, op 275 holds at 800, op 227 counts 1), op 253 pinned 2, op 211 pinned 1, partition 0+160==160"',
     '"page idx1 owned failed img9 nat5x5 dec3x7: op 329 page 160 still (failed owned record never weighs here; op 276 holds at 160, op 275 holds at 800, op 227 counts 1), op 253 pinned 2, op 211 pinned 1, partition 160+0==160"'),
    ("// 5. Background stamp (failed, img 0): op 325 holds at 0 (failed",
     "// 5. Background stamp (failed, img 0): op 329 holds at 160 (failed"),
    ('"page idx2 bg failed img0 nat9x1 dec2x3: op 326 page 0 still (failed gate + img_id gate drop the bg record here; op 312 counts 1), op 253 pinned 3, partition 0+160==160"',
     '"page idx2 bg failed img0 nat9x1 dec2x3: op 329 page 160 still (owner gate drops the bg record here; op 312 counts 1), op 253 pinned 3, partition 160+0==160"'),
    ("// 6. Pinning restamps: bg adopted img77 (climbs to 36 — the unfailed\n    //    bg record with identity weighs here; op 312 falls to 0),\n    //    bg adopted img0 (falls to 0 — the img_id gate drops it while\n    //    op 321 still counts it: the img_id separation), bg adopted\n    //    img77 again (climbs to 1), bg failed img77 (falls to 0 —\n    //    the failed gate), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0\n    //    failed restamps (hold at 0), bg restored-failed (holds at\n    //    0), owned idx0 dec/nat zero restamps + restores (hold at 0 —\n    //    owned stamps move nothing here), owned idx1 dec/nat zero\n    //    restamps + restores (hold at 0).",
     "// 6. Pinning restamps: bg adopted img77 (op 329 holds at 160 —\n    //    the owner gate holds the bg record out here; op 312 falls\n    //    to 0, op 326 climbs to 24), bg adopted img0 (op 329 holds\n    //    at 160 while op 326 falls to 0 and op 323 still weighs the\n    //    bg record at 24), bg adopted img77 again (holds at 160),\n    //    bg failed img77 (holds at 160 — the failed gate drops the\n    //    bg record from op 326), bg dec_w 0 / dec_h 0 / nat_w 0 /\n    //    nat_h 0 failed restamps (hold at 160), bg restored-failed\n    //    (holds at 160), owned idx0 dec/nat zero restamps (fall to\n    //    0) + restores (back to 160), owned idx1 dec/nat zero\n    //    restamps (hold at 160 — idx0 holds)."),
    ('"page idx2 bg adopted img77 not-failed: op 326 page 24 (unfailed bg record with img_id weighs here; op 312 falls to 0, op 323 weighs 24, op 325 weighs 36), partition 24+160==184"',
     '"page idx2 bg adopted img77 not-failed: op 329 page 160 still (owner gate holds the bg record out here; op 312 falls to 0, op 326 weighs 24), partition 160+24==184"'),
    ('"page idx2 bg adopted img0 not-failed: op 326 page 0 still (img_id gate drops the bg record here while op 323 still weighs 24 — the img_id separation; op 276 falls to 160), partition 0+160==160"',
     '"page idx2 bg adopted img0 not-failed: op 329 page 160 still (owner gate holds the bg record out here while op 321 still counts 1 and op 326 falls to 0 at the img_id gate; op 276 falls to 160), partition 160+0==160"'),
    ('"page idx2 bg adopted img77 again: op 326 page 24 (img_id restored weighs here again; op 323 24, op 325 36, op 324 1), partition 24+160==184"',
     '"page idx2 bg adopted img77 again: op 329 page 160 still (bg img_id restored weighs in op 326, not here; op 323 24, op 325 36, op 324 1), partition 160+24==184"'),
    ('"page idx2 bg failed img77: op 326 page 0 still (failed gate drops the bg record here; op 312 counts 1, op 227 counts 2), partition 0+160==160"',
     '"page idx2 bg failed img77: op 329 page 160 still (owner gate holds the bg record out here; op 312 counts 1, op 227 counts 2), partition 160+0==160"'),
    ('"page idx2 bg failed img0 nat9x1 dec0x3: op 325 page 0 still (dec gate drops the re-stamp here; op 306 falls to 0)"',
     '"page idx2 bg failed img0 nat9x1 dec0x3: op 329 page 160 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x0: op 325 page 0 still (dec_h gate drops the re-stamp here)"',
     '"page idx2 bg failed img0 nat9x1 dec2x0: op 329 page 160 still (bg dec_h zero stamp moves nothing here)"'),
    ('"page idx2 bg failed img0 nat0x1 dec2x3: op 325 page 0 still (nat gate drops the re-stamp here)"',
     '"page idx2 bg failed img0 nat0x1 dec2x3: op 329 page 160 still (bg nat zero stamp moves nothing here)"'),
    ('"page idx2 bg failed img0 nat9x0 dec2x3: op 325 page 0 still (nat_h gate drops the re-stamp here)"',
     '"page idx2 bg failed img0 nat9x0 dec2x3: op 329 page 160 still (bg nat_h zero stamp moves nothing here)"'),
    ('"page idx2 bg restored-failed nat9x1 dec2x3: op 325 page 0 still (failed stamp stands; op 312 back to 1, op 289 pinned 36), partition 0+160==160"',
     '"page idx2 bg restored-failed nat9x1 dec2x3: op 329 page 160 still (bg restored-failed moves nothing here; op 312 back to 1, op 289 pinned 36), partition 160+0==160"'),
    ('"page idx0 owned img7 nat20x10 dec0x8: op 325 page 0 still (owned stamps move nothing here; op 277 falls to 0 beside it)"',
     '"page idx0 owned img7 nat20x10 dec0x8: op 329 page 0 (owned record at dec_w 0 drops here; op 276 falls to 0 beside it)"'),
    ('"page idx0 owned img7 nat20x10 dec5x0: op 325 page 0 still (owned stamps move nothing here)"',
     '"page idx0 owned img7 nat20x10 dec5x0: op 329 page 0 still (owned record at dec_h 0 drops here)"'),
    ('"page idx0 owned restored nat20x10 dec5x8: op 325 page 0 still (owned restored counts in op 277, not here), op 253 pinned 3"',
     '"page idx0 owned restored nat20x10 dec5x8: op 329 page 160 (owned restored weighs here again), op 253 pinned 3"'),
    ('"page idx0 owned img7 nat0x10 dec5x8: op 325 page 0 still (owned stamps move nothing here)"',
     '"page idx0 owned img7 nat0x10 dec5x8: op 329 page 0 (owned record at nat_w 0 drops here)"'),
    ('"page idx0 owned img7 nat20x0 dec5x8: op 325 page 0 still (owned stamps move nothing here)"',
     '"page idx0 owned img7 nat20x0 dec5x8: op 329 page 0 still (owned record at nat_h 0 drops here)"'),
    ('"page idx0 owned restored2 nat20x10 dec5x8: op 326 page 0 still, op 253 pinned 3"',
     '"page idx0 owned restored2 nat20x10 dec5x8: op 329 page 160 (owned restored weighs here again), op 253 pinned 3"'),
    ('"page idx1 owned failed img9 nat5x5 dec0x7: op 325 page 0 still (owned stamps move nothing here; op 227 falls to 0 beside it)"',
     '"page idx1 owned failed img9 nat5x5 dec0x7: op 329 page 160 still (owned idx0 holds; op 227 falls to 0 beside it)"'),
    ('"page idx1 owned failed restored nat5x5 dec3x7: op 326 page 0 still, partition 0+160==160"',
     '"page idx1 owned failed restored nat5x5 dec3x7: op 329 page 160 still, partition 160+0==160"'),
    ('"page idx1 owned failed img9 nat0x5 dec3x7: op 325 page 0 still (owned stamps move nothing here; op 227 falls to 0 beside it)"',
     '"page idx1 owned failed img9 nat0x5 dec3x7: op 329 page 160 still (owned idx0 holds; op 227 falls to 0 beside it)"'),
    ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 326 page 0 still, partition 0+160==160"',
     '"page idx1 owned failed restored2 nat5x5 dec3x7: op 329 page 160 still, partition 160+0==160"'),
    ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img5 nat6x3 dec2x1: op 326 chrome 8 (unfailed bg record with img_id weighs here; op 276 chrome 8 owned-side 0, op 323 chrome 8, op 325 chrome 72), op 326 page 0 still, partition 8+0==8 chrome"',
     '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img5 nat6x3 dec2x1: op 329 chrome 0 (owner gate holds the bg record out here; op 276 chrome 8 owned-side 0, op 326 chrome 8), op 329 page 160 still, partition 0+8==8 chrome"'),
    ('"out-of-range stamp moves nothing; op 326 ignores arg1/arg2/arg_bytes (0/8); unknown doc answers 0"',
     '"out-of-range stamp moves nothing; op 329 ignores arg1/arg2/arg_bytes (160/0); unknown doc answers 0"'),
    ('"page reset: op 326 page 0 (records cleared outright), chrome 8 still; closed-document op 118 answers 0 not NONE_U32"',
     '"page reset: op 329 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"'),
    ('"page reload: op 326 page 0 restored (records re-registered unstamped at load), partition 0+0==0"',
     '"page reload: op 329 page 0 restored (records re-registered unstamped at load), partition 0+0==0"'),
    ('"pure-read control: repeated op 326 reads move nothing"',
     '"pure-read control: repeated op 329 reads move nothing"'),
    ("// 7. Chrome stamps: owned failed + bg adopted with img_id.",
     "// 7. Chrome stamps: owned failed + bg adopted with img_id\n    //    (op 329 chrome 0 — the owner gate; op 326 chrome 8)."),
    ("// 8. Out-of-range stamp moves nothing; far args ignored.",
     "// 8. Out-of-range stamp moves nothing; far args ignored\n    //    (op 329 page 160 / chrome 0)."),
    ("// 9. Lifecycle: routed reset clears page only; reload restamps fresh.",
     "// 9. Lifecycle: routed reset clears page only; reload restamps\n    //    fresh (op 329 page 160 -> 0 -> 0)."),
    ("// 10. Pure-read control.",
     "// 10. Pure-read control (op 329 reads move nothing)."),
]
for a, b in prose:
    if a not in s:
        print("MISSING prose:", a[:90])
    s = s.replace(a, b)

# --- sec6 headline figures by stamp order (probe table) ---
sec6_expect = [
    ("DOC_PAGE, 2, 0, 77, 9, 1, 2, 3", "160"),
    ("DOC_PAGE, 2, 0, 0, 9, 1, 2, 3", "160"),
    ("DOC_PAGE, 2, 0, 77, 9, 1, 2, 3", "160"),
    ("DOC_PAGE, 2, 1, 77, 9, 1, 2, 3", "160"),
    ("DOC_PAGE, 2, 1, 0, 9, 1, 0, 3", "160"),
    ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 0", "160"),
    ("DOC_PAGE, 2, 1, 0, 0, 1, 2, 3", "160"),
    ("DOC_PAGE, 2, 1, 0, 9, 0, 2, 3", "160"),
    ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 3", "160"),
    ("DOC_PAGE, 0, 1, 7, 20, 10, 0, 8", "0"),
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 0", "0"),
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 8", "160"),
    ("DOC_PAGE, 0, 1, 7, 0, 10, 5, 8", "0"),
    ("DOC_PAGE, 0, 0, 7, 20, 0, 5, 8", "0"),
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 8", "160"),
    ("DOC_PAGE, 1, 1, 9, 5, 5, 0, 7", "160"),
    ("DOC_PAGE, 1, 1, 9, 5, 5, 3, 7", "160"),
    ("DOC_PAGE, 1, 1, 9, 0, 5, 3, 7", "160"),
    ("DOC_PAGE, 1, 1, 9, 5, 5, 3, 7", "160"),
]
i6 = s.index("// 6. Pinning restamps:")
j6 = s.index("// 7. Chrome stamps:")
region = s[i6:j6]
parts = re.split(r"(?=stamp_image\()", region)
assert len(parts) - 1 == len(sec6_expect), (len(parts) - 1, len(sec6_expect))
out = [parts[0]]
for idx, (chunk, (args, expect)) in enumerate(zip(parts[1:], sec6_expect)):
    assert args in chunk[:80], (idx, args, chunk[:120])
    pat = re.compile(r"(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0\) == )\d+")
    chunk2, n = pat.subn(r"\g<1>" + expect, chunk, count=1)
    assert n == 1, (idx, args)
    out.append(chunk2)
s = s[:i6] + "".join(out) + s[j6:]

# sec6 bg-adopted-again block: second headline figure (==24, inside check first term)
s = s.replace(
    "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&\n              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=",
    "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=", 1)

# --- sec3/sec4/sec5 headline page figures: base==0 -> 160 (first HEAD figure per section)
for sec_start, sec_end in [
    ("// 3. Owned adopted stamp:", "// 4. Owned failed stamp:"),
    ("// 4. Owned failed stamp:", "// 5. Background stamp"),
    ("// 5. Background stamp", "// 6. Pinning restamps:"),
]:
    i = s.index(sec_start); j = s.index(sec_end)
    r = s[i:j]
    r = r.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&",
                  "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&", 1)
    s = s[:i] + r + s[j:]

# --- sec7 headline: chrome ==8 -> ==0, page ==0 -> ==160 (first two HEAD figures)
i7 = s.index("// 7. Chrome stamps:")
j7 = s.index("// 8. Out-of-range")
r7 = s[i7:j7]
r7 = r7.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&",
                "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&", 1)
r7 = r7.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&",
                "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&", 1)
s = s[:i7] + r7 + s[j7:]

# --- sec8: page==0 -> 160, chrome==8 -> 0
s = s.replace("page_own_id_both == 0 && chrome_own_id_both == 8 &&",
              "page_own_id_both == 160 && chrome_own_id_both == 0 &&")

# --- sec9: chrome ==8 -> ==0 (all remaining HEAD chrome figures)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&",
              "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&")

p.write_text(s)
print(f"OK changed={s!=orig} bytes={len(s)}")
for tok in ("op 326 page", "op 326 chrome", "op 326 identical", "op 326 ignores", "op 326 reads"):
    if tok in s:
        print("RESIDUAL:", repr(tok), s.count(tok))
for m in re.finditer(r"UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) == (\d+)", s):
    print("FIG", m.group(1), m.group(2))
