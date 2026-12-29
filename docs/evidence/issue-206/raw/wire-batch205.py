#!/usr/bin/env python3
"""Wire uownidbothc judge into Makefile (mirrors batch204 wiring)."""
import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
a1 = "$(BUILD_DIR)/ubgidbothdb_route_doc_test $(BUILD_DIR)/core_snapshot"
b1 = "$(BUILD_DIR)/ubgidbothdb_route_doc_test $(BUILD_DIR)/uownidbothc_route_doc_test $(BUILD_DIR)/core_snapshot"
assert s.count(a1) == 1, s.count(a1)
s = s.replace(a1, b1)
a2 = "\t./$(BUILD_DIR)/ubgidbothdb_route_doc_test fixtures/welcome.html\n"
b2 = a2 + "\t./$(BUILD_DIR)/uownidbothc_route_doc_test fixtures/welcome.html\n"
assert s.count(a2) == 1, s.count(a2)
s = s.replace(a2, b2)
db_rule = ("$(BUILD_DIR)/ubgidbothdb_route_doc_test: judges/multidoc/ubgidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
           "\t@mkdir -p $(BUILD_DIR)\n"
           "\t$(CC) $(CFLAGS) judges/multidoc/ubgidbothdb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgidbothdb_route_doc_test\n")
assert s.count(db_rule) == 1, s.count(db_rule)
cnt_rule = db_rule.replace("ubgidbothdb", "uownidbothc")
s = s.replace(db_rule, db_rule + "\n" + cnt_rule)
p.write_text(s)
print("wired Makefile")
