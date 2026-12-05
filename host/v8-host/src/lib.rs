// ============================================================================
// host/v8-host/src/lib.rs — Integrated M3 V8 Document Runtime (Y8 compliant)
// ============================================================================
//
// WHY
//   Integrates real V8 (v8 =136.0.0) directly into Hokka's browser runtime so
//   live web pages can query and mutate Hokka's Goose Indexed DOM, dispatch
//   events, run Promises/microtasks/timers, and execute WebAssembly — while
//   keeping Goose as the single source of truth and preserving Y8 [M:Y8] [M:M3].
//
// WHAT
//   Exposes C ABI `hokka_v8_init()` and `hokka_v8_run_document_scripts()`:
//     - Per-document V8 Isolate + Context (disposed cleanly on exit)
//     - Document bindings: title, body, getElementById, querySelector, createElement
//     - Element wrappers keyed by 64-bit Goose generational handle (wrapper identity)
//     - Element APIs: tagName, textContent (get/set), getAttribute, setAttribute,
//       appendChild, remove (unlink, detached lifetime preserved), style (CSSOM),
//       addEventListener / dispatchEvent (via Goose Y8 dispatch state machine)
//     - Timers (setTimeout) and microtask checkpoints (Promise / queueMicrotask)
//     - Watchdog TerminateExecution thread enforcing `timeout_ms`
//
// WHERE
//   C CLI / macOS Hokka.app ──calls──▶ libhokka_v8.a (this file)
//                                        └──one-way──▶ hokka_* (libhokka_core.a)
//
// INVARIANTS
//   - Zero shadow DOM: every JS wrapper stores only its 64-bit Goose handle.
//   - Wrapper cache guarantees `el === el` within one document realm.
//   - Every abnormal dispatch exit calls `hokka_dispatch_abort_to(saved_depth)`.
//
// MONOGRAPH   [M:Y8] [M:M3] [M:HANDLE] [M:DISPATCH_SM] [M:0.5.2§9.2]
// ============================================================================

use std::cell::RefCell;
use std::collections::HashMap;
use std::ffi::c_int;
use std::sync::{
    atomic::{AtomicBool, Ordering},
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

    fn hokka_dom_get_by_id(id: SlU8) -> u64;
    fn hokka_dom_query_selector(sel: SlU8) -> u64;
    fn hokka_dom_create_by_name(tag: SlU8) -> u64;
    fn hokka_dom_append_child(parent_h: u64, child_h: u64) -> u32;
    fn hokka_dom_unlink(h: u64) -> u32;
    fn hokka_dom_get_text(h: u64, out_len: *mut i64) -> *const u8;
    fn hokka_dom_set_text(h: u64, txt: SlU8) -> u32;
    fn hokka_dom_get_attr(h: u64, name: SlU8, out_len: *mut i64) -> *const u8;
    fn hokka_dom_set_attr(h: u64, name: SlU8, val: SlU8) -> u32;
    fn hokka_dom_tag_name(h: u64, out_len: *mut i64) -> *const u8;

    fn hokka_listener_add(h: u64, kind: u32, capture: u32, once: u32) -> u32;
    fn hokka_dispatch_begin(target_h: u64, kind: u32) -> u32;
    fn hokka_dispatch_next(frame_id: u32) -> u32;
    fn hokka_dispatch_end(frame_id: u32) -> u32;
    fn hokka_dispatch_abort_to(saved_depth: u32);
    fn hokka_dispatch_depth() -> u32;
}

static V8_INIT: Once = Once::new();

#[no_mangle]
pub extern "C" fn hokka_v8_init() {
    V8_INIT.call_once(|| {
        let platform = v8::new_default_platform(0, false).make_shared();
        v8::V8::initialize_platform(platform);
        v8::V8::initialize();
    });
}

struct RealmState {
    wrappers: HashMap<u64, v8::Global<v8::Object>>,
    listeners: HashMap<u32, v8::Global<v8::Function>>,
    timers: Vec<v8::Global<v8::Function>>,
    event_kinds: HashMap<String, u32>,
    next_event_kind: u32,
}

impl RealmState {
    fn new() -> Self {
        Self {
            wrappers: HashMap::new(),
            listeners: HashMap::new(),
            timers: Vec::new(),
            event_kinds: HashMap::new(),
            next_event_kind: 1,
        }
    }

    fn intern_event_kind(&mut self, name: &str) -> u32 {
        if let Some(&k) = self.event_kinds.get(name) {
            return k;
        }
        let k = self.next_event_kind;
        self.next_event_kind += 1;
        self.event_kinds.insert(name.to_string(), k);
        k
    }
}

thread_local! {
    static REALM: RefCell<Option<RealmState>> = const { RefCell::new(None) };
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

fn read_handle(scope: &mut v8::HandleScope, obj: v8::Local<v8::Object>) -> u64 {
    let key = v8::String::new(scope, "__hokka_handle").unwrap();
    if let Some(val) = obj.get(scope, key.into()) {
        if let Some(bi) = val.to_big_int(scope) {
            return bi.u64_value().0;
        }
    }
    0
}

// Returns the unique JS Element wrapper for Goose generational handle `h`,
// guaranteeing DOM wrapper identity (`el === el`) within the realm [M:HANDLE] [M:M3].
fn get_or_create_wrapper<'s>(
    scope: &mut v8::HandleScope<'s>,
    h: u64,
) -> v8::Local<'s, v8::Value> {
    if h == 0 {
        return v8::null(scope).into();
    }
    let existing = REALM.with(|r| {
        r.borrow()
            .as_ref()
            .and_then(|st| st.wrappers.get(&h).cloned())
    });
    if let Some(g) = existing {
        return v8::Local::new(scope, &g).into();
    }

    let obj = v8::Object::new(scope);
    let hk = v8::String::new(scope, "__hokka_handle").unwrap();
    let hv = v8::BigInt::new_from_u64(scope, h);
    obj.set(scope, hk.into(), hv.into());

    // Bind Element methods onto the wrapper via a tiny JS prototype helper installed in globalThis.
    let helper_k = v8::String::new(scope, "__hokka_wrap_element").unwrap();
    let global = scope.get_current_context().global(scope);
    if let Some(helper_v) = global.get(scope, helper_k.into()) {
        if let Ok(helper_fn) = v8::Local::<v8::Function>::try_from(helper_v) {
            let _ = helper_fn.call(scope, global.into(), &[obj.into()]);
        }
    }

    let g = v8::Global::new(scope, obj);
    REALM.with(|r| {
        if let Some(st) = r.borrow_mut().as_mut() {
            st.wrappers.insert(h, g);
        }
    });
    obj.into()
}

// --- Native host callbacks (all one-way V8 -> Goose exports [M:Y8]) ---

fn cb_doc_title(
    scope: &mut v8::HandleScope,
    _args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let s = unsafe {
        let mut len: i64 = 0;
        let ptr = hokka_doc_title(&mut len);
        from_goose_str(ptr, len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_get_by_id(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let id = args.get(0).to_rust_string_lossy(scope);
    let h = unsafe { hokka_dom_get_by_id(to_sl(id.as_bytes())) };
    rv.set(get_or_create_wrapper(scope, h));
}

fn cb_query_selector(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let sel = args.get(0).to_rust_string_lossy(scope);
    let h = unsafe { hokka_dom_query_selector(to_sl(sel.as_bytes())) };
    rv.set(get_or_create_wrapper(scope, h));
}

fn cb_create_element(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let tag = args.get(0).to_rust_string_lossy(scope);
    let h = unsafe { hokka_dom_create_by_name(to_sl(tag.as_bytes())) };
    rv.set(get_or_create_wrapper(scope, h));
}

fn cb_el_tag_name(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let h = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    let s = unsafe {
        let mut len: i64 = 0;
        let ptr = hokka_dom_tag_name(h, &mut len);
        from_goose_str(ptr, len).to_ascii_uppercase()
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_el_get_text(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let h = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    let s = unsafe {
        let mut len: i64 = 0;
        let ptr = hokka_dom_get_text(h, &mut len);
        from_goose_str(ptr, len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_el_set_text(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    _rv: v8::ReturnValue,
) {
    let h = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    let txt = args.get(1).to_rust_string_lossy(scope);
    unsafe { hokka_dom_set_text(h, to_sl(txt.as_bytes())) };
}

fn cb_el_get_attr(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let h = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    let name = args.get(1).to_rust_string_lossy(scope);
    let s = unsafe {
        let mut len: i64 = 0;
        let ptr = hokka_dom_get_attr(h, to_sl(name.as_bytes()), &mut len);
        if len == 0 {
            return rv.set(v8::null(scope).into());
        }
        from_goose_str(ptr, len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_el_set_attr(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    _rv: v8::ReturnValue,
) {
    let h = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    let name = args.get(1).to_rust_string_lossy(scope);
    let val = args.get(2).to_rust_string_lossy(scope);
    unsafe { hokka_dom_set_attr(h, to_sl(name.as_bytes()), to_sl(val.as_bytes())) };
}

fn cb_el_append_child(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let ph = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    let child_val = args.get(1);
    if let Ok(child_obj) = v8::Local::<v8::Object>::try_from(child_val) {
        let ch = read_handle(scope, child_obj);
        unsafe { hokka_dom_append_child(ph, ch) };
        rv.set(child_val);
    }
}

fn cb_el_remove(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    _rv: v8::ReturnValue,
) {
    let h = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    unsafe { hokka_dom_unlink(h) };
}

fn cb_add_event_listener(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    _rv: v8::ReturnValue,
) {
    let h = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    let ev_name = args.get(1).to_rust_string_lossy(scope);
    if let Ok(func) = v8::Local::<v8::Function>::try_from(args.get(2)) {
        let g = v8::Global::new(scope, func);
        REALM.with(|r| {
            if let Some(st) = r.borrow_mut().as_mut() {
                let kind = st.intern_event_kind(&ev_name);
                let lid = unsafe { hokka_listener_add(h, kind, 0, 0) };
                if lid != 0 {
                    st.listeners.insert(lid, g);
                }
            }
        });
    }
}

fn cb_dispatch_event(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let h = args.get(0).to_big_int(scope).map(|b| b.u64_value().0).unwrap_or(0);
    let ev_name = args.get(1).to_rust_string_lossy(scope);
    let kind = REALM.with(|r| {
        r.borrow_mut()
            .as_mut()
            .map(|st| st.intern_event_kind(&ev_name))
            .unwrap_or(0)
    });
    if kind == 0 {
        rv.set_bool(false);
        return;
    }

    let saved_depth = unsafe { hokka_dispatch_depth() };
    let fid = unsafe { hokka_dispatch_begin(h, kind) };
    if fid == 0 {
        rv.set_bool(false);
        return;
    }

    let recv = get_or_create_wrapper(scope, h);
    loop {
        let lid = unsafe { hokka_dispatch_next(fid) };
        if lid == 0 {
            break;
        }
        let f_opt = REALM.with(|r| {
            r.borrow()
                .as_ref()
                .and_then(|st| st.listeners.get(&lid).cloned())
        });
        if let Some(fg) = f_opt {
            let tc = &mut v8::TryCatch::new(scope);
            let f = v8::Local::new(tc, &fg);
            let ev_obj = v8::Object::new(tc);
            let tk = v8::String::new(tc, "type").unwrap();
            let tv = v8::String::new(tc, &ev_name).unwrap();
            ev_obj.set(tc, tk.into(), tv.into());
            let _ = f.call(tc, recv, &[ev_obj.into()]);
            if tc.has_caught() && (tc.has_terminated() || tc.is_execution_terminating()) {
                unsafe { hokka_dispatch_abort_to(saved_depth) };
                rv.set_bool(false);
                return;
            }
        }
    }
    let ran_default = unsafe { hokka_dispatch_end(fid) };
    rv.set_bool(ran_default != 0);
}

fn cb_set_timeout(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    if let Ok(func) = v8::Local::<v8::Function>::try_from(args.get(0)) {
        let g = v8::Global::new(scope, func);
        let id = REALM.with(|r| {
            if let Some(st) = r.borrow_mut().as_mut() {
                if st.timers.len() < 128 {
                    st.timers.push(g);
                    return st.timers.len() as u32;
                }
            }
            0
        });
        rv.set_uint32(id);
    }
}

const BOOTSTRAP_JS: &str = r#"
(function(g) {
  g.__hokka_wrap_element = function(el) {
    const h = el.__hokka_handle;
    Object.defineProperty(el, 'tagName', {
      get() { return __hk_tag_name(h); },
      enumerable: true
    });
    Object.defineProperty(el, 'nodeName', {
      get() { return __hk_tag_name(h); },
      enumerable: true
    });
    Object.defineProperty(el, 'localName', {
      get() { return __hk_tag_name(h).toLowerCase(); },
      enumerable: true
    });
    Object.defineProperty(el, 'id', {
      get() { return __hk_get_attr(h, 'id') || ''; },
      set(v) { __hk_set_attr(h, 'id', String(v)); },
      enumerable: true
    });
    Object.defineProperty(el, 'nodeType', { value: 1, enumerable: true });
    Object.defineProperty(el, 'textContent', {
      get() { return __hk_get_text(h); },
      set(v) { __hk_set_text(h, String(v)); },
      enumerable: true
    });
    el.getAttribute = function(k) { return __hk_get_attr(h, String(k)); };
    el.setAttribute = function(k, v) { __hk_set_attr(h, String(k), String(v)); };
    el.hasAttribute = function(k) { return __hk_get_attr(h, String(k)) !== null; };
    el.appendChild = function(ch) { return __hk_append_child(h, ch); };
    el.remove = function() { __hk_remove(h); };
    el.addEventListener = function(type, fn) { __hk_add_listener(h, String(type), fn); };
    el.dispatchEvent = function(ev) {
      const t = (typeof ev === 'string') ? ev : (ev && ev.type ? String(ev.type) : '');
      return __hk_dispatch_event(h, t);
    };
    el.style = new Proxy({}, {
      set(_t, prop, val) {
        const cssProp = String(prop).replace(/[A-Z]/g, m => '-' + m.toLowerCase());
        const cur = __hk_get_attr(h, 'style') || '';
        const next = (cur ? cur + '; ' : '') + cssProp + ': ' + String(val);
        __hk_set_attr(h, 'style', next);
        return true;
      }
    });
    return el;
  };
  g.Event = function Event(type, init) {
    this.type = String(type);
    this.bubbles = !!(init && init.bubbles);
    this.cancelable = !!(init && init.cancelable);
    this.defaultPrevented = false;
    this.preventDefault = function() { if (this.cancelable) this.defaultPrevented = true; };
    this.stopPropagation = function() {};
  };
  g.document = {
    get title() { return __hk_doc_title(); },
    get body() { return __hk_query_selector('body'); },
    get head() { return __hk_query_selector('head'); },
    get documentElement() { return __hk_query_selector('html'); },
    getElementById(id) { return __hk_get_by_id(String(id)); },
    querySelector(sel) { return __hk_query_selector(String(sel)); },
    createElement(tag) { return __hk_create_element(String(tag)); }
  };
  g.window = g;
  g.setTimeout = function(fn, _ms) { return __hk_set_timeout(fn); };
  g.queueMicrotask = function(fn) { Promise.resolve().then(fn); };
  g.console = { log() {}, warn() {}, error() {} };
})(globalThis);
"#;

fn install_dom_bindings(scope: &mut v8::HandleScope, global: v8::Local<v8::Object>) {
    macro_rules! bind {
        ($name:expr, $cb:expr) => {{
            let k = v8::String::new(scope, $name).unwrap();
            let f = v8::Function::new(scope, $cb).unwrap();
            global.set(scope, k.into(), f.into());
        }};
    }
    bind!("__hk_doc_title", cb_doc_title);
    bind!("__hk_get_by_id", cb_get_by_id);
    bind!("__hk_query_selector", cb_query_selector);
    bind!("__hk_create_element", cb_create_element);
    bind!("__hk_tag_name", cb_el_tag_name);
    bind!("__hk_get_text", cb_el_get_text);
    bind!("__hk_set_text", cb_el_set_text);
    bind!("__hk_get_attr", cb_el_get_attr);
    bind!("__hk_set_attr", cb_el_set_attr);
    bind!("__hk_append_child", cb_el_append_child);
    bind!("__hk_remove", cb_el_remove);
    bind!("__hk_add_listener", cb_add_event_listener);
    bind!("__hk_dispatch_event", cb_dispatch_event);
    bind!("__hk_set_timeout", cb_set_timeout);

    let src = v8::String::new(scope, BOOTSTRAP_JS).unwrap();
    let script = v8::Script::compile(scope, src, None).expect("bootstrap JS compile failed");
    let _ = script.run(scope);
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
                    let ptr = hokka_script_code(i, &mut len);
                    from_goose_str(ptr, len)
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
                            err_msg = tc
                                .exception()
                                .map(|e| e.to_rust_string_lossy(tc))
                                .unwrap_or_else(|| "uncaught JS exception".into());
                            exit_code = 1;
                        }
                    }
                }
                // Per HTML spec, a normal JS exception in one <script> does not abort
                // subsequent <script> tags; only watchdog TerminateExecution (code 2) aborts.
                if exit_code == 2 {
                    break;
                }
                scope.perform_microtask_checkpoint();
            }

            // Drain scheduled setTimeout callbacks in FIFO order + microtasks after each.
            if exit_code == 0 {
                let mut cursor = 0usize;
                loop {
                    let next_fn = REALM.with(|r| {
                        r.borrow()
                            .as_ref()
                            .and_then(|st| st.timers.get(cursor).cloned())
                    });
                    let Some(fg) = next_fn else { break };
                    cursor += 1;
                    {
                        let tc = &mut v8::TryCatch::new(scope);
                        let f = v8::Local::new(tc, &fg);
                        let g = tc.get_current_context().global(tc);
                        let _ = f.call(tc, g.into(), &[]);
                        if tc.has_caught() {
                            if tc.has_terminated() || tc.is_execution_terminating() {
                                err_msg = format!("timer terminated after {limit_ms}ms timeout");
                                exit_code = 2;
                            } else {
                                err_msg = tc
                                    .exception()
                                    .map(|e| e.to_rust_string_lossy(tc))
                                    .unwrap_or_else(|| "uncaught timer exception".into());
                                exit_code = 1;
                            }
                        }
                    }
                    if exit_code != 0 {
                        break;
                    }
                    scope.perform_microtask_checkpoint();
                }
            }
        }

        done.store(true, Ordering::SeqCst);
        let _ = wd.join();
        // Drop all V8 Global handles before the Isolate drops.
        REALM.with(|r| *r.borrow_mut() = None);
    }

    // Recompute styles & layout in Goose to reflect all DOM/CSSOM mutations [M:M3].
    unsafe { hokka_recompute_and_layout(viewport_w) };

    if exit_code != 0 {
        write_err(err_buf, err_cap, &err_msg);
    }
    exit_code
}
