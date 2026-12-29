import pathlib, re
p = pathlib.Path("judges/multidoc/uownidcnt_route_doc_test.c")
s = p.read_text()
# The partition equality legs copied from 231 read:
#   OWNED_ID_DEC == unfailed_scan + failed_scan && TARGET354 == failed_scan && OWNED_ID_DEC == own_scan && TARGET354 == failed_scan
# For op354 the target must equal unfailed_own_id_count_scan, NOT failed scan.
n = s.count("DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==\n                  failed_own_id_count_scan(DOC_PAGE)")
s = s.replace("DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==\n                  failed_own_id_count_scan(DOC_PAGE)",
              "DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==\n                  unfailed_own_id_count_scan(DOC_PAGE)")
n2 = s.count("DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_CHROME, 0, 0, 0) ==\n                  failed_own_id_count_scan(DOC_CHROME)")
s = s.replace("DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_CHROME, 0, 0, 0) ==\n                  failed_own_id_count_scan(DOC_CHROME)",
              "DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_CHROME, 0, 0, 0) ==\n                  unfailed_own_id_count_scan(DOC_CHROME)")
# sec4 header comment stale (fixjudge missed multi-line form)
s = s.replace("// 4. Owned failed stamp: op 354 holds at 0 (no failed term -\n    //    the failed owned record with img_id never counts here),",
              "// 4. Owned failed stamp: op 354 holds at 1 (the failed term\n    //    drops the failed owned record here; idx0 adopted counts),")
p.write_text(s)
print("page legs fixed:", n, "chrome legs fixed:", n2)
print("target==failed_scan leftover page:", s.count("DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==\n                  failed_own_id_count_scan"))
