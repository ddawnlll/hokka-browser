// probe-batch68.c — scratch probe (not a judge): print Node-record facts
// for the two fixtures the batch-68 judge uses, via hokka_node_op and
// the batch-62 slot reads, so census/binding pins are empirical.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
#define NONE_U32 4294967295u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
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
static void census(const char *label, uint32_t doc){
    uint64_t count = hokka_doc_state_op(0, doc, 0,0,0);
    uint64_t slots = hokka_doc_state_op(47, doc, 0,0,0);
    uint64_t styles = hokka_doc_state_op(1, doc, 0,0,0);
    uint64_t text_len = hokka_doc_state_op(48, doc, 0,0,0);
    uint64_t attrs_len = hokka_doc_state_op(46, doc, 0,0,0);
    printf("%s count=%llu slots=%llu styles=%llu text=%llu attrs=%llu\n", label,
      (unsigned long long)count,(unsigned long long)slots,(unsigned long long)styles,
      (unsigned long long)text_len,(unsigned long long)attrs_len);
    for(uint64_t i=0;i<count;i++){
        Node_g n = hokka_node_op(doc,(uint32_t)i);
        uint64_t alive = hokka_doc_state_op(170,doc,n.slot_id_g,0,0);
        uint64_t dense = hokka_doc_state_op(169,doc,n.slot_id_g,0,0);
        printf("  dense=%llu kind=%u tag=%u html=%u ns=%u flags=%u slot=%u alive=%llu slotdense=%llu style=%u text=%u/%u attr=%u/%u parent=%u fc=%u lc=%u nsib=%u psib=%u tagatom=%u tmpl=%u before=%u after=%u doctype=%u\n",
          (unsigned long long)i,n.kind_g,n.tag_g,n.html_tag_g.tag,n.ns_g.tag,n.flags_g,n.slot_id_g,
          (unsigned long long)alive,(unsigned long long)dense,n.style_idx_g,n.text_off_g,n.text_len_g,
          n.attr_start_g,n.attr_count_g,n.parent_g,n.first_child_g,n.last_child_g,n.next_sibling_g,n.prev_sibling_g,
          n.tag_atom_g,n.template_contents_g,n.before_style_g,n.after_style_g,n.doctype_idx_g);
    }
    uint64_t h = hokka_dom_doc_query(1, doc, slice_of(label[0]=='p'?"#uniq":"#uniq"), 0);
    printf("  %s #uniq handle=%llu slot=%u node_info0=%llu node_info6=%llu\n", label,
      (unsigned long long)h,(uint32_t)(h&4294967295ull),
      (unsigned long long)hokka_dom_node_info(h,0),(unsigned long long)hokka_dom_node_info(h,6));
    Node_g fb = hokka_node_op(doc, 999);
    printf("  fallback999 kind=%u tag=%u html=%u ns=%u slot=%u parent=%u tagatom=%u tmpl=%u before=%u\n",
      fb.kind_g,fb.tag_g,fb.html_tag_g.tag,fb.ns_g.tag,fb.slot_id_g,fb.parent_g,fb.tag_atom_g,fb.template_contents_g,fb.before_style_g);
    Node_g unk = hokka_node_op(9, 0);
    printf("  unknown9/0 kind=%u slot=%u parent=%u\n", unk.kind_g,unk.slot_id_g,unk.parent_g);
}
int main(int argc, char **argv){
    goose_init(argc, argv);
    (void)hokka_doc_select(DOC_PAGE);
    hokka_doc_reset(); (void)hokka_load_html(slice_of(kPageHtml), 800.0f);
    census("page", DOC_PAGE);
    (void)hokka_doc_select(DOC_CHROME);
    hokka_doc_reset(); (void)hokka_load_html(slice_of(kChromeHtml), 800.0f);
    census("chrome", DOC_CHROME);
    return 0;
}
