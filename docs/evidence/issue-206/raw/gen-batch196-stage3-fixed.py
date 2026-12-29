#!/usr/bin/env python3
"""Batch196 stage3 (fixed): patch uownbothc judge messages to op318 count
semantics against the CURRENT file text (after stage1+stage2). Target values
from probe-batch196; partitions op318+op315==op309, op318+unfbgC==op261."""
import pathlib
p = pathlib.Path("judges/multidoc/uownbothc_route_doc_test.c")
s = p.read_text()
def rep(old, new):
    global s
    assert old in s, "MISSING: " + old[:180]
    assert s.count(old) == 1, f"COUNT {s.count(old)}: " + old[:120]
    s = s.replace(old, new, 1)
def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:180]
    s = s.replace(old, new)

rep("//   Numeric op 318 is the next free slot after numeric op 318\n//   (failed owned both-gated decoded bytes, batch 195); numeric ops\n//   0-317 keep their exact semantics.",
    "//   Numeric op 318 is the next free slot after numeric op 317\n//   (failed owned both-gated decoded bytes, batch 195); numeric ops\n//   0-317 keep their exact semantics.")
rep("// Batch-195 failed owned both-gated decoded bytes (op 318, count twin).",
    "// Batch-195 failed owned both-gated decoded bytes (op 317, count twin).")
rep('''              "fresh loads: op 311 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0");''',
    '''              "fresh loads: op 309 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partitions 0+0==0 / 0+0==0");''')
rep("    // 3. Owned adopted stamp: op 318 holds 0, op 253 climbs to 1.",
    "    // 3. Owned adopted stamp: op 318 climbs to 1, op 253 climbs to 1.")
rep('''              "page idx0 owned adopted img7 nat20x10 dec5x8: op 318 page 0 still (unfailed owned record never weighs here), op 253 pinned 1, partition 0+160==160");''',
    '''              "page idx0 owned adopted img7 nat20x10 dec5x8: op 318 page 1 (unfailed owned record counts here; op 315 holds at 0), op 253 pinned 1, partitions 1+0==1 / 1+0==1");''')
rep("    // 4. Owned failed stamp: op 318 climbs to 84, op 253 climbs to 2 (NO failed term on parent).",
    "    // 4. Owned failed stamp: op 318 holds at 1, op 253 climbs to 2 (NO failed term on parent).")
rep('''              "page idx1 owned failed img9 nat5x5 dec3x7: op 318 page 84 (failed owned record weighs here; op 311 holds at 244, op 316 weighs 100), op 253 pinned 2, op 211 pinned 1, partitions 84+160==244 / 84+0==84");''',
    '''              "page idx1 owned failed img9 nat5x5 dec3x7: op 318 page 1 still (failed owned record never counts here; op 309 holds at 2, op 315 counts 1, op 317 weighs 84), op 253 pinned 2, op 211 pinned 1, partitions 1+1==2 / 1+0==1");''')
rep("    // 5. Background stamp (failed, img 0): op 318 holds at 84 (ownerless record",
    "    // 5. Background stamp (failed, img 0): op 318 holds at 1 (ownerless record")
rep('''              "page idx2 bg failed img0 nat9x1 dec2x3: op 318 page 84 still (ownerless record never weighs here), op 253 pinned 3, partitions 84+160==244 / 84+24==108");''',
    '''              "page idx2 bg failed img0 nat9x1 dec2x3: op 318 page 1 still (ownerless record never counts here), op 253 pinned 3, partitions 1+1==2 / 1+0==1");''')
rep('''              "page idx1 restamped img0: op 318 page 84 still (img_id stamps move nothing here), partition 84+160==244");''',
    '''              "page idx1 restamped img0: op 318 page 1 still (img_id stamps move nothing here), partition 1+1==2");''')
rep('''              "page idx2 bg adopted img77 not-failed: op 318 page 84 still (bg stamp moves nothing here; op 311 holds at 244), partitions 84+160==244 / 84+0==84");''',
    '''              "page idx2 bg adopted img77 not-failed: op 318 page 1 still (bg stamp moves nothing here; op 309 holds at 2), partitions 1+1==2 / 1+1==2");''')
rep('''              "page idx2 bg failed img0 nat9x1 dec0x3: op 318 page 84 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partition 84+160==244");''',
    '''              "page idx2 bg failed img0 nat9x1 dec0x3: op 318 page 1 still (ownerless record never counts here; op 300 holds at 1 beside it, op 294 falls), partition 1+1==2");''')
rep('''              "page idx2 bg failed img0 nat9x1 dec2x0: op 318 page 84 still (ownerless record never weighs here; op 300 holds at 1)");''',
    '''              "page idx2 bg failed img0 nat9x1 dec2x0: op 318 page 1 still (ownerless record never counts here; op 300 holds at 1)");''')
rep('''              "page idx2 bg failed img0 nat0x1 dec2x3: op 318 page 84 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partition 84+160==244");''',
    '''              "page idx2 bg failed img0 nat0x1 dec2x3: op 318 page 1 still (ownerless record never counts here; op 288 holds at 1, op 294 holds at 1), partition 1+1==2");''')
rep('''              "page idx2 bg failed img0 nat9x0 dec2x3: op 318 page 84 still (ownerless record never weighs here)");''',
    '''              "page idx2 bg failed img0 nat9x0 dec2x3: op 318 page 1 still (ownerless record never counts here)");''')
rep('''              "page idx2 bg restored nat9x1 dec2x3: op 318 page 84 still, op 289 pinned 36");''',
    '''              "page idx2 bg restored nat9x1 dec2x3: op 318 page 1 still, op 289 pinned 36");''')
rep('''              "page idx0 owned img7 nat20x10 dec0x8: op 318 page 84 still (dec gate drops the failed re-stamp here; op 311 falls to 84 beside it), partitions 84+0==84 / 84+24==108");''',
    '''              "page idx0 owned img7 nat20x10 dec0x8: op 318 page 0 (dec gate drops the failed re-stamp here; op 309 falls to 1 beside it; op 317 holds at 84), partitions 0+1==1 / 0+0==0");''')
rep('''              "page idx0 owned img7 nat20x10 dec5x0: op 318 page 84 (adopted re-stamp drops the owned record here; op 311 holds at 84)");''',
    '''              "page idx0 owned img7 nat20x10 dec5x0: op 318 page 0 still (adopted re-stamp drops the owned record here; op 309 holds at 1)");''')
rep('''              "page idx0 owned restored nat20x10 dec5x8: op 318 page 84 still (unfailed owned record never weighs here)");''',
    '''              "page idx0 owned restored nat20x10 dec5x8: op 318 page 1 restored (unfailed owned record counts here)");''')
rep('''              "page idx0 owned img7 nat0x10 dec5x8: op 318 page 84 still (nat gate drops the failed re-stamp here; op 311 falls to 84 beside it)");''',
    '''              "page idx0 owned img7 nat0x10 dec5x8: op 318 page 0 (nat gate drops the failed re-stamp here; op 309 falls to 1 beside it)");''')
rep('''              "page idx0 owned img7 nat20x0 dec5x8: op 318 page 84 (adopted re-stamp drops the owned record here; op 311 holds at 84)");''',
    '''              "page idx0 owned img7 nat20x0 dec5x8: op 318 page 0 still (adopted re-stamp drops the owned record here; op 309 holds at 1)");''')
rep('''              "page idx0 owned restored2 nat20x10 dec5x8: op 318 page 84 still, op 253 pinned 3");''',
    '''              "page idx0 owned restored2 nat20x10 dec5x8: op 318 page 1 restored, op 253 pinned 3");''')
rep('''              "page idx1 owned failed img9 nat5x5 dec0x7: op 318 page 0 (dec gate drops the failed record itself; op 304 holds at 900 beside it), partitions 0+160==160 / 0+24==24");''',
    '''              "page idx1 owned failed img9 nat5x5 dec0x7: op 318 page 1 still (dec gate drops the failed record itself, which never counted here; op 304 holds at 900 beside it), partitions 1+0==1 / 1+0==1");''')
rep('''              "page idx1 owned failed img9 nat5x5 dec3x0: op 318 page 0 still (dec_h gate drops the failed record itself; op 304 holds at 900)");''',
    '''              "page idx1 owned failed img9 nat5x5 dec3x0: op 318 page 1 still (dec_h gate drops the failed record itself; op 304 holds at 900)");''')
rep('''              "page idx1 owned failed restored nat5x5 dec3x7: op 318 page 84 restored, partition 84+160==244");''',
    '''              "page idx1 owned failed restored nat5x5 dec3x7: op 318 page 1 still, partition 1+1==2");''')
rep('''              "page idx1 owned failed img9 nat0x5 dec3x7: op 318 page 0 (nat gate drops the failed record itself), partitions 0+160==160 / 0+24==24");''',
    '''              "page idx1 owned failed img9 nat0x5 dec3x7: op 318 page 1 still (nat gate drops the failed record itself), partitions 1+0==1 / 1+0==1");''')
rep('''              "page idx1 owned failed img9 nat5x0 dec3x7: op 318 page 0 still (nat_h gate drops the failed record itself)");''',
    '''              "page idx1 owned failed img9 nat5x0 dec3x7: op 318 page 1 still (nat_h gate drops the failed record itself)");''')
rep('''              "page idx1 owned failed restored2 nat5x5 dec3x7: op 318 page 84 restored, partitions 84+160==244 / 84+24==108");''',
    '''              "page idx1 owned failed restored2 nat5x5 dec3x7: op 318 page 1 still, partitions 1+1==2 / 1+0==1");''')
rep('''              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 318 chrome 48 (failed owned record weighs here; op 314 holds at 0) / page 84 still, partitions 48+0==48 / 48+0==48 chrome");''',
    '''              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 318 chrome 0 (failed owned record never counts here; op 309 holds at 1, op 315 counts 1, op 317 weighs 48) / page 1 still, partitions 0+1==1 / 0+1==1 chrome");''')
rep('''              "out-of-range stamp moves nothing; op 318 ignores arg1/arg2/arg_bytes (84/48); unknown doc answers 0");''',
    '''              "out-of-range stamp moves nothing; op 318 ignores arg1/arg2/arg_bytes (1/0); unknown doc answers 0");''')
rep('''              "page reset: op 318 page 0 (records cleared outright), chrome 48 still (failed owned record stands); closed-document op 118 answers 0 not NONE_U32");''',
    '''              "page reset: op 318 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32");''')
rep('''              "page reload: op 318 page 0 restored (records re-registered unstamped at load), partition 0+0==0");''',
    '''              "page reload: op 318 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0");''')
p.write_text(s)
print(f"stage3-fixed wrote {p} bytes={len(s)}")
