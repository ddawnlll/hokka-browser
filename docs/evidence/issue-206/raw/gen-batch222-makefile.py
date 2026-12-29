import pathlib
p = pathlib.Path("Makefile"); s = p.read_text()
def sub(a,b):
    global s
    assert s.count(a)==1, (a[:80], s.count(a))
    s = s.replace(a,b)
sub("$(BUILD_DIR)/ownidnatb_route_doc_test $(BUILD_DIR)/core_snapshot",
    "$(BUILD_DIR)/ownidnatb_route_doc_test $(BUILD_DIR)/owniddecb_route_doc_test $(BUILD_DIR)/core_snapshot")
sub("\t./$(BUILD_DIR)/ownidnatb_route_doc_test fixtures/welcome.html\n",
    "\t./$(BUILD_DIR)/ownidnatb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/owniddecb_route_doc_test fixtures/welcome.html\n")
sub("""$(BUILD_DIR)/ownidnatb_route_doc_test: judges/multidoc/ownidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ownidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownidnatb_route_doc_test
""",
"""$(BUILD_DIR)/ownidnatb_route_doc_test: judges/multidoc/ownidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ownidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownidnatb_route_doc_test

$(BUILD_DIR)/owniddecb_route_doc_test: judges/multidoc/owniddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/owniddecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/owniddecb_route_doc_test
""")
p.write_text(s); print("wired 222")
