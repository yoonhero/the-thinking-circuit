#ifdef _WIN32
#include "windows/unicode.hpp"
#else
#import <Foundation/Foundation.h>
#endif
#include "editor.hpp"
#include "motion.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
std::string public_labels(const Graph& graph) {
  std::string inputs, outputs;
  for (const auto& pin : graph.nodes) {
    if (pin.kind != Kind::Input && pin.kind != Kind::Output)
      continue;
    auto& group = pin.kind == Kind::Input ? inputs : outputs;
    if (!group.empty())
      group += " · ";
    group += pin.port_label();
  }
  return inputs.empty() ? outputs : inputs + " → " + outputs;
}
}  // namespace
void DockMotion::sample(bool target, bool reduced, std::uint64_t now) {
  if (!initialized || reduced) {
    open = target;
    from = fraction = opacity_from = opacity = target ? 1 : 0;
    start = now;
    initialized = true;
    return;
  }
  const float elapsed = elapsed_ms(now, start);
  fraction = std::lerp(from, float(open), workbench_ease(elapsed / 250));
  opacity = std::lerp(opacity_from, float(open), motion_ease(elapsed / 120, {.25, .1}, {.25, 1}));
  if (target != open) {
    open = target;
    from = fraction;
    opacity_from = opacity;
    start = now;
  }
}
Box Editor::tray_box() const {
  if (s.puzzle.id == "1-1" && !definition_edit && !s.drawer && s.library.empty())
    return {w / 2.f, h - 20.f, 0, 0};
  float width = s.folded.empty() ? kPiecePitch * tray_kinds().size() : 0;
  if (!definition_edit) width += kLibraryPitch + (s.puzzle.sorters ? kSorterPitch : 0);
  return {(w - width) / 2, h - 104.f, width, 84};
}
Box Editor::dock_box(bool settled) const {
  if (playback) return {w / 2.f - 215, float(h - 104), 430, 84};
  // Only the shelf expands. Keep the parts and its disclosure under the same pointer.
  const Box tray = tray_box();
  if (!tray.w || definition_edit) return tray;
  float f = !settled && dock_motion.initialized ? dock_motion.fraction : float(s.drawer && !armed && !paste);
  const float shelf = s.library.size() <= 2 ? 424.f : 600.f;
  float expanded = std::max(tray.w, std::min(shelf, 2 * (inspection_box().x - 12) - w));
  float width = std::lerp(tray.w, expanded, f);
  float height = 84 + (s.library.empty() ? 76 : 158) * f;
  return {(w - width) / 2, h - 20 - height, width, height};
}
std::span<const Kind> Editor::tray_kinds() const {
  static constexpr Kind all[]{Kind::Sub, Kind::Add, Kind::Relu, Kind::MulConst, Kind::AddConst};
  if (definition_edit) return all;
  return s.puzzle.tray;
}

void Editor::scroll_library(int direction) {
  auto matches = library_matches();
  if (matches.size() <= 3) return;
  const auto last = matches.size() - 3;
  size_t next = std::clamp(int(library_first) + direction, 0, int(last));
  if (next == library_first) return;
  library_first = next;
  // A control that just disappeared must not leave Enter pointing to an invisible item.
  bool gone = (focus == "previous" && next == 0) || (focus == "next" && next == last);
  if (focus.starts_with("chip-") || focus.starts_with("edit-") || focus.starts_with("forget-")) {
    auto id = std::stoul(focus.substr(focus.find('-') + 1));
    gone = id < matches[next] || id > matches[next + 2];
  }
  if (gone)
    focus = keyboard_focus ? "chip-" + std::to_string(matches[direction > 0 ? next + 2 : next]) : "";
}
Box Editor::library_search_box() const {
  const auto b = dock_box();
  // Leave the title and the tray clear, including while a narrow shelf is expanding.
  if (b.w < 390 || b.y + 38 > tray_box().y) return {};
  return {b.x + b.w - 272, b.y + 8, 244, 30};
}
Box Editor::library_card(size_t position) const {
  auto box = dock_box();
  const int count = std::clamp(int(library_matches().size()) - int(library_first), 1, 3);
  const float x = box.center().x + (float(position) - (count - 1) / 2.f) * 176;
  return {x - 80, box.y + 42 + (1 - dock_motion.fraction) * 14, 160, 96};
}
std::span<const size_t> Editor::library_matches() const {
  if (filtered_count == s.library.size() && filtered_query == library_query)
    return filtered_library;
  const bool refresh_definitions = filtered_count != s.library.size();
  filtered_count = s.library.size();
  filtered_query = library_query;
  if (refresh_definitions) certified_sorters.clear();
  auto& matches = filtered_library;
  matches.clear();
#ifdef _WIN32
  {
    auto query = normalized(library_query, true);
    auto contains = [&](const std::string& text) { return normalized(text, true).find(query) != std::string::npos; };
    bool empty = query.empty();
#else
  @autoreleasepool {
    auto query = [@(library_query.c_str()) precomposedStringWithCanonicalMapping];
    auto contains = [&](const std::string& text) {
      return [[@(text.c_str()) precomposedStringWithCanonicalMapping] rangeOfString:query
                                                                            options:NSCaseInsensitiveSearch]
                 .location != NSNotFound;
    };
    bool empty = !query.length;
#endif
    for (size_t i = 0; i < s.library.size(); ++i) {
      const auto& entry = s.library[i];
      // Whole, inspected saves retain the puzzle's immutable I/O bindings. Extracted selections
      // have their own public slots (in1/out1), and user-facing aliases never change the bindings.
      if (refresh_definitions && entry.is_sorter()) certified_sorters.push_back(i);
      if (empty || contains(entry.name) ||
          std::any_of(entry.graph.nodes.begin(), entry.graph.nodes.end(), [&](const Node& n) {
            return (n.kind == Kind::Input || n.kind == Kind::Output) && contains(n.port_label());
          }))
        matches.push_back(i);
    }
  }
  return matches;
}
std::optional<size_t> Editor::saved_sorter(bool current_board) const {
  if (current_board && (definition_edit || s.puzzle.id != "2-2" || !s.passed()))
    return {};
  library_matches();
  const auto& board = s.history.now();
  if (!current_board && s.puzzle.sorters && s.tray_sorter_id)
    for (auto i : certified_sorters)
      if (s.library[i].id == s.tray_sorter_id)
        return i;
  for (auto it = certified_sorters.rbegin(); it != certified_sorters.rend(); ++it) {
    const Saved& saved = s.library[*it];
    if (!current_board || same_circuit(board, saved.graph))
      return *it;
    if (placed_part_count(board) == 1)
      for (const auto& n : board.nodes)
        if (n.definition == saved.id && n.circuit && same_circuit(*n.circuit, saved.graph))
          return *it;
  }
  return {};
}
void Editor::draw_library_cards(Draw& d, Uint64 now) {
  if (definition_edit)
    return;
  float t = saved_at ? elapsed_ms(now, saved_at) / 360 : 1.f;
  if (t >= 1 || s.settings.reduced || !s.drawer || armed)
    saved_at = 0;
  const bool returning_card = returning && returning->shelf;
  if (!saved_at && dock_motion.opacity <= 0 && !returning_card) return;
  auto hits = library_matches();
  std::optional<size_t> sorter;
  if (s.puzzle.id == "2-2") sorter = saved_sorter(true);
  Node flying;
  Pt destination{};
  float arrival_scale = 0;
  auto box = dock_box();
  const float lip = tray_box().y;
  const bool row_visible = box.y + 36 < lip && dock_motion.opacity > 0;
  if (row_visible) d.clip({box.x + 12, box.y + 36}, {box.x + box.w - 12, lip});
  auto reveal = [&](float y) { return dock_motion.opacity * smooth((lip - y) / 24); };
  for (size_t pos = library_first; pos < std::min(hits.size(), library_first + 3); ++pos) {
    const auto& entry = s.library[hits[pos]];
    auto rect = library_card(pos - library_first);
    Node chip;
    chip.kind = Kind::Circuit;
    chip.name = entry.name;
    // The saved graph owns this snapshot throughout this frame.
    chip.circuit = std::shared_ptr<const Graph>(std::shared_ptr<const Graph>{}, &entry.graph);
    Pt center{rect.center().x, rect.y + 33};
    float scale = std::min(.55f, 42.f / body_box(chip).h);
    bool arriving = saved_at && entry.id == saved_definition;
    const bool taking_back = returning_card && returning->piece.definition == entry.id;
    if (taking_back) returning->destination = PickupImage{center, scale, 0, {.opacity = dock_motion.opacity}};
    if (arriving) {
      flying = chip;
      destination = center;
      arrival_scale = scale;
    }
    if (!row_visible)
      continue;
    if (!arriving && !taking_back) {
      const float opacity = reveal(center.y);
      if (sorter && *sorter == hits[pos] && opacity > 0)
        displayed_sorter = PickupImage{center, scale, 0, {.opacity = opacity}};
      draw_gate(d, chip, center, scale, false, opacity, GateView::Tray);
    }
    auto ink = kInk, muted = kMute;
    ink.a = reveal(rect.y + 65);
    muted.a = reveal(rect.y + 84);
    d.centered(d.fitted_text(entry.name, Font::Small, rect.w - 12), {center.x, rect.y + 65}, Font::Small, ink);
    d.centered(d.fitted_text(public_labels(entry.graph), Font::Small, rect.w - 12), {center.x, rect.y + 84},
               Font::Small, muted);
  }
  if (row_visible)
    d.clip({0, 0}, {float(w), float(h)});
  if (!flying.circuit) {
    saved_at = 0;
    return;
  }
  float q = 1 - std::pow(1 - t, 3);
  Pt current{saved_origin.x + (destination.x - saved_origin.x) * q,
             saved_origin.y + (destination.y - saved_origin.y) * q - 24 * std::sin(3.14159265f * smooth(t))};
  const float scale = std::lerp(1.25f, arrival_scale, q);
  if (sorter && s.library[*sorter].id == saved_definition)
    displayed_sorter = PickupImage{current, scale, std::clamp(.5f + 2 * (scale - .7f), 0.f, 1.f), {}};
  // The flight replaces the card until it lands. Fade only the full-size inscription.
  draw_gate(d, flying, current, scale, false, 1, scale > .7f ? GateView::Ghost : GateView::Tray,
            smooth((scale - .7f) / .25f));
}
void Editor::end_search() {
  if (!searching)
    return;
  searching = false;
  if (platform)
    platform->end_search();
}

void Editor::enter_definition(size_t index) {
  saved_at = 0;
  if (definition_edit || index >= s.library.size())
    return;
  end_search();
  cancel();
  clear_board_motion();
  definition_edit.emplace(DefinitionEdit{s, index, selection, node_id, edge_id, bend, library_first,
                                         library_query, focus, keyboard_focus, board_node, board_slot});
  s.history = History(s.library[index].graph);
  s.checked.reset();
  s.verdict.reset();
  s.sample = 0;
  s.folded.clear();
  s.drawer = false;
  library_index = index;
  reset_selection();
  board_node = 0;
  board_slot = -1;
  focus.clear();
  notice.clear();
  fit(false);
}
void Editor::restore_puzzle(Session restored) {
  auto context = std::move(*definition_edit);
  filtered_count = SIZE_MAX;
  definition_edit.reset();
  cancel();
  clear_board_motion();
  reset_selection();
  s = std::move(restored);
  selection = std::move(context.selection);
  node_id = context.node;
  edge_id = context.edge;
  bend = context.bend;
  library_query = std::move(context.query);
  auto count = library_matches().size();
  library_first = std::min(context.first, count > 3 ? count - 3 : 0);
  focus = std::move(context.focus);
  keyboard_focus = context.keyboard;
  board_node = context.cursor_node;
  board_slot = context.cursor_slot;
}
void Editor::edit_definition_ports() {
  if (!definition_edit)
    return;
  const auto& stored = definition_edit->puzzle.library[definition_edit->index];
  composer.emplace();
  composer->name = stored.name;
  composer->graph = s.history.now();
  menu(Page::Rename);
}
}  // namespace nnc
