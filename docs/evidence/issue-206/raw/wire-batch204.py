#!/usr/bin/env python3
"""Wire ubgidbothdb judge into Makefile (mirrors batch203 wiring)."""
import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
a1 = "$(BUILD_DIR)/ubgidbothnb_route_doc_test $(BUILD_DIR)/core_snapshot"
b1 = "$(BUILD_DIR)/ubgidbothnb_route_doc_test $(BUILD_DIR)/ubgidbothdb_route_doc_test $(BUILD_DIR)/core_snapshot"
assert s.count(a1) == 1, s.count(a1)
s = s.replace(a1, b1)
a2 = "\t./$(BUILD_DIR)/ubgidbothnb_route_doc_test fixtures/welcome.html\n"
b2 = a2 + "\t./$(BUILD_DIR)/ubgidbothdb_route_doc_test fixtures/welcome.html\n"
assert s.count(a2) == 1, s.count(a2)
s = s.replace(a2, b2)
# build rule: clone nb rule block
nb_rule = ("$(BUILD_DIR)/ubgidbothnb_route_doc_test: judges/multidoc/ubgidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
           "\t@mkdir -p $(BUILD_DIR)\n"
           "\t$(CC) $(CFLAGS) judges/multidoc/ubgidbothnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/ubgidbothnb_route_doc_test\n")
assert s.count(nb_rule) == 1, s.count(nb_rule)
db_rule = nb_rule.replace("ubgidbothnb", "ubgidbothdb")
s = s.replace(nb_rule, nb_rule + "\n" + db_rule)
p.write_text(s)
print("wired Makefile")
