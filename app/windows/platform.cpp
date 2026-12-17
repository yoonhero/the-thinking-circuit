#include "audio_platform.hpp"
#include "accessibility.hpp"
#include "display.hpp"
#include "paths.hpp"
#include "unicode.hpp"
#include <windows.h>
#include <commdlg.h>
#include <cstring>
#include <iterator>
#include <utility>

namespace nnc {
namespace {
constexpr UINT max_clipboard = 16 * 1024 * 1024;
UINT selection_format() {
  static UINT format = RegisterClipboardFormatW(L"org.nncomplete.circuit-selection");
  return format;
}
struct Clipboard {
  bool open;
  explicit Clipboard(HWND hwnd) : open(OpenClipboard(hwnd)) {}
  ~Clipboard() {
    if (open) CloseClipboard();
  }
};

class WindowsPlatform final : public AudioPlatform {
  SDL_Window* window;
  Action action;
  PanelModel model;
  Language language = Language::English;
  std::vector<Control> controls, board;
  AccessibleControls accessible;
  Pt mouse{-1, -1};
  std::string pressed, focus;
  bool keyboard = true;
  int first_pin = 0, revision_index = 0;
  enum class Field { None, Constant, Search, Name, Pin };
  Field editing = Field::None;
  NodeId pin_id = 0;
  Box field_box;
  float field_scale = 1;
  std::string value, composition;
  size_t cursor = 0, anchor = 0;
  float text_left = 0;
  bool selecting = false;
  struct Edit {
    std::string value;
    size_t cursor, anchor;
  };
  std::vector<Edit> undo, redo;
  HWND hwnd() const {
    return static_cast<HWND>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
  }
  std::string tr(const char* en, const char* ko) const { return language == Language::Korean ? ko : en; }
  Node* pin(NodeId id) {
    if (model.draft)
      for (auto& n : model.draft->graph.nodes)
        if (n.id == id) return &n;
    return nullptr;
  }
  void start(Field type, Box box, std::string initial, NodeId id = 0, float scale = 1) {
    editing = type;
    undo.clear();
    redo.clear();
    selecting = false;
    field_box = box;
    field_scale = scale;
    pin_id = id;
    value = std::move(initial);
    composition.clear();
    cursor = value.size();
    anchor = type == Field::Search ? cursor : 0;
    if (window) SDL_StartTextInput(window);
  }
  void stop() {
    if (editing != Field::None && window) SDL_StopTextInput(window);
    editing = Field::None;
    selecting = false;
    composition.clear();
  }
  void sync_text() {
    composition.clear();
    if (editing == Field::Constant)
      action("constant-live", value);
    else if (editing == Field::Search)
      action("search-change", value);
    else if (editing == Field::Name)
      model.draft->name = value;
    else if (editing == Field::Pin) {
      if (auto* n = pin(pin_id)) n->label = value;
    }
  }
  void change(std::string insert, std::optional<size_t> adjacent = {}) {
    insert.erase(std::remove_if(insert.begin(), insert.end(), [](unsigned char c) { return c < 32; }),
                 insert.end());
    // Backspace/Delete extend the affected range without changing the selection saved for undo.
    const auto other = cursor == anchor ? adjacent.value_or(anchor) : anchor;
    auto first = std::min(other, cursor), last = std::max(other, cursor);
    if (value.size() - (last - first) + insert.size() > 4096) return;
    if (first == last && insert.empty()) return;
    if (undo.size() == 64) undo.erase(undo.begin());
    undo.push_back({value, cursor, anchor});
    redo.clear();
    value.replace(first, last - first, insert);
    anchor = cursor = first + insert.size();
    // Joining a preceding letter to a combining mark must not strand the caret inside a cluster.
    auto offsets = boundaries(value);
    anchor = cursor = *std::lower_bound(offsets.begin(), offsets.end(), cursor);
    sync_text();
  }
  void restore_text(bool forward) {
    auto& src = forward ? redo : undo;
    auto& dest = forward ? undo : redo;
    if (src.empty()) return;
    dest.push_back({value, cursor, anchor});
    auto& old = src.back();
    value = std::move(old.value);
    cursor = old.cursor;
    anchor = old.anchor;
    src.pop_back();
    sync_text();
  }
  Font field_font() const { return editing == Field::Constant ? Font::Constant : Font::Body; }
  void pointer_caret(Draw& d, float x, bool extend) {
    const auto offsets = boundaries(value);
    auto advance = [&](size_t i) {
      return text_left + d.text_width(value.substr(0, offsets[i]), field_font()) * field_scale;
    };
    size_t lo = 0, hi = offsets.size() - 1;
    while (lo + 1 < hi) {
      const size_t mid = (lo + hi) / 2;
      if (advance(mid) < x)
        lo = mid;
      else
        hi = mid;
    }
    cursor = offsets[x < (advance(lo) + advance(hi)) / 2 ? lo : hi];
    if (!extend) anchor = cursor;
  }
  void select_control(const Control& c) {
    focus = c.id;
    if (focus == "name")
      start(Field::Name, c.box, model.draft->name);
    else if (focus.starts_with("pin-")) {
      auto id = NodeId(std::stoul(focus.substr(4)));
      if (auto* n = pin(id)) start(Field::Pin, c.box, n->port_label(), id);
    } else
      stop();
  }
  void traverse(int dir) {
    int n = int(controls.size());
    if (!n) return;
    int i = 0;
    while (i < n && controls[i].id != focus) ++i;
    if (i == n) i = dir == 1 ? -1 : 0;
    for (int k = 0; k < n; ++k) {
      i = (i + n + dir) % n;
      if (controls[i].enabled) {
        select_control(controls[i]);
        break;
      }
    }
  }
  void invoke(std::string id) {
    if (id == "name" || id.starts_with("pin-")) return;
    if (id == "scope" && model.draft && model.draft->other_scope) {
      std::swap(model.draft->graph, *model.draft->other_scope);
      model.draft->all = !model.draft->all;
      first_pin = 0;
    } else if (id == "revision-prev" || id == "revision-next") {
      revision_index += id == "revision-prev" ? -1 : 1;
      first_pin = 0;
    } else if (id == "pins-prev" || id == "pins-next")
      first_pin = std::max(0, first_pin + (id == "pins-prev" ? -1 : 1) * (model.revision ? 2 : 4));
    else if (id.starts_with("shape-") || id.starts_with("color-")) {
      if (auto* n = pin(NodeId(std::stoul(id.substr(6))))) {
        if (id.starts_with("shape-"))
          n->shape = (n->shape + 1) % 3;
        else
          n->color = (n->color + 1) % int(kPortColors.size());
      }
    } else if (id == "save" && model.draft)
      action(id, model.draft->name);
    else if (id == "language")
      action(id, language == Language::Korean ? "en" : "ko");
    else if (id == "softer" || id == "louder")
      action("volume", std::to_string(model.settings.volume + (id == "louder" ? 5 : -5)));
    else
      action(id, "");
  }
  void edit_key(SDL_Keycode key, SDL_Keymod mods) {
    bool ctrl = mods & SDL_KMOD_CTRL, shift = mods & SDL_KMOD_SHIFT;
    if (!composition.empty()) return;
    if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_TAB) {
      if (editing == Field::Search)
        action("search-finish", key == SDLK_TAB ? (shift ? "previous" : "next") : "");
      else if (editing == Field::Constant)
        action(key == SDLK_ESCAPE ? "constant-cancel"
               : key == SDLK_TAB  ? (shift ? "constant-previous" : "constant-next")
                                  : "constant-done",
               value);
      else if (key == SDLK_ESCAPE)
        action("back", "");
      else if (key == SDLK_TAB)
        traverse(shift ? -1 : 1);
      else
        invoke("save");
      return;
    }
    if (ctrl && (key == SDLK_Z || key == SDLK_Y)) {
      restore_text(shift || key == SDLK_Y);
      return;
    }
    if (ctrl && key == SDLK_A) {
      anchor = 0;
      cursor = value.size();
      return;
    }
    if (ctrl && (key == SDLK_C || key == SDLK_X) && cursor != anchor) {
      auto first = std::min(anchor, cursor);
      if (SDL_SetClipboardText(value.substr(first, std::max(anchor, cursor) - first).c_str()) &&
          key == SDLK_X)
        change("");
      return;
    }
    if (ctrl && key == SDLK_V) {
      if (auto* paste = SDL_GetClipboardText()) {
        if (*paste) change(paste);
        SDL_free(paste);
      }
      return;
    }
    auto offsets = boundaries(value);
    auto i = std::lower_bound(offsets.begin(), offsets.end(), cursor);
    size_t prev = i == offsets.begin() ? 0 : *(i - 1);
    size_t next = i + 1 == offsets.end() ? value.size() : *(i + 1);
    if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
      change("", key == SDLK_DELETE ? next : prev);
    } else if (key == SDLK_HOME || key == SDLK_END || key == SDLK_LEFT || key == SDLK_RIGHT) {
      if (key == SDLK_HOME)
        cursor = 0;
      else if (key == SDLK_END)
        cursor = value.size();
      else if (!shift && cursor != anchor)
        cursor = key == SDLK_LEFT ? std::min(anchor, cursor) : std::max(anchor, cursor);
      else
        cursor = key == SDLK_LEFT ? prev : next;
      if (!shift) anchor = cursor;
    }
  }
  void draw_field(Draw& d, int width, int height) {
    auto r = field_box;
    if (r.w <= 0 || r.h <= 0) return;
    auto font = field_font();
    float scale = field_scale;
    auto measure = [&](const std::string& s) { return d.text_width(s, font) * scale; };
    size_t lo = std::min(cursor, anchor), hi = std::max(cursor, anchor);
    auto shown = value;
    if (!composition.empty()) shown.replace(lo, hi - lo, composition);
    float caret = measure(shown.substr(0, composition.empty() ? cursor : lo + composition.size()));
    text_left = r.x + 8 - std::max(0.f, caret - r.w + 18);
    float left = text_left;
    float mid = r.y + r.h / 2;
    d.round_rect(r.x, r.y, r.w, r.h, 5, kPaper);
    d.frame(r.x, r.y, r.w, r.h, 1.5f, kTeal, 5);
    d.clip({r.x + 4, r.y + 2}, {r.x + r.w - 4, r.y + r.h - 2});
    if (lo != hi && composition.empty())
      d.rect(left + measure(value.substr(0, lo)), r.y + 3, measure(value.substr(lo, hi - lo)), r.h - 6,
             {.75f, .88f, .85f});
    d.text(shown, left, mid - d.ascent(font) * scale + 5 * scale, font, kInk, scale);
    if (!composition.empty())
      d.rect(left + caret - measure(composition), r.y + r.h - 5, measure(composition), 1, kTeal);
    if (!((SDL_GetTicks() / 500) % 2)) d.rect(left + caret, r.y + 5, 1, r.h - 10, kTeal);
    d.clip({0, 0}, {float(width), float(height)});
    if (window) {
      int w, h;
      SDL_GetWindowSize(window, &w, &h);
      auto z = display_scale(window, w, h);
      SDL_Rect area{int(r.x * z), int(r.y * z), int(r.w * z), int(r.h * z)};
      SDL_SetTextInputArea(window, &area, int((left + caret - r.x) * z));
    }
  }
  void draw_panel(Draw& d, int width, int height);

 public:
  WindowsPlatform(SDL_Window* w, Action callback) : window(w), action(std::move(callback)), accessible(w) {}
  ~WindowsPlatform() override { stop(); }
  void set_language(Language lang) override { language = lang; }
  void panel(const PanelModel& m) override {
    bool switched = model.page != m.page;
    model = m;
    language = m.settings.language;
    if (switched) {
      stop();
      focus = m.page == Page::Settings  ? "display"
              : m.page == Page::Sound   ? "sound"
              : m.page == Page::Display ? "grid"
              : m.page == Page::Puzzles ? "map"
                                        : "back";
      pressed.clear();
      controls.clear();
      first_pin = revision_index = 0;
      if (m.draft) {
        focus = "name";
        start(Field::Name, {}, m.draft->name);
      }
    }
    if (m.invalid_field && m.draft) {
      if (!*m.invalid_field) {
        focus = "name";
        start(Field::Name, {}, m.draft->name);
      } else if (auto* n = pin(*m.invalid_field)) {
        focus = "pin-" + std::to_string(n->id);
        int index = 0;
        for (const auto& other : m.draft->graph.nodes) {
          if (&other == n) break;
          if (other.kind == n->kind) ++index;
        }
        first_pin = index / 4 * 4;
        start(Field::Pin, {}, n->port_label(), n->id);
      }
    }
  }
  void field(Box b, const std::string& s, float scale) override { start(Field::Constant, b, s, 0, scale); }
  void move_field(Box b, float scale) override {
    field_box = b;
    field_scale = scale;
  }
  void blur_field() override {
    if (editing == Field::Constant) action("constant-done", value);
  }
  void search_field(Box b, const std::string& s, bool begin) override {
    if (begin)
      start(Field::Search, b, s);
    else if (editing == Field::Search)
      field_box = b;
  }
  void end_search() override {
    if (editing == Field::Search) stop();
  }
  void dismiss() override {
    stop();
    model = {};
    controls.clear();
    focus.clear();
    pressed.clear();
  }
  bool reduce_motion() override {
    BOOL enabled = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) && !enabled;
  }
  void accessibility(const std::vector<Control>& items) override { board = items; }
  bool copy_selection(const Graph& g, const std::string& source) override {
    auto data = encode_selection(g, source);
    auto format = selection_format();
    if (!format || data.size() >= max_clipboard) return false;
    Clipboard board(hwnd());
    if (!board.open) return false;
    auto buffer = GlobalAlloc(GMEM_MOVEABLE, data.size() + 1);
    if (!buffer) return false;
    if (auto* p = GlobalLock(buffer)) {
      std::memcpy(p, data.c_str(), data.size() + 1);
      GlobalUnlock(buffer);
      if (EmptyClipboard() && SetClipboardData(format, buffer)) return true;
    }
    GlobalFree(buffer);
    return false;
  }
  std::optional<CopiedSelection> paste_selection() override {
    Clipboard board(hwnd());
    if (!board.open) return {};
    auto buffer = GetClipboardData(selection_format());
    auto size = buffer ? GlobalSize(buffer) : 0;
    if (!size || size > max_clipboard) return {};
    auto* data = static_cast<const char*>(GlobalLock(buffer));
    if (!data) return {};
    std::string text(data, strnlen(data, size));
    GlobalUnlock(buffer);
    return decode_selection(text);
  }
  void export_png(const std::string& source) override {
    wchar_t file[32768] = L"The Thinking Circuit.png";
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof dialog;
    dialog.hwndOwner = hwnd();
    dialog.lpstrFilter = L"PNG (*.png)\0*.png\0";
    dialog.lpstrDefExt = L"png";
    dialog.lpstrFile = file;
    dialog.nMaxFile = std::size(file);
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&dialog)) {
      action(CommDlgExtendedError() ? "capture-failed" : "capture-cancelled", "");
      return;
    }
    std::error_code error;
    std::filesystem::copy_file(native_path(source), file, std::filesystem::copy_options::overwrite_existing,
                               error);
    action(error ? "capture-failed" : "capture-saved", "");
  }
  bool handle(const SDL_Event& event, Draw& draw) override {
    const bool modal = model.page != Page::None;
    if (auto request = accessible.take(event); !request.empty()) {
      if (!composition.empty()) return true;
      if (!modal) {
        if (editing == Field::None) action("accessible", request);
      } else {
        for (const auto& c : controls) {
          if (c.enabled && c.id == request) {
            keyboard = true;
            select_control(c);
            invoke(request);
            break;
          }
        }
      }
      return true;
    }
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
      pressed.clear();
      selecting = false;
      composition.clear();
    }
    // SDL_StopTextInput cancels the Win32 IME's preedit. Keep focus on the field
    // until the IME commits or cancels it, including when the user clicks Save.
    if (!composition.empty() &&
        (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP))
      return true;
    if (editing != Field::None) {
      if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT &&
          field_box.has({event.button.x, event.button.y})) {
        selecting = true;
        if (event.button.clicks > 1) {
          anchor = 0;
          cursor = value.size();
          selecting = false;
        } else {
          pointer_caret(draw, event.button.x, SDL_GetModState() & SDL_KMOD_SHIFT);
        }
        return true;
      }
      if (selecting && event.type == SDL_EVENT_MOUSE_MOTION) {
        pointer_caret(draw, event.motion.x, true);
        return true;
      }
      if (selecting && event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT) {
        selecting = false;
        return true;
      }
    }
    if (event.type == SDL_EVENT_TEXT_EDITING && editing != Field::None) {
      composition = event.edit.text ? event.edit.text : "";
      if (!composition.empty()) {
        pressed.clear();
        selecting = false;
      }
      return true;
    }
    if (event.type == SDL_EVENT_TEXT_INPUT && editing != Field::None) {
      if (event.text.text) change(event.text.text);
      return true;
    }
    if (event.type == SDL_EVENT_KEY_DOWN) {
      auto key = event.key.key;
      auto mods = event.key.mod;
      keyboard = true;
      if (editing != Field::None) {
        edit_key(key, mods);
        return true;
      }
      if (!modal) return false;
      if (model.page == Page::Sound && (key == SDLK_LEFT || key == SDLK_RIGHT))
        invoke(key == SDLK_LEFT ? "softer" : "louder");
      else if (key == SDLK_ESCAPE)
        action("back", "");
      else if (key == SDLK_TAB || key == SDLK_UP || key == SDLK_DOWN)
        traverse(key == SDLK_UP || (mods & SDL_KMOD_SHIFT) ? -1 : 1);
      else if ((key == SDLK_RETURN || key == SDLK_SPACE || key == SDLK_KP_ENTER) && !event.key.repeat &&
               !focus.empty())
        for (const auto& c : controls)
          if (c.id == focus && c.enabled) {
            invoke(focus);
            break;
          }
      return true;
    }
    if (!modal) return false;
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
      mouse = {event.motion.x, event.motion.y};
      keyboard = false;
      return true;
    }
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
      if (event.button.button != SDL_BUTTON_LEFT) return true;
      mouse = {event.button.x, event.button.y};
      keyboard = false;
      auto old = std::exchange(pressed, {});
      for (auto& c : controls) {
        if (!c.enabled || !c.box.has(mouse)) continue;
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
          pressed = c.id;
          select_control(c);
        } else if (old == c.id)
          invoke(old);
        break;
      }
      return true;
    }
    return event.type == SDL_EVENT_MOUSE_WHEEL || event.type == SDL_EVENT_PINCH_UPDATE;
  }
  void overlay(Draw& d, int width, int height, const std::string& board_focus) override {
    d.transform(0, 0, 1);
    if (model.page != Page::None) draw_panel(d, width, height);
    if (editing != Field::None) draw_field(d, width, height);
    bool modal = model.page != Page::None;
    accessible.update(modal ? controls : board, modal ? focus : board_focus, language, width, height);
  }
};

void WindowsPlatform::draw_panel(Draw& d, int width, int height) {
  controls.clear();
  const Page page = model.page;
  const auto& settings = model.settings;
  bool config = page >= Page::Settings && page <= Page::Controls;
  float w = model.draft              ? 800
            : page == Page::Puzzles  ? 860
            : page == Page::Revision ? 800
            : config                 ? 488
                                     : 520;
  float h = model.draft              ? 546
            : page == Page::Puzzles  ? 570
            : page == Page::Revision ? 546
            : config                 ? 446
                                     : 254;
  float x = std::round((width - w) / 2), y = std::round((height - h) / 2);
  const Color border{.81f, .81f, .76f}, hover{.89f, .93f, .89f};
  if (page != Page::Settings) {
    d.round_rect(x + 1, y + 5, w, h, 16, {.16f, .16f, .14f, .09f});
    d.round_rect(x, y, w, h, 16, kPaper);
    d.frame(x, y, w, h, 1, border, 16);
  }
  auto label = [&](std::string s, float l, float top, float span, Font f = Font::Body, Color ink = kInk) {
    auto text = d.fitted_text(s, f, span);
    d.centered(text, {x + l + d.text_width(text, f) / 2, y + top}, f, ink);
  };
  auto button = [&](std::string id, std::string text, float l, float top, float bw, float bh,
                    bool primary = false, bool enabled = true) {
    Box r{x + l, y + top, bw, bh};
    controls.push_back({r, id, text, enabled});
    bool over = enabled && (keyboard ? focus == id : r.has(mouse));
    bool active = enabled && (primary || pressed == id);
    bool input = focus == id && (editing == Field::Name || editing == Field::Pin);
    if (input) {
      field_box = r;
      return;
    }
    d.round_rect(r.x, r.y, r.w, r.h, 7, active ? (over ? kTeal : kInk) : over ? hover : kPaper);
    d.frame(r.x, r.y, r.w, r.h, 1, active ? kInk : over ? kTeal : border, 7);
    if (over && keyboard) d.frame(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 1.5f, kTeal, 9);
    d.centered(d.fitted_text(text, Font::Body, bw - 12), r.center(), Font::Body,
               !enabled ? kMute
               : active ? kPaper
                        : kInk);
  };
  auto heading = [&](std::string title) {
    label(title, 26, 35, w - 110, Font::Title);
    d.rect(x + 24, y + 66, w - 48, 1, border);
  };
  auto footer = [&](std::string submit, std::string title, bool enabled = true) {
    button("back", tr("Cancel", "취소"), w - 248, h - 62, 92, 38);
    button(submit, title, w - 146, h - 62, 120, 38, true, enabled);
  };
  if (config) {
    auto row = [&](std::string id, std::string text, int i) {
      button(id, text, 26, 86 + i * 63, w - 52, 53);
    };
    auto state = [&](bool on) { return on ? tr("On", "켜짐") : tr("Off", "꺼짐"); };
    if (page == Page::Settings) {
      // Preserve the four-bit title mark and the miniature previews from the Mac settings screen.
      for (int i = 0; i < 4; ++i) {
        Pt p{x + 7 + (i % 2) * 14, y + 26 + (i / 2) * 14};
        if (i == 1 || i == 2)
          d.disc(p.x, p.y, 5.5f, kVermilion);
        else
          d.ring(p.x, p.y, 5, 2, kInk);
      }
      label(tr("Settings", "설정"), 40, 33, 300, Font::Title);
      auto item = [&](int i, std::string id, std::string title, std::string symbol) {
        float top = 74 + i * 69;
        Box r{x, y + top, w, 60};
        controls.push_back({r, id, title});
        bool hot = keyboard ? focus == id : r.has(mouse);
        d.round_rect(r.x, r.y, w, r.h, 5, pressed == id ? hover : Color{kPaper.r, kPaper.g, kPaper.b, .78f});
        d.frame(r.x, r.y, w, r.h, hot ? 1.6f : 1.f, hot ? kTeal : border, 5);
        float cy = r.center().y;
        d.image("sf:" + symbol, x + 20, cy - 8, 16, 16, kInk);
        label(title, 56, top + 30, 216, Font::Goal);
        d.image(i == 3 ? "sf:arrow.left.arrow.right" : "sf:chevron.right", x + w - 30, cy - 6, 12, 12, kInk);
        float cx = x + w - 98;
        if (i == 0) {
          if (settings.grid)
            for (int a = -4; a <= 4; ++a)
              for (int b = -2; b <= 2; ++b) d.disc(cx + 8 * a, cy + 7 * b, 1, border);
          d.round_rect(cx - 14, cy - 2, 28, 4, 1, kInk);
        } else if (i == 1) {
          for (int j = 0; j < 9; ++j) {
            float level = 4 + j * .9f;
            d.round_rect(cx - 25 + j * 6, cy - level, 3, 2 * level, 1,
                         settings.sound && settings.volume > j * 11 ? kTeal : border);
          }
        } else if (i == 2) {
          d.frame(cx - 42, cy - 12, 37, 24, 1, border, 4);
          d.frame(cx, cy - 12, 42, 24, 1, border, 4);
          d.centered("Ctrl", {cx - 23, cy}, Font::Small, kMute);
          d.centered("Shift", {cx + 21, cy}, Font::Small, kMute);
        } else
          d.centered(tr("한국어로 전환", "Switch to English"), {cx - 12, cy}, Font::Body, kTeal);
      };
      item(0, "display", tr("Display", "화면"), "viewfinder");
      item(1, "sound-page", tr("Sound", "소리"), "waveform.path");
      item(2, "controls", tr("Controls", "조작법"), "cursor");
      item(3, "language", tr("Language   ·   English", "언어   ·   한국어"), "globe");
      d.rect(x, y + h - 77, w, 1, border);
      if (model.can_go_home) button("lobby", tr("Main menu", "시작 화면"), w - 158, h - 62, 132, 38);
    } else if (page == Page::Display) {
      heading(tr("Display", "화면"));
      row("grid", tr("Dot grid   ·   ", "점 격자   ·   ") + state(settings.grid), 0);
      row("motion", tr("Reduce motion   ·   ", "모션 줄이기   ·   ") + state(settings.reduced), 1);
      button("defaults", tr("Reset defaults", "기본값 복원"), w - 158, h - 62, 132, 38);
    } else if (page == Page::Sound) {
      heading(tr("Sound", "소리"));
      row("sound", tr("Sound effects   ·   ", "효과음   ·   ") + state(settings.sound), 0);
      button("softer", "−", 26, 156, 60, 42, false, settings.volume > 0);
      button("louder", "+", w - 86, 156, 60, 42, false, settings.volume < 100);
      d.centered(tr("Volume   ", "음량   ") + std::to_string(settings.volume) + "%", {x + w / 2, y + 177},
                 Font::Goal, kInk);
      row("sample", tr("Test sound", "소리 듣기"), 2);
      button("defaults", tr("Reset defaults", "기본값 복원"), w - 158, h - 62, 132, 38);
    } else {
      heading(tr("Controls", "조작법"));
      int i = 0;
      auto help = [&](std::string key, std::string desc) {
        label(key, 28, 95 + i * 32, 170, Font::Mono, kTeal);
        label(desc, 210, 95 + i * 32, 254);
        ++i;
      };
      help(tr("Drag  ○ → □", "끌기  ○ → □"), tr("Connect pins", "단자 연결"));
      help("Shift", tr("Horizontal or vertical wire", "가로·세로 배선"));
      help("Space", tr("Check every input", "전체 입력 검사"));
      help("Ctrl+Z  /  Ctrl+Y", tr("Undo / redo", "실행 취소 / 다시 실행"));
      help("Ctrl + C / X / V", tr("Copy / cut / paste", "복사 / 잘라내기 / 붙여넣기"));
      help("Ctrl + G / Ctrl + F", tr("Save circuit / search", "회로 보관 / 검색"));
      help(tr("Ctrl + Wheel", "Ctrl + 휠"), tr("Zoom at pointer", "포인터 중심 확대·축소"));
      help("F / Esc", tr("Fit board / cancel", "화면 맞춤 / 취소"));
    }
    button("back", page == Page::Settings ? tr("Return", "돌아가기") : tr("Back", "뒤로"), 26, h - 62, 120,
           38, true);
    button("close", "×", w - 58, 18, 32, 32);
  } else if (page == Page::Puzzles) {
    const auto& session = *model.campaign;
    heading(tr("Stages & drafts", "문제와 작업본"));
    button("map", tr("Map", "과제 지도"), 234, 16, 106, 38);
    label(session.tutorial_complete() ? tr("Tutorial complete", "튜토리얼 완료") : tr("Tutorial", "튜토리얼"),
          26, 87, 300, Font::Small, kTeal);
    label(tr("Optional practice", "선택 연습"), 26, 340, 300, Font::Small, kTeal);
    int i = 0, active = session.last_slot(session.puzzle.id);
    std::string hint;
    for (auto& p : campaign()) {
      float top = i < 5 ? 103 + 44 * i : 358 + (i - 5) * 44;
      ++i;
      auto reason = session.lock_reason(p, model.can_reuse);
      bool open = reason.empty(), current = !session.books.empty() && session.puzzle.id == p.id;
      button("open-" + p.id,
             p.id + "    " + p.title(language) +
                 (session.cleared(p.id) ? "   ✓"
                  : open                ? ""
                                        : tr("   Locked", "   잠김")),
             26, top, 254, 37, false, open);
      if (!open && controls.back().box.has(mouse)) hint = reason;
      for (int j = 0; j < kSlots; ++j) {
        auto* board = session.workspace(p.id, j);
        auto status = !board            ? tr("Empty", "비어 있음")
                      : board->passed() ? tr("Passed", "통과")
                                        : tr("In progress", "작업 중");
        button("slot-" + p.id + "-" + char('A' + j), char('A' + j) + std::string("    ") + status,
               290 + 184 * j, top, 176, 37, current && active == j,
               open && (board || !p.sorters || model.can_reuse));
      }
    }
    label(hint, 26, h - 102, w - 52, Font::Body, kMute);
    if (!session.books.empty()) {
      button("restart", tr("Restart ", "다시 시작 ") + char('A' + active), 26, h - 62, 110, 38, false,
             !session.puzzle.sorters || model.can_reuse);
      float slot_x = 145;
      for (int j = 0; j < kSlots; ++j)
        if (!session.workspace(session.puzzle.id, j)) {
          button(std::string("copy-to-") + char('A' + j), tr("Copy → ", "복제 → ") + char('A' + j), slot_x,
                 h - 62, 100, 38);
          slot_x += 108;
        }
      if (session.empty_slot("2-2") >= 0 && session.completed("2-1"))
        button("extend", tr("Build Sort Two", "두 칸 정렬기 이어 만들기"), slot_x, h - 62, 186, 38);
      button("lobby", tr("Main menu", "시작 화면"), w - 262, h - 62, 122, 38);
    }
    button("close", tr("Close", "닫기"), w - 130, h - 62, 104, 38, true);
  } else if (model.draft) {
    auto& draft = *model.draft;
    heading(page == Page::Name ? tr("Save circuit", "회로 보관") : tr("Edit circuit", "회로 수정"));
    if (draft.other_scope)
      button("scope",
             draft.all ? tr("Use selection", "선택한 부분만") : tr("Use whole circuit", "전체 회로 사용"),
             w - 198, 16, 172, 38);
    label(tr("Inputs", "입력"), 28, 108, 160, Font::Goal);
    label(tr("Outputs", "출력"), w - 243, 108, 160, Font::Goal);
    label(tr("Circuit name", "회로 이름"), 285, 108, 200, Font::Goal);
    button("name", draft.name, 282, 138, 236, 42);
    d.image("chip", x + 275, y + 182, 250, 192, {1, 1, 1, 1});
    d.chip_engraving(draft.graph, x + 301, y + 232, 198, 92, false, 1);
    d.centered(d.fitted_text(draft.name, Font::Goal, 156), {x + 400, y + 278}, Font::Goal, kPaper);
    int in = 0, out = 0;
    for (auto& n : draft.graph.nodes) {
      if (n.kind != Kind::Input && n.kind != Kind::Output) continue;
      int index = (n.kind == Kind::Input ? in++ : out++) - first_pin;
      if (index < 0 || index >= 4) continue;
      float left = n.kind == Kind::Input ? 26 : w - 244, top = 138 + index * 59;
      auto id = std::to_string(n.id);
      button("pin-" + id, n.port_label(), left, top, 134, 42);
      button("shape-" + id, "", left + 140, top, 36, 42);
      controls.back().label = n.port_label() + tr(" pin shape", " 단자 모양");
      draw_public_pin(d, {x + left + 158, y + top + 21}, n, 1);
      button("color-" + id, "", left + 182, top, 36, 42);
      controls.back().label = n.port_label() + tr(" pin color", " 단자 색");
      auto rgb = kPortColors.at(std::clamp(n.color, 0, int(kPortColors.size()) - 1));
      d.disc(x + left + 200, y + top + 21, 7,
             {(rgb >> 16) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f});
    }
    if (first_pin > 0) button("pins-prev", "←", 26, 382, 42, 34);
    if (std::max(in, out) > first_pin + 4) button("pins-next", "→", 76, 382, 42, 34);
    if (page == Page::Name)
      button("fold-toggle",
             draft.fold_after ? tr("✓  Fold after saving", "✓  보관 후 접기")
                              : tr("Fold after saving", "보관 후 접기"),
             282, 378, 236, 38, draft.fold_after);
    label(tr("Edit each pin label, shape and color.", "각 단자의 이름, 모양과 색을 바꿀 수 있어요."), 26,
          h - 41, 450, Font::Small, kMute);
    footer("save", tr("Save", "저장"));
  } else if (page == Page::Revision) {
    const auto& review = *model.revision;
    const int count = int(review.selected.size());
    revision_index = std::clamp(revision_index, 0, count - 1);
    auto id = *std::next(review.selected.begin(), revision_index);
    auto& before = *review.before.find(id);
    auto& after = review.definitions.at(before.definition);
    heading(tr("Apply revision", "새 수정본 적용"));
    label(tr("Part #", "배치본 #") + std::to_string(id), 270, 35, 240, Font::Body, kTeal);
    if (count > 1) {
      button("revision-prev", "←", w - 220, 17, 44, 36, false, revision_index > 0);
      d.centered(std::to_string(revision_index + 1) + " / " + std::to_string(count), {x + w - 122, y + 35},
                 Font::Body, kInk);
      button("revision-next", "→", w - 68, 17, 44, 36, false, revision_index + 1 < count);
    }
    int pins = 0;
    auto preview = [&](const Graph& graph, float center, std::string name, std::string title, bool valid) {
      d.centered(title, {x + center, y + 94}, Font::Goal, kInk);
      if (!valid) {
        d.centered(tr("Preview unavailable", "미리 볼 수 없어요"), {x + center, y + 175}, Font::Body, kRed);
        return;
      }
      d.image("chip", x + center - 95, y + 100, 190, 146, {1, 1, 1, 1});
      d.chip_engraving(graph, x + center - 75, y + 138, 150, 70, false, 1);
      d.centered(d.fitted_text(name, Font::Body, 125), {x + center, y + 173}, Font::Body, kPaper);
      // Keep labels legible even when a selected circuit has many public ports.
      for (auto kind : {Kind::Input, Kind::Output}) {
        bool in = kind == Kind::Input;
        auto column = center + (in ? -165 : 13);
        label(in ? tr("Inputs", "입력") : tr("Outputs", "출력"), column, 252, 156, Font::Small, kTeal);
        int n = 0;
        for (auto& node : graph.nodes) {
          if (node.kind != kind) continue;
          int row = n++ - first_pin;
          if (row < 0 || row >= 2) continue;
          label(std::to_string(n) + "   " + node.port_label(), column, 276 + 21 * row, 166, Font::Small);
        }
        pins = std::max(pins, n);
      }
    };
    preview(*before.circuit, 202, before.name,
            tr("Current  ·  r", "현재  ·  r") + std::to_string(before.revision), true);
    auto issue = review.issues.find(id);
    preview(after.graph, w - 202, after.name,
            tr("Revision  ·  r", "수정본  ·  r") + std::to_string(after.revision),
            issue == review.issues.end() || issue->second != RevisionIssue::InvalidDefinition);
    d.centered("→", {x + w / 2, y + 173}, Font::Title, kTeal);
    if (pins > 2) {
      button("pins-prev", "←", 296, 315, 42, 32, false, first_pin > 0);
      d.centered(tr("Pins ", "단자 ") + std::to_string(first_pin + 1) + "–" +
                     std::to_string(std::min(first_pin + 2, pins)) + " / " + std::to_string(pins),
                 {x + w / 2, y + 331}, Font::Small, kInk);
      button("pins-next", "→", 462, 315, 42, 32, false, first_pin + 2 < pins);
    }
    d.rect(x + 24, y + 357, w - 48, 1, border);
    label(review.cost, 26, 384, w - 52, Font::Goal);
    label(review.parts, 26, 409, w - 52, Font::Small);
    label(review.error, 26, 434, w - 52, Font::Body, kRed);
    footer("confirm-revision", tr("Apply ", "적용 ") + std::to_string(count),
           review.candidate && review.error.empty());
  } else {
    bool remove = page == Page::Delete, restart = page == Page::Restart;
    heading(remove    ? tr("Delete circuit?", "회로를 삭제할까요?")
            : restart ? tr("Restart this draft?", "이 작업본을 다시 시작할까요?")
                      : tr("Discard changes?", "수정 내용을 버릴까요?"));
    label(remove    ? model.name
          : restart ? tr("This draft will be cleared.", "현재 작업본이 지워집니다.")
                    : tr("Unsaved changes will be lost.", "저장하지 않은 수정 내용이 사라집니다."),
          26, 109, w - 52);
    footer(remove    ? "delete"
           : restart ? "confirm-restart"
                     : "discard-definition",
           remove    ? tr("Delete", "삭제")
           : restart ? tr("Restart", "다시 시작")
                     : tr("Discard", "버리기"));
  }
  if (!model.error.empty()) label(model.error, 26, h - 88, w - 52, Font::Body, kRed);
}
}  // namespace

Platform* Platform::create(SDL_Window* window, Action action) {
  return new WindowsPlatform(window, std::move(action));
}
}  // namespace nnc
