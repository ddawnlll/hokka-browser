#!/usr/bin/env python3
"""Batch182 probe generator: clone probe-batch181.c -> probe-batch182.c with op304 scan.

Op 304 predicted = sum(nat_w*nat_h*4 over records dom_dense!=NONE && nat!=0)
-- owned natural-gated NATURAL BYTES; partition twin vs op301 on op282.
Probe-verified BEFORE judge authoring (train rule): the scan sum must equal
op282 - op301 on every stamp, and op304 must answer 0 (fallback) pre-fix.
Run once; kept in raw as the generation record.
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch181.c").read_text()
body = src

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:120]
    body = body.replace(old, new, cnt)

rep("""// probe-batch181.c -- owned natural-GATED COUNT discriminator (batch 181, #206)
// Predicted op303 = count(records dom_dense!=NONE && nat_w!=0 && nat_h!=0)
// (owned + nat-gated ONLY; NO failed/img_id/dec terms) -- owned-gate complement
// of op300 on the nat gate; partition twin vs op252 with bg nat-gated count,
// mirroring batch175 (owndecC 297 + bgdecC 294 == total dec-gated count 251).
// Fixture: page <style> bg + 2 <img> (bg idx2); chrome <style> bg + 1 <img> (bg idx1).""",
"""// probe-batch182.c -- owned natural-GATED NATURAL BYTES discriminator (batch 182, #206)
// Predicted op304 = sum(nat_w*nat_h*4 over records dom_dense!=NONE && nat_w!=0 && nat_h!=0)
// (owned + nat-gated ONLY; NO failed/img_id/dec terms) -- natural-byte charge twin
// of op303 on the owned nat gate; partition twin vs op282 with bg nat-gated nat bytes
// (op301), mirroring batch179 (bgnatnatB 301 + owned scan == total nat-gated nat bytes 282).
// Fixture: page <style> bg + 2 <img> (bg idx2); chrome <style> bg + 1 <img> (bg idx1).""")

rep('page-own303', 'page-own304')
rep('chrome-own303', 'chrome-own304')
rep('bg303.png', 'bg304.png')
rep('page303.png', 'page304.png')
rep('page2-303.png', 'page2-304.png')
rep('cbg303.png', 'cbg304.png')
rep('chrome303.png', 'chrome304.png')

rep("""static uint64_t ownnatc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i)) s+=1;
  return s;
}""",
"""static uint64_t ownnatc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i)) s+=1;
  return s;
}
static uint64_t ownnatb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i))
    s += R(113,doc,(uint32_t)i)*R(114,doc,(uint32_t)i)*4;
  return s;
}""")

rep("""    printf("  doc%u 19=%llu 208=%llu 5=%llu 252=%llu 303?=%llu ownnatC=%llu bgnatC=%llu part252=%s 300=%llu 301=%llu 302=%llu 288=%llu 289=%llu 290=%llu 291=%llu 292=%llu 293=%llu 294=%llu 295=%llu 296=%llu 297=%llu 298=%llu 299=%llu 211=%llu 256=%llu 251=%llu 280=%llu 281=%llu 282=%llu 283=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)R(252,doc),(unsigned long long)R(303,doc),(unsigned long long)own,(unsigned long long)bg,
      own+bg==R(252,doc)?"OK":"MISMATCH",
      (unsigned long long)R(300,doc),(unsigned long long)R(301,doc),(unsigned long long)R(302,doc),""",
"""    uint64_t ownb = ownnatb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu 252=%llu 303=%llu 304?=%llu ownnatB=%llu bgnatB(301)=%llu part282=%s 300=%llu 301=%llu 302=%llu 288=%llu 289=%llu 290=%llu 291=%llu 292=%llu 293=%llu 294=%llu 295=%llu 296=%llu 297=%llu 298=%llu 299=%llu 211=%llu 256=%llu 251=%llu 280=%llu 281=%llu 282=%llu 283=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)R(252,doc),(unsigned long long)R(303,doc),(unsigned long long)R(304,doc),(unsigned long long)ownb,(unsigned long long)R(301,doc),
      ownb+R(301,doc)==R(282,doc)?"OK":"MISMATCH",
      (unsigned long long)R(300,doc),(unsigned long long)R(301,doc),(unsigned long long)R(302,doc),""")

rep("""  printf("unknown op303=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(303,9u,0,0,0),(unsigned long long)hokka_doc_state_op(303,DOC_PAGE,4242u,7u,99ULL));""",
"""  printf("unknown op304=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(304,9u,0,0,0),(unsigned long long)hokka_doc_state_op(304,DOC_PAGE,4242u,7u,99ULL));""")

out = pathlib.Path("docs/evidence/issue-206/raw/probe-batch182.c")
out.write_text(body)
print("probe-batch182.c written", len(body))
