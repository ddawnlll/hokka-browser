#!/usr/bin/env python3
"""Batch183 probe generator: clone probe-batch182.c -> probe-batch183.c with op305 scan.

Op 305 predicted = sum(dec_w*dec_h*4 over records dom_dense!=NONE && nat_w!=0 && nat_h!=0)
-- owned natural-gated DECODED BYTES; decoded-charge twin of op304 on the owned nat
gate; partition twin vs op302 (bg nat-gated dec bytes) on op283 (total nat-gated
dec bytes), mirroring batch180 (bgnatdecB 302 + owned scan == total 283).
Probe-verified BEFORE judge authoring (train rule): the scan sum must equal
op283 - op302 on every stamp, and op305 must answer 0 (fallback) pre-fix.
Run once; kept in raw as the generation record.
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch182.c").read_text()
body = src

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:120]
    body = body.replace(old, new, cnt)

rep("""// probe-batch182.c -- owned natural-GATED NATURAL BYTES discriminator (batch 182, #206)
// Predicted op304 = sum(nat_w*nat_h*4 over records dom_dense!=NONE && nat_w!=0 && nat_h!=0)
// (owned + nat-gated ONLY; NO failed/img_id/dec terms) -- natural-byte charge twin
// of op303 on the owned nat gate; partition twin vs op282 with bg nat-gated nat bytes
// (op301), mirroring batch179 (bgnatnatB 301 + owned scan == total nat-gated nat bytes 282).""",
"""// probe-batch183.c -- owned natural-GATED DECODED BYTES discriminator (batch 183, #206)
// Predicted op305 = sum(dec_w*dec_h*4 over records dom_dense!=NONE && nat_w!=0 && nat_h!=0)
// (owned + nat-gated ONLY; NO failed/img_id/dec-nonzero terms) -- decoded-byte charge
// twin of op304 on the owned nat gate; partition twin vs op283 with bg nat-gated dec
// bytes (op302), mirroring batch180 (bgnatdecB 302 + owned scan == total nat-gated dec
// bytes 283).""")

rep('page-own304', 'page-own305')
rep('chrome-own304', 'chrome-own305')
rep('bg304.png', 'bg305.png')
rep('page304.png', 'page305.png')
rep('page2-304.png', 'page2-305.png')
rep('cbg304.png', 'cbg305.png')
rep('chrome304.png', 'chrome305.png')

rep("""static uint64_t ownnatb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}""",
"""static uint64_t ownnatb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t ownnatdecb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}""")

rep("""    uint64_t ownb = ownnatb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu 252=%llu 303=%llu 304?=%llu ownnatB=%llu bgnatB(301)=%llu part282=%s 300=%llu 301=%llu 302=%llu 288=%llu 289=%llu 290=%llu 291=%llu 292=%llu 293=%llu 294=%llu 295=%llu 296=%llu 297=%llu 298=%llu 299=%llu 211=%llu 256=%llu 251=%llu 280=%llu 281=%llu 282=%llu 283=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)R(252,doc),(unsigned long long)R(303,doc),(unsigned long long)R(304,doc),(unsigned long long)ownb,(unsigned long long)R(301,doc),
      ownb+R(301,doc)==R(282,doc)?"OK":"MISMATCH",""",
"""    uint64_t ownb = ownnatb(doc);
    uint64_t owndecb = ownnatdecb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu 252=%llu 303=%llu 304=%llu 305?=%llu ownnatdecB=%llu bgnatdecB(302)=%llu part283=%s 300=%llu 301=%llu 302=%llu 288=%llu 289=%llu 290=%llu 291=%llu 292=%llu 293=%llu 294=%llu 295=%llu 296=%llu 297=%llu 298=%llu 299=%llu 211=%llu 256=%llu 251=%llu 280=%llu 281=%llu 282=%llu 283=%llu\\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)R(252,doc),(unsigned long long)R(303,doc),(unsigned long long)R(304,doc),(unsigned long long)R(305,doc),(unsigned long long)owndecb,(unsigned long long)R(302,doc),
      owndecb+R(302,doc)==R(283,doc)?"OK":"MISMATCH",""")

rep("""  printf("unknown op304=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(304,9u,0,0,0),(unsigned long long)hokka_doc_state_op(304,DOC_PAGE,4242u,7u,99ULL));""",
"""  printf("unknown op305=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(305,9u,0,0,0),(unsigned long long)hokka_doc_state_op(305,DOC_PAGE,4242u,7u,99ULL));""")

out = pathlib.Path("docs/evidence/issue-206/raw/probe-batch183.c")
out.write_text(body)
print("probe-batch183.c written", len(body))
