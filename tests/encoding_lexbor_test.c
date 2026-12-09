/* #176 — the Lexbor leaf bridge (core/encoding_lexbor.c) through the core ABI.
 *
 * Checks label lookup, one WHATWG vector per supported codec family,
 * malformed input replacement, chunk boundaries past the 256-codepoint
 * scratch, and the 3n+4 output bound. Expected bytes come from the WHATWG
 * index tables; the decoder under test is the vendored Lexbor module.
 *
 * RUN  make encoding-lexbor-test
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ENC_UTF8    0x1b
#define ENC_UTF16LE 0x1a
#define ENC_UTF16BE 0x19

int32_t hokka_encoding_lookup(const uint8_t *label, int64_t len);
int64_t hokka_encoding_decode_utf8(int32_t enc, const uint8_t *src, int64_t n,
                                   uint8_t *out, int64_t cap);

static int32_t lookup(const char *label) {
    return hokka_encoding_lookup((const uint8_t *)label, (int64_t)strlen(label));
}

/* Decodes `len` bytes with encoding `enc` into a buffer sized by the Goose
 * caller's bound (3n+4); returns the written length and copies bytes to out. */
static int64_t decode(int32_t enc, const uint8_t *src, int64_t len, uint8_t *out) {
    return hokka_encoding_decode_utf8(enc, src, len, out, 3 * len + 4);
}

/* Asserts that decoding `src` with `enc` yields exactly `want` (UTF-8 bytes). */
static void expect(int32_t enc, const char *label, const uint8_t *src, int64_t len,
                   const char *want) {
    uint8_t out[512];
    int64_t n = decode(enc, src, len, out);
    if (n != (int64_t)strlen(want) || memcmp(out, want, (size_t)n) != 0) {
        fprintf(stderr, "FAIL %s: got %lld bytes\n", label, (long long)n);
        assert(0);
    }
}

static void test_lookup_aliases(void) {
    int32_t utf8 = lookup("utf-8");
    assert(utf8 == ENC_UTF8);
    assert(lookup("UTF8") == ENC_UTF8);
    assert(lookup("unicode-1-1-utf-8") == ENC_UTF8);
    assert(lookup("utf-16") == ENC_UTF16LE);
    assert(lookup("utf-16be") == ENC_UTF16BE);
    assert(lookup("latin1") == lookup("windows-1252"));
    assert(lookup("us-ascii") == lookup("windows-1252"));
    assert(lookup("sjis") == lookup("shift_jis"));
    assert(lookup("gb2312") == lookup("gbk"));
    assert(lookup("ks_c_5601-1987") == lookup("euc-kr"));
    assert(lookup("big5-hkscs") == lookup("big5"));
    assert(lookup("bogus") == -1);
    assert(lookup("") == -1);
    printf("PASS lookup: WHATWG aliases resolve to one encoding each\n");
}

static void test_legacy_vectors(void) {
    expect(lookup("shift_jis"), "shift_jis", (const uint8_t *)"\x82\xA0", 2, "\xE3\x81\x82");
    expect(lookup("euc-jp"), "euc-jp", (const uint8_t *)"\xA4\xA2", 2, "\xE3\x81\x82");
    expect(lookup("gbk"), "gbk", (const uint8_t *)"\xC4\xE3", 2, "\xE4\xBD\xA0");
    expect(lookup("gb18030"), "gb18030", (const uint8_t *)"\x81\x30\x81\x30", 4, "\xC2\x80");
    expect(lookup("big5"), "big5", (const uint8_t *)"\xA4\x40", 2, "\xE4\xB8\x80");
    expect(lookup("euc-kr"), "euc-kr", (const uint8_t *)"\xB0\xA1", 2, "\xEA\xB0\x80");
    expect(lookup("iso-2022-jp"), "iso-2022-jp",
           (const uint8_t *)"\x1B\x24\x42\x30\x21\x1B\x28\x42", 8, "\xE4\xBA\x9C");
    expect(lookup("windows-1251"), "windows-1251", (const uint8_t *)"\xC0", 1, "\xD0\x90");
    expect(lookup("windows-1254"), "windows-1254", (const uint8_t *)"\xD0", 1, "\xC4\x9E");
    expect(lookup("iso-8859-9"), "iso-8859-9", (const uint8_t *)"\xD0", 1, "\xC4\x9E");
    expect(lookup("iso-8859-15"), "iso-8859-15", (const uint8_t *)"\xA4", 1, "\xE2\x82\xAC");
    expect(lookup("windows-1252"), "windows-1252", (const uint8_t *)"\x80", 1, "\xE2\x82\xAC");
    expect(lookup("x-user-defined"), "x-user-defined", (const uint8_t *)"\x80", 1,
           "\xEF\x9E\x80");
    printf("PASS legacy vectors: sjis, euc-jp, gbk, gb18030, big5, euc-kr, 2022-jp, 1251, 1254, 8859-9/15, 1252\n");
}

static void test_malformed_input(void) {
    /* Shift_JIS lead followed by ASCII: one U+FFFD, then the ASCII is kept. */
    expect(lookup("shift_jis"), "sjis lead+ascii", (const uint8_t *)"\x81\x20", 2,
           "\xEF\xBF\xBD\x20");
    /* UTF-8 truncated sequence at EOF: one U+FFFD (WHATWG maximal subpart). */
    expect(ENC_UTF8, "utf-8 truncated", (const uint8_t *)"\xE4\xB8", 2, "\xEF\xBF\xBD");
    /* UTF-8 encoded surrogate: each byte is replaced. */
    expect(ENC_UTF8, "utf-8 surrogate", (const uint8_t *)"\xED\xA0\x80", 3,
           "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD");
    /* UTF-16LE lone high surrogate, then a valid unit. */
    expect(ENC_UTF16LE, "utf-16le lone surrogate", (const uint8_t *)"\x00\xD8\x41\x00", 4,
           "\xEF\xBF\xBD" "A");
    /* UTF-16LE odd trailing byte at EOF. */
    expect(ENC_UTF16LE, "utf-16le odd byte", (const uint8_t *)"A\x00\x42", 3,
           "A\xEF\xBF\xBD");
    printf("PASS malformed input becomes U+FFFD (sjis, utf-8, utf-16le)\n");
}

static void test_chunks_past_scratch(void) {
    /* 1000 bytes is far past the 256-codepoint scratch: all must be emitted. */
    uint8_t src[1000];
    uint8_t out[3 * 1000 + 4];
    memset(src, 'A', sizeof src);
    int64_t n = decode(lookup("windows-1252"), src, sizeof src, out);
    assert(n == 1000);
    for (int i = 0; i < 1000; i++) assert(out[i] == 'A');
    printf("PASS chunked decode emits every codepoint past the scratch size\n");
}

static void test_output_bound(void) {
    /* Worst case: every byte is a 3-byte codepoint (0x80 -> U+20AC in 1252). */
    uint8_t src[300];
    uint8_t out[3 * 300 + 4];
    memset(src, 0x80, sizeof src);
    int64_t n = decode(lookup("windows-1252"), src, sizeof src, out);
    assert(n == 3 * 300);
    /* One byte short of the bound must fail cleanly, not overrun. */
    int64_t m = hokka_encoding_decode_utf8(lookup("windows-1252"), src, sizeof src,
                                           out, 3 * 300 - 1);
    assert(m == -1);
    /* Bad arguments are rejected without touching memory. */
    assert(hokka_encoding_decode_utf8(0x7FFF, src, 1, out, 8) == -1);
    assert(hokka_encoding_decode_utf8(lookup("windows-1252"), src, -1, out, 8) == -1);
    printf("PASS output bound 3n+4 holds at worst case; overflow and bad ids rejected\n");
}

int main(void) {
    test_lookup_aliases();
    test_legacy_vectors();
    test_malformed_input();
    test_chunks_past_scratch();
    test_output_bound();
    printf("[PASS] encoding_lexbor_test\n");
    return 0;
}
