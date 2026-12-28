#!/usr/bin/env python3
"""Batch165 RED judge generation (derived from batch164 judge).
Op287 = id+natural natural bytes: img_id!=0 && nat!=0, charge nat_w*nat_h*4 (NO failed gate, NO dec gate).
Ungated twin of op274 (unfailed) / op242 (failed); partition op274+op242==op287 EVERY stamp:
 fresh 0+0==0; adopted 800+0==800; failed 800+100==900; img0 800+0==800 (idx1 invisible here too);
 nat0 800+0==800 (idx1 drops all three); dec0 800+100==900 (idx1 still weighs natural bytes);
 restamp-failed 0+900==900; chrome 0+64==64.
Reset page 0/chrome 64; reload page 0/chrome 64.
New fresh-core numbers are filled from probe-batch165 first run (see gen script below-run order):
we first write placeholders, build probe, read cores, then rewrite. This script is run twice:
pass 1 with --stage1 writes judge with cores 0/0 (probe only needs titles); pass 2 rewrites cores.
"""
import pathlib, re, sys
old = pathlib.Path("judges/multidoc/idnatb2_route_doc_test.c").read_text()
s = old
s = s.replace("idnatb2_route_doc_test.c", "idnatb3_route_doc_test.c")
s = s.replace("idnatb2", "idnatb3")
s = s.replace("page286.png", "page287.png").replace("page2-286.png", "page2-287.png").replace("chrome286.png", "chrome287.png")
s = s.replace(
"""// Batch-164 with-img_id natural-gated decoded image bytes
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec-nonzero terms, charge dec_w*dec_h*4).
#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u""",
"""// Batch-164 with-img_id natural-gated decoded image bytes
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec-nonzero terms, charge dec_w*dec_h*4).
// (pinned predecessor in this judge).
#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u

// Batch-165 with-img_id natural-gated natural image bytes
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec-nonzero terms, charge nat_w*nat_h*4).
#define DOC_IMAGE_ID_NAT_NAT_BYTES 287u""")
assert s.count("#define DOC_IMAGE_ID_NAT_NAT_BYTES 287u") == 1
# values per stamp in block order (same 16 blocks as batch164 generator NEWVALS layout)
NEWVALS  = [0,0,0, 800,900,800,800,800,900,900,900, 900,900,900, 0,0]
NEWCHROME= [0,0,0, 0,0,0,0,0,0,0,0, 64,64,64, 64,64]
assert len(NEWVALS)==16
lines = s.split("\n")
blocks=[]
i=0
while i < len(lines):
    if "DOC_IMAGE_ID_NAT_DEC_BYTES" in lines[i] and "#define" not in lines[i] and "page_id_nat_dec_bytes" not in lines[i] and "chrome_id_nat_dec_bytes" not in lines[i] and "DOC_UNKNOWN" not in lines[i] and "4242u" not in lines[i]:
        j=i
        while j>=0 and "check(" not in lines[j]: j-=1
        grp=[k for k in range(j,i+1) if "DOC_IMAGE_ID_NAT_DEC_BYTES" in lines[k] and "#define" not in lines[k] and "page_id_nat" not in lines[k] and "chrome_id_nat" not in lines[k]]
        k=i+1
        while k < len(lines) and "DOC_IMAGE_ID_NAT_DEC_BYTES" in lines[k]:
            grp.append(k); k+=1
        blocks.append((j,grp)); i=(grp[-1]+1) if grp else i+1; continue
    i+=1
print("blocks:",len(blocks),[(b[0]+1,[g+1 for g in b[1]]) for b in blocks])
assert len(blocks)==len(NEWVALS), (len(blocks), len(NEWVALS))
for (j,grp),val,cval in zip(blocks,NEWVALS,NEWCHROME):
    done=False
    for i in grp:
        m=re.search(r"(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i]=lines[i][:m.start(2)]+str(val)+lines[i][m.end(2):]; print("block check@",j+1,"page",i+1,m.group(2),"->",val); done=True; break
    assert done, j
    done=False
    for i in grp:
        m=re.search(r"(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i]=lines[i][:m.start(2)]+str(cval)+lines[i][m.end(2):]; print("block check@",j+1,"chrome",i+1,m.group(2),"->",cval); done=True; break
    assert done, j
found=False
for i,l in enumerate(lines):
    if "DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160" in l:
        print("far-args page line at",i+1); found=True; break
assert found
s="\n".join(lines)
s=s.replace("DOC_IMAGE_ID_NAT_DEC_BYTES","DOC_IMAGE_ID_NAT_NAT_BYTES")
s=s.replace("#define DOC_IMAGE_ID_NAT_NAT_BYTES 286u","#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u")
print("NAT_NAT refs:",s.count("DOC_IMAGE_ID_NAT_NAT_BYTES"),"DEC_BYTES refs:",s.count("DOC_IMAGE_ID_NAT_DEC_BYTES"))
assert s.count("#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u")==1, s.count("#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u")
assert s.count("#define DOC_IMAGE_ID_NAT_NAT_BYTES 287u")==1
s=s.replace("page_id_nat_dec_bytes","page_id_nat_nat_bytes").replace("chrome_id_nat_dec_bytes","chrome_id_nat_nat_bytes")
s=s.replace("page-idnatb3","page-idnatb3").replace("chrome-idnatb3","chrome-idnatb3")
s=s.replace("with-img_id NATURAL-gated DECODED image BYTES resolve","with-img_id NATURAL-gated natural image BYTES resolve")
assert s.count("DOC_IMAGE_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,")==1
s=s.replace("DOC_IMAGE_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,","DOC_IMAGE_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,")
pathlib.Path("judges/multidoc/idnatb3_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/idnatb3_route_doc_test.c len",len(s))
