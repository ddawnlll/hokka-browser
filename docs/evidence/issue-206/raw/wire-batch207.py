#!/usr/bin/env python3
"""Wire uownidbothdb judge into Makefile (mirrors batch206 wiring)."""
import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
a1 = "$(BUILD_DIR)/uownidbothnb_route_doc_test $(BUILD_DIR)/core_snapshot"
b1 = "$(BUILD_DIR)/uownidbothnb_route_doc_test $(BUILD_DIR)/uownidbothdb_route_doc_test $(BUILD_DIR)/core_snapshot"
assert s.count(a1) == 1, s.count(a1)
s = s.replace(a1, b1)
a2 = "\t./$(BUILD_DIR)/uownidbothnb_route_doc_test fixtures/welcome.html\n"
b2 = a2 + "\t./$(BUILD_DIR)/uownidbothdb_route_doc_test fixtures/welcome.html\n"
assert s.count(a2) == 1, s.count(a2)
s = s.replace(a2, b2)
cnt_rule = ("$(BUILD_DIR)/uownidbothnb_route_doc_test: judges/multidoc/uownidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
            "\t@mkdir -p $(BUILD_DIR)\n"
            "\t$(CC) $(CFLAGS) judges/multidoc/uownidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/uownidbothnb_route_doc_test\n")
assert s.count(cnt_rule) == 1, s.count(cnt_rule)
nat_rule = cnt_rule.replace("uownidbothnb", "uownidbothdb")
s = s.replace(cnt_rule, cnt_rule + "\n" + nat_rule)
p.write_text(s)
print("wired Makefile")
