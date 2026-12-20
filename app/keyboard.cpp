// Keyboard navigation inside the circuit is one Tab stop. Arrow keys traverse visible graph objects.
#include "editor.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace nnc {
namespace {
bool arrow(SDL_Keycode k) { return k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN; }
const Node* target(const Editor& a) {
  const auto& g = a.graph();
  if (auto* n = g.find(a.board_node))
    return n;
  return g.nodes.empty() ? nullptr : &g.nodes.front();
}
// Body (-1), inputs, then outputs. Repatching an existing wire can use either end.
std::pair<int, int> slots(const Editor& a, const Node& n) {
  const int in = input_count(n), out = output_count(n);
  if (!a.draft) return {-1, 1 + in + out};
  if (a.draft->replace) return {0, in + out};
  if (n.id == a.draft->fixed.node) return {0, 0};
  return a.draft->seeking() == Side::Out ? std::pair{in, out} : std::pair{0, in};
}
void next_node(Editor& a, int direction) {
  std::vector<const Node*> nodes;
  for (const auto& n : a.graph().nodes)
    nodes.push_back(&n);
  std::sort(nodes.begin(), nodes.end(),
            [](auto* l, auto* r) { return std::tie(l->x, l->y, l->id) < std::tie(r->x, r->y, r->id); });
  if (nodes.empty())
    return;
  int count = int(nodes.size());
  auto it = std::find(nodes.begin(), nodes.end(), target(a));
  int i = it == nodes.end() ? 0 : int(it - nodes.begin());
  for (int j = 0; j < count; ++j) {
    i = (i + count + direction) % count;
    const auto& n = *nodes[i];
    const auto [first, available] = slots(a, n);
    if (!available) continue;
    a.board_node = n.id;
    a.board_slot = first;
    return;
  }
}
void reveal(Editor& a) {
  auto* n = target(a);
  if (!n) return;
  Box box = a.node_bounds(*n);
  auto dock = a.dock_box(true);
  float dx = std::clamp(box.x, 8.f, std::max(8.f, a.w - 8 - box.w)) - box.x;
  bool over_dock = box.x + dx < dock.x + dock.w && box.x + dx + box.w > dock.x;
  float bottom = (over_dock ? dock.y : a.inspection_box().y) - 10;
  // If a tall saved block cannot fit, keep the actual keyboard target in view.
  if (box.h > bottom - kHeaderHeight - 10) {
    box.y = a.screen(*a.board_point()).y - 20;
    box.h = 40;
  }
  float dy = std::clamp(box.y, kHeaderHeight + 10.f, std::max(kHeaderHeight + 10.f, bottom - box.h)) - box.y;
  if (dx || dy) {
    a.s.camera.x += dx;
    a.s.camera.y += dy;
    a.save();
  }
}
void select_body(Editor& a, const Node& n, bool toggle) {
  bool fixed = n.kind == Kind::Input || n.kind == Kind::Output;
  if (toggle && fixed)
    return;
  if (!toggle)
    a.reset_selection();
  a.edge_id = 0;
  a.bend = -1;
  if (fixed) {
    a.node_id = n.id;
    return;
  }
  if (toggle && a.selection.erase(n.id))
    a.node_id = a.selection.empty() ? 0 : *a.selection.begin();
  else {
    a.selection.insert(n.id);
    a.node_id = n.id;
  }
}
std::string pin_name(const Session& s, const Node& n, PortRef pin) {
  std::string name = pin.side == Side::In ? s.text("Input ", "입력 ") : s.text("Output ", "출력 ");
  if (n.circuit) {
    int index = pin.index;
    for (const auto& child : n.circuit->nodes)
      if (child.kind == (pin.side == Side::In ? Kind::Input : Kind::Output) && !index--)
        return name + child.port_label();
  }
  if ((n.kind == Kind::Sub || n.kind == Kind::Add) && pin.side == Side::In)
    return pin.index ? s.text("Bottom input", "아래 입력") : s.text("Top input", "위 입력");
  return name + std::to_string(pin.index + 1);
}
}  // namespace

std::optional<PortRef> Editor::board_pin() const {
  auto* n = target(*this);
  if (!n || board_slot < 0)
    return {};
  int ins = input_count(*n);
  if (board_slot < ins)
    return PortRef{n->id, Side::In, board_slot};
  int i = board_slot - ins;
  if (i < output_count(*n))
    return PortRef{n->id, Side::Out, i};
  return {};
}
std::optional<Pt> Editor::board_point() const {
  auto* n = target(*this);
  if (!n)
    return {};
  if (auto p = board_pin())
    return port(*n, p->side, p->index);
  return anchor(*n);
}
Pt Editor::drop_point() const {
  if (key_drop)
    return *key_drop;
  return on_board(mouse) ? mouse : Pt{w / 2.f, h / 2.f};
}
// Number keys can be used without moving the pointer. Find a free preview
// on pickup only. Arrow keys and a drag still go exactly where directed.
Pt Editor::keyboard_drop(Pt preferred) const {
  auto fit = [&](Pt p) { return fit_preview(placement_point(p)); };
  auto available = [&](Pt p) {
    const auto box = preview_bounds(p);
    const Box margin{box.x - 8, box.y - 8, box.w + 16, box.h + 16};
    return on_board(screen(p)) && std::none_of(graph().nodes.begin(), graph().nodes.end(),
        [&](const Node& n) { return node_bounds(n).overlaps(margin); });
  };
  const auto first = fit(preferred);
  if (available(first) && (on_board(mouse) || definition_edit || (s.puzzle.in_tutorial() && !s.puzzle.sorters)))
    return screen(first);
  const float inset = s.puzzle.sorters ? .28f : .25f;
  for (float y : {.48f, .28f, .68f})
    for (float x : {inset, .5f, 1 - inset}) {
      const auto p = fit({w * x, h * y});
      if (available(p)) return screen(p);
    }
  return screen(first);
}
void Editor::focus_board() {
  focus = "board";
  keyboard_focus = true;
  mouse_after_focus = false;
  if (graph().find(node_id))
    board_node = node_id;
  if (auto* n = target(*this))
    board_node = n->id;
  board_slot = -1;
  if (draft)
    next_node(*this, 1);
  reveal(*this);
}
void Editor::tab_focus(int direction) {
  keyboard_focus = true;
  mouse_after_focus = false;
  setup_controls();
  std::vector<std::string> ids;
  for (const auto& c : controls)
    if (c.enabled || c.number_key)
      ids.push_back(c.id);
  if (!intro && !playback && !crop && s.folded.empty() && !graph().nodes.empty())
    ids.push_back("board");
  if (ids.empty())
    return;
  auto it = std::find(ids.begin(), ids.end(), focus);
  int i = it == ids.end() ? (direction < 0 ? 0 : -1) : int(it - ids.begin());
  focus = ids[(i + int(ids.size()) + direction) % int(ids.size())];
  if (focus == "board")
    focus_board();
}
void Editor::tab_constant(NodeId from, int direction) {
  std::vector<const Node*> fields;
  for (const auto& n : graph().nodes)
    if (n.kind == Kind::AddConst || n.kind == Kind::MulConst)
      fields.push_back(&n);
  std::sort(fields.begin(), fields.end(),
            [](auto* l, auto* r) { return std::tie(l->y, l->x, l->id) < std::tie(r->y, r->x, r->id); });
  auto current = std::find_if(fields.begin(), fields.end(), [=](auto* n) { return n->id == from; });
  if (current == fields.end()) return;
  int next = int(current - fields.begin()) + direction;
  const Node& n = *fields[next >= 0 && next < int(fields.size()) ? next : int(current - fields.begin())];
  select_body(*this, n, false);
  focus_board();
  if (next >= 0 && next < int(fields.size()))
    edit_constant(n);
}
bool Editor::board_key(SDL_Keycode k, SDL_Keymod mod) {
  bool enter = k == SDLK_RETURN || k == SDLK_KP_ENTER;
  if (armed && arrow(k) && gesture == Gesture::None) {
    keyboard_focus = true;
    auto p = placement_point(drop_point());
    float step = shift ? 40 : 10;
    p.x += (k == SDLK_RIGHT ? step : k == SDLK_LEFT ? -step : 0);
    p.y += (k == SDLK_DOWN ? step : k == SDLK_UP ? -step : 0);
    key_drop = screen(fit_preview(p));
    return true;
  }
  if (armed || !s.folded.empty() || gesture != Gesture::None)
    return false;
  if (k == SDLK_W && !(mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL | SDL_KMOD_ALT))) {
    focus_board();
    if (s.guide && !definition_edit && !draft && s.puzzle.in_tutorial()) {
      if (s.puzzle.id == "1-1" && graph().edges.empty()) {
        board_node = io_node(graph(), "x");
        board_slot = 0;
      } else if (showing_hint || current_result() || s.puzzle.id == "2-2") {
        const auto cue = tutorial_cue(evaluate(graph(), s.puzzle.cases[s.sample].inputs));
        if (cue.reuses_relu()) {
          board_node = cue.from->id;
          board_slot = input_count(*cue.from);
        } else if (cue.change && (showing_hint || current_result())) {
          board_node = cue.change->to.node;
          board_slot = cue.change->to.index;
        }
      }
      reveal(*this);
    }
    return true;
  }
  if (draft && focus == "board" && (arrow(k) || k == SDLK_TAB)) keyboard_focus = true;
  if (!keyboard_focus || focus != "board")
    return false;
  auto* n = target(*this);
  if (!n)
    return false;
  board_node = n->id;
  if (arrow(k) && (mod & SDL_KMOD_ALT) && !draft && board_slot < 0) {
    if (!selection.contains(n->id))
      select_body(*this, *n, false);
    return false;  // Use the same nudge and undo path as a pointer selection.
  }
  if (k == SDLK_LEFT || k == SDLK_RIGHT || (k == SDLK_TAB && draft)) {
    next_node(*this, k == SDLK_LEFT || (k == SDLK_TAB && shift) ? -1 : 1);
    reveal(*this);
    return true;
  }
  if (k == SDLK_UP || k == SDLK_DOWN) {
    const auto [first, count] = slots(*this, *n);
    if (count)
      board_slot = first + (board_slot - first + count + (k == SDLK_UP ? -1 : 1)) % count;
    reveal(*this);
    return true;
  }
  if (k == SDLK_SPACE && !draft) {
    action("check");
    return true;
  }
  if (k == SDLK_ESCAPE) {
    if (draft) {
      const auto origin = draft->replace ? draft->socket : draft->fixed;
      put_back();
      board_node = origin.node;
      board_slot = (origin.side == Side::In ? 0 : input_count(*graph().find(origin.node))) + origin.index;
      reveal(*this);
    } else {
      focus.clear();
      keyboard_focus = false;
      reset_selection();
    }
    return true;
  }
  auto pin = board_pin();
  if (k == SDLK_DELETE || k == SDLK_BACKSPACE) {
    if (draft) {
      remove();
      return true;
    }
    if (pin) {
      if (pin->side != Side::In)
        return true;
      if (auto* edge = graph().edge_into(*pin)) {
        reset_selection();
        edge_id = edge->id;
        remove();
      }
    } else if (n->kind != Kind::Input && n->kind != Kind::Output) {
      if (!selection.contains(n->id))
        select_body(*this, *n, false);
      next_node(*this, 1);
      remove();
      reveal(*this);
    }
    return true;
  }
  if (k == SDLK_F2 && !draft && !pin && (n->kind == Kind::AddConst || n->kind == Kind::MulConst)) {
    select_body(*this, *n, false);
    edit_constant(*n);
    return true;
  }
  if (!enter)
    return false;
  if (draft) {
    if (pin && (draft->replace || pin->side == draft->seeking()))
      finish_wire(*pin);
    return true;
  }
  if (!pin) {
    if (n->kind == Kind::Output && !shift && s.current() && !definition_edit) {
      playback_action("trace");
      if (playback) playback->select(graph(), n->id);
      return true;
    }
    select_body(*this, *n, shift);
    return true;
  }
  start_wire(*pin);
  if (s.guide && !definition_edit && (showing_hint || (draft->replace && current_result()) ||
      (!draft->replace && s.puzzle.id == "2-2"))) {
    auto aim = draft->suggested_source;
    if (!aim) {
      const auto cue = tutorial_cue(evaluate(graph(), s.puzzle.cases[s.sample].inputs));
      if (cue.change && cue.change->id == draft->replace && cue.to)
        aim = PortRef{cue.to->id, Side::In, cue.input};
      else if (!draft->replace)
        aim = cue.other_end(*pin);
    }
    if (aim && !wire_rejection(*aim)) {
      board_node = aim->node;
      board_slot = (aim->side == Side::Out ? input_count(*graph().find(aim->node)) : 0) + aim->index;
      reveal(*this);
      return true;
    }
  }
  const PortRef other{n->id, Side::In, 1 - pin->index};
  if (draft->replace && n->kind == Kind::Sub &&
      (swap_partner(other) || (s.guide && !definition_edit && s.puzzle.in_tutorial() && !graph().edge_into(other))))
    board_slot = 1 - pin->index;
  else
    next_node(*this, draft->seeking() == Side::Out ? -1 : 1);
  reveal(*this);
  return true;
}
Box Editor::draw_board_focus(Draw& d, const Trace& tr) const {
  if (!keyboard_focus || focus != "board" || crop || page != Page::None || armed || paste || editing ||
      !s.folded.empty())
    return {};
  const auto* n = target(*this);
  if (!n)
    return {};
  auto pos = screen(*board_point());
  auto pin = board_pin();
  std::string label = n->name.empty() ? part_name(n->kind, s.settings.language) : n->name;
  if (definition_edit && (n->kind == Kind::Input || n->kind == Kind::Output))
    label = n->port_label();
  if (pin) {
    label += " · " + pin_name(s, *n, *pin);
    if (!draft && !definition_edit) {
      const auto& displayed = printed_values(tr, n->id);
      if (pin->side == Side::Out) {
        auto value = displayed.ports.find({n->id, pin->index});
        label += "  =  " + (value == displayed.ports.end() ? std::string("—") : number(value->second));
      } else if (auto* e = graph().edge_into(*pin)) {
        label += "  =  " + (displayed.wire.contains(e->id) ? number(displayed.wire.at(e->id)) : std::string("—"));
      }
    }
    if (draft)
      label += swap_partner(*pin) ? s.text(" · Enter to swap · Esc to cancel", " · Enter로 입력 맞바꾸기 · Esc 취소")
               : wire_rejection(*pin) ? s.text(" · Blocked · Esc to cancel", " · 연결 불가 · Esc 취소")
               : draft->new_source(*pin) ? s.text(" · Enter to rewire · Esc to cancel", " · Enter로 다시 연결 · Esc 취소")
                                         : s.text(" · Enter to connect · Esc to cancel", " · Enter 연결 · Esc 취소");
    else if (pin->side == Side::In && graph().edge_into(*pin))
      label += s.text(" · Enter to rewire · Delete to disconnect", " · Enter 다시 잇기 · Delete 끊기");
    else
      label += s.text(" · Enter to wire", " · Enter 배선 시작");
    // Leave a visible paper gap at every zoom. Keep the label and wire clear at the sides.
    const float radius = pin_radius(*n) * s.camera.z + 5;
    if (pin->side == Side::Out) {
      d.ring(pos.x, pos.y, radius, 1.8f, kInk);
    } else {
      draw_input_focus(d, pos, radius, 1.8f, kInk);
    }
  } else {
    auto b = body_box(*n);
    auto start = screen({b.x, b.y});
    auto end = screen({b.x + b.w, b.y + b.h});
    const float x = start.x - 6, y = start.y - 6, r = end.x + 6, bottom = end.y + 6;
    for (auto [corner, sx, sy] :
         {std::tuple{Pt{x, y}, 1, 1}, {Pt{r, y}, -1, 1}, {Pt{x, bottom}, 1, -1}, {Pt{r, bottom}, -1, -1}})
      d.stroke({{corner.x + sx * 8, corner.y}, corner, {corner.x, corner.y + sy * 8}}, 2, kInk);
    label += s.text(" · ←→ parts · ↑↓ pins", " · ←→ 조각 · ↑↓ 단자");
    if (n->kind == Kind::AddConst || n->kind == Kind::MulConst)
      label += "  " + exact_number(n->constant) + s.text(" · F2 to edit", " · F2 값 편집");
    if (n->kind == Kind::Output && s.current() && !definition_edit)
      label += s.text(" · Enter to inspect", " · Enter 계산 보기");
  }
  label = d.fitted_text(label, Font::Small, w - 40);
  auto hint = detail_box(*n, pos.x, d.text_width(label, Font::Small) + 20, 26);
  d.round_rect(hint.x, hint.y, hint.w, hint.h, 6, kPaper);
  d.centered(label, hint.center(), Font::Small, kInk);
  return hint;
}
}  // namespace nnc
