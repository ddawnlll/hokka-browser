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

