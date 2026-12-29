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

