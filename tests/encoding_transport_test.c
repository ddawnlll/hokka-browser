/* #97 — transport charset precedence and UTF-8 BOM override through the core ABI.
 * The CLI has no transport charset flag, so this exercises the path the host
 * uses after an HTTP Content-Type header [M:0.5.2§10d].
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "hokka_core.h"

static sl_u8 bytes(const uint8_t *data, int64_t len) {
    return (sl_u8){(uint8_t *)data, len};
}

static sl_u8 text(const char *s) {
    return bytes((const uint8_t *)s, (int64_t)strlen(s));
}

/* Loads a document with a transport charset and compares the #t text node. */
static void expect_text(const char *charset, const uint8_t *html, int64_t len,
                        const char *expected) {
    hokka_set_doc_charset(text(charset));
    assert(hokka_load_html(bytes(html, len), 900.0f));
    uint64_t node = hokka_dom_get_by_id(text("t"));
    assert(node);
    int64_t out_len = 0;
    const uint8_t *out = hokka_dom_get_text(node, &out_len);
    assert(out_len == (int64_t)strlen(expected));
    assert(memcmp(out, expected, (size_t)out_len) == 0);
}

int main(void) {
    goose_init(0, NULL);

    /* Transport windows-1254: 0xD0 -> Ğ, 0xFD -> ı. */
    static const uint8_t win1254[] = "<p id='t'>\xD0\xFD</p>";
    expect_text("text/html; charset=windows-1254", win1254, sizeof(win1254) - 1,
                "\xC4\x9E\xC4\xB1");

    /* Transport wins over a conflicting meta declaration. */
    static const uint8_t conflict[] =
        "<meta charset='windows-1252'><p id='t'>\xD0</p>";
    expect_text("charset=windows-1254", conflict, sizeof(conflict) - 1, "\xC4\x9E");

    /* A UTF-8 BOM wins over the transport charset. */
    static const uint8_t bom[] = "\xEF\xBB\xBF<p id='t'>\xC5\x9F</p>";
    expect_text("charset=windows-1254", bom, sizeof(bom) - 1, "\xC5\x9F");

    /* Transport UTF-16LE without a BOM, as an HTTP header would declare it. */
    static const uint8_t u16le[] = {
        '<', 0, 'p', 0, ' ', 0, 'i', 0, 'd', 0, '=', 0, '\'', 0, 't', 0, '\'', 0,
        '>', 0, 0x5F, 0x01, '<', 0, '/', 0, 'p', 0, '>', 0,
    };
    expect_text("text/html; charset=utf-16le", u16le, sizeof(u16le), "\xC5\x9F");

    printf("PASS encoding transport precedence and BOM override\n");
    return 0;
}
