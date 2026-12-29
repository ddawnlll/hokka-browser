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

