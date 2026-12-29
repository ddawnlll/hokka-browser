import pathlib
p = pathlib.Path("judges/multidoc/fowniddecb_route_doc_test.c")
s = p.read_text()
a = """              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&"""
assert a in s
s = s.replace(a, """              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&""", 1)
b = "        check(page_bg_id_dec == 100 && chrome_bg_id_dec == 64 &&"
assert b in s
s = s.replace(b, "        check(page_bg_id_dec == 84 && chrome_bg_id_dec == 48 &&", 1)
p.write_text(s)
print("judge legs fixed: sec7 inside <= op344 (dec bg parent 8 < 48), sec8 far-args pins 84/48")
