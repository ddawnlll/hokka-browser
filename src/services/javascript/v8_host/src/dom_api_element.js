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


