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

