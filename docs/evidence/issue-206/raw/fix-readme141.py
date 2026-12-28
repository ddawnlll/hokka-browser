import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
bad = """Numeric op 263 on  sums  over records
with  AND  AND
 — NO img_id term (the both-dims-decoded-bytes
twin of batch-136 op 258's unfailed decoded bytes; the complement twin
of  op 234)."""
good = """Numeric op 263 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over records
with `failed == 0` AND `nat_w != 0 && nat_h != 0` AND
`dec_w != 0 && dec_h != 0` — NO img_id term (the both-dims-decoded-bytes
twin of batch-136 op 258's unfailed decoded bytes; the complement twin
of `failed_nat_dec_decoded_image_bytes` op 234)."""
assert bad in s
s = s.replace(bad, good, 1)
s = s.replace("Ops 0-262 untouched. No  prim (#19, grep-verified: 0 matches",
              "Ops 0-262 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches", 1)
p.write_text(s)
print("fixed")
