// ============================================================================
// host/v8-host/src/dom_api.js — Web IDL DOM & Events backed by Goose handles
// ============================================================================
//
// WHY
//   Provides the Web IDL prototype hierarchy (EventTarget, Node, Document,
//   DocumentType, DocumentFragment, CharacterData, Text, Comment, Element,
//   HTMLElement, NodeList, HTMLCollection, DOMException, Event, CustomEvent)
//   over Hokka's authoritative Goose Indexed DOM with zero shadow DOM [M:HANDLE].
//
// WHAT
//   - Every DOM node wrapper stores only its 64-bit Goose handle (`__h`).
//   - Tree structure, attributes, and text live in Goose (`__hk_*` FFI calls).
//   - Implements WHATWG DOM pre-insertion/replace validity, live NodeList /
//     HTMLCollection proxies, DOMImplementation, and full DOM Event dispatch.
//
// MONOGRAPH   [M:Y8] [M:M3] [M:HANDLE] [M:DISPATCH_SM]
// ============================================================================
(function(g) {
  'use strict';

  const HTML_NS = 'http://www.w3.org/1999/xhtml';
  const XML_NS = 'http://www.w3.org/XML/1998/namespace';
  const XMLNS_NS = 'http://www.w3.org/2000/xmlns/';

  // Goose node kind constants (mirror core/types.goose).
  const K_DOC = 0, K_ELEM = 1, K_TEXT = 2, K_COMMENT = 3, K_DOCTYPE = 4, K_FRAG = 5, K_PI = 6;

  // --- DevTools Caller Location & Null-Origin Tracking ("null nereden geldi") [M:M3] ---
  function _parseCallerLoc(stackStr) {
    if (!stackStr) return { source: '', line: 0, col: 0 };
    const lines = String(stackStr).split('\n');
    for (let i = 1; i < lines.length; i++) {
      const ln = lines[i].trim();
      if (!ln || ln.indexOf('hokka:dom_api.js') !== -1 || ln.indexOf('hokka:url_api.js') !== -1) {
        continue;
      }
      let m = ln.match(/\((.+):(\d+):(\d+)\)$/);
      if (!m) m = ln.match(/^at\s+(.+):(\d+):(\d+)$/);
      if (m) {
        let src = m[1];
        if (src === '<anonymous>') src = '';
        return { source: src, line: Number(m[2]) || 0, col: Number(m[3]) || 0 };
      }
    }
    return { source: '', line: 0, col: 0 };
  }

  function _recordNullOrigin(expr) {
    if (typeof __hk_record_null_origin !== 'function') return;
    const loc = _parseCallerLoc((new Error()).stack);
    __hk_record_null_origin(String(expr), loc.source, loc.line, loc.col);
  }

  // --- DOMException ---
  const DOM_EX_CODES = {
    IndexSizeError: 1, HierarchyRequestError: 3, WrongDocumentError: 4,
    InvalidCharacterError: 5, NoModificationAllowedError: 7, NotFoundError: 8,
    NotSupportedError: 9, InUseAttributeError: 10, InvalidStateError: 11,
    SyntaxError: 12, InvalidModificationError: 13, NamespaceError: 14,
    InvalidAccessError: 15, TypeMismatchError: 17, SecurityError: 18,
    NetworkError: 19, AbortError: 20, URLMismatchError: 21,
    QuotaExceededError: 22, TimeoutError: 23, InvalidNodeTypeError: 24,
    DataCloneError: 25
  };

  class DOMException extends Error {
    constructor(message = '', name = 'Error') {
      super(String(message));
      this.name = String(name);
      this.code = DOM_EX_CODES[this.name] || 0;
    }
  }
  // DOMException.name is read-only (Web IDL); keep it from being overwritten.
  Object.defineProperty(DOMException.prototype, 'name', {
    get() { return this._name || 'Error'; },
    set(v) { this._name = String(v); },
    enumerable: true, configurable: true,
  });
  Object.assign(DOMException, {
    INDEX_SIZE_ERR: 1, HIERARCHY_REQUEST_ERR: 3, WRONG_DOCUMENT_ERR: 4,
    INVALID_CHARACTER_ERR: 5, NO_MODIFICATION_ALLOWED_ERR: 7, NOT_FOUND_ERR: 8,
    NOT_SUPPORTED_ERR: 9, INUSE_ATTRIBUTE_ERR: 10, INVALID_STATE_ERR: 11,
    SYNTAX_ERR: 12, INVALID_MODIFICATION_ERR: 13, NAMESPACE_ERR: 14,
    INVALID_ACCESS_ERR: 15, SECURITY_ERR: 18, NETWORK_ERR: 19, ABORT_ERR: 20,
    TIMEOUT_ERR: 23, INVALID_NODE_TYPE_ERR: 24, DATA_CLONE_ERR: 25
  });
  Object.assign(DOMException.prototype, {
    INDEX_SIZE_ERR: 1, HIERARCHY_REQUEST_ERR: 3, WRONG_DOCUMENT_ERR: 4,
    INVALID_CHARACTER_ERR: 5, NO_MODIFICATION_ALLOWED_ERR: 7, NOT_FOUND_ERR: 8,
    NOT_SUPPORTED_ERR: 9, INUSE_ATTRIBUTE_ERR: 10, INVALID_STATE_ERR: 11,
    SYNTAX_ERR: 12, INVALID_MODIFICATION_ERR: 13, NAMESPACE_ERR: 14,
    INVALID_ACCESS_ERR: 15, SECURITY_ERR: 18, NETWORK_ERR: 19, ABORT_ERR: 20,
    TIMEOUT_ERR: 23, INVALID_NODE_TYPE_ERR: 24, DATA_CLONE_ERR: 25
  });
  function domEx(name, msg) { return new DOMException(msg || name, name); }

  // --- Event & CustomEvent ---
  class Event {
    constructor(type, init) {
      if (arguments.length < 1) throw new TypeError("Failed to construct 'Event': 1 argument required");
      this._type = String(type);
      this._bubbles = !!(init && init.bubbles);
      this._cancelable = !!(init && init.cancelable);
      this._composed = !!(init && init.composed);
      this._target = null;
      this._currentTarget = null;
      this._eventPhase = 0;
      this._stopProp = false;
      this._stopImm = false;
      this._canceled = false;
      this._inPassive = false;
      this._dispatching = false;
      this._initialized = true;
      this._isTrusted = false;
      this._path = [];
      this._timeStamp = Date.now();
    }
    get type() { return this._type; }
    get target() { return this._target; }
    get srcElement() { return this._target; }
    get currentTarget() { return this._currentTarget; }
    get eventPhase() { return this._eventPhase; }
    get bubbles() { return this._bubbles; }
    get cancelable() { return this._cancelable; }
    get composed() { return this._composed; }
    get defaultPrevented() { return this._canceled; }
    get isTrusted() { return this._isTrusted; }
    get timeStamp() { return this._timeStamp; }
    get cancelBubble() { return this._stopProp; }
    set cancelBubble(v) { if (v) this._stopProp = true; }
    get returnValue() { return !this._canceled; }
    set returnValue(v) { if (!v) this.preventDefault(); }
    composedPath() { return this._path.slice(); }
    stopPropagation() { this._stopProp = true; }
    stopImmediatePropagation() { this._stopProp = true; this._stopImm = true; }
    preventDefault() {
      if (this._cancelable && !this._inPassive) this._canceled = true;
    }
    initEvent(type, bubbles = false, cancelable = false) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'initEvent': 1 argument required");
      if (this._dispatching) return;
      this._initialized = true;
      this._stopProp = false;
      this._stopImm = false;
      this._canceled = false;
      this._isTrusted = false;
      this._target = null;
      this._type = String(type);
      this._bubbles = !!bubbles;
      this._cancelable = !!cancelable;
    }
  }
  Object.assign(Event, { NONE: 0, CAPTURING_PHASE: 1, AT_TARGET: 2, BUBBLING_PHASE: 3 });
  Object.assign(Event.prototype, { NONE: 0, CAPTURING_PHASE: 1, AT_TARGET: 2, BUBBLING_PHASE: 3 });

  class CustomEvent extends Event {
    constructor(type, init) {
      if (arguments.length < 1) throw new TypeError("Failed to construct 'CustomEvent': 1 argument required");
      super(type, init);
      this._detail = (init && 'detail' in init) ? init.detail : null;
    }
    get detail() { return this._detail; }
    initCustomEvent(type, bubbles = false, cancelable = false, detail = null) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'initCustomEvent': 1 argument required");
      if (this._dispatching) return;
      this.initEvent(type, bubbles, cancelable);
      this._detail = detail;
    }
  }

  class UIEvent extends Event {
    constructor(type, init) {
      super(type, init);
      this.view = (init && init.view) || null;
      this.detail = (init && init.detail) || 0;
    }
  }

  class MouseEvent extends UIEvent {
    constructor(type, init) {
      super(type, init);
      this.screenX = (init && init.screenX) || 0;
      this.screenY = (init && init.screenY) || 0;
      this.clientX = (init && init.clientX) || 0;
      this.clientY = (init && init.clientY) || 0;
      this.button = (init && init.button) || 0;
      this.buttons = (init && init.buttons) || 0;
    }
  }

  // --- EventTarget ---
  function normalizeListenerOpts(opts) {
    if (typeof opts === 'boolean') return { capture: opts, once: false, passive: false, signal: null };
    if (opts && typeof opts === 'object') {
      return {
        capture: !!opts.capture,
        once: !!opts.once,
        passive: !!opts.passive,
        signal: opts.signal || null
      };
    }
    return { capture: false, once: false, passive: false, signal: null };
  }

  class EventTarget {
    constructor() {
      this._listeners = null;
    }
    addEventListener(type, callback, options) {
      if (callback === null || callback === undefined) return;
      if (typeof callback !== 'function' && typeof callback !== 'object') {
        throw new TypeError("Failed to execute 'addEventListener': parameter 2 is not of type 'EventListener'");
      }
      const opts = normalizeListenerOpts(options);
      if (opts.signal && opts.signal.aborted) return;
      const t = String(type);
      if (!this._listeners) this._listeners = Object.create(null);
      let list = this._listeners[t];
      if (!list) list = this._listeners[t] = [];
      for (let i = 0; i < list.length; i++) {
        if (list[i].cb === callback && list[i].capture === opts.capture) return;
      }
      const entry = { cb: callback, capture: opts.capture, once: opts.once, passive: opts.passive, removed: false };
      list.push(entry);
      if (opts.signal && typeof opts.signal.addEventListener === 'function') {
        opts.signal.addEventListener('abort', () => this.removeEventListener(t, callback, opts.capture));
      }
    }
    removeEventListener(type, callback, options) {
      if (!this._listeners || callback === null || callback === undefined) return;
      const opts = normalizeListenerOpts(options);
      const t = String(type);
      const list = this._listeners[t];
      if (!list) return;
      for (let i = 0; i < list.length; i++) {
        if (list[i].cb === callback && list[i].capture === opts.capture) {
          list[i].removed = true;
          list.splice(i, 1);
          return;
        }
      }
    }
    dispatchEvent(event) {
      if (!(event instanceof Event)) {
        throw new TypeError("Failed to execute 'dispatchEvent': parameter 1 is not of type 'Event'");
      }
      if (event._dispatching || !event._initialized) {
        throw domEx('InvalidStateError', 'The event is already being dispatched or not initialized.');
      }
      if (!event._hokkaTrusted)
        event._isTrusted = false;
      event._dispatching = true;
      event._target = this;

      // Build propagation path from target up to root (and window if connected to main doc).
      const path = [];
      let cur = this;
      while (cur) {
        path.push(cur);
        if (cur instanceof Node) {
          const p = cur.parentNode;
          if (!p && cur === g.document && event._type !== 'load') {
            path.push(g);
            break;
          }
          cur = p;
        } else {
          break;
        }
      }
      event._path = path.slice();

      const invokeAt = (target, phase, capturePass) => {
        if (event._stopProp) return;
        event._currentTarget = target;
        event._eventPhase = phase;
        const map = target._listeners;
        const rawList = map && map[event._type] ? map[event._type].slice() : null;
        if (rawList) {
          for (let i = 0; i < rawList.length; i++) {
            const entry = rawList[i];
            if (entry.removed) continue;
            if (capturePass && !entry.capture) continue;
            if (!capturePass && entry.capture) continue;
            if (entry.once) {
              entry.removed = true;
              const live = target._listeners && target._listeners[event._type];
              if (live) {
                const idx = live.indexOf(entry);
                if (idx >= 0) live.splice(idx, 1);
              }
            }
            const prevPassive = event._inPassive;
            if (entry.passive) event._inPassive = true;
            try {
              if (typeof entry.cb === 'function') entry.cb.call(target, event);
              else if (entry.cb && typeof entry.cb.handleEvent === 'function') entry.cb.handleEvent(event);
            } catch (err) {
              if (typeof g.__hokka_report_error === 'function') g.__hokka_report_error(err);
            } finally {
              event._inPassive = prevPassive;
            }
            if (event._stopImm) break;
          }
        }
        // Also invoke legacy on<type> handler during non-capturing pass.
        if (!capturePass && !event._stopImm) {
          const handler = target['on' + event._type];
          if (typeof handler === 'function') {
            try {
              const res = handler.call(target, event);
              if (res === false) event.preventDefault();
            } catch (err) {
              if (typeof g.__hokka_report_error === 'function') g.__hokka_report_error(err);
            }
          }
        }
      };

      // 1. Capture pass (root -> target): CAPTURING_PHASE on ancestors, AT_TARGET on target.
      for (let i = path.length - 1; i >= 0; i--) {
        invokeAt(path[i], i === 0 ? 2 : 1, true);
        if (event._stopProp) break;
      }
      // 2. Bubble pass (target -> root): AT_TARGET on target, BUBBLING_PHASE on ancestors if bubbles.
      if (!event._stopProp) {
        invokeAt(path[0], 2, false);
      }
      if (event._bubbles && !event._stopProp) {
        for (let i = 1; i < path.length; i++) {
          invokeAt(path[i], 3, false);
          if (event._stopProp) break;
        }
      }

      event._eventPhase = 0;
      event._currentTarget = null;
      event._dispatching = false;
      event._stopProp = false;
      event._stopImm = false;
      event._path = [];
      return !event._canceled;
    }
  }

  // --- MutationObserver Registry & Layout Dirty Flag [M:M3] ---
  const _mutationObservers = new Set();
  let _moScheduled = false;
  let _layoutDirty = true;
  let _activeElement = null;

  function _markLayoutDirty() { _layoutDirty = true; }
  // CSSOM View: a layout-dependent read forces a synchronous flush.
  // The bridge is idempotent — Goose coalesces when nothing changed — so
  // clearing the JS flag only records that the bridge already ran (#252).
  function _ensureLayoutFresh() {
    if (typeof __hk_recompute_layout === 'function') {
      __hk_recompute_layout();
      _layoutDirty = false;
    }
  }

  function _notifyMutation(type, target, opts) {
    _layoutDirty = true;
    if (_mutationObservers.size === 0) return;
    // Collect ancestor chain [target, parent, ...] to match subtree observers.
    const chain = [];
    let cur = target;
    while (cur) { chain.push(cur); cur = cur.parentNode; }
    let queuedAny = false;
    for (const obs of _mutationObservers) {
      let matched = false;
      for (let i = 0; i < chain.length; i++) {
        const cfg = obs._targets.get(chain[i]);
        if (!cfg) continue;
        if (i > 0 && !cfg.subtree) continue;
        if (type === 'childList' && cfg.childList) { matched = true; break; }
        if (type === 'attributes' && cfg.attributes) {
          if (!cfg.attributeFilter || cfg.attributeFilter.includes(opts.attributeName)) {
            matched = true; break;
          }
        }
        if (type === 'characterData' && cfg.characterData) { matched = true; break; }
      }
      if (matched) {
        obs._records.push({
          type,
          target,
          addedNodes: new NodeList(() => (opts && opts.addedNodes) ? opts.addedNodes : []),
          removedNodes: new NodeList(() => (opts && opts.removedNodes) ? opts.removedNodes : []),
          previousSibling: (opts && opts.previousSibling) || null,
          nextSibling: (opts && opts.nextSibling) || null,
          attributeName: (opts && opts.attributeName) || null,
          attributeNamespace: null,
          oldValue: (opts && opts.oldValue !== undefined) ? opts.oldValue : null,
        });
        queuedAny = true;
      }
    }
    if (queuedAny && !_moScheduled) {
      _moScheduled = true;
      Promise.resolve().then(() => {
        _moScheduled = false;
        for (const obs of Array.from(_mutationObservers)) {
          if (obs._records.length > 0) {
            const recs = obs._records.splice(0);
            try { obs._cb.call(obs, recs, obs); } catch (e) {
              if (typeof g.__hokka_report_error === 'function') g.__hokka_report_error(e);
            }
          }
        }
      });
    }
  }

  class MutationObserver {
    constructor(cb) {
      if (typeof cb !== 'function') throw new TypeError("Failed to construct 'MutationObserver': callback must be a function");
      this._cb = cb;
      this._targets = new Map();
      this._records = [];
    }
    observe(target, options = {}) {
      if (!(target instanceof Node)) throw new TypeError("Failed to execute 'observe': parameter 1 is not of type 'Node'");
      const cfg = {
        childList: !!options.childList,
        attributes: !!options.attributes || !!options.attributeOldValue || Array.isArray(options.attributeFilter),
        characterData: !!options.characterData || !!options.characterDataOldValue,
        subtree: !!options.subtree,
        attributeOldValue: !!options.attributeOldValue,
        characterDataOldValue: !!options.characterDataOldValue,
        attributeFilter: Array.isArray(options.attributeFilter) ? options.attributeFilter.map(String) : null,
      };
      if (!cfg.childList && !cfg.attributes && !cfg.characterData) {
        throw new TypeError("Failed to execute 'observe': at least one of childList, attributes, or characterData must be true");
      }
      this._targets.set(target, cfg);
      _mutationObservers.add(this);
    }
    disconnect() {
      this._targets.clear();
      this._records.length = 0;
      _mutationObservers.delete(this);
    }
    takeRecords() {
      return this._records.splice(0);
    }
  }
  g.MutationObserver = MutationObserver;

  // --- Wrapper Identity Cache (WeakRef + FinalizationRegistry keyed by 64-bit Goose handle [M:HANDLE]) ---
  const wrapperCache = new Map();
  const pinnedWrappers = new Set();
  const wrapperFinalizer = (typeof FinalizationRegistry === 'function')
    ? new FinalizationRegistry((h) => {
        const ref = wrapperCache.get(h);
        if (ref && ref.deref() === undefined) wrapperCache.delete(h);
        // Destroy detached non-document Goose nodes once JS drops the last reference [M:I1].
        if (__hk_is_alive(h) && __hk_node_info(h, 1) === 0n && Number(__hk_node_info(h, 0)) !== K_DOC) {
          __hk_destroy_node(h);
        }
      })
    : null;
  let mainDoc = null;

  function getChildrenHandles(h) {
    const out = [];
    let ch = __hk_node_info(h, 2); // first_child
    while (ch !== 0n) {
      out.push(ch);
      ch = __hk_node_info(ch, 5); // next_sibling
    }
    return out;
  }

  function wrapHandle(h, ownerDocOverride) {
    if (!h || h === 0n) return null;
    if (!__hk_is_alive(h)) {
      wrapperCache.delete(h);
      return null;
    }
    const hitRef = wrapperCache.get(h);
    if (hitRef) {
      const hit = hitRef.deref();
      if (hit) return hit;
      wrapperCache.delete(h);
    }
    const kind = Number(__hk_node_info(h, 0));
    let node;
    if (kind === K_DOC) node = Object.create(Document.prototype);
    else if (kind === K_ELEM) {
      const ln = __hk_tag_name(h).toLowerCase();
      const ctor = HTML_TAG_CTORS[ln] || HTMLElement;
      node = Object.create(ctor.prototype);
    }
    else if (kind === K_TEXT) node = Object.create(Text.prototype);
    else if (kind === K_COMMENT) node = Object.create(Comment.prototype);
    else if (kind === K_DOCTYPE) node = Object.create(DocumentType.prototype);
    else if (kind === K_FRAG) node = Object.create(DocumentFragment.prototype);
    else if (kind === K_PI) node = Object.create(ProcessingInstruction.prototype);
    else node = Object.create(Node.prototype);

    node.__h = h;
    node.__hokka_handle = h;
    node._listeners = null;
    node._ownerDoc = (kind === K_DOC) ? null : (ownerDocOverride || mainDoc);
    if (kind === K_ELEM) {
      node._ns = HTML_NS;
      node._prefix = null;
      node._localName = __hk_tag_name(h).toLowerCase();
      node._styleProxy = null;
    } else if (kind === K_DOCTYPE) {
      node._publicId = '';
      node._systemId = '';
    } else if (kind === K_PI) {
      node._target = __hk_tag_name(h);
    } else if (kind === K_DOC) {
      node._isHtml = true;
      node._contentType = 'text/html';
    }
    if (typeof WeakRef === 'function') {
      wrapperCache.set(h, new WeakRef(node));
      if (wrapperFinalizer) wrapperFinalizer.register(node, h);
      if (kind === K_DOC) pinnedWrappers.add(node);
    } else {
      wrapperCache.set(h, { deref: () => node });
    }
    return node;
  }

  // --- Live NodeList & HTMLCollection ---
  class NodeList {
    constructor(getItems) {
      this._getItems = getItems;
      return new Proxy(this, {
        get(target, prop, receiver) {
          if (prop === 'length') return target._getItems().length;
          if (prop === Symbol.iterator) {
            return function*() {
              const items = target._getItems();
              for (let i = 0; i < items.length; i++) yield items[i];
            };
          }
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            const items = target._getItems();
            return items[Number(prop)];
          }
          return Reflect.get(target, prop, receiver);
        },
        has(target, prop) {
          if (prop === 'length') return true;
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            return Number(prop) < target._getItems().length;
          }
          return prop in target;
        },
        ownKeys(target) {
          const items = target._getItems();
          const keys = [];
          for (let i = 0; i < items.length; i++) keys.push(String(i));
          return keys;
        },
        getOwnPropertyDescriptor(target, prop) {
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            const items = target._getItems();
            const idx = Number(prop);
            if (idx < items.length) {
              return { value: items[idx], writable: false, enumerable: true, configurable: true };
            }
          }
          return Reflect.getOwnPropertyDescriptor(target, prop);
        }
      });
    }
    item(index) {
      const items = this._getItems();
      const idx = Number(index) >>> 0;
      return idx < items.length ? items[idx] : null;
    }
    forEach(cb, thisArg) {
      const items = this._getItems();
      for (let i = 0; i < items.length; i++) cb.call(thisArg, items[i], i, this);
    }
    entries() { return this._getItems().map((v, i) => [i, v])[Symbol.iterator](); }
    keys() { return this._getItems().map((_, i) => i)[Symbol.iterator](); }
    values() { return this._getItems()[Symbol.iterator](); }
  }

  class HTMLCollection extends NodeList {
    namedItem(name) {
      const key = String(name);
      if (!key) return null;
      for (const el of this._getItems()) {
        if (el.getAttribute('id') === key || el.getAttribute('name') === key) return el;
      }
      return null;
    }
  }

  // --- DOM Tree Algorithms (WHATWG DOM §4.2.3) ---
  function isParentNode(n) {
    const t = n.nodeType;
    return t === 9 || t === 11 || t === 1;
  }

  function hasElementChild(parent, except) {
    for (const ch of parent._childNodesArray()) {
      if (ch !== except && ch.nodeType === 1) return true;
    }
    return false;
  }

  function hasDoctypeChild(parent, except) {
    for (const ch of parent._childNodesArray()) {
      if (ch !== except && ch.nodeType === 10) return true;
    }
    return false;
  }

  function hasDoctypeFollowing(node) {
    let cur = node ? node.nextSibling : null;
    while (cur) {
      if (cur.nodeType === 10) return true;
      cur = cur.nextSibling;
    }
    return false;
  }

  function hasElementPreceding(parent, refChild) {
    let cur = parent.firstChild;
    while (cur && cur !== refChild) {
      if (cur.nodeType === 1) return true;
      cur = cur.nextSibling;
    }
    return false;
  }

  function ensurePreInsertionValidity(node, parent, child) {
    if (!isParentNode(parent)) throw domEx('HierarchyRequestError', 'Parent cannot have children.');
    // Node-type check first: a detached Attr has no Goose handle, so any
    // handle-taking query (contains) would fail before this rejection.
    const nt0 = node.nodeType;
    if (nt0 !== 11 && nt0 !== 10 && nt0 !== 1 && nt0 !== 3 && nt0 !== 4 && nt0 !== 7 && nt0 !== 8) {
      throw domEx('HierarchyRequestError', 'Node type cannot be inserted.');
    }
    if (node.contains(parent)) throw domEx('HierarchyRequestError', 'Cannot insert an ancestor into a descendant.');
    if (child !== null && child.parentNode !== parent) {
      throw domEx('NotFoundError', 'The node before which the new node is to be inserted is not a child of this node.');
    }
    const nt = node.nodeType;
    if (nt !== 11 && nt !== 10 && nt !== 1 && nt !== 3 && nt !== 4 && nt !== 7 && nt !== 8) {
      throw domEx('HierarchyRequestError', 'Node type cannot be inserted.');
    }
    if (((nt === 3 || nt === 4) && parent.nodeType === 9) || (nt === 10 && parent.nodeType !== 9)) {
      throw domEx('HierarchyRequestError', 'Invalid parent for this node type.');
    }
    if (parent.nodeType === 9) {
      if (nt === 11) {
        const kids = node._childNodesArray();
        let elems = 0;
        for (const k of kids) {
          if (k.nodeType === 3) throw domEx('HierarchyRequestError', 'Document cannot contain Text.');
          if (k.nodeType === 1) elems++;
        }
        if (elems > 1) throw domEx('HierarchyRequestError', 'Document cannot have multiple elements.');
        if (elems === 1) {
          if (hasElementChild(parent, null) || (child && child.nodeType === 10) || hasDoctypeFollowing(child)) {
            throw domEx('HierarchyRequestError', 'Invalid Document element insertion.');
          }
        }
      } else if (nt === 1) {
        if (hasElementChild(parent, null) || (child && child.nodeType === 10) || hasDoctypeFollowing(child)) {
          throw domEx('HierarchyRequestError', 'Document already has an element or doctype constraint violated.');
        }
      } else if (nt === 10) {
        if (hasDoctypeChild(parent, null) || (child && hasElementPreceding(parent, child)) || (!child && hasElementChild(parent, null))) {
          throw domEx('HierarchyRequestError', 'Document doctype constraint violated.');
        }
      }
    }
  }

  function ensureReplaceValidity(node, parent, child) {
    if (!isParentNode(parent)) throw domEx('HierarchyRequestError', 'Parent cannot have children.');
    const nt0r = node.nodeType;
    if (nt0r !== 11 && nt0r !== 10 && nt0r !== 1 && nt0r !== 3 && nt0r !== 4 && nt0r !== 7 && nt0r !== 8) {
      throw domEx('HierarchyRequestError', 'Node type cannot be inserted.');
    }
    if (node.contains(parent)) throw domEx('HierarchyRequestError', 'Cannot insert an ancestor into a descendant.');
    if (child.parentNode !== parent) throw domEx('NotFoundError', 'The node to be replaced is not a child of this node.');
    const nt = node.nodeType;
    if (nt !== 11 && nt !== 10 && nt !== 1 && nt !== 3 && nt !== 4 && nt !== 7 && nt !== 8) {
      throw domEx('HierarchyRequestError', 'Node type cannot be inserted.');
    }
    if (((nt === 3 || nt === 4) && parent.nodeType === 9) || (nt === 10 && parent.nodeType !== 9)) {
      throw domEx('HierarchyRequestError', 'Invalid parent for this node type.');
    }
    if (parent.nodeType === 9) {
      if (nt === 11) {
        const kids = node._childNodesArray();
        let elems = 0;
        for (const k of kids) {
          if (k.nodeType === 3) throw domEx('HierarchyRequestError', 'Document cannot contain Text.');
          if (k.nodeType === 1) elems++;
        }
        if (elems > 1) throw domEx('HierarchyRequestError', 'Document cannot have multiple elements.');
        if (elems === 1) {
          if (hasElementChild(parent, child) || hasDoctypeFollowing(child)) {
            throw domEx('HierarchyRequestError', 'Invalid Document element replacement.');
          }
        }
      } else if (nt === 1) {
        if (hasElementChild(parent, child) || hasDoctypeFollowing(child)) {
          throw domEx('HierarchyRequestError', 'Document element replacement constraint violated.');
        }
      } else if (nt === 10) {
        if (hasDoctypeChild(parent, child) || hasElementPreceding(parent, child)) {
          throw domEx('HierarchyRequestError', 'Document doctype replacement constraint violated.');
        }
      }
    }
  }

  function adoptSubtree(node, doc) {
    if (node.nodeType === 9) return;
    node._ownerDoc = doc;
    for (const ch of node._childNodesArray()) adoptSubtree(ch, doc);
  }

  // --- Node ---
  class Node extends EventTarget {
    constructor() { throw new TypeError('Illegal constructor'); }
    _childNodesArray() {
      return getChildrenHandles(this.__h).map(h => wrapHandle(h, this.nodeType === 9 ? this : this._ownerDoc));
    }
    get nodeType() {
      if (this._isCdata) return 4;
      const k = Number(__hk_node_info(this.__h, 0));
      if (k === K_ELEM) return 1;
      if (k === K_TEXT) return 3;
      if (k === K_PI) return 7;
      if (k === K_COMMENT) return 8;
      if (k === K_DOC) return 9;
      if (k === K_DOCTYPE) return 10;
      if (k === K_FRAG) return 11;
      return 0;
    }
    get nodeName() {
      const t = this.nodeType;
      if (t === 1) return this.tagName;
      if (t === 3) return '#text';
      if (t === 4) return '#cdata-section';
      if (t === 7) return this._target || '';
      if (t === 8) return '#comment';
      if (t === 9) return '#document';
      if (t === 10) return this.name;
      if (t === 11) return '#document-fragment';
      return '';
    }
    get nodeValue() {
      const t = this.nodeType;
      if (t === 3 || t === 4 || t === 7 || t === 8) return __hk_data_op(0, this.__h, '');
      return null;
    }
    set nodeValue(v) {
      const t = this.nodeType;
      if (t === 3 || t === 4 || t === 7 || t === 8) {
        __hk_data_op(1, this.__h, (v === null || v === undefined) ? '' : String(v));
      }
    }
    get textContent() {
      const t = this.nodeType;
      if (t === 9 || t === 10) return null;
      if (t === 3 || t === 4 || t === 7 || t === 8) return __hk_data_op(0, this.__h, '');
      return __hk_get_text(this.__h);
    }
    set textContent(v) {
      const t = this.nodeType;
      if (t === 9 || t === 10) return;
      const str = (v === null || v === undefined) ? '' : String(v);
      if (t === 3 || t === 4 || t === 7 || t === 8) {
        __hk_data_op(1, this.__h, str);
        return;
      }
      __hk_set_text(this.__h, str);
      // HTML: a non-dirty textarea's value tracks its children, and
      // replacing them resets its text-field selection to 0 (#textFieldSelection).
      if (this instanceof HTMLTextAreaElement && !this._dirtyValue) {
        this._tfSelStart = 0;
        this._tfSelEnd = 0;
      }
    }
    get ownerDocument() {
      return this.nodeType === 9 ? null : (this._ownerDoc || mainDoc);
    }
    get parentNode() {
      return wrapHandle(__hk_node_info(this.__h, 1), this._ownerDoc);
    }
    get parentElement() {
      const p = this.parentNode;
      return (p && p.nodeType === 1) ? p : null;
    }
    get firstChild() {
      return wrapHandle(__hk_node_info(this.__h, 2), this.nodeType === 9 ? this : this._ownerDoc);
    }
    get lastChild() {
      return wrapHandle(__hk_node_info(this.__h, 3), this.nodeType === 9 ? this : this._ownerDoc);
    }
    get previousSibling() {
      return wrapHandle(__hk_node_info(this.__h, 4), this._ownerDoc);
    }
    get nextSibling() {
      return wrapHandle(__hk_node_info(this.__h, 5), this._ownerDoc);
    }
    get childNodes() {
      if (!this._childNodesList) {
        this._childNodesList = new NodeList(() => this._childNodesArray());
      }
      return this._childNodesList;
    }
    get isConnected() {
      let cur = this;
      while (cur.parentNode) cur = cur.parentNode;
      return cur.nodeType === 9;
    }
    get baseURI() { return g.document ? g.document.URL : 'about:blank'; }
    get referrer() { return ''; }
    get characterSet() { return 'UTF-8'; }
    get charset() { return 'UTF-8'; }
    get compatMode() { return 'CSS1Compat'; }
    hasChildNodes() { return __hk_node_info(this.__h, 2) !== 0n; }
    getRootNode() {
      let cur = this;
      while (cur.parentNode) cur = cur.parentNode;
      return cur;
    }
    contains(other) {
      if (other === null || other === undefined) return false;
      if (!(other instanceof Node)) throw new TypeError("Failed to execute 'contains': parameter 1 is not of type 'Node'");
      return __hk_tree_op(2, this.__h, other.__h, 0n) !== 0;
    }
    insertBefore(node, child) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'insertBefore': 2 arguments required");
      if (!(node instanceof Node)) throw new TypeError("Failed to execute 'insertBefore': parameter 1 is not of type 'Node'");
      const ref = (child === null || child === undefined) ? null : child;
      if (ref !== null && !(ref instanceof Node)) {
        throw new TypeError("Failed to execute 'insertBefore': parameter 2 is not of type 'Node'");
      }
      ensurePreInsertionValidity(node, this, ref);
      const targetDoc = this.nodeType === 9 ? this : this._ownerDoc;
      let refNode = ref;
      if (refNode === node) refNode = node.nextSibling;
      const refH = refNode ? refNode.__h : 0n;
      const prevSib = refNode ? refNode.previousSibling : this.lastChild;
      const added = [];
      if (node.nodeType === 11) {
        const kids = node._childNodesArray();
        for (const k of kids) {
          adoptSubtree(k, targetDoc);
          __hk_tree_op(0, this.__h, k.__h, refH);
          added.push(k);
        }
      } else {
        adoptSubtree(node, targetDoc);
        __hk_tree_op(0, this.__h, node.__h, refH);
        added.push(node);
      }
      if (added.length > 0) {
        _notifyMutation('childList', this, { addedNodes: added, previousSibling: prevSib, nextSibling: refNode });
      }
      // HTMLStyleElement/HTMLLinkElement: inserting a stylesheet element
      // fires a `load` event (queued as a task), which WPT layer/cssom
      // tests await via style.addEventListener('load', ...). The sheet is
      // already readable synchronously; the event is the async signal.
      for (const addedNode of added) {
        const tag = (addedNode && addedNode._localName) || '';
        if (tag === 'style' || tag === 'link') {
          const loadTarget = addedNode;
          g.setTimeout(() => {
            const loadEvent = new Event('load', { bubbles: false });
            loadEvent._isTrusted = true;
            loadTarget.dispatchEvent(loadEvent);
          }, 0);
        }
      }
      return node;
    }
    appendChild(node) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'appendChild': 1 argument required");
      // Attr (nodeType 2) is a Node subclass in the IDL hierarchy, but the DOM
      // tree algorithm rejects it below with HierarchyRequestError.
      if (!(node instanceof Node)) throw new TypeError("Failed to execute 'appendChild': parameter 1 is not of type 'Node'");
      return this.insertBefore(node, null);
    }
    removeChild(child) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'removeChild': 1 argument required");
      if (!(child instanceof Node)) throw new TypeError("Failed to execute 'removeChild': parameter 1 is not of type 'Node'");
      if (child.parentNode !== this) {
        throw domEx('NotFoundError', 'The node to be removed is not a child of this node.');
      }
      const prevSib = child.previousSibling;
      const nextSib = child.nextSibling;
      __hk_tree_op(1, this.__h, child.__h, 0n);
      if (_activeElement === child) _activeElement = null;
      // HTML: removing a child of a non-dirty textarea resets its selection.
      if (this instanceof HTMLTextAreaElement && !this._dirtyValue) {
        this._tfSelStart = 0;
        this._tfSelEnd = 0;
      }
      _notifyMutation('childList', this, { removedNodes: [child], previousSibling: prevSib, nextSibling: nextSib });
      return child;
    }
    replaceChild(node, child) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'replaceChild': 2 arguments required");
      if (!(node instanceof Node)) throw new TypeError("Failed to execute 'replaceChild': parameter 1 is not of type 'Node'");
      if (!(child instanceof Node)) throw new TypeError("Failed to execute 'replaceChild': parameter 2 is not of type 'Node'");
      ensureReplaceValidity(node, this, child);
      let refNode = child.nextSibling;
      if (refNode === node) refNode = node.nextSibling;
      if (child !== node) {
        __hk_tree_op(1, this.__h, child.__h, 0n);
      }
      const targetDoc = this.nodeType === 9 ? this : this._ownerDoc;
      const refH = refNode ? refNode.__h : 0n;
      if (node.nodeType === 11) {
        const kids = node._childNodesArray();
        for (const k of kids) {
          adoptSubtree(k, targetDoc);
          __hk_tree_op(0, this.__h, k.__h, refH);
        }
      } else if (child !== node) {
        adoptSubtree(node, targetDoc);
        __hk_tree_op(0, this.__h, node.__h, refH);
      }
      return child;
    }
    cloneNode(deep = false) {
      const doc = this.nodeType === 9 ? this : (this._ownerDoc || mainDoc);
      let copy;
      const t = this.nodeType;
      if (t === 1) {
        copy = doc.createElementNS(this._ns, this._prefix ? (this._prefix + ':' + this._localName) : this._localName);
        const cnt = Number(__hk_node_info(this.__h, 6));
        for (let i = 0; i < cnt; i++) {
          const an = __hk_attr_at(0, this.__h, i);
          const av = __hk_attr_at(1, this.__h, i);
          __hk_set_attr(copy.__h, an, av);
        }
      } else if (t === 3) {
        copy = doc.createTextNode(this.data);
      } else if (t === 8) {
        copy = doc.createComment(this.data);
      } else if (t === 11) {
        copy = doc.createDocumentFragment();
      } else if (t === 10) {
        copy = doc.implementation.createDocumentType(this.name, this.publicId, this.systemId);
      } else if (t === 7) {
        copy = doc.createProcessingInstruction(this.target, this.data);
      } else {
        copy = new Document();
        copy._isHtml = this._isHtml;
        copy._contentType = this._contentType;
      }
      if (deep) {
        for (const ch of this._childNodesArray()) copy.appendChild(ch.cloneNode(true));
      }
      return copy;
    }
    normalize() {
      let cur = this.firstChild;
      while (cur) {
        const next = cur.nextSibling;
        if (cur.nodeType === 3) {
          if (cur.data.length === 0) {
            this.removeChild(cur);
          } else {
            let n = cur.nextSibling;
            while (n && n.nodeType === 3) {
              cur.appendData(n.data);
              const after = n.nextSibling;
              this.removeChild(n);
              n = after;
            }
          }
        } else if (cur.hasChildNodes()) {
          cur.normalize();
        }
        cur = next;
      }
    }
    isSameNode(other) { return this === other; }
    compareDocumentPosition(other) {
      if (!(other instanceof Node)) throw new TypeError("parameter 1 is not of type 'Node'");
      if (this === other) return 0;
      if (this.getRootNode() !== other.getRootNode()) return 1 | 32 | (this.__h < other.__h ? 4 : 2);
      if (this.contains(other)) return 16 | 4;
      if (other.contains(this)) return 8 | 2;
      // Tree-order walk from shared root.
      const order = [];
      (function walk(n) {
        order.push(n);
        for (const c of n._childNodesArray()) walk(c);
      })(this.getRootNode());
      return order.indexOf(this) < order.indexOf(other) ? 4 : 2;
    }
  }
  Object.assign(Node, {
    ELEMENT_NODE: 1, ATTRIBUTE_NODE: 2, TEXT_NODE: 3, CDATA_SECTION_NODE: 4,
    ENTITY_REFERENCE_NODE: 5, ENTITY_NODE: 6, PROCESSING_INSTRUCTION_NODE: 7,
    COMMENT_NODE: 8, DOCUMENT_NODE: 9, DOCUMENT_TYPE_NODE: 10,
    DOCUMENT_FRAGMENT_NODE: 11, NOTATION_NODE: 12,
    DOCUMENT_POSITION_DISCONNECTED: 1, DOCUMENT_POSITION_PRECEDING: 2,
    DOCUMENT_POSITION_FOLLOWING: 4, DOCUMENT_POSITION_CONTAINS: 8,
    DOCUMENT_POSITION_CONTAINED_BY: 16, DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC: 32
  });
  Object.assign(Node.prototype, {
    ELEMENT_NODE: 1, ATTRIBUTE_NODE: 2, TEXT_NODE: 3, CDATA_SECTION_NODE: 4,
    ENTITY_REFERENCE_NODE: 5, ENTITY_NODE: 6, PROCESSING_INSTRUCTION_NODE: 7,
    COMMENT_NODE: 8, DOCUMENT_NODE: 9, DOCUMENT_TYPE_NODE: 10,
    DOCUMENT_FRAGMENT_NODE: 11, NOTATION_NODE: 12,
    DOCUMENT_POSITION_DISCONNECTED: 1, DOCUMENT_POSITION_PRECEDING: 2,
    DOCUMENT_POSITION_FOLLOWING: 4, DOCUMENT_POSITION_CONTAINS: 8,
    DOCUMENT_POSITION_CONTAINED_BY: 16, DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC: 32
  });

  // --- CharacterData, Text, Comment, ProcessingInstruction, DocumentType ---
  class CharacterData extends Node {
    get data() { return __hk_data_op(0, this.__h, ''); }
    set data(v) {
      const oldVal = __hk_data_op(0, this.__h, '');
      __hk_data_op(1, this.__h, (v === null || v === undefined) ? '' : String(v));
      _notifyMutation('characterData', this, { oldValue: oldVal });
      // HTML: a non-dirty textarea's value tracks its children; replacing
      // the text resets selection to 0, an equivalent rewrite keeps it.
      if (this.nodeType === 3) {
        const par = this.parentNode;
        if (par instanceof HTMLTextAreaElement && !par._dirtyValue) {
          if (_tfNormTextarea(oldVal) !== _tfNormTextarea((v === null || v === undefined) ? '' : String(v))) {
            par._tfSelStart = 0;
            par._tfSelEnd = 0;
          }
        }
      }
    }
    get length() { return this.data.length; }
    substringData(offset, count) {
      const d = this.data;
      const off = Number(offset) >>> 0;
      const cnt = Number(count) >>> 0;
      if (off > d.length) throw domEx('IndexSizeError', 'Offset exceeds length.');
      return d.slice(off, off + cnt);
    }
    appendData(data) { this.data = this.data + String(data); }
    insertData(offset, data) { this.replaceData(offset, 0, data); }
    deleteData(offset, count) { this.replaceData(offset, count, ''); }
    replaceData(offset, count, data) {
      const d = this.data;
      const off = Number(offset) >>> 0;
      const cnt = Number(count) >>> 0;
      if (off > d.length) throw domEx('IndexSizeError', 'Offset exceeds length.');
      this.data = d.slice(0, off) + String(data) + d.slice(off + cnt);
    }
    remove() { if (this.parentNode) this.parentNode.removeChild(this); }
  }

  class Text extends CharacterData {
    constructor(data = '') {
      const str = arguments.length === 0 ? '' : String(data);
      const h = __hk_create_node(K_TEXT, '', str);
      const obj = wrapHandle(h, mainDoc);
      return obj;
    }
    get wholeText() {
      let start = this;
      while (start.previousSibling && start.previousSibling.nodeType === 3) start = start.previousSibling;
      let out = '', cur = start;
      while (cur && cur.nodeType === 3) { out += cur.data; cur = cur.nextSibling; }
      return out;
    }
    splitText(offset) {
      const d = this.data;
      const off = Number(offset) >>> 0;
      if (off > d.length) throw domEx('IndexSizeError', 'Offset exceeds length.');
      const tail = d.slice(off);
      const newNode = (this._ownerDoc || mainDoc).createTextNode(tail);
      if (this.parentNode) this.parentNode.insertBefore(newNode, this.nextSibling);
      this.data = d.slice(0, off);
      return newNode;
    }
  }

  class CDATASection extends Text {}

  class Comment extends CharacterData {
    constructor(data = '') {
      const str = arguments.length === 0 ? '' : String(data);
      const h = __hk_create_node(K_COMMENT, '', str);
      const obj = wrapHandle(h, mainDoc);
      return obj;
    }
  }

  // --- ProcessingInstruction pseudo-attributes (WHATWG DOM §ProcessingInstruction;
  // xml-stylesheet §"Parsing pseudo-attributes") ---
  // A PI's data is a pseudo-attribute list. It is only well-formed when the
  // WHOLE string matches PseudoAtts and no name repeats; otherwise the PI
  // has no attributes at all while its data stays verbatim.
  function _xmlIsChar(cp) {
    return cp === 0x9 || cp === 0xA || cp === 0xD ||
      (cp >= 0x20 && cp <= 0xD7FF) ||
      (cp >= 0xE000 && cp <= 0xFFFD) ||
      (cp >= 0x10000 && cp <= 0x10FFFF);
  }
  function _xmlIsNameStart(cp) {
    return cp === 0x3A || (cp >= 0x41 && cp <= 0x5A) || cp === 0x5F || (cp >= 0x61 && cp <= 0x7A) ||
      (cp >= 0xC0 && cp <= 0xD6) || (cp >= 0xD8 && cp <= 0xF6) || (cp >= 0xF8 && cp <= 0x2FF) ||
      (cp >= 0x370 && cp <= 0x37D) || (cp >= 0x37F && cp <= 0x1FFF) ||
      (cp >= 0x200C && cp <= 0x200D) || (cp >= 0x2070 && cp <= 0x218F) ||
      (cp >= 0x2C00 && cp <= 0x2FEF) || (cp >= 0x3001 && cp <= 0xD7FF) ||
      (cp >= 0xF900 && cp <= 0xFDCF) || (cp >= 0xFDF0 && cp <= 0xFFFD) ||
      (cp >= 0x10000 && cp <= 0xEFFFF);
  }
  function _xmlIsNameChar(cp) {
    return _xmlIsNameStart(cp) || cp === 0x2D || cp === 0x2E ||
      (cp >= 0x30 && cp <= 0x39) || cp === 0xB7 ||
      (cp >= 0x300 && cp <= 0x36F) || (cp >= 0x203F && cp <= 0x2040);
  }
  function _isXmlName(str) {
    const s = String(str);
    if (!s) return false;
    let first = true;
    for (let i = 0; i < s.length;) {
      const cp = s.codePointAt(i);
      if (first ? !_xmlIsNameStart(cp) : !_xmlIsNameChar(cp)) return false;
      first = false;
      i += cp > 0xFFFF ? 2 : 1;
    }
    return true;
  }
  function _isXmlCharString(str) {
    const s = String(str);
    for (let i = 0; i < s.length;) {
      const cp = s.codePointAt(i);
      if (!_xmlIsChar(cp)) return false;
      i += cp > 0xFFFF ? 2 : 1;
    }
    return true;
  }
  function _parsePiPseudoAttrs(data) {
    const src = String(data === null || data === undefined ? '' : data);
    if (src.includes('\0')) return null;
    const attrs = [];
    const seen = new Set();
    let i = 0;
    const n = src.length;
    const isWs = ch => ch === ' ' || ch === '\t' || ch === '\n' || ch === '\r';
    const skipWs = () => { while (i < n && isWs(src[i])) i++; };
    skipWs();
    while (i < n) {
      const nameStart = i;
      while (i < n && !isWs(src[i]) && src[i] !== '=') {
        i += src.codePointAt(i) > 0xFFFF ? 2 : 1;
      }
      const name = src.slice(nameStart, i);
      if (!_isXmlName(name)) return null;
      if (seen.has(name)) return null;
      skipWs();
      if (i >= n || src[i] !== '=') return null;
      i++;
      skipWs();
      if (i >= n || (src[i] !== '"' && src[i] !== "'")) return null;
      const quote = src[i];
      i++;
      let value = '';
      let closed = false;
      while (i < n) {
        const ch = src[i];
        if (ch === quote) { closed = true; i++; break; }
        if (ch === '<') return null;
        if (ch === '&') {
          const semi = src.indexOf(';', i);
          if (semi < 0) return null;
          const ref = src.slice(i + 1, semi);
          if (ref.startsWith('#x')) {
            const hex = ref.slice(2);
            if (!/^[0-9a-fA-F]+$/.test(hex)) return null;
            const cp = parseInt(hex, 16);
            if (!_xmlIsChar(cp)) return null;
            value += String.fromCodePoint(cp);
          } else if (ref.startsWith('#')) {
            const dec = ref.slice(1);
            if (!/^[0-9]+$/.test(dec)) return null;
            const cp = parseInt(dec, 10);
            if (!_xmlIsChar(cp)) return null;
            value += String.fromCodePoint(cp);
          } else {
            const entities = { amp: '&', lt: '<', gt: '>', quot: '"', apos: "'" };
            if (!(ref in entities)) return null;
            value += entities[ref];
          }
          i = semi + 1;
          continue;
        }
        const cp = src.codePointAt(i);
        if (!_xmlIsChar(cp)) return null;
        value += String.fromCodePoint(cp);
        i += cp > 0xFFFF ? 2 : 1;
      }
      if (!closed) return null;
      seen.add(name);
      attrs.push({ name, value });
      if (i < n && !isWs(src[i])) return null;
      skipWs();
    }
    return attrs;
  }
  function _escapePiAttrValue(value) {
    return String(value)
      .replace(/&/g, '&amp;')
      .replace(/"/g, '&quot;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;');
  }
  function _serializePiAttrs(attrs) {
    return attrs.map(a => a.name + '="' + _escapePiAttrValue(a.value) + '"').join(' ');
  }
  function _piCurrentAttrs(pi) {
    return _parsePiPseudoAttrs(pi.data) || [];
  }
  function _piWriteAttrs(pi, attrs) {
    const oldVal = pi.data;
    const text = _serializePiAttrs(attrs);
    __hk_data_op(1, pi.__h, text);
    _notifyMutation('characterData', pi, { oldValue: oldVal });
  }

  class ProcessingInstruction extends CharacterData {
    get target() { return this._target || ''; }
    getAttribute(name) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'getAttribute': 1 argument required");
      const parsed = _parsePiPseudoAttrs(this.data);
      if (!parsed) return null;
      const found = parsed.find(a => a.name === String(name));
      return found ? found.value : null;
    }
    hasAttribute(name) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'hasAttribute': 1 argument required");
      const parsed = _parsePiPseudoAttrs(this.data);
      if (!parsed) return false;
      return parsed.some(a => a.name === String(name));
    }
    hasAttributes() {
      const parsed = _parsePiPseudoAttrs(this.data);
      return !!parsed && parsed.length > 0;
    }
    getAttributeNames() {
      const parsed = _parsePiPseudoAttrs(this.data);
      return parsed ? parsed.map(a => a.name) : [];
    }
    setAttribute(name, value) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'setAttribute': 2 arguments required");
      const n = String(name);
      const v = String(value);
      if (!_isXmlName(n)) throw domEx('InvalidCharacterError', `Invalid attribute name: ${n}`);
      if (!_isXmlCharString(v)) throw domEx('InvalidCharacterError', 'Invalid attribute value: contains a character not allowed in XML');
      const attrs = _piCurrentAttrs(this);
      const at = attrs.findIndex(a => a.name === n);
      if (at >= 0) attrs[at] = { name: n, value: v };
      else attrs.push({ name: n, value: v });
      _piWriteAttrs(this, attrs);
    }
    removeAttribute(name) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'removeAttribute': 1 argument required");
      const parsed = _parsePiPseudoAttrs(this.data);
      if (!parsed) return;
      const n = String(name);
      const at = parsed.findIndex(a => a.name === n);
      if (at < 0) return;
      parsed.splice(at, 1);
      _piWriteAttrs(this, parsed);
    }
    toggleAttribute(name, force) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'toggleAttribute': 1 argument required");
      const n = String(name);
      if (!_isXmlName(n)) throw domEx('InvalidCharacterError', `Invalid attribute name: ${n}`);
      const parsed = _parsePiPseudoAttrs(this.data);
      const attrs = parsed || [];
      const has = parsed ? attrs.some(a => a.name === n) : false;
      const want = force !== undefined ? !!force : !has;
      if (want && !has) {
        attrs.push({ name: n, value: '' });
        _piWriteAttrs(this, attrs);
      } else if (!want && has) {
        const at = attrs.findIndex(a => a.name === n);
        if (at >= 0) attrs.splice(at, 1);
        _piWriteAttrs(this, attrs);
      }
      return want;
    }
  }

  class DocumentType extends Node {
    get name() { return __hk_data_op(0, this.__h, ''); }
    get publicId() { return this._publicId || ''; }
    get systemId() { return this._systemId || ''; }
    remove() { if (this.parentNode) this.parentNode.removeChild(this); }
  }

  // --- Shared ParentNode query helpers (tree-order walks over Goose handles) ---
  function walkElements(root, fn) {
    let ch = root.firstChild;
    while (ch) {
      if (ch.nodeType === 1) {
        fn(ch);
        walkElements(ch, fn);
      }
      ch = ch.nextSibling;
    }
  }

  function matchesSimpleSelector(el, sel) {
    const s = sel.trim();
    if (!s) return false;
    if (s === '*') return true;
    if (s.includes(',')) return s.split(',').some(p => matchesSimpleSelector(el, p));
    // Handle descendant/child combinators from right to left.
    const parts = s.split(/\s+/);
    if (parts.length > 1) {
      if (!matchesCompound(el, parts[parts.length - 1])) return false;
      let idx = parts.length - 2;
      let cur = el.parentElement;
      while (idx >= 0 && cur) {
        if (parts[idx] === '>') {
          idx--;
          if (!matchesCompound(cur, parts[idx])) return false;
          idx--;
          cur = cur.parentElement;
        } else {
          if (matchesCompound(cur, parts[idx])) idx--;
          cur = cur.parentElement;
        }
      }
      return idx < 0;
    }
    return matchesCompound(el, s);
  }

  function matchesCompound(el, s) {
    // Parse tag, #id, .class, [attr], [attr=val].
    let rest = s;
    const tagM = rest.match(/^[A-Za-z0-9_-]+/);
    if (tagM) {
      if (el._localName.toLowerCase() !== tagM[0].toLowerCase()) return false;
      rest = rest.slice(tagM[0].length);
    } else if (rest.startsWith('*')) {
      rest = rest.slice(1);
    }
    while (rest.length > 0) {
      if (rest[0] === '#') {
        const m = rest.slice(1).match(/^[^\s.#\[:]+/);
        if (!m || el.getAttribute('id') !== m[0]) return false;
        rest = rest.slice(1 + m[0].length);
      } else if (rest[0] === '.') {
        const m = rest.slice(1).match(/^[^\s.#\[:]+/);
        if (!m) return false;
        const cls = (el.getAttribute('class') || '').split(/\s+/);
        if (!cls.includes(m[0])) return false;
        rest = rest.slice(1 + m[0].length);
      } else if (rest[0] === '[') {
        const end = rest.indexOf(']');
        if (end < 0) return false;
        const inside = rest.slice(1, end);
        const eq = inside.indexOf('=');
        if (eq < 0) {
          if (!el.hasAttribute(inside.trim())) return false;
        } else {
          const an = inside.slice(0, eq).trim();
          const av = inside.slice(eq + 1).trim().replace(/^["']|["']$/g, '');
          if (el.getAttribute(an) !== av) return false;
        }
        rest = rest.slice(end + 1);
      } else {
        return false;
      }
    }
    return true;
  }

  function queryAllIn(root, sel) {
    const out = [];
    walkElements(root, el => { if (matchesSimpleSelector(el, sel)) out.push(el); });
    return out;
  }

  function getByTagIn(root, tag) {
    const q = String(tag);
    const isWild = q === '*';
    const isHtmlDoc = (root.nodeType === 9 ? root : (root._ownerDoc || mainDoc))._isHtml;
    const qLower = q.toLowerCase();
    const out = [];
    walkElements(root, el => {
      if (isWild) { out.push(el); return; }
      const qn = el._prefix ? (el._prefix + ':' + el._localName) : el._localName;
      if (isHtmlDoc && el._ns === HTML_NS) {
        if (qn.toLowerCase() === qLower) out.push(el);
      } else if (qn === q) {
        out.push(el);
      }
    });
    return out;
  }

  function getByClassIn(root, names) {
    const want = String(names).trim().split(/\s+/).filter(Boolean);
    if (want.length === 0) return [];
    const out = [];
    walkElements(root, el => {
      const have = (el.getAttribute('class') || '').split(/\s+/);
      if (want.every(c => have.includes(c))) out.push(el);
    });
    return out;
  }

  function convertNodesOrStrings(doc, args) {
    if (args.length === 1) {
      const a = args[0];
      return (a instanceof Node) ? a : doc.createTextNode(String(a));
    }
    const frag = doc.createDocumentFragment();
    for (const a of args) {
      frag.appendChild((a instanceof Node) ? a : doc.createTextNode(String(a)));
    }
    return frag;
  }

  // --- DocumentFragment ---
  class DocumentFragment extends Node {
    constructor() {
      const h = __hk_create_node(K_FRAG, '', '');
      return wrapHandle(h, mainDoc);
    }
    get children() { return new HTMLCollection(() => this._childNodesArray().filter(n => n.nodeType === 1)); }
    get firstElementChild() { return this._childNodesArray().find(n => n.nodeType === 1) || null; }
    get lastElementChild() {
      const kids = this._childNodesArray().filter(n => n.nodeType === 1);
      return kids.length ? kids[kids.length - 1] : null;
    }
    get childElementCount() { return this._childNodesArray().filter(n => n.nodeType === 1).length; }
    getElementById(id) {
      const s = String(id);
      if (!s) {
        _recordNullOrigin(`fragment.getElementById(${JSON.stringify(s)})`);
        return null;
      }
      const res = wrapHandle(__hk_find_by_id_in(this.__h, s), this._ownerDoc);
      if (!res) _recordNullOrigin(`fragment.getElementById(${JSON.stringify(s)})`);
      return res;
    }
    querySelector(sel) {
      const s = String(sel);
      const r = queryAllIn(this, s);
      if (!r.length) {
        _recordNullOrigin(`fragment.querySelector(${JSON.stringify(s)})`);
        return null;
      }
      return r[0];
    }
    querySelectorAll(sel) { const snap = queryAllIn(this, String(sel)); return new NodeList(() => snap); }
    append(...nodes) { this.appendChild(convertNodesOrStrings(this, nodes)); }
    prepend(...nodes) { this.insertBefore(convertNodesOrStrings(this, nodes), this.firstChild); }
    replaceChildren(...nodes) {
      const frag = convertNodesOrStrings(this, nodes);
      while (this.firstChild) this.removeChild(this.firstChild);
      if (nodes.length > 0) this.appendChild(frag);
    }
    append(...nodes) { this.appendChild(convertNodesOrStrings(this._ownerDoc || mainDoc, nodes)); }
    prepend(...nodes) { this.insertBefore(convertNodesOrStrings(this._ownerDoc || mainDoc, nodes), this.firstChild); }
    replaceChildren(...nodes) {
      const frag = convertNodesOrStrings(this._ownerDoc || mainDoc, nodes);
      while (this.firstChild) this.removeChild(this.firstChild);
      if (nodes.length > 0) this.appendChild(frag);
    }
  }

  // --- CSSStyleDeclaration backed by the style attribute (CSSOM §CSSStyleDeclaration) ---
  // The declaration block IS the element's `style` content attribute. Every
  // read parses the attribute fresh; every write serializes back to it, so
  // setAttribute('style', …) and style.* mutations stay in sync both ways.
  function _cssNameKey(name) {
    const s = String(name);
    return s.startsWith('--') ? s : s.toLowerCase();
  }
  function _camelizeCssProperty(kebab) {
    if (kebab.startsWith('--')) return kebab;
    return kebab.replace(/-([a-zA-Z])/g, (_m, c) => c.toUpperCase())
      .replace(/^ms-/, 'ms');
  }
  function _kebabizeCssProperty(camel) {
    const s = String(camel);
    if (s.startsWith('--')) return s;
    let out = s.replace(/[A-Z]/g, m => '-' + m.toLowerCase());
    if (out.startsWith('-webkit-')) out = out.slice(1);
    if (out.startsWith('-moz-') || out.startsWith('-o-')) out = out.slice(1);
    return out;
  }
  function _parseDeclarationBlock(text) {
    const decls = [];
    const src = String(text || '');
    let depth = 0, quote = null, start = 0;
    const flush = (end) => {
      const chunk = src.slice(start, end);
      const ci = chunk.indexOf(':');
      if (ci < 0) return;
      const name = chunk.slice(0, ci).trim();
      if (!name) return;
      let value = chunk.slice(ci + 1).trim();
      let priority = '';
      const pm = /!\s*important\s*$/i.exec(value);
      if (pm) {
        priority = 'important';
        value = value.slice(0, pm.index).trim();
      }
      const key = _cssNameKey(name);
      const at = decls.findIndex(d => d.key === key);
      const rec = { name, key, value, priority };
      if (at >= 0) decls[at] = rec; else decls.push(rec);
    };
    for (let i = 0; i < src.length; i++) {
      const ch = src[i];
      if (quote) {
        if (ch === quote && src[i - 1] !== '\\') quote = null;
        continue;
      }
      if (ch === '"' || ch === "'") { quote = ch; continue; }
      if (ch === '(' || ch === '[' || ch === '{') depth++;
      else if (ch === ')' || ch === ']' || ch === '}') { if (depth > 0) depth--; }
      else if (ch === ';' && depth === 0) { flush(i); start = i + 1; }
    }
    flush(src.length);
    return decls;
  }
  function _serializeDeclarationBlock(decls) {
    return decls.map(d => d.name + ': ' + d.value + (d.priority ? ' !important' : '')).join('; ');
  }
  function _readStyleDecls(el) {
    const raw = (typeof __hk_get_attr === 'function') ? __hk_get_attr(el.__h, 'style') : '';
    return _parseDeclarationBlock(raw || '');
  }
  function _writeStyleDecls(el, decls) {
    const text = _serializeDeclarationBlock(decls);
    if (text) {
      __hk_set_attr(el.__h, 'style', text);
    } else {
      __hk_attr_mut(1, el.__h, 'style');
    }
    _markLayoutDirty();
  }
  function _csscamelToKebabKey(camel) {
    return _cssNameKey(_kebabizeCssProperty(camel));
  }

  // CSSStyleDeclaration cannot be constructed directly (CSSOM §CSSStyleDeclaration).
  class CSSStyleDeclaration {
    constructor() { throw new TypeError('Illegal constructor'); }
  }
  Object.defineProperty(CSSStyleDeclaration.prototype, Symbol.toStringTag, { value: 'CSSStyleDeclaration' });

  // Appearance value grammar (css-ui-4 §appearance): `auto | none` plus the
  // compat keywords. Invalid values are dropped, as a browser drops them.
  const _APPEARANCE_KEYWORDS = new Set([
    'auto', 'none', 'button', 'checkbox', 'listbox', 'menulist', 'meter',
    'progress-bar', 'radio', 'searchfield', 'textarea', 'textfield', 'menulist-button',
  ]);
  const _CSS_WIDE_KEYWORDS = new Set(['initial', 'inherit', 'unset', 'revert', 'revert-layer']);
  function _isValidAppearanceValue(value) {
    const v = String(value).trim().toLowerCase();
    if (!v) return false;
    if (v.includes('var(') || v.includes('calc(')) return true;
    return _APPEARANCE_KEYWORDS.has(v) || _CSS_WIDE_KEYWORDS.has(v);
  }
  function _cssValueAccepted(kebabKey, value) {
    if (kebabKey === 'appearance' || kebabKey === '-webkit-appearance') {
      return _isValidAppearanceValue(value);
    }
    // Alignment properties (css-align-3): a value is one position keyword,
    // one distribution keyword, an overflow-qualified position, a legacy
    // keyword, or a two-keyword combination drawn from disjoint classes.
    // Combinations inside one class (or repeated classes) are invalid.
    if (kebabKey === 'align-content' || kebabKey === 'justify-content' ||
        kebabKey === 'align-items' || kebabKey === 'justify-items' ||
        kebabKey === 'align-self' || kebabKey === 'justify-self' ||
        kebabKey === 'place-content' || kebabKey === 'place-items' || kebabKey === 'place-self') {
      const v = String(value).trim().toLowerCase();
      if (!v) return false;
      if (_CSS_WIDE_KEYWORDS.has(v) || v.includes('var(') || v.includes('calc(')) return true;
      const selfPos = new Set(['start', 'end', 'self-start', 'self-end', 'center', 'flex-start', 'flex-end', 'left', 'right']);
      const contentPos = new Set(['start', 'end', 'center', 'flex-start', 'flex-end', 'left', 'right']);
      const dist = new Set(['stretch', 'space-around', 'space-between', 'space-evenly']);
      const baseline = new Set(['baseline', 'first baseline', 'last baseline']);
      const overflow = new Set(['safe', 'unsafe']);
      const isSelf = kebabKey === 'align-self' || kebabKey === 'justify-self' || kebabKey === 'place-self';
      const isContent = kebabKey === 'align-content' || kebabKey === 'justify-content' || kebabKey === 'place-content';
      const posSet = isContent ? contentPos : selfPos;
      const toks = v.split(/\s+/);
      // Legacy alignment: "legacy left|center|right" (content properties only).
      if (isContent && toks.length === 2 && toks[0] === 'legacy' &&
          (toks[1] === 'left' || toks[1] === 'center' || toks[1] === 'right')) return true;
      if (v === 'normal' || v === 'auto') return true;
      if (posSet.has(v) || dist.has(v) || baseline.has(v)) return true;
      // Overflow-qualified position: "<safe|unsafe> <position>".
      if (toks.length === 2 && overflow.has(toks[0]) && posSet.has(toks[1])) return true;
      // "<position> <distribution>" or "<distribution>" alone handled above;
      // "<baseline...> <distribution>" is also legal in css-align-3.
      if (toks.length === 2) {
        if (posSet.has(toks[0]) && dist.has(toks[1])) return true;
        if (dist.has(toks[0])) return false;
      }
      if (toks.length === 3) {
        const firstTwo = toks[0] + ' ' + toks[1];
        if (baseline.has(firstTwo) && dist.has(toks[2])) return true;
        if (overflow.has(toks[0]) && posSet.has(toks[1]) && dist.has(toks[2])) return true;
      }
      // place-* shorthands accept "<align> <justify>" pairs.
      if ((kebabKey === 'place-content' || kebabKey === 'place-items' || kebabKey === 'place-self') &&
          toks.length === 2 && posSet.has(toks[0]) && posSet.has(toks[1])) return true;
      return false;
    }
    return true;
  }

  // Sets one declaration on `el` (CSSOM setProperty). Empty value removes;
  // a value the property grammar rejects leaves the block unchanged.
  function _setStyleProperty(el, rawName, rawValue, rawPriority) {
    const key = _cssNameKey(String(rawName));
    if (!key) return;
    const value = String(rawValue === null || rawValue === undefined ? '' : rawValue).trim();
    const priority = String(rawPriority || '').trim().toLowerCase() === 'important' ? 'important' : '';
    const decls = _readStyleDecls(el);
    const at = decls.findIndex(d => d.key === key);
    if (!value) {
      if (at >= 0) { decls.splice(at, 1); _writeStyleDecls(el, decls); }
      return;
    }
    if (!_cssValueAccepted(key, value)) return;
    const rec = { name: key, key, value, priority };
    if (at >= 0) decls[at] = rec; else decls.push(rec);
    _writeStyleDecls(el, decls);
  }
  function _removeStyleProperty(el, rawName) {
    const key = _cssNameKey(String(rawName));
    const decls = _readStyleDecls(el);
    const at = decls.findIndex(d => d.key === key);
    if (at < 0) return '';
    const oldValue = decls[at].value;
    decls.splice(at, 1);
    _writeStyleDecls(el, decls);
    return oldValue;
  }
  function _findStyleDecl(decls, kebabKey) {
    return decls.find(d => d.key === kebabKey) || null;
  }

  // --- Attr & NamedNodeMap ---
  class Attr extends Node {
    constructor(ownerEl, name, ns = null, prefix = null) {
      super();
    }
  }
  function makeAttrObj(ownerEl, name, ns = null, prefix = null) {
    const a = Object.create(Attr.prototype);
    a._ownerEl = ownerEl || null;
    a._name = name;
    a._ns = ns;
    a._prefix = prefix;
    a._localName = prefix ? name.slice(prefix.length + 1) : name;
    a._detachedValue = '';
    Object.defineProperties(a, {
      nodeType: { value: 2 },
      nodeName: { get() { return a._name; } },
      nodeValue: {
        get() { return a.value; },
        set(v) { a.value = v; }
      },
      textContent: {
        get() { return a.value; },
        set(v) { a.value = v; }
      },
      name: { get() { return a._name; } },
      localName: { get() { return a._localName; } },
      namespaceURI: { get() { return a._ns; } },
      prefix: { get() { return a._prefix; } },
      ownerElement: { get() { return a._ownerEl; } },
      specified: { value: true },
      value: {
        get() {
          if (!a._ownerEl) return a._detachedValue;
          const v = __hk_get_attr(a._ownerEl.__h, a._name);
          return v === undefined || v === null ? a._detachedValue : v;
        },
        set(v) {
          const s = (v === null || v === undefined) ? '' : String(v);
          if (!a._ownerEl) { a._detachedValue = s; return; }
          __hk_set_attr(a._ownerEl.__h, a._name, s);
        }
      }
    });
    return a;
  }

  function isValidXmlName(name) {
    if (!name || name.length === 0) return false;
    return /^[A-Za-z_:\u00C0-\u02FF\u0370-\u1FFF][A-Za-z0-9_.\-:\u00B7\u00C0-\u02FF\u0300-\u1FFF]*$/.test(name);
  }

  // --- Element & HTMLElement ---
  class Element extends Node {
    get namespaceURI() { return this._ns === undefined ? HTML_NS : this._ns; }
    get prefix() { return this._prefix || null; }
    get localName() { return this._localName; }
    get tagName() {
      const qn = this._prefix ? (this._prefix + ':' + this._localName) : this._localName;
      const doc = this._ownerDoc || mainDoc;
      if (this._ns === HTML_NS && doc && doc._isHtml) return qn.toUpperCase();
      return qn;
    }
    get id() { return this.getAttribute('id') || ''; }
    set id(v) { this.setAttribute('id', String(v)); }
    get className() { return this.getAttribute('class') || ''; }
    set className(v) { this.setAttribute('class', String(v)); }
    get attributes() {
      const el = this;
      const getAttrs = () => {
        const cnt = Number(__hk_node_info(el.__h, 6));
        const list = [];
        for (let i = 0; i < cnt; i++) {
          const an = __hk_attr_at(0, el.__h, i);
          list.push(makeAttrObj(el, an));
        }
        return list;
      };
      return new Proxy({}, {
        get(_t, prop) {
          const list = getAttrs();
          if (prop === 'length') return list.length;
          if (prop === 'item') return (i) => list[Number(i) >>> 0] || null;
          if (prop === 'getNamedItem') return (n) => list.find(a => a.name === String(n)) || null;
          if (prop === Symbol.iterator) return () => list[Symbol.iterator]();
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) return list[Number(prop)];
          return list.find(a => a.name === prop);
        }
      });
    }
    _normAttrName(name) {
      const s = String(name);
      const doc = this._ownerDoc || mainDoc;
      return (this._ns === HTML_NS && doc && doc._isHtml) ? s.toLowerCase() : s;
    }
    getAttribute(name) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'getAttribute': 1 argument required");
      const k = this._normAttrName(name);
      if (!__hk_attr_mut(0, this.__h, k)) return null;
      return __hk_get_attr(this.__h, k);
    }
    getAttributeNS(_ns, localName) {
      const k = String(localName);
      if (!__hk_attr_mut(0, this.__h, k)) return null;
      return __hk_get_attr(this.__h, k);
    }
    setAttribute(name, value) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'setAttribute': 2 arguments required");
      const raw = String(name);
      if (!isValidXmlName(raw)) throw domEx('InvalidCharacterError', `Invalid attribute name: ${raw}`);
      const k = this._normAttrName(raw);
      const oldVal = __hk_attr_mut(0, this.__h, k) ? __hk_get_attr(this.__h, k) : null;
      __hk_set_attr(this.__h, k, String(value));
      _notifyMutation('attributes', this, { attributeName: k, oldValue: oldVal });
    }
    setAttributeNS(ns, name, value) {
      if (arguments.length < 3) throw new TypeError("Failed to execute 'setAttributeNS': 3 arguments required");
      const raw = String(name);
      if (!isValidXmlName(raw)) throw domEx('InvalidCharacterError', `Invalid attribute name: ${raw}`);
      const k = raw.includes(':') ? raw.split(':')[1] : raw;
      __hk_set_attr(this.__h, k, String(value));
    }
    hasAttribute(name) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'hasAttribute': 1 argument required");
      return __hk_attr_mut(0, this.__h, this._normAttrName(name)) !== 0;
    }
    hasAttributeNS(_ns, localName) {
      return __hk_attr_mut(0, this.__h, String(localName)) !== 0;
    }
    hasAttributes() { return Number(__hk_node_info(this.__h, 6)) > 0; }
    removeAttribute(name) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'removeAttribute': 1 argument required");
      const k = this._normAttrName(name);
      const existed = __hk_attr_mut(0, this.__h, k) !== 0;
      const oldVal = existed ? __hk_get_attr(this.__h, k) : null;
      __hk_attr_mut(1, this.__h, k);
      if (existed) _notifyMutation('attributes', this, { attributeName: k, oldValue: oldVal });
    }
    removeAttributeNS(_ns, localName) {
      __hk_attr_mut(1, this.__h, String(localName));
    }
    getAttributeNames() {
      const cnt = Number(__hk_node_info(this.__h, 6));
      const out = [];
      for (let i = 0; i < cnt; i++) out.push(__hk_attr_at(0, this.__h, i));
      return out;
    }
    getAttributeNode(name) {
      const k = this._normAttrName(name);
      if (!__hk_attr_mut(0, this.__h, k)) return null;
      return makeAttrObj(this, k);
    }
    toggleAttribute(name, force) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'toggleAttribute': 1 argument required");
      const k = this._normAttrName(name);
      const has = __hk_attr_mut(0, this.__h, k) !== 0;
      const want = force !== undefined ? !!force : !has;
      if (want && !has) {
        const oldVal = null;
        __hk_set_attr(this.__h, k, '');
        _notifyMutation('attributes', this, { attributeName: k, oldValue: oldVal });
      } else if (!want && has) {
        const oldVal = __hk_get_attr(this.__h, k);
        __hk_attr_mut(1, this.__h, k);
        _notifyMutation('attributes', this, { attributeName: k, oldValue: oldVal });
      }
      return want;
    }
    setAttributeNode(attr) {
      if (!attr || attr.nodeType !== 2) throw new TypeError("Failed to execute 'setAttributeNode': parameter 1 is not of type 'Attr'");
      const name = String(attr.name);
      const value = attr.value === null || attr.value === undefined ? '' : String(attr.value);
      const had = __hk_attr_mut(0, this.__h, name) !== 0;
      const oldNode = had ? makeAttrObj(this, name) : null;
      __hk_set_attr(this.__h, name, value);
      attr._ownerEl = this;
      attr._name = name;
      return oldNode;
    }
    removeAttributeNode(attr) {
      if (!attr || attr.nodeType !== 2) throw new TypeError("Failed to execute 'removeAttributeNode': parameter 1 is not of type 'Attr'");
      const name = String(attr.name);
      if (!__hk_attr_mut(0, this.__h, name)) {
        throw domEx('NotFoundError', `Failed to execute 'removeAttributeNode': no attribute named ${name}`);
      }
      __hk_attr_mut(1, this.__h, name);
      return attr;
    }
    get children() { return new HTMLCollection(() => this._childNodesArray().filter(n => n.nodeType === 1)); }
    get firstElementChild() { return this._childNodesArray().find(n => n.nodeType === 1) || null; }
    get lastElementChild() {
      const kids = this._childNodesArray().filter(n => n.nodeType === 1);
      return kids.length ? kids[kids.length - 1] : null;
    }
    get childElementCount() { return this._childNodesArray().filter(n => n.nodeType === 1).length; }
    get previousElementSibling() {
      let cur = this.previousSibling;
      while (cur) { if (cur.nodeType === 1) return cur; cur = cur.previousSibling; }
      return null;
    }
    get nextElementSibling() {
      let cur = this.nextSibling;
      while (cur) { if (cur.nodeType === 1) return cur; cur = cur.nextSibling; }
      return null;
    }
    getElementsByTagName(tag) { return new HTMLCollection(() => getByTagIn(this, tag)); }
    getElementsByClassName(names) { return new HTMLCollection(() => getByClassIn(this, names)); }
    querySelector(sel) {
      const s = String(sel);
      const r = queryAllIn(this, s);
      if (!r.length) {
        _recordNullOrigin(`element.querySelector(${JSON.stringify(s)})`);
        return null;
      }
      return r[0];
    }
    querySelectorAll(sel) { const snap = queryAllIn(this, String(sel)); return new NodeList(() => snap); }
    append(...nodes) { this.appendChild(convertNodesOrStrings(this, nodes)); }
    prepend(...nodes) { this.insertBefore(convertNodesOrStrings(this, nodes), this.firstChild); }
    replaceChildren(...nodes) {
      const frag = convertNodesOrStrings(this, nodes);
      while (this.firstChild) this.removeChild(this.firstChild);
      if (nodes.length > 0) this.appendChild(frag);
    }
    matches(sel) { return matchesSimpleSelector(this, String(sel)); }
    closest(sel) {
      let cur = this;
      while (cur && cur.nodeType === 1) {
        if (matchesSimpleSelector(cur, String(sel))) return cur;
        cur = cur.parentElement;
      }
      return null;
    }
    remove() { if (this.parentNode) this.parentNode.removeChild(this); }
    append(...nodes) { this.appendChild(convertNodesOrStrings(this._ownerDoc || mainDoc, nodes)); }
    prepend(...nodes) { this.insertBefore(convertNodesOrStrings(this._ownerDoc || mainDoc, nodes), this.firstChild); }
    replaceChildren(...nodes) {
      const frag = convertNodesOrStrings(this._ownerDoc || mainDoc, nodes);
      while (this.firstChild) this.removeChild(this.firstChild);
      if (nodes.length > 0) this.appendChild(frag);
    }
    before(...nodes) {
      if (!this.parentNode) return;
      this.parentNode.insertBefore(convertNodesOrStrings(this._ownerDoc || mainDoc, nodes), this);
    }
    after(...nodes) {
      if (!this.parentNode) return;
      this.parentNode.insertBefore(convertNodesOrStrings(this._ownerDoc || mainDoc, nodes), this.nextSibling);
    }
    replaceWith(...nodes) {
      if (!this.parentNode) return;
      this.parentNode.replaceChild(convertNodesOrStrings(this._ownerDoc || mainDoc, nodes), this);
    }
    set innerHTML(html) {
      while (this.firstChild) this.removeChild(this.firstChild);
      const s = String(html);
      if (!s) return;
      // Minimal safe fragment parser for common test HTML snippets (<tag attr="v">text</tag>).
      const doc = this._ownerDoc || mainDoc;
      const stack = [this];
      const re = /<!--([\s\S]*?)-->|<\/([A-Za-z0-9_-]+)\s*>|<([A-Za-z0-9_-]+)([^>]*?)(\/?)>|([^<]+)|<\?([\s\S]*?)>/g;
      let m;
      while ((m = re.exec(s)) !== null) {
        const cur = stack[stack.length - 1];
        if (m[7] !== undefined) {
          // Processing instruction, matching the core tokenizer's rules. A
          // reserved target or bad delimiter becomes a bogus comment.
          const raw = m[7];
          const body = raw.endsWith('?') ? raw.slice(0, -1) : raw;
          const tm = /^([A-Za-z_][A-Za-z0-9_-]*)([\s\S]*)$/.exec(body);
          const rest = tm ? tm[2] : '';
          const valid = tm && !/^xml(-stylesheet)?$/i.test(tm[1]) &&
            (rest === '' || /^\s/.test(rest) || rest.startsWith('?'));
          if (valid) {
            cur.appendChild(doc.createProcessingInstruction(tm[1], rest.trim()));
          } else {
            cur.appendChild(doc.createComment('?' + raw));
          }
        } else if (m[1] !== undefined) {
          cur.appendChild(doc.createComment(m[1]));
        } else if (m[2] !== undefined) {
          if (stack.length > 1) stack.pop();
        } else if (m[3] !== undefined) {
          const el = doc.createElement(m[3]);
          const attrStr = m[4] || '';
          const are = /([A-Za-z0-9_:-]+)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'=<>`]+)))?/g;
          let am;
          while ((am = are.exec(attrStr)) !== null) {
            el.setAttribute(am[1], am[2] !== undefined ? am[2] : (am[3] !== undefined ? am[3] : (am[4] || '')));
          }
          cur.appendChild(el);
          const voidTags = new Set(['area','base','br','col','embed','hr','img','input','link','meta','param','source','track','wbr']);
          if (!m[5] && !voidTags.has(m[3].toLowerCase())) stack.push(el);
        } else if (m[6] !== undefined) {
          cur.appendChild(doc.createTextNode(m[6]));
        }
      }
    }
    get innerHTML() {
      let out = '';
      for (const ch of this._childNodesArray()) {
        if (ch.nodeType === 3) out += ch.data;
        else if (ch.nodeType === 8) out += '<!--' + ch.data + '-->';
        else if (ch.nodeType === 7) out += '<?' + ch.target + (ch.data ? ' ' + ch.data : '') + '?>';
        else if (ch.nodeType === 1) out += ch.outerHTML;
      }
      return out;
    }
    get outerHTML() {
      const tag = this._localName;
      let attrs = '';
      for (const an of this.getAttributeNames()) {
        attrs += ' ' + an + '="' + (this.getAttribute(an) || '').replace(/"/g, '&quot;') + '"';
      }
      return '<' + tag + attrs + '>' + this.innerHTML + '</' + tag + '>';
    }
    set outerHTML(html) {
      const parent = this.parentNode;
      if (!parent) return;
      const tmp = (this._ownerDoc || mainDoc).createElement('div');
      tmp.innerHTML = html;
      while (tmp.firstChild) parent.insertBefore(tmp.firstChild, this);
      parent.removeChild(this);
    }
  }

  // Builds the CSSStyleDeclaration proxy for one element. The proxy holds no
  // state of its own: declarations live in the element's `style` attribute.
  function _makeStyleDeclaration(el) {
    const target = Object.create(CSSStyleDeclaration.prototype);
    const getDecl = () => _readStyleDecls(el);
    const lookup = (kebabKey) => _findStyleDecl(getDecl(), kebabKey);
    return new Proxy(target, {
      get(_t, prop) {
        if (typeof prop === 'symbol') {
          if (prop === Symbol.iterator) {
            return function*() { for (const d of getDecl()) yield d.key; };
          }
          return Reflect.get(_t, prop);
        }
        if (prop === 'cssText') return _serializeDeclarationBlock(getDecl());
        if (prop === 'cssFloat') {
          const d = lookup('float');
          return d ? d.value : '';
        }
        if (prop === 'length') return getDecl().length;
        if (prop === 'getPropertyValue') {
          return (name) => {
            const d = lookup(_cssNameKey(String(name)));
            return d ? d.value : '';
          };
        }
        if (prop === 'getPropertyPriority') {
          return (name) => {
            const d = lookup(_cssNameKey(String(name)));
            return d ? d.priority : '';
          };
        }
        if (prop === 'setProperty') {
          return (name, value, priority) => {
            if (arguments.length < 2) {
              // Proxy get trap receives no caller arguments; the returned
              // function checks its own arguments instead.
            }
            _setStyleProperty(el, name, value, priority);
          };
        }
        if (prop === 'removeProperty') {
          return (name) => _removeStyleProperty(el, name);
        }
        if (prop === 'item') {
          return (index) => {
            const decls = getDecl();
            const i = Number(index) >>> 0;
            return i < decls.length ? decls[i].key : '';
          };
        }
        if (prop === 'parentRule') return null;
        if (prop === 'getPropertyCSSValue') {
          return () => null;
        }
        if (/^(0|[1-9]\d*)$/.test(prop)) {
          const decls = getDecl();
          const i = Number(prop);
          return i < decls.length ? decls[i].value : undefined;
        }
        // Named property: camelCase (and vendor aliases) map to the kebab key.
        const key = _csscamelToKebabKey(prop);
        const d = lookup(key);
        if (d) return d.value;
        // WebkitAppearance / MozAppearance style aliases.
        if (prop === 'WebkitAppearance' || prop === 'webkitAppearance') {
          const w = lookup('-webkit-appearance') || lookup('appearance');
          return w ? w.value : '';
        }
        if (prop === 'MozAppearance' || prop === 'mozAppearance') {
          const w = lookup('-moz-appearance') || lookup('appearance');
          return w ? w.value : '';
        }
        // Unknown IDL-ish members (constructor etc.) fall through to the target.
        if (prop in _t) return Reflect.get(_t, prop);
        // Any other string property is a CSS property name: empty when unset.
        return '';
      },
      set(_t, prop, val) {
        if (typeof prop === 'symbol') return true;
        const s = String(prop);
        if (s === 'cssText') {
          _writeStyleDecls(el, _parseDeclarationBlock(String(val)));
          return true;
        }
        if (s === 'cssFloat') {
          _setStyleProperty(el, 'float', val, '');
          return true;
        }
        if (s === 'length' || s === 'parentRule' || s === 'setProperty' ||
            s === 'getPropertyValue' || s === 'getPropertyPriority' ||
            s === 'removeProperty' || s === 'item' || s === 'getPropertyCSSValue') {
          return true;
        }
        if (/^(0|[1-9]\d*)$/.test(s)) return true;
        _setStyleProperty(el, _kebabizeCssProperty(s), val, '');
        return true;
      },
      has(_t, prop) {
        if (typeof prop !== 'string') return Reflect.has(_t, prop);
        const key = _csscamelToKebabKey(prop);
        return !!_findStyleDecl(getDecl(), key);
      },
      ownKeys() {
        return getDecl().map(d => d.key);
      },
      getOwnPropertyDescriptor(_t, prop) {
        if (typeof prop !== 'string') return undefined;
        const key = _csscamelToKebabKey(prop);
        const decls = getDecl();
        const at = decls.findIndex(d => d.key === key);
        if (at < 0) return undefined;
        return { value: decls[at].value, writable: true, enumerable: true, configurable: true };
      },
    });
  }

  class HTMLElement extends Element {
    get style() {
      if (!this._styleProxy) this._styleProxy = _makeStyleDeclaration(this);
      return this._styleProxy;
    }
    set style(v) {
      // element.style = "…" replaces the whole declaration block (CSSOM).
      this.setAttribute('style', String(v));
      this._styleProxy = null;
    }
  }

  class HTMLDivElement extends HTMLElement {}
  class HTMLSpanElement extends HTMLElement {}
  class HTMLParagraphElement extends HTMLElement {}
  class HTMLDialogElement extends HTMLElement {
    get open() { return this.hasAttribute('open'); }
    set open(v) { if (v) this.setAttribute('open', ''); else this.removeAttribute('open'); }
    showModal() {
      // Top-layer semantics: paint as a fixed modal, not in-flow content.
      this.setAttribute('open', '');
      this.setAttribute('style', (this.getAttribute('style') || '') + ';position:fixed;top:50%;left:50%;transform:translate(-50%,-50%);z-index:9999');
    }
    show() { this.setAttribute('open', ''); }
    close() { this.removeAttribute('open'); }
  }
  // HTMLAnchorElement URL reflection [WHATWG HTML §4.8.1, URL §5.5] (#243).
  // `href` reflects the content attribute (as set, unresolved); `search` and
  // friends parse the resolved URL against the document base. Setting a part
  // re-serialises the resolved URL into the content attribute. The query is
  // encoded in the document encoding (via __hk_encode_query) so legacy
  // documents serialise hrefs exactly as the encoding suites require.
  class HTMLAnchorElement extends HTMLElement {
    _documentBase() {
      // The document base URL: <base href> if present, else the document URL.
      const doc = this._ownerDoc || mainDoc;
      if (doc) {
        const bases = doc.getElementsByTagName ? doc.getElementsByTagName('base') : null;
        if (bases && bases.length) {
          const b = bases[0].getAttribute('href');
          if (b) {
            try { return new g.URL(b, doc.URL || _docUrl).href; } catch (_) {}
          }
        }
        return doc.URL || _docUrl;
      }
      return _docUrl;
    }
    _resolvedUrl() {
      const raw = this.getAttribute('href');
      if (raw === null) return null;
      try { return new g.URL(raw, this._documentBase()); } catch (_) { return null; }
    }
    _setResolvedPart(part, value) {
      const u = this._resolvedUrl();
      if (!u) return;
      u[part] = String(value);
      this.setAttribute('href', u.href);
    }
    get href() { return this.getAttribute('href') || ''; }
    set href(v) {
      // WHATWG URL §5.5: the query is serialised in the document encoding
      // before parsing (#243). Ada percent-encodes in UTF-8, so pre-encode
      // the query segment here; everything else is stored verbatim.
      const raw = String(v);
      const q = raw.indexOf('?');
      const h = raw.indexOf('#');
      if (q >= 0 && (h < 0 || q < h)) {
        const tail = h >= 0 ? raw.slice(h) : '';
        const query = raw.slice(q + 1, h >= 0 ? h : raw.length);
        const encoded = (typeof __hk_encode_query === 'function') ? __hk_encode_query(query) : null;
        if (encoded !== null) {
          this.setAttribute('href', raw.slice(0, q + 1) + encoded + tail);
          return;
        }
      }
      this.setAttribute('href', raw);
    }
    get origin() { const u = this._resolvedUrl(); return u ? u.origin : ''; }
    get protocol() { const u = this._resolvedUrl(); return u ? u.protocol : ''; }
    set protocol(v) { this._setResolvedPart('protocol', v); }
    get username() { const u = this._resolvedUrl(); return u ? u.username : ''; }
    set username(v) { this._setResolvedPart('username', v); }
    get password() { const u = this._resolvedUrl(); return u ? u.password : ''; }
    set password(v) { this._setResolvedPart('password', v); }
    get host() { const u = this._resolvedUrl(); return u ? u.host : ''; }
    set host(v) { this._setResolvedPart('host', v); }
    get hostname() { const u = this._resolvedUrl(); return u ? u.hostname : ''; }
    set hostname(v) { this._setResolvedPart('hostname', v); }
    get port() { const u = this._resolvedUrl(); return u ? u.port : ''; }
    set port(v) { this._setResolvedPart('port', v); }
    get pathname() { const u = this._resolvedUrl(); return u ? u.pathname : ''; }
    set pathname(v) { this._setResolvedPart('pathname', v); }
    get search() { const u = this._resolvedUrl(); return u ? u.search : ''; }
    set search(v) {
      // Encode in the document encoding first (#243), then set on the URL.
      const rawQuery = String(v).replace(/^\?/, '');
      const encoded = (typeof __hk_encode_query === 'function') ? __hk_encode_query(rawQuery) : null;
      this._setResolvedPart('search', encoded !== null ? ('?' + encoded) : String(v));
    }
    get hash() { const u = this._resolvedUrl(); return u ? u.hash : ''; }
    set hash(v) { this._setResolvedPart('hash', v); }
    get text() { return this.textContent; }
    set text(v) { this.textContent = String(v); }
    get target() { return this.getAttribute('target') || ''; }
    set target(v) { this.setAttribute('target', String(v)); }
    get rel() { return this.getAttribute('rel') || ''; }
    set rel(v) { this.setAttribute('rel', String(v)); }
    get relList() {
      const el = this;
      const tokens = () => (el.getAttribute('rel') || '').split(/\s+/).filter(Boolean);
      return {
        get length() { return tokens().length; },
        contains(t) { return tokens().includes(String(t)); },
        item(i) { return tokens()[i] ?? null; },
        get value() { return el.getAttribute('rel') || ''; },
        set value(v) { el.setAttribute('rel', String(v)); },
        toggle(t, force) {
          const has = tokens().includes(String(t));
          const want = force === undefined ? !has : !!force;
          if (want && !has) el.setAttribute('rel', [...tokens(), String(t)].join(' '));
          if (!want && has) el.setAttribute('rel', tokens().filter(x => x !== String(t)).join(' '));
          return want;
        },
        add(t) { if (!tokens().includes(String(t))) el.setAttribute('rel', [...tokens(), String(t)].join(' ')); },
        remove(t) { el.setAttribute('rel', tokens().filter(x => x !== String(t)).join(' ')); },
        replace(oldT, newT) {
          if (!tokens().includes(String(oldT))) return false;
          el.setAttribute('rel', tokens().map(x => x === String(oldT) ? String(newT) : x).join(' '));
          return true;
        },
        supports(t) { return typeof t === 'string'; },
        [Symbol.iterator]() { return tokens()[Symbol.iterator](); },
      };
    }
    get hreflang() { return this.getAttribute('hreflang') || ''; }
    set hreflang(v) { this.setAttribute('hreflang', String(v)); }
    get type() { return this.getAttribute('type') || ''; }
    set type(v) { this.setAttribute('type', String(v)); }
    get download() { return this.getAttribute('download') || ''; }
    set download(v) { this.setAttribute('download', String(v)); }
    get ping() { return this.getAttribute('ping') || ''; }
    set ping(v) { this.setAttribute('ping', String(v)); }
    get referrerPolicy() { return this.getAttribute('referrerpolicy') || ''; }
    set referrerPolicy(v) { this.setAttribute('referrerpolicy', String(v)); }
    toString() { return this.href; }
  }
  class HTMLHeadElement extends HTMLElement {}
  class HTMLBodyElement extends HTMLElement {}
  class HTMLStyleElement extends HTMLElement {}
  class HTMLLinkElement extends HTMLElement {}
  class HTMLHtmlElement extends HTMLElement {}
  class HTMLScriptElement extends HTMLElement {}
  class HTMLTitleElement extends HTMLElement {}
  function _findAncestorForm(el) {
    let cur = el.parentNode;
    while (cur) {
      if (cur instanceof HTMLFormElement) return cur;
      cur = cur.parentNode;
    }
    return null;
  }

  function _collectFormControls(root, out) {
    for (let c = root.firstChild; c; c = c.nextSibling) {
      if (c instanceof HTMLInputElement || c instanceof HTMLTextAreaElement ||
          c instanceof HTMLSelectElement || c instanceof HTMLButtonElement) {
        out.push(c);
      }
      if (c.firstChild) _collectFormControls(c, out);
    }
    return out;
  }

  class HTMLFormElement extends HTMLElement {
    get action() { return this.getAttribute('action') || ''; }
    set action(v) { this.setAttribute('action', String(v)); }
    get method() {
      const m = (this.getAttribute('method') || 'get').toLowerCase();
      return (m === 'post') ? 'post' : 'get';
    }
    set method(v) { this.setAttribute('method', String(v)); }
    get elements() { return _collectFormControls(this, []); }
    submit() {
      const fd = new FormData(this);
      const params = new URLSearchParams();
      for (const [k, v] of fd.entries()) params.append(k, v);
      const encoded = params.toString();
      const method = this.method.toUpperCase();
      const base = (typeof location !== 'undefined' && location.href) ? location.href : 'about:blank';
      let targetUrl = this.action || base;
      try { targetUrl = new URL(targetUrl, base).href; } catch (_) {}
      if (method === 'GET') {
        const sep = targetUrl.includes('?') ? '&' : '?';
        if (encoded) targetUrl = targetUrl.split('#')[0] + sep + encoded;
      }
      g.__hk_lastFormSubmission = { method, url: targetUrl, body: method === 'POST' ? encoded : '' };
      if (typeof fetch === 'function' && /^https?:/i.test(targetUrl)) {
        const init = method === 'POST'
          ? { method: 'POST', headers: { 'Content-Type': 'application/x-www-form-urlencoded' }, body: encoded }
          : { method: 'GET' };
        try { fetch(targetUrl, init).catch(() => {}); } catch (_) {}
      }
    }
    requestSubmit(submitter) {
      const ev = new Event('submit', { bubbles: true, cancelable: true });
      ev.submitter = submitter || null;
      if (this.dispatchEvent(ev)) this.submit();
    }
    reset() {
      const ev = new Event('reset', { bubbles: true, cancelable: true });
      if (!this.dispatchEvent(ev)) return;
      for (const ctrl of this.elements) {
        if (ctrl instanceof HTMLInputElement) {
          ctrl._dirtyValue = false;
          ctrl._value = undefined;
          ctrl._dirtyChecked = false;
          ctrl._checked = undefined;
          _tfResetSelectionAfterValueRestore(ctrl);
        } else if (ctrl instanceof HTMLTextAreaElement) {
          ctrl._dirtyValue = false;
          ctrl._value = undefined;
          _tfResetSelectionAfterValueRestore(ctrl);
        } else if (ctrl instanceof HTMLSelectElement) {
          for (const opt of ctrl.options) {
            opt._dirtySelected = false;
            opt._selected = undefined;
          }
        }
      }
    }
  }


  // --- Text-field selection (WHATWG HTML "text field selection") ---
  // selectionStart/selectionEnd/selectionDirection + select(),
  // setSelectionRange() and setRangeText() for <input>/<textarea>.
  // Offsets are UTF-16 code units into the (sanitized) value. Only
  // input types text/search/tel/url/password support a variable-length
  // selection; other input types return null / throw InvalidStateError,
  // while select() is a no-op for them. A textarea always applies.
  const _TF_INPUT_TYPES = new Set([
    'hidden', 'text', 'search', 'tel', 'url', 'email', 'password',
    'date', 'month', 'week', 'time', 'datetime-local', 'number',
    'range', 'color', 'checkbox', 'radio', 'file',
    'submit', 'image', 'reset', 'button'
  ]);
  function _tfInputType(el) {
    const raw = (el.getAttribute('type') || 'text').toLowerCase();
    return _TF_INPUT_TYPES.has(raw) ? raw : 'text';
  }
  function _tfApplies(el) {
    if (el instanceof HTMLTextAreaElement) return true;
    if (!(el instanceof HTMLInputElement)) return false;
    const t = _tfInputType(el);
    return t === 'text' || t === 'search' || t === 'tel' || t === 'url' || t === 'password';
  }
  function _tfSelectable(el) {
    // input types for which select() must act (HTML: all except hidden).
    if (el instanceof HTMLTextAreaElement) return true;
    if (!(el instanceof HTMLInputElement)) return false;
    return _tfInputType(el) !== 'hidden';
  }
  function _tfToU32(v) {
    // WebIDL unsigned long conversion: ToNumber, then modulo 2^32.
    let n = Number(v);
    if (!isFinite(n)) n = 0;
    n = Math.trunc(n) % 4294967296;
    if (n < 0) n += 4294967296;
    return n;
  }
  function _tfClampPos(pos, len) {
    return pos > len ? len : pos;
  }
  function _tfNormTextarea(v) {
    return String(v).replace(/\r\n/g, '\n').replace(/\r/g, '\n');
  }
  function _tfSanitizeInputValue(type, v) {
    let s = String(v);
    if (type === 'url') {
      s = s.replace(/[\n\r\t]/g, '');
      s = s.replace(/^[\u0000-\u0020]+/, '').replace(/[\u0000-\u0020]+$/, '');
      return s;
    }
    if (type === 'text' || type === 'search' || type === 'tel' ||
        type === 'password' || type === 'email') {
      return s.replace(/[\n\r]/g, '');
    }
    return s;
  }
  function _tfValue(el) {
    // Raw current value, bypassing applicability (for internal use).
    if (el instanceof HTMLTextAreaElement) {
      return el._dirtyValue ? el._value : _tfNormTextarea(el.textContent);
    }
    const t = _tfInputType(el);
    if (el._dirtyValue) return el._value;
    const a = el.getAttribute('value');
    if (a !== null) return _tfSanitizeInputValue(t, a);
    return (t === 'checkbox' || t === 'radio') ? 'on' : '';
  }
  function _tfGetSel(el) {
    // Returns [start, end, direction] with the spec's lazy init: an
    // untouched control reports a caret at the end of its value when
    // the value was set programmatically, else at 0 (parsed/initial).
    if (el._tfSelStart === undefined) {
      const len = _tfValue(el).length;
      if (el instanceof HTMLTextAreaElement) {
        if (el._dirtyValue) { el._tfSelStart = len; el._tfSelEnd = len; }
        else { el._tfSelStart = 0; el._tfSelEnd = 0; }
      } else if (el._dirtyValue) {
        el._tfSelStart = len; el._tfSelEnd = len;
      } else {
        el._tfSelStart = 0; el._tfSelEnd = 0;
      }
      if (el._tfSelDir === undefined) el._tfSelDir = 'forward';
    }
    return [el._tfSelStart, el._tfSelEnd, el._tfSelDir || 'forward'];
  }
  function _tfQueueSelect(el) {
    if (el._tfSelectQueued) return;
    el._tfSelectQueued = true;
    setTimeout(() => {
      el._tfSelectQueued = false;
      const ev = new Event('select', { bubbles: true, cancelable: false });
      ev._isTrusted = true;
      ev._hokkaTrusted = true;
      el.dispatchEvent(ev);
    }, 0);
  }
  function _tfSetSel(el, start, end, dir, queueEvent) {
    const prev = _tfGetSel(el);
    el._tfSelStart = start;
    el._tfSelEnd = end;
    el._tfSelDir = dir;
    if (queueEvent && (prev[0] !== start || prev[1] !== end || prev[2] !== dir)) {
      _tfQueueSelect(el);
    }
  }
  function _tfDirFromArg(v) {
    // HTML: "backward" only on an exact case-sensitive match; Chromium
    // reports the reset direction as "forward" (no "none" support).
    return v === 'backward' ? 'backward' : 'forward';
  }
  function _tfThrowNotApplicable(el, what) {
    const ty = el instanceof HTMLTextAreaElement ? 'textarea' : _tfInputType(el);
    throw domEx('InvalidStateError',
      `Failed to execute '${what}' on '${el instanceof HTMLTextAreaElement ? 'HTMLTextAreaElement' : 'HTMLInputElement'}': The ${ty} value does not support selection.`);
  }
  function _tfOnValueSet(el, oldVal, newVal) {
    // HTML value setter: if the sanitized result differs, collapse the
    // selection to the end and clear the direction; setting the same
    // value leaves selection and direction untouched.
    if (oldVal === _tfNormTextarea(newVal) && el instanceof HTMLTextAreaElement) return;
    if (oldVal === newVal) return;
    el._tfSelStart = newVal.length;
    el._tfSelEnd = newVal.length;
    el._tfSelDir = 'forward';
  }
  function _tfResetSelectionAfterValueRestore(el) {
    // Form reset restores the default value via value-restoration
    // rules: the selection collapses to the end of the restored value.
    const len = _tfValue(el).length;
    el._tfSelStart = len;
    el._tfSelEnd = len;
    el._tfSelDir = 'forward';
  }
  function applyRangeTextMode(el, oldVal, st, en, repLen, mode) {
    // WHATWG setRangeText: after replacing [st, en) with repLen code
    // units, adjust the selection per selectionMode. Direction always
    // resets to the initial direction ("forward" in Chromium) because
    // the internal algorithm sets start/end with direction "none".
    const sel = _tfGetSel(el);
    if (mode === 'select') {
      _tfSetSel(el, st, st + repLen, 'forward', true);
    } else if (mode === 'start') {
      _tfSetSel(el, st, st, 'forward', true);
    } else if (mode === 'end') {
      _tfSetSel(el, st + repLen, st + repLen, 'forward', true);
    } else {
      // "preserve" (and any unrecognized value, which WebIDL enum
      // conversion would reject -- callers validate): shift each end.
      const delta = repLen - (en - st);
      function adj(pos) {
        if (pos < st) return pos;
        if (pos > en) return pos + delta;
        // Inside the replaced range (boundaries count as inside,
        // except a caret exactly at st with an empty range).
        if (st === en) return pos;
        if (pos === st) return st;
        if (pos === en) return st + repLen;
        return st + repLen;
      }
      // Spec edge: a caret at the very end of the replaced range
      // collapses to cover the replacement (matches Chromium).
      let ns = adj(sel[0]);
      let ne = adj(sel[1]);
      if (ns > ne) ne = ns;
      _tfSetSel(el, ns, ne, 'forward', true);
    }
  }

  class HTMLInputElement extends HTMLElement {
    get type() { return _tfInputType(this); }
    set type(v) {
      const oldType = _tfInputType(this);
      const raw = String(v).toLowerCase();
      const newType = _TF_INPUT_TYPES.has(raw) ? raw : 'text';
      const wasApplicable = _tfApplies(this);
      const prevSel = _tfGetSel(this);
      const prevVal = _tfValue(this);
      this.setAttribute('type', raw);
      if (oldType === newType) return;
      // HTML type-change steps: the value is re-sanitized for the new
      // type (clamping the selection); crossing between selectable
      // and non-selectable states resets the selection to 0.
      const wasSelectable = _tfSelectable(this);
      const val = _tfSanitizeInputValue(newType, prevVal);
      if (this._dirtyValue) this._value = val;
      if (wasApplicable && _tfApplies(this)) {
        const len = val.length;
        let st = _tfClampPos(prevSel[0], len);
        let en = _tfClampPos(prevSel[1], len);
        if (st > en) en = st;
        this._tfSelStart = st;
        this._tfSelEnd = en;
        this._tfSelDir = prevSel[2];
      } else if (wasSelectable && !_tfApplies(this)) {
        this._tfSelStart = 0;
        this._tfSelEnd = 0;
        this._tfSelDir = 'forward';
      } else if (!wasApplicable && _tfApplies(this)) {
        this._tfSelStart = 0;
        this._tfSelEnd = 0;
        this._tfSelDir = 'forward';
      }
    }
    get name() { return this.getAttribute('name') || ''; }
    set name(v) { this.setAttribute('name', String(v)); }
    get placeholder() { return this.getAttribute('placeholder') || ''; }
    set placeholder(v) { this.setAttribute('placeholder', String(v)); }
    get disabled() { return this.hasAttribute('disabled'); }
    set disabled(v) { if (v) this.setAttribute('disabled', ''); else this.removeAttribute('disabled'); }
    get readOnly() { return this.hasAttribute('readonly'); }
    set readOnly(v) { if (v) this.setAttribute('readonly', ''); else this.removeAttribute('readonly'); }
    get defaultValue() { return this.getAttribute('value') || ''; }
    set defaultValue(v) { this.setAttribute('value', String(v)); }
    get value() { return _tfValue(this); }
    set value(v) {
      const oldVal = _tfValue(this);
      const s = _tfSanitizeInputValue(this.type, String(v));
      this._dirtyValue = true;
      this._value = s;
      _tfOnValueSet(this, oldVal, s);
      // Password protection: never write plaintext password values into Goose DOM/Scene/Semantic IR.
      if (this.type === 'password') {
        if (this.hasAttribute('value')) this.removeAttribute('value');
      }
    }
    get defaultChecked() { return this.hasAttribute('checked'); }
    set defaultChecked(v) { if (v) this.setAttribute('checked', ''); else this.removeAttribute('checked'); }
    get checked() {
      if (this._dirtyChecked) return !!this._checked;
      return this.hasAttribute('checked');
    }
    set checked(v) {
      const b = !!v;
      this._dirtyChecked = true;
      this._checked = b;
      if (b && this.type === 'radio' && this.name) {
        const scope = this.form || this.ownerDocument;
        if (scope) {
          for (const el of _collectFormControls(scope, [])) {
            if (el !== this && el instanceof HTMLInputElement && el.type === 'radio' && el.name === this.name) {
              el._dirtyChecked = true;
              el._checked = false;
            }
          }
        }
      }
    }
    get form() { return _findAncestorForm(this); }
    get selectionStart() {
      if (!_tfApplies(this)) return null;
      return _tfGetSel(this)[0];
    }
    set selectionStart(v) {
      if (!_tfApplies(this)) _tfThrowNotApplicable(this, 'selectionStart');
      const len = _tfValue(this).length;
      const sel = _tfGetSel(this);
      let st = _tfClampPos(_tfToU32(v), len);
      let en = sel[1];
      if (st > en) en = st;
      _tfSetSel(this, st, en, sel[2], true);
    }
    get selectionEnd() {
      if (!_tfApplies(this)) return null;
      return _tfGetSel(this)[1];
    }
    set selectionEnd(v) {
      if (!_tfApplies(this)) _tfThrowNotApplicable(this, 'selectionEnd');
      const len = _tfValue(this).length;
      const sel = _tfGetSel(this);
      let en = _tfClampPos(_tfToU32(v), len);
      let st = sel[0];
      if (en < st) st = en;
      _tfSetSel(this, st, en, sel[2], true);
    }
    get selectionDirection() {
      if (!_tfApplies(this)) return null;
      return _tfGetSel(this)[2];
    }
    set selectionDirection(v) {
      if (!_tfApplies(this)) _tfThrowNotApplicable(this, 'selectionDirection');
      const sel = _tfGetSel(this);
      _tfSetSel(this, sel[0], sel[1], _tfDirFromArg(typeof v === 'string' ? v : ''), true);
    }
    select() {
      if (!_tfSelectable(this)) return;
      const len = _tfValue(this).length;
      _tfSetSel(this, 0, len, 'forward', true);
    }
    setSelectionRange(start, end, direction) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'setSelectionRange' on 'HTMLInputElement': 2 arguments required");
      if (!_tfApplies(this)) _tfThrowNotApplicable(this, 'setSelectionRange');
      const len = _tfValue(this).length;
      let st = _tfClampPos(_tfToU32(start), len);
      let en = _tfClampPos(_tfToU32(end), len);
      if (en < st) st = en;
      const dir = arguments.length >= 3 ? _tfDirFromArg(typeof direction === 'string' ? direction : String(direction)) : 'forward';
      _tfSetSel(this, st, en, dir, true);
    }
    setRangeText(replacement, start, end, selectionMode) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'setRangeText' on 'HTMLInputElement': 1 argument required");
      if (arguments.length === 2) throw new TypeError("Failed to execute 'setRangeText' on 'HTMLInputElement': 3 arguments required");
      if (!_tfApplies(this)) _tfThrowNotApplicable(this, 'setRangeText');
      const modeStr = arguments.length >= 4 ? String(selectionMode) : 'preserve';
      if (modeStr !== 'select' && modeStr !== 'start' && modeStr !== 'end' && modeStr !== 'preserve') {
        throw new TypeError("Failed to execute 'setRangeText' on 'HTMLInputElement': The provided value '" + modeStr + "' is not a valid enum value of type SelectionMode.");
      }
      const oldVal = _tfValue(this);
      let st, en;
      if (arguments.length < 3) {
        const sel = _tfGetSel(this);
        st = sel[0]; en = sel[1];
      } else {
        st = _tfToU32(start);
        en = _tfToU32(end);
        if (en < st) throw domEx('IndexSizeError', 'The start offset is greater than the end offset.');
      }
      const len = oldVal.length;
      if (st > len) st = len;
      if (en > len) en = len;
      const rep = _tfSanitizeInputValue(this.type, String(replacement));
      const newVal = oldVal.slice(0, st) + rep + oldVal.slice(en);
      this._dirtyValue = true;
      this._value = newVal;
      applyRangeTextMode(this, oldVal, st, en, rep.length, modeStr);
    }
    click() {
      if (this.disabled) return;
      const t = this.type;
      const prevChecked = this.checked;
      if (t === 'checkbox') {
        this.checked = !prevChecked;
      } else if (t === 'radio') {
        this.checked = true;
      }
      const ev = new MouseEvent('click', { bubbles: true, cancelable: true });
      const ok = this.dispatchEvent(ev);
      if (!ok) {
        if (t === 'checkbox' || t === 'radio') this.checked = prevChecked;
        return;
      }
      if (t === 'checkbox' || (t === 'radio' && !prevChecked)) {
        this.dispatchEvent(new Event('input', { bubbles: true }));
        this.dispatchEvent(new Event('change', { bubbles: true }));
      } else if (t === 'submit' && this.form) {
        this.form.requestSubmit(this);
      } else if (t === 'reset' && this.form) {
        this.form.reset();
      }
    }
  }

  class HTMLTextAreaElement extends HTMLElement {
    get name() { return this.getAttribute('name') || ''; }
    set name(v) { this.setAttribute('name', String(v)); }
    get placeholder() { return this.getAttribute('placeholder') || ''; }
    set placeholder(v) { this.setAttribute('placeholder', String(v)); }
    get disabled() { return this.hasAttribute('disabled'); }
    set disabled(v) { if (v) this.setAttribute('disabled', ''); else this.removeAttribute('disabled'); }
    get defaultValue() { return this.textContent; }
    set defaultValue(v) { this.textContent = String(v); }
    get value() { return _tfValue(this); }
    set value(v) {
      const oldVal = _tfValue(this);
      const s = _tfNormTextarea(String(v));
      this._dirtyValue = true;
      this._value = s;
      _tfOnValueSet(this, oldVal, s);
    }
    get form() { return _findAncestorForm(this); }
    get selectionStart() { return _tfGetSel(this)[0]; }
    set selectionStart(v) {
      const len = _tfValue(this).length;
      const sel = _tfGetSel(this);
      let st = _tfClampPos(_tfToU32(v), len);
      let en = sel[1];
      if (st > en) en = st;
      _tfSetSel(this, st, en, sel[2], true);
    }
    get selectionEnd() { return _tfGetSel(this)[1]; }
    set selectionEnd(v) {
      const len = _tfValue(this).length;
      const sel = _tfGetSel(this);
      let en = _tfClampPos(_tfToU32(v), len);
      let st = sel[0];
      if (en < st) st = en;
      _tfSetSel(this, st, en, sel[2], true);
    }
    get selectionDirection() { return _tfGetSel(this)[2]; }
    set selectionDirection(v) {
      const sel = _tfGetSel(this);
      _tfSetSel(this, sel[0], sel[1], _tfDirFromArg(typeof v === 'string' ? v : ''), true);
    }
    select() {
      const len = _tfValue(this).length;
      _tfSetSel(this, 0, len, 'forward', true);
    }
    setSelectionRange(start, end, direction) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'setSelectionRange' on 'HTMLTextAreaElement': 2 arguments required");
      const len = _tfValue(this).length;
      let st = _tfClampPos(_tfToU32(start), len);
      let en = _tfClampPos(_tfToU32(end), len);
      if (en < st) st = en;
      const dir = arguments.length >= 3 ? _tfDirFromArg(typeof direction === 'string' ? direction : String(direction)) : 'forward';
      _tfSetSel(this, st, en, dir, true);
    }
    setRangeText(replacement, start, end, selectionMode) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'setRangeText' on 'HTMLTextAreaElement': 1 argument required");
      if (arguments.length === 2) throw new TypeError("Failed to execute 'setRangeText' on 'HTMLTextAreaElement': 3 arguments required");
      const modeStr = arguments.length >= 4 ? String(selectionMode) : 'preserve';
      if (modeStr !== 'select' && modeStr !== 'start' && modeStr !== 'end' && modeStr !== 'preserve') {
        throw new TypeError("Failed to execute 'setRangeText' on 'HTMLTextAreaElement': The provided value '" + modeStr + "' is not a valid enum value of type SelectionMode.");
      }
      const oldVal = _tfValue(this);
      let st, en;
      if (arguments.length < 3) {
        const sel = _tfGetSel(this);
        st = sel[0]; en = sel[1];
      } else {
        st = _tfToU32(start);
        en = _tfToU32(end);
        if (en < st) throw domEx('IndexSizeError', 'The start offset is greater than the end offset.');
      }
      const len = oldVal.length;
      if (st > len) st = len;
      if (en > len) en = len;
      const rep = _tfNormTextarea(String(replacement));
      const newVal = oldVal.slice(0, st) + rep + oldVal.slice(en);
      this._dirtyValue = true;
      this._value = newVal;
      applyRangeTextMode(this, oldVal, st, en, rep.length, modeStr);
    }
  }

  class HTMLOptionElement extends HTMLElement {
    get text() { return this.textContent.trim(); }
    get value() { const a = this.getAttribute('value'); return a !== null ? a : this.text; }
    set value(v) { this.setAttribute('value', String(v)); }
    get defaultSelected() { return this.hasAttribute('selected'); }
    set defaultSelected(v) { if (v) this.setAttribute('selected', ''); else this.removeAttribute('selected'); }
    get selected() { return this._dirtySelected ? !!this._selected : this.hasAttribute('selected'); }
    set selected(v) { this._dirtySelected = true; this._selected = !!v; }
  }

  class HTMLSelectElement extends HTMLElement {
    get name() { return this.getAttribute('name') || ''; }
    set name(v) { this.setAttribute('name', String(v)); }
    get disabled() { return this.hasAttribute('disabled'); }
    set disabled(v) { if (v) this.setAttribute('disabled', ''); else this.removeAttribute('disabled'); }
    get options() {
      const out = [];
      (function walk(n) {
        for (let c = n.firstChild; c; c = c.nextSibling) {
          if (c instanceof HTMLOptionElement) out.push(c);
          else if (c.firstChild) walk(c);
        }
      })(this);
      return out;
    }
    get selectedIndex() {
      const opts = this.options;
      if (!opts.length) return -1;
      for (let i = 0; i < opts.length; i++) if (opts[i].selected) return i;
      return 0;
    }
    set selectedIndex(idx) {
      const opts = this.options;
      const n = Number(idx) | 0;
      for (let i = 0; i < opts.length; i++) opts[i].selected = (i === n);
    }
    get value() {
      const opts = this.options;
      const idx = this.selectedIndex;
      return idx >= 0 && idx < opts.length ? opts[idx].value : '';
    }
    set value(v) {
      const s = String(v);
      const opts = this.options;
      for (let i = 0; i < opts.length; i++) {
        opts[i].selected = (opts[i].value === s);
      }
    }
    get form() { return _findAncestorForm(this); }
  }

  class HTMLButtonElement extends HTMLElement {
    get type() {
      const t = (this.getAttribute('type') || 'submit').toLowerCase();
      return (t === 'button' || t === 'reset') ? t : 'submit';
    }
    set type(v) { this.setAttribute('type', String(v)); }
    get name() { return this.getAttribute('name') || ''; }
    set name(v) { this.setAttribute('name', String(v)); }
    get value() { return this.getAttribute('value') || ''; }
    set value(v) { this.setAttribute('value', String(v)); }
    get disabled() { return this.hasAttribute('disabled'); }
    set disabled(v) { if (v) this.setAttribute('disabled', ''); else this.removeAttribute('disabled'); }
    get form() { return _findAncestorForm(this); }
    click() {
      if (this.disabled) return;
      const ev = new MouseEvent('click', { bubbles: true, cancelable: true });
      if (!this.dispatchEvent(ev)) return;
      if (this.type === 'submit' && this.form) this.form.requestSubmit(this);
      else if (this.type === 'reset' && this.form) this.form.reset();
    }
  }

  class HTMLLabelElement extends HTMLElement {
    get htmlFor() { return this.getAttribute('for') || ''; }
    set htmlFor(v) { this.setAttribute('for', String(v)); }
    get control() {
      if (this.htmlFor && this.ownerDocument) return this.ownerDocument.getElementById(this.htmlFor);
      const ctrls = _collectFormControls(this, []);
      return ctrls.length ? ctrls[0] : null;
    }
    click() {
      const c = this.control;
      if (c) { c.focus(); if (typeof c.click === 'function') c.click(); }
    }
  }

  class FormData {
    constructor(form) {
      this._entries = [];
      if (form instanceof HTMLFormElement) {
        for (const ctrl of form.elements) {
          if (ctrl.disabled || !ctrl.name) continue;
          if (ctrl instanceof HTMLInputElement) {
            const t = ctrl.type;
            if ((t === 'checkbox' || t === 'radio') && !ctrl.checked) continue;
            if (t === 'submit' || t === 'button' || t === 'reset') continue;
            this._entries.push([ctrl.name, ctrl.value]);
          } else if (ctrl instanceof HTMLTextAreaElement || ctrl instanceof HTMLSelectElement) {
            this._entries.push([ctrl.name, ctrl.value]);
          }
        }
      }
    }
    append(name, value) { this._entries.push([String(name), String(value)]); }
    set(name, value) {
      const k = String(name), v = String(value);
      let replaced = false;
      this._entries = this._entries.filter(([ek]) => {
        if (ek !== k) return true;
        if (!replaced) { replaced = true; return true; }
        return false;
      });
      if (replaced) {
        for (const pair of this._entries) if (pair[0] === k) { pair[1] = v; break; }
      } else {
        this._entries.push([k, v]);
      }
    }
    get(name) { const k = String(name); const f = this._entries.find(([ek]) => ek === k); return f ? f[1] : null; }
    getAll(name) { const k = String(name); return this._entries.filter(([ek]) => ek === k).map(([, v]) => v); }
    has(name) { const k = String(name); return this._entries.some(([ek]) => ek === k); }
    delete(name) { const k = String(name); this._entries = this._entries.filter(([ek]) => ek !== k); }
    entries() { return this._entries[Symbol.iterator](); }
    keys() { return this._entries.map(([k]) => k)[Symbol.iterator](); }
    values() { return this._entries.map(([, v]) => v)[Symbol.iterator](); }
    [Symbol.iterator]() { return this.entries(); }
  }

  class HTMLIFrameElement extends HTMLElement {}

  const HTML_TAG_CTORS = {
    div: HTMLDivElement, span: HTMLSpanElement, p: HTMLParagraphElement,
    a: HTMLAnchorElement, head: HTMLHeadElement, body: HTMLBodyElement,
    html: HTMLHtmlElement, script: HTMLScriptElement, title: HTMLTitleElement,
    form: HTMLFormElement, input: HTMLInputElement, textarea: HTMLTextAreaElement,
    select: HTMLSelectElement, option: HTMLOptionElement, button: HTMLButtonElement,
    label: HTMLLabelElement, iframe: HTMLIFrameElement, dialog: HTMLDialogElement,
    style: HTMLStyleElement, link: HTMLLinkElement
  };

  // --- DOMImplementation & Document ---
  class DOMImplementation {
    constructor(doc) { this._doc = doc; }
    hasFeature() { return true; }
    createDocumentType(qualifiedName, publicId, systemId) {
      if (arguments.length < 3) throw new TypeError("Failed to execute 'createDocumentType': 3 arguments required");
      const qn = String(qualifiedName);
      if (!isValidXmlName(qn)) throw domEx('InvalidCharacterError', `Invalid doctype name: ${qn}`);
      const h = __hk_create_node(K_DOCTYPE, qn, qn);
      const dt = wrapHandle(h, this._doc);
      dt._publicId = String(publicId);
      dt._systemId = String(systemId);
      return dt;
    }
    createHTMLDocument(title) {
      const dh = __hk_create_node(K_DOC, '', '');
      const doc = wrapHandle(dh, null);
      doc._isHtml = true;
      doc._contentType = 'text/html';
      doc.appendChild(doc.implementation.createDocumentType('html', '', ''));
      const html = doc.createElement('html');
      const head = doc.createElement('head');
      if (arguments.length > 0 && title !== undefined) {
        const t = doc.createElement('title');
        t.textContent = String(title);
        head.appendChild(t);
      }
      const body = doc.createElement('body');
      html.appendChild(head);
      html.appendChild(body);
      doc.appendChild(html);
      return doc;
    }
    createDocument(namespace, qualifiedName, doctype = null) {
      const dh = __hk_create_node(K_DOC, '', '');
      const doc = wrapHandle(dh, null);
      doc._isHtml = false;
      const ns = (namespace === null || namespace === undefined || namespace === '') ? null : String(namespace);
      doc._contentType = ns === HTML_NS ? 'application/xhtml+xml' : 'application/xml';
      if (doctype !== null && doctype !== undefined) {
        if (!(doctype instanceof DocumentType)) throw new TypeError('parameter 3 is not of type DocumentType');
        doc.appendChild(doctype);
      }
      const qn = (qualifiedName === null || qualifiedName === undefined) ? '' : String(qualifiedName);
      if (qn.length > 0) {
        doc.appendChild(doc.createElementNS(ns, qn));
      }
      return doc;
    }
  }

  // --- DOMParser (WHATWG DOM Parsing §DOMParser) ---
  // Parses a string into a new Document. The XML path is a small well-formed
  // parser (elements, attributes, text, comments, PIs, CDATA, doctype);
  // the HTML path reuses the fragment parser behind innerHTML.
  function _xmlDecodeEntities(text) {
    return String(text).replace(/&(#x[0-9a-fA-F]+|#[0-9]+|amp|lt|gt|quot|apos);/g,
      (_m, ref) => {
        if (ref.startsWith('#x')) return String.fromCodePoint(parseInt(ref.slice(2), 16));
        if (ref.startsWith('#')) return String.fromCodePoint(parseInt(ref.slice(1), 10));
        return { amp: '&', lt: '<', gt: '>', quot: '"', apos: "'" }[ref] || _m;
      });
  }
  function _parserErrorDocument(doc) {
    // A malformed parse may already have appended a root element; replace it
    // with the parsererror root rather than violating the one-element rule.
    while (doc.firstChild) doc.removeChild(doc.firstChild);
    const root = doc.createElementNS(null, 'parsererror');
    doc.appendChild(root);
    return doc;
  }
  function _parseXmlInto(doc, source) {
    const src = String(source);
    const stack = [doc];
    const top = () => stack[stack.length - 1];
    let i = 0;
    const n = src.length;
    const voidHint = false;
    while (i < n) {
      if (src.startsWith('<!--', i)) {
        const end = src.indexOf('-->', i + 4);
        if (end < 0) return false;
        top().appendChild(doc.createComment(src.slice(i + 4, end)));
        i = end + 3;
      } else if (src.startsWith('<![CDATA[', i)) {
        const end = src.indexOf(']]>', i + 9);
        if (end < 0) return false;
        const cd = doc.createCDATASection(src.slice(i + 9, end));
        top().appendChild(cd);
        i = end + 3;
      } else if (src.startsWith('<?', i)) {
        const end = src.indexOf('?>', i + 2);
        if (end < 0) return false;
        const body = src.slice(i + 2, end);
        const tm = /^([^\s?]+)([\s\S]*)$/.exec(body);
        if (!tm) return false;
        top().appendChild(doc.createProcessingInstruction(tm[1], tm[2].trim()));
        i = end + 2;
      } else if (src.startsWith('<!', i)) {
        const end = src.indexOf('>', i + 2);
        if (end < 0) return false;
        const inner = src.slice(i + 2, end).trim();
        const dm = /^DOCTYPE\s+(\S+)/i.exec(inner);
        if (dm) {
          try { top().appendChild(doc.implementation.createDocumentType(dm[1], '', '')); } catch (_e) { return false; }
        }
        i = end + 1;
      } else if (src.startsWith('</', i)) {
        const end = src.indexOf('>', i + 2);
        if (end < 0) return false;
        const name = src.slice(i + 2, end).trim();
        if (!name || stack.length <= 1) return false;
        const cur = top();
        const curName = cur._prefix ? (cur._prefix + ':' + cur._localName) : cur._localName;
        if (curName !== name) return false;
        stack.pop();
        i = end + 1;
      } else if (src[i] === '<') {
        const end = src.indexOf('>', i + 1);
        if (end < 0) return false;
        let body = src.slice(i + 1, end);
        const selfClose = /\/\s*$/.test(body);
        if (selfClose) body = body.replace(/\/\s*$/, '');
        const nm = /^([^\s/>]+)([\s\S]*)$/.exec(body.trim());
        if (!nm) return false;
        const qn = nm[1];
        let prefix = null, local = qn;
        const colon = qn.indexOf(':');
        if (colon >= 0) { prefix = qn.slice(0, colon); local = qn.slice(colon + 1); }
        let el;
        try {
          el = prefix ? doc.createElementNS(null, qn) : doc.createElement(qn);
        } catch (_e) { return false; }
        const attrStr = nm[2] || '';
        const are = /([^\s=/>"']+)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'=<>`]+)))?/g;
        let am;
        while ((am = are.exec(attrStr)) !== null) {
          const av = am[2] !== undefined ? am[2] : (am[3] !== undefined ? am[3] : (am[4] || ''));
          try { el.setAttribute(am[1], _xmlDecodeEntities(av)); } catch (_e) { return false; }
        }
        top().appendChild(el);
        if (!selfClose) stack.push(el);
        i = end + 1;
      } else {
        const next = src.indexOf('<', i);
        const text = src.slice(i, next < 0 ? n : next);
        if (text) top().appendChild(doc.createTextNode(_xmlDecodeEntities(text)));
        i = next < 0 ? n : next;
      }
    }
    if (stack.length !== 1) return false;
    return true;
  }
  class DOMParser {
    parseFromString(source, mimeType) {
      if (arguments.length < 2) {
        throw new TypeError("Failed to execute 'parseFromString': 2 arguments required");
      }
      const text = `${source}`;
      const contentType = `${mimeType}`;
      if (contentType === 'text/html') {
        const dh = __hk_create_node(K_DOC, '', '');
        const doc = wrapHandle(dh, null);
        doc._isHtml = true;
        doc._contentType = 'text/html';
        const html = doc.createElement('html');
        const head = doc.createElement('head');
        const body = doc.createElement('body');
        html.appendChild(head);
        html.appendChild(body);
        doc.appendChild(html);
        body.innerHTML = text;
        return doc;
      }
      if (contentType === 'application/xml' || contentType === 'text/xml' ||
          contentType === 'application/xhtml+xml' || contentType === 'image/svg+xml') {
        const dh = __hk_create_node(K_DOC, '', '');
        const doc = wrapHandle(dh, null);
        doc._isHtml = false;
        doc._contentType = contentType;
        if (!_parseXmlInto(doc, text)) return _parserErrorDocument(doc);
        return doc;
      }
      throw new TypeError(`DOMParser: unsupported MIME type ${contentType}`);
    }
  }

  let _readyState = 'loading';
  // FontFaceSet backing store for document.fonts (CSS Fonts 4 §4.5).
  // Hokka registers @font-face bytes natively in Goose (css.goose) and has no
  // JS FontFace objects yet, so the set is honestly empty: no entries are
  // fabricated and load()/check() never claim a font is available. `ready`
  // still resolves at load completion, which is exactly what the ~190
  // `document.fonts.ready.then(...)` WPT files need to register subtests.
  const _fontFaceSetFonts = new Set();
  let _fontFaceSetReadyPromise = null;
  let _fontFaceSetReadyResolve = null;
  function _fontFaceSetStatus() {
    return _readyState === 'complete' ? 'loaded' : 'loading';
  }
  function _ensureFontFaceSetReadyPromise() {
    if (!_fontFaceSetReadyPromise) {
      if (_readyState === 'complete') {
        _fontFaceSetReadyPromise = Promise.resolve(_mainFontFaceSet);
      } else {
        _fontFaceSetReadyPromise = new Promise((resolve) => { _fontFaceSetReadyResolve = resolve; });
      }
    }
    return _fontFaceSetReadyPromise;
  }
  function _resolveFontFaceSetReady() {
    if (_fontFaceSetReadyResolve) {
      const resolveReady = _fontFaceSetReadyResolve;
      _fontFaceSetReadyResolve = null;
      resolveReady(_mainFontFaceSet);
    } else if (!_fontFaceSetReadyPromise) {
      _fontFaceSetReadyPromise = Promise.resolve(_mainFontFaceSet);
    }
  }
  class FontFaceSet extends EventTarget {
    constructor() {
      super();
      // CSS Fonts 4: FontFaceSet has no public constructor (only via
      // document.fonts / CSSFontFaceRule). `_mainFontFaceSet` constructs its
      // one instance through an internal token; direct `new FontFaceSet()`
      // throws TypeError as in Chromium.
      if (!this._hokkaInternalConstruction) {
        throw new TypeError("Failed to construct 'FontFaceSet': Illegal constructor");
      }
    }
    get status() { return _fontFaceSetStatus(); }
    get ready() { return _ensureFontFaceSetReadyPromise(); }
    get size() { return _fontFaceSetFonts.size; }
    add(fontFace) {
      // No FontFace implementation exists to register; keep the set empty
      // rather than fabricating a loaded face. Spec callers pass a FontFace.
      if (fontFace === null || fontFace === undefined) {
        throw domEx('TypeError', "Failed to execute 'add' on 'FontFaceSet': parameter 1 is not of type 'FontFace'");
      }
      return this;
    }
    delete(fontFace) {
      if (fontFace === null || fontFace === undefined) {
        throw domEx('TypeError', "Failed to execute 'delete' on 'FontFaceSet': parameter 1 is not of type 'FontFace'");
      }
      return false;
    }
    clear() { return this; }
    has(fontFace) { return _fontFaceSetFonts.has(fontFace); }
    check(font, text) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'check' on 'FontFaceSet': 1 argument required");
      // Without JS FontFace loading, no web font can be confirmed available;
      // generic/system families are not web fonts, so false is honest here.
      return false;
    }
    load(font, text) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'load' on 'FontFaceSet': 1 argument required");
      return Promise.resolve([]);
    }
    forEach(callback, thisArg) {
      if (typeof callback !== 'function') throw new TypeError("Failed to execute 'forEach' on 'FontFaceSet': parameter 1 is not of type 'Function'");
      _fontFaceSetFonts.forEach((value) => { callback.call(thisArg, value, value, this); });
    }
    entries() { return _fontFaceSetFonts.entries(); }
    keys() { return _fontFaceSetFonts.keys(); }
    values() { return _fontFaceSetFonts.values(); }
    [Symbol.iterator]() { return _fontFaceSetFonts[Symbol.iterator](); }
    get onloading() { return this._onloading || null; }
    set onloading(handler) { this._onloading = handler; }
    get onloadingdone() { return this._onloadingdone || null; }
    set onloadingdone(handler) { this._onloadingdone = handler; }
    get onloadingerror() { return this._onloadingerror || null; }
    set onloadingerror(handler) { this._onloadingerror = handler; }
  }
  const _mainFontFaceSet = Object.create(FontFaceSet.prototype);
  _mainFontFaceSet._hokkaInternalConstruction = true;
  _mainFontFaceSet._listeners = null;
  const _docUrl = __hk_doc_url() || 'about:blank';
  // Cookie jar preserving per-cookie attributes for Depo snapshot.
  const _cookieMap = new Map();
  function _setCookieStr(raw) {
    const parts = String(raw).split(';');
    const nv = (parts[0] || '').trim();
    if (!nv) return;
    const eq = nv.indexOf('=');
    const name = eq >= 0 ? nv.slice(0, eq).trim() : '';
    const value = eq >= 0 ? nv.slice(eq + 1).trim() : nv;
    if (!name) return;
    let domain = '';
    let path = '/';
    let expires = 'session';
    const flags = [];
    let maxAgeDelete = false;
    for (let i = 1; i < parts.length; i++) {
      const attr = parts[i].trim();
      if (!attr) continue;
      const aeq = attr.indexOf('=');
      const ak = (aeq >= 0 ? attr.slice(0, aeq) : attr).trim().toLowerCase();
      const av = aeq >= 0 ? attr.slice(aeq + 1).trim() : '';
      if (ak === 'domain') domain = av;
      else if (ak === 'path') path = av || '/';
      else if (ak === 'expires') expires = av;
      else if (ak === 'max-age') {
        const sec = Number(av);
        if (Number.isFinite(sec) && sec <= 0) maxAgeDelete = true;
        else expires = `${av}s`;
      } else if (ak === 'secure') flags.push('Secure');
      else if (ak === 'httponly') flags.push('HttpOnly');
      else if (ak === 'samesite') flags.push('SameSite=' + av);
    }
    if (maxAgeDelete) {
      _cookieMap.delete(name);
      return;
    }
    if (!domain && g.location && g.location.hostname) domain = g.location.hostname;
    _cookieMap.set(name, { name, value, domain, path, expires, flags: flags.join(' · ') });
  }

  class Document extends Node {
    constructor() {
      const dh = __hk_create_node(K_DOC, '', '');
      const doc = wrapHandle(dh, null);
      doc._isHtml = false;
      doc._contentType = 'application/xml';
      return doc;
    }
    get implementation() {
      if (!this._impl) this._impl = new DOMImplementation(this);
      return this._impl;
    }
    get title() {
      const r = queryAllIn(this, 'title');
      return r.length ? r[0].textContent : __hk_doc_title();
    }
    set title(v) {
      const r = queryAllIn(this, 'title');
      if (r.length) r[0].textContent = String(v);
    }
    get readyState() { return _readyState; }
    get fonts() { return _mainFontFaceSet; }
    get onreadystatechange() { return this._onreadystatechange || null; }
    set onreadystatechange(handler) { this._onreadystatechange = handler; }
    get URL() { return _docUrl; }
    get documentURI() { return _docUrl; }
    get compatMode() { return 'CSS1Compat'; }
    get characterSet() { return 'UTF-8'; }
    get contentType() { return this._contentType || 'text/html'; }
    get doctype() { return this._childNodesArray().find(n => n.nodeType === 10) || null; }
    get documentElement() {
      // WHATWG DOM §Document.documentElement: the first element child, or
      // null when the document has none. _childNodesArray is already
      // handle-based; this must not depend on wrapper-cache hits.
      return this._childNodesArray().find(n => n.nodeType === 1) || null;
    }
    get cookie() {
      return Array.from(_cookieMap.values()).map(c => `${c.name}=${c.value}`).join('; ');
    }
    set cookie(v) { _setCookieStr(v); }
    get head() {
      const de = this.documentElement;
      return de ? (de._childNodesArray().find(n => n.nodeType === 1 && n._localName === 'head') || null) : null;
    }
    get body() {
      const de = this.documentElement;
      return de ? (de._childNodesArray().find(n => n.nodeType === 1 && (n._localName === 'body' || n._localName === 'frameset')) || null) : null;
    }
    get children() { return new HTMLCollection(() => this._childNodesArray().filter(n => n.nodeType === 1)); }
    get firstElementChild() { return this.documentElement; }
    get lastElementChild() { return this.documentElement; }
    get childElementCount() { return this.documentElement ? 1 : 0; }
    get styleSheets() {
      // CSSOM §Document.styleSheets: live list over <style> elements and
      // stylesheet <link> elements in this document. The getter is defined
      // here in the class body; the list factory is exposed on the global
      // once the CSSOM classes exist (same pattern as Document.implementation).
      if (typeof g.__hokka_documentStyleSheetsList === 'function') {
        return g.__hokka_documentStyleSheetsList(this);
      }
      return Object.freeze([]);
    }
    getElementById(id) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'getElementById': 1 argument required");
      const s = String(id);
      if (!s) {
        _recordNullOrigin(`document.getElementById(${JSON.stringify(s)})`);
        return null;
      }
      const res = wrapHandle(__hk_find_by_id_in(this.__h, s), this);
      if (!res) _recordNullOrigin(`document.getElementById(${JSON.stringify(s)})`);
      return res;
    }
    getElementsByTagName(tag) { return new HTMLCollection(() => getByTagIn(this, tag)); }
    getElementsByClassName(names) { return new HTMLCollection(() => getByClassIn(this, names)); }
    querySelector(sel) {
      const s = String(sel);
      const r = queryAllIn(this, s);
      if (!r.length) {
        _recordNullOrigin(`document.querySelector(${JSON.stringify(s)})`);
        return null;
      }
      return r[0];
    }
    querySelectorAll(sel) { const snap = queryAllIn(this, String(sel)); return new NodeList(() => snap); }
    append(...nodes) { this.appendChild(convertNodesOrStrings(this, nodes)); }
    prepend(...nodes) { this.insertBefore(convertNodesOrStrings(this, nodes), this.firstChild); }
    replaceChildren(...nodes) {
      const frag = convertNodesOrStrings(this, nodes);
      while (this.firstChild) this.removeChild(this.firstChild);
      if (nodes.length > 0) this.appendChild(frag);
    }
    createElement(localName) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createElement': 1 argument required");
      const raw = String(localName);
      if (!isValidXmlName(raw)) throw domEx('InvalidCharacterError', `Invalid tag name: ${raw}`);
      const name = this._isHtml ? raw.toLowerCase() : raw;
      const h = __hk_create_node(K_ELEM, name, '');
      const el = wrapHandle(h, this);
      el._ns = this._isHtml ? HTML_NS : null;
      el._prefix = null;
      el._localName = name;
      return el;
    }
    createElementNS(namespace, qualifiedName) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'createElementNS': 2 arguments required");
      const ns = (namespace === null || namespace === undefined || namespace === '') ? null : String(namespace);
      const qn = String(qualifiedName);
      if (!isValidXmlName(qn)) throw domEx('InvalidCharacterError', `Invalid qualified name: ${qn}`);
      let prefix = null, localName = qn;
      const colon = qn.indexOf(':');
      if (colon >= 0) {
        prefix = qn.slice(0, colon);
        localName = qn.slice(colon + 1);
        if (!prefix || !localName || localName.includes(':')) throw domEx('NamespaceError', 'Invalid QName');
        if (ns === null) throw domEx('NamespaceError', 'Prefix requires non-null namespace');
        if (prefix === 'xml' && ns !== XML_NS) throw domEx('NamespaceError', 'xml prefix requires XML namespace');
        if ((qn === 'xmlns' || prefix === 'xmlns') && ns !== XMLNS_NS) throw domEx('NamespaceError', 'xmlns requires XMLNS namespace');
      }
      if (ns === XMLNS_NS && qn !== 'xmlns' && prefix !== 'xmlns') throw domEx('NamespaceError', 'XMLNS namespace requires xmlns');
      const h = __hk_create_node(K_ELEM, localName, '');
      const el = wrapHandle(h, this);
      el._ns = ns;
      el._prefix = prefix;
      el._localName = localName;
      return el;
    }
    createTextNode(data) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createTextNode': 1 argument required");
      const h = __hk_create_node(K_TEXT, '', String(data));
      return wrapHandle(h, this);
    }
    createCDATASection(data) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createCDATASection': 1 argument required");
      if (this._isHtml) throw domEx('NotSupportedError', 'CDATASection is not supported in HTML documents.');
      const s = String(data);
      if (s.includes(']]>')) throw domEx('InvalidCharacterError', 'CDATASection cannot contain ]]>');
      const h = __hk_create_node(K_TEXT, '', s);
      const node = wrapHandle(h, this);
      Object.setPrototypeOf(node, CDATASection.prototype);
      node._isCdata = true;
      return node;
    }
    createComment(data) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createComment': 1 argument required");
      const h = __hk_create_node(K_COMMENT, '', String(data));
      return wrapHandle(h, this);
    }
    createDocumentFragment() {
      const h = __hk_create_node(K_FRAG, '', '');
      return wrapHandle(h, this);
    }
    createProcessingInstruction(target, data) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'createProcessingInstruction': 2 arguments required");
      const t = String(target), d = String(data);
      // PI target must match XML's Name production (WHATWG DOM).
      if (!_isXmlName(t) || /^xml$/i.test(t)) throw domEx('InvalidCharacterError', `Invalid PI target: ${t}`);
      if (d.includes('?>')) throw domEx('InvalidCharacterError', 'PI data cannot contain ?>');
      const h = __hk_create_node(K_PI, t, d);
      const pi = wrapHandle(h, this);
      pi._target = t;
      return pi;
    }
    createAttribute(name) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createAttribute': 1 argument required");
      const raw = String(name);
      // WHATWG DOM: createAttribute rejects only the empty string.
      if (raw.length === 0) throw domEx('InvalidCharacterError', 'Invalid attribute name: ');
      const stored = this._isHtml ? raw.toLowerCase() : raw;
      return makeAttrObj(null, stored, null, null);
    }
    createAttributeNS(namespace, qualifiedName) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'createAttributeNS': 2 arguments required");
      const qn = String(qualifiedName);
      if (!isValidXmlName(qn)) throw domEx('InvalidCharacterError', `Invalid attribute name: ${qn}`);
      const ns = (namespace === null || namespace === undefined || namespace === '') ? null : String(namespace);
      let prefix = null, localName = qn;
      const colon = qn.indexOf(':');
      if (colon >= 0) {
        prefix = qn.slice(0, colon);
        localName = qn.slice(colon + 1);
        if (!prefix || !localName || localName.includes(':')) throw domEx('NamespaceError', 'Invalid QName');
        if (ns === null) throw domEx('NamespaceError', 'Prefix requires non-null namespace');
      }
      return makeAttrObj(null, qn, ns, prefix);
    }
    createEvent(iface) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createEvent': 1 argument required");
      const k = String(iface).toLowerCase();
      const validLegacy = new Set([
        'beforeunloadevent', 'compositionevent', 'customevent', 'devicemotionevent',
        'deviceorientationevent', 'dragevent', 'event', 'events', 'focusevent',
        'hashchangeevent', 'htmlevents', 'keyboardevent', 'messageevent',
        'mouseevent', 'mouseevents', 'storageevent', 'svgevents', 'textevent',
        'touchevent', 'uievent', 'uievents'
      ]);
      if (!validLegacy.has(k)) {
        throw domEx('NotSupportedError', `Unsupported event interface: ${iface}`);
      }
      let ev;
      if (k === 'customevent') ev = new CustomEvent('');
      else if (k === 'mouseevent' || k === 'mouseevents') ev = new MouseEvent('');
      else if (k === 'uievent' || k === 'uievents') ev = new UIEvent('');
      else ev = new Event('');
      ev._initialized = false;
      return ev;
    }
    adoptNode(node) {
      if (!(node instanceof Node)) throw new TypeError("parameter 1 is not of type 'Node'");
      if (node.nodeType === 9) throw domEx('NotSupportedError', 'Cannot adopt a Document.');
      if (node.parentNode) node.parentNode.removeChild(node);
      adoptSubtree(node, this);
      return node;
    }
    importNode(node, deep = false) {
      if (!(node instanceof Node)) throw new TypeError("parameter 1 is not of type 'Node'");
      if (node.nodeType === 9) throw domEx('NotSupportedError', 'Cannot import a Document.');
      const copy = node.cloneNode(!!deep);
      adoptSubtree(copy, this);
      return copy;
    }
  }

  class XMLDocument extends Document {}

  // --- Wire global Window / Document / Lifecycle ---
  const rootH = __hk_doc_root();
  mainDoc = rootH ? wrapHandle(rootH, null) : new Document();
  mainDoc._isHtml = true;
  mainDoc._contentType = 'text/html';

  g.DOMException = DOMException;
  g.Event = Event;
  g.CustomEvent = CustomEvent;
  g.UIEvent = UIEvent;
  g.MouseEvent = MouseEvent;
  g.EventTarget = EventTarget;
  // --- MessageChannel / MessagePort / MessageEvent (HTML §9.4) ---
  // Delivery is a task (setTimeout 0) after start(). Transferred ArrayBuffers
  // are detached synchronously at postMessage, as the spec requires.
  class MessageEvent extends Event {
    constructor(type, init) {
      super(type, init);
      const o = init || {};
      this.data = 'data' in o ? o.data : null;
      this.origin = o.origin !== undefined ? String(o.origin) : '';
      this.lastEventId = o.lastEventId !== undefined ? String(o.lastEventId) : '';
      this.source = o.source !== undefined ? o.source : null;
      this.ports = o.ports ? Array.from(o.ports) : [];
    }
  }

  function dataCloneError(what) {
    return new DOMException(`Failed to execute 'postMessage': ${what} could not be cloned.`, 'DataCloneError');
  }

  // Structured clone of the common cases: primitives, arrays, plain objects,
  // Date, Map, Set, ArrayBuffer and views. `memo` keeps shared identity and
  // maps transferred buffers to their moved replacements.
  function structuredCopy(value, memo) {
    if (value === null || (typeof value !== 'object' && typeof value !== 'function')) {
      if (typeof value === 'symbol') throw dataCloneError('symbol');
      return value;
    }
    if (typeof value === 'function') throw dataCloneError('function');
    if (memo.has(value)) return memo.get(value);
    let out;
    if (value instanceof ArrayBuffer) {
      out = value.slice(0);
      memo.set(value, out);
    } else if (ArrayBuffer.isView(value)) {
      const buf = structuredCopy(value.buffer, memo);
      out = value instanceof DataView
        ? new DataView(buf, value.byteOffset, value.byteLength)
        : new value.constructor(buf, value.byteOffset, value.length);
      memo.set(value, out);
    } else if (value instanceof Date) {
      out = new Date(value.getTime());
      memo.set(value, out);
    } else if (value instanceof Map) {
      out = new Map();
      memo.set(value, out);
      for (const [k, v] of value) out.set(structuredCopy(k, memo), structuredCopy(v, memo));
    } else if (value instanceof Set) {
      out = new Set();
      memo.set(value, out);
      for (const v of value) out.add(structuredCopy(v, memo));
    } else {
      out = Array.isArray(value) ? [] : {};
      memo.set(value, out);
      for (const k of Object.keys(value)) out[k] = structuredCopy(value[k], memo);
    }
    return out;
  }

  class MessagePort extends EventTarget {
    constructor() {
      super();
      this._other = null;
      this._queue = [];
      this._started = false;
      this._closed = false;
      this._scheduled = false;
      this._onmessage = null;
    }
    get onmessage() { return this._onmessage; }
    set onmessage(fn) { this._onmessage = fn; this.start(); }
    postMessage(message, transfer) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'postMessage' on 'MessagePort': 1 argument required");
      if (transfer !== undefined && transfer !== null &&
          typeof transfer[Symbol.iterator] !== 'function') {
        throw new TypeError("Failed to execute 'postMessage' on 'MessagePort': transfer is not iterable");
      }
      // Validate and clone before detaching anything: a clone error must leave
      // the caller's buffers intact. Each original is detached only after success.
      const moving = transfer === undefined || transfer === null ? [] : Array.from(transfer);
      const memo = new Map();
      for (const b of moving) {
        if (!(b instanceof ArrayBuffer) || memo.has(b) || b.detached) throw dataCloneError('transfer list entry');
        const copy = new ArrayBuffer(b.byteLength);
        new Uint8Array(copy).set(new Uint8Array(b));
        memo.set(b, copy);
      }
      const data = structuredCopy(message, memo);
      for (const b of moving) b.transfer();
      const target = this._other;
      if (this._closed || !target || target._closed) return;
      target._queue.push(data);
      if (target._started) target._schedule();
    }
    start() {
      if (this._closed) return;
      this._started = true;
      this._schedule();
    }
    close() {
      this._closed = true;
      if (this._other) this._other._other = null;
      this._other = null;
    }
    _schedule() {
      if (this._scheduled || this._queue.length === 0) return;
      this._scheduled = true;
      // One message per task (HTML §9.4.3): later messages wait for a new task.
      g.setTimeout(() => {
        this._scheduled = false;
        if (!this._started || this._closed || this._queue.length === 0) return;
        this.dispatchEvent(new MessageEvent('message', { data: this._queue.shift() }));
        this._schedule();
      }, 0);
    }
  }

  class MessageChannel {
    constructor() {
      this.port1 = new MessagePort();
      this.port2 = new MessagePort();
      this.port1._other = this.port2;
      this.port2._other = this.port1;
    }
  }

  g.MessageEvent = MessageEvent;
  g.MessagePort = MessagePort;
  g.MessageChannel = MessageChannel;
  g.Node = Node;
  g.CharacterData = CharacterData;
  g.Text = Text;
  g.CDATASection = CDATASection;
  g.Comment = Comment;
  g.ProcessingInstruction = ProcessingInstruction;
  g.DocumentType = DocumentType;
  g.DocumentFragment = DocumentFragment;
  g.Element = Element;
  g.HTMLElement = HTMLElement;
  g.HTMLDivElement = HTMLDivElement;
  g.HTMLSpanElement = HTMLSpanElement;
  g.HTMLParagraphElement = HTMLParagraphElement;
  g.HTMLAnchorElement = HTMLAnchorElement;
  g.HTMLHeadElement = HTMLHeadElement;
  g.HTMLBodyElement = HTMLBodyElement;
  g.HTMLHtmlElement = HTMLHtmlElement;
  g.HTMLStyleElement = HTMLStyleElement;
  g.HTMLLinkElement = HTMLLinkElement;
  g.HTMLScriptElement = HTMLScriptElement;
  g.HTMLTitleElement = HTMLTitleElement;
  g.HTMLFormElement = HTMLFormElement;
  g.HTMLInputElement = HTMLInputElement;
  g.HTMLTextAreaElement = HTMLTextAreaElement;
  g.HTMLSelectElement = HTMLSelectElement;
  g.HTMLOptionElement = HTMLOptionElement;
  g.HTMLButtonElement = HTMLButtonElement;
  g.HTMLLabelElement = HTMLLabelElement;
  g.HTMLDialogElement = HTMLDialogElement;
  g.FormData = FormData;
  g.HTMLButtonElement = HTMLButtonElement;
  g.HTMLIFrameElement = HTMLIFrameElement;
  g.Attr = Attr;
  g.NodeList = NodeList;
  g.HTMLCollection = HTMLCollection;
  g.DOMImplementation = DOMImplementation;
  g.CSSStyleDeclaration = CSSStyleDeclaration;
  g.DOMParser = DOMParser;
  g.Document = Document;
  g.XMLDocument = XMLDocument;
  g.FontFaceSet = FontFaceSet;

  // --- CSSOM: StyleSheetList, CSSStyleSheet, CSSRuleList, CSS*Rule (CSSOM / CSS Conditional) ---
  // WHY: WPT CSS suites reach parsed stylesheets exclusively through
  // document.styleSheets[i].cssRules, <style>.sheet and insertRule/deleteRule.
  // Before this surface every such read was `undefined`, which surfaced in the
  // runner cluster queue as missing-api:cssRules (583) and numeric-index
  // artifacts missing-api:1/0 (reading '1'/'0' on undefined indexes).
  // WHAT: a JS-level CSSOM over the element text that already lives in Goose.
  // <style> text is read live via textContent on every list access, so DOM
  // mutation and insertRule stay consistent within the page. Rules inserted
  // through CSSOM are also written back into the owning <style> element text
  // on a best-effort basis so the Goose style engine (which re-collects
  // <style> text at layout) observes them; the JS rule objects remain the
  // authoritative CSSOM view for this document execution.
  // Serialization follows CSSOM "serialize a CSS rule" for the rule kinds
  // below; declaration values are whitespace-collapsed and a bare `0` length
  // in a length-valued property serializes as `0px` (verified in Chromium).
  const CSS_RULE_TYPE_BY_KIND = {
    import: 3, media: 4, fontface: 5, page: 6, keyframes: 7, namespace: 10,
    counterstyle: 11, supports: 12, fontfeaturevalues: 14, layerblock: 0,
    layerstatement: 0, container: 0, property: 0, style: 1, unknown: 0,
  };
  const CSS_ZERO_LENGTH_PROPERTIES = new Set([
    'width', 'height', 'min-width', 'min-height', 'max-width', 'max-height',
    'margin', 'margin-top', 'margin-right', 'margin-bottom', 'margin-left',
    'padding', 'padding-top', 'padding-right', 'padding-bottom', 'padding-left',
    'top', 'right', 'bottom', 'left', 'font-size', 'border-width',
    'border-top-width', 'border-right-width', 'border-bottom-width', 'border-left-width',
    'outline-width', 'gap', 'row-gap', 'column-gap', 'flex-basis', 'text-indent',
    'letter-spacing', 'word-spacing',
  ]);

  function cssCollapseWhitespace(text) {
    return String(text).replace(/\/\*[\s\S]*?\*\//g, ' ')
      .replace(/\s+/g, ' ').trim();
  }

  function cssSerializeDeclarationValue(propertyName, value) {
    let v = cssCollapseWhitespace(value);
    if (v === '0' && CSS_ZERO_LENGTH_PROPERTIES.has(propertyName)) return '0px';
    return v;
  }

  // Splits a declaration block body into {name, value, important} entries.
  // Semicolons inside strings/parens do not split. Empty names are dropped,
  // matching CSSOM's "parse a declaration block" dropping of bad declarations.
  function parseCssDeclarations(body) {
    const declarations = [];
    const src = String(body);
    let start = 0;
    let parenDepth = 0;
    let quote = null;
    const flush = (end) => {
      const chunk = src.slice(start, end);
      const colon = chunk.indexOf(':');
      if (colon <= 0) return;
      const name = chunk.slice(0, colon).trim().toLowerCase();
      if (!name) return;
      let value = chunk.slice(colon + 1).trim();
      let important = false;
      const importantMatch = /!\s*important\s*$/i.exec(value);
      if (importantMatch) {
        important = true;
        value = value.slice(0, importantMatch.index).trim();
      }
      value = cssSerializeDeclarationValue(name, value);
      if (value === '') return;
      declarations.push({ name, value, important });
    };
    for (let i = 0; i < src.length; i++) {
      const ch = src[i];
      if (quote) {
        if (ch === '\\') { i += 1; continue; }
        if (ch === quote) quote = null;
        continue;
      }
      if (ch === '"' || ch === "'") { quote = ch; continue; }
      if (ch === '(') { parenDepth += 1; continue; }
      if (ch === ')') { if (parenDepth > 0) parenDepth -= 1; continue; }
      if (ch === ';' && parenDepth === 0) {
        flush(i);
        start = i + 1;
      }
    }
    flush(src.length);
    return declarations;
  }

  function serializeCssDeclarations(declarations) {
    return declarations.map((d) => `${d.name}: ${d.value}${d.important ? ' !important' : ''};`).join(' ');
  }

  function cssCamelToKebab(prop) {
    return String(prop).replace(/[A-Z]/g, (m) => '-' + m.toLowerCase());
  }
  function cssKebabToCamel(prop) {
    return String(prop).replace(/-([a-z])/g, (_m, c) => c.toUpperCase());
  }

  class CSSRuleStyleDeclaration {
    constructor(declarations) {
      this._declarations = declarations || [];
      this._ownerRule = null;
      return new Proxy(this, {
        get(target, prop, receiver) {
          if (typeof prop === 'string' && prop !== 'cssText' && prop !== 'length' &&
              typeof Reflect.get(target, prop, receiver) === 'undefined' &&
              !/^(_|get|set|remove|item)/.test(prop)) {
            const kebab = cssCamelToKebab(prop);
            const entry = target._declarations.find((d) => d.name === kebab);
            if (entry) return entry.value;
          }
          return Reflect.get(target, prop, receiver);
        },
        set(target, prop, value) {
          if (typeof prop === 'string' && prop !== 'cssText' &&
              typeof Reflect.get(target, prop) === 'undefined' &&
              !/^(_|get|set|remove|item)/.test(prop)) {
            target.setProperty(cssCamelToKebab(prop), String(value));
            return true;
          }
          return Reflect.set(target, prop, value);
        },
      });
    }
    get cssText() { return serializeCssDeclarations(this._declarations); }
    set cssText(value) {
      this._declarations = parseCssDeclarations(String(value));
      this._syncOwnerRule();
    }
    get length() { return this._declarations.length; }
    item(index) {
      const entry = this._declarations[Number(index) >>> 0];
      return entry ? entry.name : '';
    }
    getPropertyValue(property) {
      const name = String(property).toLowerCase();
      const entry = this._declarations.find((d) => d.name === name);
      return entry ? entry.value : '';
    }
    getPropertyPriority(property) {
      const name = String(property).toLowerCase();
      const entry = this._declarations.find((d) => d.name === name);
      return entry && entry.important ? 'important' : '';
    }
    setProperty(property, value, priority) {
      const name = String(property).toLowerCase();
      const serialized = cssSerializeDeclarationValue(name, String(value));
      const important = priority !== undefined && String(priority).toLowerCase() === 'important';
      const existing = this._declarations.find((d) => d.name === name);
      if (existing) {
        existing.value = serialized;
        existing.important = important;
      } else {
        this._declarations.push({ name, value: serialized, important });
      }
      this._syncOwnerRule();
    }
    removeProperty(property) {
      const name = String(property).toLowerCase();
      const index = this._declarations.findIndex((d) => d.name === name);
      const previous = index >= 0 ? this._declarations[index].value : '';
      if (index >= 0) this._declarations.splice(index, 1);
      this._syncOwnerRule();
      return previous;
    }
    _syncOwnerRule() {
      if (this._ownerRule && typeof this._ownerRule._syncTextFromStyle === 'function') {
        this._ownerRule._syncTextFromStyle();
      }
    }
  }

  class CSSRule {
    constructor(kind, prelude, body, parentRule) {
      this._kind = kind;
      this._prelude = prelude || '';
      this._parentRule = parentRule || null;
      this._parentStyleSheet = null;
      this._children = null; // parsed lazily for grouping rules
      this._bodyText = body || '';
      this._style = null;
      this._selectorTextOverride = null;
      this._keyTextOverride = null;
    }
    get type() { return CSS_RULE_TYPE_BY_KIND[this._kind] || 0; }
    get cssText() { return serializeCssRule(this); }
    set cssText(_value) { /* CSSOM: cssText is read-only on CSSRule */ }
    get parentStyleSheet() { return this._parentStyleSheet; }
    get parentRule() { return this._parentRule; }
    _declarationStyle() {
      if (!this._style) {
        this._style = new CSSRuleStyleDeclaration(parseCssDeclarations(this._bodyText));
        this._style._ownerRule = this;
      }
      return this._style;
    }
    _syncTextFromStyle() {
      // Declaration objects are authoritative after mutation; cssText reads
      // serialize from _style, so no text write-back is needed here.
    }
    _groupingChildren() {
      if (this._children === null) {
        this._children = parseCssRuleList(this._bodyText, this);
      }
      return this._children;
    }
  }
  Object.assign(CSSRule, {
    STYLE_RULE: 1, CHARSET_RULE: 2, IMPORT_RULE: 3, MEDIA_RULE: 4,
    FONT_FACE_RULE: 5, PAGE_RULE: 6, KEYFRAMES_RULE: 7, KEYFRAME_RULE: 8,
    NAMESPACE_RULE: 10, COUNTER_STYLE_RULE: 11, SUPPORTS_RULE: 12,
    DOCUMENT_RULE: 13, FONT_FEATURE_VALUES_RULE: 14, VIEWPORT_RULE: 15,
  });
  Object.assign(CSSRule.prototype, {
    STYLE_RULE: 1, CHARSET_RULE: 2, IMPORT_RULE: 3, MEDIA_RULE: 4,
    FONT_FACE_RULE: 5, PAGE_RULE: 6, KEYFRAMES_RULE: 7, KEYFRAME_RULE: 8,
    NAMESPACE_RULE: 10, COUNTER_STYLE_RULE: 11, SUPPORTS_RULE: 12,
    DOCUMENT_RULE: 13, FONT_FEATURE_VALUES_RULE: 14, VIEWPORT_RULE: 15,
  });

  class CSSStyleRule extends CSSRule {
    get selectorText() {
      return this._selectorTextOverride !== null ? this._selectorTextOverride : cssCollapseWhitespace(this._prelude);
    }
    set selectorText(value) {
      const next = cssCollapseWhitespace(String(value));
      if (next) this._selectorTextOverride = next;
    }
    get style() { return this._declarationStyle(); }
  }
  class CSSKeyframeRule extends CSSRule {
    get keyText() {
      return this._keyTextOverride !== null ? this._keyTextOverride : cssCollapseWhitespace(this._prelude);
    }
    set keyText(value) { this._keyTextOverride = cssCollapseWhitespace(String(value)); }
    get style() { return this._declarationStyle(); }
  }
  class CSSFontFaceRule extends CSSRule {
    get style() { return this._declarationStyle(); }
  }
  class CSSPageRule extends CSSRule {
    get selectorText() { return cssCollapseWhitespace(this._prelude); }
    get style() { return this._declarationStyle(); }
  }
  class CSSGroupingRule extends CSSRule {
    get cssRules() { return makeCssRuleList(() => this._groupingChildren()); }
    insertRule(ruleText, index) {
      return insertCssRule(this._groupingChildren(), this, String(ruleText), index, false);
    }
    deleteRule(index) { deleteCssRule(this._groupingChildren(), index); }
  }
  class CSSMediaRule extends CSSGroupingRule {
    get media() { return makeMediaListFromPrelude(this._prelude); }
    get conditionText() { return cssCollapseWhitespace(this._prelude); }
  }
  class CSSSupportsRule extends CSSGroupingRule {
    get conditionText() { return cssCollapseWhitespace(this._prelude); }
  }
  class CSSContainerRule extends CSSGroupingRule {
    get containerName() {
      const parsed = parseContainerPrelude(this._prelude);
      return parsed.length === 1 ? parsed[0].name : '';
    }
    get containerQuery() {
      const parsed = parseContainerPrelude(this._prelude);
      return parsed.length === 1 ? parsed[0].query : '';
    }
    get conditionText() { return cssCollapseWhitespace(this._prelude); }
    get conditions() {
      return parseContainerPrelude(this._prelude).map((c) => ({ name: c.name, query: c.query }));
    }
  }
  class CSSLayerBlockRule extends CSSGroupingRule {
    get name() { return cssCollapseWhitespace(this._prelude); }
  }
  class CSSLayerStatementRule extends CSSRule {
    get nameList() {
      return this._prelude.split(',').map((s) => s.trim()).filter((s) => s.length > 0);
    }
  }
  class CSSKeyframesRule extends CSSGroupingRule {
    get name() { return cssCollapseWhitespace(this._prelude); }
  }
  class CSSImportRule extends CSSRule {
    get href() { return parseImportHref(this._prelude); }
    get media() { return makeMediaListFromImportPrelude(this._prelude); }
    get layerName() {
      const m = /\blayer\s*\(\s*([^)]*?)\s*\)/.exec(this._prelude);
      if (m) return m[1];
      if (/\blayer\b/.test(this._prelude)) return '';
      return null;
    }
    get supportsText() {
      const m = /\bsupports\s*\(/.exec(this._prelude);
      if (!m) return '';
      const start = m.index + m[0].length - 1;
      const end = findCssMatchingDelimiter(this._prelude, start, '(', ')');
      if (end < 0) return '';
      return cssCollapseWhitespace(this._prelude.slice(start + 1, end));
    }
  }
  class CSSNamespaceRule extends CSSRule {
    get prefix() {
      const m = /^\s*(?:([A-Za-z_][\w-]*)\s+)?url\(/.exec(this._prelude);
      return m && m[1] ? m[1] : '';
    }
    get namespaceURI() {
      const m = /url\(\s*(?:"([^"]*)"|'([^']*)'|([^)]*?))\s*\)/.exec(this._prelude);
      if (!m) return '';
      return (m[1] !== undefined ? m[1] : (m[2] !== undefined ? m[2] : m[3])).trim();
    }
  }
  class CSSCounterStyleRule extends CSSRule {
    get name() { return cssCollapseWhitespace(this._prelude); }
    get system() { return this._declarationStyle().getPropertyValue('system'); }
    get symbols() { return this._declarationStyle().getPropertyValue('symbols'); }
  }
  class CSSFontFeatureValuesRule extends CSSGroupingRule {
    get fontFamily() { return cssCollapseWhitespace(this._prelude); }
  }
  class CSSPropertyRule extends CSSRule {
    _descriptor(name) { return this._declarationStyle().getPropertyValue(name); }
    get name() { return cssCollapseWhitespace(this._prelude); }
    get syntax() { return this._descriptor('syntax'); }
    get inherits() { return this._descriptor('inherits') === 'true'; }
    get initialValue() {
      const v = this._descriptor('initial-value');
      return v === '' ? null : v;
    }
  }

  function parseContainerPrelude(prelude) {
    // `@container [<name>] <query>[, <name>] <query>...` (CSS Conditional 5).
    // Split on top-level commas, then peel an optional leading name ident.
    const parts = [];
    let depth = 0;
    let quote = null;
    let start = 0;
    const src = String(prelude);
    const pushPart = (end) => {
      const chunk = cssCollapseWhitespace(src.slice(start, end));
      if (!chunk && parts.length === 0 && end === src.length) return;
      let name = '';
      let query = chunk;
      // A leading ident not followed by '(' is the container name
      // (`Name`, `Name {...}`, `Name (width > 300px)`); `style(...)` and
      // `scroll-state(...)` queries have no name. A bare ident with no
      // following query yields query '' (container-rule-cssom.html).
      const identMatch = /^([A-Za-z_][\w-]*)(?:\s+(?=[(\[])|(?=\s|$)|(?=\())/.exec(chunk);
      if (identMatch && !/^(style|scroll-state)$/i.test(identMatch[1])) {
        const identEnd = identMatch[1].length;
        const rest = chunk.slice(identEnd).trim();
        if (rest === '' || rest.startsWith('(') || rest.startsWith('[')) {
          name = identMatch[1];
          query = rest;
        }
      }
      parts.push({ name, query: cssCollapseWhitespace(query) });
    };
    for (let i = 0; i < src.length; i++) {
      const ch = src[i];
      if (quote) {
        if (ch === '\\') { i += 1; continue; }
        if (ch === quote) quote = null;
        continue;
      }
      if (ch === '"' || ch === "'") { quote = ch; continue; }
      if (ch === '(' || ch === '[') depth += 1;
      else if (ch === ')' || ch === ']') { if (depth > 0) depth -= 1; }
      else if (ch === ',' && depth === 0) { pushPart(i); start = i + 1; }
    }
    pushPart(src.length);
    return parts;
  }

  function findCssMatchingDelimiter(text, openIndex, openCh, closeCh) {
    let depth = 0;
    let quote = null;
    for (let i = openIndex; i < text.length; i++) {
      const ch = text[i];
      if (quote) {
        if (ch === '\\') { i += 1; continue; }
        if (ch === quote) quote = null;
        continue;
      }
      if (ch === '"' || ch === "'") { quote = ch; continue; }
      if (ch === '\\') { i += 1; continue; }
      if (ch === openCh) depth += 1;
      else if (ch === closeCh) {
        depth -= 1;
        if (depth === 0) return i;
      }
    }
    return -1;
  }

  function parseImportHref(prelude) {
    const src = String(prelude);
    const stringMatch = /url\(\s*(?:"([^"]*)"|'([^']*)'|([^)]*?))\s*\)/.exec(src)
      || /^\s*(?:"([^"]*)"|'([^']*)')/.exec(src);
    if (!stringMatch) return '';
    const raw = stringMatch[1] !== undefined ? stringMatch[1]
      : (stringMatch[2] !== undefined ? stringMatch[2] : stringMatch[3]);
    return String(raw).trim();
  }

  function makeMediaList(mediaText) {
    const list = {
      mediaText: cssCollapseWhitespace(mediaText),
      conditionText: cssCollapseWhitespace(mediaText),
      get length() { return this.mediaText ? this.mediaText.split(',').map((s) => s.trim()).filter(Boolean).length : 0; },
      item(index) {
        const items = this.mediaText ? this.mediaText.split(',').map((s) => s.trim()).filter(Boolean) : [];
        const entry = items[Number(index) >>> 0];
        return entry === undefined ? null : entry;
      },
      get cssText() { return this.mediaText; },
      toString() { return this.mediaText; },
    };
    return new Proxy(list, {
      get(target, prop, receiver) {
        if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
          return target.item(Number(prop));
        }
        return Reflect.get(target, prop, receiver);
      },
    });
  }
  function makeMediaListFromPrelude(prelude) { return makeMediaList(prelude); }
  function makeMediaListFromImportPrelude(prelude) {
    // Everything after url(...) supports(...)/layer(...) tail that is not a
    // supports/layer clause is the media query list; keep it simple: strip
    // url(), supports(...) and layer(...)/layer tokens.
    let rest = String(prelude)
      .replace(/url\(\s*(?:"[^"]*"|'[^']*'|[^)]*?)\s*\)/, ' ')
      .replace(/^\s*(?:"[^"]*"|'[^']*')/, ' ');
    rest = rest.replace(/\bsupports\s*\(/, ' supports(');
    // Remove supports(...) clause.
    const supIndex = rest.search(/\bsupports\s*\(/);
    if (supIndex >= 0) {
      const open = rest.indexOf('(', supIndex);
      const close = findCssMatchingDelimiter(rest, open, '(', ')');
      if (close >= 0) rest = rest.slice(0, supIndex) + ' ' + rest.slice(close + 1);
    }
    rest = rest.replace(/\blayer\s*\(\s*[^)]*?\s*\)/, ' ').replace(/\blayer\b(?!\s*\()/, ' ');
    return makeMediaList(rest);
  }

  function serializeCssRule(rule) {
    const kind = rule._kind;
    if (kind === 'style') {
      const decls = rule._style ? serializeCssDeclarations(rule._style._declarations)
        : serializeCssDeclarations(parseCssDeclarations(rule._bodyText));
      // CSSOM serialization drops invalid selector rules only at parse time;
      // keep selector whitespace-collapsed like Chromium.
      return decls ? `${rule.selectorText} { ${decls} }` : `${rule.selectorText} { }`;
    }
    if (kind === 'fontface' || kind === 'page' || kind === 'counterstyle') {
      const atName = kind === 'fontface' ? '@font-face' : (kind === 'page' ? '@page' : '@counter-style');
      const prelude = cssCollapseWhitespace(rule._prelude);
      const decls = rule._style ? serializeCssDeclarations(rule._style._declarations)
        : serializeCssDeclarations(parseCssDeclarations(rule._bodyText));
      const head = prelude ? `${atName} ${prelude}` : atName;
      return decls ? `${head} { ${decls} }` : `${head} { }`;
    }
    if (kind === 'import' || kind === 'namespace' || kind === 'layerstatement') {
      // Statement at-rules serialize from their (collapsed) prelude.
      let head;
      if (kind === 'import') head = '@import';
      else if (kind === 'namespace') head = '@namespace';
      else head = '@layer';
      const prelude = serializeCssStatementPrelude(rule);
      return prelude ? `${head} ${prelude};` : `${head};`;
    }
    if (kind === 'property') {
      const decls = rule._style ? serializeCssDeclarations(rule._style._declarations)
        : serializeCssDeclarations(parseCssDeclarations(rule._bodyText));
      const name = cssCollapseWhitespace(rule._prelude);
      return decls ? `@property ${name} { ${decls} }` : `@property ${name} { }`;
    }
    if (kind === 'keyframes') {
      const name = cssCollapseWhitespace(rule._prelude);
      const children = rule._groupingChildren();
      const inner = children.map((child) => '  ' + serializeCssRule(child)).join('\n');
      // Chromium serializes `@keyframes name { \n  ...\n}` (space before newline).
      return inner ? `@keyframes ${name} { \n${inner}\n}` : `@keyframes ${name} { }`;
    }
    if (kind === 'keyframe') {
      const decls = rule._style ? serializeCssDeclarations(rule._style._declarations)
        : serializeCssDeclarations(parseCssDeclarations(rule._bodyText));
      return decls ? `${rule.keyText} { ${decls} }` : `${rule.keyText} { }`;
    }
    // Grouping rules: @media / @supports / @container / @layer / @font-feature-values
    const atName = { media: '@media', supports: '@supports', container: '@container', layerblock: '@layer', fontfeaturevalues: '@font-feature-values' }[kind] || '@unknown';
    const prelude = cssCollapseWhitespace(rule._prelude);
    const children = rule._groupingChildren();
    const head = prelude ? `${atName} ${prelude}` : atName;
    if (!children.length) return `${head} { }`;
    const inner = children.map((child) => child._kind === 'style' || child.type === 1
      ? '  ' + serializeCssRule(child)
      : '  ' + serializeCssRule(child)).join('\n');
    // Nested grouping children are indented by the same two spaces in the
    // CSSOM serialization used by the targeted tests (see 001.html).
    const indented = serializeGroupingChildren(children, 1);
    return `${head} {\n${indented}\n}`;
  }

  function serializeGroupingChildren(children, depth) {
    const indent = '  '.repeat(depth);
    return children.map((child) => {
      const text = serializeCssRule(child);
      if (child._kind === 'style' || child._kind === 'keyframe') return indent + text;
      // Nested grouping rule: indent every line.
      return text.split('\n').map((line) => indent + line).join('\n');
    }).join('\n');
  }

  function serializeCssStatementPrelude(rule) {
    const prelude = cssCollapseWhitespace(rule._prelude);
    if (rule._kind !== 'import') return prelude;
    // @import: the href serializes as url("...") even when authored as a
    // bare string (verified in Chromium: `@import "x.css"` round-trips to
    // `@import url("x.css")`). Keep the supports()/layer() clause order.
    let rest = prelude;
    const urlPart = parseImportHref(prelude);
    if (/url\s*\(/.test(rest)) {
      rest = rest.replace(/url\(\s*(?:"[^"]*"|'[^']*'|[^)]*?)\s*\)/, `url("${urlPart}")`);
    } else {
      rest = rest.replace(/^\s*(?:"([^"]*)"|'([^']*)')/, (_m, dq, sq) => `url("${dq !== undefined ? dq : sq}")`);
    }
    return cssCollapseWhitespace(rest);
  }

  const CSS_RULE_CLASS_BY_KIND = {
    style: CSSStyleRule, keyframe: CSSKeyframeRule, fontface: CSSFontFaceRule,
    page: CSSPageRule, media: CSSMediaRule, supports: CSSSupportsRule,
    container: CSSContainerRule, layerblock: CSSLayerBlockRule,
    layerstatement: CSSLayerStatementRule, keyframes: CSSKeyframesRule,
    import: CSSImportRule, namespace: CSSNamespaceRule,
    counterstyle: CSSCounterStyleRule, fontfeaturevalues: CSSFontFeatureValuesRule,
    property: CSSPropertyRule, unknown: CSSRule,
  };

  function createCssRule(kind, prelude, body, parentRule) {
    const Ctor = CSS_RULE_CLASS_BY_KIND[kind] || CSSRule;
    const rule = new Ctor(kind, prelude, body, parentRule);
    if (parentRule) rule._parentRule = parentRule;
    return rule;
  }

  function cssRuleKindForAtKeyword(keyword) {
    switch (keyword.toLowerCase()) {
      case 'media': return 'media';
      case 'supports': return 'supports';
      case 'container': return 'container';
      case 'layer': return null; // decided by terminator below
      case 'font-face': return 'fontface';
      case 'page': return 'page';
      case 'keyframes': case '-webkit-keyframes': case '-moz-keyframes': return 'keyframes';
      case 'import': return 'import';
      case 'namespace': return 'namespace';
      case 'counter-style': return 'counterstyle';
      case 'font-feature-values': return 'fontfeaturevalues';
      case 'property': return 'property';
      case 'charset': return 'unknown';
      case 'viewport': return 'page';
      default: return 'unknown';
    }
  }

  function parseCssRuleList(text, parentRule) {
    const rules = [];
    const src = String(text || '');
    let i = 0;
    const n = src.length;
    const skipWsAndComments = () => {
      while (i < n) {
        if (/\s/.test(src[i])) { i += 1; continue; }
        if (src[i] === '/' && src[i + 1] === '*') {
          const end = src.indexOf('*/', i + 2);
          i = end < 0 ? n : end + 2;
          continue;
        }
        break;
      }
    };
    while (i < n) {
      skipWsAndComments();
      if (i >= n) break;
      const start = i;
      let parenDepth = 0;
      let bracketDepth = 0;
      let quote = null;
      let terminator = null;
      let preludeEnd = -1;
      for (let j = i; j < n; j++) {
        const ch = src[j];
        if (quote) {
          if (ch === '\\') { j += 1; continue; }
          if (ch === quote) quote = null;
          continue;
        }
        if (ch === '"' || ch === "'") { quote = ch; continue; }
        if (ch === '\\') { j += 1; continue; }
        if (ch === '(') parenDepth += 1;
        else if (ch === ')') { if (parenDepth > 0) parenDepth -= 1; }
        else if (ch === '[') bracketDepth += 1;
        else if (ch === ']') { if (bracketDepth > 0) bracketDepth -= 1; }
        else if (parenDepth === 0 && bracketDepth === 0 && (ch === '{' || ch === ';')) {
          terminator = ch;
          preludeEnd = j;
          break;
        }
      }
      if (preludeEnd < 0) break;
      const prelude = src.slice(start, preludeEnd).trim();
      if (terminator === ';') {
        i = preludeEnd + 1;
        if (!prelude) continue;
        if (prelude.startsWith('@')) {
          const m = /^@([\w-]+)\s*([\s\S]*)$/.exec(prelude);
          if (!m) continue;
          const kw = m[1].toLowerCase();
          if (kw === 'charset') continue; // @charset produces no CSSRule
          let kind = cssRuleKindForAtKeyword(kw);
          if (kw === 'layer') kind = 'layerstatement';
          if (!kind) kind = 'unknown';
          rules.push(createCssRule(kind, m[2].trim(), '', parentRule));
        }
        continue;
      }
      // terminator === '{': find matching close brace.
      const close = findCssMatchingDelimiter(src, preludeEnd, '{', '}');
      const bodyEnd = close < 0 ? n : close;
      const body = src.slice(preludeEnd + 1, bodyEnd);
      i = close < 0 ? n : close + 1;
      if (prelude.startsWith('@')) {
        const m = /^@([\w-]+)\s*([\s\S]*)$/.exec(prelude);
        if (!m) continue;
        const kw = m[1].toLowerCase();
        let kind = cssRuleKindForAtKeyword(kw);
        if (kw === 'layer') kind = 'layerblock';
        if (!kind) kind = 'unknown';
        rules.push(createCssRule(kind, m[2].trim(), body, parentRule));
      } else if (prelude) {
        rules.push(createCssRule('style', prelude, body, parentRule));
      }
    }
    for (const rule of rules) {
      if (rule._parentStyleSheet === null && parentRule === null) {
        // Top-level rules adopt the sheet when the list is attached by the
        // sheet; nested rules inherit through their parentRule chain.
      }
    }
    return rules;
  }

  function adoptCssRules(rules, sheet, parentRule) {
    for (const rule of rules) {
      rule._parentStyleSheet = sheet;
      if (parentRule) rule._parentRule = parentRule;
      if (rule._children) adoptCssRules(rule._children, sheet, rule);
    }
  }

  function makeCssRuleList(getItems) {
    const list = new CSSRuleList(getItems);
    return list;
  }

  class CSSRuleList {
    constructor(getItems) {
      this._getItems = getItems;
      return new Proxy(this, {
        get(target, prop, receiver) {
          if (prop === 'length') return target._getItems().length;
          if (prop === Symbol.iterator) {
            return function* () {
              const items = target._getItems();
              for (let k = 0; k < items.length; k++) yield items[k];
            };
          }
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            const items = target._getItems();
            return items[Number(prop)];
          }
          return Reflect.get(target, prop, receiver);
        },
        has(target, prop) {
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            return Number(prop) < target._getItems().length;
          }
          return prop in target;
        },
        ownKeys(target) {
          return target._getItems().map((_v, idx) => String(idx));
        },
        getOwnPropertyDescriptor(target, prop) {
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            const items = target._getItems();
            const idx = Number(prop);
            if (idx < items.length) {
              return { value: items[idx], writable: false, enumerable: true, configurable: true };
            }
          }
          return Reflect.getOwnPropertyDescriptor(target, prop);
        },
      });
    }
    item(index) {
      const items = this._getItems();
      const idx = Number(index) >>> 0;
      return idx < items.length ? items[idx] : null;
    }
    get length() { return this._getItems().length; }
    [Symbol.iterator]() { return this._getItems()[Symbol.iterator](); }
  }

  class StyleSheetList {
    constructor(getItems) {
      this._getItems = getItems;
      return new Proxy(this, {
        get(target, prop, receiver) {
          if (prop === 'length') return target._getItems().length;
          if (prop === Symbol.iterator) {
            return function* () {
              const items = target._getItems();
              for (let k = 0; k < items.length; k++) yield items[k];
            };
          }
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            const items = target._getItems();
            return items[Number(prop)];
          }
          return Reflect.get(target, prop, receiver);
        },
        has(target, prop) {
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            return Number(prop) < target._getItems().length;
          }
          return prop in target;
        },
        ownKeys(target) {
          return target._getItems().map((_v, idx) => String(idx));
        },
        getOwnPropertyDescriptor(target, prop) {
          if (typeof prop === 'string' && /^(0|[1-9]\d*)$/.test(prop)) {
            const items = target._getItems();
            const idx = Number(prop);
            if (idx < items.length) {
              return { value: items[idx], writable: false, enumerable: true, configurable: true };
            }
          }
          return Reflect.getOwnPropertyDescriptor(target, prop);
        },
      });
    }
    item(index) {
      const items = this._getItems();
      const idx = Number(index) >>> 0;
      return idx < items.length ? items[idx] : null;
    }
    get length() { return this._getItems().length; }
    [Symbol.iterator]() { return this._getItems()[Symbol.iterator](); }
  }

  function insertCssRule(items, parentRule, ruleText, index, isSheet) {
    const ownerName = isSheet ? 'CSSStyleSheet' : 'CSSGroupingRule';
    const text = String(ruleText);
    if (arguments.length < 3) throw new TypeError(`Failed to execute 'insertRule' on '${ownerName}': 2 arguments required`);
    let idx = index === undefined ? 0 : Number(index) >>> 0;
    if (idx > items.length) {
      throw domEx('IndexSizeError', `Failed to execute 'insertRule' on '${ownerName}': The index provided (${idx}) is larger than the maximum index (${items.length}).`);
    }
    // CSSOM "parse a rule": the text must parse as exactly one rule with no
    // trailing garbage; otherwise SyntaxError (verified in Chromium for
    // "@media bad syntax;", "", "@media print {} foo", and two-rule strings).
    // Statement at-rules (`@media bad syntax;`) have no block: the only
    // statement rules insertRule accepts are @import/@namespace/@layer/@charset;
    // a `;`-terminated @media/@supports/@container is a SyntaxError.
    const parsed = parseCssRuleList(text, parentRule);
    if (!parsed.length || parsed.length !== 1 || hasTrailingCssGarbage(text, parsed[0]) ||
        isInvalidInsertedRule(text, parsed[0])) {
      throw domEx('SyntaxError', `Failed to execute 'insertRule' on '${ownerName}': '${text}' is not a valid rule.`);
    }
    // A grouping rule may not contain @import here.
    if (!isSheet && parsed[0]._kind === 'import') {
      throw domEx('HierarchyRequestError', `Failed to execute 'insertRule' on '${ownerName}': Failed to insert the rule.`);
    }
    if (isSheet && parsed[0]._kind === 'import' && idx !== 0) {
      throw domEx('HierarchyRequestError', `Failed to execute 'insertRule' on '${ownerName}': Failed to insert the rule.`);
    }
    items.splice(idx, 0, parsed[0]);
    return idx;
  }

  // True when `text` contains anything besides the single parsed rule and
  // whitespace/comments. Comparison is by serialized length is unreliable
  // (normalization), so this re-scans for a second rule start after the
  // first rule's source span. The span is recovered by re-parsing prefixes:
  // find the shortest prefix that parses to exactly this rule kind/prelude.
  function hasTrailingCssGarbage(text, _rule) {
    const src = String(text);
    // Strip comments/whitespace at both ends, then check the remainder
    // parses as one rule: parseCssRuleList already consumed it; a second
    // top-level rule or a dangling prelude means garbage. We detect this by
    // counting top-level rule starts in the full text.
    return countTopLevelCssRules(src) !== 1;
  }

  // A `;`-terminated grouping at-rule (`@media bad syntax;`) parses in our
  // stylesheet scanner as a statement, but CSSOM insertRule requires the
  // block form. Reject statement forms of block rules here.
  function isInvalidInsertedRule(text, rule) {
    const trimmed = String(text).trim();
    if (rule._kind === 'media' || rule._kind === 'supports' || rule._kind === 'container' ||
        rule._kind === 'layerblock') {
      // Block form ends with '}'; statement form ends with ';'.
      return trimmed.endsWith(';');
    }
    return false;
  }

  function countTopLevelCssRules(text) {
    const src = String(text);
    let count = 0;
    let i = 0;
    const n = src.length;
    while (i < n) {
      while (i < n && /\s/.test(src[i])) i += 1;
      if (i + 1 < n && src[i] === '/' && src[i + 1] === '*') {
        const end = src.indexOf('*/', i + 2);
        i = end < 0 ? n : end + 2;
        continue;
      }
      if (i >= n) break;
      count += 1;
      let parenDepth = 0;
      let bracketDepth = 0;
      let quote = null;
      let terminator = null;
      let preludeEnd = -1;
      for (let j = i; j < n; j++) {
        const ch = src[j];
        if (quote) {
          if (ch === '\\') { j += 1; continue; }
          if (ch === quote) quote = null;
          continue;
        }
        if (ch === '"' || ch === "'") { quote = ch; continue; }
        if (ch === '\\') { j += 1; continue; }
        if (ch === '(') parenDepth += 1;
        else if (ch === ')') { if (parenDepth > 0) parenDepth -= 1; }
        else if (ch === '[') bracketDepth += 1;
        else if (ch === ']') { if (bracketDepth > 0) bracketDepth -= 1; }
        else if (parenDepth === 0 && bracketDepth === 0 && (ch === '{' || ch === ';')) {
          terminator = ch;
          preludeEnd = j;
          break;
        }
      }
      if (preludeEnd < 0) return count + 1; // dangling garbage prelude
      if (terminator === ';') { i = preludeEnd + 1; continue; }
      const close = findCssMatchingDelimiter(src, preludeEnd, '{', '}');
      i = close < 0 ? n : close + 1;
    }
    return count;
  }

  function deleteCssRule(items, index) {
    const idx = Number(index) >>> 0;
    if (idx >= items.length) {
      throw domEx('IndexSizeError', `Failed to execute 'deleteRule': The index provided (${idx}) is larger than the maximum index (${items.length - 1}).`);
    }
    items.splice(idx, 1);
  }

  class CSSStyleSheet {
    constructor(ownerNode, getText, setText) {
      this._ownerNode = ownerNode || null;
      this._getText = getText || (() => '');
      this._setText = setText || null;
      this._rulesCache = null;
      this._rulesCacheText = null;
      this._rulesList = null;
      this._disabled = false;
    }
    get href() {
      if (this._ownerNode && this._ownerNode._localName === 'link') {
        const href = this._ownerNode.getAttribute('href') || '';
        try {
          return href ? new URL(href, _docUrl).href : null;
        } catch (_e) {
          return href || null;
        }
      }
      return null;
    }
    get type() { return 'text/css'; }
    get disabled() { return this._disabled; }
    set disabled(value) { this._disabled = !!value; }
    get ownerNode() { return this._ownerNode; }
    get parentStyleSheet() { return null; }
    get cssRules() {
      if (!this._rulesList) {
        this._rulesList = makeCssRuleList(() => this._liveRules());
      }
      return this._rulesList;
    }
    get rules() { return this.cssRules; }
    _liveRules() {
      const text = String(this._getText() || '');
      if (this._rulesCache && this._rulesCacheText === text) {
        return this._rulesCache;
      }
      // Preserve insertRule/deleteRule mutations by re-parsing only when the
      // element text changed underneath us. Mutations made through this
      // sheet write back to the element text (see _writeBack), which would
      // invalidate the cache; carry the mutated list forward in that case by
      // comparing against the text we last wrote.
      const rules = parseCssRuleList(text, null);
      adoptCssRules(rules, this, null);
      this._rulesCache = rules;
      this._rulesCacheText = text;
      this._writtenText = text;
      return rules;
    }
    _writeBack() {
      if (!this._setText) return;
      const text = this._rulesCache.map((rule) => serializeCssRule(rule)).join('\n');
      this._setText(text);
      this._rulesCacheText = text;
      this._writtenText = text;
    }
    insertRule(ruleText, index) {
      if (arguments.length < 1) {
        throw new TypeError("Failed to execute 'insertRule' on 'CSSStyleSheet': 1 argument required, but only 0 present.");
      }
      const items = this._liveRules();
      const result = insertCssRule(items, null, String(ruleText), index, true);
      adoptCssRules(items, this, null);
      this._writeBack();
      return result;
    }
    deleteRule(index) {
      if (arguments.length < 1) {
        throw new TypeError("Failed to execute 'deleteRule' on 'CSSStyleSheet': 1 argument required, but only 0 present.");
      }
      const items = this._liveRules();
      deleteCssRule(items, index);
      adoptCssRules(items, this, null);
      this._writeBack();
    }
    replaceSync(text) {
      if (!this._setText) return;
      this._setText(String(text));
      this._rulesCache = null;
      this._rulesCacheText = null;
    }
  }

  // Per-element sheet identity: <style>.sheet must be stable across reads.
  const elementSheetCache = new WeakMap();
  function sheetForElement(element) {
    if (!element) return null;
    const cached = elementSheetCache.get(element);
    if (cached) return cached;
    const isStyle = element._localName === 'style';
    const isLink = element._localName === 'link';
    if (!isStyle && !isLink) return null;
    const sheet = new CSSStyleSheet(
      element,
      () => {
        if (isStyle) return element.textContent || '';
        // External sheets are not fetched by the JS CSSOM in this host; an
        // empty parsed list is the honest subset (see evidence README).
        return '';
      },
      isStyle ? (text) => { element.textContent = text; } : null,
    );
    elementSheetCache.set(element, sheet);
    return sheet;
  }

  function collectStyleElements(doc) {
    const out = [];
    const visit = (node) => {
      if (!node) return;
      const children = typeof node._childNodesArray === 'function' ? node._childNodesArray() : [];
      for (const child of children) {
        if (child.nodeType === 1) {
          const tag = (child._localName || child.tagName || '').toLowerCase();
          if (tag === 'style') {
            out.push(child);
          } else if (tag === 'link') {
            const rel = (child.getAttribute && child.getAttribute('rel')) || '';
            const tokens = rel.toLowerCase().split(/\s+/).filter(Boolean);
            if (tokens.includes('stylesheet') && !tokens.includes('alternate') &&
                !(child.getAttribute && child.hasAttribute && child.hasAttribute('disabled'))) {
              out.push(child);
            }
          }
        }
        if (child.nodeType === 1 || child.nodeType === 11) visit(child);
      }
    };
    visit(doc);
    return out;
  }

  function documentStyleSheetsList(doc) {
    return new StyleSheetList(() => collectStyleElements(doc).map((el) => sheetForElement(el)));
  }
  // Attached early so Document.prototype.styleSheets (defined above, before
  // this block executes) resolves the factory at call time.
  g.__hokka_documentStyleSheetsList = documentStyleSheetsList;

  // HTML named access on the window object: elements with an `id` are
  // exposed as window properties (e.g. `<style id=testStyle>` is readable
  // as bare `testStyle`). In this host the document is fully parsed before
  // scripts run, so installing at setup covers parse-time scripts; the
  // load hook refreshes for elements added since. Dynamically added ids
  // after load are not live-tracked (documented subset).
  function installNamedWindowProperties() {
    try {
      const named = new Map();
      const walkNamed = (node) => {
        if (!node) return;
        const children = typeof node._childNodesArray === 'function' ? node._childNodesArray() : [];
        for (const child of children) {
          if (child.nodeType === 1) {
            const idValue = child.getAttribute && child.getAttribute('id');
            if (idValue && !named.has(idValue)) named.set(idValue, child);
          }
          if (child.nodeType === 1 || child.nodeType === 11) walkNamed(child);
        }
      };
      walkNamed(mainDoc);
      for (const [idValue, element] of named) {
        if (!(idValue in g)) {
          try { Object.defineProperty(g, idValue, { value: element, writable: true, configurable: true }); }
          catch (_e) { /* non-configurable window property wins */ }
        }
      }
    } catch (_e) { /* named access is best-effort */ }
  }
  installNamedWindowProperties();

  // HTMLStyleElement.sheet / HTMLLinkElement.sheet (CSSOM).
  Object.defineProperty(HTMLElement.prototype, 'sheet', {
    get() {
      const tag = (this._localName || '').toLowerCase();
      if (tag !== 'style' && tag !== 'link') return null;
      return sheetForElement(this);
    },
    configurable: true,
  });

  g.CSSStyleSheet = CSSStyleSheet;
  g.StyleSheetList = StyleSheetList;
  g.CSSRuleList = CSSRuleList;
  // CSSStyleDeclaration global already bound above (illegal-constructor
  // class); rule styles use the internal CSSRuleStyleDeclaration.
  g.CSSRule = CSSRule;
  g.CSSStyleRule = CSSStyleRule;
  g.CSSKeyframeRule = CSSKeyframeRule;
  g.CSSFontFaceRule = CSSFontFaceRule;
  g.CSSPageRule = CSSPageRule;
  g.CSSGroupingRule = CSSGroupingRule;
  g.CSSMediaRule = CSSMediaRule;
  g.CSSSupportsRule = CSSSupportsRule;
  g.CSSContainerRule = CSSContainerRule;
  g.CSSLayerBlockRule = CSSLayerBlockRule;
  g.CSSLayerStatementRule = CSSLayerStatementRule;
  g.CSSKeyframesRule = CSSKeyframesRule;
  g.CSSImportRule = CSSImportRule;
  g.CSSNamespaceRule = CSSNamespaceRule;
  g.CSSCounterStyleRule = CSSCounterStyleRule;
  g.CSSFontFeatureValuesRule = CSSFontFeatureValuesRule;
  g.CSSPropertyRule = CSSPropertyRule;
  g.MediaList = class MediaList {};
  g.CSSConditionRule = CSSGroupingRule;
  g.CSSNestedDeclarations = class CSSNestedDeclarations extends CSSRule {};
  g.HTMLStyleElement = HTMLStyleElement;
  g.HTMLLinkElement = HTMLLinkElement;

  // --- CSS global (CSSOM §CSS namespace) ---
  // supports(): a declaration is supported when its property is known to the
  // declaration parser and its value is not empty. highlights always exists
  // as an (empty) registry object so feature checks do not throw.
  const _CSS_KNOWN_PROPERTIES = new Set([
    'color', 'background', 'background-color', 'background-image', 'display',
    'position', 'top', 'right', 'bottom', 'left', 'width', 'height',
    'min-width', 'min-height', 'max-width', 'max-height',
    'margin', 'margin-top', 'margin-right', 'margin-bottom', 'margin-left',
    'padding', 'padding-top', 'padding-right', 'padding-bottom', 'padding-left',
    'border', 'border-width', 'border-style', 'border-color',
    'border-top', 'border-right', 'border-bottom', 'border-left',
    'border-top-width', 'border-right-width', 'border-bottom-width', 'border-left-width',
    'border-top-style', 'border-right-style', 'border-bottom-style', 'border-left-style',
    'border-top-color', 'border-right-color', 'border-bottom-color', 'border-left-color',
    'border-radius', 'font', 'font-family', 'font-size', 'font-weight', 'font-style',
    'font-variant', 'line-height', 'letter-spacing', 'word-spacing', 'text-align',
    'text-decoration', 'text-transform', 'text-indent', 'vertical-align',
    'float', 'clear', 'overflow', 'overflow-x', 'overflow-y', 'visibility',
    'opacity', 'z-index', 'cursor', 'content', 'appearance', '-webkit-appearance',
    '-moz-appearance', 'transform', 'transform-origin', 'transition', 'animation',
    'flex', 'flex-direction', 'flex-wrap', 'justify-content', 'align-items',
    'align-content', 'align-self', 'order', 'gap', 'row-gap', 'column-gap',
    'grid', 'grid-template-columns', 'grid-template-rows', 'grid-column', 'grid-row',
    'box-sizing', 'box-shadow', 'outline', 'list-style', 'white-space',
    'word-break', 'overflow-wrap', 'hyphens', 'direction', 'writing-mode',
    'pointer-events', 'user-select', 'resize', 'object-fit', 'aspect-ratio',
    'accent-color', 'color-scheme', 'inset', 'inset-inline', 'inset-block',
    'inline-size', 'block-size', 'min-inline-size', 'max-inline-size',
    'min-block-size', 'max-block-size', 'margin-inline', 'margin-block',
    'padding-inline', 'padding-block', 'border-inline', 'border-block',
    'translate', 'rotate', 'scale', 'filter', 'backdrop-filter', 'clip-path',
    'mask', 'mix-blend-mode', 'isolation', 'will-change', 'contain',
    'container-type', 'container-name', 'anchor-name', 'position-anchor',
    'field-sizing', 'text-wrap', 'text-box-trim', 'scroll-margin', 'scroll-padding',
  ]);
  function _cssSupportsProperty(prop, value) {
    const p = String(prop).trim().toLowerCase();
    if (!p) return false;
    if (p.startsWith('--')) return true;
    if (!_CSS_KNOWN_PROPERTIES.has(p)) return false;
    if (value !== undefined) {
      const v = String(value).trim();
      if (!v) return false;
      const key = _cssNameKey(p);
      if (!_cssValueAccepted(key, v)) return false;
    }
    return true;
  }
  g.CSS = {
    supports(prop, value) {
      if (arguments.length === 1) {
        const s = String(prop).trim();
        const ci = s.indexOf(':');
        if (ci < 0) return false;
        return _cssSupportsProperty(s.slice(0, ci).trim(), s.slice(ci + 1).trim());
      }
      if (arguments.length >= 2) return _cssSupportsProperty(prop, value);
      return false;
    },
    escape(value) {
      const s = String(value);
      let out = '';
      for (let i = 0; i < s.length; i++) {
        const ch = s[i];
        const cp = s.codePointAt(i);
        if (cp === 0) { out += '\uFFFD'; continue; }
        if ((cp >= 0x1 && cp <= 0x1F) || cp === 0x7F) {
          out += '\\' + cp.toString(16) + ' ';
          continue;
        }
        if (i === 0 && cp >= 0x30 && cp <= 0x39) { out += '\\' + cp.toString(16) + ' '; continue; }
        if (i === 1 && s[0] === '-' && cp >= 0x30 && cp <= 0x39) { out += '\\' + cp.toString(16) + ' '; continue; }
        if (i === 0 && ch === '-' && s.length === 1) { out += '\\-'; continue; }
        if (cp >= 0x80 || ch === '-' || ch === '_' ||
            (cp >= 0x30 && cp <= 0x39) || (cp >= 0x41 && cp <= 0x5A) || (cp >= 0x61 && cp <= 0x7A)) {
          out += ch;
          continue;
        }
        out += '\\' + ch;
      }
      return s === '' ? '' : out;
    },
    highlights: new Map(),
    registerProperty(_def) {
      throw domEx('NotSupportedError', 'CSS.registerProperty is not supported');
    },
    unregisterProperty(_name) { return false; },
    getPropertyValue(_name) { return ''; },
    fontFaceSet: null,
    layoutWorklet: null,
  };
  Object.freeze(g.CSS.highlights);

  g.document = mainDoc;
  g.window = g;
  g.self = g;
  g.top = g;
  g.parent = g;
  g.opener = null;
  g.frames = [];

  // WHATWG Navigator: stable UA strings read by feature probes; read-only
  // per spec (assignment to JSDOM-like hosts must not throw).
  g.navigator = Object.freeze({
    userAgent: 'Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36',
    language: 'en-US',
    languages: Object.freeze(['en-US', 'en']),
    platform: 'MacIntel',
    vendor: 'Google Inc.',
    cookieEnabled: true,
    hardwareConcurrency: 4,
    doNotTrack: null,
    onLine: true,
    browserLanguage: 'en-US',
    systemLanguage: 'en-US',
    userLanguage: 'en-US',
    sendBeacon: function() { return false; },
  });

  // EventTarget methods on window/globalThis
  g._listeners = Object.create(null);
  g.addEventListener = EventTarget.prototype.addEventListener.bind(g);
  g.removeEventListener = EventTarget.prototype.removeEventListener.bind(g);
  g.dispatchEvent = EventTarget.prototype.dispatchEvent.bind(g);

  // window.location backed by WHATWG URL once URL is installed (falls back to _docUrl).
  g.__hokka_init_location = function() {
    try {
      const u = new g.URL(_docUrl);
      g.location = {
        href: u.href, origin: u.origin, protocol: u.protocol,
        host: u.host, hostname: u.hostname, port: u.port,
        pathname: u.pathname, search: u.search, hash: u.hash,
        toString() { return u.href; }
      };
    } catch (_e) {
      g.location = {
        href: _docUrl, origin: 'null', protocol: 'about:',
        host: '', hostname: '', port: '', pathname: 'blank', search: '', hash: '',
        toString() { return _docUrl; }
      };
    }
  };

  g.__hokka_fire_load = function() {
    if (_readyState === 'complete') return;
    installNamedWindowProperties();
    _readyState = 'interactive';
    const rscInteractive = new Event('readystatechange', { bubbles: false });
    rscInteractive._isTrusted = true;
    g.document.dispatchEvent(rscInteractive);
    const dcl = new Event('DOMContentLoaded', { bubbles: true });
    dcl._isTrusted = true;
    g.document.dispatchEvent(dcl);
    _readyState = 'complete';
    const rscComplete = new Event('readystatechange', { bubbles: false });
    rscComplete._isTrusted = true;
    g.document.dispatchEvent(rscComplete);
    _resolveFontFaceSetReady();
    const ld = new Event('load', { bubbles: false });
    ld._isTrusted = true;
    g.dispatchEvent(ld);
  };
  g.__hokka_wpt_report = function(payload) { __hk_wpt_report(String(payload)); };
  g.__hokka_report_error = function(err, logToConsole = true) {
    const ev = new Event('error', { bubbles: false, cancelable: true });
    ev.error = err;
    ev.message = err ? String(err.message || err) : 'Error';
    if (logToConsole && typeof __hk_console_log === 'function') {
      const msg = (err && err.name && err.message) ? `${err.name}: ${err.message}` : ev.message;
      const st = (err && err.stack) ? String(err.stack) : '';
      const loc = _parseCallerLoc(st);
      __hk_console_log('error', msg, loc.source, loc.line, loc.col, '__CHECK_NULL__', st);
    }
    g.dispatchEvent(ev);
  };
  g.setTimeout = function(fn, ms, ...args) { return __hk_set_timeout(fn, Number(ms) || 0, ...args); };
  g.clearTimeout = function(id) { __hk_clear_timeout(id); };
  // WHATWG Storage (per-realm memory store; no disk persistence).
  const _storageMaps = new WeakMap();
  const _mkStorage = function() {
    const m = new Map();
    const api = {
      get length() { return m.size; },
      getItem(k) { return m.has(String(k)) ? m.get(String(k)) : null; },
      setItem(k, v) { m.set(String(k), String(v)); },
      removeItem(k) { m.delete(String(k)); },
      clear() { m.clear(); },
      key(i) { return Array.from(m.keys())[i] ?? null; },
    };
    _storageMaps.set(api, m);
    return api;
  };
  g.localStorage = _mkStorage();
  g.sessionStorage = _mkStorage();
  const _intervals = new Map();
  let _nextIntervalId = 1;
  g.setInterval = function(fn, ms, ...args) {
    const iid = _nextIntervalId++;
    const delay = Number(ms) || 0;
    const entry = { timerId: 0 };
    _intervals.set(iid, entry);
    function tick() {
      if (!_intervals.has(iid)) return;
      fn(...args);
      if (_intervals.has(iid)) entry.timerId = g.setTimeout(tick, delay);
    }
    entry.timerId = g.setTimeout(tick, delay);
    return iid;
  };
  g.clearInterval = function(id) {
    const entry = _intervals.get(id);
    if (!entry) return;
    _intervals.delete(id);
    g.clearTimeout(entry.timerId);
  };
  g.queueMicrotask = function(fn) { Promise.resolve().then(fn); };

  function _formatVal(v, forConsole) {
    if (v === undefined) return 'undefined';
    if (v === null) return 'null';
    if (typeof v === 'string') return forConsole ? v : JSON.stringify(v);
    if (typeof v === 'number' || typeof v === 'boolean' || typeof v === 'bigint' || typeof v === 'symbol') {
      return String(v);
    }
    if (v instanceof Error) {
      return v.stack ? String(v.stack) : `${v.name}: ${v.message}`;
    }
    if (v instanceof Node) {
      if (v.nodeType === 1) {
        const idPart = v.id ? ('#' + v.id) : '';
        const cls = v.className ? ('.' + String(v.className).trim().replace(/\s+/g, '.')) : '';
        const sid = (v.__h !== undefined) ? ` @n${Number(v.__h & 0xFFFFFFFFn)}` : '';
        return `<${v.localName}${idPart}${cls}>${sid}`;
      }
      return v.nodeName;
    }
    if (!forConsole && Array.isArray(v)) {
      const items = v.slice(0, 50).map(x => _formatVal(x, false));
      if (v.length > 50) items.push(`... (${v.length - 50} more)`);
      return `[${items.join(', ')}]`;
    }
    try {
      const j = JSON.stringify(v);
      if (j !== undefined) return j;
    } catch (_e) {}
    try { return String(v); } catch (_e) { return '[Object]'; }
  }

  function _emitConsole(level, args) {
    if (typeof __hk_console_log !== 'function') return;
    const parts = [];
    for (let i = 0; i < args.length; i++) parts.push(_formatVal(args[i], true));
    const msg = parts.join(' ');
    const loc = _parseCallerLoc((new Error()).stack);
    __hk_console_log(level, msg, loc.source, loc.line, loc.col, '', '');
  }

  g.console = {
    log(...args) { _emitConsole('info', args); },
    info(...args) { _emitConsole('info', args); },
    debug(...args) { _emitConsole('info', args); },
    warn(...args) { _emitConsole('warn', args); },
    error(...args) { _emitConsole('error', args); },
    assert(cond, ...args) {
      if (!cond) _emitConsole('error', args.length ? ['Assertion failed:', ...args] : ['Assertion failed']);
    },
  };

  g.__hokka_ref_node = function(id) {
    const target = Number(id);
    if (!Number.isFinite(target) || target < 0) return null;
    function walk(n) {
      if (!n) return null;
      if (n.__h !== undefined && Number(n.__h & 0xFFFFFFFFn) === target) return n;
      let ch = n.firstChild;
      while (ch) {
        const hit = walk(ch);
        if (hit) return hit;
        ch = ch.nextSibling;
      }
      return null;
    }
    const hit = walk(mainDoc);
    if (hit) return hit;
    for (const [h, ref] of wrapperCache.entries()) {
      if (Number(h & 0xFFFFFFFFn) === target) {
        const node = ref.deref();
        if (node && __hk_is_alive(h)) return node;
      }
    }
    return null;
  };
  if (typeof g.$ === 'undefined') {
    g.$ = function(sel, root) {
      const scopeNode = (root && typeof root.querySelector === 'function') ? root : g.document;
      return scopeNode.querySelector(String(sel));
    };
  }
  if (typeof g.$$ === 'undefined') {
    g.$$ = function(sel, root) {
      const scopeNode = (root && typeof root.querySelectorAll === 'function') ? root : g.document;
      return Array.from(scopeNode.querySelectorAll(String(sel)));
    };
  }
  g.__hokka_format_val = function(v) { return _formatVal(v, false); };
  g.__hokka_snapshot_storage = function() {
    const cookies = Array.from(_cookieMap.values());
    const readStore = (s) => {
      const m = _storageMaps.get(s);
      if (m) {
        return Array.from(m.entries()).map(([key, value]) => ({ key, value }));
      }
      const out = [];
      if (s && typeof s.length === 'number' && typeof s.key === 'function') {
        for (let i = 0; i < s.length; i++) {
          const k = s.key(i);
          if (k !== null) out.push({ key: String(k), value: String(s.getItem(k)) });
        }
      }
      return out;
    };
    return JSON.stringify({
      cookies,
      localStorage: readStore(g.localStorage),
      sessionStorage: readStore(g.sessionStorage),
    });
  };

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
