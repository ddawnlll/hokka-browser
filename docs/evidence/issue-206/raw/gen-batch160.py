#!/usr/bin/env python3
"""Batch160 RED judge generation (derived from batch159 judge).

Batch 160 = numeric op 282: TOTAL natural-gated NATURAL bytes
(nat_w!=0 && nat_h!=0, ANY failed, ANY img_id, NO dec term) --
the ungated twin of op267 (unfailed) / op241 (failed);
nat-charge twin of batch158 op280's gate-swap; parent op249
is ungated (partition op267+op241==op282 holds on EVERY stamp;
nat gate drops idx1 at nat0x5/nat5x0 (800) and holds it at
dec0x9/dec3x0 (900) where op280 falls to 800 -- the dec
separation).

Derived from batch159 judge (totaldecdecb, op281):
  - protagonist macro DOC_IMAGE_TOTAL_DECDEC_BYTES (281) ->
    new DOC_IMAGE_TOTAL_NATNAT_BYTES (282), kept as pinned
    predecessor; protagonist values 0/800/900/836/800/800/
    900/900/900/64 in place of probe-batch159 pins
    (0/160/244/184/244/244/160/160/160/48);
  - titles totaldecdecb (12) -> totalnatnatb (12);
    page281.png->page282.png etc (same length);
    fresh cores probe160: page 1376, chrome 1278, fused 2654
    (same-length titles, measured in probe160 log);
Stage-label pairs derived from batch159 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib, re

old = pathlib.Path("judges/multidoc/totaldecdecb_route_doc_test.c").read_text()
s = old
s = s.replace("totaldecdecb_route_doc_test.c", "totalnatnatb_route_doc_test.c")
s = s.replace("totaldecdecb", "totalnatnatb")
s = s.replace("page281.png", "page282.png").replace("page2-281.png", "page2-282.png").replace("chrome281.png", "chrome282.png")

# --- protagonist define: add op282 after the op281 define ---
s = s.replace(
"""// Batch-159 total-image decoded-gated decoded bytes
// (dec_w != 0 && dec_h != 0; NO failed term, NO img_id term,
// NO natural-dims term).
#define DOC_IMAGE_TOTAL_DECDEC_BYTES 281u""",
"""// Batch-159 total-image decoded-gated decoded bytes
// (dec_w != 0 && dec_h != 0; NO failed term, NO img_id term,
// NO natural-dims term). (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_DECDEC_BYTES 281u

// Batch-160 total-image natural-gated natural bytes
// (nat_w != 0 && nat_h != 0; NO failed term, NO img_id term,
// NO decoded-dims term).
#define DOC_IMAGE_TOTAL_NATNAT_BYTES 282u""")
assert s.count("#define DOC_IMAGE_TOTAL_NATNAT_BYTES 282u") == 1

# --- fresh cores unchanged (same-length titles); assert probe values ---
assert s.count("#define PAGE_CORE_FRESH    1376ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1278ULL") == 1

# --- protagonist blocks: group by enclosing check( ---
# NEWVALS = page value per protagonist block (17 blocks as in batch159 judge:
# block16 is the unknown-doc leg at 0; page values per probe160 stages:
# fresh 0/0/0, adopted 800, failed 900, img0 836, nat0x5 800, nat5x0 800,
# dec0x9 900, dec3x0 900, restamp-failed 900, chrome-stage page 900 chrome 64,
# far-args 900/64, pure 900/64, reset 0/64, reload 0/64, unknown 0.
NEWVALS = [0, 0, 0, 800, 900, 836, 800, 800, 900, 900, 900, 900, 900, 900, 0, 0, 0]
NEWCHROME = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 64, 64, 64, 64, 64, 0]
lines = s.split("\n")
blocks = []
i = 0
while i < len(lines):
    if "DOC_IMAGE_TOTAL_DECDEC_BYTES" in lines[i] and "#define" not in lines[i] and "page_total_dec_dec_bytes" not in lines[i] and "chrome_total_dec_dec_bytes" not in lines[i] and "DOC_IMAGE_TOTAL_NATNAT_BYTES" not in lines[i]:
        j = i
        while j >= 0 and "check(" not in lines[j]:
            j -= 1
        grp = [k for k in range(j, i + 1)
               if "DOC_IMAGE_TOTAL_DECDEC_BYTES" in lines[k] and "#define" not in lines[k] and "page_total" not in lines[k] and "chrome_total" not in lines[k]]
        k = i + 1
        while k < len(lines) and "DOC_IMAGE_TOTAL_DECDEC_BYTES" in lines[k]:
            grp.append(k); k += 1
        blocks.append((j, grp))
        i = (grp[-1] + 1) if grp else i + 1
        continue
    i += 1
print("protagonist blocks found:", len(blocks), [(b[0] + 1, [g + 1 for g in b[1]]) for b in blocks])
assert len(blocks) == len(NEWVALS), (len(blocks), len(NEWVALS))
for (j, grp), val, cval in zip(blocks, NEWVALS, NEWCHROME):
    for i in grp:
        m = re.search(r"(DOC_IMAGE_TOTAL_DECDEC_BYTES, DOC_PAGE, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i] = lines[i][:m.start(2)] + str(val) + lines[i][m.end(2):]
            print("block check@", j + 1, "page line", i + 1, "val", m.group(2), "->", val)
            break
    for i in grp:
        m = re.search(r"(DOC_IMAGE_TOTAL_DECDEC_BYTES, DOC_CHROME, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i] = lines[i][:m.start(2)] + str(cval) + lines[i][m.end(2):]
            print("block check@", j + 1, "chrome line", i + 1, "val", m.group(2), "->", cval)
            break
# far-args line inside block12: DOC_PAGE, 4242u ... == 160 -> 900
lines2 = lines
found = False
for i, l in enumerate(lines2):
    if "DOC_IMAGE_TOTAL_DECDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160" in l:
        lines2[i] = l.replace("== 160", "== 900")
        print("far-args page fixed at", i + 1)
        found = True
        break
assert found, "far-args page line not found"
s = "\n".join(lines)
# swap protagonist macro -> new macro everywhere, restore pinned define
s = s.replace("DOC_IMAGE_TOTAL_DECDEC_BYTES", "DOC_IMAGE_TOTAL_NATNAT_BYTES")
s = s.replace("#define DOC_IMAGE_TOTAL_NATNAT_BYTES 281u", "#define DOC_IMAGE_TOTAL_DECDEC_BYTES 281u")
print("TOTAL_NATNAT refs:", s.count("DOC_IMAGE_TOTAL_NATNAT_BYTES"),
      "TOTAL_DECDEC refs:", s.count("DOC_IMAGE_TOTAL_DECDEC_BYTES"))
assert s.count("#define DOC_IMAGE_TOTAL_DECDEC_BYTES 281u") == 1
assert s.count("#define DOC_IMAGE_TOTAL_NATNAT_BYTES 282u") == 1
# save-progress vars: page_total_dec_dec_bytes -> page_total_nat_nat_bytes etc.
s = s.replace("page_total_dec_dec_bytes", "page_total_nat_nat_bytes").replace("chrome_total_dec_dec_bytes", "chrome_total_nat_nat_bytes")
pathlib.Path("judges/multidoc/totalnatnatb_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/totalnatnatb_route_doc_test.c len", len(s))
