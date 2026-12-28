import pathlib
src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch140.c").read_text()
s = src
s = s.replace("probe-batch140.c -- unfailed-both-dims-natural-bytes discriminator (batch 140)",
              "probe-batch141.c -- unfailed-both-dims-decoded-bytes discriminator (batch 141)")
s = s.replace("bothnb", "bothdb")
s = s.replace("262.png", "263.png").replace("2-262.png", "2-263.png").replace("chrome262.png", "chrome263.png")
s = s.replace("probe-batch140", "probe-batch141").replace("batch 140", "batch 141")
old_start = s.index("// Predicted op 262")
old_end = s.index("#include <stdint.h>")
new_pred = """// Predicted op 263 = sum dec_w*dec_h*4 over records with failed == 0 && nat_w != 0 && nat_h != 0
// && dec_w != 0 && dec_h != 0 (NO img_id term -- complement twin of
// failed both-dims decoded bytes op 234; both-dims-decoded-bytes twin of
// unfailed_decoded_image_bytes op 258; partition op263 + op234 == op255,
// ungated both-dims decoded bytes, on every stamp):
// fresh (0,0); idx0 adopted (160,0); idx1-failed (160,84); img0 (160,24);
// nat0x5-failedrec (160,0); nat5x0-failedrec (160,0); dec0x9 (160,0); dec3x0 (160,0);
// idx0 restamped failed (0,160); chrome failed (0,48); OOR (0,160)/(0,48);
// after page reset (0,0); after page reload (0,0).
// Derived from probe-batch140.log op255/op234 pins (dec bytes: idx0 5x8=160,
// idx1 3x7=84, img0 2x3=24, chrome 2x6=48); op255/op234 printed directly here.
"""
s = s[:old_start] + new_pred + s[old_end:]
# Question line + show lines: retarget protagonist 262->263, parents 254/233 -> 255/234
s = s.replace("260 261? 262? answer?", "260 261 262? 263? answer?")
s = s.replace("260=%llu 261=%llu 262?=%llu 254=%llu 233=%llu\\n",
              "260=%llu 261=%llu 262=%llu 263?=%llu 255=%llu 234=%llu\\n")
for doc in ("DOC_PAGE", "DOC_CHROME"):
    s = s.replace(f"(unsigned long long)hokka_doc_state_op(233,{doc},0,0,0));",
                  f"(unsigned long long)hokka_doc_state_op(234,{doc},0,0,0));")
    s = s.replace(f"(unsigned long long)hokka_doc_state_op(254,{doc},0,0,0),",
                  f"(unsigned long long)hokka_doc_state_op(255,{doc},0,0,0),")
    s = s.replace(f"(unsigned long long)hokka_doc_state_op(262,{doc},0,0,0),",
                  f"(unsigned long long)hokka_doc_state_op(262,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(263,{doc},0,0,0),")
s = s.replace('printf("capstone op262 page=%llu chrome=%llu op254 page=%llu chrome=%llu op233 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",',
              'printf("capstone op263 page=%llu chrome=%llu op255 page=%llu chrome=%llu op234 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",')
i = s.index('printf("capstone op263')
seg = s[i:]
seg = seg.replace("hokka_doc_state_op(262,", "hokka_doc_state_op(263,", 1).replace("hokka_doc_state_op(262,", "hokka_doc_state_op(263,", 1)
seg = seg.replace("hokka_doc_state_op(254,", "hokka_doc_state_op(255,", 1).replace("hokka_doc_state_op(254,", "hokka_doc_state_op(255,", 1)
seg = seg.replace("hokka_doc_state_op(233,", "hokka_doc_state_op(234,", 1).replace("hokka_doc_state_op(233,", "hokka_doc_state_op(234,", 1)
s = s[:i] + seg
s = s.replace('printf("unknown op262=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(262,9u,0,0,0));',
              'printf("unknown op263=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(263,9u,0,0,0));')
assert s.count("263?=") == 2, s.count("263?=")
pathlib.Path("docs/evidence/issue-206/raw/probe-batch141.c").write_text(s)
print("probe written", len(s))
