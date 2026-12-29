#!/usr/bin/env python3
"""Batch198 stage2: retarget numeric expectations + messages in uownbothdb
judge from probe-batch198 uownDB values; rewire second partition rhs op234->op263.
OK lines (stage,page,chrome,uownDB,op311,unfbgDB,op263) transcribed from
probe-batch198.log doc0 rows in order. Cross-checked: uownDB+op317==op311 and
uownDB+unfbgDB==op263 on every stamp (0 MISMATCH).
Order mirrors fownbothdb stages: fresh, selection, adopted, owned-failed,
bg-failed, idx1-restamp, bg-adopted, bg-decw0, bg-dech0, bg-natw0, bg-nath0,
bg-restored, idx0-decw0-failed, idx0-dech0, idx0-restored, idx0-natw0-failed,
idx0-nath0, idx0-restored2, idx1-decw0-failed, idx1-dech0-failed,
idx1-restored, idx1-natw0-failed, idx1-nath0-failed, idx1-restored2,
chrome stamps (chrome,page), reset (page,chrome), reload (page,chrome)."""
import pathlib, re

p = pathlib.Path("judges/multidoc/uownbothdb_route_doc_test.c")
s = p.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:180]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:140]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:180]
    s = s.replace(old, new)

# ---- partition-2 RHS: op234 (FAILED_BOTH_DEC_BYTES) -> op263 in the
# expressions that pair TARGET token with a bg scan.
pat = re.compile(r"(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) \+\s*\n\s*(?:unfailed_bg_both_dec_scan|failed_bg_both_dec_scan)\(DOC_(?:PAGE|CHROME)\) ==\s*\n\s*hokka_doc_state_op\(DOC_IMAGE_)FAILED_BOTH_DEC_BYTES")
s2, n = pat.subn(r"\1UNFAILED_BOTH_DEC_BYTES", s)
assert n >= 4, f"partition2 rewires {n}"
print("partition2 rhs rewires:", n)
s = s2

# ---- numeric retargets in order of appearance ----
# (index in occurrence order of "TARGET, DOC_x, 0,0,0) == N")
targets = [
    0, 0, 0, 0, 0, 0,              # 0-5 fresh + selection (6 occurrences)
    160, 0,                           # 6,7 adopted idx0
    160, 0,                           # 8,9 owned-failed stamp
    160, 0,                           # 10,11 bg failed stamp
    160,                              # 12 idx1 img0 restamp
    160, 0,                           # 13,14 bg adopted
    160,                              # 15 bg decw0
    160,                              # 16 bg dech0
    160,                              # 17 bg natw0
    160,                              # 18 bg nath0
    160,                              # 19 bg restored
    0,                                # 20 idx0 decw0 failed
    0,                                # 21 idx0 dech0 adopted
    160,                              # 22 idx0 restored
    0,                                # 23 idx0 natw0 failed
    0,                                # 24 idx0 nath0 adopted
    160,                              # 25 idx0 restored2
    160,                              # 26 idx1 decw0 failed (holds)
    160,                              # 27 idx1 dech0 failed (holds)
    160,                              # 28 idx1 restored (holds)
    160,                              # 29 idx1 natw0 failed (holds)
    160,                              # 30 idx1 nath0 failed (holds)
    160,                              # 31 idx1 restored2
    0, 160,                           # 32 chrome0, 33 page (chrome stamp check)
    0, 0,                             # 34 reset page, 35 reset chrome
    0, 0,                             # 36 reload page, 37 reload chrome
]
occ = list(re.finditer(r"DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) == (\d+)", s))
print("occurrences:", len(occ), "targets:", len(targets))
assert len(occ) == len(targets), f"{len(occ)} vs {len(targets)}"
for m, tv in zip(reversed(occ), reversed(targets)):
    a, b = m.span(2)
    s = s[:a] + str(tv) + s[b:]

# ---- messages: wholesale rewrites by anchored old->new (probe-batch198 values) ----
M = [
 ("op 317 page 0 still (unfailed owned record never weighs here)",
  "op 320 page 160 (unfailed owned record weighs here)"),
 ("page idx1 owned failed img9 nat5x5 dec3x7: op 317 page 84 (failed owned record weighs here; op 311 holds at 244, op 316 weighs 100), op 253 pinned 2, op 211 pinned 1, partitions 84+160==244 / 84+0==84",
  "page idx1 owned failed img9 nat5x5 dec3x7: op 320 page 160 still (failed owned record never weighs here; op 311 holds at 244, op 317 weighs 84), op 253 pinned 2, op 211 pinned 1, partitions 160+84==244 / 160+0==160"),
 ("page idx2 bg failed img0 nat9x1 dec2x3: op 317 page 84 still (ownerless record never weighs here), op 253 pinned 3, partitions 84+160==244 / 84+24==108",
  "page idx2 bg failed img0 nat9x1 dec2x3: op 320 page 160 still (ownerless record never weighs here), op 253 pinned 3, partitions 160+84==244 / 160+0==160"),
 ("page idx1 restamped img0: op 317 page 84 still (img_id stamps move nothing here), partition 84+160==244",
  "page idx1 restamped img0: op 320 page 160 still (img_id stamps move nothing here), partition 160+84==244"),
 ("page idx2 bg adopted img77 not-failed: op 317 page 84 still (bg stamp moves nothing here; op 311 holds at 244), partitions 84+160==244 / 84+0==84",
  "page idx2 bg adopted img77 not-failed: op 320 page 160 still (bg stamp moves nothing here; op 311 holds at 244), partitions 160+84==244 / 160+24==184"),
 ("page idx2 bg failed img0 nat9x1 dec0x3: op 317 page 84 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partition 84+160==244",
  "page idx2 bg failed img0 nat9x1 dec0x3: op 320 page 160 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partition 160+84==244"),
 ("page idx2 bg failed img0 nat9x1 dec2x0: op 317 page 84 still (ownerless record never weighs here; op 300 holds at 1)",
  "page idx2 bg failed img0 nat9x1 dec2x0: op 320 page 160 still (ownerless record never weighs here; op 300 holds at 1)"),
 ("page idx2 bg failed img0 nat0x1 dec2x3: op 317 page 84 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partition 84+160==244",
  "page idx2 bg failed img0 nat0x1 dec2x3: op 320 page 160 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partition 160+84==244"),
 ("page idx2 bg failed img0 nat9x0 dec2x3: op 317 page 84 still (ownerless record never weighs here)",
  "page idx2 bg failed img0 nat9x0 dec2x3: op 320 page 160 still (ownerless record never weighs here)"),
 ("page idx2 bg restored nat9x1 dec2x3: op 317 page 84 still, op 289 pinned 36",
  "page idx2 bg restored nat9x1 dec2x3: op 320 page 160 still, op 289 pinned 36"),
 ("page idx0 owned img7 nat20x10 dec0x8: op 317 page 84 still (dec gate drops the failed re-stamp here; op 311 falls to 84 beside it), partitions 84+0==84 / 84+24==108",
  "page idx0 owned img7 nat20x10 dec0x8: op 320 page 0 (dec gate drops the failed re-stamp here; op 311 falls to 84 beside it), partitions 0+84==84 / 0+0==0"),
 ("page idx0 owned img7 nat20x10 dec5x0: op 317 page 84 (adopted re-stamp drops the owned record here; op 311 holds at 84)",
  "page idx0 owned img7 nat20x10 dec5x0: op 320 page 0 still (adopted re-stamp drops the owned record here; op 311 holds at 84)"),
 ("page idx0 owned restored nat20x10 dec5x8: op 317 page 84 still (unfailed owned record never weighs here)",
  "page idx0 owned restored nat20x10 dec5x8: op 320 page 160 restored (unfailed owned record weighs here)"),
 ("page idx0 owned img7 nat0x10 dec5x8: op 317 page 84 still (nat gate drops the failed re-stamp here; op 311 falls to 84 beside it)",
  "page idx0 owned img7 nat0x10 dec5x8: op 320 page 0 (nat gate drops the failed re-stamp here; op 311 falls to 84 beside it)"),
 ("page idx0 owned img7 nat20x0 dec5x8: op 317 page 84 (adopted re-stamp drops the owned record here; op 311 holds at 84)",
  "page idx0 owned img7 nat20x0 dec5x8: op 320 page 0 still (adopted re-stamp drops the owned record here; op 311 holds at 84)"),
 ("page idx0 owned restored2 nat20x10 dec5x8: op 317 page 84 still, op 253 pinned 3",
  "page idx0 owned restored2 nat20x10 dec5x8: op 320 page 160 restored, op 253 pinned 3"),
 ("page idx1 owned failed img9 nat5x5 dec0x7: op 317 page 0 (dec gate drops the failed record itself; op 304 holds at 900 beside it), partitions 0+160==160 / 0+24==24",
  "page idx1 owned failed img9 nat5x5 dec0x7: op 320 page 160 still (dec gate drops the failed record itself, which never weighed here; op 304 holds at 900 beside it), partitions 160+0==160 / 160+0==160"),
 ("page idx1 owned failed img9 nat5x5 dec3x0: op 317 page 0 still (dec_h gate drops the failed record itself; op 304 holds at 900)",
  "page idx1 owned failed img9 nat5x5 dec3x0: op 320 page 160 still (dec_h gate drops the failed record itself, which never weighed here; op 304 holds at 900)"),
 ("page idx1 owned failed restored nat5x5 dec3x7: op 317 page 84 restored, partition 84+160==244",
  "page idx1 owned failed restored nat5x5 dec3x7: op 320 page 160 still, partition 160+84==244"),
 ("page idx1 owned failed img9 nat0x5 dec3x7: op 317 page 0 (nat gate drops the failed record itself), partitions 0+160==160 / 0+24==24",
  "page idx1 owned failed img9 nat0x5 dec3x7: op 320 page 160 still (nat gate drops the failed record itself, which never weighed here), partitions 160+0==160 / 160+0==160"),
 ("page idx1 owned failed img9 nat5x0 dec3x7: op 317 page 0 still (nat_h gate drops the failed record itself)",
  "page idx1 owned failed img9 nat5x0 dec3x7: op 320 page 160 still (nat_h gate drops the failed record itself, which never weighed here)"),
 ("page idx1 owned failed restored2 nat5x5 dec3x7: op 317 page 84 restored, partitions 84+160==244 / 84+24==108",
  "page idx1 owned failed restored2 nat5x5 dec3x7: op 320 page 160 still, partitions 160+84==244 / 160+0==160"),
 ("chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 317 chrome 48 (failed owned record weighs here; op 314 holds at 0) / page 84 still, partitions 48+0==48 / 48+0==48 chrome",
  "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 320 chrome 0 (failed owned record never weighs here; op 311 holds at 48, op 317 weighs 48) / page 160 still, partitions 0+48==48 / 0+8==8 chrome"),
 ("op 317 ignores arg1/arg2/arg_bytes (84/48)",
  "op 320 ignores arg1/arg2/arg_bytes (160/0)"),
 ("page_bg_both == 84 && chrome_bg_both == 48",
  "page_bg_both == 160 && chrome_bg_both == 0"),
 ("page reset: op 317 page 0 (records cleared outright), chrome 48 still (failed owned record stands); closed-document op 118 answers 0 not NONE_U32",
  "page reset: op 320 page 0 (records cleared outright), chrome 0 still (failed owned record never weighed here); closed-document op 118 answers 0 not NONE_U32"),
 ("page reload: op 317 page 0 restored (records re-registered unstamped at load), partition 0+0==0",
  "page reload: op 320 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0"),
]
for a, b in M:
    rep(a, b)

repall('"op 317 identical from chrome selection (fresh figures)"', '"op 320 identical from chrome selection (fresh figures)"')
repall('"op 317 identical from page selection (selection-independent)"', '"op 320 identical from page selection (selection-independent)"')
repall('"pure-read control: repeated op 317 reads move nothing"', '"pure-read control: repeated op 320 reads move nothing"')
for a, b in [
 ("// 1. Fresh loads: op 317 0/0", "// 1. Fresh loads: op 320 0/0"),
 ("// 3. Owned adopted stamp: op 317 holds 0, op 253 climbs to 1.", "// 3. Owned adopted stamp: op 320 climbs to 160, op 253 climbs to 1."),
 ("// 4. Owned failed stamp: op 317 climbs to 84, op 253 climbs to 2 (NO failed term on parent).", "// 4. Owned failed stamp: op 320 holds at 160, op 253 climbs to 2 (NO failed term on parent)."),
 ("// 5. Background stamp (failed, img 0): op 317 holds at 84 (ownerless record", "// 5. Background stamp (failed, img 0): op 320 holds at 160 (ownerless record"),
]:
    rep(a, b)

rep("""    // 6. Pinning restamps: owned img0 (holds at 84), bg adopted img77 (holds
    //    at 84), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 84 — the
    //    ownerless gate), bg restored (holds), owned idx0 dec_w 0 failed
    //    (holds at 84, the dec gate drops the re-stamp; op 297 falls to 1),
    //    owned dec_h 0 adopted (holds), owned restored, owned nat_w 0 failed
    //    (holds, the nat gate drops the re-stamp), owned nat_h 0 adopted
    //    (holds), owned restored, then the failed-owned idx1 dec/nat zero
    //    restamps (fall to 0 — the gates drop the record itself) + restores.""",
"""    // 6. Pinning restamps: owned img0 (holds at 160), bg adopted img77 (holds
    //    at 160), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 160 — the
    //    ownerless gate), bg restored (holds), owned idx0 dec_w 0 failed
    //    (falls to 0, the dec gate drops the re-stamp; op 297 falls to 1),
    //    owned dec_h 0 adopted (holds at 0), owned restored, owned nat_w 0
    //    failed (falls to 0, the nat gate drops the re-stamp), owned nat_h 0
    //    adopted (holds at 0), owned restored, then the failed-owned idx1
    //    dec/nat zero restamps (hold at 160 — the gates drop the failed
    //    record itself, which never weighed here) + restores.""")

p.write_text(s)
print("stage2 ok; op320 msgs:", s.count("op 320"))
print("remaining op 317 target mentions (should be partition refs only):", s.count("op 317"))
