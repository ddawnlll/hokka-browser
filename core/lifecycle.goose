// ============================================================================
// core/lifecycle.goose — M4 Tab Lifecycle State Machine & Hokka Resource Ledger
// ============================================================================
//
// WHY
//   Hokka's identity is I1 ("the default state is letting go") and I3 ("memory
//   is a contract, not an outcome"): every tab has an explicit lifecycle state
//   and all CPU + GPU allocations are accounted in one visible ledger [M:HOKKA_LEDGER].
//
// WHAT
//   - Tab lifecycle states: Active, KeepAlive, Frozen, OnDisk, Discarded
//   - State transitions that release GPU texture budget on Freeze (keeping
//     Scene IR [M:I9]) and reset + trim_memory() on Discard [M:I1]
//   - Live HOKKA_LEDGER accounting and JSON serialization
//
// WHERE
//   core/hokka.goose ──calls──▶ core/lifecycle.goose (this file)
//                                │ owns  eng.tabs, eng.budget_bytes
//                                │ reads eng.nodes, eng.text_buf, eng.scene, eng.semantic
//
// INVARIANTS
//   - Freezing drops GPU pixel estimates while preserving Scene IR [M:I9].
//   - Parking (Freeze) also releases derived semantic caches; they rebuild
//     on demand from the retained DOM (Experiment 006, PARKED state).
//   - Discarding clears document buffers and invokes trim_memory() [M:I1].
//   - Budget accounting is deterministic and visible to the shell/CLI.
//
// MONOGRAPH   [M:I1] [M:I2] [M:I3] [M:I9] [M:M4] [M:HOKKA_LEDGER] [M:0.5.2§6.3]
// ============================================================================

import types;
import dom;
import l10n;

// Tab lifecycle states [M:M4] [M:0.5.2§6].
const TAB_ACTIVE:    u8 = 0;
const TAB_KEEPALIVE: u8 = 1;
const TAB_FROZEN:    u8 = 2;
const TAB_ONDISK:    u8 = 3;
const TAB_DISCARDED: u8 = 4;

// Tab lifecycle reason codes reported to the shell memory panel [M:M4].
const REASON_FRONT:         u8 = 0;
const REASON_KEEPALIVE:     u8 = 1;
const REASON_SWITCHED:      u8 = 2;
const REASON_IDLE:          u8 = 3;
const REASON_ONDISK:        u8 = 4;
const REASON_OPENED_ASLEEP: u8 = 5;
const REASON_SLEEP_ALL:     u8 = 6;

// Returns human-readable lifecycle state name.
fn tab_state_name(st: u8) -> const u8[:] {
    if st == TAB_ACTIVE { return "Active"; }
    if st == TAB_KEEPALIVE { return "KeepAlive"; }
    if st == TAB_FROZEN { return "Frozen"; }
    if st == TAB_ONDISK { return "OnDisk"; }
    "Discarded"
}

// Returns the localized lifecycle reason text for `reason` (#238).
// The strings live in the C99 catalog (i18n/catalogs/reason.*) so Goose and
// every native shell resolve the same words; see core/l10n.goose.
fn tab_reason_text(reason: u8) -> const u8[:] {
    localized_reason_text(reason)
}

// Registers a new tab in Active state and returns its tab_id (1-based).
fn tab_register(eng: Engine&, gpu_surface_bytes: u64) -> u32 {
    let tid = (eng.tabs.len as u32) + 1;
    eng.tabs.push(TabRecord {
        id: tid,
        state: TAB_ACTIVE,
        reason: REASON_FRONT,
        gpu_bytes: gpu_surface_bytes,
    });
    tid
}

// Transitions tab `tid` to `new_state`, applying Hokka's release policy [M:I1] [M:I9].
// Returns 1 on valid transition, 0 if `tid` is unknown.
fn tab_transition(eng: Engine&, tid: u32, new_state: u8) -> u32 {
    guard tid >= 1 && tid <= eng.tabs.len else { return 0; }
    let idx = (tid - 1) as i64;
    eng.tabs[idx].state = new_state;
    if new_state == TAB_ACTIVE {
        eng.tabs[idx].reason = REASON_FRONT;
    } else if new_state == TAB_KEEPALIVE {
        eng.tabs[idx].reason = REASON_KEEPALIVE;
    } else if new_state == TAB_FROZEN {
        eng.tabs[idx].reason = REASON_SWITCHED;
        // Pixels are disposable: release off-screen GPU textures first [M:I9].
        eng.tabs[idx].gpu_bytes = 0;
        // PARKED (Exp 006): semantic tree/text are derived from the retained
        // DOM, so release them and rebuild on demand via semantic_dirty.
        eng.semantic.clear();
        eng.sem_text.clear();
        eng.semantic_dirty = true;
    } else if new_state == TAB_ONDISK || new_state == TAB_DISCARDED {
        eng.tabs[idx].reason = REASON_ONDISK;
        eng.tabs[idx].gpu_bytes = 0;
        // Release document arenas and return pages to OS [M:I1].
        eng.nodes.clear();
        eng.slots.clear();
        eng.free_slots.clear();
        eng.text_buf.clear();
        eng.attrs.clear();
        eng.styles.clear();
        eng.grid_text.clear();
        eng.css_buf.clear();
        eng.css_rules.clear();
        eng.ext_css.clear();
        eng.font_faces.clear();
        eng.images.clear();
        eng.scripts.clear();
        eng.script_flags.clear();
        eng.scene.clear();
        eng.semantic.clear();
        eng.sem_text.clear();
        eng.styles.push(Style { .. });
        eng.doc_root = NONE_U32;
        let _ = trim_memory();
    }
    1
}

// Returns current lifecycle state of `tid`, or TAB_DISCARDED if unknown.
fn tab_get_state(eng: Engine&, tid: u32) -> u8 {
    guard tid >= 1 && tid <= eng.tabs.len else { return TAB_DISCARDED; }
    eng.tabs[(tid - 1) as i64].state
}

// Returns current lifecycle reason text of `tid`.
fn tab_get_reason(eng: Engine&, tid: u32) -> const u8[:] {
    guard tid >= 1 && tid <= eng.tabs.len else { return ""; }
    tab_reason_text(eng.tabs[(tid - 1) as i64].reason)
}

// Updates the reason code for `tid` (e.g., REASON_IDLE or REASON_OPENED_ASLEEP).
fn tab_set_reason(eng: Engine&, tid: u32, reason: u8) -> u32 {
    guard tid >= 1 && tid <= eng.tabs.len else { return 0; }
    eng.tabs[(tid - 1) as i64].reason = reason;
    1
}

// Returns accounted GPU bytes for `tid`.
fn tab_get_gpu_bytes(eng: Engine&, tid: u32) -> u64 {
    guard tid >= 1 && tid <= eng.tabs.len else { return 0; }
    eng.tabs[(tid - 1) as i64].gpu_bytes
}

// Updates accounted GPU bytes for `tid`.
fn tab_set_gpu_bytes(eng: Engine&, tid: u32, bytes: u64) -> u32 {
    guard tid >= 1 && tid <= eng.tabs.len else { return 0; }
    eng.tabs[(tid - 1) as i64].gpu_bytes = bytes;
    1
}

// Freezes all background TAB_ACTIVE tabs (except `active_tid` and KeepAlive tabs) [M:I1] [M:M4].
// NOTE (Exp 006): this path does NOT release semantic caches. The single Engine
// currently holds the active tab's document, so clearing derived caches here
// would release the foreground document's data, not a background tab's.
// Returns the number of tabs transitioned to Frozen.
fn tabs_sleep_background(eng: Engine&, active_tid: u32) -> u32 {
    var count: u32 = 0;
    for i in eng.tabs.len {
        let tid = eng.tabs[i].id;
        if tid == active_tid { continue; }
        if eng.tabs[i].state == TAB_ACTIVE {
            eng.tabs[i].state = TAB_FROZEN;
            eng.tabs[i].reason = REASON_SLEEP_ALL;
            eng.tabs[i].gpu_bytes = 0;
            count += 1;
        }
    }
    count
}

// Adopted decoded-image bytes from host metadata (RGBA8 per pixel) [M:M1c].
// SKIP: in-flight reservations (reserved, not yet adopted on macOS) live only
// in core/image.c and are not visible here; adopted bytes are the stable,
// auditable figure the ledger can count without a new export [M:Y8].
fn adopted_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}

// Adopted decoded-image RECORD count, under the exact gate
// `adopted_image_bytes` charges bytes by (img_id/nat_w/nat_h
// nonzero) — the count twin of that figure (batch 90, #206).
fn adopted_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}

// Failed decoded-image RECORD count: records whose host decode
// stamp failed (`failed != 0`, the word the batch-55 per-record
// read answers), under no other gate term — a failed record
// stamped with adopted-looking dimensions still counts here AND
// under `adopted_image_count`, whose gate has no `failed` term
// (batch 91, #206).
fn failed_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        if eng.images[i].failed != 0 {
            b += 1;
        }
    }
    b
}

// Decoded-image bytes from host metadata (RGBA8 per decoded
// pixel): the decoded-dims twin of `adopted_image_bytes` (batch
// 92, #206). Under the EXACT adopted gate (img_id/nat_w/nat_h
// nonzero — no `failed` term, no `dec_w`/`dec_h` term), each
// passing record charges `dec_w*dec_h*4` instead of the natural
// `nat_w*nat_h*4` op 194 charges. A record decoded at natural
// size answers identically under both figures; a record decoded
// smaller (or restamped to a zero decoded dim) answers here and
// not under op 194 — the separation the batch-92 read exists for.
fn decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}

// Decoded-image RECORD count, under the exact
// `adopted_image_bytes` gate PLUS both decoded dims nonzero —
// the count twin of `decoded_image_bytes` (batch 92, #206). The
// both-dims terms separate "adopted, decoded pixels stand" from
// "adopted at zero decoded bytes" (a record restamped to dec_w 0
// still counts under `adopted_image_count` but not here; dec_h
// nonzero alone does not count either).
fn decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}

// Failed-image bytes at NATURAL dims (RGBA8 per pixel): the
// failed-gate twin of `adopted_image_bytes` (batch 93, #206).
// Under the EXACT `failed_image_count` gate (failed != 0 — NO
// img_id term, NO nat term, NO dec term), each passing record
// charges `nat_w*nat_h*4`. A failed record stamped with zero
// natural dims charges a zero term here while still counting
// under op 211; a failed record at img_id 0 charges here while
// falling OUT of `adopted_image_bytes` op 194 (pinned
// separation — the gates differ, never repaired).
fn failed_image_natural_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}

// Failed-image bytes at DECODED dims (RGBA8 per decoded pixel):
// the decoded-dims twin of `failed_image_natural_bytes`
// (batch 93, #206). Under the SAME exact failed gate, each
// passing record charges `dec_w*dec_h*4` instead of the natural
// figure op 214 charges. A record decoded smaller separates
// the two figures; a record restamped to a zero decoded dim
// charges a zero term here while op 214 stays pinned (pinned
// asymmetry — no dec term in the gate).
fn failed_image_decoded_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}

// Failed DECODED-image RECORD count: records passing the exact
// `failed_image_count` gate (failed != 0 — NO img_id term, NO nat
// term) whose decoded dims are BOTH nonzero — the count twin of
// `failed_image_decoded_bytes` (batch 94, #206), exactly as
// `decoded_image_count` op 213 twins `adopted_image_count` op 209
// on the adopted gate. The both-dims terms separate "failed,
// decoded pixels stand" from "failed at zero decoded bytes" (a
// record restamped to dec_w 0 still counts under
// `failed_image_count` op 211 but not here; dec_h nonzero alone
// does not count either, and symmetrically for dec_h 0).
fn failed_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}

// Failed NATURAL-image RECORD count: records passing the exact
// `failed_image_count` gate (failed != 0 — NO img_id term, NO dec
// term) whose natural dims are BOTH nonzero — the count twin of
// `failed_image_natural_bytes` (batch 95, #206), exactly as
// `failed_decoded_image_count` op 216 twins
// `failed_image_decoded_bytes` op 215 on the decoded dims. The
// both-dims terms separate "failed, natural dims stamped" from
// "failed at zero natural bytes" (a record restamped to nat_w 0
// still counts under `failed_image_count` op 211 but not here;
// nat_h nonzero alone does not count either, and symmetrically
// for nat_h 0).
fn failed_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}

// Failed∩adopted image RECORD count: records passing the exact
// `failed_image_count` gate (failed != 0) INTERSECTED with the
// exact `adopted_image_count` gate (img_id/nat_w/nat_h nonzero —
// NO dec term) — the count twin batch 91 left unanswered for the
// pinned overlap (batch 96, #206). The intersection separates
// "failed AND adopted — the overlap record" from "failed at
// img_id 0" (a record restamped to img_id 0 still counts under
// `failed_natural_image_count` op 217 but not here) and from
// "adopted not-failed" (a record restamped to failed 0 still
// counts under `adopted_image_count` op 209 but not here); a zero
// natural dim drops the record from this count with both parent
// counts, while a zero decoded dim leaves it standing (the dec
// separation — the record still counts here while
// `failed_decoded_image_count` op 216 falls).
fn failed_adopted_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}

// Failed∩adopted DECODED image RECORD count: records passing the
// exact `failed_image_count` gate (failed != 0) INTERSECTED with
// the exact `adopted_image_count` gate (img_id/nat_w/nat_h
// nonzero) AND the exact decoded-dims terms (dec_w/dec_h nonzero)
// — the decoded-dims count twin batch 96 left unanswered for the
// pinned overlap (batch 97, #206). The intersections separate
// "failed AND adopted with decoded pixels standing — the overlap
// record decoded" from "failed∩adopted at dec_w 0" (a record
// restamped to dec_w 0 still counts under
// `failed_adopted_image_count` op 218 but not here), from "failed
// decoded at img_id 0" (a record restamped to img_id 0 still
// counts under `failed_decoded_image_count` op 216 but not here)
// and from "adopted decoded not-failed" (a record restamped to
// failed 0 still counts under `decoded_image_count` op 213 but
// not here); a zero natural dim drops the record from this count
// with both parent counts, while a zero decoded dim drops it from
// this count and ops 213/216 while op 218 stays standing (the dec
// separation — the record still counts under op 218 while this
// count falls).
fn failed_adopted_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 &&
           im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}

// Failed∩adopted NATURAL-image BYTES (RGBA8 per pixel): the
// natural-dims byte twin of `failed_adopted_image_count`
// (batch 98, #206). Under the EXACT intersection gate (failed
// != 0 AND img_id/nat_w/nat_h nonzero — NO dec term), each
// passing record charges `nat_w*nat_h*4`. The intersection
// separates "failed AND adopted — the overlap record weighed"
// from op 214's failed-family sum (which still charges a failed
// record at img_id 0 — pinned separation) and from op 194's
// adopted-family sum (which still charges an adopted not-failed
// record — pinned separation); a zero natural dim drops the
// record with both parent sums, while a zero decoded dim leaves
// it standing (the dec separation — the record still charges
// here while `failed_adopted_decoded_image_count` op 219 falls).
fn failed_adopted_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}

// Failed∩adopted DECODED-image BYTES (RGBA8 per decoded pixel):
// the decoded-dims byte twin of `failed_adopted_image_count`
// (batch 96) / `failed_adopted_natural_image_bytes` (batch 98,
// #206). Under the EXACT intersection gate (failed != 0 AND
// img_id/nat_w/nat_h nonzero — NO separate dec-nonzero term: a
// zero decoded dim charges a zero term, exactly as ops 212/215
// charge it), each passing record charges `dec_w*dec_h*4`. The
// intersection separates "failed AND adopted — the overlap record
// weighed at decoded dims" from op 215's failed-family sum (which
// still charges a failed record at img_id 0 — pinned separation)
// and from op 212's adopted-family sum (which still charges an
// adopted not-failed record — pinned separation); a zero natural
// dim drops the record with both parent sums, while a zero
// decoded dim zeroes only the byte term (the byte-twin separation
// — the record still weighs its natural bytes under op 220 while
// this sum stands at 0).
fn failed_adopted_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}

// Failed-with-img_id image RECORD count: records passing the exact
// `failed_image_count` gate (failed != 0 — NO nat term, NO dec
// term) carrying a nonzero `img_id` — the identity-dims count twin
// batch 91/94/95 left unanswered for the failed family (batch 100,
// #206), exactly as `failed_decoded_image_count` op 216 twins the
// decoded dims and `failed_natural_image_count` op 217 twins the
// natural dims. The `img_id` term separates "failed, adopted
// identity stamped" from "failed at img_id 0" (a record restamped
// to img_id 0 still counts under ops 211/216/217 but not here);
// NO nat term separates it from `failed_adopted_image_count`
// op 218 (a record restamped to nat_w 0 still counts here while
// op 218 falls — the nat separation); NO dec term separates it
// from op 219/op 216 (a record restamped to dec_w 0 still counts
// here while ops 216/219 fall — the dec separation). This count
// is the parent of op 218: every failed∩adopted record passes
// here, and the records standing here at a zero natural dim are
// exactly the ones op 218 cannot see.
fn failed_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}

// Failed-with-img_id DECODED image RECORD count: records passing
// the exact `failed_image_count` gate (failed != 0) carrying a
// nonzero `img_id` whose decoded dims are BOTH nonzero — NO nat
// term — the decoded-dims count twin of `failed_id_image_count`
// (batch 101, #206), exactly as `failed_adopted_decoded_image_count`
// op 219 twins `failed_adopted_image_count` op 218 on the
// intersection. The `img_id` term separates it from
// `failed_decoded_image_count` op 216 (a record restamped to
// img_id 0 still counts there while this falls); the dec terms
// separate it from op 222 (a record restamped to dec_w 0 still
// counts there while this falls); NO nat term separates it from
// op 219 (a record restamped to nat_w 0 still counts here while
// op 219 falls — the nat separation). This count is the decoded
// subset of op 222 and the parent of op 219.
fn failed_id_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}

// Failed-with-img_id DECODED image BYTES (RGBA8 per decoded
// pixel): records passing the exact `failed_image_count` gate
// (failed != 0) carrying a nonzero `img_id`, each charging
// `dec_w*dec_h*4` — NO nat term, NO dec-nonzero term (a zero
// decoded dim charges a zero term, exactly as ops 212/215/221
// charge it) — the decoded-dims byte twin of
// `failed_id_decoded_image_count` (batch 102, #206), exactly as
// `failed_adopted_decoded_image_bytes` op 221 twins
// `failed_adopted_decoded_image_count` op 219 on the intersection.
// The `img_id` term separates it from
// `failed_image_decoded_bytes` op 215 (a record restamped to
// img_id 0 still charges there while this falls to 0); NO nat
// term separates it from op 221 (a record restamped to nat_w 0
// still charges here while op 221 falls — the nat separation).
// This sum is the byte twin of op 223 and the parent of op 221.
fn failed_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}

// Failed-with-img_id NATURAL image BYTES (RGBA8 per natural
// pixel): records passing the exact `failed_image_count` gate
// (failed != 0) carrying a nonzero `img_id`, each charging
// `nat_w*nat_h*4` — NO dec term, NO nat-nonzero term (a zero
// natural dim charges a zero term, exactly as ops 214/220 charge
// it) — the natural-dims byte twin of
// `failed_id_decoded_image_bytes` (batch 103, #206), exactly as
// `failed_adopted_natural_image_bytes` op 220 twins
// `failed_adopted_decoded_image_bytes` op 221 on the intersection.
// The `img_id` term separates it from
// `failed_image_natural_bytes` op 214 (a record restamped to
// img_id 0 still charges there while this falls to 0); NO
// nat-nonzero term separates it from op 220 (a record restamped
// to nat_w 0 charges a zero term here while op 220 drops it —
// the nat separation); NO dec term separates it from op 224 (a
// record restamped to dec_w 0 still charges here while op 224
// falls to 0 — the dec separation). This sum is the natural-dims
// twin of op 224 and the parent of op 220.
fn failed_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}

// Failed-with-img_id NATURAL image RECORD count: records passing
// the exact `failed_image_count` gate (failed != 0) carrying a
// nonzero `img_id` whose natural dims are BOTH nonzero — NO dec
// term — the natural-dims count twin of
// `failed_id_decoded_image_count` (batch 104, #206), exactly as
// `failed_natural_image_count` op 217 twins
// `failed_decoded_image_count` op 216 on the failed gate. The
// `img_id` term separates it from op 217 (a record restamped to
// img_id 0 still counts there while this falls to 0); the nat
// terms separate it from op 222 (a record restamped to nat_w 0
// still counts there while this falls — the nat separation); NO
// dec term separates it from op 223 (a record restamped to dec_w
// 0 still counts here while op 223 falls — the dec separation).
// This count has the exact gate of `failed_adopted_image_count`
// op 218 (failed∩adopted) — pinned equality on every stamp — and
// is the count twin of op 225.
fn failed_id_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
// Failed-with-img_id BOTH-dims image RECORD count: records
// passing the exact `failed_image_count` gate (failed != 0)
// carrying a nonzero `img_id` whose natural dims are BOTH
// nonzero AND whose decoded dims are BOTH nonzero — the
// both-dims count twin of `failed_id_natural_image_count`
// op 226 / `failed_id_decoded_image_count` op 223 (batch 105,
// #206), exactly as `failed_adopted_decoded_image_count`
// op 219 twins `failed_adopted_image_count` op 218 on the
// intersection. The nat terms separate it from op 223 (a
// record restamped to nat_w 0 still counts there while this
// falls — the nat separation); the dec terms separate it
// from op 226 (a record restamped to dec_w 0 still counts
// there while this falls — the dec separation); the `img_id`
// term separates it from ops 217/216. This count has the
// exact gate of `failed_adopted_decoded_image_count` op 219
// (failed∩adopted decoded) — pinned equality on every stamp.
fn failed_id_nat_dec_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Failed-with-img_id BOTH-dims NATURAL image BYTES (RGBA8 per
// natural pixel): records passing the exact
// `failed_image_count` gate (failed != 0) carrying a nonzero
// `img_id` whose natural dims are BOTH nonzero AND whose
// decoded dims are BOTH nonzero, each charging nat_w*nat_h*4
// — the both-dims natural-bytes twin of
// `failed_id_nat_dec_image_count` op 227 (batch 106, #206),
// exactly as `failed_id_natural_image_bytes` op 225 twins
// `failed_id_natural_image_count` op 226. The dec terms
// separate it from op 225 (a record restamped to dec_w 0
// still charges there while this drops it — the dec
// separation); the nat terms separate it from op 224's
// decoded charge; the `img_id` term separates it from op 214.
// This sum has the exact gate of
// `failed_id_nat_dec_image_count` op 227 — pinned equality
// of the gate on every stamp — and charges natural bytes
// where `failed_adopted_decoded_image_bytes` op 221 (same
// intersection gate) charges decoded bytes.
fn failed_id_nat_dec_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed-with-img_id BOTH-dims DECODED image BYTES (RGBA8 per
// decoded pixel): records passing the exact
// `failed_image_count` gate (failed != 0) carrying a nonzero
// `img_id` whose natural dims are BOTH nonzero AND whose
// decoded dims are BOTH nonzero, each charging dec_w*dec_h*4
// — the both-dims decoded-bytes twin of
// `failed_id_nat_dec_natural_image_bytes` op 228 (batch 107,
// #206), exactly as `failed_id_decoded_image_bytes` op 224
// twins `failed_id_natural_image_bytes` op 225. The nat terms
// separate it from op 224 (a record restamped to nat_w 0
// still charges there while this drops it — the nat
// separation); the dec terms separate it from op 228's
// natural charge; the `img_id` term separates it from op 215.
// This sum has the exact gate of
// `failed_id_nat_dec_image_count` op 227 /
// `failed_id_nat_dec_natural_image_bytes` op 228 — pinned
// equality of the gate on every stamp — and charges decoded
// bytes where op 228 charges natural bytes; op 221 is the
// same gate reached by intersection charging the same
// decoded figure (pinned equality — neither substitutes for
// the identity-gated family read).
fn failed_id_nat_dec_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Adopted BOTH-dims NATURAL image BYTES (RGBA8 per natural
// pixel): records passing the exact `adopted_image_bytes` gate
// (img_id/nat_w/nat_h nonzero) whose decoded dims are BOTH
// nonzero, each charging nat_w*nat_h*4 — NO failed term — the
// both-dims natural-bytes twin of `decoded_image_count` op 213's
// gate charging natural bytes (batch 108, #206), exactly as
// `failed_id_nat_dec_natural_image_bytes` op 228 twins
// `failed_id_nat_dec_image_count` op 227 inside the failed
// family. The dec terms separate it from op 194 (a record
// restamped to dec_w 0 still charges there while this drops it
// — the dec separation); the natural charge separates it from
// op 212 (same adopted gate, decoded charge); NO failed term
// separates it from op 228 (an adopted not-failed record at
// both dims weighs here at 800 while op 228 stands at 0 — the
// failed-toggle control). This sum has the exact gate of
// `decoded_image_count` op 213 — pinned equality of the gate
// on every stamp — and charges natural bytes where op 212
// charges decoded bytes.
fn adopted_nat_dec_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Adopted BOTH-dims DECODED image BYTES (RGBA8 per decoded
// pixel): records passing the exact `adopted_image_bytes` gate
// (img_id/nat_w/nat_h nonzero) whose decoded dims are BOTH
// nonzero, each charging dec_w*dec_h*4 — NO failed term — the
// both-dims decoded-bytes twin of
// `adopted_nat_dec_natural_image_bytes` op 230 (batch 109,
// #206), exactly as `failed_id_nat_dec_decoded_image_bytes`
// op 229 twins op 228 inside the failed family. The dec terms
// separate it from op 212 (a record restamped to dec_w 0
// charges a zero term there while this drops it — the dec
// separation); the decoded charge separates it from op 230
// (same gate, natural charge); NO failed term separates it
// from op 229 (an adopted not-failed record at both dims
// weighs here at 160 while op 229 stands at 0 — the
// failed-toggle control). This sum has the exact gate of
// `decoded_image_count` op 213 /
// `adopted_nat_dec_natural_image_bytes` op 230 — pinned
// equality of the gate on every stamp — and charges decoded
// bytes where op 230 charges natural bytes.
fn adopted_nat_dec_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed BOTH-dims image RECORD count: records passing the
// exact `failed_image_count` gate (failed != 0 — NO img_id
// term) whose natural dims are BOTH nonzero AND whose decoded
// dims are BOTH nonzero — the both-dims count twin of
// `failed_decoded_image_count` op 216 /
// `failed_natural_image_count` op 217 (batch 110, #206),
// exactly as `failed_id_nat_dec_image_count` op 227 twins
// op 223/op 226 inside the failed-with-img_id family. The nat
// terms separate it from op 216 (a record restamped to nat_w
// 0 still counts there while this falls — the nat
// separation); the dec terms separate it from op 217 (a
// record restamped to dec_w 0 still counts there while this
// falls — the dec separation); NO img_id term separates it
// from op 227 (a failed record at img_id 0 still counts here
// while op 227 falls — the img_id separation). This count is
// the parent of op 227.
fn failed_nat_dec_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Failed BOTH-dims NATURAL image BYTES (RGBA8 per natural
// pixel): records passing the exact `failed_image_count` gate
// (failed != 0 — NO img_id term) whose natural dims are BOTH
// nonzero AND whose decoded dims are BOTH nonzero, each
// charging nat_w*nat_h*4 — the natural-bytes twin of
// `failed_nat_dec_image_count` op 232 (batch 111, #206),
// exactly as `failed_id_nat_dec_natural_image_bytes` op 228
// twins `failed_id_nat_dec_image_count` op 227 inside the
// failed-with-img_id family. The img_id term separates it
// from op 228 (a failed record at img_id 0 charges here at 36
// while op 228 falls — the img_id separation); the dec terms
// separate it from op 214 (a record restamped to dec_w 0 still
// charges there while this drops it — the dec separation);
// the natural charge separates it from op 215's decoded
// charge on the failed gate. This sum has the exact gate of
// `failed_nat_dec_image_count` op 232 — pinned equality of
// the gate on every stamp — and charges natural bytes where
// op 232 counts records.
fn failed_nat_dec_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed BOTH-dims DECODED image BYTES (RGBA8 per decoded
// pixel): records passing the exact `failed_image_count` gate
// (failed != 0 — NO img_id term) whose natural dims are BOTH
// nonzero AND whose decoded dims are BOTH nonzero, each
// charging dec_w*dec_h*4 — the decoded-bytes twin of
// `failed_nat_dec_natural_image_bytes` op 233 (batch 112, #206),
// exactly as `failed_id_nat_dec_decoded_image_bytes` op 229
// twins `failed_id_nat_dec_natural_image_bytes` op 228 inside
// the failed-with-img_id family. The img_id term separates it
// from op 229 (a failed record at img_id 0 charges here at 24
// while op 229 falls — the img_id separation); the nat terms
// separate it from op 215 (a record restamped to nat_w 0 still
// charges there while this drops it — the nat separation);
// the decoded charge separates it from op 233's natural charge
// on the failed gate. This sum has the exact gate of
// `failed_nat_dec_image_count` op 232 — pinned equality of
// the gate on every stamp — and charges decoded bytes where
// op 232 counts records.
fn failed_nat_dec_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed DECODED-gated NATURAL image BYTES (RGBA8 per natural
// pixel): records passing the exact `failed_image_count` gate
// (failed != 0 — NO img_id term, NO nat-nonzero terms) whose
// decoded dims are BOTH nonzero, each charging nat_w*nat_h*4 —
// the natural-bytes twin of `failed_decoded_image_count` op 216
// (batch 113, #206), exactly as `failed_image_natural_bytes`
// op 214 twins `failed_image_count` op 211 on the failed gate.
// The dec terms separate it from op 214 (a record restamped to
// dec_w 0 still charges there at 100 while this drops it — the
// dec separation); the img_id term separates it from op 225
// (a failed record at img_id 0 charges here at 36 while op 225
// falls — the img_id separation); NO nat-nonzero terms separate
// it from op 233 (a record restamped to nat_w 0 charges a zero
// term here while falling out of op 233 — the nat separation);
// the natural charge separates it from op 215's decoded charge
// on the failed gate. This sum has the exact gate of
// `failed_decoded_image_count` op 216 — pinned equality of the
// gate on every stamp — and charges natural bytes where op 216
// counts records.
fn failed_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed DECODED-gated DECODED image BYTES (RGBA8 per decoded
// pixel): records passing the exact `failed_image_count` gate
// (failed != 0 — NO img_id term, NO nat-nonzero terms) whose
// decoded dims are BOTH nonzero, each charging dec_w*dec_h*4 —
// the decoded-bytes twin of `failed_decoded_natural_image_bytes`
// op 235 (batch 114, #206), exactly as
// `failed_id_decoded_image_bytes` op 224 twins
// `failed_id_natural_image_bytes` op 225 inside the
// failed-with-img_id family. The dec terms separate it from
// op 215 (a record restamped to dec_w 0 charges a zero term
// there while falling here — the dec separation); the img_id
// term separates it from op 224 (a failed record at img_id 0
// charges here at 24 while op 224 falls — the img_id
// separation); NO nat-nonzero terms separate it from op 234
// (a record restamped to nat_w 0 still charges its decoded
// bytes here in full while falling out of op 234 — the nat
// separation); the decoded charge separates it from op 235's
// natural charge on the same gate. This sum has the exact
// gate of `failed_decoded_image_count` op 216 — pinned
// equality of the gate on every stamp — and charges decoded
// bytes where op 216 counts records.
fn failed_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed NATURAL-gated DECODED image BYTES (RGBA8 per decoded
// pixel): records passing the exact `failed_image_count` gate
// (failed != 0 — NO img_id term, NO dec-nonzero terms) whose
// natural dims are BOTH nonzero, each charging dec_w*dec_h*4 —
// the decoded-charge twin of `failed_natural_image_count` op 217
// (batch 115, #206), exactly as `failed_image_decoded_bytes`
// op 215 twins `failed_image_natural_bytes` op 214 on the failed
// gate (the natural-charge twin would be value-identical to
// op 214, so the decoded charge is the first real cell). The
// nat terms separate it from op 236 (a record restamped to
// nat_w 0 falls here while standing there at 84 — the nat
// separation); the dec terms separate it from op 215 (a record
// restamped to dec_w 0 charges a zero term BOTH places — pinned
// equality of the charge there) while separating it from op 234
// (the same record falls out of op 234 while charging its zero
// term here — the dec separation); the img_id term separates it
// from op 224 (a failed record at img_id 0 charges here at 24
// while op 224 falls — the img_id separation); NO dec-nonzero
// terms separate it from op 236's decoded gate. This sum has
// the exact gate of `failed_natural_image_count` op 217 —
// pinned equality of the gate on every stamp — and charges
// decoded bytes where op 217 counts records.
fn failed_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed-with-img_id DECODED-gated NATURAL image BYTES (RGBA8
// per natural pixel): records passing the exact
// `failed_image_count` gate (failed != 0) carrying a nonzero
// `img_id` whose decoded dims are BOTH nonzero — NO nat-nonzero
// term — each charging nat_w*nat_h*4 — the natural-bytes twin of
// `failed_id_decoded_image_count` op 223 (batch 116, #206),
// exactly as `failed_decoded_natural_image_bytes` op 235 twins
// `failed_decoded_image_count` op 216 inside the failed family.
// The img_id term separates it from op 235 (a failed record at
// img_id 0 charges there at 36 while falling here — the img_id
// separation); the dec terms separate it from op 225 (a record
// restamped to dec_w 0 still charges there at 100 while this
// drops it — the dec separation); NO nat-nonzero terms separate
// it from op 228 (a record restamped to nat_w 0 charges a zero
// term here while falling out of op 228 — the nat separation);
// the natural charge separates it from op 224's decoded charge
// on the failed-with-img_id family. This sum has the exact gate
// of `failed_id_decoded_image_count` op 223 — pinned equality
// of the gate on every stamp — and charges natural bytes where
// op 223 counts records.
fn failed_id_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed-with-img_id DECODED-gated DECODED image BYTES (RGBA8
// per decoded pixel): records passing the exact
// `failed_image_count` gate (failed != 0) carrying a nonzero
// `img_id` whose decoded dims are BOTH nonzero — NO nat-nonzero
// term — each charging dec_w*dec_h*4 — the decoded-bytes twin of
// `failed_id_decoded_natural_image_bytes` op 238 (batch 117,
// #206), exactly as `failed_decoded_decoded_image_bytes` op 236
// twins `failed_decoded_natural_image_bytes` op 235 inside the
// failed family. The img_id term separates it from op 236 (a
// failed record at img_id 0 charges there at 24 while falling
// here — the img_id separation); NO nat-nonzero terms separate
// it from op 229 (a record restamped to nat_w 0 still charges
// its decoded bytes here in full while falling out of op 229 —
// the nat separation); the dec terms separate it from op 224
// (a record restamped to dec_w 0 charges a zero term there
// while falling here — the dec separation); the decoded charge
// separates it from op 238's natural charge on the same gate
// (the same failed stamps weigh 84 here while weighing 100
// under op 238 — the twins separate only when nat != dec).
// This sum has the exact gate of
// `failed_id_decoded_image_count` op 223 — pinned equality of
// the gate on every stamp — and charges decoded bytes where
// op 223 counts records.
fn failed_id_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed-with-img_id NATURAL-gated DECODED image BYTES (RGBA8
// per decoded pixel): records passing the exact
// `failed_image_count` gate (failed != 0) carrying a nonzero
// `img_id` whose natural dims are BOTH nonzero — NO dec-nonzero
// term — each charging dec_w*dec_h*4 — the decoded-bytes twin of
// `failed_natural_decoded_image_bytes` op 237 (batch 118, #206),
// exactly as `failed_id_decoded_decoded_image_bytes` op 239
// twins `failed_id_decoded_natural_image_bytes` op 238 inside
// the failed-with-img_id family. The img_id term separates it
// from op 237 (a failed record at img_id 0 charges there at 24
// while falling here — the img_id separation); the nat terms
// separate it from op 224 (a record restamped to nat_w 0 still
// charges there in full while falling here — the nat
// separation); NO dec-nonzero terms separate it from op 239
// (a record restamped to dec_w 0 falls out of op 239 while
// charging a zero term here — the dec separation); the nat
// gate separates it from op 239 on the same charge (a record
// at nat_w 0 charges 84 under op 239 while falling here).
// This sum has the exact gate of
// `failed_id_natural_image_count` op 226 — pinned equality of
// the gate on every stamp — and charges decoded bytes where
// op 226 counts records.
fn failed_id_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed NATURAL-gated NATURAL image BYTES (RGBA8 per natural
// pixel): records passing the exact `failed_image_count` gate
// (failed != 0 — NO img_id term, NO dec-nonzero terms) whose
// natural dims are BOTH nonzero, each charging nat_w*nat_h*4 —
// the natural-charge twin of `failed_natural_decoded_image_bytes`
// op 237 (batch 119, #206), exactly as `failed_id_natural_image_bytes`
// op 225 twins `failed_image_natural_bytes` op 214 on the img_id
// gate. The nat terms separate it from op 214 (a record restamped
// to nat_w 0 charges a zero term there while falling here — the
// nat separation); NO dec-nonzero terms separate it from op 233
// (a record restamped to dec_w 0 still weighs its natural bytes
// here in full while falling out of op 233 — the dec separation);
// NO img_id term separates it from op 225 (a failed record at
// img_id 0 still weighs its natural bytes here in full while
// falling out of op 225 — the img_id separation); the natural
// charge separates it from op 237's decoded charge on the same
// gate (the same failed stamps weigh 100 here while weighing 84
// under op 237 — the twins separate only when nat != dec). This
// sum has the exact gate of `failed_natural_image_count` op 217 —
// pinned equality of the gate on every stamp — and charges
// natural bytes where op 217 counts records.
fn failed_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed-with-img_id NATURAL-gated NATURAL image BYTES (RGBA8 per
// natural pixel): records passing the exact `failed_image_count`
// gate (failed != 0) carrying a nonzero `img_id` whose natural
// dims are BOTH nonzero — NO dec-nonzero terms — each charging
// nat_w*nat_h*4 — the natural-charge twin of
// `failed_id_natural_decoded_image_bytes` op 240 (batch 120,
// #206), exactly as `failed_natural_natural_image_bytes` op 241
// twins `failed_natural_decoded_image_bytes` op 237 inside the
// failed family. The img_id term separates it from op 241 (a
// failed record at img_id 0 weighs its natural bytes there in
// full at 36 while falling here — the img_id separation); the nat
// terms separate it from op 225 (a record restamped to nat_w 0
// charges a zero term there while falling here — the nat
// separation); NO dec-nonzero terms separate it from op 228 (a
// record restamped to dec_w 0 still weighs its natural bytes
// here in full while falling out of op 228 — the dec separation);
// the natural charge separates it from op 240's decoded charge on
// the same gate (the same failed stamps weigh 100 here while
// weighing 84 under op 240 — the twins separate only when
// nat != dec). This sum has the exact gate of
// `failed_id_natural_image_count` op 226 — pinned equality of the
// gate on every stamp — and charges natural bytes where op 226
// counts records.
fn failed_id_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// With-img_id image RECORD count: records carrying a nonzero
// `img_id` — NO failed term, NO nat term, NO dec term — the
// identity-gate parent of `adopted_image_count` op 209 (batch
// 90) and `failed_id_image_count` op 222 (batch 100, #206),
// exactly as `failed_image_count` op 211 is the failed-gate
// parent of the failed family. The `img_id` term separates
// it from op 211 (a failed record restamped to img_id 0
// still counts there while falling here); NO failed term
// separates it from op 222 (an adopted not-failed record
// counts here at once while op 222 stands at 0 — the failed
// separation, inverted); NO nat term separates it from
// op 209 (a record restamped to nat_w 0 still counts here
// while op 209 falls — the nat separation); NO dec term
// separates it from op 213 (a record restamped to dec_w 0
// still counts here while op 213 falls — the dec
// separation). This count is the parent of ops 209/222.
fn id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 {
            b += 1;
        }
    }
    b
}
// With-img_id NATURAL image BYTES (RGBA8 per natural pixel):
// records carrying a nonzero `img_id` — NO failed term, NO
// nat-nonzero terms, NO dec-nonzero terms — each charging
// nat_w*nat_h*4 — the natural-bytes twin of `id_image_count`
// op 243 (batch 122, #206), exactly as
// `failed_id_natural_image_bytes` op 225 twins
// `failed_id_image_count` op 222 inside the failed family.
// The `img_id` term separates it from op 214 (a failed
// record restamped to img_id 0 still weighs there while
// falling here); NO failed term separates it from op 225
// (an adopted not-failed record weighs here at once at 800
// while op 225 stands at 0 — the failed separation,
// inverted); NO nat-nonzero term separates it from op 194
// (a record restamped to nat_w 0 charges a zero term here
// while falling out of op 194 — the nat separation); NO
// dec-nonzero term separates it from op 228 (a record
// restamped to dec_w 0 still weighs here in full — the dec
// separation). This sum is the identity-gate parent of
// ops 194/225 and the byte twin of op 243.
fn id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// With-img_id DECODED image BYTES (RGBA8 per decoded pixel):
// records carrying a nonzero `img_id` — NO failed term, NO
// nat-nonzero terms, NO dec-nonzero terms — each charging
// dec_w*dec_h*4 — the decoded-bytes twin of `id_natural_image_bytes`
// op 244 (batch 123, #206), exactly as
// `failed_id_decoded_image_bytes` op 224 twins
// `failed_id_natural_image_bytes` op 225 inside the failed family.
// The `img_id` term separates it from op 215 (a failed
// record restamped to img_id 0 still weighs there while
// falling here); NO failed term separates it from op 224
// (an adopted not-failed record weighs here at once at 160
// while op 224 stands at 0 — the failed separation,
// inverted); NO nat-nonzero term separates it from op 212
// (a record restamped to nat_w 0 still weighs its decoded
// bytes here in full while falling out of op 212 — the nat
// separation); NO dec-nonzero term separates it from op 229
// (a record restamped to dec_w 0 charges a zero term here
// while falling out of op 229 — the dec separation). This
// sum is the identity-gate parent of ops 212/224 and the
// decoded twin of op 244.
fn id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// With-img_id DECODED image RECORD count: records carrying a
// nonzero `img_id` AND both decoded dims nonzero — NO failed
// term, NO nat-nonzero terms — each counting 1 — the
// decoded-dims count twin of `id_decoded_image_bytes`
// op 245 (batch 124, #206), exactly as
// `failed_id_decoded_image_count` op 223 twins
// `failed_image_decoded_bytes` op 215 on the failed gate.
// The `img_id` term separates it from op 216 (a failed
// record restamped to img_id 0 still counts there while
// falling here); NO failed term separates it from op 223
// (an adopted not-failed record counts here at once while
// op 223 stands at 0 — the failed separation, inverted);
// NO nat-nonzero term separates it from op 213
// (a record restamped to nat_w 0 still counts here while
// falling out of op 213 — the nat separation); the dec
// terms separate it from op 243 (a record restamped to
// dec_w 0 still counts there while falling here — the dec
// separation). This count is the decoded-dims subset of
// op 243 and the count twin of op 245.
fn id_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// With-img_id DECODED-gated NATURAL image BYTES (RGBA8 per
// natural pixel): records carrying a nonzero `img_id` whose
// decoded dims are BOTH nonzero — NO failed term, NO
// nat-nonzero terms — each charging nat_w*nat_h*4 — the
// natural-bytes twin of `id_decoded_image_count` op 246
// (batch 125, #206), exactly as
// `failed_id_decoded_natural_image_bytes` op 238 twins
// `failed_decoded_natural_image_bytes` op 235 on the img_id
// term inside the failed family. The `img_id` term separates
// it from op 235 (a failed record at img_id 0 charges there
// at 36 while falling here — the img_id separation); NO
// failed term separates it from op 238 (an adopted
// not-failed record weighs here at once at 800 while op 238
// stands at 0 — the failed separation, inverted); the dec
// terms separate it from op 244 (a record restamped to
// dec_w 0 still weighs there at 900 while falling here —
// the dec separation); NO nat-nonzero terms separate it
// from op 230 (a record restamped to nat_w 0 charges a zero
// term here while falling out of op 230 — the nat
// separation); the natural charge separates it from op
// 245's decoded charge on the img_id-only gate (the same
// stamps weigh 800 here while weighing 160 under op 245 —
// the charge separation). This sum has the exact gate of
// `id_decoded_image_count` op 246 — pinned equality of the
// gate on every stamp — and charges natural bytes where
// op 246 counts records.
fn id_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// With-img_id DECODED-gated DECODED image BYTES (RGBA8 per
// decoded pixel): records carrying a nonzero `img_id` whose
// decoded dims are BOTH nonzero — NO failed term, NO
// nat-nonzero terms — each charging dec_w*dec_h*4 — the
// decoded-bytes twin of `id_decoded_natural_image_bytes`
// op 247 (batch 126, #206), exactly as
// `id_decoded_image_bytes` op 245 twins
// `id_natural_image_bytes` op 244 on the charge inside the
// img_id-only family. The `img_id` term separates it from
// op 236 (a failed record at img_id 0 weighs there at 24
// while falling here — the img_id separation); NO failed
// term separates it from op 239 (an adopted not-failed
// record weighs here at once at 160 while op 239 stands at
// 0 — the failed separation, inverted); the dec terms
// separate it from op 245 (a record restamped to dec_w 0
// charges a zero term there while falling here — the
// dec-gate separation); NO nat-nonzero terms separate it
// from op 231 (a record restamped to nat_w 0 still weighs
// its decoded bytes here in full while falling out of
// op 231 — the nat separation); the decoded charge
// separates it from op 247's natural charge on the same
// gate (the same stamps weigh 800 there while weighing 160
// here — the charge separation). This sum has the exact
// gate of `id_decoded_image_count` op 246 and of
// `id_decoded_natural_image_bytes` op 247 — pinned equality
// of the gate on every stamp — and charges decoded bytes
// where op 246 counts records and op 247 charges natural
// bytes.
fn id_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// TOTAL natural-image BYTES (RGBA8 per natural pixel): every
// record — NO failed term, NO img_id term, NO nat-nonzero
// terms, NO dec-nonzero terms — each charging nat_w*nat_h*4 —
// the natural-bytes twin of the ungated record count op 5
// (`images.len`), exactly as `failed_image_natural_bytes`
// op 214 twins `adopted_image_bytes` op 194 on the failed
// term. The img_id separation from op 244 (a failed record
// restamped to img_id 0 still weighs its 36 natural bytes
// here at 836 total while op 244 stands at 800); NO failed
// term separates it from op 214 (an adopted not-failed record
// weighs here at once at 800 while op 214 stands at 0 — the
// failed separation, inverted); the dec terms separate it
// from op 247 (a record restamped to dec_w 0 still weighs
// its natural bytes here in full at 900 while falling out of
// op 247 to 800 — the dec separation); the natural charge
// separates it from op 248's decoded charge on the img_id+dec
// gate (the idx 0 stamp weighs 800 here while weighing 160
// there — the charge separation). This sum is the ungated
// parent of ops 194/214/241/244 and the byte twin of op 5.
fn total_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
    }
    b
}
// TOTAL decoded-image BYTES (RGBA8 per decoded pixel): every
// record — NO failed term, NO img_id term, NO nat-nonzero
// terms, NO dec-nonzero terms — each charging dec_w*dec_h*4 —
// the decoded-bytes twin of `total_natural_image_bytes` op 249,
// exactly as `id_decoded_image_bytes` op 245 twins
// `decoded_image_bytes` op 212 on the charge inside the
// img_id-only family. The img_id separation from op 248 (a
// failed record restamped to img_id 0 still weighs its 24
// decoded bytes here at 184 total while op 248 stands at 160);
// NO failed term separates it from op 215 (an adopted
// not-failed record weighs here at once at 160 while op 215
// stands at 0 — the failed separation, inverted); the nat
// terms separate it from op 231 (a record restamped to nat_w 0
// still weighs its decoded bytes here in full at 244 while
// falling out of op 231 to 160 — the nat separation); the
// decoded charge separates it from op 249's natural charge on
// the ungated sum (the idx 0 stamp weighs 160 here while
// weighing 800 there — the charge separation). This sum is the
// ungated parent of ops 212/215/245 and the byte twin of op 5.
fn total_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
    }
    b
}
// TOTAL decoded-image RECORD count: every record whose decoded
// dims are BOTH nonzero — NO failed term, NO img_id term, NO
// nat-nonzero terms — the count twin of
// `total_decoded_image_bytes` op 250, exactly as
// `id_decoded_image_count` op 246 twins `decoded_image_count`
// op 213 on the img_id term inside the decoded family. The
// img_id separation from op 246 (a failed record restamped to
// img_id 0 still counts here at 2 total while op 246 stands at
// 1); NO failed term separates it from op 216 (an adopted
// not-failed record counts here at once at 1 while op 216
// stands at 0 — the failed separation, inverted); the nat
// terms separate it from op 213 (a record restamped to nat_w 0
// still counts here at 2 while falling out of op 213 to 1 —
// the nat separation); the count separates it from op 250's
// byte charge on the ungated sum (the idx 0 stamp counts 1
// here while weighing 160 there — the count/charge
// separation). Unlike op 250, a record at dec_w 0 drops here
// by the dec terms themselves (the dec separation rides the
// gate, not the product). This count is the ungated decoded
// parent of ops 213/216/246 and the decoded twin of op 5.
fn total_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// TOTAL natural-image RECORD count: every record whose natural
// dims are BOTH nonzero — NO failed term, NO img_id term, NO
// dec-nonzero terms — the count twin of
// `total_natural_image_bytes` op 249, exactly as
// `total_decoded_image_count` op 251 twins
// `total_decoded_image_bytes` op 250 on the count inside the
// ungated family. The img_id separation from op 209 (a failed
// record restamped to img_id 0 still counts here at 2 total
// while op 209 stands at 1); NO failed term separates it from
// op 217 (an adopted not-failed record counts here at once at
// 1 while op 217 stands at 0 — the failed separation,
// inverted); the count separates it from op 249's byte charge
// on the ungated sum (the idx 0 stamp counts 1 here while
// weighing 800 there — the count/charge separation); the nat
// terms separate it from op 251 (a record at dec_w 0 still
// counts here at 2 while falling out of op 251 to 1 — the dec
// separation; a record at nat_w 0 drops here to 1 while op 251
// stands at 2 — the twin separation). Unlike op 249, a record
// at nat_w 0 drops here by the nat terms themselves (the nat
// separation rides the gate, not the product). This count is
// the ungated natural parent of ops 209/217 and the natural
// twin of op 5.
fn total_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
// TOTAL both-dims image RECORD count: every record whose natural
// AND decoded dims are BOTH nonzero — NO failed term, NO img_id
// term — the both-dims count of the ungated family, exactly as
// `total_natural_image_count` op 252 twins
// `total_natural_image_bytes` op 249 on the count inside the
// ungated family and `total_decoded_image_count` op 251 twins
// op 250, and as `decoded_image_count` op 213 /
// `failed_id_nat_dec_image_count` op 227 gate their counts on
// the both dims. The img_id separation from op 213 (a failed
// record restamped to img_id 0 still counts here at 2 total
// while op 213 stands at 1) and from op 227 (the same record
// counts here at 2 while op 227 stands at 0); NO failed term
// separates it from op 227 (an adopted not-failed record counts
// here at once at 1 while op 227 stands at 0 — the failed
// separation, inverted); the nat terms separate it from op 251
// (a record restamped to nat_w 0 drops here to 1 while op 251
// stands at 2 — the nat separation; a record at dec_w 0 drops
// here to 1 while op 252 stands at 2 — the dec separation);
// the count separates it from ops 249/250's byte charges on the
// ungated sum (the idx 0 stamp counts 1 here while weighing
// 800/160 there — the count/charge separation). Unlike ops
// 251/252, a record at nat_w 0 AND a record at dec_w 0 both drop
// here by the respective terms themselves (the nat/dec
// separations ride the gate, not the product). This count is
// the ungated both-dims parent of ops 213/227/232 and the
// both-dims twin of op 5.
fn total_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// TOTAL both-dims NATURAL image BYTES (RGBA8 per natural pixel):
// every record whose natural AND decoded dims are BOTH nonzero,
// each charging nat_w*nat_h*4 — NO failed term, NO img_id term —
// the both-dims natural-bytes sum of the ungated family, exactly
// as `total_both_image_count` op 253 twins
// `total_natural_image_bytes` op 249 on the count inside the
// ungated family and op 254 twins op 253 on the charge, and as
// `adopted_nat_dec_natural_image_bytes` op 230 /
// `failed_nat_dec_natural_image_bytes` op 233 charge natural
// bytes on their both-dims gates. The img_id separation from
// op 230 (a failed record restamped to img_id 0 still weighs
// its 36 natural bytes here at 836 total while op 230 stands
// at 800) and from op 247 (the same record weighs here at 836
// while op 247 stands at 800); NO failed term separates it
// from ops 228/233 (an adopted not-failed record weighs here
// at once at 800 while ops 228/233 stand at 0 — the failed
// separation, inverted); the dec terms separate it from
// op 249 (a record restamped to dec_w 0 drops here to 800
// while op 249 stands at 900 — the dec separation; a record
// at nat_w 0 drops here by the nat terms themselves to 800,
// charging a zero term under op 249 likewise — the nat
// separation rides the gate, not the product); the charge
// separates it from op 253's record count on the same gate
// (the idx 0 stamp weighs 800 here while counting 1 there —
// the count/charge separation). This sum has the exact gate
// of `total_both_image_count` op 253 — pinned equality of the
// gate on every stamp — and charges natural bytes where
// op 253 counts records.
fn total_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// TOTAL both-dims DECODED image BYTES (RGBA8 per decoded
// pixel): every record whose natural AND decoded dims are
// BOTH nonzero, each charging dec_w*dec_h*4 — NO failed
// term, NO img_id term — the both-dims decoded-bytes sum
// of the ungated family, exactly as
// `total_both_natural_image_bytes` op 254 twins
// `total_natural_image_bytes` op 249 on the charge inside
// the ungated family and op 255 twins op 254 on the
// charge, and as `adopted_nat_dec_decoded_image_bytes`
// op 231 / `failed_nat_dec_decoded_image_bytes` op 234
// charge decoded bytes on their both-dims gates. The
// img_id separation from op 231 (a failed record
// restamped to img_id 0 still weighs its 24 decoded
// bytes here at 184 total while op 231 stands at 160)
// and from op 248 (the same record weighs here at 184
// while op 248 stands at 160); NO failed term separates
// it from ops 229/234 (an adopted not-failed record
// weighs here at once at 160 while ops 229/234 stand at
// 0 — the failed separation, inverted); the nat terms
// separate it from op 250 (a record restamped to nat_w
// 0 drops here to 160 while op 250 stands at 244 — the
// nat separation); the decoded charge separates it
// from op 254's natural charge on the same gate (the
// idx 0 stamp weighs 160 here while weighing 800
// there — the charge separation); the charge separates
// it from op 253's record count on the same gate (the
// idx 0 stamp weighs 160 here while counting 1 there
// — the count/charge separation). Unlike op 250, a
// record at dec_w 0 drops here by the dec terms
// themselves (the dec separation rides the gate, not
// the product). This sum has the exact gate of
// `total_both_image_count` op 253 — pinned equality of
// the gate on every stamp — and charges decoded bytes
// where op 253 counts records.
fn total_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED image RECORD count: every record whose host decode
// stamp did not fail (`failed == 0`, the word the per-record
// read reports) — NO img_id term, NO nat term, NO dec term —
// the complement twin of `failed_image_count` op 211:
// exactly as `total_both_decoded_image_bytes` op 255 twins
// `total_both_natural_image_bytes` op 254 on the charge
// inside the ungated family, this count twins op 211 on the
// failed word — the first complement read in the family. The
// complement separation from op 5 (once any record stands
// failed, op 5 still counts it at 2 total while this count
// falls to 1; with every record failed, op 5 stands at 2
// while this count stands at 0); the partition separation
// from op 211 (this count resolves op 256 + op 211 == op 5
// on every stamp — pinned 1+1==2 with one record failed and
// 0+2==2 with both failed); the adopted separation from
// op 209 (a fresh unadopted unfailed record at zero dims
// counts here at once — fresh loads stand at 2/1 — while
// op 209 stands at 0; a record restamped to img_id 0 or
// nat_w 0 still counts here while op 209 falls to 1); the
// dims separation from ops 251/252/253 (a fresh record at
// zero dims counts here at once while ops 251/252/253 stand
// at 0). This count and op 211 partition op 5's record total
// — pinned equality of the partition on every stamp.
fn unfailed_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        if eng.images[i].failed == 0 {
            b += 1;
        }
    }
    b
}
// UNFAILED image NATURAL BYTES (RGBA8 per natural pixel): the
// sum of nat_w*nat_h*4 over every record whose host decode
// stamp did not fail (`failed == 0`, the word the per-record
// read reports) — NO img_id term, NO nat-nonzero terms, NO
// dec-nonzero terms — the natural-bytes twin of
// `unfailed_image_count` op 256 (batch 135, #206), exactly as
// `failed_image_natural_bytes` op 214 twins
// `failed_image_count` op 211 on the charge inside the failed
// family and this sum twins op 214 on the failed word — the
// second complement read in the family, arriving as the byte
// twin of batch 134's count twin. The complement separation
// from op 249 (once any record stands failed at nonzero
// natural dims, op 249 still weighs it at 900 total while
// this sum stands at 800; with every record failed, op 249
// stands at 900 while this sum stands at 0); the partition
// separation from op 214 (this sum resolves
// op 257 + op 214 == op 249 on every stamp — pinned
// 800+100==900 with one record failed at 5x5, 800+36==836 at
// img_id 0, 0+900==900 with both failed, and 0+64==64 in
// chrome); the adopted separation from op 194 (the adopted
// idx 0 weighs the same 800 here at once — pinned overlap;
// a failed record restamped to img_id 0 still weighs under
// op 214 while falling here); the count/charge separation
// from op 256 (a fresh record counts there at once — fresh
// loads stand at 2/1 — while this sum stands at 0/0); the
// dims separation from op 254 (this sum never asks for
// decoded dims). This sum and op 214 partition op 249's
// natural-byte total — pinned equality of the partition on
// every stamp.
fn unfailed_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED image DECODED BYTES (RGBA8 per decoded pixel): the
// sum of dec_w*dec_h*4 over every record whose host decode
// stamp did not fail (`failed == 0`, the word the per-record
// read reports) — NO img_id term, NO nat-nonzero terms, NO
// dec-nonzero terms — the decoded-bytes twin of
// `unfailed_natural_image_bytes` op 257 (batch 136, #206),
// exactly as `failed_image_decoded_bytes` op 215 twins
// `failed_image_natural_bytes` op 214 on the charge inside the
// failed family and this sum twins op 215 on the failed word —
// the third complement read in the family, arriving as the
// decoded twin of batch 135's natural twin. The complement
// separation from op 250 (once any record stands failed at
// nonzero decoded dims, op 250 still weighs it at 244 total
// while this sum stands at 160; with every record failed,
// op 250 stands at 160 while this sum stands at 0); the
// partition separation from op 215 (this sum resolves
// op 258 + op 215 == op 250 on every stamp — pinned
// 160+84==244 with one record failed at 3x7, 160+24==184 at
// img_id 0, 160+0==160 at dec_w 0, 0+160==160 with both
// failed, and 0+48==48 in chrome); the adopted separation
// from op 212 (the adopted idx 0 weighs the same 160 here at
// once — pinned overlap; a failed record restamped to img_id
// 0 still weighs under op 215 while falling here); the
// charge separation from op 257 (the same stamps weigh 800
// there at natural dims while weighing 160 here); the
// count/charge separation from op 256 (a fresh record counts
// there at once — fresh loads stand at 2/1 — while this sum
// stands at 0/0). This sum and op 215 partition op 250's
// decoded-byte total — pinned equality of the partition on
// every stamp.
fn unfailed_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED decoded-image RECORD count: every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose decoded dims are BOTH
// nonzero — NO img_id term, NO nat-nonzero terms — the
// decoded-count twin of `unfailed_image_count` op 256 (batch 137,
// #206), exactly as `failed_decoded_image_count` op 216 twins
// `failed_image_decoded_bytes` op 215 on the count inside the
// failed family and this count twins op 216 on the failed word —
// the fourth complement read in the family, arriving as the
// decoded-count twin of batch 134's count twin. The complement
// separation from op 251 (once any record stands failed at
// decoded dims, op 251 still counts it at 2 total while this
// count stands at 1; with every record failed it stands at 1
// while this count stands at 0); the partition separation from
// op 216 (this count resolves op 259 + op 216 == op 251 on every
// stamp — pinned 1+1==2 with one record failed at dec 3x7,
// 1+0==1 at dec_w 0, 0+1==1 with idx 0 restamped failed, and
// 0+1==1 in chrome); the adopted separation from op 213 (the
// adopted idx 0 counts the same 1 here at once — pinned overlap;
// a failed record restamped to img_id 0 still counts there
// under op 216 while falling here); the dims separation from
// op 256 (a fresh record counts there at once — fresh loads
// stand at 2/1 — while this count stands at 0/0); the
// count/charge separation from op 258 (the same stamps weigh
// 160 there while counting 1 here). This count and op 216
// partition op 251's decoded-dims record total — pinned
// equality of the partition on every stamp.
fn unfailed_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// UNFAILED natural-image RECORD count: every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose natural dims are BOTH
// nonzero — NO img_id term, NO dec-nonzero terms — the
// natural-count twin of `unfailed_image_count` op 256 (batch 138,
// #206), exactly as `failed_natural_image_count` op 217 twins
// `failed_image_natural_bytes` op 214 on the count inside the
// failed family and this count twins op 217 on the failed word —
// the fifth complement read in the family, arriving as the
// natural-count twin of batch 134's count twin. The complement
// separation from op 252 (once any record stands failed at
// natural dims, op 252 still counts it at 2 total while this
// count stands at 1; with every record failed it stands at 2
// while this count stands at 0); the partition separation from
// op 217 (this count resolves op 260 + op 217 == op 252 on every
// stamp — pinned 1+1==2 with one record failed at nat 5x5,
// 1+0==1 at nat0x5, 0+2==2 with idx 0 restamped failed, and
// 0+1==1 in chrome); the adopted separation from op 209 (the
// adopted idx 0 counts the same 1 here at once — pinned overlap;
// a failed record restamped to img_id 0 still counts there
// under op 217 while falling here); the dims separation from
// op 256 (a fresh record counts there at once — fresh loads
// stand at 2/1 — while this count stands at 0/0); the
// count/charge separation from op 257 (the same stamps weigh
// 800 there while counting 1 here); the twin overlap with
// op 259 (identical figures on every stamp where the unfailed
// record stands at both dims — separated structurally by the
// nat terms there against the dec terms here). This count and
// op 217 partition op 252's natural-dims record total — pinned
// equality of the partition on every stamp.
fn unfailed_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
// UNFAILED both-dims-image RECORD count: every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose natural dims are BOTH
// nonzero AND whose decoded dims are BOTH nonzero — NO img_id
// term — the both-dims-count twin of `unfailed_image_count`
// op 256 (batch 139, #206), exactly as
// `failed_nat_dec_image_count` op 232 gates its failed count
// on both dims and this count twins op 232 on the failed word
// — the sixth complement read in the family, arriving as the
// both-dims-count twin of batch 134's count twin. The
// complement separation from op 253 (once any record stands
// failed at both dims, op 253 still counts it at 2 total while
// this count stands at 1; with the adopted record restamped
// failed it stands at 1 while this count stands at 0); the
// partition separation from op 232 (this count resolves
// op 261 + op 232 == op 253 on every stamp — pinned 1+1==2
// with one record failed at both dims, 1+0==1 at nat0x5,
// 1+0==1 at dec0x9, 0+1==1 with idx 0 restamped failed, and
// 0+1==1 in chrome); the adopted separation from op 209 (the
// adopted idx 0 counts the same 1 here at once — pinned
// overlap; a failed record restamped to img_id 0 still counts
// there under op 232 while falling here); the dims separation
// from op 256 (a fresh record counts there at once — fresh loads
// stand at 2/1 — while this count stands at 0/0); the
// count/charge separation from ops 257/258 (the same stamps
// weigh 800/160 there while counting 1 here); the single-dims
// twin overlap with ops 259/260 (identical figures on every
// stamp where the unfailed record stands at both dims —
// separated structurally by the other dims' terms here against
// the single-dims gates there). This count and op 232
// partition op 253's both-dims record total — pinned equality
// of the partition on every stamp.
fn unfailed_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// UNFAILED both-dims-image NATURAL BYTES (RGBA8 per natural pixel):
// the sum of nat_w*nat_h*4 over every record whose host decode
// stamp did not fail (`failed == 0`, the word the per-record
// read reports) AND whose natural dims are BOTH nonzero AND
// whose decoded dims are BOTH nonzero — NO img_id term — the
// both-dims-natural-bytes twin of
// `unfailed_natural_image_bytes` op 257 (batch 140, #206),
// exactly as `failed_nat_dec_natural_image_bytes` op 233
// charges natural bytes on the failed both-dims gate and this
// sum twins op 233 on the failed word — the seventh complement
// read in the family, arriving as the both-dims-natural-bytes
// twin of batch 135's natural-bytes twin. The complement
// separation from op 254 (once any record stands failed at
// both dims, op 254 still weighs it at 900 total while this sum
// stands at 800; with the adopted record restamped failed it
// stands at 800 while this sum stands at 0); the partition
// separation from op 233 (this sum resolves
// op 262 + op 233 == op 254 on every stamp — pinned
// 800+100==900 with one record failed at nat 5x5 dec 3x7,
// 800+36==836 at img_id 0, 800+0==800 at nat_w 0,
// 800+0==800 at dec_w 0, 0+800==800 with idx 0 restamped
// failed, and 0+64==64 in chrome); the adopted separation
// from op 230 (the adopted idx 0 weighs the same 800 here at
// once — pinned overlap; a failed record restamped to img_id
// 0 still weighs there under op 233 while falling here); the
// dims separation from op 257 (this sum additionally demands
// both decoded dims nonzero — a record at dec_w 0 still
// weighs there while falling here); the count/charge
// separation from op 261 (the same stamps count 1 there while
// weighing 800 here); the charge separation from op 263's
// decoded twin (the idx 0 stamp weighs 800 here while weighing
// 160 there). This sum and op 233 partition op 254's
// both-dims natural-byte total — pinned equality of the
// partition on every stamp.
fn unfailed_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED both-dims-image DECODED BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose natural dims are BOTH
// nonzero AND whose decoded dims are BOTH nonzero — NO img_id
// term — the both-dims-decoded-bytes twin of
// `unfailed_decoded_image_bytes` op 258 (batch 141, #206),
// exactly as `failed_nat_dec_decoded_image_bytes` op 234
// charges decoded bytes on the failed both-dims gate and this
// sum twins op 234 on the failed word — the eighth complement
// read in the family, arriving as the
// both-dims-decoded-bytes twin of batch 136's decoded-bytes
// twin. The complement separation from op 255 (once any record
// stands failed at both dims, op 255 still weighs it at 244
// total while this sum stands at 160; with the adopted record
// restamped failed it stands at 160 while this sum stands at
// 0); the partition separation from op 234 (this sum resolves
// op 263 + op 234 == op 255 on every stamp — pinned
// 160+84==244 with one record failed at nat 5x5 dec 3x7,
// 160+24==184 at img_id 0, 160+0==160 at nat_w 0,
// 160+0==160 at dec_w 0, 0+160==160 with idx 0 restamped
// failed, and 0+48==48 in chrome); the adopted separation
// from op 231 (the adopted idx 0 weighs the same 160 here at
// once — pinned overlap; a failed record restamped to img_id
// 0 still weighs there under op 234 while falling here); the
// dims separation from op 258 (this sum additionally demands
// both natural dims nonzero — a record at nat_w 0 still
// weighs there while falling here); the count/charge
// separation from op 261 (the same stamps count 1 there while
// weighing 160 here); the charge separation from op 262's
// natural twin (the idx 0 stamp weighs 160 here while weighing
// 800 there). This sum and op 234 partition op 255's
// both-dims decoded-byte total — pinned equality of the
// partition on every stamp.
fn unfailed_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED decoded-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose decoded dims are BOTH
// nonzero — NO img_id term, NO nat-nonzero terms — the
// decoded-gated-natural-bytes twin of
// `unfailed_decoded_image_count` op 259 (batch 142, #206),
// exactly as `failed_decoded_natural_image_bytes` op 235
// charges natural bytes on the failed decoded gate and this
// sum twins op 235 on the failed word — the ninth complement
// read in the family, arriving as the decoded-gated
// natural-bytes twin of batch 137's decoded-count twin. The
// complement separation from op 247 (once any record stands
// failed at decoded dims, op 247 still weighs it at 900 total
// while this sum stands at 800; with the adopted record
// restamped failed it stands at 800 while this sum stands at
// 0); the partition separation from op 235 (this sum resolves
// op 264 + op 235 against op 247 wherever every dec-gated
// record carries an img_id — pinned 800+100==900 with one
// record failed at nat 5x5 dec 3x7 img 9, 800+0==800 at nat_w
// 0, 0+800==800 with idx 0 restamped failed, and 0+64==64 in
// chrome — and against 836 at img_id 0, op 247 standing at 800:
// the pinned img_id separation of the img_id-gated parent);
// the adopted separation from op 247 (the adopted idx 0 weighs
// the same 800 here at once — pinned overlap); the dims
// separation from op 257 (this sum additionally demands both
// decoded dims nonzero — a record at dec_w 0 still weighs
// there while falling here); the both-dims twin overlap with
// op 262 (identical figures on every stamp where the unfailed
// record stands at both dims — separated structurally by the
// dec terms here against the both-dims gate there); the
// count/charge separation from op 259 (the same stamps count
// 1 there while weighing 800 here); the charge separation from
// op 263's decoded twin (the idx 0 stamp weighs 800 here while
// weighing 160 there). This sum and op 235 partition the
// decoded-gated natural-byte total against the img_id-gated
// parent op 247 — pinned equality of the partition wherever
// every dec-gated record carries an img_id, with the img_id-0
// stamp pinned as the separation.
fn unfailed_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED decoded-gated DECODED image BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose decoded dims are BOTH
// nonzero — NO img_id term, NO nat-nonzero terms — the
// decoded-gated-decoded-bytes twin of
// `unfailed_decoded_image_count` op 259 (batch 143, #206),
// exactly as `failed_decoded_decoded_image_bytes` op 236
// charges decoded bytes on the failed decoded gate and this
// sum twins op 236 on the failed word — the tenth complement
// read in the family, arriving as the decoded-charge twin of
// batch 142's decoded-gated natural-bytes twin. The complement
// separation from op 248 (once any record stands failed at
// decoded dims, op 248 still weighs it at 244 total while this
// sum stands at 160; with the adopted record restamped failed
// it stands at 160 while this sum stands at 0); the partition
// separation from op 236 (this sum resolves op 265 + op 236
// against op 248 wherever every dec-gated record carries an
// img_id — pinned 160+84==244 with one record failed at nat
// 5x5 dec 3x7 img 9, 160+0==160 at dec_w 0, 0+160==160 with idx
// 0 restamped failed, and 0+48==48 in chrome — and against 184
// at img_id 0, op 248 standing at 160: the pinned img_id
// separation of the img_id-gated parent); the adopted
// separation from op 248 (the adopted idx 0 weighs the same
// 160 here at once — pinned overlap); the dims separation from
// op 258 (this sum additionally demands both decoded dims
// nonzero — a record at dec_w 0 still weighs a zero term there
// while falling here); the both-dims twin overlap with op 263
// (identical figures on every stamp where the unfailed record
// stands at both dims — separated structurally by the dec terms
// here against the both-dims gate there); the count/charge
// separation from op 259 (the same stamps count 1 there while
// weighing 160 here); the charge separation from op 264's
// natural twin (the idx 0 stamp weighs 800 there while weighing
// 160 here). This sum and op 236 partition the decoded-gated
// decoded-byte total against the img_id-gated parent op 248 —
// pinned equality of the partition wherever every dec-gated
// record carries an img_id, with the img_id-0 stamp pinned as
// the separation.
fn unfailed_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED natural-gated DECODED image BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose natural dims are BOTH
// nonzero — NO img_id term, NO dec-nonzero terms — the
// natural-gated-decoded-bytes twin of
// `unfailed_natural_image_count` op 260 (batch 144, #206),
// exactly as `failed_natural_decoded_image_bytes` op 237
// charges decoded bytes on the failed natural gate and this
// sum twins op 237 on the failed word — the eleventh complement
// read in the family, arriving as the natural-gated twin of
// batch 143's decoded-gated decoded-bytes twin. The complement
// separation from op 250 (once any record stands failed at
// natural dims, op 250 still weighs it at 244 total while this
// sum stands at 160; with the adopted record restamped failed
// it stands at 160 while this sum stands at 0); the partition
// separation from op 237 (this sum resolves op 266 + op 237
// against op 250 ONLY where every nat-gated record carries
// decoded dims under the charge — pinned 160+84==244 with one
// record failed at nat 5x5 dec 3x7 img 9, 160+24==184 at
// img_id 0, 160+0==160 at dec_w 0, 0+160==160 with idx 0
// restamped failed, and 0+48==48 in chrome — and DENIED at
// nat_w 0 and nat_h 0 on the failed record, 160+0==160 against
// op 250 at 244: the pinned natural-gate denial, the failed
// record at natural-zero dims falling BOTH sums while
// op 265 + op 236 == 244 == op 248 still partitions at the
// same stamps); the adopted separation from op 250 (the
// adopted idx 0 weighs the same 160 here at once — pinned
// overlap); the img_id separation from op 240 (the adopted
// idx 0 weighs the same 160 here at once — pinned overlap;
// the failed img_id-0 record charges 24 under op 237 while
// it and op 240 stand at 0 — the img_id separation on the
// failed side); the dims separation from op 258 (this sum
// additionally demands both natural dims nonzero — a record
// at nat_w 0 falls here while weighing a zero term there);
// the both-dims twin overlap with op 263 (identical figures
// on every stamp where the unfailed record stands at both
// dims — separated structurally by the nat terms here against
// the both-dims gate there); the gate twin overlap with
// op 265 (identical figures on every stamp in this judge
// where the unfailed record stands at both dims — separated
// jointly, never by a figure alone here, by the nat-gated
// op 237 twin here against the dec-gated op 236 beside it at
// the nat-zero stamps); the count/charge separation from
// op 260 (the same stamps count 1 there while weighing 160
// here); the charge separation from op 264's natural twin
// (the idx 0 stamp weighs 800 there while weighing 160 here).
// This sum and op 237 partition the natural-gated decoded-
// byte total against the ungated parent op 250 — pinned
// equality of the partition wherever every nat-gated record
// carries decoded dims, with the nat-zero stamps pinned as
// the denial.
fn unfailed_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED natural-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose natural dims are BOTH
// nonzero — NO img_id term, NO dec-nonzero terms — the
// natural-gated-natural-bytes twin of
// `unfailed_natural_image_count` op 260 (batch 145, #206),
// exactly as `failed_natural_natural_image_bytes` op 241
// charges natural bytes on the failed natural gate and this
// sum twins op 241 on the failed word — the twelfth complement
// read in the family, arriving as the natural-charge twin of
// batch 144's natural-gated decoded-bytes twin. The complement
// separation from op 249 (once any record stands failed at
// natural dims, op 249 still weighs it at 900 total while this
// sum stands at 800; with the adopted record restamped failed
// op 249 stands at 900 while this sum stands at 0); the
// partition separation from op 241 (this sum resolves
// op 267 + op 241 == op 249 on EVERY stamp — pinned
// 800+100==900 with one record failed at nat 5x5 dec 3x7
// img 9, 800+36==836 at img_id 0, 800+0==800 at nat_w 0 and
// nat_h 0 (the partition HOLDS at a zero term — the failed
// record's zero natural charge falls under both sums alike,
// NO denial here unlike op 266 + op 237 against op 250),
// 800+100==900 at dec_w 0 and dec_h 0, 0+900==900 with idx 0
// restamped failed, and 0+64==64 in chrome); the adopted
// separation from op 249 (the adopted idx 0 weighs the same
// 800 here at once — pinned overlap); the img_id separation
// from op 242 (the adopted idx 0 weighs the same 800 here at
// once — pinned overlap; the failed img_id-0 record charges
// 36 under op 241 while it and op 242 stand at 0 — the img_id
// separation on the failed side); the dims separation from
// op 257 (this sum additionally demands both natural dims
// nonzero — a record at nat_w 0 falls here while weighing a
// zero term there); the both-dims twin overlap with op 262
// (identical figures on every stamp where the unfailed record
// stands at both dims — separated structurally by the nat
// terms here against the both-dims gate there); the gate twin
// overlap with op 264 (identical figures on every stamp in
// this judge where the unfailed record stands at both dims —
// separated jointly, never by a figure alone here, by the
// nat-gated op 241 twin here against the dec-gated op 235
// beside it at the dec-zero stamps, where op 264 + op 235 ==
// 900 == op 247 still partitions while op 267 + op 241 == 900
// == op 249 also partitions — figures coincide, gates differ
// structurally); the count/charge separation from op 260
// (the same stamps count 1 there while weighing 800 here);
// the charge separation from op 266's decoded twin (the idx 0
// stamp weighs 160 there while weighing 800 here).
// This sum and op 241 partition the natural-gated natural-
// byte total against the ungated parent op 249 — pinned
// equality of the partition on every stamp.
fn unfailed_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) — NO
// nat-nonzero terms, NO dec-nonzero terms — the
// img_id-gated-natural-bytes twin of `id_natural_image_bytes`
// op 244 on the failed word (batch 146, #206), exactly as
// `failed_id_natural_image_bytes` op 225 charges natural bytes
// on the failed img_id gate and this sum twins op 225 on the
// failed word — the thirteenth complement read in the family,
// arriving as the img_id-gated twin of batch 145's
// natural-gated natural-bytes twin. The complement separation
// from op 244 (once any record stands failed with an img_id,
// op 244 still weighs it at 900 total while this sum stands at
// 800; with the adopted record restamped failed op 244 stands
// at 900 while this sum stands at 0); the partition separation
// from op 225 (this sum resolves op 268 + op 225 == op 244 on
// EVERY stamp — pinned 800+100==900 with one record failed at
// nat 5x5 dec 3x7 img 9, 800+0==800 at img_id 0 — the partition
// HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed
// record weighing 0 under op 244 too falls both sums alike,
// unlike op 267 + op 241 == 836 == op 249 at the same stamp
// whose img_id-0 failed record weighs 36 under op 241/op 249
// while standing 0 under op 225/op 244 — the pinned img_id
// separation arriving from the failed side; 800+0==800 at
// nat_w 0 and nat_h 0 (zero-term stamps, again NO denial),
// 800+100==900 at dec_w 0 and dec_h 0, 0+900==900 with idx 0
// restamped failed, and 0+64==64 in chrome); the adopted
// separation from op 244 (the adopted idx 0 weighs the same
// 800 here at once — pinned overlap); the img_id separation
// from op 267 (identical figures on every stamp where the
// unfailed record carries an img_id at natural dims — separated
// structurally by the img_id term here against the natural-dims
// gate there, and pinned apart on the img_id-0 FAILED neighbour
// beside it: op 267 + op 241 == 836 == op 249 while
// op 268 + op 225 == 800 == op 244 at the same stamp); the gate
// twin overlap with op 257 (identical figures on every stamp in
// this judge where the unfailed record carries an img_id at
// natural dims — separated jointly, never by a figure alone
// here, by the img_id-gated op 225 twin here against the
// ungated charge op 257 beside it at the img_id-0 stamps);
// the count/charge separation from op 260 (the same stamps
// count 1 there while weighing 800 here); the charge separation
// from op 266's decoded twin (the idx 0 stamp weighs 160 there
// while weighing 800 here).
// This sum and op 225 partition the img_id-gated natural-byte
// total against the with-img_id parent op 244 — pinned equality
// of the partition on every stamp.
fn unfailed_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id-gated DECODED image BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) — NO
// nat-nonzero terms, NO dec-nonzero terms — the
// img_id-gated-decoded-bytes twin of `id_decoded_image_bytes`
// op 245 on the failed word (batch 147, #206), exactly as
// `failed_id_decoded_image_bytes` op 224 charges decoded bytes
// on the failed img_id gate and this sum twins op 224 on the
// failed word — the fourteenth complement read in the family,
// arriving as the decoded-charge twin of batch 146's
// img_id-gated natural-bytes twin. The complement separation
// from op 245 (once any record stands failed with an img_id,
// op 245 still weighs it at 244 total while this sum stands at
// 160; with the adopted record restamped failed op 245 stands
// at 160 while this sum stands at 0); the partition separation
// from op 224 (this sum resolves op 269 + op 224 == op 245 on
// EVERY stamp — pinned 160+84==244 with one record failed at
// nat 5x5 dec 3x7 img 9, 160+0==160 at img_id 0 — the partition
// HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed
// record weighing 0 under op 245 too falls both sums alike (its
// 24 decoded bytes weigh under op 236/op 250 — 24/184 — while
// standing 0 here), unlike op 266 + op 237 against op 250 at
// the same stamp (160 stays, the failed record's 24 decoded
// bytes weigh under op 237/op 250 while falling out of both
// op 266 and op 237's complement pairing) — the pinned img_id
// separation arriving from the failed side; 160+0==160 at
// dec_w 0 and dec_h 0 (zero-term stamps, again NO denial),
// 160+84==244 at nat_w 0 and nat_h 0 (NO nat terms — the
// complement stands in full at 84 under op 224/op 245 beside
// op 268 + op 225 == 800 == op 244 partitioning at 800),
// 0+160==160 with idx 0 restamped failed, and 0+48==48 in
// chrome); the adopted separation from op 245 (the adopted
// idx 0 weighs the same 160 here at once — pinned overlap);
// the img_id separation from op 266 (identical figures on every
// stamp where the unfailed record carries an img_id at natural
// dims — separated structurally by the img_id term here against
// the natural-dims gate there, and pinned apart on the img_id-0
// FAILED neighbour beside it: op 266 + op 237 == 160 against
// op 250 at 184 (denial) while op 269 + op 224 == 160 == op 245
// at 160 (partition holds), and on the nat-zero restamps:
// op 266 falls to 160 pinned-overlap while op 269 + op 224 ==
// 244 == op 245 stands in full at 244); the gate twin overlap
// with op 258 (identical figures on every stamp in this judge
// where the unfailed record carries an img_id at natural dims —
// separated jointly, never by a figure alone here, by the
// img_id-gated op 224 twin here against the ungated charge
// op 258 beside it at the img_id-0 stamps); the count/charge
// separation from op 259 (the same stamps count 1 there while
// weighing 160 here); the charge separation from op 268's
// natural twin (the idx 0 stamp weighs 800 there while weighing
// 160 here).
// This sum and op 224 partition the img_id-gated decoded-byte
// total against the with-img_id parent op 245 — pinned equality
// of the partition on every stamp.
fn unfailed_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id-gated image COUNT: the count of every record
// whose host decode stamp did not fail (`failed == 0`, the word
// the per-record read reports) AND which carries a nonzero
// `img_id` (the identity word the per-record read reports
// op 112) — NO nat-nonzero terms, NO dec-nonzero terms — the
// img_id-gated-count twin of `id_image_count` op 243 on the
// failed word (batch 148, #206), exactly as
// `failed_id_image_count` op 222 counts on the failed img_id
// gate and this count twins op 222 on the failed word — the
// fifteenth complement read in the family, arriving as the
// count twin of batch 147's img_id-gated decoded-bytes twin.
// The complement separation from op 243 (once any record
// stands failed with an img_id, op 243 still counts it at 2
// total while this count stands at 1; with the adopted record
// restamped failed op 243 stands at 2 while this count stands
// at 0); the partition separation from op 222 (this count
// resolves op 270 + op 222 == op 243 on EVERY stamp — pinned
// 1+1==2 with one record failed at nat 5x5 dec 3x7 img 9,
// 1+0==1 at img_id 0 — the partition HOLDS at the img_id-0
// stamp, NO denial: the img_id-0 failed record counting 0
// under op 243 too falls both counts alike (its 1 failed
// count weighs under op 211 while standing 0 here), unlike
// op 269 + op 224 against op 245 at the same stamp whose
// img_id-0 failed record's 24 decoded bytes weigh under
// op 236/op 250 while standing 0 under op 224/op 245/op 269 —
// the pinned img_id separation arriving from the failed side;
// 1+1==2 at nat_w 0 and nat_h 0 (NO nat terms — the complement
// stands in full at 1 under op 222/op 243 beside
// op 269 + op 224 == 160 == op 245 partitioning at 160),
// 1+1==2 at dec_w 0 and dec_h 0 (NO dec terms here — the
// dec-zero charge falls on the decoded-charge twins: op 224
// falls to 0 while this partition stands at 2), 0+2==2 with
// idx 0 restamped failed, and 0+1==1 in chrome); the adopted
// separation from op 243 (the adopted idx 0 counts the same
// 1 here at once — pinned overlap); the img_id separation
// from op 256 (identical figures on every stamp where the
// unfailed record carries an img_id — separated structurally
// by the img_id term here against the ungated count there,
// and pinned apart on the fresh load: op 256 counts 2/1 at
// once while this count stands at 0/0); the gate twin overlap
// with op 259 (identical figures on every stamp in this judge
// where the unfailed record carries an img_id at decoded
// dims — separated jointly, never by a figure alone here, by
// the img_id-gated op 222 twin here against the decoded-gated
// count op 259 beside it at the dec-zero stamps: op 259
// falls on the dec-zero restamp of the FAILED record while
// this count stands at 1 in full); the count/charge
// separation from op 269 (the same stamps weigh 160 there
// while counting 1 here); the charge separation from op 268's
// natural twin (the idx 0 stamp weighs 800 there while
// counting 1 here).
// This count and op 222 partition the img_id-gated count
// total against the with-img_id parent op 243 — pinned
// equality of the partition on every stamp.
fn unfailed_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
// UNFAILED img_id+decoded-gated image COUNT: the count of every
// record whose host decode stamp did not fail (`failed == 0`,
// the word the per-record read reports) AND which carries a
// nonzero `img_id` (the identity word the per-record read
// reports op 112) AND whose decoded dims are BOTH nonzero
// (`dec_w != 0` AND `dec_h != 0`, the words the per-record read
// reports ops 115/116) — NO nat-nonzero terms — the
// decoded-gated-count twin of `id_decoded_image_count` op 246
// on the failed word (batch 149, #206), exactly as
// `failed_id_decoded_image_count` op 223 counts on the failed
// img_id+decoded gate and this count twins op 223 on the failed
// word — the sixteenth complement read in the family, arriving
// as the decoded-gated twin of batch 148's img_id-gated count
// twin. The complement separation from op 246 (once any record
// stands failed with an img_id at decoded dims, op 246 still
// counts it at 2 total while this count stands at 1; with the
// adopted record restamped failed op 223/op 246 stand at 1/1 —
// idx 0 failed at dec 5x8 — while this count stands at 0); the
// partition separation from op 223 (this count resolves
// op 271 + op 223 == op 246 on EVERY stamp — pinned 1+1==2 with
// one record failed at nat 5x5 dec 3x7 img 9, 1+0==1 at img_id
// 0 — the partition HOLDS at the img_id-0 stamp, NO denial:
// the img_id-0 failed record counting 0 under op 246 too falls
// both counts alike (its 1 failed count weighs under op 211
// while standing 0 here) — beside op 270 + op 222 == 1 == op
// 243 partitioning at 1 and op 269 + op 224 == 160 == op 245
// partitioning at 160; 1+1==2 at nat_w 0 and nat_h 0 (NO nat
// terms — the complement stands in full), 1+0==1 at dec_w 0
// and dec_h 0 (the dec-zero charge falls on BOTH counts alike:
// op 223 falls to 0 and op 246 falls to 1, zero-term stamps,
// NO denial — unlike op 270 whose parent op 243 stands full
// at 2 at the same stamps beside op 271 + op 223 == 1 + 0 ==
// 1 == op 246), 0+1==1 with idx 0 restamped failed — idx 0
// failed at dec 5x8 counts under op 223/op 246 while idx 1
// failed at dec_h 0 falls out of both, beside op 270 + op 222
// == 0+2==2 == op 243 at 2 — and 0+1==1 in chrome); the adopted
// separation from op 246 (the adopted idx 0 counts the same 1
// here at once — pinned overlap); the img_id separation from
// op 259 (identical figures on every stamp where the unfailed
// record carries an img_id at decoded dims — separated
// structurally by the img_id term here against the decoded-dims
// count there, and pinned apart on the fresh load: op 259
// counts 0/0 while op 256 counts 2/1 here — jointly, never by
// a figure alone here, by the img_id+decoded-gated op 223 twin
// here against the decoded-gated count op 259 beside it); the
// gate twin overlap with op 270 (identical figures on every
// stamp in this judge where the unfailed record stands at
// decoded dims — separated jointly, never by a figure alone
// here, by the img_id+decoded-gated op 223 twin here against
// the img_id-gated count op 270 beside it at the dec-zero
// stamps: op 270 stands at 1 in full while op 246 falls to 1
// and op 223 stands at 0); the count/charge separation from
// op 269 (the same stamps weigh 160 there while counting 1
// here); the charge separation from op 268's natural twin
// (the idx 0 stamp weighs 800 there while counting 1 here).
// This count and op 223 partition the img_id+decoded-gated
// count total against the with-img_id-at-decoded-dims parent
// op 246 — pinned equality of the partition on every stamp.
fn unfailed_id_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// UNFAILED img_id+decoded-gated NATURAL image BYTES (RGBA8 per
// natural pixel): the sum of nat_w*nat_h*4 over every record whose
// host decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) AND whose
// decoded dims are BOTH nonzero (`dec_w != 0` AND `dec_h != 0`,
// the words the per-record reads report ops 115/116) — NO
// nat-nonzero terms (a zero natural dim charges a zero term) —
// the natural-bytes twin of `unfailed_id_decoded_image_count`
// op 271 on the charge (batch 150, #206), exactly as
// `failed_id_decoded_natural_image_bytes` op 238 weighs natural
// bytes on the failed img_id+decoded gate and this sum twins
// op 238 on the failed word — the seventeenth complement read in
// the family, arriving as the natural-bytes twin of batch 149's
// count twin. The complement separation from op 247 (once any
// record stands failed with an img_id at decoded dims, op 247
// still weighs it at 900 total while this sum stands at 800;
// with the adopted record restamped failed op 238/op 247 stand
// at 800/800 — idx 0 failed at dec 5x8 — while this sum stands
// at 0); the partition separation from op 238 (this sum resolves
// op 272 + op 238 == op 247 on EVERY stamp — pinned 800+100==900
// with one record failed at nat 5x5 dec 3x7 img 9, 800+0==800 at
// img_id 0 — the partition HOLDS at the img_id-0 stamp, NO
// denial: the img_id-0 failed record weighing 0 natural bytes
// under op 247 too falls both sums alike (its 36 natural bytes
// weigh under op 241/op 249 while standing 0 here) — beside
// op 271 + op 223 == 1 == op 246 partitioning at 1 and
// op 269 + op 224 == 160 == op 245 partitioning at 160;
// 800+0==800 at nat_w 0 and nat_h 0 (the failed record charges a
// ZERO natural term under op 238 and falls op 247 too — NO
// nat-nonzero terms here, idx 0 alone stands), 800+0==800 at
// dec_w 0 and dec_h 0 (the dec-zero charge falls on BOTH sums
// alike: op 238 falls to 0 and op 247 falls to 800, zero-term
// stamps, NO denial — unlike op 268 whose parent op 244 stands
// full at 900 at the same stamps beside op 272 + op 238 == 800
// == op 247), 0+800==800 with idx 0 restamped failed — idx 0
// failed at dec 5x8 weighs under op 238/op 247 while idx 1
// failed at dec_h 0 falls out of both, beside op 271 + op 223
// == 0+1==1 == op 246 at 1 — and 0+64==64 in chrome); the
// adopted separation from op 247 (the adopted idx 0 weighs the
// same 800 here at once — pinned overlap); the img_id separation
// from op 264 (identical figures on every stamp where the
// unfailed record carries an img_id at decoded dims — separated
// structurally by the img_id term here against the decoded-gated
// charge there, and pinned apart on the fresh load jointly,
// never by a figure alone here, by the img_id+decoded-gated
// op 238 twin here against the decoded-gated charge op 264
// beside it at the img_id-0 stamp); the gate twin overlap with
// op 268 (identical figures on every stamp in this judge where
// the unfailed record stands at decoded dims — separated
// jointly, never by a figure alone here, by the
// img_id+decoded-gated op 238 twin here against the img_id-gated
// charge op 268 beside it at the dec-zero stamps: op 268 stands
// at 800 in full while op 247 falls to 800 with op 238 at 0);
// the charge separation from op 271 (the same stamps count 1
// there while weighing 800 here); the decoded-charge separation
// from op 269 (the idx 0 stamp weighs 160 there while weighing
// 800 here).
// This sum and op 238 partition the img_id+decoded-gated
// natural-byte total against the with-img_id-at-decoded-dims at
// natural-dims parent op 247 — pinned equality of the partition
// on every stamp.
fn unfailed_id_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id+decoded-gated DECODED image BYTES (RGBA8 per
// decoded pixel): the sum of dec_w*dec_h*4 over every record whose
// host decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) AND whose
// decoded dims are BOTH nonzero (`dec_w != 0` AND `dec_h != 0`,
// the words the per-record reads report ops 115/116) — NO
// nat-nonzero terms (a zero natural dim charges nothing here
// either way) — the decoded-bytes twin of
// `unfailed_id_decoded_natural_image_bytes` op 272 on the charge
// (batch 151, #206), exactly as
// `failed_id_decoded_decoded_image_bytes` op 239 weighs decoded
// bytes on the failed img_id+decoded gate and this sum twins
// op 239 on the failed word — the eighteenth complement read in
// the family, arriving as the decoded-bytes twin of batch 150's
// natural-bytes twin. The complement separation from op 248 (once
// any record stands failed with an img_id at decoded dims, op 248
// still weighs it at 244 total while this sum stands at 160;
// with the adopted record restamped failed op 239/op 248 stand
// at 160/160 — idx 0 failed at dec 5x8 — while this sum stands
// at 0); the partition separation from op 239 (this sum resolves
// op 273 + op 239 == op 248 on EVERY stamp — pinned 160+84==244
// with one record failed at nat 5x5 dec 3x7 img 9, 160+0==160 at
// img_id 0 — the partition HOLDS at the img_id-0 stamp, NO
// denial: the img_id-0 failed record weighing 0 decoded bytes
// under op 248 too falls both sums alike (its 24 decoded bytes
// weigh under op 236/op 250 while standing 0 here) — beside
// op 272 + op 238 == 800 == op 247 partitioning at 800 and
// op 269 + op 224 == 160 == op 245 partitioning at 160;
// 160+84==244 at nat_w 0 and nat_h 0 (the failed record still
// charges its decoded bytes in full under op 239/op 248 — NO
// nat-nonzero terms here, both records stand), 160+0==160 at
// dec_w 0 and dec_h 0 (the dec-zero charge falls on BOTH sums
// alike: op 239 falls to 0 and op 248 falls to 160, zero-term
// stamps, NO denial — unlike a nat-gated parent which would
// stand full at the same stamps beside op 273 + op 239 == 160
// == op 248), 0+160==160 with idx 0 restamped failed — idx 0
// failed at dec 5x8 weighs under op 239/op 248 while idx 1
// failed at dec_h 0 falls out of both, beside op 272 + op 238
// == 0+800==800 == op 247 at 800 — and 0+48==48 in chrome); the
// adopted separation from op 248 (the adopted idx 0 weighs the
// same 160 here at once — pinned overlap); the img_id separation
// from op 265 (identical figures on every stamp where the
// unfailed record carries an img_id at decoded dims — separated
// structurally by the img_id term here against the decoded-gated
// charge there, and pinned apart on the fresh load jointly,
// never by a figure alone here, by the img_id+decoded-gated
// op 239 twin here against the decoded-gated charge op 265
// beside it at the img_id-0 stamp); the gate twin overlap with
// op 269 (identical figures on every stamp in this judge where
// the unfailed record stands at decoded dims — separated
// jointly, never by a figure alone here, by the
// img_id+decoded-gated op 239 twin here against the img_id-gated
// charge op 269 beside it at the dec-zero stamps: op 269 stands
// at 160 in full while op 248 falls to 160 with op 239 at 0);
// the charge separation from op 272 (the same stamps weigh 800
// there while weighing 160 here); the count separation from
// op 271 (the same stamps count 1 there while weighing 160
// here).
// This sum and op 239 partition the img_id+decoded-gated
// decoded-byte total against the with-img_id-at-decoded-dims at
// decoded-dims parent op 248 — pinned equality of the partition
// on every stamp.
fn unfailed_id_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id+natural-gated NATURAL image BYTES (RGBA8 per
// natural pixel): the sum of nat_w*nat_h*4 over every record whose
// host decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) AND whose
// natural dims are BOTH nonzero (`nat_w != 0` AND `nat_h != 0`,
// the words the per-record reads report ops 113/114) — NO
// dec-nonzero terms (a zero decoded dim charges nothing here
// either way) — the natural-gated twin of
// `unfailed_id_natural_image_bytes` op 268 on the gate (batch
// 152, #206), exactly as
// `failed_id_natural_natural_image_bytes` op 242 weighs natural
// bytes on the failed img_id+natural gate and this sum twins
// op 242 on the failed word — the nineteenth complement read in
// the family, arriving as the natural-gated twin of batch 146's
// img_id-gated twin. The complement separation from op 244 (once
// any record stands failed with an img_id at natural dims, op 244
// still weighs it at 900 total while this sum stands at 800;
// with the adopted record restamped failed op 242/op 244 stand
// at 900/900 — both records failed at natural dims — while this
// sum stands at 0); the partition separation from op 242 (this
// sum resolves op 274 + op 242 == op 244 on EVERY stamp — pinned
// 800+100==900 with one record failed at nat 5x5 dec 3x7 img 9,
// 800+0==800 at img_id 0 — the partition HOLDS at the img_id-0
// stamp, NO denial: the img_id-0 failed record weighing 0
// natural bytes under op 244 too falls both sums alike (its 36
// natural bytes weigh under op 241/op 249 while standing 0
// here) — beside op 273 + op 239 == 160 == op 248 partitioning
// at 160 and op 268 + op 225 == 800 == op 244 partitioning at
// 800; 800+0==800 at nat_w 0 and nat_h 0 (the nat-zero charge
// falls on BOTH sums alike: op 242 falls to 0 and op 244 falls
// to 800, zero-term stamps, NO denial — unlike a dec-gated
// parent which would stand full at the same stamps beside
// op 274 + op 242 == 800 == op 244), 800+100==900 at dec_w 0
// and dec_h 0 (the failed record still charges its natural
// bytes in full under op 242/op 244 — NO dec-nonzero terms
// here, both records stand), 0+900==900 with idx 0 restamped
// failed — both failed records weigh under op 242/op 244, idx 1
// behind dec_h 0 standing here because no dec term gates this
// sum, beside op 273 + op 239 == 0+160==160 == op 248 — and
// 0+64==64 in chrome); the adopted separation from op 244 (the
// adopted idx 0 weighs the same 800 here at once — pinned
// overlap); the img_id separation from op 267 (identical
// figures on every stamp where the unfailed record carries an
// img_id at natural dims — separated structurally by the
// img_id term here against the natural-gated charge there, and
// pinned apart on the fresh load jointly, never by a figure
// alone here, by the img_id+natural-gated op 242 twin here
// against the natural-gated charge op 267 beside it at the
// img_id-0 stamp); the gate twin overlap with op 268 (identical
// figures on every stamp in this judge where the unfailed
// record stands at natural dims — separated jointly, never by
// a figure alone here, by the img_id+natural-gated op 242 twin
// here against the img_id-gated charge op 268 beside it at the
// nat-zero stamps: op 268 stands at 800 in full while op 244
// falls to 800 with op 242 at 0); the decoded-gated separation
// from op 272 (identical figures on every stamp in this judge
// where the unfailed record stands at decoded dims — separated
// jointly, never by a figure alone here, by the
// img_id+natural-gated op 242 twin here against the
// img_id+decoded-gated charge op 272 beside it at the dec-zero
// stamps: op 272 falls with the failed record behind dec_h 0
// while this sum stands at 800 in full); the charge separation
// from op 273 (the same stamps weigh 160 there while weighing
// 800 here); the count separation from op 270 (the same stamps
// count 1 there while weighing 800 here).
// This sum and op 242 partition the img_id+natural-gated
// natural-byte total against the with-img_id-at-natural-dims at
// natural-dims parent op 244 — pinned equality of the partition
// on every stamp.
fn unfailed_id_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id+both-dims-gated NATURAL image BYTES (RGBA8 per
// natural pixel): the sum of nat_w*nat_h*4 over every record whose
// host decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) AND whose
// natural dims are BOTH nonzero AND whose decoded dims are BOTH
// nonzero (the words the per-record reads report ops
// 113/114/115/116) — the both-dims twin of
// `unfailed_id_natural_natural_image_bytes` op 274 on the gate
// (batch 153, #206), exactly as
// `failed_id_nat_dec_natural_image_bytes` op 228 weighs natural
// bytes on the failed img_id+both-dims gate and this sum twins
// op 228 on the failed word — the twentieth complement read in
// the family, arriving as the both-dims twin of batch 152's
// natural-gated twin. The complement separation from op 230 (once
// any record stands failed at both dims, op 230 still weighs it
// at 900 total while this sum stands at 800; with the adopted
// record restamped failed op 228/op 230 stand at 800/800 — both
// records at both dims counting there, idx 1 behind dec_h 0
// falling out of both — while this sum stands at 0); the
// partition separation from op 228 (this sum resolves
// op 275 + op 228 == op 230 on EVERY stamp — pinned 800+100==900
// with one record failed at nat 5x5 dec 3x7 img 9, 800+0==800 at
// img_id 0 — the partition HOLDS, NO denial: the img_id-0 failed
// record weighing 0 natural bytes under op 230 too falls both
// sums alike (its 36 natural bytes weigh under op 241/op 249
// while standing 0 here) — beside op 274 + op 242 == 800 == op 244
// partitioning at 800 at the same stamps; 800+0==800 at nat_w 0
// and nat_h 0 (the nat-zero charge falls on BOTH sums alike: op
// 228 falls to 0 and op 230 falls to 800, zero-term stamps, NO
// denial); 800+0==800 at dec_w 0 and dec_h 0 (the dec-zero charge
// falls on BOTH sums alike: op 228 falls to 0 and op 230 falls to
// 800, zero-term stamps, NO denial — unlike the natural-gated
// pair op 274/op 242 which stands at 800/100 beside it, the
// failed record still charging its natural bytes under op 242 /
// op 244 because no dec term gates those sums); 0+800==800 with
// idx 0 restamped failed — idx 0 failed at both dims weighs
// under op 228/op 230, idx 1 behind dec_h 0 falling out of both,
// beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still
// weighing there, NO dec term) — and 0+64==64 in chrome); the
// adopted separation from op 230 (the adopted idx 0 weighs the
// same 800 here at once — pinned overlap); the img_id separation
// from op 262 (identical figures on every stamp where the
// unfailed record carries an img_id at both dims — separated
// structurally by the img_id term here against the both-dims
// charge there, and pinned apart jointly, never by a figure
// alone here, by the img_id+both-dims-gated op 228 twin here
// against the both-dims charge op 262 beside it at the img_id-0
// stamp); the gate twin overlap with op 274 (identical figures
// on every stamp in this judge where the unfailed record stands
// at decoded dims — separated jointly, never by a figure alone
// here, by the img_id+both-dims-gated op 228 twin here against
// the natural-gated charge op 274 beside it at the dec-zero
// stamps: op 274 stands at 800 in full while op 230 falls to 800
// with op 228 at 0); the decoded-gated separation from op 272
// (identical figures on every stamp in this judge where the
// unfailed record stands at both dims — separated jointly, never
// by a figure alone here, by the img_id+both-dims-gated op 228
// twin here against the img_id+decoded-gated charge op 272
// beside it at the nat-zero stamps: op 272 charges a zero term
// there while op 230 falls to 800); the charge separation from
// op 273 (the same stamps weigh 160 there while weighing 800
// here); the count separation from op 270 (the same stamps count
// 1 there while weighing 800 here).
// This sum and op 228 partition the img_id+both-dims-gated
// natural-byte total against the adopted-both-dims at
// natural-dims parent op 230 — pinned equality of the partition
// on every stamp.
fn unfailed_id_nat_dec_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id+both-dims-gated DECODED image BYTES (RGBA8 per
// decoded pixel): the sum of dec_w*dec_h*4 over every record whose
// host decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) AND whose
// natural dims are BOTH nonzero AND whose decoded dims are BOTH
// nonzero (the words the per-record reads report ops
// 113/114/115/116) — the decoded-charge twin of
// `unfailed_id_nat_dec_natural_image_bytes` op 275 (batch 154,
// #206), exactly as `failed_id_nat_dec_decoded_image_bytes`
// op 229 weighs decoded bytes on the failed img_id+both-dims gate
// and this sum twins op 229 on the failed word — the twenty-first
// complement read in the family, arriving as the decoded-charge
// twin of batch 153's both-dims twin. The complement separation
// from op 231 (once any record stands failed at both dims, op 231
// still weighs it at 244 total while this sum stands at 160; with
// the adopted record restamped failed op 229/op 231 stand at
// 160/160 — idx 0 failed at both dims counting there, idx 1 behind
// dec_h 0 falling out of both — while this sum stands at 0); the
// partition separation from op 229 (this sum resolves
// op 276 + op 229 == op 231 on EVERY stamp — pinned 160+84==244
// with one record failed at nat 5x5 dec 3x7 img 9, 160+0==160 at
// img_id 0 — the partition HOLDS, NO denial: the img_id-0 failed
// record weighing 0 decoded bytes under op 231 too falls both sums
// alike (its 24 decoded bytes weigh under op 236/op 250 while
// standing 0 here) — beside op 275 + op 228 == 800 == op 230
// partitioning at 800 at the same stamps; 160+0==160 at nat_w 0
// and nat_h 0 (the nat term excludes the failed record from BOTH
// sums alike: op 229 falls to 0 and op 231 falls to 160, NO denial
// — beside op 273 + op 239 == 244 == op 248 at 244, the failed
// record's decoded bytes still charging there, NO nat term);
// 160+0==160 at dec_w 0 and dec_h 0 (the dec-zero charge falls on
// BOTH sums alike: op 229 falls to 0 and op 231 falls to 160 —
// beside op 273 + op 239 == 160 == op 248 partitioning at 160, the
// dec-gated twin standing there with op 239 at 0; the failed
// record still charges its natural bytes under op 228/op 230, op
// 275 standing at 800 there); 0+160==160 with idx 0 restamped
// failed — idx 0 failed at both dims weighs under op 229/op 231,
// idx 1 behind dec_h 0 falling out of both, beside op 275 + op 228
// == 0+800==800 == op 230 — and 0+48==48 in chrome); the adopted
// separation from op 231 (the adopted idx 0 weighs the same 160
// here at once — pinned overlap); the img_id separation from
// op 263 (identical figures on every stamp where the unfailed
// record carries an img_id at both dims — separated structurally
// by the img_id term here against the both-dims charge there, and
// pinned apart jointly, never by a figure alone here, by the
// img_id+both-dims-gated op 229 twin here against the both-dims
// charge op 263 beside it at the img_id-0 stamp); the gate twin
// overlap with op 275 (identical gate, decoded charge here — the
// same stamps weigh 800 there while weighing 160 here); the
// decoded-gated separation from op 273 (identical figures on
// every stamp in this judge where the unfailed record stands at
// both dims — separated jointly, never by a figure alone here, by
// the img_id+both-dims-gated op 229 twin here against the
// img_id+decoded-gated charge op 273 beside it at the nat-zero
// stamps: op 273 stands at 160 in full while op 231 falls to 160
// with op 229 at 0); the charge separation from op 275 (the same
// stamps weigh 800 there while weighing 160 here); the count
// separation from op 270 (the same stamps count 1 there while
// weighing 160 here).
// This sum and op 229 partition the img_id+both-dims-gated
// decoded-byte total against the adopted-both-dims at
// decoded-dims parent op 231 — pinned equality of the partition
// on every stamp.
fn unfailed_id_nat_dec_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id+both-dims-gated image COUNT: the count of every
// record whose host decode stamp did not fail (`failed == 0`, the
// word the per-record read reports) AND which carries a nonzero
// `img_id` (the identity word the per-record read reports op 112)
// AND whose natural dims are BOTH nonzero AND whose decoded dims
// are BOTH nonzero (the words the per-record reads report ops
// 113/114/115/116) — the count twin of
// `unfailed_id_nat_dec_natural_image_bytes` op 275 and
// `unfailed_id_nat_dec_decoded_image_bytes` op 276 on the same gate
// (batch 155, #206), exactly as `failed_id_nat_dec_image_count`
// op 227 counts on the failed img_id+both-dims gate and this count
// twins op 227 on the failed word — the twenty-second complement
// read in the family, arriving as the count twin of batch 154's
// decoded-bytes twin; the gate trio op275/op276/op277 is now
// complete. The complement separation from op 253 (once any record
// stands failed at both dims, op 253 still counts it at 2 total
// while this count stands at 1; with the adopted record restamped
// failed op 227/op 253 stand at 1/1 — idx 0 failed at both dims
// counting there, idx 1 behind dec_h 0 falling out of all three —
// while this count stands at 0); the partition separation from
// op 227 (this count resolves op 277 + op 227 == op 253 on EVERY
// stamp EXCEPT the img_id-0 stamp — pinned 1+0==1 with the adopted
// record, 1+1==2 with one record failed at nat 5x5 dec 3x7 img 9,
// 1+0 != 2 at img_id 0 — the partition DENIED at the img_id-0 stamp,
// the denial pinned: the img_id-0 failed record counts under op 253
// alone while falling BOTH twins alike (its 24 decoded bytes weigh
// under op 236/op 250 while standing 0 in both twins here) — unlike
// batch154 op 276, where the same record weighed 0 decoded bytes
// under op 231 too and the partition held — beside op 275 + op 228
// == 800 == op 230 and op 276 + op 229 == 160 == op 231 partitioning
// at their parents at the same stamps; 1+0==1 at nat_w 0 and nat_h 0
// (the nat-zero charge falls on ALL THREE alike: op 227 falls to 0
// and op 253 falls to 1 — beside op 273 + op 239 == 244 == op 248 at
// 244, the failed record's decoded bytes still charging there, NO
// nat term); 1+0==1 at dec_w 0 and dec_h 0 (the dec-zero charge
// falls on ALL THREE alike: op 227 falls to 0 and op 253 falls to 1
// — beside op 276 + op 229 == 160 == op 231 partitioning at 160, the
// dec-gated twin standing there with op 239 at 0; the failed record
// still charges its natural bytes under op 242/op 244 there);
// 0+1==1 with idx 0 restamped failed — idx 0 failed at both dims
// counts under op 227/op 253, idx 1 behind dec_h 0 falling out of
// all three, beside op 275 + op 228 == 0+800==800 == op 230 and
// op 276 + op 229 == 0+160==160 == op 231 — and 0+1==1 in chrome);
// the adopted separation from op 253 (the adopted idx 0 counts the
// same 1 here at once — pinned overlap); the img_id separation from
// op 261 (identical figures on every stamp where the unfailed
// record carries an img_id at both dims — separated structurally
// by the img_id term here against the both-dims count there, and
// pinned apart jointly, never by a figure alone here, by the
// img_id+both-dims-gated op 227 twin here against the both-dims
// count op 253 beside it at the img_id-0 stamp, where op 261 still
// counts the img_id-0 failed record at 1 while op 253 stands at 2
// and both twins stand at 0/1); the gate twin overlap with op 275
// and op 276 (identical gate, count charge here — the same stamps
// weigh 800/160 there while counting 1 here); the decoded-gated
// separation from op 271 (identical figures on every stamp in this
// judge where the unfailed record stands at both dims — separated
// jointly, never by a figure alone here, by the
// img_id+both-dims-gated op 227 twin here against the
// img_id+decoded-gated count op 271 beside it at the nat-zero
// stamps: op 271 stands at 1 while op 253 falls to 1 with op 227
// at 0); the charge separation from op 275/op 276 (the same stamps
// weigh 800/160 there while counting 1 here).
// This count and op 227 partition the img_id+both-dims-gated
// record total against the ungated both-dims parent op 253 —
// pinned equality of the partition on every stamp except the
// img_id-0 stamp, where the img_id-0 record counts under op 253
// alone and the partition is DENIED (1+0 != 2).
fn unfailed_id_nat_dec_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// UNFAILED img_id+natural-gated DECODED image BYTES (RGBA8 per
// decoded pixel): the sum of dec_w*dec_h*4 over every record whose
// host decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) AND whose
// natural dims are BOTH nonzero (the words the per-record reads
// report ops 113/114) — NO decoded-dims term — the decoded-charge
// twin of `unfailed_id_natural_natural_image_bytes` op 274
// (batch 156, #206), exactly as
// `failed_id_natural_decoded_image_bytes` op 240 weighs decoded
// bytes on the failed img_id+natural gate and this sum twins
// op 240 on the failed word — the twenty-third complement read
// in the family, arriving as the decoded-charge twin of batch
// 152's natural-gated twin. The complement separation from
// op 245 (once any record stands failed at natural dims, op 245
// still weighs it at 244 total while this sum stands at 160; with
// the adopted record restamped failed op 240/op 245 stand at
// 160/160 — idx 0 failed at natural dims weighing there, idx 1
// behind dec_h 0 charging a zero term in all three, NO dec term
// — while this sum stands at 0); the partition separation from
// op 240 (this sum resolves op 278 + op 240 == op 245 on EVERY
// stamp EXCEPT the nat-zero stamps — pinned 160+0==160 with the
// adopted record, 160+84==244 with one record failed at nat 5x5
// dec 3x7 img 9, 160+0==160 at img_id 0 — the partition HOLDS
// there, NO denial: the img_id-0 failed record weighing 0 decoded
// bytes under op 245 too falls both sums alike (its 24 decoded
// bytes weigh under op 236/op 250 while standing 0 here) —
// beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 ==
// 800 == op 230 partitioning at their parents at the same stamps;
// 160+0 != 244 at nat_w 0 and nat_h 0 (the nat-zero charge falls
// on BOTH twins alike but NOT on the parent: op 240 falls to 0
// while op 245 HOLDS at 244 — the partition DENIED at the
// nat-zero stamps, the denial pinned: the nat-zero failed record
// weighs its 84 decoded bytes under op 245 alone while falling
// BOTH twins alike (its 84 decoded bytes weigh under op 239/op
// 248, NO nat term there, while standing 0 here) — unlike batch
// 154 op 276, where the nat-zero stamps fell both sums alike and
// the partition held — beside op 274 + op 242 == 800 == op 244
// partitioning at 800 at the same stamps); 160+0==160 at dec_w 0
// and dec_h 0 (NO dec term gates this sum: the failed record
// behind dec_w 0 charges a zero term in ALL THREE — op 240 falls
// to 0 and op 245 falls to 160 — beside op 276 + op 229 == 160 ==
// op 231 at 160, the failed record still charging its natural
// bytes under op 242/op 244 there, op 274 standing at 800);
// 0+160==160 with idx 0 restamped failed — idx 0 failed at
// natural dims weighs under op 240/op 245, idx 1 behind dec_h 0
// charging a zero term in all three, beside op 274 + op 242 ==
// 0+900==900 == op 244 (idx 1 still weighing there) — and
// 0+48==48 in chrome); the adopted separation from op 245 (the
// adopted idx 0 weighs the same 160 here at once — pinned
// overlap); the img_id separation from op 266 (identical figures
// on every stamp where the unfailed record carries an img_id at
// natural dims — separated structurally by the img_id term here
// against the natural-gated charge there, and pinned apart
// jointly, never by a figure alone here, by the
// img_id+natural-gated op 240 twin here against the
// natural-gated charge op 266 beside it at the img_id-0 stamp);
// the gate twin overlap with op 274 and op 269 (identical gate
// on op 274, decoded charge here — the same stamps weigh 800
// there while weighing 160 here; op 269 identical figures here
// where the unfailed record stands at natural dims — separated
// jointly, never by a figure alone here, by the op 240 twin here
// at the nat-zero stamps: op 269 stands at 160 in full while
// op 245 holds at 244 with op 240 at 0); the decoded-gated
// separation from op 273 (identical figures on every stamp in
// this judge where the unfailed record stands at decoded dims —
// separated jointly, never by a figure alone here, by the
// img_id+natural-gated op 240 twin here against the
// img_id+decoded-gated charge op 273 beside it at the nat-zero
// stamps: op 273 stands at 160 in full while op 245 holds at 244
// with op 240 at 0); the charge separation from op 274 (the same
// stamps weigh 800 there while weighing 160 here).
// This sum and op 240 partition the img_id+natural-gated
// decoded-byte total against the with-img_id at decoded-dims
// parent op 245 — pinned equality of the partition on every
// stamp except the nat-zero stamps, where the nat-zero record
// weighs under op 245 alone and the partition is DENIED
// (160+0 != 244).
fn unfailed_id_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// UNFAILED img_id+natural-gated image COUNT: the count of every
// record whose host decode stamp did not fail (`failed == 0`, the
// word the per-record read reports) AND which carries a nonzero
// `img_id` (the identity word the per-record read reports op 112)
// AND whose natural dims are BOTH nonzero (`nat_w != 0` AND
// `nat_h != 0`, the words the per-record reads report ops 113/114)
// — NO dec terms — the count twin of
// `unfailed_id_natural_natural_image_bytes` op 274 (batch 152,
// #206) and `unfailed_id_natural_decoded_image_bytes` op 278
// (batch 156, #206) on the same gate — the gate trio
// op274/op278/op279 now complete — exactly as
// `failed_id_natural_image_count` op 226 counts on the failed
// img_id+natural gate and this count twins op 226 on the failed
// word — the twenty-fourth complement read in the family,
// arriving as the count twin of batch 152's natural-gated twin
// as completed by batch 156's decoded-charge twin. The
// complement separation from op 243 (once any record stands
// failed with an img_id at natural dims, op 243 still counts it
// at 2 total while this count stands at 1; with the adopted
// record restamped failed op 226/op 243 stand at 2/2 — both
// records at natural dims counting there, idx 1 behind dec_h 0
// still counting because no dec term gates this count — while
// this count stands at 0); the partition separation from op
// 226 (this count resolves op 279 + op 226 == op 243 on EVERY
// stamp EXCEPT the nat-zero stamps — pinned 1+0==1 with the
// adopted record, 1+1==2 with one record failed at nat 5x5 dec
// 3x7 img 9, 1+0==1 at img_id 0 — the partition HOLDS there, NO
// denial: the img_id-0 failed record carries no img_id, so the
// parent op 243 counts NOTHING for it either (the parent falls
// to 1; its 24 decoded bytes weigh under op 236/op 250 while
// standing 0 in all three) — beside op 274 + op 242 == 800 ==
// op 244 and op 278 + op 240 == 160 == op 245 partitioning at
// their parents at the same stamps — 1+0 != 2 at nat_w 0 and
// nat_h 0 (the nat-zero charge falls on BOTH twins alike but
// NOT on the parent: op 226 falls to 0 while op 243 HOLDS at 2
// — the partition DENIED at the nat-zero stamps, the denial
// pinned: the nat-zero failed record counts under op 243 alone
// while falling BOTH twins alike (its 84 decoded bytes weigh
// under op 239/op 248, NO nat term there, while standing 0 in
// both twins here) — unlike batch156 op 278, whose parent op
// 245 weighs decoded bytes so the img_id-0/denial pattern
// differs by the charge) — 1+1==2 at dec_w 0 and dec_h 0 (NO
// dec term gates this count: the failed record behind dec_w 0
// still counts in BOTH twins and the parent — beside op 276 +
// op 229 == 160 == op 231 at 160, the failed record still
// charging its natural bytes under op 242/op 244 there, op 274
// standing at 800); 0+2==2 with idx 0 restamped failed — idx 0
// failed at natural dims counts under op 226/op 243, idx 1
// behind dec_h 0 still counting in all three, beside op 274 +
// op 242 == 0+900==900 == op 244 (idx 1 still weighing there)
// — and 0+1==1 in chrome); the adopted separation from op 243
// (the adopted idx 0 counts the same 1 here at once — pinned
// overlap); the img_id separation from op 260 (identical
// figures on every stamp where the unfailed record carries an
// img_id at natural dims — separated structurally by the
// img_id term here against the natural-gated count there, and
// pinned apart jointly, never by a figure alone here, by the
// img_id+natural-gated op 226 twin here against the
// natural-gated count op 260 beside it at the img_id-0 stamp);
// the gate twin overlap with op 274 and op 278 (identical gate
// on both, bytes charged there — the same stamps weigh 800/160
// there while counting 1 here); the img_id-gated separation
// from op 270 (identical figures on every stamp in this judge
// where the unfailed record stands at natural dims — separated
// jointly, never by a figure alone here, by the
// img_id+natural-gated op 226 twin here against the img_id-gated
// count op 270 beside it at the nat-zero stamps: op 270 stands
// at 1 in full while op 243 holds at 2 with op 226 at 0); the
// decoded-gated separation from op 271 (identical figures on
// every stamp in this judge where the unfailed record stands
// at decoded dims — separated jointly, never by a figure alone
// here, by the img_id+natural-gated op 226 twin here against
// the img_id+decoded-gated count op 271 beside it at the
// nat-zero stamps: op 271 stands at 1 in full while op 243
// holds at 2 with op 226 at 0); the charge separation from op
// 274 (the same stamps weigh 800 there while counting 1 here).
// This count and op 226 partition the img_id+natural-gated
// count total against the with-img_id parent op 243 — pinned
// equality of the partition on every stamp except the nat-zero
// stamps, where the nat-zero record counts under op 243 alone
// and the partition is DENIED (1+0 != 2).
fn unfailed_id_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
// TOTAL decoded-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose
// decoded dims are BOTH nonzero (`dec_w != 0` AND `dec_h != 0`,
// the words the per-record reads report ops 115/116) — NO failed
// term, NO img_id term, NO nat-nonzero terms — the ungated twin
// of `unfailed_decoded_natural_image_bytes` op 264 (batch 142,
// #206) and `failed_decoded_natural_image_bytes` op 235 on the
// same gate, exactly as `total_natural_image_bytes` op 249
// stands as the ungated parent inside the ungated family; this
// sum is the ungated parent of ops 235/247/264 and the
// decoded-gated natural-charge twin of the ungated family —
// arriving as the decoded-gated natural-bytes twin of the
// ungated totals (batch 158, #206). The failed-word separation
// from op 264 (once any record stands failed at decoded dims,
// op 264 falls to 800 total while this sum stands at 900; with
// the adopted record restamped failed op 264 stands at 0 while
// this sum stands at 800 — the failed toggle moves op 264 and
// leaves this sum untouched); the partition separation from
// ops 264/235 (this sum resolves op 264 + op 235 == op 280 on
// EVERY stamp — pinned 800+0==800 with the adopted record,
// 800+100==900 with one record failed at nat 5x5 dec 3x7 img
// 9, 800+36==836 at img_id 0 — the partition HOLDS at the
// img_id-0 stamp against op 247 at 800, the pinned img_id
// separation arriving from the ungated side: the img_id-0
// failed record weighs its 36 natural bytes here and under
// op 235 alone while standing 0 under the img_id-gated parent
// op 247, beside op 274 + op 242 == 800 == op 244 and op 275 +
// op 228 == 800 == op 230 partitioning at their parents at the
// same stamps — 800+0==800 at nat_w 0 and nat_h 0 (the
// nat-zero charge falls on ALL THREE alike as a zero term:
// op 235 falls to 0 and this sum falls to 800 while op 247
// HOLDS at 800 with the adopted record's charge — NO denial
// here, unlike batch144 op 266 + op 237 against op 250 where
// the nat-zero failed record's 84 decoded bytes weighed under
// the parent alone) — 800+0==800 at dec_w 0 and dec_h 0 (the
// dec gate drops the failed record here and in both split
// twins alike — beside op 276 + op 229 == 160 == op 231 at
// 160, the failed record still charging its natural bytes
// under op 249/op 242/op 244 there) — 0+800==800 with idx 0
// restamped failed (idx 0 failed at decoded dims still weighs
// here in full beside idx 1 behind dec_h 0 dropped by the dec
// gate) — and 0+64==64 in chrome); the adopted separation
// from op 249 (the adopted idx 0 weighs the same 800 here at
// once — pinned overlap; a record behind dec_w 0 still weighs
// its 100 natural bytes under op 249 while falling here — the
// dec-gate separation); the img_id separation from op 247
// (identical figures on every stamp where every dec-gated
// record carries an img_id — separated structurally by the
// img_id term there against the ungated gate here, and pinned
// apart at the img_id-0 stamp: op 247 falls to 800 while this
// sum holds at 836); the both-dims twin overlap with op 254
// (identical figures on every stamp where the records stand
// at both dims — separated structurally by the nat terms there
// against the dec terms here); the gate twin overlap with
// op 262 (identical figures on every stamp in this judge where
// the unfailed record stands at both dims — separated
// jointly, never by a figure alone here, by the failed-word
// twin op 235 here against the unfailed twin op 264 beside it
// at the restamp-failed stamp, where op 262 falls to 0 while
// this sum stands at 800); the count/charge separation from
// op 251 (the same stamps count 2 there while weighing 900
// here); the charge separation from op 250's decoded twin
// (the idx 0 stamp weighs 800 here while weighing 160 there).
// This sum and ops 264/235 partition the decoded-gated
// natural-byte total against the ungated parent itself —
// pinned equality of the partition on every stamp.
fn total_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// TOTAL decoded-gated DECODED image BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose
// decoded dims are BOTH nonzero (`dec_w != 0` AND `dec_h != 0`,
// the words the per-record reads report ops 115/116) — NO
// failed term, NO img_id term, NO nat-nonzero terms — the
// ungated twin of `unfailed_decoded_decoded_image_bytes`
// op 265 (batch 143, #206) and
// `failed_decoded_decoded_image_bytes` op 236 on the same
// gate, exactly as `total_decoded_image_bytes` op 250 stands
// as the ungated parent inside the ungated family; this sum
// is the ungated parent of ops 236/248/265 and the
// decoded-charge twin of `total_decoded_natural_image_bytes`
// op 280 (batch 158, #206) on the same gate. The failed-word
// separation from op 265 (once any record stands failed at
// decoded dims, op 265 falls to 160 total while this sum
// stands at 244; with the adopted record restamped failed
// op 265 stands at 0 while this sum stands at 160 — the
// failed toggle moves op 265 and leaves this sum untouched);
// the partition separation from ops 265/236 (this sum
// resolves op 265 + op 236 == op 281 on EVERY stamp — pinned
// 160+0==160 with the adopted record, 160+84==244 with one
// record failed at nat 5x5 dec 3x7 img 9, 160+24==184 at
// img_id 0 — the partition HOLDS at the img_id-0 stamp
// against op 248 at 160, the pinned img_id separation
// arriving from the ungated side: the img_id-0 failed
// record weighs its 24 decoded bytes here and under op 236
// alone while standing 0 under the img_id-gated parent
// op 248, beside op 274 + op 242 == 800 == op 244 and
// op 280 == op 264 + op 235 == 800 == op 247 partitioning at
// their parents at the same stamps — 160+84==244 at nat_w 0
// and nat_h 0 (NO nat term gates this sum: the nat-zero
// failed record weighs its 84 decoded bytes here in full
// beside op 280 falling to 800 on its zero natural term —
// the nat separation) — 160+0==160 at dec_w 0 and dec_h 0
// (the dec gate drops the failed record here and in both
// split twins alike — beside op 280 at 800 with idx 0 alone
// weighing there) — 0+160==160 with idx 0 restamped failed
// (idx 0 failed at decoded dims still weighs here in full
// beside idx 1 behind dec_h 0 dropped by the dec gate) —
// and 0+48==48 in chrome); the adopted separation from
// op 250 (the adopted idx 0 weighs the same 160 here at
// once — pinned overlap; a record behind dec_w 0 charges a
// zero decoded term under op 250 while falling here — the
// dec-gate separation); the img_id separation from op 248
// (identical figures on every stamp where every dec-gated
// record carries an img_id — separated structurally by the
// img_id term there against the ungated gate here, and
// pinned apart at the img_id-0 stamp: op 248 falls to 160
// while this sum holds at 184); the both-dims twin overlap
// with op 255 (identical figures on every stamp where the
// records stand at both dims — separated structurally by
// the nat terms there against the dec terms here, and pinned
// apart at the nat-zero stamps: op 255 falls to 160 while
// this sum holds at 244); the gate twin overlap with op 263
// (identical figures on every stamp in this judge where the
// unfailed record stands at both dims — separated jointly,
// never by a figure alone here, by the failed-word twin
// op 236 here against the unfailed twin op 265 beside it at
// the restamp-failed stamp, where op 263 falls to 0 while
// this sum stands at 160); the count/charge separation from
// op 251 (the same stamps count 2 there while weighing 244
// here); the charge separation from op 280's natural twin
// (the idx 0 stamp weighs 160 here while weighing 800
// there). This sum and ops 265/236 partition the
// decoded-gated decoded-byte total against the ungated
// parent itself — pinned equality of the partition on every
// stamp.
fn total_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// TOTAL natural-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose
// natural dims are BOTH nonzero (`nat_w != 0` AND `nat_h != 0`,
// the words the per-record reads report ops 113/114) — NO
// failed term, NO img_id term, NO dec-nonzero terms — the
// ungated twin of `unfailed_natural_natural_image_bytes`
// op 267 and `failed_natural_natural_image_bytes` op 241 on
// the same gate, exactly as `total_natural_image_bytes`
// op 249 stands as the ungated parent inside the ungated
// family; this sum is the ungated parent of ops 241/249/267,
// the natural-charge twin of `total_both_natural_image_bytes`
// op 254's gate-swap and `total_decoded_natural_image_bytes`
// op 280 (batch 158) on the swapped gate, and the
// natural-gated twin of `total_decoded_decoded_image_bytes`
// op 281 (batch 159) on the swapped gate (batch 160, #206).
// The failed-word separation from op 267 (once any record
// stands failed at natural dims, op 267 falls to 800 total
// while this sum stands at 900; with the adopted record
// restamped failed op 267 stands at 0 while this sum stands
// at 900 — the failed toggle moves op 267 and leaves this
// sum untouched); the partition separation from ops
// 267/241 (this sum resolves op 267 + op 241 == op 282 on
// EVERY stamp — pinned 800+0==800 with the adopted record,
// 800+100==900 with one record failed at nat 5x5 dec 3x7 img
// 9, 800+36==836 at img_id 0 — the partition HOLDS at the
// img_id-0 stamp against op 242 at 800, the pinned img_id
// separation arriving from the ungated side: the img_id-0
// failed record weighs its 36 natural bytes here and under
// op 241 alone while standing 0 under the img_id-gated twin
// op 242, beside op 274 + op 242 == 800 == op 244 and
// op 280 == op 264 + op 235 == 836 == op 249 partitioning at
// their parents at the same stamps — 800+0==800 at nat_w 0
// and nat_h 0 (the nat gate drops the nat-zero failed record
// here and in both split twins alike: this sum falls to 800,
// op 241 falls to 0, op 242 holds at 800 with the adopted
// record's charge — the nat separation, inverse of batch159
// where no nat term gated op 281 and the nat-zero record
// weighed its decoded bytes in full beside op 280 at 800) —
// 800+100==900 at dec_w 0 and dec_h 0 (NO dec term gates this
// sum: the dec-zero failed record weighs its 100 natural
// bytes here in full beside op 280 falling to 800 on its dec
// gate and op 281 falling to 160 on its dec gate — the dec
// separation, inverse of batch159) — 0+900==900 with idx 0
// restamped failed (idx 0 failed at natural dims still weighs
// here in full beside idx 1 behind dec_h 0 still counted here
// by the nat gate) — and 0+64==64 in chrome); the adopted
// separation from op 249 (the adopted idx 0 weighs the same
// 800 here at once — pinned overlap; a record behind nat_w 0
// charges a zero natural term under op 249 while falling
// here — the nat-gate separation); the img_id separation
// from op 242 (identical figures on every stamp where every
// nat-gated record carries an img_id — separated structurally
// by the img_id term there against the ungated gate here, and
// pinned apart at the img_id-0 stamp: op 242 falls to 800
// while this sum holds at 836); the both-dims twin overlap
// with op 254 (identical figures on every stamp where the
// records stand at both dims — separated structurally by the
// dec terms there against the nat terms here, and pinned
// apart at the dec-zero stamps: op 254 falls to 800 while
// this sum holds at 900); the gate twin overlap with op 280
// (identical figures on every stamp where the records stand
// at decoded dims — separated structurally by the dec terms
// there against the nat terms here, and pinned apart at the
// dec-zero stamps: op 280 falls to 800 while this sum holds
// at 900; and at the nat-zero stamps: op 280 charges its
// zero natural term at 800 while this sum falls to 800 by the
// gate — separated jointly, never by a figure alone here);
// the count/charge separation from op 252 (the same stamps
// count 2 there while weighing 900 here); the charge
// separation from op 281's decoded twin (the idx 0 stamp
// weighs 800 here while weighing 160 there). This sum and
// ops 267/241 partition the natural-gated natural-byte total
// against the ungated parent itself — pinned equality of the
// partition on every stamp.
fn total_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// TOTAL natural-gated DECODED image BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose
// natural dims are BOTH nonzero (`nat_w != 0` AND `nat_h != 0`,
// the words the per-record reads report ops 113/114) — NO
// failed term, NO img_id term, NO dec-nonzero terms — the
// ungated twin of `unfailed_natural_decoded_image_bytes`
// op 266 and `failed_natural_decoded_image_bytes` op 237 on
// the same gate, exactly as `total_decoded_image_bytes`
// op 250 stands as the ungated decoded parent inside the
// ungated family; this sum is the ungated parent of ops
// 237/250/266, the decoded-charge twin of
// `total_natural_natural_image_bytes` op 282 (batch 160) on
// the same gate and the gate-swap twin of
// `total_decoded_decoded_image_bytes` op 281 (batch 159)
// (batch 161, #206).
// The failed-word separation from op 266 (once any record
// stands failed at natural dims, op 266 falls to 160 total
// while this sum stands at 244; with the adopted record
// restamped failed op 266 stands at 0 while this sum stands
// at 160 — the failed toggle moves op 266 and leaves this
// sum untouched); the partition separation from ops
// 266/237 (this sum resolves op 266 + op 237 == op 283 on
// EVERY stamp — pinned 160+0==160 with the adopted record,
// 160+84==244 with one record failed at nat 5x5 dec 3x7 img
// 9, 160+24==184 at img_id 0 — the partition HOLDS at the
// img_id-0 stamp against op 240 at 160, the pinned img_id
// separation arriving from the ungated side: the img_id-0
// failed record weighs its 24 decoded bytes here and under
// op 237 alone while standing 0 under the img_id-gated twin
// op 240, beside op 274 + op 242 == 800 == op 244 and
// op 280 == op 264 + op 235 == 836 == op 249 partitioning at
// their parents at the same stamps — 160+0==160 at nat_w 0
// and nat_h 0 (the nat gate drops the nat-zero failed record
// here and in both split twins alike: this sum falls to 160,
// op 237 falls to 0, op 242 holds at 800 with the adopted
// record's charge — the nat separation, inverse of batch160
// where no nat term gated op 281 and the nat-zero record
// weighed its decoded bytes in full beside op 280 at 800) —
// 160+0==160 at dec_w 0 and dec_h 0 (NO dec-nonzero term
// gates this sum: the dec-zero failed record stands under
// the nat gate here at a zero decoded charge beside op 280
// falling to 800 on its dec gate and op 281 falling to 160
// on its dec gate and op 282 holding at 900 — the dec
// separation, inverse of batch160) — 0+160==160 with idx 0
// restamped failed (idx 0 failed at natural dims still
// weighs its 160 decoded bytes here in full beside idx 1
// behind dec_h 0 still standing under the nat gate here at
// a zero decoded charge) — and 0+48==48 in chrome); the
// adopted separation from op 250 (the adopted idx 0 weighs
// the same 160 here at once — pinned overlap; a record
// behind nat_w 0 still weighs its decoded bytes under op 250
// while falling here — the nat-gate separation); the img_id
// separation from op 240 (identical figures on every stamp
// where every nat-gated record carries an img_id — separated
// structurally by the img_id term there against the ungated
// gate here, and pinned apart at the img_id-0 stamp: op 240
// falls to 160 while this sum holds at 184); the both-dims
// twin overlap with op 255 (identical figures on every stamp
// where the records stand at both dims — separated
// structurally by the dec terms there against the nat terms
// here, and pinned apart at the dec-zero stamps: op 255
// falls to 160 while this sum holds at 160 by its zero term
// — separated jointly, never by a figure alone here);
// the gate twin overlap with op 281 (identical figures on
// every stamp where the records stand at natural dims —
// separated structurally by the nat terms here against the
// dec terms there, and pinned apart at the nat-zero stamps:
// op 281 holds at 244 while this sum falls to 160); the
// count/charge separation from op 252 (the same stamps
// count 2 there while weighing 244 here); the charge
// separation from op 282's natural twin (the idx 0 stamp
// weighs 160 here while weighing 800 there). This sum and
// ops 266/237 partition the natural-gated decoded-byte
// total against the ungated decoded parent op 250 itself —
// pinned equality of the partition on every stamp.
fn total_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// TOTAL image RECORD count: every record in `images` (`eng.images.len`
// itself — NO failed term, NO img_id term, NO nat terms, NO dec
// terms) — the ungated twin of `unfailed_image_count` op 256
// and `failed_image_count` op 211, exactly as
// `total_natural_image_bytes` op 249 stands as the ungated
// parent inside the ungated family; this count is the ungated
// parent of ops 211/243/256 and the count twin of
// `total_natural_image_bytes` op 249 on the charge inside the
// ungated family (batch 162, #206).
// The rw partition equality with op 5 (this count resolves
// op 256 + op 211 == op 284 == op 5 on EVERY stamp — pinned
// 2+0==2 on a fresh load, 2+0==2 with the adopted record,
// 1+1==2 with one record failed at nat 5x5 dec 3x7 img 9,
// 1+1==2 at img_id 0 — the partition HOLDS at the img_id-0
// stamp against op 243 at 1, the pinned img_id separation
// arriving from the ungated side: the img_id-0 failed record
// counts here and under op 211 alone while standing 0 under
// the img_id-gated parent op 243, beside
// op 274 + op 242 == 800 == op 244 and
// op 280 == op 264 + op 235 == 836 == op 249 partitioning at
// their parents at the same stamps — 1+1==2 at nat_w 0 and
// nat_h 0 (NO nat term gates this count: the nat-zero failed
// record still counts here beside op 252 falling to 1 on its
// nat gate — the nat separation, inverse of batch161) —
// 1+1==2 at dec_w 0 and dec_h 0 (NO dec term gates this
// count: the dec-zero failed record still counts here beside
// op 251 falling to 1 on its dec gate — the dec separation,
// inverse of batch161) — 0+2==2 with idx 0 restamped failed
// (idx 0 failed still counts here in full beside idx 1 behind
// dec_h 0 still counted here) — and 0+1==1 in chrome); the
// failed-word separation from op 256 (once any record stands
// failed, op 256 falls to 1 total while this count stands at
// 2; with the adopted record restamped failed op 256 stands
// at 0 while this count stands at 2 — the failed toggle moves
// op 256 and leaves this count untouched); the img_id
// separation from op 243 (identical figures on every stamp
// where every record carries an img_id — separated
// structurally by the img_id term there against the ungated
// gate here, and pinned apart at the img_id-0 stamp: op 243
// falls to 1 while this count holds at 2); the dims-gate
// separations from ops 251/252/253 (a fresh record at zero
// dims counts here at once while ops 251/252/253 stand at 0 —
// pinned at load 2/1 here against 0/0 there; a record behind
// nat_w 0 still counts here while op 252 falls to 1; a record
// behind dec_w 0 still counts here while op 251 falls to 1);
// the count/charge separation from op 249 (the same stamps
// weigh 900 there while counting 2 here). This count and
// ops 256/211 partition the record total against the raw
// length op 5 itself — pinned equality of the partition on
// every stamp.
fn total_image_count(eng: Engine&) -> u64 {
    eng.images.len as u64
}
// With-img_id NATURAL-dims image RECORD count: every record
// carrying a nonzero `img_id` whose natural dims are BOTH
// nonzero — NO failed term, NO dec-nonzero terms — the count
// twin of `id_natural_image_bytes` op 244 (batch 122, #206)
// on the natural gate, exactly as
// `failed_id_natural_image_count` op 226 twins
// `id_image_count` op 243 on the nat terms inside the failed
// family and this count twins op 226 on the failed word —
// the ungated twin of `unfailed_id_natural_image_count`
// op 279 (batch 157, #206). The img_id separation from
// op 252 (a failed record restamped to img_id 0 still counts
// there at 2 total while this falls to 1); NO failed term
// separates it from op 226 (an adopted not-failed record
// counts here at once at 1 while op 226 stands at 0 — the
// failed separation, inverted); the nat terms separate it
// from op 243 (a record restamped to nat_w 0 still counts
// there at 2 while this holds at 1 — the nat separation);
// NO dec terms separate it from op 246 (a record behind
// dec_w 0 still counts here at 2 while op 246 falls to 1 —
// the dec separation); the count separates it from op 244's
// byte charge on the img_id gate (the idx 0 stamp counts 1
// here while weighing 800 there — the count/charge
// separation). This count and ops 279/226 partition the
// img_id+natural record total against the parent op 243
// itself — pinned equality of the partition on every stamp.
fn id_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
// With-img_id NATURAL-gated DECODED image BYTES (RGBA8 per
// decoded pixel): every record carrying a nonzero `img_id`
// whose natural dims are BOTH nonzero — NO failed term, NO
// dec-nonzero terms — each charging dec_w*dec_h*4 — the
// decoded-charge twin of `id_natural_image_bytes` op 244
// (batch 122, #206) on the img_id+natural gate, exactly as
// `id_natural_image_count` op 285 (batch 163, #206) twins
// op 244 on the charge inside the same gate and this sum
// twins op 244 on the charge — the ungated twin of
// `unfailed_id_natural_decoded_image_bytes` op 278
// (batch 156, #206). The img_id separation from op 283 (a
// failed record restamped to img_id 0 still weighs its 24
// decoded bytes there at 184 total while this falls to 160);
// NO failed term separates it from op 240 (an adopted
// not-failed record weighs here at once at 160 while op 240
// stands at 0 — the failed separation, inverted); the nat
// terms separate it from op 245 (a record restamped to nat_w
// 0 still weighs its decoded bytes here in full at 244
// under op 245 while this falls to 160 — the nat
// separation); NO dec-nonzero terms separate it from op 231
// (a record restamped to dec_w 0 charges a zero term here
// while falling out of op 231 — the dec separation); the
// decoded charge separates it from op 244's natural charge
// on the img_id+natural gate (the idx 0 stamp weighs 160
// here while weighing 800 there — the charge separation).
// This sum and ops 278/240 partition the img_id+natural
// decoded-byte total against the parent op 245 itself —
// pinned equality of the partition on every stamp.
fn id_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// With-img_id NATURAL-gated NATURAL image BYTES (RGBA8 per
// natural pixel): every record carrying a nonzero `img_id`
// whose natural dims are BOTH nonzero — NO failed term, NO
// dec-nonzero terms — each charging nat_w*nat_h*4 — the
// natural-charge twin of `id_natural_decoded_image_bytes` op 286
// (batch 164, #206) on the img_id+natural gate, exactly as
// `id_natural_image_count` op 285 (batch 163, #206) twins
// op 244 on the charge inside the same gate and this sum
// twins op 286 on the charge — the ungated twin of
// `unfailed_id_natural_natural_image_bytes` op 274
// (batch 152, #206). The img_id separation from op 282 (a
// failed record restamped to img_id 0 still weighs its 36
// natural bytes there at 836 total while this falls to 800);
// NO failed term separates it from op 242 (an adopted
// not-failed record weighs here at once at 800 while op 242
// stands at 0 — the failed separation, inverted); the nat
// terms separate it from op 244 (a record restamped to nat_w
// 0 still weighs its natural bytes here in full at 800
// under op 244 while this falls to 800 with a zero term —
// the nat separation); NO dec-nonzero terms separate it
// from op 230 (a record restamped to dec_w 0 still weighs
// its natural bytes here in full at 900 while falling out
// of op 230 — the dec separation); the natural charge
// separates it from op 286's decoded charge on the
// img_id+natural gate (the idx 0 stamp weighs 800 here
// while weighing 160 there — the charge separation).
// This sum and ops 274/242 partition the img_id+natural
// natural-byte total against the parent op 244 itself —
// pinned equality of the partition on every stamp.
fn id_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Background-image (ownerless) image-record COUNT: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the word the
// per-record read reports under op 118, stamped at style
// resolution by `css_compute_styles` (core/css.goose)
// for CSS background-image resources, which no `<img>` node
// owns — NO failed term, NO img_id term, NO nat terms, NO dec
// terms, charging 1 per record. The ownerless-gate twin of
// `total_image_count` op 284 inside the ungated family: this
// count and the owned records (dom_dense != NONE_U32, counted
// by op-118 scan in the judge) partition op 284 itself —
// pinned equality of the partition on every stamp (1+2==3 on
// the page fixture, 1+1==2 in chrome). The ownerless
// separation from op 243 (an adopted background record counts
// under op 243 while this count stands at 1 — the img_id
// stamps move nothing here); NO failed term separates it from
// op 211 (a failed background record still counts here at 1
// while op 211 climbs — the failed separation, inverted); NO
// nat/dec terms separate it from op 252/op 251 (a background
// record restamped at nat_w 0 or dec_w 0 still counts here in
// full — the dims separations).
fn background_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        if eng.images[i].dom_dense == NONE_U32 {
            b += 1;
        }
    }
    b
}
// Background-image (ownerless) NATURAL image BYTES (RGBA8 per
// natural pixel): every record whose `dom_dense` is NONE_U32
// (4294967295) — the word the per-record read reports under
// op 118, stamped at style resolution by `css_compute_styles`
// (core/css.goose) for CSS background-image resources, which no
// `<img>` node owns — NO failed term, NO img_id term, NO
// nat-nonzero terms, NO dec-nonzero terms — each charging
// nat_w*nat_h*4. The natural-charge twin of
// `background_image_count` op 288 (batch 166, #206) on the
// ownerless gate, exactly as `total_natural_image_bytes` op 249
// twins `total_image_count` op 284 on the charge inside the
// ungated family and this sum twins op 284 on the ownerless
// gate — the ownerless twin of `total_natural_image_bytes`
// op 249. This sum and the owned records' natural bytes
// (summed by op-113/114/118 scan in the judge) partition
// op 249 itself — pinned equality of the partition on every
// stamp (0+900==900 with one owned record adopted, 36+900==936
// with the background record itself stamp-failed at img_id 0
// nat 9x1, 72+64==136 in chrome with the background record at
// nat 6x3). The ownerless separation from op 287 (an adopted
// background record weighs its 36 natural bytes here while
// op 287 climbs to 836 — the img_id stamps move the parent,
// never this sum's gate); NO failed term separates it from
// op 211 (a failed background record still weighs here in full
// at 36 while op 211 climbs — the failed separation, inverted);
// NO nat-nonzero terms separate it from op 288 (a background
// record restamped at nat_w 0 charges a zero term here while
// op 288 holds at 1 — the nat separation rides the product, not
// the gate); NO dec terms separate it from op 250 (a background
// record restamped at dec_w 0 still weighs its natural bytes
// here in full at 36 while op 250 falls to 244 — the dec
// separation); the natural charge separates it from op 288's
// per-record charge on the ownerless gate (the pinned stamps
// count 1 there while weighing 36 here — the count/charge
// separation).
fn background_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Background-image (ownerless) DECODED image BYTES (RGBA8 per
// decoded pixel): every record whose `dom_dense` is NONE_U32
// (4294967295) — the word the per-record read reports under
// op 118, stamped at style resolution by `css_compute_styles`
// (core/css.goose) for CSS background-image resources, which no
// `<img>` node owns — NO failed term, NO img_id term, NO
// nat-nonzero terms, NO dec-nonzero terms — each charging
// dec_w*dec_h*4. The decoded-charge twin of
// `background_natural_image_bytes` op 289 (batch 167, #206) on
// the ownerless gate, exactly as `total_decoded_image_bytes`
// op 250 twins `total_natural_image_bytes` op 249 on the
// charge inside the ungated family and this sum twins op 289
// on the ownerless gate — the ownerless twin of
// `total_decoded_image_bytes` op 250. This sum and the owned
// records' decoded bytes (summed by op-115/116/118 scan in
// the judge) partition op 250 itself — pinned equality of
// the partition on every stamp (0+160==160 with one owned
// record adopted, 24+244==268 with the background record
// itself stamp-failed at img_id 0 dec 2x3, 8+48==56 in
// chrome with the background record at dec 2x1). The
// ownerless separation from op 286 (an adopted background
// record weighs its 24 decoded bytes here while op 286
// climbs to 184 — the img_id+natural stamps move the
// parent, never this sum's gate); NO failed term separates
// it from op 258 (a failed background record still weighs
// here in full at 24 while op 258 stands at 160 — the failed
// separation, inverted); NO nat-nonzero terms separate it
// from op 289 (a background record restamped at nat_w 0
// still weighs its decoded bytes here in full at 24 while
// op 289 falls to 0 — the nat separation, inverted); NO
// dec-nonzero terms separate it from op 288 (a background
// record restamped at dec_w 0 charges a zero term here
// while op 288 holds at 1 — the dec separation rides the
// product, not the gate); the decoded charge separates it
// from op 289's natural charge on the ownerless gate (the
// pinned stamps weigh 36 there while weighing 24 here —
// the charge separation).
fn background_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Owned image-record COUNT: every record whose `dom_dense` is
// NOT NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS background-image
// resources, which no `<img>` node owns) — NO failed term, NO
// img_id term, NO nat terms, NO dec terms, charging 1 per
// record. The owned-gate complement of
// `background_image_count` op 288 (batch 166, #206) inside the
// ungated family: this count and op 288 partition
// `total_image_count` op 284 itself — pinned equality of the
// partition on every stamp (2+1==3 on the page fixture,
// 1+1==2 in chrome, held with an owned record adopted,
// failed, restamped img 0, and with the background record
// itself stamp-failed / adopted img 77 / at nat_w 0 / dec_w 0 /
// dec_h 0). The owned separation from op 288 (an adopted
// background record still counts there at 1 while this count
// stands at 2 — the img_id stamps move nothing here); NO
// failed term separates it from op 211 (a failed owned record
// still counts here at 2 while op 211 climbs — the failed
// separation, inverted); NO nat/dec terms separate it from
// ops 289/290 (a background record restamped at any dims
// leaves this count at 2 while the ownerless charges fall —
// the dims separations).
fn owned_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        if eng.images[i].dom_dense != NONE_U32 {
            b += 1;
        }
    }
    b
}
// Owned image-record NATURAL BYTES (RGBA8 per natural pixel):
// every record whose `dom_dense` is NOT NONE_U32 (4294967295)
// — the parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32 only
// on CSS background-image resources, which no `<img>` node
// owns) — NO failed term, NO img_id term, NO nat-nonzero
// terms, NO dec terms, each charging nat_w*nat_h*4. The owned
// natural-charge twin of `owned_image_count` op 291 (batch
// 169, #206) on the owned gate, exactly as
// `background_natural_image_bytes` op 289 (batch 167) twins
// `background_image_count` op 288 on the ownerless gate and
// this sum twins op 289 on the owned gate — the owned twin of
// `total_natural_image_bytes` op 249. This sum and op 289
// partition op 249 itself — pinned equality of the partition
// on every stamp (800+0==800 with one owned record adopted,
// 900+36==936 with the background record itself stamp-failed
// at img_id 0 nat 9x1, 64+72==136 in chrome with the
// background record at nat 6x3). The owned separation from
// op 289 (an adopted background record weighs its 36 natural
// bytes there while this sum stands at 900 — the img_id stamps
// move nothing here); NO failed term separates it from
// op 257 (a failed owned record still weighs here at 900
// while op 257 holds at 800 — the failed separation,
// inverted); NO nat-nonzero terms separate it from op 291
// (an owned record restamped at nat_w 0 charges a zero term
// here at 100 while op 291 holds at 2 — the nat separation
// rides the product, not the gate); NO dec terms separate it
// from op 293 (a record restamped at dec_w 0 still weighs its
// natural bytes here in full at 900 while a decoded charge
// would fall — the dec separation); the owned gate separates
// it from op 249's ungated charge (the pinned stamps weigh
// 900 here while weighing 936 there — the gate separation).
fn owned_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Owned image-record DECODED BYTES (RGBA8 per decoded pixel):
// every record whose `dom_dense` is NOT NONE_U32 (4294967295)
// — the parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32 only
// on CSS background-image resources, which no `<img>` node
// owns) — NO failed term, NO img_id term, NO nat terms, NO
// dec-nonzero terms, each charging dec_w*dec_h*4. The owned
// decoded-charge twin of `owned_natural_image_bytes` op 292
// (batch 170, #206) on the owned gate, exactly as
// `background_decoded_image_bytes` op 290 (batch 168) twins
// `background_natural_image_bytes` op 289 on the ownerless
// gate and this sum twins op 290 on the owned gate — the
// owned twin of `total_decoded_image_bytes` op 250. This sum
// and op 290 partition op 250 itself — pinned equality of
// the partition on every stamp (160+0==160 with one owned
// record adopted, 244+24==268 with the background record
// itself stamp-failed at img_id 0 dec 2x3, 48+8==56 in
// chrome with the background record at dec 2x1). The owned
// separation from op 290 (an adopted background record
// weighs its 24 decoded bytes there while this sum stands
// at 244 — the img_id stamps move nothing here); NO failed
// term separates it from op 258 (a failed owned record
// still weighs here at 244 while op 258 holds at 160 — the
// failed separation, inverted); NO nat terms separate it
// from op 292 (an owned record restamped at nat_w 0 still
// weighs its decoded bytes here in full at 244 while
// op 292 falls to 100 — the nat separation); NO
// dec-nonzero terms separate it from op 291 (an owned
// record restamped at dec_w 0 charges a zero term here at
// 84 while op 291 holds at 2 — the dec separation rides
// the product, not the gate); the decoded charge separates
// it from op 292's natural charge on the owned gate (the
// pinned stamps weigh 900 there while weighing 244 here —
// the charge separation); the owned gate separates it
// from op 250's ungated charge (the pinned stamps weigh
// 244 here while weighing 268 there — the gate separation).
fn owned_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Background-image (ownerless) DECODED-GATED image-record
// COUNT: every record whose `dom_dense` is NONE_U32
// (4294967295) — the word the per-record read reports under
// op 118, stamped at style resolution by `css_compute_styles`
// (core/css.goose) for CSS background-image resources, which
// no `<img>` node owns — AND whose decoded dims are BOTH
// nonzero (`dec_w != 0` AND `dec_h != 0`, the words ops
// 115/116 report) — NO failed term, NO img_id term, NO nat
// terms, charging 1 per record. The decoded-gated count twin
// of `background_image_count` op 288 (batch 166, #206) on the
// ownerless gate, exactly as `total_decoded_image_count`
// op 251 twins `total_decoded_image_bytes` op 250 on the
// count inside the ungated family and this count twins
// op 251 on the ownerless gate — the ownerless twin of
// `total_decoded_image_count` op 251. This count and the
// owned records at decoded dims (counted by op-115/116/118
// scan in the judge) partition op 251 itself — pinned
// equality of the partition on every stamp (0+1==1 with one
// owned record adopted, 1+2==3 with the background record
// itself stamp-failed at img_id 0 dec 2x3, 1+1==2 in chrome
// with the background record at dec 2x1). The ownerless
// separation from op 251 (an adopted background record counts
// here at 1 while op 251 stands at 3 total — the img_id
// stamps move nothing here); NO failed term separates it
// from op 211 (a failed background record still counts here
// at 1 while op 211 climbs to 2 — the failed separation,
// inverted); NO nat terms separate it from op 288 (a
// background record restamped at nat_w 0 still counts here
// at 1 while op 289 falls to 0 — the nat separation); the dec
// terms separate it from op 288 (a background record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 288 holds at 1 — the dec separation rides the gate).
fn background_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Background-image (ownerless) DECODED-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the word the per-record read
// reports under op 118, stamped at style resolution by
// `css_compute_styles` (core/css.goose) for CSS
// background-image resources, which no `<img>` node owns —
// AND whose decoded dims are BOTH nonzero (`dec_w != 0` AND
// `dec_h != 0`, the words ops 115/116 report) — NO failed
// term, NO img_id term, NO nat-nonzero terms — each charging
// nat_w*nat_h*4. The natural-charge twin of
// `background_decoded_image_count` op 294 (batch 172, #206)
// on the ownerless dec gate, exactly as
// `total_decoded_natural_image_bytes` op 280 twins
// `total_decoded_image_count` op 251 on the charge inside
// the decoded-gated family and this sum twins op 294 on
// the ownerless gate — the ownerless twin of
// `total_decoded_natural_image_bytes` op 280. This sum and
// the owned records at decoded dims (summed by op-113/114/
// 115/116/118 scan in the judge) partition op 280 itself —
// pinned equality of the partition on every stamp (0+800==800
// with one owned record adopted, 36+900==936 with the
// background record itself stamp-failed at img_id 0 nat 9x1
// dec 2x3, 72+64==136 in chrome with the background record
// at nat 6x3 dec 2x1). The ownerless separation from op 280
// (an adopted background record weighs its 36 natural bytes
// here while op 280 stands at 936 total — the img_id stamps
// move nothing here); NO failed term separates it from op 211
// (a failed background record still weighs here in full at
// 36 while op 211 climbs to 2 — the failed separation,
// inverted); NO nat-nonzero terms separate it from op 289
// (a background record restamped at nat_w 0 charges a zero
// term here at 0 while op 294 holds at 1 — the nat separation
// rides the product, not the gate); the dec terms separate
// it from op 289 (a background record restamped at dec_w 0
// or dec_h 0 drops here to 0 while op 289 holds at 36 — the
// dec separation rides the gate); the natural charge
// separates it from op 294's per-record charge on the
// ownerless dec gate (the pinned stamps count 1 there while
// weighing 36 here — the count/charge separation).
fn background_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Background-image (ownerless) DECODED-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the word the per-record read
// reports under op 118, stamped at style resolution by
// `css_compute_styles` (core/css.goose) for CSS
// background-image resources, which no `<img>` node owns —
// AND whose decoded dims are BOTH nonzero (`dec_w != 0` AND
// `dec_h != 0`, the words ops 115/116 report) — NO failed
// term, NO img_id term, NO nat terms — each charging
// dec_w*dec_h*4. The decoded-charge twin of
// `background_decoded_natural_image_bytes` op 295 (batch 173,
// #206) on the ownerless dec gate, exactly as
// `total_decoded_decoded_image_bytes` op 281 twins
// `total_decoded_natural_image_bytes` op 280 on the charge
// inside the decoded-gated family and this sum twins op 295
// on the ownerless gate — the ownerless twin of
// `total_decoded_decoded_image_bytes` op 281. This sum and
// the owned records at decoded dims (summed by op-115/116/118
// scan in the judge) partition op 281 itself — pinned
// equality of the partition on every stamp (0+160==160 with
// one owned record adopted, 24+244==268 with the background
// record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 8+48==56 in chrome with the background record at nat 6x3
// dec 2x1). The ownerless separation from op 281 (an adopted
// background record weighs its 24 decoded bytes here while
// op 281 stands at 268 total — the img_id stamps move
// nothing here); NO failed term separates it from op 211 (a
// failed background record still weighs here in full at 24
// while op 211 climbs to 2 — the failed separation,
// inverted); NO nat terms separate it from op 295 (a
// background record restamped at nat_w 0 still weighs its
// decoded bytes here in full at 24 while op 295 falls to 0 —
// the nat separation, inverted); the dec terms separate it
// from op 290 (a background record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while op 289 holds at 36 — the dec
// separation rides the gate); the decoded charge separates
// it from op 295's natural charge on the ownerless dec gate
// (the pinned stamps weigh 36 there while weighing 24 here —
// the charge separation).
fn background_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Owned image-record DECODED-GATED COUNT: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose decoded dims are BOTH nonzero (`dec_w != 0` AND
// `dec_h != 0`, the words ops 115/116 report) — NO failed
// term, NO img_id term, NO nat terms, charging 1 per record.
// The owned-gate complement of
// `background_decoded_image_count` op 294 (batch 172, #206)
// inside the decoded-gated family, exactly as
// `owned_image_count` op 291 (batch 169) complements op 288
// inside the ungated family and this count twins op 291 on
// the dec gate — the owned twin of
// `total_decoded_image_count` op 251. This count and op 294
// partition op 251 itself — pinned equality of the partition
// on every stamp (1+0==1 with one owned record adopted,
// 2+1==3 with the background record itself stamp-failed at
// img_id 0 dec 2x3, 1+1==2 in chrome with the background
// record at dec 2x1). The owned separation from op 294 (an
// adopted background record counts there at 1 while this
// count stands at 2 — the img_id stamps move nothing here);
// NO failed term separates it from op 211 (a failed owned
// record still counts here at 2 while op 211 climbs to 2 —
// the failed separation, inverted); NO nat terms separate it
// from op 291 (an owned record restamped at nat_w 0 still
// counts here at 2 while op 292 falls to 100 — the nat
// separation); the dec terms separate it from op 291 (an
// owned record restamped at dec_w 0 or dec_h 0 drops here to
// 1 while op 291 holds at 2 — the dec separation rides the
// gate); the background stamps separate it from op 291's
// ungated complement (a background record at any dims leaves
// this count at 2 while op 294 moves — the owner separation).
fn owned_decoded_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Owned image-record DECODED-GATED NATURAL BYTES (RGBA8 per
// natural pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS background-image
// resources, which no `<img>` node owns) — AND whose decoded
// dims are BOTH nonzero (`dec_w != 0` AND `dec_h != 0`, the
// words ops 115/116 report) — NO failed term, NO img_id term,
// NO nat-nonzero terms, each charging nat_w*nat_h*4. The
// natural-charge twin of `owned_decoded_image_count` op 297
// (batch 175, #206) on the owned dec gate, exactly as
// `background_decoded_natural_image_bytes` op 295 (batch 173)
// twins `background_decoded_image_count` op 294 on the
// ownerless dec gate and this sum twins op 295 on the owned
// gate — the owned twin of
// `total_decoded_natural_image_bytes` op 280. This sum and
// op 295 partition op 280 itself — pinned equality of the
// partition on every stamp (800+0==800 with one owned record
// adopted, 900+36==936 with the background record itself
// stamp-failed at img_id 0 nat 9x1 dec 2x3, 64+72==136 in
// chrome with the background record at nat 6x3 dec 2x1). The
// owned separation from op 295 (an adopted background record
// weighs its 36 natural bytes there while this sum stands at
// 900 — the img_id stamps move nothing here); NO failed term
// separates it from op 211 (a failed owned record still
// weighs here in full at 900 while op 211 climbs to 1 — the
// failed separation, inverted); NO nat-nonzero terms separate
// it from op 297 (an owned record restamped at nat_w 0
// charges a zero term here at 100 while op 297 holds at 2 —
// the nat separation rides the product, not the gate); the
// dec terms separate it from op 292 (an owned record
// restamped at dec_w 0 or dec_h 0 drops here to 100 while
// op 292 holds at 900 — the dec separation rides the gate);
// the natural charge separates it from op 297's per-record
// charge on the owned dec gate (the pinned stamps count 2
// there while weighing 900 here — the count/charge
// separation); the owned gate separates it from op 280's
// ungated charge (the pinned stamps weigh 900 here while
// weighing 936 there — the gate separation).
fn owned_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Owned image-record DECODED-GATED DECODED BYTES (RGBA8 per
// decoded pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS background-image
// resources, which no `<img>` node owns) — AND whose decoded
// dims are BOTH nonzero (`dec_w != 0` AND `dec_h != 0`, the
// words ops 115/116 report) — NO failed term, NO img_id term,
// NO nat-nonzero terms, each charging dec_w*dec_h*4. The
// decoded-charge twin of `owned_decoded_natural_image_bytes`
// op 298 (batch 176, #206) on the owned dec gate, exactly as
// `background_decoded_decoded_image_bytes` op 296 (batch 174)
// twins `background_decoded_natural_image_bytes` op 295 on
// the ownerless dec gate and this sum twins op 296 on the
// owned gate — the owned twin of
// `total_decoded_decoded_image_bytes` op 281. This sum and
// op 296 partition op 281 itself — pinned equality of the
// partition on every stamp (160+0==160 with one owned record
// adopted, 244+24==268 with the background record itself
// stamp-failed at img_id 0 nat 9x1 dec 2x3, 48+8==56 in
// chrome with the background record at nat 6x3 dec 2x1). The
// owned separation from op 296 (an adopted background record
// weighs its 24 decoded bytes there while this sum stands at
// 244 — the img_id stamps move nothing here); NO failed term
// separates it from op 211 (a failed owned record still
// weighs here in full at 244 while op 211 climbs to 1 — the
// failed separation, inverted); NO nat-nonzero terms separate
// it from op 298 (an owned record restamped at nat_w 0 still
// weighs here in full at 244 while op 298 falls to 100 — the
// nat separation); the dec terms separate it from op 293 (an
// owned record restamped at dec_w 0 or dec_h 0 drops here to
// 84 while op 293 falls beside it — the dec separation rides
// the gate); the decoded charge separates it from op 298's
// natural charge on the owned dec gate (the pinned stamps
// weigh 900 there while weighing 244 here — the charge
// separation); the owned gate separates it from op 281's
// ungated charge (the pinned stamps weigh 244 here while
// weighing 268 there — the gate separation).
fn owned_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Background-image (ownerless) NATURAL-GATED COUNT: every
// record whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural dims are BOTH nonzero
// (`nat_w != 0` AND `nat_h != 0`, the words ops 113/114
// report) — NO failed term, NO img_id term, NO dec terms,
// charging 1 per record. The natural-gated count twin of
// `background_image_count` op 288 (batch 166, #206) on the
// ownerless gate, exactly as `background_decoded_image_count`
// op 294 (batch 172) twins op 288 on the ownerless dec gate
// and this count twins op 294 on the swapped nat gate — the
// ownerless twin of `total_natural_image_count` op 252. This
// count and the owned records at natural dims (counted by
// op-113/114/118 scan in the judge) partition op 252 itself
// — pinned equality of the partition on every stamp (0+1==1
// with one owned record adopted, 1+2==3 with the background
// record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 1+1==2 in chrome with the background record at nat 6x3
// dec 2x1). The ownerless separation from op 252 (an adopted
// background record counts here at 1 while op 252 stands at
// 3 total — the img_id stamps move nothing here); NO failed
// term separates it from op 211 (a failed background record
// still counts here at 1 while op 211 climbs to 2 — the
// failed separation, inverted); NO dec terms separate it
// from op 294 (a background record restamped at dec_w 0 or
// dec_h 0 still counts here at 1 while op 294 falls to 0 —
// the dec separation); the nat terms separate it from op
// 288 (a background record restamped at nat_w 0 or nat_h 0
// drops here to 0 while op 288 holds at 1 — the nat
// separation rides the gate).
fn background_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
// Background-image (ownerless) NATURAL-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the parse-time owner word for
// CSS background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural dims are BOTH nonzero (`nat_w != 0` AND
// `nat_h != 0`, the words ops 113/114 report) — NO failed
// term, NO img_id term, NO dec-nonzero terms — each charging
// nat_w*nat_h*4. The natural-charge twin of
// `background_natural_image_count` op 300 (batch 178, #206)
// on the ownerless nat gate, exactly as
// `background_natural_image_bytes` op 289 (batch 167) twins
// `background_image_count` op 288 on the ownerless gate and
// this sum twins op 300 on the charge — the ownerless twin
// of `total_natural_natural_image_bytes` op 282. This sum
// and the owned records at natural dims (summed by
// op-113/114/118 scan in the judge) partition op 282 itself
// — pinned equality of the partition on every stamp
// (0+800==800 with one owned record adopted, 36+900==936
// with the background record itself stamp-failed at img_id
// 0 nat 9x1 dec 2x3, 72+64==136 in chrome with the
// background record at nat 6x3 dec 2x1). The ownerless
// separation from op 282 (an adopted background record
// weighs its 36 natural bytes here while op 282 stands at
// 936 total — the img_id stamps move nothing here); NO
// failed term separates it from op 211 (a failed background
// record still weighs here in full at 36 while op 211
// climbs to 2 — the failed separation, inverted); NO dec
// terms separate it from op 300 (a background record
// restamped at dec_w 0 or dec_h 0 still weighs here at 36
// while op 294 falls to 0 — the dec separation); the nat
// terms separate it from op 289 (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while
// op 289 charges its zero term at 0 beside op 288 holding
// at 1 — the nat separation rides the gate); the natural
// charge separates it from op 300's per-record charge on
// the ownerless nat gate (the pinned stamps count 1 there
// while weighing 36 here — the count/charge separation).
fn background_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Background-image (ownerless) NATURAL-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the parse-time owner word for
// CSS background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural dims are BOTH nonzero (`nat_w != 0` AND
// `nat_h != 0`, the words ops 113/114 report) — NO failed
// term, NO img_id term, NO dec-nonzero terms — each charging
// dec_w*dec_h*4. The decoded-charge twin of
// `background_natural_natural_image_bytes` op 301 (batch 179,
// #206) on the ownerless nat gate, exactly as
// `background_decoded_image_bytes` op 290 (batch 168) twins
// `background_natural_image_bytes` op 289 on the charge inside
// the ungated family and this sum twins op 301 on the charge —
// the ownerless twin of `total_natural_decoded_image_bytes`
// op 283. This sum and the owned records at natural dims
// (summed by op-113/114/115/116/118 scan in the judge)
// partition op 283 itself — pinned equality of the partition
// on every stamp (0+160==160 with one owned record adopted,
// 24+244==268 with the background record itself stamp-failed
// at img_id 0 nat 9x1 dec 2x3, 8+48==56 in chrome with the
// background record at nat 6x3 dec 2x1). The ownerless
// separation from op 283 (an adopted background record
// weighs its 24 decoded bytes here while op 283 stands at
// 268 total — the img_id stamps move nothing here); NO
// failed term separates it from op 211 (a failed background
// record still weighs here in full at 24 while op 211
// climbs to 2 — the failed separation, inverted); NO
// dec-nonzero terms separate it from op 301 (a background
// record restamped at dec_w 0 charges a zero term here at 0
// while op 301 holds at 36 — the dec separation rides the
// product, not the gate); the nat terms separate it from
// op 290 (a background record restamped at nat_w 0 or nat_h 0
// drops here to 0 while op 290 holds at 24 — the nat
// separation rides the gate); the decoded charge separates
// it from op 301's natural charge on the ownerless nat gate
// (the pinned stamps weigh 36 there while weighing 24 here —
// the charge separation).
fn background_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Owned image-record NATURAL-GATED COUNT: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural dims are BOTH nonzero (`nat_w != 0` AND
// `nat_h != 0`, the words ops 113/114 report) — NO failed
// term, NO img_id term, NO dec terms, charging 1 per record.
// The owned-gate complement of
// `background_natural_image_count` op 300 (batch 178, #206)
// inside the natural-gated family, exactly as
// `owned_image_count` op 291 (batch 169) complements op 288
// inside the ungated family, `owned_decoded_image_count`
// op 297 (batch 175) complements op 294 inside the
// decoded-gated family, and this count twins op 291 on the
// nat gate — the owned twin of `total_natural_image_count`
// op 252. This count and op 300 partition op 252 itself —
// pinned equality of the partition on every stamp (1+0==1
// with one owned record adopted, 2+1==3 with the background
// record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 1+1==2 in chrome with the background record at nat 6x3
// dec 2x1). The owned separation from op 300 (an adopted
// background record counts there at 1 while this count
// stands at 2 — the img_id stamps move nothing here); NO
// failed term separates it from op 211 (a failed owned
// record still counts here at 2 while op 211 climbs to 2 —
// the failed separation, inverted); NO dec terms separate
// it from op 300 (a background record restamped at dec_w 0
// or dec_h 0 still counts there at 1 while op 294 falls to
// 0 — the dec separation, and an owned record restamped at
// dec_w 0 still counts here at 2 while op 297 falls to 1);
// the nat terms separate it from op 291 (an owned record
// restamped at nat_w 0 or nat_h 0 drops here to 1 while
// op 291 holds at 2 — the nat separation rides the gate);
// the background stamps separate it from op 291's ungated
// complement (a background record at any dims leaves this
// count at 2 while op 300 moves — the owner separation).
fn owned_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
// Owned image-record NATURAL-GATED NATURAL BYTES (RGBA8 per
// natural pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural dims are BOTH nonzero (`nat_w != 0` AND
// `nat_h != 0`, the words ops 113/114 report) — NO failed
// term, NO img_id term, NO dec terms, each charging
// nat_w*nat_h*4. The natural-charge twin of
// `owned_natural_image_count` op 303 (batch 181, #206) on
// the owned nat gate, exactly as
// `background_natural_natural_image_bytes` op 301 (batch 179)
// twins `background_natural_image_count` op 300 on the
// ownerless nat gate and this sum twins op 301 on the owned
// gate — the owned twin of `total_natural_natural_image_bytes`
// op 282. This sum and op 301 partition op 282 itself —
// pinned equality of the partition on every stamp (800+0==800
// with one owned record adopted, 900+36==936 with the
// background record itself stamp-failed at img_id 0 nat 9x1
// dec 2x3, 64+72==136 in chrome with the background record at
// nat 6x3 dec 2x1). The owned separation from op 301 (an
// adopted background record weighs its 36 natural bytes
// there while this sum stands at 900 — the img_id stamps
// move nothing here); NO failed term separates it from
// op 211 (a failed owned record still weighs here in full at
// 900 while op 211 climbs to 2 — the failed separation,
// inverted); NO dec terms separate it from op 303 (an owned
// record restamped at dec_w 0 or dec_h 0 still weighs here at
// 900 while op 297 falls to 1 beside it — the dec separation);
// the nat terms separate it from op 292 (an owned record
// restamped at nat_w 0 or nat_h 0 drops here to 100 while
// op 292 charges its zero term at 100 beside op 291 holding
// at 2 — the nat separation rides the gate); the natural
// charge separates it from op 303's per-record charge on the
// owned nat gate (the pinned stamps count 2 there while
// weighing 900 here — the count/charge separation); the owned
// gate separates it from op 282 (the pinned stamps weigh
// 900 here while weighing 936 there — the gate separation).
fn owned_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Owned image-record NATURAL-GATED DECODED BYTES (RGBA8 per
// decoded pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural dims are BOTH nonzero (`nat_w != 0` AND
// `nat_h != 0`, the words ops 113/114 report) — NO failed
// term, NO img_id term, NO dec-nonzero terms, each charging
// dec_w*dec_h*4. The decoded-charge twin of
// `owned_natural_natural_image_bytes` op 304 (batch 182, #206)
// on the owned nat gate, exactly as
// `background_natural_decoded_image_bytes` op 302 (batch 180)
// twins `background_natural_natural_image_bytes` op 301 on
// the ownerless nat gate and this sum twins op 302 on the
// owned gate — the owned twin of
// `total_natural_decoded_image_bytes` op 283. This sum and
// op 302 partition op 283 itself — pinned equality of the
// partition on every stamp (160+0==160 with one owned record
// adopted, 244+24==268 with the background record itself
// stamp-failed at img_id 0 nat 9x1 dec 2x3, 48+8==56 in
// chrome with the background record at nat 6x3 dec 2x1). The
// owned separation from op 302 (an adopted background record
// weighs its 24 decoded bytes there while this sum stands at
// 244 — the img_id stamps move nothing here); NO failed term
// separates it from op 211 (a failed owned record still
// weighs here in full at 244 while op 211 climbs to 2 — the
// failed separation, inverted); NO dec-nonzero terms separate
// it from op 304 (an owned record restamped at dec_w 0
// charges a zero term here at 84 while op 304 holds at 900 —
// the dec separation rides the product, not the gate); the
// nat terms separate it from op 293 (an owned record
// restamped at nat_w 0 or nat_h 0 drops here to 84 while
// op 293 holds at 244 — the nat separation rides the gate);
// the decoded charge separates it from op 304's natural
// charge on the owned nat gate (the pinned stamps weigh 900
// there while weighing 244 here — the charge separation);
// the owned gate separates it from op 283 (the pinned stamps
// weigh 244 here while weighing 268 there — the gate
// separation).
fn owned_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Background-image (ownerless) BOTH-GATED image-record COUNT:
// every record whose `dom_dense` is NONE_U32 (4294967295) —
// the parse-time owner word for CSS background-image
// resources (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops 113/114/115/116
// report) — NO failed term, NO img_id term, charging 1 per
// record. The both-gated count twin of
// `background_image_count` op 288 (batch 166, #206) on the
// ownerless gate, exactly as `background_natural_image_count`
// op 300 (batch 178) twins op 288 on the nat gate and
// `background_decoded_image_count` op 294 (batch 172) twins
// op 288 on the dec gate, and this count twins op 300 on the
// dec gate — the ownerless twin of `total_both_image_count`
// op 253. This count and the owned records at both dims
// (counted by op-113/114/115/116/118 scan in the judge)
// partition op 253 itself — pinned equality of the partition
// on every stamp (0+1==1 with one owned record adopted,
// 1+2==3 with the background record itself stamp-failed at
// img_id 0 nat 9x1 dec 2x3, 1+1==2 in chrome with the
// background record at nat 6x3 dec 2x1). The ownerless
// separation from op 253 (an adopted background record
// counts here at 1 while op 253 stands at 3 total — the
// img_id stamps move nothing here); NO failed term separates
// it from op 211 (a failed background record still counts
// here at 1 while op 211 climbs to 2 — the failed
// separation, inverted); the dec terms separate it from
// op 300 (a background record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while op 300 holds at 1 — the dec
// separation rides the both gate); the nat terms separate
// it from op 294 (a background record restamped at nat_w 0
// or nat_h 0 drops here to 0 while op 294 holds at 1 — the
// nat separation); the ownerless gate separates it from
// op 253's ungated charge (the pinned stamps count 1 here
// while counting 3 there — the gate separation).
fn background_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Background-image (ownerless) BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the parse-time owner word for
// CSS background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) —
// NO failed term, NO img_id term, each charging
// nat_w*nat_h*4. The both-gated natural-bytes twin of
// `total_both_natural_image_bytes` op 254 on the ownerless
// gate, exactly as `background_both_image_count` op 306
// (batch 184, #206) twins `total_both_image_count` op 253
// on the ownerless gate and this sum twins op 306 on the
// charge — the ownerless twin of op 254. This sum and the
// owned records at both dims (summed by
// op-113/114/115/116/118 scan in the judge) partition op 254
// itself — pinned equality of the partition on every stamp
// (0+800==800 with one owned record adopted, 36+900==936
// with the background record itself stamp-failed at
// img_id 0 nat 9x1 dec 2x3, 72+64==136 in chrome with the
// background record at nat 6x3 dec 2x1). The ownerless
// separation from op 254 (an adopted background record
// weighs here at 36 while op 254 stands at 936 total — the
// img_id stamps move nothing here); NO failed term separates
// it from op 211 (a failed background record still weighs
// here at 36 while op 211 climbs to 2 — the failed
// separation, inverted); the dec terms separate it from
// op 301 (a background record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while op 301 holds at 36 — the dec
// separation rides the both gate, not the product); the nat
// terms separate it from op 295 (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while
// op 295 holds at 36 — the nat separation); the dec terms
// separate it from op 289 likewise (the same record weighs
// 36 there ungated while weighing 0 here at dec_w 0); the
// charge separates it from op 306's record count on the
// same gate (the pinned stamps weigh 36 here while counting
// 1 there — the charge separation); the ownerless gate
// separates it from op 254's ungated charge (the pinned
// stamps weigh 36 here while weighing 936 there — the gate
// separation).
fn background_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Background-image (ownerless) BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the parse-time owner word for
// CSS background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) —
// NO failed term, NO img_id term, each charging
// dec_w*dec_h*4. The both-gated decoded-bytes twin of
// `total_both_decoded_image_bytes` op 255 on the ownerless
// gate, exactly as `background_both_natural_image_bytes`
// op 307 (batch 185, #206) twins op 254 on the ownerless
// gate and this sum twins op 307 on the charge — the
// ownerless twin of op 255. This sum and the owned records
// at both dims (summed by op-113/114/115/116/118 scan in
// the judge) partition op 255 itself — pinned equality of
// the partition on every stamp (0+160==160 with one owned
// record adopted, 24+244==268 with the background record
// itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 8+48==56 in chrome with the background record at nat
// 6x3 dec 2x1). The ownerless separation from op 255 (an
// adopted background record weighs here at 24 while op 255
// stands at 268 total — the img_id stamps move nothing
// here); NO failed term separates it from op 211 (a failed
// background record still weighs here at 24 while op 211
// climbs to 2 — the failed separation, inverted); the dec
// terms separate it from op 301 (a background record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 301 holds at 36 — the dec separation rides the both
// gate, not the product); the nat terms separate it from
// op 296 (a background record restamped at nat_w 0 or
// nat_h 0 drops here to 0 while op 296 holds at 24 — the
// nat separation); the nat terms separate it from op 290
// likewise (the same record weighs 24 there at decoded
// dims while weighing 0 here at nat_w 0); the charge
// separates it from op 307's natural charge on the same
// gate (the pinned stamps weigh 24 here while weighing 36
// there — the charge separation); the ownerless gate
// separates it from op 255's ungated charge (the pinned
// stamps weigh 24 here while weighing 268 there — the
// gate separation).
fn background_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Owned image-record BOTH-GATED COUNT: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// failed term, NO img_id term, charging 1 per record. The
// both-gated count twin of `total_both_image_count` op 253
// on the owned gate, exactly as
// `background_both_image_count` op 306 (batch 184, #206)
// twins op 253 on the ownerless gate and this count twins
// op 306 on the owned gate — the owned twin of op 253. This
// count and op 306 partition op 253 itself — pinned equality
// of the partition on every stamp (1+0==1 with one owned
// record adopted, 2+1==3 with the background record itself
// stamp-failed at img_id 0 nat 9x1 dec 2x3, 1+1==2 in
// chrome with the background record at nat 6x3 dec 2x1).
// The owned separation from op 253 (an adopted background
// record counts its 1 there while this count stands at 2 —
// the img_id stamps move nothing here); NO failed term
// separates it from op 211 (a failed owned record still
// counts here at 2 while op 211 climbs to 2 — the failed
// separation, inverted); the dec terms separate it from
// op 303 (an owned record restamped at dec_w 0 or dec_h 0
// drops here to 1 while op 303 holds at 2 — the dec
// separation rides the both gate); the nat terms separate
// it from op 297 (an owned record restamped at nat_w 0 or
// nat_h 0 drops here to 1 while op 297 holds at 2 — the nat
// separation); the owned gate separates it from op 253's
// ungated charge (the pinned stamps count 2 here while
// counting 3 there — the gate separation).
fn owned_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Owned image-record BOTH-GATED NATURAL BYTES (RGBA8 per
// natural pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// failed term, NO img_id term, each charging nat_w*nat_h*4.
// The both-gated natural-bytes twin of
// `total_both_natural_image_bytes` op 254 on the owned gate,
// exactly as `background_both_natural_image_bytes` op 307
// (batch 185, #206) twins op 254 on the ownerless gate and
// this sum twins `owned_both_image_count` op 309 (batch 187)
// on the charge — the owned twin of op 254. This sum and
// op 307 partition op 254 itself — pinned equality of the
// partition on every stamp (800+0==800 with one owned record
// adopted, 900+36==936 with the background record itself
// stamp-failed at img_id 0 nat 9x1 dec 2x3, 64+72==136 in
// chrome with the background record at nat 6x3 dec 2x1).
// The owned separation from op 254 (an adopted background
// record weighs its 36 there while this sum stands at 900 —
// the img_id stamps move nothing here); NO failed term
// separates it from op 211 (a failed owned record still
// weighs here at 900 while op 211 climbs to 2 — the failed
// separation, inverted); the dec terms separate it from
// op 304 (an owned record restamped at dec_w 0 or dec_h 0
// drops here to 100 while op 304 holds at 900 — the dec
// separation rides the both gate); the nat terms separate
// it from op 298 (an owned record restamped at nat_w 0 or
// nat_h 0 drops here to 100 while op 298 holds at 100 on
// the surviving record — the nat separation rides the
// gate); the charge separates it from op 309's record count
// on the same gate (the pinned stamps weigh 900 here while
// counting 2 there — the charge separation); the owned gate
// separates it from op 254's ungated charge (the pinned
// stamps weigh 900 here while weighing 936 there — the gate
// separation).
fn owned_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Owned image-record BOTH-GATED DECODED BYTES (RGBA8 per
// decoded pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// failed term, NO img_id term, each charging dec_w*dec_h*4.
// The both-gated decoded-bytes twin of
// `total_both_decoded_image_bytes` op 255 on the owned gate,
// exactly as `background_both_decoded_image_bytes` op 308
// (batch 186, #206) twins op 255 on the ownerless gate and
// this sum twins `owned_both_natural_image_bytes` op 310
// (batch 188) on the charge — the owned twin of op 255. This
// sum and op 308 partition op 255 itself — pinned equality
// of the partition on every stamp (160+0==160 with one owned
// record adopted, 244+24==268 with the background record
// itself stamp-failed at img_id 0 nat 9x1 dec 2x3, 48+8==56
// in chrome with the background record at nat 6x3 dec 2x1).
// The owned separation from op 255 (an adopted background
// record weighs its 24 there while this sum stands at 244 —
// the img_id stamps move nothing here); NO failed term
// separates it from op 211 (a failed owned record still
// weighs here at 244 while op 211 climbs to 2 — the failed
// separation, inverted); the dec terms separate it from
// op 305 (an owned record restamped at dec_w 0 or dec_h 0
// drops here to 84 beside op 305 falling to 84 while op 308
// holds at 24 — the dec separation rides the both gate);
// the nat terms separate it from op 299 (an owned record
// restamped at nat_w 0 or nat_h 0 drops here to 84 while
// op 299 holds at 244 — the nat separation rides the gate);
// the charge separates it from op 310's natural charge on
// the same gate (the pinned stamps weigh 244 here while
// weighing 900 there — the charge separation); the owned
// gate separates it from op 255's ungated charge (the pinned
// stamps weigh 244 here while weighing 268 there — the gate
// separation).
fn owned_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed background-image (ownerless) BOTH-GATED COUNT:
// every record whose host decode stamp failed
// (`failed != 0`, the word op 117 reports) AND whose
// `dom_dense` is NONE_U32 (4294967295) — the parse-time
// owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report) —
// NO img_id term, charging 1 per record. The failed twin
// of `background_both_image_count` op 306 (batch 184, #206)
// on the failed word, exactly as
// `unfailed_both_image_count` op 261 twins
// `total_both_image_count` op 253 on the failed word and
// this count twins `failed_nat_dec_image_count` op 232 on
// the ownerless gate — the failed-ownerless twin of op 306.
// This count and the unfailed ownerless records at both
// dims (counted by op-113/114/115/116/117/118 scan in the
// judge) partition op 306 itself — pinned equality of the
// partition on every stamp (1+0==1 with the background
// record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 0+1==1 with the background record adopted not-failed at
// img 77, 0+1==1 in chrome with the background record at
// nat 6x3 dec 2x1 not failed) — and this count and the
// failed owned records at both dims partition op 232
// itself (pinned 1+1==2 at the background stamp, 0+1==1 at
// the adopted stamp, 0+1==1 in chrome). The failed
// separation from op 306 (an adopted not-failed background
// record counts there at 1 while this count stands at 0 —
// the failed word drops it here); the ownerless separation
// from op 232 (a failed owned record counts there at 1
// while this count stands at 0 at the owned-failed stamp —
// the img_id stamps move nothing here); the dec terms
// separate it from op 300's ownerless natural-gated count
// (a background record restamped at dec_w 0 or dec_h 0
// drops here to 0 while op 300 holds at 1 — the dec
// separation rides the both gate); the nat terms separate
// it from op 294's ownerless decoded-gated count (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 294 holds at 1 — the nat separation);
// the ownerless gate separates it from op 232's ungated
// failed charge (the pinned stamps count 1 here while
// counting 2 there — the gate separation); the failed gate
// separates it from op 306's ungated ownerless charge (the
// pinned stamps count 1 here while counting 1 there at the
// background stamp, and 0 here while counting 1 there at
// the adopted stamp — the failed separation).
fn failed_background_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Failed background-image (ownerless) BOTH-GATED NATURAL
// BYTES (RGBA8 per natural pixel): every record whose host
// decode stamp failed (`failed != 0`, the word op 117
// reports) AND whose `dom_dense` is NONE_U32 (4294967295) —
// the parse-time owner word for CSS background-image
// resources (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — NO img_id term, each charging
// nat_w*nat_h*4. The natural-bytes twin of
// `failed_background_both_image_count` op 312 (batch 190,
// #206) on the charge, exactly as
// `background_both_natural_image_bytes` op 307 (batch 185)
// twins `background_both_image_count` op 306 on the charge
// and this sum twins `failed_background_both_image_count`
// op 312 on the charge — the failed-ownerless twin of
// op 307. This sum and the unfailed ownerless records at
// both dims (summed by op-113/114/115/116/117/118 scan in
// the judge) partition op 307 itself — pinned equality of
// the partition on every stamp (36+0==36 with the background
// record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 0+36==36 with the background record adopted not-failed at
// img 77, 0+72==72 in chrome with the background record at
// nat 6x3 dec 2x1 not failed) — and this sum and the failed
// owned records at both dims partition op 233 itself
// (pinned 36+100==136 at the background stamp, 0+100==100 at
// the adopted stamp, 0+64==64 in chrome). The failed
// separation from op 307 (an adopted not-failed background
// record weighs there at 36 while this sum stands at 0 —
// the failed word drops it here); the ownerless separation
// from op 233 (a failed owned record weighs there at 100
// while this sum stands at 0 at the owned-failed stamp —
// the img_id stamps move nothing here); the dec terms
// separate it from op 301's ownerless natural-gated natural
// bytes (a background record restamped at dec_w 0 or dec_h 0
// drops here to 0 while op 301 holds at 36 — the dec
// separation rides the both gate); the nat terms separate
// it from op 295's ownerless decoded-gated natural bytes (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 295 holds at 36 — the nat separation);
// the charge separates it from op 312's record count on the
// same gate (the pinned stamps weigh 36 here while counting
// 1 there — the charge separation); the ownerless gate
// separates it from op 233's ungated failed charge (the
// pinned stamps weigh 36 here while weighing 136 there —
// the gate separation); the failed gate separates it from
// op 307's ungated ownerless charge (the pinned stamps
// weigh 36 here while weighing 36 there at the background
// stamp, and 0 here while weighing 36 there at the adopted
// stamp — the failed separation).
fn failed_background_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed background-image (ownerless) BOTH-GATED DECODED
// BYTES (RGBA8 per decoded pixel): every record whose host
// decode stamp failed (`failed != 0`, the word op 117
// reports) AND whose `dom_dense` is NONE_U32 (4294967295) —
// the parse-time owner word for CSS background-image
// resources (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — NO img_id term, each charging
// dec_w*dec_h*4. The decoded-bytes twin of
// `failed_background_both_natural_image_bytes` op 313
// (batch 191, #206) on the charge, exactly as
// `background_both_decoded_image_bytes` op 308 (batch 186)
// twins `background_both_image_count` op 306 on the charge
// and this sum twins `failed_background_both_natural_image_bytes`
// op 313 on the charge — the failed-ownerless twin of
// op 308. This sum and the unfailed ownerless records at
// both dims (summed by op-113/114/115/116/117/118 scan in
// the judge) partition op 308 itself — pinned equality of
// the partition on every stamp (24+0==24 with the background
// record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 0+24==24 with the background record adopted not-failed at
// img 77, 0+8==8 in chrome with the background record at
// nat 6x3 dec 2x1 not failed) — and this sum and the failed
// owned records at both dims partition op 234 itself
// (pinned 24+84==108 at the background stamp, 0+84==84 at
// the adopted stamp, 0+48==48 in chrome). The failed
// separation from op 308 (an adopted not-failed background
// record weighs there at 24 while this sum stands at 0 —
// the failed word drops it here); the ownerless separation
// from op 234 (a failed owned record weighs there at 84
// while this sum stands at 0 at the owned-failed stamp —
// the img_id stamps move nothing here); the dec terms
// separate it from op 302's ownerless natural-gated decoded
// bytes (a background record restamped at dec_w 0 or dec_h 0
// drops here to 0 while op 302 holds at 24 — the dec
// separation rides the both gate); the nat terms separate
// it from op 296's ownerless decoded-gated decoded bytes (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 296 holds at 24 — the nat separation);
// the charge separates it from op 313's natural charge on
// the same gate (the pinned stamps weigh 24 here while
// weighing 36 there — the charge separation); the
// ownerless gate separates it from op 234's ungated failed
// charge (the pinned stamps weigh 24 here while weighing
// 108 there — the gate separation); the failed gate
// separates it from op 308's ungated ownerless charge (the
// pinned stamps weigh 24 here while weighing 24 there at
// the background stamp, and 0 here while weighing 24 there
// at the adopted stamp — the failed separation).
fn failed_background_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed owned-image BOTH-GATED COUNT: every record whose
// host decode stamp failed (`failed != 0`, the word op 117
// reports) AND whose `dom_dense` is NOT NONE_U32
// (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// img_id term, charging 1 per record. The failed twin of
// `owned_both_image_count` op 309 (batch 187, #206) on the
// failed word, exactly as
// `failed_background_both_image_count` op 312 (batch 190)
// twins `background_both_image_count` op 306 on the failed
// word and this count twins `failed_background_both_image_count`
// op 312 on the owned gate — the failed-owned twin of op 309.
// This count and the unfailed owned records at both dims
// (counted by op-113/114/115/116/117/118 scan in the judge)
// partition op 309 itself — pinned equality of the
// partition on every stamp (1+1==2 with the owned record
// itself stamp-failed at img_id 9 nat 5x5 dec 3x7, 2+0==2
// with the second owned record re-stamped failed at dec_w 0
// — the dec gate drops it there — 1+0==1 in chrome with the
// owned record stamp-failed) — and this count and op 312
// partition op 232 itself (pinned 1+0==1 at the owned-failed
// stamp, 1+1==2 at the background stamp, 1+0==1 in chrome).
// The failed separation from op 309 (an adopted not-failed
// owned record counts there at 1 while this count stands at
// 0 — the failed word drops it here); the owned separation
// from op 312 (a failed background record counts there at 1
// while this count stands at 1 at the background stamp — the
// owner word drops it here and the img_id stamps move
// nothing here); the dec terms separate it from op 303's
// owned natural-gated count (an owned record restamped at
// dec_w 0 or dec_h 0 drops here to 0 while op 303 holds at
// 2 — the dec separation rides the both gate); the nat
// terms separate it from op 297's owned decoded-gated count
// (an owned record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 297 holds at 2 — the nat separation);
// the owned gate separates it from op 232's ungated failed
// charge (the pinned stamps count 1 here while counting 2
// there — the gate separation); the failed gate separates
// it from op 309's ungated owned charge (the pinned stamps
// count 1 here while counting 2 there at the owned-failed
// stamp, and 0 here while counting 1 there at the
// adopted stamp — the failed separation).
fn failed_owned_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Failed owned-image BOTH-GATED NATURAL BYTES (RGBA8 per
// natural pixel): every record whose host decode stamp
// failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report)
// — NO img_id term, each charging nat_w*nat_h*4. The
// natural-bytes twin of `failed_owned_both_image_count`
// op 315 (batch 193, #206) on the charge, exactly as
// `failed_background_both_natural_image_bytes` op 313
// (batch 191) twins `failed_background_both_image_count`
// op 312 on the charge and this sum twins
// `failed_nat_dec_natural_image_bytes` op 233 on the owned
// gate — the failed-owned twin of op 310. This sum and the
// unfailed owned records at both dims (summed by
// op-113/114/115/116/117/118 scan in the judge) partition
// op 310 itself — pinned equality of the partition on
// every stamp (100+800==900 with the owned record itself
// stamp-failed at img_id 9 nat 5x5 dec 3x7, 0+800==800
// with the failed owned record re-stamped at dec_w 0 —
// the dec gate drops it there — 64+0==64 in chrome with
// the owned record stamp-failed at nat 4x4) — and this sum
// and op 313 partition op 233 itself (pinned 100+0==100 at
// the owned-failed stamp, 100+36==136 at the background
// stamp, 64+0==64 in chrome). The failed separation from
// op 310 (an adopted not-failed owned record weighs there
// at 800 while this sum stands at 0 — the failed word
// drops it here); the owned separation from op 313 (a
// failed background record weighs there at 36 while this
// sum stands at 100 at the background stamp — the owner
// word drops it here and the img_id stamps move nothing
// here); the dec terms separate it from op 304's owned
// natural-gated natural bytes (an owned record restamped
// at dec_w 0 or dec_h 0 drops here to 0 while op 304 holds
// at 900 — the dec separation rides the both gate); the
// nat terms separate it from op 298's owned decoded-gated
// natural bytes (an owned record restamped at nat_w 0 or
// nat_h 0 drops here to 0 while op 298 holds at 100 on the
// surviving record — the nat separation); the charge
// separates it from op 315's record count on the same gate
// (the pinned stamps weigh 100 here while counting 1
// there — the charge separation); the owned gate separates
// it from op 233's ungated failed charge (the pinned
// stamps weigh 100 here while weighing 136 there — the
// gate separation); the failed gate separates it from
// op 310's ungated owned charge (the pinned stamps weigh
// 100 here while weighing 900 there at the owned-failed
// stamp, and 0 here while weighing 800 there at the
// adopted stamp — the failed separation).
fn failed_owned_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed owned-image BOTH-GATED DECODED BYTES (RGBA8 per
// decoded pixel): every record whose host decode stamp
// failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report)
// — NO img_id term, each charging dec_w*dec_h*4. The
// decoded-bytes twin of
// `failed_owned_both_natural_image_bytes` op 316 (batch
// 194, #206) on the charge, exactly as
// `failed_background_both_decoded_image_bytes` op 314
// (batch 192) twins `failed_background_both_natural_image_bytes`
// op 313 on the charge and this sum twins
// `failed_nat_dec_decoded_image_bytes` op 234 on the owned
// gate — the failed-owned twin of op 311. This sum and the
// unfailed owned records at both dims (summed by
// op-113/114/115/116/117/118 scan in the judge) partition
// op 311 itself — pinned equality of the partition on
// every stamp (84+160==244 with the owned record itself
// stamp-failed at img_id 9 nat 5x5 dec 3x7, 0+160==160
// with the failed owned record re-stamped at dec_w 0 —
// the dec gate drops it there — 48+0==48 in chrome with
// the owned record stamp-failed at dec 2x6) — and this sum
// and op 314 partition op 234 itself (pinned 84+0==84 at
// the owned-failed stamp, 84+24==108 at the background
// stamp, 48+0==48 in chrome). The failed separation from
// op 311 (an adopted not-failed owned record weighs there
// at 160 while this sum stands at 0 — the failed word
// drops it here); the owned separation from op 314 (a
// failed background record weighs there at 24 while this
// sum stands at 84 at the background stamp — the owner
// word drops it here and the img_id stamps move nothing
// here); the dec terms separate it from op 305's owned
// natural-gated decoded bytes (an owned record restamped
// at dec_w 0 or dec_h 0 drops here to 0 while op 305 holds
// at 160 on the surviving record — the dec separation
// rides the both gate); the nat terms separate it from
// op 299's owned decoded-gated decoded bytes (an owned
// record restamped at nat_w 0 or nat_h 0 drops here to 0
// while op 299 holds at 244 — the nat separation); the
// charge separates it from op 316's natural charge on the
// same gate (the pinned stamps weigh 84 here while weighing
// 100 there — the charge separation); the owned gate
// separates it from op 234's ungated failed charge (the
// pinned stamps weigh 84 here while weighing 108 there —
// the gate separation); the failed gate separates it from
// op 311's ungated owned charge (the pinned stamps weigh
// 84 here while weighing 244 there at the owned-failed
// stamp, and 0 here while weighing 160 there at the
// adopted stamp — the failed separation).
fn failed_owned_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Unfailed owned-image BOTH-GATED COUNT: every record whose
// host decode stamp did not fail (`failed == 0`, the word
// op 117 reports) AND whose `dom_dense` is NOT NONE_U32
// (4294967295) — the parse-time owner word for `<img>`-owned
// records (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — NO img_id term, each counting 1.
// The unfailed-owned count twin of `owned_both_image_count`
// op 309 on the failed word, exactly as
// `failed_owned_both_image_count` op 315 (batch 193, #206)
// twins op 309 on the failed word and this count twins
// op 315 on the failed word — the unfailed-owned twin of
// op 309. This count and op 315 partition op 309 itself —
// pinned equality of the partition on every stamp (1+1==2
// with the owned record itself stamp-failed at img_id 9
// nat 5x5 dec 3x7, 0+1==1 with the unfailed owned record
// re-stamped failed at dec_w 0 — the dec gate drops it
// there — 0+1==1 in chrome with the owned record
// stamp-failed at dec 2x6) — and this count and the
// unfailed-ownerless records at both dims (counted by
// op-113/114/115/116/117/118 scan in the judge) partition
// op 261 itself (pinned 1+0==1 at the owned-failed stamp,
// 1+1==2 at the background-adopted stamp, 0+1==1 in
// chrome). The failed separation from op 309 (a failed
// owned record counts there among 2 while this count
// stands at 1 — the failed word drops it here); the owned
// separation from op 261's ungated unfailed count (an
// unfailed ownerless record counts there at 2 with the
// adopted background record while this count stands at 1
// — the owner word drops it here and the img_id stamps
// move nothing here); the dec terms separate it from
// op 303's owned natural-gated count (an owned record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 303 holds at 1 on the surviving record — the dec
// separation rides the both gate); the nat terms separate
// it from op 297's owned decoded-gated count (an owned
// record restamped at nat_w 0 or nat_h 0 drops here to 0
// while op 297 holds at 1 — the nat separation); the
// count separation from op 310's natural charge on the
// same gate (the pinned stamps count 1 here while weighing
// 900 there — the count/charge separation); the failed
// gate separates it from op 315's failed-owned count (the
// pinned stamps count 1 here while counting 1 there at the
// owned-failed stamp, and 0 here while counting 1 there in
// chrome — the failed separation).
fn unfailed_owned_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Unfailed owned-image BOTH-GATED NATURAL BYTES (RGBA8 per
// natural pixel): every record whose host decode stamp did
// not fail (`failed == 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report)
// — NO img_id term, each charging nat_w*nat_h*4. The
// natural-bytes twin of `unfailed_owned_both_image_count`
// op 318 (batch 196, #206) on the charge, exactly as
// `failed_owned_both_natural_image_bytes` op 316 (batch
// 194, #206) twins `failed_owned_both_image_count` op 315
// on the charge and this sum twins op 316 on the failed
// word — the unfailed-owned twin of op 310. This sum and
// op 316 partition op 310 itself — pinned equality of the
// partition on every stamp (800+100==900 with the owned
// record itself stamp-failed at img_id 9 nat 5x5 dec 3x7,
// 0+100==100 with the unfailed owned record re-stamped
// failed at dec_w 0 — the dec gate drops it there —
// 0+64==64 in chrome with the owned record stamp-failed at
// dec 2x6) — and this sum and the unfailed-ownerless
// records at both dims (summed by op-113/114/115/116/117/118
// scan in the judge) partition op 262 itself (pinned
// 800+0==800 at the owned-failed stamp, 800+36==836 at the
// background-adopted stamp, 0+72==72 in chrome). The failed
// separation from op 310 (a failed owned record weighs
// there at 100 while this sum stands at 800 — the failed
// word drops it here); the owned separation from op 262's
// ungated unfailed charge (an unfailed ownerless record
// weighs there at 36 with the adopted background record
// while this sum stands at 800 — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 292's ungated-logic owned
// natural bytes (an owned record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while the surviving owned record
// still weighs there — the dec separation rides the both
// gate); the nat terms separate it from op 317's failed
// owned decoded charge on the nat gate (an owned record
// restamped at nat_w 0 or nat_h 0 drops here to 0 — the nat
// separation); the charge separation from op 318's count on
// the same gate (the pinned stamps weigh 800 here while
// counting 1 there — the count/charge separation); the
// failed gate separates it from op 316's failed-owned
// charge (the pinned stamps weigh 800 here while weighing
// 100 there at the owned-failed stamp, and 0 here while
// weighing 64 there in chrome — the failed separation).
fn unfailed_owned_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Unfailed owned-image BOTH-GATED DECODED BYTES (RGBA8 per
// decoded pixel): every record whose host decode stamp did
// not fail (`failed == 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report)
// — NO img_id term, each charging dec_w*dec_h*4. The
// decoded-bytes twin of `unfailed_owned_both_natural_image_bytes`
// op 319 (batch 197, #206) on the charge, exactly as
// `failed_owned_both_decoded_image_bytes` op 317 (batch
// 195, #206) twins `failed_owned_both_natural_image_bytes`
// op 316 on the charge and this sum twins op 317 on the failed
// word — the unfailed-owned twin of op 311. This sum and
// op 317 partition op 311 itself — pinned equality of the
// partition on every stamp (160+84==244 with the owned
// record itself stamp-failed at img_id 9 nat 5x5 dec 3x7,
// 0+84==84 with the unfailed owned record re-stamped
// failed at dec_w 0 — the dec gate drops it there —
// 0+48==48 in chrome with the owned record stamp-failed at
// dec 2x6) — and this sum and the unfailed-ownerless
// records at both dims (summed by op-113/114/115/116/117/118
// scan in the judge) partition op 263 itself (pinned
// 160+0==160 at the owned-failed stamp, 160+24==184 at the
// background-adopted stamp, 0+8==8 in chrome). The failed
// separation from op 311 (a failed owned record weighs
// there at 84 while this sum stands at 160 — the failed
// word drops it here); the owned separation from op 263's
// ungated unfailed charge (an unfailed ownerless record
// weighs there at 24 with the adopted background record
// while this sum stands at 160 — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 304's ungated-logic owned
// natural bytes (an owned record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while the surviving owned record
// still weighs there — the dec separation rides the both
// gate); the nat terms separate it from op 319's unfailed
// owned natural charge on the nat gate (an owned record
// restamped at nat_w 0 or nat_h 0 drops here to 0 — the nat
// separation); the charge separation from op 319's natural
// bytes on the same gate (the pinned stamps weigh 160 here
// while weighing 800 there — the count/charge separation);
// the failed gate separates it from op 317's failed-owned
// charge (the pinned stamps weigh 160 here while weighing
// 84 there at the owned-failed stamp, and 0 here while
// weighing 48 there in chrome — the failed separation).
fn unfailed_owned_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Unfailed background-image BOTH-GATED COUNT: every record
// whose host decode stamp did not fail (`failed == 0`, the
// word op 117 reports) AND whose `dom_dense` is NONE_U32
// (4294967295) — the parse-time owner word for CSS
// background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// img_id term, each counting 1. The unfailed-background
// count twin of `background_both_image_count` op 306
// (batch 184, #206) on the failed word, exactly as
// `failed_background_both_image_count` op 312 (batch 190)
// twins op 306 on the failed word and this count twins
// `unfailed_owned_both_image_count` op 318 (batch 196) on
// the owner gate — the unfailed-background twin of op 306.
// This count and op 312 partition op 306 itself — pinned
// equality of the partition on every stamp (0+1==1 with the
// background record itself stamp-failed at img_id 0 nat 9x1
// dec 2x3, 1+0==1 with the background record adopted
// not-failed at img 77, 1+0==1 in chrome with the background
// record adopted not-failed at nat 6x3 dec 2x1) — and this
// count and op 318 partition op 261 itself (pinned 0+1==1
// at the background-failed stamp, 1+1==2 at the
// background-adopted stamp, 1+0==1 in chrome). The failed
// separation from op 306 (a failed background record counts
// there at 1 while this count stands at 0 — the failed word
// drops it here); the owner separation from op 318 (an
// unfailed owned record counts there at 1 while this count
// stands at 0 at the owned stamps — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 300's background natural-gated
// count (a background record restamped at dec_w 0 or dec_h 0
// drops here to 0 while op 300 holds at 1 — the dec
// separation rides the both gate); the nat terms separate
// it from op 294's background decoded-gated count (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 294 holds at 1 — the nat separation);
// the count separation from op 307's natural charge on the
// same gate (the pinned stamps count 1 here while weighing
// 36 there — the count/charge separation); the ownerless
// gate separates it from op 261's ungated unfailed count
// (the pinned stamps count 1 here while counting 2 there at
// the background-adopted stamp — the gate separation); the
// failed gate separates it from op 312's failed-background
// count (the pinned stamps count 1 here while counting 0
// there at the adopted stamp, and 0 here while counting 1
// there at the failed stamp — the failed separation).
fn unfailed_background_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Unfailed background-image BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose host decode
// stamp did not fail (`failed == 0`, the word op 117 reports)
// AND whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// img_id term, each charging nat_w*nat_h*4. The natural-bytes
// twin of `unfailed_background_both_image_count` op 321
// (batch 199, #206) on the charge, exactly as
// `failed_background_both_natural_image_bytes` op 313
// (batch 191, #206) twins `failed_background_both_image_count`
// op 312 on the charge and this sum twins op 313 on the failed
// word — the unfailed-background twin of op 307. This sum and
// op 313 partition op 307 itself — pinned equality of the
// partition on every stamp (0+36==36 with the background record
// itself stamp-failed at img_id 0 nat 9x1 dec 2x3, 36+0==36
// with the background record adopted not-failed at img 77,
// 72+0==72 in chrome with the background record adopted
// not-failed at nat 6x3 dec 2x1) — and this sum and op 319
// partition op 262 itself (pinned 0+800==800 at the
// background-failed stamp, 36+800==836 at the
// background-adopted stamp, 72+0==72 in chrome). The failed
// separation from op 307 (a failed background record weighs
// there at 36 while this sum stands at 0 — the failed word
// drops it here); the owner separation from op 319 (an
// unfailed owned record weighs there at 800 while this sum
// stands at 0 at the owned stamps — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 301's background natural-gated
// natural bytes (a background record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while op 301 holds at 36 — the dec
// separation rides the both gate); the nat terms separate it
// from op 295's background decoded-gated natural bytes (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 295 holds at 24 — the nat separation);
// the charge separation from op 321's count on the same gate
// (the pinned stamps weigh 36 here while counting 1 there —
// the count/charge separation); the ownerless gate separates
// it from op 262's ungated unfailed natural charge (the
// pinned stamps weigh 36 here while weighing 836 there at
// the background-adopted stamp — the gate separation); the
// failed gate separates it from op 313's failed-background
// natural charge (the pinned stamps weigh 36 here while
// weighing 0 there at the adopted stamp, and 0 here while
// weighing 36 there at the failed stamp — the failed
// separation).
fn unfailed_background_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Unfailed background-image BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose host decode
// stamp did not fail (`failed == 0`, the word op 117 reports)
// AND whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// img_id term, each charging dec_w*dec_h*4. The decoded-bytes
// twin of `unfailed_background_both_natural_image_bytes`
// op 322 (batch 200, #206) on the charge, exactly as
// `failed_background_both_decoded_image_bytes` op 314
// (batch 192, #206) twins `failed_background_both_natural_image_bytes`
// op 313 on the charge and this sum twins op 314 on the failed
// word — the unfailed-background twin of op 308. This sum
// twins `unfailed_owned_both_decoded_image_bytes` op 320
// (batch 198) on the owner gate. This sum and op 314
// partition op 308 itself — pinned equality of the
// partition on every stamp (0+24==24 with the background
// record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 24+0==24 with the background record adopted not-failed at
// img 77, 8+0==8 in chrome with the background record
// adopted not-failed at nat 6x3 dec 2x1) — and this sum and
// op 320 partition op 263 itself (pinned 0+160==160 at the
// background-failed stamp, 24+160==184 at the
// background-adopted stamp, 8+0==8 in chrome). The failed
// separation from op 308 (a failed background record weighs
// there at 24 while this sum stands at 0 — the failed word
// drops it here); the owner separation from op 320 (an
// unfailed owned record weighs there at 160 while this sum
// stands at 0 at the owned stamps — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 302's background natural-gated
// decoded bytes (a background record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while op 302 holds at 24 — the dec
// separation rides the both gate); the nat terms separate it
// from op 296's background decoded-gated decoded bytes (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 296 holds at 24 — the nat separation);
// the charge separation from op 322's natural bytes on the
// same gate (the pinned stamps weigh 24 here while weighing
// 36 there — the count/charge separation); the ownerless
// gate separates it from op 263's ungated unfailed decoded
// charge (the pinned stamps weigh 24 here while weighing
// 184 there at the background-adopted stamp — the gate
// separation); the failed gate separates it from op 314's
// failed-background decoded charge (the pinned stamps weigh
// 24 here while weighing 0 there at the adopted stamp, and
// 0 here while weighing 24 there at the failed stamp — the
// failed separation).
fn unfailed_background_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Unfailed background-image IMG_ID+BOTH-GATED COUNT: every
// record whose host decode stamp did not fail (`failed == 0`,
// the word op 117 reports) AND whose `dom_dense` is NONE_U32
// (4294967295) — the parse-time owner word for CSS
// background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS background-image
// resources, which no `<img>` node owns) — AND which carries a
// nonzero `img_id` (the identity word op 112 reports) — AND
// whose natural AND decoded dims are ALL nonzero (`nat_w != 0`
// AND `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0`, the words
// ops 113/114/115/116 report). The count twin of
// `unfailed_background_both_image_count` op 321 (batch 199,
// #206) on the img_id term — the first owner x img_id cell on
// the both gate (no owner-and-img_id op exists before this
// one; op 321 counts without the img_id term and
// `unfailed_id_nat_dec_image_count` op 277 (batch 155) counts
// with the img_id term but without the owner gate). This count
// twins op 277 on the owner gate. This count and the unfailed
// owned img_id+both-gated scan partition op 277 itself —
// pinned equality of the partition on every stamp (0+0==0
// fresh, 0+1==1 at the owned stamps, 1+1==2 with the background
// record adopted not-failed at img 77, 0+1==1 with the
// background record adopted not-failed at img 0 — the img_id
// gate drops it here while op 321 still counts it — 1+0==1 in
// chrome with the background record adopted not-failed at
// img 5). The img_id separation from op 321 (a background
// record restamped at img_id 0 drops here to 0 while op 321
// holds at 1 — the img_id separation); the owner separation
// from op 277 (an unfailed owned adopted record counts there
// at 1 while this count stands at 0 at the owned stamps — the
// owner word drops it here and the img_id stamps on owned
// records move nothing here); the failed separation from
// op 312's failed background both-gated count (a failed
// background record counts there at 1 while this count stands
// at 0 — the failed word drops it here); the dec terms
// separate it from op 294's background decoded-gated count (a
// background record restamped at dec_w 0 or dec_h 0 drops here
// to 0 while op 294's count holds — the dec separation rides
// the both gate); the nat terms separate it from op 300's
// background natural-gated count (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while op
// 300's count holds — the nat separation); the count sits
// inside op 321 (every counted record is an unfailed
// background both-gated record — pinned 1<=1 at the
// background-adopted stamp, 0<=1 at the img_id-0 stamp).
fn unfailed_background_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Unfailed background-image IMG_ID+BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose host decode
// stamp did not fail (`failed == 0`, the word op 117 reports)
// AND whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging nat_w*nat_h*4. The
// natural-bytes twin of
// `unfailed_background_id_both_image_count` op 324 (batch 202,
// #206) on the charge, exactly as
// `unfailed_background_both_natural_image_bytes` op 322
// (batch 200) twins `unfailed_background_both_image_count`
// op 321 on the charge and this sum twins op 322 on the
// img_id term — the natural-bytes twin of op 324. This sum
// twins `unfailed_id_nat_dec_natural_image_bytes` op 275
// (batch 154) on the owner gate. This sum and the unfailed
// owned img_id+both-gated natural scan partition op 275
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+800==800 at the owned stamps,
// 36+800==836 with the background record adopted not-failed
// at img 77, 0+800==800 with the background record adopted
// not-failed at img 0 — the img_id gate drops it here while
// op 322 still weighs it at 36 — 72+0==72 in chrome with the
// background record adopted not-failed at img 5). The img_id
// separation from op 322 (a background record restamped at
// img_id 0 drops here to 0 while op 322 holds at 36 — the
// img_id separation); the owner separation from op 275 (an
// unfailed owned adopted record weighs there at 800 while
// this sum stands at 0 at the owned stamps — the owner word
// drops it here and the img_id stamps on owned records move
// nothing here); the failed separation from op 313's failed
// background both-gated natural bytes (a failed background
// record weighs there at 36 while this sum stands at 0 — the
// failed word drops it here); the dec terms separate it from
// op 289's background ungated natural bytes (a background
// record restamped at dec_w 0 or dec_h 0 drops here to 0
// while op 289's charge holds — the dec separation rides the
// both gate); the nat terms separate it from op 296's
// background decoded-gated natural bytes (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while op
// 296's charge holds — the nat separation); the charge
// separation from op 324's count on the same gate (the pinned
// stamps weigh 36 here while counting 1 there — the
// count/charge separation); this sum sits inside op 322
// (every weighed record is an unfailed background both-gated
// record — pinned 36<=36 at the background-adopted stamp,
// 0<=36 at the img_id-0 stamp).
fn unfailed_background_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Unfailed background-image IMG_ID+BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose host decode
// stamp did not fail (`failed == 0`, the word op 117 reports)
// AND whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging dec_w*dec_h*4. The
// decoded-bytes twin of
// `unfailed_background_id_both_natural_image_bytes` op 325
// (batch 203, #206) on the charge, exactly as
// `unfailed_background_both_decoded_image_bytes` op 323
// (batch 201) twins `unfailed_background_both_natural_image_bytes`
// op 322 (batch 200) on the charge and this sum twins op 323 on
// the img_id term — the decoded-bytes twin of op 325. This sum
// twins `unfailed_id_nat_dec_decoded_image_bytes` op 276
// (batch 154) on the owner gate. This sum and the unfailed
// owned img_id+both-gated decoded scan partition op 276
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+160==160 at the owned stamps,
// 24+160==184 with the background record adopted not-failed
// at img 77, 0+160==160 with the background record adopted
// not-failed at img 0 — the img_id gate drops it here while
// op 323 still weighs it at 24 — 8+0==8 in chrome with the
// background record adopted not-failed at img 5). The img_id
// separation from op 323 (a background record restamped at
// img_id 0 drops here to 0 while op 323 holds at 24 — the
// img_id separation); the owner separation from op 276 (an
// unfailed owned adopted record weighs there at 160 while
// this sum stands at 0 at the owned stamps — the owner word
// drops it here and the img_id stamps on owned records move
// nothing here); the failed separation from op 314's failed
// background both-gated decoded bytes (a failed background
// record weighs there at 24 while this sum stands at 0 — the
// failed word drops it here); the dec terms separate it from
// op 302's background natural-gated decoded bytes (a
// background record restamped at dec_w 0 or dec_h 0 drops
// here to 0 while op 302 holds at 24 — the dec separation
// rides the both gate); the nat terms separate it from op
// 296's background decoded-gated decoded bytes (a background
// record restamped at nat_w 0 or nat_h 0 drops here to 0
// while op 296 holds at 24 — the nat separation); the charge
// separation from op 325's natural bytes on the same gate
// (the pinned stamps weigh 24 here while weighing 36 there
// — the count/charge separation); this sum sits inside op
// 323 (every weighed record is an unfailed background
// both-gated record — pinned 24<=24 at the
// background-adopted stamp, 0<=24 at the img_id-0 stamp,
// 8<=8 in chrome).
fn unfailed_background_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Unfailed owned-image IMG_ID+BOTH-GATED COUNT: every record
// whose host decode stamp did not fail (`failed == 0`, the
// word op 117 reports) AND whose `dom_dense` is NOT NONE_U32
// (4294967295) — the parse-time owner word for `<img>`-owned
// records (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each counting 1. The count twin
// of `unfailed_owned_both_image_count` op 318 (batch 196,
// #206) on the img_id term, exactly as
// `unfailed_background_id_both_image_count` op 324 (batch
// 202) twins `unfailed_background_both_image_count` op 321
// (batch 199) on the img_id term and this count twins op 324
// on the owner gate — the first cell of the unfailed owned
// img_id+both family (the owned mirror of the unfailed
// background family 324/325/326: this count, then natural
// and decoded charges). This count twins
// `unfailed_id_nat_dec_image_count` op 277 (batch 155) on the
// owner gate. This count and op 324 partition op 277 itself
// — pinned equality of the partition on every stamp (0+0==0
// fresh, 1+0==1 at the owned stamps, 1+1==2 with the
// background record adopted not-failed at img 77, 1+0==1 with
// the background record adopted not-failed at img 0 — the
// img_id gate drops the background record from op 324 while
// op 321 still counts it and this count holds at 1 —
// 0+1==1 in chrome with the background record adopted
// not-failed at img 5 and no owned record at both dims).
// The img_id separation from op 318 (an owned record
// restamped at img_id 0 drops here to 0 while op 318 holds
// at 1 — the img_id separation rides the owned gate); the
// owner separation from op 324 (an unfailed background
// adopted record counts there at 1 while this count stands
// at 1 pinned beside it at the background-adopted stamp —
// the owner word drops it here and the img_id stamps on
// background records move nothing here); the failed
// separation from op 315's failed owned both-gated count (a
// failed owned record counts there at 1 while this count
// stands at 1 from the surviving unfailed owned record —
// the failed word drops the failed record here); the dec
// terms separate it from op 303's owned natural-gated count
// (an owned record restamped at dec_w 0 or dec_h 0 drops
// here to 0 while the natural-gated parent holds — the dec
// separation rides the both gate); the nat terms separate it
// from op 297's owned decoded-gated count (an owned record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while the
// decoded-gated parent holds — the nat separation); the
// count separation from op 319's natural charge on the
// owned parent gate (the pinned stamps count 1 here while
// weighing 800 there — the count/charge separation); this
// count sits inside op 318 (every counted record is an
// unfailed owned both-gated record — pinned 1<=1 at the
// owned stamps, 0<=0 in chrome).
fn unfailed_owned_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Unfailed owned-image IMG_ID+BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose host decode
// stamp did not fail (`failed == 0`, the word op 117 reports)
// AND whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging nat_w*nat_h*4. The
// natural-bytes twin of `unfailed_owned_id_both_image_count`
// op 327 (batch 205, #206) on the charge, exactly as
// `unfailed_background_id_both_natural_image_bytes` op 325
// (batch 203) twins `unfailed_background_id_both_image_count`
// op 324 (batch 202) on the charge and this sum twins op 327
// on the charge — the natural-bytes twin of op 327. This sum
// twins `unfailed_owned_both_natural_image_bytes` op 319
// (batch 197) on the img_id term and
// `unfailed_id_nat_dec_natural_image_bytes` op 275 (batch
// 154) on the owner gate. This sum twins op 325 on the owner
// gate. This sum and op 325 partition op 275 itself — pinned
// equality of the partition on every stamp (0+0==0 fresh,
// 800+0==800 at the owned stamps, 800+36==836 with the
// background record adopted not-failed at img 77, 800+0==800
// with the background record adopted not-failed at img 0 —
// the img_id gate drops the background record from op 325
// while op 322 still weighs it at 36 and this sum holds at
// 800 — 0+72==72 in chrome with the background record
// adopted not-failed at img 5 and no owned record at both
// dims). The img_id separation from op 319 (an owned record
// restamped at img_id 0 drops here to 0 while op 319 holds
// at 800 — the img_id separation rides the owned gate); the
// owner separation from op 325 (an unfailed background
// adopted record weighs there at 36 while this sum stands
// at 800 pinned beside it at the background-adopted stamp —
// the owner word drops it here and the img_id stamps on
// background records move nothing here); the failed
// separation from op 316's failed owned both-gated natural
// bytes (a failed owned record weighs there at 100 while
// this sum stands at 800 from the surviving unfailed owned
// record — the failed word drops the failed record here);
// the dec terms separate it from op 304's owned
// natural-gated natural bytes (an owned record restamped at
// dec_w 0 or dec_h 0 drops here to 0 while op 304 holds —
// the dec separation rides the both gate); the nat terms
// separate it from op 310's owned decoded-gated natural
// bytes (an owned record restamped at nat_w 0 or nat_h 0
// drops here to 0 while op 310 holds — the nat separation);
// the charge separation from op 327's count on the same
// gate (the pinned stamps weigh 800 here while counting 1
// there — the count/charge separation); this sum sits
// inside op 319 (every weighed record is an unfailed owned
// both-gated record — pinned 800<=800 at the owned stamps,
// 0<=0 in chrome).
fn unfailed_owned_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Unfailed owned-image IMG_ID+BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose host decode
// stamp did not fail (`failed == 0`, the word op 117 reports)
// AND whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging dec_w*dec_h*4. The
// decoded-bytes twin of
// `unfailed_owned_id_both_natural_image_bytes` op 328
// (batch 206, #206) on the charge, exactly as
// `unfailed_background_id_both_decoded_image_bytes` op 326
// (batch 204) twins `unfailed_background_id_both_natural_
// image_bytes` op 325 (batch 203) on the charge and this sum
// twins op 328 on the charge — the decoded-bytes twin of
// op 328, completing the unfailed owned img_id+both family
// (327 count / 328 natural / this decoded sum). This sum
// twins `unfailed_owned_both_decoded_image_bytes` op 320
// (batch 198) on the img_id term and
// `unfailed_id_nat_dec_decoded_image_bytes` op 276
// (batch 154) on the owner gate. This sum twins op 326 on
// the owner gate. This sum and op 326 partition op 276
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 160+0==160 at the owned stamps, 160+24==184
// with the background record adopted not-failed at img 77,
// 160+0==160 with the background record adopted not-failed
// at img 0 — the img_id gate drops the background record
// from op 326 while op 323 still weighs it at 24 and this
// sum holds at 160 — 0+8==8 in chrome with the background
// record adopted not-failed at img 5 and no owned record at
// both dims). The img_id separation from op 320 (an owned
// record restamped at img_id 0 drops here to 0 while op 320
// holds at 160 — the img_id separation rides the owned
// gate); the owner separation from op 326 (an unfailed
// background adopted record weighs there at 24 while this
// sum stands at 160 pinned beside it at the
// background-adopted stamp — the owner word drops it here
// and the img_id stamps on background records move nothing
// here); the failed separation from op 317's failed owned
// both-gated decoded bytes (a failed owned record weighs
// there at 84 while this sum stands at 160 from the
// surviving unfailed owned record — the failed word drops
// the failed record here); the dec terms separate it from
// op 305's owned natural-gated decoded bytes (an owned
// record restamped at dec_w 0 or dec_h 0 drops here to 0
// while op 305 holds — the dec separation rides the both
// gate); the nat terms separate it from op 311's owned
// decoded-gated decoded bytes (an owned record restamped
// at nat_w 0 or nat_h 0 drops here to 0 while op 311 holds
// — the nat separation); the charge separation from op
// 328's natural bytes on the same gate (the pinned stamps
// weigh 160 here while weighing 800 there — the
// count/charge separation); this sum sits inside op 320
// (every weighed record is an unfailed owned both-gated
// record — pinned 160<=160 at the owned stamps, 0<=0 in
// chrome).
fn unfailed_owned_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed background-image IMG_ID+BOTH-GATED COUNT: every record
// whose host decode stamp failed (`failed != 0`, the word
// op 117 reports) AND whose `dom_dense` IS NONE_U32
// (4294967295) — the parse-time owner word for CSS
// background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS background
// resources, which no `<img>` node owns) — AND which carries
// a nonzero `img_id` (the identity word op 112 reports) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) —
// each counting 1. The count twin of
// `failed_background_both_image_count` op 312 (batch 190,
// #206) on the img_id term, opening the failed background
// img_id+both family on the both gate. This count twins
// `failed_id_nat_dec_image_count` op 227 (batch 106) on
// the owner gate and `unfailed_background_id_both_image_
// count` op 324 (batch 202) on the failed gate. This count
// twins op 324 on the failed gate. This count and the
// failed owned img_id+both-gated scan partition op 227
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+1==1 at the owned stamps, 1+1==2 with
// the background record failed at img 77, 0+1==1 with the
// background record failed at img 0 — the img_id gate
// drops it here while op 312 still counts it — 0+1==1
// with the background record adopted not-failed at img 77
// — the failed gate drops it here while op 324 counts it —
// 0+1==1 in chrome with the failed owned record and the
// background record adopted not-failed at img 5).
// The img_id separation from op 312 (a background record
// restamped failed at img_id 0 drops here to 0 while
// op 312 holds at 1 — the img_id separation); the owner
// separation from op 227 (a failed owned adopted record
// counts there at 1 while this count stands at 0 at the
// owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 324's unfailed background
// img_id+both count (an unfailed background adopted record
// counts there at 1 while this count stands at 0 — the
// failed word drops it here); the dec terms separate it
// from op 294's background decoded-gated count (a
// background record restamped failed at dec_w 0 or dec_h 0
// drops here to 0 while op 294's count holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 300's background natural-gated count (a
// background record restamped failed at nat_w 0 or nat_h 0
// drops here to 0 while op 300's count holds — the nat
// separation); this count sits inside op 312 (every
// counted record is a failed background both-gated record
// — pinned 1<=1 at the background-failed stamp, 0<=1 at
// the img_id-0 stamp).
fn failed_background_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Failed background-image IMG_ID+BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose host decode
// stamp failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` IS NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background resources, which no `<img>` node
// owns) — AND which carries a nonzero `img_id` (the identity
// word op 112 reports) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging nat_w*nat_h*4. The
// natural-bytes twin of `failed_background_id_both_image_
// count` op 330 (batch 208, #206) on the charge, exactly as
// `failed_background_both_natural_image_bytes` op 313
// (batch 191, #206) twins `failed_background_both_image_
// count` op 312 (batch 190) on the charge, continuing the
// failed background img_id+both family on the both gate
// (count op 330 / natural op 331 / decoded follows; the
// failed mirror of the unfailed background family
// 324/325/326). This sum twins `failed_id_nat_dec_natural_
// image_bytes` op 228 (batch 107) on the owner gate and
// `unfailed_background_id_both_natural_image_bytes` op 325
// (batch 203) on the failed gate. This sum and the failed
// owned img_id+both-gated natural scan partition op 228
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+100==100 with the failed owned record at
// img 9, 36+100==136 with the background record failed at
// img 77, 0+100==100 with the background record failed at
// img 0 — the img_id gate drops it here while op 313 still
// weighs it at 36 — 0+100==100 with the background record
// adopted not-failed at img 77 — the failed gate drops it
// here while op 325 weighs it at 36 — 72+64==136 in chrome
// with the background record failed at img 5 beside the
// failed owned record — 0+64==64 in chrome with the
// background record adopted not-failed at img 5).
// The img_id separation from op 313 (a background record
// restamped failed at img_id 0 drops here to 0 while
// op 313 holds at 36 — the img_id separation); the owner
// separation from op 228 (a failed owned adopted record
// weighs there at 100 while this sum stands at 0 at the
// owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 325's unfailed background
// img_id+both natural bytes (an unfailed background adopted
// record weighs there at 36 while this sum stands at 0 —
// the failed word drops it here); the dec terms separate
// it from op 294's background decoded-gated count (a
// background record restamped failed at dec_w 0 or dec_h 0
// drops here to 0 while op 294's count holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 300's background natural-gated count (a
// background record restamped failed at nat_w 0 or nat_h 0
// drops here to 0 while op 300's count holds — the nat
// separation); the charge separation from op 330's count
// on the same gate (the pinned stamps count 1 here while
// weighing 36 there — the count/charge separation); this
// sum sits inside op 313 (every weighed record is a failed
// background both-gated record — pinned 36<=36 at the
// background-failed stamp, 0<=36 at the img_id-0 stamp,
// 72<=72 in chrome at the bg-failed stamp).
fn failed_background_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed background-image IMG_ID+BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose host decode
// stamp failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` IS NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background resources, which no `<img>` node
// owns) — AND which carries a nonzero `img_id` (the identity
// word op 112 reports) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging dec_w*dec_h*4. The
// decoded-bytes twin of `failed_background_id_both_image_
// count` op 330 (batch 208, #206) on the charge and of
// `failed_background_id_both_natural_image_bytes` op 331
// (batch 209, #206) on the charge, exactly as
// `failed_background_both_decoded_image_bytes` op 314
// (batch 192, #206) twins `failed_background_both_image_
// count` op 312 (batch 190) on the charge, completing the
// failed background img_id+both family on the both gate
// (count op 330 / natural op 331 / decoded op 332; the
// failed mirror of the unfailed background family
// 324/325/326). This sum twins `failed_id_nat_dec_decoded_
// image_bytes` op 229 (batch 107) on the owner gate and
// `unfailed_background_id_both_decoded_image_bytes` op 326
// (batch 204) on the failed gate. This sum and the failed
// owned img_id+both-gated decoded scan partition op 229
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+84==84 with the failed owned record at
// img 9, 24+84==108 with the background record failed at
// img 77, 0+84==84 with the background record failed at
// img 0 — the img_id gate drops it here while op 314 still
// weighs it at 24 — 0+84==84 with the background record
// adopted not-failed at img 77 — the failed gate drops it
// here while op 326 weighs it at 24 — 8+48==56 in chrome
// with the background record failed at img 5 beside the
// failed owned record — 0+48==48 in chrome with the
// background record adopted not-failed at img 5).
// The img_id separation from op 314 (a background record
// restamped failed at img_id 0 drops here to 0 while
// op 314 holds at 24 — the img_id separation); the owner
// separation from op 229 (a failed owned adopted record
// weighs there at 84 while this sum stands at 0 at the
// owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 326's unfailed background
// img_id+both decoded bytes (an unfailed background adopted
// record weighs there at 24 while this sum stands at 0 —
// the failed word drops it here); the dec terms separate
// it from op 294's background decoded-gated count (a
// background record restamped failed at dec_w 0 or dec_h 0
// drops here to 0 while op 294's count holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 300's background natural-gated count (a
// background record restamped failed at nat_w 0 or nat_h 0
// drops here to 0 while op 300's count holds — the nat
// separation); the charge separation from op 330's count
// and op 331's natural charge on the same gate (the pinned
// stamps count 1 there while weighing 36 there and
// weighing 24 here — the count/charge separation); this
// sum sits inside op 314 (every weighed record is a failed
// background both-gated record — pinned 24<=24 at the
// background-failed stamp, 0<=24 at the img_id-0 stamp,
// 8<=8 in chrome at the bg-failed stamp).
fn failed_background_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed owned-image IMG_ID+BOTH-GATED COUNT: every record
// whose host decode stamp failed (`failed != 0`, the word
// op 117 reports) AND whose `dom_dense` is NOT NONE_U32
// (4294967295) — the parse-time owner word for `<img>`-owned
// records (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background resources, which no
// `<img>` node owns) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each counting 1. The count twin
// of `failed_owned_both_image_count` op 315 (batch 193,
// #206) on the img_id term, exactly as
// `failed_background_id_both_image_count` op 330 (batch 208,
// #206) twins `failed_background_both_image_count` op 312
// (batch 190, #206) on the img_id term and this count twins
// op 330 on the owner gate — opening the failed owned
// img_id+both family on the both gate (count op 333, then
// natural and decoded charges; the failed mirror of the
// unfailed owned family 327/328/329). This count twins
// `failed_id_nat_dec_image_count` op 227 (batch 106) on the
// owner gate and `unfailed_owned_id_both_image_count` op 327
// (batch 205) on the failed gate. This count and op 330
// partition op 227 itself — pinned equality on every stamp
// (0+0==0 fresh, 0+0==0 at the owned adopted stamp, 1+0==1
// with the owned record itself stamp-failed at img 9, 1+0==1
// with the background record failed at img 0 — the owner
// gate holds it out here while op 330 still holds at 0 and
// op 312 counts it — 1+0==1 with the background record
// adopted not-failed at img 77 — the owner gate holds it out
// here while op 324 counts it — 1+0==1 with the background
// record adopted not-failed at img 0 — 1+1==2 with the
// background record failed at img 77 — 1+0==1 with the
// background record failed at img 0 again — 2+0==2 with the
// second owned record stamp-failed at img 7 beside the
// surviving failed owned record — 1+0==1 with that record
// re-stamped failed at img_id 0 — the img_id gate drops it
// here while op 315 still counts 2 — 1+1==2 in chrome with
// the background record failed at img 5 beside the failed
// owned record — 1+0==1 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 315 (an owned record
// restamped failed at img_id 0 drops here to 1 while op 315
// holds at 2 — the img_id separation rides the owned gate);
// the owner separation from op 330 (a failed background
// adopted record counts there at 1 while this count stands
// at 1 pinned beside it at the background-failed stamp —
// the owner word drops it here and the img_id stamps on
// background records move nothing here); the failed
// separation from op 327's unfailed owned img_id+both count
// (an unfailed owned adopted record counts there at 1 while
// this count stands at 1 from the surviving failed owned
// record at the restored stamps — the failed word drops the
// unfailed record here); the dec terms separate it from op
// 303's owned natural-gated count (an owned record restamped
// at dec_w 0 or dec_h 0 drops here to 0 while the
// natural-gated parent holds — the dec separation rides the
// both gate); the nat terms separate it from op 297's owned
// decoded-gated count (an owned record restamped at nat_w 0
// or nat_h 0 drops here to 0 while the decoded-gated parent
// holds — the nat separation); this count sits inside op
// 315 (every counted record is a failed owned both-gated
// record — pinned 1<=1 at the owned-failed stamps, 2<=2 at
// the second-failed-owned stamp, 1<=2 at the owned img_id-0
// stamp, 0<=0 at the owned zero-dims stamps, 1<=1 in chrome).
fn failed_owned_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Failed owned-image IMG_ID+BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose host decode
// stamp failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background resources, which no `<img>` node
// owns) — AND which carries a nonzero `img_id` (the identity
// word op 112 reports) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging nat_w*nat_h*4. The
// natural-bytes twin of `failed_owned_id_both_image_count`
// op 333 (batch 211, #206) on the charge, exactly as
// `failed_background_id_both_natural_image_bytes` op 331
// (batch 209, #206) twins `failed_background_id_both_image_
// count` op 330 (batch 208, #206) on the charge, continuing
// the failed owned img_id+both family on the both gate
// (count op 333 / natural op 334 / decoded follows; the
// failed mirror of the unfailed owned family 327/328/329).
// This sum twins `failed_id_nat_dec_natural_image_bytes`
// op 228 (batch 107) on the owner gate and
// `unfailed_owned_id_both_natural_image_bytes` op 328
// (batch 206) on the failed gate. This sum twins op 331 on
// the owner gate. This sum and op 331 partition op 228
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+0==0 at the owned adopted stamp,
// 100+0==100 with the owned record itself stamp-failed at
// img 9, 100+0==100 with the background record failed at
// img 0 — the owner gate holds it out here while op 331
// still holds at 0 and op 313 weighs it at 36 — 100+0==100
// with the background record adopted not-failed at img 77
// — the owner gate holds it out here while op 325 weighs
// it at 36 — 100+0==100 with the background record adopted
// not-failed at img 0 — 100+36==136 with the background
// record failed at img 77 — 100+0==100 with the background
// record failed at img 0 again — 900+0==900 with the second
// owned record stamp-failed at img 7 beside the surviving
// failed owned record — 100+0==100 with that record
// re-stamped failed at img_id 0 — the img_id gate drops it
// here while op 316 still weighs 900 — 64+72==136 in chrome
// with the background record failed at img 5 beside the
// failed owned record — 64+0==64 in chrome with the
// background record adopted not-failed at img 5).
// The img_id separation from op 316 (an owned record
// restamped failed at img_id 0 drops here to 100 while
// op 316 holds at 900 — the img_id separation rides the
// owned gate); the owner separation from op 331 (a failed
// background adopted record weighs there at 36 while this
// sum stands at 100 pinned beside it at the
// background-failed stamp — the owner word drops it here
// and the img_id stamps on background records move nothing
// here); the failed separation from op 328's unfailed
// owned img_id+both natural bytes (an unfailed owned
// adopted record weighs there at 800 while this sum stands
// at 100 from the surviving failed owned record at the
// restored stamps — the failed word drops the unfailed
// record here); the dec terms separate it from op 304's
// owned natural-gated natural bytes (an owned record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 304 holds — the dec separation rides the both gate);
// the nat terms separate it from op 310's owned
// decoded-gated natural bytes (an owned record restamped
// at nat_w 0 or nat_h 0 drops here to 0 while op 310 holds
// — the nat separation); the charge separation from op
// 333's count on the same gate (the pinned stamps weigh
// 100 here while counting 1 there — the count/charge
// separation); this sum sits inside op 316 (every weighed
// record is a failed owned both-gated record — pinned
// 100<=100 at the owned-failed stamps, 900<=900 at the
// second-failed-owned stamp, 100<=900 at the owned
// img_id-0 stamp, 0<=0 at the owned zero-dims stamps,
// 64<=64 in chrome).
fn failed_owned_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed owned-image IMG_ID+BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose host decode
// stamp failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background resources, which no `<img>` node
// owns) — AND which carries a nonzero `img_id` (the identity
// word op 112 reports) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging dec_w*dec_h*4. The
// decoded-bytes twin of `failed_owned_id_both_natural_image_
// bytes` op 334 (batch 212, #206) on the charge, exactly as
// `failed_background_id_both_decoded_image_bytes` op 332
// (batch 210, #206) twins `failed_background_id_both_
// natural_image_bytes` op 331 (batch 209, #206) on the
// charge, completing the failed owned img_id+both family
// on the both gate (count op 333 / natural op 334 / decoded
// op 335; the failed mirror of the unfailed owned family
// 327/328/329). This sum twins
// `failed_id_nat_dec_decoded_image_bytes` op 229
// (batch 107) on the owner gate and
// `unfailed_owned_id_both_decoded_image_bytes` op 329
// (batch 207) on the failed gate. This sum twins op 332 on
// the owner gate. This sum and op 332 partition op 229
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+0==0 at the owned adopted stamp,
// 84+0==84 with the owned record itself stamp-failed at
// img 9, 84+0==84 with the background record failed at
// img 0 — the owner gate holds it out here while op 332
// still holds at 0 and op 314 weighs it at 24 — 84+0==84
// with the background record adopted not-failed at img 77
// — the owner gate holds it out here while op 326 weighs
// it at 24 — 84+0==84 with the background record adopted
// not-failed at img 0 — 84+24==108 with the background
// record failed at img 77 — 84+0==84 with the background
// record failed at img 0 again — 244+0==244 with the second
// owned record stamp-failed at img 7 beside the surviving
// failed owned record — 84+0==84 with that record
// re-stamped failed at img_id 0 — the img_id gate drops it
// here while op 317 still weighs 244 — 48+8==56 in chrome
// with the background record failed at img 5 beside the
// failed owned record — 48+0==48 in chrome with the
// background record adopted not-failed at img 5).
// The img_id separation from op 317 (an owned record
// restamped failed at img_id 0 drops here to 84 while
// op 317 holds at 244 — the img_id separation rides the
// owned gate); the owner separation from op 332 (a failed
// background adopted record weighs there at 24 while this
// sum stands at 84 pinned beside it at the
// background-failed stamp — the owner word drops it here
// and the img_id stamps on background records move nothing
// here); the failed separation from op 329's unfailed
// owned img_id+both decoded bytes (an unfailed owned
// adopted record weighs there at 160 while this sum stands
// at 84 from the surviving failed owned record at the
// restored stamps — the failed word drops the unfailed
// record here); the dec terms separate it from op 311's
// owned natural-gated decoded bytes (an owned record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 311 holds — the dec separation rides the both gate);
// the nat terms separate it from op 303's owned
// decoded-gated decoded bytes (an owned record restamped
// at nat_w 0 or nat_h 0 drops here to 0 while op 303 holds
// — the nat separation); the charge separation from op
// 334's natural bytes on the same gate (the pinned stamps
// weigh 84 here while weighing 100 there — the
// natural/decoded charge separation); this sum sits
// inside op 317 (every weighed record is a failed owned
// both-gated record — pinned 84<=84 at the owned-failed
// stamps, 244<=244 at the second-failed-owned stamp,
// 84<=244 at the owned img_id-0 stamp, 0<=0 at the owned
// zero-dims stamps, 48<=48 in chrome).
fn failed_owned_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Background-image IMG_ID+BOTH-GATED COUNT: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the parse-time
// owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each counting 1, with NO failed
// term. The plain-count twin of
// `unfailed_background_id_both_image_count` op 324 (batch 202,
// #206) on the failed gate and of
// `failed_background_id_both_image_count` op 330 (batch 208)
// on the failed gate, exactly as
// `background_both_image_count` op 306 (batch 184) twins
// `unfailed_background_both_image_count` op 321 (batch 199)
// and `failed_background_both_image_count` op 312 on the
// failed gate, opening the plain background img_id+both
// family on the both gate (count op 336; natural and decoded
// charges follow). This count and op 324/op 330 partition
// op 306's img_id slice — pinned equality of the partition
// on every stamp (0==0+0 fresh, 0==0+0 at the owned adopted
// stamp, 0==0+0 with the owned record itself stamp-failed
// at img 9, 0==0+0 with the background record failed at
// img 0 — the img_id gate drops it here while op 306 still
// counts it and op 312 counts it — 1==1+0 with the background
// record adopted not-failed at img 77 — 0==0+0 with the
// background record adopted not-failed at img 0 — the img_id
// gate drops it here while op 323 still weighs it — 1==0+1
// with the background record failed at img 77 — 0==0+0 with
// the background record failed at img 0 again — 0==0+0 with
// the background record at dec_w 0 / dec_h 0 / nat_w 0 /
// nat_h 0 — 0==0+0 at the owned zero-dims stamps — 0==0+0
// with the second owned record stamp-failed at img 7 beside
// the surviving failed owned record — 1==0+1 in chrome with
// the background record failed at img 5 beside the failed
// owned record — 1==1+0 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 306 (a background record
// restamped at img_id 0 drops here to 0 while op 306 holds
// at 1 — the img_id separation rides the background gate);
// the owner separation from op 327's unfailed owned
// img_id+both count (an unfailed owned adopted record counts
// there at 1 while this count stands at 0 at the owned
// stamps — the owner word drops it here and the img_id
// stamps on owned records move nothing here); the failed
// separation from op 324/op 330 (a background record
// restamped failed moves between op 324 and op 330 while
// this count holds at 1 — pinned 1==1+0 at the adopted stamp
// and 1==0+1 at the failed stamp — the failed word drops
// nothing here); the dec terms separate it from op 294's
// background decoded-gated count (a background record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 294 holds — the dec separation rides the both gate);
// the nat terms separate it from op 300's background
// natural-gated count (a background record restamped at
// nat_w 0 or nat_h 0 drops here to 0 while op 300 holds —
// the nat separation); this count sits inside op 306
// (every counted record is a background both-gated record —
// pinned 1<=1 at the background-adopted stamps, 0<=1 at the
// background img_id-0 stamps, 1<=1 in chrome).
fn background_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Background-image IMG_ID+BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the parse-time owner word for
// CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging nat_w*nat_h*4, with
// NO failed term. The natural-bytes twin of
// `background_id_both_image_count` op 336 (batch 214, #206)
// on the charge, exactly as
// `background_both_natural_image_bytes` op 307 twins
// `background_both_image_count` op 306 (batch 184) on the
// charge and this sum twins op 307 on the img_id term — the
// natural-bytes twin of op 336. This sum twins
// `unfailed_background_id_both_natural_image_bytes` op 325
// (batch 203) on the failed gate and
// `failed_background_id_both_natural_image_bytes` op 331
// (batch 209) on the failed gate. This sum and op 325/op 331
// partition op 307's img_id slice — pinned equality of the
// partition on every stamp (0==0+0 fresh, 0==0+0 at the owned
// adopted stamp, 0==0+0 with the owned record itself
// stamp-failed at img 9, 0==0+0 with the background record
// failed at img 0 — the img_id gate drops it here while
// op 307 still weighs it at 36 and op 313 weighs it at 36 —
// 36==36+0 with the background record adopted not-failed at
// img 77 — 0==0+0 with the background record adopted
// not-failed at img 0 — the img_id gate drops it here while
// op 322 still weighs it at 36 — 36==0+36 with the background
// record failed at img 77 — 0==0+0 with the background record
// failed at img 0 again — 0==0+0 with the background record
// at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 — 0==0+0 at the
// owned zero-dims stamps — 0==0+0 with the second owned
// record stamp-failed at img 7 beside the surviving failed
// owned record — 72==0+72 in chrome with the background
// record failed at img 5 beside the failed owned record —
// 72==72+0 in chrome with the background record adopted
// not-failed at img 5).
// The img_id separation from op 307 (a background record
// restamped at img_id 0 drops here to 0 while op 307 holds
// at 36 — the img_id separation rides the background gate);
// the owner separation from op 328's unfailed owned
// img_id+both natural bytes (an unfailed owned adopted
// record weighs there at 800 while this sum stands at 0 at
// the owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 325/op 331 (a background record
// restamped failed moves between op 325 and op 331 while
// this sum holds at 36 — pinned 36==36+0 at the adopted stamp
// and 36==0+36 at the failed stamp — the failed word drops
// nothing here); the dec terms separate it from op 295's
// background decoded-gated natural bytes (a background
// record restamped at dec_w 0 or dec_h 0 drops here to 0
// while op 295 holds — the dec separation rides the both
// gate); the nat terms separate it from op 301's background
// natural-gated natural bytes (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while
// op 301 holds — the nat separation); the charge separation
// from op 336's count on the same gate (the pinned stamps
// weigh 36 here while counting 1 there — the count/charge
// separation); this sum sits inside op 307 (every weighed
// record is a background both-gated record — pinned 36<=36
// at the background-adopted stamps, 0<=36 at the background
// img_id-0 stamps, 72<=72 in chrome).
fn background_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Background-image IMG_ID+BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the parse-time owner word for
// CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging dec_w*dec_h*4, with
// NO failed term. The decoded-bytes twin of
// `background_id_both_natural_image_bytes` op 337 (batch 215,
// #206) on the charge, exactly as
// `background_both_decoded_image_bytes` op 308 twins
// `background_both_natural_image_bytes` op 307 (batch 185) on
// the charge and this sum twins op 308 on the img_id term —
// the decoded-bytes twin of op 337. This sum twins
// `unfailed_background_id_both_decoded_image_bytes` op 326
// (batch 204) on the failed gate and
// `failed_background_id_both_decoded_image_bytes` op 332
// (batch 210) on the failed gate. This sum and op 326/op 332
// partition op 308's img_id slice — pinned equality of the
// partition on every stamp (0==0+0 fresh, 0==0+0 at the owned
// adopted stamp, 0==0+0 with the owned record itself
// stamp-failed at img 9, 0==0+0 with the background record
// failed at img 0 — the img_id gate drops it here while
// op 308 still weighs it at 24 and op 314 weighs it at 24 —
// 24==24+0 with the background record adopted not-failed at
// img 77 — 0==0+0 with the background record adopted
// not-failed at img 0 — the img_id gate drops it here while
// op 323 still weighs it at 24 — 24==0+24 with the background
// record failed at img 77 — 0==0+0 with the background record
// failed at img 0 again — 0==0+0 with the background record
// at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 — 0==0+0 at the
// owned zero-dims stamps — 0==0+0 with the second owned
// record stamp-failed at img 7 beside the surviving failed
// owned record — 8==0+8 in chrome with the background
// record failed at img 5 beside the failed owned record —
// 8==8+0 in chrome with the background record adopted
// not-failed at img 5).
// The img_id separation from op 308 (a background record
// restamped at img_id 0 drops here to 0 while op 308 holds
// at 24 — the img_id separation rides the background gate);
// the owner separation from op 329's unfailed owned
// img_id+both decoded bytes (an unfailed owned adopted
// record weighs there at 160 while this sum stands at 0 at
// the owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 326/op 332 (a background record
// restamped failed moves between op 326 and op 332 while
// this sum holds at 24 — pinned 24==24+0 at the adopted stamp
// and 24==0+24 at the failed stamp — the failed word drops
// nothing here); the dec terms separate it from op 301's
// background natural-gated decoded bytes (a background
// record restamped at dec_w 0 or dec_h 0 drops here to 0
// while op 301 holds — the dec separation rides the both
// gate); the nat terms separate it from op 296's background
// decoded-gated decoded bytes (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while
// op 296 holds — the nat separation); the charge separation
// from op 337's natural bytes on the same gate (the pinned
// stamps weigh 24 here while weighing 36 there — the
// count/charge separation); this sum sits inside op 308
// (every weighed record is a background both-gated record —
// pinned 24<=24 at the background-adopted stamps, 0<=24 at
// the background img_id-0 stamps, 8<=8 in chrome).
fn background_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Owned-image IMG_ID+BOTH-GATED COUNT: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each counting 1, with NO failed
// term. The plain-count twin of
// `unfailed_owned_id_both_image_count` op 327 (batch 205,
// #206) on the failed gate and of
// `failed_owned_id_both_image_count` op 333 (batch 211,
// #206) on the failed gate, exactly as
// `owned_both_image_count` op 309 (batch 187) twins
// `unfailed_owned_both_image_count` op 318 (batch 196) and
// `failed_owned_both_image_count` op 315 (batch 193) on the
// failed gate, opening the plain owned img_id+both family
// on the both gate (count op 339; natural and decoded
// charges follow; the owned mirror of the plain background
// family 336/337/338). This count and op 327/op 333
// partition op 309's img_id slice — pinned equality of the
// partition on every stamp (0==0+0 fresh, 1==1+0 at the
// owned adopted stamp, 2==1+1 with the owned record itself
// stamp-failed at img 9, 2==1+1 with the background record
// failed at img 0 — the owner gate drops it here while
// op 330 still holds at 0 and op 312 counts it — 2==1+1
// with the background record adopted not-failed at img 77
// — the owner gate holds it out here while op 324 counts
// 1 — 2==1+1 with the background record adopted
// not-failed at img 0 — 2==1+1 with the background record
// failed at img 77 — 2==1+1 with the background record
// failed at img 0 again — 2==1+1 with the background
// record at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 —
// 1==0+1 at the owned zero-dims stamps beside the surviving
// failed owned record — 2==1+1 at the owned restored
// stamps — 2==0+2 with the second owned record
// stamp-failed at img 7 — 1==0+1 with that record
// re-stamped failed at img_id 0 — the img_id gate drops it
// here while op 309 still counts 2 — 1==0+1 in chrome with
// the failed owned record beside the background record
// failed at img 5 — 1==0+1 in chrome with the background
// record adopted not-failed at img 5).
// The img_id separation from op 309 (an owned record
// restamped failed at img_id 0 drops here to 1 while
// op 309 holds at 2 — the img_id separation rides the
// owned gate); the owner separation from op 336's plain
// background img_id+both count (a background adopted
// record counts there at 1 while this count stands at 2
// from the owned records pinned beside it at the
// background-adopted stamp — the owner word drops the
// background record here and its img_id stamps move
// nothing here); the failed separation from op 327/op 333
// (an owned record restamped failed moves between op 327
// and op 333 while this count holds at 2 — pinned 1==1+0
// at the adopted stamp and 2==1+1 at the failed stamp —
// the failed word drops nothing here); the dec terms
// separate it from op 297's owned decoded-gated count (an
// owned record restamped at dec_w 0 or dec_h 0 drops here
// to 1 while op 297 holds — the dec separation rides the
// both gate); the nat terms separate it from op 303's
// owned natural-gated count (an owned record restamped at
// nat_w 0 or nat_h 0 drops here to 1 while op 303 holds —
// the nat separation); this count sits inside op 309
// (every counted record is an owned both-gated record —
// pinned 1<=1 at the owned-adopted stamp, 2<=2 at the
// owned-failed stamps, 1<=2 at the owned img_id-0 stamp,
// 0<=0 at the fresh stamps, 1<=1 in chrome).
fn owned_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
// Owned-image IMG_ID+BOTH-GATED NATURAL BYTES (RGBA8 per
// natural pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — AND whose natural AND decoded dims are
// ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report) —
// each charging nat_w*nat_h*4, with NO failed term. The
// natural-bytes twin of `owned_id_both_image_count` op 339
// (batch 217, #206) on the charge, exactly as
// `owned_both_natural_image_bytes` op 310 (batch 188) twins
// `owned_both_image_count` op 309 (batch 187) on the charge
// and this sum twins op 310 on the img_id term — the
// natural-bytes twin of op 339. This sum twins
// `unfailed_owned_id_both_natural_image_bytes` op 328
// (batch 206) on the failed gate and
// `failed_owned_id_both_natural_image_bytes` op 334
// (batch 212) on the failed gate. This sum and op 328/op
// 334 partition op 310's img_id slice — pinned equality of
// the partition on every stamp (0==0+0 fresh, 800==800+0 at
// the owned adopted stamp, 900==800+100 with the owned
// record itself stamp-failed at img 9, 900==800+100 with
// the background record failed at img 0 — the owner gate
// drops it here while op 330 still holds at 0 and op 313
// weighs it at 36 — 900==800+100 with the background record
// adopted not-failed at img 77 — the owner gate holds it
// out here while op 325 weighs it at 36 — 900==800+100 with
// the background record adopted not-failed at img 0 —
// 900==800+100 with the background record failed at img 77
// — 900==800+100 with the background record failed at
// img 0 again — 900==800+100 with the background record at
// dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 — 100==0+100 at the
// owned zero-dims stamps beside the surviving failed owned
// record — 900==800+100 at the owned restored stamps —
// 900==0+900 with the second owned record stamp-failed at
// img 7 — 100==0+100 with that record re-stamped failed at
// img_id 0 — the img_id gate drops it here while op 310
// still weighs 900 — 64==0+64 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 64==0+64 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 310 (an owned record
// restamped failed at img_id 0 drops here to 100 while
// op 310 holds at 900 — the img_id separation rides the
// owned gate); the owner separation from op 337's plain
// background img_id+both natural bytes (a background
// adopted record weighs there at 36 while this sum stands
// at 900 from the owned records pinned beside it at the
// background-adopted stamp — the owner word drops the
// background record here and its img_id stamps move
// nothing here); the failed separation from op 328/op 334
// (an owned record restamped failed moves between op 328
// and op 334 while this sum holds at 900 — pinned
// 800==800+0 at the adopted stamp and 900==800+100 at the
// failed stamp — the failed word drops nothing here); the
// dec terms separate it from op 304's owned natural-gated
// natural bytes (an owned record restamped at dec_w 0 or
// dec_h 0 drops here to 100 while op 304 holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 311's owned decoded-gated natural bytes (an
// owned record restamped at nat_w 0 or nat_h 0 drops here
// to 100 while op 311 holds — the nat separation); the
// charge separation from op 339's count on the same gate
// (the pinned stamps weigh 900 here while counting 2
// there — the count/charge separation); this sum sits
// inside op 310 (every weighed record is an owned
// both-gated record — pinned 800<=800 at the
// owned-adopted stamp, 900<=900 at the owned-failed
// stamps, 100<=900 at the owned img_id-0 stamp, 0<=0
// fresh, 64<=64 in chrome).
fn owned_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Owned-image IMG_ID+BOTH-GATED DECODED BYTES (RGBA8 per
// decoded pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — AND whose natural AND decoded dims are
// ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report) —
// each charging dec_w*dec_h*4, with NO failed term. The
// decoded-bytes twin of
// `owned_id_both_natural_image_bytes` op 340 (batch 218,
// #206) on the charge, exactly as
// `owned_both_decoded_image_bytes` op 311 (batch 189) twins
// `owned_both_natural_image_bytes` op 310 (batch 188) on
// the charge and this sum twins op 311 on the img_id term —
// the decoded-bytes twin of op 340, completing the plain
// owned img_id+both family (339 count / 340 natural / this
// decoded sum; the owned mirror of the plain background
// family 336/337/338). This sum twins
// `unfailed_owned_id_both_decoded_image_bytes` op 329
// (batch 207) on the failed gate and
// `failed_owned_id_both_decoded_image_bytes` op 335
// (batch 213) on the failed gate. This sum and op 329/op
// 335 partition op 311's img_id slice — pinned equality of
// the partition on every stamp (0==0+0 fresh, 160==160+0 at
// the owned adopted stamp, 244==160+84 with the owned
// record itself stamp-failed at img 9, 244==160+84 with the
// background record failed at img 0 — the owner gate drops
// it here while op 330 still holds at 0 and op 314 weighs
// it at 24 — 244==160+84 with the background record adopted
// not-failed at img 77 — the owner gate holds it out here
// while op 326 weighs it at 24 — 244==160+84 with the
// background record adopted not-failed at img 0 —
// 244==160+84 with the background record failed at img 77
// — 244==160+84 with the background record failed at
// img 0 again — 244==160+84 with the background record at
// dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 — 84==0+84 at the
// owned zero-dims stamps beside the surviving failed owned
// record — 244==160+84 at the owned restored stamps —
// 244==0+244 with the second owned record stamp-failed at
// img 7 — 84==0+84 with that record re-stamped failed at
// img_id 0 — the img_id gate drops it here while op 311
// still weighs 244 — 48==0+48 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 48==0+48 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 311 (an owned record
// restamped failed at img_id 0 drops here to 84 while
// op 311 holds at 244 — the img_id separation rides the
// owned gate); the owner separation from op 338's plain
// background img_id+both decoded bytes (a background
// adopted record weighs there at 24 while this sum stands
// at 244 from the owned records pinned beside it at the
// background-adopted stamp — the owner word drops the
// background record here and its img_id stamps move
// nothing here); the failed separation from op 329/op 335
// (an owned record restamped failed moves between op 329
// and op 335 while this sum holds at 244 — pinned
// 160==160+0 at the adopted stamp and 244==160+84 at the
// failed stamp — the failed word drops nothing here); the
// dec terms separate it from op 305's owned natural-gated
// decoded bytes (an owned record restamped at dec_w 0 or
// dec_h 0 drops here to 84 while op 305 holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 311's owned decoded-gated decoded bytes (an
// owned record restamped at nat_w 0 or nat_h 0 drops here
// to 84 while op 311 holds — the nat separation); the
// charge separation from op 340's natural bytes on the same
// gate (the pinned stamps weigh 244 here while weighing
// 900 there — the count/charge separation); this sum sits
// inside op 311 (every weighed record is an owned
// both-gated record — pinned 160<=160 at the
// owned-adopted stamp, 244<=244 at the owned-failed
// stamps, 84<=244 at the owned img_id-0 stamp, 0<=0 fresh,
// 48<=48 in chrome).
fn owned_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Owned-image IMG_ID-GATED COUNT: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — each counting 1, with NO failed term
// and NO nat/dec terms. The count twin of
// `owned_id_both_image_count` op 339 (batch 217, #206) on
// the dims gate, exactly as `id_image_count` op 243 (batch
// 121) twins `id_natural_image_count` op 285 (batch 163) on
// the charge and this count twins op 243 on the owner term
// — the plain owned img_id-gated family count. This count
// partitions op 243's owned slice with its background
// complement — pinned equality on every stamp (0 fresh,
// 1 at the owned adopted stamp, 2==1+1 with the owned
// record itself stamp-failed at img 9, 2==1+1 with the
// background record failed at img 0 — the owner gate drops
// it here while op 306 still counts it and op 314 weighs
// it at 24 — 2+1==3 with the background record adopted
// not-failed at img 77 — the owner gate holds it out here
// while op 324 counts it — 2==1+1 with the background
// record adopted at img 0 and failed at img 77 — 2==1+1
// at every zero-dims stamp — the dims gate drops nothing
// here while op 339 falls to 1 — 2==0+2 with the second
// owned record stamp-failed at img 7 — 1==0+1 with that
// record re-stamped failed at img_id 0 — the img_id gate
// drops it here while op 309 still counts 2 — 1==0+1 in
// chrome with the failed owned record beside the
// background record failed at img 5 — 1==1+0 in chrome
// with the background record adopted not-failed at img 5).
// The img_id separation from op 291 (an owned record
// restamped failed at img_id 0 drops here to 1 while
// op 291 holds at 2 — the img_id separation rides the
// owned gate); the owner separation from op 243's
// with-img_id count (a background adopted record counts
// there at 3 while this count stands at 2 from the owned
// records pinned beside it at the background-adopted
// stamp — the owner word drops the background record
// here); the failed separation (an owned record restamped
// failed moves between the unfailed/failed owned-id scans
// while this count holds at 2 — pinned 1==1+0 at the
// adopted stamp and 2==1+1 at the failed stamp — the
// failed word drops nothing here); the dims separation
// from op 339 (an owned record restamped at any zero dim
// holds here at 2 while op 339 falls to 1 — the dims
// separation); the owner/dims separation from op 306's
// background both-gated count (a background record at
// img77 dec_w 0 falls there to 0 while this count holds
// at 2); the count separation from op 340's natural bytes
// on the both gate (the pinned stamps weigh 900 there
// while counting 2 here); this count sits inside op 291
// (every counted record is an owned record — pinned
// 1<=2 at the owned adopted stamp, 2<=2 at the owned
// failed stamps, 1<=2 at the owned img_id-0 stamp, 0<=2
// fresh, 1<=1 in chrome) and inside op 243 (2<=3 at the
// background-img77 stamps).
fn owned_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
// Owned-image IMG_ID-GATED NATURAL BYTES: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — each charging nat_w*nat_h*4 (RGBA8 per
// natural pixel), with NO failed term and NO nat/dec terms.
// The natural-bytes twin of `owned_id_image_count` op 342
// (batch 220, #206) on the charge, exactly as
// `id_natural_image_bytes` op 244 (batch 122) twins
// `id_image_count` op 243 (batch 121) on the charge and this
// sum twins op 244 on the owner term. This sum partitions
// op 244's owned slice with its background complement —
// pinned equality on every stamp (0 fresh, 800 at the owned
// adopted stamp, 900==800+100 with the owned record itself
// stamp-failed at img 9, 900==800+100 with the background
// record failed at img 0 — the owner gate drops it here
// while op 307 still weighs it at 36 — 900+36==936 with the
// background record adopted not-failed at img 77 — the
// owner gate holds it out here while op 325 weighs it at 36
// — 900==800+100 with the background record adopted at
// img 0 and failed at img 77 — 900==800+100 at every
// dec-zero stamp — the dims gate drops nothing here while
// op 340 falls to 100 — 100==0+100 at the owned nat_w-0
// stamp — the nat charge rides the product — 800==800+0 at
// the owned nat_h-0 stamps of the failed record —
// 900==0+900 with the second owned record stamp-failed at
// img 7 — 100==0+100 with that record re-stamped failed at
// img_id 0 — the img_id gate drops it here while op 292
// still weighs 900 — 64==0+64 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 64==0+64 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 292 (an owned record
// restamped failed at img_id 0 drops here to 100 while
// op 292 holds at 900 — the img_id separation rides the
// owned gate); the owner separation from op 244's
// with-img_id charge (a background adopted record weighs
// there at 936 while this sum stands at 900 from the owned
// records pinned beside it at the background-adopted stamp
// — the owner word drops the background record here); the
// failed separation (an owned record restamped failed
// moves between the unfailed/failed owned-id natural scans
// while this sum holds at 900 — pinned 800==800+0 at the
// adopted stamp and 900==800+100 at the failed stamp — the
// failed word drops nothing here); the dec separation from
// op 340 (an owned record restamped at any zero dec dim
// holds here at 900 while op 340 falls to 100 — the dec
// separation); the nat separation from op 342's count (an
// owned record restamped at nat_w 0 falls here to 100
// while op 342 holds at 2 — the nat separation rides the
// product, not the gate); the owner separation from op 289's
// background natural charge (a background record at img77
// weighs 36 there while this sum holds at 900); the charge
// separation from op 341's decoded bytes on the both gate
// (the pinned stamps weigh 244 there while weighing 900
// here); this sum sits inside op 244 (every weighed record
// carries an img_id — pinned 800<=800 at the owned adopted
// stamp, 900<=936 at the bg-img77 stamps, 100<=100 at the
// img_id-0 stamp, 0<=0 fresh, 64<=136 in chrome) and inside
// op 292 (every weighed record is an owned record — pinned
// 800<=800, 900<=900, 100<=900 at the img_id-0 stamp,
// 0<=0 fresh, 64<=64 in chrome).
fn owned_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Owned-image IMG_ID-GATED DECODED BYTES: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — each charging dec_w*dec_h*4 (RGBA8 per
// decoded pixel), with NO failed term and NO nat/dec terms.
// The decoded-bytes twin of `owned_id_natural_image_bytes`
// op 343 (batch 221, #206) on the charge, exactly as
// `id_decoded_image_bytes` op 245 (batch 123) twins
// `id_natural_image_bytes` op 244 (batch 122) on the charge
// and this sum twins op 245 on the owner term. This sum
// partitions op 245's owned slice with its background
// complement — pinned equality on every stamp (0 fresh,
// 160 at the owned adopted stamp, 244==160+84 with the owned
// record itself stamp-failed at img 9, 244==160+84 with the
// background record failed at img 0 — the owner gate drops
// it here while op 314 still weighs it at 24 — 244+24==268
// with the background record adopted not-failed at img 77 —
// the owner gate holds it out here while op 326 weighs it
// at 24 — 244==160+84 with the background record adopted at
// img 0 and failed at img 77 — 84==0+84 at every owned
// dec-zero stamp — the dec charge rides the product —
// 244==160+84 at every owned nat-zero stamp — no nat dims
// term here while op 343 falls to 100 — 244==0+244 with the
// second owned record stamp-failed at img 7 — 84==0+84 with
// that record re-stamped failed at img_id 0 — the img_id
// gate drops it here while op 293 still weighs 244 —
// 48==0+48 in chrome with the failed owned record beside
// the background record failed at img 5 — 48==0+48 in
// chrome with the background record adopted not-failed at
// img 5).
// The img_id separation from op 293 (an owned record
// restamped failed at img_id 0 drops here to 84 while
// op 293 holds at 244 — the img_id separation rides the
// owned gate); the owner separation from op 245's
// with-img_id charge (a background adopted record weighs
// there at 268 while this sum stands at 244 from the owned
// records pinned beside it at the background-adopted stamp
// — the owner word drops the background record here); the
// failed separation (an owned record restamped failed
// moves between the unfailed/failed owned-id decoded scans
// while this sum holds at 244 — pinned 160==160+0 at the
// adopted stamp and 244==160+84 at the failed stamp — the
// failed word drops nothing here); the nat separation from
// op 343 (an owned record restamped at any zero nat dim
// holds here at 244 while op 343 falls to 100 — the nat
// separation); the dec separation from op 344's own product
// (an owned record restamped at nat_w 0 still weighs 244
// here beside op 343's 100 — the dec separation rides the
// product, not the gate); the owner separation from op
// 290's background decoded charge (a background record at
// img77 weighs 24 there while this sum holds at 244); the
// charge separation from op 343's natural bytes on the
// nogate gate (the pinned stamps weigh 900 there while
// weighing 244 here); this sum sits inside op 245 (every
// weighed record carries an img_id — pinned 160<=160 at
// the owned adopted stamp, 244<=268 at the bg-img77 stamps,
// 84<=84 at the img_id-0 stamp, 0<=0 fresh, 48<=56 in
// chrome) and inside op 293 (every weighed record is an
// owned record — pinned 160<=160, 244<=244, 84<=244 at the
// img_id-0 stamp, 0<=0 fresh, 48<=48 in chrome).
fn owned_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Background-image IMG_ID-GATED COUNT: every record whose
// `dom_dense` is NONE_U32 (4294967295) — the parse-time
// background word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — each charging 1, with NO
// failed term and NO nat/dec terms. The count twin of
// `background_id_both_image_count` op 336 (batch 214, #206)
// on the dims gate, exactly as `id_image_count` op 243
// (batch 121) twins `id_natural_image_count` op 285 (batch
// 163) on the charge and this count twins op 243 on the
// owner term. This count partitions op 243's background
// slice with its owned complement — pinned equality on
// every stamp (0 fresh, 0 at the owned adopted stamp, 0
// with the owned record itself stamp-failed at img 9, 0
// with the background record failed at img 0 — the img_id
// gate drops it here while op 306 still counts it — 1==1+0
// with the background record adopted not-failed at img 77
// — the failed word drops it from the failed scan while
// op 324 counts it — 0 with the background record adopted
// at img 0 — the img_id gate drops it here while op 306
// still counts it — 1==0+1 with the background record
// failed at img 77 — 0 at every bg zero-dims stamp — the bg
// stamps there all stand at img_id 0 — 0 at the owned
// zero-dims stamps — 0 with the second owned record
// stamp-failed at img 7 — 0 with that record re-stamped
// failed at img_id 0 — 1==0+1 in chrome with the failed
// owned record beside the background record failed at img
// 5 — 1==1+0 in chrome with the background record adopted
// at img 5).
// The img_id separation from op 288 (a background record
// restamped adopted at img_id 0 drops here to 0 while
// op 288 holds at 1 — the img_id separation rides the
// background gate); the owner separation from op 243's
// with-img_id count (an owned record adopted weighs there
// at 1 while this count stands at 0 from the background
// records pinned beside it at the owned-adopted stamp —
// the owner word drops the owned record here); the failed
// separation (a background record restamped failed moves
// between the unfailed/failed background-id scans while
// this count holds at 1 — pinned 1==1+0 at the adopted
// stamp and 1==0+1 at the failed stamp — the failed word
// drops nothing here); the dims separation from op 336 (a
// background record restamped img77 at any zero dim holds
// here at 1 while op 336 falls to 0 — the dims separation
// rides the gate, not the product); the owner separation
// from op 342's owned img_id-gated count (an owned record
// at img7 weighs 2 there while this count stands at 0); the
// owner separation from op 306's background both-gated
// count (a background record at img 0 counts there while
// this count stands at 0); this count sits inside op 243
// (every counted record carries an img_id — pinned 1<=3
// at the bg-img77 stamps, 0<=2 at the bg-img0 stamps,
// 0<=0 fresh, 1<=2 in chrome) and inside op 288 (every
// counted record is a background record — pinned 1<=1 at
// the bg-img77 stamps, 0<=1 at the bg-img0 stamps, 0<=1
// fresh, 1<=1 in chrome).
fn background_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
// Background-image IMG_ID-GATED NATURAL BYTES: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the parse-time
// background word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — each charging
// nat_w*nat_h*4 (RGBA8 per natural pixel), with NO failed
// term and NO nat/dec terms. The natural-bytes twin of
// `background_id_image_count` op 345 (batch 223, #206) on the
// charge, exactly as `id_natural_image_bytes` op 244 (batch
// 122) twins `id_image_count` op 243 (batch 121) on the
// charge and this sum twins op 244 on the owner term. This
// sum partitions op 244's background slice with its owned
// complement — pinned equality on every stamp (0 fresh, 0 at
// the owned adopted stamp, 0 with the owned record itself
// stamp-failed at img 9, 0 with the background record failed
// at img 0 — the img_id gate drops it here while op 289
// still weighs it at 36 — 36==36+0 with the background
// record adopted not-failed at img 77 — the failed word
// drops it from the failed scan while op 325 weighs it at
// 36 — 0 with the background record adopted at img 0 — the
// img_id gate drops it here while op 289 still weighs it
// at 36 — 36==0+36 with the background record failed at
// img 77 — 0 at every bg zero-dims stamp — the bg stamps
// there all stand at img_id 0 — 0 at the owned zero-dims
// stamps — 0 with the second owned record stamp-failed at
// img 7 — 0 with that record re-stamped failed at img_id 0
// — 72==0+72 in chrome with the failed owned record beside
// the background record failed at img 5 — 72==72+0 in
// chrome with the background record adopted at img 5).
// The img_id separation from op 289 (a background record
// restamped adopted at img_id 0 drops here to 0 while
// op 289 holds at 36 — the img_id separation rides the
// background gate); the owner separation from op 244's
// with-img_id charge (an owned record adopted weighs there
// at 800 while this sum stands at 0 from the background
// records pinned beside it at the owned-adopted stamp —
// the owner word drops the owned record here); the failed
// separation (a background record restamped failed moves
// between the unfailed/failed background-id natural scans
// while this sum holds at 36 — pinned 36==36+0 at the
// adopted stamp and 36==0+36 at the failed stamp — the
// failed word drops nothing here); the dec separation from
// op 337 (a background record restamped img77 at any zero
// dec dim holds here at 36 while op 337 falls to 0 — the
// dec separation rides the gate, not the product); the nat
// separation from op 345's count (a background record
// restamped img77 at any zero nat dim charges 0 here while
// op 345 holds at 1 — the nat separation rides the product,
// not the gate); the owner separation from op 343's owned
// img_id-gated natural bytes (the pinned stamps weigh 900
// there while weighing 0 here); the owner separation from
// op 306's background both-gated count (a background record
// at img 0 counts there while this sum stands at 0); this
// sum sits inside op 244 (every weighed record carries an
// img_id — pinned 36<=936 at the bg-img77 stamps, 0<=900 at
// the bg-img0 stamps, 0<=0 fresh, 72<=136 in chrome) and
// inside op 289 (every weighed record is a background
// record — pinned 36<=36 at the bg-img77 stamps, 0<=36 at
// the bg-img0 stamps, 0<=0 fresh, 72<=72 in chrome).
fn background_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Background-image IMG_ID-GATED DECODED BYTES: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the parse-time
// background word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — each charging
// dec_w*dec_h*4 (RGBA8 per decoded pixel), with NO failed
// term and NO nat/dec terms. The decoded-bytes twin of
// `background_id_natural_image_bytes` op 346 (batch 224,
// #206) on the charge, exactly as `id_decoded_image_bytes`
// op 245 (batch 123) twins `id_natural_image_bytes` op 244
// (batch 122) on the charge and this sum twins op 245 on
// the owner term. This sum completes the plain background
// img_id-gated family (op 345 count / op 346 natural / op
// 347 decoded) and partitions op 245's background slice
// with its owned complement — pinned equality on every
// stamp (0 fresh, 0 at the owned adopted stamp, 0 with the
// owned record itself stamp-failed at img 9, 0 with the
// background record failed at img 0 — the img_id gate
// drops it here while op 290 still weighs it at 24 —
// 24==24+0 with the background record adopted not-failed
// at img 77 — the failed word drops it from the failed
// scan while op 326 weighs it at 24 — 0 with the
// background record adopted at img 0 — the img_id gate
// drops it here while op 290 still weighs it at 24 —
// 24==0+24 with the background record failed at img 77 —
// 0 at every bg zero-dims stamp — the bg stamps there all
// stand at img_id 0 — 0 at the owned zero-dims stamps — 0
// with the second owned record stamp-failed at img 7 — 0
// with that record re-stamped failed at img_id 0 —
// 8==0+8 in chrome with the failed owned record beside
// the background record failed at img 5 — 8==8+0 in
// chrome with the background record adopted at img 5).
// The img_id separation from op 290 (a background record
// restamped adopted at img_id 0 drops here to 0 while
// op 290 holds at 24 — the img_id separation rides the
// background gate); the owner separation from op 245's
// with-img_id charge (an owned record adopted weighs
// there at 160 while this sum stands at 0 from the
// background records pinned beside it at the
// owned-adopted stamp — the owner word drops the owned
// record here); the failed separation (a background
// record restamped failed moves between the
// unfailed/failed background-id decoded scans while this
// sum holds at 24 — pinned 24==24+0 at the adopted stamp
// and 24==0+24 at the failed stamp — the failed word
// drops nothing here); the dec separation from op 346
// (a background record restamped img77 at any zero dec
// dim charges 0 here while op 346 holds at 36 — the dec
// separation rides the product, not the gate); the nat
// separation from op 346 (a background record restamped
// img77 at any zero nat dim holds here at 24 while
// op 346 falls to 0 — no nat term here); the dims
// separation from op 338 (a background record restamped
// img77 at any zero nat dim holds here at 24 while
// op 338 falls to 0 — the dims separation rides the
// gate there, not the product here); the owner
// separation from op 344's owned img_id-gated decoded
// bytes (the pinned stamps weigh 244 there while
// weighing 0 here); the owner separation from op 306's
// background both-gated count (a background record at
// img 0 counts there while this sum stands at 0); this
// sum sits inside op 245 (every weighed record carries
// an img_id — pinned 24<=268 at the bg-img77 stamps,
// 0<=244 at the bg-img0 stamps, 0<=0 fresh, 8<=56 in
// chrome) and inside op 290 (every weighed record is a
// background record — pinned 24<=24 at the bg-img77
// stamps, 0<=24 at the bg-img0 stamps, 0<=0 fresh, 8<=8
// in chrome).
fn background_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed background-image IMG_ID-GATED COUNT: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the parse-time
// background word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND which stands failed
// (the failed word op 117 reports) — each counting 1, with
// NO nat/dec terms. The failed twin of
// `background_id_image_count` op 345 (batch 223, #206) on the
// failed term, exactly as
// `failed_background_id_both_image_count` op 330 (batch 208,
// #206) twins `unfailed_background_id_both_image_count`
// op 324 (batch 202, #206) on the failed term and this count
// twins op 345 on the failed term. This count partitions
// op 345's failed slice with its unfailed complement —
// pinned equality on every stamp (0 fresh, 0 at the owned
// adopted stamp, 0 with the owned record itself
// stamp-failed at img 9 — the owner gate drops it here
// while op 333 counts it — 0 with the background record
// failed at img 0 — the img_id gate drops it here while
// op 312 counts it — 1==1+0 with the background record
// adopted not-failed at img 77 — the failed word drops it
// here while op 324 counts it — 0 with the background
// record adopted at img 0 — the img_id gate drops it here
// while op 306 counts it — 1==0+1 with the background
// record failed at img 77 — 0 at every bg zero-dims stamp
// — the bg stamps there all stand at img_id 0 — 0 at the
// owned zero-dims stamps — 0 with the second owned record
// stamp-failed at img 7 — 0 with that record re-stamped
// failed at img_id 0 — 1==0+1 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 1==1+0 in chrome with the background record
// adopted at img 5).
// The img_id separation from op 312 (a background record
// restamped failed at img_id 0 counts there at 1 while
// dropping here to 0 — the img_id separation rides the
// background gate); the owner separation from op 333's
// failed owned img_id+both-gated count (a failed owned
// record with img_id counts there while this count stands
// at 0 from the background records pinned beside it at the
// owned-failed stamp — the owner word drops the owned
// record here); the failed separation from op 345 (a
// background record restamped adopted drops here to 0
// while op 345 holds at 1 — pinned 1==1+0 at the adopted
// stamp and 1==0+1 at the failed stamp — the failed word
// drops nothing there); the dims separation from op 330
// (a background record restamped failed img77 at any zero
// nat/dec dim counts here at 1 while op 330 falls to 0 —
// no dims term here); the owner separation from op 312's
// failed background both-gated count (a failed background
// record at img 0 counts there while this count stands at
// 0); this count sits inside op 345 (every counted record
// carries an img_id and is a background record — pinned
// 1<=1 at the bg-failed-img77 stamps, 0<=1 at the adopted
// stamps, 0<=0 fresh, 1<=1 in chrome) and inside op 288
// (every counted record is a background record — pinned
// 1<=1 at the bg-failed-img77 stamps, 0<=1 at the bg-img0
// stamps, 0<=1 fresh, 1<=1 in chrome).
fn failed_background_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
// Failed background-image IMG_ID-GATED NATURAL BYTES: every
// record whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time background word for CSS background-image
// resources (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each charging
// nat_w*nat_h*4 (RGBA8 per natural pixel), with NO dec term
// and NO dims gate. The natural-bytes twin of
// `failed_background_id_image_count` op 348 (batch 226,
// #206) on the charge, exactly as
// `background_id_natural_image_bytes` op 346 (batch 224) twins
// `background_id_image_count` op 345 (batch 223) on the
// charge and this charge twins op 346 on the failed term.
// This charge partitions op 346's failed slice with its
// unfailed complement — pinned equality on every stamp (0
// fresh, 0 at the owned adopted stamp, 0 with the owned
// record itself stamp-failed at img 9 — the owner gate drops
// it here while op 334 charges it — 0 with the background
// record failed at img 0 — the img_id gate drops it here
// while op 313 charges it — 36==36+0 with the background
// record adopted not-failed at img 77 — the failed word
// drops it here while op 325 charges it — 0 with the
// background record adopted at img 0 — the img_id gate
// drops it here while op 289 charges it — 36==0+36 with
// the background record failed at img 77 — 0 at every bg
// zero-dims stamp — the bg stamps there all stand at
// img_id 0 — 0 at the owned zero-dims stamps — 0 with the
// second owned record stamp-failed at img 7 — 0 with that
// record re-stamped failed at img_id 0 — 72==0+72 in chrome
// with the failed owned record beside the background
// record failed at img 5 — 72==72+0 in chrome with the
// background record adopted at img 5).
// The img_id separation from op 313 (a background record
// restamped failed at img_id 0 charges there at 36 while
// dropping here to 0 — the img_id separation rides the
// background gate); the owner separation from op 334's
// failed owned img_id+both-gated natural charge (a failed
// owned record with img_id charges there at 100 while this
// charge stands at 0 from the background records pinned
// beside it at the owned-failed stamp — the owner word
// drops the owned record here); the failed separation from
// op 346 (a background record restamped adopted drops here
// to 0 while op 346 holds at 36 — pinned 36==36+0 at the
// adopted stamp and 36==0+36 at the failed stamp — the
// failed word drops nothing there); the dec separation from
// op 331 (a background record restamped failed img77 at any
// zero dec dim charges here at 36 while op 331 falls to 0 —
// no dec term here); the nat separation from op 348's count
// (a background record restamped failed img77 at any zero
// nat dim charges 0 here while op 348 holds at 1 — the nat
// separation rides the product, not the gate); the owner
// separation from op 313's failed background both-gated
// natural charge (a failed background record at img 0
// charges there while this charge stands at 0); this charge
// sits inside op 346 (every charged record carries an
// img_id and is a background record — pinned 36<=36 at the
// bg-failed-img77 stamps, 0<=36 at the adopted stamps,
// 0<=0 fresh, 72<=72 in chrome) and inside op 289 (every
// charged record is a background record — pinned 36<=36 at
// the bg-failed-img77 stamps, 0<=36 at the bg-img0 stamps,
// 0<=0 fresh, 72<=72 in chrome).
fn failed_background_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed background-image IMG_ID-GATED DECODED BYTES: every
// record whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time background word for CSS background-image
// resources (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each charging
// dec_w*dec_h*4 (RGBA8 per decoded pixel), with NO nat term
// and NO dims gate. The decoded-bytes twin of
// `failed_background_id_natural_image_bytes` op 349 (batch
// 227, #206) on the charge, exactly as
// `background_id_decoded_image_bytes` op 347 (batch 225,
// #206) twins `background_id_natural_image_bytes` op 346
// (batch 224, #206) on the charge and this charge twins
// op 347 on the failed term. This charge partitions op
// 347's failed slice with its unfailed complement — pinned
// equality on every stamp (0 fresh, 0 at the owned adopted
// stamp, 0 with the owned record itself stamp-failed at img
// 9 — the owner gate drops it here while op 335 charges it
// — 0 with the background record failed at img 0 — the
// img_id gate drops it here while op 314 charges it —
// 24==24+0 with the background record adopted not-failed at
// img 77 — the failed word drops it here while op 326
// charges it — 0 with the background record adopted at img
// 0 — the img_id gate drops it here while op 290 charges
// it — 24==0+24 with the background record failed at img 77
// — 0 at every bg zero-dims stamp — the bg stamps there all
// stand at img_id 0 — 0 at the owned zero-dims stamps — 0
// with the second owned record stamp-failed at img 7 — 0
// with that record re-stamped failed at img_id 0 — 8==0+8 in
// chrome with the failed owned record beside the background
// record failed at img 5 — 8==8+0 in chrome with the
// background record adopted at img 5).
// The img_id separation from op 314 (a background record
// restamped failed at img_id 0 charges there at 24 while
// dropping here to 0 — the img_id separation rides the
// background gate); the owner separation from op 335's
// failed owned img_id+both-gated decoded charge (a failed
// owned record with img_id charges there at 84 while this
// charge stands at 0 from the background records pinned
// beside it at the owned-failed stamp — the owner word
// drops the owned record here); the failed separation from
// op 347 (a background record restamped adopted drops here
// to 0 while op 347 holds at 24 — pinned 24==24+0 at the
// adopted stamp and 24==0+24 at the failed stamp — the
// failed word drops nothing there); the nat separation from
// op 332 (a background record restamped failed img77 at any
// zero nat dim charges here at 24 while op 332 falls to 0
// — no nat term here); the dec separation from op 349's
// natural charge (a background record restamped failed
// img77 at any zero dec dim charges 0 here while op 349
// holds at 36 — the dec separation rides the product, not
// the gate); the owner separation from op 314's failed
// background both-gated decoded charge (a failed background
// record at img 0 charges there while this charge stands at
// 0); this charge sits inside op 347 (every charged record
// carries an img_id and is a background record — pinned
// 24<=24 at the bg-failed-img77 stamps, 0<=24 at the adopted
// stamps, 0<=0 fresh, 8<=8 in chrome) and inside op 290
// (every charged record is a background record — pinned
// 24<=24 at the bg-failed-img77 stamps, 0<=24 at the bg-img0
// stamps, 0<=0 fresh, 8<=8 in chrome).
fn failed_background_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Failed owned-image IMG_ID-GATED COUNT: every record
// whose `dom_dense` is not NONE_U32 — the owned word (an
// `<img>` node owns the record; op 118 reports a live dense
// index for it) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each counting
// one, with NO dims term. The failed twin of
// `owned_id_image_count` op 342 (batch 220, #206) on the
// failed term, exactly as
// `failed_background_id_image_count` op 348 (batch 226,
// #206) twins `background_id_image_count` op 345
// (batch 223, #206) on the failed term and this count
// twins op 342 on the failed term. This count partitions
// op 342's failed slice with its unfailed complement —
// pinned equality on every stamp (0==0+0 fresh, 1==1+0 at
// the owned adopted stamp, 2==1+1 with the owned record
// itself stamp-failed at img 9, 2==1+1 with the background
// record failed at img 0 — the owner gate drops the
// background record here while op 312 counts it —
// 2==1+1 with the background record adopted at img 77 —
// the failed word drops the background record here while
// op 324 counts it — 2==1+1 with the background record
// adopted at img 0 — the img_id gate drops the background
// record here while op 306 counts it — 2==1+1 with the
// background record failed at img 77 — 2==1+1 at every bg
// zero-dims stamp — the bg stamps there all stand at
// img_id 0 — 2==0+2 with the owned idx0 record itself
// stamp-failed at dec_w 0 / nat_w 0 beside the surviving
// failed owned record — 1==0+1 with that record re-stamped
// failed at img_id 0 while op 309 still counts 2 —
// 1==0+1 in chrome with the failed owned record beside
// the background record failed at img 5 — 1==0+1 in
// chrome with the background record adopted at img 5).
// The img_id separation from op 315 (an owned record
// restamped failed at img_id 0 counts there at 2 while
// dropping here to 1 — the img_id separation rides the
// owned gate); the bg separation from op 348 (a failed
// background record with img_id counts there at 1 while
// this count holds at its owned stamps — the owner word
// drops the background record here); the failed
// separation from op 342 (an owned record restamped
// adopted drops here while op 342 holds — pinned 1==1+0
// at the adopted stamp and 2==1+1 at the failed stamp —
// the failed word drops nothing there); the dims
// separation from op 333 (a failed owned record with
// img_id at any zero dim counts here at 2 while op 333
// falls to 1 — no dims term here); the owner separation
// from op 330's failed background img_id+both-gated
// count (a failed background record at img 77 counts
// there while this count stands at its owned stamps);
// this count sits inside op 342 (every counted record
// carries an img_id and is an owned record — pinned
// 1<=2 at the owned-failed stamp, 2<=2 at the
// both-failed stamps, 0<=0 fresh, 1<=1 in chrome) and
// inside op 291 (every counted record is an owned record
// — pinned 1<=2 at the owned-failed stamp, 2<=2 at the
// both-failed stamps, 0<=2 fresh, 1<=1 in chrome).
fn failed_owned_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
// Failed owned-image IMG_ID-GATED NATURAL BYTES: every
// record whose `dom_dense` is not NONE_U32 — the owned word
// (an `<img>` node owns the record; op 118 reports a live
// dense index for it) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each charging
// nat_w*nat_h*4 (RGBA8 per natural pixel), with NO dec term
// and NO dims gate. The natural-bytes twin of
// `failed_owned_id_image_count` op 351 (batch 229, #206) on
// the charge, exactly as `owned_id_natural_image_bytes`
// op 343 (batch 221, #206) twins `owned_id_image_count`
// op 342 (batch 220, #206) on the charge and this charge
// twins op 343 on the failed term. This charge partitions
// op 343's failed slice with its unfailed complement —
// pinned equality on every stamp (0 fresh, 800==800+0 at
// the owned adopted stamp, 900==800+100 with the owned
// record itself stamp-failed at img 9, 900==800+100 with
// the background record failed at img 0 — the owner gate
// drops the background record here while op 313 charges
// it — 900==800+100 with the background record adopted at
// img 77 — the failed word drops the background record
// here while op 325 charges it — 900==800+100 with the
// background record adopted at img 0 — the img_id gate
// drops the background record here while op 322 charges
// it — 900==800+100 with the background record failed at
// img 77 — 900==800+100 at every bg zero-dims stamp — the
// bg stamps there all stand at img_id 0 — 900==0+900 with
// the owned idx0 record itself stamp-failed at dec_w 0 —
// no dec term drops nothing here while op 334 falls to
// 100 — 100==0+100 with that record re-stamped failed at
// img_id 0 while op 292 still charges 900 — 64==0+64 in
// chrome with the failed owned record beside the
// background record failed at img 5 — 64==0+64 in chrome
// with the background record adopted at img 5).
// The img_id separation from op 316 (an owned record
// restamped failed at img_id 0 charges there at 900 while
// dropping here to 100 — the img_id separation rides the
// owned gate); the bg separation from op 349 (a failed
// background record with img_id charges there at 36 while
// this charge holds at its owned stamps — the owner word
// drops the background record here); the failed
// separation from op 343 (an owned record restamped
// adopted drops here to 100 while op 343 holds at 900 —
// pinned 800==800+0 at the adopted stamp and 900==800+100
// at the failed stamp — the failed word drops nothing
// there); the dims separation from op 334 (a failed owned
// record with img_id at any zero dim charges here at 900
// while op 334 falls to 100 — no dims term here); the dec
// separation from op 351's count (a failed owned record
// at dec_w 0 charges here at its natural bytes while
// op 334 falls — no dec term here); this charge sits
// inside op 343 (every charged record carries an img_id
// and is an owned record — pinned 100<=900 at the
// owned-failed stamp, 900<=900 at the both-failed stamp,
// 0<=0 fresh, 64<=64 in chrome) and inside op 292 (every
// charged record is an owned record — pinned 100<=900 at
// the owned-failed stamp, 900<=900 at the both-failed
// stamps, 0<=0 fresh, 64<=64 in chrome).
fn failed_owned_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
// Failed owned-image IMG_ID-GATED DECODED BYTES: every
// record whose `dom_dense` is not NONE_U32 — the owned word
// (an `<img>` node owns the record; op 118 reports a live
// dense index for it) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each charging
// dec_w*dec_h*4 (RGBA8 per decoded pixel), with NO nat term
// and NO dims gate. The decoded-bytes twin of
// `failed_owned_id_natural_image_bytes` op 352 (batch 230,
// #206) on the charge, exactly as
// `owned_id_decoded_image_bytes` op 344 (batch 222, #206)
// twins `owned_id_natural_image_bytes` op 343 (batch 221,
// #206) on the charge and this charge twins op 344 on the
// failed term. This charge partitions op 344's failed
// slice with its unfailed complement — pinned equality
// on every stamp (0 fresh, 160==160+0 at the owned
// adopted stamp, 244==160+84 with the owned record
// itself stamp-failed at img 9, 244==160+84 with the
// background record failed at img 0 — the owner gate
// drops the background record here while op 314 charges
// it — 244==160+84 with the background record adopted at
// img 77 — the failed word drops the background record
// here while op 326 charges it — 244==160+84 with the
// background record adopted at img 0 — the img_id gate
// drops the background record here while op 323 charges
// it — 244==160+84 with the background record failed at
// img 77 — 244==160+84 at every bg zero-dims stamp — the
// bg stamps there all stand at img_id 0 — 84==0+84 with
// the owned idx0 record itself stamp-failed at dec_w 0
// beside the surviving failed owned record — the dec
// product rides the charge here — 244==0+244 with that
// record failed at nat_w 0 — no nat term drops nothing
// here while op 335 falls to 84 — 84==0+84 with that
// record re-stamped failed at img_id 0 while op 293 still
// charges 244 — 48==0+48 in chrome with the failed owned
// record beside the background record failed at img 5 —
// 48==0+48 in chrome with the background record adopted
// at img 5).
// The img_id separation from op 317 (an owned record
// restamped failed at img_id 0 charges there at 244 while
// dropping here to 84 — the img_id separation rides the
// owned gate); the bg separation from op 350 (a failed
// background record with img_id charges there at 24 while
// this charge holds at its owned stamps — the owner word
// drops the background record here); the failed
// separation from op 344 (an owned record restamped
// adopted drops here to 84 while op 344 holds at 244 —
// pinned 160==160+0 at the adopted stamp and 244==160+84
// at the failed stamp — the failed word drops nothing
// there); the dims separation from op 335 (a failed owned
// record with img_id at any zero nat dim charges here at
// 244 while op 335 falls to 84 — no dims term here); the
// nat separation from op 352's natural charge (a failed
// owned record at any zero nat dim charges here at its
// decoded bytes while op 352 charges its natural bytes
// — the nat separation rides the charge here, pinned
// 84<=244 at the nat_w-0 stamp where op 352 holds at
// 100); this charge sits inside op 344 (every charged
// record carries an img_id and is an owned record —
// pinned 84<=244 at the owned-failed stamp, 244<=244 at
// the both-failed stamp, 0<=0 fresh, 48<=48 in chrome)
// and inside op 293 (every charged record is an owned
// record — pinned 84<=244 at the owned-failed stamp,
// 244<=244 at the both-failed stamps, 0<=0 fresh,
// 48<=48 in chrome).
fn failed_owned_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
// Unfailed owned-image IMG_ID-GATED COUNT: every record
// whose `dom_dense` is not NONE_U32 — the owned word
// (an `<img>` node owns the record; op 118 reports a live
// dense index for it) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which does NOT
// stand failed (the failed word op 117 reports clear) —
// each charging 1, with NO dims gate. The unfailed twin of
// `failed_owned_id_image_count` op 351 (batch 229, #206) on
// the failed term, exactly as
// `unfailed_owned_id_both_image_count` op 327 (batch 205,
// #206) twins `failed_owned_id_both_image_count` op 333
// (batch 211, #206) on the failed term and this count twins
// op 342 on the failed term. This count partitions op 342
// with op 351 — pinned equality on every stamp (0==0+0
// fresh, 1==1+0 at the owned adopted stamp, 2==1+1 with
// the owned record itself stamp-failed at img 9, 2==1+1
// with the background record failed at img 0 — the owner
// gate drops the background record here while op 312
// counts it — 2==1+1 with the background record adopted
// at img 77 — the owner gate drops the background record
// here while op 324 counts it — 2==1+1 with the background
// record adopted at img 0 — the img_id gate drops the
// background record here while op 321 counts it — 2==1+1
// with the background record failed at img 77 — 2==1+1 at
// every bg zero-dims stamp — the bg stamps there all stand
// at img_id 0 — 2==0+2 with the owned idx0 record itself
// stamp-failed at dec_w 0 beside the surviving failed
// owned record — no dims term here while op 327 falls to
// 0 — 2==0+2 with that record failed at nat_w 0 — 1==0+1
// with that record re-stamped failed at img_id 0 while
// op 291 still counts 2 — 1==0+1 in chrome with the failed
// owned record beside the background record failed at
// img 5 — the failed+owner gates drop both here).
// The img_id separation from op 318 (an owned record
// restamped unfailed at img_id 0 charges there at 1 while
// dropping here to 0 — the img_id separation rides the
// owned gate); the bg separation from op 324 (an unfailed
// background record with img_id charges there at 1 while
// this count holds at its owned stamps — the owner word
// drops the background record here); the failed
// separation from op 351 (an owned record restamped
// failed drops here to 0 while op 351 climbs to 2 — the
// failed word drops the record here, pinned 1==1+0 at
// the adopted stamp and 2==1+1 at the failed stamp); the
// dims separation from op 327 (an unfailed owned record
// with img_id at any zero dim charges here at 1 while
// op 327 falls to 0 — no dims term here); the charge
// separation from op 352/op 353 (an unfailed owned record
// with img_id counts here at 1 while op 352/op 353 hold
// at their failed stamps); this count sits inside op 342
// (every counted record carries an img_id and is an owned
// record — pinned 1<=2 at the owned-failed stamp, 0<=2 at
// the both-failed stamp, 0<=0 fresh, 0<=1 in chrome) and
// inside op 291 (every counted record is an owned record
// — pinned 1<=2 at the owned-failed stamp, 0<=2 at the
// both-failed stamps, 0<=2 fresh, 0<=1 in chrome).
fn unfailed_owned_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
// Tab GPU-byte TOTAL of one engine: the sum of `gpu_bytes` over
// into the fused total for the selected engine (batch 91, #206).
fn tab_gpu_bytes_total(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.tabs.len {
        b += eng.tabs[i].gpu_bytes;
    }
    b
}

// Core bytes one document engine holds: DOM, text/CSS, Scene/Semantic IR, images.
fn engine_core_bytes(e: Engine&) -> u64 {
    let dom_b = (e.nodes.len as u64) * 56 + (e.slots.len as u64) * 12 + (e.attrs.len as u64) * 16;
    let txt_b = (e.text_buf.len as u64) + (e.css_buf.len as u64) + (e.grid_text.len as u64) + (e.sem_text.len as u64);
    let ir_b  = (e.scene.len as u64) * 76 + (e.semantic.len as u64) * 32 + (e.styles.len as u64) * 88;
    return dom_b + txt_b + ir_b + adopted_image_bytes(e);
}

// Core bytes of one document by doc_id: DOC_PAGE or DOC_CHROME, else 0.
// A closed document (reset; only the default style slot left) counts as 0,
// so a host can record the figure before close and verify the return after
// (#206 stage 3) [M:HOKKA_LEDGER]. Reads neither document's selection.
fn ledger_doc_bytes(doc_id: u32) -> u64 {
    if doc_id == DOC_PAGE {
        if eng_page.nodes.len == 0 { return 0; }
        return engine_core_bytes(eng_page);
    }
    if doc_id == DOC_CHROME {
        if eng_chrome.nodes.len == 0 { return 0; }
        return engine_core_bytes(eng_chrome);
    }
    0
}

// Bytes of the privileged chrome document, charged to the page ledger (#197).
// The chrome ledger itself does not count them twice, and a closed chrome
// document (no nodes; only the default style slot left) counts as 0.
fn browser_ui_bytes(eng: Engine&) -> u64 {
    if eng.doc_tag != 0 { return 0; }
    return ledger_doc_bytes(DOC_CHROME);
}

// Computes total accounted core + GPU bytes across the active engine, the
// chrome document and tabs [M:HOKKA_LEDGER].
fn ledger_total_bytes(eng: Engine&) -> u64 {
    var gpu_b: u64 = 0;
    for i in eng.tabs.len { gpu_b += eng.tabs[i].gpu_bytes; }
    return engine_core_bytes(eng) + browser_ui_bytes(eng) + gpu_b;
}

// Serializes the live Hokka Resource Ledger into eng.out_buf as JSON [M:HOKKA_LEDGER].
fn ledger_to_json(eng: Engine&) {
    let dom_b = (eng.nodes.len as u64) * 56 + (eng.slots.len as u64) * 12 + (eng.attrs.len as u64) * 16;
    let txt_b = (eng.text_buf.len as u64) + (eng.css_buf.len as u64) + (eng.grid_text.len as u64) + (eng.sem_text.len as u64);
    let ir_b  = (eng.scene.len as u64) * 76 + (eng.semantic.len as u64) * 32 + (eng.styles.len as u64) * 88;
    let img_b = adopted_image_bytes(eng);
    let chrome_b = browser_ui_bytes(eng);
    let page_b = ledger_doc_bytes(DOC_PAGE);
    var gpu_b: u64 = 0;
    for i in eng.tabs.len { gpu_b += eng.tabs[i].gpu_bytes; }
    let total = dom_b + txt_b + ir_b + img_b + chrome_b + gpu_b;

    eng.out_buf.clear();
    format(eng.out_buf,
        "{\n  \"budget_bytes\": ", eng.budget_bytes,
        ",\n  \"total_accounted_bytes\": ", total,
        ",\n  \"page_bytes\": ", page_b,
        ",\n  \"core_dom_bytes\": ", dom_b,
        ",\n  \"core_text_css_bytes\": ", txt_b,
        ",\n  \"core_ir_bytes\": ", ir_b,
        ",\n  \"image_bytes\": ", img_b,
        ",\n  \"browser_ui_bytes\": ", chrome_b,
        ",\n  \"gpu_surface_bytes\": ", gpu_b,
        ",\n  \"tabs\": [\n");
    for i in eng.tabs.len {
        let t .= eng.tabs[i];
        if i > 0 { eng.out_buf.append(",\n"); }
        format(eng.out_buf, "    {\"id\": ", t.id, ", \"state\": \"", tab_state_name(t.state),
               "\", \"gpu_bytes\": ", t.gpu_bytes, "}");
    }
    eng.out_buf.append("\n  ]\n}\n");
}
