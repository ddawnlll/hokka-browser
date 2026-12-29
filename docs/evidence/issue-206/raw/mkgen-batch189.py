#!/usr/bin/env python3
"""Batch189: wire ownbothdb into Makefile (multidoc-test dep + run + build rule)."""
import pathlib

p = pathlib.Path("Makefile")
s = p.read_text()

def rep(old, new):
    global s
    assert old in s, "MISSING: " + old[:200]
    assert s.count(old) == 1, f"NOT UNIQUE ({s.count(old)}): " + old[:120]
    s = s.replace(old, new, 1)

rep("$(BUILD_DIR)/ownbothnb_route_doc_test $(BUILD_DIR)/core_snapshot",
    "$(BUILD_DIR)/ownbothnb_route_doc_test $(BUILD_DIR)/ownbothdb_route_doc_test $(BUILD_DIR)/core_snapshot")
rep("\t./$(BUILD_DIR)/ownbothnb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot fixtures/welcome.html",
    "\t./$(BUILD_DIR)/ownbothnb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/ownbothdb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot fixtures/welcome.html")
rep("""$(BUILD_DIR)/ownbothnb_route_doc_test: judges/multidoc/ownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownbothnb_route_doc_test""",
"""$(BUILD_DIR)/ownbothnb_route_doc_test: judges/multidoc/ownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ownbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownbothnb_route_doc_test

$(BUILD_DIR)/ownbothdb_route_doc_test: judges/multidoc/ownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ownbothdb_route_doc_test""")

p.write_text(s)
print("Makefile wired for ownbothdb")
