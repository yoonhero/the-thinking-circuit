#ifdef _WIN32
#include <objbase.h>
#else
#import "platform_cocoa.hpp"
#endif
#include "editor.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
#ifndef _WIN32
NSString* const type = @"org.nncomplete.circuit-selection";
#endif
Graph copy_group(const Editor& e) {
  Graph result;
  const auto& g = e.s.history.now();
  for (const auto& n : g.nodes)
    if (n.kind != Kind::Input && n.kind != Kind::Output &&
        (e.selection.contains(n.id) || (e.selection.empty() && n.id == e.node_id)))
      result.nodes.push_back(n);
  for (const auto& wire : g.edges)
    if (result.find(wire.from.node) && result.find(wire.to.node))
      result.edges.push_back(wire);
  result.next_node = g.next_node;
  result.next_edge = g.next_edge;
  return result;
}
bool contains_binding(const Graph& graph) {
  return std::any_of(graph.nodes.begin(), graph.nodes.end(), [](const Node& n) {
    return n.definition || (n.circuit && contains_binding(*n.circuit));
  });
}
void resolve_clipboard_bindings(Graph& graph, const Session& dest, bool same_library) {
  for (auto& node : graph.nodes) {
    if (!node.circuit)
      continue;
    if (node.definition) {
      const bool known =
          same_library && std::any_of(dest.library.begin(), dest.library.end(), [&](const Saved& def) {
            return def.id == node.definition && node.revision > 0 && node.revision <= def.revision;
          });
      if (!known)
        node.definition = node.revision = 0;
    }
    if (contains_binding(*node.circuit)) {
      auto nested = std::make_shared<Graph>(*node.circuit);
      resolve_clipboard_bindings(*nested, dest, same_library);
      node.circuit = std::move(nested);
    }
  }
}
Pt center(const Graph& g) {
  double x = 0, y = 0;
  for (const auto& n : g.nodes) {
    x += n.x;
    y += n.y;
  }
  return {float(x / g.nodes.size()), float(y / g.nodes.size())};
}
}  // namespace
#ifndef _WIN32
bool write_selection(NSPasteboard* board, const Graph& g, const std::string& source) {
  auto data = encode_selection(g, source);
  NSPasteboardItem* item = [NSPasteboardItem new];
  if (![item setData:[NSData dataWithBytes:data.data() length:data.size()] forType:type])
    return false;
  [board clearContents];
  return [board writeObjects:@[ item ]];
}
std::optional<CopiedSelection> read_selection(NSPasteboard* board) {
  NSData* bytes = [board dataForType:type];
  if (!bytes.length)
    return {};
  return decode_selection(std::string(static_cast<const char*>(bytes.bytes), bytes.length));
}
#endif
bool Editor::clipboard_key(SDL_Keycode k, SDL_Keymod mod) {
  if (paste) {
    if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE || k == SDLK_DELETE ||
        (k == SDLK_Z && mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)))
      cancel();
    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
      commit_paste();
    else if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN) {
      float distance = (mod & SDL_KMOD_SHIFT) ? 10 : 1;
      paste->at.x += (k == SDLK_RIGHT ? distance : k == SDLK_LEFT ? -distance : 0);
      paste->at.y += (k == SDLK_DOWN ? distance : k == SDLK_UP ? -distance : 0);
      paste->at = fit_preview(paste->at);
    }
    return true;
  }
  if (!(mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) || (k != SDLK_C && k != SDLK_V && k != SDLK_D && k != SDLK_X))
    return false;
  if (draft || armed || gesture != Gesture::None || !s.folded.empty())
    return true;
  Graph fragment;
  if (k == SDLK_V) {
    auto stored = platform ? platform->paste_selection() : std::nullopt;
    if (!stored) {
      say(s.text("No circuit to paste", "붙여넣을 회로가 없어요"));
      return true;
    }
    fragment = std::move(stored->graph);
    resolve_clipboard_bindings(fragment, s, !s.library_id.empty() && stored->source == s.library_id);
  } else {
    fragment = copy_group(*this);
    if (fragment.nodes.empty())
      return true;
    if (k == SDLK_C || k == SDLK_X) {
      if (s.library_id.empty() && contains_binding(fragment)) {
        // Both the puzzle and its internal definition editor share a single library.
        auto& owner = definition_edit ? definition_edit->puzzle : s;
#ifdef _WIN32
        GUID id{};
        if (FAILED(CoCreateGuid(&id))) {
          say(s.text("Couldn't create a library ID", "보관함 ID를 만들 수 없어요"));
          return true;
        }
        wchar_t uuid[39];
        StringFromGUID2(id, uuid, 39);
        owner.library_id.assign(uuid + 1, uuid + 37);
#else
        owner.library_id = NSUUID.UUID.UUIDString.UTF8String;
#endif
        std::string error;
        if (workspace_writable && !write_session(directory, owner, false, error)) {
          owner.library_id.clear();
          say(s.text("Couldn't save the library · ", "보관함 정보를 저장할 수 없어요 · ") + error);
          return true;
        }
        s.library_id = owner.library_id;
      }
      if (!platform || !platform->copy_selection(fragment, s.library_id)) {
        say(s.text("Couldn't copy the circuit", "회로를 복사할 수 없어요"));
        return true;
      }
      if (k == SDLK_X) {
        Graph g = s.history.now();
        for (const auto& n : fragment.nodes)
          g = std::move(remove_node(g, n.id).graph);
        apply(std::move(g));
        reset_selection();
        if (notice.empty()) say(s.text("Cut", "잘라냈어요"), true);
      } else
        say(s.text("Circuit copied", "회로를 복사했어요"));
      return true;
    }
  }
  if (!can_restore) notice.clear();
  Pt origin = center(fragment);
  paste = PastePreview{std::move(fragment), origin, {origin.x + 24, origin.y + 24}};
  position_paste();
  saved_at = 0;
  pick();
  return true;
}
void Editor::position_paste() {
  // Only choose a free spot on entry. Later moves always follow the player.
  Box b = preview_bounds(paste->at);
  float bottom = dock_box(true).y - 12;
  auto available = [&](Box box) {
    return box.x >= 12 && box.x + box.w <= w - 12 && box.y >= kHeaderHeight + 12 && box.y + box.h <= bottom &&
           std::none_of(graph().nodes.begin(), graph().nodes.end(),
                        [&](const Node& n) { return box.overlaps(node_bounds(n)); });
  };
  if (available(b)) return;
  float dx = 10 * std::ceil((b.w + 28) / (10 * s.camera.z));
  float dy = 10 * std::ceil((b.h + 28) / (10 * s.camera.z));
  for (Pt offset : {Pt{dx, 0}, Pt{0, dy}, Pt{-dx, 0}, Pt{0, -dy}}) {
    Pt at{paste->origin.x + offset.x, paste->origin.y + offset.y};
    if (available(preview_bounds(at))) {
      paste->at = at;
      return;
    }
  }
  paste->at = fit_preview(paste->at);
}
std::string Editor::paste_shortfall() const {
  if (!paste || definition_edit)
    return {};
  Graph trial = s.history.now();
  trial.nodes.insert(trial.nodes.end(), paste->fragment.nodes.begin(), paste->fragment.nodes.end());
  if (auto error = stock_error(s.puzzle, trial, s.settings.language); !error.empty()) return error;
  const auto used = part_counts(s.history.now());
  for (auto [k, n] : part_counts(paste->fragment)) {
    auto limit = s.puzzle.part_limit.find(k);
    int over =
        n + (used.contains(k) ? used.at(k) : 0) - (limit == s.puzzle.part_limit.end() ? 0 : limit->second);
    if (over > 0)
      return std::string(part_name(k, s.settings.language)) + s.text(" · ", " ") + std::to_string(over) + s.text(" over limit", "개 부족");
  }
  int over = wire_cost(s.history.now()) + wire_cost(paste->fragment) - s.puzzle.max_edges;
  if (over > 0)
    return s.text("Wires · ", "선 ") + std::to_string(over) + s.text(" over limit", "개 부족");
  return {};
}
void Editor::commit_paste() {
  if (!paste)
    return;
  setup_controls();
  if (!placement_area(screen(paste->at)))
    return;
  if (auto missing = paste_shortfall(); !missing.empty()) {
    say(missing);
    return;
  }
  Graph out = s.history.now();
  const Pt delta{paste->at.x - paste->origin.x, paste->at.y - paste->origin.y};
  std::map<NodeId, NodeId> remap;
  std::set<NodeId> added;
  for (auto n : paste->fragment.nodes) {
    auto id = out.next_node++;
    remap[n.id] = id;
    n.id = id;
    n.x += delta.x;
    n.y += delta.y;
    added.insert(id);
    out.nodes.push_back(std::move(n));
  }
  for (auto edge : paste->fragment.edges) {
    edge.id = out.next_edge++;
    edge.from.node = remap.at(edge.from.node);
    edge.to.node = remap.at(edge.to.node);
    for (auto& b : edge.bends) {
      b.x += delta.x;
      b.y += delta.y;
    }
    out.edges.push_back(std::move(edge));
  }
  const auto now = SDL_GetTicksNS();
  paste.reset();
  s.drawer = false;
  apply(std::move(out));
  reset_selection();
  selection = std::move(added);
  for (auto id : selection) piece_motion[id] = {now, PieceMotion::Land, {.shadow = 1, .opacity = .92f}};
  board_node = node_id = *selection.begin();
  board_slot = -1;
  if (keyboard_focus)
    focus = "board";
  sound("place");
}
void Editor::draw_paste(Draw& d) const {
  if (!paste)
    return;
  Pt delta{paste->at.x - paste->origin.x, paste->at.y - paste->origin.y};
  for (const auto& e : paste->fragment.edges) {
    auto points = path(paste->fragment, e).points;
    for (auto& p : points) {
      p.x += delta.x;
      p.y += delta.y;
    }
    d.cable(points, kCableWidth, {kCableInk.r, kCableInk.g, kCableInk.b, .68f});
  }
  for (const auto& n : paste->fragment.nodes) {
    auto at = anchor(n);
    at.x += delta.x;
    at.y += delta.y;
    draw_gate_shadow(d, n, at, false, s.camera.z, 1);
    draw_gate(d, n, at, 1, false, .92f, GateView::Ghost);
  }
}
}  // namespace nnc

#ifndef _WIN32
#import "edit_menu.hpp"
@implementation NNCEditMenu {
  __weak NSWindow* _window;
  __weak NSMenu* _bar;
  NSMenuItem* _entry;
  void (^_invoke)(NSString*);
}
- (instancetype)initWithWindow:(NSWindow*)window menuBar:(NSMenu*)bar invoke:(void (^)(NSString*))invoke {
  if ((self = [super init])) {
    _window = window;
    _bar = bar;
    _invoke = [invoke copy];
    _entry = [[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
    _entry.submenu = [[NSMenu alloc] initWithTitle:@""];
    [self setLanguage:nnc::Language::English];
    [bar insertItem:_entry atIndex:std::min<NSInteger>(1, bar.numberOfItems)];
  }
  return self;
}
- (void)setLanguage:(nnc::Language)language {
  auto word = [language](NSString* en, NSString* ko) { return nnc::localized(language, en, ko); };
  NSMenu* list = _entry.submenu;
  list.title = _entry.title = word(@"Edit", @"편집");
  [list removeAllItems];
  auto item = [&](NSString* title, NSString* name, NSString* key) {
    auto entry = [list addItemWithTitle:title action:@selector(performEdit:) keyEquivalent:key];
    entry.identifier = name;
    entry.target = self;
    return entry;
  };
  item(word(@"Undo", @"실행 취소"), @"undo", @"z");
  item(word(@"Redo", @"다시 실행"), @"redo", @"z").keyEquivalentModifierMask =
      NSEventModifierFlagCommand | NSEventModifierFlagShift;
  [list addItem:NSMenuItem.separatorItem];
  item(word(@"Cut", @"잘라내기"), @"cut", @"x");
  item(word(@"Copy", @"복사"), @"copy", @"c");
  item(word(@"Paste", @"붙여넣기"), @"paste", @"v");
  item(word(@"Duplicate", @"복제"), @"duplicate", @"d");
  item(word(@"Select All", @"전체 선택"), @"selectAll", @"a");
}
- (void)uninstall {
  if (_entry.menu == _bar)
    [_bar removeItem:_entry];
}
- (BOOL)textEditing {
  return [NSApp.keyWindow.firstResponder isKindOfClass:NSTextView.class];
}
- (BOOL)validateMenuItem:(NSMenuItem*)item {
  NSString* key = item.identifier;
  if ([self textEditing]) {
    if ([key isEqual:@"duplicate"])
      return NO;
    SEL action = NSSelectorFromString([key stringByAppendingString:@":"]);
    id target = [NSApp targetForAction:action];
    if (!target)
      return NO;
    NSMenuItem* native = [item copy];
    native.action = action;
    if ([target respondsToSelector:@selector(validateMenuItem:)])
      return [target validateMenuItem:native];
    if ([target respondsToSelector:@selector(validateUserInterfaceItem:)]) {
      return [target validateUserInterfaceItem:native];
    }
    return YES;
  }
  if (!_window.isKeyWindow || !self.idle)
    return NO;
  if ([key isEqual:@"undo"])
    return self.undoable;
  if ([key isEqual:@"redo"])
    return self.redoable;
  if ([key isEqual:@"paste"])
    return [NSPasteboard.generalPasteboard availableTypeFromArray:@[ @"org.nncomplete.circuit-selection" ]] !=
           nil;
  return [key isEqual:@"selectAll"] || self.selected;
}
- (void)performEdit:(NSMenuItem*)item {
  if ([self textEditing]) {
    [NSApp sendAction:NSSelectorFromString([item.identifier stringByAppendingString:@":"]) to:nil from:item];
  } else if (_window.isKeyWindow && self.idle) {
    // SDL's Cocoa backend queues this key before AppKit handles the menu equivalent.
    // A menu choice by mouse or accessibility has no corresponding SDL command.
    NSEvent* event = NSApp.currentEvent;
    if (SDL_GetKeyboardFocus() && event.type == NSEventTypeKeyDown &&
        (event.modifierFlags & NSEventModifierFlagCommand))
      return;
    _invoke(item.identifier);
  }
}
@end
#endif
