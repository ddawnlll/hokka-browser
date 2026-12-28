import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
s = s.replace("$(BUILD_DIR)/unfaileddecnatb_route_doc_test $(BUILD_DIR)/core_snapshot",
              "$(BUILD_DIR)/unfaileddecnatb_route_doc_test $(BUILD_DIR)/unfaileddecdedb_route_doc_test $(BUILD_DIR)/core_snapshot")
s = s.replace("\t./$(BUILD_DIR)/unfaileddecnatb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot",
              "\t./$(BUILD_DIR)/unfaileddecnatb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/unfaileddecdedb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot")
s = s.replace("""$(BUILD_DIR)/unfaileddecnatb_route_doc_test: judges/multidoc/unfaileddecnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/unfaileddecnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfaileddecnatb_route_doc_test""",
"""$(BUILD_DIR)/unfaileddecnatb_route_doc_test: judges/multidoc/unfaileddecnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/unfaileddecnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfaileddecnatb_route_doc_test

$(BUILD_DIR)/unfaileddecdedb_route_doc_test: judges/multidoc/unfaileddecdedb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/unfaileddecdedb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfaileddecdedb_route_doc_test""")
p.write_text(s)
print("decdedb Makefile count", s.count("unfaileddecdedb"))
