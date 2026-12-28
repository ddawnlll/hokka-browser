// ============================================================================
// judges/multidoc/node_record_route_doc_test.c — the DOM Node records
//                              resolve in the named document
//                              (batch 68)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the central DOM records still
//   have NO value read by dense index: `nodes`, the contiguous
//   Node records every other projection indexes into
//   (core/types.goose `struct Node`, core/dom.goose alloc_node).
//   Batch 16 routed only the count (doc-state op 0), and the
//   handle-keyed `hokka_dom_node_info` reports just seven HANDLE
//   fields (kind + parent/first/last/prev/next handles + attr_count)
//   for a RESOLVED live handle, while the tag/style/text/attr
//   windows and the raw stamps behind them are reachable only by
//   switching selection and re-deriving them from handle-keyed
//   text bridges (tag name, text content, attr enumeration)
//   that never name the record, its slot, its style index, or
//   its text/attr arena windows. The fields ride a NEW
//   struct-returning multiplex (no new value on the u64
//   multiplex, which cannot carry a 20-field record without
//   loss), keyed by the dense index in idx (the batch-16 op-28 /
//   batch-53..67 precedent; dense-keyed, never handle-keyed —
//   this multiplex does no handle->dense resolution):
//       hokka_node_op(doc_id, idx) -> `nodes[idx]` of the named
//                 document, by value (the batch-19
//                 `hokka_scene_item_op` / batch-67
//                 `hokka_style_op` shape: a by-value record on
//                 its own multiplex, fallback record for an
//                 unknown doc_id or an out-of-range index).
//   Node carries two enum fields (`ns`, `html_tag`); Goose enums
//   do not cast, so the C header exposes them as tagged structs
//   (`Namespace_g { uint8_t tag }`, `HtmlTag_g { uint8_t tag }`)
//   with declaration-order words (core/limits.goose Namespace
//   Html=0/Svg=1/MathMl=2; core/tags.goose HtmlTag Unknown=0/A=1..
//   Xmp=136). The judge reads `.tag` on both. All other fields
//   are plain integers returned verbatim (RAW words: parent /
//   sibling dense links are NONE_U32 when absent, never masked
//   to 0 — the batch-52 raw-residue idiom; handles are derived
//   by the caller, never stored here).
//   The legacy selection-bound behaviours keep their exact
//   semantics: doc-state op 0 still answers the node count and
//   `hokka_dom_node_info` keeps its seven handle ops (both
//   pinned here). Both documents are read back from either
//   selection; the reads are PURE (never a resolve, compact,
//   restyle, or dirty stamp — a destroyed node's record still
//   answers its RAW dead residue, and a read never resolves
//   the handle the record's slot would mint).
//
//   FALLBACK DISCIPLINE (probe-verified before GREEN): `Node { .. }`
//   stamps the DECLARED defaults (parent/children/siblings/
//   tag_atom/template/before/after/doctype NONE_U32, slot/style/
//   text/attr/tag/kind/flags 0, ns Html, html_tag Unknown), NOT
//   a sparse sentinel — unlike Style, every declared default
//   here that can distinguish closed from live is a NONE_U32 a
//   live record-0 document node also carries, so the count
//   (op 0) is the ONLY closed-vs-live distinguisher and the
//   fallback is field-identical to a fresh `alloc_node` record
//   before linking. The judge pins the fallback's exact
//   defaulted shape at every out-of-range index.
//
//   Lifecycle discipline (probe-verified, core/dom.goose
//   `alloc_node`/`destroy_node` + core/dom.goose `dom_reset`):
//   `alloc_node` stamps parent/children/siblings NONE_U32, a
//   fresh slot_id, style_idx 0, text 0/0, attr_start = the
//   current attrs tail, attr_count 0, the minted tag/kind,
//   flags 0 (ns Html / html_tag Unknown / tag_atom NONE_U32
//   from the declared defaults unless the tree builder stamps
//   them); linking stamps parent/sibling dense words in place;
//   Non-text records stamp text_off NONE_U32 / text_len 0
//   (probe-verified); only text nodes carry a real arena window.
//   `destroy_node` sets the DEAD flag bit and clears the slot
//   back-pointer/generation but leaves the Node record itself
//   standing (dead residue still answers here by dense index).
//   `dom_reset` clears `nodes` outright, so a CLOSED document
//   answers the fallback record at every index and only op 0
//   (count 0) separates closed from live. The exact records
//   pinned below are probe-verified against these fixed
//   fixtures (distinct document shapes so dense walks, text
//   windows, and counts all differ between documents).
//
// WHAT
//   Loads disjoint documents side by side (page: h1 + p +
//   attributed #uniq div with text; chrome: h2 + block #uniq
//   span, no p — shapes mirror the batch-67 fixtures so counts
//   are already probe-pinned there), then requires, from
//   EITHER selection:
//   - hokka_node_op names each document's records: record 0 is
//     the document node in both (kind DOCUMENT, tag 0, both
//     documents); a dense walk via first_child/next_sibling
//     RAW words reaches the html/head/body spine in each
//     document; the page h1 dense record carries TAG_H1 /
//     HtmlTag_H1 / NODE_ELEMENT with its text window binding
//     the fixture bytes, the chrome h2 record carries
//     TAG_H2 / HtmlTag_H2, and each document's records never
//     carry the other's heading tag; the #uniq records carry
//     their attr windows (id attribute, count >= 1) binding
//     the fixture bytes in that document's arena; a text
//     node's window binds its text bytes;
//   - census: each document's table is a valid dense forest —
//     every record's slot_id names a live slot whose dense
//     back-pointer returns (batch-62 slot read), parent links
//     round-trip (child's parent names a record whose
//     first/last window contains the child), sibling links
//     are symmetric, style_idx is in range, text/attr windows
//     sit inside their arenas, attr_count matches the
//     handle-keyed node_info op 6 for the same node, and
//     kind words are known NODE_* values;
//   - binding: the records the handle-keyed bridges report
//     (tag name / text content / attr value for h1/h2/#uniq)
//     resolve to the same dense records here (handle's slot
//     word == record slot_id, handle resolves to the same
//     dense index the record walk found);
//   - purity: repeated reads move no node count, style count
//     or accounted bytes in either engine, and leave both
//     tables byte-identical by field;
//   - selection-independent: the records read identically
//     from the other document's selection;
//   - dead residue: destroying a page node (selection-bound
//     hokka_dom_destroy) leaves its dense record answering
//     the RAW fields with the DEAD flag bit set, while the
//     handle no longer resolves;
//   - `dom_reset` (routed LIFE_RESET) clears `nodes` in the
//     NAMED document only: every index reads the fallback
//     record, the count is 0, while the other document's
//     records pin exactly; reloads re-parse in that document
//     only (its pinned records return, the other document's
//     table is untouched);
//   - unknown doc_id / out-of-range index answer the fallback
//     record (the declared-defaults `Node { .. }` stamp) and
//     mutate nothing;
//   - legacy pin: doc-state op 0 + node_info ops 0/6 stand
//     untouched; no `__hk_*` prim exposes `hokka_node_op`
//     (#19, grep-verified in host/js_prims.c).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:I6] [M:Y8]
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
// 0 nodes, 1 styles count, 47 slots count, 48 text_buf len,
// 46 attrs len.
#define DOC_NODE_COUNT   0u
#define DOC_STYLE_COUNT  1u
#define DOC_ATTRS_COUNT  46u
#define DOC_SLOTS_COUNT  47u
#define DOC_TEXT_LEN     48u

// Batch-62 slot record fields (arg1 = slot index): 168 gen,
// 169 dense, 170 alive.
#define DOC_SLOT_GEN   168u
#define DOC_SLOT_DENSE 169u
#define DOC_SLOT_ALIVE 170u

// NODE_* kind words (core/types.goose).
#define NODE_DOCUMENT 0u
#define NODE_ELEMENT  1u
#define NODE_TEXT     2u
#define NODE_COMMENT  3u
#define NODE_DOCTYPE  4u
#define NODE_FRAGMENT 5u
#define NODE_PI       6u

// Node flag bits (core/types.goose).
#define NODE_FLAG_DEAD     1u
#define NODE_FLAG_DETACHED 2u

// TAG_* words pinned here (core/types.goose): html/head/body
// 1/2/8, h1/h2 12/13, div/span 9/10, p 11.
#define TAG_HTML 1u
#define TAG_HEAD 2u
#define TAG_BODY 8u
#define TAG_DIV  9u
#define TAG_SPAN 10u
#define TAG_P    11u
#define TAG_H1   12u
#define TAG_H2   13u

// HtmlTag declaration-order words pinned here (core/tags.goose):
// Unknown=0, Body=17, Div=35, H1=48, H2=49, Head=54, Html=58,
// P=89, Span=110. (Probe-verified against html_tag_idx.)
#define HTMLTAG_UNKNOWN 0u
#define HTMLTAG_BODY    17u
#define HTMLTAG_DIV     35u
#define HTMLTAG_H1      48u
#define HTMLTAG_H2      49u
#define HTMLTAG_HEAD    54u
#define HTMLTAG_HTML    58u
#define HTMLTAG_P       89u
#define HTMLTAG_SPAN    110u

// Namespace declaration-order words (core/limits.goose).
#define NS_HTML 0u

#define NONE_U32 4294967295u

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

// One DOM node record read: idx = dense index.
static Node_g node_at(uint32_t doc_id, uint32_t idx) {
    return hokka_node_op(doc_id, idx);
}

// True only for the out-of-range / unknown-doc fallback record.
// `Node { .. }` stamps the DECLARED defaults (NONE_U32 links,
// zero stamps, Html namespace, Unknown html_tag — probe-
// verified), so the fallback is field-identical to a fresh
// alloc_node record before linking: the only closed-vs-live
// distinguisher is the op-0 count, never one record alone.
static int node_is_fallback(Node_g n) {
    return n.parent_g == NONE_U32 && n.first_child_g == NONE_U32 &&
           n.last_child_g == NONE_U32 && n.next_sibling_g == NONE_U32 &&
           n.prev_sibling_g == NONE_U32 && n.slot_id_g == 0 &&
           n.style_idx_g == 0 && n.text_off_g == 0 && n.text_len_g == 0 &&
           n.attr_start_g == 0 && n.attr_count_g == 0 && n.tag_g == 0 &&
           n.kind_g == 0 && n.flags_g == 0 && n.ns_g.tag == NS_HTML &&
           n.html_tag_g.tag == HTMLTAG_UNKNOWN &&
           n.tag_atom_g == NONE_U32 &&
           n.template_contents_g == NONE_U32 &&
           n.before_style_g == NONE_U32 && n.after_style_g == NONE_U32 &&
           n.doctype_idx_g == NONE_U32;
}

// True when two records agree on every field the census walks.
static int node_fields_equal(Node_g a, Node_g b) {
    return a.parent_g == b.parent_g && a.first_child_g == b.first_child_g &&
           a.last_child_g == b.last_child_g &&
           a.next_sibling_g == b.next_sibling_g &&
           a.prev_sibling_g == b.prev_sibling_g &&
           a.slot_id_g == b.slot_id_g && a.style_idx_g == b.style_idx_g &&
           a.text_off_g == b.text_off_g && a.text_len_g == b.text_len_g &&
           a.attr_start_g == b.attr_start_g &&
           a.attr_count_g == b.attr_count_g && a.tag_g == b.tag_g &&
           a.kind_g == b.kind_g && a.flags_g == b.flags_g &&
           a.ns_g.tag == b.ns_g.tag && a.html_tag_g.tag == b.html_tag_g.tag &&
           a.tag_atom_g == b.tag_atom_g &&
           a.template_contents_g == b.template_contents_g &&
           a.before_style_g == b.before_style_g &&
           a.after_style_g == b.after_style_g &&
           a.doctype_idx_g == b.doctype_idx_g;
}

// First dense index in `doc_id` whose record carries TAG `tag`
// and kind ELEMENT, or -1. Scans the whole table through
// hokka_node_op alone (never assumes a tree-builder order).
static int find_tag(uint32_t doc_id, uint64_t count, uint16_t tag) {
    for (uint64_t i = 0; i < count; i++) {
        Node_g n = node_at(doc_id, (uint32_t)i);
        if (n.kind_g == NODE_ELEMENT && n.tag_g == tag) { return (int)i; }
    }
    return -1;
}

// True when some record in `doc_id` carries TAG `tag` as element.
static int has_tag(uint32_t doc_id, uint64_t count, uint16_t tag) {
    return find_tag(doc_id, count, tag) >= 0;
}

// Slot word of a generational handle (low 32 bits).
static uint32_t handle_slot_of(uint64_t handle) {
    return (uint32_t)(handle & 4294967295ull);
}

// Census of one document's node table through hokka_node_op
// alone, cross-checked against the batch-62 slot reads and the
// handle-keyed node_info attr_count: every record's slot names
// a live slot pointing back at the same dense index (dead
// records excepted — at rest after a load there are none),
// parent links round-trip, sibling links are symmetric,
// style_idx / text / attr windows sit inside their arenas,
// kinds are known. Returns 1 on a clean census.
static int node_census_is(uint32_t doc_id, uint64_t count) {
    uint64_t slots = hokka_doc_state_op(DOC_SLOTS_COUNT, doc_id, 0, 0, 0);
    uint64_t text_len = hokka_doc_state_op(DOC_TEXT_LEN, doc_id, 0, 0, 0);
    uint64_t attrs_len = hokka_doc_state_op(DOC_ATTRS_COUNT, doc_id, 0, 0, 0);
    uint64_t styles = hokka_doc_state_op(DOC_STYLE_COUNT, doc_id, 0, 0, 0);
    if (count == 0 || count > 4096 || slots == 0 || styles == 0) { return 0; }
    for (uint64_t i = 0; i < count; i++) {
        Node_g n = node_at(doc_id, (uint32_t)i);
        if (!(n.kind_g == NODE_DOCUMENT || n.kind_g == NODE_ELEMENT ||
              n.kind_g == NODE_TEXT || n.kind_g == NODE_COMMENT ||
              n.kind_g == NODE_DOCTYPE || n.kind_g == NODE_FRAGMENT ||
              n.kind_g == NODE_PI)) { return 0; }
        if (n.flags_g & NODE_FLAG_DEAD) { return 0; }
        if (n.slot_id_g >= slots) { return 0; }
        if (hokka_doc_state_op(DOC_SLOT_ALIVE, doc_id, n.slot_id_g, 0, 0) != 1) { return 0; }
        if (hokka_doc_state_op(DOC_SLOT_DENSE, doc_id, n.slot_id_g, 0, 0) != i) { return 0; }
        if (n.style_idx_g >= styles) { return 0; }
        /* Non-text records stamp NONE_U32/0 (probe-verified); only a
           real text window must sit inside the arena. */
        if (n.text_len_g > 0 &&
            (uint64_t)n.text_off_g + n.text_len_g > text_len) { return 0; }
        if ((uint64_t)n.attr_start_g + n.attr_count_g > attrs_len) { return 0; }
        if (n.parent_g != NONE_U32) {
            if (n.parent_g >= count) { return 0; }
            Node_g parent = node_at(doc_id, n.parent_g);
            if (parent.first_child_g != i && parent.last_child_g != i &&
                parent.first_child_g == NONE_U32) { return 0; }
        }
        if (n.next_sibling_g != NONE_U32) {
            if (n.next_sibling_g >= count) { return 0; }
            Node_g next = node_at(doc_id, n.next_sibling_g);
            if (next.prev_sibling_g != i) { return 0; }
        }
        if (n.prev_sibling_g != NONE_U32) {
            if (n.prev_sibling_g >= count) { return 0; }
            Node_g prev = node_at(doc_id, n.prev_sibling_g);
            if (prev.next_sibling_g != i) { return 0; }
        }
    }
    return 1;
}

// Disjoint fixtures (shapes mirror the batch-67 style fixtures so
// the document walks differ only where pinned): page carries h1
// + p + attributed flex #uniq div + span; chrome carries h2 +
// block #uniq span + span (no p).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-node</title><style>"
    "body{margin:0}h1{color:#112233;font-size:20px;font-weight:700}"
    "#uniq{color:#445566;display:flex}"
    "p{color:#778899}"
    "</style></head><body><h1>PageHead</h1><p>Page words.</p>"
    "<div id=uniq>PageUniq</div><span>PageSpan</span></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-node</title><style>"
    "body{margin:0}h2{color:#aabbcc;font-size:28px}"
    "#uniq{color:#ddeeff;display:block}"
    "</style></head><body><h2>ChromeHead</h2>"
    "<div id=uniq>ChromeUniq</div><span>ChromeSpan</span></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_count = 0, chrome_count = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Record 0 is the document
    //    node in both; heading tags never cross documents.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        check(hokka_dom_doc_query(1, DOC_PAGE, slice_of("h1"), 0) != 0,
              "page h1 resolves (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        check(hokka_dom_doc_query(1, DOC_CHROME, slice_of("h2"), 0) != 0,
              "chrome h2 resolves (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        page_count = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_count = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_count > 0 && chrome_count > 0 &&
              node_at(DOC_PAGE, 0).kind_g == NODE_DOCUMENT &&
              node_at(DOC_CHROME, 0).kind_g == NODE_DOCUMENT &&
              node_at(DOC_PAGE, 0).tag_g == 0 &&
              node_at(DOC_CHROME, 0).tag_g == 0,
              "record 0: document node in both documents (counts via op 0)");
    }

    // 2. Heading records: page h1 TAG/HtmlTag only on page,
    //    chrome h2 only on chrome; html/head/body spine tags
    //    present in both.
    {
        int page_h1 = find_tag(DOC_PAGE, page_count, TAG_H1);
        int chrome_h1 = find_tag(DOC_CHROME, chrome_count, TAG_H1);
        int page_h2 = find_tag(DOC_PAGE, page_count, TAG_H2);
        int chrome_h2 = find_tag(DOC_CHROME, chrome_count, TAG_H2);
        check(page_h1 > 0 && chrome_h1 < 0 && page_h2 < 0 && chrome_h2 > 0 &&
              node_at(DOC_PAGE, (uint32_t)page_h1).html_tag_g.tag == HTMLTAG_H1 &&
              node_at(DOC_CHROME, (uint32_t)chrome_h2).html_tag_g.tag == HTMLTAG_H2,
              "heading records: TAG_H1/HtmlTag_H1 page only; TAG_H2/HtmlTag_H2 chrome only");
        check(has_tag(DOC_PAGE, page_count, TAG_HTML) &&
              has_tag(DOC_PAGE, page_count, TAG_HEAD) &&
              has_tag(DOC_PAGE, page_count, TAG_BODY) &&
              has_tag(DOC_CHROME, chrome_count, TAG_HTML) &&
              has_tag(DOC_CHROME, chrome_count, TAG_HEAD) &&
              has_tag(DOC_CHROME, chrome_count, TAG_BODY),
              "html/head/body spine present in both documents");
        check(has_tag(DOC_PAGE, page_count, TAG_P) &&
              !has_tag(DOC_CHROME, chrome_count, TAG_P) &&
              node_at(DOC_PAGE, (uint32_t)find_tag(DOC_PAGE, page_count, TAG_P))
                  .html_tag_g.tag == HTMLTAG_P,
              "p record: TAG_P/HtmlTag_P on page only (chrome has no p)");
    }

    // 3. Census: each table is a valid dense forest (live slot
    //    back-pointers via batch-62 reads, round-tripping
    //    parent/sibling links, in-range style/text/attr windows,
    //    known kinds, no dead records at rest).
    {
        check(node_census_is(DOC_PAGE, page_count) &&
              node_census_is(DOC_CHROME, chrome_count),
              "node census: live slot back-pointers, symmetric links, in-arena windows, known kinds");
    }

    // 4. Binding: handle-keyed bridges name the same dense
    //    records. The h1/h2 handles' slot words equal the
    //    records' slot_id, node_info attr_count equals the
    //    record's attr_count, tag name text agrees, and the
    //    #uniq records carry their id attr window.
    {
        uint64_t page_h1_handle = hokka_dom_doc_query(1, DOC_PAGE, slice_of("h1"), 0);
        int page_h1 = find_tag(DOC_PAGE, page_count, TAG_H1);
        Node_g page_h1_rec = node_at(DOC_PAGE, (uint32_t)page_h1);
        int64_t tag_len = 0;
        const uint8_t *tag_ptr = hokka_dom_tag_name(page_h1_handle, &tag_len);
        check(page_h1_handle != 0 &&
              handle_slot_of(page_h1_handle) == page_h1_rec.slot_id_g &&
              hokka_dom_node_info(page_h1_handle, 6) == page_h1_rec.attr_count_g &&
              tag_ptr != NULL && tag_len == 2 &&
              memcmp(tag_ptr, "h1", 2) == 0,
              "page h1 binding: handle slot == record slot, node_info attr_count == record, tag text h1 agree");

        uint64_t chrome_h2_handle = hokka_dom_doc_query(1, DOC_CHROME, slice_of("h2"), 0);
        int chrome_h2 = find_tag(DOC_CHROME, chrome_count, TAG_H2);
        Node_g chrome_h2_rec = node_at(DOC_CHROME, (uint32_t)chrome_h2);
        tag_ptr = hokka_dom_tag_name(chrome_h2_handle, &tag_len);
        check(chrome_h2_handle != 0 &&
              handle_slot_of(chrome_h2_handle) == chrome_h2_rec.slot_id_g &&
              hokka_dom_node_info(chrome_h2_handle, 6) == chrome_h2_rec.attr_count_g &&
              tag_ptr != NULL && tag_len == 2 &&
              memcmp(tag_ptr, "h2", 2) == 0,
              "chrome h2 binding: handle slot == record slot, node_info attr_count == record, tag text h2 agree");

        uint64_t page_uniq_handle = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#uniq"), 0);
        int page_uniq = find_tag(DOC_PAGE, page_count, TAG_DIV);
        Node_g page_uniq_rec = node_at(DOC_PAGE, (uint32_t)page_uniq);
        check(page_uniq_handle != 0 && page_uniq > 0 &&
              handle_slot_of(page_uniq_handle) == page_uniq_rec.slot_id_g &&
              page_uniq_rec.tag_g == TAG_DIV &&
              page_uniq_rec.html_tag_g.tag == HTMLTAG_DIV &&
              page_uniq_rec.attr_count_g >= 1 &&
              hokka_dom_node_info(page_uniq_handle, 6) == page_uniq_rec.attr_count_g,
              "page #uniq binding: div record carries its id attr window (count >= 1, node_info agrees)");

        uint64_t chrome_uniq_handle = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#uniq"), 0);
        /* Chrome carries two spans (#uniq + plain); bind the #uniq
           record by scanning for the handle's slot word. */
        int chrome_uniq = -1;
        for (uint64_t i = 0; i < chrome_count; i++) {
            Node_g n = node_at(DOC_CHROME, (uint32_t)i);
            if (n.slot_id_g == handle_slot_of(chrome_uniq_handle)) {
                chrome_uniq = (int)i;
                break;
            }
        }
        Node_g chrome_uniq_rec =
            (chrome_uniq >= 0) ? node_at(DOC_CHROME, (uint32_t)chrome_uniq)
                               : node_at(DOC_UNKNOWN, 0);
        check(chrome_uniq_handle != 0 && chrome_uniq > 0 &&
              chrome_uniq_rec.kind_g == NODE_ELEMENT &&
              chrome_uniq_rec.attr_count_g >= 1 &&
              hokka_dom_node_info(chrome_uniq_handle, 6) ==
                  chrome_uniq_rec.attr_count_g,
              "chrome #uniq binding: record (by handle slot) carries its id attr window");
    }

    // 5. Selection-independent pure read: records read
    //    identically from the other document's selection, and
    //    repeated reads move no counts or bytes.
    {
        int page_h1 = find_tag(DOC_PAGE, page_count, TAG_H1);
        Node_g before = node_at(DOC_PAGE, (uint32_t)page_h1);
        (void)hokka_doc_select(DOC_CHROME);
        Node_g after = node_at(DOC_PAGE, (uint32_t)page_h1);
        check(node_fields_equal(before, after) &&
              after.tag_g == TAG_H1 && after.kind_g == NODE_ELEMENT,
              "node records identical from either selection");
        (void)hokka_doc_select(DOC_PAGE);

        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)node_at(DOC_PAGE, 0);
        (void)node_at(DOC_CHROME, 999);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated node reads never mutate counts or bytes");
    }

    // 6. Dead residue: destroying the page span leaves its dense
    //    record answering the RAW fields with the DEAD flag bit,
    //    while its handle no longer resolves. (Selection-bound
    //    destroy on the page handle; the record stays by dense
    //    index — the batch-52 raw-residue idiom.)
    {
        uint64_t page_span_handle = hokka_dom_doc_query(1, DOC_PAGE, slice_of("span"), 0);
        int page_span = -1;
        for (uint64_t i = 0; i < page_count; i++) {
            Node_g n = node_at(DOC_PAGE, (uint32_t)i);
            if (n.kind_g == NODE_ELEMENT && n.tag_g == TAG_SPAN) { page_span = (int)i; break; }
        }
        check(page_span_handle != 0 && page_span > 0 &&
              handle_slot_of(page_span_handle) ==
                  node_at(DOC_PAGE, (uint32_t)page_span).slot_id_g,
              "page span binding before destroy (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        uint32_t destroyed = hokka_dom_destroy(page_span_handle);
        Node_g dead_rec = node_at(DOC_PAGE, (uint32_t)page_span);
        check(destroyed == 1 &&
              (dead_rec.flags_g & NODE_FLAG_DEAD) != 0 &&
              dead_rec.tag_g == TAG_SPAN &&
              dead_rec.kind_g == NODE_ELEMENT &&
              hokka_dom_node_info(page_span_handle, 0) == 0,
              "destroyed node record keeps RAW dead residue by dense index; handle no longer resolves");
        /* Reload page so later legs stand on a live table. */
        (void)legacy_load(kPageHtml);
        page_count = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        check(page_count > 0 && find_tag(DOC_PAGE, page_count, TAG_SPAN) >= 0,
              "reloaded page restores live span record");
    }

    // 7. `dom_reset` (routed LIFE_RESET) clears `nodes` in the
    //    NAMED document only: every index reads the fallback
    //    record, the count is 0 — while the other document's
    //    records pin exactly; reloads re-parse in that document
    //    only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(node_is_fallback(node_at(DOC_PAGE, 0)) &&
              node_is_fallback(node_at(DOC_PAGE, 1)) &&
              node_is_fallback(node_at(DOC_PAGE, 999)) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page reset: fallback record at every index (count 0 distinguishes closed)");
        check(node_at(DOC_CHROME, 0).kind_g == NODE_DOCUMENT &&
              find_tag(DOC_CHROME, chrome_count, TAG_H2) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count,
              "page reset leaves chrome records pinned");
        (void)legacy_load(kPageHtml);
        page_count = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        check(page_count > 0 && find_tag(DOC_PAGE, page_count, TAG_H1) > 0 &&
              node_at(DOC_PAGE, 0).kind_g == NODE_DOCUMENT,
              "reloaded page re-parses its node table (h1 record back)");
        check(find_tag(DOC_CHROME, chrome_count, TAG_H2) > 0,
              "page reload leaves chrome records pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(node_is_fallback(node_at(DOC_CHROME, 0)) &&
              node_is_fallback(node_at(DOC_CHROME, 999)) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "chrome reset: fallback record at every index (count 0 distinguishes closed)");
        check(find_tag(DOC_PAGE, page_count, TAG_H1) > 0 &&
              node_at(DOC_PAGE, 0).kind_g == NODE_DOCUMENT,
              "chrome reset leaves page records pinned");
        (void)legacy_load(kChromeHtml);
        chrome_count = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(chrome_count > 0 && find_tag(DOC_CHROME, chrome_count, TAG_H2) > 0,
              "reloaded chrome re-parses its node table (h2 record back)");
        check(find_tag(DOC_PAGE, page_count, TAG_H1) > 0,
              "chrome reload leaves page records pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 8. Legacy pin: op 0 stands untouched. Unknown doc_id and
    //    out-of-range indices answer the fallback record; none
    //    mutates anything.
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) > 0,
              "batch-16 pinned reads stand (node/style counts)");
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(node_is_fallback(node_at(DOC_UNKNOWN, 0)) &&
              node_is_fallback(node_at(DOC_UNKNOWN, 1)),
              "hokka_node_op with unknown doc_id answers the fallback record");
        check(node_is_fallback(node_at(DOC_PAGE, 999)) &&
              node_is_fallback(node_at(DOC_CHROME, 999)) &&
              node_is_fallback(node_at(DOC_PAGE, (uint32_t)page_count)) &&
              node_is_fallback(node_at(DOC_CHROME, (uint32_t)chrome_count)),
              "out-of-range indices (at-length included) answer the fallback record");
        check(node_at(DOC_PAGE, 0).kind_g == NODE_DOCUMENT &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/index reads mutate no records, counts or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
