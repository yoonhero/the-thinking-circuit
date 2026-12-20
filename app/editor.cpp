#include "editor.hpp"
#include "capture.hpp"
#include <CoreFoundation/CoreFoundation.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <utility>
namespace nnc {
namespace {

Node saved_piece(const Saved& c) {
  Node n;
  n.kind = Kind::Circuit;
  n.name = c.name;
  n.circuit = std::make_shared<Graph>(c.graph);
  n.definition = c.id;
  n.revision = c.revision;
  return n;
}
Node& get_node(Graph& g, NodeId id) {
  return *std::find_if(g.nodes.begin(), g.nodes.end(), [&](auto& n) { return n.id == id; });
}
Edge& get_edge(Graph& g, EdgeId id) {
  return *std::find_if(g.edges.begin(), g.edges.end(), [&](auto& e) { return e.id == id; });
}
float dist(Pt a, Pt b) { return std::hypot(a.x - b.x, a.y - b.y); }
std::optional<PortRef> pin_at(const Graph& g, Pt p, float distance, std::optional<Side> target = {}) {
  std::optional<PortRef> result;
  float nearest = distance;
  for (auto it = g.nodes.rbegin(); it != g.nodes.rend(); ++it)
    for (auto side : {Side::In, Side::Out}) {
      if (target && side != *target)
        continue;
      for (int i = 0; i < (side == Side::In ? input_count(*it) : output_count(*it)); ++i) {
        Pt q = port(*it, side, i);
        // A square hit area is easy to press. Rank overlaps by real distance,
        // so pressing and dragging choose the same terminal at small zoom.
        const float d = dist(q, p);
        if ((target ? d : std::max(std::abs(q.x - p.x), std::abs(q.y - p.y))) > distance) continue;
        // Reverse draw order breaks exact distance ties in favour of the visible pin.
        if (!result || d < nearest) {
          result = PortRef{it->id, side, i};
          nearest = d;
        }
      }
    }
  return result;
}
// A group moves as one rigid fragment. Only wires with both ends inside carry their bends.
Graph translated_selection(const Editor& e, float dx, float dy) {
  Graph out = e.s.history.now();
  auto selected = [&](NodeId id) {
    return e.selection.empty() ? id == e.node_id : e.selection.contains(id);
  };
  for (auto& n : out.nodes)
    if (selected(n.id)) {
      n.x += dx;
      n.y += dy;
    }
  for (auto& edge : out.edges)
    if (selected(edge.from.node) && selected(edge.to.node))
      for (auto& bend : edge.bends) {
        bend.x += dx;
        bend.y += dy;
      }
  return out;
}
std::optional<double> parse_number(std::string s) {
  constexpr auto space = " \t\r\n\f\v";
  s.erase(0, s.find_first_not_of(space));
  if (s.empty()) return {};
  s.erase(s.find_last_not_of(space) + 1);
  if (s.starts_with("−"))
    s.replace(0, 3, "-");
  char* end = nullptr;
  double value = std::strtod(s.c_str(), &end);
  if (end != s.data() + s.size() || !std::isfinite(value))
    return {};
  return value;
}
}  // namespace
Edge Draft::connection(PortRef tip, bool shift) const {
  auto [from, to] = pins(tip);
  Edge e{replace, from, to, bends, new_source(tip) ? axis : shift};
  if (fixed.side == Side::In) {
    // A bend stores the constraint on its incoming span. Shift must stay
    // on the same physical span after ordering the wire by signal flow.
    std::reverse(e.bends.begin(), e.bends.end());
    for (auto& b : e.bends) std::swap(b.axis, e.axis);
  }
  return e;
}
std::optional<PortRef> Editor::wire_handle(Pt q) const {
  const auto& g = graph();
  if (auto pin = pin_at(g, q, 14 / s.camera.z)) return pin;
  // In One Wire the entire number and result can stand in for their small terminals.
  if (s.guide && !definition_edit && s.puzzle.id == "1-1" && g.edges.empty() && !shift)
    for (const auto& n : g.nodes)
      if (body_hit(n, q)) return PortRef{n.id, n.kind == Kind::Input ? Side::Out : Side::In, 0};
  return {};
}
void Editor::start_wire(PortRef pin) {
  reset_selection();
  if (cascade) clear_signal();
  snap_target.reset();
  const auto* edge = pin.side == Side::In ? graph().edge_into(pin) : nullptr;
  if (edge) {
    draft.emplace(*edge);
    if (s.guide && !definition_edit && (showing_hint || s.puzzle.introductory() || current_result())) {
      const auto cue = tutorial_cue(evaluate(graph(), s.puzzle.cases[s.sample].inputs));
      if (cue.change == edge && cue.from)
        draft->suggested_source = PortRef{cue.from->id, Side::Out, cue.output};
    }
    // On a full circuit, a wire with no second square to move to should
    // leave the socket in the player's hand from the start of the drag.
    size_t sockets = 0;
    for (const auto& n : graph().nodes) sockets += input_count(n);
    const bool can_move = sockets > graph().edges.size() || swap_partner({pin.node, Side::In, 1 - pin.index});
    draft->keep_socket = draft->suggested_source || !can_move;
  } else draft.emplace(pin);
  if (!can_restore) notice.clear();
  prime_cable_motion();
  sound("plug");
}
std::optional<PortRef> Editor::snap_port(Pt world_pt) const {
  const auto& g = graph();
  if (!draft) return {};
  const auto side = draft->seeking();
  auto distance = [&](PortRef p) {
    return dist(world_pt, port(*g.find(p.node), p.side, p.index)) * s.camera.z;
  };
  auto pin = pin_at(g, world_pt, 25 / s.camera.z, side);
  // When replugging a filled square either side is possible. Keep the
  // nearer target reachable on dense boards, even over a guide highlight.
  if (draft->replace) {
    const auto opposite = side == Side::In ? Side::Out : Side::In;
    const auto other = pin_at(g, world_pt, 25 / s.camera.z, opposite);
    if (other && (!pin || distance(*other) < distance(*pin))) pin = other;
  }
  if (pin) {
    // Resist trackpad jitter between close neighbours. A direct hit always wins.
    if (snap_target && *pin != *snap_target && distance(*pin) > 9 &&
        distance(*snap_target) < distance(*pin) + 4 && !wire_rejection(*snap_target))
      return snap_target;
    return pin;
  }
  // Only extend a target to the body if there is a single possible choice.
  // Never guess between two empty inputs, or hide a hit on the wrong pin.
  if (pin_at(g, world_pt, 14 / s.camera.z)) return {};
  for (auto it = g.nodes.rbegin(); it != g.nodes.rend(); ++it) {
    if (!body_hit(*it, world_pt)) continue;
    if (it->kind == (side == Side::In ? Kind::Output : Kind::Input)) return PortRef{it->id, side, 0};
    if (draft->replace && it->kind == Kind::Input) return PortRef{it->id, Side::Out, 0};
    if (draft->replace && it->kind == Kind::Output) return PortRef{it->id, Side::In, 0};
    // A wire's own endpoint is a possible choice (cancel). Don't infer
    // another socket on that part, even if it is the only other one.
    if (it->id == draft->fixed.node || (draft->replace && it->id == draft->socket.node)) return {};
    std::optional<PortRef> target;
    for (auto end : {Side::In, Side::Out}) {
      if (end != side && !draft->replace) continue;
      for (int i = 0; i < (end == Side::In ? input_count(*it) : output_count(*it)); ++i) {
        const PortRef tip{it->id, end, i};
        if (end == Side::In && g.edge_into(tip)) continue;  // Swaps require an explicit square.
        if (wire_rejection(tip)) continue;
        if (target) return {};
        target = tip;
      }
    }
    return target;
  }
  // Allow a small drift on release, only after showing a valid snap.
  if (snap_target && distance(*snap_target) <= 31 && !wire_rejection(*snap_target)) return snap_target;
  return {};
}
const Edge* Editor::swap_partner(PortRef to) const {
  if (!draft || !draft->replace || to.side != Side::In) return nullptr;
  const auto& g = s.history.now();
  auto* n = g.find(to.node);
  if (!n || n->kind != Kind::Sub || to.index < 0 || to.index > 1) return nullptr;
  auto* other = g.edge_into(to);
  auto* held = g.edge_into({to.node, Side::In, 1 - to.index});
  if (!other || !held || held->id != draft->replace || held->from == other->from) return nullptr;
  return other;
}
const char* Editor::wire_rejection(PortRef tip) const {
  const Graph& g = s.history.now();
  const auto [from, to] = draft->pins(tip);
  const Edge* old = nullptr;
  if (draft->replace) {
    old = g.edge_into(draft->socket);
    if (!old || old->id != draft->replace) return message(Error::UnknownEdge, s.settings.language);
    if (swap_partner(tip)) return nullptr;
  }
  if (auto error = check_connect(g, from, to, draft->replace); error != Error::None) {
    if (error == Error::InputOccupied) {
      if (keyboard_focus || (!old && !draft->bends.empty()))
        return s.text("Choose an empty square or press Esc.", "빈 네모를 고르거나 Esc로 취소하세요.");
      if (!old && (!s.guide || definition_edit || !s.puzzle.in_tutorial()))
        return s.text("Already wired. Drag this square to another circle.", "선이 꽂힌 네모에서 다른 원으로 끌어 보세요.");
    }
    return message(error, s.settings.language);
  }
  if (old && old->to == to) return nullptr;
  if (!definition_edit) {
    int cost = wire_cost(g) + input_wire_cost(*g.find(to.node), to.index);
    if (old) cost -= input_wire_cost(*g.find(old->to.node), old->to.index);
    if (cost > s.puzzle.max_edges) return s.text("No wires left", "선을 모두 사용했어요");
  }
  return nullptr;
}
std::string Editor::open_profile() {
  // An empty directory is intentional in offscreen runs, never in a player's profile.
  has_session = workspace_writable = prefs_writable = false;
  std::error_code ec;
  if (!directory.empty()) std::filesystem::create_directories(directory, ec);
  if (directory.empty() || ec)
    return s.text("Can't open the save folder. Check permissions and free space, then try again.",
                  "저장 폴더를 열 수 없어요. 폴더 권한과 디스크 여유 공간을 확인한 뒤 다시 실행해 주세요.");

  Session loaded;
  loaded.settings = s.settings;
  std::string reason;
  const bool valid_settings = read_session(directory, loaded, true, reason);
  s.settings = loaded.settings;
  if (!read_session(directory, loaded, false, reason))
    return s.text("Can't read your progress (campaign.json). Check file permissions.\n"
                  "To start over, move the file to another folder and reopen the game.",
                  "진행 기록(campaign.json)을 읽을 수 없어 게임을 시작하지 않았어요.\n"
                  "파일의 읽기 권한을 확인해 주세요. 새로 시작하려면 파일을 다른 폴더로 옮긴 뒤 다시 실행해 주세요.");
  workspace_writable = true;
  prefs_writable = valid_settings;
  has_session = !loaded.books.empty();
  if (has_session) {
    s = std::move(loaded);
    fit_restored_terminals();
  }
  if (!prefs_writable)
    return s.text("Can't read settings.json. Your changes to settings won't be saved this time.\n"
                  "Move the file to another folder and reopen the game to save new settings.",
                  "설정 파일(settings.json)을 읽을 수 없어요. 이번에는 기본 설정으로 시작하고 설정 변경은 저장하지 않아요.\n"
                  "설정을 다시 저장하려면 파일을 다른 폴더로 옮긴 뒤 다시 실행해 주세요.");
  return {};
}
bool Editor::save(bool prefs) {
  if (!(prefs ? prefs_writable : workspace_writable)) return false;
  if (!prefs && (definition_edit || !has_session)) return true;
  std::string reason;
  if (write_session(directory, s, prefs, reason)) return true;
  say(prefs ? s.text("Can't save settings. Check folder permissions and free space.", "설정을 저장할 수 없어요. 폴더 권한과 디스크 여유 공간을 확인해 주세요.")
            : s.text("Can't save. Check folder permissions and free space.", "저장할 수 없어요. 폴더 권한과 디스크 여유 공간을 확인해 주세요."));
  notice_end = SDL_GetTicks() + 6000;
  return false;
}
void Editor::say(std::string text, bool undo) {
  notice = std::move(text);
  notice_width = 0;
  notice_end = SDL_GetTicks() + (undo ? 4500 : 2000);
  can_restore = undo;
}
void Editor::sound(const std::string& k) {
  if (s.settings.sound && s.settings.volume && platform)
    platform->play(k);
}
void Editor::reset_selection() {
  node_id = edge_id = 0;
  bend = -1;
  selection.clear();
  marquee.reset();
}
void Editor::cancel() {
  if (gesture == Gesture::Move) release_moving(false);
  rejected_at = 0;
  close_playback();
  clear_cable_motion();
  pressed_control.clear();
  if (!notice.empty() && ((armed && notice == place_shortfall()) || (paste && notice == paste_shortfall())))
    notice.clear();
  paste.reset();
  if (gesture == Gesture::WireShape)
    bend = -1;
  if (gesture == Gesture::Pan)
    s.camera = prior_camera;
  if (armed && dock_restore)  // 집기 취소: 집기 전 펼쳐져 있던 독을 다시 연다
    s.drawer = true;
  dock_restore = false;
  gesture = Gesture::None;
  marquee.reset();
  preview.reset();
  armed.reset();
  displayed_pickup.reset();
  pickup_start.reset();
  returning.reset();
  pickup_slot.reset();
  picked_from_shelf = false;
  key_drop.reset();
  draft.reset();
  snap_target.reset();
  moved = false;
}
Box Editor::circuit_bounds(const Graph& g) const {
  if (g.nodes.empty()) return {};
  Box b = node_bounds(g.nodes.front());
  auto include = [&](Box part) {
    const float right = std::max(b.x + b.w, part.x + part.w);
    const float bottom = std::max(b.y + b.h, part.y + part.h);
    b.x = std::min(b.x, part.x);
    b.y = std::min(b.y, part.y);
    b.w = right - b.x;
    b.h = bottom - b.y;
  };
  for (size_t i = 1; i < g.nodes.size(); ++i) include(node_bounds(g.nodes[i]));
  for (const auto& e : g.edges)
    for (const auto& bend : e.bends) {
      auto p = screen({float(bend.x), float(bend.y)});
      include({p.x, p.y, 0, 0});
    }
  return b;
}
void Editor::fit_restored_terminals() {
  // A board made in a larger window keeps its world coordinates. Preserve a player's pan or close-up.
  if (s.camera.x != 0 || s.camera.y != 0) return;
  for (const auto& node : graph().nodes) {
    if (node.kind != Kind::Input && node.kind != Kind::Output) continue;
    const auto box = node_bounds(node);
    if (box.x + box.w > w || box.y + box.h > h || box.overlaps(history_box()) || box.overlaps(inspection_box())) {
      fit(false);
      return;
    }
  }
}
void Editor::fit(bool persist) {
  const auto b = circuit_bounds(graph());
  if (!b.w || !b.h) return;
  const auto center = world(b.center());
  const float height = dock_box(true).y - kHeaderHeight;
  auto& c = s.camera;
  c.z = std::clamp(c.z * std::min((w - 32) / b.w, (height - 32) / b.h), .55, 1.15);
  c.x = w / 2. - center.x * c.z;
  c.y = height / 2. - center.y * c.z;
  if (persist) save();
}
void Editor::zoom(Pt p, double factor) {
  auto q = world(p);
  auto& c = s.camera;
  c.z = std::clamp(c.z * factor, .55, 1.8);
  c.x = p.x - q.x * c.z;
  c.y = p.y - kHeaderHeight - q.y * c.z;
  save();
}
void Editor::apply(Graph g, bool clear_fold) {
  showing_hint = false;
  close_playback();
  clear_signal();
  plugged = 0;
  // A dropped preview and a connected draft carry their motion into the committed graph.
  if (!preview && !draft) clear_cable_motion();
  animate_node_changes(s.history.now(), g, SDL_GetTicksNS());
  s.history.apply({std::move(g)});
  notice.clear();
  can_restore = false;
  if (clear_fold)
    s.folded.clear();
  preview.reset();
  save();
}
void Editor::clear_signal() {
  cascade.reset();
  exchange.reset();
  last_check.reset();
}
void Editor::begin_signal(int previous) {
  const auto& inputs = s.puzzle.cases[s.sample].inputs;
  const int reached = sounded_layer;
  cascade.emplace(graph(), inputs);
  sounded_layer = -1;
  layer_ms = s.guide && s.puzzle.in_tutorial() ? 640.f : std::min(120.f, 480.f / std::max(1, cascade->last));
  auto flight = std::exchange(exchange, std::nullopt);
  if (previous < 0 || previous == s.sample || !s.guide || s.settings.reduced) return;
  if (s.puzzle.id != "2-1" && !(s.puzzle.id == "2-2" && sorter_start(graph()) >= 0)) return;
  const auto& before = s.puzzle.cases[previous].inputs;
  if (before.at("a") != inputs.at("b") || before.at("b") != inputs.at("a") || before == inputs) return;
  if (flight && flight->remaining > 0) {
    // Reverse at the last displayed position, including on a quick double tap.
    const float back = InputExchange::travel - flight->remaining;
    exchange.emplace(InputExchange{std::move(flight->before), back, back});
    return;
  }
  exchange.emplace(InputExchange{evaluate(graph(), before)});
  if (flight && reached < cascade->last) {
    // If Try reverses a wave that already left the inputs, retain the
    // numbers still printed downstream, including both operands of a sum.
    for (auto& [id, value] : exchange->before.node)
      if (cascade->layer.at(id) > reached) value = flight->before.node.at(id);
    for (auto& [pin, value] : exchange->before.ports)
      if (cascade->layer.at(pin.first) > reached) value = flight->before.ports.at(pin);
    for (const auto& edge : graph().edges)
      if (cascade->layer.at(edge.to.node) > reached && flight->before.wire.contains(edge.id))
        exchange->before.wire[edge.id] = flight->before.wire.at(edge.id);
  }
}
// Let the player follow a changed input on their own circuit, without grading it.
void Editor::show_input_flow(int previous) {
  if (s.settings.reduced || !s.guide || graph().edges.empty() || !s.folded.empty()) return clear_signal();
  last_check.reset();
  guide_started = SDL_GetTicksNS();
  begin_signal(previous);
}
void Editor::inspect() {
  showing_hint = false;
  notice.clear();
  can_restore = false;
  close_playback();
  const int previous = s.sample;
  s.inspect();
  sync_case_focus();
  reset_selection();
  focus_after_pass();
  ++inspection_count;
  connections.clear();
  // A check on the case already in flight can use the same wave. The
  // verdict is new, but neither the inputs nor their sound restart.
  if (exchange && cascade && sounded_layer < cascade->last && s.guide && !s.settings.reduced && previous == s.sample) {
    if (!last_check) last_check = guide_started / 1000000;
  } else {
    last_check = SDL_GetTicks();
    begin_signal(previous);
  }
  if (s.settings.reduced) {
    verdict_sound();
    cascade.reset();
  }
  save();
  std::printf("[check] passed=%d/%zu first_cx=%d edges=%d parts=%zu\n", s.verdict->passed,
              s.puzzle.cases.size(),
              s.verdict->first_counterexample ? *s.verdict->first_counterexample + 1 : 0, s.verdict->edges,
              s.history.now().operation_count());
  std::fflush(stdout);
}
void Editor::focus_after_pass() {
  if (!keyboard_focus || !s.passed() || !s.puzzle.in_tutorial()) return;
  focus = s.puzzle.id == "2-2" && !saved_sorter(true) ? "check" : "next-puzzle";
  mouse_after_focus = false;
}
void Editor::sync_case_focus() {
  if (!focus.starts_with("case-")) return;
  focus = "case-" + std::to_string(s.sample);
  mouse_after_focus = false;
}
void Editor::sample(int i, bool trace_change) {
  if (definition_edit) return;
  int count = s.puzzle.cases.size();
  int next = (i % count + count) % count;
  if (next != s.sample) {
    const int previous = s.sample;
    if (!trace_change) clear_signal();
    s.sample = next;
    sync_case_focus();
    if (trace_change) show_input_flow(previous);
    if (playback) {
      // Inputs change, but the layer order, selected path and fractional playhead do not.
      if (playback->playing) playback->toggle(SDL_GetTicksNS());
      playback->trace.values = evaluate(graph(), s.puzzle.cases[next].inputs);
    }
  }
  if (edge_id && !playback) {
    auto tr = evaluate(graph(), s.puzzle.cases[s.sample].inputs);
    std::printf("[case] %d selected_edge=%u value=%s\n", s.sample + 1, edge_id,
                tr.wire.contains(edge_id) ? number(tr.wire.at(edge_id)).c_str() : "—");
  }
  save();
}
void Editor::clear_board_motion() {
  removed.clear();
  piece_motion.clear();
  stock_times.clear();
  connections.clear();
  clear_signal();
}
void Editor::animate_node_changes(const Graph& before, const Graph& after, Uint64 now) {
  if (s.settings.reduced || after.nodes.size() == before.nodes.size()) return;
  // Undo, cut and paste consume or release the same individual marks as direct placement.
  if (!definition_edit) {
    auto delta = tray_usage(after);
    for (auto [kind, count] : tray_usage(before)) delta[kind] -= count;
    for (auto [kind, amount] : delta) {
      if (amount == 0) continue;
      auto& times = stock_times[kind];
      if (amount > 0) times.insert(times.begin(), amount, now);
      else
        times.erase(times.begin(), times.begin() + std::min(-amount, int(times.size())));
    }
  }
  if (after.nodes.size() > before.nodes.size()) return;
  std::optional<Trace> values;
  for (const auto& n : before.nodes) {
    if (after.find(n.id)) continue;
    PiecePose from;
    if (auto moving = piece_motion.extract(n.id)) from = moving.mapped().sample(now);
    bool active = false;
    if (n.kind == Kind::Relu && !definition_edit) {
      if (!values) values = evaluate(before, s.puzzle.cases[s.sample].inputs);
      active = values->node.contains(n.id) && values->node.at(n.id) > 0;
    }
    removed[n.id] = {n, {now, PieceMotion::Erase, from}, active};
  }
}
void Editor::undo(bool redo) {
  clear_cable_motion();
  if (draft) {
    remove();  // Undo the last provisional waypoint before touching graph history.
    return;
  }
  if (gesture != Gesture::None || armed || paste) {
    put_back();
    return;
  }
  close_playback();
  auto before = s.history.now();
  bool changed = redo ? s.history.redo() : s.history.undo();
  if (changed) {
    showing_hint = false;
    clear_signal();
    plugged = 0;
    const auto now = SDL_GetTicksNS();
    animate_node_changes(before, graph(), now);
    for (const auto& n : graph().nodes) {
      const auto* old = before.find(n.id);
      if (old && old->x == n.x && old->y == n.y) continue;
      PiecePose from{.shadow = 1};
      if (auto fading = removed.extract(n.id); fading && !fading.mapped().motion.finished(now))
        from = fading.mapped().motion.sample(now);
      else if (auto it = piece_motion.find(n.id); it != piece_motion.end() && !it->second.finished(now))
        from = it->second.sample(now);
      const float strength = old ? PieceMotion::landing_strength(screen(anchor(*old)), screen(anchor(n))) : 1;
      piece_motion[n.id] = {now, PieceMotion::Land, from, strength};
    }
    for (auto& e : graph().edges)
      if (std::find(before.edges.begin(), before.edges.end(), e) == before.edges.end()) {
        plugged = e.id;
        connections[plugged] = {now};
        break;
      }
    sound("restore");
    notice.clear();
    can_restore = false;
    reset_selection();
    s.folded.clear();
    save();
  }
}
void Editor::remove() {
  if (draft) {
    if (draft->replace || draft->bends.empty())
      put_back();
    else {
      draft->bends.pop_back();
      prime_cable_motion();
    }
    return;
  }
  if (gesture != Gesture::None) {
    cancel();
    return;
  }
  auto g = s.history.now();
  if (edge_id && bend >= 0) {
    auto& e = get_edge(g, edge_id);
    e.bends.erase(e.bends.begin() + bend);
    bend = -1;
  } else if (edge_id) {
    g = disconnect(g, edge_id).graph;
    reset_selection();
  } else if (node_id) {
    if (selection.size() > 1) {  // 묶음 삭제: 선택한 연산 조각을 한 번에 (undo 1회)
      for (NodeId id : selection) {
        auto e = remove_node(g, id);
        if (e.ok())
          g = std::move(e.graph);
      }
    } else {
      auto e = remove_node(g, node_id);
      if (!e.ok())
        return;
      g = std::move(e.graph);
    }
    reset_selection();
  } else
    return;
  apply(std::move(g));
  if (notice.empty()) say(s.text("Deleted", "삭제했어요"), true);
  sound("remove");
}
void Editor::arm(int i, bool saved) {
  auto previous = std::move(returning);
  const auto image = armed ? std::nullopt : displayed_pickup;
  cancel();
  reset_selection();
  Node n;
  if (saved) {
    if (i < 0 || i >= int(s.library.size()))
      return;
    n = saved_piece(s.library[i]);
  } else {
    auto kinds = tray_kinds();
    if (i < 0 || size_t(i) >= kinds.size()) return;
    n.kind = kinds[i];
    n.constant = n.kind == Kind::MulConst ? 1 : 0;
  }
  // 부족해도 집을 수 있다. 부족 종류·개수는 표시하고, 실제 차감은 놓을 때만 한다(§5).
  armed = n;
  if (keyboard_focus) {
    Pt at = drop_point();
    if (s.guide && !definition_edit && (s.puzzle.id == "1-2" || s.puzzle.id == "2-2") && n.kind == Kind::Sub) {
      const auto cue = tutorial_cue(evaluate(graph(), s.puzzle.cases[s.sample].inputs));
      if (cue.control == "part-0")
        if (auto target = tutorial_drop(cue.drop)) at = target->center();
    }
    key_drop = keyboard_drop(at);
  }
  pick();
  if (previous && !keyboard_focus && !s.settings.reduced &&
      elapsed_ms(pick_at, previous->start) < previous->duration) {
    if (previous->piece.kind == n.kind && previous->piece.definition == n.definition)
      displayed_pickup = pickup_start = image;
    else if (!previous->shelf)
      returning = std::move(previous);
  }
  dock_restore = s.drawer;        // 집기 전 독이 열려 있었으면 취소 시 재확장
  saved_at = 0;
  if (auto reason = place_shortfall(); !reason.empty())
    say(reason);
}
// 현재 그래프에 armed를 더하면 어떤 조각/선이 몇 개 부족한지. 가능하면 빈 문자열.
std::string Editor::place_shortfall() const {
  if (!armed || definition_edit)
    return {};
  Graph trial = s.history.now();
  Node n = *armed;
  n.id = trial.next_node;
  trial.nodes.push_back(n);
  if (auto error = stock_error(s.puzzle, trial, s.settings.language); !error.empty()) return error;
  auto counts = part_counts(trial);
  for (auto [k, count] : counts)
    if (!s.puzzle.part_limit.contains(k) || count > s.puzzle.part_limit.at(k)) {
      int over = count - (s.puzzle.part_limit.contains(k) ? s.puzzle.part_limit.at(k) : 0);
      return std::string(part_name(k, s.settings.language)) + s.text(" · ", " ") + std::to_string(over) + s.text(" over limit", "개 부족");
    }
  if (wire_cost(trial) > s.puzzle.max_edges)
    return s.text("Wires · ", "선 ") + std::to_string(wire_cost(trial) - s.puzzle.max_edges) + s.text(" over limit", "개 부족");
  return {};
}
std::map<Kind, int> Editor::held_parts() const {
  if (!armed && !paste) return {};
  if (paste) return tray_usage(paste->fragment);
  if (armed->circuit && (!s.puzzle.sorters || definition_edit)) return part_counts(*armed->circuit);
  return {{armed->kind, 1}};
}
Pt Editor::placement_point(Pt screen_pt) const {
  auto p = world(screen_pt);
  Pt snapped{std::round(p.x / 10) * 10, std::round(p.y / 10) * 10};
  // A centre snapped behind the header or tray can't be picked up again.
  const auto at = screen(snapped);
  if (at.y < kHeaderHeight && screen_pt.y >= kHeaderHeight) snapped.y += 10;
  if (over_tray_or_margin(at)) {
    const auto tray = tray_box();
    if (screen_pt.y <= tray.y) snapped.y -= 10;
    else if (screen_pt.x <= tray.x) snapped.x -= 10;
    else if (screen_pt.x >= tray.x + tray.w) snapped.x += 10;
  }
  return snapped;
}
Box Editor::preview_bounds(Pt at) const {
  if (armed) {
    auto box = node_bounds(*armed);
    box.x += (at.x - armed->x) * s.camera.z;
    box.y += (at.y - armed->y) * s.camera.z;
    return box;
  }
  if (!paste) return {};
  auto box = circuit_bounds(paste->fragment);
  box.x += (at.x - paste->origin.x) * s.camera.z;
  box.y += (at.y - paste->origin.y) * s.camera.z;
  return box;
}
Pt Editor::fit_preview(Pt at) const {
  auto box = preview_bounds(at);
  auto cursor = screen(at);
  auto shift = [&](float anchor, float edge, float size, float low, float high) {
    // For oversized groups keep the handle visible without distorting the circuit.
    if (size > high - low) return float((std::clamp(anchor, low, high) - anchor) / s.camera.z);
    float delta = (std::clamp(edge, low, high - size) - edge) / s.camera.z;
    if (!armed) return delta;
    return std::copysign(std::ceil(std::abs(delta) / 10) * 10, delta);
  };
  at.x += shift(cursor.x, box.x, box.w, 12, w - 12.f);
  at.y += shift(cursor.y, box.y, box.h, kHeaderHeight + 12, dock_box(true).y - 12);
  return at;
}
void Editor::place(Pt screen_pt) {
  setup_controls();
  if (!armed || !placement_area(screen_pt))
    return;
  if (auto reason = place_shortfall(); !reason.empty()) {  // 부족하면 부분 배치·차감 없이 유지
    say(reason);
    return;
  }
  Pt p = placement_point(screen_pt);
  Graph g = s.history.now();
  Node n = *armed;
  n.x = p.x;
  n.y = p.y;
  n.id = g.next_node++;
  g.nodes.push_back(n);
  if (!definition_edit && s.puzzle.sorters && n.circuit) s.tray_sorter_id = n.definition;
  if (dock_restore) s.drawer=false;
  const auto now = SDL_GetTicksNS();
  piece_motion[n.id] = {now, PieceMotion::Land, pickup_pose(now)};
  dock_restore = false;  // 정상 확정: 집기 전 독 복원 정보 폐기 (이후 Esc가 재확장으로 오인되지 않게)
  cancel();
  reset_selection();
  node_id = n.id;
  selection.insert(n.id);
  apply(std::move(g));
  sound("place");
}
namespace {
std::vector<NodeId> scope_nodes(const Editor& e, bool all) {
  if (!all)
    return {e.selection.begin(), e.selection.end()};
  std::vector<NodeId> ids;
  for (const auto& n : e.graph().nodes)
    if (n.kind != Kind::Input && n.kind != Kind::Output)
      ids.push_back(n.id);
  return ids;
}
struct NameText {
  std::string value;
  size_t length = 0;
};
NameText name_text(const std::string& value) {
  auto input = CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(value.data()),
                                       value.size(), kCFStringEncodingUTF8, false);
  if (!input) return {};
  auto text = CFStringCreateMutableCopy(nullptr, 0, input);
  CFRelease(input);
  CFStringTrimWhitespace(text);
  CFStringNormalize(text, kCFStringNormalizationFormC);
  NameText result;
  CFIndex end = CFStringGetLength(text);
  for (CFIndex i = 0; i < end; ++result.length)
    i += CFStringGetRangeOfComposedCharactersAtIndex(text, i).length;
  result.value.resize(CFStringGetMaximumSizeForEncoding(end, kCFStringEncodingUTF8) + 1);
  CFIndex bytes = 0;
  CFStringGetBytes(text, CFRangeMake(0, end), kCFStringEncodingUTF8, 0, false,
                   reinterpret_cast<UInt8*>(result.value.data()), result.value.size(), &bytes);
  result.value.resize(bytes);
  CFRelease(text);
  return result;
}
}  // namespace
void Editor::open_composer(bool all) {
  all = all || selection.empty();
  auto definition = [&](bool whole) -> std::optional<Graph> {
    // A certified puzzle retains its public inputs/outputs, including their order and aliases.
    if (whole && s.passed())
      return graph();
    return extract(graph(), scope_nodes(*this, whole));
  };
  auto extracted = definition(all);
  if (!extracted) {
    say(s.text("Select a circuit with an output.", "저장할 수 있는 구조가 아니에요"));
    return;
  }
  composer.emplace();
  std::set<std::string> used_names;
  for (const auto& saved : s.library)
    used_names.insert(name_text(saved.name).value);
  for (size_t i = 1; ; ++i) {
    auto suggested = (all && s.passed() && s.puzzle.id == "2-2" ? s.text("Sorter ", "정렬기 ") : s.text("Circuit ", "회로 ")) + std::to_string(i);
    if (!used_names.contains(suggested)) {
      composer->name = std::move(suggested);
      break;
    }
  }
  composer->graph = std::move(*extracted);
  composer->all = all;
  if (!selection.empty())
    composer->other_scope = definition(!all);
  menu(Page::Name);
}
float Editor::backdrop_opacity(Uint64 now) const {
  float goal = page == Page::None ? 0.f : 1.f;
  if (s.settings.reduced || !backdrop_started) return goal;
  if (now <= backdrop_started) return backdrop_from;
  float t = std::min((now - backdrop_started) / (goal ? 200.f : 120.f), 1.f);
  return goal + (backdrop_from - goal) * (1-t) * (1-t) * (1-t);
}

void Editor::menu(Page next, const std::string& err, std::optional<NodeId> invalid_field) {
  if (page == Page::None && next != Page::None) {
    end_search(); saved_at=0;
    modal_origin = focus;
    cancel();
    notice.clear();
  }
  if (page != next && (page == Page::None || next == Page::None)) {
    auto now = SDL_GetTicks();
    backdrop_from = backdrop_opacity(now);
    backdrop_started = now;
  }
  if (next != Page::None) backdrop_page = next;
  page = next;
  if (next == Page::None) {
    ignore_before = SDL_GetTicksNS();
    if (platform) platform->dismiss();
    focus = modal_origin;
    composer.reset();
    revision_review.reset();
    return;
  }
  if (!platform) return;
  PanelModel m;
  m.page = next;
  m.campaign = &s;
  m.error = err;
  m.invalid_field = invalid_field;
  if (next == Page::Puzzles)
    m.can_reuse = saved_sorter().has_value();
  m.settings = s.settings;
  m.can_go_home = can_go_home();
  if (next == Page::Name || next == Page::Rename)
    m.draft = &composer.value();
  if (next == Page::Revision) m.revision = &revision_review.value();
  if (next == Page::Delete && library_index < s.library.size()) {
    m.name = s.library[library_index].name;
  }
  platform->panel(m);
}
void Editor::switch_workspace(std::string id, int slot, OpenMode mode) {
  if (definition_edit || crop || composer || revision_review || export_busy) return;
  if (editing && platform) platform->blur_field();
  if (editing) return;
  if (mode == OpenMode::Resume && id == s.puzzle.id && slot == s.last_slot(id)) {
    menu(Page::None);
    if (!has_session || s.first_example) open_intro(Intro::Example, true);
    else if (intro) enter_board();
    return;
  }
  cancel();
  end_search();
  auto sorter = saved_sorter(true);
  if (!sorter) sorter = saved_sorter();
  Session next = s;
  std::string error;
  if (!next.open(id, slot, mode, w, h - kHeaderHeight, sorter ? s.library[*sorter].id : 0))
    error = s.text("Choose an empty draft or save a sorter first.", "빈 작업본이나 보관한 정렬기가 필요해요.");
  else {
    if (!s.books.contains(id) || (intro && intro->view == Intro::Map && !s.workspace(id, slot))) {
      next.first_example = id == "1-3" || id == "2-3" ? 3 : next.sample;
      // The first two cases are a reversed pair. End the demonstration on
      // the one that actually opens this player's ReLU, in either orientation.
      if (mode == OpenMode::Extend && next.sample < 2 && !next.settings.reduced)
        if (int start = sorter_start(next.history.now()); start >= 0) next.first_example = start;
    }
    if (!workspace_writable || !write_session(directory, next, false, error))
      error = s.text("Couldn't save. Your draft is still open. Check permissions and free space.", "저장하지 못해 현재 작업본을 유지했어요. 폴더 권한과 디스크 여유 공간을 확인해 주세요.");
  }
  if (!error.empty()) {
    if (page == Page::None) {
      say(error);
      notice_end = SDL_GetTicks() + 6000;
    } else menu(page, error);
    return;
  }

  s = std::move(next);
  guide_started = SDL_GetTicksNS();
  reset_selection();
  if (platform) platform->stop_sounds();
  board_node = 0;
  board_slot = -1;
  library_query.clear();
  auto index = s.puzzle.sorters ? saved_sorter() : std::nullopt;
  library_first = index && s.library.size() > 3 ? std::min(*index, s.library.size() - 3) : 0;
  dock_motion = {};
  tray_lift.clear();
  saved_at = pick_at = thumbnail_until = 0;
  displayed_sorter.reset();
  snap_target.reset();
  snap_at = drag_at = tray_frame = 0;
  drag_tilt = drag_speed = 0;
  plugged = 0;
  clear_board_motion();
  showing_hint = can_restore = false;
  notice.clear();
  hover.clear();
  modal_origin = keyboard_focus && index ? "reuse-chip" : "";
  menu(Page::None);
  fit_restored_terminals();
  if (s.first_example) {
    open_intro(Intro::Example, true);
    // Only the first handoff recalls the previous zero. A saved lesson
    // reopens directly on the input its player chose.
    if (mode == OpenMode::Extend && s.sample != intro->sample)
      intro->swap_ms = 1060 + intro->turn_ms();
  } else if (intro) enter_board();
}
void Editor::pick_stage(const std::string& id) {
  const auto& target = puzzle_for(id);
  if (!s.lock_reason(target, saved_sorter().has_value()).empty()) return;
  const bool forward = intro && intro->view == Intro::Map && s.passed() && s.puzzle.next == id;
  const int slot = forward ? s.next_slot() : s.last_slot(id);
  const bool fresh = !s.workspace(id, slot);
  auto mode = id == "2-2" && fresh && s.completed("2-1") ? OpenMode::Extend : OpenMode::Resume;
  const auto from = displayed_sorter;
  switch_workspace(id, slot, mode);
  if (intro && intro->first_visit && s.puzzle.id == id) sound("plug");
  if (!fresh || s.puzzle.id != id || !s.guide || s.settings.reduced) return;
  if (id == "3-1" && from)
    if (auto i = saved_sorter())
      returning = TrayReturn{saved_piece(s.library[*i]), *from, SDL_GetTicksNS(), 680, false, {}};
}

void Editor::action(const std::string& k, const std::string& value) {
  finish_board_entry();
  if (k == "lobby") {
    go_home();
    return;
  }
  if (k == "map" && page == Page::Puzzles) {
    menu(Page::None);
    open_intro(Intro::Map);
    return;
  }
  if (intro && page == Page::None && k != "accessible") {
    intro_action(k);
    return;
  }
  if ((gesture != Gesture::None || armed || draft || paste) &&
      (k == "save-circuit" || k == "check" || k == "next-puzzle" || k == "apply-revision"))
    return;
  if (k == "trace" || k.starts_with("trace-")) {
    playback_action(k);
    return;
  }
  if (playback && k != "accessible" && k != "cost" && k != "fullscreen" && !k.starts_with("case-"))
    close_playback();
  if (k == "capture" || k.starts_with("capture-")) {
    capture_action(*this,k,value);
    return;
  }
  if (export_busy) return;
  if (k == "constant-live" || k == "constant-done" || k == "constant-cancel" ||
      k == "constant-next" || k == "constant-previous") {
    if (!editing)
      return;
    if (k == "constant-cancel") {
      invalid_constant = false;
      field_closed_at = SDL_GetTicksNS();
      editing = 0;
      preview.reset();
      platform->dismiss();
      return;
    }
    auto v = parse_number(value);
    invalid_constant = !v;
    if (v) {
      preview = s.history.now();
      get_node(*preview, editing).constant = *v;
    } else
      preview.reset();
    if (k != "constant-live") {
      const auto from = editing;
      field_closed_at = SDL_GetTicksNS();
      editing = 0;
      platform->dismiss();
      invalid_constant = false;
      if (!v) say(s.text("Invalid number. Kept the previous value.", "숫자를 읽을 수 없어 기존 값을 유지했어요"));
      // 같은 값의 확정은 이력·저장·접힘 상태를 건드리지 않는다
      if (v && preview && !(*preview == s.history.now()))
        apply(*preview);
      else
        preview.reset();
      if (k == "constant-next" || k == "constant-previous")
        tab_constant(from, k == "constant-next" ? 1 : -1);
    }
    return;
  }
  if (k == "edit-command") {
    if (page!=Page::None || editing || searching || crop || paste || armed || draft ||
        gesture!=Gesture::None || !s.folded.empty()) return;
    if (value=="undo" || value=="redo") undo(value=="redo");
    else if (value=="selectAll") key(SDLK_A,SDL_KMOD_GUI);
    else if (value=="cut") clipboard_key(SDLK_X,SDL_KMOD_GUI);
    else if (value=="copy") clipboard_key(SDLK_C,SDL_KMOD_GUI);
    else if (value=="duplicate") clipboard_key(SDLK_D,SDL_KMOD_GUI);
    else if (value=="paste") clipboard_key(SDLK_V,SDL_KMOD_GUI);
    return;
  }
  if (k == "accessible") {
    if (page != Page::None || editing || gesture != Gesture::None) return;
    std::string id = value;
    setup_controls();
    if (std::any_of(controls.begin(), controls.end(), [&](const Control& c) { return c.id == id && c.enabled; })) {
      keyboard_focus = true;
      mouse_after_focus = false;
      focus = id;
      action(id);
    }
    return;
  }
  if (k == "error") {
    say(value);
    return;
  }
  if (k == "search") {
    if (definition_edit || !platform || crop || page != Page::None || editing) return;
    cancel();
    saved_at=0; s.drawer = true; searching = true; focus = "search";
    if (!library_search_box().w) dock_motion.sample(true, true, SDL_GetTicksNS());
    platform->search_field(library_search_box(), library_query, true);
    save(); return;
  }
  if (k == "search-change") {
    if (!searching) return;
    if (library_query == value) return;
    library_query = value;
    library_first = 0;
    return;
  }
  if (k == "search-finish") {
    end_search(); field_closed_at = SDL_GetTicksNS(); focus = "search";
    if (value == "next" || value == "previous") {
      // Keyboard traversal needs the destination card and its hit area on this frame.
      dock_motion.sample(true, true, SDL_GetTicksNS());
      tab_focus(value == "next" ? 1 : -1);
    }
    return;
  }
  if (k == "exit-definition" && definition_edit) {
    if (s.history.now() != definition_edit->puzzle.library[definition_edit->index].graph)
      menu(Page::LeaveDefinition);
    else action("discard-definition");
    return;
  }
  if (k == "discard-definition" && definition_edit) {
    auto original = std::move(definition_edit->puzzle);
    original.settings = s.settings;
    menu(Page::None); restore_puzzle(std::move(original)); return;
  }
  if (k == "back" || k == "close") {
    if (k == "back" && (page == Page::Display || page == Page::Sound || page == Page::Controls))
      menu(Page::Settings);
    else if (k == "back" && page == Page::Restart)
      menu(Page::Puzzles);
    else
      menu(Page::None);
    return;
  }
  if (k == "display") {
    menu(Page::Display);
    return;
  }
  if (k == "sound-page") {
    menu(Page::Sound);
    return;
  }
  if (k == "controls") {
    menu(Page::Controls);
    return;
  }
  if (k == "language") {
    if (page != Page::Settings || (value != "ko" && value != "en")) return;
    s.settings.language = value == "ko" ? Language::Korean : Language::English;
    if (platform) platform->set_language(s.settings.language);
    if (intro) {
      intro->departing.clear();
      intro->lock.clear();
    }
    notice.clear();
    save(true);
    menu(Page::Settings);
    return;
  }
  if (k == "grid" || k == "motion" || k == "sound" || k == "volume" || k == "music" ||
      k == "music-volume" || k == "music-track" || k == "defaults") {
    auto& st = s.settings;
    if (k == "grid")
      st.grid = !st.grid;
    else if (k == "motion")
      st.reduced = !st.reduced;
    else if (k == "sound")
      st.sound = !st.sound;
    else if (k == "volume")
      st.volume = std::clamp(std::stoi(value), 0, 100);
    else if (k == "music")
      st.music = !st.music;
    else if (k == "music-volume")
      st.music_volume = std::clamp(std::stoi(value), 0, 100);
    else if (k == "music-track")
      st.music_track = std::clamp(std::stoi(value), 0, int(songs.size()));
    else if (page == Page::Display) {
      st.grid = true;
      st.reduced = platform->reduce_motion();
    } else {
      const Settings defaults;
      st.sound = defaults.sound;
      st.music = defaults.music;
      st.volume = defaults.volume;
      st.music_volume = defaults.music_volume;
      st.music_track = defaults.music_track;
    }
    if (st.reduced) backdrop_started = 0;
    save(true);
    menu(page);
    return;
  }
  if (k == "sample") {
    sound("pass");
    return;
  }
  if (k.starts_with("guide-")) {
    if (page != Page::None || definition_edit || crop) return;
    if (k == "guide-example") {
      open_intro(s.puzzle.id == "3-1" && s.passed() ? Intro::Review : Intro::Example);
    } else if (k == "guide-compare") {
      if (auto i = comparison_case(); i >= 0) sample(i, true);
    } else if (k == "guide-hint") {
      showing_hint = !showing_hint;
    } else {
      showing_hint = false;
      s.guide = !s.guide;
      focus = s.guide ? "guide-close" : "guide-open";
      save();
    }
    return;
  }
  if (k == "next-puzzle") {
    if (page != Page::None || definition_edit || !s.passed()) return;
    if (s.puzzle.id == "2-2" && !saved_sorter(true)) return;
    open_intro(Intro::Map);
    return;
  }
  if (k == "reuse-chip") {
    if (auto index = saved_sorter(); s.puzzle.sorters && index) arm(int(*index), true);
    return;
  }
  if (k.starts_with("open-") || k.starts_with("slot-")) {
    if (page != Page::Puzzles && page != Page::None) return;
    for (const auto& p : campaign()) {
      if (k == "open-" + p.id) {
        pick_stage(p.id);
        return;
      }
      for (int i = 0; i < kSlots; ++i)
        if (k == "slot-" + p.id + "-" + char('A' + i)) {
          switch_workspace(p.id, i);
          return;
        }
    }
    return;
  }
  if (k == "extend") {
    if (page == Page::Puzzles) switch_workspace("2-2", s.empty_slot("2-2"), OpenMode::Extend);
    return;
  }
  if (k.starts_with("copy-to-")) {
    if (page == Page::Puzzles) switch_workspace(s.puzzle.id, k.back() - 'A', OpenMode::Duplicate);
    return;
  }
  if (k == "restart" && !definition_edit) {
    menu(Page::Restart);
    return;
  }
  if (k == "confirm-restart") {
    if (page == Page::Restart) switch_workspace(s.puzzle.id, s.last_slot(s.puzzle.id), OpenMode::Restart);
    return;
  }
  if ((k == "check" || k == "save-circuit") && definition_edit) { edit_definition_ports(); return; }
  if (k == "save-circuit") {  // ⌘G / 회로 저장: 선택 범위(없으면 전체)를 부분 저장. 통과 불필요.
    open_composer(false);
    return;
  }
  if (k == "apply-revision") {
    if (page != Page::None || definition_edit || selection.empty())
      return;
    revision_review = review_revision(s, selection);
    if (revision_review)
      menu(Page::Revision);
    return;
  }
  if (k == "confirm-revision") {
    if (page != Page::Revision || !revision_review)
      return;
    const auto& shown = *revision_review;
    if (selection != shown.selected || definition_edit) {
      menu(Page::None);
      say(s.text("Select the parts to update again.", "변경할 배치본을 다시 선택하세요."));
      return;
    }
    auto live = review_revision(s, shown.selected);
    if (!live) {
      menu(Page::None);
      say(s.text("No newer revision for this part.", "이 배치본에 적용할 수정본이 없어요."));
      return;
    }
    if (live->before != shown.before || live->definitions != shown.definitions ||
        live->wire_limit != shown.wire_limit || live->part_limits != shown.part_limits) {
      revision_review = std::move(live);
      menu(Page::Revision, s.text("The board or revision changed. Compare them again.", "작업대나 수정본이 바뀌었어요. 다시 비교해 주세요."));
      return;
    }
    if (!live->candidate || !live->error.empty())
      return;
    Session next = s;
    next.history.apply({std::move(*live->candidate)});
    next.folded.clear();
    std::string reason;
    if (!workspace_writable || !write_session(directory, next, false, reason)) {
      menu(Page::Revision, s.text("Couldn't save. Try applying the update again.", "저장하지 못했어요. 다시 적용해 주세요."));
      return;
    }
    int delta = wire_cost(next.history.now()) - wire_cost(s.history.now());
    s = std::move(next);
    menu(Page::None);
    say(s.text("Updated", "변경 내용을 적용했어요") +
            (delta ? std::string(s.text(" · Wires ", " · 선 ")) + (delta > 0 ? "+" : "") + std::to_string(delta) : ""),
        true);
    return;
  }
  if (k == "fold-toggle" && composer) {
    composer->fold_after = !composer->fold_after;
    return;
  }
  if (k == "save") {
    if (!composer || (page != Page::Name && page != Page::Rename))
      return;
    const auto name = name_text(value);
    const auto& n = name.value;
    if (n.empty() || name.length > 24) {
      menu(page, n.empty() ? s.text("Enter a name.", "이름을 입력하세요.") : s.text("Use up to 24 characters.", "회로 이름은 24자 안으로 입력하세요."), 0);
      return;
    }
    Graph definition = composer->graph;
    std::set<std::pair<Kind, std::string>> labels;
    for (auto& port : definition.nodes) {
      if (port.kind != Kind::Input && port.kind != Kind::Output)
        continue;
      auto label = name_text(port.port_label());
      if (label.value.empty() || label.length > 16) {
        menu(page, label.value.empty() ? s.text("Enter a name for every pin.", "빈 단자 이름이 있어요.") : s.text("Use up to 16 characters per pin.", "단자 이름은 16자 안으로 입력하세요."), port.id);
        return;
      }
      if (!labels.emplace(port.kind, label.value).second) {
        menu(page, std::string(port.kind == Kind::Input ? s.text("Input ‘", "입력 ‘") : s.text("Output ‘", "출력 ‘")) + label.value + s.text("’ is already in use.", "’ 이름이 겹쳐요."), port.id);
        return;
      }
      if (port.label)
        port.label = std::move(label.value);
    }
    for (size_t i = 0; i < s.library.size(); ++i)
      if (name_text(s.library[i].name).value == n && (page != Page::Rename || i != library_index)) {
        menu(page, s.text("That name is taken.", "이미 쓰는 이름이에요."), 0);
        return;
      }
    Session candidate = definition_edit ? definition_edit->puzzle : s;
    candidate.settings = s.settings;
    if (page == Page::Rename) {
      auto& stored = candidate.library.at(library_index);
      if (candidate.folded == stored.name)
        candidate.folded = n;
      stored.name = n;
      stored.graph = std::move(definition);
      ++stored.revision;  // 정의 수정: revision 증가 (배치본은 자동으로 바뀌지 않음)
    } else {
      std::uint32_t def_id = candidate.next_definition++;  // 새 정의 id
      if (composer->fold_after) {
        auto folded = fold(s.history.now(), scope_nodes(*this, composer->all));
        if (!folded) {
          menu(page, s.text("Folding this selection would create a loop.", "이 부분은 접으면 순환이 생겨 접을 수 없어요."));
          return;
        }
        auto& chip = folded->nodes.back();
        chip.name = n;
        chip.circuit = std::make_shared<Graph>(definition);
        chip.definition = def_id;  // 접어 만든 칩도 정의를 가리킨다
        chip.revision = 1;
        if (composer->all && s.passed()) {
          // fold() numbers boundary slots by encounter; a certified snapshot uses puzzle order.
          std::map<NodeId, int> slots;
          int input = 0, output = 0;
          for (const auto& pin : definition.nodes) {
            if (pin.kind == Kind::Input) slots[pin.id] = input++;
            if (pin.kind == Kind::Output) slots[pin.id] = output++;
          }
          for (auto& edge : folded->edges) {
            if (edge.to.node == chip.id) edge.to.index = slots.at(edge.from.node);
            if (edge.from.node == chip.id) edge.from.index = slots.at(edge.to.node);
          }
        }
        if (!stock_error(s.puzzle, *folded, s.settings.language).empty()) {
          menu(page, s.text("This stage doesn't allow that fold. Save it with Fold turned off.", "이 문제에서는 이렇게 접을 수 없어요. 접기를 끄고 보관만 해 주세요."));
          return;
        }
        candidate.history.apply({std::move(*folded)});
        candidate.checked.reset();
        candidate.verdict.reset();
        if (composer->all && s.passed()) candidate.inspect();
      }
      Saved entry{n, s.puzzle.id, std::move(definition)};
      entry.id = def_id;
      entry.revision = 1;
      candidate.library.push_back(std::move(entry));
      candidate.drawer = true;
    }
    std::string reason;
    if (!workspace_writable || !write_session(directory, candidate, false, reason)) {
      menu(page, s.text("Couldn't save the circuit. Check the save folder.", "회로를 저장할 수 없어요. 저장 폴더를 확인해 주세요."));
      return;
    }
    sound("save");
    const bool updated = definition_edit.has_value();
    const size_t index = updated ? definition_edit->index : candidate.library.size() - 1;
    auto origin = platform ? platform->composer_origin() : std::nullopt;
    menu(Page::None);
    if (updated) {
      restore_puzzle(std::move(candidate));
    } else {
      s = std::move(candidate);
      cancel();
      reset_selection();
    }
    // Preserve a useful filter on edit, but never animate a save into an invisible card.
    auto matches = library_matches();
    if (!updated || std::find(matches.begin(), matches.end(), index) == matches.end()) {
      library_query.clear();
      library_first = std::min(index, s.library.size() > 3 ? s.library.size() - 3 : 0);
    }
    saved_origin = origin.value_or(Pt{w / 2.f, h / 2.f - 13});
    saved_definition = s.library[index].id;
    saved_at = s.settings.reduced ? 0 : SDL_GetTicksNS();
    if (keyboard_focus) {
      if (!updated && saved_sorter(true) == index) {
        focus = "next-puzzle";
      } else if (s.drawer) {
        dock_motion.sample(true, true, SDL_GetTicksNS());
        focus = "chip-" + std::to_string(index);
      }
    }
    return;
  }
  if (k == "delete") {
    auto before = s;
    if (s.folded == s.library.at(library_index).name)
      s.folded.clear();
    s.library.erase(s.library.begin() + library_index);
    std::string reason;
    if (!workspace_writable || !write_session(directory, s, false, reason)) {
      s = std::move(before);
      menu(page, s.text("Couldn't delete the circuit. Check the save folder.", "삭제를 저장할 수 없어요. 저장 폴더를 확인해 주세요."));
      return;
    }
    auto count = library_matches().size();
    library_first = std::min(library_first, count > 3 ? count - 3 : 0);
    menu(Page::None);
    // The source card no longer exists; its numeric index may now refer to a different circuit.
    focus = s.drawer ? "search" : "dock";
    return;
  }
  if (k == "puzzles") {
    if (definition_edit || crop || page != Page::None) return;
    menu(Page::Puzzles);
    return;
  }
  if (k == "settings") {
    menu(Page::Settings);
    return;
  }
  if (k == "fullscreen") {
    SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
    return;
  }
  if (k == "check") {
    if (!s.folded.empty()) {
      s.folded.clear();
      save();
    } else if (s.passed() && !s.puzzle.introductory()) {
      open_composer(true);
    } else
      inspect();
    return;
  }
  if (k == "dock") {
    if (definition_edit) return;
    hover.clear();
    end_search();
    const bool open = armed || !s.drawer;
    if (armed) cancel();
    s.drawer = open;
    save();
    return;
  }
  if (k == "undo" || k == "restore" || k == "redo") {
    notice.clear();
    undo(k == "redo");
    return;
  }
  if (k == "remove") {
    remove();
    return;
  }
  if (k == "cost") {
    say(s.text("Wires ", "선 ") + std::to_string(wire_cost(graph())) + " / " + std::to_string(s.puzzle.max_edges));
    return;
  }
  if (k == "previous" || k == "next") {
    scroll_library(k == "next" ? 1 : -1);
    return;
  }
  auto dash = k.find('-');
  if (dash == k.npos)
    return;
  auto type = k.substr(0, dash);
  int i = std::stoi(k.substr(dash + 1));
  if (type == "case") {
    sample(i);
    return;
  }
  if (type == "part" || type == "chip") {
    arm(i, type == "chip");
    picked_from_shelf = type == "chip" && armed.has_value();
    return;
  }
  library_index = i;
  if (type == "edit") {
    enter_definition(library_index);
  } else if (type == "forget")
    menu(Page::Delete);
}
bool Editor::over_tray_or_margin(Pt p) const {
  const auto tray = tray_box();
  return p.y >= tray.y && p.y < h && p.x >= tray.x && p.x <= tray.x + tray.w;
}
bool Editor::on_board(Pt p) const {
  if (p.y < kHeaderHeight || p.y >= h || p.x < 0 || p.x >= w || history_box().has(p) || inspection_box().has(p))
    return false;
  // A folding library can't swallow a release on a newly exposed part of the board.
  if (armed) return !over_tray_or_margin(p);
  const auto tray = tray_box();
  const auto tools = playback || p.y < tray.y ? dock_box() : tray;
  return !tools.w || !tools.has(p);
}
bool Editor::placement_area(Pt p) const {
  return on_board(p) && std::none_of(controls.begin(), controls.end(),
                                     [&](const Control& c) { return c.box.has(p); });
}
void Editor::drop_wire(Pt q, bool dragged) {
  if (auto pin = snap_port(q)) {
    // A common first attempt is to pull a new wire onto a filled square.
    // Leave the old wire selected and the pointer free to pick up that end.
    if (!finish_wire(*pin) && !draft->replace && draft->bends.empty() && pin->side == Side::In) {
      if (const auto* occupied = graph().edge_into(*pin)) {
        edge_id = occupied->id;
        cancel();
      }
    }
    return;
  }
  if (draft->replace) return;
  // Returning to the starting pin cancels. Dropping on another terminal of
  // the same kind must never hide a waypoint underneath that terminal.
  if (auto handle = wire_handle(q)) {
    if (*handle == draft->fixed) put_back();
    else finish_wire(*handle);
    return;
  }
  if (dragged) return;  // Only a deliberate click adds a waypoint.
  const auto& g = graph();
  if (std::any_of(g.nodes.begin(), g.nodes.end(), [&](const auto& n) { return body_hit(n, q); })) return;
  draft->bends.push_back({std::round(q.x), std::round(q.y), shift});
  prime_cable_motion();
}
Graph Editor::connected_graph(PortRef tip) const {
  const Graph& original = s.history.now();
  if (draft->replace) {
    Graph g = original;
    auto& held = get_edge(g, draft->replace);
    if (auto* other = swap_partner(tip))
      std::swap(held.to, get_edge(g, other->id).to);
    else if (tip != draft->fixed && tip != draft->socket)
      held = draft->connection(tip, shift);
    return g;
  }
  auto cable = draft->connection(tip, shift);
  auto edit = connect(original, cable.from, cable.to);
  auto& edge = edit.graph.edges.back();
  edge.bends = std::move(cable.bends);
  edge.axis = cable.axis;
  return std::move(edit.graph);
}
bool Editor::finish_wire(PortRef tip) {
  if (!draft)
    return false;
  if (const char* reason = wire_rejection(tip)) {
    rejected = port(*graph().find(tip.node), tip.side, tip.index);
    rejected_at = SDL_GetTicksNS();
    sound("reject");
    say(reason);
    return false;
  }
  if (draft->replace && (tip == draft->fixed || tip == draft->socket)) {
    put_back();
    return true;
  }
  auto g = connected_graph(tip);
  const auto* other = swap_partner(tip);
  const EdgeId partner = other ? other->id : 0;
  const EdgeId connected = draft->replace ? draft->replace : g.edges.back().id;
  if (partner || tip.side != draft->seeking()) moving_draft.reset();
  apply(std::move(g));
  attach_draft_motion(connected);
  if (partner) moving_cables.erase(partner);
  draft.reset();
  snap_target.reset();
  gesture = Gesture::None;
  reset_selection();
  plugged = connected;
  connections[connected] = {SDL_GetTicksNS(), tip.side};
  if (partner) connections[partner] = connections[connected];
  sound(partner ? "swap" : "connect");
  return true;
}
void Editor::down(Pt p, int clicks, SDL_Keymod mod) {
  finish_board_entry();
  rejected_at = 0;
  pressed_control.clear();
  keyboard_focus = false;
  key_drop.reset();
  mouse = start = p;
  moved = false;
  placed_on_down = false;
  shift = mod & SDL_KMOD_SHIFT;
  if (page != Page::None || export_busy)
    return;
  if (intro) {
    // A second click on the previous page cannot skip the newly opened example.
    if (clicks > 1 && !mouse_after_focus) return;
    // While the dots are still part of the logo, their future table cells aren't targets yet.
    if (intro->skip_logo()) {
      mouse_after_focus = false;
      return;
    }
    mouse_after_focus = true;
    setup_controls();
    for (const auto& c : controls) {
      if (!c.box.has(p)) continue;
      if (c.enabled) pressed_control = c.id;
      else if (intro->view == Intro::Map) {
        intro->lock = c.id;
        intro->lock_since = -1;  // An intentional press reveals the prerequisite immediately.
      }
      break;
    }
    return;
  }
  if (editing) {
    if (constant_field.has(world(p)))
      return;
    platform->blur_field();
    if (editing)  // The native editor can decline to resign first responder.
      return;
  }
  if (searching) {
    if (library_search_box().has(p)) return;
    end_search();
  }
  setup_controls();
  // The second press of one double-click still belongs to the inspection.
  const bool repeat_check = clicks > 1 && last_check && !definition_edit && s.passed();
  if (tutorial_check_at(p)) {
    if (repeat_check) return;
    focus = "check";
    action("check");
    return;
  }
  if (paste && placement_area(p)) {
    paste->at = world(p);
    commit_paste();
    placed_on_down = true;
    return;
  }
  if (paste) {
    // Undo during a preview dismisses the preview, just like Command-Z.
    bool history = std::any_of(controls.begin(), controls.end(), [&](const auto& c) {
      return (c.id == "undo" || c.id == "redo" || c.id == "restore") && c.box.has(p);
    });
    cancel();
    if (history) return;
  }
  for (auto it = controls.rbegin(); it != controls.rend(); ++it)
    if (it->box.has(p)) {
      if (repeat_check && (it->id == "next-puzzle" || it->id == "check")) return;
      bool tray = it->number_key || it->id.starts_with("chip-");
      // 재고 0인 트레이도 집어서 부족 이유를 볼 수 있어야 한다(마우스·키보드 동일).
      if (it->enabled || tray) {
        if (it->id == "capture-save" || it->id == "capture-thumbnail" || it->id == "lobby" ||
            it->id == "guide-compare" || it->id == "guide-example" || it->id == "guide-hint") {
          pressed_control = it->id;
          return;
        }
        focus = it->id;
        // A fast click may precede the first frame that would have recorded the hover.
        if (it->id == "check") {
          hover = it->id;
          hover_start = SDL_GetTicks();
        }
        const auto slot = it->number_key ? std::optional(it->box) : std::nullopt;
        action(it->id);
        if (armed && tray) {
          pickup_slot = slot;
          gesture = Gesture::Place;
        }
      }
      return;
    }
  focus.clear();
  if (crop) {
    capture_down(*this,p);
    return;
  }
  if (!on_board(p)) return;
  auto q = world(p);
  grab_world = q;
  if (playback) {
    playback_hit(q);
    return;
  }
  const Graph& g = s.history.now();
  if (armed) {
    place(p);
    placed_on_down = true;
    return;
  }
  if (!s.folded.empty()) {
    const auto ports = std::max(s.puzzle.input_names.size(), s.puzzle.output_names.size());
    if (std::abs(q.x - w / 2.f) <= kChipBodyWidth / 2 + 4 &&
        std::abs(q.y - (h - kHeaderHeight) / 2.f) <= chip_body_height(int(ports)) / 2 + 4) {
      s.folded.clear();
      save();
      return;
    }
    gesture = Gesture::Pan;
    prior_camera = s.camera;
    return;
  }
  if (draft) {
    drop_wire(q, false);
    placed_on_down = true;
    return;
  }
  if (auto pin = wire_handle(q)) {
    if (pin->side == Side::In && g.edge_into(*pin)) {
      // A click reads the cable. Only a deliberate pull unplugs it.
      pressed_socket = *pin;
      gesture = Gesture::Reconnect;
    } else {
      start_wire(*pin);
      gesture = Gesture::Draft;
    }
    return;
  }
  if (edge_id) {
    const auto& e = *std::find_if(g.edges.begin(), g.edges.end(), [&](auto& x) { return x.id == edge_id; });
    for (int i = 0; i < int(e.bends.size()); ++i) {
      auto b = e.bends[i];
      Pt pos{float(b.x), float(b.y)};
      if (dist(screen(pos), p) <= 10) {
        bend = i;
        if (mod & SDL_KMOD_ALT) {
          remove();
          return;
        }
        gesture = Gesture::Bend;
        original = pos;
        return;
      }
    }
  }
  for (auto it = g.nodes.rbegin(); it != g.nodes.rend(); ++it)
    if (body_hit(*it, q)) {
      if (it->kind == Kind::Input || it->kind == Kind::Output) {
        // Shift leaves fixed IO out of the existing group. A normal drag still repositions it.
        if (shift) return;
        reset_selection();
        node_id = it->id;
        gesture = Gesture::Move;
        return;
      }
      if (shift) {  // Shift 클릭: 선택 토글
        if (selection.count(it->id)) {
          selection.erase(it->id);
          node_id = selection.empty() ? 0 : *selection.begin();
        } else {
          selection.insert(it->id);
          node_id = it->id;
        }
        edge_id = 0;
        bend = -1;
        return;
      }
      edge_id = 0;
      bend = -1;
      if (!selection.count(it->id)) {  // 선택 밖 조각 클릭: 단일 선택으로 전환
        selection.clear();
        selection.insert(it->id);
      }
      node_id = it->id;  // 이미 선택된 묶음 안이면 묶음 유지
      if (selection.size() == 1 && (it->kind == Kind::AddConst || it->kind == Kind::MulConst) &&
          constant_slot(*it).has(q)) {
        gesture = Gesture::Constant;
        return;
      }
      gesture = Gesture::Move;
      pick();
      return;
    }
  for (auto it = g.edges.rbegin(); it != g.edges.rend(); ++it) {
    auto hit = closest(displayed_cable(g, *it), q);
    if (hit.distance > 8 / s.camera.z)
      continue;
    reset_selection();
    edge_id = it->id;
    if (mod & SDL_KMOD_ALT) {
      remove();
      return;
    }
    original = hit.point;
    if (clicks == 2) {
      auto changed = g;
      auto& e = get_edge(changed, edge_id);
      bend = hit.bend;
      bool axis = hit.bend < e.bends.size() ? e.bends[hit.bend].axis : e.axis;
      e.bends.insert(e.bends.begin() + bend, {original.x, original.y, axis});
      apply(std::move(changed));
      return;
    }
    // Preserve the span the player actually caught, even if the cable is still settling.
    bend = int(hit.bend);
    gesture = Gesture::WireShape;
    return;
  }
  if (shift) {  // Add enclosed nodes to the existing selection only on release.
    edge_id = 0;
    bend = -1;
    gesture = Gesture::Marquee;
    original = q;
    marquee = Box{q.x, q.y, 0, 0};
    return;
  }
  reset_selection();
  gesture = Gesture::Pan;
  prior_camera = s.camera;
}
void Editor::move(Pt p, Uint64 at) {
  if (intro || !pressed_control.empty()) {
    if (p.x != mouse.x || p.y != mouse.y) mouse_after_focus = true;
    mouse = p;
    return;
  }
  if (p.x != mouse.x || p.y != mouse.y) {
    key_drop.reset();
    mouse_after_focus = true;
    if (armed || (draft && focus == "board")) keyboard_focus = false;
  }
  if (gesture == Gesture::Move || armed) {
    // Several samples can arrive in one frame. Measure velocity in event time.
    float ms = std::max(1.f, elapsed_ms(at, drag_at));
    float target = std::clamp((p.x - mouse.x) / ms * .03f, -.055f, .055f);
    drag_tilt = std::lerp(target, drag_tilt, std::exp(-ms / 24.f));
    // Let the stock label return only once the player has slowed down to aim.
    const float speed = std::min(1.f, dist(p, mouse) / ms);
    drag_speed = std::lerp(speed, drag_speed, std::exp(-ms / (speed > drag_speed ? 24.f : drag_settle_ms)));
    drag_at = at;
  }
  if (playback && playback->scrubbing) {
    mouse = p;
    scrub(p.x);
    return;
  }
  if (paste) {
    if (p.x != mouse.x || p.y != mouse.y) paste->at = world(p);
    mouse = p;
    return;
  }
  mouse = p;
  if (page != Page::None || editing)
    return;
  if (crop) {
    capture_move(*this,p);
    return;
  }
  // A slight wobble on the source is still a click. Once a drag starts, returning cancels it.
  const bool wire = gesture == Gesture::Reconnect || gesture == Gesture::Draft;
  const float threshold = gesture == Gesture::Place ? 6.f : wire ? 5.f : 3.f;
  if (!moved && dist(p, start) <= threshold) return;
  moved = true;
  auto q = world(p);
  if (gesture == Gesture::Pan) {
    s.camera.x = prior_camera.x + p.x - start.x;
    s.camera.y = prior_camera.y + p.y - start.y;
    return;
  }
  const Graph& g = s.history.now();
  if (holding_socket()) start_wire(pressed_socket);
  float dx = q.x - grab_world.x, dy = q.y - grab_world.y;
  if (gesture == Gesture::Marquee) {
    marquee = Box{std::min(original.x, q.x), std::min(original.y, q.y), std::abs(q.x - original.x),
                  std::abs(q.y - original.y)};
    return;
  }
  if (gesture == Gesture::Constant) {
    // Click edits the number. Dragging past the normal threshold carries the gate.
    gesture = Gesture::Move;
    pick();
  }
  if (gesture == Gesture::Move) {
    if (!preview) prime_cable_motion();
    preview = translated_selection(*this, dx, dy);
    return;
  }
  if (gesture != Gesture::Bend && gesture != Gesture::WireShape)
    return;
  if (!preview) {
    preview = g;
    if (gesture == Gesture::WireShape) {
      auto& e = get_edge(*preview, edge_id);
      bool axis = size_t(bend) < e.bends.size() ? e.bends[bend].axis : e.axis;
      e.bends.insert(e.bends.begin() + bend, {original.x, original.y, axis});
    }
    // Seed the newly inserted bend at the original grab point before moving it.
    prime_cable_motion();
  }
  if (shift) {
    if (std::abs(dx) >= std::abs(dy))
      dy = 0;
    else
      dx = 0;
  }
  auto& b = get_edge(*preview, edge_id).bends[bend];
  b.x = std::round(original.x + dx);
  b.y = std::round(original.y + dy);
}
void Editor::edit_constant(const Node& n) {
  if (!platform) return;
  editing = n.id;
  notice.clear();
  can_restore = false;
  auto center = constant_slot(n).center();
  auto start = exact_number(n.constant);
  // Menlo 16 is monospaced. The Unicode minus occupies one character.
  auto glyphs = start.size() - (start.starts_with("−") ? 2u : 0u);
  float width = std::max(90.f, 16 + 10.f * glyphs);
  constant_field = {center.x - width / 2, center.y - 13.5f, width, 27};
  platform->field(reveal_constant(), start, float(s.camera.z));
}
Box Editor::reveal_constant() {
  // Move the camera, keeping the AppKit field and the recess on the same gate.
  auto& camera = s.camera;
  float z = camera.z, width = constant_field.w * z, height = constant_field.h * z;
  Pt origin = screen({constant_field.x, constant_field.y});
  auto dock = dock_box();
  float x = std::clamp(origin.x, 10.f, std::max(10.f, w - width - 10));
  float bottom = x < dock.x + dock.w && x + width > dock.x ? dock.y : inspection_box().y;
  float y = std::clamp(origin.y, kHeaderHeight + 10.f, std::max(kHeaderHeight + 10.f, bottom - height - 8));
  camera.x += x - origin.x;
  camera.y += y - origin.y;
  return {x, y, width, height};
}
void Editor::up(Pt p, Uint64 at) {
  // A drag can leave the button and come back. Only the final position commits the click.
  if (intro || !pressed_control.empty()) {
    mouse = p;
    std::string pressed;
    pressed.swap(pressed_control);
    if (!pressed.empty() && page == Page::None && !editing && !export_busy) {
      setup_controls();
      auto hit = std::find_if(controls.rbegin(), controls.rend(),
                              [&](const Control& c) { return c.box.has(p); });
      if (hit != controls.rend() && hit->enabled && hit->id == pressed) {
        if (!intro) focus = pressed;
        action(pressed);
      }
    }
    return;
  }
  if (playback && playback->scrubbing) {
    mouse = p;
    scrub(p.x);
    playback->scrubbing = false;
    return;
  }
  // A release can carry a new position even if SDL delivered no intervening motion.
  if (!crop && gesture != Gesture::None && (p.x != mouse.x || p.y != mouse.y)) move(p, at);
  mouse = p;
  if (page != Page::None || editing || placed_on_down)
    return;
  auto kind = gesture;
  gesture = Gesture::None;
  if (crop) {
    capture_move(*this, p);
    crop_drag_origin.reset();
    moved=false;
    return;
  }
  if (kind == Gesture::Constant) {
    auto n = graph().find(node_id);
    if (n && !moved && constant_slot(*n).has(world(p))) {
      edit_constant(*n);
    }
    return;
  }
  if (kind == Gesture::Place) {
    if (moved) {
      setup_controls();
      if (placement_area(p))
        place(p);
      else
        put_back();
    }
    return;
  }
  if (kind == Gesture::Move || kind == Gesture::WireShape || kind == Gesture::Bend) {
    if (kind == Gesture::Move) release_moving(moved);
    if (preview)
      apply(*preview);
    else if (kind == Gesture::WireShape)
      bend = -1;
    if (kind == Gesture::Move && !moved && node_id && s.current() && graph().find(node_id)->kind == Kind::Output) {
      auto output = node_id;
      playback_action("trace");
      if (playback) playback->select(graph(), output);
      return;
    }
    if (kind == Gesture::Move && moved && node_id) sound("place");
    return;
  }
  if (kind == Gesture::Marquee) {  // 사각 선택: 몸체가 완전히 들어간 연산 조각을 추가
    if (marquee) {
      Box m = *marquee;
      for (auto& n : s.history.now().nodes) {
        if (n.kind == Kind::Input || n.kind == Kind::Output)
          continue;  // 고정 입출력 제외
        auto b = body_box(n);
        if (b.x >= m.x && b.y >= m.y && b.x + b.w <= m.x + m.w && b.y + b.h <= m.y + m.h)
          selection.insert(n.id);
      }
      node_id = selection.empty() ? 0 : *selection.begin();
    }
    marquee.reset();
    return;
  }
  if (kind == Gesture::Pan) {
    if (moved)
      save();
    else if (playback)
      playback->select(graph(), 0);
    return;
  }
  if (kind == Gesture::Reconnect && !moved) {
    reset_selection();
    if (const auto* old = graph().edge_into(pressed_socket)) edge_id = old->id;
    return;
  }
  // At close spacing two distinct pins can be inside the 5 pt drag threshold.
  // Accept a direct landing on the other pin, never a nearby snap or a tap.
  if (kind == Gesture::Draft && draft && !moved && dist(start, p) > 3 && on_board(p)) {
    auto hit = pin_at(graph(), world(p), 2 / s.camera.z);
    if (hit && hit->side == draft->seeking() && !wire_rejection(*hit)) finish_wire(*hit);
    return;
  }
  if (!draft || !moved || (kind != Gesture::Draft && kind != Gesture::Reconnect)) return;
  if (on_board(p)) drop_wire(world(p), true);
  if (draft) {
    const auto old = draft->replace;
    if (rejected_at) cancel();  // The refusal already sounded.
    else put_back();
    edge_id = old;
  }
}
void Editor::key(SDL_Keycode k, SDL_Keymod mod) {
  finish_board_entry();
  shift = mod & SDL_KMOD_SHIFT;
  if (k == SDLK_ESCAPE) clear_cable_motion();
  if (!intro && !pressed_control.empty()) {
    pressed_control.clear();
    if (k == SDLK_ESCAPE) return;
  }
  if (page != Page::None || editing)
    return;
  if (intro) {
    intro_key(k, mod);
    return;
  }
  const bool command = mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL);
  if (k != SDLK_ESCAPE) {
    if (command && k != SDLK_Z && k != SDLK_A && k != SDLK_X && k != SDLK_C && k != SDLK_V &&
        k != SDLK_D && k != SDLK_F && k != SDLK_G) return;
    if ((mod & SDL_KMOD_ALT) && (command || (k != SDLK_UP && k != SDLK_DOWN && k != SDLK_LEFT && k != SDLK_RIGHT)))
      return;
  }
  if (export_busy || capture_key(*this,k,mod)) return;
  if (searching) return;
  // A drag owns its node, edge or marquee until release. Never replace its selection mid-move.
  if (gesture != Gesture::None || (playback && playback->scrubbing)) {
    if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE || k == SDLK_DELETE || (command && k == SDLK_Z)) put_back();
    return;
  }
  if (playback && playback_key(k, mod)) return;
  if (!crop && k == SDLK_F && (mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL))) { action("search"); return; }
  if (!crop && clipboard_key(k,mod)) return;
  if (!crop && board_key(k,mod))
    return;
  if (k == SDLK_TAB) {
    tab_focus(shift ? -1 : 1);
    return;
  }
  if (k == SDLK_ESCAPE) {
    if (gesture != Gesture::None || draft || armed) {
      put_back();
      return;
    }
    if (showing_hint) {
      showing_hint = false;
      return;
    }
    if (node_id || edge_id) {
      reset_selection();
      return;
    }
    if (s.drawer) {
      s.drawer = false;
      save();
      return;
    }
    menu(Page::Settings);
    return;
  }
  if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && armed) {
    bool from_keyboard = keyboard_focus;
    place(key_drop.value_or(mouse));
    if (from_keyboard && !armed)
      focus_board();
    return;
  }
  if (k == SDLK_SPACE && focus == "next-puzzle" && s.puzzle.introductory()) {
    action("check");
    return;
  }
  if ((k == SDLK_RETURN || k == SDLK_KP_ENTER || (k == SDLK_SPACE && keyboard_focus)) && !focus.empty()) {
    setup_controls();
    auto available = std::any_of(controls.begin(), controls.end(), [&](const Control& c) {
      return c.id == focus && (c.enabled || c.number_key);
    });
    if (available)
      action(focus);
    return;
  }
  if (k == SDLK_SPACE) {
    action("check");
    return;
  }
  if (k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET) {
    sample(s.sample + (k == SDLK_LEFTBRACKET ? -1 : 1));
    return;
  }
  if (k == SDLK_DELETE || k == SDLK_BACKSPACE) {
    remove();
    return;
  }
  if (k == SDLK_Z && (mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL))) {
    undo(shift);
    return;
  }
  if (k >= SDLK_1 && k <= SDLK_9) {
    setup_controls();
    for (const auto& c : controls)
      if (c.number_key == int(k - SDLK_1) + 1) {
        keyboard_focus = true;
        action(c.id);
        focus.clear();
        return;
      }
    return;
  }
  if (k == SDLK_G && (mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL))) {  // ⌘G: 회로 저장(선택/전체)
    action("save-circuit");
    return;
  }
  if (k == SDLK_A && command && !draft && !armed) {  // 변경 가능한 조각 모두 선택
    reset_selection();
    for (auto& n : graph().nodes)
      if (n.kind != Kind::Input && n.kind != Kind::Output)
        selection.insert(n.id);
    node_id = selection.empty() ? 0 : *selection.begin();
    return;
  }
  if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN) {
    if (!node_id && selection.empty())
      return;
    float step = (mod & SDL_KMOD_SHIFT) ? 10 : 1;
    float dx = (k == SDLK_RIGHT ? step : k == SDLK_LEFT ? -step : 0);
    float dy = (k == SDLK_DOWN ? step : k == SDLK_UP ? -step : 0);
    if (gesture == Gesture::None) apply(translated_selection(*this, dx, dy));
    return;
  }
  if (k == SDLK_F)
    fit();
}
void Editor::wheel(Pt p, float dx, float dy, SDL_Keymod mod) {
  finish_board_entry();
  if (intro || page != Page::None || editing || crop || export_busy || gesture == Gesture::Pan)
    return;
  // Cocoa already applies the system scroll preference. SDL negates only horizontal
  // deltas and expresses precise trackpad movement in tenths of a point.
  const float pan_x = -dx * 10, pan_y = dy * 10;
  if (!on_board(p)) {
    const float travel = std::abs(pan_x) > std::abs(pan_y) ? pan_x : pan_y;
    if (!playback && s.drawer && dock_box().has(p) && travel != 0)
      scroll_library(travel < 0 ? 1 : -1);
    return;
  }
  if (mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL))
    zoom(p, std::exp(dy * .07));
  else {
    s.camera.x += pan_x;
    s.camera.y += pan_y;
    if (moved && (gesture == Gesture::Move || gesture == Gesture::WireShape ||
                  gesture == Gesture::Bend || gesture == Gesture::Marquee))
      move(p);
    save();
  }
}
}  // namespace nnc
