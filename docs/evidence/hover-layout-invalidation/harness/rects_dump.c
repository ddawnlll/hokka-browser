// rects_dump.c — hashes every element's border-box (op 2) and client rects (op 4)
// plus the scene, so two core builds can be compared on the same input.
// Usage: rects_dump page.html [sheet.css ...]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "hokka_core.h"

static uint8_t *read_file(const char *path, int64_t *out_len) {
    FILE *file = fopen(path, "rb");
    if (!file) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t *bytes = (uint8_t *)malloc((size_t)size + 1);
    fread(bytes, 1, (size_t)size, file);
    fclose(file);
    *out_len = size;
    return bytes;
}

static uint64_t hash_bytes(uint64_t hash, const uint8_t *bytes, int64_t len) {
    for (int64_t k = 0; k < len; k++) { hash ^= bytes[k]; hash *= 1099511628211ULL; }
    return hash;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    goose_init(argc, argv);
    int64_t html_len = 0;
    uint8_t *html = read_file(argv[1], &html_len);
    sl_u8 html_slice = { html, html_len };
    hokka_parse_html_only(html_slice);
    for (int index = 2; index < argc; index++) {
        int64_t css_len = 0;
        uint8_t *css = read_file(argv[index], &css_len);
        sl_u8 css_slice = { css, css_len };
        hokka_css_add(css_slice);
    }
    hokka_recompute_and_layout(1007.2f);

    uint64_t scene = 1469598103934665603ULL;
    uint32_t count = hokka_scene_count();
    for (uint32_t index = 0; index < count; index++) {
        SceneItem_g item = hokka_scene_item(index);
        item.text_off_g = 0;
        scene = hash_bytes(scene, (const uint8_t *)&item, sizeof(item));
    }

    // Pre-order walk over the DOM via node_info (2=first child, 5=next, 1=parent).
    uint64_t rects = 1469598103934665603ULL;
    int elements = 0, nonempty = 0;
    uint64_t node = hokka_dom_doc_root();
    sl_u8 empty = { (uint8_t *)"", 0 };
    while (node) {
        if (hokka_dom_node_info(node, 0) == 1) {
            elements++;
            int64_t box_len = 0, list_len = 0;
            const uint8_t *box = hokka_dom_data_op(2, node, empty, &box_len);
            const uint8_t *list = hokka_dom_data_op(4, node, empty, &list_len);
            if (box) rects = hash_bytes(rects, box, box_len);
            rects = hash_bytes(rects, (const uint8_t *)"|", 1);
            if (list) rects = hash_bytes(rects, list, list_len);
            rects = hash_bytes(rects, (const uint8_t *)"\n", 1);
            if (list_len > 2) nonempty++;
        }
        uint64_t next = hokka_dom_node_info(node, 2);
        if (!next) {
            while (node && !(next = hokka_dom_node_info(node, 5))) node = hokka_dom_node_info(node, 1);
        }
        node = next;
    }
    printf("scene=%u scene_hash=%016llx elements=%d with_rects=%d rects_hash=%016llx\n",
           count, (unsigned long long)scene, elements, nonempty, (unsigned long long)rects);
    return 0;
}
