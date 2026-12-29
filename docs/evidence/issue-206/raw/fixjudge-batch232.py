import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT/"judges/multidoc/uownidcnt_route_doc_test.c"
s = p.read_text()
# 1) Target-op number in labels/comments: op 353(target-dec) -> op 354, except genuine companion/op253 mentions.
# Companion mentions to protect: "op 353 failed owned" (header parents), "op 253", "op353scan" no-op, defines.
# Strategy: replace "op 353 page"->"op 354 page", "op 353 chrome"->"op 354 chrome", "op 353 holds"->"op 354 holds",
# "op 353 still"->"op 354 still", "op 353 <="->"op 354 <=", "op 353 ignores"->"op 354 ignores", "op 353 reads"->"op 354 reads",
# "op 353 0/0"->"op 354 0/0", "(op353" etc. plus standalone "// 1."/"3." target comments.
for a,b in [("op 353 page","op 354 page"),("op 353 chrome","op 354 chrome"),
            ("op 353 holds","op 354 holds"),("op 353 still","op 354 still"),
            ("op 353 <=","op 354 <="),("op 353 ignores","op 354 ignores"),
            ("op 353 reads","op 354 reads"),("op 353 0/0","op 354 0/0"),
            ("op 353 page 0 -> 0 -> 0; chrome 48","op 354 page 0 -> 0 -> 0; chrome 0"),
            ("op 344 blocks ==","op 342 blocks =="),("op 343 charges 900 = unfailed scan + op 353 scan","op 342 blocks == unfailed scan + failed scan")]:
    s=s.replace(a,b)
# Section comments naming target as op 353 (lines starting // 1. Fresh...op353, //3.,//4.,//5.,//6.,//10.,//11., //8 "(op 353 page 84 / chrome 48)")
s=s.replace("(op 353 page 84 / chrome 48)","(op 354 page 1 / chrome 0)")
s=s.replace("op 353 0/0","op 354 0/0")
# 2) Values in strings: target pages are 0/1; chrome 0. Blanket string values from 231 labels:
# "op 354 page 84" -> depends on stamp: mostly 1; dec-zero-on-failed-idx1 stamps 1 too (idx0 adopted). All 84s ->1 except both-failed 244->0 and idx0-failed-dec0 84->0? Careful: idx0-failed-dec0 (line ~752): after stamp idx0 failed, idx1 failed -> target 0. Its label says "op 353 page 84 (dec product...idx1 charges 84)" -> now "op 354 page 0 (...failed gate drops both...)".
# Simplest robust: replace "op 354 page 84"->"op 354 page 1" and "op 354 page 244"->"op 354 page 0", "op 354 chrome 48"->"op 354 chrome 0",
# then fix the two decisive inverted stamps explicitly (idx0-failed-dec0: 1->0; idx0-failed-nat0 label page 244->0 already via blanket; idx1-dec0/d0 labels page 0 stay 0 -> need 1).
s=s.replace("op 354 page 84","op 354 page 1")
s=s.replace("op 354 page 244","op 354 page 0")
s=s.replace("op 354 chrome 48","op 354 chrome 0")
s=s.replace("chrome 48 still","chrome 0 still")
s=s.replace("chrome 48","chrome 0")  # remaining lifecycle comment "chrome 48" in reset label -> 0 (value correct: chrome target after reset =0 since owned rec failed)
# partitions: 244==160+84 -> 2==1+1 ; 160==160+0 -> 1==1+0 ; 84==0+84 -> 1==0+1 ; 244==0+244 -> 1==0+1?? at idx0-failed-dec0 partition is 2==0+2! At both-failed 2==0+2. At img0-failed: 1==0+1. Blanket conflicts -> handle decisive stamps individually below, blanket first.
s=s.replace("244==160+84","2==1+1")
s=s.replace("160==160+0","1==1+0")
s=s.replace("84==0+84","1==0+1")
s=s.replace("244==0+244","2==0+2")  # both-failed correct; idx0-failed-dec0/nat0 wrong, fixed below
s=s.replace("48==0+48","1==0+1")      # chrome partition: op342 chrome=1, op354=0, op351=1 -> "1==0+1" correct
# 3) Decisive stamp labels (target values):
fixes=[
 # idx1 dec_w0 (failed rec dec0, idx0 adopted survives): target 1, no dims term
 ('"page idx1 owned failed img9 nat5x5 dec0x7: op 354 page 0 (dec product rides the charge here - dec-zero stamp on the failed owned record falls to 0)"',
  '"page idx1 owned failed img9 nat5x5 dec0x7: op 354 page 1 (no dims term - dec-zero stamp on the failed owned record moves nothing here; idx0 adopted still counts)"'),
 # idx1 dec_h0
 ('"page idx1 owned failed img9 nat5x5 dec3x0: op 354 page 0 (dec product rides the charge here - dec_h zero stamp on the failed owned record falls to 0)"',
  '"page idx1 owned failed img9 nat5x5 dec3x0: op 354 page 1 (no dims term - dec_h zero stamp on the failed owned record moves nothing here)"'),
 # idx0 failed dec0x8: target 0 (both failed), partition 2==0+2
 ('"page idx0 owned failed img7 nat20x10 dec0x8: op 354 page 1 (dec product rides the charge here - the dec-zero failed owned record charges 0 while idx1 charges 84; no nat term drops nothing here while op 335 falls to 0), partition 1==0+1"',
  '"page idx0 owned failed img7 nat20x10 dec0x8: op 354 page 0 (failed gate drops both failed owned records here; no dims term moves nothing while op 327 falls to 0), partition 2==0+2"'),
 # idx0 failed nat0x10: target 0, partition 2==0+2
 ('"page idx0 owned failed img7 nat0x10 dec5x8: op 354 page 0 (no nat term - the nat-zero failed owned record charges here while op 335 falls to 84), partition 2==0+2"',
  '"page idx0 owned failed img7 nat0x10 dec5x8: op 354 page 0 (failed gate drops both failed owned records here; no dims term moves nothing while op 327 falls to 0), partition 2==0+2"'),
 # idx0 adopted dec5x0 stamps (sec6 restored legs): blanket gave page 1 - correct (idx0 adopted counts). wording says failed gate; patch wording only if needed - leave, harmless? fix phrase:
 ('"page idx0 owned adopted img7 nat20x10 dec5x0: op 354 page 1 (dec_h zero stamp on the adopted owned record charges nothing here - failed gate)"',
  '"page idx0 owned adopted img7 nat20x10 dec5x0: op 354 page 1 (no dims term - dec_h zero stamp on the adopted owned record moves nothing here)"'),
 ('"page idx0 owned adopted img7 nat20x0 dec5x8: op 354 page 1 (nat_h zero stamp on the adopted owned record charges nothing here - failed gate)"',
  '"page idx0 owned adopted img7 nat20x0 dec5x8: op 354 page 1 (no dims term - nat_h zero stamp on the adopted owned record moves nothing here)"'),
 # idx1 natW0/natH0 labels with "no nat term" already correct target 1 via blanket (84->1). idx0 adopted-nat labels fine.
 # both-failed label: blanket page 244->0 correct; partition via blanket 244==0+244 -> 2==0+2 correct. img0-failed: page 84->1 wrong! target 0. Fix:
 ('"page idx0 owned failed img0 nat20x10 dec5x8: op 354 page 1 (img_id gate drops rec0 here while op 292 still charges 900 and op 317 still weighs 244; op 229 weighs 84), partition 1==0+1"',
  '"page idx0 owned failed img0 nat20x10 dec5x8: op 354 page 0 (img_id+failed gates drop both failed owned records here while op 291 still counts 2 and op 317 still weighs 244; op 229 weighs 84), partition 1==0+1"'),
 # restored3 (idx0 adopted restored, idx1 failed): target 1 correct via blanket.
 # chrome labels: page 84->1 correct (page state at sec7 = idx0 adopted+idx1 failed ->1). wording "failed owned record...charges" wrong sense - patch:
 ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 354 chrome 0 (failed owned record with img_id charges here; op 345 chrome counts 1, op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 354 page 1 still, partition 1==0+1 chrome"',
  '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 354 chrome 0 (failed gate drops the failed owned record here and owner gate drops the bg record; op 345 chrome counts 1, op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 354 page 1 still, partition 1==0+1 chrome"'),
 ('"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 354 chrome 0 still (failed owned record still charges here; failed gate drops the adopted bg record here; op 345 chrome counts 1, op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==0+1 chrome"',
  '"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 354 chrome 0 still (failed gate drops the failed owned record here; owner gate drops the adopted bg record here; op 345 chrome counts 1, op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==0+1 chrome"'),
 # owned-failed sec4 label tail: "failed owned record with img_id charges here by natural bytes..." wrong -> patch
 ('"page idx1 owned failed img9 nat5x5 dec3x7: op 354 page 1 (failed owned record with img_id charges here by natural bytes while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 2==1+1"',
  '"page idx1 owned failed img9 nat5x5 dec3x7: op 354 page 1 (failed gate drops the failed owned record here while idx0 adopted counts; op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 2==1+1"'),
]
miss=[]
for a,b in fixes:
    if a not in s: miss.append(a[:90])
    s=s.replace(a,b,1)
# 4) Section-header comments referencing op353 target + stale rationale: blanket op-number fix in comments only where target.
for a in ["// 1. Fresh loads: op 353 0/0 (no record at both dims), op 328/op 334 0/0,",
          "// 3. Owned adopted stamp: op 353 holds at 0 (the owned",
          "// 4. Owned failed stamp: op 353 holds at 0 (no failed term -",
          "//    the failed owned record with img_id never counts here),",
          "//    record with img_id never counts here),",
          "// 5. Background stamp (failed, img 0): op 353 holds at 0"]:
    pass
s=s.replace("// 1. Fresh loads: op 353 0/0 (no record at both dims), op 328/op 334 0/0,",
            "// 1. Fresh loads: op 354 0/0 (no record with img_id yet), op 328/op 334 0/0,")
s=s.replace("// 3. Owned adopted stamp: op 353 holds at 0 (the owned\n    //    record with img_id never counts here),",
            "// 3. Owned adopted stamp: op 354 counts 1 (the owned\n    //    adopted record with img_id counts here),")
s=s.replace("// 4. Owned failed stamp: op 353 holds at 0 (no failed term -\n    //    the failed owned record with img_id never counts here),",
            "// 4. Owned failed stamp: op 354 holds at 1 (the failed term\n    //    drops the failed owned record here; idx0 adopted counts),")
s=s.replace('"fresh loads: op 353 page 0 / chrome 0 (no failed owned record with img_id yet), op 328/op 334 pinned 0/0, partition 0==0+0"',
            '"fresh loads: op 354 page 0 / chrome 0 (no unfailed owned record with img_id yet), op 328/op 334 pinned 0/0, partition 0==0+0"') if "op 353 page 0 / chrome 0 (no failed" in s else s
s=s.replace("no failed owned record with img_id yet","no unfailed owned record with img_id yet")
# adopted-stamp label: "op 353 page 0 (owned adopted record with img_id never charged here" -> counts 1
s=s.replace('"page idx0 owned adopted img7 nat20x10 dec5x8: op 354 page 0 (owned adopted record with img_id never charged here; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 1==1+0"',
            '"page idx0 owned adopted img7 nat20x10 dec5x8: op 354 page 1 (owned adopted record with img_id counts here; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 1==1+0"')
# generic: any remaining "op 353 page/chrome/holds/still" in strings/comments -> 354 (companions are "op 353 failed owned" phrasing, preserved)
s=re.sub(r"op 353 (page|chrome|holds|still|<=|ignores|reads)", r"op 354 \1", s)
s=s.replace("op353 holds","op354 holds").replace("(op353","(op354").replace("op353 page","op354 page").replace("op353 chrome","op354 chrome")
# sec11 comment
s=s.replace("// 11. Pure-read control (op 353 reads move nothing).","// 11. Pure-read control (op 354 reads move nothing).")
s=s.replace("repeated op 353 reads move nothing","repeated op 354 reads move nothing")
# sec8 comment values already fixed; lifecycle sec10 comment
s=s.replace("//    fresh (op 354 page 0 -> 0 -> 0; chrome 0).","//    fresh (op 354 page 0 -> 0 -> 0; chrome 0).")
# "op 354 <= op 344 still" in idx1-natH0 label -> <= op 342
s=s.replace("op 354 <= op 344 still","op 354 <= op 342 still")
s=s.replace("op 354 <= op 344)","op 354 <= op 342)")
p.write_text(s)
print("misses:", miss)
print("remaining 'op 353 page':", s.count("op 353 page"), " 'page 84':", s.count("page 84"), " 'page 244':", s.count("page 244"), " '==160':", s.count("==160"))
print("op354 labels:", s.count("op 354"))
