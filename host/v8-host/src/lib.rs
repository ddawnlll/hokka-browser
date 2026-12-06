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
use std::collections::{HashMap, HashSet};
use std::ffi::{c_char, c_int, CStr, CString};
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
    fn hokka_doc_title(out_len: *mut i64) -> *const u8;
    fn hokka_script_count() -> u32;
    fn hokka_script_is_module(idx: u32) -> u32;
    fn hokka_script_src(idx: u32, out_len: *mut i64) -> *const u8;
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

fn origin_of(url_str: &str) -> Option<String> {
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

fn header_value(raw_headers: &str, name_lower: &str) -> Option<String> {
    for line in raw_headers.lines() {
        if let Some((k, v)) = line.split_once(':') {
            if k.trim().eq_ignore_ascii_case(name_lower) {
                return Some(v.trim().to_string());
            }
        }
    }
    None
}

// Checks same-origin / CORS and blocks remote http(s) -> file:// transitions [M:M2] [M:M3].
fn check_cors_and_origin(doc_url: &str, req_url: &str, resp_headers: &str) -> Result<(), String> {
    let doc_is_remote = doc_url.starts_with("http://") || doc_url.starts_with("https://");
    if doc_is_remote && req_url.starts_with("file://") {
        return Err("blocked cross-scheme fetch from remote origin to file://".into());
    }
    let doc_orig = origin_of(doc_url);
    let req_orig = origin_of(req_url);
    if doc_orig.is_some() && doc_orig == req_orig {
        return Ok(());
    }
    // Cross-origin: require Access-Control-Allow-Origin matching '*' or document origin.
    if let Some(acao) = header_value(resp_headers, "access-control-allow-origin") {
        if acao == "*" || doc_orig.as_deref() == Some(acao.as_str()) {
            return Ok(());
        }
    }
    if doc_url.is_empty() {
        return Ok(());
    }
    Err(format!(
        "CORS blocked cross-origin request to {req_url}"
    ))
}

fn broker_fetch(
    method: &str,
    url: &str,
    req_headers: &str,
    body: &[u8],
    redirect_mode: i32,
) -> BrokerResponse {
    let doc_url = DOC_URL.with(|u| u.borrow().clone());
    let doc_is_remote = doc_url.starts_with("http://") || doc_url.starts_with("https://");
    if doc_is_remote && url.starts_with("file://") {
        return BrokerResponse {
            ok: false,
            status: 0,
            body: Vec::new(),
            final_url: url.to_string(),
            content_type: String::new(),
            resp_headers: String::new(),
            error: "blocked cross-scheme fetch to file://".into(),
        };
    }
    let cb = FETCH_CB.lock().ok().and_then(|g| *g);
    let Some((fetch_fn, free_fn)) = cb else {
        return BrokerResponse {
            ok: false,
            status: 0,
            body: Vec::new(),
            final_url: url.to_string(),
            content_type: String::new(),
            resp_headers: String::new(),
            error: "network broker not registered".into(),
        };
    };
    let c_method = CString::new(method).unwrap_or_else(|_| CString::new("GET").unwrap());
    let c_url = match CString::new(url) {
        Ok(s) => s,
        Err(_) => {
            return BrokerResponse {
                ok: false,
                status: 0,
                body: Vec::new(),
                final_url: url.to_string(),
                content_type: String::new(),
                resp_headers: String::new(),
                error: "invalid URL containing NUL byte".into(),
            }
        }
    };
    let c_hdrs = CString::new(req_headers).unwrap_or_else(|_| CString::new("").unwrap());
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
    fetch_fn(
        c_method.as_ptr(),
        c_url.as_ptr(),
        c_hdrs.as_ptr(),
        if body.is_empty() { std::ptr::null() } else { body.as_ptr() },
        body.len(),
        redirect_mode,
        &mut raw,
    );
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

fn cb_recompute_layout(_scope: &mut v8::HandleScope, _args: v8::FunctionCallbackArguments, _rv: v8::ReturnValue) {
    let vw = REALM.with(|r| r.borrow().as_ref().map(|s| s.viewport_w).unwrap_or(900.0));
    unsafe { hokka_recompute_and_layout(vw) };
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
    if expected_epoch != 0 && DOC_EPOCH.load(Ordering::SeqCst) != expected_epoch {
        set_i32(scope, "status", 0);
        set_str(scope, "error", "navigation cancelled fetch");
        rv.set(obj.into());
        return;
    }

    let doc_url = DOC_URL.with(|u| u.borrow().clone());
    let resolved = if !doc_url.is_empty() {
        ada_url::Url::parse(&raw_url, Some(&doc_url))
            .map(|u| u.as_str().to_string())
            .unwrap_or_else(|_| raw_url.clone())
    } else {
        raw_url
    };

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

fn is_valid_js_mime(content_type: &str, url: &str) -> bool {
    let ct = content_type.split(';').next().unwrap_or("").trim().to_ascii_lowercase();
    if ct == "text/javascript"
        || ct == "application/javascript"
        || ct == "text/ecmascript"
        || ct == "application/ecmascript"
        || ct == "application/x-javascript"
    {
        return true;
    }
    // Local file:// broker returns text/html default; allow .js/.mjs extensions on file://.
    if url.starts_with("file://") && (url.ends_with(".js") || url.ends_with(".mjs")) {
        return true;
    }
    false
}

fn resolve_module_specifier(spec: &str, referrer_url: &str) -> Result<String, String> {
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
    bind!("__hk_recompute_layout", cb_recompute_layout);
    bind!("__hk_net_fetch", cb_net_fetch);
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
    let cur_epoch = DOC_EPOCH.load(Ordering::SeqCst);
    REALM.with(|r| *r.borrow_mut() = Some(RealmState::new(viewport_w, cur_epoch)));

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
                let is_mod = unsafe { hokka_script_is_module(i) } != 0;
                if is_mod {
                    let doc_url = DOC_URL.with(|u| u.borrow().clone());
                    let ssrc = unsafe {
                        let mut len: i64 = 0;
                        from_goose_str(hokka_script_src(i, &mut len), len)
                    };
                    let mod_url = if !ssrc.is_empty() {
                        resolve_module_specifier(&ssrc, &doc_url)
                            .unwrap_or_else(|_| format!("{doc_url}#module-{i}"))
                    } else if !doc_url.is_empty() {
                        format!("{doc_url}#module-{i}")
                    } else {
                        format!("file:///inline-module-{i}.mjs")
                    };
                    if let Err(e) = run_es_module(scope, &mod_url, &code) {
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
