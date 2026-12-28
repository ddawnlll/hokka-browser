import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
old = "unfailedidnatdecb_route_doc_test"
new = "unfailedidnatcnt_route_doc_test"
n = s.count(old)
print("before:", n)
# line 250 dep list: replace the standalone token; keep everything else
s = s.replace("$(BUILD_DIR)/unfailedidnatdecb_route_doc_test $(BUILD_DIR)/core_snapshot",
              "$(BUILD_DIR)/unfailedidnatdecb_route_doc_test $(BUILD_DIR)/unfailedidnatcnt_route_doc_test $(BUILD_DIR)/core_snapshot")
# run line after natdecb run
s = s.replace("\t./$(BUILD_DIR)/unfailedidnatdecb_route_doc_test fixtures/welcome.html\n",
              "\t./$(BUILD_DIR)/unfailedidnatdecb_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/unfailedidnatcnt_route_doc_test fixtures/welcome.html\n")
# build rule after natdecb rule (4-space indent recipe, two lines)
oldrule = ("$(BUILD_DIR)/unfailedidnatdecb_route_doc_test: judges/multidoc/unfailedidnatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
           "\t@mkdir -p $(BUILD_DIR)\n")
assert s.count(oldrule) == 1
oldrule_full = oldrule + "\t$(CC) $(CFLAGS) judges/multidoc/unfailedidnatdecb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidnatdecb_route_doc_test\n"
assert s.count(oldrule_full) == 1
newrule_full = oldrule_full + (
"\n$(BUILD_DIR)/unfailedidnatcnt_route_doc_test: judges/multidoc/unfailedidnatcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
"\t@mkdir -p $(BUILD_DIR)\n"
"\t$(CC) $(CFLAGS) judges/multidoc/unfailedidnatcnt_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/unfailedidnatcnt_route_doc_test\n")
s = s.replace(oldrule_full, newrule_full)
p.write_text(s)
s2 = p.read_text()
print("after natdecb:", s2.count("unfailedidnatdecb"), "natcnt:", s2.count("unfailedidnatcnt"))
