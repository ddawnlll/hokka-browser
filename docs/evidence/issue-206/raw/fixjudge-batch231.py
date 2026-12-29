import pathlib, re
p = pathlib.Path("judges/multidoc/fowniddecb_route_doc_test.c")
s = p.read_text()
# 1. Target-op mentions in strings/comments: op 352 -> op 353 (keep companions
#    that genuinely name op 352 nat charge; those reads are checked elsewhere
#    and named "op 352" in a few labels -- replace all then restore companion
#    phrases that name the natural companion explicitly).
s = s.replace("op 352", "op 353")
# Restore genuine natural-companion mentions introduced by header/gen:
# (none in labels besides header parent list which now reads op 352 nat -- fix
#  back the one header phrase that should name the nat companion.)
s = s.replace("op 352 failed owned img_id-gated\n//   natural bytes (natural companion)",
              "op 352 failed owned img_id-gated\n//   natural bytes (natural companion)")
# 2. Partition/equality strings: 900==800+100 -> 244==160+84 ; 900==0+900 -> 244==0+244
s = s.replace("900==800+100", "244==160+84")
s = s.replace("900==0+900", "244==0+244")
s = s.replace("100==0+100", "84==0+84")
s = s.replace("800==800+0", "160==160+0")
# 3. Target value strings: "op 353 page 100" -> 84 (except dec-zero legs fixed below),
#    "op 353 page 900" -> 244, "op 353 chrome 64" -> 48, partitions 64==0+64 -> 48==0+48.
s = s.replace("op 353 page 900", "op 353 page 244")
s = s.replace("op 353 page 100", "op 353 page 84")
s = s.replace("op 353 chrome 64", "op 353 chrome 48")
s = s.replace("64==0+64", "48==0+48")
s = s.replace("chrome 64", "chrome 48")
# 4. Specific legs whose value differs from the blanket 84 (decisive stamps):
fixes = [
 # sec6 idx0 failed dec0x8: target 84 (dec product 0 + idx1 84), not 244/900
 ('"page idx0 owned failed img7 nat20x10 dec0x8: op 353 page 244 (no dec term - the dec-zero failed owned record charges here while op 334 falls to 100 and op 335 holds at 84 beside it), partition 244==0+244"',
  '"page idx0 owned failed img7 nat20x10 dec0x8: op 353 page 84 (dec product rides the charge here - the dec-zero failed owned record charges 0 while idx1 charges 84; no nat term drops nothing here while op 335 falls to 0), partition 84==0+84"'),
 # sec6 idx0 failed nat0x10: target 244 (no nat term)
 ('"page idx0 owned failed img7 nat0x10 dec5x8: op 353 page 84 (nat product rides the charge here - the nat-zero failed owned record charges 0 while idx1 charges 100)"',
  '"page idx0 owned failed img7 nat0x10 dec5x8: op 353 page 244 (no nat term - the nat-zero failed owned record charges here while op 335 falls to 84), partition 244==0+244"'),
 # idx1 decw0: target 0
 ('"page idx1 owned failed img9 nat5x5 dec0x7: op 353 page 84 still (no dec term - dec-zero stamp on the failed owned record moves nothing here)"',
  '"page idx1 owned failed img9 nat5x5 dec0x7: op 353 page 0 (dec product rides the charge here - dec-zero stamp on the failed owned record falls to 0)"'),
 # idx1 natw0: target 84 (no nat term)
 ('"page idx1 owned failed img9 nat0x5 dec3x7: op 353 page 0 (nat product rides the charge here - nat-zero stamp on the failed owned record falls to 0)"',
  '"page idx1 owned failed img9 nat0x5 dec3x7: op 353 page 84 (no nat term - nat-zero stamp on the failed owned record moves nothing here)"'),
 # idx1 nath0: target 84
 ('"page idx1 owned failed img9 nat5x0 dec3x7: op 353 page 0 (nat_h zero charges a zero term here; op 353 <= op 343 still)"',
  '"page idx1 owned failed img9 nat5x0 dec3x7: op 353 page 84 (nat_h zero moves nothing here - no nat term; op 353 <= op 344 still)"'),
 # idx1 dech0: target 0
 ('"page idx1 owned failed img9 nat5x5 dec3x0: op 353 page 84 still (dec_h zero stamp on the failed owned record moves nothing here - no dec term)"',
  '"page idx1 owned failed img9 nat5x5 dec3x0: op 353 page 0 (dec product rides the charge here - dec_h zero stamp on the failed owned record falls to 0)"'),
 # both-failed: 244 (string already 244 from blanket)
]
miss = []
for a, b in fixes:
    if a not in s:
        miss.append(a[:70])
    s = s.replace(a, b, 1)
# 5. Sec8 vars renamed for dec; far-args comment values.
s = s.replace("page_bg_id_nat", "page_bg_id_dec").replace("chrome_bg_id_nat", "chrome_bg_id_dec")
s = s.replace("//    (op 353 page 84 / chrome 48).", "//    (op 353 page 84 / chrome 48).")
s = s.replace('"out-of-range stamp moves nothing; op 353 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0"',
              '"out-of-range stamp moves nothing; op 353 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0"')
# 6. Sec9 stale comments referencing op348 target: update target mentions.
s = s.replace("(op348 holds at 0", "(op353 holds at 84")
s = s.replace("(op348 still 0", "(op353 still 84")
s = s.replace("op348 climbs to 1 here", "op353 holds at 84 here")
s = s.replace("op348 holds at 1 while op345 counts\n    //    1)", "op353 holds at 84 while op345 counts\n    //    1)")
s = s.replace("(op348 holds at 1, op330 back to 1)", "(op353 holds at 84, op330 back to 1)")
s = s.replace("(op348 falls to 0)", "(op353 holds at 84)")
# 7. <= op343 mentions in labels -> op344.
s = s.replace("op 353 <= op 343", "op 353 <= op 344")
# 8. Lifecycle comment: chrome 64 already -> 48 via blanket (check).
p.write_text(s)
print("misses:", miss)
print("op352 leftovers:", s.count("op 352"))
print("op353 page 100 leftovers:", s.count("op 353 page 100"))
print("op353 page 900 leftovers:", s.count("op 353 page 900"))
print("chrome 64 leftovers:", s.count("chrome 64"))
print("900== leftovers:", s.count("900=="))
