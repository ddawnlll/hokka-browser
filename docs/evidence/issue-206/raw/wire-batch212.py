#!/usr/bin/env python3
"""Wire fownbothidnb into Makefile (batch212 RED), mirroring batch211."""
import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()

def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:90], s.count(old))
    s = s.replace(old, new)

rep("$(BUILD_DIR)/fownbothidc_route_doc_test $(BUILD_DIR)/core_snapshot",
    "$(BUILD_DIR)/fownbothidc_route_doc_test $(BUILD_DIR)/fownbothidnb_route_doc_test $(BUILD_DIR)/core_snapshot")
rep("\t./$(BUILD_DIR)/fownbothidc_route_doc_test fixtures/welcome.html\n",
    "\t./$(BUILD_DIR)/fownbothidc_route_doc_test fixtures/welcome.html\n\t./$(BUILD_DIR)/fownbothidnb_route_doc_test fixtures/welcome.html\n")
rep("$(BUILD_DIR)/fownbothidc_route_doc_test: judges/multidoc/fownbothidc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n",
    "$(BUILD_DIR)/fownbothidc_route_doc_test: judges/multidoc/fownbothidc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n\t@mkdir -p $(BUILD_DIR)\n\t$(CC) $(CFLAGS) judges/multidoc/fownbothidc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothidc_route_doc_test\n\n$(BUILD_DIR)/fownbothidnb_route_doc_test: judges/multidoc/fownbothidnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n")
p.write_text(s)
print("wired Makefile")
