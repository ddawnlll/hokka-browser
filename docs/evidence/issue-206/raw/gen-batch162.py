#!/usr/bin/env python3
"""Batch162 RED judge generation (derived from batch161 judge).

Batch 162 = numeric op 284: TOTAL image RECORD COUNT
(every record, ANY failed, ANY img_id, NO nat/dec terms, charge 1) --
the ungated count twin of op256 (unfailed) / op211 (failed);
count twin of batch158 op249's gate; partition op256+op211==op284==op5
holds on EVERY stamp (fresh 2/1: 2+0==2, 1+0==1; adopted 2+0==2;
failed idx1 1+1==2; img0 1+1==2 -- partition holds vs op243 at 1,
op5 at 2 -- the img_id separation; nat0x5/nat5x0 1+1==2 and
dec0x9/dec3x0 1+1==2 -- NO gate drops idx1, beside op252 falling
to 1 at nat-zero and op251 falling to 1 at dec-zero -- the
nat/dec separations; restamp-failed 0+2==2, chrome 0+1==1).
Reset: page 0/chrome 1; reload restores page 2/chrome 1 (fresh
records counted at once, op256 back to 2).

Derived from batch161 judge (totalnatdecb, op283):
  - protagonist macro DOC_IMAGE_TOTAL_NATDEC_BYTES (283) ->
    new DOC_IMAGE_TOTAL_COUNT (284), kept as pinned
    predecessor; protagonist values 2/1 per probe162 stages
    in place of batch161 pins
    (0/0/0, 160, 244, 184, 160, 160, 160, 160, 160, 48);
  - titles totalnatdecb (12) -> totalimgcntb (12);
    page283.png->page284.png etc (same length);
    fresh cores probe162: page 1376, chrome 1278, fused 2654
    (same-length titles, measured in probe162 log).
Stage-label pairs derived from batch161 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib, re

old = pathlib.Path("judges/multidoc/totalnatdecb_route_doc_test.c").read_text()
s = old
s = s.replace("totalnatdecb_route_doc_test.c", "totalimgcntb_route_doc_test.c")
s = s.replace("totalnatdecb", "totalimgcntb")
s = s.replace("page283.png", "page284.png").replace("page2-283.png", "page2-284.png").replace("chrome283.png", "chrome284.png")

# --- protagonist define: add op284 after the op283 define ---
s = s.replace(
"""// Batch-161 total-image natural-gated decoded bytes
// (nat_w != 0 && nat_h != 0; NO failed term, NO img_id term,
// charge dec_w*dec_h*4).
#define DOC_IMAGE_TOTAL_NATDEC_BYTES 283u""",
"""// Batch-161 total-image natural-gated decoded bytes
// (nat_w != 0 && nat_h != 0; NO failed term, NO img_id term,
// charge dec_w*dec_h*4). (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_NATDEC_BYTES 283u

// Batch-162 total-image record count
// (every record; NO failed term, NO img_id term, NO nat term,
// NO dec term, charge 1).
#define DOC_IMAGE_TOTAL_COUNT 284u""")
assert s.count("#define DOC_IMAGE_TOTAL_COUNT 284u") == 1

# --- fresh cores unchanged (same-length titles); assert probe values ---
assert s.count("#define PAGE_CORE_FRESH    1376ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1278ULL") == 1

# --- protagonist blocks: group by enclosing check( ---
# NEWVALS = page value per protagonist block (17 blocks as in batch161 judge:
# block16 is the unknown-doc leg at 0; page values per probe162 stages:
# fresh 2/2/2, adopted 2, failed 2, img0 2, nat0x5 2, nat5x0 2,
# dec0x9 2, dec3x0 2, restamp-failed 2, chrome-stage page 2 chrome 1,
# far-args 2/1, pure 2/1, reset 0/1, reload 2/1, unknown 0.
NEWVALS = [2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 0, 2, 0]
NEWCHROME = [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0]
lines = s.split("\n")
blocks = []
i = 0
while i < len(lines):
    if "DOC_IMAGE_TOTAL_NATDEC_BYTES" in lines[i] and "#define" not in lines[i] and "page_total_nat_dec_bytes" not in lines[i] and "chrome_total_nat_dec_bytes" not in lines[i] and "DOC_IMAGE_TOTAL_COUNT" not in lines[i]:
        j = i
        while j >= 0 and "check(" not in lines[j]:
            j -= 1
        grp = [k for k in range(j, i + 1)
               if "DOC_IMAGE_TOTAL_NATDEC_BYTES" in lines[k] and "#define" not in lines[k] and "page_total" not in lines[k] and "chrome_total" not in lines[k]]
        k = i + 1
        while k < len(lines) and "DOC_IMAGE_TOTAL_NATDEC_BYTES" in lines[k]:
            grp.append(k); k += 1
        blocks.append((j, grp))
        i = (grp[-1] + 1) if grp else i + 1
        continue
    i += 1
print("protagonist blocks found:", len(blocks), [(b[0] + 1, [g + 1 for g in b[1]]) for b in blocks])
assert len(blocks) == len(NEWVALS), (len(blocks), len(NEWVALS))
for (j, grp), val, cval in zip(blocks, NEWVALS, NEWCHROME):
    for i in grp:
        m = re.search(r"(DOC_IMAGE_TOTAL_NATDEC_BYTES, DOC_PAGE, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i] = lines[i][:m.start(2)] + str(val) + lines[i][m.end(2):]
            print("block check@", j + 1, "page line", i + 1, "val", m.group(2), "->", val)
            break
    for i in grp:
        m = re.search(r"(DOC_IMAGE_TOTAL_NATDEC_BYTES, DOC_CHROME, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i] = lines[i][:m.start(2)] + str(cval) + lines[i][m.end(2):]
            print("block check@", j + 1, "chrome line", i + 1, "val", m.group(2), "->", cval)
            break
# far-args line inside block12: DOC_PAGE, 4242u ... == 900 -> 160
lines2 = lines
found = False
for i, l in enumerate(lines2):
    if "DOC_IMAGE_TOTAL_NATDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160" in l:
        lines2[i] = l.replace("== 160", "== 2")
        print("far-args page fixed at", i + 1)
        found = True
        break
assert found, "far-args page line not found"
s = "\n".join(lines)
# swap protagonist macro -> new macro everywhere, restore pinned define
s = s.replace("DOC_IMAGE_TOTAL_NATDEC_BYTES", "DOC_IMAGE_TOTAL_COUNT")
s = s.replace("#define DOC_IMAGE_TOTAL_COUNT 283u", "#define DOC_IMAGE_TOTAL_NATDEC_BYTES 283u")
print("TOTAL_COUNT refs:", s.count("DOC_IMAGE_TOTAL_COUNT"),
      "TOTAL_NATDEC refs:", s.count("DOC_IMAGE_TOTAL_NATDEC_BYTES"))
assert s.count("#define DOC_IMAGE_TOTAL_NATDEC_BYTES 283u") == 1
assert s.count("#define DOC_IMAGE_TOTAL_COUNT 284u") == 1
# save-progress vars: page_total_nat_dec_bytes -> page_total_count etc.
s = s.replace("page_total_nat_dec_bytes", "page_total_count").replace("chrome_total_nat_dec_bytes", "chrome_total_count")
pathlib.Path("judges/multidoc/totalimgcntb_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/totalimgcntb_route_doc_test.c len", len(s))
