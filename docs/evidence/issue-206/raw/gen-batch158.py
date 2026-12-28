#!/usr/bin/env python3
"""Batch158 RED judge generation (derived from batch157 judge).

Batch 158 = numeric op 280: TOTAL decoded-gated NATURAL bytes
(dec_w!=0 && dec_h!=0, ANY failed, ANY img_id, NO nat term) --
the ungated twin of batch142 op264 (unfailed) / op235 (failed);
nat-charge twin inside the dec-gated ungated family; parent
for the img_id separation is op247 (partition op264+op235==op280
holds on EVERY stamp; op247 falls to 800 at the img_id-0 stamp
where op280 stands at 836 -- the pinned img_id separation).

Derived from batch157 judge (unfailedidnatcnt, op279):
  - protagonist macro DOC_IMAGE_UNFAILED_IDNAT_CNT (279) ->
    new DOC_IMAGE_TOTAL_DECNAT_BYTES (280), kept as pinned
    predecessor; protagonist check blocks relabelled op280 with
    values 0/800/900/836/800/800/800/800/800/64 in place of
    0/1/1/1/1/1/1/1/0/0 (probe-batch158 pins 264+235);
  - titles unfailedidnatcnt (17) -> totaldecnatb (12);
    page279.png->page280.png etc (same length);
    fresh cores probe158: page 1376, chrome 1278, fused 2654.
Stage-label pairs derived from batch157 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailedidnatcnt_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedidnatcnt_route_doc_test.c", "totaldecnatb_route_doc_test.c")
s = s.replace("unfailedidnatcnt", "totaldecnatb")
s = s.replace("page279.png", "page280.png").replace("page2-279.png", "page2-280.png").replace("chrome279.png", "chrome280.png")

# --- protagonist define: add op280 after the op279 define ---
s = s.replace(
"""// Batch-157 unfailed-image img_id+natural-gated count
// (failed == 0 with an img_id at natural dims; NO decoded-dims
// term).
#define DOC_IMAGE_UNFAILED_IDNAT_CNT 279u""",
"""// Batch-157 unfailed-image img_id+natural-gated count
// (failed == 0 with an img_id at natural dims; NO decoded-dims
// term). (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDNAT_CNT 279u

// Batch-158 total-image decoded-gated natural bytes
// (dec_w != 0 && dec_h != 0; NO failed term, NO img_id term,
// NO natural-dims term).
#define DOC_IMAGE_TOTAL_DECNAT_BYTES 280u""")
assert s.count("#define DOC_IMAGE_TOTAL_DECNAT_BYTES 280u") == 1

# --- fresh cores: titles shrink 17->12 chars; probe158 measured
# page 1376 / chrome 1278 / fused 2654 ---
assert s.count("#define PAGE_CORE_FRESH    1380ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1282ULL") == 1
s = s.replace("#define PAGE_CORE_FRESH    1380ULL", "#define PAGE_CORE_FRESH    1376ULL")
s = s.replace("#define CHROME_CORE_FRESH  1282ULL", "#define CHROME_CORE_FRESH  1278ULL")
for a, b in [("page 1380, chrome 1282, fused 2662/1282", "page 1376, chrome 1278, fused 2654/1278"),
             ("page 1380 / chrome 1282", "page 1376 / chrome 1278"),
             ("2662 = 1380+1282", "2654 = 1376+1278"),
             ("page fused\n// op 19 under page selection 2662 = 1380+1282, chrome 1282",
              "page fused\n// op 19 under page selection 2654 = 1376+1278, chrome 1278"),
             ("(page 2662 = 1380+1282, chrome\n    //    1282", "(page 2654 = 1376+1278, chrome\n    //    1278"),
             ("2662/1282", "2654/1278")]:
    s = s.replace(a, b)

# --- protagonist blocks: relabel 279->280 inside blocks that use
# the protagonist macro, swap macro, restamp values ---
# Order of protagonist stage blocks in the batch157 judge:
# fresh(0), fresh-chrome-sel(0), fresh-page-sel(0), idx0(1),
# idx1-failed9(1), img0(1), nat0x5(1), nat5x0(1), dec0x9(1),
# dec3x0(1), idx0-restamp(0), chrome(0), far-args(0),
# pure-reads(0), reset(0), reload(0), unknown(0), far-arg(0)
NEWVALS = [0, 0, 0, 800, 900, 836, 800, 800, 800, 800, 800, 64, 0, 0, 0, 0, None, 0, 0]
lines = s.split("\n")
# group macro lines by their enclosing check( block: page+chrome
# lines of one block share a check start.
blocks = []  # (check_start_line_idx, [macro_line_idxs])
i = 0
while i < len(lines):
    if "DOC_IMAGE_UNFAILED_IDNAT_CNT" in lines[i] and "#define" not in lines[i]:
        j = i
        while j >= 0 and "check(" not in lines[j]:
            j -= 1
        grp = [k for k in range(j, i + 1)
               if "DOC_IMAGE_UNFAILED_IDNAT_CNT" in lines[k] and "#define" not in lines[k]]
        # also pull following chrome/far-arg lines of same block
        k = i + 1
        while k < len(lines) and "DOC_IMAGE_UNFAILED_IDNAT_CNT" in lines[k]:
            grp.append(k); k += 1
        blocks.append((j, grp))
        i = (grp[-1] + 1) if grp else i + 1
        continue
    i += 1
print("protagonist blocks found:", len(blocks), [(b[0] + 1, [g + 1 for g in b[1]]) for b in blocks])
assert len(blocks) == len(NEWVALS), (len(blocks), len(NEWVALS))
# restamp values first (macro still old name), from last block backwards
import re as _re
for (j, grp), val in zip(blocks, NEWVALS):
    done = False
    if val is None:
        print("skip save-progress decl block check@", j + 1)
        continue
    for i in grp:
        m = _re.search(r"(DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_PAGE, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i] = lines[i][:m.start(2)] + str(val) + lines[i][m.end(2):]
            print("block check@", j + 1, "page line", i + 1, "val", m.group(2), "->", val)
            done = True
            break
    if not done:
        print("NO numeric val in block check@", j + 1, [lines[g][:100] for g in grp])
s = "\n".join(lines)
# now swap protagonist macro -> new macro everywhere except the
# define block (which now contains both defines; the 279 define
# line itself must stay). Swap all uses: replace macro name in
# code contexts, then restore the pinned-predecessor define.
s = s.replace("DOC_IMAGE_UNFAILED_IDNAT_CNT", "DOC_IMAGE_TOTAL_DECNAT_BYTES")
s = s.replace("#define DOC_IMAGE_TOTAL_DECNAT_BYTES 279u", "#define DOC_IMAGE_UNFAILED_IDNAT_CNT 279u")
print("TOTAL_DECNAT refs:", s.count("DOC_IMAGE_TOTAL_DECNAT_BYTES"),
      "UNFAILED_IDNAT_CNT refs:", s.count("DOC_IMAGE_UNFAILED_IDNAT_CNT"))
assert s.count("#define DOC_IMAGE_UNFAILED_IDNAT_CNT 279u") == 1
assert s.count("#define DOC_IMAGE_TOTAL_DECNAT_BYTES 280u") == 1

pathlib.Path("judges/multidoc/totaldecnatb_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/totaldecnatb_route_doc_test.c len", len(s))
