#!/usr/bin/env python3
import pathlib
old = pathlib.Path("docs/evidence/issue-206/raw/probe-batch142.c").read_text()
s = old
s = s.replace("probe-batch142.c", "probe-batch143.c")
s = s.replace("probe-batch142.log", "probe-batch143.log")
s = s.replace("unfaileddecnatb", "unfaileddecdedb")
s = s.replace("page264.png", "page265.png").replace("page2-264.png", "page2-265.png").replace("chrome264.png", "chrome265.png")
# add ops 236, 248, 264, 265 to show() format and args by simple insertions
s = s.replace("258=%llu 259=%llu 260=%llu 261=%llu 262=%llu 263=%llu 255=%llu 234=%llu 235=%llu 247=%llu 264?=%llu",
              "258=%llu 259=%llu 260=%llu 261=%llu 262=%llu 263=%llu 264=%llu 255=%llu 234=%llu 235=%llu 236=%llu 247=%llu 248=%llu 265?=%llu")
# insert args: after 263 arg, values need 264, then ...) 255,234,235,236,247,248,265 — do per-line replacements
s = s.replace("(unsigned long long)hokka_doc_state_op(263,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(255,DOC_PAGE,0,0,0),",
              "(unsigned long long)hokka_doc_state_op(263,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(264,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(255,DOC_PAGE,0,0,0),")
s = s.replace("(unsigned long long)hokka_doc_state_op(263,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(255,DOC_CHROME,0,0,0),",
              "(unsigned long long)hokka_doc_state_op(263,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(264,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(255,DOC_CHROME,0,0,0),")
s = s.replace("(unsigned long long)hokka_doc_state_op(235,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(264,DOC_PAGE,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(235,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(248,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_PAGE,0,0,0));")
s = s.replace("(unsigned long long)hokka_doc_state_op(235,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(264,DOC_CHROME,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(235,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(236,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(248,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_CHROME,0,0,0));")
s = s.replace('printf("unknown op264=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(264,9u,0,0,0));',
              'printf("unknown op265=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(265,9u,0,0,0));')
s = s.replace('printf("capstone op264 page=%llu chrome=%llu op247 page=%llu chrome=%llu op235 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(264,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(264,DOC_CHROME,0,0,0),',
              'printf("capstone op265 page=%llu chrome=%llu op264 page=%llu chrome=%llu op248 page=%llu chrome=%llu op236 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(265,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(264,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(264,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(248,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(248,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(236,DOC_CHROME,0,0,0),')
pathlib.Path("docs/evidence/issue-206/raw/probe-batch143.c").write_text(s)
print("len", len(s), "265?", s.count("265?=%llu"))
# header note
hdr = "// probe-batch143.c -- unfailed-decoded-gated-decoded-bytes discriminator (batch 143)\n// Predicted op265 = sum dec_w*dec_h*4 over failed==0 && dec nonzero (NO img_id, NO nat terms):\n// fresh (0,0); idx0 adopted (160, op236 0, op248 160, op264 800);\n// idx1 failed (160 still, op236 84, op248 244); img0 failed (160 still, op236 24, op248 160);\n// nat0x5/nat5x0 failed (160 still, op236 84, op248 244); dec0x9/dec3x0 failed (160 still, op236 0, op248 160);\n// idx0 restamp failed (0, op236 160, op248 160); chrome failed (0, op236 48, op248 48);\n// partition op265+op236 vs op248 wherever every dec-gated record carries img_id.\n"
if not s.startswith("// probe-batch143"):
    s2 = hdr + s
    pathlib.Path("docs/evidence/issue-206/raw/probe-batch143.c").write_text(s2)
    print("hdr prepended")
