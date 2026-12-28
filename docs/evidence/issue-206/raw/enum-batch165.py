import re, pathlib
s=pathlib.Path("core/lifecycle.goose").read_text()
fns={}
for m in re.finditer(r"fn (\w+_image\w*)\(eng: Engine&\) -> u64 \{", s):
    name=m.group(1); start=m.end()
    # body until closing brace at col0 ^}
    end=s.index("\n}", start)
    fns[name]=s[start:end]
def gate(body):
    i=body.find("if im.")
    if i<0: return "LEN" if "eng.images.len as u64" in body else "?"
    j=body.index("{", i)
    return body[i+3:j].strip()
def charge(body):
    if "dec_w as u64" in body and "* 4" in body: return "decbytes"
    if "nat_w as u64" in body and "* 4" in body: return "natbytes"
    if "b += 1" in body: return "count"
    if "eng.images.len as u64" in body: return "countlen"
    return "?"
h=pathlib.Path("core/hokka.goose").read_text()
opmap={int(k):v for k,v in re.findall(r"if op == (\d+) \{ return (\w+)\(eng\)", h)}
# normalize gate to tokens
def toks(g):
    t=[]
    if "failed != 0" in g: t.append("F")
    if "failed == 0" in g: t.append("U")
    if "img_id != 0" in g: t.append("I")
    if "nat_w != 0" in g and "nat_h != 0" in g: t.append("N")
    if "dec_w != 0" in g and "dec_h != 0" in g: t.append("D")
    if "dec_w == 0" in g: t.append("?")
    return "".join(t) or ("LEN" if g=="LEN" else g)
seen={}
print("op fn charge gate-tokens rawgate")
for op in range(209,286):
    fn=opmap.get(op,"?")
    b=fns.get(fn,"")
    g=gate(b); tk=toks(g); ch=charge(b)
    print(op, fn, ch, tk, "|", g.replace("\n"," "))
    seen.setdefault((tk,ch),[]).append(op)
print("\n--- duplicates (gate,charge) mapped to >1 op ---")
for k,v in sorted(seen.items()):
    if len(v)>1: print(k,v)
print("\n--- MISSING cells: family F/U/none x I/noI x N/noN x D/noD x {count,natbytes,decbytes} ---")
for fam in ["F","U",""]:
  for idt in ["I",""]:
    for nat in ["N",""]:
      for dec in ["D",""]:
        for ch in ["count","natbytes","decbytes"]:
          tk=fam+idt+nat+dec
          have=seen.get((tk,ch))
          if not have: print("MISSING", repr(tk), ch)
