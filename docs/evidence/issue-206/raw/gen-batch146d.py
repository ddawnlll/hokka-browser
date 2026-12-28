#!/usr/bin/env python3
"""Batch146 RED judge: Makefile wiring + fix lines missing closing paren if any
(gen-batch146 already produced valid strings; check compile readiness)."""
import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
s = s.replace("$(BUILD_DIR)/unfailednatdecb_route_doc_test $(BUILD_DIR)/unfailednatnatb_route_doc_test $(BUILD_DIR)/core_snapshot",
              "$(BUILD_DIR)/unfailednatdecb_route_doc_test $(BUILD_DIR)/unfailednatnatb_route_doc_test $(BUILD_DIR)/unfailedidnatb_route_doc_test $(BUILD_DIR)/core_snapshot")
s = s.replace("\t./$(BUILD_DIR)/unfailednatdecb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/unfailednatnatb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot",
              "\t./$(BUILD_DIR)/unfailednatdecb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/unfailednatnatb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/unfailedidnatb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot")
s = s.replace("""$(BUILD_DIR)/unfailednatnatb_route_doc_test: judges/multidoc/unfailednatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/unfailednatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailednatnatb_route_doc_test""",
"""$(BUILD_DIR)/unfailednatnatb_route_doc_test: judges/multidoc/unfailednatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/unfailednatnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailednatnatb_route_doc_test

$(BUILD_DIR)/unfailedidnatb_route_doc_test: judges/multidoc/unfailedidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/unfailedidnatb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidnatb_route_doc_test""")
p.write_text(s)
print("idnatb Makefile count", s.count("unfailedidnatb"))
