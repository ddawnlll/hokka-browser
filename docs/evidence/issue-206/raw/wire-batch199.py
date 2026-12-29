#!/usr/bin/env python3
"""Batch199 wire: add ubgbothc to Makefile multidoc-test (prereq, run, build rule)."""
import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:160]
    s = s.replace(old, new, cnt)
rep("$(BUILD_DIR)/uownbothdb_route_doc_test $(BUILD_DIR)/core_snapshot",
    "$(BUILD_DIR)/uownbothdb_route_doc_test $(BUILD_DIR)/ubgbothc_route_doc_test $(BUILD_DIR)/core_snapshot")
rep("\t./$(BUILD_DIR)/uownbothdb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot",
    "\t./$(BUILD_DIR)/uownbothdb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/ubgbothc_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/core_snapshot")
rep("""$(BUILD_DIR)/uownbothdb_route_doc_test: judges/multidoc/uownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/uownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownbothdb_route_doc_test
""",
"""$(BUILD_DIR)/uownbothdb_route_doc_test: judges/multidoc/uownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/uownbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownbothdb_route_doc_test

$(BUILD_DIR)/ubgbothc_route_doc_test: judges/multidoc/ubgbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a
\t@mkdir -p $(BUILD_DIR)
\t$(CC) $(CFLAGS) judges/multidoc/ubgbothc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgbothc_route_doc_test
""")
p.write_text(s)
print("wired")
