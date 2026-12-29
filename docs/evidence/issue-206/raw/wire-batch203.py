import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
old = "$(BUILD_DIR)/unfailedbgidbothc_route_doc_test $(BUILD_DIR)/core_snapshot"
new = "$(BUILD_DIR)/unfailedbgidbothc_route_doc_test $(BUILD_DIR)/ubgidbothnb_route_doc_test $(BUILD_DIR)/core_snapshot"
assert s.count(old) == 1
s = s.replace(old, new)
old2 = "\t./$(BUILD_DIR)/unfailedbgidbothc_route_doc_test fixtures/welcome.html\n"
new2 = old2 + "\t./$(BUILD_DIR)/ubgidbothnb_route_doc_test fixtures/welcome.html\n"
assert s.count(old2) == 1
s = s.replace(old2, new2)
old3 = """$(BUILD_DIR)/unfailedbgidbothc_route_doc_test: judges/multidoc/unfailedbgidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/unfailedbgidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedbgidbothc_route_doc_test
"""
new3 = old3 + """
$(BUILD_DIR)/ubgidbothnb_route_doc_test: judges/multidoc/ubgidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ubgidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgidbothnb_route_doc_test
"""
assert s.count(old3) == 1
s = s.replace(old3, new3)
p.write_text(s)
print("Makefile wired")
