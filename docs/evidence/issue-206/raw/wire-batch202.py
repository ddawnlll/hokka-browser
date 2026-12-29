#!/usr/bin/env python3
"""Batch202 Makefile wiring: unfailedbgidbothc target + multidoc-test entry."""
import pathlib

p = pathlib.Path("Makefile")
s = p.read_text()

def rep(old, new):
    global s
    assert s.count(old) == 1, f"x{s.count(old)}: {old[:80]!r}"
    s = s.replace(old, new)
    print(f"ok: {old[:70]!r}")

rep("$(BUILD_DIR)/ubgbothdb_route_doc_test $(BUILD_DIR)/core_snapshot",
    "$(BUILD_DIR)/ubgbothdb_route_doc_test $(BUILD_DIR)/unfailedbgidbothc_route_doc_test $(BUILD_DIR)/core_snapshot")
rep("\t./$(BUILD_DIR)/ubgbothdb_route_doc_test fixtures/welcome.html\n",
    "\t./$(BUILD_DIR)/ubgbothdb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/unfailedbgidbothc_route_doc_test fixtures/welcome.html\n")
rep("""$(BUILD_DIR)/ubgbothdb_route_doc_test: judges/multidoc/ubgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ubgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgbothdb_route_doc_test
""",
    """$(BUILD_DIR)/ubgbothdb_route_doc_test: judges/multidoc/ubgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ubgbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgbothdb_route_doc_test

$(BUILD_DIR)/unfailedbgidbothc_route_doc_test: judges/multidoc/unfailedbgidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/unfailedbgidbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedbgidbothc_route_doc_test
""")
p.write_text(s)
print("Makefile wired")
