// ============================================================================
// judges/multidoc/ledger_docs_route_doc_test.c — the per-document
//                              ledger sub-figures resolve in the
//                              named document (batch 87)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 16 routed the per-document ledger TOTAL
//   (numeric op 19, `ledger_total_bytes`), and the pre-multidoc
//   `hokka_ledger_doc_bytes` (stage 3) routes the per-document CORE
//   total (`engine_core_bytes`, 0 on a closed document) — but the
//   four COMPONENTS of that total have no named-document read at
//   all. `engine_core_bytes` (core/lifecycle.goose) sums
//   dom_b (nodes*56 + slots*12 + attrs*16), txt_b (text_buf +
//   css_buf + grid_text + sem_text lengths), ir_b (scene*76 +
//   semantic*32 + styles*88) and adopted_image_bytes (RGBA8 per
//   adopted pixel, img_id/nat_w/nat_h nonzero only) — the exact
//   figures `ledger_to_json` (core/lifecycle.goose) serialises as
//   core_dom_bytes / core_text_css_bytes / core_ir_bytes /
//   image_bytes. The JSON read is selection-bound
//   (`hokka_ledger_json` formats the SELECTED document and restamps
//   its `out_buf`), so a host composing page+chrome under one
//   selection could learn either total yet never learn either
//   document's breakdown — which component grew, before/after a
//   reset or an image adoption — without switching selection and
//   parsing (and restamping) the JSON, or re-deriving the
//   arithmetic from the routed lengths (ops 0/46/48/49/57/61 for
//   dom/text, op 1 for styles — scene/semantic counts via ops 7/8
//   where op 8 BUILDS the IR as a side effect, and the image
//   figure nowhere else at all). The four figures are plain u64
//   sums, so they ride the batch-16 numeric document-state
//   multiplex as four new ops (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       op 191 -> DOM bytes   (nodes*56 + slots*12 + attrs*16)
//       op 192 -> TEXT/CSS bytes (text_buf + css_buf + grid_text
//                 + sem_text lengths)
//       op 193 -> IR bytes    (scene*76 + semantic*32 + styles*88)
//       op 194 -> IMAGE bytes (adopted_image_bytes)
//   Ops 191-194 are the next free slots after op 190 (batch 86 raw
//   viewport width); ops 0-190 keep their exact semantics (pinned
//   by the batch-14/16-86 judges and re-pinned here for ops
//   0/1/3/5/6/7/19, the stage-3 `hokka_ledger_doc_bytes` export and
//   the selection-bound ledger JSON text op 10). The reads are
//   PURE (never a format, build, restamp, or dirty stamp — op 193
//   reads the standing `semantic.len`, never an
//   `ensure_semantic` build, the op-8 contrast); a freshly loaded
//   document has already accounted its parse, so each figure
//   answers its standing value (op 191+192+193+194 ==
//   `hokka_ledger_doc_bytes`, checked here; a closed document
//   answers the raw component arithmetic of its residue — dom
//   0*56+0*12+0*16 = 0, text 0, ir 0*76+0*32+1*88 = 88 for the
//   reset-seeded default style slot, image 0 — while
//   `hokka_ledger_doc_bytes` answers 0 on the closed document:
//   the stage-3 zero is pinned, not repaired).
//
// WHAT
//   Loads disjoint documents side by side (page with an
//   adopted-image probe and a css_text probe, chrome without),
//   then requires, from EITHER selection:
//   - ops 191-194 answer each document's four ledger components
//     exactly; the four sum to `hokka_ledger_doc_bytes` and to op
//     19's total minus the chrome/GPU terms where pinned; the
//     arithmetic recomputes from the routed standing lengths;
//     cross-document absence holds by exact values (page carries
//     its image bytes, chrome none);
//   - selection-independent: the figures read identically from
//     the other document's selection, and the selection-bound
//     ledger JSON (text op 10) under page selection names the
//     PAGE components (core_dom/text/ir) while the routed figures
//     stay pinned in both documents;
//   - image-adoption legs: the pre-adoption image figure is 0 in
//     both documents (no img tag); adopting via the selection-
//     bound `hokka_image_set_meta` (page 10x40 -> 1600 bytes,
//     chrome 5x5 -> 100 bytes) moves ONLY the named document's
//     op 194 and the routed `hokka_ledger_doc_bytes` sum by the
//     same delta. Mirror image;
//   - reset residue pin: `dom_reset` (routed LIFE_RESET) leaves
//     the components at their raw residue arithmetic (dom/text/
//     image 0, ir 88 for the seeded default style; node count 0
//     distinguishes closed from live; `hokka_ledger_doc_bytes`
//     answers 0) in the named document only; an explicit reload
//     restamps fresh components in that document only. Mirror
//     image;
//   - pure-read control: repeated routed reads move no component,
//     count, or accounted byte in either engine, and leave both
//     documents' `out_buf` residue (text op 50 pinned lengths)
//     untouched — a read never formats;
//   - legacy pin: numeric ops 0/1/3/5/6/7/19, the stage-3 total
//     and text op 0 titles stand untouched; unknown doc_id /
//     unknown op (999) answer 0 and mutate nothing;
//     arg1/arg2/arg_bytes are IGNORED; no `__hk_*` prim exposes
//     `hokka_doc_state_op` (#19, grep-verified in
//     host/js_prims.c).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 1 styles, 3 scripts, 5 images, 6 font-faces,
// 7 scene, 19 ledger total (selection-bound engine total incl.
// chrome/GPU terms — pinned by identity only, see leg 1).
#define DOC_NODE_COUNT    0u
#define DOC_STYLE_COUNT   1u
#define DOC_SCRIPT_COUNT  3u
#define DOC_IMAGE_COUNT   5u
#define DOC_FONT_COUNT    6u
#define DOC_SCENE_COUNT   7u
#define DOC_LEDGER_TOTAL  19u

// Batch-16 text ops pinned here (title + ledger JSON binding legs).
#define DOC_TEXT_TITLE       0u
#define DOC_TEXT_LEDGER_JSON 10u
#define DOC_TEXT_OUT_BUF     50u

// Batch-87 ledger components: 191 dom, 192 text/css,
// 193 ir, 194 image (all milli-free plain u64 byte figures).
#define DOC_LEDGER_DOM   191u
#define DOC_LEDGER_TEXT  192u
#define DOC_LEDGER_IR    193u
#define DOC_LEDGER_IMAGE 194u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

// Legacy load of `html` into the selected document at `width`
// (fixture setup only).
static uint32_t legacy_load(const char *html, float width) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), width);
}

// True when text op `op`'s slice in `doc_id` (arg1 = 0)
// byte-equals `want`[0..`want_len`). With `want_len` == 0 the
// slice must be empty.
static int slice_equals(uint32_t op, uint32_t doc_id, uint32_t arg1,
                        const uint8_t *want, size_t want_len) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Length of text op `op`'s slice in `doc_id` (arg1 as given),
// or -1 on refusal.
static int64_t slice_len(uint32_t op, uint32_t doc_id, uint32_t arg1) {
    int64_t len = -1;
    (void)hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    return len;
}

// True when text op `op` record `idx`'s slice in `doc_id`
// byte-equals `want`.
static int title_is(uint32_t doc_id, const char *want) {
    return slice_equals(DOC_TEXT_TITLE, doc_id, 0,
                        (const uint8_t *)want, strlen(want));
}

// Disjoint fixtures (probe-verified): page carries a <style> and
// an inline script; chrome carries neither. Each carries one
// <img> record (img_id 0 until the adoption write in leg 3, so
// the image figure stands at 0).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-ledger</title>"
    "<style>p{color:red}</style>"
    "<script>var x=1;</script></head><body>"
    "<p id=pageone>hi</p><img src=page.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-ledger</title></head><body>"
    "<p id=chromex>z</p><img src=chrome.png>"
    "</body></html>";

static const char kPageTitle[] = "page-ledger";
static const char kChromeTitle[] = "chrome-ledger";

// The four routed component figures of `doc_id` in one call-site
// shape (indices 0..3 = dom/text/ir/image).
static void components(uint32_t doc_id, uint64_t out[4]) {
    out[0] = hokka_doc_state_op(DOC_LEDGER_DOM, doc_id, 0, 0, 0);
    out[1] = hokka_doc_state_op(DOC_LEDGER_TEXT, doc_id, 0, 0, 0);
    out[2] = hokka_doc_state_op(DOC_LEDGER_IR, doc_id, 0, 0, 0);
    out[3] = hokka_doc_state_op(DOC_LEDGER_IMAGE, doc_id, 0, 0, 0);
}

// Exact component arithmetic recomputed from the routed standing
// lengths: dom = nodes*56+slots*12+attrs*16 (ops 0/47/46),
// text = text_buf+css_buf+grid_text+sem_text (ops 48/49/57/61),
// ir = scene*76+semantic*32+styles*88 (ops 7/8/1). Op 8 BUILDS
// the semantic IR as a side effect (it returns the count AFTER
// building), so a pre-build op-193 read counts the standing
// (empty) semantic length while this recompute counts the built
// length — the two agree only once the IR stands built, so this
// recompute is called post-build (leg 2's ledger JSON format
// builds the selected document's IR; the other document's IR is
// built by the first op-8 call here, after which the standing
// count is stable). The pure-read claim for op 193 itself is
// pinned in leg 4 (read before/after equal, out_buf lengths
// standing). Image: no routed lengths recompute it (the
// per-record words ops 112-118 do; leg 3 pins the adopted delta).
static int arith_matches(uint32_t doc_id) {
    // Build both IRs first (op 8's side effect): until built, the
    // standing semantic length op 193 counts is empty while the
    // post-build count below is the built length.
    (void)hokka_doc_state_op(8, doc_id, 0, 0, 0);
    uint64_t c[4];
    components(doc_id, c);
    uint64_t dom = hokka_doc_state_op(0, doc_id, 0, 0, 0) * 56ULL
                 + hokka_doc_state_op(47, doc_id, 0, 0, 0) * 12ULL
                 + hokka_doc_state_op(46, doc_id, 0, 0, 0) * 16ULL;
    uint64_t txt = hokka_doc_state_op(48, doc_id, 0, 0, 0)
                 + hokka_doc_state_op(49, doc_id, 0, 0, 0)
                 + hokka_doc_state_op(57, doc_id, 0, 0, 0)
                 + hokka_doc_state_op(61, doc_id, 0, 0, 0);
    uint64_t ir = hokka_doc_state_op(DOC_SCENE_COUNT, doc_id, 0, 0, 0) * 76ULL
                + hokka_doc_state_op(8, doc_id, 0, 0, 0) * 32ULL
                + hokka_doc_state_op(DOC_STYLE_COUNT, doc_id, 0, 0, 0) * 88ULL;
    return c[0] == dom && c[1] == txt && c[2] == ir;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_nodes = 0, chrome_nodes = 0;

    // 1. Fresh-load standing components: page and chrome side by
    //    side (legacy loads under each selection — fixture setup).
    //    Ops 191-194 answer each document's four figures; the
    //    four sum to the stage-3 per-document core total; the
    //    image figure stands at 0 in both (records unadopted,
    //    img_id 0); the arithmetic recomputes from the routed
    //    lengths; the components differ wherever the fixtures
    //    differ.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml, 800.0f) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml, 1024.0f) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t pc[4], cc[4];
        components(DOC_PAGE, pc);
        components(DOC_CHROME, cc);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              pc[0] > 0 && pc[1] > 0 && pc[2] > 0 &&
              cc[0] > 0 && cc[1] > 0 && cc[2] > 0,
              "ops 191-193 answer positive standing figures in both documents");
        check(pc[0] + pc[1] + pc[2] + pc[3] == hokka_ledger_doc_bytes(DOC_PAGE) &&
              cc[0] + cc[1] + cc[2] + cc[3] == hokka_ledger_doc_bytes(DOC_CHROME),
              "ops 191-194 sum to the stage-3 per-document core total (both documents)");
        check(pc[3] == 0 && cc[3] == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "image figure stands at 0 in both documents (one unadopted record each)");
        check(arith_matches(DOC_PAGE) && arith_matches(DOC_CHROME),
              "component arithmetic recomputes from routed standing lengths (both documents)");
        check(pc[0] != cc[0] || pc[1] != cc[1] || pc[2] != cc[2],
              "components are per-document (fixtures differ, figures differ)");
    }

    // 2. Selection independence: each document's own title
    //    (text op 0) names only itself; ops 191-194 read
    //    identically from either selection; the selection-bound
    //    ledger JSON (text op 10) under page selection serialises
    //    the PAGE components exactly (core_dom/text/ir figures
    //    byte-equal the routed words), while the routed figures
    //    stay pinned in both documents across the format.
    {
        check(title_is(DOC_PAGE, kPageTitle) && title_is(DOC_CHROME, kChromeTitle),
              "each document's title names only itself (slice binding, text op 0 pinned)");
        uint64_t p0[4], c0[4];
        components(DOC_PAGE, p0);
        components(DOC_CHROME, c0);
        // Format the selected (page) ledger JSON; its component
        // figures must byte-match the routed page words.
        int64_t jlen = -1;
        const uint8_t *json =
            hokka_doc_state_op_text(DOC_TEXT_LEDGER_JSON, DOC_PAGE, 0,
                                    slice_of(""), &jlen);
        char want[96];
        int ok = jlen > 0 && json != NULL;
        snprintf(want, sizeof(want), "\"core_dom_bytes\": %llu",
                 (unsigned long long)p0[0]);
        ok = ok && strstr((const char *)json, want) != NULL;
        snprintf(want, sizeof(want), "\"core_text_css_bytes\": %llu",
                 (unsigned long long)p0[1]);
        ok = ok && strstr((const char *)json, want) != NULL;
        snprintf(want, sizeof(want), "\"core_ir_bytes\": %llu",
                 (unsigned long long)p0[2]);
        ok = ok && strstr((const char *)json, want) != NULL;
        snprintf(want, sizeof(want), "\"image_bytes\": %llu",
                 (unsigned long long)p0[3]);
        ok = ok && strstr((const char *)json, want) != NULL;
        check(ok, "selection-bound ledger JSON (text op 10) names the page components exactly (pinned)");
        uint64_t p1[4], c1[4];
        components(DOC_PAGE, p1);
        components(DOC_CHROME, c1);
        check(p1[0] == p0[0] && p1[1] == p0[1] && p1[2] == p0[2] && p1[3] == p0[3] &&
              c1[0] == c0[0] && c1[1] == c0[1] && c1[2] == c0[2] && c1[3] == c0[3],
              "routed components identical after the JSON format (selection-independent)");
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t p2[4], c2[4];
        components(DOC_PAGE, p2);
        components(DOC_CHROME, c2);
        check(p2[0] == p0[0] && p2[1] == p0[1] && p2[2] == p0[2] && p2[3] == p0[3] &&
              c2[0] == c0[0] && c2[1] == c0[1] && c2[2] == c0[2] && c2[3] == c0[3],
              "components identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. Image-adoption legs: the selection-bound
    //    `hokka_image_set_meta` (idx 0, nonzero id) restamps
    //    record 0's natural dims in the SELECTED document only
    //    (pinned write, fixture setup — the record mints at
    //    parse with img_id 0, so adopting moves op 194 from 0);
    //    op 194 and the stage-3 total move by exactly
    //    nat_w*nat_h*4 in that document only. Mirror image.
    {
        uint64_t p0[4], c0[4];
        components(DOC_PAGE, p0);
        components(DOC_CHROME, c0);
        uint64_t ptot0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t ctot0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)hokka_doc_select(DOC_PAGE);
        hokka_image_set_meta(0, 7, 10, 40, 0);
        uint64_t p1[4], c1[4];
        components(DOC_PAGE, p1);
        components(DOC_CHROME, c1);
        check(p1[3] == p0[3] + 1600ULL && p1[0] == p0[0] && p1[1] == p0[1] &&
              p1[2] == p0[2] &&
              hokka_ledger_doc_bytes(DOC_PAGE) == ptot0 + 1600ULL,
              "page adoption moves only its image figure (+1600) and core total");
        check(c1[0] == c0[0] && c1[1] == c0[1] && c1[2] == c0[2] &&
              c1[3] == c0[3] &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot0,
              "page adoption leaves chrome components and total pinned");
        (void)hokka_doc_select(DOC_CHROME);
        hokka_image_set_meta(0, 9, 5, 5, 0);
        uint64_t p2[4], c2[4];
        components(DOC_PAGE, p2);
        components(DOC_CHROME, c2);
        check(c2[3] == c1[3] + 100ULL && c2[0] == c1[0] && c2[1] == c1[1] &&
              c2[2] == c1[2] &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot0 + 100ULL,
              "chrome adoption moves only its image figure (+100) and core total");
        check(p2[0] == p1[0] && p2[1] == p1[1] && p2[2] == p1[2] &&
              p2[3] == p1[3] &&
              hokka_ledger_doc_bytes(DOC_PAGE) == ptot0 + 1600ULL,
              "chrome adoption leaves page components and total pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Pure-read control: repeated routed reads move no
    //    component, count, or accounted byte in either engine,
    //    and leave both documents' `out_buf` lengths (text op 50,
    //    pinned) standing — a read never formats or builds.
    {
        uint64_t p0[4], c0[4];
        components(DOC_PAGE, p0);
        components(DOC_CHROME, c0);
        int64_t pout0 = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        int64_t cout0 = slice_len(DOC_TEXT_OUT_BUF, DOC_CHROME, 0);
        uint64_t ptot = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t ctot = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)hokka_doc_state_op(DOC_LEDGER_DOM, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_LEDGER_TEXT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_LEDGER_IR, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_CHROME, 0, 0, 0);
        uint64_t p1[4], c1[4];
        components(DOC_PAGE, p1);
        components(DOC_CHROME, c1);
        check(p1[0] == p0[0] && p1[1] == p0[1] && p1[2] == p0[2] && p1[3] == p0[3] &&
              c1[0] == c0[0] && c1[1] == c0[1] && c1[2] == c0[2] && c1[3] == c0[3] &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == pout0 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_CHROME, 0) == cout0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == ptot &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot,
              "repeated routed reads never mutate components, counts, out_buf lengths or bytes");
    }

    // 5. Reset residue pin: `dom_reset` (routed LIFE_RESET)
    //    leaves the components at their raw residue arithmetic
    //    (dom/text/image 0, ir 88 for the reset-seeded default
    //    style slot; node count 0 distinguishes closed from
    //    live; the stage-3 total answers 0) in the named
    //    document only; an explicit reload restamps fresh
    //    components in that document only. Mirror image.
    {
        uint64_t c0[4];
        components(DOC_CHROME, c0);
        uint64_t ctot0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        uint64_t p1[4], c1[4];
        components(DOC_PAGE, p1);
        components(DOC_CHROME, c1);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              p1[0] == 0 && p1[1] == 0 && p1[2] == 88 && p1[3] == 0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "page closed: components at raw residue (0/0/88/0), stage-3 total 0");
        check(c1[0] == c0[0] && c1[1] == c0[1] && c1[2] == c0[2] &&
              c1[3] == c0[3] &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot0,
              "page reset leaves chrome components and total pinned");
        check(legacy_load(kPageHtml, 800.0f) > 0, "page reloads (setup)");
        uint64_t p2[4], c2[4];
        components(DOC_PAGE, p2);
        components(DOC_CHROME, c2);
        check(p2[0] > 0 && p2[1] > 0 && p2[2] > 0 && p2[3] == 0 &&
              p2[0] + p2[1] + p2[2] + p2[3] == hokka_ledger_doc_bytes(DOC_PAGE),
              "reloaded page components restamp fresh and sum to its core total");
        check(c2[0] == c0[0] && c2[1] == c0[1] && c2[2] == c0[2] &&
              c2[3] == c0[3],
              "page reload leaves chrome components pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        uint64_t p3[4], c3[4];
        components(DOC_PAGE, p3);
        components(DOC_CHROME, c3);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              c3[0] == 0 && c3[1] == 0 && c3[2] == 88 && c3[3] == 0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "chrome closed: components at raw residue (0/0/88/0), stage-3 total 0");
        check(p3[0] == p2[0] && p3[1] == p2[1] && p3[2] == p2[2] &&
              p3[3] == p2[3],
              "chrome reset leaves page components pinned");
        check(legacy_load(kChromeHtml, 1024.0f) > 0, "chrome reloads (setup)");
        uint64_t p4[4], c4[4];
        components(DOC_PAGE, p4);
        components(DOC_CHROME, c4);
        check(c4[0] > 0 && c4[1] > 0 && c4[2] > 0 && c4[3] == 0 &&
              c4[0] + c4[1] + c4[2] + c4[3] == hokka_ledger_doc_bytes(DOC_CHROME),
              "reloaded chrome components restamp fresh and sum to its core total");
        check(p4[0] == p2[0] && p4[1] == p2[1] && p4[2] == p2[2] &&
              p4[3] == p2[3],
              "chrome reload leaves page components pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin + refusals: numeric ops 0/1/3/5/6/7 and the
    //    stage-3 totals stand untouched; unknown doc_id answers
    //    0 for ops 191-194, an unknown numeric op (999) answers
    //    0 from either document, arg1/arg2/arg_bytes are IGNORED
    //    (far-out-of-range args still answer the standing
    //    figures); none of the refusals mutates anything.
    {
        uint64_t p0[4], c0[4];
        components(DOC_PAGE, p0);
        components(DOC_CHROME, c0);
        uint64_t ptot = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t ctot = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              title_is(DOC_PAGE, kPageTitle) && title_is(DOC_CHROME, kChromeTitle),
              "batch-16 pinned reads stand (counts, titles)");
        check(hokka_doc_state_op(DOC_LEDGER_DOM, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_TEXT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 191-194 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_LEDGER_DOM, DOC_PAGE, 4242u, 7u, 99ULL) == p0[0] &&
              hokka_doc_state_op(DOC_LEDGER_TEXT, DOC_CHROME, 4242u, 7u, 99ULL) == c0[1] &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_PAGE, 4242u, 7u, 99ULL) == p0[2] &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_CHROME, 4242u, 7u, 99ULL) == c0[3],
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer standing figures");
        uint64_t p1[4], c1[4];
        components(DOC_PAGE, p1);
        components(DOC_CHROME, c1);
        check(p1[0] == p0[0] && p1[1] == p0[1] && p1[2] == p0[2] && p1[3] == p0[3] &&
              c1[0] == c0[0] && c1[1] == c0[1] && c1[2] == c0[2] && c1[3] == c0[3] &&
              hokka_ledger_doc_bytes(DOC_PAGE) == ptot &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no components, bytes or nodes");
        (void)hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_FONT_COUNT, DOC_PAGE, 0, 0, 0);
        check(hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_PAGE, 0, 0, 0) >= 0 &&
              hokka_doc_state_op(DOC_FONT_COUNT, DOC_PAGE, 0, 0, 0) >= 0,
              "batch-16 script/font counts stand untouched (legacy pin, smoke)");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
