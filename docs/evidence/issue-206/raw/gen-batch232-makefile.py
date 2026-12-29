import pathlib
ROOT = pathlib.Path.cwd()
M = ROOT / "Makefile"
s = M.read_text()
a = "$(BUILD_DIR)/fowniddecb_route_doc_test $(BUILD_DIR)/core_snapshot"
assert s.count(a)==1, s.count(a)
s = s.replace(a, "$(BUILD_DIR)/fowniddecb_route_doc_test $(BUILD_DIR)/uownidcnt_route_doc_test $(BUILD_DIR)/core_snapshot", 1)
b = "\t./$(BUILD_DIR)/fowniddecb_route_doc_test fixtures/welcome.html\n"
assert s.count(b)==1
s = s.replace(b, b + "\t./$(BUILD_DIR)/uownidcnt_route_doc_test fixtures/welcome.html\n", 1)
old = """$(BUILD_DIR)/fowniddecb_route_doc_test: judges/multidoc/fowniddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/fowniddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fowniddecb_route_doc_test
"""
assert s.count(old)==1
rule = old + """
$(BUILD_DIR)/uownidcnt_route_doc_test: judges/multidoc/uownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/uownidcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownidcnt_route_doc_test
"""
s = s.replace(old, rule, 1)
M.write_text(s)
print("makefile wired")
