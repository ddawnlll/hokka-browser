// ============================================================================
// src/base/localization/localization.c — Portable C99 localization core implementation (#238)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see core/hokka_l10n.h.
//
// NOTES
//   - The active locale is one volatile byte. Readers load it once per call;
//     a concurrent switch therefore yields either the old or the new locale
//     for that whole call, never a torn mix. Tables are immutable, so no
//     lock is needed on any platform (including single-core legacy ones).
//   - Formatting is a bounded single pass over the template: literal text,
//     {name}, and {name, plural, one {...} other {...}} with # for the
//     number. Unknown placeholders are left visible ("{name}") so a catalog
//     mistake is obvious in testing instead of silently blank. SKIP: no
//     nested plurals, no rich-text runs, no SELECT — add when a catalog
//     actually needs them (and log it in docs/DEBT.md).
//   - Plural rules are the CLDR cardinal rules for our three locales:
//     en/de use "one" iff n == 1; tr uses "other" always.
//
// MONOGRAPH   [M:PORTABILITY] [M:Y8] [M:HOKKA_UI]
// ============================================================================
#include "localization.h"

#include <string.h>

#include "tables.h"

static volatile unsigned char g_current_locale = HOKKA_L10N_EN_US;

static const char *const k_locale_tags[HOKKA_L10N_LOCALE_COUNT] = {
    "en-US", "tr-TR", "de-DE",
};
static const char *const k_locale_shorts[HOKKA_L10N_LOCALE_COUNT] = {
    "en", "tr", "de",
};

/* Lowercases one ASCII byte. */
static char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

/* True when `tag` starts with the two-letter short name (case-insensitive)
   followed by end, '-', '_', '.', or '@'. */
static int tag_matches_short(const char *tag, const char *short_name) {
    if (!tag || !short_name) return 0;
    if (ascii_lower(tag[0]) != ascii_lower(short_name[0]) ||
        ascii_lower(tag[1]) != ascii_lower(short_name[1])) return 0;
    char next = tag[2];
    return next == '\0' || next == '-' || next == '_' || next == '.' || next == '@';
}

int hokka_l10n_locale_for_tag(const char *tag) {
    if (tag && tag[0]) {
        /* "C" / "POSIX" mean English on every platform. */
        if (!(tag[0] == 'C' && (tag[1] == '\0' || tag[1] == '.')) &&
            !(tag[0] == 'P' && tag[1] == 'O')) {
            for (int locale = 0; locale < HOKKA_L10N_LOCALE_COUNT; locale++) {
                if (tag_matches_short(tag, k_locale_shorts[locale])) return locale;
            }
        }
    }
    return HOKKA_L10N_EN_US;
}

const char *hokka_l10n_tag_for_locale(int locale) {
    if (locale < 0 || locale >= HOKKA_L10N_LOCALE_COUNT) return k_locale_tags[HOKKA_L10N_EN_US];
    return k_locale_tags[locale];
}

const char *hokka_l10n_short_for_locale(int locale) {
    if (locale < 0 || locale >= HOKKA_L10N_LOCALE_COUNT) return k_locale_shorts[HOKKA_L10N_EN_US];
    return k_locale_shorts[locale];
}

int hokka_l10n_current_locale(void) {
    unsigned char locale = g_current_locale;
    return locale < HOKKA_L10N_LOCALE_COUNT ? (int)locale : HOKKA_L10N_EN_US;
}

int hokka_l10n_set_locale(const char *tag) {
    return hokka_l10n_set_locale_index(hokka_l10n_locale_for_tag(tag));
}

int hokka_l10n_set_locale_index(int locale) {
    if (locale < 0 || locale >= HOKKA_L10N_LOCALE_COUNT) locale = HOKKA_L10N_EN_US;
    g_current_locale = (unsigned char)locale;
    return locale;
}

int hokka_l10n_message_count(void) {
    return HOKKA_L10N_MESSAGE_COUNT;
}

const char *hokka_l10n_text_in(int id, int locale) {
    if (id < 0 || id >= HOKKA_L10N_MESSAGE_COUNT) return hokka_l10n_names[0];
    if (locale < 0 || locale >= HOKKA_L10N_LOCALE_COUNT) locale = HOKKA_L10N_EN_US;
    const char *text = hokka_l10n_text_by_locale[locale][id];
    return text ? text : hokka_l10n_text_by_locale[HOKKA_L10N_EN_US][id];
}

const char *hokka_l10n_text(int id) {
    if (id < 0 || id >= HOKKA_L10N_MESSAGE_COUNT) {
        return id >= 0 ? hokka_l10n_names[0] : hokka_l10n_names[0];
    }
    return hokka_l10n_text_in(id, hokka_l10n_current_locale());
}

const char *hokka_l10n_name(int id) {
    if (id < 0 || id >= HOKKA_L10N_MESSAGE_COUNT) return "";
    return hokka_l10n_names[id];
}

int hokka_l10n_id_for_name(const char *name) {
    if (!name || !name[0]) return -1;
    int low = 0;
    int high = HOKKA_L10N_MESSAGE_COUNT - 1;
    while (low <= high) {
        int mid = low + (high - low) / 2;
        int order = strcmp(name, hokka_l10n_names[mid]);
        if (order == 0) return mid;
        if (order < 0) high = mid - 1;
        else low = mid + 1;
    }
    return -1;
}

const char *hokka_l10n_text_for_name(const char *name) {
    int id = hokka_l10n_id_for_name(name);
    if (id < 0) return name ? name : "";
    return hokka_l10n_text(id);
}

/* ---- Formatting ---------------------------------------------------------- */

typedef struct {
    char *out;
    size_t cap;      /* including NUL */
    size_t len;      /* bytes written so far */
} FormatWriter;

/* Appends `count` bytes, cutting at a UTF-8 boundary when full.
   The cut only applies when the buffer actually truncates the input;
   a whole code point that fits entirely is always emitted intact. */
static void writer_put(FormatWriter *writer, const char *text, size_t count) {
    if (!writer->out || writer->cap == 0 || !text) return;
    size_t room = writer->cap - 1;
    if (writer->len >= room) return;
    size_t take = count;
    int truncated = 0;
    if (take > room - writer->len) {
        take = room - writer->len;
        truncated = 1;
    }
    if (truncated) {
        /* Drop any incomplete final code point: walk back over trailing
           continuation bytes to its lead byte, then drop the whole
           code point when fewer than `need` of its bytes fit. Covers a
           cut landing exactly on a lead byte (no continuations kept). */
        while (take > 0 && ((unsigned char)text[take - 1] & 0xC0) == 0x80) take--;
        if (take > 0) {
            const char *code_start = text + take - 1;
            while (code_start > text && ((unsigned char)code_start[0] & 0xC0) == 0x80) code_start--;
            unsigned char lead = (unsigned char)*code_start;
            size_t need = (lead >= 0xF0) ? 4 : (lead >= 0xE0) ? 3 : (lead >= 0xC0) ? 2 : 1;
            if ((size_t)((text + take) - code_start) < need) take = (size_t)(code_start - text);
        }
    }
    memcpy(writer->out + writer->len, text, take);
    writer->len += take;
    writer->out[writer->len] = '\0';
}

static void writer_put_char(FormatWriter *writer, char c) {
    writer_put(writer, &c, 1);
}

/* Appends a signed decimal integer without any locale machinery. */
static void writer_put_int(FormatWriter *writer, int64_t value) {
    char digits[24];
    int count = 0;
    int negative = value < 0;
    uint64_t magnitude = negative ? (uint64_t)(-(value + 1)) + 1u : (uint64_t)value;
    if (magnitude == 0) digits[count++] = '0';
    while (magnitude > 0) {
        digits[count++] = (char)('0' + (magnitude % 10u));
        magnitude /= 10u;
    }
    if (negative) writer_put_char(writer, '-');
    while (count > 0) writer_put_char(writer, digits[--count]);
}

static const HokkaL10nArg *find_arg(const HokkaL10nArg *args, int arg_count,
                                    const char *name, size_t name_len) {
    if (!args) return NULL;
    for (int i = 0; i < arg_count; i++) {
        const char *candidate = args[i].name;
        if (candidate && strlen(candidate) == name_len &&
            memcmp(candidate, name, name_len) == 0) return &args[i];
    }
    return NULL;
}

static int plural_wants_one(int locale, int64_t number) {
    if (locale == HOKKA_L10N_TR_TR) return 0;   /* Turkish: always "other". */
    return number == 1;
}

/* Finds "one {" or "other {" in a plural body starting at `body`.
   Returns a pointer just past the '{', or NULL when absent. */
static const char *find_plural_arm(const char *body, const char *category) {
    size_t category_len = strlen(category);
    for (const char *cursor = body; *cursor; cursor++) {
        /* Require a non-letter before the category so arm text like
           "someone {" is never mistaken for the "one" arm. */
        int before_is_letter = cursor > body &&
            (((unsigned char)cursor[-1] >= 'A' && (unsigned char)cursor[-1] <= 'Z') ||
             ((unsigned char)cursor[-1] >= 'a' && (unsigned char)cursor[-1] <= 'z'));
        if (!before_is_letter && memcmp(cursor, category, category_len) == 0) {
            const char *after = cursor + category_len;
            while (*after == ' ' || *after == '\t') after++;
            if (*after == '{') return after + 1;
        }
    }
    return NULL;
}

/* Renders template[start..end) handling # and {name} placeholders.
   `hash_number` + `hash_locale` drive '#' inside plural arms. */
static void render_span(FormatWriter *writer, const char *start, const char *end,
                        const HokkaL10nArg *args, int arg_count,
                        int hash_locale, int64_t hash_number, int in_plural) {
    const char *cursor = start;
    while (cursor < end) {
        char c = *cursor;
        if (c == '#' && in_plural) {
            writer_put_int(writer, hash_number);
            cursor++;
            continue;
        }
        if (c == '{') {
            /* Find the matching '}' with nesting, so a plural placeholder
               {count, plural, one {...} other {...}} is one unit. */
            const char *close = cursor + 1;
            int depth = 1;
            while (close < end && depth > 0) {
                if (*close == '{') depth++;
                else if (*close == '}') depth--;
                if (depth == 0) break;
                close++;
            }
            if (depth != 0 || close >= end) {
                writer_put(writer, cursor, (size_t)(end - cursor));
                return;
            }
            /* Placeholder kinds: {name} or {name, plural, ...}. */
            const char *name_end = cursor + 1;
            while (name_end < close && *name_end != ',' && *name_end != ' ') name_end++;
            const HokkaL10nArg *arg = find_arg(args, arg_count, cursor + 1,
                                               (size_t)(name_end - (cursor + 1)));
            /* Plural? Look for ", plural," after the name. */
            const char *probe = name_end;
            while (probe < close && (*probe == ' ' || *probe == '\t')) probe++;
            int is_plural = *probe == ',' && close - probe > 7 &&
                            memcmp(probe + 1, " plural", 7) == 0;
            if (is_plural && arg) {
                const char *arm = find_plural_arm(probe, "one");
                const char *category = plural_wants_one(hash_locale, arg->int_value) ? "one" : "other";
                const char *chosen = find_plural_arm(probe, category);
                if (!chosen) chosen = find_plural_arm(probe, "other");
                if (!chosen) chosen = arm;
                if (chosen) {
                    /* Arm ends at its matching '}'; arms cannot nest braces
                       in our catalogs (no nested placeholders with braces). */
                    const char *arm_end = chosen;
                    int depth = 1;
                    while (arm_end < close && depth > 0) {
                        if (*arm_end == '{') depth++;
                        else if (*arm_end == '}') depth--;
                        if (depth == 0) break;
                        arm_end++;
                    }
                    render_span(writer, chosen, arm_end < close ? arm_end : close,
                                args, arg_count, hash_locale, arg->int_value, 1);
                }
            } else if (arg && arg->text_value) {
                writer_put(writer, arg->text_value, strlen(arg->text_value));
            } else if (arg) {
                writer_put_int(writer, arg->int_value);
            } else {
                /* Unknown placeholder: leave it visible for debugging. */
                writer_put(writer, cursor, (size_t)(close + 1 - cursor));
            }
            cursor = close + 1;
            continue;
        }
        /* Literal run up to the next placeholder or #: emit as one
           writer_put so truncation cuts whole codepoints, never a
           lead byte alone (per-byte emission split multibyte text). */
        {
            const char *run_end = cursor;
            while (run_end < end && *run_end != '{' && !(in_plural && *run_end == '#')) run_end++;
            writer_put(writer, cursor, (size_t)(run_end - cursor));
            cursor = run_end;
        }
    }
}

int hokka_l10n_format(int id, const HokkaL10nArg *args, int arg_count,
                      char *out, size_t out_cap) {
    if (!out || out_cap == 0) return -1;
    out[0] = '\0';
    if (id < 0 || id >= HOKKA_L10N_MESSAGE_COUNT) return -1;
    int locale = hokka_l10n_current_locale();
    const char *text = hokka_l10n_text_in(id, locale);
    FormatWriter writer;
    writer.out = out;
    writer.cap = out_cap;
    writer.len = 0;
    render_span(&writer, text, text + strlen(text), args, arg_count, locale, 0, 0);
    out[writer.len] = '\0';
    return (int)writer.len;
}

int hokka_l10n_format_name(const char *name, const HokkaL10nArg *args, int arg_count,
                           char *out, size_t out_cap) {
    int id = hokka_l10n_id_for_name(name);
    if (id < 0) {
        if (!out || out_cap == 0) return -1;
        size_t count = name ? strlen(name) : 0;
        if (count >= out_cap) count = out_cap - 1;
        if (name) memcpy(out, name, count);
        out[count] = '\0';
        return (int)count;
    }
    return hokka_l10n_format(id, args, arg_count, out, out_cap);
}

int hokka_l10n_format_count(int id, int64_t number, char *out, size_t out_cap) {
    HokkaL10nArg arg;
    arg.name = "count";
    arg.text_value = NULL;
    arg.int_value = number;
    return hokka_l10n_format(id, &arg, 1, out, out_cap);
}

/* ---- Goose leaf bridge ---------------------------------------------------- */

int64_t hokka_l10n_copy(int32_t id, uint8_t *out, int64_t cap) {
    const char *text = hokka_l10n_text((int)id);
    size_t length = strlen(text);
    if (out && cap > 0) {
        size_t take = length < (size_t)cap ? length : (size_t)cap;
        if (take < length) {
            /* Truncated: drop any incomplete final code point so the
               output never ends inside a UTF-8 sequence. A full copy
               (take == length) is always emitted intact. */
            while (take > 0 && ((unsigned char)text[take - 1] & 0xC0) == 0x80) take--;
            if (take > 0) {
                const char *code_start = text + take - 1;
                while (code_start > text && ((unsigned char)code_start[0] & 0xC0) == 0x80) code_start--;
                unsigned char lead = (unsigned char)*code_start;
                size_t need = (lead >= 0xF0) ? 4 : (lead >= 0xE0) ? 3 : (lead >= 0xC0) ? 2 : 1;
                if ((size_t)((text + take) - code_start) < need) take = (size_t)(code_start - text);
            }
        }
        memcpy(out, text, take);
    }
    return (int64_t)length;
}

int32_t hokka_l10n_locale_for_tag_bytes(const uint8_t *tag, int64_t len) {
    char buffer[32];
    if (!tag || len <= 0) return HOKKA_L10N_EN_US;
    size_t take = len < (int64_t)(sizeof(buffer) - 1) ? (size_t)len : sizeof(buffer) - 1;
    memcpy(buffer, tag, take);
    buffer[take] = '\0';
    return (int32_t)hokka_l10n_locale_for_tag(buffer);
}

int32_t hokka_l10n_set_locale_bytes(const uint8_t *tag, int64_t len) {
    char buffer[32];
    if (!tag || len <= 0) return (int32_t)hokka_l10n_set_locale_index(HOKKA_L10N_EN_US);
    size_t take = len < (int64_t)(sizeof(buffer) - 1) ? (size_t)len : sizeof(buffer) - 1;
    memcpy(buffer, tag, take);
    buffer[take] = '\0';
    return (int32_t)hokka_l10n_set_locale(buffer);
}

int32_t hokka_l10n_current_locale_i32(void) {
    return (int32_t)hokka_l10n_current_locale();
}
