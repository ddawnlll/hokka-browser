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

