#!/usr/bin/env python3
"""Batch184 probe generator: clone probe-batch183.c -> probe-batch184.c with op306 scan.

Op 306 predicted = count(dom_dense==NONE_U32 && nat_w!=0 && nat_h!=0 && dec_w!=0 && dec_h!=0)
-- background both-gated COUNT; count twin of op288 on both gate; partition twin vs
owned-both scan on op253 (total both-gated count), mirroring batches 172/175/178/181.
Probe-verified BEFORE judge authoring (train rule): bgbothC + ownbothC == op253 on every
stamp, and op306 must answer 0 (fallback) pre-fix.
Run once; kept in raw as the generation record.
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch183.c").read_text()
body = src

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:120]
    body = body.replace(old, new, cnt)

rep("""// probe-batch183.c -- owned natural-GATED DECODED BYTES discriminator (batch 183, #206)
// Predicted op305 = sum(dec_w*dec_h*4 over records dom_dense!=NONE && nat_w!=0 && nat_h!=0)
// (owned + nat-gated ONLY; NO failed/img_id/dec-nonzero terms) -- decoded-byte charge
// twin of op304 on the owned nat gate; partition twin vs op283 with bg nat-gated dec
// bytes (op302), mirroring batch180 (bgnatdecB 302 + owned scan == total nat-gated dec
// bytes 283).""",
"""// probe-batch184.c -- background BOTH-GATED COUNT discriminator (batch 184, #206)
// Predicted op306 = count(records dom_dense==NONE && nat_w!=0 && nat_h!=0 && dec_w!=0 && dec_h!=0)
// (ownerless + both-gated ONLY; NO failed/img_id terms) -- count twin of op288 on the
// both gate; partition twin vs owned-both scan on op253 (total both-gated count 253),
// mirroring batch178 (bgnatC 300 + owned scan == total nat-gated count 252) and
// batch172 (bgdecC 294 + owned scan == total dec-gated count 251).""")

rep("page-own305", "page-bg306")
rep("chrome-own305", "chrome-bg306")
rep("bg305.png", "bg306.png")
rep("page305.png", "page306.png")
rep("page2-305.png", "page2-306.png")
rep("cbg305.png", "cbg306.png")
rep("chrome305.png", "chrome306.png")

rep("""static uint64_t bgnatc(uint32_t doc){""",
"""static int dec_gated(uint32_t doc, uint32_t i){ return hokka_doc_state_op(115,doc,i,0,0)!=0 && hokka_doc_state_op(116,doc,i,0,0)!=0; }
static uint64_t bgbothc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s+=1;
  return s;
}
static uint64_t ownbothc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s+=1;
  return s;
}
static uint64_t bgnatc(uint32_t doc){""")

rep("""    uint64_t n=R(5,doc);""",
"""    { uint64_t bc=bgbothc(doc), oc=ownbothc(doc);
      printf("  doc%u BOTH: bgbothC=%llu ownbothC=%llu part253=%s op253=%llu op306?=%llu op254=%llu op255=%llu op300=%llu op303=%llu\\\\n",
        doc,(unsigned long long)bc,(unsigned long long)oc,
        bc+oc==R(253,doc)?"OK":"MISMATCH",
        (unsigned long long)R(253,doc),(unsigned long long)R(306,doc),
        (unsigned long long)R(254,doc),(unsigned long long)R(255,doc),
        (unsigned long long)R(300,doc),(unsigned long long)R(303,doc)); }
    uint64_t n=R(5,doc);""")

rep("""  printf("unknown op305=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(305,9u,0,0,0),(unsigned long long)hokka_doc_state_op(305,DOC_PAGE,4242u,7u,99ULL));""",
"""  printf("unknown op306=%llu farargs-page=%llu (expect 0 pre-fix)\\n",(unsigned long long)hokka_doc_state_op(306,9u,0,0,0),(unsigned long long)hokka_doc_state_op(306,DOC_PAGE,4242u,7u,99ULL));""")

out = pathlib.Path("docs/evidence/issue-206/raw/probe-batch184.c")
out.write_text(body)
print("probe-batch184.c written", len(body))
