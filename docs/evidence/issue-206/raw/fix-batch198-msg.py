import pathlib
p = pathlib.Path("judges/multidoc/uownbothdb_route_doc_test.c")
s = p.read_text()
old = '"page idx0 owned adopted img7 nat20x10 dec5x8: op 320 page 160 (unfailed owned record weighs here), op 253 pinned 1, partition 0+160==160"'
new = '"page idx0 owned adopted img7 nat20x10 dec5x8: op 320 page 160 (unfailed owned record weighs here), op 253 pinned 1, partition 160+0==160"'
assert old in s
s = s.replace(old, new, 1)
p.write_text(s)
print("fixed")
