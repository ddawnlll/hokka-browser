import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
s = s.replace("$(BUILD_DIR)/bgimgcnt_route_doc_test $(BUILD_DIR)/core_snapshot",
              "$(BUILD_DIR)/bgimgcnt_route_doc_test $(BUILD_DIR)/bgnatb_route_doc_test $(BUILD_DIR)/core_snapshot")
s = s.replace("\t./$(BUILD_DIR)/bgimgcnt_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot",
              "\t./$(BUILD_DIR)/bgimgcnt_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/bgnatb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot")
old = ("$(BUILD_DIR)/bgimgcnt_route_doc_test: judges/multidoc/bgimgcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
       "\t@mkdir -p $(BUILD_DIR)\n"
       "\t$(CC) $(CFLAGS) judges/multidoc/bgimgcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgimgcnt_route_doc_test\n")
new = old + ("\n$(BUILD_DIR)/bgnatb_route_doc_test: judges/multidoc/bgnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
             "\t@mkdir -p $(BUILD_DIR)\n"
             "\t$(CC) $(CFLAGS) judges/multidoc/bgnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/bgnatb_route_doc_test\n")
assert old in s, "old rule not found"
s = s.replace(old, new)
n = s.count("bgnatb_route_doc_test")
print("count", n)
assert n >= 4, n
p.write_text(s)
print("ok")
