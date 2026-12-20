#include "editor.hpp"

namespace nnc {
namespace {
std::vector<Pt> supports(Pt from, Pt to, const std::vector<Bend>& bends, std::optional<Side> loose = {}) {
  std::vector<Pt> pins;
  pins.reserve(bends.size() + 2);
  pins.push_back({from.x + (loose == Side::Out ? 0.f : kSocketLead), from.y});
  for (const auto& bend : bends) pins.push_back({float(bend.x), float(bend.y)});
  pins.push_back({to.x - (loose == Side::In ? 0.f : kSocketLead), to.y});
  return pins;
}
Route sample_edge(CableMotion& motion, const Graph& g, const Edge& edge, Uint64 now) {
  const Pt from = port(*g.find(edge.from.node), Side::Out, edge.from.index);
  const Pt to = port(*g.find(edge.to.node), Side::In, edge.to.index);
  return motion.sample(route(from, to, edge.bends, edge.axis), supports(from, to, edge.bends), now);
}
bool held(const Editor& e, const Edge& edge) {
  if (e.gesture == Gesture::Bend || e.gesture == Gesture::WireShape) return e.edge_id == edge.id;
  if (e.gesture != Gesture::Move) return false;
  return edge.from.node == e.node_id || edge.to.node == e.node_id ||
         e.selection.contains(edge.from.node) || e.selection.contains(edge.to.node);
}
}  // namespace

void Editor::clear_cable_motion() {
  moving_cables.clear();
  moving_draft.reset();
}

void Editor::prime_cable_motion() {
  if (s.settings.reduced || crop || page != Page::None || keyboard_focus) return;
  const auto& g = graph();
  const Uint64 now = cable_frame_ns ? cable_frame_ns : SDL_GetTicksNS();
  if (draft) {
    moving_draft.emplace();
    if (draft->replace && !draft->keep_socket) {
      for (const auto& e : g.edges) {
        if (e.id != draft->replace) continue;
        if (auto it = moving_cables.find(e.id); it != moving_cables.end())
          *moving_draft = it->second.motion;
        else
          sample_edge(*moving_draft, g, e, now);
        return;
      }
    }
    const auto fixed = draft->grip();
    draft_cable(port(*g.find(fixed.node), fixed.side, fixed.index), world(mouse), true);
    return;
  }
  for (const auto& e : g.edges) {
    if (!held(*this, e)) continue;
    auto& cable = moving_cables[e.id];
    cable.visible = sample_edge(cable.motion, g, e, now);
  }
}

void Editor::update_cable_motion(Uint64 now_ns) {
  cable_frame_ns = now_ns;
  if (s.settings.reduced || crop || page != Page::None || !s.folded.empty()) {
    clear_cable_motion();
    return;
  }
  if (moving_cables.empty()) return;
  const auto& g = graph();
  for (const auto& edge : g.edges) {
    auto it = moving_cables.find(edge.id);
    if (it == moving_cables.end()) continue;
    it->second.visible = sample_edge(it->second.motion, g, edge, now_ns);
    if (it->second.motion.settled() && !held(*this, edge)) moving_cables.erase(it);
  }
}

Route Editor::displayed_cable(const Graph& g, const Edge& edge) const {
  auto it = moving_cables.find(edge.id);
  if (it != moving_cables.end() && !s.settings.reduced && !crop && !it->second.visible.points.empty())
    return it->second.visible;
  return path(g, edge);
}

Route Editor::draft_cable(Pt from, Pt end, bool held_tip) {
  auto edge = draft->connection({0, draft->seeking()}, shift);
  if (draft->grip().side == Side::In) std::swap(from, end);
  const std::optional<Side> loose = held_tip ? std::optional(draft->seeking()) : std::nullopt;
  Route rest = route(from, end, edge.bends, edge.axis, loose);
  // Keyboard jumps between sockets and Shift previews an exact orthogonal route.
  if (keyboard_focus || shift || s.settings.reduced || crop) {
    moving_draft.reset();
    return rest;
  }
  if (!moving_draft) moving_draft.emplace();
  return moving_draft->sample(rest, supports(from, end, edge.bends, loose), cable_frame_ns ? cable_frame_ns : SDL_GetTicksNS());
}

void Editor::attach_draft_motion(EdgeId id) {
  if (moving_draft && !keyboard_focus && !shift && !s.settings.reduced)
    moving_cables.insert_or_assign(id, MovingCable{std::move(*moving_draft), {}});
  else
    moving_cables.erase(id);
  moving_draft.reset();
}
}  // namespace nnc
