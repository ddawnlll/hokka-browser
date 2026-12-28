import pathlib
p=pathlib.Path("judges/multidoc/unfailedbothnb_route_doc_test.c"); s=p.read_text()
s=s.replace("// Batch-138 unfailed-image natural count (failed == 0 at natural dims).\n// (pinned predecessor in this judge).\n#define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 262u",
"// Batch-139 unfailed-image both-dims count (failed == 0 at both dims).\n// (pinned predecessor in this judge).\n#define DOC_IMAGE_UNFAILED_BOTH_COUNT 261u\n\n// Batch-140 unfailed-image both-dims natural bytes (failed == 0 at both dims).\n#define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 262u")
# ensure BOTH_COUNT define exists (it was renamed away); check pinned neighbours use it? protagonist pins include 261 checks? In copied file, pins for op261 became op262 checks; neighbour pins for 260/259 remain. Need 261 define only if referenced.
print("BOTH_COUNT refs", s.count("DOC_IMAGE_UNFAILED_BOTH_COUNT"))
p.write_text(s)
# Makefile wiring (mirror gen-batch139d)
m=pathlib.Path("Makefile"); t=m.read_text()
assert "$(BUILD_DIR)/unfailedbothc_route_doc_test $(BUILD_DIR)/core_snapshot" in t
t=t.replace("$(BUILD_DIR)/unfailedbothc_route_doc_test $(BUILD_DIR)/core_snapshot","$(BUILD_DIR)/unfailedbothc_route_doc_test $(BUILD_DIR)/unfailedbothnb_route_doc_test $(BUILD_DIR)/core_snapshot",1)
assert "\t./$(BUILD_DIR)/unfailedbothc_route_doc_test fixtures/welcome.html\n" in t
t=t.replace("\t./$(BUILD_DIR)/unfailedbothc_route_doc_test fixtures/welcome.html\n","\t./$(BUILD_DIR)/unfailedbothc_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/unfailedbothnb_route_doc_test fixtures/welcome.html\n",1)
t+=("\n$(BUILD_DIR)/unfailedbothnb_route_doc_test: judges/multidoc/unfailedbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
"\t@mkdir -p $(BUILD_DIR)\n"
"\t$(CC) $(CFLAGS) judges/multidoc/unfailedbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedbothnb_route_doc_test\n")
m.write_text(t); print("makefile wired")
