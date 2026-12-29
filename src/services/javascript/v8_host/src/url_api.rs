// ============================================================================
// src/services/javascript/v8_host/src/url_api.rs — WHATWG URL Standard & URLSearchParams for V8
// ============================================================================
//
// WHY
//   Implements the WHATWG URL Standard (`new URL`, `URLSearchParams`, and host
//   URL resolution) using the spec-compliant Servo `url` crate (rust-url) as a
//   leaf library [M:Y4] [M:M2] [M:M3], unifying JS URL APIs, navigation, and
//   origin calculation on one parser.
//
// WHAT
//   - Native V8 callbacks for URL parsing, component getters/setters, origin
//     serialization, and URLSearchParams operations.
//   - `URL_BOOTSTRAP_JS` defining Web IDL `URL` and `URLSearchParams` classes.
//   - C ABI `hokka_whatwg_url_resolve()` for CLI `--resolve` and host fetcher.
//
// WHERE
//   host/v8-host/src/lib.rs ──installs──▶ url_api::install_url_bindings()
//   cli/hokka_cli.c         ──calls────▶ hokka_whatwg_url_resolve()
//
// INVARIANTS
//   - Leaf-only: never calls back into Goose [M:Y8].
//   - Invalid URLs throw JS `TypeError` per WHATWG URL Standard.
//
// MONOGRAPH   [M:Y4] [M:Y8] [M:M2] [M:M3]
// ============================================================================

use std::ffi::c_int;
use ada_url::Url;

fn parse_whatwg(input: &str, base: Option<&str>) -> Result<Url, String> {
    match base {
        Some(b) => Url::parse(input, Some(b)).map_err(|e| format!("Invalid URL: {e}")),
        None => Url::parse(input, None).map_err(|e| format!("Invalid URL: {e}")),
    }
}

fn url_components_json(u: &Url) -> String {
    let protocol = u.protocol();
    let username = u.username();
    let password = u.password();
    let host = u.host();
    let hostname = u.hostname();
    let port = u.port();
    let pathname = u.pathname();
    let search = u.search();
    let hash = u.hash();
    let origin = u.origin();
    let href = u.as_str();

    // Compact manual JSON serialization (avoids extra serde dependency).
    fn esc(s: &str) -> String {
        let mut out = String::with_capacity(s.len() + 2);
        out.push('"');
        for ch in s.chars() {
            match ch {
                '"' => out.push_str("\\\""),
                '\\' => out.push_str("\\\\"),
                '\n' => out.push_str("\\n"),
                '\r' => out.push_str("\\r"),
                '\t' => out.push_str("\\t"),
                c if (c as u32) < 0x20 => {
                    out.push_str(&format!("\\u{:04x}", c as u32));
                }
                c => out.push(c),
            }
        }
        out.push('"');
        out
    }

    format!(
        "{{\"href\":{},\"origin\":{},\"protocol\":{},\"username\":{},\"password\":{},\"host\":{},\"hostname\":{},\"port\":{},\"pathname\":{},\"search\":{},\"hash\":{}}}",
        esc(href),
        esc(&origin),
        esc(protocol),
        esc(username),
        esc(password),
        esc(host),
        esc(hostname),
        esc(port),
        esc(pathname),
        esc(search),
        esc(hash),
    )
}

fn cb_url_parse(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let input = args.get(0).to_rust_string_lossy(scope);
    let base_arg = args.get(1);
    let base_str = if base_arg.is_undefined() {
        None
    } else {
        Some(base_arg.to_rust_string_lossy(scope))
    };
    match parse_whatwg(&input, base_str.as_deref()) {
        Ok(u) => {
            let j = url_components_json(&u);
            rv.set(v8::String::new(scope, &j).unwrap().into());
        }
        Err(_) => {
            rv.set(v8::null(scope).into());
        }
    }
}

fn cb_url_set_part(
    scope: &mut v8::HandleScope,
    args: v8::FunctionCallbackArguments,
    mut rv: v8::ReturnValue,
) {
    let href = args.get(0).to_rust_string_lossy(scope);
    let part = args.get(1).to_rust_string_lossy(scope);
    let val = args.get(2).to_rust_string_lossy(scope);
    let Ok(mut u) = Url::parse(&href, None) else {
        rv.set(v8::null(scope).into());
        return;
    };
    match part.as_str() {
        "href" => {
            if u.set_href(&val).is_err() {
                rv.set(v8::null(scope).into());
                return;
            }
        }
        "protocol" => {
            let _ = u.set_protocol(&val);
        }
        "username" => {
            let _ = u.set_username(Some(&val));
        }
        "password" => {
            let _ = u.set_password(Some(&val));
        }
        "host" => {
            let _ = u.set_host(Some(&val));
        }
        "hostname" => {
            let _ = u.set_hostname(Some(&val));
        }
        "port" => {
            let _ = u.set_port(Some(&val));
        }
        "pathname" => {
            let _ = u.set_pathname(Some(&val));
        }
        "search" => {
            u.set_search(Some(&val));
        }
        "hash" => {
            u.set_hash(Some(&val));
        }
        _ => {}
    }
    let j = url_components_json(&u);
    rv.set(v8::String::new(scope, &j).unwrap().into());
}

const URL_BOOTSTRAP_JS: &str = r#"
(function(g) {
  function encodeForm(str) {
    return encodeURIComponent(String(str))
      .replace(/%20/g, '+')
      .replace(/[!'()~]/g, c => '%' + c.charCodeAt(0).toString(16).toUpperCase());
  }
  function decodeForm(str) {
    // Percent-decode to bytes, then read them as UTF-8 with replacement.
    // WHATWG urlencoded parsing never throws: a non-UTF-8 byte sequence
    // (e.g. Big5 %A4%40 in a legacy document) becomes U+FFFD, it does not
    // raise the URIError decodeURIComponent throws on malformed UTF-8 (#243).
    const s = String(str).replace(/\+/g, ' ');
    const bytes = [];
    for (let i = 0; i < s.length; i++) {
      if (s[i] === '%' && i + 2 < s.length && /^[0-9A-Fa-f]{2}$/.test(s.slice(i + 1, i + 3))) {
        bytes.push(parseInt(s.slice(i + 1, i + 3), 16));
        i += 2;
      } else {
        const cp = s.codePointAt(i);
        if (cp > 0xFFFF) i++;
        if (cp < 0x80) bytes.push(cp);
        else if (cp < 0x800) bytes.push(0xC0 | (cp >> 6), 0x80 | (cp & 0x3F));
        else if (cp < 0x10000) bytes.push(0xE0 | (cp >> 12), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F));
        else bytes.push(0xF0 | (cp >> 18), 0x80 | ((cp >> 12) & 0x3F), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F));
      }
    }
    return new TextDecoder('utf-8').decode(new Uint8Array(bytes));
  }

  class URLSearchParams {
    constructor(init = '', _ownerUrl = null) {
      this._list = [];
      this._owner = _ownerUrl;
      if (init instanceof URLSearchParams) {
        for (const [k, v] of init._list) this._list.push([k, v]);
      } else if (Array.isArray(init)) {
        for (const pair of init) {
          if (!pair || pair.length !== 2) throw new TypeError('Failed to construct URLSearchParams');
          this._list.push([String(pair[0]), String(pair[1])]);
        }
      } else if (init && typeof init === 'object') {
        for (const k of Object.keys(init)) this._list.push([String(k), String(init[k])]);
      } else if (init !== undefined && init !== null) {
        let s = String(init);
        if (s.startsWith('?')) s = s.slice(1);
        if (s.length > 0) {
          for (const part of s.split('&')) {
            if (part === '') continue;
            const eq = part.indexOf('=');
            const k = eq >= 0 ? part.slice(0, eq) : part;
            const v = eq >= 0 ? part.slice(eq + 1) : '';
            this._list.push([decodeForm(k), decodeForm(v)]);
          }
        }
      }
    }
    _sync() {
      if (this._owner) {
        const s = this.toString();
        this._owner._updatePart('search', s ? '?' + s : '');
      }
    }
    get size() { return this._list.length; }
    append(name, value) { this._list.push([String(name), String(value)]); this._sync(); }
    delete(name, value) {
      const k = String(name);
      const hasVal = arguments.length > 1 && value !== undefined;
      const v = hasVal ? String(value) : null;
      this._list = this._list.filter(([ek, ev]) => !(ek === k && (!hasVal || ev === v)));
      this._sync();
    }
    get(name) {
      const k = String(name);
      for (const [ek, ev] of this._list) if (ek === k) return ev;
      return null;
    }
    getAll(name) {
      const k = String(name);
      const out = [];
      for (const [ek, ev] of this._list) if (ek === k) out.push(ev);
      return out;
    }
    has(name, value) {
      const k = String(name);
      const hasVal = arguments.length > 1 && value !== undefined;
      const v = hasVal ? String(value) : null;
      return this._list.some(([ek, ev]) => ek === k && (!hasVal || ev === v));
    }
    set(name, value) {
      const k = String(name), v = String(value);
      let found = false;
      const next = [];
      for (const [ek, ev] of this._list) {
        if (ek === k) {
          if (!found) { next.push([k, v]); found = true; }
        } else {
          next.push([ek, ev]);
        }
      }
      if (!found) next.push([k, v]);
      this._list = next;
      this._sync();
    }
    sort() {
      this._list.sort((a, b) => (a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0));
      this._sync();
    }
    toString() {
      return this._list.map(([k, v]) => encodeForm(k) + '=' + encodeForm(v)).join('&');
    }
    forEach(cb, thisArg) {
      for (const [k, v] of this._list) cb.call(thisArg, v, k, this);
    }
    entries() { return this._list.map(([k, v]) => [k, v])[Symbol.iterator](); }
    keys() { return this._list.map(([k]) => k)[Symbol.iterator](); }
    values() { return this._list.map(([, v]) => v)[Symbol.iterator](); }
    [Symbol.iterator]() { return this.entries(); }
  }

  class URL {
    constructor(url, base) {
      if (arguments.length === 0) throw new TypeError("Failed to construct 'URL': 1 argument required");
      const raw = (arguments.length > 1 && base !== undefined)
        ? __hk_url_parse(String(url), String(base))
        : __hk_url_parse(String(url));
      if (raw === null) {
        throw new TypeError("Failed to construct 'URL': Invalid URL");
      }
      this._data = JSON.parse(raw);
      this._params = new URLSearchParams(this._data.search, this);
    }
    static canParse(url, base) {
      const raw = (arguments.length > 1 && base !== undefined)
        ? __hk_url_parse(String(url), String(base))
        : __hk_url_parse(String(url));
      return raw !== null;
    }
    static parse(url, base) {
      try {
        return (arguments.length > 1 && base !== undefined) ? new URL(url, base) : new URL(url);
      } catch (_e) {
        return null;
      }
    }
    _updatePart(part, val) {
      const raw = __hk_url_set_part(this._data.href, part, String(val));
      if (raw === null) {
        if (part === 'href') throw new TypeError("Failed to set 'href' on 'URL': Invalid URL");
        return;
      }
      this._data = JSON.parse(raw);
    }
    get href() { return this._data.href; }
    set href(v) { this._updatePart('href', v); this._params = new URLSearchParams(this._data.search, this); }
    get origin() { return this._data.origin; }
    get protocol() { return this._data.protocol; }
    set protocol(v) { this._updatePart('protocol', v); }
    get username() { return this._data.username; }
    set username(v) { this._updatePart('username', v); }
    get password() { return this._data.password; }
    set password(v) { this._updatePart('password', v); }
    get host() { return this._data.host; }
    set host(v) { this._updatePart('hostname', v); }
    get hostname() { return this._data.hostname; }
    set hostname(v) { this._updatePart('hostname', v); }
    get port() { return this._data.port; }
    set port(v) { this._updatePart('port', v); }
    get pathname() { return this._data.pathname; }
    set pathname(v) { this._updatePart('pathname', v); }
    get search() { return this._data.search; }
    set search(v) { this._updatePart('search', v); this._params = new URLSearchParams(this._data.search, this); }
    get searchParams() { return this._params; }
    get hash() { return this._data.hash; }
    set hash(v) { this._updatePart('hash', v); }
    toString() { return this._data.href; }
    toJSON() { return this._data.href; }
  }

  g.URL = URL;
  g.URLSearchParams = URLSearchParams;
})(globalThis);
"#;

pub fn install_url_bindings(scope: &mut v8::HandleScope, global: v8::Local<v8::Object>) {
    let k1 = v8::String::new(scope, "__hk_url_parse").unwrap();
    let f1 = v8::Function::new(scope, cb_url_parse).unwrap();
    global.set(scope, k1.into(), f1.into());

    let k2 = v8::String::new(scope, "__hk_url_set_part").unwrap();
    let f2 = v8::Function::new(scope, cb_url_set_part).unwrap();
    global.set(scope, k2.into(), f2.into());

    let src = v8::String::new(scope, URL_BOOTSTRAP_JS).unwrap();
    let script = v8::Script::compile(scope, src, None).expect("URL bootstrap JS compile failed");
    let _ = script.run(scope);
}

// C ABI leaf resolver for CLI `--resolve` and host navigation [M:M2] [M:Y4].
// Returns 0 on success (writes UTF-8 href into out_buf), 1 on invalid URL.
#[no_mangle]
pub extern "C" fn hokka_whatwg_url_resolve(
    base_ptr: *const u8,
    base_len: usize,
    rel_ptr: *const u8,
    rel_len: usize,
    out_buf: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> c_int {
    if rel_ptr.is_null() || out_buf.is_null() || out_cap == 0 {
        return 1;
    }
    let rel = unsafe {
        std::str::from_utf8(std::slice::from_raw_parts(rel_ptr, rel_len)).unwrap_or("")
    };
    let base = if base_ptr.is_null() || base_len == 0 {
        None
    } else {
        Some(unsafe {
            std::str::from_utf8(std::slice::from_raw_parts(base_ptr, base_len)).unwrap_or("")
        })
    };
    match parse_whatwg(rel, base) {
        Ok(u) => {
            let bytes = u.as_str().as_bytes();
            let n = bytes.len().min(out_cap - 1);
            unsafe {
                std::ptr::copy_nonoverlapping(bytes.as_ptr(), out_buf, n);
                *out_buf.add(n) = 0;
                if !out_len.is_null() {
                    *out_len = n;
                }
            }
            0
        }
        Err(_) => 1,
    }
}
