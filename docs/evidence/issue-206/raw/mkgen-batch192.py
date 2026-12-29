import pathlib
p = pathlib.Path("Makefile"); s = p.read_text()
def rep(old, new):
    global s
    assert s.count(old) == 1, old[:120]
    s = s.replace(old, new)
rep("$(BUILD_DIR)/fbgbothnb_route_doc_test $(BUILD_DIR)/core_snapshot",
    "$(BUILD_DIR)/fbgbothnb_route_doc_test $(BUILD_DIR)/fbgbothdb_route_doc_test $(BUILD_DIR)/core_snapshot")
rep("\t./$(BUILD_DIR)/fbgbothnb_route_doc_test fixtures/welcome.html\n",
    "\t./$(BUILD_DIR)/fbgbothnb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/fbgbothdb_route_doc_test fixtures/welcome.html\n")
rep("""$(BUILD_DIR)/fbgbothnb_route_doc_test: judges/multidoc/fbgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/fbgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothnb_route_doc_test
""",
"""$(BUILD_DIR)/fbgbothnb_route_doc_test: judges/multidoc/fbgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/fbgbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothnb_route_doc_test

$(BUILD_DIR)/fbgbothdb_route_doc_test: judges/multidoc/fbgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/fbgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fbgbothdb_route_doc_test
""")
p.write_text(s); print("Makefile wired")
