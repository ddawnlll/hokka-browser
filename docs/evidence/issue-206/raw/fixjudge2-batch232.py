import pathlib
p = pathlib.Path("judges/multidoc/uownidcnt_route_doc_test.c")
s = p.read_text()
# duplicate define: DOC_IMAGE_OWNED_COUNT exists (291, early) and my blanket replacement hit the 293 define line.
a = """// Batch-170 owned decoded bytes (op 293, inside parent).
#define DOC_IMAGE_OWNED_COUNT 293u"""
assert s.count(a)==1, s.count(a)
s = s.replace(a, """// Batch-170 owned decoded bytes (op 293, inside parent).
#define DOC_IMAGE_OWNED_DEC_BYTES 293u""", 1)
# remove duplicate 291 define added in new_def (keep the early canonical one)
b = """// Batch-169 owned count (op 291, inside parent).
#define DOC_IMAGE_OWNED_COUNT 291u
"""
assert s.count(b)==1
s = s.replace(b, "", 1)
# stale label fragments
s = s.replace("op 343 blocks == unfailed scan + op 353", "op 342 blocks == unfailed scan + failed scan")
s = s.replace('"page idx1 owned failed restored nat5x5 dec3x7: op 354 page 1 still (failed owned record with img_id charges here again), partition 2==1+1"',
              '"page idx1 owned failed restored nat5x5 dec3x7: op 354 page 1 still (idx0 adopted still counts here), partition 2==1+1"')
s = s.replace("(adopted owned record restored charges nothing here), op 253 pinned 3",
              "(adopted owned record restored still counts here), op 253 pinned 3")
s = s.replace("(adopted owned record restored charges nothing here; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 2==1+1",
              "(adopted owned record restored still counts here; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 2==1+1")
s = s.replace("failed+owner gates keep the owned adopted record out here while op 339 falls to 1;",
              "failed gate keeps the failed record out here while the adopted record counts (op 339 falls to 1);")
s = s.replace("op 342 blocks == bg nat + owned scan (op 243 counts 3)",
              "op 342 blocks == bg count scan + owned count scan (op 243 counts 3)")
s = s.replace('"page idx0 owned failed img7 nat20x10 dec5x8: op 354 page 0 (both failed owned records with img_id charge here while op 335 weighs 244, op 340 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 2==0+2"',
              '"page idx0 owned failed img7 nat20x10 dec5x8: op 354 page 0 (failed gate drops both failed owned records here while op 335 weighs 244, op 340 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 2==0+2"')
p.write_text(s)
print("OWNED_COUNT defines:", s.count("#define DOC_IMAGE_OWNED_COUNT"))
print("OWNED_DEC define ok:", "#define DOC_IMAGE_OWNED_DEC_BYTES 293u" in s)
