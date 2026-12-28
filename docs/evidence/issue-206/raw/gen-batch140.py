import pathlib
# Batch140: op262 = sum nat bytes over failed==0 records at both dims (nat nonzero && dec nonzero, NO img_id)
# Twin: totalbothb op254 (sum nat over ALL both-dims), complement twin failed both nat bytes op233.
# Partition: op262 + op233 == op254 on every stamp.
# Compute predicted from probe139 log pins (op254 = TOTAL_BOTH_NAT_BYTES, op233 = FAILED_BOTH_NAT_BYTES)
# probe stamps (from log):
# fresh: op254 0/0, op233 0/0 => op262 0/0
# idx0 adopted not-failed nat20x10 dec5x8: op254 800, op233 0 => 800
# idx1 failed nat5x5 dec3x7 img9: op254 900 (800+100), op233 100 => 800
# idx1 failed img0 nat9x1 dec2x3: op254 836 (800+36), op233 36 => 800
# idx1 failed img4 nat0x5: op254 800, op233 0 => 800
# nat5x0: 800,0 =>800
# nat5x5 dec0x9 failed: op254 800 (only idx0 qualifies), op233 0 =>800
# dec3x0: 800,0 =>800
# idx0 restamp failed nat20x10 dec5x8 + idx1 dec3x0: op254 800, op233 800 =>0
# chrome failed nat4x4 dec2x6: op254 64, op233 64 =>0
# OOR: unchanged
# reset page: 0; reload: 0

old = pathlib.Path("judges/multidoc/unfailedbothc_route_doc_test.c").read_text()
s = old
# filename / titles unique
s = s.replace("unfailedbothc2_route_doc_test.c", "unfailedbothnb_route_doc_test.c")
s = s.replace("unfailedbothc_route_doc_test.c", "unfailedbothnb_route_doc_test.c")
s = s.replace("page-unfailedbothc2", "page-unfailedbothnb")
s = s.replace("chrome-unfailedbothc2", "chrome-unfailedbothnb")
s = s.replace("UNFAILED_BOTH_COUNT", "UNFAILED_BOTH_NAT_BYTES")
# Now all op261 references become op262 semantics? Need careful: we want protagonist op262.
# The copied file's protagonist was op261. Rename protagonist constant value 261u -> 262u and op numbers in check strings?
# Simpler: protagonist define currently: #define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 261u -> change to 262u
s = s.replace("#define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 261u", "#define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 262u")
# check messages: "op 261" -> "op 262" (protagonist checks). But there are also references to op261 as pinned neighbour from previous batch? In 139 file, pinned neighbours include op261 itself as protagonist only. Also op260 neighbours remain.
s = s.replace("op 261", "op 262")
s = s.replace("op261", "op262")
# Variables page_unfailed_both_count -> page_unfailed_both_nat_bytes etc.
s = s.replace("page_unfailed_both_count", "page_unfailed_both_nat_bytes")
s = s.replace("chrome_unfailed_both_count", "chrome_unfailed_both_nat_bytes")
s = s.replace("unfailed_both_count", "unfailed_both_nat_bytes")
pathlib.Path("/tmp/stage1.c").write_text(s)
print("len", len(s), "262 refs", s.count("262"), "261 refs", s.count("261"))
# report lines with 261
for i,l in enumerate(s.splitlines(),1):
    if "261" in l: print(i,l[:160])
