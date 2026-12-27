// ============================================================================
// core/dispatch.goose — Y8 resumable event dispatch state machine & trampoline
// ============================================================================
//
// WHY
//   Goose forbids C→Goose re-entry while Goose is on the stack [M:Y8].
//   Event dispatch is therefore an explicit resumable state machine in Goose
//   driven by a blind C/Rust trampoline: begin → next → (JS runs) → end,
//   with abort_to(depth) on any abnormal exit (e.g. V8 TerminateExecution).
//
// WHAT
//   Listener registration/removal, capture→target→bubble path freezing,
//   step-by-step listener iteration, stopPropagation/preventDefault,
//   abnormal-exit frame teardown, and intent-driven hokka_step.
//
// WHERE
//   host trampoline / V8 bindings ──calls──▶ hokka_dispatch_* (core/hokka.goose)
//                                             │ delegates to this file
//                                             │ reads  eng.nodes, eng.slots
//                                             │ owns   eng.listeners, eng.frames,
//                                             │        eng.dispatch_path
//
// INVARIANTS
//   - Propagation path is frozen at dispatch_begin (target → root).
//   - Listeners removed mid-dispatch are skipped; listeners added mid-dispatch
//     past the recorded limit are not invoked in that dispatch.
//   - Every abnormal trampoline exit calls dispatch_abort_to(saved_depth),
//     skipping default actions and leaving zero orphan frames.
//   - Calling dispatch_next on a non-top frame increments eng.orphan_frames
//     and returns 0 (protocol error).
//
// MONOGRAPH   [M:Y8] [M:DISPATCH_SM] [M:TRAMPOLINE] [M:V0_EVIDENCE] [M:0.5.2§9.2]
// ============================================================================

import types;
import dom;

// Registers a listener on generational handle `h`. Returns listener ID, or 0 if invalid.
// The minted id is tagged with the owning document (batch 13, #206):
// chrome ids carry DOC_CHROME_TAG so `hokka_listener_remove` and the
// trampoline's next-step routing never consult the selection; the
// stored Listener.id stays the plain per-engine counter.
fn listener_add(eng: Engine&, h: u64, kind: u32, capture: bool, once: bool) -> u32 {
    let dense = resolve_handle(eng, h);
    guard dense != NONE_U32 else { return 0; }
    let sid = eng.nodes[dense as i64].slot_id;
    let lid = eng.next_lis_id;
    eng.next_lis_id += 1;
    eng.listeners.push(Listener {
        id: lid,
        slot_id: sid,
        kind: kind,
        capture: capture,
        once: once,
        removed: false,
    });
    if eng.doc_tag != 0 { return lid | eng.doc_tag; }
    lid
}

// Marks listener `lid` as removed so active dispatches skip it immediately [M:0.5.2§9.2].
fn listener_remove(eng: Engine&, lid: u32) -> bool {
    for i in eng.listeners.len {
        if eng.listeners[i].id == lid && !eng.listeners[i].removed {
            eng.listeners[i].removed = true;
            return true;
        }
    }
    false
}

// Freezes the ancestor path (target → root) into eng.dispatch_path as slot IDs.
fn freeze_path(eng: Engine&, target_dense: u32) -> u32 {
    let start = eng.dispatch_path.len as u32;
    var cur = target_dense;
    var hops: u32 = 0;
    while cur != NONE_U32 && (cur as i64) < eng.nodes.len && hops < 4096 {
        eng.dispatch_path.push(eng.nodes[cur as i64].slot_id);
        cur = eng.nodes[cur as i64].parent;
        hops += 1;
    }
    (eng.dispatch_path.len as u32) - start
}

// Starts a resumable dispatch on handle `target_h`. Returns frame_id, or 0 on invalid target.
// The minted id is tagged with the owning document (batch 13, #206):
// chrome frames carry DOC_CHROME_TAG so `hokka_dispatch_next`/`end`
// route by id from either selection; the stored frame_id stays the
// plain per-engine counter.
fn dispatch_begin(eng: Engine&, target_h: u64, kind: u32) -> u32 {
    let dense = resolve_handle(eng, target_h);
    guard dense != NONE_U32 else { return 0; }
    let pstart = eng.dispatch_path.len as u32;
    let plen = freeze_path(eng, dense);
    guard plen > 0 else { return 0; }

    let fid = eng.next_frame_id;
    eng.next_frame_id += 1;

    // Capture walks root → parent of target (indices plen-1 down to 1);
    // if plen == 1, start directly at target phase.
    var init_phase = PHASE_CAPTURE;
    var init_idx: u32 = plen - 1;
    if plen == 1 {
        init_phase = PHASE_TARGET;
        init_idx = 0;
    }

    eng.frames.push(DispatchFrame {
        frame_id: fid,
        kind: kind,
        target: eng.nodes[dense as i64].slot_id,
        path_start: pstart,
        path_len: plen,
        path_idx: init_idx,
        phase: init_phase,
        lis_cursor: 0,
        lis_limit: eng.listeners.len as u32,
        stopped: false,
        canceled: false,
    });
    if eng.doc_tag != 0 { return fid | eng.doc_tag; }
    fid
}

// Advances the top dispatch frame to the next matching listener ID, or 0 when done.
fn dispatch_next(eng: Engine&, frame_id: u32) -> u32 {
    guard eng.frames.len > 0 else { return 0; }
    let top_i = eng.frames.len - 1;
    if eng.frames[top_i].frame_id != frame_id {
        // Protocol error: caller polled a buried or orphaned frame [M:V0_EVIDENCE].
        eng.orphan_frames += 1;
        return 0;
    }

    while true {
        if eng.frames[top_i].stopped { return 0; }
        let phase = eng.frames[top_i].phase;
        if phase == 0 { return 0; }

        let pstart = eng.frames[top_i].path_start;
        let plen = eng.frames[top_i].path_len;
        let pidx = eng.frames[top_i].path_idx;
        let cur_slot = eng.dispatch_path[(pstart + pidx) as i64];
        let kind = eng.frames[top_i].kind;
        let want_capture = phase == PHASE_CAPTURE;

        // Scan listeners up to the snapshot limit recorded on entering this node.
        while eng.frames[top_i].lis_cursor < eng.frames[top_i].lis_limit {
            let ci = eng.frames[top_i].lis_cursor as i64;
            eng.frames[top_i].lis_cursor += 1;
            if ci >= eng.listeners.len { break; }
            let l .= eng.listeners[ci];
            if l.removed { continue; }
            if l.slot_id != cur_slot || l.kind != kind { continue; }
            if phase == PHASE_CAPTURE && !l.capture { continue; }
            if phase == PHASE_BUBBLE && l.capture { continue; }
            if l.once { eng.listeners[ci].removed = true; }
            return l.id;
        }

        // Advance to next node in propagation path or next phase.
        if phase == PHASE_CAPTURE {
            if pidx > 1 {
                eng.frames[top_i].path_idx = pidx - 1;
            } else {
                eng.frames[top_i].phase = PHASE_TARGET;
                eng.frames[top_i].path_idx = 0;
            }
        } else if phase == PHASE_TARGET {
            if plen > 1 {
                eng.frames[top_i].phase = PHASE_BUBBLE;
                eng.frames[top_i].path_idx = 1;
            } else {
                eng.frames[top_i].phase = 0;
                return 0;
            }
        } else {
            if pidx + 1 < plen {
                eng.frames[top_i].path_idx = pidx + 1;
            } else {
                eng.frames[top_i].phase = 0;
                return 0;
            }
        }
        // Reset cursor for the next node while keeping the dispatch-wide listener snapshot [M:0.5.2§9.2].
        eng.frames[top_i].lis_cursor = 0;
    }
    0
}

// Completes a normal dispatch frame and records default action unless canceled.
// Returns 1 if default action ran, 0 if canceled or protocol mismatch.
fn dispatch_end(eng: Engine&, frame_id: u32) -> u32 {
    guard eng.frames.len > 0 else { return 0; }
    let top_i = eng.frames.len - 1;
    if eng.frames[top_i].frame_id != frame_id {
        eng.orphan_frames += 1;
        return 0;
    }
    let canceled = eng.frames[top_i].canceled;
    let pstart = eng.frames[top_i].path_start;
    eng.frames.pop();
    eng.dispatch_path.resize(pstart as i64);
    if !canceled {
        eng.default_runs += 1;
        return 1;
    }
    0
}

// Tears down all dispatch frames above `saved_depth` without running default actions [M:Y8].
fn dispatch_abort_to(eng: Engine&, saved_depth: u32) {
    while (eng.frames.len as u32) > saved_depth {
        let top_i = eng.frames.len - 1;
        let pstart = eng.frames[top_i].path_start;
        eng.frames.pop();
        eng.dispatch_path.resize(pstart as i64);
    }
}

// Stops propagation of the top dispatch frame in `eng`.
fn dispatch_stop(eng: Engine&) {
    guard eng.frames.len > 0 else { return; }
    eng.frames[eng.frames.len - 1].stopped = true;
}

// Stops propagation of frame `frame_id` when it is `eng`'s top frame
// (batch 14, #206). Returns true when the stop landed. A buried frame
// refuses: a listener runs on the top frame, so mutating a buried
// frame would corrupt the outer dispatch. No orphan is counted — a
// routing refusal is not a protocol poll.
fn dispatch_stop_frame(eng: Engine&, frame_id: u32) -> bool {
    guard eng.frames.len > 0 else { return false; }
    let top_i = eng.frames.len - 1;
    if eng.frames[top_i].frame_id != frame_id { return false; }
    eng.frames[top_i].stopped = true;
    true
}

// Marks the active top dispatch frame as default-prevented.
fn dispatch_cancel(eng: Engine&) {
    guard eng.frames.len > 0 else { return; }
    eng.frames[eng.frames.len - 1].canceled = true;
}

// Cancels the default action of frame `frame_id` when it is `eng`'s
// top frame (batch 14, #206). Returns true when the cancel landed; a
// buried or forged frame refuses and changes nothing.
fn dispatch_cancel_frame(eng: Engine&, frame_id: u32) -> bool {
    guard eng.frames.len > 0 else { return false; }
    let top_i = eng.frames.len - 1;
    if eng.frames[top_i].frame_id != frame_id { return false; }
    eng.frames[top_i].canceled = true;
    true
}

// Tears down frame `frame_id` and anything begun inside it when it is
// `eng`'s top frame (batch 14, #206), without running default actions.
// The frame-scoped form of dispatch_abort_to: the caller names the
// frame, so no selected-stack depth is needed. Returns true when the
// frame was popped; a buried or forged frame refuses (inner frames
// unwind first, exactly as in dispatch_next/dispatch_end).
fn dispatch_abort_frame(eng: Engine&, frame_id: u32) -> bool {
    guard eng.frames.len > 0 else { return false; }
    let top_i = eng.frames.len - 1;
    if eng.frames[top_i].frame_id != frame_id { return false; }
    let pstart = eng.frames[top_i].path_start;
    eng.frames.pop();
    eng.dispatch_path.resize(pstart as i64);
    true
}

// Queues an intent for the blind trampoline to execute on the next hokka_step [M:TRAMPOLINE].
fn queue_intent(eng: Engine&, kind: u32, arg: u64) {
    eng.pending_intent = kind;
    eng.pending_arg = arg;
}

// Returns the next intent for the blind trampoline and resets it to ACT_IDLE [M:Y8].
fn step_next(eng: Engine&) -> u32 {
    let act = eng.pending_intent;
    eng.pending_intent = ACT_IDLE;
    if act != ACT_IDLE { return act; }
    if eng.scene_dirty { return ACT_SUBMIT_GPU; }
    ACT_WAIT_OS
}
