import pathlib
ROOT = pathlib.Path.cwd()
M = ROOT / "Makefile"
s = M.read_text()
a = "$(BUILD_DIR)/fbgiddecb_route_doc_test $(BUILD_DIR)/core_snapshot"
assert a in s
s = s.replace(a, "$(BUILD_DIR)/fbgiddecb_route_doc_test $(BUILD_DIR)/fownidcnt_route_doc_test $(BUILD_DIR)/core_snapshot", 1)
b = "\t./$(BUILD_DIR)/fbgiddecb_route_doc_test fixtures/welcome.html\n"
assert b in s
s = s.replace(b, b + "\t./$(BUILD_DIR)/fownidcnt_route_doc_test fixtures/welcome.html\n", 1)
c = """$(BUILD_DIR)/fbgiddecb_route_doc_test: judges/multidoc/fbgiddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
"""
assert c in s
rule = c + """\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/fbgiddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgiddecb_route_doc_test

$(BUILD_DIR)/fownidcnt_route_doc_test: judges/multidoc/fownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/fownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownidcnt_route_doc_test
"""
old_block = c + """\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/fbgiddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgiddecb_route_doc_test
"""
assert old_block in s
s = s.replace(old_block, rule, 1)
M.write_text(s)
print("makefile wired")
