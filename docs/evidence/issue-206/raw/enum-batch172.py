import re, pathlib
s=pathlib.Path("core/lifecycle.goose").read_text()
fns={}
for m in re.finditer(r"fn (\w+_image\w*)\(eng: Engine&\) -> u64 \{", s):
    name=m.group(1); start=m.end(); end=s.index("\n}", start); fns[name]=s[start:end]
def gate(body):
    i=body.find("if im.")
    if i<0: return "LEN" if "eng.images.len as u64" in body else "?"
    j=body.index("{", i); return body[i+3:j].strip()
def charge(body):
    if "dec_w as u64" in body and "* 4" in body: return "decbytes"
    if "nat_w as u64" in body and "* 4" in body: return "natbytes"
    if "b += 1" in body: return "count"
    if "eng.images.len as u64" in body: return "countlen"
    return "?"
h=pathlib.Path("core/hokka.goose").read_text()
opmap={int(k):v for k,v in re.findall(r"if op == (\d+) \{ return (\w+)\(eng\)", h)}
def toks(g):
    t=[]
    if "failed != 0" in g: t.append("F")
    if "failed == 0" in g: t.append("U")
    if "img_id != 0" in g: t.append("I")
    if "nat_w != 0" in g and "nat_h != 0" in g: t.append("N")
    if "dec_w != 0" in g and "dec_h != 0" in g: t.append("D")
    if "dom_dense == NONE_U32" in g: t.append("G")
    if "dom_dense != NONE_U32" in g: t.append("O")
    return "".join(t) or ("LEN" if g=="LEN" else g)
seen={}
for op in sorted(opmap):
    if op<209: continue
    fn=opmap[op]; b=fns.get(fn,""); g=gate(b); tk=toks(g); ch=charge(b)
    seen.setdefault((tk,ch),[]).append(op)
    print(op, fn, ch, tk, "|", g.replace("\n"," ")[:160])
print("\n--- duplicates ---")
for k,v in sorted(seen.items()):
    if len(v)>1: print(k,v)
print("\n--- MISSING ownerless gate G x F/U/none x I/noI x N/noN x D/noD x count/nat/dec ---")
for fam in ["F","U",""]:
  for idt in ["I",""]:
    for nat in ["N",""]:
      for dec in ["D",""]:
        for ch in ["count","natbytes","decbytes"]:
          tk=fam+idt+nat+dec+"G"
          if (tk,ch) not in seen: print("MISSING",repr(tk),ch)
print("\n--- MISSING owned gate O x F/U/none x I/noI x N/noN x D/noD x count/nat/dec ---")
for fam in ["F","U",""]:
  for idt in ["I",""]:
    for nat in ["N",""]:
      for dec in ["D",""]:
        for ch in ["count","natbytes","decbytes"]:
          tk=fam+idt+nat+dec+"O"
          if (tk,ch) not in seen: print("MISSING",repr(tk),ch)
