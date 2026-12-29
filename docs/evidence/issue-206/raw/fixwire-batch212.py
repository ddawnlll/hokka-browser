#!/usr/bin/env python3
import pathlib
p = pathlib.Path("Makefile")
s = p.read_text()
old = ("$(BUILD_DIR)/fownbothidnb_route_doc_test: judges/multidoc/fownbothidnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
       "\t@mkdir -p $(BUILD_DIR)\n"
       "\t$(CC) $(CFLAGS) judges/multidoc/fownbothidc_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothidc_route_doc_test\n")
new = ("$(BUILD_DIR)/fownbothidnb_route_doc_test: judges/multidoc/fownbothidnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a\n"
       "\t@mkdir -p $(BUILD_DIR)\n"
       "\t$(CC) $(CFLAGS) judges/multidoc/fownbothidnb_route_doc_test.c $(BUILD_DIR)/libhokka_core.a $(SHAPER_LIBS) $(IMAGE_LIBS) -lm -o $(BUILD_DIR)/fownbothidnb_route_doc_test\n")
assert s.count(old) == 1
p.write_text(s.replace(old, new))
print("fixed recipe")
