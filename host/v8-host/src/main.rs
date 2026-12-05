// ============================================================================
// host/v8-host/src/main.rs — Real V8 + Goose Y8 trampoline and V0 judge
// ============================================================================
//
// WHY
//   Validates Hokka's Y8 one-way execution boundary with real V8 (rusty_v8)
//   and Goose v2026.5: intent-driven step loop, JS evaluation, JS->Goose
//   export calls, nested resumable event dispatch, exception handling,
//   watchdog TerminateExecution teardown, generational handles, and memory
//   reclamation via hokka_trim().
//
// WHAT
//   Implements the blind trampoline over Goose's C ABI exports and runs a
//   deterministic suite of V0 execution-boundary judge checks, exiting
//   nonzero on any failure.
//
// WHERE
//   trampoline (this file) ──calls──▶ hokka_* exports (libhokka_core.a)
//                          ──drives──▶ V8 Isolate / Context / JS listeners
//   V8 JS callback         ──calls──▶ hokka_* exports (one-way, stack empty)
//
// INVARIANTS
//   - Goose never calls back into Rust or V8 [M:Y8].
//   - Every abnormal dispatch exit invokes hokka_dispatch_abort_to(saved_depth).
//   - All Goose exports run on the thread that called goose_init.
//   - V0 execution foundation is explicitly separate from untrusted document
//     rendering until M3 unlink/destroy + security gates are complete.
//
// MONOGRAPH   [M:Y8] [M:TRAMPOLINE] [M:DISPATCH_SM] [M:V0] [M:V0_EVIDENCE] [M:0.5.2§9.2]
// ============================================================================

extern crate hokka_v8;

use std::cell::RefCell;
use std::collections::HashMap;
use std::ffi::c_int;
use std::sync::{
    atomic::{AtomicBool, Ordering},
    Arc,
};
use std::thread;
use std::time::{Duration, Instant};

extern "C" {
    fn goose_init(argc: c_int, argv: *mut *mut i8);
    fn goose_exit();

    fn hokka_doc_reset();
    fn hokka_dom_node_count() -> u32;
    fn hokka_dom_create_element(parent_h: u64, tag: u16) -> u64;
    fn hokka_dom_unlink(h: u64) -> u32;
    fn hokka_dom_destroy(h: u64) -> u32;
    fn hokka_dom_is_alive(h: u64) -> u32;
    fn hokka_compact() -> u32;
    fn hokka_trim() -> u32;
    fn hokka_stress_alloc(n_bytes: u32) -> u32;

    fn hokka_listener_add(h: u64, kind: u32, capture: u32, once: u32) -> u32;
    fn hokka_listener_remove(lid: u32) -> u32;
    fn hokka_dispatch_begin(target_h: u64, kind: u32) -> u32;
    fn hokka_dispatch_next(frame_id: u32) -> u32;
    fn hokka_dispatch_end(frame_id: u32) -> u32;
    fn hokka_dispatch_abort_to(saved_depth: u32);
    fn hokka_dispatch_depth() -> u32;
    fn hokka_dispatch_cancel();
    fn hokka_dispatch_orphans() -> u32;
    fn hokka_dispatch_default_runs() -> u32;

    fn hokka_step_queue(kind: u32, arg: u64);
    fn hokka_step() -> u32;
    fn hokka_step_arg() -> u64;
}

const EV_CLICK: u32 = 1;
const EV_FOCUS: u32 = 2;
const ACT_RUN_SCRIPT: u32 = 1;

thread_local! {
    static TRACE: RefCell<Vec<String>> = const { RefCell::new(Vec::new()) };
    static LISTENERS: RefCell<HashMap<u32, String>> = RefCell::new(HashMap::new());
    static HANDLES: RefCell<HashMap<String, u64>> = RefCell::new(HashMap::new());
    static LISTENER_IDS: RefCell<HashMap<String, u32>> = RefCell::new(HashMap::new());
}

// Reads resident memory in KiB on Linux (/proc/self/statm) or returns 0 elsewhere.
fn current_rss_kib() -> u64 {
    #[cfg(target_os = "linux")]
    {
        if let Ok(s) = std::fs::read_to_string("/proc/self/statm") {
            let parts: Vec<&str> = s.split_whitespace().collect();
            if parts.len() >= 2 {
                if let Ok(pages) = parts[1].parse::<u64>() {
                    return pages * 4;
                }
            }
        }
        0
    }
    #[cfg(not(target_os = "linux"))]
    {
        0
    }
}

// JS binding: __hokka_trace(msg) — records an ordered event in the test trace.
fn js_trace(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    _rv: v8::ReturnValue,
) {
    let msg = args.get(0).to_rust_string_lossy(scope);
    TRACE.with(|t| t.borrow_mut().push(msg));
}

// JS binding: __hokka_node_count() — one-way JS -> Goose export call [M:Y8].
fn js_node_count(
    _scope: &mut v8::HandleScope,
    _args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let n = unsafe { hokka_dom_node_count() };
    rv.set_uint32(n);
}

// JS binding: __hokka_cancel() — calls hokka_dispatch_cancel().
fn js_cancel(
    _scope: &mut v8::HandleScope,
    _args: v8::FunctionCallbackArguments,
    _rv: v8::ReturnValue,
) {
    unsafe { hokka_dispatch_cancel() };
}

// JS binding: __hokka_remove_listener(name) — removes a named listener mid-dispatch.
fn js_remove_listener(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    _rv: v8::ReturnValue,
) {
    let name = args.get(0).to_rust_string_lossy(scope);
    let lid = LISTENER_IDS.with(|m| m.borrow().get(&name).copied());
    if let Some(id) = lid {
        unsafe { hokka_listener_remove(id) };
    }
}

// JS binding: __hokka_add_listener(nodeName, kind, code) — adds a listener mid-dispatch.
fn js_add_listener(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    _rv: v8::ReturnValue,
) {
    let node_name = args.get(0).to_rust_string_lossy(scope);
    let kind = args.get(1).uint32_value(scope).unwrap_or(EV_CLICK);
    let code = args.get(2).to_rust_string_lossy(scope);
    let h = HANDLES.with(|m| m.borrow().get(&node_name).copied().unwrap_or(0));
    if h != 0 {
        let lid = unsafe { hokka_listener_add(h, kind, 0, 0) };
        LISTENERS.with(|m| m.borrow_mut().insert(lid, code));
    }
}

// JS binding: __hokka_dispatch(nodeName, kind) — invokes a nested dispatch via the trampoline.
fn js_nested_dispatch(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let node_name = args.get(0).to_rust_string_lossy(scope);
    let kind = args.get(1).uint32_value(scope).unwrap_or(EV_FOCUS);
    let h = HANDLES.with(|m| m.borrow().get(&node_name).copied().unwrap_or(0));
    let ok = run_dispatch(scope, h, kind);
    rv.set_bool(ok);
}

// Blind Y8 trampoline for resumable event dispatch [M:Y8] [M:DISPATCH_SM].
// Returns true on normal completion, false on forced termination.
fn run_dispatch(scope: &mut v8::HandleScope, target_h: u64, kind: u32) -> bool {
    let saved_depth = unsafe { hokka_dispatch_depth() };
    let fid = unsafe { hokka_dispatch_begin(target_h, kind) };
    if fid == 0 {
        return true;
    }

    loop {
        let lid = unsafe { hokka_dispatch_next(fid) };
        if lid == 0 {
            break;
        }
        let code = LISTENERS.with(|m| m.borrow().get(&lid).cloned());
        if let Some(src) = code {
            let tc = &mut v8::TryCatch::new(scope);
            let v8_src = v8::String::new(tc, &src).unwrap();
            let compiled = v8::Script::compile(tc, v8_src, None);
            if let Some(script) = compiled {
                let _ = script.run(tc);
            }
            if tc.has_caught() {
                if tc.has_terminated() || tc.is_execution_terminating() {
                    // Abnormal exit: tear down this and any inner frames without default action [M:Y8].
                    unsafe { hokka_dispatch_abort_to(saved_depth) };
                    return false;
                }
                // Standard DOM: report exception and continue to the next listener [M:0.5.2§9.2].
                let msg = tc
                    .exception()
                    .map(|e| e.to_rust_string_lossy(tc))
                    .unwrap_or_else(|| "unknown error".into());
                TRACE.with(|t| t.borrow_mut().push(format!("ERR:{msg}")));
            }
        }
    }

    let ran_default = unsafe { hokka_dispatch_end(fid) };
    if ran_default != 0 {
        TRACE.with(|t| t.borrow_mut().push(format!("DEFAULT:{kind}")));
    } else {
        TRACE.with(|t| t.borrow_mut().push(format!("CANCELED:{kind}")));
    }
    true
}

// Installs the narrow test bindings onto the V8 global object.
fn install_bindings(scope: &mut v8::HandleScope, global: v8::Local<v8::Object>) {
    macro_rules! bind {
        ($name:expr, $cb:expr) => {{
            let k = v8::String::new(scope, $name).unwrap();
            let f = v8::Function::new(scope, $cb).unwrap();
            global.set(scope, k.into(), f.into());
        }};
    }
    bind!("__hokka_trace", js_trace);
    bind!("__hokka_node_count", js_node_count);
    bind!("__hokka_cancel", js_cancel);
    bind!("__hokka_remove_listener", js_remove_listener);
    bind!("__hokka_add_listener", js_add_listener);
    bind!("__hokka_dispatch", js_nested_dispatch);
}

// Evaluates a JS string in the active V8 context and returns its stringified result.
fn eval_js(scope: &mut v8::HandleScope, code: &str) -> Result<String, String> {
    let tc = &mut v8::TryCatch::new(scope);
    let src = v8::String::new(tc, code).unwrap();
    let script = v8::Script::compile(tc, src, None)
        .ok_or_else(|| "compile failed".to_string())?;
    match script.run(tc) {
        Some(v) => Ok(v.to_rust_string_lossy(tc)),
        None => Err(tc
            .exception()
            .map(|e| e.to_rust_string_lossy(tc))
            .unwrap_or_else(|| "terminated".to_string())),
    }
}

fn main() {
    // 1. Initialize Goose runtime on this owner thread [M:EXPORT_CONTRACT].
    unsafe { goose_init(0, std::ptr::null_mut()) };

    // 2. Initialize real V8 platform and isolate [M:0.5.2§9.6].
    let platform = v8::new_default_platform(0, false).make_shared();
    v8::V8::initialize_platform(platform);
    v8::V8::initialize();

    {
        let isolate = &mut v8::Isolate::new(Default::default());
        let isolate_handle = isolate.thread_safe_handle();
        let handle_scope = &mut v8::HandleScope::new(isolate);
        let context = v8::Context::new(handle_scope, Default::default());
        let scope = &mut v8::ContextScope::new(handle_scope, context);
        let global = context.global(scope);
        install_bindings(scope, global);

        // --- Judge 1: Intent-driven step + JS eval + JS->Goose export call ---
        unsafe {
            hokka_doc_reset();
            let root = hokka_dom_create_element(0, 1);
            let _child = hokka_dom_create_element(root, 9);
            hokka_step_queue(ACT_RUN_SCRIPT, 42);
            assert_eq!(hokka_step(), ACT_RUN_SCRIPT, "step must return queued intent");
            assert_eq!(hokka_step_arg(), 42, "step arg must match");
        }
        let res = eval_js(scope, "1 + 2 * 20 + __hokka_node_count()").expect("eval failed");
        assert_eq!(res, "43", "JS eval + Goose export must equal 43");
        println!("[PASS] V0-1: intent-driven step, real V8 eval, and one-way JS->Goose export");

        // --- Judge 2: Nested dispatch, live listener add/remove, JS throw ---
        TRACE.with(|t| t.borrow_mut().clear());
        LISTENERS.with(|m| m.borrow_mut().clear());
        HANDLES.with(|m| m.borrow_mut().clear());
        LISTENER_IDS.with(|m| m.borrow_mut().clear());

        let (root_h, child_h) = unsafe {
            hokka_doc_reset();
            let r = hokka_dom_create_element(0, 1);
            let c = hokka_dom_create_element(r, 9);
            (r, c)
        };
        HANDLES.with(|m| {
            m.borrow_mut().insert("root".into(), root_h);
            m.borrow_mut().insert("child".into(), child_h);
        });

        let register = |h: u64, kind: u32, cap: u32, name: &str, code: &str| {
            let lid = unsafe { hokka_listener_add(h, kind, cap, 0) };
            LISTENERS.with(|m| m.borrow_mut().insert(lid, code.to_string()));
            LISTENER_IDS.with(|m| m.borrow_mut().insert(name.to_string(), lid));
        };

        // Capture on root -> nested focus dispatch + remove L3 + add L_LATE (must not run).
        register(
            root_h,
            EV_CLICK,
            1,
            "L1",
            "__hokka_trace('L1'); __hokka_remove_listener('L3'); __hokka_add_listener('child', 1, \"__hokka_trace('L_LATE')\"); __hokka_dispatch('child', 2);",
        );
        // Nested focus listener cancels default action of focus.
        register(child_h, EV_FOCUS, 0, "F1", "__hokka_trace('F1'); __hokka_cancel();");
        // Target listener throws a real JS Error; next listener must still run.
        register(child_h, EV_CLICK, 0, "L2", "__hokka_trace('L2'); throw new Error('boom');");
        // Removed by L1 before reaching target: must be skipped.
        register(child_h, EV_CLICK, 0, "L3", "__hokka_trace('L3_SKIPPED');");
        // Target listener after L2/L3: must still run after L2 threw.
        register(child_h, EV_CLICK, 0, "L4", "__hokka_trace('L4');");
        // Bubble listener on root.
        register(root_h, EV_CLICK, 0, "L5", "__hokka_trace('L5');");

        let ok = run_dispatch(scope, child_h, EV_CLICK);
        assert!(ok, "normal dispatch must succeed");
        assert_eq!(unsafe { hokka_dispatch_depth() }, 0);
        assert_eq!(unsafe { hokka_dispatch_orphans() }, 0);

        let trace = TRACE.with(|t| t.borrow().clone());
        assert_eq!(
            trace,
            vec![
                "L1",
                "F1",
                "CANCELED:2",
                "L2",
                "ERR:Error: boom",
                "L4",
                "L5",
                "DEFAULT:1"
            ],
            "unexpected dispatch trace: {trace:?}"
        );
        println!("[PASS] V0-2: nested dispatch, live remove/add, real JS throw, capture/target/bubble");

        // --- Judge 3: Real V8 TerminateExecution inside nested dispatch ---
        TRACE.with(|t| t.borrow_mut().clear());
        LISTENERS.with(|m| m.borrow_mut().clear());
        let (r2, c2) = unsafe {
            hokka_doc_reset();
            let r = hokka_dom_create_element(0, 1);
            let c = hokka_dom_create_element(r, 9);
            (r, c)
        };
        HANDLES.with(|m| {
            m.borrow_mut().insert("r2".into(), r2);
            m.borrow_mut().insert("c2".into(), c2);
        });
        let defaults_before = unsafe { hokka_dispatch_default_runs() };

        let l_outer = unsafe { hokka_listener_add(r2, EV_CLICK, 1, 0) };
        LISTENERS.with(|m| {
            m.borrow_mut()
                .insert(l_outer, "__hokka_dispatch('c2', 2);".into());
        });
        let l_spin = unsafe { hokka_listener_add(c2, EV_FOCUS, 0, 0) };
        LISTENERS.with(|m| {
            m.borrow_mut().insert(l_spin, "while (true) {}".into());
        });

        let done = Arc::new(AtomicBool::new(false));
        let done_bg = Arc::clone(&done);
        let wd = thread::spawn(move || {
            thread::sleep(Duration::from_millis(60));
            if !done_bg.load(Ordering::SeqCst) {
                isolate_handle.terminate_execution();
            }
        });

        let t0 = Instant::now();
        let completed = run_dispatch(scope, c2, EV_CLICK);
        done.store(true, Ordering::SeqCst);
        wd.join().unwrap();
        scope.cancel_terminate_execution();

        assert!(!completed, "terminated dispatch must return false");
        assert_eq!(unsafe { hokka_dispatch_depth() }, 0, "all frames must be unwound");
        assert_eq!(unsafe { hokka_dispatch_orphans() }, 0, "no orphan frames allowed");
        assert_eq!(
            unsafe { hokka_dispatch_default_runs() },
            defaults_before,
            "default action must not run on forced termination"
        );
        // Verify V8 isolate is healthy and reusable after cancel_terminate_execution.
        let post = eval_js(scope, "20 + 22").expect("post-termination eval must work");
        assert_eq!(post, "42");
        println!(
            "[PASS] V0-3: real TerminateExecution in nested dispatch ({:.1} ms, depth=0, isolate recovered)",
            t0.elapsed().as_secs_f64() * 1000.0
        );

        // --- Judge 4: Generational handles unlink vs destroy + compaction ---
        unsafe {
            hokka_doc_reset();
            let root = hokka_dom_create_element(0, 1);
            let keep = hokka_dom_create_element(root, 9);
            let drop_me = hokka_dom_create_element(root, 9);
            let tail = hokka_dom_create_element(root, 9);
            assert_eq!(hokka_dom_unlink(keep), 1);
            assert_eq!(hokka_dom_is_alive(keep), 1, "unlinked node stays alive");
            assert_eq!(hokka_dom_destroy(drop_me), 1);
            assert_eq!(hokka_dom_is_alive(drop_me), 0, "destroyed handle must be stale");
            let removed = hokka_compact();
            assert_eq!(removed, 1, "compaction must remove 1 dead slot");
            assert_eq!(hokka_dom_is_alive(keep), 1, "keep survives compaction");
            assert_eq!(hokka_dom_is_alive(tail), 1, "tail survives compaction");
            assert_eq!(hokka_dom_is_alive(drop_me), 0, "destroyed stays stale after compaction");
        }
        println!("[PASS] V0-4: generational handles unlink/destroy + compaction");

        // --- Judge 5: Memory reclamation via hokka_trim() with V8 alive ---
        let rss_start = current_rss_kib();
        unsafe {
            let n = hokka_stress_alloc(64 * 1024 * 1024);
            assert_eq!(n, 64 * 1024 * 1024);
        }
        let rss_peak = current_rss_kib();
        unsafe {
            hokka_stress_alloc(0);
            assert_eq!(hokka_trim(), 1, "hokka_trim() must succeed");
        }
        let rss_after = current_rss_kib();
        if rss_peak > 0 {
            assert!(
                rss_after + 32 * 1024 < rss_peak,
                "RSS must drop significantly after trim: start={rss_start} peak={rss_peak} after={rss_after}"
            );
        }
        println!(
            "[PASS] V0-5: memory reclamation with V8 alive (RSS KiB: start={rss_start}, peak={rss_peak}, after_trim={rss_after})"
        );
    }

    unsafe {
        v8::V8::dispose();
        goose_exit();
    }
    v8::V8::dispose_platform();
    println!("ALL V0 REAL-V8 JUDGES PASSED");
}
