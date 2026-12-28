#!/usr/bin/env python3
"""Batch163 RED judge generation (derived from batch162 judge).
Op285 = id+natural count: img_id!=0 && nat_w!=0 && nat_h!=0 (NO failed, NO dec).
Ungated twin of op279 (unfailed) / op226 (failed); partition op279+op226==op285 EVERY stamp:
 fresh 0+0==0; adopted 1+0==1; failed 1+1==2; img0 1+0==1 (idx1 invisible here too);
 nat0/still 1+0==1 (idx1 drops all three); dec0 1+1==2 (NO dec term); restamp-failed 0+2==2; chrome 0+1==1.
Reset page 0/chrome 1; reload page 0/chrome 1.
"""
import pathlib, re
old = pathlib.Path("judges/multidoc/totalimgcntb_route_doc_test.c").read_text()
s = old
s = s.replace("totalimgcntb_route_doc_test.c", "idnatcntb_route_doc_test.c")
s = s.replace("totalimgcntb", "idnatcntb")
s = s.replace("page284.png", "page285.png").replace("page2-284.png", "page2-285.png").replace("chrome284.png", "chrome285.png")
s = s.replace(
"""// Batch-162 total-image record count
// (every record; NO failed term, NO img_id term, NO nat term,
// NO dec term, charge 1).
#define DOC_IMAGE_TOTAL_COUNT 284u""",
"""// Batch-162 total-image record count
// (every record; NO failed term, NO img_id term, NO nat term,
// NO dec term, charge 1). (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_COUNT 284u

// Batch-163 with-img_id natural-dims image record count
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec term, charge 1).
#define DOC_IMAGE_ID_NAT_COUNT 285u""")
assert s.count("#define DOC_IMAGE_ID_NAT_COUNT 285u") == 1
assert s.count("#define PAGE_CORE_FRESH    1376ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1278ULL") == 1
# protagonist blocks (page lines): 17 as in batch162 incl far-args line treated in-block
# Order: fresh523? mapping:
# 1 fresh-big (line690): 0/0
# 2 chrome-sel fresh (830): 0/0
# 3 page-sel fresh (946): 0/0
# 4 adopted (1166): 1/0
# 5 failed (1414): 2/0
# 6 img0 (1652): 1/0
# 7 nat0x5 (1883): 1/0
# 8 nat5x0 (2093): 1/0
# 9 dec0x9 (2320): 2/0
# 10 dec3x0 (2527): 2/0
# 11 restamp-failed (2774): 2/0
# 12 chrome (3040): page2/chrome1
# 13 farargs main (3306): 2/1  (page value same as chrome-stage standing: page2 chrome1)
# 14 farargs extra line (3308): page==2 (handled separately, excluded from block count like gen162)
# 15 pure (3446): 2/1
# 16 reset (3580): 0/1
# 17 reload (3697): 0/1
NEWVALS  = [0,0,0, 1,2,1,1,1,2,2,2, 2,2,2, 0,0]
NEWCHROME= [0,0,0, 0,0,0,0,0,0,0,0, 1,1,1, 1,1]
assert len(NEWVALS)==16
lines = s.split("\n")
blocks=[]
i=0
while i < len(lines):
    if "DOC_IMAGE_TOTAL_COUNT" in lines[i] and "#define" not in lines[i] and "page_total_count" not in lines[i] and "chrome_total_count" not in lines[i] and "DOC_UNKNOWN" not in lines[i] and "4242u" not in lines[i]:
        j=i
        while j>=0 and "check(" not in lines[j]: j-=1
        grp=[k for k in range(j,i+1) if "DOC_IMAGE_TOTAL_COUNT" in lines[k] and "#define" not in lines[k] and "page_total" not in lines[k] and "chrome_total" not in lines[k]]
        k=i+1
        while k < len(lines) and "DOC_IMAGE_TOTAL_COUNT" in lines[k]:
            grp.append(k); k+=1
        blocks.append((j,grp)); i=(grp[-1]+1) if grp else i+1; continue
    i+=1
print("blocks:",len(blocks),[(b[0]+1,[g+1 for g in b[1]]) for b in blocks])
# gen162 had 17 blocks incl unknown-doc as a block; here unknown excluded => expect 16
assert len(blocks)==len(NEWVALS), (len(blocks), len(NEWVALS))
for (j,grp),val,cval in zip(blocks,NEWVALS,NEWCHROME):
    done=False
    for i in grp:
        m=re.search(r"(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i]=lines[i][:m.start(2)]+str(val)+lines[i][m.end(2):]; print("block check@",j+1,"page",i+1,m.group(2),"->",val); done=True; break
    assert done
    done=False
    for i in grp:
        m=re.search(r"(DOC_IMAGE_TOTAL_COUNT, DOC_CHROME, 0, 0, 0\) == )(\d+)", lines[i])
        if m:
            lines[i]=lines[i][:m.start(2)]+str(cval)+lines[i][m.end(2):]; print("block check@",j+1,"chrome",i+1,m.group(2),"->",cval); done=True; break
    assert done
# far-args extra line inside block13: DOC_PAGE, 4242u ... == 2 -> 2 (unchanged value, assert present)
found=False
for i,l in enumerate(lines):
    if "DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2" in l:
        print("far-args page line at",i+1,"already 2 (correct)"); found=True; break
assert found
s="\n".join(lines)
s=s.replace("DOC_IMAGE_TOTAL_COUNT","DOC_IMAGE_ID_NAT_COUNT")
s=s.replace("#define DOC_IMAGE_ID_NAT_COUNT 284u","#define DOC_IMAGE_TOTAL_COUNT 284u")
print("ID_NAT_COUNT refs:",s.count("DOC_IMAGE_ID_NAT_COUNT"),"TOTAL_COUNT refs:",s.count("DOC_IMAGE_TOTAL_COUNT"))
assert s.count("#define DOC_IMAGE_TOTAL_COUNT 284u")==1
assert s.count("#define DOC_IMAGE_ID_NAT_COUNT 285u")==1
s=s.replace("page_total_count","page_id_nat_count").replace("chrome_total_count","chrome_id_nat_count")
# header protagonist values text: patch the 17-block comment numbers are prose; leave (judge comments describe 284 predecessor sections inherit). Update title lines minimally:
s=s.replace("TOTAL image RECORD COUNT resolve","with-img_id NATURAL-dims image RECORD COUNT resolve")
pathlib.Path("judges/multidoc/idnatcntb_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/idnatcntb_route_doc_test.c len",len(s))
