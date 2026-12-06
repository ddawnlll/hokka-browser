// ============================================================================
// host/v8-host/src/lib.rs — Integrated M3 V8 Document Runtime (Y8 compliant)
// ============================================================================
//
// WHY
//   Integrates real V8 (v8 =136.0.0) directly into Hokka's browser runtime so
//   live web pages can query and mutate Hokka's Goose Indexed DOM, dispatch
//   events, use WHATWG URL/URLSearchParams, run Promises/microtasks/timers,
//   and execute WebAssembly — while keeping Goose as the single source of
//   truth and preserving Y8 one-way flow [M:Y8] [M:M3].
//
// WHAT
//   Exposes C ABI `hokka_v8_init()`, `hokka_v8_set_document_url()`,
//   `hokka_v8_run_document_scripts()`, `hokka_v8_take_wpt_report()`, and
//   `hokka_whatwg_url_resolve()` (via `url_api.rs`).
//
// WHERE
//   C CLI / macOS Hokka.app ──calls──▶ libhokka_v8.a (this file)
//                                        └──one-way──▶ hokka_* (libhokka_core.a)
//
// INVARIANTS
//   - Zero shadow DOM: every JS node wrapper holds only its 64-bit Goose handle.
//   - Wrapper identity (`a === b`) is guaranteed per realm via handle Map.
//   - Watchdog TerminateExecution guarantees runaway scripts cannot hang host.
//
// MONOGRAPH   [M:Y8] [M:M3] [M:HANDLE] [M:DISPATCH_SM] [M:0.5.2§9.2]
// ============================================================================

mod url_api;

use std::cell::RefCell;
use std::ffi::c_int;
use std::sync::{
    atomic::{AtomicBool, AtomicU64, Ordering},
    Arc, Once,
};
use std::thread;
use std::time::Duration;

#[repr(C)]
#[derive(Copy, Clone)]
pub struct SlU8 {
    pub data: *const u8,
    pub len: i64,
}

extern "C" {
    fn hokka_doc_title(out_len: *mut i64) -> *const u8;
    fn hokka_script_count() -> u32;
    fn hokka_script_code(idx: u32, out_len: *mut i64) -> *const u8;
    fn hokka_recompute_and_layout(viewport_w: f32) -> u32;

    fn hokka_dom_doc_root() -> u64;
    fn hokka_dom_create_node(kind: u32, name: SlU8, data: SlU8) -> u64;
    fn hokka_dom_node_info(h: u64, op: u32) -> u64;
    fn hokka_dom_tree_op(op: u32, parent_h: u64, child_h: u64, ref_h: u64) -> u32;
    fn hokka_dom_find_by_id_in(root_h: u64, id: SlU8) -> u64;
    fn hokka_dom_get_text(h: u64, out_len: *mut i64) -> *const u8;
    fn hokka_dom_set_text(h: u64, txt: SlU8) -> u32;
    fn hokka_dom_get_attr(h: u64, name: SlU8, out_len: *mut i64) -> *const u8;
    fn hokka_dom_set_attr(h: u64, name: SlU8, val: SlU8) -> u32;
    fn hokka_dom_attr_mut(op: u32, h: u64, name: SlU8) -> u32;
    fn hokka_dom_attr_at(op: u32, h: u64, idx: u32, out_len: *mut i64) -> *const u8;
    fn hokka_dom_data_op(op: u32, h: u64, data: SlU8, out_len: *mut i64) -> *const u8;
    fn hokka_dom_tag_name(h: u64, out_len: *mut i64) -> *const u8;
    fn hokka_dom_is_alive(h: u64) -> u32;
    fn hokka_dom_destroy(h: u64) -> u32;
}

static V8_INIT: Once = Once::new();
static DOC_EPOCH: AtomicU64 = AtomicU64::new(1);

// Returns the current monotonic document navigation epoch [M:0.5.2§6.1].
#[no_mangle]
pub extern "C" fn hokka_v8_doc_epoch() -> u64 {
    DOC_EPOCH.load(Ordering::SeqCst)
}

#[no_mangle]
pub extern "C" fn hokka_v8_init() {
    V8_INIT.call_once(|| {
        let platform = v8::new_default_platform(0, false).make_shared();
        v8::V8::initialize_platform(platform);
        v8::V8::initialize();
    });
}

struct TimerEntry {
    id: u32,
    delay_ms: u32,
    func: v8::Global<v8::Function>,
    args: Vec<v8::Global<v8::Value>>,
    cancelled: bool,
    fired: bool,
}

struct RealmState {
    timers: Vec<TimerEntry>,
    next_timer_id: u32,
}

impl RealmState {
    fn new() -> Self {
        Self {
            timers: Vec::new(),
            next_timer_id: 1,
        }
    }
}

thread_local! {
    static REALM: RefCell<Option<RealmState>> = const { RefCell::new(None) };
    static DOC_URL: RefCell<String> = const { RefCell::new(String::new()) };
    static LAST_WPT_REPORT: RefCell<String> = const { RefCell::new(String::new()) };
}

#[no_mangle]
pub extern "C" fn hokka_v8_set_document_url(url: *const u8, url_len: usize) {
    let s = if url.is_null() || url_len == 0 {
        String::new()
    } else {
        let slice = unsafe { std::slice::from_raw_parts(url, url_len) };
        String::from_utf8_lossy(slice).into_owned()
    };
    DOC_URL.with(|u| *u.borrow_mut() = s);
    DOC_EPOCH.fetch_add(1, Ordering::SeqCst);
}

#[no_mangle]
pub extern "C" fn hokka_v8_take_wpt_report(out_buf: *mut i8, out_cap: usize) -> usize {
    if out_buf.is_null() || out_cap == 0 {
        return 0;
    }
    LAST_WPT_REPORT.with(|rep| {
        let s = std::mem::take(&mut *rep.borrow_mut());
        if s.is_empty() {
            return 0;
        }
        let bytes = s.as_bytes();
        let n = bytes.len().min(out_cap - 1);
        unsafe {
            std::ptr::copy_nonoverlapping(bytes.as_ptr() as *const i8, out_buf, n);
            *out_buf.add(n) = 0;
        }
        n
    })
}

fn to_sl(s: &[u8]) -> SlU8 {
    SlU8 {
        data: s.as_ptr(),
        len: s.len() as i64,
    }
}

unsafe fn from_goose_str(ptr: *const u8, len: i64) -> String {
    if ptr.is_null() || len <= 0 {
        return String::new();
    }
    let slice = std::slice::from_raw_parts(ptr, len as usize);
    String::from_utf8_lossy(slice).into_owned()
}

fn arg_u64(scope: &mut v8::HandleScope, val: v8::Local<v8::Value>) -> u64 {
    val.to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0)
}

// --- Native host callbacks (all one-way V8 -> Goose exports [M:Y8]) ---

fn cb_doc_title(scope: &mut v8::HandleScope, _a: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let s = unsafe {
        let mut len: i64 = 0;
        from_goose_str(hokka_doc_title(&mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_doc_url(scope: &mut v8::HandleScope, _a: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let u = DOC_URL.with(|d| d.borrow().clone());
    rv.set(v8::String::new(scope, &u).unwrap().into());
}

fn cb_wpt_report(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let payload = args.get(0).to_rust_string_lossy(scope);
    LAST_WPT_REPORT.with(|rep| *rep.borrow_mut() = payload);
}

fn cb_doc_root(scope: &mut v8::HandleScope, _a: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = unsafe { hokka_dom_doc_root() };
    rv.set(v8::BigInt::new_from_u64(scope, h).into());
}

fn cb_create_node(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let kind = args.get(0).uint32_value(scope).unwrap_or(0);
    let name = args.get(1).to_rust_string_lossy(scope);
    let data = args.get(2).to_rust_string_lossy(scope);
    let h = unsafe { hokka_dom_create_node(kind, to_sl(name.as_bytes()), to_sl(data.as_bytes())) };
    rv.set(v8::BigInt::new_from_u64(scope, h).into());
}

fn cb_node_info(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let op = args.get(1).uint32_value(scope).unwrap_or(0);
    let res = unsafe { hokka_dom_node_info(h, op) };
    rv.set(v8::BigInt::new_from_u64(scope, res).into());
}

fn cb_tree_op(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let op = args.get(0).uint32_value(scope).unwrap_or(0);
    let ph = arg_u64(scope, args.get(1));
    let ch = arg_u64(scope, args.get(2));
    let rh = arg_u64(scope, args.get(3));
    let res = unsafe { hokka_dom_tree_op(op, ph, ch, rh) };
    rv.set_uint32(res);
}

fn cb_find_by_id_in(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let rh = arg_u64(scope, args.get(0));
    let id = args.get(1).to_rust_string_lossy(scope);
    let h = unsafe { hokka_dom_find_by_id_in(rh, to_sl(id.as_bytes())) };
    rv.set(v8::BigInt::new_from_u64(scope, h).into());
}

fn cb_tag_name(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let s = unsafe {
        let mut len: i64 = 0;
        from_goose_str(hokka_dom_tag_name(h, &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_get_text(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let s = unsafe {
        let mut len: i64 = 0;
        from_goose_str(hokka_dom_get_text(h, &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_set_text(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let txt = args.get(1).to_rust_string_lossy(scope);
    unsafe { hokka_dom_set_text(h, to_sl(txt.as_bytes())) };
}

fn cb_get_attr(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let name = args.get(1).to_rust_string_lossy(scope);
    let s = unsafe {
        let mut len: i64 = 0;
        from_goose_str(hokka_dom_get_attr(h, to_sl(name.as_bytes()), &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_set_attr(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let name = args.get(1).to_rust_string_lossy(scope);
    let val = args.get(2).to_rust_string_lossy(scope);
    unsafe { hokka_dom_set_attr(h, to_sl(name.as_bytes()), to_sl(val.as_bytes())) };
}

fn cb_attr_mut(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let op = args.get(0).uint32_value(scope).unwrap_or(0);
    let h = arg_u64(scope, args.get(1));
    let name = args.get(2).to_rust_string_lossy(scope);
    let res = unsafe { hokka_dom_attr_mut(op, h, to_sl(name.as_bytes())) };
    rv.set_uint32(res);
}

fn cb_attr_at(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let op = args.get(0).uint32_value(scope).unwrap_or(0);
    let h = arg_u64(scope, args.get(1));
    let idx = args.get(2).uint32_value(scope).unwrap_or(0);
    let s = unsafe {
        let mut len: i64 = 0;
        from_goose_str(hokka_dom_attr_at(op, h, idx, &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_data_op(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let op = args.get(0).uint32_value(scope).unwrap_or(0);
    let h = arg_u64(scope, args.get(1));
    let data = args.get(2).to_rust_string_lossy(scope);
    let s = unsafe {
        let mut len: i64 = 0;
        from_goose_str(hokka_dom_data_op(op, h, to_sl(data.as_bytes()), &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_is_alive(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    rv.set_uint32(unsafe { hokka_dom_is_alive(h) });
}

fn cb_destroy_node(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    rv.set_uint32(unsafe { hokka_dom_destroy(h) });
}

fn cb_set_timeout(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    if let Ok(func) = v8::Local::<v8::Function>::try_from(args.get(0)) {
        let delay_ms = args.get(1).uint32_value(scope).unwrap_or(0);
        let g = v8::Global::new(scope, func);
        let mut extra_args = Vec::new();
        for i in 2..args.length() {
            extra_args.push(v8::Global::new(scope, args.get(i)));
        }
        let id = REALM.with(|r| {
            if let Some(st) = r.borrow_mut().as_mut() {
                if st.timers.len() < 4096 {
                    let id = st.next_timer_id;
                    st.next_timer_id += 1;
                    st.timers.push(TimerEntry {
                        id,
                        delay_ms,
                        func: g,
                        args: extra_args,
                        cancelled: false,
                        fired: false,
                    });
                    return id;
                }
            }
            0
        });
        rv.set_uint32(id);
    }
}

fn cb_clear_timeout(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let id = args.get(0).uint32_value(scope).unwrap_or(0);
    if id == 0 {
        return;
    }
    REALM.with(|r| {
        if let Some(st) = r.borrow_mut().as_mut() {
            for t in &mut st.timers {
                if t.id == id {
                    t.cancelled = true;
                }
            }
        }
    });
}

const DOM_API_JS: &str = include_str!("dom_api.js");

fn install_dom_bindings(scope: &mut v8::HandleScope, global: v8::Local<v8::Object>) {
    macro_rules! bind {
        ($name:expr, $cb:expr) => {{
            let k = v8::String::new(scope, $name).unwrap();
            let f = v8::Function::new(scope, $cb).unwrap();
            global.set(scope, k.into(), f.into());
        }};
    }
    bind!("__hk_doc_title", cb_doc_title);
    bind!("__hk_doc_url", cb_doc_url);
    bind!("__hk_wpt_report", cb_wpt_report);
    bind!("__hk_doc_root", cb_doc_root);
    bind!("__hk_create_node", cb_create_node);
    bind!("__hk_node_info", cb_node_info);
    bind!("__hk_tree_op", cb_tree_op);
    bind!("__hk_find_by_id_in", cb_find_by_id_in);
    bind!("__hk_tag_name", cb_tag_name);
    bind!("__hk_get_text", cb_get_text);
    bind!("__hk_set_text", cb_set_text);
    bind!("__hk_get_attr", cb_get_attr);
    bind!("__hk_set_attr", cb_set_attr);
    bind!("__hk_attr_mut", cb_attr_mut);
    bind!("__hk_attr_at", cb_attr_at);
    bind!("__hk_data_op", cb_data_op);
    bind!("__hk_is_alive", cb_is_alive);
    bind!("__hk_destroy_node", cb_destroy_node);
    bind!("__hk_set_timeout", cb_set_timeout);
    bind!("__hk_clear_timeout", cb_clear_timeout);

    let src = v8::String::new(scope, DOM_API_JS).unwrap();
    let script = v8::Script::compile(scope, src, None).expect("dom_api.js compile failed");
    let _ = script.run(scope);

    url_api::install_url_bindings(scope, global);

    let init_loc = v8::String::new(scope, "__hokka_init_location()").unwrap();
    if let Some(s) = v8::Script::compile(scope, init_loc, None) {
        let _ = s.run(scope);
    }
}

fn write_err(err_buf: *mut i8, err_cap: usize, msg: &str) {
    if err_buf.is_null() || err_cap == 0 {
        return;
    }
    let bytes = msg.as_bytes();
    let n = bytes.len().min(err_cap - 1);
    unsafe {
        std::ptr::copy_nonoverlapping(bytes.as_ptr() as *const i8, err_buf, n);
        *err_buf.add(n) = 0;
    }
}

#[no_mangle]
pub extern "C" fn hokka_v8_run_document_scripts(
    viewport_w: f32,
    timeout_ms: u32,
    err_buf: *mut i8,
    err_cap: usize,
) -> c_int {
    let script_count = unsafe { hokka_script_count() };
    if script_count == 0 {
        return 0;
    }

    hokka_v8_init();
    LAST_WPT_REPORT.with(|rep| rep.borrow_mut().clear());
    REALM.with(|r| *r.borrow_mut() = Some(RealmState::new()));

    let mut exit_code: c_int = 0;
    let mut err_msg = String::new();

    {
        let isolate = &mut v8::Isolate::new(Default::default());
        let iso_handle = isolate.thread_safe_handle();
        let done = Arc::new(AtomicBool::new(false));
        let done_bg = Arc::clone(&done);
        let limit_ms = if timeout_ms > 0 { timeout_ms } else { 500 };

        let wd = thread::spawn(move || {
            let mut waited = 0u32;
            while waited < limit_ms {
                if done_bg.load(Ordering::SeqCst) {
                    return;
                }
                thread::sleep(Duration::from_millis(10));
                waited += 10;
            }
            if !done_bg.load(Ordering::SeqCst) {
                iso_handle.terminate_execution();
            }
        });

        {
            let hs = &mut v8::HandleScope::new(isolate);
            let ctx = v8::Context::new(hs, Default::default());
            let scope = &mut v8::ContextScope::new(hs, ctx);
            let global = ctx.global(scope);
            install_dom_bindings(scope, global);

            for i in 0..script_count {
                let code = unsafe {
                    let mut len: i64 = 0;
                    from_goose_str(hokka_script_code(i, &mut len), len)
                };
                if code.trim().is_empty() {
                    continue;
                }
                {
                    let tc = &mut v8::TryCatch::new(scope);
                    let src = v8::String::new(tc, &code).unwrap();
                    if let Some(script) = v8::Script::compile(tc, src, None) {
                        let _ = script.run(tc);
                    }
                    if tc.has_caught() {
                        if tc.has_terminated() || tc.is_execution_terminating() {
                            err_msg = format!("script terminated after {limit_ms}ms timeout");
                            exit_code = 2;
                        } else {
                            let exc = tc.exception();
                            let msg = exc
                                .map(|e| e.to_rust_string_lossy(tc))
                                .unwrap_or_else(|| "uncaught JS exception".into());
                            if exit_code == 0 {
                                err_msg = msg.clone();
                                exit_code = 1;
                            }
                            // Dispatch window 'error' event per HTML spec so testharness.js records harness error.
                            if let Some(e_val) = exc {
                                let rk = v8::String::new(tc, "__hokka_report_error").unwrap();
                                let g = tc.get_current_context().global(tc);
                                if let Some(rv_fn) = g.get(tc, rk.into()) {
                                    if let Ok(f) = v8::Local::<v8::Function>::try_from(rv_fn) {
                                        let _ = f.call(tc, g.into(), &[e_val]);
                                    }
                                }
                            }
                        }
                    }
                }
                if exit_code == 2 {
                    break;
                }
                scope.perform_microtask_checkpoint();
            }

            // Fire DOMContentLoaded + load lifecycle events so testharness.js completes.
            if exit_code != 2 {
                {
                    let tc = &mut v8::TryCatch::new(scope);
                    let fk = v8::String::new(tc, "__hokka_fire_load").unwrap();
                    let g = tc.get_current_context().global(tc);
                    if let Some(fv) = g.get(tc, fk.into()) {
                        if let Ok(f) = v8::Local::<v8::Function>::try_from(fv) {
                            let _ = f.call(tc, g.into(), &[]);
                        }
                    }
                    if tc.has_caught() && exit_code == 0 {
                        err_msg = tc
                            .exception()
                            .map(|e| e.to_rust_string_lossy(tc))
                            .unwrap_or_else(|| "uncaught load event exception".into());
                        exit_code = 1;
                    }
                }
                scope.perform_microtask_checkpoint();
            }

            // Drain scheduled setTimeout callbacks in ascending delay_ms order + microtasks.
            if exit_code != 2 {
                loop {
                    let report_ready = LAST_WPT_REPORT.with(|r| !r.borrow().is_empty());
                    let next_entry = REALM.with(|r| {
                        let mut b = r.borrow_mut();
                        let st = b.as_mut()?;
                        // Pick the pending, non-cancelled timer with the smallest delay_ms.
                        let mut best_idx: Option<usize> = None;
                        let mut best_delay = u32::MAX;
                        for (idx, e) in st.timers.iter().enumerate() {
                            if e.cancelled || e.fired {
                                continue;
                            }
                            if report_ready && e.delay_ms >= 2000 {
                                continue;
                            }
                            if e.delay_ms < best_delay {
                                best_delay = e.delay_ms;
                                best_idx = Some(idx);
                            }
                        }
                        let idx = best_idx?;
                        st.timers[idx].fired = true;
                        Some((st.timers[idx].func.clone(), st.timers[idx].args.clone()))
                    });
                    let Some((fg, ags)) = next_entry else { break };
                    {
                        let tc = &mut v8::TryCatch::new(scope);
                        let f = v8::Local::new(tc, &fg);
                        let g = tc.get_current_context().global(tc);
                        let call_args: Vec<v8::Local<v8::Value>> =
                            ags.iter().map(|a| v8::Local::new(tc, a)).collect();
                        let _ = f.call(tc, g.into(), &call_args);
                        if tc.has_caught() {
                            if tc.has_terminated() || tc.is_execution_terminating() {
                                err_msg = format!("timer terminated after {limit_ms}ms timeout");
                                exit_code = 2;
                            } else if exit_code == 0 {
                                err_msg = tc
                                    .exception()
                                    .map(|e| e.to_rust_string_lossy(tc))
                                    .unwrap_or_else(|| "uncaught timer exception".into());
                                exit_code = 1;
                            }
                        }
                    }
                    if exit_code == 2 {
                        break;
                    }
                    scope.perform_microtask_checkpoint();
                }
            }
        }

        done.store(true, Ordering::SeqCst);
        let _ = wd.join();
        REALM.with(|r| *r.borrow_mut() = None);
    }

    unsafe { hokka_recompute_and_layout(viewport_w) };

    if exit_code != 0 {
        write_err(err_buf, err_cap, &err_msg);
    }
    exit_code
}
