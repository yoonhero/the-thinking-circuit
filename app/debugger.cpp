#include "editor.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
namespace nnc {
namespace {
constexpr float trackInset = 20, knobRadius = 7;
}
void Editor::layer_sound(const ExecutionTrace& trace, int step) {
  if (step == trace.last) {
    sound(s.verdict->cases[s.sample].waiting ? "waiting" : "output");
    return;
  }
  bool zero = false, active = false;
  for (auto& n : graph().nodes)
    if (trace.layer.at(n.id) == step) {
      if (n.kind == Kind::Relu && trace.values.node.contains(n.id) && trace.values.node.at(n.id) == 0)
        zero = true;
      else if (trace.values.node.contains(n.id) || trace.values.ports.contains({n.id, 0}))
        active = true;
    }
  if (active)
    sound("layer" + std::to_string(std::min(step, 7)));
  else if (zero)
    sound("blocked");
}
void Editor::close_playback() {
  if (!playback) return;
  playback.reset();
  focus = "trace";
  keyboard_focus = false;
}
void Editor::playback_controls() {
  auto b = dock_box();
  float y = b.y + 11;
  bool back = playback->step > 0 || playback->progress() > 0;
  bool forward = playback->step < playback->trace.last;
  auto add = [&](float x, float width, std::string id, std::string label, bool enabled = true) {
    controls.push_back({{b.x + x, y, width, 32}, id, label, enabled});
  };
  add(15, 34, "trace-first", s.text("First step · Home", "처음 · Home"), back);
  add(54, 34, "trace-prev", s.text("Previous step · ←", "이전 단계 · ←"), back);
  add(96, 34, "trace-play", playback->playing ? s.text("Pause · Space", "일시정지 · Space") : forward ? s.text("Play · Space", "재생 · Space") : s.text("Replay · Space", "처음부터 재생 · Space"));
  add(138, 34, "trace-next", s.text("Next step · →", "다음 단계 · →"), forward);
  add(177, 34, "trace-last", s.text("Last step · End", "마지막 · End"), forward);
  add(220, 48, "trace-rate", s.text("Speed ", "재생 속도 ") + number(playback->speed) + "×  →  " +
                                 number(playback->next_speed()) + "×");
  add(382, 32, "trace-close", s.text("Back to board · Esc", "조립으로 · Esc"));
  y = b.y + 47;
  // The knob is centered on the first and last tick, so both its halves must respond.
  constexpr float inset = trackInset - knobRadius;
  add(inset, b.w - 2 * inset, "trace-seek", s.text("Step  ", "단계 이동  ") + std::to_string(playback->step) + " / " +
                                                std::to_string(playback->trace.last) + "  ·  ← →");
}
void Editor::scrub(float x) {
  auto b = dock_box();
  auto fraction = std::clamp((x - b.x - trackInset) / (b.w - 2 * trackInset), 0.f, 1.f);
  playback->seek(std::lround(fraction * playback->trace.last));
}
void Editor::playback_action(std::string id) {
  if (id == "trace") {
    if (!s.current() || !s.folded.empty() || definition_edit || gesture != Gesture::None || armed || draft || paste ||
        editing || searching || crop || page != Page::None)
      return;
    clear_board_motion();
    clear_cable_motion();
    returning.reset();
    displayed_pickup.reset();
    playback.emplace(graph(), s.puzzle.cases[s.sample].inputs);
    if (s.guide && s.puzzle.in_tutorial()) playback->interval_ns = 1100000000;
    focus = "trace-play";
    return;
  }
  if (!playback) return;
  auto& p = *playback;
  if (id == "trace-close") {
    bool keyboard = keyboard_focus;
    close_playback();
    keyboard_focus = keyboard;
    return;
  }
  if (id == "trace-seek") {
    if (!keyboard_focus) {
      p.scrubbing = true;
      scrub(mouse.x);
    } else
      p.seek((p.step + 1) % (p.trace.last + 1));
    return;
  }
  int old = p.step;
  if (id == "trace-rate" || id == "trace-play") {
    // Both actions sample time. A layer can finish here, before the next render tick.
    if (id == "trace-rate") p.cycle_speed(SDL_GetTicksNS());
    else
      p.toggle(SDL_GetTicksNS());
    if (old != p.step || (id == "trace-play" && p.playing && p.progress() == 0)) layer_sound(p.trace, p.step);
    return;
  }
  if (id == "trace-first") p.seek(0);
  if (id == "trace-last") p.seek(p.trace.last);
  if (id == "trace-prev") p.seek(p.step - 1);
  if (id == "trace-next") p.seek(p.step + 1);
  if (old != p.step) layer_sound(p.trace, p.step);
}
bool Editor::playback_key(SDL_Keycode k, SDL_Keymod mod) {
  if (k == SDLK_ESCAPE) {
    gesture = Gesture::None;
    NodeId inspected = playback->node;
    bool keyboard = keyboard_focus;
    close_playback();
    keyboard_focus = keyboard;
    if (keyboard && inspected) {
      focus = "board";
      board_node = inspected;
      board_slot = -1;
    }
  } else if (k == SDLK_SPACE)
    playback_action("trace-play");
  else if (k == SDLK_F && !(mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)))
    fit();
  else if (k == SDLK_LEFT)
    playback_action("trace-prev");
  else if (k == SDLK_RIGHT)
    playback_action("trace-next");
  else if (k == SDLK_HOME)
    playback_action("trace-first");
  else if (k == SDLK_END)
    playback_action("trace-last");
  else if (k == SDLK_1 || k == SDLK_2 || k == SDLK_3) {
    close_playback();
    return false;
  } else if (k == SDLK_TAB)
    tab_focus(mod & SDL_KMOD_SHIFT ? -1 : 1);
  else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && keyboard_focus && !focus.empty()) {
    setup_controls();
    if (std::any_of(controls.begin(), controls.end(), [&](const Control& c) { return c.id == focus && c.enabled; }))
      action(std::string(focus));
  } else if (k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET)
    sample(s.sample + (k == SDLK_LEFTBRACKET ? -1 : 1));
  else if (k == SDLK_UP || k == SDLK_DOWN) {
    auto& nodes = graph().nodes;
    auto it = std::find_if(nodes.begin(), nodes.end(), [&](auto& n) { return n.id == playback->node; });
    int count = nodes.size();
    int i = it == nodes.end() ? (k == SDLK_UP ? count - 1 : 0)
                              : (it - nodes.begin() + count + (k == SDLK_UP ? -1 : 1)) % count;
    playback->select(graph(), nodes[i].id);
    keyboard_focus = true;
    focus.clear();
    const Pt at = screen(anchor(nodes[i]));
    s.camera.x += std::clamp(at.x, 130.f, w - 130.f) - at.x;
    s.camera.y += std::clamp(at.y, 204.f, h - 208.f) - at.y;
  } else if ((mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) &&
             (k == SDLK_A || k == SDLK_C || k == SDLK_D || k == SDLK_F || k == SDLK_G ||
              k == SDLK_V || k == SDLK_X || k == SDLK_Z)) {
    // Pressing the modifier alone also starts a wheel zoom, which must keep the probe.
    close_playback();
    return false;
  }
  return true;
}
void Editor::playback_hit(Pt q) {
  auto& g = graph();
  for (auto it = g.nodes.rbegin(); it != g.nodes.rend(); ++it)
    if (body_hit(*it, q)) {
      playback->select(g, it->id);
      return;
    }
  for (auto it = g.edges.rbegin(); it != g.edges.rend(); ++it)
    if (closest(displayed_cable(g, *it), q).distance <= 8 / s.camera.z) {
      playback->select(g, it->from.node, it->id);
      return;
    }
  gesture = Gesture::Pan;
  prior_camera = s.camera;
}
void Editor::draw_transport(Draw& d, const Control& c, bool over) {
  auto r = c.box;
  auto p = r.center();
  if (c.id == "trace") {
    d.round_rect(r.x, r.y, r.w, r.h, 12, over ? kFaint : kPaper);
    d.image("sf:waveform.path", r.x + 5, p.y - 8, 16, 16, kInk);
    d.text(s.text("Inspect", "계산 보기"), r.x + 26, p.y - 8, Font::Small, kInk);
    return;
  }
  auto& v = *playback;
  if (c.id == "trace-seek") {
    r.x += knobRadius;
    r.w -= 2 * knobRadius;
    float ratio =
        (v.step + (!s.settings.reduced ? std::min(1.f, v.progress()) : 0)) / std::max(1, v.trace.last);
    float x = r.x + r.w * ratio;
    d.rect(r.x, p.y - 1, r.w, 2, kFaint);
    d.rect(r.x, p.y - 1, x - r.x, 2, kInk);
    for (int i = 0; i <= v.trace.last; i++)
      d.disc(r.x + r.w * i / std::max(1, v.trace.last), p.y, 3, i <= v.step ? kInk : kMute);
    d.disc(x, p.y, knobRadius, kInk);
    d.disc(x, p.y, 3, kPaper);
    return;
  }
  if (c.id == "trace-play")
    d.disc(p.x, p.y, 17, kInk);
  else if (c.enabled && over)
    d.round_rect(r.x, r.y, r.w, r.h, 8, kFaint);
  if (c.id == "trace-rate") {
    d.centered(number(v.speed) + "×", p, Font::Mono, kInk);
    d.centered(std::to_string(v.step) + " / " + std::to_string(v.trace.last), {r.x + 105, p.y}, Font::Mono, kInk);
    return;
  }
  std::string icon = c.id == "trace-first"  ? "backward.end.fill"
                     : c.id == "trace-prev" ? "chevron.left"
                     : c.id == "trace-next" ? "chevron.right"
                     : c.id == "trace-last" ? "forward.end.fill"
                     : c.id == "trace-play" ? (v.playing ? "pause.fill" : "play.fill")
                                            : "xmark";
  d.image("sf:" + icon, p.x - 7, p.y - 7, 14, 14, c.id == "trace-play" ? kPaper : c.enabled ? kInk : kFaint);
}
Box Editor::node_bounds(const Node& n) const {
  auto body = body_box(n);
  float l = body.x, r = body.x + body.w, t = body.y, b = body.y + body.h;
  if (n.kind == Kind::Input || n.kind == Kind::Output) {
    Pt p = anchor(n);
    l = p.x - 41;
    r = p.x + 41;
    t = p.y - 45;
    if (n.kind == Kind::Output) b = p.y + 61;  // Includes the temporary waiting caption.
  }
  float radius = pin_radius(n);
  for (auto side : {Side::In, Side::Out}) {
    int count = side == Side::In ? input_count(n) : output_count(n);
    if (!count) continue;
    auto first = port(n, side), last = port(n, side, count - 1);
    float left = side == Side::In && (n.kind == Kind::Add || n.kind == Kind::Sub) ? 17 : radius;
    l = std::min(l, first.x - left);
    r = std::max(r, first.x + radius);
    t = std::min(t, first.y - radius);
    b = std::max(b, last.y + radius);
  }
  auto start = screen({l, t}), end = screen({r, b});
  return {start.x, start.y, end.x - start.x, end.y - start.y};
}

// Keyboard help and the calculation probe occupy the same space outside the focused object.
Box Editor::detail_box(const Node& n, float center_x, float width, float height) const {
  auto area = node_bounds(n);
  float x = std::clamp(center_x - width / 2, 10.f, w - width - 10);
  // Keep the live equations legible while tabbing between the two branches.
  const bool equation = !playback && !definition_edit && s.guide && s.puzzle.id == "2-2" &&
                        (n.kind == Kind::Sub || n.kind == Kind::Add);
  float above = area.y - height - (equation ? 40 : 16);
  float below = area.y + area.h + 16;
  constexpr float top = kHeaderHeight + 8;
  float bottom = std::max(top, dock_box().y - height - 8);
  Box best{x, std::clamp(above, top, bottom), width, height};
  int fewest = INT_MAX;
  for (float y : {above, below, top, bottom}) {
    if (y < top || y > bottom) continue;
    Box candidate{x, y, width, height};
    int conflicts = 0;
    for (const auto& other : graph().nodes) {
      auto b = node_bounds(other);
      if (candidate.overlaps({b.x - 12, b.y - 6, b.w + 24, b.h + 12}))
        conflicts += other.id == n.id ? 100 : 1;
    }
    for (const auto& edge : graph().edges)
      if (candidate.has(screen(displayed_cable(graph(), edge).mid))) ++conflicts;
    if (conflicts < fewest) {
      best = candidate;
      fewest = conflicts;
      if (!conflicts) break;
    }
  }
  return best;
}

std::string Editor::probe_formula(const Node& n) const {
  const auto& v = *playback;
  auto& t = v.trace.values;
  auto val = [&](NodeId id, int i) -> std::string {
    auto it = t.ports.find({id, i});
    if (it == t.ports.end()) return "—";
    return v.trace.layer.at(id) > v.step ? "…" : number(it->second);
  };
  auto arg = [&](int i) {
    auto e = graph().edge_into({n.id, Side::In, i});
    return e ? val(e->from.node, e->from.index) : std::string("—");
  };
  auto operand = [](std::string rhs) {
    return rhs.starts_with("−") ? "(" + rhs + ")" : rhs;
  };
  std::string formula, result = val(n.id, 0);
  switch (n.kind) {
    case Kind::Input:
    case Kind::Output:
      formula = n.port_label();
      break;
    case Kind::Relu:
      formula = "ReLU(" + arg(0) + ")";
      break;
    case Kind::MulConst:
      formula = arg(0) + " × " + operand(number(n.constant));
      break;
    case Kind::AddConst:
      formula = arg(0) + " + " + operand(number(n.constant));
      break;
    case Kind::Add:
    case Kind::Sub: {
      formula = arg(0) + (n.kind == Kind::Add ? " + " : " − ") + operand(arg(1));
      break;
    }
    case Kind::Circuit: {
      // A saved block is one step. A wire probe names only the output that feeds that wire.
      int selected = -1;
      if (v.wire)
        for (const auto& edge : graph().edges)
          if (edge.id == v.wire) selected = edge.from.index;
      int input = 0, output = 0;
      result.clear();
      for (const auto& pin : n.circuit->nodes) {
        if (pin.kind == Kind::Input) {
          if (!formula.empty()) formula += "   ";
          formula += pin.port_label() + "=" + arg(input++);
        } else if (pin.kind == Kind::Output) {
          int slot = output++;
          if (selected >= 0 && selected != slot) continue;
          if (!result.empty()) result += "   ";
          result += pin.port_label() + "=" + val(n.id, slot);
        }
      }
      break;
    }
  }
  formula += (n.kind == Kind::Circuit ? "  →  " : " = ") + result;
  if (n.kind == Kind::Output) formula += s.text("   Target ", "   목표 ") + number(s.puzzle.cases[s.sample].target.at(n.name));
  if (result == "—") formula += s.text("  Not wired", "  연결 대기");
  return formula;
}
void Editor::draw_probe(Draw& d) {
  auto* n = graph().find(playback->node);
  if (!n) return;
  auto formula = probe_formula(*n);
  formula = d.fitted_text(formula, Font::Mono, w - 54);
  float width = d.text_width(formula, Font::Mono) + 26;
  Box b = detail_box(*n, screen(anchor(*n)).x, width, 32);
  d.round_rect(b.x, b.y, b.w, b.h, 9, kInk);
  d.centered(formula, b.center(), Font::Mono, kPaper);
}
}  // namespace nnc
