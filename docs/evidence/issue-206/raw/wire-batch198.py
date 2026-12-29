import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
old_dep = "$(BUILD_DIR)/uownbothnb_route_doc_test $(BUILD_DIR)/core_snapshot"
new_dep = "$(BUILD_DIR)/uownbothnb_route_doc_test $(BUILD_DIR)/uownbothdb_route_doc_test $(BUILD_DIR)/core_snapshot"
assert s.count(old_dep) == 1, s.count(old_dep)
s = s.replace(old_dep, new_dep, 1)
old_rule = """$(BUILD_DIR)/uownbothnb_route_doc_test: judges/multidoc/uownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/uownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownbothnb_route_doc_test
"""
new_rule = old_rule + """
$(BUILD_DIR)/uownbothdb_route_doc_test: judges/multidoc/uownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/uownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownbothdb_route_doc_test
"""
assert s.count(old_rule) == 1, s.count(old_rule)
s = s.replace(old_rule, new_rule, 1)
p.write_text(s)
print("Makefile wired")
