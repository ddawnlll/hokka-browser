/* #111 — exercise Semantic IR ref lifetime through the native core ABI.
 * The refs are document-scoped generational handles [M:0.5.2§10d] [M:HANDLE].
 * Build against the normal libhokka_core.a and its generated header.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

/* Preserve the Goose slice length without the C string terminator. */
static sl_u8 slice(const char *text) {
    return (sl_u8){(uint8_t *)text, (int64_t)strlen(text)};
}

/* Copy the transient JSON before the next core call. */
static char *snapshot(void) {
    int64_t length;
    const uint8_t *bytes = hokka_semantic_json(&length);
    char *json = malloc((size_t)length + 1);
    assert(json);
    memcpy(json, bytes, (size_t)length);
    json[length] = '\0';
    return json;
}

/* The same eN identifies a surviving node across rebuilds and compaction. */
int main(void) {
    goose_init(0, NULL);
    const char *html = "<main id='root'><p id='dead'>Drop</p><button id='b'>Name</button></main>";
    hokka_load_html(slice(html), 900.0f);
    uint64_t button = hokka_dom_get_by_id(slice("b"));
    uint64_t main_node = hokka_dom_get_by_id(slice("root"));
    assert(button && main_node);
    char *json = snapshot();
    const char *epoch_field = strstr(json, "\"ref_epoch\": ");
    assert(epoch_field);
    uint64_t epoch = strtoull(epoch_field + strlen("\"ref_epoch\": "), NULL, 10);
    char ref[48];
    snprintf(ref, sizeof(ref), "\"ref\": \"e%llu\"", (unsigned long long)button);
    assert(strstr(json, ref));
    free(json);

    assert(hokka_dom_destroy(hokka_dom_get_by_id(slice("dead"))));
    assert(hokka_compact() > 0);
    assert(hokka_dom_set_attr(button, slice("aria-label"), slice("Renamed")));
    json = snapshot();
    assert(strstr(json, ref) && strstr(json, "\"name\": \"Renamed\""));
    free(json);
    assert(hokka_semantic_resolve_ref(epoch, button) == button);

    /* A style-only invalidation and a detached node both suppress the ref. */
    hokka_append_css(slice("#b { display: none; }"), 900.0f);
    assert(hokka_semantic_resolve_ref(epoch, button) == 0);
    assert(hokka_dom_set_attr(button, slice("style"), slice("display: inline-block")));
    assert(hokka_semantic_resolve_ref(epoch, button) == button);
    assert(hokka_dom_unlink(button));
    assert(hokka_semantic_resolve_ref(epoch, button) == 0);
    assert(hokka_dom_append_child(main_node, button));
    assert(hokka_semantic_resolve_ref(epoch, button) == button);
    assert(hokka_dom_destroy(button));
    assert(hokka_semantic_resolve_ref(epoch, button) == 0);

    hokka_load_html(slice(html), 900.0f);
    assert(hokka_dom_get_by_id(slice("b")) == button);
    assert(hokka_semantic_resolve_ref(epoch, button) == 0);
    goose_exit();
    puts("PASS Semantic IR ref stability and invalidation");
    return 0;
}
