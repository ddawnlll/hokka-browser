#!/usr/bin/env python3
import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
assert "$(BUILD_DIR)/unfailednatc_route_doc_test $(BUILD_DIR)/core_snapshot" in s
s = s.replace("$(BUILD_DIR)/unfailednatc_route_doc_test $(BUILD_DIR)/core_snapshot",
              "$(BUILD_DIR)/unfailednatc_route_doc_test $(BUILD_DIR)/unfailedbothc_route_doc_test $(BUILD_DIR)/core_snapshot", 1)
assert "\t./$(BUILD_DIR)/unfailednatc_route_doc_test fixtures/welcome.html\n" in s
s = s.replace("\t./$(BUILD_DIR)/unfailednatc_route_doc_test fixtures/welcome.html\n",
              "\t./$(BUILD_DIR)/unfailednatc_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/unfailedbothc_route_doc_test fixtures/welcome.html\n", 1)
s += (
"\n$(BUILD_DIR)/unfailedbothc_route_doc_test: judges/multidoc/unfailedbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
"\t@mkdir -p $(BUILD_DIR)\n"
"\t$(CC) $(CFLAGS) judges/multidoc/unfailedbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedbothc_route_doc_test\n"
)
p.write_text(s)
print("makefile wired")
