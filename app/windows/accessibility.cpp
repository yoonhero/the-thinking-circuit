// MSAA simple children for the buttons on the board, in the lobby and on open panels.
#include "accessibility.hpp"
#include <SDL3/SDL.h>
#include <windows.h>
#include <commctrl.h>
#include <oleacc.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <utility>

namespace nnc {
namespace {
HRESULT integer(VARIANT* result, long n) {
  if (!result) return E_POINTER;
  VariantInit(result);
  result->vt = VT_I4;
  result->lVal = n;
  return S_OK;
}
HRESULT string(BSTR* out, const std::string& s) {
  if (!out) return E_POINTER;
  *out = nullptr;
  int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
  if (!len) return S_FALSE;
  *out = SysAllocStringLen(nullptr, len);
  if (!*out) return E_OUTOFMEMORY;
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), *out, len);
  return S_OK;
}
}  // namespace

struct AccessibleControls::Provider final : IAccessible {
  std::atomic<ULONG> refs{1};
  HWND hwnd = nullptr;
  Uint32 event_type = 0;
  std::vector<Control> buttons;
  std::string pending;
  Language language = Language::English;
  long focused = 0;
  int width = 1, height = 1;

  static LRESULT CALLBACK hook(HWND w, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto* self = reinterpret_cast<Provider*>(data);
    if (message == WM_GETOBJECT && LONG(lp) == OBJID_CLIENT)
      return LresultFromObject(IID_IAccessible, wp, self);
    if (message == WM_NCDESTROY) {
      RemoveWindowSubclass(w, hook, id);
      self->hwnd = nullptr;
    }
    return DefSubclassProc(w, message, wp, lp);
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
  ULONG STDMETHODCALLTYPE Release() override {
    auto left = --refs;
    if (!left) delete this;
    return left;
  }
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
    if (!object) return E_POINTER;
    *object = nullptr;
    if (iid != IID_IUnknown && iid != IID_IDispatch && iid != IID_IAccessible) return E_NOINTERFACE;
    *object = static_cast<IAccessible*>(this);
    AddRef();
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT* n) override {
    if (!n) return E_POINTER;
    *n = 0;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo**) override { return E_NOTIMPL; }
  HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override {
    return DISP_E_UNKNOWNNAME;
  }
  HRESULT STDMETHODCALLTYPE Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS*, VARIANT*, EXCEPINFO*,
                                   UINT*) override {
    return DISP_E_MEMBERNOTFOUND;
  }
  bool valid(VARIANT v) const {
    return hwnd && v.vt == VT_I4 && v.lVal >= CHILDID_SELF && size_t(v.lVal) <= buttons.size();
  }
  HRESULT STDMETHODCALLTYPE get_accParent(IDispatch** parent) override {
    if (!parent) return E_POINTER;
    *parent = nullptr;
    if (!hwnd) return S_FALSE;
    return AccessibleObjectFromWindow(hwnd, OBJID_WINDOW, IID_IDispatch, reinterpret_cast<void**>(parent));
  }
  HRESULT STDMETHODCALLTYPE get_accChildCount(long* count) override {
    if (!count) return E_POINTER;
    *count = hwnd ? long(buttons.size()) : 0;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE get_accChild(VARIANT v, IDispatch** child) override {
    if (!child) return E_POINTER;
    *child = nullptr;
    return valid(v) ? S_FALSE : E_INVALIDARG;
  }
  HRESULT STDMETHODCALLTYPE get_accName(VARIANT v, BSTR* name) override {
    if (!valid(v)) return E_INVALIDARG;
    return string(name, v.lVal ? buttons[v.lVal - 1].label : "The Thinking Circuit");
  }
  HRESULT STDMETHODCALLTYPE get_accRole(VARIANT v, VARIANT* role) override {
    if (!valid(v)) return E_INVALIDARG;
    return integer(role, v.lVal ? ROLE_SYSTEM_PUSHBUTTON : ROLE_SYSTEM_CLIENT);
  }
  HRESULT STDMETHODCALLTYPE get_accState(VARIANT v, VARIANT* state) override {
    if (!valid(v)) return E_INVALIDARG;
    long flags = !v.lVal || buttons[v.lVal - 1].enabled ? STATE_SYSTEM_FOCUSABLE : STATE_SYSTEM_UNAVAILABLE;
    if (GetFocus() == hwnd && focused == v.lVal) flags |= STATE_SYSTEM_FOCUSED;
    return integer(state, flags);
  }
  HRESULT STDMETHODCALLTYPE get_accFocus(VARIANT* focus) override {
    if (!focus) return E_POINTER;
    VariantInit(focus);
    return hwnd && GetFocus() == hwnd ? integer(focus, focused) : S_FALSE;
  }
  HRESULT STDMETHODCALLTYPE get_accKeyboardShortcut(VARIANT v, BSTR* key) override {
    if (!valid(v)) return E_INVALIDARG;
    auto n = v.lVal ? buttons[v.lVal - 1].number_key : 0;
    return string(key, n ? std::to_string(n) : "");
  }
  HRESULT STDMETHODCALLTYPE get_accDefaultAction(VARIANT v, BSTR* action) override {
    if (!valid(v)) return E_INVALIDARG;
    return string(action, !v.lVal ? "" : language == Language::Korean ? "누르기" : "Press");
  }
  HRESULT STDMETHODCALLTYPE accDoDefaultAction(VARIANT v) override {
    if (!valid(v) || !v.lVal) return E_INVALIDARG;
    auto& control = buttons[v.lVal - 1];
    if (!control.enabled || !pending.empty()) return S_FALSE;
    pending = control.id;
    SDL_Event event{};
    event.type = event_type;
    if (SDL_PushEvent(&event)) return S_OK;
    pending.clear();
    return E_FAIL;
  }
  HRESULT STDMETHODCALLTYPE accLocation(long* x, long* y, long* w, long* h, VARIANT v) override {
    if (!x || !y || !w || !h) return E_POINTER;
    if (!valid(v)) return E_INVALIDARG;
    RECT r{};
    POINT origin{};
    if (!GetClientRect(hwnd, &r) || !ClientToScreen(hwnd, &origin)) return E_FAIL;
    *x = origin.x;
    *y = origin.y;
    *w = r.right;
    *h = r.bottom;
    if (v.lVal) {
      const auto& b = buttons[v.lVal - 1].box;
      *x += std::lround(b.x * r.right / width);
      *y += std::lround(b.y * r.bottom / height);
      *w = std::lround(b.w * r.right / width);
      *h = std::lround(b.h * r.bottom / height);
    }
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE accHitTest(long x, long y, VARIANT* hit) override {
    if (!hit) return E_POINTER;
    VariantInit(hit);
    RECT r{};
    POINT p{x, y};
    if (!hwnd || !GetClientRect(hwnd, &r) || !ScreenToClient(hwnd, &p) || !PtInRect(&r, p)) return S_FALSE;
    Pt point{float(p.x) * width / r.right, float(p.y) * height / r.bottom};
    for (size_t i = buttons.size(); i; --i)
      if (buttons[i - 1].box.has(point)) return integer(hit, long(i));
    return integer(hit, CHILDID_SELF);
  }
  HRESULT STDMETHODCALLTYPE accNavigate(long dir, VARIANT v, VARIANT* dest) override {
    if (!dest) return E_POINTER;
    VariantInit(dest);
    if (!valid(v)) return E_INVALIDARG;
    long last = long(buttons.size());
    if (!v.lVal && last && dir == NAVDIR_FIRSTCHILD) return integer(dest, 1);
    if (!v.lVal && last && dir == NAVDIR_LASTCHILD) return integer(dest, last);
    if (v.lVal > 0 && v.lVal < last && dir == NAVDIR_NEXT) return integer(dest, v.lVal + 1);
    if (v.lVal > 1 && dir == NAVDIR_PREVIOUS) return integer(dest, v.lVal - 1);
    return S_FALSE;
  }
  HRESULT STDMETHODCALLTYPE get_accValue(VARIANT, BSTR* out) override { return string(out, ""); }
  HRESULT STDMETHODCALLTYPE get_accDescription(VARIANT, BSTR* out) override { return string(out, ""); }
  HRESULT STDMETHODCALLTYPE get_accHelp(VARIANT, BSTR* out) override { return string(out, ""); }
  HRESULT STDMETHODCALLTYPE get_accHelpTopic(BSTR*, VARIANT, long*) override { return E_NOTIMPL; }
  HRESULT STDMETHODCALLTYPE get_accSelection(VARIANT* out) override {
    if (!out) return E_POINTER;
    VariantInit(out);
    return S_FALSE;
  }
  HRESULT STDMETHODCALLTYPE accSelect(long, VARIANT) override { return E_NOTIMPL; }
  HRESULT STDMETHODCALLTYPE put_accName(VARIANT, BSTR) override { return E_NOTIMPL; }
  HRESULT STDMETHODCALLTYPE put_accValue(VARIANT, BSTR) override { return E_NOTIMPL; }
};

AccessibleControls::AccessibleControls(SDL_Window* window) {
  if (!window) return;
  auto w = static_cast<HWND>(
      SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
  if (!w) return;
  provider = new Provider;
  provider->event_type = SDL_RegisterEvents(1);
  if (!provider->event_type ||
      !SetWindowSubclass(w, Provider::hook, 1, reinterpret_cast<DWORD_PTR>(provider))) {
    provider->Release();
    provider = nullptr;
    return;
  }
  provider->hwnd = w;
}
AccessibleControls::~AccessibleControls() {
  if (!provider) return;
  if (provider->hwnd) RemoveWindowSubclass(provider->hwnd, Provider::hook, 1);
  provider->hwnd = nullptr;
  provider->buttons.clear();
  provider->Release();
}

void AccessibleControls::update(const std::vector<Control>& controls, const std::string& focus, Language lang,
                                int w, int h) {
  if (!provider || !provider->hwnd) return;
  auto& p = *provider;
  p.width = std::max(1, w);
  p.height = std::max(1, h);
  p.language = lang;
  const bool changed = !std::equal(p.buttons.begin(), p.buttons.end(), controls.begin(), controls.end(),
                                   [](const Control& a, const Control& b) {
                                     return a.id == b.id && a.enabled == b.enabled && a.label == b.label;
                                   });
  if (p.buttons != controls) p.buttons = controls;
  if (changed) {
    p.pending.clear();
    NotifyWinEvent(EVENT_OBJECT_REORDER, p.hwnd, OBJID_CLIENT, CHILDID_SELF);
  }
  long index = 0;
  for (size_t i = 0; i < controls.size(); ++i)
    if (controls[i].id == focus) index = long(i + 1);
  if (std::exchange(p.focused, index) != index && index && GetFocus() == p.hwnd)
    NotifyWinEvent(EVENT_OBJECT_FOCUS, p.hwnd, OBJID_CLIENT, index);
}
std::string AccessibleControls::take(const SDL_Event& event) {
  if (!provider || event.type != provider->event_type) return {};
  return std::exchange(provider->pending, {});
}
}  // namespace nnc
