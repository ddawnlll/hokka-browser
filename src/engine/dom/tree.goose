// ============================================================================
// src/engine/dom/tree.goose — Indexed DOM, generational handles, compaction, and trim
// ============================================================================
//
// WHY
//   Implements Hokka's contiguous Indexed DOM with 64-bit generational handles
//   (slot_id + generation), separate unlink vs destroy, compaction of dead
//   slots, and page reclamation via os::trim_memory().
//
// WHAT
//   Node creation, tree linking, text/attribute appending, handle resolution,
//   unlink/destroy, array compaction, full document reset, and trim.
//
// WHERE
//   core/engine.html.goose, core/dispatch.goose, core/hokka.goose ──calls──▶ core/engine.dom.goose
//                                                            │ mutates eng.nodes, eng.slots,
//                                                            │         eng.text_buf, eng.attrs
//
// INVARIANTS
//   - Handle layout: (u64(doc_tag | gen31) << 32) | u64(slot_id). Invalid is 0.
//     The top bit names the document engine (#206), so a page handle never
//     resolves in the chrome engine even when slot and generation coincide.
//   - unlink_node detaches from the tree while keeping slot identity alive.
//   - destroy_node increments slot generation so stale handles never alias.
//   - compact_nodes repacks live nodes and updates eng.slots[slot_id].dense.
//   - dom_reset clears all document arrays and calls os::trim_memory().
//
// MONOGRAPH   [M:I1] [M:I6] [M:HANDLE] [M:0.5.2§5] [M:0.5.2§9.2]
// ============================================================================

import engine.document.types;

// Low 31 bits of a handle's generation field; the top bit is the document tag.
const HANDLE_GEN_MASK: u32 = 2147483647;

// Packs (slot_id, gen) of this document into a 64-bit generational handle [M:HANDLE].
fn make_handle(eng: Engine&, slot_id: u32, gen: u32) -> u64 {
    let tagged = (gen & HANDLE_GEN_MASK) | eng.doc_tag;
    ((tagged as u64) << 32) | (slot_id as u64)
}

// Extracts the slot_id from a 64-bit generational handle.
fn handle_slot(h: u64) -> u32 { (h & 4294967295) as u32 }

// Extracts the generation counter from a 64-bit generational handle.
fn handle_gen(h: u64) -> u32 { (h >> 32) as u32 }

// Resolves a generational handle to a live dense node index, or NONE_U32 if stale.
fn resolve_handle(eng: Engine&, h: u64) -> u32 {
    if h == 0 { return NONE_U32; }
    let sid = handle_slot(h);
    let gen = handle_gen(h);
    guard (sid as i64) < eng.slots.len else { return NONE_U32; }
    let s .= eng.slots[sid as i64];
    // A handle minted by another document engine never resolves here [M:I9].
    if !s.alive || ((s.gen & HANDLE_GEN_MASK) | eng.doc_tag) != gen { return NONE_U32; }
    if s.dense == NONE_U32 || (s.dense as i64) >= eng.nodes.len { return NONE_U32; }
    if (eng.nodes[s.dense as i64].flags & NODE_FLAG_DEAD) != 0 { return NONE_U32; }
    s.dense
}

// Returns the generational handle for a live dense node index, or 0.
fn node_handle(eng: Engine&, dense: u32) -> u64 {
    guard (dense as i64) < eng.nodes.len else { return 0; }
    let sid = eng.nodes[dense as i64].slot_id;
    guard (sid as i64) < eng.slots.len else { return 0; }
    let s .= eng.slots[sid as i64];
    if !s.alive { return 0; }
    make_handle(eng, sid, s.gen)
}

// Appends raw UTF-8 bytes into eng.text_buf and returns the starting offset.
fn append_text_bytes(eng: Engine&, s: const u8[:]) -> u32 {
    let off = eng.text_buf.len as u32;
    eng.text_buf.append(s);
    off
}

// Allocates a new node in eng.nodes and binds it to a generational slot.
fn alloc_node(eng: Engine&, kind: u8, tag: u16) -> u32 {
    let dense = eng.nodes.len as u32;
    var sid: u32 = 0;
    if eng.free_slots.len > 0 {
        sid = eng.free_slots.pop();
        eng.slots[sid as i64].dense = dense;
        eng.slots[sid as i64].alive = true;
    } else {
        sid = eng.slots.len as u32;
        eng.slots.push(Slot { gen: 1, dense: dense, alive: true });
    }
    eng.nodes.push(Node {
        parent: NONE_U32,
        first_child: NONE_U32,
        last_child: NONE_U32,
        next_sibling: NONE_U32,
        prev_sibling: NONE_U32,
        slot_id: sid,
        style_idx: 0,
        text_off: 0,
        text_len: 0,
        attr_start: eng.attrs.len as u32,
        attr_count: 0,
        tag: tag,
        kind: kind,
        flags: 0,
    });
    dense
}

// Links `child` as the last child of `parent` (both dense indices).
fn append_child(eng: Engine&, parent: u32, child: u32) {
    guard (parent as i64) < eng.nodes.len && (child as i64) < eng.nodes.len else { return; }
    if eng.nodes[child as i64].parent != NONE_U32 {
        let _ = unlink_node(eng, child);
    }
    let last = eng.nodes[parent as i64].last_child;
    eng.nodes[child as i64].parent = parent;
    eng.nodes[child as i64].prev_sibling = last;
    eng.nodes[child as i64].next_sibling = NONE_U32;
    eng.nodes[child as i64].flags = eng.nodes[child as i64].flags & (255 - NODE_FLAG_DETACHED);
    if last == NONE_U32 {
        eng.nodes[parent as i64].first_child = child;
    } else {
        eng.nodes[last as i64].next_sibling = child;
    }
    eng.nodes[parent as i64].last_child = child;
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
}

// Inserts `child` into `parent` immediately before `ref_child` (or at end if NONE_U32).
fn insert_before_node(eng: Engine&, parent: u32, child: u32, ref_child: u32) -> bool {
    guard parent < eng.nodes.len && child < eng.nodes.len else { return false; }
    if ref_child == NONE_U32 {
        append_child(eng, parent, child);
        return true;
    }
    guard ref_child < eng.nodes.len && eng.nodes[ref_child].parent == parent else { return false; }
    if child == ref_child { return true; }
    if eng.nodes[child].parent != NONE_U32 {
        let _ = unlink_node(eng, child);
    }
    let prev = eng.nodes[ref_child].prev_sibling;
    eng.nodes[child].parent = parent;
    eng.nodes[child].prev_sibling = prev;
    eng.nodes[child].next_sibling = ref_child;
    eng.nodes[child].flags = eng.nodes[child].flags & (255 - NODE_FLAG_DETACHED);
    eng.nodes[ref_child].prev_sibling = child;
    if prev != NONE_U32 {
        eng.nodes[prev].next_sibling = child;
    } else {
        eng.nodes[parent].first_child = child;
    }
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    true
}

// Returns true if `anc` is an inclusive ancestor of `desc` in the Indexed DOM.
fn contains_node(eng: Engine&, anc: u32, desc: u32) -> bool {
    guard anc < eng.nodes.len && desc < eng.nodes.len else { return false; }
    var cur = desc;
    var hops: u32 = 0;
    while cur != NONE_U32 && cur < eng.nodes.len && hops < 8192 {
        if cur == anc { return true; }
        cur = eng.nodes[cur].parent;
        hops += 1;
    }
    false
}

// Detaches a node from its parent while keeping its generational handle alive [M:0.5.2§5].
fn unlink_node(eng: Engine&, dense: u32) -> bool {
    guard (dense as i64) < eng.nodes.len else { return false; }
    let p = eng.nodes[dense as i64].parent;
    if p == NONE_U32 { return false; }
    let prev = eng.nodes[dense as i64].prev_sibling;
    let next = eng.nodes[dense as i64].next_sibling;
    if prev != NONE_U32 {
        eng.nodes[prev as i64].next_sibling = next;
    } else {
        eng.nodes[p as i64].first_child = next;
    }
    if next != NONE_U32 {
        eng.nodes[next as i64].prev_sibling = prev;
    } else {
        eng.nodes[p as i64].last_child = prev;
    }
    eng.nodes[dense as i64].parent = NONE_U32;
    eng.nodes[dense as i64].prev_sibling = NONE_U32;
    eng.nodes[dense as i64].next_sibling = NONE_U32;
    eng.nodes[dense as i64].flags = eng.nodes[dense as i64].flags | NODE_FLAG_DETACHED;
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    true
}

// Ends a node's lifetime: bumps slot generation so stale handles fail [M:HANDLE] [M:0.5.2§5].
fn destroy_node(eng: Engine&, dense: u32) -> bool {
    guard (dense as i64) < eng.nodes.len else { return false; }
    if (eng.nodes[dense as i64].flags & NODE_FLAG_DEAD) != 0 { return false; }
    if eng.nodes[dense as i64].parent != NONE_U32 {
        unlink_node(eng, dense);
    }
    let sid = eng.nodes[dense as i64].slot_id;
    eng.nodes[dense as i64].flags = eng.nodes[dense as i64].flags | NODE_FLAG_DEAD;
    if (sid as i64) < eng.slots.len {
        eng.slots[sid as i64].alive = false;
        eng.slots[sid as i64].dense = NONE_U32;
        // Retire slot if generation would overflow; never wrap onto an old handle [M:0.5.2§5.1].
        if eng.slots[sid as i64].gen < 4294967294 {
            eng.slots[sid as i64].gen += 1;
            eng.free_slots.push(sid);
        }
    }
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    true
}

// Destroys every descendant of `dense`, leaving it empty; returns how many died.
// For host-owned subtrees only (chrome UI): handles into it go stale, unlike
// set_node_text, which detaches so script references survive [M:HANDLE].
// Iterative (explicit stack), so tree depth cannot overflow the call stack.
fn destroy_children(eng: Engine&, dense: u32) -> u32 {
    guard dense < eng.nodes.len else { return 0; }
    var stack: u32[>..] = [];
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        stack.push(ch);
        ch = eng.nodes[ch].next_sibling;
    }
    var n: u32 = 0;
    while stack.len > 0 {
        let cur = stack[stack.len - 1];
        stack.pop();
        // Queue the children first: destroy_node unlinks `cur` only.
        var c = eng.nodes[cur].first_child;
        while c != NONE_U32 {
            stack.push(c);
            c = eng.nodes[c].next_sibling;
        }
        if destroy_node(eng, cur) { n += 1; }
    }
    n
}

// Compacts dead holes out of eng.nodes, remapping tree links and slot_to_dense [M:0.5.2§5].
// Returns the number of dead nodes removed.
fn compact_nodes(eng: Engine&) -> u32 {
    let old_len = eng.nodes.len;
    if old_len == 0 { return 0; }

    var remap: u32[>..] = [];
    var write_idx: u32 = 0;
    for i in old_len {
        if (eng.nodes[i].flags & NODE_FLAG_DEAD) != 0 {
            remap.push(NONE_U32);
        } else {
            remap.push(write_idx);
            write_idx += 1;
        }
    }
    let removed = (old_len as u32) - write_idx;
    if removed == 0 { return 0; }

    // 1. Move live nodes downward in place.
    for i in old_len {
        let dst = remap[i];
        if dst == NONE_U32 { continue; }
        if (dst as i64) != i {
            eng.nodes[dst as i64] = eng.nodes[i];
        }
    }
    eng.nodes.resize(write_idx as i64);

    // 2. Patch tree links and stable slot table entries.
    for i in eng.nodes.len {
        let p = eng.nodes[i].parent;
        if p != NONE_U32 { eng.nodes[i].parent = remap[p as i64]; }
        let fc = eng.nodes[i].first_child;
        if fc != NONE_U32 { eng.nodes[i].first_child = remap[fc as i64]; }
        let lc = eng.nodes[i].last_child;
        if lc != NONE_U32 { eng.nodes[i].last_child = remap[lc as i64]; }
        let ns = eng.nodes[i].next_sibling;
        if ns != NONE_U32 { eng.nodes[i].next_sibling = remap[ns as i64]; }
        let ps = eng.nodes[i].prev_sibling;
        if ps != NONE_U32 { eng.nodes[i].prev_sibling = remap[ps as i64]; }
        let sid = eng.nodes[i].slot_id;
        if (sid as i64) < eng.slots.len && eng.slots[sid as i64].alive {
            eng.slots[sid as i64].dense = i as u32;
        }
    }
    if eng.doc_root != NONE_U32 && (eng.doc_root as i64) < remap.len {
        eng.doc_root = remap[eng.doc_root as i64];
    }
    removed
}

// Clears all document state and returns freed pages to the OS [M:I1] [M:0.5.2§9.2].
fn dom_reset(eng: Engine&) {
    eng.nodes.clear();
    eng.slots.clear();
    eng.free_slots.clear();
    eng.text_buf.clear();
    // Text offsets of the closed document must not match the next one's
    // text_buf length by chance, or a reclaim would cut its DOM text.
    eng.layout_text_base = 0;
    eng.layout_text_end = 0;
    eng.derived_text_base = 0;
    eng.derived_text_end = 0;
    eng.attrs.clear();
    eng.styles.clear();
    eng.grid_text.clear();
    eng.css_buf.clear();
    eng.css_rules.clear();
    eng.css_layers.clear();
    eng.ext_css.clear();
    eng.font_faces.clear();
    eng.images.clear();
    eng.bg_url_buf.clear();
    eng.scripts.clear();
    eng.script_flags.clear();
    eng.scene.clear();
    eng.semantic.clear();
    eng.semantic_epoch += 1;
    eng.sem_text.clear();
    eng.out_buf.clear();
    eng.listeners.clear();
    eng.dispatch_path.clear();
    eng.frames.clear();
    eng.doc_meta = DocMeta { .. };
    eng.doc_encoding = 0x1b; // UTF-8 until the next sniff; never a stale encoding of a closed document
    eng.atom_bytes.clear();
    eng.atom_spans.clear();
    eng.atom_buckets.clear();
    eng.doctypes.clear();
    eng.quirks = QuirksMode.NoQuirks;
    eng.doc_root = NONE_U32;
    eng.content_height = 0.0;
    eng.canvas_bg = 4294967295;
    eng.canvas_bg_node = NONE_U32;
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    eng.next_lis_id = 1;
    eng.next_frame_id = 1;
    eng.orphan_frames = 0;
    eng.default_runs = 0;
    eng.pending_intent = ACT_IDLE;
    eng.focus_dense = NONE_U32;
    eng.pending_arg = 0;
    // Seed default Style[0] so every node always has a valid style index.
    eng.styles.push(Style { .. });
    let _ = trim_memory();
}

// Returns true if slice `a` equals slice `b` byte-for-byte (case-sensitive).
fn bytes_eq(a: const u8[:], b: const u8[:]) -> bool {
    if a.len != b.len { return false; }
    for i in a.len {
        if a[i] != b[i] { return false; }
    }
    true
}

// Returns the index of the first case-insensitive occurrence of `needle` in `hay`, or -1.
fn find_ci(hay: const u8[:], needle: const u8[:]) -> i64 {
    if needle.len == 0 || hay.len < needle.len { return -1; }
    var i: i64 = 0;
    while i + needle.len <= hay.len {
        if ascii_ieq(hay[i..(i + needle.len)], needle) { return i; }
        i += 1;
    }
    -1
}

// Returns true if slice `a` equals ASCII literal `b` case-insensitively.
fn ascii_ieq(a: const u8[:], b: const u8[:]) -> bool {
    if a.len != b.len { return false; }
    for i in a.len {
        var ca = a[i];
        var cb = b[i];
        if ca >= 65 && ca <= 90 { ca += 32; }
        if cb >= 65 && cb <= 90 { cb += 32; }
        if ca != cb { return false; }
    }
    true
}

// True if `dense` is the hovered node or one of its ancestors (CSS :hover [M:0.5.2§9.2]).
// Walks parent links from eng.hover_dense; bounded by 4096 hops against corrupt trees.
fn in_hover_chain(eng: Engine&, dense: u32) -> bool {
    var cur = eng.hover_dense;
    var hops: i32 = 0;
    while cur != NONE_U32 && cur < eng.nodes.len && hops < 4096 {
        if cur == dense { return true; }
        cur = eng.nodes[cur].parent;
        hops += 1;
    }
    false
}

// Returns true if `dense` has an attribute named `name` (even if value is empty).
fn has_attr(eng: Engine&, dense: u32, name: const u8[:]) -> bool {
    guard dense < eng.nodes.len else { return false; }
    let start = eng.nodes[dense].attr_start as i64;
    let count = eng.nodes[dense].attr_count as i64;
    for i in start..(start + count) {
        if i >= eng.attrs.len { break; }
        let a .= eng.attrs[i];
        let a_name = eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)];
        if bytes_eq(a_name, name) {
            return true;
        }
    }
    false
}

// Removes attribute `name` from `dense` while keeping remaining attrs contiguous.
fn remove_attr(eng: Engine&, dense: u32, name: const u8[:]) -> bool {
    guard dense < eng.nodes.len else { return false; }
    let start = eng.nodes[dense].attr_start as i64;
    let count = eng.nodes[dense].attr_count as i64;
    var found = false;
    for i in start..(start + count) {
        if i >= eng.attrs.len { break; }
        let a .= eng.attrs[i];
        let a_name = eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)];
        if bytes_eq(a_name, name) {
            found = true;
            break;
        }
    }
    if !found { return false; }
    let new_start = eng.attrs.len as u32;
    var new_count: u32 = 0;
    for i in start..(start + count) {
        if i >= eng.attrs.len { break; }
        let a = eng.attrs[i];
        let a_name = eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)];
        if !bytes_eq(a_name, name) {
            eng.attrs.push(a);
            new_count += 1;
        }
    }
    eng.nodes[dense].attr_start = new_start;
    eng.nodes[dense].attr_count = new_count;
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    true
}

// Looks up an attribute value slice range on element `dense`; returns (off, len) or (0, 0).
fn find_attr(eng: Engine&, dense: u32, name: const u8[:]) -> Attr {
    guard (dense as i64) < eng.nodes.len else { return Attr { .. }; }
    let start = eng.nodes[dense as i64].attr_start as i64;
    let count = eng.nodes[dense as i64].attr_count as i64;
    for i in start..(start + count) {
        if i >= eng.attrs.len { break; }
        let a .= eng.attrs[i];
        let a_name = eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)];
        if ascii_ieq(a_name, name) {
            return a;
        }
    }
    Attr { .. }
}

// Looks up an attribute by exact byte match on element `dense`.
fn find_attr_exact(eng: Engine&, dense: u32, name: const u8[:]) -> Attr {
    guard dense < eng.nodes.len else { return Attr { .. }; }
    let start = eng.nodes[dense].attr_start as i64;
    let count = eng.nodes[dense].attr_count as i64;
    for i in start..(start + count) {
        if i >= eng.attrs.len { break; }
        let a .= eng.attrs[i];
        let a_name = eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)];
        if bytes_eq(a_name, name) {
            return a;
        }
    }
    Attr { .. }
}

// Updates an existing attribute on `dense`, or appends a new attribute if absent [M:M3].
fn set_attr(eng: Engine&, dense: u32, name: const u8[:], val: const u8[:], name_atom: u32 = NONE_U32) -> bool {
    guard dense < eng.nodes.len else { return false; }
    let start = eng.nodes[dense].attr_start as i64;
    let count = eng.nodes[dense].attr_count as i64;
    let val_off = append_text_bytes(eng, val);
    let val_len = val.len as u32;
    for i in start..(start + count) {
        if i >= eng.attrs.len { break; }
        let a .= eng.attrs[i];
        let a_name = eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)];
        if bytes_eq(a_name, name) {
            eng.attrs[i].val_off = val_off;
            eng.attrs[i].val_len = val_len;
            eng.style_dirty = true;
            eng.scene_dirty = true;
            eng.semantic_dirty = true;
            return true;
        }
    }
    // Extend the existing range when it already owns the array tail.
    // Empty ranges can start at the current tail without copying.
    var new_start = eng.attrs.len as u32;
    if count != 0 {
        if start + count == eng.attrs.len {
            new_start = start as u32;
        } else {
            // Relocate only when another range follows this one.
            for i in start..(start + count) {
                if i < eng.attrs.len {
                    let copy_a = eng.attrs[i];
                    eng.attrs.push(copy_a);
                }
            }
        }
    }
    let name_off = append_text_bytes(eng, name);
    eng.attrs.push(Attr {
        name_off: name_off,
        name_len: name.len as u32,
        val_off: val_off,
        val_len: val_len,
        name_atom: name_atom,
    });
    eng.nodes[dense].attr_start = new_start;
    eng.nodes[dense].attr_count = (count as u32) + 1;
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    true
}

// Tree-order, case-sensitive getElementById walk rooted at `root` [M:M3].
recursive fn find_element_by_id_in(eng: Engine&, root: u32, want_id: const u8[:]) -> u64 {
    guard root != NONE_U32 && root < eng.nodes.len else { return 0; }
    guard eng.tree_depth < MAX_TREE_DEPTH else { return 0; }
    if (eng.nodes[root].flags & NODE_FLAG_DEAD) != 0 { return 0; }
    if eng.nodes[root].kind == NODE_ELEMENT {
        let a = find_attr(eng, root, "id");
        if a.val_len > 0 {
            let v = eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)];
            if bytes_eq(v, want_id) {
                return node_handle(eng, root);
            }
        }
    }
    eng.tree_depth += 1;
    var ch = eng.nodes[root].first_child;
    var hit: u64 = 0;
    while ch != NONE_U32 {
        hit = find_element_by_id_in(eng, ch, want_id);
        if hit != 0 { break; }
        ch = eng.nodes[ch].next_sibling;
    }
    eng.tree_depth -= 1;
    hit
}

// Finds the first live element in eng.doc_root whose `id` attribute matches `want_id`.
fn find_element_by_id(eng: Engine&, want_id: const u8[:]) -> u64 {
    if want_id.len == 0 || eng.doc_root == NONE_U32 { return 0; }
    find_element_by_id_in(eng, eng.doc_root, want_id)
}

// Updates raw text_buf slice on a node (CharacterData, DocumentType, PI, or custom tag).
fn set_node_data(eng: Engine&, dense: u32, data: const u8[:]) -> bool {
    guard dense < eng.nodes.len else { return false; }
    if data.len == 0 {
        eng.nodes[dense].text_off = 0;
        eng.nodes[dense].text_len = 0;
    } else {
        eng.nodes[dense].text_off = append_text_bytes(eng, data);
        eng.nodes[dense].text_len = data.len as u32;
    }
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    true
}

// Finds the first live element with tag `want_tag` (e.g. TAG_BODY); returns its handle or 0.
fn find_element_by_tag(eng: Engine&, want_tag: u16) -> u64 {
    for i in eng.nodes.len {
        if eng.nodes[i].kind == NODE_ELEMENT && eng.nodes[i].tag == want_tag &&
           (eng.nodes[i].flags & (NODE_FLAG_DEAD | NODE_FLAG_DETACHED)) == 0 {
            return node_handle(eng, i as u32);
        }
    }
    0
}

// Collects all descendant text bytes of `dense` into `eng.out_buf`.
recursive fn collect_raw_text(eng: Engine&, dense: u32) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    guard eng.tree_depth < MAX_TREE_DEPTH else { return; }
    if eng.nodes[dense].kind == NODE_TEXT {
        let s = eng.nodes[dense].text_off as i64;
        let e = (eng.nodes[dense].text_off + eng.nodes[dense].text_len) as i64;
        if e <= eng.text_buf.len { eng.out_buf.append(eng.text_buf[s..e]); }
        return;
    }
    eng.tree_depth += 1;
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        collect_raw_text(eng, ch);
        ch = eng.nodes[ch].next_sibling;
    }
    eng.tree_depth -= 1;
}

// Replaces all children of `dense` with a single text node containing `txt` [M:M3].
fn set_node_text(eng: Engine&, dense: u32, txt: const u8[:]) -> bool {
    guard dense < eng.nodes.len else { return false; }
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        let nxt = eng.nodes[ch].next_sibling;
        let _ = unlink_node(eng, ch);
        ch = nxt;
    }
    if txt.len > 0 {
        let off = append_text_bytes(eng, txt);
        let tn = alloc_node(eng, NODE_TEXT, TAG_UNKNOWN);
        eng.nodes[tn].text_off = off;
        eng.nodes[tn].text_len = txt.len as u32;
        append_child(eng, dense, tn);
    }
    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    true
}
