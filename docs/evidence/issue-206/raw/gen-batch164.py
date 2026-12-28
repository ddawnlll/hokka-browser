#!/usr/bin/env python3
"""Batch164 RED judge generation (derived from batch163 judge).
Op286 = id+natural decoded bytes: img_id!=0 && nat!=0, charge dec_w*dec_h*4 (NO failed gate, NO dec gate).
Ungated twin of op278 (unfailed) / op240 (failed); partition op278+op240==op286 EVERY stamp:
 fresh 0+0==0; adopted 160+0==160; failed 160+84==244; img0 160+0==160 (idx1 invisible here too);
 nat0 160+0==160 (idx1 drops all three); dec0 160+0==160 (zero term); restamp-failed 0+160==160; chrome 0+48==48.
Reset page 0/chrome 48; reload page 0/chrome 48.
"""
import pathlib, re
old = pathlib.Path("judges/multidoc/idnatcntb_route_doc_test.c").read_text()
s = old
s = s.replace("idnatcntb_route_doc_test.c", "idnatb2_route_doc_test.c")
s = s.replace("idnatcntb", "idnatb2")
s = s.replace("page285.png", "page286.png").replace("page2-285.png", "page2-286.png").replace("chrome285.png", "chrome286.png")
s = s.replace(
"""// Batch-163 with-img_id natural-dims image record count
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec term, charge 1).
#define DOC_IMAGE_ID_NAT_COUNT 285u""",
"""// Batch-163 with-img_id natural-dims image record count
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec term, charge 1). (pinned predecessor in this judge).
#define DOC_IMAGE_ID_NAT_COUNT 285u

// Batch-164 with-img_id natural-gated decoded image bytes
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec-nonzero terms, charge dec_w*dec_h*4).
#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u""")
assert s.count("#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u") == 1
assert s.count("#define PAGE_CORE_FRESH    1373ULL") == 1, s.count("#define PAGE_CORE_FRESH    1373ULL")
assert s.count("#define CHROME_CORE_FRESH  1275ULL") == 1
s = s.replace("#define PAGE_CORE_FRESH    1373ULL", "#define PAGE_CORE_FRESH    1371ULL")
s = s.replace("#define CHROME_CORE_FRESH  1275ULL", "#define CHROME_CORE_FRESH  1273ULL")
NEWVALS  = [0,0,0, 160,244,160,160,160,160,160,160, 160,160,160, 0,0]
NEWCHROME= [0,0,0, 0,0,0,0,0,0,0,0, 48,48,48, 48,48]
assert len(NEWVALS)==16
lines = s.split("\n")
blocks=[]
i=0
while i < len(lines):
    if "DOC_IMAGE_ID_NAT_COUNT" in lines[i] and "#define" not in lines[i] and "page_id_nat_count" not in lines[i] and "chrome_id_nat_count" not in lines[i] and "DOC_UNKNOWN" not in lines[i] and "4242u" not in lines[i]:
        j=i
        while j>=0 and "check(" not in lines[j]: j-=1
        grp=[k for k in range(j,i+1) if "DOC_IMAGE_ID_NAT_COUNT" in lines[k] and "#define" not in lines[k] and "page_id_nat" not in lines[k] and "chrome_id_nat" not in lines[k]]
        k=i+1
        while k < len(lines) and "DOC_IMAGE_ID_NAT_COUNT" in lines[k]:
            grp.append(k); k+=1
        blocks.append((j,grp)); i=(grp[-1]+1) if grp else i+1; continue
    i+=1
print("blocks:",len(blocks),[(b[0]+1,[g+1 for g in b[1]]) for b in blocks])
assert len(blocks)==len(NEWVALS), (len(blocks), len(NEWVALS))
for (j,grp),val,cval in zip(blocks,NEWVALS,NEWCHROME):
    done=False
    for i in grp:
        m=re.search(r"(DOC_IMAGE_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i]=lines[i][:m.start(2)]+str(val)+lines[i][m.end(2):]; print("block check@",j+1,"page",i+1,m.group(2),"->",val); done=True; break
    assert done, j
    done=False
    for i in grp:
        m=re.search(r"(DOC_IMAGE_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i]=lines[i][:m.start(2)]+str(cval)+lines[i][m.end(2):]; print("block check@",j+1,"chrome",i+1,m.group(2),"->",cval); done=True; break
    assert done, j
found=False
for i,l in enumerate(lines):
    if "DOC_IMAGE_ID_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2" in l:
        print("far-args page line at",i+1,"expecting rewiring to op286==160 post-replace"); found=True; break
assert found
s="\n".join(lines)
s=s.replace("DOC_IMAGE_ID_NAT_COUNT","DOC_IMAGE_ID_NAT_DEC_BYTES")
s=s.replace("#define DOC_IMAGE_ID_NAT_DEC_BYTES 285u","#define DOC_IMAGE_ID_NAT_COUNT 285u")
# restore predecessor define shadowed by replace: the original predecessor #define line now reads DEC_BYTES 286 (correct) and new one also; count check:
print("DEC_BYTES refs:",s.count("DOC_IMAGE_ID_NAT_DEC_BYTES"),"NAT_COUNT refs:",s.count("DOC_IMAGE_ID_NAT_COUNT"))
assert s.count("#define DOC_IMAGE_ID_NAT_COUNT 285u")==1, s.count("#define DOC_IMAGE_ID_NAT_COUNT 285u")
assert s.count("#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u")==1
s=s.replace("page_id_nat_count","page_id_nat_dec_bytes").replace("chrome_id_nat_count","chrome_id_nat_dec_bytes")
s=s.replace("page_idnatb2","page-idnatb2").replace("chrome_idnatb2","chrome-idnatb2")
s=s.replace("with-img_id NATURAL-dims image RECORD COUNT resolve","with-img_id NATURAL-gated DECODED image BYTES resolve")
# fix far-args hard literal (line ~3318) left at predecessor count value 2
assert s.count("DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 2,")==1
s=s.replace("DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 2,","DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,")
# prose core numbers (comments + one check string): titles page-idnatb2/chrome-idnatb2 -> 1371/1273, fused 2644
s=s.replace("(2648/1275)","(2644/1273)").replace("(page 1373 / chrome 1275","(page 1371 / chrome 1273").replace("page 1373 / chrome 1275","page 1371 / chrome 1273")
pathlib.Path("judges/multidoc/idnatb2_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/idnatb2_route_doc_test.c len",len(s))
