import pathlib, re
s = pathlib.Path("/tmp/stage1.c").read_text()
s = s.replace("page261.png","page262.png").replace("page2-261.png","page2-262.png").replace("chrome261.png","chrome262.png")
# protagonist page stages: the 7 "== 1" in middle stages -> ==800. All ==1 page protagonist are idx stages where bytes=800.
# Chrome protagonist checks are ==0 already correct.
s = s.replace("DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1", "DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800")
# Messages: "op 262 page 1" -> "op 262 page 800", "op 262 page 1 still" etc. Also "op 262 page 1 in full"
s = s.replace("op 262 page 1 still", "op 262 page 800 still")
s = s.replace("op 262 page 1 in full", "op 262 page 800 in full")
s = s.replace("op 262 page 1 (", "op 262 page 800 (")
s = s.replace("op 262 page 1;", "op 262 page 800;")
# header will be rewritten separately; fix count-specific wording in check strings minimally:
# "counts here at once" etc remains ok. Fix "counting 1 here" phrases inside messages? Those were for op261 check strings: "weigh 800/160 there while counting 1 here" -> now protagonist weighs 800.
# Replace in check strings only? global replace of that phrase:
s = s.replace("while counting 1 here", "while weighing 800 here")
s = s.replace("counts the same 1", "weighs the same 800")
s = s.replace("counts here at once at 1", "weighs here at once at 800")
pathlib.Path("judges/multidoc/unfailedbothnb_route_doc_test.c").parent.mkdir(parents=True, exist_ok=True)
pathlib.Path("judges/multidoc/unfailedbothnb_route_doc_test.c").write_text(s)
print("written", len(s))
# sanity: protagonist eqs
for m in re.finditer(r"DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) == (\d+)", s):
    pass
print("PAGE 800 count", s.count("DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800"))
print("PAGE 0 count", s.count("DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0"))
print("PAGE 1 count", s.count("DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1"))
