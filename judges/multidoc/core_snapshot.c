// ============================================================================
// judges/multidoc/core_snapshot.c — per-fixture fingerprint of core output
// ============================================================================
//
// WHY
//   #206 moves the core from one global Engine to per-document Engine
//   instances. The move must not change what any document produces. This
//   judge fingerprints DOM, Scene IR and Semantic IR for every fixture so a
//   before/after run proves the refactor is behaviour-preserving.
//
// WHAT
//   For each HTML file given on the command line: hokka_doc_reset, load at a
//   fixed 1024 px viewport, print "<name> dom=<h> scene=<h> sem=<h> n=<items>"
//   with FNV-1a 64 hashes of hokka_dom_dump/scene_json/semantic_json.
//
// WHERE
//   windows/build-windows-app.ps1 ──builds──▶ this tool ──calls──▶ core exports
//
// INVARIANTS
//   - Output depends only on the fixture bytes and the core, never on time.
//   - Judge and implementation change in separate commits [M:I10].
//
// MONOGRAPH   [M:I10] [M:EXPORT_CONTRACT]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

// FNV-1a 64 over `n` bytes.
static uint64_t fnv(const uint8_t *p, int64_t n) {
    uint64_t h = 1469598103934665603ULL;
    for (int64_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; }
    return h;
}

// Reads a whole file; returns NULL on failure.
static uint8_t *slurp(const char *path, int64_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)n + 1);
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); buf = NULL; }
    fclose(f);
    *len = n;
    return buf;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    for (int i = 1; i < argc; i++) {
        int64_t len = 0;
        uint8_t *src = slurp(argv[i], &len);
        if (!src) { fprintf(stderr, "cannot read %s\n", argv[i]); return 2; }
        const char *name = strrchr(argv[i], '/');
        const char *bs = strrchr(argv[i], '\\');
        if (bs > name) name = bs;
        name = name ? name + 1 : argv[i];

        hokka_doc_reset();
        sl_u8 s = { src, len };
        uint32_t items = hokka_load_html(s, 1024.0f);
        int64_t a = 0, b = 0, c = 0;
        const uint8_t *dom = hokka_dom_dump(&a);
        uint64_t hd = fnv(dom, a);
        const uint8_t *scene = hokka_scene_json(&b);
        uint64_t hs = fnv(scene, b);
        const uint8_t *sem = hokka_semantic_json(&c);
        uint64_t hm = fnv(sem, c);
        printf("%s dom=%016llx scene=%016llx sem=%016llx n=%u\n", name,
               (unsigned long long)hd, (unsigned long long)hs, (unsigned long long)hm, items);
        free(src);
    }
    return 0;
}
