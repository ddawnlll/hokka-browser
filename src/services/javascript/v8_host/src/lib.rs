// ============================================================================
// src/services/javascript/v8_host/src/lib.rs — Integrated M3 V8 Document Runtime (Y8 compliant)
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
//   `hokka_v8_run_document_scripts()`, `hokka_v8_take_wpt_report()`,
//   `hokka_whatwg_url_resolve()` (via `url_api.rs`), and Y8-compliant DevTools
//   exports (`hokka_v8_console_json`, `hokka_v8_console_clear`,
//   `hokka_v8_eval_console`, `hokka_v8_heap_stats`,
//   `hokka_v8_low_memory_notification`, `hokka_v8_storage_json`).
//
// WHERE
//   C CLI / macOS Hokka.app / Windows Hokka.exe
//     ──calls──▶ libhokka_v8.a / hokka_v8.lib (this file)
//                  ├──calls──▶ hk_js_* (host/js_prims.c: DOM primitives,
//                  │            CORS/origin, module specifiers, broker call)
//                  └──one-way──▶ hokka_* (libhokka_core.a / hokka_core.lib)
//
// INVARIANTS
//   - Zero shadow DOM: every JS node wrapper holds only its 64-bit Goose handle.
//   - Wrapper identity (`a === b`) is guaranteed per realm via handle Map.
//   - Watchdog TerminateExecution guarantees runaway scripts cannot hang host.
//   - ActiveVm is always stored exited when idle in TLS and entered only for
//     bounded execution/inspection calls on the owner thread.
//   - Engine-neutral logic (the `__hk_*` primitive bodies, #19 CORS/origin
//     policy, module-specifier resolution) lives in host/js_prims.c; this
//     file only converts V8 values and holds V8-bound state [M:JS_ABI].
//
// MONOGRAPH   [M:Y8] [M:M3] [M:HANDLE] [M:DISPATCH_SM] [M:0.5.2§6.1] [M:0.5.2§6.3] [M:0.5.2§6.4] [M:0.5.2§9.2] [M:JS_ABI]
// ============================================================================

mod url_api;

use std::cell::RefCell;
use std::collections::{HashMap, HashSet};
use std::ffi::{c_char, c_int, CStr};
use std::sync::{
    atomic::{AtomicBool, AtomicU64, Ordering},
    Arc, Mutex, Once, OnceLock,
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
    fn hokka_script_count() -> u32;
    fn hokka_script_is_module(idx: u32) -> u32;
    fn hokka_script_src(idx: u32, out_len: *mut i64) -> *const u8;
    fn hokka_script_code(idx: u32, out_len: *mut i64) -> *const u8;
    fn hokka_recompute_and_layout(viewport_w: f32) -> u32;
    fn hokka_doc_encoding() -> i32;
}

// Engine-neutral primitives and #19 security policy, shared C in
// host/js_prims.c [M:JS_ABI]. This adapter only converts V8 values.
const HK_JS_OK: i32 = 0;
const HK_JS_LEVEL_WARN: u32 = 1;
const HK_JS_LEVEL_ERROR: u32 = 2;

extern "C" {
    fn hk_js_status_text(status: i32) -> *const c_char;

    fn hk_js_doc_root() -> u64;
    fn hk_js_create_node(kind: u32, name: *const u8, name_len: u64, data: *const u8, data_len: u64) -> u64;
    fn hk_js_node_info(h: u64, op: u32) -> u64;
    fn hk_js_tree_op(op: u32, parent_h: u64, child_h: u64, ref_h: u64) -> u32;
    fn hk_js_find_by_id_in(root_h: u64, id: *const u8, id_len: u64) -> u64;
    fn hk_js_doc_title(out_len: *mut u64) -> *const u8;
    fn hk_js_tag_name(h: u64, out_len: *mut u64) -> *const u8;
    fn hk_js_get_text(h: u64, out_len: *mut u64) -> *const u8;
    fn hk_js_set_text(h: u64, txt: *const u8, txt_len: u64) -> u32;
    fn hk_js_get_attr(h: u64, name: *const u8, name_len: u64, out_len: *mut u64) -> *const u8;
    fn hk_js_set_attr(h: u64, name: *const u8, name_len: u64, val: *const u8, val_len: u64) -> u32;
    fn hk_js_attr_mut(op: u32, h: u64, name: *const u8, name_len: u64) -> u32;
    fn hk_js_attr_at(op: u32, h: u64, idx: u32, out_len: *mut u64) -> *const u8;
    fn hk_js_data_op(op: u32, h: u64, data: *const u8, data_len: u64, out_len: *mut u64) -> *const u8;
    fn hk_js_is_alive(h: u64) -> u32;
    fn hk_js_destroy_node(h: u64) -> u32;
    fn hk_js_recompute_layout(viewport_w: f32) -> u32;

    fn hk_js_timer_admit(queued: u64, next_id: *mut u32, out_id: *mut u32) -> u32;
    fn hk_js_console_level(raw: *const u8, raw_len: u64) -> u32;
    fn hk_js_epoch_stale(realm_epoch: u64, current_epoch: u64) -> u32;

    fn hk_js_resolve_fetch_url(raw: *const u8, raw_len: u64, doc_url: *const u8, doc_len: u64,
                               out: *mut u8, cap: u64, out_len: *mut u64) -> i32;
    fn hk_js_resolve_module_specifier(spec: *const u8, spec_len: u64, referrer: *const u8, ref_len: u64,
                                      out: *mut u8, cap: u64, out_len: *mut u64) -> i32;
    fn hk_js_check_cors(doc_url: *const u8, doc_len: u64, req_url: *const u8, req_len: u64,
                        resp_headers: *const u8, hdr_len: u64,
                        out: *mut u8, cap: u64, out_len: *mut u64) -> i32;
    fn hk_js_is_js_mime(content_type: *const u8, ct_len: u64, url: *const u8, url_len: u64) -> u32;
    fn hk_js_encode_query(input: *const u8, input_len: u64, enc: i32,
                          out: *mut u8, cap: u64, out_len: *mut u64) -> i32;
    fn hk_js_broker_fetch(fetch_fn: Option<HokkaV8FetchFn>, doc_url: *const u8, doc_len: u64,
                          method: *const u8, method_len: u64, url: *const u8, url_len: u64,
                          req_headers: *const u8, hdr_len: u64, body: *const u8, body_len: u64,
                          redirect_mode: i32, out: *mut HokkaV8FetchResp) -> i32;
}

// Calls a js_prims text function with a growing caller-owned buffer and
// returns (status, text). The C functions are pure, so a retry is safe.
fn prim_text_call(mut f: impl FnMut(*mut u8, u64, *mut u64) -> i32) -> (i32, String) {
    let mut buf = vec![0u8; 512];
    loop {
        let mut need: u64 = 0;
        let st = f(buf.as_mut_ptr(), buf.len() as u64, &mut need);
        if need as usize <= buf.len() {
            buf.truncate(need as usize);
            return (st, String::from_utf8_lossy(&buf).into_owned());
        }
        buf.resize(need as usize, 0);
    }
}

// Copies a js_prims text result (Goose-owned bytes) into a String.
unsafe fn prim_str(ptr: *const u8, len: u64) -> String {
    if ptr.is_null() || len == 0 {
        return String::new();
    }
    String::from_utf8_lossy(std::slice::from_raw_parts(ptr, len as usize)).into_owned()
}

// Fixed js_prims status message as a String.
fn prim_status_text(status: i32) -> String {
    unsafe { CStr::from_ptr(hk_js_status_text(status)).to_string_lossy().into_owned() }
}

static V8_INIT: Once = Once::new();
static V8_PLATFORM: OnceLock<v8::SharedRef<v8::Platform>> = OnceLock::new();
static DOC_EPOCH: AtomicU64 = AtomicU64::new(1);

#[repr(C)]
pub struct HokkaV8FetchResp {
    pub ok: i32,
    pub status_code: i32,
    pub body: *mut u8,
    pub body_len: usize,
    pub final_url: *mut c_char,
    pub content_type: *mut c_char,
    pub resp_headers: *mut c_char,
    pub error: [c_char; 256],
}

pub type HokkaV8FetchFn = extern "C" fn(
    method: *const c_char,
    url: *const c_char,
    req_headers: *const c_char,
    body: *const u8,
    body_len: usize,
    redirect_mode: i32,
    out_resp: *mut HokkaV8FetchResp,
);

pub type HokkaV8FetchFreeFn = extern "C" fn(resp: *mut HokkaV8FetchResp);

static FETCH_CB: Mutex<Option<(HokkaV8FetchFn, HokkaV8FetchFreeFn)>> = Mutex::new(None);

#[no_mangle]
pub extern "C" fn hokka_v8_set_fetch_callback(
    fetch_fn: Option<HokkaV8FetchFn>,
    free_fn: Option<HokkaV8FetchFreeFn>,
) {
    if let Ok(mut guard) = FETCH_CB.lock() {
        *guard = match (fetch_fn, free_fn) {
            (Some(f), Some(fr)) => Some((f, fr)),
            _ => None,
        };
    }
}

struct BrokerResponse {
    ok: bool,
    status: i32,
    body: Vec<u8>,
    final_url: String,
    content_type: String,
    resp_headers: String,
    error: String,
}

// Checks same-origin / CORS and blocks remote http(s) -> file:// transitions
// via the shared C policy (#19) [M:M2] [M:M3] [M:JS_ABI].
fn check_cors_and_origin(doc_url: &str, req_url: &str, resp_headers: &str) -> Result<(), String> {
    let (st, msg) = prim_text_call(|out, cap, need| unsafe {
        hk_js_check_cors(
            doc_url.as_ptr(), doc_url.len() as u64,
            req_url.as_ptr(), req_url.len() as u64,
            resp_headers.as_ptr(), resp_headers.len() as u64,
            out, cap, need,
        )
    });
    if st == HK_JS_OK { Ok(()) } else { Err(msg) }
}

// NUL-terminated copy of `s` for js_prims slices the broker reads as C strings.
fn nul_terminated(s: &str) -> Vec<u8> {
    let mut v = Vec::with_capacity(s.len() + 1);
    v.extend_from_slice(s.as_bytes());
    v.push(0);
    v
}

// Fetches through the registered host broker; argument policy lives in
// js_prims.c (hk_js_broker_fetch). This side only copies the response.
fn broker_fetch(
    method: &str,
    url: &str,
    req_headers: &str,
    body: &[u8],
    redirect_mode: i32,
) -> BrokerResponse {
    let doc_url = DOC_URL.with(|u| u.borrow().clone());
    let cb = FETCH_CB.lock().ok().and_then(|g| *g);
    let (c_method, c_url, c_hdrs) = (nul_terminated(method), nul_terminated(url), nul_terminated(req_headers));
    let mut raw = HokkaV8FetchResp {
        ok: 0,
        status_code: 0,
        body: std::ptr::null_mut(),
        body_len: 0,
        final_url: std::ptr::null_mut(),
        content_type: std::ptr::null_mut(),
        resp_headers: std::ptr::null_mut(),
        error: [0; 256],
    };
    let st = unsafe {
        hk_js_broker_fetch(
            cb.map(|(f, _)| f),
            doc_url.as_ptr(), doc_url.len() as u64,
            c_method.as_ptr(), method.len() as u64,
            c_url.as_ptr(), url.len() as u64,
            c_hdrs.as_ptr(), req_headers.len() as u64,
            body.as_ptr(), body.len() as u64,
            redirect_mode,
            &mut raw,
        )
    };
    let Some((_, free_fn)) = cb.filter(|_| st == HK_JS_OK) else {
        return BrokerResponse {
            ok: false,
            status: 0,
            body: Vec::new(),
            final_url: url.to_string(),
            content_type: String::new(),
            resp_headers: String::new(),
            error: prim_status_text(st),
        };
    };
    let out = unsafe {
        let body_vec = if !raw.body.is_null() && raw.body_len > 0 {
            std::slice::from_raw_parts(raw.body, raw.body_len).to_vec()
        } else {
            Vec::new()
        };
        let final_url = if !raw.final_url.is_null() {
            CStr::from_ptr(raw.final_url).to_string_lossy().into_owned()
        } else {
            url.to_string()
        };
        let content_type = if !raw.content_type.is_null() {
            CStr::from_ptr(raw.content_type).to_string_lossy().into_owned()
        } else {
            String::new()
        };
        let resp_headers = if !raw.resp_headers.is_null() {
            CStr::from_ptr(raw.resp_headers).to_string_lossy().into_owned()
        } else {
            String::new()
        };
        let error = CStr::from_ptr(raw.error.as_ptr()).to_string_lossy().into_owned();
        BrokerResponse {
            ok: raw.ok != 0,
            status: raw.status_code,
            body: body_vec,
            final_url,
            content_type,
            resp_headers,
            error,
        }
    };
    free_fn(&mut raw);
    out
}

// Returns the current monotonic document navigation epoch [M:0.5.2§6.1].
#[no_mangle]
pub extern "C" fn hokka_v8_doc_epoch() -> u64 {
    DOC_EPOCH.load(Ordering::SeqCst)
}

// Advances the navigation epoch immediately on navigation/stop [M:0.5.2§6.1].
#[no_mangle]
pub extern "C" fn hokka_v8_bump_doc_epoch() -> u64 {
    drop_active_vm();
    DOC_EPOCH.fetch_add(1, Ordering::SeqCst) + 1
}

#[no_mangle]
pub extern "C" fn hokka_v8_init() {
    V8_INIT.call_once(|| {
        let platform = v8::new_default_platform(0, false).make_shared();
        let _ = V8_PLATFORM.set(platform.clone());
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
    viewport_w: f32,
    doc_epoch: u64,
    module_cache: HashMap<String, v8::Global<v8::Module>>,
    module_urls: HashMap<i32, String>, // identity_hash -> canonical URL
}

impl RealmState {
    fn new(viewport_w: f32, doc_epoch: u64) -> Self {
        Self {
            timers: Vec::new(),
            next_timer_id: 1,
            viewport_w,
            doc_epoch,
            module_cache: HashMap::new(),
            module_urls: HashMap::new(),
        }
    }
}

#[repr(C)]
#[derive(Copy, Clone, Default, Debug, PartialEq, Eq)]
pub struct HokkaV8HeapStats {
    pub total_heap_bytes: u64,
    pub used_heap_bytes: u64,
    pub heap_limit_bytes: u64,
    pub external_memory_bytes: u64,
    pub malloced_bytes: u64,
    pub peak_malloced_bytes: u64,
}

#[derive(Clone, Debug)]
struct ConsoleEntry {
    level: String,
    message: String,
    source: String,
    line: u32,
    col: u32,
    null_origin_expr: String,
    stack: String,
}

#[derive(Clone, Debug)]
struct NullOrigin {
    expr: String,
    source: String,
    line: u32,
}

struct ActiveVm {
    isolate: v8::OwnedIsolate,
    context: Option<v8::Global<v8::Context>>,
    viewport_w: f32,
}

impl ActiveVm {
    // Executes `f` with `self.isolate` temporarily entered and guaranteed exited on return.
    fn with_entered<R>(
        &mut self,
        f: impl FnOnce(&mut v8::OwnedIsolate, &v8::Global<v8::Context>, f32) -> R,
    ) -> R {
        struct ExitGuard(*mut v8::OwnedIsolate);
        impl Drop for ExitGuard {
            fn drop(&mut self) {
                unsafe { (*self.0).exit() };
            }
        }
        unsafe { self.isolate.enter() };
        let _guard = ExitGuard(&mut self.isolate as *mut v8::OwnedIsolate);
        let ctx = self.context.as_ref().expect("ActiveVm missing context");
        f(&mut self.isolate, ctx, self.viewport_w)
    }
}

impl Drop for ActiveVm {
    fn drop(&mut self) {
        // OwnedIsolate::drop asserts GetCurrent() == self and calls exit() + dispose().
        unsafe { self.isolate.enter() };
        self.context.take();
    }
}

thread_local! {
    static REALM: RefCell<Option<RealmState>> = const { RefCell::new(None) };
    static DOC_URL: RefCell<String> = const { RefCell::new(String::new()) };
    static LAST_WPT_REPORT: RefCell<String> = const { RefCell::new(String::new()) };
    static CONSOLE_LOGS: RefCell<Vec<ConsoleEntry>> = const { RefCell::new(Vec::new()) };
    static NULL_ORIGINS: RefCell<Vec<NullOrigin>> = const { RefCell::new(Vec::new()) };
    static LAST_HEAP_STATS: RefCell<HokkaV8HeapStats> = RefCell::new(HokkaV8HeapStats::default());
    static LAST_STORAGE_JSON: RefCell<String> = const { RefCell::new(String::new()) };
    static ACTIVE_VM: RefCell<Option<ActiveVm>> = const { RefCell::new(None) };
}

const MAX_CONSOLE_ENTRIES: usize = 2048;
const MAX_NULL_ORIGINS: usize = 512;
const EMPTY_STORAGE_JSON: &str = "{\"cookies\":[],\"localStorage\":[],\"sessionStorage\":[]}";

fn heap_stats_from_isolate(iso: &mut v8::Isolate) -> HokkaV8HeapStats {
    let st = iso.get_heap_statistics();
    HokkaV8HeapStats {
        total_heap_bytes: st.total_heap_size() as u64,
        used_heap_bytes: st.used_heap_size() as u64,
        heap_limit_bytes: st.heap_size_limit() as u64,
        external_memory_bytes: st.external_memory() as u64,
        malloced_bytes: st.malloced_memory() as u64,
        peak_malloced_bytes: st.peak_malloced_memory() as u64,
    }
}

fn snapshot_storage_in_scope(scope: &mut v8::HandleScope) -> String {
    let g = scope.get_current_context().global(scope);
    let k = v8::String::new(scope, "__hokka_snapshot_storage").unwrap();
    if let Some(fv) = g.get(scope, k.into()) {
        if let Ok(f) = v8::Local::<v8::Function>::try_from(fv) {
            if let Some(res) = f.call(scope, g.into(), &[]) {
                return res.to_rust_string_lossy(scope);
            }
        }
    }
    EMPTY_STORAGE_JSON.to_string()
}

fn drop_active_vm() {
    let taken = ACTIVE_VM.with(|a| a.borrow_mut().take());
    if let Some(mut vm) = taken {
        vm.with_entered(|iso, ctx_g, _| {
            let stats = heap_stats_from_isolate(iso);
            LAST_HEAP_STATS.with(|s| *s.borrow_mut() = stats);
            let hs = &mut v8::HandleScope::new(iso);
            let ctx = v8::Local::new(hs, ctx_g);
            let sc = &mut v8::ContextScope::new(hs, ctx);
            let stor = snapshot_storage_in_scope(sc);
            LAST_STORAGE_JSON.with(|s| *s.borrow_mut() = stor);
        });
        drop(vm);
    }
}

fn append_json_str(out: &mut String, s: &str) {
    out.push('"');
    for ch in s.chars() {
        match ch {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\t' => out.push_str("\\t"),
            c if (c as u32) < 0x20 => {
                use std::fmt::Write;
                let _ = write!(out, "\\u{:04x}", c as u32);
            }
            c => out.push(c),
        }
    }
    out.push('"');
}

fn copy_str_to_c_buf(s: &str, out_buf: *mut c_char, out_cap: usize) -> usize {
    if out_buf.is_null() || out_cap == 0 {
        return 0;
    }
    let bytes = s.as_bytes();
    let n = bytes.len().min(out_cap - 1);
    unsafe {
        if n > 0 {
            std::ptr::copy_nonoverlapping(bytes.as_ptr() as *const c_char, out_buf, n);
        }
        *out_buf.add(n) = 0;
    }
    n
}

fn format_null_origin(o: &NullOrigin) -> String {
    if !o.source.is_empty() && o.line > 0 {
        format!("{} ({}:{})", o.expr, o.source, o.line)
    } else if o.line > 0 {
        format!("{} (line {})", o.expr, o.line)
    } else {
        o.expr.clone()
    }
}

fn resolve_null_origin(msg: &str, source: &str, line: u32) -> String {
    let lower = msg.to_ascii_lowercase();
    if !(lower.contains("typeerror") && lower.contains("null")) {
        return String::new();
    }
    NULL_ORIGINS.with(|origins| {
        let list = origins.borrow();
        if list.is_empty() {
            return String::new();
        }
        if !source.is_empty() {
            if let Some(hit) = list
                .iter()
                .rev()
                .find(|o| o.source == source && (line == 0 || o.line <= line))
            {
                return format_null_origin(hit);
            }
        }
        list.last().map(format_null_origin).unwrap_or_default()
    })
}

fn push_console_entry(entry: ConsoleEntry) {
    CONSOLE_LOGS.with(|logs| {
        let mut v = logs.borrow_mut();
        if v.len() >= MAX_CONSOLE_ENTRIES {
            v.remove(0);
        }
        v.push(entry);
    });
}

fn record_try_catch_exception(
    tc: &mut v8::TryCatch<v8::HandleScope>,
    default_source: &str,
    fallback_msg: &str,
) -> String {
    let exc = tc.exception();
    let msg = exc
        .map(|e| e.to_rust_string_lossy(tc))
        .unwrap_or_else(|| fallback_msg.to_string());
    let (source, line, col) = if let Some(m) = tc.message() {
        let src = m
            .get_script_resource_name(tc)
            .map(|v| v.to_rust_string_lossy(tc))
            .filter(|s| !s.is_empty() && s != "undefined" && s != "<anonymous>")
            .unwrap_or_else(|| default_source.to_string());
        let ln = m.get_line_number(tc).unwrap_or(0) as u32;
        let cl = m.get_start_column() as u32;
        (src, ln, cl)
    } else {
        (default_source.to_string(), 0, 0)
    };
    let stack = tc
        .stack_trace()
        .map(|s| s.to_rust_string_lossy(tc))
        .unwrap_or_default();
    let null_origin_expr = resolve_null_origin(&msg, &source, line);
    push_console_entry(ConsoleEntry {
        level: "error".to_string(),
        message: msg.clone(),
        source,
        line,
        col,
        null_origin_expr,
        stack,
    });
    msg
}

// Rewrites DevTools `@n<id>` DOM node tokens outside string literals to `__hokka_ref_node(<id>)`.
fn preprocess_console_expr(expr: &str) -> String {
    let bytes = expr.as_bytes();
    let mut out = String::with_capacity(expr.len());
    let mut i = 0;
    let mut quote: Option<u8> = None;
    let mut escaped = false;

    while i < bytes.len() {
        let b = bytes[i];
        if let Some(q) = quote {
            out.push(b as char);
            if escaped {
                escaped = false;
            } else if b == b'\\' {
                escaped = true;
            } else if b == q {
                quote = None;
            }
            i += 1;
            continue;
        }
        if b == b'\'' || b == b'"' || b == b'`' {
            quote = Some(b);
            out.push(b as char);
            i += 1;
            continue;
        }
        if b == b'@' && i + 2 < bytes.len() && bytes[i + 1] == b'n' && bytes[i + 2].is_ascii_digit()
        {
            let prev_is_ident = i > 0
                && (bytes[i - 1].is_ascii_alphanumeric()
                    || bytes[i - 1] == b'_'
                    || bytes[i - 1] == b'$');
            if !prev_is_ident {
                let mut end = i + 2;
                while end < bytes.len() && bytes[end].is_ascii_digit() {
                    end += 1;
                }
                let next_is_ident = end < bytes.len()
                    && (bytes[end].is_ascii_alphanumeric()
                        || bytes[end] == b'_'
                        || bytes[end] == b'$');
                if !next_is_ident {
                    out.push_str("__hokka_ref_node(");
                    out.push_str(&expr[i + 2..end]);
                    out.push(')');
                    i = end;
                    continue;
                }
            }
        }
        let ch = expr[i..].chars().next().unwrap();
        out.push(ch);
        i += ch.len_utf8();
    }
    out
}

#[no_mangle]
pub extern "C" fn hokka_v8_set_document_url(url: *const u8, url_len: usize) {
    drop_active_vm();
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

// Goose slice view of `s` (tests load HTML through it).
#[cfg(test)]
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
        let mut len: u64 = 0;
        prim_str(hk_js_doc_title(&mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_doc_url(scope: &mut v8::HandleScope, _a: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let u = DOC_URL.with(|d| d.borrow().clone());
    rv.set(v8::String::new(scope, &u).unwrap().into());
}

// Serialises a URL query in the document encoding (#243): __hk_encode_query(utf8)
// returns the percent-escaped query (no leading '?'), or null on failure.
// The encoding id comes from the selected Goose document (hokka_doc_encoding).
fn cb_encode_query(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let input = args.get(0).to_rust_string_lossy(scope);
    let enc = unsafe { hokka_doc_encoding() };
    let (st, text) = prim_text_call(|out, cap, need| unsafe {
        hk_js_encode_query(
            input.as_ptr(), input.len() as u64,
            enc,
            out, cap, need,
        )
    });
    if st == HK_JS_OK {
        rv.set(v8::String::new(scope, &text).unwrap().into());
    } else {
        rv.set(v8::null(scope).into());
    }
}

fn cb_wpt_report(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let payload = args.get(0).to_rust_string_lossy(scope);
    LAST_WPT_REPORT.with(|rep| *rep.borrow_mut() = payload);
}

fn cb_record_null_origin(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let expr = args.get(0).to_rust_string_lossy(scope);
    let source = args.get(1).to_rust_string_lossy(scope);
    let line = args.get(2).uint32_value(scope).unwrap_or(0);
    NULL_ORIGINS.with(|origins| {
        let mut v = origins.borrow_mut();
        if v.len() >= MAX_NULL_ORIGINS {
            v.remove(0);
        }
        v.push(NullOrigin { expr, source, line });
    });
}

fn cb_console_log(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let raw_level = args.get(0).to_rust_string_lossy(scope);
    let level = match unsafe { hk_js_console_level(raw_level.as_ptr(), raw_level.len() as u64) } {
        HK_JS_LEVEL_WARN => "warn",
        HK_JS_LEVEL_ERROR => "error",
        _ => "info",
    }
    .to_string();
    let message = args.get(1).to_rust_string_lossy(scope);
    let source = args.get(2).to_rust_string_lossy(scope);
    let line = args.get(3).uint32_value(scope).unwrap_or(0);
    let col = args.get(4).uint32_value(scope).unwrap_or(0);
    let null_hint = args.get(5).to_rust_string_lossy(scope);
    let stack = args.get(6).to_rust_string_lossy(scope);
    let null_origin_expr = if null_hint == "__CHECK_NULL__" {
        resolve_null_origin(&message, &source, line)
    } else {
        null_hint
    };
    push_console_entry(ConsoleEntry {
        level,
        message,
        source,
        line,
        col,
        null_origin_expr,
        stack,
    });
}

fn cb_doc_root(scope: &mut v8::HandleScope, _a: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = unsafe { hk_js_doc_root() };
    rv.set(v8::BigInt::new_from_u64(scope, h).into());
}

fn cb_create_node(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let kind = args.get(0).uint32_value(scope).unwrap_or(0);
    let name = args.get(1).to_rust_string_lossy(scope);
    let data = args.get(2).to_rust_string_lossy(scope);
    let h = unsafe {
        hk_js_create_node(kind, name.as_ptr(), name.len() as u64, data.as_ptr(), data.len() as u64)
    };
    rv.set(v8::BigInt::new_from_u64(scope, h).into());
}

fn cb_node_info(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let op = args.get(1).uint32_value(scope).unwrap_or(0);
    let res = unsafe { hk_js_node_info(h, op) };
    rv.set(v8::BigInt::new_from_u64(scope, res).into());
}

fn cb_tree_op(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let op = args.get(0).uint32_value(scope).unwrap_or(0);
    let ph = arg_u64(scope, args.get(1));
    let ch = arg_u64(scope, args.get(2));
    let rh = arg_u64(scope, args.get(3));
    let res = unsafe { hk_js_tree_op(op, ph, ch, rh) };
    rv.set_uint32(res);
}

fn cb_find_by_id_in(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let rh = arg_u64(scope, args.get(0));
    let id = args.get(1).to_rust_string_lossy(scope);
    let h = unsafe { hk_js_find_by_id_in(rh, id.as_ptr(), id.len() as u64) };
    rv.set(v8::BigInt::new_from_u64(scope, h).into());
}

fn cb_tag_name(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let s = unsafe {
        let mut len: u64 = 0;
        prim_str(hk_js_tag_name(h, &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_get_text(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let s = unsafe {
        let mut len: u64 = 0;
        prim_str(hk_js_get_text(h, &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_set_text(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let txt = args.get(1).to_rust_string_lossy(scope);
    unsafe { hk_js_set_text(h, txt.as_ptr(), txt.len() as u64) };
}

fn cb_get_attr(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let name = args.get(1).to_rust_string_lossy(scope);
    let s = unsafe {
        let mut len: u64 = 0;
        prim_str(hk_js_get_attr(h, name.as_ptr(), name.len() as u64, &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_set_attr(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    let name = args.get(1).to_rust_string_lossy(scope);
    let val = args.get(2).to_rust_string_lossy(scope);
    unsafe { hk_js_set_attr(h, name.as_ptr(), name.len() as u64, val.as_ptr(), val.len() as u64) };
}

fn cb_attr_mut(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let op = args.get(0).uint32_value(scope).unwrap_or(0);
    let h = arg_u64(scope, args.get(1));
    let name = args.get(2).to_rust_string_lossy(scope);
    let res = unsafe { hk_js_attr_mut(op, h, name.as_ptr(), name.len() as u64) };
    rv.set_uint32(res);
}

fn cb_attr_at(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let op = args.get(0).uint32_value(scope).unwrap_or(0);
    let h = arg_u64(scope, args.get(1));
    let idx = args.get(2).uint32_value(scope).unwrap_or(0);
    let s = unsafe {
        let mut len: u64 = 0;
        prim_str(hk_js_attr_at(op, h, idx, &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_data_op(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let op = args.get(0).uint32_value(scope).unwrap_or(0);
    let h = arg_u64(scope, args.get(1));
    let data = args.get(2).to_rust_string_lossy(scope);
    let s = unsafe {
        let mut len: u64 = 0;
        prim_str(hk_js_data_op(op, h, data.as_ptr(), data.len() as u64, &mut len), len)
    };
    rv.set(v8::String::new(scope, &s).unwrap().into());
}

fn cb_is_alive(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    rv.set_uint32(unsafe { hk_js_is_alive(h) });
}

fn cb_destroy_node(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let h = arg_u64(scope, args.get(0));
    rv.set_uint32(unsafe { hk_js_destroy_node(h) });
}

fn cb_recompute_layout(_scope: &mut v8::HandleScope, _args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let vw = REALM.with(|r| r.borrow().as_ref().map(|s| s.viewport_w).unwrap_or(900.0));
    unsafe { hk_js_recompute_layout(vw) };
}

fn cb_net_fetch(scope: &mut v8::HandleScope, args: v8::FunctionCallbackArguments, mut rv: v8::ReturnValue) {
    let method = args.get(0).to_rust_string_lossy(scope);
    let raw_url = args.get(1).to_rust_string_lossy(scope);
    let req_headers = args.get(2).to_rust_string_lossy(scope);
    let body_str = args.get(3).to_rust_string_lossy(scope);
    let redir_mode = args.get(4).int32_value(scope).unwrap_or(0);

    let obj = v8::Object::new(scope);
    let set_str = |scope: &mut v8::HandleScope, k: &str, v: &str| {
        let vk = v8::String::new(scope, k).unwrap();
        let vv = v8::String::new(scope, v).unwrap();
        obj.set(scope, vk.into(), vv.into());
    };
    let set_i32 = |scope: &mut v8::HandleScope, k: &str, v: i32| {
        let vk = v8::String::new(scope, k).unwrap();
        let vv = v8::Integer::new(scope, v);
        obj.set(scope, vk.into(), vv.into());
    };

    // Check document navigation epoch so stale requests never complete into a new document [M:0.5.2§6.1].
    let expected_epoch = REALM.with(|r| r.borrow().as_ref().map(|s| s.doc_epoch).unwrap_or(0));
    if unsafe { hk_js_epoch_stale(expected_epoch, DOC_EPOCH.load(Ordering::SeqCst)) } != 0 {
        set_i32(scope, "status", 0);
        set_str(scope, "error", "navigation cancelled fetch");
        rv.set(obj.into());
        return;
    }

    let doc_url = DOC_URL.with(|u| u.borrow().clone());
    let (_, resolved) = prim_text_call(|out, cap, need| unsafe {
        hk_js_resolve_fetch_url(raw_url.as_ptr(), raw_url.len() as u64,
                                doc_url.as_ptr(), doc_url.len() as u64, out, cap, need)
    });

    let resp = broker_fetch(&method, &resolved, &req_headers, body_str.as_bytes(), redir_mode);
    if resp.status == 0 && !resp.error.is_empty() {
        set_i32(scope, "status", 0);
        set_str(scope, "error", &resp.error);
        rv.set(obj.into());
        return;
    }
    if let Err(cors_err) = check_cors_and_origin(&doc_url, &resp.final_url, &resp.resp_headers) {
        set_i32(scope, "status", 0);
        set_str(scope, "error", &cors_err);
        rv.set(obj.into());
        return;
    }

    set_i32(scope, "status", resp.status);
    set_str(scope, "finalUrl", &resp.final_url);
    set_str(scope, "contentType", &resp.content_type);
    set_str(scope, "headers", &resp.resp_headers);
    let body_text = String::from_utf8_lossy(&resp.body);
    set_str(scope, "body", &body_text);
    set_str(scope, "error", "");
    rv.set(obj.into());
}

// JavaScript MIME check (shared C policy, js_prims.c).
fn is_valid_js_mime(content_type: &str, url: &str) -> bool {
    unsafe {
        hk_js_is_js_mime(content_type.as_ptr(), content_type.len() as u64, url.as_ptr(), url.len() as u64) != 0
    }
}

// ES module specifier resolution (shared C policy, js_prims.c).
fn resolve_module_specifier(spec: &str, referrer_url: &str) -> Result<String, String> {
    let (st, text) = prim_text_call(|out, cap, need| unsafe {
        hk_js_resolve_module_specifier(spec.as_ptr(), spec.len() as u64,
                                       referrer_url.as_ptr(), referrer_url.len() as u64, out, cap, need)
    });
    if st == HK_JS_OK { Ok(text) } else { Err(text) }
}

fn compile_and_cache_module<'s>(
    scope: &mut v8::HandleScope<'s>,
    url: &str,
    code: &str,
    visiting: &mut HashSet<String>,
) -> Result<v8::Local<'s, v8::Module>, String> {
    if let Some(existing) = REALM.with(|r| {
        r.borrow()
            .as_ref()
            .and_then(|s| s.module_cache.get(url).map(|g| v8::Local::new(scope, g)))
    }) {
        return Ok(existing);
    }
    if !visiting.insert(url.to_string()) {
        return Err(format!("circular module load before compile: {url}"));
    }

    let tc = &mut v8::TryCatch::new(scope);
    let src_v8 = v8::String::new(tc, code).unwrap();
    let name_v8 = v8::String::new(tc, url).unwrap();
    let origin = v8::ScriptOrigin::new(
        tc,
        name_v8.into(),
        0,
        0,
        false,
        0,
        None,
        false,
        false,
        true,
        None,
    );
    let mut source = v8::script_compiler::Source::new(src_v8, Some(&origin));
    let Some(module) = v8::script_compiler::compile_module(tc, &mut source) else {
        let msg = tc
            .exception()
            .map(|e| e.to_rust_string_lossy(tc))
            .unwrap_or_else(|| format!("module compile error in {url}"));
        return Err(msg);
    };

    // Cache immediately BEFORE loading dependencies so cyclic imports resolve to this module [M:M3].
    let id_hash = module.get_identity_hash().get();
    let global_mod = v8::Global::new(tc, module);
    REALM.with(|r| {
        if let Some(st) = r.borrow_mut().as_mut() {
            st.module_cache.insert(url.to_string(), global_mod);
            st.module_urls.insert(id_hash, url.to_string());
        }
    });

    // Recursively fetch and compile static import dependencies.
    let reqs = module.get_module_requests();
    let doc_url = DOC_URL.with(|u| u.borrow().clone());
    for i in 0..reqs.length() {
        let Some(req_val) = reqs.get(tc, i) else { continue };
        let Ok(req) = v8::Local::<v8::ModuleRequest>::try_from(req_val) else { continue };
        let spec = req.get_specifier().to_rust_string_lossy(tc);
        let dep_url = resolve_module_specifier(&spec, url)?;
        let already_cached = REALM.with(|r| {
            r.borrow()
                .as_ref()
                .map(|s| s.module_cache.contains_key(&dep_url))
                .unwrap_or(false)
        });
        if already_cached {
            continue;
        }
        let resp = broker_fetch("GET", &dep_url, "", &[], 0);
        if !resp.ok {
            return Err(format!("failed to fetch module '{dep_url}': {}", resp.error));
        }
        check_cors_and_origin(&doc_url, &resp.final_url, &resp.resp_headers)?;
        if !is_valid_js_mime(&resp.content_type, &resp.final_url) {
            return Err(format!(
                "invalid MIME type '{}' for ES module '{dep_url}'",
                resp.content_type
            ));
        }
        let dep_code = String::from_utf8_lossy(&resp.body).into_owned();
        let _ = compile_and_cache_module(tc, &dep_url, &dep_code, visiting)?;
    }

    Ok(module)
}

fn v8_resolve_module_cb<'s>(
    context: v8::Local<'s, v8::Context>,
    specifier: v8::Local<'s, v8::String>,
    _import_attributes: v8::Local<'s, v8::FixedArray>,
    referrer: v8::Local<'s, v8::Module>,
) -> Option<v8::Local<'s, v8::Module>> {
    let scope = &mut unsafe { v8::CallbackScope::new(context) };
    let spec = specifier.to_rust_string_lossy(scope);
    let ref_hash = referrer.get_identity_hash().get();
    let ref_url = REALM.with(|r| {
        r.borrow()
            .as_ref()
            .and_then(|s| s.module_urls.get(&ref_hash).cloned())
            .unwrap_or_default()
    });
    let dep_url = resolve_module_specifier(&spec, &ref_url).ok()?;
    REALM.with(|r| {
        r.borrow()
            .as_ref()
            .and_then(|s| s.module_cache.get(&dep_url).map(|g| v8::Local::new(scope, g)))
    })
}

fn run_es_module(scope: &mut v8::HandleScope, mod_url: &str, code: &str) -> Result<(), String> {
    let mut visiting = HashSet::new();
    let module = compile_and_cache_module(scope, mod_url, code, &mut visiting)?;
    let tc = &mut v8::TryCatch::new(scope);
    if !module
        .instantiate_module(tc, v8_resolve_module_cb)
        .unwrap_or(false)
    {
        let msg = tc
            .exception()
            .map(|e| e.to_rust_string_lossy(tc))
            .unwrap_or_else(|| format!("module instantiate error in {mod_url}"));
        return Err(msg);
    }
    let Some(res) = module.evaluate(tc) else {
        let msg = tc
            .exception()
            .map(|e| e.to_rust_string_lossy(tc))
            .unwrap_or_else(|| format!("module evaluate error in {mod_url}"));
        return Err(msg);
    };
    if let Ok(promise) = v8::Local::<v8::Promise>::try_from(res) {
        tc.perform_microtask_checkpoint();
        if promise.state() == v8::PromiseState::Rejected {
            let msg = promise.result(tc).to_rust_string_lossy(tc);
            return Err(msg);
        }
    }
    Ok(())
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
                let mut id: u32 = 0;
                if unsafe { hk_js_timer_admit(st.timers.len() as u64, &mut st.next_timer_id, &mut id) } != 0 {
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

// DOM bindings split by API family (#283 E3); concatenation in order is
// byte-identical to the former single dom_api.js evaluated as one script.
const DOM_API_JS: &str = concat!(
    include_str!("dom_api_core.js"),
    include_str!("dom_api_exceptions_events.js"),
    include_str!("dom_api_observers.js"),
    include_str!("dom_api_tree.js"),
    include_str!("dom_api_nodes.js"),
    include_str!("dom_api_element.js"),
    include_str!("dom_api_selection.js"),
    include_str!("dom_api_document.js"),
    include_str!("dom_api_cssom.js"),
    include_str!("dom_api_globals.js"),
);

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
    bind!("__hk_encode_query", cb_encode_query);
    bind!("__hk_wpt_report", cb_wpt_report);
    bind!("__hk_record_null_origin", cb_record_null_origin);
    bind!("__hk_console_log", cb_console_log);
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
    bind!("__hk_recompute_layout", cb_recompute_layout);
    bind!("__hk_net_fetch", cb_net_fetch);
    bind!("__hk_set_timeout", cb_set_timeout);
    bind!("__hk_clear_timeout", cb_clear_timeout);

    let src = v8::String::new(scope, DOM_API_JS).unwrap();
    let dom_name = v8::String::new(scope, "hokka:dom_api.js").unwrap();
    let dom_origin = v8::ScriptOrigin::new(
        scope,
        dom_name.into(),
        0,
        0,
        false,
        0,
        None,
        false,
        false,
        false,
        None,
    );
    let script = v8::Script::compile(scope, src, Some(&dom_origin))
        .expect("dom_api.js compile failed");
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
    drop_active_vm();
    CONSOLE_LOGS.with(|c| c.borrow_mut().clear());
    NULL_ORIGINS.with(|n| n.borrow_mut().clear());
    LAST_STORAGE_JSON.with(|s| s.borrow_mut().clear());

    let script_count = unsafe { hokka_script_count() };
    if script_count == 0 {
        return 0;
    }

    hokka_v8_init();
    LAST_WPT_REPORT.with(|rep| rep.borrow_mut().clear());
    let cur_epoch = DOC_EPOCH.load(Ordering::SeqCst);
    REALM.with(|r| *r.borrow_mut() = Some(RealmState::new(viewport_w, cur_epoch)));

    let mut exit_code: c_int = 0;
    let mut err_msg = String::new();

    let mut isolate = v8::Isolate::new(Default::default());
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

    let global_ctx: v8::Global<v8::Context> = {
        let hs = &mut v8::HandleScope::new(&mut isolate);
        let ctx = v8::Context::new(hs, Default::default());
        let g_ctx = v8::Global::new(hs, ctx);
        let scope = &mut v8::ContextScope::new(hs, ctx);
        let global = ctx.global(scope);
        install_dom_bindings(scope, global);

        let doc_url = DOC_URL.with(|u| u.borrow().clone());
        for i in 0..script_count {
            let code = unsafe {
                let mut len: i64 = 0;
                from_goose_str(hokka_script_code(i, &mut len), len)
            };
            if code.trim().is_empty() {
                continue;
            }
            let ssrc = unsafe {
                let mut len: i64 = 0;
                from_goose_str(hokka_script_src(i, &mut len), len)
            };
            let is_mod = unsafe { hokka_script_is_module(i) } != 0;
            if is_mod {
                let mod_url = if !ssrc.is_empty() {
                    resolve_module_specifier(&ssrc, &doc_url)
                        .unwrap_or_else(|_| format!("{doc_url}#module-{i}"))
                } else if !doc_url.is_empty() {
                    format!("{doc_url}#module-{i}")
                } else {
                    format!("file:///inline-module-{i}.mjs")
                };
                if let Err(e) = run_es_module(scope, &mod_url, &code) {
                    push_console_entry(ConsoleEntry {
                        level: "error".to_string(),
                        message: e.clone(),
                        source: mod_url,
                        line: 0,
                        col: 0,
                        null_origin_expr: resolve_null_origin(&e, "", 0),
                        stack: String::new(),
                    });
                    if exit_code == 0 {
                        err_msg = e;
                        exit_code = 1;
                    }
                }
                if let Some(plat) = V8_PLATFORM.get() {
                    while v8::Platform::pump_message_loop(plat, scope, false) {}
                }
                scope.perform_microtask_checkpoint();
                continue;
            }
            let script_name = if !ssrc.is_empty() {
                ssrc.clone()
            } else if !doc_url.is_empty() {
                format!("{doc_url}#script-{i}")
            } else {
                format!("inline-script-{}", i + 1)
            };
            {
                let tc = &mut v8::TryCatch::new(scope);
                let src = v8::String::new(tc, &code).unwrap();
                let name_v8 = v8::String::new(tc, &script_name).unwrap();
                let origin = v8::ScriptOrigin::new(
                    tc,
                    name_v8.into(),
                    0,
                    0,
                    false,
                    0,
                    None,
                    false,
                    false,
                    false,
                    None,
                );
                if let Some(script) = v8::Script::compile(tc, src, Some(&origin)) {
                    let _ = script.run(tc);
                }
                if tc.has_caught() {
                    if tc.has_terminated() || tc.is_execution_terminating() {
                        err_msg = format!("script terminated after {limit_ms}ms timeout");
                        exit_code = 2;
                        push_console_entry(ConsoleEntry {
                            level: "error".to_string(),
                            message: err_msg.clone(),
                            source: script_name.clone(),
                            line: 0,
                            col: 0,
                            null_origin_expr: String::new(),
                            stack: String::new(),
                        });
                    } else {
                        let exc = tc.exception();
                        let msg = record_try_catch_exception(
                            tc,
                            &script_name,
                            "uncaught JS exception",
                        );
                        if exit_code == 0 {
                            err_msg = msg;
                            exit_code = 1;
                        }
                        // Dispatch window 'error' event per HTML spec without double-logging to console.
                        if let Some(e_val) = exc {
                            let rk = v8::String::new(tc, "__hokka_report_error").unwrap();
                            let g = tc.get_current_context().global(tc);
                            if let Some(rv_fn) = g.get(tc, rk.into()) {
                                if let Ok(f) = v8::Local::<v8::Function>::try_from(rv_fn) {
                                    let log_flag = v8::Boolean::new(tc, false);
                                    let _ = f.call(tc, g.into(), &[e_val, log_flag.into()]);
                                }
                            }
                        }
                    }
                }
            }
            if exit_code == 2 {
                break;
            }
            if let Some(plat) = V8_PLATFORM.get() {
                while v8::Platform::pump_message_loop(plat, scope, false) {}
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
                if tc.has_caught() {
                    let msg = record_try_catch_exception(
                        tc,
                        &doc_url,
                        "uncaught load event exception",
                    );
                    if exit_code == 0 {
                        err_msg = msg;
                        exit_code = 1;
                    }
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
                        } else {
                            let msg = record_try_catch_exception(
                                tc,
                                &doc_url,
                                "uncaught timer exception",
                            );
                            if exit_code == 0 {
                                err_msg = msg;
                                exit_code = 1;
                            }
                        }
                    }
                }
                if exit_code == 2 {
                    break;
                }
                scope.perform_microtask_checkpoint();
            }
        }

        let stor = snapshot_storage_in_scope(scope);
        LAST_STORAGE_JSON.with(|s| *s.borrow_mut() = stor);
        g_ctx
    };

    done.store(true, Ordering::SeqCst);
    let _ = wd.join();
    REALM.with(|r| *r.borrow_mut() = None);

    let stats = heap_stats_from_isolate(&mut isolate);
    LAST_HEAP_STATS.with(|s| *s.borrow_mut() = stats);

    if exit_code == 2 {
        drop(global_ctx);
        drop(isolate);
    } else {
        unsafe { isolate.exit() };
        ACTIVE_VM.with(|a| {
            *a.borrow_mut() = Some(ActiveVm {
                isolate,
                context: Some(global_ctx),
                viewport_w,
            });
        });
    }

    unsafe { hokka_recompute_and_layout(viewport_w) };

    if exit_code != 0 {
        write_err(err_buf, err_cap, &err_msg);
    }
    exit_code
}

// Ensures an active V8 realm exists for the current Goose document (e.g. for console
// evaluation on static pages with 0 <script> tags).
fn ensure_active_vm(viewport_w: f32) {
    let has_vm = ACTIVE_VM.with(|a| a.borrow().is_some());
    if has_vm {
        return;
    }
    hokka_v8_init();
    let cur_epoch = DOC_EPOCH.load(Ordering::SeqCst);
    REALM.with(|r| *r.borrow_mut() = Some(RealmState::new(viewport_w, cur_epoch)));
    let mut isolate = v8::Isolate::new(Default::default());
    let g_ctx = {
        let hs = &mut v8::HandleScope::new(&mut isolate);
        let ctx = v8::Context::new(hs, Default::default());
        let g = v8::Global::new(hs, ctx);
        let scope = &mut v8::ContextScope::new(hs, ctx);
        let global = ctx.global(scope);
        install_dom_bindings(scope, global);
        let stor = snapshot_storage_in_scope(scope);
        LAST_STORAGE_JSON.with(|s| *s.borrow_mut() = stor);
        g
    };
    let stats = heap_stats_from_isolate(&mut isolate);
    LAST_HEAP_STATS.with(|s| *s.borrow_mut() = stats);
    unsafe { isolate.exit() };
    ACTIVE_VM.with(|a| {
        *a.borrow_mut() = Some(ActiveVm {
            isolate,
            context: Some(g_ctx),
            viewport_w,
        });
    });
}

// Copies the JSON array of captured V8 console messages and uncaught exceptions
// into `out_buf`. Returns bytes written (excluding NUL) [M:M3] [M:Y8].
#[no_mangle]
pub extern "C" fn hokka_v8_console_json(out_buf: *mut c_char, out_cap: usize) -> usize {
    let json = CONSOLE_LOGS.with(|logs| {
        let entries = logs.borrow();
        let mut out = String::from("[");
        for (idx, e) in entries.iter().enumerate() {
            if idx > 0 {
                out.push(',');
            }
            out.push_str("{\"level\":");
            append_json_str(&mut out, &e.level);
            out.push_str(",\"message\":");
            append_json_str(&mut out, &e.message);
            out.push_str(",\"source\":");
            append_json_str(&mut out, &e.source);
            {
                use std::fmt::Write;
                let _ = write!(out, ",\"line\":{},\"col\":{}", e.line, e.col);
            }
            out.push_str(",\"null_origin_expr\":");
            append_json_str(&mut out, &e.null_origin_expr);
            out.push_str(",\"stack\":");
            append_json_str(&mut out, &e.stack);
            out.push('}');
        }
        out.push(']');
        out
    });
    copy_str_to_c_buf(&json, out_buf, out_cap)
}

// Clears all captured V8 console messages and null-origin hints [M:M3].
#[no_mangle]
pub extern "C" fn hokka_v8_console_clear() {
    CONSOLE_LOGS.with(|logs| logs.borrow_mut().clear());
    NULL_ORIGINS.with(|origins| origins.borrow_mut().clear());
}

// Evaluates a DevTools console expression against the active document state,
// exposing $$(), $(), and rewriting @n<id> tokens to __hokka_ref_node(<id>).
// Returns 0 on success, nonzero on internal error [M:Y8] [M:M3].
#[no_mangle]
pub extern "C" fn hokka_v8_eval_console(
    expr: *const c_char,
    expr_len: usize,
    out_buf: *mut c_char,
    out_cap: usize,
    out_is_error: *mut c_int,
) -> c_int {
    eval_in_realm(expr, expr_len, 900.0, out_buf, out_cap, out_is_error)
}

// Trusted shell click: same realm eval as the console, but the post-eval
// relayout uses the shell's real viewport width [M:M2].
#[no_mangle]
pub extern "C" fn hokka_v8_click_eval(
    expr: *const c_char,
    expr_len: usize,
    viewport_w: f32,
    out_buf: *mut c_char,
    out_cap: usize,
    out_is_error: *mut c_int,
) -> c_int {
    let vw = if viewport_w > 0.0 { viewport_w } else { 900.0 };
    eval_in_realm(expr, expr_len, vw, out_buf, out_cap, out_is_error)
}

fn eval_in_realm(
    expr: *const c_char,
    expr_len: usize,
    viewport_w: f32,
    out_buf: *mut c_char,
    out_cap: usize,
    out_is_error: *mut c_int,
) -> c_int {
    if !out_is_error.is_null() {
        unsafe { *out_is_error = 0 };
    }
    if out_buf.is_null() || out_cap == 0 || (expr.is_null() && expr_len > 0) {
        return 1;
    }
    let raw_expr = if expr.is_null() || expr_len == 0 {
        ""
    } else {
        let slice = unsafe { std::slice::from_raw_parts(expr as *const u8, expr_len) };
        match std::str::from_utf8(slice) {
            Ok(s) => s,
            Err(_) => return 1,
        }
    };
    let rewritten = preprocess_console_expr(raw_expr);
    ensure_active_vm(viewport_w);

    let mut vm_opt = ACTIVE_VM.with(|a| a.borrow_mut().take());
    let Some(ref mut vm) = vm_opt else {
        return 1;
    };

    let (result_str, is_err, vw) = vm.with_entered(|iso, ctx_g, vw| {
        let cur_epoch = DOC_EPOCH.load(Ordering::SeqCst);
        // Re-enter the live realm: keep its pending timers (MessagePort
        // delivery rides them), refresh only viewport + epoch. A fresh
        // RealmState would silently drop async follow-up work [M:M3].
        REALM.with(|r| {
            let mut b = r.borrow_mut();
            match b.as_mut() {
                Some(st) => { st.viewport_w = vw; st.doc_epoch = cur_epoch; }
                None => *b = Some(RealmState::new(vw, cur_epoch)),
            }
        });

        let hs = &mut v8::HandleScope::new(iso);
        let ctx = v8::Local::new(hs, ctx_g);
        let scope = &mut v8::ContextScope::new(hs, ctx);

        let tc = &mut v8::TryCatch::new(scope);
        let src_v8 = v8::String::new(tc, &rewritten).unwrap();
        let origin_name = v8::String::new(tc, "devtools://console").unwrap();
        let origin = v8::ScriptOrigin::new(
            tc,
            origin_name.into(),
            0,
            0,
            false,
            0,
            None,
            false,
            false,
            false,
            None,
        );

        let eval_res = if let Some(script) = v8::Script::compile(tc, src_v8, Some(&origin)) {
            script.run(tc)
        } else {
            None
        };

        let out = if tc.has_caught() {
            let msg = tc
                .exception()
                .map(|e| e.to_rust_string_lossy(tc))
                .unwrap_or_else(|| "SyntaxError: invalid console expression".to_string());
            (msg, true)
        } else if let Some(val) = eval_res {
            let g = tc.get_current_context().global(tc);
            let fk = v8::String::new(tc, "__hokka_format_val").unwrap();
            let formatted = if let Some(fv) = g.get(tc, fk.into()) {
                if let Ok(f) = v8::Local::<v8::Function>::try_from(fv) {
                    f.call(tc, g.into(), &[val])
                        .map(|r| r.to_rust_string_lossy(tc))
                        .unwrap_or_else(|| val.to_rust_string_lossy(tc))
                } else {
                    val.to_rust_string_lossy(tc)
                }
            } else {
                val.to_rust_string_lossy(tc)
            };
            (formatted, false)
        } else {
            ("undefined".to_string(), false)
        };

        if let Some(plat) = V8_PLATFORM.get() {
            while v8::Platform::pump_message_loop(plat, tc, false) {}
        }
        tc.perform_microtask_checkpoint();

        // Drain due JS timers (MessagePort delivery rides setTimeout(0))
        // so a trusted click's async follow-up completes in this eval.
        // Bounded: 100 firings, then the page keeps its remaining timers.
        for _ in 0..100 {
            let next_entry = REALM.with(|r| {
                let mut b = r.borrow_mut();
                let st = b.as_mut()?;
                let mut best_idx: Option<usize> = None;
                let mut best_delay = u32::MAX;
                for (idx, e) in st.timers.iter().enumerate() {
                    if e.cancelled || e.fired { continue; }
                    if e.delay_ms < best_delay { best_delay = e.delay_ms; best_idx = Some(idx); }
                }
                let idx = best_idx?;
                st.timers[idx].fired = true;
                Some((st.timers[idx].func.clone(), st.timers[idx].args.clone()))
            });
            let Some((fg, ags)) = next_entry else { break };
            let caught = {
                let ttc = &mut v8::TryCatch::new(tc);
                let f = v8::Local::new(ttc, &fg);
                let g = ttc.get_current_context().global(ttc);
                let call_args: Vec<v8::Local<v8::Value>> =
                    ags.iter().map(|a| v8::Local::new(ttc, a)).collect();
                let _ = f.call(ttc, g.into(), &call_args);
                ttc.has_caught()
            };
            if caught {
                if let Some(plat) = V8_PLATFORM.get() {
                    while v8::Platform::pump_message_loop(plat, tc, false) {}
                }
                tc.perform_microtask_checkpoint();
                break;
            }
            if let Some(plat) = V8_PLATFORM.get() {
                while v8::Platform::pump_message_loop(plat, tc, false) {}
            }
            tc.perform_microtask_checkpoint();
        }

        let stor = snapshot_storage_in_scope(tc);
        LAST_STORAGE_JSON.with(|s| *s.borrow_mut() = stor);
        REALM.with(|r| *r.borrow_mut() = None);
        (out.0, out.1, vw)
    });

    let stats = vm.with_entered(|iso, _, _| heap_stats_from_isolate(iso));
    LAST_HEAP_STATS.with(|s| *s.borrow_mut() = stats);
    ACTIVE_VM.with(|a| *a.borrow_mut() = vm_opt);

    unsafe { hokka_recompute_and_layout(vw) };

    if !out_is_error.is_null() {
        unsafe { *out_is_error = if is_err { 1 } else { 0 } };
    }
    copy_str_to_c_buf(&result_str, out_buf, out_cap);
    0
}

// Populates `out` with real V8 get_heap_statistics() values from the active
// isolate (or last recorded snapshot if disposed). Returns 0 on success [M:0.5.2§6.3].
#[no_mangle]
pub extern "C" fn hokka_v8_heap_stats(out: *mut HokkaV8HeapStats) -> c_int {
    if out.is_null() {
        return 1;
    }
    let mut vm_opt = ACTIVE_VM.with(|a| a.borrow_mut().take());
    let stats = if let Some(ref mut vm) = vm_opt {
        let s = vm.with_entered(|iso, _, _| heap_stats_from_isolate(iso));
        LAST_HEAP_STATS.with(|l| *l.borrow_mut() = s);
        s
    } else {
        LAST_HEAP_STATS.with(|l| *l.borrow())
    };
    ACTIVE_VM.with(|a| *a.borrow_mut() = vm_opt);
    unsafe { *out = stats };
    0
}

// Notifies active V8 isolate(s) with low memory pressure / GC notification
// and refreshes recorded heap statistics [M:0.5.2§6.4].
#[no_mangle]
pub extern "C" fn hokka_v8_low_memory_notification() {
    let mut vm_opt = ACTIVE_VM.with(|a| a.borrow_mut().take());
    if let Some(ref mut vm) = vm_opt {
        let stats = vm.with_entered(|iso, ctx_g, _| {
            iso.memory_pressure_notification(v8::MemoryPressureLevel::Critical);
            iso.low_memory_notification();
            {
                let hs = &mut v8::HandleScope::new(iso);
                let ctx = v8::Local::new(hs, ctx_g);
                let sc = &mut v8::ContextScope::new(hs, ctx);
                if let Some(plat) = V8_PLATFORM.get() {
                    while v8::Platform::pump_message_loop(plat, sc, false) {}
                }
                sc.perform_microtask_checkpoint();
            }
            heap_stats_from_isolate(iso)
        });
        LAST_HEAP_STATS.with(|l| *l.borrow_mut() = stats);
    }
    ACTIVE_VM.with(|a| *a.borrow_mut() = vm_opt);
}

// Copies a JSON snapshot of document.cookie, localStorage, and sessionStorage
// entries into `out_buf`. Returns bytes written (excluding NUL) [M:M3].
#[no_mangle]
pub extern "C" fn hokka_v8_storage_json(out_buf: *mut c_char, out_cap: usize) -> usize {
    let mut vm_opt = ACTIVE_VM.with(|a| a.borrow_mut().take());
    let json = if let Some(ref mut vm) = vm_opt {
        let stor = vm.with_entered(|iso, ctx_g, _| {
            let hs = &mut v8::HandleScope::new(iso);
            let ctx = v8::Local::new(hs, ctx_g);
            let sc = &mut v8::ContextScope::new(hs, ctx);
            snapshot_storage_in_scope(sc)
        });
        LAST_STORAGE_JSON.with(|s| *s.borrow_mut() = stor.clone());
        stor
    } else {
        LAST_STORAGE_JSON.with(|s| {
            let cur = s.borrow();
            if cur.is_empty() {
                EMPTY_STORAGE_JSON.to_string()
            } else {
                cur.clone()
            }
        })
    };
    ACTIVE_VM.with(|a| *a.borrow_mut() = vm_opt);
    copy_str_to_c_buf(&json, out_buf, out_cap)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::ffi::c_char;

    extern "C" {
        fn goose_init(argc: c_int, argv: *mut *mut c_char);
        fn hokka_doc_reset();
        fn hokka_load_html(src: SlU8, viewport_w: f32) -> u32;
    }

    // ---- #147 step 1: the pre-move Rust policy, kept verbatim as an oracle ----

    fn legacy_origin_of(url_str: &str) -> Option<String> {
        let u = ada_url::Url::parse(url_str, None).ok()?;
        let proto = u.protocol();
        if proto == "http:" || proto == "https:" {
            let host = u.host();
            let port = u.port();
            if port.is_empty() {
                Some(format!("{proto}//{host}"))
            } else {
                Some(format!("{proto}//{host}:{port}"))
            }
        } else if proto == "file:" {
            Some("file://".to_string())
        } else {
            None
        }
    }

    fn legacy_header_value(raw_headers: &str, name_lower: &str) -> Option<String> {
        for line in raw_headers.lines() {
            if let Some((k, v)) = line.split_once(':') {
                if k.trim().eq_ignore_ascii_case(name_lower) {
                    return Some(v.trim().to_string());
                }
            }
        }
        None
    }

    fn legacy_check_cors(doc_url: &str, req_url: &str, resp_headers: &str) -> Result<(), String> {
        let doc_is_remote = doc_url.starts_with("http://") || doc_url.starts_with("https://");
        if doc_is_remote && req_url.starts_with("file://") {
            return Err("blocked cross-scheme fetch from remote origin to file://".into());
        }
        let doc_orig = legacy_origin_of(doc_url);
        let req_orig = legacy_origin_of(req_url);
        if doc_orig.is_some() && doc_orig == req_orig {
            return Ok(());
        }
        if let Some(acao) = legacy_header_value(resp_headers, "access-control-allow-origin") {
            if acao == "*" || doc_orig.as_deref() == Some(acao.as_str()) {
                return Ok(());
            }
        }
        if doc_url.is_empty() {
            return Ok(());
        }
        Err(format!("CORS blocked cross-origin request to {req_url}"))
    }

    fn legacy_is_valid_js_mime(content_type: &str, url: &str) -> bool {
        let ct = content_type.split(';').next().unwrap_or("").trim().to_ascii_lowercase();
        if ct == "text/javascript"
            || ct == "application/javascript"
            || ct == "text/ecmascript"
            || ct == "application/ecmascript"
            || ct == "application/x-javascript"
        {
            return true;
        }
        url.starts_with("file://") && (url.ends_with(".js") || url.ends_with(".mjs"))
    }

    fn legacy_resolve_module_specifier(spec: &str, referrer_url: &str) -> Result<String, String> {
        if spec.starts_with("./") || spec.starts_with("../") || spec.starts_with('/')
            || spec.starts_with("http://") || spec.starts_with("https://") || spec.starts_with("file://")
        {
            let base = if referrer_url.is_empty() { None } else { Some(referrer_url) };
            ada_url::Url::parse(spec, base)
                .map(|u| u.as_str().to_string())
                .map_err(|_| format!("invalid module specifier: {spec}"))
        } else {
            Err(format!("bare module specifier '{spec}' requires relative or URL path"))
        }
    }

    fn legacy_resolve_fetch_url(raw_url: &str, doc_url: &str) -> String {
        if !doc_url.is_empty() {
            ada_url::Url::parse(raw_url, Some(doc_url))
                .map(|u| u.as_str().to_string())
                .unwrap_or_else(|_| raw_url.to_string())
        } else {
            raw_url.to_string()
        }
    }

    const URLS: &[&str] = &[
        "", "http://a.test/", "http://a.test:8080/x", "https://a.test/", "https://a.test:443/",
        "http://A.TEST/p?q#f", "http://127.0.0.1:5000/", "http://[::1]:81/", "file:///tmp/x.js",
        "file:///C:/dir/m.mjs", "data:text/plain,hi", "about:blank", "blob:http://a.test/u",
        "not a url", "http://", "http://b.test/", "https://xn--bcher-kva.example/", "http://ä.test/",
        "ftp://a.test/", "./rel.js", "../up.mjs", "/abs.js", "bare-pkg", "http://a.test/%zz",
        "file://", "https://a.test:8443/deep/path.js",
    ];
    const HEADERS: &[&str] = &[
        "",
        "Access-Control-Allow-Origin: *",
        "access-control-allow-origin:http://a.test",
        "ACCESS-CONTROL-ALLOW-ORIGIN : http://a.test:8080:8080\r\nX: y",
        "Content-Type: text/html\r\nAccess-Control-Allow-Origin:\u{a0} https://a.test \u{3000}\r\n",
        "X-No-Colon\nAccess-Control-Allow-Origin: http://b.test\nAccess-Control-Allow-Origin: *",
        "\u{2003}access-control-allow-origin\u{2003}: *\u{85}",
        "Access-Control-Allow-Origin: file://",
        "Access-Control-Allow-Origin: null",
        "access-control-allow-origin-x: *",
    ];
    const MIMES: &[&str] = &[
        "", "text/javascript", "TEXT/JavaScript; charset=utf-8", " application/javascript ",
        "\u{a0}text/ecmascript\u{2009};x", "application/ecmascript", "application/x-javascript",
        "text/html", "text/javascriptx", "application/json", "text/jav\u{e4}script",
    ];

    // Every shared C policy function agrees byte-for-byte with the pre-move Rust
    // (#147 step 1, #19 negative cases: remote→file, missing/foreign ACAO, bare specifiers).
    #[test]
    fn test_js_prims_policy_matches_legacy_rust() {
        let mut n = 0;
        for doc in URLS {
            for req in URLS {
                for hdr in HEADERS {
                    assert_eq!(check_cors_and_origin(doc, req, hdr), legacy_check_cors(doc, req, hdr),
                               "cors doc={doc:?} req={req:?} hdr={hdr:?}");
                    n += 1;
                }
                assert_eq!(resolve_module_specifier(req, doc), legacy_resolve_module_specifier(req, doc),
                           "spec={req:?} ref={doc:?}");
                let (_, got) = prim_text_call(|out, cap, need| unsafe {
                    hk_js_resolve_fetch_url(req.as_ptr(), req.len() as u64, doc.as_ptr(), doc.len() as u64, out, cap, need)
                });
                assert_eq!(got, legacy_resolve_fetch_url(req, doc), "fetch url={req:?} doc={doc:?}");
            }
            for ct in MIMES {
                assert_eq!(is_valid_js_mime(ct, doc), legacy_is_valid_js_mime(ct, doc), "mime ct={ct:?} url={doc:?}");
            }
        }
        assert!(n > 6000);
        // A long URL forces the caller-owned buffer to grow and retry.
        let long = format!("http://a.test/{}", "p".repeat(5000));
        assert_eq!(check_cors_and_origin("http://b.test/", &long, ""), legacy_check_cors("http://b.test/", &long, ""));
        assert_eq!(resolve_module_specifier(&long, ""), legacy_resolve_module_specifier(&long, ""));
    }

    // Broker argument policy: remote→file:// is blocked before any I/O, a missing
    // broker and NUL URLs fail with the pre-move messages (#19).
    #[test]
    fn test_js_prims_broker_policy() {
        let call = |doc: &str, url: &str| -> i32 {
            let mut raw = HokkaV8FetchResp {
                ok: 0, status_code: 0, body: std::ptr::null_mut(), body_len: 0,
                final_url: std::ptr::null_mut(), content_type: std::ptr::null_mut(),
                resp_headers: std::ptr::null_mut(), error: [0; 256],
            };
            let (m, u, h) = (nul_terminated("GET"), nul_terminated(url), nul_terminated(""));
            unsafe {
                hk_js_broker_fetch(None, doc.as_ptr(), doc.len() as u64, m.as_ptr(), 3,
                                   u.as_ptr(), url.len() as u64, h.as_ptr(), 0,
                                   std::ptr::null(), 0, 0, &mut raw)
            }
        };
        assert_eq!(prim_status_text(call("https://a.test/", "file:///etc/passwd")), "blocked cross-scheme fetch to file://");
        assert_eq!(prim_status_text(call("http://a.test/", "http://a.test/x")), "network broker not registered");
        assert_eq!(prim_status_text(call("", "file:///x")), "network broker not registered");
        let mut sink = 0u32;
        let mut next = 7u32;
        assert_eq!(unsafe { hk_js_timer_admit(4095, &mut next, &mut sink) }, 1);
        assert_eq!((sink, next), (7, 8));
        assert_eq!(unsafe { hk_js_timer_admit(4096, &mut next, &mut sink) }, 0);
        assert_eq!(next, 8);
        assert_eq!(unsafe { hk_js_epoch_stale(0, 9) }, 0);
        assert_eq!(unsafe { hk_js_epoch_stale(3, 3) }, 0);
        assert_eq!(unsafe { hk_js_epoch_stale(3, 4) }, 1);
        for (raw, lvl) in [("warn", 1), ("error", 2), ("log", 0), ("WARN", 0), ("", 0)] {
            assert_eq!(unsafe { hk_js_console_level(raw.as_ptr(), raw.len() as u64) }, lvl);
        }
    }

    #[test]
    fn test_preprocess_console_expr_rewrites_at_n_tokens_outside_strings() {
        assert_eq!(
            preprocess_console_expr("@n12.textContent"),
            "__hokka_ref_node(12).textContent"
        );
        assert_eq!(
            preprocess_console_expr("[@n1, @n21].map(x => x.id)"),
            "[__hokka_ref_node(1), __hokka_ref_node(21)].map(x => x.id)"
        );
        assert_eq!(
            preprocess_console_expr("\"@n12\" + '@n3' + `@n4`"),
            "\"@n12\" + '@n3' + `@n4`"
        );
        assert_eq!(
            preprocess_console_expr("user@n12 + @n12foo + @n"),
            "user@n12 + @n12foo + @n"
        );
    }

    #[test]
    fn test_v8_devtools_exports_end_to_end() {
        unsafe { goose_init(0, std::ptr::null_mut()) };
        hokka_v8_init();

        // 1. Load HTML with console logs, null-origin TypeError, cookies, and storage.
        let html = br#"<!doctype html><html><head><title>DevTools Test</title></head><body>
        <button id="toc-btn">Toc</button>
        <p class="item">One</p><p class="item">Two</p>
        <script>
          console.log('boot', 42);
          console.warn('heads up');
          document.cookie = 'sid=abc123; Path=/; Secure';
          localStorage.setItem('theme', 'dark');
          sessionStorage.setItem('tab', '1');
          const toggle = document.querySelector('#toc-toggle');
          toggle.addEventListener('click', () => {});
        </script></body></html>"#;

        unsafe {
            hokka_doc_reset();
            hokka_load_html(to_sl(html), 900.0);
        }
        let url = b"https://example.test/page";
        hokka_v8_set_document_url(url.as_ptr(), url.len());

        let mut err_buf = [0i8; 512];
        let rc = hokka_v8_run_document_scripts(900.0, 1000, err_buf.as_mut_ptr(), err_buf.len());
        assert_eq!(rc, 1, "script should report uncaught TypeError");

        // 2. Verify console JSON captures info, warn, and TypeError with null_origin_expr.
        let mut cbuf = vec![0i8; 8192];
        let clen = hokka_v8_console_json(cbuf.as_mut_ptr(), cbuf.len());
        assert!(clen > 0);
        let cjson = unsafe { CStr::from_ptr(cbuf.as_ptr()) }.to_string_lossy().into_owned();
        assert!(cjson.contains("\"level\":\"info\""), "missing info log: {cjson}");
        assert!(cjson.contains("\"message\":\"boot 42\""), "missing log msg: {cjson}");
        assert!(cjson.contains("\"level\":\"warn\""), "missing warn log: {cjson}");
        assert!(cjson.contains("TypeError"), "missing TypeError: {cjson}");
        assert!(
            cjson.contains("document.querySelector(\\\"#toc-toggle\\\")"),
            "missing null_origin_expr: {cjson}"
        );

        // 3. Verify eval_console supports $$(), $(), and @n<id> preprocessing.
        let mut obuf = vec![0i8; 1024];
        let mut is_err: c_int = -1;
        let e1 = b"$$('p').length";
        assert_eq!(
            hokka_v8_eval_console(
                e1.as_ptr() as *const c_char,
                e1.len(),
                obuf.as_mut_ptr(),
                obuf.len(),
                &mut is_err
            ),
            0
        );
        assert_eq!(is_err, 0);
        let o1 = unsafe { CStr::from_ptr(obuf.as_ptr()) }.to_string_lossy();
        assert_eq!(o1, "2");

        let e2 = b"$('#toc-btn').textContent";
        assert_eq!(
            hokka_v8_eval_console(
                e2.as_ptr() as *const c_char,
                e2.len(),
                obuf.as_mut_ptr(),
                obuf.len(),
                &mut is_err
            ),
            0
        );
        assert_eq!(is_err, 0);
        let o2 = unsafe { CStr::from_ptr(obuf.as_ptr()) }.to_string_lossy();
        assert_eq!(o2, "\"Toc\"");

        // @n<slot> lookup: extract slot id of #toc-btn and dereference via @n<id>.
        let e_slot = b"Number($('#toc-btn').__h & 0xFFFFFFFFn)";
        assert_eq!(
            hokka_v8_eval_console(
                e_slot.as_ptr() as *const c_char,
                e_slot.len(),
                obuf.as_mut_ptr(),
                obuf.len(),
                &mut is_err
            ),
            0
        );
        assert_eq!(is_err, 0);
        let slot_id: u64 = unsafe { CStr::from_ptr(obuf.as_ptr()) }
            .to_string_lossy()
            .parse()
            .expect("slot id must parse");
        let e_at = format!("@n{slot_id}.id");
        assert_eq!(
            hokka_v8_eval_console(
                e_at.as_ptr() as *const c_char,
                e_at.len(),
                obuf.as_mut_ptr(),
                obuf.len(),
                &mut is_err
            ),
            0
        );
        assert_eq!(is_err, 0);
        let o_at = unsafe { CStr::from_ptr(obuf.as_ptr()) }.to_string_lossy();
        assert_eq!(o_at, "\"toc-btn\"");

        // 4. Verify heap stats and low-memory notification.
        let mut hs = HokkaV8HeapStats::default();
        assert_eq!(hokka_v8_heap_stats(&mut hs), 0);
        assert!(hs.total_heap_bytes > 0 && hs.used_heap_bytes > 0 && hs.heap_limit_bytes > 0);
        hokka_v8_low_memory_notification();
        let mut hs2 = HokkaV8HeapStats::default();
        assert_eq!(hokka_v8_heap_stats(&mut hs2), 0);
        assert!(hs2.total_heap_bytes > 0);

        // 5. Verify storage snapshot JSON.
        let mut sbuf = vec![0i8; 4096];
        let slen = hokka_v8_storage_json(sbuf.as_mut_ptr(), sbuf.len());
        assert!(slen > 0);
        let sjson = unsafe { CStr::from_ptr(sbuf.as_ptr()) }.to_string_lossy();
        assert!(sjson.contains("\"sid\"") && sjson.contains("\"abc123\""), "cookies missing: {sjson}");
        assert!(sjson.contains("\"theme\"") && sjson.contains("\"dark\""), "localStorage missing: {sjson}");
        assert!(sjson.contains("\"tab\"") && sjson.contains("\"1\""), "sessionStorage missing: {sjson}");

        // 6. Verify console_clear empties logs, and heap_stats falls back after VM disposal.
        hokka_v8_console_clear();
        let clen2 = hokka_v8_console_json(cbuf.as_mut_ptr(), cbuf.len());
        let cjson2 = unsafe { CStr::from_ptr(cbuf.as_ptr()) }.to_string_lossy();
        assert_eq!(clen2, 2);
        assert_eq!(cjson2, "[]");

        drop_active_vm();
        let mut hs3 = HokkaV8HeapStats::default();
        assert_eq!(hokka_v8_heap_stats(&mut hs3), 0);
        // Stats fall back to the disposal-time snapshot; exact equality with
        // hs2 is not contractual (intervening evals may allocate).
        assert!(hs3.total_heap_bytes > 0 && hs3.used_heap_bytes > 0);
    }

    // Exp 006 gate probe: a retained isolate shrinks under GC low-memory
    // notification while its live graph stays intact; disposing it is the
    // only path that releases the whole heap. There is no checkpoint/resume
    // API in this host (see docs/research/state-006/V8_FEASIBILITY.md).
    #[test]
    fn test_parked_isolate_low_memory_probe() {
        unsafe { goose_init(0, std::ptr::null_mut()) };
        hokka_v8_init();
        let html = br#"<!doctype html><html><head><title>Park Probe</title></head><body><p>x</p>
        <input id="f" value="initial"><button id="b">B</button>
        <script>
          window.__runs = (window.__runs || 0) + 1;
          window.__live = [];
          for (let i = 0; i < 100000; i++) window.__live.push({i: i, s: 'live-' + i + '-xxxxxxxxxxxx'});
          window.__garbage = [];
          for (let i = 0; i < 100000; i++) window.__garbage.push({i: i, s: 'dead-' + i + '-xxxxxxxxxxxx'});
          window.__counter = (() => { let n = 0; return () => ++n; })();
          window.__counter();
          window.__cyc = {}; window.__cyc.self = window.__cyc;
          window.__wm = new WeakMap(); window.__wmKey = {}; window.__wm.set(window.__wmKey, 'wm-value');
          window.__ab2 = new Uint8Array(new ArrayBuffer(1024)); window.__ab2[0] = 7;
          // NOTE: JS .value setter does not stick in dom_api.js (reads attribute); see STATE_SEMANTICS.
          window.__clicks = 0;
          document.getElementById('b').addEventListener('click', () => { window.__clicks++; });
          window.__pmv = 0;
          Promise.resolve(41).then((v) => { window.__pmv = v + 1; });
        </script></body></html>"#;
        unsafe {
            hokka_doc_reset();
            hokka_load_html(to_sl(html), 900.0);
        }
        let url = b"https://example.test/park";
        hokka_v8_set_document_url(url.as_ptr(), url.len());
        let mut err_buf = [0i8; 512];
        assert_eq!(
            hokka_v8_run_document_scripts(900.0, 5000, err_buf.as_mut_ptr(), err_buf.len()),
            0
        );
        let mut hs1 = HokkaV8HeapStats::default();
        assert_eq!(hokka_v8_heap_stats(&mut hs1), 0);
        assert!(hs1.used_heap_bytes > 0 && hs1.total_heap_bytes > 0);

        // Drop the garbage graph, then ask V8 for memory back (mechanism B).
        let mut obuf = vec![0i8; 1024];
        let mut is_err: c_int = -1;
        let drop_expr = b"window.__garbage = null";
        assert_eq!(
            hokka_v8_eval_console(drop_expr.as_ptr() as *const c_char, drop_expr.len(), obuf.as_mut_ptr(), obuf.len(), &mut is_err),
            0
        );
        hokka_v8_low_memory_notification();
        let mut hs2 = HokkaV8HeapStats::default();
        assert_eq!(hokka_v8_heap_stats(&mut hs2), 0);
        println!("PARKPROBE before={hs1:?} after_low_memory={hs2:?}");
        assert!(
            hs2.used_heap_bytes < hs1.used_heap_bytes,
            "low-memory notification must reclaim garbage: {hs1:?} -> {hs2:?}"
        );

        // Live graph must be untouched by the memory reduction.
        let check = b"window.__live.length + ':' + window.__live[99999].s";
        assert_eq!(
            hokka_v8_eval_console(check.as_ptr() as *const c_char, check.len(), obuf.as_mut_ptr(), obuf.len(), &mut is_err),
            0
        );
        assert_eq!(is_err, 0);
        let out = unsafe { CStr::from_ptr(obuf.as_ptr()) }.to_string_lossy();
        assert_eq!(out.trim_matches('"'), "100000:live-99999-xxxxxxxxxxxx");

        // Observable JS state (Exp 006 §5 subset) must survive the memory
        // reduction intact, and page scripts must NOT have rerun (__runs==1).
        let state_check = b"[window.__runs, window.__counter(), window.__cyc.self === window.__cyc, window.__wm.get(window.__wmKey), window.__ab2[0], window.__ab2.length, document.getElementById('f').value, window.__pmv].join('|')";
        let mut is_err2: c_int = -1;
        assert_eq!(
            hokka_v8_eval_console(state_check.as_ptr() as *const c_char, state_check.len(), obuf.as_mut_ptr(), obuf.len(), &mut is_err2),
            0
        );
        assert_eq!(is_err2, 0);
        let out2 = unsafe { CStr::from_ptr(obuf.as_ptr()) }.to_string_lossy();
        assert_eq!(out2.trim_matches('"'), "1|2|true|wm-value|7|1024|initial|42");
        // NOTE (Exp 006): synthetic click()/dispatchEvent() do not fire
        // addEventListener handlers in dom_api.js today (verified: clicks
        // stays 0). Listener firing is therefore UNSUPPORTED evidence for
        // state preservation; registration itself does not throw.
        let click_expr = b"window.__clicks";
        assert_eq!(
            hokka_v8_eval_console(click_expr.as_ptr() as *const c_char, click_expr.len(), obuf.as_mut_ptr(), obuf.len(), &mut is_err2),
            0
        );
        let out3 = unsafe { CStr::from_ptr(obuf.as_ptr()) }.to_string_lossy();
        assert_eq!(out3.trim_matches('"'), "0");

        // Disposal releases the isolate; heap stats then serve the snapshot
        // taken at disposal time (values may differ from hs2 by eval-time
        // allocations, so only positivity is contractual here).
        drop_active_vm();
        let mut hs3 = HokkaV8HeapStats::default();
        assert_eq!(hokka_v8_heap_stats(&mut hs3), 0);
        assert!(hs3.total_heap_bytes > 0 && hs3.used_heap_bytes > 0);
    }

    // #252: getBoundingClientRect must force a synchronous layout flush and
    // return real border-box geometry for attached nodes (including ones
    // created and appended during the same script), while detached nodes
    // stay 0x0 per CSSOM (Chromium-verified). offset*/client* derive from
    // the same rect; getClientRects returns one rect for a boxed node.
    #[test]
    fn test_cssom_geometry_fresh_layout_252() {
        unsafe { goose_init(0, std::ptr::null_mut()) };
        hokka_v8_init();
        let html = br#"<!doctype html><html><head><style>body{margin:0}.box{width:120px;height:40px}</style></head><body>
        <div id="pre" style="width:200px;height:30px">pre</div>
        <script>
          function fmt(r) { return r.width + 'x' + r.height + '@' + r.left + ',' + r.top; }
          var d = document.createElement('div'); d.textContent = 'hello';
          console.log('DETACHED:' + fmt(d.getBoundingClientRect()));
          document.body.appendChild(d);
          console.log('ATTACHED:' + fmt(d.getBoundingClientRect()) + ' ow=' + d.offsetWidth + ' oh=' + d.offsetHeight + ' cw=' + d.clientWidth + ' ch=' + d.clientHeight);
          var e = document.createElement('div'); e.className = 'box';
          console.log('STYLED_DETACHED:' + fmt(e.getBoundingClientRect()));
          document.body.appendChild(e);
          console.log('STYLED_ATTACHED:' + fmt(e.getBoundingClientRect()));
          var empty = document.createElement('div'); document.body.appendChild(empty);
          console.log('EMPTY:' + fmt(empty.getBoundingClientRect()) + ' ow=' + empty.offsetWidth);
          console.log('PRE:' + fmt(document.getElementById('pre').getBoundingClientRect()));
          var crs = d.getClientRects();
          console.log('RECTS:' + crs.length + ':' + (crs.length ? crs[0].width + 'x' + crs[0].height : '-'));
          console.log('DETACHED_RECTS:' + document.createElement('div').getClientRects().length);
        </script></body></html>"#;
        unsafe {
            hokka_doc_reset();
            hokka_load_html(to_sl(html), 900.0);
        }
        let url = b"https://example.test/geometry252";
        hokka_v8_set_document_url(url.as_ptr(), url.len());
        let mut err_buf = [0i8; 512];
        assert_eq!(hokka_v8_run_document_scripts(900.0, 5000, err_buf.as_mut_ptr(), err_buf.len()), 0);
        let mut cbuf = vec![0i8; 16384];
        let clen = hokka_v8_console_json(cbuf.as_mut_ptr(), cbuf.len());
        assert!(clen > 0);
        let cjson = unsafe { CStr::from_ptr(cbuf.as_ptr()) }.to_string_lossy().into_owned();
        assert!(cjson.contains("DETACHED:0x0@0,0"), "detached must stay 0x0: {cjson}");
        assert!(cjson.contains("STYLED_DETACHED:0x0@0,0"), "styled detached must stay 0x0: {cjson}");
        // Attached-immediate reads use real geometry (900px viewport, body
        // margin 0): the text div is full-width; the styled box is 120x40.
        assert!(cjson.contains("ATTACHED:900x"), "attached div must be full width, not 0x0: {cjson}");
        assert!(cjson.contains("STYLED_ATTACHED:120x40@"), "styled attached must be 120x40: {cjson}");
        assert!(cjson.contains("PRE:200x30@"), "pre-existing node must be 200x30: {cjson}");
        assert!(cjson.contains("EMPTY:900x0@"), "empty attached block keeps width, zero height: {cjson}");
        assert!(cjson.contains("RECTS:1:900x0"), "attached node has one client rect: {cjson}");
        assert!(cjson.contains("DETACHED_RECTS:0"), "detached node has no client rects: {cjson}");
        drop_active_vm();
    }

    // Text-field selection (WHATWG HTML): selectionStart/End/Direction,
    // setSelectionRange, select() and setRangeText for input/textarea.
    // Inapplicable input types return null and throw InvalidStateError.
    #[test]
    fn test_textfield_selection_wpt() {
        unsafe { goose_init(0, std::ptr::null_mut()) };
        hokka_v8_init();
        let html = br#"<!doctype html><html><body>
        <input id="i" type="text" value="abcde">
        <textarea id="t">abcde</textarea>
        <input id="c" type="checkbox">
        <script>
          var i = document.getElementById('i');
          console.log('INIT:' + i.selectionStart + ',' + i.selectionEnd + ',' + i.selectionDirection);
          var prog = document.createElement('input');
          prog.value = 'abcde';
          console.log('PROGINIT:' + prog.selectionStart + ',' + prog.selectionEnd + ',' + prog.selectionDirection);
          i.setSelectionRange(1, 3, 'backward');
          console.log('SSR:' + i.selectionStart + ',' + i.selectionEnd + ',' + i.selectionDirection);
          i.value = 'abcde';
          console.log('SAME:' + i.selectionStart + ',' + i.selectionEnd + ',' + i.selectionDirection);
          i.value = 'abcdefg';
          console.log('DIFF:' + i.selectionStart + ',' + i.selectionEnd + ',' + i.selectionDirection);
          i.selectionStart = 8;
          console.log('SETSS:' + i.selectionStart + ',' + i.selectionEnd);
          i.setSelectionRange(6, 5);
          console.log('SSRREV:' + i.selectionStart + ',' + i.selectionEnd);
          i.select();
          console.log('SELECT:' + i.selectionStart + ',' + i.selectionEnd);
          i.setRangeText('XYZ', 0, 3, 'preserve');
          console.log('SRT:' + i.value + ':' + i.selectionStart + ',' + i.selectionEnd);
          var t = document.getElementById('t');
          console.log('TAINIT:' + t.selectionStart + ',' + t.selectionEnd);
          t.setSelectionRange(0, 1);
          console.log('TASSR:' + t.selectionStart + ',' + t.selectionEnd);
          var c = document.getElementById('c');
          console.log('CB:' + c.selectionStart);
          try { c.selectionStart = 0; console.log('CBSET:OK'); } catch (e) { console.log('CBSET:' + e.name); }
          try { c.setSelectionRange(0, 0); console.log('CBSSR:OK'); } catch (e) { console.log('CBSSR:' + e.name); }
          c.select();
          console.log('CBSELECT:OK');
          var fired = 0;
          i.addEventListener('select', function(e) { fired++; console.log('EV:' + e.isTrusted + ':' + e.bubbles + ':' + e.cancelable); });
          i.setSelectionRange(0, 1);
          console.log('SYNCFIRED:' + fired);
          setTimeout(function() { console.log('ASYNCFIRED:' + fired); }, 10);
        </script></body></html>"#;
        unsafe {
            hokka_doc_reset();
            hokka_load_html(to_sl(html), 900.0);
        }
        let url = b"https://example.test/selectionw4";
        hokka_v8_set_document_url(url.as_ptr(), url.len());
        let mut err_buf = [0i8; 512];
        assert_eq!(hokka_v8_run_document_scripts(900.0, 5000, err_buf.as_mut_ptr(), err_buf.len()), 0);
        let mut cbuf = vec![0i8; 16384];
        let clen = hokka_v8_console_json(cbuf.as_mut_ptr(), cbuf.len());
        assert!(clen > 0);
        let cjson = unsafe { CStr::from_ptr(cbuf.as_ptr()) }.to_string_lossy().into_owned();
        assert!(cjson.contains("INIT:0,0,forward"), "parsed input starts at 0: {cjson}");
        assert!(cjson.contains("PROGINIT:5,5,forward"), "value-set input starts collapsed at end: {cjson}");
        assert!(cjson.contains("SSR:1,3,backward"), "setSelectionRange backward: {cjson}");
        assert!(cjson.contains("SAME:1,3,backward"), "same value preserves selection: {cjson}");
        assert!(cjson.contains("DIFF:7,7,forward"), "different value collapses to end: {cjson}");
        assert!(cjson.contains("SETSS:7,7"), "selectionStart clamps to value length: {cjson}");
        assert!(cjson.contains("SSRREV:5,5"), "end before start collapses to end: {cjson}");
        assert!(cjson.contains("SELECT:0,7"), "select() selects all: {cjson}");
        assert!(cjson.contains("SRT:XYZdefg:0,7"), "setRangeText preserve keeps selection over replaced range: {cjson}");
        assert!(cjson.contains("TAINIT:0,0"), "parsed textarea starts at 0: {cjson}");
        assert!(cjson.contains("TASSR:0,1"), "textarea setSelectionRange: {cjson}");
        assert!(cjson.contains("CB:null"), "checkbox selectionStart is null: {cjson}");
        assert!(cjson.contains("CBSET:InvalidStateError"), "checkbox selectionStart setter throws: {cjson}");
        assert!(cjson.contains("CBSSR:InvalidStateError"), "checkbox setSelectionRange throws: {cjson}");
        assert!(cjson.contains("CBSELECT:OK"), "checkbox select() is a no-op: {cjson}");
        assert!(cjson.contains("SYNCFIRED:0"), "select event must not fire synchronously: {cjson}");
        assert!(cjson.contains("EV:true:true:false"), "queued select is trusted/bubbling/non-cancelable: {cjson}");
        assert!(cjson.contains("ASYNCFIRED:1"), "queued select fires once asynchronously: {cjson}");
        drop_active_vm();
    }

    #[test]
    fn test_document_ready_state_and_fonts_ready() {
        unsafe { goose_init(0, std::ptr::null_mut()) };
        hokka_v8_init();
        let html = br#"<!doctype html><html><body>
        <script>
          console.log('INITRS:' + document.readyState);
          console.log('FONTSTYPE:' + typeof document.fonts);
          console.log('FSAMESINGLETON:' + (document.fonts === document.fonts));
          console.log('FINSTANCE:' + (document.fonts instanceof FontFaceSet));
          console.log('FSTATUS0:' + document.fonts.status);
          console.log('FSIZE0:' + document.fonts.size);
          console.log('FITERN0:' + [...document.fonts].length);
          console.log('FCHECKX:' + document.fonts.check('12px NoSuchFamily'));
          try { document.fonts.check(); console.log('FCHECKNOARG:OK'); } catch (e) { console.log('FCHECKNOARG:' + e.name); }
          try { new FontFaceSet(); console.log('FCTOR:OK'); } catch (e) { console.log('FCTOR:' + e.name); }
          try { document.fonts.add(null); console.log('FADDNULL:OK'); } catch (e) { console.log('FADDNULL:' + e.name); }
          document.fonts.add({});
          console.log('FADDSIZE:' + document.fonts.size);
          console.log('FHAS:' + document.fonts.has({}));
          console.log('FDEL:' + document.fonts.delete({}));
          document.fonts.load('12px NoSuchFamily').then(function(v) { console.log('FLOAD:' + v.length + ':' + Array.isArray(v)); });
          document.addEventListener('readystatechange', function() { console.log('RSC:' + document.readyState); });
          document.addEventListener('DOMContentLoaded', function() { console.log('DCL:' + document.readyState); });
          window.addEventListener('load', function() {
            console.log('LOAD:' + document.readyState);
            document.fonts.ready.then(function() { console.log('LOADTHENREADY:' + document.fonts.status); });
          });
          document.fonts.ready.then(function(v) { console.log('READYTHEN:' + (v === document.fonts) + ':' + document.fonts.status + ':' + document.readyState); });
          (async function() { await document.fonts.ready; console.log('AWAITREADY:' + document.fonts.status); })();
          console.log('SYNCEND:' + document.readyState);
        </script></body></html>"#;
        unsafe {
            hokka_doc_reset();
            hokka_load_html(to_sl(html), 900.0);
        }
        let url = b"https://example.test/readyw5";
        hokka_v8_set_document_url(url.as_ptr(), url.len());
        let mut err_buf = [0i8; 512];
        assert_eq!(hokka_v8_run_document_scripts(900.0, 5000, err_buf.as_mut_ptr(), err_buf.len()), 0);
        let mut cbuf = vec![0i8; 16384];
        let clen = hokka_v8_console_json(cbuf.as_mut_ptr(), cbuf.len());
        assert!(clen > 0);
        let cjson = unsafe { CStr::from_ptr(cbuf.as_ptr()) }.to_string_lossy().into_owned();
        assert!(cjson.contains("INITRS:loading"), "readyState starts loading: {cjson}");
        assert!(cjson.contains("FONTSTYPE:object"), "document.fonts is an object: {cjson}");
        assert!(cjson.contains("FSAMESINGLETON:true"), "document.fonts is a singleton: {cjson}");
        assert!(cjson.contains("FINSTANCE:true"), "document.fonts instanceof FontFaceSet: {cjson}");
        assert!(cjson.contains("FSTATUS0:loading"), "fonts status loading before complete: {cjson}");
        assert!(cjson.contains("FSIZE0:0"), "fonts set starts empty: {cjson}");
        assert!(cjson.contains("FITERN0:0"), "fonts set iterates empty: {cjson}");
        assert!(cjson.contains("FCHECKX:false"), "check() honestly false without FontFace loading: {cjson}");
        assert!(cjson.contains("FCHECKNOARG:TypeError"), "check() requires an argument: {cjson}");
        assert!(cjson.contains("FCTOR:TypeError"), "FontFaceSet is not publicly constructible: {cjson}");
        assert!(cjson.contains("FADDNULL:TypeError"), "add(null) throws TypeError: {cjson}");
        assert!(cjson.contains("FADDSIZE:0"), "add() fabricates no face: {cjson}");
        assert!(cjson.contains("FHAS:false"), "has() false for unknown face: {cjson}");
        assert!(cjson.contains("FDEL:false"), "delete() false for unknown face: {cjson}");
        assert!(cjson.contains("FLOAD:0:true"), "load() resolves empty without loading: {cjson}");
        assert!(cjson.contains("RSC:interactive"), "readystatechange fires interactive: {cjson}");
        assert!(cjson.contains("DCL:interactive"), "DOMContentLoaded fires at interactive: {cjson}");
        assert!(cjson.contains("RSC:complete"), "readystatechange fires complete: {cjson}");
        assert!(cjson.contains("LOAD:complete"), "load fires at complete: {cjson}");
        assert!(cjson.contains("READYTHEN:true:loaded:complete"), "fonts.ready resolves at complete with the set: {cjson}");
        assert!(cjson.contains("AWAITREADY:loaded"), "await fonts.ready resolves loaded: {cjson}");
        assert!(cjson.contains("LOADTHENREADY:loaded"), "fonts.ready after load stays resolved: {cjson}");
        assert!(cjson.contains("SYNCEND:loading"), "lifecycle does not advance synchronously: {cjson}");
        drop_active_vm();
    }
}
