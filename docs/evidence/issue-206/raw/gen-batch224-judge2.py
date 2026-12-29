#!/usr/bin/env python3
"""Batch224 judge stage 2: target natural-bytes pins per stamp + strings + sec9.
Values from derive-batch224-natural.py (70 rows 0 bad; op244 computed from
same words, op289 column cross-checked; op243 pin adapted to op244):
fresh 0; idx0adopt 0; idx1failed 0; bg failed img0 0; bg adopted img77 36;
bg adopted img0 0; bg adopted img77 again 36; bg failed img77 36;
bg failed img0 b 0; bg decw0/dech0/natw0/nath0 (img0) 0; bg restored 0;
idx0 decw0/dech0/restored/natw0/nath0/restored2 0; idx1 decw0/restored/
natw0/restored2/nath0/restored3/dech0/restored4 0; rec0 failed img7 0;
rec0 failed img0 0; rec0 restored3 0; chrome bg img5 72 (failed+adopted).
Partitions: 0==0+0 everywhere except bg-img77 (36==36+0 adopted, 36==0+36
failed) and chrome (72==0+72 failed, 72==72+0 adopted).
Inside legs: <= op289 (BG_NAT_BYTES) everywhere; op244 legs pinned via
target pins plus ID_NAT_BYTES companion pins in sec9/chrome checks.
Sec9: bg img77 dec0x3 36 (op337 falls for dims; op346 holds - no dec term
here), bg img77 nat0x1 0 (nat charge rides product while op345 holds at 1),
bg img77 nath0 0, owned idx0 dec0x8 36 (op339 falls; owner/bg record holds).
"""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/bgidnatb_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_BG_ID_NAT_BYTES"

def stamp_fix(stamp_line, oldval, newval, doc="PAGE"):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line + " old=" + str(oldval)
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == {newval} &&", 1)

stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 1, 36)     # bg adopted 77
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 1, 36)     # bg adopted 77 again
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 1, 36)     # bg failed 77
# chrome: check line is after BOTH chrome stamps (idx0+idx1), pattern below
old = f"check(hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&"
assert s.count(old) == 2, s.count(old)
s = s.replace(old, f"check(hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 72 &&")
# lifecycle chrome pins (continuation lines)
for a, b in [(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0"),
             (f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1")]:
    assert a in s, a[:110]
    s = s.replace(a, b, 1)
# sec8 captured variables: chrome 1 -> 72
old2 = "check(page_bg_id_nogate_nat == 0 && chrome_bg_id_nogate_nat == 1 &&"
assert old2 in s
s = s.replace(old2, "check(page_bg_id_nogate_nat == 0 && chrome_bg_id_nogate_nat == 72 &&", 1)
# sec9 target pins: all ==1 become contextual (handled in sec9 rewrite below) - leave for now

# ---- strings: rewrite the meaningful ones wholesale where simple string fixes suffice
subs = [
 ("op 346 page 1 (owner gate counts the bg record here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 1==1+0",
  "op 346 page 36 (owner gate weighs the bg record here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 36==36+0"),
 ("op 346 page 1 still (owner gate counts the bg record here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 1==1+0",
  "op 346 page 36 still (owner gate weighs the bg record here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 36==36+0"),
 ("op 346 page 1 still (no failed term - the failed bg record with img_id counts here while op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 1==0+1",
  "op 346 page 36 still (no failed term - the failed bg record with img_id weighs here while op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 36==0+36"),
 ("op 346 page 0 (owned adopted record with img_id never counted here; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 0==0+0",
  "op 346 page 0 (owned adopted record with img_id never weighed here; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 0==0+0"),
 ("op 346 page 0 still (no failed term - the failed owned record with img_id never counted here while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0==0+0",
  "op 346 page 0 still (no failed term - the failed owned record with img_id never weighed here while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0==0+0"),
 ("op 346 page 0 still (img_id gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 0==0+0",
  "op 346 page 0 still (img_id gate drops the bg record here while op 289 still weighs it at 36 and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 0==0+0"),
 ("op 346 page 0 still, op 253 pinned 3, partition 0==0+0",
  "op 346 page 0 still, op 253 pinned 3, partition 0==0+0"),
 ("op 346 chrome 1 (failed background record with img_id counts here with no failed/dims term; op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 346 page 0 still, partition 1==0+1 chrome",
  "op 346 chrome 72 (failed background record with img_id weighs here with no failed/dims term; op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 346 page 0 still, partition 72==0+72 chrome"),
 ("op 346 chrome 1 still (no failed term - the failed bg record with img_id still counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==1+0 chrome",
  "op 346 chrome 72 still (no failed term - the failed bg record with img_id still weighs here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 72==72+0 chrome"),
 ("fresh loads: op 346 page 0 / chrome 0 (no adopted background record yet), op 328/op 334 pinned 0/0, partition 0==0+0",
  "fresh loads: op 346 page 0 / chrome 0 (no adopted background record yet), op 328/op 334 pinned 0/0, partition 0==0+0"),
 ("op 346 <= op 288", "op 346 <= op 289"),
 ("op 345", "op 345"),  # no-op anchor
]
for a, b in subs:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP sub:", a[:110])

# ---- rewrite sec9
start = s.index("    // 9. Dims/owner separations past the probe stamps:")
end = s.index("    // 10. Lifecycle:", start)
sec9 = """    // 9. Dims/owner separations past the probe stamps: bg record
    //    restamped img77 at dec_w 0 (op337 falls to 0 while op346
    //    holds at 36 - no dec dims term here; op244 counts 936 =
    //    op346 + owned scan), bg restored img77 at both dims
    //    (op337 back to 36), owned idx0 at dec_w 0 with img7 (op339
    //    falls to 1 while op346 holds at 36 - the owner gate keeps
    //    the owned record out), bg img77 at nat_w 0 (op346 charges
    //    0 here while op345 holds at 1 - the nat separation rides
    //    the product, not the gate), bg img77 at nat_h 0 (op346
    //    charges 0 here), bg img77 restored nat9x1 (op346 back to 36).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  own_id_nogate_nat_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 dec0x3: op 346 page 36 still (no dec dims term here while op 337 falls to 0; op 244 weighs 936 = op 346 + owned scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_nat_scan(DOC_PAGE),
              "page idx2 bg adopted img77 restored dec2x3: op 346 page 36 still (op 337 back to 36)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_nat_scan(DOC_PAGE) + failed_bg_id_nogate_nat_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 346 page 36 still (no dec dims term here while op 339 falls to 1), partition 36==36+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_nat_scan(DOC_PAGE) + failed_bg_id_nogate_nat_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat0x1 dec2x3: op 346 page 0 (nat charge rides the product here while op 345 holds at 1 and op 337 falls to 0), partition 0==0+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_nat_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat9x0 dec2x3: op 346 page 0 still (nat_h zero rides the product here while op 345 holds at 1)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx0 owned restored dec5x8 + bg restored: op 346 page 36 still (op 339 back to 2, op 337 back to 36)");
    }

"""
s = s[:start] + sec9 + s[end:]
# fix stale comment values in sec6/7/8 headers
s = s.replace("// 6. Pinning restamps: bg adopted img77 (op 346 climbs to 1 -",
              "// 6. Pinning restamps: bg adopted img77 (op 346 climbs to 36 -")
s = s.replace("//    img77 again (holds at 1; op 346 <= op 288), bg failed\n    //    img77 (holds at 1; op 330 climbs to 1), bg failed img0",
              "//    img77 again (holds at 36; op 346 <= op 289), bg failed\n    //    img77 (holds at 36; op 330 climbs to 1), bg failed img0")
s = s.replace("(op 346 chrome 1 - the failed bg record with img_id counts here;",
              "(op 346 chrome 72 - the failed bg record with img_id weighs here;")
s = s.replace("//    op 332 weighs 8 beside it), then bg adopted (op 346 holds at 1).",
              "//    op 332 weighs 8 beside it), then bg adopted (op 346 holds at 72).")
s = s.replace("    //    (op 346 page 0 / chrome 1).", "    //    (op 346 page 0 / chrome 72).")
s = s.replace("op 346 ignores arg1/arg2/arg_bytes (0/1)", "op 346 ignores arg1/arg2/arg_bytes (0/72)")
s = s.replace("// 3. Owned adopted stamp: op 346 holds at 0 (the owned\n    //    record with img_id never counts here),",
              "// 3. Owned adopted stamp: op 346 holds at 0 (the owned\n    //    record with img_id never weighs here),")
s = s.replace("// 4. Owned failed stamp: op 346 holds at 0 (no failed term -\n    //    the failed owned record with img_id never counts here),",
              "// 4. Owned failed stamp: op 346 holds at 0 (no failed term -\n    //    the failed owned record with img_id never weighs here),")
s = s.replace("// 5. Background stamp (failed, img 0): op 346 holds at 0\n    //    (the img_id gate drops the bg record here), op 253 to 3,",
              "// 5. Background stamp (failed, img 0): op 346 holds at 0\n    //    (the img_id gate drops the bg record here), op 253 to 3,")
p.write_text(s)
print("stage2 done")
print("target page ==36:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 36"))
print("target chrome ==72:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 72"))
print("target page ==1 leftover:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 1"))
print("target chrome ==1 leftover:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 1"))
