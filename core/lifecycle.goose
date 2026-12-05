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
//   - Discarding clears document buffers and invokes trim_memory() [M:I1].
//   - Budget accounting is deterministic and visible to the shell/CLI.
//
// MONOGRAPH   [M:I1] [M:I2] [M:I3] [M:I9] [M:M4] [M:HOKKA_LEDGER] [M:0.5.2§6.3]
// ============================================================================

import types;
import dom;

// Tab lifecycle states [M:M4] [M:0.5.2§6].
const TAB_ACTIVE:    u8 = 0;
const TAB_KEEPALIVE: u8 = 1;
const TAB_FROZEN:    u8 = 2;
const TAB_ONDISK:    u8 = 3;
const TAB_DISCARDED: u8 = 4;

// Returns human-readable lifecycle state name.
fn tab_state_name(st: u8) -> const u8[:] {
    if st == TAB_ACTIVE { return "Active"; }
    if st == TAB_KEEPALIVE { return "KeepAlive"; }
    if st == TAB_FROZEN { return "Frozen"; }
    if st == TAB_ONDISK { return "OnDisk"; }
    "Discarded"
}

// Registers a new tab in Active state and returns its tab_id (1-based).
fn tab_register(gpu_surface_bytes: u64) -> u32 {
    let tid = (eng.tabs.len as u32) + 1;
    eng.tabs.push(TabRecord {
        id: tid,
        state: TAB_ACTIVE,
        gpu_bytes: gpu_surface_bytes,
    });
    tid
}

// Transitions tab `tid` to `new_state`, applying Hokka's release policy [M:I1] [M:I9].
// Returns 1 on valid transition, 0 if `tid` is unknown.
fn tab_transition(tid: u32, new_state: u8) -> u32 {
    guard tid >= 1 && (tid as i64) <= eng.tabs.len else { return 0; }
    let idx = (tid - 1) as i64;
    eng.tabs[idx].state = new_state;
    if new_state == TAB_FROZEN || new_state == TAB_ONDISK || new_state == TAB_DISCARDED {
        // Pixels are disposable: release off-screen GPU textures first [M:I9].
        eng.tabs[idx].gpu_bytes = 0;
    }
    if new_state == TAB_DISCARDED {
        // Release document arenas and return pages to OS [M:I1].
        eng.nodes.clear();
        eng.slots.clear();
        eng.free_slots.clear();
        eng.text_buf.clear();
        eng.attrs.clear();
        eng.styles.clear();
        eng.css_buf.clear();
        eng.css_rules.clear();
        eng.ext_css.clear();
        eng.scripts.clear();
        eng.scene.clear();
        eng.semantic.clear();
        eng.sem_text.clear();
        eng.styles.push(Style { .. });
        eng.doc_root = NONE_U32;
        let _ = trim_memory();
    }
    1
}

// Computes total accounted core + GPU bytes across the active engine and tabs [M:HOKKA_LEDGER].
fn ledger_total_bytes() -> u64 {
    let dom_b = (eng.nodes.len as u64) * 56 + (eng.slots.len as u64) * 12 + (eng.attrs.len as u64) * 16;
    let txt_b = (eng.text_buf.len as u64) + (eng.css_buf.len as u64) + (eng.sem_text.len as u64);
    let ir_b  = (eng.scene.len as u64) * 76 + (eng.semantic.len as u64) * 32 + (eng.styles.len as u64) * 88;
    var gpu_b: u64 = 0;
    for i in eng.tabs.len { gpu_b += eng.tabs[i].gpu_bytes; }
    dom_b + txt_b + ir_b + gpu_b
}

// Serializes the live Hokka Resource Ledger into eng.out_buf as JSON [M:HOKKA_LEDGER].
fn ledger_to_json() {
    let dom_b = (eng.nodes.len as u64) * 56 + (eng.slots.len as u64) * 12 + (eng.attrs.len as u64) * 16;
    let txt_b = (eng.text_buf.len as u64) + (eng.css_buf.len as u64) + (eng.sem_text.len as u64);
    let ir_b  = (eng.scene.len as u64) * 76 + (eng.semantic.len as u64) * 32 + (eng.styles.len as u64) * 88;
    var gpu_b: u64 = 0;
    for i in eng.tabs.len { gpu_b += eng.tabs[i].gpu_bytes; }
    let total = dom_b + txt_b + ir_b + gpu_b;

    eng.out_buf.clear();
    format(eng.out_buf,
        "{\n  \"budget_bytes\": ", eng.budget_bytes,
        ",\n  \"total_accounted_bytes\": ", total,
        ",\n  \"core_dom_bytes\": ", dom_b,
        ",\n  \"core_text_css_bytes\": ", txt_b,
        ",\n  \"core_ir_bytes\": ", ir_b,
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
