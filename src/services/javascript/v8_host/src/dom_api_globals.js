  // --- AbortController & AbortSignal (WHATWG DOM) ---
  class AbortSignal extends EventTarget {
    constructor() {
      super();
      this._aborted = false;
      this._reason = undefined;
    }
    get aborted() { return this._aborted; }
    get reason() { return this._reason; }
    throwIfAborted() { if (this._aborted) throw this._reason; }
    static abort(reason) {
      const s = new AbortSignal();
      s._aborted = true;
      s._reason = arguments.length > 0 && reason !== undefined ? reason : domEx('AbortError', 'signal is aborted without reason');
      return s;
    }
  }
  class AbortController {
    constructor() { this._signal = new AbortSignal(); }
    get signal() { return this._signal; }
    abort(reason) {
      if (this._signal._aborted) return;
      this._signal._aborted = true;
      this._signal._reason = arguments.length > 0 && reason !== undefined ? reason : domEx('AbortError', 'signal is aborted without reason');
      this._signal.dispatchEvent(new Event('abort'));
    }
  }
  g.AbortSignal = AbortSignal;
  g.AbortController = AbortController;

  // --- TextEncoder & TextDecoder (WHATWG Encoding Standard — UTF-8) ---
  class TextEncoder {
    get encoding() { return 'utf-8'; }
    encode(input = '') {
      const s = arguments.length === 0 || input === undefined ? '' : String(input);
      const out = [];
      for (let i = 0; i < s.length; i++) {
        let cp = s.charCodeAt(i);
        if (cp >= 0xD800 && cp <= 0xDBFF) {
          if (i + 1 < s.length) {
            const lo = s.charCodeAt(i + 1);
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
              cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
              i++;
            } else {
              cp = 0xFFFD;
            }
          } else {
            cp = 0xFFFD;
          }
        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
          cp = 0xFFFD;
        }
        if (cp < 0x80) out.push(cp);
        else if (cp < 0x800) out.push(0xC0 | (cp >> 6), 0x80 | (cp & 0x3F));
        else if (cp < 0x10000) out.push(0xE0 | (cp >> 12), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F));
        else out.push(0xF0 | (cp >> 18), 0x80 | ((cp >> 12) & 0x3F), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F));
      }
      return new Uint8Array(out);
    }
    encodeInto(source, destination) {
      if (!(destination instanceof Uint8Array)) throw new TypeError('destination must be a Uint8Array');
      const s = String(source);
      let read = 0, written = 0;
      const cap = destination.length;
      for (let i = 0; i < s.length; i++) {
        let cp = s.charCodeAt(i), step = 1;
        if (cp >= 0xD800 && cp <= 0xDBFF) {
          if (i + 1 < s.length) {
            const lo = s.charCodeAt(i + 1);
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
              cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
              step = 2;
            } else cp = 0xFFFD;
          } else cp = 0xFFFD;
        } else if (cp >= 0xDC00 && cp <= 0xDFFF) cp = 0xFFFD;
        const need = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
        if (written + need > cap) break;
        if (need === 1) destination[written++] = cp;
        else if (need === 2) { destination[written++] = 0xC0 | (cp >> 6); destination[written++] = 0x80 | (cp & 0x3F); }
        else if (need === 3) { destination[written++] = 0xE0 | (cp >> 12); destination[written++] = 0x80 | ((cp >> 6) & 0x3F); destination[written++] = 0x80 | (cp & 0x3F); }
        else { destination[written++] = 0xF0 | (cp >> 18); destination[written++] = 0x80 | ((cp >> 12) & 0x3F); destination[written++] = 0x80 | ((cp >> 6) & 0x3F); destination[written++] = 0x80 | (cp & 0x3F); }
        read += step;
        if (step === 2) i++;
      }
      return { read, written };
    }
  }

  class TextDecoder {
    constructor(label = 'utf-8', options = {}) {
      const norm = String(label).trim().toLowerCase();
      if (norm === 'utf-8' || norm === 'utf8' || norm === 'unicode-1-1-utf-8') {
        this._encoding = 'utf-8';
      } else if (norm === 'utf-16le' || norm === 'utf-16') {
        this._encoding = 'utf-16le';
      } else if (norm === 'utf-16be') {
        this._encoding = 'utf-16be';
      } else if (norm === 'windows-1252' || norm === 'iso-8859-1' || norm === 'latin1' || norm === 'ascii' || norm === 'us-ascii') {
        this._encoding = 'windows-1252';
      } else if (norm === 'windows-1254' || norm === 'iso-8859-9' || norm === 'latin5') {
        this._encoding = norm.includes('8859') || norm === 'latin5' ? 'iso-8859-9' : 'windows-1254';
      } else {
        throw new RangeError(`The encoding label provided ('${label}') is invalid.`);
      }
      this._fatal = !!(options && options.fatal);
      this._ignoreBOM = !!(options && options.ignoreBOM);
    }
    get encoding() { return this._encoding; }
    get fatal() { return this._fatal; }
    get ignoreBOM() { return this._ignoreBOM; }
    decode(input) {
      if (input === undefined || input === null) return '';
      let bytes;
      if (input instanceof Uint8Array) bytes = input;
      else if (ArrayBuffer.isView(input)) bytes = new Uint8Array(input.buffer, input.byteOffset, input.byteLength);
      else if (input instanceof ArrayBuffer) bytes = new Uint8Array(input);
      else throw new TypeError("Failed to execute 'decode': parameter 1 is not an ArrayBufferView or ArrayBuffer");
      let i = 0;
      if (this._encoding === 'utf-16le' || this._encoding === 'utf-16be') {
        const le = this._encoding === 'utf-16le';
        if (!this._ignoreBOM && bytes.length >= 2) {
          if ((le && bytes[0] === 0xFF && bytes[1] === 0xFE) || (!le && bytes[0] === 0xFE && bytes[1] === 0xFF)) i = 2;
        }
        let out = '';
        while (i + 1 < bytes.length) {
          const u1 = le ? (bytes[i] | (bytes[i + 1] << 8)) : ((bytes[i] << 8) | bytes[i + 1]);
          i += 2;
          if (u1 >= 0xD800 && u1 <= 0xDBFF) {
            if (i + 1 < bytes.length) {
              const u2 = le ? (bytes[i] | (bytes[i + 1] << 8)) : ((bytes[i] << 8) | bytes[i + 1]);
              if (u2 >= 0xDC00 && u2 <= 0xDFFF) { i += 2; out += String.fromCharCode(u1, u2); continue; }
            }
            if (this._fatal) throw new TypeError('The encoded data was not valid for encoding ' + this._encoding);
            out += '\uFFFD';
          } else if (u1 >= 0xDC00 && u1 <= 0xDFFF) {
            if (this._fatal) throw new TypeError('The encoded data was not valid for encoding ' + this._encoding);
            out += '\uFFFD';
          } else {
            out += String.fromCharCode(u1);
          }
        }
        if (i < bytes.length) {
          if (this._fatal) throw new TypeError('The encoded data was not valid for encoding ' + this._encoding);
          out += '\uFFFD';
        }
        return out;
      }
      if (this._encoding === 'windows-1252' || this._encoding === 'windows-1254' || this._encoding === 'iso-8859-9') {
        const c1 = {0x80:0x20AC,0x82:0x201A,0x83:0x0192,0x84:0x201E,0x85:0x2026,0x86:0x2020,0x87:0x2021,0x88:0x02C6,0x89:0x2030,0x8A:0x0160,0x8B:0x2039,0x8C:0x0152,0x8E:0x017D,0x91:0x2018,0x92:0x2019,0x93:0x201C,0x94:0x201D,0x95:0x2022,0x96:0x2013,0x97:0x2014,0x98:0x02DC,0x99:0x2122,0x9A:0x0161,0x9B:0x203A,0x9C:0x0153,0x9E:0x017E,0x9F:0x0178};
        const tr = {0xD0:0x011E,0xDD:0x0130,0xDE:0x015E,0xF0:0x011F,0xFD:0x0131,0xFE:0x015F};
        let out = '';
        for (let k = 0; k < bytes.length; k++) {
          const b = bytes[k];
          if (b < 0x80) out += String.fromCharCode(b);
          else if (this._encoding !== 'iso-8859-9' && b < 0xA0 && c1[b]) out += String.fromCharCode(c1[b]);
          else if ((this._encoding === 'windows-1254' || this._encoding === 'iso-8859-9') && tr[b]) out += String.fromCharCode(tr[b]);
          else out += String.fromCharCode(b);
        }
        return out;
      }
      if (!this._ignoreBOM && bytes.length >= 3 && bytes[0] === 0xEF && bytes[1] === 0xBB && bytes[2] === 0xBF) {
        i = 3;
      }
      let out = '';
      while (i < bytes.length) {
        const b0 = bytes[i++];
        if (b0 < 0x80) { out += String.fromCharCode(b0); continue; }
        let cp = -1;
        if ((b0 & 0xE0) === 0xC0 && b0 >= 0xC2 && i < bytes.length) {
          const b1 = bytes[i];
          if ((b1 & 0xC0) === 0x80) { cp = ((b0 & 0x1F) << 6) | (b1 & 0x3F); i++; }
        } else if ((b0 & 0xF0) === 0xE0 && i + 1 < bytes.length) {
          const b1 = bytes[i], b2 = bytes[i + 1];
          const lo = b0 === 0xE0 ? 0xA0 : 0x80;
          const hi = b0 === 0xED ? 0x9F : 0xBF;
          if (b1 >= lo && b1 <= hi && (b2 & 0xC0) === 0x80) {
            cp = ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
            i += 2;
          }
        } else if ((b0 & 0xF8) === 0xF0 && b0 <= 0xF4 && i + 2 < bytes.length) {
          const b1 = bytes[i], b2 = bytes[i + 1], b3 = bytes[i + 2];
          const lo = b0 === 0xF0 ? 0x90 : 0x80;
          const hi = b0 === 0xF4 ? 0x8F : 0xBF;
          if (b1 >= lo && b1 <= hi && (b2 & 0xC0) === 0x80 && (b3 & 0xC0) === 0x80) {
            cp = ((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
            i += 3;
          }
        }
        if (cp < 0) {
          if (this._fatal) throw new TypeError('The encoded data was not valid for encoding utf-8');
          out += '\uFFFD';
        } else if (cp <= 0xFFFF) {
          out += String.fromCharCode(cp);
        } else {
          cp -= 0x10000;
          out += String.fromCharCode(0xD800 | (cp >> 10), 0xDC00 | (cp & 0x3FF));
        }
      }
      return out;
    }
  }
  g.TextEncoder = TextEncoder;
  g.TextDecoder = TextDecoder;

  // --- Element.dataset (WHATWG HTML §3.2.6.6) ---
  Object.defineProperty(Element.prototype, 'dataset', {
    get() {
      const el = this;
      const obj = Object.create(null);
      if (el.attributes) {
        for (let i = 0; i < el.attributes.length; i++) {
          const a = el.attributes[i];
          if (a && a.name && a.name.startsWith('data-')) {
            const camel = a.name.slice(5).replace(/-([a-z])/g, (_, c) => c.toUpperCase());
            obj[camel] = a.value;
          }
        }
      }
      return new Proxy(obj, {
        set(t, k, v) {
          const attr = 'data-' + String(k).replace(/[A-Z]/g, m => '-' + m.toLowerCase());
          el.setAttribute(attr, String(v));
          t[k] = String(v);
          return true;
        },
        deleteProperty(t, k) {
          const attr = 'data-' + String(k).replace(/[A-Z]/g, m => '-' + m.toLowerCase());
          el.removeAttribute(attr);
          delete t[k];
          return true;
        },
      });
    },
    configurable: true,
  });

  // --- Element.classList, geometry, focus/blur, getComputedStyle [M:M3] ---
  Object.defineProperty(Element.prototype, 'classList', {
    get() {
      const el = this;
      const tokens = () => {
        const s = el.getAttribute('class') || '';
        return s.trim() ? s.trim().split(/\s+/) : [];
      };
      const write = (arr) => el.setAttribute('class', arr.join(' '));
      return {
        get length() { return tokens().length; },
        get value() { return el.getAttribute('class') || ''; },
        set value(v) { el.setAttribute('class', String(v)); },
        item(i) { const t = tokens(); return (i >= 0 && i < t.length) ? t[i] : null; },
        contains(c) { return tokens().includes(String(c)); },
        add(...cs) {
          const t = tokens();
          for (const c of cs) { const s = String(c); if (s && !t.includes(s)) t.push(s); }
          write(t);
        },
        remove(...cs) {
          const rem = new Set(cs.map(String));
          write(tokens().filter(x => !rem.has(x)));
        },
        toggle(c, force) {
          const s = String(c), t = tokens(), has = t.includes(s);
          const want = force !== undefined ? !!force : !has;
          if (want && !has) { t.push(s); write(t); }
          else if (!want && has) { write(t.filter(x => x !== s)); }
          return want;
        },
        replace(oldC, newC) {
          const t = tokens(), i = t.indexOf(String(oldC));
          if (i < 0) return false;
          t[i] = String(newC);
          write(t);
          return true;
        },
        toString() { return el.getAttribute('class') || ''; },
        [Symbol.iterator]() { return tokens()[Symbol.iterator](); },
      };
    },
    configurable: true,
  });

  Element.prototype.getBoundingClientRect = function() {
    _ensureLayoutFresh();
    const raw = __hk_data_op(2, this.__h, '');
    const p = raw ? raw.split(',').map(Number) : [0, 0, 0, 0];
    const x = p[0] || 0, y = p[1] || 0, w = p[2] || 0, h = p[3] || 0;
    return { x, y, width: w, height: h, top: y, left: x, right: x + w, bottom: y + h };
  };
  // CSSOM View §getClientRects: one rect per generated box. Detached or
  // box-less nodes return an empty list (#252; verified against Chromium).
  Element.prototype.getClientRects = function() {
    _ensureLayoutFresh();
    if (!this.isConnected) return [];
    const raw = __hk_data_op(4, this.__h, '');
    if (!raw) return [];
    return raw.split(';').filter(Boolean).map(function(part) {
      const p = part.split(',').map(Number);
      const x = p[0] || 0, y = p[1] || 0, w = p[2] || 0, h = p[3] || 0;
      return { x, y, width: w, height: h, top: y, left: x, right: x + w, bottom: y + h };
    });
  };
  Object.defineProperties(HTMLElement.prototype, {
    offsetWidth:  { get() { return this.getBoundingClientRect().width; }, configurable: true },
    offsetHeight: { get() { return this.getBoundingClientRect().height; }, configurable: true },
    offsetLeft:   { get() { return this.getBoundingClientRect().left; }, configurable: true },
    offsetTop:    { get() { return this.getBoundingClientRect().top; }, configurable: true },
    clientWidth:  { get() { return this.getBoundingClientRect().width; }, configurable: true },
    clientHeight: { get() { return this.getBoundingClientRect().height; }, configurable: true },
  });

  HTMLElement.prototype.focus = function() {
    if (_activeElement === this) return;
    const prev = _activeElement;
    _activeElement = this;
    if (prev) {
      prev.dispatchEvent(new Event('blur', { bubbles: false }));
      prev.dispatchEvent(new Event('focusout', { bubbles: true }));
    }
    this.dispatchEvent(new Event('focus', { bubbles: false }));
    this.dispatchEvent(new Event('focusin', { bubbles: true }));
  };
  HTMLElement.prototype.blur = function() {
    if (_activeElement !== this) return;
    _activeElement = null;
    this.dispatchEvent(new Event('blur', { bubbles: false }));
    this.dispatchEvent(new Event('focusout', { bubbles: true }));
  };
  Object.defineProperty(Document.prototype, 'activeElement', {
    get() { return _activeElement || this.body || this.documentElement || null; },
    configurable: true,
  });

  g.getComputedStyle = function(el) {
    if (!(el instanceof Element)) throw new TypeError("Failed to execute 'getComputedStyle': parameter 1 is not of type 'Element'");
    _ensureLayoutFresh();
    const raw = __hk_data_op(3, el.__h, '');
    const map = {};
    if (raw) {
      for (const part of raw.split(';')) {
        const idx = part.indexOf(':');
        if (idx > 0) map[part.slice(0, idx).trim()] = part.slice(idx + 1).trim();
      }
    }
    // Inline declarations are part of the computed style (CSSOM): layer the
    // element's own style attribute under the engine-computed values so an
    // inline `appearance` resolves even though the core catalog omits it.
    const inlineDecls = _readStyleDecls(el);
    for (const d of inlineDecls) {
      if (!(d.key in map)) map[d.key] = d.value;
    }
    // Vendor alias: -webkit-appearance and appearance share one value.
    if (map['appearance'] === undefined && map['-webkit-appearance'] !== undefined) {
      map['appearance'] = map['-webkit-appearance'];
    }
    if (map['-webkit-appearance'] === undefined && map['appearance'] !== undefined) {
      map['-webkit-appearance'] = map['appearance'];
    }
    const computed = new Proxy(map, {
      get(target, prop) {
        if (prop === 'getPropertyValue') return (name) => target[_cssNameKey(String(name))] || '';
        if (prop === 'getPropertyPriority') return () => '';
        if (prop === 'item') {
          return (index) => {
            const keys = Object.keys(target);
            const i = Number(index) >>> 0;
            return i < keys.length ? keys[i] : '';
          };
        }
        if (prop === 'length') return Object.keys(target).length;
        if (prop === 'cssText') {
          return Object.keys(target).map(k => k + ': ' + target[k]).join('; ');
        }
        if (prop === 'cssFloat') return target['float'] || '';
        if (typeof prop === 'string') {
          if (prop === 'WebkitAppearance' || prop === 'webkitAppearance') {
            return target['-webkit-appearance'] || target['appearance'] || '';
          }
          const kebab = _csscamelToKebabKey(prop);
          return target[prop] !== undefined ? target[prop] : (target[kebab] || '');
        }
        return undefined;
      },
      ownKeys(target) { return Object.keys(target); },
      getOwnPropertyDescriptor(target, prop) {
        if (typeof prop !== 'string') return undefined;
        const kebab = _csscamelToKebabKey(prop);
        if (target[kebab] === undefined && target[prop] === undefined) return undefined;
        return { value: target[kebab] !== undefined ? target[kebab] : target[prop], writable: false, enumerable: true, configurable: true };
      },
    });
    return computed;
  };

  // --- requestAnimationFrame / cancelAnimationFrame [M:M3] ---
  g.requestAnimationFrame = function(cb) {
    if (typeof cb !== 'function') throw new TypeError('requestAnimationFrame requires a function');
    return g.setTimeout(() => cb(Date.now()), 16);
  };
  g.cancelAnimationFrame = function(id) { g.clearTimeout(id); };

  // --- Fetch API: Headers, Request, Response, fetch() [M:M2] [M:M3] ---
  class Headers {
    constructor(init) {
      this._map = new Map();
      if (init instanceof Headers) {
        for (const [k, v] of init._map.entries()) this._map.set(k, v);
      } else if (Array.isArray(init)) {
        for (const pair of init) { if (pair && pair.length >= 2) this.append(pair[0], pair[1]); }
      } else if (init && typeof init === 'object') {
        for (const k of Object.keys(init)) this.append(k, init[k]);
      }
    }
    append(name, value) {
      const k = String(name).toLowerCase();
      const v = String(value);
      this._map.set(k, this._map.has(k) ? this._map.get(k) + ', ' + v : v);
    }
    set(name, value) { this._map.set(String(name).toLowerCase(), String(value)); }
    get(name) { const k = String(name).toLowerCase(); return this._map.has(k) ? this._map.get(k) : null; }
    has(name) { return this._map.has(String(name).toLowerCase()); }
    delete(name) { this._map.delete(String(name).toLowerCase()); }
    forEach(cb, thisArg) { for (const [k, v] of this._map.entries()) cb.call(thisArg, v, k, this); }
    entries() { return this._map.entries(); }
    keys() { return this._map.keys(); }
    values() { return this._map.values(); }
    [Symbol.iterator]() { return this._map.entries(); }
  }

  class Request {
    constructor(input, init = {}) {
      if (input instanceof Request) {
        this.url = input.url;
        this.method = (init.method || input.method || 'GET').toUpperCase();
        this.headers = new Headers(init.headers || input.headers);
        this._body = init.body !== undefined ? String(init.body) : input._body;
        this.redirect = init.redirect || input.redirect || 'follow';
        this.signal = init.signal || input.signal || null;
      } else {
        this.url = String(input);
        this.method = (init.method || 'GET').toUpperCase();
        this.headers = new Headers(init.headers);
        this._body = (init.body !== undefined && init.body !== null) ? String(init.body) : '';
        this.redirect = init.redirect || 'follow';
        this.signal = init.signal || null;
      }
    }
  }

  class Response {
    constructor(body = '', init = {}) {
      this._body = (body === null || body === undefined) ? '' : String(body);
      this.status = init.status !== undefined ? Number(init.status) : 200;
      this.statusText = init.statusText !== undefined ? String(init.statusText) : (this.status === 200 ? 'OK' : '');
      this.ok = this.status >= 200 && this.status < 300;
      this.url = init.url ? String(init.url) : '';
      this.headers = new Headers(init.headers);
      this.bodyUsed = false;
    }
    text() {
      if (this.bodyUsed) return Promise.reject(new TypeError('Body has already been consumed'));
      this.bodyUsed = true;
      return Promise.resolve(this._body);
    }
    json() {
      return this.text().then(t => JSON.parse(t));
    }
    arrayBuffer() {
      return this.text().then(t => new TextEncoder().encode(t).buffer);
    }
    clone() {
      if (this.bodyUsed) throw new TypeError('Cannot clone a consumed Response');
      return new Response(this._body, { status: this.status, statusText: this.statusText, url: this.url, headers: this.headers });
    }
  }

  g.Headers = Headers;
  g.Request = Request;
  g.Response = Response;

  g.fetch = function(input, init = {}) {
    const req = (input instanceof Request) ? new Request(input, init) : new Request(input, init);
    if (req.signal && req.signal.aborted) {
      return Promise.reject(req.signal.reason || domEx('AbortError', 'The operation was aborted.'));
    }
    return new Promise((resolve, reject) => {
      Promise.resolve().then(() => {
        if (req.signal && req.signal.aborted) {
          reject(req.signal.reason || domEx('AbortError', 'The operation was aborted.'));
          return;
        }
        let hdrStr = '';
        for (const [k, v] of req.headers.entries()) hdrStr += `${k}: ${v}\r\n`;
        const redirMode = req.redirect === 'manual' ? 1 : (req.redirect === 'error' ? 2 : 0);
        const raw = __hk_net_fetch(req.method, req.url, hdrStr, req._body, redirMode);
        if (req.signal && req.signal.aborted) {
          reject(req.signal.reason || domEx('AbortError', 'The operation was aborted.'));
          return;
        }
        if (raw.error) {
          reject(new TypeError(raw.error));
          return;
        }
        const respHeaders = new Headers();
        if (raw.headers) {
          for (const line of raw.headers.split(/\r?\n/)) {
            const idx = line.indexOf(':');
            if (idx > 0) respHeaders.append(line.slice(0, idx).trim(), line.slice(idx + 1).trim());
          }
        }
        if (raw.contentType && !respHeaders.has('content-type')) {
          respHeaders.set('content-type', raw.contentType);
        }
        resolve(new Response(raw.body || '', {
          status: raw.status,
          url: raw.finalUrl || req.url,
          headers: respHeaders,
        }));
      });
    });
  };

  // --- Performance, Screen, History, matchMedia, Observers, Cookie, XHR (#108, #109) ---
  const _perfOrigin = Date.now();
  const _perfEntries = [];
  g.performance = {
    timeOrigin: _perfOrigin,
    now() { return Date.now() - _perfOrigin; },
    mark(name) {
      const e = { name: String(name), entryType: 'mark', startTime: Date.now() - _perfOrigin, duration: 0 };
      if (_perfEntries.length < 1024) _perfEntries.push(e);
      return e;
    },
    measure(name, startMark, endMark) {
      const s = _perfEntries.findLast ? _perfEntries.findLast(x => x.name === startMark) : null;
      const e = _perfEntries.findLast ? _perfEntries.findLast(x => x.name === endMark) : null;
      const st = s ? s.startTime : 0;
      const et = e ? e.startTime : (Date.now() - _perfOrigin);
      const m = { name: String(name), entryType: 'measure', startTime: st, duration: Math.max(0, et - st) };
      if (_perfEntries.length < 1024) _perfEntries.push(m);
      return m;
    },
    clearMarks(name) {
      if (name === undefined) { _perfEntries.length = 0; return; }
      for (let i = _perfEntries.length - 1; i >= 0; i--) {
        if (_perfEntries[i].entryType === 'mark' && _perfEntries[i].name === String(name)) _perfEntries.splice(i, 1);
      }
    },
    clearMeasures(name) {
      for (let i = _perfEntries.length - 1; i >= 0; i--) {
        if (_perfEntries[i].entryType === 'measure' && (name === undefined || _perfEntries[i].name === String(name))) _perfEntries.splice(i, 1);
      }
    },
    getEntries() { return _perfEntries.slice(); },
    getEntriesByName(name, type) {
      return _perfEntries.filter(e => e.name === String(name) && (!type || e.entryType === type));
    },
    getEntriesByType(type) { return _perfEntries.filter(e => e.entryType === String(type)); },
    timing: Object.freeze({ navigationStart: _perfOrigin }),
  };

  g.innerWidth = 1280;
  g.innerHeight = 800;
  g.outerWidth = 1280;
  g.outerHeight = 800;
  g.devicePixelRatio = 1;
  g.scrollX = 0;
  g.scrollY = 0;
  g.pageXOffset = 0;
  g.pageYOffset = 0;
  g.scrollTo = function() {};
  g.scrollBy = function() {};
  g.screen = Object.freeze({
    width: 1280, height: 800, availWidth: 1280, availHeight: 800, colorDepth: 24, pixelDepth: 24,
  });

  let _histState = null;
  let _histLen = 1;
  g.history = {
    get length() { return _histLen; },
    get state() { return _histState; },
    pushState(state, _title, url) {
      _histState = state === undefined ? null : state;
      _histLen += 1;
      if (url !== undefined && url !== null && g.location) {
        try {
          const u = new g.URL(String(url), g.location.href);
          g.location.href = u.href; g.location.pathname = u.pathname;
          g.location.search = u.search; g.location.hash = u.hash;
        } catch (_e) {}
      }
    },
    replaceState(state, _title, url) {
      _histState = state === undefined ? null : state;
      if (url !== undefined && url !== null && g.location) {
        try {
          const u = new g.URL(String(url), g.location.href);
          g.location.href = u.href; g.location.pathname = u.pathname;
          g.location.search = u.search; g.location.hash = u.hash;
        } catch (_e) {}
      }
    },
    back() {}, forward() {}, go() {},
  };

  g.matchMedia = function(q) {
    const qs = String(q || '').toLowerCase();
    let matches = false;
    const minM = qs.match(/min-width\s*:\s*([0-9.]+)px/);
    const maxM = qs.match(/max-width\s*:\s*([0-9.]+)px/);
    if (minM) matches = g.innerWidth >= parseFloat(minM[1]);
    else if (maxM) matches = g.innerWidth <= parseFloat(maxM[1]);
    else if (qs.includes('prefers-color-scheme: light')) matches = true;
    return {
      media: String(q || ''), matches,
      onchange: null,
      addListener() {}, removeListener() {},
      addEventListener() {}, removeEventListener() {},
      dispatchEvent() { return true; },
    };
  };

  g.ResizeObserver = class ResizeObserver {
    constructor(cb) { this._cb = cb; this._targets = new Set(); }
    observe(target) {
      this._targets.add(target);
      const r = target && target.getBoundingClientRect ? target.getBoundingClientRect() : { width: 0, height: 0, top: 0, left: 0, bottom: 0, right: 0 };
      const cb = this._cb;
      Promise.resolve().then(() => {
        if (this._targets.has(target) && typeof cb === 'function') {
          cb([{ target, contentRect: r }], this);
        }
      });
    }
    unobserve(target) { this._targets.delete(target); }
    disconnect() { this._targets.clear(); }
  };

  g.IntersectionObserver = class IntersectionObserver {
    constructor(cb) { this._cb = cb; this._targets = new Set(); }
    observe(target) {
      this._targets.add(target);
      const r = target && target.getBoundingClientRect ? target.getBoundingClientRect() : { width: 0, height: 0, top: 0, left: 0, bottom: 0, right: 0 };
      const cb = this._cb;
      Promise.resolve().then(() => {
        if (this._targets.has(target) && typeof cb === 'function') {
          cb([{ target, boundingClientRect: r, intersectionRect: r, isIntersecting: r.width > 0 && r.height > 0, intersectionRatio: 1 }], this);
        }
      });
    }
    unobserve(target) { this._targets.delete(target); }
    disconnect() { this._targets.clear(); }
    takeRecords() { return []; }
  };

  const _cookies = new Map();
  if (g.Document && g.Document.prototype && !Object.getOwnPropertyDescriptor(g.Document.prototype, 'cookie')) {
    Object.defineProperty(g.Document.prototype, 'cookie', {
      get() {
        const parts = [];
        for (const [k, v] of _cookies.entries()) parts.push(`${k}=${v}`);
        return parts.join('; ');
      },
      set(val) {
        const first = String(val).split(';')[0];
        const eq = first.indexOf('=');
        if (eq > 0) {
          const k = first.slice(0, eq).trim();
          const v = first.slice(eq + 1).trim();
          if (k) _cookies.set(k, v);
        }
      },
      configurable: true,
    });
  }

  g.XMLHttpRequest = class XMLHttpRequest extends EventTarget {
    constructor() {
      super();
      this.readyState = 0;
      this.status = 0;
      this.statusText = '';
      this.responseText = '';
      this.response = '';
      this.responseType = '';
      this.onreadystatechange = null;
      this.onload = null;
      this.onerror = null;
      this.onabort = null;
      this._method = 'GET';
      this._url = '';
      this._headers = new Headers();
      this._respHeaders = new Headers();
      this._ctrl = null;
    }
    open(method, url) {
      this._method = String(method || 'GET').toUpperCase();
      this._url = String(url || '');
      this.readyState = 1;
      this._fireState();
    }
    setRequestHeader(k, v) { this._headers.set(String(k), String(v)); }
    getResponseHeader(k) { return this._respHeaders.get(String(k)); }
    getAllResponseHeaders() {
      let s = '';
      for (const [k, v] of this._respHeaders.entries()) s += `${k}: ${v}\r\n`;
      return s;
    }
    abort() {
      if (this._ctrl) this._ctrl.abort();
      this.readyState = 0;
      const ev = new Event('abort');
      if (typeof this.onabort === 'function') this.onabort(ev);
      this.dispatchEvent(ev);
    }
    _fireState() {
      const ev = new Event('readystatechange');
      if (typeof this.onreadystatechange === 'function') this.onreadystatechange(ev);
      this.dispatchEvent(ev);
    }
    send(body) {
      this._ctrl = new AbortController();
      const opts = { method: this._method, headers: this._headers, signal: this._ctrl.signal };
      if (body !== undefined && body !== null && this._method !== 'GET' && this._method !== 'HEAD') {
        opts.body = String(body);
      }
      g.fetch(this._url, opts).then(resp => {
        this.status = resp.status;
        this.statusText = resp.statusText;
        this._respHeaders = resp.headers;
        this.readyState = 2;
        this._fireState();
        return resp.text();
      }).then(txt => {
        this.responseText = txt;
        this.response = this.responseType === 'json' ? JSON.parse(txt) : txt;
        this.readyState = 4;
        this._fireState();
        const ev = new Event('load');
        if (typeof this.onload === 'function') this.onload(ev);
        this.dispatchEvent(ev);
      }).catch(_err => {
        this.readyState = 4;
        this._fireState();
        const ev = new Event('error');
        if (typeof this.onerror === 'function') this.onerror(ev);
        this.dispatchEvent(ev);
      });
    }
  };
})(globalThis);
