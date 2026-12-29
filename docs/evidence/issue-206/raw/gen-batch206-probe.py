#!/usr/bin/env python3
"""Generate probe-batch206.c from probe-batch203.c by owner-gate transpose.
Base: batch203 probe (op325 = unfailed background img_id+both natural bytes).
Target: op328 = unfailed owned img_id+both-gated natural bytes (batch 206).
Pred = sum nat_w*nat_h*4 over failed==0 && dom_dense!=NONE && img_id!=0 && nat!=0 && dec!=0.
Partition: pred + unfailed-bg-id-both-natural scan == op275.
Inside: pred <= op319 (unfailed owned both natural)."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "docs/evidence/issue-206/raw/probe-batch203.c").read_text()

s = s.replace("probe-batch203.c -- unfailed background IMG_ID+BOTH-GATED NATURAL BYTES discriminator (batch 203, #206)",
              "probe-batch206.c -- unfailed owned IMG_ID+BOTH-GATED NATURAL BYTES discriminator (batch 206, #206)")
s = s.replace("// Predicted op325 = sum nat_w*nat_h*4 over records failed==0 && dom_dense==NONE && img_id!=0 && nat!=0 && dec!=0\n"
              "// (unfailed + ownerless + adopted + both-gated ONLY, natural charge). Charge twin of op324 (count,\n"
              "// batch 202) on the charge; twins op322 (unfailed background both natural, batch 200) on the img_id\n"
              "// term and op275 (unfailed img_id+both natural, batch 154) on the owner gate.\n"
              "// Probe verifies: op325-pred + unfailed-owned-id-both-natural scan == op275 on every stamp;\n"
              "// op325-pred <= op322 on every stamp. Fixture: page <style> bg + 2 <img> (bg idx2); chrome <style> bg + 1 <img> (bg idx1).",
              "// Predicted op328 = sum nat_w*nat_h*4 over records failed==0 && dom_dense!=NONE && img_id!=0 && nat!=0 && dec!=0\n"
              "// (unfailed + owned + adopted + both-gated ONLY, natural charge). Charge twin of op327 (count,\n"
              "// batch 205) on the charge; twins op319 (unfailed owned both natural, batch 197) on the img_id\n"
              "// term and op275 (unfailed img_id+both natural, batch 154) on the owner gate;\n"
              "// twins op325 (batch 203) on the owner gate.\n"
              "// Probe verifies: op328-pred + unfailed-bg-id-both-natural scan == op275 on every stamp;\n"
              "// op328-pred <= op319 on every stamp. Fixture: page <style> bg + 2 <img> (bg idx2); chrome <style> bg + 1 <img> (bg idx1).")
for a, b in [("page-bg325", "page-bg328"), ("chrome-bg325", "chrome-bg328"),
             ("cbg325.png", "cbg328.png"), ("bg325.png", "bg328.png"),
             ("page325.png", "page328.png"), ("page2-325.png", "page2-328.png"),
             ("chrome325.png", "chrome328.png")]:
    assert a in s, a
    s = s.replace(a, b)

# pred scan: bg_ownerless -> !bg_ownerless; rename scan325nat->scan328nat
s = s.replace("scan325nat", "scan328nat")
s = s.replace("if(!rec_failed(doc,(uint32_t)i) && bg_ownerless(doc,(uint32_t)i) && rec_id(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4ULL;\n  return s;\n}\nstatic uint64_t scan_uown_idbothnat",
              "if(!rec_failed(doc,(uint32_t)i) && !bg_ownerless(doc,(uint32_t)i) && rec_id(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4ULL;\n  return s;\n}\nstatic uint64_t scan_bg_idbothnat")
# partition scan: !bg_ownerless -> bg_ownerless
s = s.replace("if(!rec_failed(doc,(uint32_t)i) && !bg_ownerless(doc,(uint32_t)i) && rec_id(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4ULL;\n  return s;\n}\nstatic void show",
              "if(!rec_failed(doc,(uint32_t)i) && bg_ownerless(doc,(uint32_t)i) && rec_id(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4ULL;\n  return s;\n}\nstatic void show")

# show(): P325->P328, op325->op328?/op328, part275 uses pred+bg-scan, inside322->inside319 (R319)
s = s.replace("uint64_t p=scan325nat(doc), own=scan_uown_idbothnat(doc);",
              "uint64_t p=scan328nat(doc), own=scan_bg_idbothnat(doc);")
s = s.replace('printf("  doc%u 19=%llu 208=%llu 5=%llu P325: pred=%llu op325?=%llu part275=%s op275=%llu ownnat=%llu inside322=%s op322=%llu op324=%llu op321=%llu op312=%llu op313=%llu op314=%llu op306=%llu op253=%llu op254=%llu op255=%llu op261=%llu op263=%llu op277=%llu op276=%llu op227=%llu op229=%llu op231=%llu op232=%llu op233=%llu op234=%llu op211=%llu op288=%llu op289=%llu op290=%llu op291=%llu\\n"',
              'printf("  doc%u 19=%llu 208=%llu 5=%llu P328: pred=%llu op328?=%llu part275=%s op275=%llu bgnat=%llu inside319=%s op319=%llu op320=%llu op318=%llu op327=%llu op325=%llu op326=%llu op324=%llu op322=%llu op321=%llu op323=%llu op312=%llu op313=%llu op314=%llu op306=%llu op253=%llu op254=%llu op255=%llu op261=%llu op263=%llu op277=%llu op276=%llu op227=%llu op229=%llu op231=%llu op232=%llu op233=%llu op234=%llu op211=%llu op288=%llu op289=%llu op290=%llu op291=%llu\\n"')
# args line: replace R(325,doc) and ownnat/R(322)/R(324)/R(321)/R(312,313,314) block
old_args = "(unsigned long long)p,(unsigned long long)R(325,doc),"
assert old_args in s
s = s.replace(old_args, "(unsigned long long)p,(unsigned long long)R(328,doc),")
s = s.replace('p+own==R(275,doc)?"OK":"MISMATCH",', 'p+own==R(275,doc)?"OK":"MISMATCH",')
s = s.replace('p<=R(322,doc)?"OK":"MISMATCH",', 'p<=R(319,doc)?"OK":"MISMATCH",')
s = s.replace("(unsigned long long)R(275,doc),(unsigned long long)own,",
              "(unsigned long long)R(275,doc),(unsigned long long)own,")
s = s.replace("(unsigned long long)R(322,doc),(unsigned long long)R(324,doc),(unsigned long long)R(321,doc),\n      (unsigned long long)R(312,doc),(unsigned long long)R(313,doc),(unsigned long long)R(314,doc),",
              "(unsigned long long)R(319,doc),(unsigned long long)R(320,doc),(unsigned long long)R(318,doc),\n      (unsigned long long)R(327,doc),(unsigned long long)R(325,doc),(unsigned long long)R(326,doc),(unsigned long long)R(324,doc),(unsigned long long)R(322,doc),(unsigned long long)R(321,doc),(unsigned long long)R(323,doc),\n      (unsigned long long)R(312,doc),(unsigned long long)R(313,doc),(unsigned long long)R(314,doc),")
# per-rec pred print name
s = s.replace("pred327inc", "pred328inc")
s = s.replace("pred325inc", "pred328inc")
# unknown line op325->op328
s = s.replace("(unsigned long long)hokka_doc_state_op(325,9u,0,0,0)", "(unsigned long long)hokka_doc_state_op(328,9u,0,0,0)")
s = s.replace("(unsigned long long)hokka_doc_state_op(325,DOC_PAGE,4242u,7u,99ULL)", "(unsigned long long)hokka_doc_state_op(328,DOC_PAGE,4242u,7u,99ULL)")
s = s.replace("op325=", "op328=")
s = s.replace("unknown op328", "unknown op328")

for tok in ("325", "scan_uown", "P325"):
    if tok in s:
        for line in s.splitlines():
            if tok in line:
                print("RESIDUAL", tok, ":", line)
out = ROOT / "docs/evidence/issue-206/raw/probe-batch206.c"
out.write_text(s)
print("wrote", out, len(s))
