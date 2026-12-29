#!/usr/bin/env python3
"""Batch221 judge stage 2: target natural-byte pins + inside-parent rewiring
+ strings + sec9 separations.
Target op343 values per stamp (derive-batch221-natural.py):
fresh 0/0; idx0 adopted 800; idx1 failed 900; bg stamps hold 900
(op244 climbs to 936 at bg-img77 stamps); dec zero stamps hold 900;
idx0 nat_w0/nat_h0 stamps fall to 100; idx1 nat_w0/nat_h0 stamps fall to 800;
rec0 failed img7 900; rec0 failed img0 100; chrome 64.
Inside parents: op343 <= op244 AND op343 <= op292 (replacing op342<=op291 legs).
Partition complement: op244 == op343 + bg_id_nat_scan (img77 stamps).
"""
import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/ownidnatb_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_OWNED_ID_NAT_BYTES"

def rep(old, new):
    global s
    assert old in s, "MISSING: " + old[:120]
    s = s.replace(old, new)

# ---- 1. Inside-parent legs: op343 <= DOC_IMAGE_OWNED_COUNT (op291) -> <= op292 + <= op244
# The 220 file used DOC_IMAGE_OWNED_COUNT; stage1 renamed only target. Point at 292.
n_inside = s.count(f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0)")
n_inside_c = s.count(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0)")
print("inside legs page/chrome:", n_inside, n_inside_c)
s = s.replace(f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0)",
              f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&\n              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0)")
s = s.replace(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0)",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&\n              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0)")

# ---- 2. Target value pins per stamp (first target occurrence after each stamp_line)
def stamp_fix(stamp_line, oldval, newval):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line + " old=" + str(oldval)
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {newval} &&", 1)

stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 1, 800)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 2, 100)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 2, 100)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 2, 800)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 2, 800)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 1, 100)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 900)
# chrome target 1 -> 64 (sec7 first + adopted + far-args locals + lifecycle)
s = s.replace(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 64 &&")
s = s.replace("check(page_own_id_nat == 2 && chrome_own_id_nat == 1 &&",
              "check(page_own_id_nat == 900 && chrome_own_id_nat == 64 &&")
# lifecycle chrome pins ==1 (target) -> 64; careful: only target lines
s = s.replace(f"{T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE",
              f"{T}, DOC_CHROME, 0, 0, 0) == 64 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE")
s = s.replace(f"{T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT",
              f"{T}, DOC_CHROME, 0, 0, 0) == 64 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT")

# ---- 3. op244 partition complement at bg-img77 stamps (append legs in sec9 rewrite below)
# ---- 4. Strings: generic target words
repl = [
 ("op 343 page 2 still", "op 343 page 900 still"),
 ("op 343 page 2 (", "op 343 page 900 ("),
 ("op 343 page 2,", "op 343 page 900,"),
 ("op 343 page 1 (", "op 343 page 100 ("),
 ("op 343 chrome 1 (", "op 343 chrome 64 ("),
 ("op 343 chrome 1 still", "op 343 chrome 64 still"),
 ("op 343 page 900 still (owned record weighs here again", "op 343 page 900 still (owned record weighs here again"),
 ("partition 2==1+1", "partition 900==800+100"),
 ("partition 2==0+2", "partition 900==0+900"),
 ("partition 1==0+1 chrome", "partition 64==0+64 chrome"),
 ("op 343 <= op 291", "op 343 <= op 292/op 244"),
 ("op 343 page 2 / chrome 48", "op 343 page 900 / chrome 64"),
 ("(2/1)", "(900/64)"),
 ("chrome 1 still", "chrome 64 still"),
 ("op 343 page 0 -> 0 -> 0; chrome 1", "op 343 page 0 -> 0 -> 0; chrome 64"),
]
for a,b in repl:
    s = s.replace(a,b)
# specific string fixes (order matters: do after generic)
sfix = [
 ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 343 page 900 (owned adopted record with img_id counts here with no failed/dims term; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 900==800+100"',
  '"page idx0 owned adopted img7 nat20x10 dec5x8: op 343 page 800 (owned adopted record with img_id weighs here by natural bytes with no failed/dims term; op 342 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 800==800+0"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x7: op 343 page 900 (no failed term - the failed owned record with img_id counts here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 900==800+100"',
  '"page idx1 owned failed img9 nat5x5 dec3x7: op 343 page 900 (no failed term - the failed owned record with img_id weighs here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 900==800+100"'),
 ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 343 chrome 64 (failed owned record with img_id counts here with no failed/dims term; op 339 counts 1, op 334 chrome 64 beside it, op 229 chrome 56), op 343 page 900 (failed owned record with img_id weighs here again), partition 64==0+64 chrome"',
  '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 343 chrome 64 (failed owned record with img_id weighs here by natural bytes with no failed/dims term; op 342 counts 1, op 340 chrome 64 beside it, op 229 chrome 56), op 343 page 900 still, partition 64==0+64 chrome"'),
]
for a,b in sfix:
    if a not in s: print("SKIP sfix:", a[:90])
    s = s.replace(a,b)
# sec1 comment + sec6 comment stale count words: generic sweep of remaining "op 343 page 2" / "op 343 chrome 1"
s = s.replace("op 343 page 2", "op 343 page 900")
s = s.replace("op 343 chrome 1", "op 343 chrome 64")
s = s.replace("partition 800==800+0", "partition 800==800+0")  # keep
# fix sec8 comment chrome 48 already handled; fix far-args string (900/64) handled above

# ---- 5. Rewrite sec9 entirely (count->nat separations + op244 partition)
start = s.index("    // 9. Dims-gate separations past the probe stamps:")
end = s.index("    // 10. Lifecycle: routed reset clears page only; reload restamps", start)
sec9 = """    // 9. Gate separations past the probe stamps: bg record
    //    restamped img77 at dec_w 0 (op306 falls to 0 while op343
    //    holds at 900 - the dec zero charges nothing here; op244
    //    climbs to 936 = op343 + bg scan), bg restored img77 at
    //    both dims (op306 back to 1), owned idx0 at dec_w 0 with
    //    img7 (op340 falls to 100 while op343 holds at 900 - no
    //    dims gate here), owned idx0 at nat_w 0 (op343 falls to
    //    100 with the charge - the nat separation rides the
    //    product; op339 still counts 1), bg img77 at nat_w 0
    //    (op244 falls to 900 while op343 holds - the owner gate
    //    keeps the bg record out either way).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_id_nat_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 dec0x3: op 343 page 900 still (no dims gate here while op 306 falls to 0; op 244 weighs 936 = op 343 + bg scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_id_nat_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 restored dec2x3: op 343 page 900 still (op 306 back to 1; op 244 = op 343 + bg scan)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_nat_scan(DOC_PAGE) + failed_own_id_nat_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 343 page 900 still (no dims gate here while op 340 falls to 100), partition 900==800+100");
        stamp_image(DOC_PAGE, 0, 0, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_nat_scan(DOC_PAGE) + failed_own_id_nat_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat0x10: op 343 page 100 (nat charge rides the product here while op 342 still counts 2), partition 100==0+100");
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_nat_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat0x1: op 343 page 100 still (owner gate keeps the bg record out; op 244 falls to 100)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx0 owned restored nat20x10 + bg img77 restored: op 343 page 900 (op 340 back to 900; op 244 back to 936)");
    }

"""
s = s[:start] + sec9 + s[end:]

p.write_text(s)
print("stage2 done")
print("target page ==0/800/900/100:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (0,800,900,100)])
print("target chrome ==0/64:", [s.count(f"{T}, DOC_CHROME, 0, 0, 0) == {v}") for v in (0,64)])
print("leftover target ==1/2 page:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (1,2)])
print("leftover target ==1 chrome:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 1"))
print("inside 292 legs:", s.count("DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE"), s.count("DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE"))
