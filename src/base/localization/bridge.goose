// ============================================================================
// src/base/localization/bridge.goose — Goose bridge to the C99 localization core (#238)
// ============================================================================
//
// WHY
//   Goose owns lifecycle reason strings ("In front · awake", ...), but the
//   translation tables live in the portable C99 core so native shells use
//   the same catalog. This file is the one-way leaf bridge: Goose calls
//   extern C functions that copy into a caller buffer, exactly like
//   core/encoding.goose calls Lexbor. The C side never calls back [M:Y8].
//
// WHAT
//   - localized_text(id): reason/shell text by numeric ID from the
//     generated HOKKA_L10N_ID_* table mirrored below. Keep the mirror in
//     sync with core/hokka_l10n_tables.h by hand; scripts/gen-l10n-tables.py
//     prints the reason.* IDs and tests/l10n_test.c pins them by string
//     comparison, so drift fails `make l10n-test`, not the Goose build.
//   - set_ui_locale(tag): switch the active locale (host trampoline only).
//   - ui_locale(): the active locale index (0 en, 1 tr, 2 de).
//
// WHERE
//   core/hokka.goose ──imports──▶ core/l10n.goose (this file)
//                                  │ extern fn (leaf)
//                                  ▼
//                                core/hokka_l10n.c
//
// INVARIANTS
//   - The scratch buffer is a module global, valid until the next call,
//     matching every other borrowed-slice export in hokka.goose.
//   - IDs below mirror the sorted catalog; adding a catalog entry means
//     updating this mirror in the same commit (generator output is the
//     source of truth, this list is the Goose-readable copy).
//
// MONOGRAPH   [M:PORTABILITY] [M:Y8] [M:M4]
// ============================================================================

import engine.document.types;

// Leaf C functions from core/hokka_l10n.c. None calls back into Goose [M:Y8].
extern fn hokka_l10n_copy(id: i32, out: u8&, cap: i64) -> i64;
extern fn hokka_l10n_set_locale_bytes(tag: const u8&, len: i64) -> i32;
extern fn hokka_l10n_current_locale_i32() -> i32;

// Message IDs mirroring core/hokka_l10n_tables.h (sorted-name order).
const L10N_ID_REASON_FRONT: i32 = 79;
const L10N_ID_REASON_IDLE: i32 = 80;
const L10N_ID_REASON_KEEPALIVE: i32 = 81;
const L10N_ID_REASON_ONDISK: i32 = 82;
const L10N_ID_REASON_OPENED_ASLEEP: i32 = 83;
const L10N_ID_REASON_SLEEP_ALL: i32 = 84;
const L10N_ID_REASON_SWITCHED: i32 = 85;

// Scratch copy of the last localized text (borrowed-slice contract).
var l10n_scratch: u8[>..] = [];

// Copies message `message_id` in the active locale into the scratch buffer
// and returns it as a string slice. O(1) table lookup in C, no allocation
// beyond scratch growth on first use.
fn localized_text(message_id: i32) -> const u8[:] {
    l10n_scratch.clear();
    l10n_scratch.resize(256, 0);
    let written = hokka_l10n_copy(message_id, l10n_scratch[0], 256);
    if written < 0 {
        l10n_scratch.clear();
        return l10n_scratch[..];
    }
    let take = if written < 256 { written } else { 256 };
    l10n_scratch.resize(take);
    l10n_scratch[..]
}

// Switches the UI locale from a tag slice ("tr-TR", "de", ...); unknown
// tags fall back to English. Returns the resolved locale index.
fn set_ui_locale(tag: const u8[:]) -> i32 {
    if tag.len == 0 {
        return hokka_l10n_set_locale_bytes(tag[0], 0);
    }
    hokka_l10n_set_locale_bytes(tag[0], tag.len)
}

// Returns the active locale index: 0 = en-US, 1 = tr-TR, 2 = de-DE.
fn ui_locale() -> i32 {
    hokka_l10n_current_locale_i32()
}

// Maps a lifecycle reason code to its localized text [M:M4].
fn localized_reason_text(reason: u8) -> const u8[:] {
    if reason == REASON_FRONT {
        return localized_text(L10N_ID_REASON_FRONT);
    }
    if reason == REASON_KEEPALIVE {
        return localized_text(L10N_ID_REASON_KEEPALIVE);
    }
    if reason == REASON_SWITCHED {
        return localized_text(L10N_ID_REASON_SWITCHED);
    }
    if reason == REASON_IDLE {
        return localized_text(L10N_ID_REASON_IDLE);
    }
    if reason == REASON_ONDISK {
        return localized_text(L10N_ID_REASON_ONDISK);
    }
    if reason == REASON_OPENED_ASLEEP {
        return localized_text(L10N_ID_REASON_OPENED_ASLEEP);
    }
    localized_text(L10N_ID_REASON_SLEEP_ALL)
}
