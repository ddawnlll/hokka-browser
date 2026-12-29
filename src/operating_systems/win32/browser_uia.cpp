// ============================================================================
// src/operating_systems/win32/browser_uia.cpp — UI Automation tree for the Hokka UI chrome (#198)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see windows/browser_uia.h.
//
// Shape: one shared State (snapshot + lock + generation), one Root provider
// (the canvas HWND fragment root), and one Element provider per node index.
// Navigation and properties are plain scans over the snapshot array.
//
// MONOGRAPH   [M:HOKKA_UI] [M:SHELL_CONTRACT] [M:Y8]
// ============================================================================
#include "browser_uia.h"

#include <ole2.h>
#include <uiautomation.h>

#include <cstring>
#include <memory>
#include <new>
#include <mutex>
#include <vector>

// Shared between the shell (writer, UI thread) and providers (UIA threads).
struct UiaState {
    std::mutex lock;
    HWND canvas = nullptr;              // nullptr once destroyed
    UINT invoke_msg = 0;
    std::vector<HokkaBrowserUiA11yNode> nodes;
    float scale = 1.0f;
    unsigned generation = 1;            // bumped on every snapshot
    IRawElementProviderSimple *root = nullptr;
};

using StatePtr = std::shared_ptr<UiaState>;

// Maps a Semantic IR ARIA role to a UIA control type.
static long control_type_for(const char *role) {
    struct { const char *aria; long uia; } kMap[] = {
        { "document", UIA_PaneControlTypeId },   { "button", UIA_ButtonControlTypeId },
        { "link", UIA_HyperlinkControlTypeId },  { "heading", UIA_TextControlTypeId },
        { "paragraph", UIA_TextControlTypeId },  { "list", UIA_ListControlTypeId },
        { "listitem", UIA_ListItemControlTypeId }, { "navigation", UIA_ToolBarControlTypeId },
        { "region", UIA_GroupControlTypeId },    { "group", UIA_GroupControlTypeId },
        { "img", UIA_ImageControlTypeId },       { "textbox", UIA_EditControlTypeId },
    };
    for (const auto &m : kMap) {
        if (strcmp(m.aria, role) == 0) return m.uia;
    }
    return UIA_TextControlTypeId;
}

// UTF-8 → BSTR (caller owns).
static BSTR bstr_from_utf8(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 0) return SysAllocString(L"");
    BSTR b = SysAllocStringLen(nullptr, static_cast<UINT>(n - 1));
    if (b) MultiByteToWideChar(CP_UTF8, 0, s, -1, b, n);
    return b;
}

// Screen rectangle of node `i` (lock held); zero rect when it paints nothing.
static UiaRect screen_rect(UiaState &st, int i) {
    UiaRect r = {};
    const HokkaBrowserUiA11yNode &n = st.nodes[static_cast<size_t>(i)];
    if (!st.canvas || n.w <= 0.0f || n.h <= 0.0f) return r;
    POINT o = { 0, 0 };
    ClientToScreen(st.canvas, &o);
    r.left = o.x + n.x * st.scale;
    r.top = o.y + n.y * st.scale;
    r.width = n.w * st.scale;
    r.height = n.h * st.scale;
    return r;
}

// Creates the provider for node `i` of generation `gen`, or nullptr.
static IRawElementProviderFragment *make_element(const StatePtr &st, int i, unsigned gen);

// Base for the two COM classes: reference count and IUnknown plumbing.
template <class Self>
class ComBase {
public:
    ULONG STDMETHODCALLTYPE AddRef() { return InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() {
        ULONG r = InterlockedDecrement(&refs_);
        if (r == 0) delete static_cast<Self *>(this);
        return r;
    }
protected:
    virtual ~ComBase() = default;
    LONG refs_ = 1;
};

// The fragment root: the canvas HWND. Its children are the snapshot's
// top-level nodes (parent == -1).
class Root final : public ComBase<Root>, public IRawElementProviderSimple,
                   public IRawElementProviderFragment, public IRawElementProviderFragmentRoot {
public:
    explicit Root(StatePtr st) : st_(std::move(st)) {}

    ULONG STDMETHODCALLTYPE AddRef() override { return ComBase::AddRef(); }
    ULONG STDMETHODCALLTYPE Release() override { return ComBase::Release(); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override {
        if (!out) return E_POINTER;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IRawElementProviderSimple)) {
            *out = static_cast<IRawElementProviderSimple *>(this);
        } else if (iid == __uuidof(IRawElementProviderFragment)) {
            *out = static_cast<IRawElementProviderFragment *>(this);
        } else if (iid == __uuidof(IRawElementProviderFragmentRoot)) {
            *out = static_cast<IRawElementProviderFragmentRoot *>(this);
        } else {
            *out = nullptr;
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }

    // IRawElementProviderSimple
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions *o) override {
        *o = ProviderOptions_ServerSideProvider;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID, IUnknown **o) override { *o = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id, VARIANT *v) override {
        v->vt = VT_EMPTY;
        if (id == UIA_NamePropertyId) { v->vt = VT_BSTR; v->bstrVal = SysAllocString(L"Hokka"); }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple **o) override {
        std::lock_guard<std::mutex> g(st_->lock);
        *o = nullptr;
        return st_->canvas ? UiaHostProviderFromHwnd(st_->canvas, o) : UIA_E_ELEMENTNOTAVAILABLE;
    }

    // IRawElementProviderFragment
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection d, IRawElementProviderFragment **o) override {
        *o = nullptr;
        if (d != NavigateDirection_FirstChild && d != NavigateDirection_LastChild) return S_OK;
        std::lock_guard<std::mutex> g(st_->lock);
        int n = static_cast<int>(st_->nodes.size());
        int pick = -1;
        for (int i = 0; i < n; i++) {
            if (st_->nodes[static_cast<size_t>(i)].parent != -1) continue;
            pick = i;
            if (d == NavigateDirection_FirstChild) break;
        }
        if (pick >= 0) *o = make_element(st_, pick, st_->generation);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY **o) override { *o = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect *r) override { *r = {}; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY **o) override { *o = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFocus() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot **o) override {
        *o = this;
        AddRef();
        return S_OK;
    }

    // IRawElementProviderFragmentRoot: the deepest node under the point.
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x, double y, IRawElementProviderFragment **o) override {
        *o = nullptr;
        std::lock_guard<std::mutex> g(st_->lock);
        int best = -1;
        for (int i = 0; i < static_cast<int>(st_->nodes.size()); i++) {
            UiaRect r = screen_rect(*st_, i);
            if (r.width > 0 && x >= r.left && x < r.left + r.width && y >= r.top && y < r.top + r.height) {
                best = i;   // preorder: later hits are deeper
            }
        }
        if (best >= 0) *o = make_element(st_, best, st_->generation);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment **o) override { *o = nullptr; return S_OK; }

private:
    StatePtr st_;
};

// One Semantic IR node of one snapshot generation.
class Element final : public ComBase<Element>, public IRawElementProviderSimple,
                      public IRawElementProviderFragment, public IInvokeProvider {
public:
    Element(StatePtr st, int idx, unsigned gen) : st_(std::move(st)), idx_(idx), gen_(gen) {}

    ULONG STDMETHODCALLTYPE AddRef() override { return ComBase::AddRef(); }
    ULONG STDMETHODCALLTYPE Release() override { return ComBase::Release(); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override {
        if (!out) return E_POINTER;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IRawElementProviderSimple)) {
            *out = static_cast<IRawElementProviderSimple *>(this);
        } else if (iid == __uuidof(IRawElementProviderFragment)) {
            *out = static_cast<IRawElementProviderFragment *>(this);
        } else if (iid == __uuidof(IInvokeProvider)) {
            *out = static_cast<IInvokeProvider *>(this);
        } else {
            *out = nullptr;
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }

    // IRawElementProviderSimple
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions *o) override {
        *o = ProviderOptions_ServerSideProvider;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID id, IUnknown **o) override {
        *o = nullptr;
        std::lock_guard<std::mutex> g(st_->lock);
        if (!live()) return UIA_E_ELEMENTNOTAVAILABLE;
        if (id == UIA_InvokePatternId && node().cmd != HOKKA_BROWSER_UI_CMD_NONE) {
            *o = static_cast<IInvokeProvider *>(this);
            AddRef();
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id, VARIANT *v) override {
        v->vt = VT_EMPTY;
        std::lock_guard<std::mutex> g(st_->lock);
        if (!live()) return UIA_E_ELEMENTNOTAVAILABLE;
        const HokkaBrowserUiA11yNode &n = node();
        switch (id) {
            case UIA_NamePropertyId:
                v->vt = VT_BSTR; v->bstrVal = bstr_from_utf8(n.name); break;
            case UIA_ControlTypePropertyId:
                v->vt = VT_I4; v->lVal = control_type_for(n.role); break;
            case UIA_IsKeyboardFocusablePropertyId:
                v->vt = VT_BOOL; v->boolVal = n.focusable ? VARIANT_TRUE : VARIANT_FALSE; break;
            case UIA_IsControlElementPropertyId:
            case UIA_IsContentElementPropertyId:
                v->vt = VT_BOOL; v->boolVal = VARIANT_TRUE; break;
            case UIA_IsOffscreenPropertyId:
                v->vt = VT_BOOL; v->boolVal = (n.w > 0.0f) ? VARIANT_FALSE : VARIANT_TRUE; break;
            case UIA_FrameworkIdPropertyId:
                v->vt = VT_BSTR; v->bstrVal = SysAllocString(L"Hokka"); break;
            default: break;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple **o) override {
        *o = nullptr;
        return S_OK;
    }

    // IRawElementProviderFragment
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection d, IRawElementProviderFragment **o) override {
        *o = nullptr;
        std::lock_guard<std::mutex> g(st_->lock);
        if (!live()) return UIA_E_ELEMENTNOTAVAILABLE;
        const int n = static_cast<int>(st_->nodes.size());
        const int parent = node().parent;
        int pick = -1;
        switch (d) {
            case NavigateDirection_Parent:
                if (parent < 0) { *o = st_->root ? static_cast<Root *>(st_->root) : nullptr; if (*o) (*o)->AddRef(); return S_OK; }
                pick = parent;
                break;
            case NavigateDirection_NextSibling:
                for (int i = idx_ + 1; i < n && pick < 0; i++) if (at(i).parent == parent) pick = i;
                break;
            case NavigateDirection_PreviousSibling:
                for (int i = idx_ - 1; i >= 0 && pick < 0; i--) if (at(i).parent == parent) pick = i;
                break;
            case NavigateDirection_FirstChild:
                for (int i = idx_ + 1; i < n && pick < 0; i++) if (at(i).parent == idx_) pick = i;
                break;
            case NavigateDirection_LastChild:
                for (int i = n - 1; i > idx_ && pick < 0; i--) if (at(i).parent == idx_) pick = i;
                break;
        }
        if (pick >= 0) *o = make_element(st_, pick, gen_);
        return S_OK;
    }
    // Runtime id = (snapshot generation, index): unique across snapshots, so a
    // client never mistakes an element of a rebuilt tree for an old one.
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY **o) override {
        int id[3] = { UiaAppendRuntimeId, static_cast<int>(gen_), idx_ + 1 };
        *o = SafeArrayCreateVector(VT_I4, 0, 3);
        if (!*o) return E_OUTOFMEMORY;
        for (LONG i = 0; i < 3; i++) SafeArrayPutElement(*o, &i, &id[i]);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect *r) override {
        *r = {};
        std::lock_guard<std::mutex> g(st_->lock);
        if (!live()) return UIA_E_ELEMENTNOTAVAILABLE;
        *r = screen_rect(*st_, idx_);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY **o) override { *o = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE SetFocus() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot **o) override {
        std::lock_guard<std::mutex> g(st_->lock);
        *o = st_->root ? static_cast<Root *>(st_->root) : nullptr;
        if (*o) (*o)->AddRef();
        return S_OK;
    }

    // IInvokeProvider: post the allowlisted command; the UI thread runs it.
    HRESULT STDMETHODCALLTYPE Invoke() override {
        std::lock_guard<std::mutex> g(st_->lock);
        if (!live()) return UIA_E_ELEMENTNOTAVAILABLE;
        HokkaBrowserUiCmd cmd = node().cmd;
        if (cmd == HOKKA_BROWSER_UI_CMD_NONE) return UIA_E_INVALIDOPERATION;
        PostMessageW(st_->canvas, st_->invoke_msg, static_cast<WPARAM>(cmd),
                     static_cast<LPARAM>(node().arg));
        return S_OK;
    }

private:
    // True while this element's snapshot is current (lock held).
    bool live() const {
        return st_->canvas && gen_ == st_->generation && idx_ < static_cast<int>(st_->nodes.size());
    }
    const HokkaBrowserUiA11yNode &node() const { return st_->nodes[static_cast<size_t>(idx_)]; }
    const HokkaBrowserUiA11yNode &at(int i) const { return st_->nodes[static_cast<size_t>(i)]; }

    StatePtr st_;
    int idx_;
    unsigned gen_;
};

// Creates the provider for node `i` of generation `gen` (nullptr on OOM).
static IRawElementProviderFragment *make_element(const StatePtr &st, int i, unsigned gen) {
    return new (std::nothrow) Element(st, i, gen);
}

// The shell's handle: it keeps the state and one root reference alive.
struct HokkaBrowserUiUia {
    StatePtr st;
    Root *root = nullptr;
};

HokkaBrowserUiUia *hokka_browser_uia_create(HWND canvas, UINT invoke_msg) {
    auto *h = new (std::nothrow) HokkaBrowserUiUia();
    if (!h) return nullptr;
    h->st = std::make_shared<UiaState>();
    h->st->canvas = canvas;
    h->st->invoke_msg = invoke_msg;
    h->root = new (std::nothrow) Root(h->st);
    h->st->root = h->root ? static_cast<IRawElementProviderSimple *>(h->root) : nullptr;
    return h;
}

void hokka_browser_uia_update(HokkaBrowserUiUia *u, const HokkaBrowserUiA11yNode *nodes, int n, float scale) {
    HokkaBrowserUiUia *h = u;
    if (!h || !h->root) return;
    {
        std::lock_guard<std::mutex> g(h->st->lock);
        h->st->nodes.assign(nodes, nodes + (n > 0 ? n : 0));
        h->st->scale = scale > 0.0f ? scale : 1.0f;
        h->st->generation++;
    }
    // Tell clients the children of the root are new (no-op without listeners).
    if (UiaClientsAreListening()) {
        UiaRaiseStructureChangedEvent(static_cast<IRawElementProviderSimple *>(h->root),
                                      StructureChangeType_ChildrenInvalidated, nullptr, 0);
    }
}

bool hokka_browser_uia_get_object(HokkaBrowserUiUia *u, WPARAM wp, LPARAM lp, LRESULT *out) {
    HokkaBrowserUiUia *h = u;
    if (!h || !h->root || static_cast<long>(lp) != static_cast<long>(UiaRootObjectId)) return false;
    *out = UiaReturnRawElementProvider(h->st->canvas, wp, lp, static_cast<IRawElementProviderSimple *>(h->root));
    return true;
}

void hokka_browser_uia_destroy(HokkaBrowserUiUia *u) {
    HokkaBrowserUiUia *h = u;
    if (!h) return;
    HWND hwnd = nullptr;
    {
        std::lock_guard<std::mutex> g(h->st->lock);
        hwnd = h->st->canvas;
        h->st->canvas = nullptr;   // every provider now answers ELEMENTNOTAVAILABLE
        h->st->root = nullptr;
    }
    if (hwnd) UiaReturnRawElementProvider(hwnd, 0, 0, nullptr);
    if (h->root) h->root->Release();
    delete h;
}
