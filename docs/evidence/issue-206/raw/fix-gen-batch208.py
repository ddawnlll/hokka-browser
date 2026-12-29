#!/usr/bin/env python3
"""Surgical figures fix for fbgbothidc judge (batch 208).
Figures from probe-batch208.log (0 MISMATCH): op330 page pred =
0 everywhere except 1 at bg-failed-img77 stamp (sec6 4th restamp);
chrome pred = 1 at chrome bg-failed-img5 stamp, 0 at chrome
bg-adopted-img5 stamp. In the judge the chrome section carries a
single combined check after BOTH chrome stamps (bg adopted), so
chrome figure there is 0; partition there is 0+1==1 vs op227.
Sec8 far-args figure: page 0 / chrome 0 (after adopted stamp).
Sec9 reset: page 0 / chrome 0 (chrome bg adopted). Reload: 0/0.
The 160 figures (batch207 headline) become 0, except sec6 4th
stamp (bg failed img77) which becomes 1. The extra img_id-0
re-pin stamp (inserted by gen) stays 0.
Partition parent already op227 (replace in gen phase 1).
Inside-parent: sec6 3rd stamp (bg adopted img77 again) carries
HEAD <= DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES (op320) from the
batch207 base -> retarget to op312 (DOC_IMAGE_FAILED_BG_BOTH_COUNT).
Prose messages updated in the same pass."""
import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/fbgbothidc_route_doc_test.c"
s = p.read_text()
orig = s
HEAD = "DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT"

prose = [
    ("// 1. Fresh loads: op 329 0/0 (no record at both dims), op 276 0/0,",
     "// 1. Fresh loads: op 330 0/0 (no record at both dims), op 227 0/0,"),
    ('"fresh loads: op 329 page 0 / chrome 0 (no both dims yet), op 276 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"',
     '"fresh loads: op 330 page 0 / chrome 0 (no both dims yet), op 227 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"'),
    ('"op 329 identical from chrome selection (fresh figures)"', '"op 330 identical from chrome selection (fresh figures)"'),
    ('"op 329 identical from page selection (selection-independent)"', '"op 330 identical from page selection (selection-independent)"'),
    ("// 3. Owned adopted stamp: op 329 climbs to 160 (owned idx0\n    //    weighs here by decoded bytes), op 253 to 1, op 276 to\n    //    160 (owned idx0 carries the img_id+both decoded bytes).",
     "// 3. Owned adopted stamp: op 330 holds at 0 (owned),\n    //    op 253 to 1, op 227 holds at 0 (no failed adopted\n    //    record yet)."),
    ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 329 page 160 (owned record with img_id weighs here by decoded bytes; op 326 holds at 0), op 253 pinned 1, partition 160+0==160"',
     '"page idx0 owned adopted img7 nat20x10 dec5x8: op 330 page 0 still (owned record never weighs here; op 227 holds at 0), op 253 pinned 1, partition 0+0==0"'),
    ("// 4. Owned failed stamp: op 329 holds at 160, op 253 climbs to 2,",
     "// 4. Owned failed stamp: op 330 holds at 0, op 253 climbs to 2,"),
    ('"page idx1 owned failed img9 nat5x5 dec3x7: op 329 page 160 still (failed owned record never weighs here; op 276 holds at 160, op 275 holds at 800, op 227 counts 1), op 253 pinned 2, op 211 pinned 1, partition 160+0==160"',
     '"page idx1 owned failed img9 nat5x5 dec3x7: op 330 page 0 still (failed owned record never weighs here; op 227 counts 1, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0+1==1"'),
    ("// 5. Background stamp (failed, img 0): op 329 holds at 160 (failed",
     "// 5. Background stamp (failed, img 0): op 330 holds at 0 (failed"),
    ('"page idx2 bg failed img0 nat9x1 dec2x3: op 329 page 160 still (owner gate drops the bg record here; op 312 counts 1), op 253 pinned 3, partition 160+0==160"',
     '"page idx2 bg failed img0 nat9x1 dec2x3: op 330 page 0 still (img_id gate drops the bg record here while op 312 counts 1; op 227 holds at 1), op 253 pinned 3, partition 0+1==1"'),
    ("// 6. Pinning restamps: bg adopted img77 (op 329 holds at 160 —\n    //    the owner gate holds the bg record out here; op 312 falls\n    //    to 0, op 326 climbs to 24), bg adopted img0 (op 329 holds\n    //    at 160 while op 326 falls to 0 and op 323 still weighs the\n    //    bg record at 24), bg adopted img77 again (holds at 160),\n    //    bg failed img77 (holds at 160 — the failed gate drops the\n    //    bg record from op 326), bg dec_w 0 / dec_h 0 / nat_w 0 /\n    //    nat_h 0 failed restamps (hold at 160), bg restored-failed\n    //    (holds at 160), owned idx0 dec/nat zero restamps (fall to\n    //    0) + restores (back to 160), owned idx1 dec/nat zero\n    //    restamps (hold at 160 — idx0 holds).",
     "// 6. Pinning restamps: bg adopted img77 (op 330 holds at 0 —\n    //    the failed gate holds the bg record out here; op 312\n    //    falls to 0, op 324 climbs to 1), bg adopted img0 (holds\n    //    at 0), bg adopted img77 again (holds at 0), bg failed\n    //    img77 (climbs to 1 — the failed bg record with identity\n    //    weighs here; op 312 counts 1, op 227 counts 2), bg\n    //    failed img0 again (falls to 0 — the img_id gate; op 312\n    //    still counts 1), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0\n    //    failed restamps (hold at 0), bg restored-failed (holds\n    //    at 0), owned idx0/idx1 dec/nat zero restamps + restores\n    //    (hold at 0 — owned stamps move nothing here)."),
    ('"page idx2 bg adopted img77 not-failed: op 329 page 160 still (owner gate holds the bg record out here; op 312 falls to 0, op 326 weighs 24), partition 160+24==184"',
     '"page idx2 bg adopted img77 not-failed: op 330 page 0 still (failed gate holds the bg record out here; op 312 falls to 0, op 324 counts 1), partition 0+1==1"'),
    ('"page idx2 bg adopted img0 not-failed: op 329 page 160 still (owner gate holds the bg record out here while op 321 still counts 1 and op 326 falls to 0 at the img_id gate; op 276 falls to 160), partition 160+0==160"',
     '"page idx2 bg adopted img0 not-failed: op 330 page 0 still (failed gate holds the bg record out here while op 321 still counts 1; op 227 holds at 1), partition 0+1==1"'),
    ('"page idx2 bg adopted img77 again: op 329 page 160 still (bg img_id restored weighs in op 326, not here; op 323 24, op 325 36, op 324 1), partition 160+24==184"',
     '"page idx2 bg adopted img77 again: op 330 page 0 still (failed gate holds the bg record out here; op 324 counts 1, op 312 falls to 0), partition 0+1==1"'),
    ('"page idx2 bg failed img77: op 329 page 160 still (owner gate holds the bg record out here; op 312 counts 1, op 227 counts 2), partition 160+0==160"',
     '"page idx2 bg failed img77: op 330 page 1 (failed bg record with img_id weighs here; op 312 counts 1, op 227 counts 2), partition 1+1==2"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x3 (img_id gate re-pin): op 329 page 160 still (bg img_id-0 stamp adds nothing here; op 312 counts 1, op 227 counts 1), partition 160+0==160"',
     '"page idx2 bg failed img0 nat9x1 dec2x3 (img_id gate re-pin): op 330 page 0 still (img_id gate drops the bg record here while op 312 still counts 1; op 227 counts 1), partition 0+1==1"'),
    ('"page idx2 bg failed img0 nat9x1 dec0x3: op 329 page 160 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"',
     '"page idx2 bg failed img0 nat9x1 dec0x3: op 330 page 0 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x0: op 329 page 160 still (bg dec_h zero stamp moves nothing here)"',
     '"page idx2 bg failed img0 nat9x1 dec2x0: op 330 page 0 still (bg dec_h zero stamp moves nothing here)"'),
    ('"page idx2 bg failed img0 nat0x1 dec2x3: op 329 page 160 still (bg nat zero stamp moves nothing here)"',
     '"page idx2 bg failed img0 nat0x1 dec2x3: op 330 page 0 still (bg nat zero stamp moves nothing here)"'),
    ('"page idx2 bg failed img0 nat9x0 dec2x3: op 329 page 160 still (bg nat_h zero stamp moves nothing here)"',
     '"page idx2 bg failed img0 nat9x0 dec2x3: op 330 page 0 still (bg nat_h zero stamp moves nothing here)"'),
    ('"page idx2 bg restored-failed nat9x1 dec2x3: op 329 page 160 still (bg restored-failed moves nothing here; op 312 back to 1, op 289 pinned 36), partition 160+0==160"',
     '"page idx2 bg restored-failed nat9x1 dec2x3: op 330 page 0 still (img_id gate holds the bg record out here; op 312 back to 1, op 289 pinned 36), partition 0+1==1"'),
    ('"page idx0 owned img7 nat20x10 dec0x8: op 329 page 0 (owned record at dec_w 0 drops here; op 276 falls to 0 beside it)"',
     '"page idx0 owned img7 nat20x10 dec0x8: op 330 page 0 still (owned stamps move nothing here; op 227 holds at 1 beside it)"'),
    ('"page idx0 owned img7 nat20x10 dec5x0: op 329 page 0 still (owned record at dec_h 0 drops here)"',
     '"page idx0 owned img7 nat20x10 dec5x0: op 330 page 0 still (owned stamps move nothing here)"'),
    ('"page idx0 owned restored nat20x10 dec5x8: op 329 page 160 (owned restored weighs here again), op 253 pinned 3"',
     '"page idx0 owned restored nat20x10 dec5x8: op 330 page 0 still (owned restored moves nothing here), op 253 pinned 3"'),
    ('"page idx0 owned img7 nat0x10 dec5x8: op 329 page 0 (owned record at nat_w 0 drops here)"',
     '"page idx0 owned img7 nat0x10 dec5x8: op 330 page 0 still (owned stamps move nothing here)"'),
    ('"page idx0 owned img7 nat20x0 dec5x8: op 329 page 0 still (owned record at nat_h 0 drops here)"',
     '"page idx0 owned img7 nat20x0 dec5x8: op 330 page 0 still (owned stamps move nothing here)"'),
    ('"page idx0 owned restored2 nat20x10 dec5x8: op 329 page 160 (owned restored weighs here again), op 253 pinned 3"',
     '"page idx0 owned restored2 nat20x10 dec5x8: op 330 page 0 still (owned restored moves nothing here), op 253 pinned 3"'),
    ('"page idx1 owned failed img9 nat5x5 dec0x7: op 329 page 160 still (owned idx0 holds; op 227 falls to 0 beside it)"',
     '"page idx1 owned failed img9 nat5x5 dec0x7: op 330 page 0 still (owned stamps move nothing here; op 227 falls to 0 beside it)"'),
    ('"page idx1 owned failed restored nat5x5 dec3x7: op 329 page 160 still, partition 160+0==160"',
     '"page idx1 owned failed restored nat5x5 dec3x7: op 330 page 0 still, partition 0+1==1"'),
    ('"page idx1 owned failed img9 nat0x5 dec3x7: op 329 page 160 still (owned idx0 holds; op 227 falls to 0 beside it)"',
     '"page idx1 owned failed img9 nat0x5 dec3x7: op 330 page 0 still (owned stamps move nothing here; op 227 falls to 0 beside it)"'),
    ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 329 page 160 still, partition 160+0==160"',
     '"page idx1 owned failed restored2 nat5x5 dec3x7: op 330 page 0 still, partition 0+1==1"'),
    ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img5 nat6x3 dec2x1: op 329 chrome 0 (owner gate holds the bg record out here; op 276 chrome 8 owned-side 0, op 326 chrome 8), op 329 page 160 still, partition 0+8==8 chrome"',
     '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img5 nat6x3 dec2x1: op 330 chrome 0 (failed gate holds the bg record out here; op 227 chrome 1 owned-side, op 324 counts 1), op 330 page 0 still, partition 0+1==1 chrome"'),
    ('"out-of-range stamp moves nothing; op 329 ignores arg1/arg2/arg_bytes (160/0); unknown doc answers 0"',
     '"out-of-range stamp moves nothing; op 330 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0"'),
    ('"page reset: op 329 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"',
     '"page reset: op 330 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"'),
    ('"page reload: op 329 page 0 restored (records re-registered unstamped at load), partition 0+0==0"',
     '"page reload: op 330 page 0 restored (records re-registered unstamped at load), partition 0+0==0"'),
    ('"pure-read control: repeated op 329 reads move nothing"',
     '"pure-read control: repeated op 330 reads move nothing"'),
    ("// 7. Chrome stamps: owned failed + bg adopted with img_id\n    //    (op 329 chrome 0 — the owner gate; op 326 chrome 8).",
     "// 7. Chrome stamps: owned failed + bg adopted with img_id\n    //    (op 330 chrome 0 — the failed gate; op 324 counts 1)."),
    ("// 8. Out-of-range stamp moves nothing; far args ignored\n    //    (op 329 page 160 / chrome 0).",
     "// 8. Out-of-range stamp moves nothing; far args ignored\n    //    (op 330 page 0 / chrome 0)."),
    ("// 9. Lifecycle: routed reset clears page only; reload restamps\n    //    fresh (op 329 page 160 -> 0 -> 0).",
     "// 9. Lifecycle: routed reset clears page only; reload restamps\n    //    fresh (op 330 page 0 -> 0 -> 0)."),
    ("// 10. Pure-read control (op 329 reads move nothing).",
     "// 10. Pure-read control (op 330 reads move nothing)."),
]
for a, b in prose:
    if a not in s:
        print("MISSING prose:", a[:90])
    s = s.replace(a, b)

# --- sec6 headline figures by stamp order (probe table) ---
# stamp sequence in judge sec6 (20 restamps incl. inserted img0 re-pin):
sec6_expect = [
    ("DOC_PAGE, 2, 0, 77, 9, 1, 2, 3", "0"),    # bg adopted img77
    ("DOC_PAGE, 2, 0, 0, 9, 1, 2, 3", "0"),     # bg adopted img0
    ("DOC_PAGE, 2, 0, 77, 9, 1, 2, 3", "0"),    # bg adopted img77 again
    ("DOC_PAGE, 2, 1, 77, 9, 1, 2, 3", "1"),    # bg FAILED img77 -> climbs
    ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 3", "0"),     # bg failed img0 re-pin (inserted)
    ("DOC_PAGE, 2, 1, 0, 9, 1, 0, 3", "0"),     # bg failed dec_w0
    ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 0", "0"),     # bg failed dec_h0
    ("DOC_PAGE, 2, 1, 0, 0, 1, 2, 3", "0"),     # bg failed nat_w0
    ("DOC_PAGE, 2, 1, 0, 9, 0, 2, 3", "0"),     # bg failed nat_h0
    ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 3", "0"),     # bg restored-failed
    ("DOC_PAGE, 0, 1, 7, 20, 10, 0, 8", "0"),   # owned idx0 dec_w0 failed
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 0", "0"),   # owned idx0 dec_h0
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 8", "0"),   # owned idx0 restored
    ("DOC_PAGE, 0, 1, 7, 0, 10, 5, 8", "0"),    # owned idx0 nat_w0 failed
    ("DOC_PAGE, 0, 0, 7, 20, 0, 5, 8", "0"),    # owned idx0 nat_h0
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 8", "0"),   # owned idx0 restored2
    ("DOC_PAGE, 1, 1, 9, 5, 5, 0, 7", "0"),     # owned idx1 dec_w0 failed
    ("DOC_PAGE, 1, 1, 9, 5, 5, 3, 7", "0"),     # owned idx1 restored
    ("DOC_PAGE, 1, 1, 9, 0, 5, 3, 7", "0"),     # owned idx1 nat_w0 failed
    ("DOC_PAGE, 1, 1, 9, 5, 5, 3, 7", "0"),     # owned idx1 restored2
]
i6 = s.index("// 6. Pinning restamps:")
j6 = s.index("// 7. Chrome stamps:")
region = s[i6:j6]
parts = re.split(r"(?=stamp_image\()", region)
n_stamps = len(parts) - 1
print("sec6 stamps:", n_stamps, "expect:", len(sec6_expect))
assert n_stamps == len(sec6_expect), (n_stamps, len(sec6_expect))
out = [parts[0]]
for idx, (chunk, (args, expect)) in enumerate(zip(parts[1:], sec6_expect)):
    assert args in chunk[:80], (idx, args, chunk[:140])
    pat = re.compile(r"(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0\) == )\d+")
    chunk2, n = pat.subn(r"\g<1>" + expect, chunk, count=1)
    assert n == 1, (idx, args)
    out.append(chunk2)
s = s[:i6] + "".join(out) + s[j6:]

# inside-parent (sec6 bg-adopted-again): HEAD <= OWNED_BOTH_DEC (320) -> FAILED_BG_BOTH (312), with HEAD==0
s = s.replace(
    "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 160 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=", 1)
# retarget right-hand inside parent op320 -> op312 (single occurrence in that check)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&", 1)

# --- sec3/sec4/sec5 headline page figures 160 -> 0 (first HEAD figure per section) ---
for sec_start, sec_end in [
    ("// 3. Owned adopted stamp:", "// 4. Owned failed stamp:"),
    ("// 4. Owned failed stamp:", "// 5. Background stamp"),
    ("// 5. Background stamp", "// 6. Pinning restamps:"),
]:
    i = s.index(sec_start); j = s.index(sec_end)
    r = s[i:j]
    r = r.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 160 &&",
                  "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&", 1)
    s = s[:i] + r + s[j:]

# --- sec7 headline: page ==160 -> ==0 (chrome already ==0) ---
i7 = s.index("// 7. Chrome stamps:")
j7 = s.index("// 8. Out-of-range")
r7 = s[i7:j7]
r7 = r7.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 160 &&",
                "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&", 1)
s = s[:i7] + r7 + s[j7:]

# --- sec8: page==160 -> 0 ---
s = s.replace("page_fbg_id_both == 160 && chrome_fbg_id_both == 0 &&",
              "page_fbg_id_both == 0 && chrome_fbg_id_both == 0 &&")

p.write_text(s)
print(f"OK changed={s!=orig} bytes={len(s)}")
for tok in ("op 329 page", "op 329 chrome", "op 329 identical", "op 329 ignores", "op 329 reads", "== 160 &&"):
    if tok in s:
        print("RESIDUAL:", repr(tok), s.count(tok))
for m in re.finditer(r"(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_(PAGE|CHROME), 0, 0, 0\) == )(\d+)", s):
    print("FIG", m.group(2), m.group(3))
