#!/usr/bin/env python3
"""Batch197 stage2: retarget numeric expectations + messages in uownbothnb
judge from probe-batch197 uownNB values; rewire second partition rhs op233->op262.
OK lines (stage,page,chrome,uownNB,op310,unfbgNB,op262) transcribed from
probe-batch197.log doc0 rows in order. Cross-checked: uownNB+op316==op310 and
uownNB+unfbgNB==op262 on every stamp (0 MISMATCH)."""
import pathlib, re

p = pathlib.Path("judges/multidoc/uownbothnb_route_doc_test.c")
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

# ---- partition-2 RHS: op233 (FAILED_BOTH_NAT_BYTES) -> op262 in the two
# expressions that pair TARGET token with a bg scan. Handled textually:
# forms are  TARGET +\n<scan> ==\n hokka...DOC_IMAGE_FAILED_BOTH_NAT_BYTES
# Replace every such paired RHS (scan either name) using regex.
pat = re.compile(r"(DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) \+\s*\n\s*(?:unfailed_bg_both_nat_scan|failed_bg_both_nat_scan)\(DOC_(?:PAGE|CHROME)\) ==\s*\n\s*hokka_doc_state_op\(DOC_IMAGE_)FAILED_BOTH_NAT_BYTES")
s2, n = pat.subn(r"\1UNFAILED_BOTH_NAT_BYTES", s)
assert n >= 4, f"partition2 rewires {n}"
print("partition2 rhs rewires:", n)
s = s2

# ---- numeric retargets in order of appearance ----
# (index in occurrence order of "TARGET, DOC_x, 0,0,0) == N")
targets = [
    # fresh 0/0 x4 (main, sel-chrome, sel-page, adopted both checks use 0/0 then 800/0 below)
    0, 0, 0, 0, 0, 0,              # 0-5 fresh + selection (6 occurrences)
    800, 0,                           # 6,7 adopted idx0
    800, 0,                           # 8,9 owned-failed stamp
    800, 0,                           # 10,11 bg failed stamp
    800,                              # 12 idx1 img0 restamp
    800, 0,                           # 13,14 bg adopted
    800,                              # 15 bg decw0
    800,                              # 16 bg dech0
    800,                              # 17 bg natw0
    800,                              # 18 bg nath0
    800,                              # 19 bg restored
    0,                                # 20 idx0 decw0 failed
    0,                                # 21 idx0 dech0 adopted
    800,                              # 22 idx0 restored
    0,                                # 23 idx0 natw0 failed
    0,                                # 24 idx0 nath0 adopted
    800,                              # 25 idx0 restored2
    800,                              # 26 idx1 decw0 failed (holds)
    800,                              # 27 idx1 dech0 failed (holds)
    800,                              # 28 idx1 restored (holds)
    800,                              # 29 idx1 natw0 failed (holds)
    800,                              # 30 idx1 nath0 failed (holds)
    800,                              # 31 idx1 restored2
    0, 800,                           # 32 chrome0, 33 page (chrome stamp check)
    0, 0,                             # 34 reset page, 35 reset chrome
    0, 0,                             # 36 reload page, 37 reload chrome
]
occ = list(re.finditer(r"DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) == (\d+)", s))
print("occurrences:", len(occ), "targets:", len(targets))
assert len(occ) == len(targets), f"{len(occ)} vs {len(targets)}"
# apply from last to first to keep offsets
for m, tv in zip(reversed(occ), reversed(targets)):
    a, b = m.span(2)
    s = s[:a] + str(tv) + s[b:]

# ---- messages: wholesale rewrites by anchored old->new ----
M = [
 ("op 316 page 0 still (unfailed owned record never weighs here)",
  "op 319 page 800 (unfailed owned record weighs here)"),
 ("page idx1 owned failed img9 nat5x5 dec3x7: op 316 page 100 (failed owned record weighs here; op 310 holds at 900, op 315 counts 1), op 253 pinned 2, op 211 pinned 1, partitions 100+800==900 / 100+0==100",
  "page idx1 owned failed img9 nat5x5 dec3x7: op 319 page 800 still (failed owned record never weighs here; op 310 holds at 900, op 316 weighs 100), op 253 pinned 2, op 211 pinned 1, partitions 800+100==900 / 800+0==800"),
 ("page idx2 bg failed img0 nat9x1 dec2x3: op 316 page 100 still (ownerless record never weighs here), op 253 pinned 3, partitions 100+800==900 / 100+36==136",
  "page idx2 bg failed img0 nat9x1 dec2x3: op 319 page 800 still (ownerless record never weighs here), op 253 pinned 3, partitions 800+100==900 / 800+0==800"),
 ("page idx1 restamped img0: op 316 page 100 still (img_id stamps move nothing here), partition 100+800==900",
  "page idx1 restamped img0: op 319 page 800 still (img_id stamps move nothing here), partition 800+100==900"),
 ("page idx2 bg adopted img77 not-failed: op 316 page 100 still (bg stamp moves nothing here; op 310 holds at 900), partitions 100+800==900 / 100+0==100",
  "page idx2 bg adopted img77 not-failed: op 319 page 800 still (bg stamp moves nothing here; op 310 holds at 900), partitions 800+100==900 / 800+36==836"),
 ("page idx2 bg failed img0 nat9x1 dec0x3: op 316 page 100 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partition 100+800==900",
  "page idx2 bg failed img0 nat9x1 dec0x3: op 319 page 800 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partition 800+100==900"),
 ("page idx2 bg failed img0 nat9x1 dec2x0: op 316 page 100 still (ownerless record never weighs here; op 300 holds at 1)",
  "page idx2 bg failed img0 nat9x1 dec2x0: op 319 page 800 still (ownerless record never weighs here; op 300 holds at 1)"),
 ("page idx2 bg failed img0 nat0x1 dec2x3: op 316 page 100 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partition 100+800==900",
  "page idx2 bg failed img0 nat0x1 dec2x3: op 319 page 800 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partition 800+100==900"),
 ("page idx2 bg failed img0 nat9x0 dec2x3: op 316 page 100 still (ownerless record never weighs here)",
  "page idx2 bg failed img0 nat9x0 dec2x3: op 319 page 800 still (ownerless record never weighs here)"),
 ("page idx2 bg restored nat9x1 dec2x3: op 316 page 100 still, op 289 pinned 36",
  "page idx2 bg restored nat9x1 dec2x3: op 319 page 800 still, op 289 pinned 36"),
 ("page idx0 owned img7 nat20x10 dec0x8: op 316 page 100 still (dec gate drops the failed re-stamp here; op 310 falls to 100 beside it), partitions 100+0==100 / 100+36==136",
  "page idx0 owned img7 nat20x10 dec0x8: op 319 page 0 (dec gate drops the failed re-stamp here; op 310 falls to 100 beside it), partitions 0+100==100 / 0+0==0"),
 ("page idx0 owned img7 nat20x10 dec5x0: op 316 page 100 (adopted re-stamp drops the owned record here; op 310 holds at 100)",
  "page idx0 owned img7 nat20x10 dec5x0: op 319 page 0 still (adopted re-stamp drops the owned record here; op 310 holds at 100)"),
 ("page idx0 owned restored nat20x10 dec5x8: op 316 page 100 still (unfailed owned record never weighs here)",
  "page idx0 owned restored nat20x10 dec5x8: op 319 page 800 restored (unfailed owned record weighs here)"),
 ("page idx0 owned img7 nat0x10 dec5x8: op 316 page 100 still (nat gate drops the failed re-stamp here; op 310 falls to 100 beside it)",
  "page idx0 owned img7 nat0x10 dec5x8: op 319 page 0 (nat gate drops the failed re-stamp here; op 310 falls to 100 beside it)"),
 ("page idx0 owned img7 nat20x0 dec5x8: op 316 page 100 (adopted re-stamp drops the owned record here; op 310 holds at 100)",
  "page idx0 owned img7 nat20x0 dec5x8: op 319 page 0 still (adopted re-stamp drops the owned record here; op 310 holds at 100)"),
 ("page idx0 owned restored2 nat20x10 dec5x8: op 316 page 100 still, op 253 pinned 3",
  "page idx0 owned restored2 nat20x10 dec5x8: op 319 page 800 restored, op 253 pinned 3"),
 ("page idx1 owned failed img9 nat5x5 dec0x7: op 316 page 0 (dec gate drops the failed record itself; op 304 holds at 900 beside it), partitions 0+800==800 / 0+36==36",
  "page idx1 owned failed img9 nat5x5 dec0x7: op 319 page 800 still (dec gate drops the failed record itself, which never weighed here; op 304 holds at 900 beside it), partitions 800+0==800 / 800+0==800"),
 ("page idx1 owned failed img9 nat5x5 dec3x0: op 316 page 0 still (dec_h gate drops the failed record itself; op 304 holds at 900)",
  "page idx1 owned failed img9 nat5x5 dec3x0: op 319 page 800 still (dec_h gate drops the failed record itself, which never weighed here; op 304 holds at 900)"),
 ("page idx1 owned failed restored nat5x5 dec3x7: op 316 page 100 restored, partition 100+800==900",
  "page idx1 owned failed restored nat5x5 dec3x7: op 319 page 800 still, partition 800+100==900"),
 ("page idx1 owned failed img9 nat0x5 dec3x7: op 316 page 0 (nat gate drops the failed record itself), partitions 0+800==800 / 0+36==36",
  "page idx1 owned failed img9 nat0x5 dec3x7: op 319 page 800 still (nat gate drops the failed record itself, which never weighed here), partitions 800+0==800 / 800+0==800"),
 ("page idx1 owned failed img9 nat5x0 dec3x7: op 316 page 0 still (nat_h gate drops the failed record itself)",
  "page idx1 owned failed img9 nat5x0 dec3x7: op 319 page 800 still (nat_h gate drops the failed record itself, which never weighed here)"),
 ("page idx1 owned failed restored2 nat5x5 dec3x7: op 316 page 100 restored, partitions 100+800==900 / 100+36==136",
  "page idx1 owned failed restored2 nat5x5 dec3x7: op 319 page 800 still, partitions 800+100==900 / 800+0==800"),
 ("chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 316 chrome 64 (failed owned record weighs here; op 313 holds at 0) / page 100 still, partitions 64+0==64 / 64+0==64 chrome",
  "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 319 chrome 0 (failed owned record never weighs here; op 310 holds at 64, op 316 weighs 64) / page 800 still, partitions 0+64==64 / 0+72==72 chrome"),
 ("op 316 ignores arg1/arg2/arg_bytes (100/64)",
  "op 319 ignores arg1/arg2/arg_bytes (800/0)"),
 ("page_bg_both == 100 && chrome_bg_both == 64",
  "page_bg_both == 800 && chrome_bg_both == 0"),
 ("page reset: op 316 page 0 (records cleared outright), chrome 64 still (failed owned record stands); closed-document op 118 answers 0 not NONE_U32",
  "page reset: op 319 page 0 (records cleared outright), chrome 0 still (failed owned record never weighed here); closed-document op 118 answers 0 not NONE_U32"),
 ("page reload: op 316 page 0 restored (records re-registered unstamped at load), partition 0+0==0",
  "page reload: op 319 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0"),
]
for a, b in M:
    rep(a, b)

# selection messages + section comments + remaining op 316 (target) mentions
repall('"op 316 identical from chrome selection (fresh figures)"', '"op 319 identical from chrome selection (fresh figures)"')
repall('"op 316 identical from page selection (selection-independent)"', '"op 319 identical from page selection (selection-independent)"')
repall('"pure-read control: repeated op 316 reads move nothing"', '"pure-read control: repeated op 319 reads move nothing"')
for a, b in [
 ("// 1. Fresh loads: op 316 0/0", "// 1. Fresh loads: op 319 0/0"),
 ("// 3. Owned adopted stamp: op 316 holds 0, op 253 climbs to 1.", "// 3. Owned adopted stamp: op 319 climbs to 800, op 253 climbs to 1."),
 ("// 4. Owned failed stamp: op 316 climbs to 100, op 253 climbs to 2 (NO failed term on parent).", "// 4. Owned failed stamp: op 319 holds at 800, op 253 climbs to 2 (NO failed term on parent)."),
 ("// 5. Background stamp (failed, img 0): op 316 holds at 100 (ownerless record", "// 5. Background stamp (failed, img 0): op 319 holds at 800 (ownerless record"),
]:
    rep(a, b)

# section-6 comment block rewrite (anchored whole block)
rep("""    // 6. Pinning restamps: owned img0 (holds at 100), bg adopted img77 (holds
    //    at 100), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 100 — the
    //    ownerless gate), bg restored (holds), owned idx0 dec_w 0 failed
    //    (holds at 100, the dec gate drops the re-stamp; op 297 falls to 1),
    //    owned dec_h 0 adopted (holds), owned restored, owned nat_w 0 failed
    //    (holds, the nat gate drops the re-stamp), owned nat_h 0 adopted
    //    (holds), owned restored, then the failed-owned idx1 dec/nat zero
    //    restamps (fall to 0 — the gates drop the record itself) + restores.""",
"""    // 6. Pinning restamps: owned img0 (holds at 800), bg adopted img77 (holds
    //    at 800), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 800 — the
    //    ownerless gate), bg restored (holds), owned idx0 dec_w 0 failed
    //    (falls to 0, the dec gate drops the re-stamp; op 297 falls to 1),
    //    owned dec_h 0 adopted (holds at 0), owned restored, owned nat_w 0
    //    failed (falls to 0, the nat gate drops the re-stamp), owned nat_h 0
    //    adopted (holds at 0), owned restored, then the failed-owned idx1
    //    dec/nat zero restamps (hold at 800 — the gates drop the failed
    //    record itself, which never weighed here) + restores.""")

# chrome reset numeric: occurrence already retargeted (36/37 = 0/0). But the
# reset check originally also asserts chrome==64 for op316 token; now 0. ok.

p.write_text(s)
print("stage2 ok; op319 msgs:", s.count("op 319"))
