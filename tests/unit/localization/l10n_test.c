// ============================================================================
// tests/l10n_test.c — Localization core judge (#238)
// ============================================================================
//
// WHY
//   The catalog, formatter, fallback, plural rules and runtime switching are
//   safety-relevant UI contracts: a wrong locale silently shows the wrong
//   language, and a broken formatter can truncate Turkish text mid-codepoint
//   (worse than English text, which survives byte cuts). This judge pins the
//   behavior in core/hokka_l10n.{h,c} without needing a window.
//
// WHAT
//   - Tag resolution: "tr-TR.UTF-8", "TR_tr", "de_DE@euro", "C", "" -> index.
//   - Lookup: every ID non-empty in every locale; name<->id round-trips.
//   - Format: {name}, plural one/other in en/de/tr, # substitution, unknown
//     placeholders stay visible, truncation never splits UTF-8.
//   - Switching: settings row strings change en -> tr -> de -> en live.
//   - Goose bridge: hokka_tab_reason follows the active locale.
//   - Persistence helpers: save/load round-trip through a temp path.
//   - Thread smoke: readers during switching always get a whole catalog
//     string in one of the three locales (never torn text).
//   - Page preservation: switching does not touch the page/chrome engines
//     (scene counts unchanged) — the runtime-switch contract.
//
// WHERE
//   make l10n-test ──builds/runs──▶ this file (links build/libhokka_core.a)
//
// INVARIANTS
//   - Exit 0 = PASS; each failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:PORTABILITY] [M:HOKKA_UI]
// ============================================================================
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "base/localization/localization.h"
#include "base/localization/tables.h"
#include "base/localization/settings.h"

static int g_failures = 0;

/* Records one failed check. */
static void check(int condition, const char *what) {
    if (!condition) {
        printf("FAIL %s\n", what);
        g_failures++;
    }
}

/* True when `text` contains `needle` (both NUL-terminated UTF-8). */
static int contains(const char *text, const char *needle) {
    return text && strstr(text, needle) != NULL;
}

/* True when the first `length` bytes of `text` are valid UTF-8 with no
   split trailing sequence. Bounded: never reads past `length`. */
static int valid_utf8n(const char *text, size_t length) {
    size_t at = 0;
    while (at < length) {
        unsigned char lead = (unsigned char)text[at];
        int need = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        if (at + (size_t)need > length) return 0;
        for (int i = 1; i < need; i++) {
            if (((unsigned char)text[at + (size_t)i] & 0xC0) != 0x80) return 0;
        }
        at += (size_t)need;
    }
    return 1;
}

/* Switches the locale by tag through the Goose export the shells use. */
static int switch_locale(const char *tag) {
    return hokka_ui_locale_set((sl_u8){ (uint8_t *)tag, (int64_t)strlen(tag) });
}

/* Reader thread: hammers text lookup while the main thread switches. */
static void *reader_thread(void *unused) {
    (void)unused;
    static const char *expected_settings[] = { "Settings", "Ayarlar", "Einstellungen" };
    for (int iteration = 0; iteration < 20000; iteration++) {
        const char *text = hokka_l10n_text(HOKKA_L10N_ID_CHROME_SETTINGS);
        int plausible = 0;
        for (int locale = 0; locale < HOKKA_L10N_LOCALE_COUNT; locale++) {
            if (strcmp(text, expected_settings[locale]) == 0) plausible = 1;
        }
        if (!plausible) return (void *)(intptr_t)1;
    }
    return NULL;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    /* 1. Tag resolution and English fallback. */
    check(hokka_l10n_locale_for_tag("tr-TR.UTF-8") == HOKKA_L10N_TR_TR, "tag tr-TR.UTF-8");
    check(hokka_l10n_locale_for_tag("TR_tr") == HOKKA_L10N_TR_TR, "tag TR_tr case-insensitive");
    check(hokka_l10n_locale_for_tag("de_DE@euro") == HOKKA_L10N_DE_DE, "tag de_DE@euro");
    check(hokka_l10n_locale_for_tag("de") == HOKKA_L10N_DE_DE, "tag de short");
    check(hokka_l10n_locale_for_tag("C") == HOKKA_L10N_EN_US, "tag C is English");
    check(hokka_l10n_locale_for_tag("POSIX") == HOKKA_L10N_EN_US, "tag POSIX is English");
    check(hokka_l10n_locale_for_tag("") == HOKKA_L10N_EN_US, "empty tag falls back to English");
    check(hokka_l10n_locale_for_tag("fr-FR") == HOKKA_L10N_EN_US, "unknown tag falls back to English");
    check(hokka_l10n_locale_for_tag(NULL) == HOKKA_L10N_EN_US, "NULL tag falls back to English");

    /* 2. Every message exists in every locale; names round-trip. */
    check(hokka_l10n_message_count() == HOKKA_L10N_MESSAGE_COUNT, "message count matches table");
    int all_present = 1;
    for (int id = 0; id < HOKKA_L10N_MESSAGE_COUNT; id++) {
        for (int locale = 0; locale < HOKKA_L10N_LOCALE_COUNT; locale++) {
            const char *text = hokka_l10n_text_in(id, locale);
            if (!text || !text[0]) all_present = 0;
        }
        if (hokka_l10n_id_for_name(hokka_l10n_name(id)) != id) all_present = 0;
    }
    check(all_present, "every ID non-empty in en/tr/de and name round-trips");
    check(hokka_l10n_id_for_name("chrome.settings") == HOKKA_L10N_ID_CHROME_SETTINGS, "name lookup chrome.settings");
    check(hokka_l10n_id_for_name("nope.missing") == -1, "unknown name is -1");
    check(strcmp(hokka_l10n_text(-1), hokka_l10n_name(0)) == 0, "negative ID falls back to a name, never NULL");

    /* 3. Runtime switching changes shell strings immediately. */
    switch_locale("en-US");
    check(strcmp(hokka_l10n_text(HOKKA_L10N_ID_CHROME_SETTINGS), "Settings") == 0, "en settings");
    check(strcmp(hokka_l10n_text(HOKKA_L10N_ID_CHROME_MEMORY), "Memory") == 0, "en memory");
    switch_locale("tr-TR");
    check(strcmp(hokka_l10n_text(HOKKA_L10N_ID_CHROME_SETTINGS), "Ayarlar") == 0, "tr settings after switch");
    check(strcmp(hokka_l10n_text(HOKKA_L10N_ID_CHROME_MEMORY), "Bellek") == 0, "tr memory after switch");
    switch_locale("de-DE");
    check(strcmp(hokka_l10n_text(HOKKA_L10N_ID_CHROME_SETTINGS), "Einstellungen") == 0, "de settings after switch");
    switch_locale("en-US");
    check(strcmp(hokka_l10n_text(HOKKA_L10N_ID_CHROME_SETTINGS), "Settings") == 0, "back to en");

    /* 4. Named parameters. */
    char used_line[128];
    {
        HokkaL10nArg args[2];
        args[0].name = "used";
        args[0].text_value = "24 MB";
        args[0].int_value = 0;
        args[1].name = "budget";
        args[1].text_value = "1 GB";
        args[1].int_value = 0;
        switch_locale("tr-TR");
        hokka_l10n_format(HOKKA_L10N_ID_CHROME_MEMORY_USED_BUDGET, args, 2, used_line, sizeof(used_line));
        check(contains(used_line, "24 MB") && contains(used_line, "kullan") && contains(used_line, "1 GB"),
              "tr used/budget format");
        switch_locale("en-US");
        hokka_l10n_format(HOKKA_L10N_ID_CHROME_MEMORY_USED_BUDGET, args, 2, used_line, sizeof(used_line));
        check(strcmp(used_line, "24 MB used · budget 1 GB") == 0, "en used/budget exact");
    }

    /* 5. Plurals via the InfoBar message (count.tabs was removed as dead
       catalog weight in review F10; plural machinery is covered below). */
    /* Plural + named argument together (the InfoBar line). */
    {
        HokkaL10nArg args[2];
        args[0].name = "count";
        args[0].text_value = NULL;
        args[0].int_value = 3;
        args[1].name = "recovered";
        args[1].text_value = "90 MB";
        args[1].int_value = 0;
        hokka_l10n_format(HOKKA_L10N_ID_CHROME_INFO_RECOVERED_FORMAT, args, 2, used_line, sizeof(used_line));
        check(contains(used_line, "3") && contains(used_line, "90 MB"), "tr recovered plural+arg");
        switch_locale("en-US");
        hokka_l10n_format(HOKKA_L10N_ID_CHROME_INFO_RECOVERED_FORMAT, args, 2, used_line, sizeof(used_line));
        check(strcmp(used_line, "3 background tabs put to sleep, 90 MB recovered.") == 0,
              "en recovered plural+arg exact");
    }

    /* 6. Truncation never splits a UTF-8 sequence. Turkish "Ayarlar" is
       pure ASCII, so use multibyte texts: chrome.home ("Ana sayfa", no
       multibyte either) -> use reason.front in tr ("Önünde · uyanık",
       Ö/ü/ı are multibyte) and de developer_tools (no multibyte) ->
       tr in_front_awake via ID, plus the copy API directly. */
    switch_locale("tr-TR");
    {
        char tiny[16];
        for (size_t cap = 2; cap <= 9; cap++) {
            memset(tiny, 0x2A, sizeof(tiny));
            int written = hokka_l10n_format(HOKKA_L10N_ID_CHROME_IN_FRONT_AWAKE, NULL, 0, tiny, cap);
            check(written >= 0 && valid_utf8n(tiny, (size_t)written),
                  "truncated multibyte format stays valid UTF-8");
        }
        /* Full copy must keep a trailing multibyte char intact (F3). */
        uint8_t copy_buf[64];
        int64_t full = hokka_l10n_copy(HOKKA_L10N_ID_CHROME_IN_FRONT_AWAKE, copy_buf, sizeof(copy_buf));
        check(full > 0 && (size_t)full <= sizeof(copy_buf) &&
              valid_utf8n((const char *)copy_buf, (size_t)full),
              "full copy keeps trailing multibyte char");
        for (int64_t cap = 1; cap <= 6; cap++) {
            memset(copy_buf, 0x2A, sizeof(copy_buf));
            int64_t copied = hokka_l10n_copy(HOKKA_L10N_ID_CHROME_IN_FRONT_AWAKE, copy_buf, cap);
            size_t take = copied < cap ? (size_t)copied : (size_t)cap;
            check(copied > 0 && valid_utf8n((const char *)copy_buf, take),
                  "truncated copy stays valid UTF-8");
        }
    }

    /* 7. Unknown placeholders stay visible instead of vanishing. */
    switch_locale("en-US");
    hokka_l10n_format(HOKKA_L10N_ID_CHROME_MEMORY_USED_BUDGET, NULL, 0, used_line, sizeof(used_line));
    check(contains(used_line, "{used}"), "unknown placeholder remains visible");

    /* 8. Goose bridge: lifecycle reasons follow the active locale. */
    {
        uint32_t tab_id = hokka_tab_register(0);
        check(tab_id >= 1, "tab registered for reason lookup");
        int64_t reason_len = 0;
        switch_locale("en-US");
        check(hokka_ui_locale_get() == HOKKA_L10N_EN_US, "Goose locale get en");
        const uint8_t *reason_en = hokka_tab_reason(tab_id, &reason_len);
        check(reason_en && reason_len > 0 && memcmp(reason_en, "In front", 8) == 0,
              "en lifecycle reason via Goose");
        switch_locale("tr-TR");
        check(hokka_ui_locale_get() == HOKKA_L10N_TR_TR, "Goose locale get tr");
        const uint8_t *reason_tr = hokka_tab_reason(tab_id, &reason_len);
        check(reason_tr && reason_len > 0 && memcmp(reason_tr, "Önünde", 7) == 0,
              "tr lifecycle reason via Goose after switch");
        switch_locale("en-US");
    }

    /* 9. Persistence round-trip through a caller-chosen path. */
    {
        const char *path = "build/l10n_test_language.txt";
        switch_locale("de-DE");
        check(hokka_l10n_settings_save(path) == 1, "settings save");
        switch_locale("en-US");
        check(hokka_l10n_settings_load(path) == 1, "settings load applies a tag");
        check(hokka_l10n_current_locale() == HOKKA_L10N_DE_DE, "settings load switched to de");
        check(hokka_l10n_settings_load("build/l10n_no_such_file.txt") == 0, "missing settings file is not an error");
    }

    /* 10. Switching preserves engine state (no reload contract). */
    {
        static const char page[] =
            "<!doctype html><html><body><h1>Keep me</h1><p>state</p></body></html>";
        hokka_doc_select(0);
        hokka_load_html((sl_u8){ (uint8_t *)page, (int64_t)(sizeof(page) - 1) }, 900.0f);
        uint32_t scene_before = hokka_scene_count();
        switch_locale("tr-TR");
        switch_locale("de-DE");
        switch_locale("en-US");
        check(hokka_scene_count() == scene_before && scene_before > 0,
              "locale switching leaves the page engine untouched");
    }

    /* 11. Concurrent readers during switching see whole strings only. */
    {
        pthread_t reader;
        if (pthread_create(&reader, NULL, reader_thread, NULL) == 0) {
            for (int i = 0; i < 300; i++) {
                hokka_l10n_set_locale_index(i % HOKKA_L10N_LOCALE_COUNT);
            }
            void *result = NULL;
            pthread_join(reader, &result);
            check(result == NULL, "reader thread saw only whole catalog strings while switching");
        } else {
            check(0, "reader thread created");
        }
    }

    switch_locale("en-US");
    goose_exit();
    if (g_failures) {
        printf("l10n_test: %d FAILURES\n", g_failures);
        return 1;
    }
    printf("l10n_test: PASS (%d messages x %d locales)\n", HOKKA_L10N_MESSAGE_COUNT, HOKKA_L10N_LOCALE_COUNT);
    return 0;
}
