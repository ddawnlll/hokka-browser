#!/usr/bin/env python3
"""Batch159 RED judge generation (derived from batch158 judge).

Batch 159 = numeric op 281: TOTAL decoded-gated DECODED bytes
(dec_w!=0 && dec_h!=0, ANY failed, ANY img_id, NO nat term) --
the ungated twin of batch143 op265 (unfailed) / op236 (failed);
dec-charge twin of batch158 op280 on the same gate; parent
op248 is img_id-gated (partition op265+op236==op281 holds on
EVERY stamp; op248 falls to 160 at img_id-0 where op281 is 184).

Derived from batch158 judge (totaldecnatb, op280):
  - protagonist macro DOC_IMAGE_TOTAL_DECNAT_BYTES (280) ->
    new DOC_IMAGE_TOTAL_DECDEC_BYTES (281), kept as pinned
    predecessor; protagonist values 0/160/244/184/244/244/
    160/160/160/48 in place of 0/800/900/836/800/800/800/
    800/800/64 (probe-batch159 pins 265+236);
  - titles totaldecnatb (12) -> totaldecdecb (12);
    page280.png->page281.png etc (same length);
    fresh cores probe159: page 1376, chrome 1278, fused 2654
    (same-length titles, re-measured in probe159 log).
Stage-label pairs derived from batch158 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib, re

old = pathlib.Path("judges/multidoc/totaldecnatb_route_doc_test.c").read_text()
s = old
s = s.replace("totaldecnatb_route_doc_test.c", "totaldecdecb_route_doc_test.c")
s = s.replace("totaldecnatb", "totaldecdecb")
s = s.replace("page280.png", "page281.png").replace("page2-280.png", "page2-281.png").replace("chrome280.png", "chrome281.png")

# --- protagonist define: add op281 after the op280 define ---
s = s.replace(
"""// Batch-158 total-image decoded-gated natural bytes
// (dec_w != 0 && dec_h != 0; NO failed term, NO img_id term,
// NO natural-dims term).
#define DOC_IMAGE_TOTAL_DECNAT_BYTES 280u""",
"""// Batch-158 total-image decoded-gated natural bytes
// (dec_w != 0 && dec_h != 0; NO failed term, NO img_id term,
// NO natural-dims term). (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_DECNAT_BYTES 280u

// Batch-159 total-image decoded-gated decoded bytes
// (dec_w != 0 && dec_h != 0; NO failed term, NO img_id term,
// NO natural-dims term).
#define DOC_IMAGE_TOTAL_DECDEC_BYTES 281u""")
assert s.count("#define DOC_IMAGE_TOTAL_DECDEC_BYTES 281u") == 1

# --- fresh cores unchanged (same-length titles); assert probe values ---
assert s.count("#define PAGE_CORE_FRESH    1376ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1278ULL") == 1

# --- protagonist blocks: group by enclosing check( ---
NEWVALS = [0, 0, 0, 160, 244, 184, 244, 244, 160, 160, 160, 48, 0, 0, 0, 0, None, 0, 0]
lines = s.split("\n")
blocks = []
i = 0
while i < len(lines):
    if "DOC_IMAGE_TOTAL_DECNAT_BYTES" in lines[i] and "#define" not in lines[i]:
        j = i
        while j >= 0 and "check(" not in lines[j]:
            j -= 1
        grp = [k for k in range(j, i + 1)
               if "DOC_IMAGE_TOTAL_DECNAT_BYTES" in lines[k] and "#define" not in lines[k]]
        k = i + 1
        while k < len(lines) and "DOC_IMAGE_TOTAL_DECNAT_BYTES" in lines[k]:
            grp.append(k); k += 1
        blocks.append((j, grp))
        i = (grp[-1] + 1) if grp else i + 1
        continue
    i += 1
print("protagonist blocks found:", len(blocks), [(b[0] + 1, [g + 1 for g in b[1]]) for b in blocks])
assert len(blocks) == len(NEWVALS), (len(blocks), len(NEWVALS))
for (j, grp), val in zip(blocks, NEWVALS):
    if val is None:
        print("skip save-progress decl block check@", j + 1)
        continue
    done = False
    for i in grp:
        m = re.search(r"(DOC_IMAGE_TOTAL_DECNAT_BYTES, DOC_PAGE, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i] = lines[i][:m.start(2)] + str(val) + lines[i][m.end(2):]
            print("block check@", j + 1, "page line", i + 1, "val", m.group(2), "->", val)
            done = True
            break
    if not done:
        print("NO numeric val in block check@", j + 1, [lines[g][:100] for g in grp])
s = "\n".join(lines)
# chrome block fix: the chrome-stage block got page=48; true page=160 chrome=48
assert s.count("DOC_IMAGE_TOTAL_DECNAT_BYTES, DOC_PAGE, 0, 0, 0) == 48") == 1
s = s.replace("DOC_IMAGE_TOTAL_DECNAT_BYTES, DOC_PAGE, 0, 0, 0) == 48",
              "DOC_IMAGE_TOTAL_DECNAT_BYTES, DOC_PAGE, 0, 0, 0) == 160")
# swap protagonist macro -> new macro everywhere, restore pinned define
s = s.replace("DOC_IMAGE_TOTAL_DECNAT_BYTES", "DOC_IMAGE_TOTAL_DECDEC_BYTES")
s = s.replace("#define DOC_IMAGE_TOTAL_DECDEC_BYTES 280u", "#define DOC_IMAGE_TOTAL_DECNAT_BYTES 280u")
print("TOTAL_DECDEC refs:", s.count("DOC_IMAGE_TOTAL_DECDEC_BYTES"),
      "TOTAL_DECNAT refs:", s.count("DOC_IMAGE_TOTAL_DECNAT_BYTES"))
assert s.count("#define DOC_IMAGE_TOTAL_DECNAT_BYTES 280u") == 1
assert s.count("#define DOC_IMAGE_TOTAL_DECDEC_BYTES 281u") == 1
# chrome line of chrome block: page 160 now, chrome line still == 0 -> == 48
lines = s.split("\n")
for i, l in enumerate(lines):
    if "DOC_IMAGE_TOTAL_DECDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160" in l and "DOC_IMAGE_TOTAL_DECDEC_BYTES, DOC_CHROME, 0, 0, 0) == 0" in lines[i+1]:
        # only the chrome-stage block has page160 with chrome0 among decdec? fresh/dec blocks also. Identify by following FAILED_N == 2
        if "DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2" in lines[i+3]:
            lines[i+1] = re.sub(r"== 0", "== 48", lines[i+1], count=1)
            print("chrome block fixed at", i + 1, lines[i+1].strip())
            break
s = "\n".join(lines)

pathlib.Path("judges/multidoc/totaldecdecb_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/totaldecdecb_route_doc_test.c len", len(s))
