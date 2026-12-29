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

