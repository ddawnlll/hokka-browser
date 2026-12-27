// ============================================================================
// judges/multidoc/storage_lengths_route_doc_test.c — the per-document
//                                          storage lengths (attributes,
//                                          handle slots + free list, text /
//                                          stylesheet buffers, dispatch path,
//                                          doctypes, CSS layers, custom-
//                                          property rows and interned atoms)
//                                          resolve in the named document
//                                          (batch 48)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-47 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token, and batch 47 added the listener/tab/frame counts.
//   Eleven more live collection lengths on `Engine` (core/types.goose)
//   still have NO named-document read — only fragments observable
//   through ops counted in other units (ledger bytes, node count) or
//   through the selection-bound legacy reads:
//   - `Engine.attrs.len` — attribute records ever pushed: parse pushes
//     one per attribute, `set_attr` extends a tail-owning range in
//     place or relocates it to the tail (+count copies, monotonic),
//     `remove_attr` relocates survivors to the tail (old records stay
//     counted). Restamped to 0 by `dom_reset`.
//   - `Engine.slots.len` / `Engine.free_slots.len` — the generational
//     slot table and its free list: `alloc_node` pops a free slot or
//     mints a fresh one; `destroy_node` frees into the list. Slots
//     are observable only through minted handles. Both restamped to
//     0 by `dom_reset`.
//   - `Engine.text_buf.len` — the append-only text arena: parse and
//     attribute writes append; layout may reclaim a trailing slice
//     (resize to `layout_text_base`) and then re-append. Observable
//     only through ledger bytes (a fused figure). Restamped to 0 by
//     `dom_reset` — but NOT through the layout stamps below.
//   - `Engine.css_buf.len` — the append-only stylesheet arena:
//     `<style>` contents and `css_add`/`append_css` append (each plus
//     a trailing newline byte). Observable only through ledger bytes.
//     Restamped to 0 by `dom_reset`.
//   - `Engine.dispatch_path.len` — frozen ancestor slots: grows by
//     the target's ancestor count per `dispatch_begin`, shrinks back
//     on end/abort. Observable only through frame depth (a different
//     unit). Restamped to 0 by `dom_reset`.
//   - `Engine.doctypes.len` — doctype records: one per `<!doctype>`
//     token the tree builder creates. Observable nowhere else.
//     Restamped to 0 by `dom_reset`.
//   - `Engine.css_layers.len` — interned `@layer` names: one per
//     distinct name the stylesheet parser interns (re-interning a
//     known name is free). Observable nowhere else. Restamped to 0
//     by `dom_reset` AND re-cleared by every style recompute
//     (`parse_doc_stylesheet`), which re-interns from the arena.
//   - `Engine.css_var_names.len` / `Engine.css_var_vals.len` — the
//     per-element custom-property rows: appended by the cascade for
//     every collected `--*` declaration that is not an in-range
//     overwrite (names/vals are pushed in lockstep, so the lengths
//     always agree). Observable nowhere else. NOT cleared by
//     `dom_reset` — only re-cleared at the front of every
//     `css_compute_styles`, so a closed document keeps reporting its
//     last cascade's row count.
//   - `Engine.atom_spans.len` — interned attribute/tag/custom names:
//     the 52 well-known seeds plus one per newly interned name
//     (re-interning a known name is free). Observable nowhere else.
//     Restamped to 0 by `dom_reset`, then re-seeded by the next parse.
//   - `Engine.layout_text_base` / `layout_text_end` (SCHOLAR pair) —
//     the layout text-arena reclaim stamps: `layout_document` can
//     cut the arena back to `base` only when the arena still ends
//     exactly at `end`; it then restamps base to the cut length and
//     end to the new tail. Neither field is touched by `dom_reset`,
//     so a closed document keeps reporting its last layout's stamps
//     (stale by construction — pinned here, not repaired).
//   A trusted host composing page+chrome under one selection could
//   learn none of the eleven for the OTHER document: ledger bytes
//   fuse attributes/slots/text into one figure that cannot be split
//   back apart, and switching selection to read the rest disturbs
//   the very composition it polls. The eleven lengths are small
//   integers and ride the batch-16 numeric document-state multiplex
//   as eleven new ops (no new export, no widening of any pinned op,
//   no signature change):
//       op 46 -> the named document's live `attrs.len`
//       op 47 -> the named document's live `slots.len`
//       op 48 -> the named document's live `text_buf.len`
//       op 49 -> the named document's live `css_buf.len`
//       op 50 -> the named document's live `free_slots.len`
//       op 51 -> the named document's live `dispatch_path.len`
//       op 52 -> the named document's live `doctypes.len`
//       op 53 -> the named document's live `css_layers.len`
//       op 54 -> the named document's live `css_var_names.len`
//       op 55 -> the named document's live `css_var_vals.len`
//       op 56 -> the named document's live `atom_spans.len`
//   Ops 46-56 are the next free slots after op 45 FRAME_COUNT
//   (pinned, batch 47); ops 0-45 keep their exact semantics (pinned
//   by the batch-14/16/19/27/43/45/46/47 judges and re-pinned here
//   for ops 0/43/44/45, the batch-14 frame op 0 depth read, and the
//   legacy selection-bound counts). An unknown doc_id answers 0 and
//   an unknown op answers 0; neither mutates either engine (reading
//   a length writes nothing). Unlike `tabs` (batch 47), every one of
//   the eleven is restamped by `dom_reset` EXCEPT the layout stamps
//   below — and the css-var rows and layout stamps are restamped by
//   NO reset, so a closed document reports them stale (pinned).
//
// WHAT
//   Loads disjoint documents side by side (page: a doctype, a layer,
//   a style element and a custom property; chrome: a doctype and a
//   different layer), then requires, from EITHER selection:
//   - ops 46-56 name the requested document: after a full load page
//     stands at doctypes=1/css_layers=1/css_buf>0/text_buf>0/attrs>0/
//     slots>0/atoms>=52 with css_var rows >=1, free_slots=0 and, at
//     rest, dispatch_path=0; chrome stands at doctypes=1/css_layers=1
//     (its own layer) with text_buf/attrs/atoms standing on their
//     own parses, css_var rows 0 (no custom property), free/path 0;
//   - registering listeners/tabs (batch-47 pinned writes) moves no
//     storage length in either document (pure-read control);
//   - a routed `set_attr` with a NEW name on a chrome handle from
//     page selection advances only chrome attrs (+1 exactly: the
//     range owns the tail), text_buf (>0 growth by name+value), and
//     atoms (+0: the routed write looks atoms up, never interns);
//     updating the SAME name in place advances text_buf only (the
//     value is re-appended, the record is not re-pushed); the mirror
//     image from chrome selection advances only page;
//   - a routed `set_text` advances only the NAMED document's
//     text_buf by exactly the text length; attrs/atoms pinned.
//     `set_node_text` unlinks children WITHOUT freeing their slots
//     (script handles survive), so the replacement text node mints
//     a fresh slot (+1, free list pinned) — pinned exactly;
//   - destroying nodes frees slots (+1 free per destroy, slots
//     pinned); creating nodes reuses free slots first (free falls,
//     slots pinned), and only mints a fresh slot past the free list
//     (slots +1); the mirror image moves only the other document;
//   - an in-flight dispatch grows only the TARGET's dispatch_path by
//     the frozen ancestor count (never 0, nested frames accumulate);
//     ends/aborts shrink it back to the outer frame's frozen path,
//     then 0 at rest; a buried poll moves nothing; `abort_to(0)`
//     under the other selection unwinds only the selected engine;
//   - `css_add` (legacy, selection-bound) appends exactly the sheet
//     bytes plus one newline byte to css_buf and moves no other
//     length; a routed css-add text op (batch-16 op 11) does the
//     same in the NAMED document from either selection, mirror
//     image; a routed recompute re-interns layers/vars from the
//     arena (css_layers stands at 1 again, css_var rows re-collected
//     — exact-equality pinned against a pre-recompute snapshot
//     read through the ops themselves is IMPOSSIBLE here, so this
//     leg pins only: layers == 1 and var rows > 0 after recompute,
//     with the other document pinned by its own snapshot);
//   - `dom_reset` (routed LIFE_RESET) restamps attrs/slots/text_buf/
//     css_buf/free_slots/dispatch_path/doctypes/css_layers/atoms to
//     0 in the NAMED document only (atoms=0 after reset, >=52 after
//     reload re-seed), while css_var rows and the layout stamps keep
//     reporting their pre-reset values (stale by construction —
//     pinned); the other document stands fully pinned; reloads
//     re-parse to fresh stamps (mirror image on both documents);
//   - length reads are pure: repeated reads move no length, node
//     count or accounted bytes in either engine;
//   - unknown doc_id / unknown op answer 0 (op 99) and mutate
//     nothing (all eleven lengths, both node counts and both
//     accounted bytes pinned across the refusal);
//   - legacy pin: the batch-47 counts (ops 43/44/45), the batch-14
//     frame op 0 depth read and the selection-bound
//     `hokka_dispatch_depth` stand untouched; no `__hk_*` prim
//     exposes `hokka_doc_state_op` (#19, grep-verified in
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

#define DOC_CHROME_TAG_C 2147483648u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT 0u

// Batch-48 storage lengths: 46 attrs, 47 slots, 48 text_buf, 49 css_buf,
// 50 free_slots, 51 dispatch_path, 52 doctypes, 53 css_layers,
// 54 css_var_names, 55 css_var_vals, 56 atom_spans.
#define DOC_STATE_ATTR_COUNT       46u
#define DOC_STATE_SLOT_COUNT       47u
#define DOC_STATE_TEXT_BYTES       48u
#define DOC_STATE_CSS_BYTES        49u
#define DOC_STATE_FREE_SLOT_COUNT  50u
#define DOC_STATE_PATH_COUNT       51u
#define DOC_STATE_DOCTYPE_COUNT    52u
#define DOC_STATE_CSS_LAYER_COUNT  53u
#define DOC_STATE_CSS_VAR_NAMES    54u
#define DOC_STATE_CSS_VAR_VALS     55u
#define DOC_STATE_ATOM_COUNT       56u

// Batch-47 collection counts re-pinned here (legacy pin leg).
#define DOC_STATE_LISTENER_COUNT 43u
#define DOC_STATE_TAB_COUNT      44u
#define DOC_STATE_FRAME_COUNT    45u

// Batch-14 frame op re-pinned here: 0 depth.
#define FRAME_OP_DEPTH 0u

// Batch-16 routed css-add text op (pinned write): appends without restyling.
#define DOC_TEXT_CSS_ADD 11u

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

// The eleven storage lengths of one document, read through ops 46-56.
typedef struct {
    uint64_t attrs;
    uint64_t slots;
    uint64_t text_bytes;
    uint64_t css_bytes;
    uint64_t free_slots;
    uint64_t path;
    uint64_t doctypes;
    uint64_t css_layers;
    uint64_t css_var_names;
    uint64_t css_var_vals;
    uint64_t atoms;
} StorageLengths;

// Reads all eleven storage lengths of `doc_id` through ops 46-56.
static StorageLengths lengths_of(uint32_t doc_id) {
    StorageLengths lengths;
    lengths.attrs = hokka_doc_state_op(DOC_STATE_ATTR_COUNT, doc_id, 0, 0, 0);
    lengths.slots = hokka_doc_state_op(DOC_STATE_SLOT_COUNT, doc_id, 0, 0, 0);
    lengths.text_bytes = hokka_doc_state_op(DOC_STATE_TEXT_BYTES, doc_id, 0, 0, 0);
    lengths.css_bytes = hokka_doc_state_op(DOC_STATE_CSS_BYTES, doc_id, 0, 0, 0);
    lengths.free_slots = hokka_doc_state_op(DOC_STATE_FREE_SLOT_COUNT, doc_id, 0, 0, 0);
    lengths.path = hokka_doc_state_op(DOC_STATE_PATH_COUNT, doc_id, 0, 0, 0);
    lengths.doctypes = hokka_doc_state_op(DOC_STATE_DOCTYPE_COUNT, doc_id, 0, 0, 0);
    lengths.css_layers = hokka_doc_state_op(DOC_STATE_CSS_LAYER_COUNT, doc_id, 0, 0, 0);
    lengths.css_var_names = hokka_doc_state_op(DOC_STATE_CSS_VAR_NAMES, doc_id, 0, 0, 0);
    lengths.css_var_vals = hokka_doc_state_op(DOC_STATE_CSS_VAR_VALS, doc_id, 0, 0, 0);
    lengths.atoms = hokka_doc_state_op(DOC_STATE_ATOM_COUNT, doc_id, 0, 0, 0);
    return lengths;
}

// True when two length snapshots are field-equal.
static int lengths_eq(StorageLengths a, StorageLengths b) {
    return a.attrs == b.attrs && a.slots == b.slots &&
           a.text_bytes == b.text_bytes && a.css_bytes == b.css_bytes &&
           a.free_slots == b.free_slots && a.path == b.path &&
           a.doctypes == b.doctypes && a.css_layers == b.css_layers &&
           a.css_var_names == b.css_var_names && a.css_var_vals == b.css_var_vals &&
           a.atoms == b.atoms;
}

// Disjoint fixtures: page carries one doctype, one @layer block and one
// custom property; chrome carries one doctype, one (different) @layer
// block and no custom property.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-storage</title><style>"
    ":root{--accent:rgb(1,2,3)}"
    "@layer page-layer{p{color:red}}"
    "</style></head><body>"
    "<p id=marker>PageMarker words here</p>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-storage</title><style>"
    "@layer chrome-layer{p{color:blue}}"
    "</style></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, page_marker = 0, chrome_btn = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). After a full load neither engine
    //    has destroyed a node (free list empty) or begun a dispatch
    //    (path empty); page carries its custom property, chrome does
    //    not. Read ops 46-56 back from page selection; the legacy
    //    depth reads agree at rest (pinned).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0, "page targets resolve (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome #chromebtn resolves (setup)");
        check(page_btn != 0 && chrome_btn != 0 && page_btn != chrome_btn,
              "page/chrome handles are distinct (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths page = lengths_of(DOC_PAGE);
        StorageLengths chrome = lengths_of(DOC_CHROME);
        check(page.doctypes == 1 && page.css_layers == 1 && page.css_bytes > 0 &&
              page.text_bytes > 0 && page.attrs > 0 && page.slots > 0 &&
              page.css_var_names >= 1 && page.css_var_vals == page.css_var_names &&
              page.free_slots == 0 && page.path == 0 && page.atoms >= 52,
              "page storage stands at doctypes=1/layers=1/vars>=1/free=path=0/atoms>=52 after load");
        check(chrome.doctypes == 1 && chrome.css_layers == 1 && chrome.css_bytes > 0 &&
              chrome.text_bytes > 0 && chrome.attrs > 0 && chrome.slots > 0 &&
              chrome.css_var_names == 0 && chrome.css_var_vals == 0 &&
              chrome.free_slots == 0 && chrome.path == 0 && chrome.atoms >= 52,
              "chrome storage stands at doctypes=1/layers=1/vars=0/free=path=0/atoms>=52 after load");
        check(hokka_dispatch_depth() == 0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEPTH, 0, 0) == 0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEPTH, DOC_CHROME_TAG_C, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FRAME_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FRAME_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "legacy and batch-47 depth reads stand at 0 at rest (pinned)");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
    }

    // 2. Pure-read control: registering listeners/tabs (batch-47
    //    pinned writes) moves NO storage length in either document.
    {
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths page0 = lengths_of(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        check(hokka_listener_add(chrome_btn, 9203, 0, 0) != 0,
              "routed chrome listener registered from page selection (setup)");
        check(hokka_doc_state_op(10, DOC_PAGE, 0, 0, 777) == 1,
              "routed page tab minted from page selection (setup)");
        check(lengths_eq(lengths_of(DOC_PAGE), page0) &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0),
              "listener/tab pins move no storage length in either document");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. Routed attribute writes advance only the NAMED document's
    //    attrs/text_buf by their exact deltas; atoms never move
    //    (the routed write looks atoms up, it does not intern).
    //    A new name on a tail-owning range pushes exactly +1 record;
    //    updating the same name in place pushes none. The name and
    //    value bytes land in text_buf (growth > 0, not pinned equal
    //    because `set_attr` appends the value first, then the name
    //    only on the new-record path). The PAGE leg below pins the
    //    relocation case: #marker does NOT own the attrs tail (the
    //    #pagebtn id record follows it), so `set_attr` copies its
    //    existing records to the tail (+1 copy) and pushes the new
    //    record (+1) — exactly +2, monotonic.
    {
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths page0 = lengths_of(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        check(hokka_dom_set_attr(chrome_btn, slice_of("data-batch48"),
                                 slice_of("cv")) == 1,
              "routed chrome set_attr (new name) from page selection (setup)");
        StorageLengths chrome1 = lengths_of(DOC_CHROME);
        check(chrome1.attrs == chrome0.attrs + 1 &&
              chrome1.text_bytes > chrome0.text_bytes &&
              chrome1.slots == chrome0.slots && chrome1.atoms == chrome0.atoms &&
              lengths_eq(lengths_of(DOC_PAGE), page0),
              "chrome new-name set_attr: chrome attrs +1, text grows, atoms/slots pinned; page pinned");
        check(hokka_dom_set_attr(chrome_btn, slice_of("data-batch48"),
                                 slice_of("cv2")) == 1,
              "routed chrome set_attr (same name) from page selection (setup)");
        StorageLengths chrome2 = lengths_of(DOC_CHROME);
        check(chrome2.attrs == chrome1.attrs &&
              chrome2.text_bytes > chrome1.text_bytes &&
              chrome2.atoms == chrome0.atoms &&
              lengths_eq(lengths_of(DOC_PAGE), page0),
              "chrome same-name set_attr: no new record; text grows only; page pinned");

        (void)hokka_doc_select(DOC_CHROME);
        StorageLengths chrome20 = lengths_of(DOC_CHROME);
        StorageLengths page20 = lengths_of(DOC_PAGE);
        check(hokka_dom_set_attr(page_marker, slice_of("data-batch48p"),
                                 slice_of("pv")) == 1,
              "routed page set_attr (new name) from chrome selection (setup)");
        StorageLengths page21 = lengths_of(DOC_PAGE);
        check(page21.attrs == page20.attrs + 2 &&
              page21.text_bytes > page20.text_bytes &&
              page21.atoms == page20.atoms &&
              lengths_eq(lengths_of(DOC_CHROME), chrome20),
              "page new-name set_attr: relocation +2 attrs (1 copy + 1 new), text grows, atoms pinned; chrome pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Routed text writes advance only the NAMED document's
    //    text_buf, by exactly the text length; attrs/atoms pinned.
    //    `set_node_text` UNLINKS children without freeing their
    //    slots (script references survive by design — unlike
    //    destroy), so the replacement text node mints a FRESH slot:
    //    slots +1 exactly, free list pinned. (If a child were later
    //    destroyed the slot would free then; this leg pins the
    //    unlink-without-free semantics.)
    {
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths page0 = lengths_of(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        check(hokka_dom_set_text(chrome_btn, slice_of("batch48-text")) == 1,
              "routed chrome set_text from page selection (setup)");
        StorageLengths chrome1 = lengths_of(DOC_CHROME);
        check(chrome1.text_bytes == chrome0.text_bytes + strlen("batch48-text") &&
              chrome1.attrs == chrome0.attrs && chrome1.slots == chrome0.slots + 1 &&
              chrome1.free_slots == chrome0.free_slots &&
              chrome1.atoms == chrome0.atoms &&
              lengths_eq(lengths_of(DOC_PAGE), page0),
              "chrome set_text: text_buf +len, fresh slot +1 (unlink-without-free), free/attrs/atoms pinned; page pinned");

        (void)hokka_doc_select(DOC_CHROME);
        StorageLengths chrome10 = lengths_of(DOC_CHROME);
        StorageLengths page10 = lengths_of(DOC_PAGE);
        check(hokka_dom_set_text(page_marker, slice_of("batch48-ptext")) == 1,
              "routed page set_text from chrome selection (setup)");
        StorageLengths page11 = lengths_of(DOC_PAGE);
        check(page11.text_bytes == page10.text_bytes + strlen("batch48-ptext") &&
              page11.attrs == page10.attrs && page11.slots == page10.slots + 1 &&
              page11.free_slots == page10.free_slots &&
              page11.atoms == page10.atoms &&
              lengths_eq(lengths_of(DOC_CHROME), chrome10),
              "page set_text: text_buf +len, fresh slot +1, free/attrs/atoms pinned; chrome pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Slot lifecycle: routed destroy frees (+1 free, slots pinned);
    //    routed create reuses the free slot (free -1, slots pinned)
    //    before minting fresh ones (slots +1). Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        check(hokka_dom_destroy(chrome_btn) == 1,
              "routed chrome destroy from page selection (setup)");
        StorageLengths chrome1 = lengths_of(DOC_CHROME);
        check(chrome1.free_slots == chrome0.free_slots + 1 &&
              chrome1.slots == chrome0.slots,
              "chrome destroy: free +1, slots pinned");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0 &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "chrome target re-resolved after reload (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths chrome2 = lengths_of(DOC_CHROME);
        check(chrome2.free_slots == 0 && chrome2.doctypes == 1,
              "reloaded chrome stands free=0/doctypes=1 (fresh stamp)");
        check(chrome2.slots == chrome0.slots - 1,
              "chrome reload re-mints slots to its parsed count (fresh document; chrome0 includes the leg-4 set_text slot)");

        // Destroy two page nodes, then create: first create reuses a
        // free slot, second create mints fresh only if the free list
        // is exhausted. Page targets: page_btn (element) then a fresh
        // element under the root.
        uint64_t page_root = hokka_dom_doc_query(2, DOC_PAGE, slice_of(""), 0);
        check(page_root != 0, "page root resolves via doc_query op 2 (setup)");
        StorageLengths page0 = lengths_of(DOC_PAGE);
        check(hokka_dom_destroy(page_btn) == 1,
              "routed page destroy (setup)");
        StorageLengths page1 = lengths_of(DOC_PAGE);
        check(page1.free_slots == page0.free_slots + 1 && page1.slots == page0.slots,
              "page destroy: free +1, slots pinned");
        uint64_t made1 = hokka_dom_create_element(page_root, 9 /* TAG_DIV */);
        check(made1 != 0 && hokka_dom_node_doc_id(made1) == DOC_PAGE,
              "page create_element under root (setup)");
        StorageLengths page2 = lengths_of(DOC_PAGE);
        check(page2.free_slots == page1.free_slots - 1 && page2.slots == page1.slots,
              "page create reuses free slot: free -1, slots pinned");
        uint64_t made2 = hokka_dom_create_element(page_root, 9 /* TAG_DIV */);
        check(made2 != 0, "second page create_element (setup)");
        StorageLengths page3 = lengths_of(DOC_PAGE);
        check(page3.slots == page2.slots + 1 && page3.free_slots == page2.free_slots,
              "second create past free list mints fresh slot: slots +1, free pinned");
        (void)made1;
        (void)made2;
    }

    // 6. Dispatch path: a routed begin grows only the TARGET's
    //    dispatch_path (frozen ancestors, > 0); nesting accumulates;
    //    ends pop back; a buried poll moves nothing; abort_to(0)
    //    under the other selection unwinds only the selected engine.
    //    Legacy depth reads agree under their own selection throughout.
    {
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths page0 = lengths_of(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        uint32_t c_outer = hokka_dispatch_begin(chrome_btn, 9203);
        check(c_outer != 0, "routed chrome frame begun from page selection (setup)");
        StorageLengths chrome1 = lengths_of(DOC_CHROME);
        check(chrome1.path > chrome0.path && chrome0.path == 0 &&
              chrome1.free_slots == chrome0.free_slots &&
              chrome1.attrs == chrome0.attrs && chrome1.text_bytes == chrome0.text_bytes &&
              lengths_eq(lengths_of(DOC_PAGE), page0),
              "chrome begin: chrome path grows (>0); page pinned");
        uint64_t outer_path = chrome1.path;
        uint32_t c_inner = hokka_dispatch_begin(chrome_btn, 9203);
        check(c_inner != 0 && c_inner != c_outer &&
              lengths_of(DOC_CHROME).path == outer_path * 2,
              "nested chrome begin doubles chrome path (same target depth)");
        check(hokka_dispatch_next(c_outer) == 0 &&
              lengths_of(DOC_CHROME).path == outer_path * 2,
              "buried next poll moves no path (pinned protocol error)");
        check(hokka_dispatch_end(c_inner) == 1 &&
              lengths_of(DOC_CHROME).path == outer_path,
              "inner end pops dispatch path back to outer frame");
        check(hokka_dispatch_end(c_outer) == 1 &&
              lengths_of(DOC_CHROME).path == 0,
              "both chrome frames end; chrome path back to 0 (rest)");
        (void)hokka_doc_select(DOC_CHROME);
        hokka_dispatch_abort_to(0);
        check(lengths_of(DOC_CHROME).path == 0 &&
              lengths_eq(lengths_of(DOC_PAGE), page0),
              "abort_to(0) under chrome selection leaves page path pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Stylesheet arena: legacy css_add (selection-bound) appends
    //    exactly sheet bytes + 1 newline byte to the SELECTED
    //    document only; a routed css-add text op (batch-16 op 11)
    //    appends exactly the same in the NAMED document from either
    //    selection. A routed recompute re-interns one layer and
    //    re-collects the custom property (layers back to 1, vars > 0)
    //    while the other document stands pinned.
    {
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths page0 = lengths_of(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        hokka_css_add(slice_of("p{margin:0}"));
        StorageLengths page1 = lengths_of(DOC_PAGE);
        check(page1.css_bytes == page0.css_bytes + strlen("p{margin:0}") + 1 &&
              page1.attrs == page0.attrs && page1.text_bytes == page0.text_bytes &&
              page1.atoms == page0.atoms &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0),
              "legacy page css_add: css_buf += sheet+1 newline; chrome pinned");

        (void)hokka_doc_select(DOC_PAGE);
        int64_t len = 0;
        StorageLengths chrome10 = lengths_of(DOC_CHROME);
        (void)hokka_doc_state_op_text(DOC_TEXT_CSS_ADD, DOC_CHROME, 0,
                                      slice_of("p{padding:0}"), &len);
        StorageLengths chrome11 = lengths_of(DOC_CHROME);
        check(chrome11.css_bytes == chrome10.css_bytes + strlen("p{padding:0}") + 1 &&
              chrome11.text_bytes == chrome10.text_bytes &&
              chrome11.attrs == chrome10.attrs,
              "routed chrome css_add from page selection: css_buf += sheet+1 newline");
        check(lengths_eq(lengths_of(DOC_PAGE), page1),
              "routed chrome css_add leaves page lengths pinned");

        // Routed recompute triples: chrome re-interns its single layer
        // and re-collects no vars; page re-interns its layer and its
        // custom property. Other document pinned by its snapshot.
        StorageLengths page20 = lengths_of(DOC_PAGE);
        (void)hokka_doc_state_op(29, DOC_CHROME, 800000, 0, 0);
        StorageLengths chrome20 = lengths_of(DOC_CHROME);
        StorageLengths page21 = lengths_of(DOC_PAGE);
        check(chrome20.css_layers == 1 && chrome20.css_var_names == 0 &&
              chrome20.css_var_vals == 0,
              "routed chrome recompute: layers re-interned to 1, vars stand 0 (no custom property)");
        check(lengths_eq(page21, page20),
              "routed chrome recompute leaves page lengths pinned");
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths chrome30 = lengths_of(DOC_CHROME);
        (void)hokka_doc_state_op(29, DOC_PAGE, 800000, 0, 0);
        StorageLengths page30 = lengths_of(DOC_PAGE);
        check(page30.css_layers == 1 && page30.css_var_names >= 1 &&
              page30.css_var_vals == page30.css_var_names,
              "routed page recompute: layers re-interned to 1, custom property re-collected");
        check(lengths_eq(lengths_of(DOC_CHROME), chrome30),
              "routed page recompute leaves chrome lengths pinned");
    }

    // 8. Length reads are pure: repeated reads move no length, node
    //    count or accounted bytes in either engine.
    {
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths page0 = lengths_of(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)lengths_of(DOC_PAGE);
        (void)lengths_of(DOC_CHROME);
        check(lengths_eq(lengths_of(DOC_PAGE), page0) &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated length reads never mutate lengths, nodes or bytes");
    }

    // 9. `dom_reset` restamps ten of the eleven to 0 in the NAMED
    //    document only — attrs/slots/text/css/free/path/doctypes/
    //    layers/atoms — while the css-var rows keep reporting their
    //    pre-reset cascade (never cleared by reset; re-cleared only
    //    inside css_compute_styles). Atoms re-seed on reload
    //    (>= 52). Mirror image on the other document.
    {
        (void)hokka_doc_select(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        StorageLengths page_pre = lengths_of(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        StorageLengths page_post = lengths_of(DOC_PAGE);
        check(page_post.attrs == 0 && page_post.slots == 0 &&
              page_post.text_bytes == 0 && page_post.css_bytes == 0 &&
              page_post.free_slots == 0 && page_post.path == 0 &&
              page_post.doctypes == 0 && page_post.css_layers == 0 &&
              page_post.atoms == 0,
              "page reset restamps 9 storage lengths to 0 (attrs..atoms)");
        check(page_post.css_var_names == page_pre.css_var_names &&
              page_post.css_var_vals == page_pre.css_var_vals,
              "page reset leaves css-var rows standing (stale by construction, pinned)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(lengths_eq(lengths_of(DOC_CHROME), chrome0),
              "page reset leaves chrome lengths fully pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0, "page targets re-resolve after reload (setup)");
        StorageLengths page_re = lengths_of(DOC_PAGE);
        check(page_re.doctypes == 1 && page_re.css_layers == 1 &&
              page_re.text_bytes > 0 && page_re.attrs > 0 &&
              page_re.atoms >= 52 && page_re.css_var_names >= 1,
              "reloaded page re-parses to fresh storage stamps");
        (void)hokka_doc_select(DOC_PAGE);
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        StorageLengths page0 = lengths_of(DOC_PAGE);
        StorageLengths chrome_pre = lengths_of(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        StorageLengths chrome_post = lengths_of(DOC_CHROME);
        check(chrome_post.attrs == 0 && chrome_post.slots == 0 &&
              chrome_post.text_bytes == 0 && chrome_post.css_bytes == 0 &&
              chrome_post.free_slots == 0 && chrome_post.path == 0 &&
              chrome_post.doctypes == 0 && chrome_post.css_layers == 0 &&
              chrome_post.atoms == 0,
              "chrome reset restamps 9 storage lengths to 0 (attrs..atoms)");
        check(chrome_post.css_var_names == chrome_pre.css_var_names &&
              chrome_post.css_var_vals == chrome_pre.css_var_vals &&
              chrome_post.css_var_names == 0,
              "chrome reset leaves css-var rows standing at their (zero) pre-reset value");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome target re-resolves after reload (setup)");
        StorageLengths chrome_re = lengths_of(DOC_CHROME);
        check(chrome_re.doctypes == 1 && chrome_re.css_layers == 1 &&
              chrome_re.atoms >= 52 && chrome_re.css_var_names == 0,
              "reloaded chrome re-parses to fresh storage stamps");
        check(lengths_eq(lengths_of(DOC_PAGE), page0),
              "chrome reset/reload leaves page lengths fully pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 10. Legacy pin: the batch-47 counts (ops 43/44/45) and the
    //     batch-14 frame op 0 depth read stand untouched. Unknown
    //     doc_id answers 0 for all eleven length ops and an unknown
    //     op answers 0 from either document; neither mutates
    //     anything (all eleven lengths, both node counts and both
    //     accounted bytes pinned across the refusal).
    {
        check(hokka_doc_state_op(DOC_STATE_LISTENER_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TAB_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FRAME_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEPTH, 0, 0) == 0 &&
              hokka_dispatch_depth() == 0,
              "batch-47 counts and batch-14 frame depth stand (pinned)");

        StorageLengths page0 = lengths_of(DOC_PAGE);
        StorageLengths chrome0 = lengths_of(DOC_CHROME);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_ATTR_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SLOT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FREE_SLOT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_PATH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_DOCTYPE_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CSS_LAYER_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CSS_VAR_NAMES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CSS_VAR_VALS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_ATOM_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 46-56 with unknown doc_id answer 0");
        check(hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(lengths_eq(lengths_of(DOC_PAGE), page0) &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op length reads mutate no lengths, nodes or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
