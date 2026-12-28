#!/usr/bin/env python3
"""Batch161 RED judge generation (derived from batch160 judge).

Batch 161 = numeric op 283: TOTAL natural-gated DECODED bytes
(nat_w!=0 && nat_h!=0, ANY failed, ANY img_id, charge dec_w*dec_h*4) --
the ungated twin of op266 (unfailed) / op237 (failed);
dec-charge twin of batch160 op282's gate-swap; parent op250
is ungated (partition op266+op237==op283 holds on EVERY stamp;
nat gate drops idx1 at nat0x5/nat5x0 (160) and holds it at
dec0x9/dec3x0 (160, zero term) beside op281 falling to 160 too --
dec separation vs op281/op280; hold on zero term);
img0 partition holds 160+24==184 vs op240 (img_id-gated twin
at 160) and op250 at 184 -- the img_id separation.

Derived from batch160 judge (totalnatnatb, op282):
  - protagonist macro DOC_IMAGE_TOTAL_NATNAT_BYTES (282) ->
    new DOC_IMAGE_TOTAL_NATDEC_BYTES (283), kept as pinned
    predecessor; protagonist values 0/160/244/184/160/160/
    160/160/160/48 in place of batch160 pins
    (0/800/900/836/800/800/900/900/900/64);
  - titles totalnatnatb (12) -> totalnatdecb (12);
    page282.png->page283.png etc (same length);
    fresh cores probe161: page 1376, chrome 1278, fused 2654
    (same-length titles, measured in probe161 log).
Stage-label pairs derived from batch160 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib, re

old = pathlib.Path("judges/multidoc/totalnatnatb_route_doc_test.c").read_text()
s = old
s = s.replace("totalnatnatb_route_doc_test.c", "totalnatdecb_route_doc_test.c")
s = s.replace("totalnatnatb", "totalnatdecb")
s = s.replace("page282.png", "page283.png").replace("page2-282.png", "page2-283.png").replace("chrome282.png", "chrome283.png")

# --- protagonist define: add op283 after the op282 define ---
s = s.replace(
"""// Batch-160 total-image natural-gated natural bytes
// (nat_w != 0 && nat_h != 0; NO failed term, NO img_id term,
// NO decoded-dims term).
#define DOC_IMAGE_TOTAL_NATNAT_BYTES 282u""",
"""// Batch-160 total-image natural-gated natural bytes
// (nat_w != 0 && nat_h != 0; NO failed term, NO img_id term,
// NO decoded-dims term). (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_NATNAT_BYTES 282u

// Batch-161 total-image natural-gated decoded bytes
// (nat_w != 0 && nat_h != 0; NO failed term, NO img_id term,
// charge dec_w*dec_h*4).
#define DOC_IMAGE_TOTAL_NATDEC_BYTES 283u""")
assert s.count("#define DOC_IMAGE_TOTAL_NATDEC_BYTES 283u") == 1

# --- fresh cores unchanged (same-length titles); assert probe values ---
assert s.count("#define PAGE_CORE_FRESH    1376ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1278ULL") == 1

# --- protagonist blocks: group by enclosing check( ---
# NEWVALS = page value per protagonist block (17 blocks as in batch160 judge:
# block16 is the unknown-doc leg at 0; page values per probe161 stages:
# fresh 0/0/0, adopted 160, failed 244, img0 184, nat0x5 160, nat5x0 160,
# dec0x9 160, dec3x0 160, restamp-failed 160, chrome-stage page 160 chrome 48,
# far-args 160/48, pure 160/48, reset 0/48, reload 0/48, unknown 0.
NEWVALS = [0, 0, 0, 160, 244, 184, 160, 160, 160, 160, 160, 160, 160, 160, 0, 0, 0]
NEWCHROME = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 48, 48, 48, 48, 48, 0]
lines = s.split("\n")
blocks = []
i = 0
while i < len(lines):
    if "DOC_IMAGE_TOTAL_NATNAT_BYTES" in lines[i] and "#define" not in lines[i] and "page_total_nat_nat_bytes" not in lines[i] and "chrome_total_nat_nat_bytes" not in lines[i] and "DOC_IMAGE_TOTAL_NATDEC_BYTES" not in lines[i]:
        j = i
        while j >= 0 and "check(" not in lines[j]:
            j -= 1
        grp = [k for k in range(j, i + 1)
               if "DOC_IMAGE_TOTAL_NATNAT_BYTES" in lines[k] and "#define" not in lines[k] and "page_total" not in lines[k] and "chrome_total" not in lines[k]]
        k = i + 1
        while k < len(lines) and "DOC_IMAGE_TOTAL_NATNAT_BYTES" in lines[k]:
            grp.append(k); k += 1
        blocks.append((j, grp))
        i = (grp[-1] + 1) if grp else i + 1
        continue
    i += 1
print("protagonist blocks found:", len(blocks), [(b[0] + 1, [g + 1 for g in b[1]]) for b in blocks])
assert len(blocks) == len(NEWVALS), (len(blocks), len(NEWVALS))
for (j, grp), val, cval in zip(blocks, NEWVALS, NEWCHROME):
    for i in grp:
        m = re.search(r"(DOC_IMAGE_TOTAL_NATNAT_BYTES, DOC_PAGE, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i] = lines[i][:m.start(2)] + str(val) + lines[i][m.end(2):]
            print("block check@", j + 1, "page line", i + 1, "val", m.group(2), "->", val)
            break
    for i in grp:
        m = re.search(r"(DOC_IMAGE_TOTAL_NATNAT_BYTES, DOC_CHROME, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i] = lines[i][:m.start(2)] + str(cval) + lines[i][m.end(2):]
            print("block check@", j + 1, "chrome line", i + 1, "val", m.group(2), "->", cval)
            break
# far-args line inside block12: DOC_PAGE, 4242u ... == 900 -> 160
lines2 = lines
found = False
for i, l in enumerate(lines2):
    if "DOC_IMAGE_TOTAL_NATNAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900" in l:
        lines2[i] = l.replace("== 900", "== 160")
        print("far-args page fixed at", i + 1)
        found = True
        break
assert found, "far-args page line not found"
s = "\n".join(lines)
# swap protagonist macro -> new macro everywhere, restore pinned define
s = s.replace("DOC_IMAGE_TOTAL_NATNAT_BYTES", "DOC_IMAGE_TOTAL_NATDEC_BYTES")
s = s.replace("#define DOC_IMAGE_TOTAL_NATDEC_BYTES 282u", "#define DOC_IMAGE_TOTAL_NATNAT_BYTES 282u")
print("TOTAL_NATDEC refs:", s.count("DOC_IMAGE_TOTAL_NATDEC_BYTES"),
      "TOTAL_NATNAT refs:", s.count("DOC_IMAGE_TOTAL_NATNAT_BYTES"))
assert s.count("#define DOC_IMAGE_TOTAL_NATNAT_BYTES 282u") == 1
assert s.count("#define DOC_IMAGE_TOTAL_NATDEC_BYTES 283u") == 1
# save-progress vars: page_total_nat_nat_bytes -> page_total_nat_dec_bytes etc.
s = s.replace("page_total_nat_nat_bytes", "page_total_nat_dec_bytes").replace("chrome_total_nat_nat_bytes", "chrome_total_nat_dec_bytes")
pathlib.Path("judges/multidoc/totalnatdecb_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/totalnatdecb_route_doc_test.c len", len(s))
