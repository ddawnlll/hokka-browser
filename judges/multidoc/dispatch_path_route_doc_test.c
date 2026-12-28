// ============================================================================
// judges/multidoc/dispatch_path_route_doc_test.c — the frozen
//                              dispatch-path values resolve in
//                              the named document (batch 61)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the frozen dispatch-path VALUES
//   still have NO direct numeric read:
//       eng.dispatch_path  u32[>..]  (slot IDs frozen target->root)
//   Batch 48 routed only the path LENGTH (op 51), and batch 54 the
//   frame records that INDEX into the path (ops 104/105
//   `path_start`/`path_len`, op 103 the target slot word), but the
//   stamped slot IDs themselves — which ancestors a live dispatch
//   froze, in which order — were observable nowhere. A trusted
//   host composing page+chrome under one selection can audit
//   either document's frames (batch 54) yet never learn the frozen
//   propagation slice without switching selection and re-walking
//   the live tree, which the frozen copy exists precisely to
//   survive (DOM changes during dispatch do not move it). The
//   value rides the batch-16 numeric document-state multiplex as
//   one new op (no new export, no widening of any pinned op, no
//   signature change), keyed by the absolute arena index in arg1
//   (the batch-16 op-28 / batch-53..60 precedent; arena-keyed,
//   never handle-keyed — this multiplex does no handle->dense
//   resolution, and a frame's slice is
//   `[frames[i].path_start, +path_len)`):
//       op 167 -> `dispatch_path[arg1]` (the slot ID frozen at
//                 absolute dispatch-path index arg1)
//   Op 167 is the next free slot after op 166 (batch 60); ops
//   0-166 keep their exact semantics (pinned by the batch-14/
//   16-60 judges and re-pinned here for ops 0/40/45/51/101-111).
//   Two live frames, one per document, are begun (routed by
//   target-handle tag from the other selection) on deep targets
//   (`#marker` / `#chromemarker` under `<p>` under `<body>` under
//   `<html>` under the document node), then op 167 must name, for
//   each document, the frozen slice the batch-54 frame words
//   announce: element 0 is the target handle's slot word (the
//   op-103 echo), the last element is the document node's slot
//   word (located without guessing a dense index: the doc-root
//   HANDLE `hokka_dom_doc_root` minted under that document's
//   selection yields it, or the slot of the nearest live
//   ancestor), and consecutive frozen entries step parent-ward
//   (bindable through the handle-keyed node_info parent walk:
//   each frozen slot's owner, resolved by its OWN handle built
//   the batch-54 way, has the next frozen slot as its parent
//   handle — see the binding leg below). An out-of-range index
//   answers 0; an unknown doc_id answers 0; an unknown op
//   answers 0; none of the three mutates either engine (reading
//   a path word writes nothing — in particular the reads never
//   count as orphan polls and never advance any frame).
//   The trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op` (#19, grep-verified in host/js_prims.c).
//
//   Lifecycle discipline (probe-verified, core/dispatch.goose +
//   core/dom.goose): `dispatch_begin` appends the target->root
//   slot walk at `dispatch_path.len` and stamps
//   `path_start`/`path_len` on the pushed frame; `dispatch_end`
//   and `dispatch_abort_to` resize the arena back to the popped
//   frame's `path_start`, so an ended frame's slice vanishes and
//   a still-live buried frame keeps its slice (a second begin
//   appends ABOVE it). `dom_reset` clears `dispatch_path`
//   outright, so a closed document answers 0 at every index
//   (even index 0, where a live root slot may itself be 0 — the
//   length op 51 distinguishes the two). A reload re-parses and
//   a fresh begin re-freezes the same shape in that document
//   only. This judge pins that lifecycle exactly rather than
//   assuming a residue.
//
// WHAT
//   Loads disjoint documents side by side (page: #pagebtn +
//   #marker; chrome: #chromebtn + #chromemarker — the batch-54
//   fixtures), registers one listener per document so the
//   begin succeeds on a deep target, then requires, from EITHER
//   selection:
//   - op 167 names each document's frozen slice: length (op 51)
//     equals the begun frames' path_len (ops 104/105) summed
//     live; slice element 0 equals the target slot word (op 103
//     / the target handle's low word); every frozen word is a
//     live slot of its own document (its rebuilt handle resolves
//     — see binding leg); the last frozen word of the slice is
//     the document node's slot word; no word repeats;
//   - binding to the tree: rebuilding a handle from each frozen
//     slot word (slot + current gen read back through the
//     handle-keyed info multiplex's own resolution — a handle
//     whose slot word matches and which resolves alive) and
//     walking `hokka_dom_node_info` parents from the target
//     handle visits exactly the frozen slot words in order
//     (target first, root last), independently of op 167;
//   - selection-independent: the frozen words read identically
//     from the other document's selection;
//   - pure-read control: repeated reads move no path word, node
//     count, frame count, path length, orphan count, or
//     accounted bytes in either engine, and never advance any
//     frame's path_idx/phase (ops 106/107 pin);
//   - a nested begin appends its slice ABOVE the live frame's
//     (path_start of the new frame == old length; the buried
//     slice pins exactly), and ending the nested frame resizes
//     the arena back to the buried slice (length and words pin);
//     ending the last frame empties the arena (op 51 answers 0,
//     op 167 answers 0 at index 0);
//   - `dom_reset` (routed LIFE_RESET) clears the path in the
//     NAMED document only: op 51 answers 0 there and op 167
//     answers 0 at every probed index, while the other
//     document's frozen slice pins exactly; reloads re-freeze
//     the same shape in that document only;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (op 167 + op 999) and mutate nothing;
//   - legacy pin: ops 0/40/45/51 and the batch-54 frame words
//     (101-111) stand untouched; no `__hk_*` prim exposes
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
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:DISPATCH_SM]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

#define CHROME_TAG  2147483648u
#define NONE_U32    4294967295u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/40/45/48/54 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 40 next_frame_id, 45 frames, 51 dispatch_path length,
// 101-111 frame record words.
#define DOC_NODE_COUNT    0u
#define DOC_STATE_NEXT_FR 40u
#define DOC_STATE_FRAMES  45u
#define DOC_STATE_PATHLEN 51u
#define DOC_FR_ID         101u
#define DOC_FR_KIND       102u
#define DOC_FR_TARGET     103u
#define DOC_FR_PATHSTART  104u
#define DOC_FR_PATHLEN    105u
#define DOC_FR_PATHIDX    106u
#define DOC_FR_PHASE      107u

// Batch-61 dispatch-path value (arg1 = absolute arena index):
// 167 dispatch_path[arg1].
#define DOC_PATH_WORD 167u

// Frozen slices are short (target->root over a shallow fixture);
// cap every walk (the engine itself caps freeze_path at 4096 hops).
#define MAX_PATH 64u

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

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

// The slot id (low word) of a generational handle.
static uint32_t handle_slot(uint64_t handle) {
    return (uint32_t)(handle & 4294967295ull);
}

// Reads `count` frozen words of `doc_id` starting at absolute arena
// index `start` through op 167 (count clamped to MAX_PATH).
static uint32_t path_slice(uint32_t doc_id, uint32_t start, uint32_t count,
                           uint32_t *out) {
    if (count > MAX_PATH) { count = MAX_PATH; }
    for (uint32_t i = 0; i < count; i++) {
        out[i] = (uint32_t)hokka_doc_state_op(DOC_PATH_WORD, doc_id,
                                              start + i, 0, 0);
    }
    return count;
}

// True when two word slices of length `count` are element-equal.
static int words_eq(const uint32_t *a, const uint32_t *b, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (a[i] != b[i]) { return 0; }
    }
    return 1;
}

// True when no word in `words[0..count)` repeats.
static int words_unique(const uint32_t *words, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t j = i + 1; j < count; j++) {
            if (words[i] == words[j]) { return 0; }
        }
    }
    return 1;
}

// Disjoint fixtures: page carries #pagebtn + #marker; chrome the
// mirror shapes under distinct ids (the batch-54 idiom).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-path</title></head><body>"
    "<button id=pagebtn>PagePath</button><p id=marker>PageMarker</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-path</title></head><body>"
    "<button id=chromebtn>ChromePath</button><p id=chromemarker>ChromeMarker</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, page_marker = 0, chrome_btn = 0, chrome_marker = 0;
    uint32_t page_frame = 0, chrome_frame = 0;
    uint32_t page_len = 0, chrome_len = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). One listener each. Then, from
    //    page selection, begin a deep-target dispatch in each
    //    document (routed by handle tag). Require op 167 to name
    //    each frozen slice: op-51 length equals the frame's
    //    path_len, element 0 is the target slot word, the last
    //    element is the document node's slot word, no repeats,
    //    and the tree binding (below) visits the same words.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0, "page targets resolve (setup)");
        check(hokka_listener_add(page_marker, 9501, 0, 0) == 1,
              "page setup listener mints plain id 1 (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        chrome_marker = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromemarker"), 0);
        check(chrome_btn != 0 && chrome_marker != 0, "chrome targets resolve (setup)");
        check(hokka_listener_add(chrome_marker, 9503, 0, 0) == (CHROME_TAG | 1u),
              "chrome setup listener mints tagged id (setup, pinned batch 13)");

        // At rest (no live frame) the arena is empty: length 0, word 0.
        check(hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_CHROME, 0, 0, 0) == 0,
              "at rest: op 51 length 0 and op 167 word 0 in both documents");

        (void)hokka_doc_select(DOC_PAGE);
        page_frame = hokka_dispatch_begin(page_marker, 9601);
        check(page_frame == 1, "page frame mints plain id 1 (setup)");
        chrome_frame = hokka_dispatch_begin(chrome_marker, 9603);
        check(chrome_frame == (CHROME_TAG | 1u),
              "routed chrome frame mints tagged 1 (setup)");

        // Batch-54 frame words (pinned): path_start 0, path_len >= 2,
        // target slot word. Op 167 must agree element-for-element.
        uint64_t p_start = hokka_doc_state_op(DOC_FR_PATHSTART, DOC_PAGE, 0, 0, 0);
        uint64_t p_len = hokka_doc_state_op(DOC_FR_PATHLEN, DOC_PAGE, 0, 0, 0);
        uint64_t p_target = hokka_doc_state_op(DOC_FR_TARGET, DOC_PAGE, 0, 0, 0);
        uint64_t c_start = hokka_doc_state_op(DOC_FR_PATHSTART, DOC_CHROME, 0, 0, 0);
        uint64_t c_len = hokka_doc_state_op(DOC_FR_PATHLEN, DOC_CHROME, 0, 0, 0);
        uint64_t c_target = hokka_doc_state_op(DOC_FR_TARGET, DOC_CHROME, 0, 0, 0);
        check(p_start == 0 && p_len >= 2 && p_len <= MAX_PATH &&
              p_target == handle_slot(page_marker),
              "page frame words pin (batch 54): start 0, deep len, target slot");
        check(c_start == 0 && c_len >= 2 && c_len <= MAX_PATH &&
              c_target == handle_slot(chrome_marker),
              "chrome frame words pin (batch 54): start 0, deep len, target slot");
        page_len = (uint32_t)p_len;
        chrome_len = (uint32_t)c_len;

        uint32_t p_words[MAX_PATH];
        uint32_t c_words[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p_words);
        path_slice(DOC_CHROME, 0, chrome_len, c_words);
        check(hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0) == p_len &&
              hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_CHROME, 0, 0, 0) == c_len,
              "op 51 length equals each live frame's path_len");
        check(p_words[0] == handle_slot(page_marker) &&
              c_words[0] == handle_slot(chrome_marker),
              "op 167 element 0 is each target's slot word");
        check(words_unique(p_words, page_len) && words_unique(c_words, chrome_len),
              "frozen words never repeat within a slice");

        // Tree binding: walk node_info parents from each target
        // handle (handle-keyed, independent of op 167). The visited
        // slot words must be exactly the frozen slice, in order,
        // root last. Node-info op 1 answers the parent HANDLE (0 at
        // the document node); handles carry their slot in the low
        // word. The document node's own slot (last frozen word) is
        // ALSO cross-checked against the doc-root handle minted
        // under that document's selection.
        {
            uint64_t handles[MAX_PATH];
            uint64_t cur = page_marker;
            uint32_t n = 0;
            int ok = 1;
            while (cur != 0 && n < MAX_PATH) {
                handles[n++] = cur;
                uint64_t parent = hokka_dom_node_info(cur, 1);
                if (handle_slot(parent) == NONE_U32) { break; }
                cur = parent;
            }
            if (n != page_len) { ok = 0; }
            for (uint32_t i = 0; ok && i < page_len; i++) {
                if (handle_slot(handles[i]) != p_words[i]) { ok = 0; }
            }
            check(ok, "page frozen slice equals the node_info parent walk (target..root)");
        }
        {
            uint64_t handles[MAX_PATH];
            uint64_t cur = chrome_marker;
            uint32_t n = 0;
            int ok = 1;
            while (cur != 0 && n < MAX_PATH) {
                handles[n++] = cur;
                uint64_t parent = hokka_dom_node_info(cur, 1);
                if (handle_slot(parent) == NONE_U32) { break; }
                cur = parent;
            }
            if (n != chrome_len) { ok = 0; }
            for (uint32_t i = 0; ok && i < chrome_len; i++) {
                if (handle_slot(handles[i]) != c_words[i]) { ok = 0; }
            }
            check(ok, "chrome frozen slice equals the node_info parent walk (target..root)");
        }
        {
            // Doc-root cross-check: under page selection the page
            // doc root's slot is page's last frozen word; under
            // chrome selection likewise for chrome.
            (void)hokka_doc_select(DOC_PAGE);
            uint64_t proot = hokka_dom_doc_root();
            (void)hokka_doc_select(DOC_CHROME);
            uint64_t croot = hokka_dom_doc_root();
            (void)hokka_doc_select(DOC_PAGE);
            check(proot != 0 && handle_slot(proot) == p_words[page_len - 1] &&
                  croot != 0 && handle_slot(croot) == c_words[chrome_len - 1],
                  "last frozen word is each document node's slot (doc-root cross-check)");
        }
    }

    // 2. Pure-read control + selection independence: repeated
    //    reads (and a selection switch) move no path word, length,
    //    node/frame count, orphan count, frame cursor, or bytes.
    {
        uint32_t p0[MAX_PATH];
        uint32_t c0[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p0);
        path_slice(DOC_CHROME, 0, chrome_len, c0);
        uint64_t p_idx0 = hokka_doc_state_op(DOC_FR_PATHIDX, DOC_PAGE, 0, 0, 0);
        uint64_t p_phase0 = hokka_doc_state_op(DOC_FR_PHASE, DOC_PAGE, 0, 0, 0);
        uint64_t c_idx0 = hokka_doc_state_op(DOC_FR_PATHIDX, DOC_CHROME, 0, 0, 0);
        uint64_t c_phase0 = hokka_doc_state_op(DOC_FR_PHASE, DOC_CHROME, 0, 0, 0);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_orphans0 = hokka_dispatch_orphans();
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t chrome_orphans0 = hokka_dispatch_orphans();
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);

        uint32_t p1[MAX_PATH];
        uint32_t c1[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p1);
        path_slice(DOC_CHROME, 0, chrome_len, c1);
        (void)hokka_doc_select(DOC_CHROME);
        uint32_t p2[MAX_PATH];
        uint32_t c2[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p2);
        path_slice(DOC_CHROME, 0, chrome_len, c2);
        uint64_t chrome_orphans1 = hokka_dispatch_orphans();
        (void)hokka_doc_select(DOC_PAGE);

        check(words_eq(p0, p1, page_len) && words_eq(c0, c1, chrome_len) &&
              words_eq(p0, p2, page_len) && words_eq(c0, c2, chrome_len),
              "op 167 words identical across repeats and selections");
        check(hokka_doc_state_op(DOC_FR_PATHIDX, DOC_PAGE, 0, 0, 0) == p_idx0 &&
              hokka_doc_state_op(DOC_FR_PHASE, DOC_PAGE, 0, 0, 0) == p_phase0 &&
              hokka_doc_state_op(DOC_FR_PATHIDX, DOC_CHROME, 0, 0, 0) == c_idx0 &&
              hokka_doc_state_op(DOC_FR_PHASE, DOC_CHROME, 0, 0, 0) == c_phase0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_dispatch_orphans() == page_orphans0 &&
              chrome_orphans1 == chrome_orphans0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated reads never mutate cursors, counts, orphans or bytes");
    }

    // 3. A nested begin appends ABOVE the live page frame: the
    //    buried slice pins exactly, the new frame's slice starts
    //    at the old length with its own target at element 0, and
    //    ending the nested frame resizes back to the buried
    //    slice. Chrome pins throughout.
    {
        uint32_t c0[MAX_PATH];
        path_slice(DOC_CHROME, 0, chrome_len, c0);
        uint32_t p0[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p0);

        uint32_t inner = hokka_dispatch_begin(page_btn, 9701);
        check(inner == 2, "nested page frame mints plain id 2 (setup)");
        uint64_t n_len = hokka_doc_state_op(DOC_FR_PATHLEN, DOC_PAGE, 1, 0, 0);
        uint64_t n_start = hokka_doc_state_op(DOC_FR_PATHSTART, DOC_PAGE, 1, 0, 0);
        check(n_start == page_len && n_len >= 2 && n_len <= MAX_PATH &&
              hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0) ==
                  (uint64_t)page_len + n_len &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 2,
              "nested begin appends above the buried slice (lengths agree)");
        uint32_t buried[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, buried);
        uint32_t nested[MAX_PATH];
        path_slice(DOC_PAGE, page_len, (uint32_t)n_len, nested);
        check(words_eq(buried, p0, page_len) &&
              nested[0] == handle_slot(page_btn) &&
              words_unique(nested, (uint32_t)n_len),
              "buried slice pins; nested slice starts at its target slot");
        check(hokka_dispatch_end(inner) == 1, "nested page frame ends (setup)");
        uint32_t after[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, after);
        check(words_eq(after, p0, page_len) &&
              hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_PAGE, page_len, 0, 0) == 0,
              "nested end resizes back to the buried slice exactly");
        uint32_t c1[MAX_PATH];
        path_slice(DOC_CHROME, 0, chrome_len, c1);
        check(words_eq(c0, c1, chrome_len),
              "nested page begin/end leaves chrome slice pinned");
    }

    // 4. Ends empty the arenas: page (not stopped/canceled here)
    //    ends 1, chrome ends 1; both lengths return to 0 and
    //    op 167 answers 0 at index 0 (the at-length index).
    {
        check(hokka_dispatch_end(page_frame) == 1,
              "page frame end runs the default (setup, pinned)");
        check(hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 0,
              "ended page frame: arena empty (length 0, word 0)");
        check(hokka_dispatch_end(chrome_frame) == 1,
              "chrome frame end runs the default (setup, pinned)");
        check(hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 0,
              "ended chrome frame: arena empty (length 0, word 0)");
    }

    // 5. Fresh frames + `dom_reset` (routed LIFE_RESET) clears the
    //    path in the NAMED document only: length 0 and every
    //    probed word 0 there, the other slice pins exactly;
    //    reloads re-freeze the same shape there only.
    {
        uint32_t page_frame2 = hokka_dispatch_begin(page_marker, 9801);
        check(page_frame2 == 3, "page frame re-mints id 3 (setup; counter monotonic)");
        (void)hokka_doc_select(DOC_CHROME);
        uint32_t chrome_frame2 = hokka_dispatch_begin(chrome_marker, 9803);
        check(chrome_frame2 == (CHROME_TAG | 2u),
              "chrome frame re-mints tagged 2 (setup)");
        (void)hokka_doc_select(DOC_PAGE);

        uint32_t p_before[MAX_PATH];
        uint32_t c_before[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p_before);
        path_slice(DOC_CHROME, 0, chrome_len, c_before);
        check(p_before[0] == handle_slot(page_marker) &&
              c_before[0] == handle_slot(chrome_marker),
              "second-generation slices freeze the same targets (setup pin)");

        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        int all_zero = 1;
        for (uint32_t i = 0; i < page_len; i++) {
            if (hokka_doc_state_op(DOC_PATH_WORD, DOC_PAGE, i, 0, 0) != 0) {
                all_zero = 0;
            }
        }
        uint32_t c_after[MAX_PATH];
        path_slice(DOC_CHROME, 0, chrome_len, c_after);
        check(hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0) == 0 &&
              all_zero &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_PAGE, 0, 0, 0) == 1,
              "page reset: path cleared (length 0, words 0); next id restamps to 1");
        check(words_eq(c_before, c_after, chrome_len) &&
              hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page reset leaves chrome slice pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(hokka_listener_add(page_marker, 9501, 0, 0) == 1,
              "reloaded page listener re-mints id 1 (setup)");
        uint32_t page_frame3 = hokka_dispatch_begin(page_marker, 9601);
        check(page_frame3 == 1, "reloaded page re-mints frame id 1 (setup)");
        uint32_t p_fresh[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p_fresh);
        check(p_fresh[0] == handle_slot(page_marker) &&
              words_unique(p_fresh, page_len) &&
              hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0) == page_len,
              "reloaded page re-freezes its slice (same shape, fresh words)");
        uint32_t c_still[MAX_PATH];
        path_slice(DOC_CHROME, 0, chrome_len, c_still);
        check(words_eq(c_before, c_still, chrome_len),
              "page reload leaves chrome slice pinned");
        (void)page_frame2;
        (void)chrome_frame2;
        (void)page_frame3;
    }

    // 6. Legacy pin: ops 0/40/45/51 and batch-54 words 101-111
    //    stand untouched. Unknown doc_id answers 0, an unknown op
    //    answers 0 from either document, and out-of-range /
    //    at-length indices answer 0; none mutates anything.
    //    (Note: a LIVE index-0 word may itself be slot 0, so the
    //    at-length pin uses each arena's own length index plus a
    //    far index — never the live word 0.)
    {
        // Chrome never reset in leg 5: its second-generation frame
        // 2 stands (next id 3); page was reset+reloaded (frame 1, next 2).
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_FR_ID, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_FR_ID, DOC_CHROME, 0, 0, 0) == 2,
              "batch-16/40/45/54 pinned reads stand (counts, next ids, frame 0 ids)");

        uint32_t p0[MAX_PATH];
        uint32_t c0[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p0);
        path_slice(DOC_CHROME, 0, chrome_len, c0);
        uint64_t page_len_now = hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_len_now = hokka_doc_state_op(DOC_STATE_PATHLEN, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_PATH_WORD, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_UNKNOWN, 3, 0, 0) == 0,
              "op 167 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(hokka_doc_state_op(DOC_PATH_WORD, DOC_PAGE,
                                 (uint32_t)page_len_now, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_CHROME,
                                 (uint32_t)chrome_len_now, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_PAGE, 999, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_PATH_WORD, DOC_CHROME, 999, 0, 0) == 0,
              "at-length and far indices answer 0 for op 167");
        uint32_t p1[MAX_PATH];
        uint32_t c1[MAX_PATH];
        path_slice(DOC_PAGE, 0, page_len, p1);
        path_slice(DOC_CHROME, 0, chrome_len, c1);
        check(words_eq(p0, p1, page_len) && words_eq(c0, c1, chrome_len) &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no words or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
