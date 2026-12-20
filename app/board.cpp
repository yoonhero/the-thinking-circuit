#include "editor.hpp"
#include "capture.hpp"
#include "motion.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
namespace nnc {
namespace {
constexpr Color hair{.837, .835, .792}, light{.921, .915, .879};
constexpr float kCasePitch = 23;
constexpr Color accent = kTeal;
constexpr Color secondary{.32f, .34f, .33f};
std::string slot_label(const Session& s) { return s.text("Draft ", "작업본 ") + std::string(1, char('A' + s.last_slot(s.puzzle.id))); }
Box restore_button(const Editor& e) {
  constexpr float width = 78;
  return {(e.w + e.notice_width - width) / 2, kHeaderHeight + 16, width, 32};
}
std::optional<Box> close_box(const Editor& a, const Node& n) {
  auto b = body_box(n);
  Pt p = a.screen({b.x + b.w, b.y});
  Pt opposite = a.screen({b.x, b.y + b.h});
  if (p.x <= 0 || opposite.x >= a.w || p.y >= a.h || opposite.y <= kHeaderHeight)
    return {};
  Box box{std::clamp(p.x - 6, 0.f, float(a.w - 28)), std::clamp(p.y - 31, float(kHeaderHeight), float(a.h - 28)), 28, 28};
  // Never put a destructive target on top of a fixed control.
  if (box.overlaps(a.dock_box())) return {};
  for (const auto& c : a.controls)
    if (box.overlaps(c.box)) return {};
  return box;
}
// Keep the value by the sampled wire, on a free side of the pointer or midpoint.
Box wire_label(const Editor& e, const Route& route, Pt p, float width,
               const std::vector<std::pair<Box, std::string>>& labels) {
  const float half = width / 2;
  Box best{};
  int fewest = INT_MAX;
  for (Pt center : {Pt{p.x, p.y - 21}, Pt{p.x, p.y + 21}, Pt{p.x - half - 9, p.y}, Pt{p.x + half + 9, p.y}}) {
    Box b{std::clamp(center.x - half, 5.f, e.w - width - 5), center.y - 12, width, 24};
    if (b.y < kHeaderHeight + 5 || b.y + b.h > e.h - 5 || b.has(p)) continue;
    int conflicts = closest(route, e.world(b.center())).distance * e.s.camera.z < 14 ? 1 : 0;
    for (const auto& n : e.graph().nodes)
      if (b.overlaps(e.node_bounds(n))) conflicts += 2;
    for (const auto& other : labels)
      if (b.overlaps(other.first)) conflicts += 2;
    if (!e.crop && (b.overlaps(e.dock_box()) || std::any_of(e.controls.begin(), e.controls.end(),
        [&](const Control& c) { return b.overlaps(c.box); }))) conflicts += 2;
    if (conflicts < fewest) {
      best = b;
      fewest = conflicts;
      if (!conflicts) break;
    }
  }
  return best;
}
void icon(Draw& d, Pt p, const std::string& name, float size, Color c) {
  d.image("sf:" + name, p.x - size / 2, p.y - size / 2, size, size, c);
}
void draw_guide_button(Draw& d, const Editor& e, const Control& c, bool over, bool suggest_compare) {
  const bool hint = c.id == "guide-hint";
  const bool tinted = hint && e.showing_hint;
  const bool pressed = over && e.pressed_control == c.id;
  const bool focus = e.keyboard_focus && !e.mouse_after_focus && e.focus == c.id;
  auto p = c.box.center();
  if (pressed && !e.s.settings.reduced) p.y += 1;
  if (c.id == "guide-compare") {
    const auto r = c.box;
    const bool hot = over || focus || suggest_compare;
    d.rect(r.x - 8, kHeaderCenter - 10, 1, 20, hair);
    if (hot) {
      const Color wash = pressed ? Color{.80f, .88f, .84f} : over ? Color{.87f, .92f, .88f} : kGuidePaper;
      d.round_rect(r.x, p.y - 15, r.w, 30, 7, wash);
    }
    if (focus) d.frame(r.x, p.y - 15, r.w, 30, 1.5f, accent, 7);
    icon(d, {r.x + 17, p.y}, "arrow.left.arrow.right", 17, accent);
    d.fixed_label(c.label, {p.x + 12, p.y}, Font::Mono, hot ? accent : kInk);
    return;
  }
  const float width = hint ? 68 : c.box.w;  // Reserve room for 힌트 닫기 even when closed.
  const float inset = focus ? 1.5f : 1;
  Color edge = c.enabled ? Color{.76f, .76f, .715f} : hair;
  Color face = kBoard;
  Color ink = c.enabled ? kInk : kMute;
  if (c.enabled && (over || tinted || focus)) {
    edge = focus ? accent : over ? Color{.44f, .61f, .56f} : Color{.64f, .76f, .71f};
    face = pressed ? Color{.82f, .89f, .85f} : tinted ? kGuidePaper : kBoard;
    ink = accent;
  }
  d.round_rect(p.x - width / 2, p.y - 15, width, 30, 7, edge);
  d.round_rect(p.x - width / 2 + inset, p.y - 15 + inset, width - 2 * inset, 30 - 2 * inset, 7 - inset, face);
  d.fixed_label(c.label, p, Font::Body, ink);
}
void paper_tools(Draw& d, Box box) {
  constexpr float radius = 17;
  d.round_rect(box.x, box.y + 3, box.w, box.h, radius, {.08, .09, .07, .07});
  d.frost(box.x, box.y, box.w, box.h, radius, 16, {kPaper.r, kPaper.g, kPaper.b, .9});
  d.frame(box.x, box.y, box.w, box.h, 1, hair, radius);
}
std::string part_caption(const Session& s, std::string name, int remaining) {
  if (remaining >= 0) name += remaining > 0 ? "  ·  " + std::to_string(remaining) + s.text(" left", "개 남음") : s.text("  ·  All used", "  ·  모두 사용");
  return name;
}
void corners(Draw& d, Box b) {
  for (int x : {-1, 1})
    for (int y : {-1, 1}) {
      Pt p{x < 0 ? b.x - 7 : b.x + b.w + 7, y < 0 ? b.y - 7 : b.y + b.h + 7};
      d.stroke({{p.x - 10 * x, p.y}, p, {p.x, p.y - 10 * y}}, 1.3, kInk);
    }
}
void definition_io(Draw& d, const Session& s, const Node& n, bool labels) {
  bool input = n.kind == Kind::Input;
  Pt center = anchor(n), pin = port(n, input ? Side::Out : Side::In);
  d.stroke({center, pin}, 2, kInk);
  draw_public_pin(d, pin, n, 1.4f);
  if (labels) {
    const auto& name = n.port_label();
    float width = d.text_width(name, Font::Body);
    // Long labels extend toward the circuit so the fitted edge of the board stays clear.
    float outside = std::min(width / 2, 26.f);
    d.text(name, center.x - (input ? outside : width - outside), center.y - 26, Font::Body, kInk);
    center_text(d, input ? s.text("Input", "입력") : s.text("Output", "출력"), {center.x, center.y + 6}, Font::Small, kMute);
  }
}
void draw_result_brackets(Draw& d, Pt center, Pt half, float width, Color ink, bool tentative) {
  for (int sign : {-1, 1}) {
    const float x = center.x + sign * half.x;
    const float top = center.y - half.y, bottom = center.y + half.y;
    if (tentative) {
      for (int dir : {-1, 1}) {
        const float y = center.y + dir * half.y;
        d.stroke({{x - sign * 6, y}, {x, y}, {x, y - dir * 6}}, width, ink);
        d.stroke({{x, y - dir * 11}, {x, y - dir * 17}}, width, ink);
      }
    } else
      d.stroke({{x - sign * 6, top}, {x, top}, {x, bottom}, {x - sign * 6, bottom}}, width, ink);
  }
}

void draw_result_mark(Draw& d, Pt p, bool pass) {
  d.disc(p.x, p.y, 8, kBoard);
  if (pass)
    d.stroke({{p.x - 6, p.y}, {p.x - 2, p.y + 4}, {p.x + 7, p.y - 7}}, 2.6f, kTeal);
  else
    for (int side : {-1, 1})
      d.stroke({{p.x - 4.5f, p.y + side * 4.5f}, {p.x + 4.5f, p.y - side * 4.5f}}, 2.5f, kRed);
}

// Only the digits move. Bow the tracks apart even if the player moved the
// two terminals side by side. Reversing the pair retraces the same arcs.
void exchange_inputs(Draw& d, const Editor& e, const Case& next) {
  const auto& g = e.graph();
  const auto& names = e.s.puzzle.input_names;
  const Pt a = anchor(*g.find(io_node(g, names[0]))), b = anchor(*g.find(io_node(g, names[1])));
  const float span = std::max(1.f, std::hypot(b.x - a.x, b.y - a.y));
  const Pt normal{(b.y - a.y) / span, (a.x - b.x) / span};
  const float back = smooth((e.exchange->remaining / Editor::InputExchange::travel - .065f) / .87f);
  const float arc = std::sin(3.141593f * back);
  const float lift = smooth(arc * 2.4f);
  const Color ink{std::lerp(kInk.r, accent.r, lift), std::lerp(kInk.g, accent.g, lift),
                  std::lerp(kInk.b, accent.b, lift)};
  for (int i : {0, 1}) {
    const double value = next.inputs.at(names[i]);
    const float side = value < next.inputs.at(names[1 - i]) ? -1 : 1;
    const float t = i ? 1 - back : back;
    Pt at{std::lerp(a.x, b.x, t), std::lerp(a.y, b.y, t)};
    const auto pos = e.screen(at);
    const auto offset = [&](float along, float p, float low, float high) {
      const float room = (along < 0 ? p - low : high - p) / e.s.camera.z;
      return along * arc * std::clamp(room - 22, 0.f, 32.f);
    };
    at.x += offset(normal.x * side, pos.x, 0, e.w);
    at.y += offset(normal.y * side, pos.y, kHeaderHeight, e.h);
    d.disc(at.x, at.y, 15, kBoard);
    d.centered(number(value), at, Font::Value, ink, 1 + .12f * lift);
  }
}

enum class Readout { Live, Previous, Preview };
void node_io(Draw& d, const Node& n, const Trace& tr, const Session& s, const Case& cs,
             const Verdict* verdict, bool labels, bool values, bool future = false,
             float impact = 0, float finish = -1, PassImpact hit = {}, bool comparing = false,
             Readout state = Readout::Live) {
  const auto p = anchor(n);
  const bool tentative = state == Readout::Preview;
  const bool solved = verdict && verdict->pass;
  bool input = n.kind == Kind::Input;
  auto it = tr.node.find(n.id);
  bool known = it != tr.node.end();
  double val = known ? it->second : 0;
  const bool marked = verdict && !input && known;
  const bool bad = marked && !s.puzzle.matches(val, cs.target.at(n.name));
  // Keep the printed brackets. Only the arriving signal changes their ink.
  const bool lit = solved && !input && finish >= 0;
  const float sx = input ? 1 : hit.width, sy = input ? 1 : hit.height;
  const Color color = state != Readout::Live ? kMute : bad ? kRed : (lit || (marked && !solved)) ? accent : kInk;
  const float nudge = bad ? 3.f * bounce(finish / 320) : 0;
  if (input) {
    d.disc(p.x, p.y, 24.85 + (solved ? 1.5 : 4) * impact, comparing ? accent : kInk);
    d.disc(p.x, p.y, 22.05, kBoard);
  } else {
    const float x = p.x + nudge;
    const float weight = lit ? 2.55f + 1.2f * hit.recoil : 2.05f + std::max(0.f, impact) * (bad ? 1.2f : 3.f);
    draw_result_brackets(d, {x, p.y}, {28 * sx, 22 * sy}, weight, color, tentative);
  }
  auto caption = [&](const std::string& text, float offset, Font font, Color ink = kMute) {
    float width = d.text_width(text, font);
    float scale = std::min(1.f, 78.f / std::max(width, 1.f));
    float half = width * scale / 2 + 2;
    d.rect(p.x - half, p.y + offset - 8, 2 * half, 16, kBoard);
    d.centered(text, {p.x, p.y + offset}, font, ink, scale);
  };
  if (labels) {
    if (tentative) caption(n.port_label() + s.text(" · Preview", " · 미리보기"), -37, Font::Small);
    else caption(n.port_label(), -37, Font::Micro);
  }
  if (values) {
    const std::string text = known ? number(val) : future ? "…" : "—";
    const float width = d.text_width(text, Font::Value);
    const float scale = std::min(1.f, (input ? 34.f : 48.f) / std::max(width, 1.f));
    if (!input) {
      float half = std::min(24.f, width * scale / 2 + 2);
      d.rect(p.x - half, p.y - 14, 2 * half, 28, kBoard);
    }
    d.centered(text, p, Font::Value, color, scale);
  }
  if (values && !input && cs.target.contains(n.name) && (!marked || bad)) {
    caption(s.text("Target ", "목표 ") + number(cs.target.at(n.name)), 36, Font::Mono, marked ? kInk : kMute);
  }
  auto side = input ? Side::Out : Side::In;
  auto pin = port(n, side);
  const float contact = lit ? 1 - smooth(finish / kPassLiftMs) : 0;
  d.stroke({{p.x + (input ? 24 : -28 * sx) + nudge, p.y}, pin}, 2 + 3 * contact, lit ? accent : kInk);
  draw_pin(d, pin, side);
  if (contact > 0)
    d.rect(pin.x - 3, pin.y - 3, 6, 6, {accent.r, accent.g, accent.b, contact});
  if (verdict && !input && !known) {
    d.ring(pin.x, pin.y, 9, 1.5, kMute);
    caption(s.text("Not wired", "연결 대기"), 53, Font::Small);
  }
  if (marked && !solved) draw_result_mark(d, {p.x + 26 + nudge, p.y - 21}, !bad);
}
Box result_tip(const Editor& e, Pt hint, float width, float height) {
  // Prefer the space just above the case row. Try the other side of a result button
  // or terminal before moving farther from the control.
  float right = e.w - width - 10;
  Box tip{std::clamp(hint.x - width / 2, 10.f, right), e.inspection_box().y - 8 - height, width, height};
  auto dock = e.dock_box();
  auto avoid = [&](Box obstacle) {
    if (!tip.overlaps(obstacle)) return;
    Box left{obstacle.x - width - 8, tip.y, width, height};
    Box side{right, tip.y, width, height};
    if (left.x >= 10 && !left.overlaps(dock))
      tip = left;
    else if (!side.overlaps(obstacle) && !side.overlaps(dock))
      tip = side;
    else
      tip.y = std::max(kHeaderHeight + 8.f, obstacle.y - height - 8);
  };
  // All case buttons are on the right of the dock. Never send a narrow hint across the entire drawer.
  if (tip.overlaps(dock)) {
    if (right >= dock.x + dock.w + 6) tip.x = right;
    else tip.y = dock.y - height - 8;
  }
  for (const auto& c : e.controls)
    if (c.id == "next-puzzle" || c.id == "capture-thumbnail")
      avoid(c.box);
  if (auto tag = e.check_tag(); tip.overlaps(tag) && e.tutorial_check_at(tag.center())) avoid(tag);
  for (const auto& n : e.graph().nodes)
    if (n.kind == Kind::Output) avoid(e.node_bounds(n));
  return tip;
}

std::string case_caption(const Session& s, int i, bool current, bool show_outputs) {
  const auto& puzzle = s.puzzle;
  const auto& inputs = puzzle.cases[i].inputs;
  const auto* result = current ? &s.verdict->cases[i] : nullptr;
  std::string text = (i == s.sample ? s.text("Current case ", "현재 사례 ") : s.text("Case ", "사례 ")) + std::to_string(i + 1);
  if (result) {
    text += " · ";
    text += result->pass ? s.text("Passed", "통과") : result->waiting ? s.text("Not wired", "연결 대기") : s.text("Failed", "실패");
  } else {
    text += s.text(" · Not checked", " · 미검사");
  }
  std::string row;
  for (const auto& name : puzzle.input_names) {
    if (!row.empty()) row += "   ";
    row += name + "=" + number(inputs.at(name));
  }
  text += "     " + row;
  // Never attach an old numerical result to a live circuit, or reveal a future replay layer.
  if (!result || !show_outputs) return text;
  row.clear();
  for (const auto& name : puzzle.output_names) {
    const auto& out = result->outputs.at(name);
    if (!result->pass && out.pass) continue;
    if (!row.empty()) row += "    ";
    row += name + "=" + (out.actual ? number(*out.actual) : "—");
    if (!out.pass) row += s.text(" (target ", " (목표 ") + number(out.target) + ")";
  }
  return row.empty() ? text : text + "\n" + row;
}
const char* check_action(const Session& s, bool current, bool passed) {
  if (passed && !s.puzzle.introductory()) return s.text("Save circuit", "이름 붙여 보관");
  if (!current && s.guide && s.puzzle.id == "1-1") return s.text("Check all 3 · Space", "3가지 입력 검사 · Space");
  return current ? s.text("Recheck · Space", "다시 검사 · Space") : s.text("Check all · Space", "전체 검사 · Space");
}
std::string check_caption(const Session& s, bool current, bool passed) {
  std::string text = check_action(s, current, passed);
  if (!current) return text;
  const auto& v = *s.verdict;
  text += "    ";
  text += verdict_label(v, s.settings.language);
  if (!v.limit_errors.empty() || (!passed && !v.first_counterexample)) return text;
  text += "  " + std::to_string(v.passed) + "/" + std::to_string(v.cases.size());
  if (v.first_counterexample) text += s.text(" · Showing case ", " · 현재 사례 ") + std::to_string(s.sample + 1);
  return text;
}
}  // namespace
static int tray_limit(const Puzzle& p, Kind k) {
  return p.id == "3-1" ? 1 : p.part_limit.at(k);
}
Box Editor::history_box() const {
  return {24, h - 84.f, !definition_edit && s.puzzle.id != "1-1" ? 136.f : 84.f, 60};
}
Box Editor::inspection_box() const {
  const float width = definition_edit ? 68.f : 80.f + kCasePitch * s.puzzle.cases.size();
  return {w - 20 - width, h - 84.f, width, 60};
}
void Editor::setup_controls(Uint64 now_ns) {
  if (intro) {
    controls.clear();
    intro_controls();
  } else board_controls(now_ns);
}

bool Editor::pointing_at_control() const {
  if (holding_socket()) return true;
  if (!mouse_after_focus || page != Page::None || editing || searching || export_busy ||
      gesture != Gesture::None || armed || paste || draft || (playback && playback->scrubbing)) return false;
  if (intro && (intro->revealing || !intro->departing.empty())) return false;
  for (auto i = controls.rbegin(); i != controls.rend(); ++i)
    if (i->box.has(mouse)) return i->enabled && (pressed_control.empty() || pressed_control == i->id);
  if (intro || crop || playback || !pressed_control.empty() || !s.folded.empty() || !on_board(mouse)) return false;
  if (wire_handle(world(mouse)) || tutorial_check_at(mouse)) return true;
  if (!definition_edit && s.current())
    for (auto it = graph().nodes.rbegin(); it != graph().nodes.rend(); ++it)
      if (body_hit(*it, world(mouse))) return it->kind == Kind::Output;
  return false;
}

void Editor::board_controls(Uint64 now_ns) {
  dock_motion.sample(s.drawer && !armed && !paste && !definition_edit, s.settings.reduced, now_ns);
  const auto now_ms = now_ns / 1000000;
  controls.clear();
  auto add = [&](Box b, std::string id, std::string label, bool enabled = true, int number_key = 0) {
    controls.push_back({b, id, label, enabled, number_key});
  };
  if (crop) {
    capture_controls(*this, now_ms);
    return;
  }
  if (definition_edit) add({18, kHeaderCenter - 22, 128, 44}, "exit-definition", s.text("← Board", "← 작업대"));
  else {
    add({12, kHeaderCenter - 19, 38, 38}, "lobby", s.text("Main menu", "시작 화면"));
    add({54, kHeaderCenter - 19, 134, 38}, "puzzles", s.text("Stages · ", "문제 목록 · ") + s.puzzle.title(s.settings.language) + " · " + slot_label(s));
    if (!playback) tutorial_controls();
  }
  const char* ids[] = {"capture", "fullscreen", "settings"};
  const char* labels[] = {s.text("Capture", "캡처"), s.text("Full screen", "전체화면"), s.text("Settings · Esc", "설정 · Esc")};
  for (int i = 0; i < 3; ++i)
    add({float(w - 142 + i * 42), kHeaderCenter - 19, 38, 38}, ids[i],
        i == 1 && win && (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) ? s.text("Exit full screen", "전체화면 나가기") : labels[i]);
  add({28, float(h - 66), 34, 34}, "undo", s.text("Undo · ⌘Z", "실행 취소 · ⌘Z"), s.history.can_undo());
  add({67, float(h - 66), 34, 34}, "redo", s.text("Redo · ⇧⌘Z", "다시 실행 · ⇧⌘Z"), s.history.can_redo());
  if (!definition_edit && s.puzzle.id != "1-1")
    add({110, float(h - 70), 42, 42}, "cost",
        s.text("Wires ", "선 ") + std::to_string(wire_cost(graph())) + " / " + std::to_string(s.puzzle.max_edges));
  if (playback) playback_controls();
  else {
    const auto b = dock_box();
    const auto tray = tray_box();
    // Keep both actions reachable when the expanded library or a narrow window occupies the bottom row.
    bool stack = b.x < 494;
    if (!definition_edit && !selection.empty() && s.folded.empty())  // 선택 도구: 선택 수와 회로 저장 (명세 §4)
      add({stack ? 20.f : 184.f, float(h - (stack ? 134 : 79)), 154, 34}, "save-circuit",
          std::to_string(selection.size()) + s.text(" selected · Save circuit", "개 선택 · 회로 저장"));
    if (!definition_edit && s.folded.empty() && has_revisions(s, selection)) {
      const std::string label =
          selection.size() == 1 ? s.text("Update part", "변경 내용 적용") : std::to_string(selection.size()) + s.text(" to review", "곳 변경 검토");
      add({stack ? 20.f : 346.f, float(h - (stack ? 174 : 79)), stack ? 154.f : 128.f, 34}, "apply-revision",
          label);
    }
    auto used = tray_usage(graph());
    if (s.puzzle.sorters && !definition_edit) {
      Box stock{tray.x + 4, tray.y + 14, kSorterPitch - 8, 68};
      if (auto index = saved_sorter()) {
        const int remaining = s.puzzle.sorters - used[Kind::Circuit];
        auto name = s.library[*index].name;
        if (s.guide && s.puzzle.id == "3-1" && name.find(s.text("Sorter", "정렬기")) == std::string::npos)
          name = s.text("Sorter · ", "정렬기 · ") + name;
        add(stock, "reuse-chip", part_caption(s, name, remaining), remaining > 0, 1);
      } else {
        add(stock, "open-2-2", s.text("Save a sorter", "두 칸 정렬기 저장"));
      }
    }
    if (s.folded.empty())
      for (size_t i = 0; i < tray_kinds().size(); ++i) {
        Kind k = tray_kinds()[i];
        int rem = definition_edit ? 1 : tray_limit(s.puzzle, k) - used[k];
        bool reuse = !definition_edit && s.puzzle.sorters;
        add({tray.x + 4 + (reuse ? kSorterPitch : 0) + i * kPiecePitch, tray.y + 14, kPiecePitch - 8, 68},
            "part-" + std::to_string(i), part_caption(s, part_name(k, s.settings.language), definition_edit ? -1 : rem), rem > 0,
            i + 1 + reuse);
      }
    if (!definition_edit && b.w)
      add({tray.x + tray.w - kLibraryPitch + 8, tray.y + 14, kLibraryPitch - 12, 68}, "dock",
          dock_motion.open ? s.text("Hide library", "내 회로 접기") : s.text("Show library", "내 회로 펼치기"));
    if (s.drawer && !armed && !paste && !definition_edit) {
      if (const auto search = library_search_box(); search.w) add(search, "search", s.text("Search library · ⌘F", "내 회로 검색 · ⌘F"));
      auto matches = library_matches();
      size_t end = std::min(matches.size(), library_first + 3);
      bool page_visible = library_first < end;
      for (size_t pos = library_first; pos < end; ++pos) {
        auto i = matches[pos];
        Box chip = library_card(pos - library_first);
        if (chip.x < b.x + 28 || chip.x + chip.w > b.x + b.w - 28 || chip.y + chip.h > tray.y) {
          page_visible = false;
          continue;
        }
        auto id = std::to_string(i);
        add(chip, "chip-" + id, s.text("Place ", "") + s.library[i].name + s.text("", " 놓기"));
        if (chip.has(mouse) || focus == "chip-" + id || focus == "edit-" + id || focus == "forget-" + id) {
          add({chip.x + 2, chip.y, 25, 25}, "edit-" + id, s.text("Edit ", "") + s.library[i].name + s.text("", " 내부 편집"));
          add({chip.x + chip.w - 27, chip.y, 25, 25}, "forget-" + id, s.text("Delete ", "") + s.library[i].name + s.text(" from library", " 보관함에서 삭제"));
        }
      }
      if (page_visible) {
        if (library_first) add({b.x + 2, b.y + 74, 26, 30}, "previous", s.text("Previous circuit", "이전 회로"));
        if (end < matches.size()) add({b.x + b.w - 28, b.y + 74, 26, 30}, "next", s.text("Next circuit", "다음 회로"));
      }
    }
  }
  int count = definition_edit ? 0 : int(s.puzzle.cases.size());
  const bool current_verdict = showing_result();
  const bool passed = current_verdict && s.verdict->pass;
  const float cases_left = inspection_box().x + 6;
  if (current_verdict && !definition_edit && !playback && s.folded.empty() && !searching && gesture == Gesture::None)
    add({cases_left - 91, h - 67.f, 86, 26}, "trace", s.text("Step through the circuit · Play and rewind", "단계별 계산 · 재생 및 되감기"));
  for (int i = 0; i < count; ++i)
    add({cases_left + kCasePitch * i - .5f, h - 70.f, kCasePitch, 32}, "case-" + std::to_string(i),
        case_caption(s, i, current_verdict, !playback || playback->step == playback->trace.last));
  if (playback) return;
  add({w - 80.f, h - 80.f, 52, 52}, "check",
      definition_edit     ? s.text("Save changes · Space", "정의 저장 · Space")
      : !s.folded.empty() ? s.text("Unfold", "펼치기")
                          : check_caption(s, current_verdict, passed), !draft);
  if (!definition_edit && passed && (s.puzzle.id != "2-2" || saved_sorter(true)))
    add(check_tag(), "next-puzzle", s.puzzle.next.empty() ? s.text("Map", "과제 지도") : s.text("Next stage", "다음 과제 선택"));
  if (!armed && !paste && can_restore && !notice.empty() && now_ms < notice_end)
    add(restore_button(*this), "restore", s.text("Undo · ⌘Z", "되돌리기 · ⌘Z"));
  capture_controls(*this, now_ms);
  if (node_id && selection.size() <= 1 && gesture == Gesture::None && !armed && !paste && !draft &&
      s.folded.empty()) {
    auto n = graph().find(node_id);
    if (n && n->kind != Kind::Input && n->kind != Kind::Output) {
      if (auto box = close_box(*this, *n)) add(*box, "remove", s.text("Remove · Delete", "삭제 · Delete"));
    }
  }
}
void Editor::render(Draw& d, Uint64 now_ns) {
  // The outgoing circuit remains underneath the map or example, but its controls are never live.
  const bool from_board = intro && intro->from_board && !intro->first_visit && !s.settings.reduced;
  float enter = 1;
  if (from_board) {
    const float t = elapsed_ms(now_ns, intro->started);
    enter = intro->view == Intro::Map || intro->view == Intro::Lobby ? Intro::menu_fade(t) : smooth(t / 120);
  }
  if (!intro) board_frame = now_ns;
  if (!intro || (enter < 1 && board_frame)) draw_workbench(d, board_frame);
  if (intro) {
    setup_controls(now_ns);
    draw_intro(d, now_ns, enter);
    draw_backdrop(d, now_ns / 1000000);
  } else if (board_entry) draw_board_entry(d, now_ns);
}

void Editor::draw_workbench(Draw& d, Uint64 now_ns) {
  const auto now_ms = now_ns / 1000000;
  update_cable_motion(now_ns);
  const bool capturing = crop.has_value();  // 저장 프레임엔 조작 UI를 숨긴다
  std::string tooltip, under;
  int number_key = 0;
  const Node* hint_node = nullptr;
  Pt hint{};
  const bool current_verdict = showing_result();
  const bool passed = current_verdict && s.verdict->pass;
  if (playback && (!current_verdict || capturing || page != Page::None)) close_playback();
  if (playback && playback->tick(now_ns)) layer_sound(playback->trace, playback->step);
  std::string banner;
  if (!notice.empty() && now_ms < notice_end) {
    float reserve = can_restore ? restore_button(*this).w : 0.f;
    banner = d.fitted_text(notice, Font::Body, w - reserve - 48);
    notice_width = d.text_width(banner, Font::Body) + 24;
  }
  board_controls(now_ns);
  const Graph& g = graph();
  static const Case no_target;
  const auto& cs = definition_edit ? no_target : s.puzzle.cases.at(s.sample);

  // A lifted lead no longer carries a value. Compare a snap against that
  // open circuit, so even equal-valued rewires have a visible preview.
  auto tr = playback ? playback->trace.at(g, playback->step)
            : draft && draft->replace ? evaluate(disconnect(g, draft->replace).graph, cs.inputs)
                                      : evaluate(g, cs.inputs);
  bool animate = !capturing && !s.settings.reduced && page == Page::None;
  displayed_pickup.reset();
  if (returning &&
      (!animate || playback || paste || draft || (gesture != Gesture::None && gesture != Gesture::Place) ||
       elapsed_ms(now_ns, returning->start) >= returning->duration ||
       (armed && elapsed_ms(now_ns, pick_at) >= 50)))
    returning.reset();
  if (returning) returning->destination.reset();
  auto age = [&](Uint64 t) { return !animate || !t || now_ns < t ? 1e6f : float(now_ns - t) / 1e6f; };
  if (!animate) {
    piece_motion.clear();
    stock_times.clear();
  }
  std::erase_if(connections, [&](const auto& p) { return playback || age(p.second.time) >= 205; });
  for (auto& [kind, times] : stock_times)
    std::erase_if(times, [&](Uint64 t) { return elapsed_ms(now_ns, t) >= 180; });
  std::erase_if(piece_motion, [&](const auto& p) { return p.second.finished(now_ns) || !g.find(p.first); });
  const auto grip = pickup_pose(now_ns);
  const bool quiet = !capturing && !definition_edit && !playback && s.folded.empty() &&
                     !armed && !paste && !draft && !editing && !preview;
  const bool key_hint = keyboard_focus && !mouse_after_focus;
  const Case* compare = nullptr;
  if (quiet && page == Page::None && !intro && gesture == Gesture::None) {
    for (const auto& c : controls)
      if (c.id == "guide-compare" && (key_hint ? focus == c.id : c.box.has(mouse)) &&
          (pressed_control.empty() || pressed_control == c.id))
        compare = &s.puzzle.cases.at(comparison_case());
  }
  // The settled ink is part of the solved circuit when exporting its values.
  // Tooling and transient feedback remain outside the captured area.
  const bool solved = passed && (quiet || (capturing && crop_values));
  const bool checked = solved || (quiet && current_verdict);
  const bool teaching = !definition_edit && s.guide && s.puzzle.in_tutorial();
  if (cascade && (!animate || !quiet || (last_check ? !checked : !teaching))) cascade.reset();
  const float period = layer_ms;
  if (!cascade) exchange.reset();
  const float since_start = last_check ? (now_ms >= *last_check ? float(now_ms - *last_check) : 0.f)
                                       : now_ns < guide_started ? -1.f : elapsed_ms(now_ns, guide_started);
  const float elapsed = since_start - (exchange ? exchange->lead : 0);
  if (exchange) exchange->remaining = std::max(0.f, -elapsed);
  float finish = cascade ? elapsed - period * cascade->last : 1e6f;
  if (cascade && elapsed >= 0) {
    int step = std::min(cascade->last, int(elapsed / period));
    if (step != sounded_layer) {
      if (step < cascade->last)
        layer_sound(*cascade, step);
      else if (last_check) {
        if (solved) pass_hit_ns = now_ns;
        verdict_sound();
      }
      sounded_layer = step;
    }
    if (last_check && solved && step == cascade->last)
      finish = elapsed_ms(now_ns, pass_hit_ns);
    if (finish > (last_check && passed ? 1450.f : 540.f)) {
      cascade.reset();
      exchange.reset();
    }
  }
  const bool grading = cascade && last_check;
  const bool sorting = cascade && teaching && s.puzzle.id == "2-2" && sorter_start(g) >= 0;
  const float celebration = grading ? finish : 1e6f;
  const auto pass_impact = solved ? PassImpact::at(celebration) : PassImpact{};
  auto signal = [&](NodeId id) {
    if (cascade) return (elapsed - period * cascade->layer.at(id)) / 220;
    if (playback && animate && playback->trace.layer.at(id) == playback->step) return playback->reaction();
    return -1.f;
  };
  auto cam = s.camera;
  d.transform(cam.x, cam.y + kHeaderHeight, cam.z);
  if (!draft) snap_target.reset();
  if (capturing ? crop_grid : s.settings.grid) {
    // 점 격자는 회로 좌표계에 붙는다. world 간격 20, 중심 (10+20i, 10+20j), 반지름 1.
    // PNG도 같은 grid origin·camera를 쓴다(화면과 출력의 점 위치 일치).
    Pt tl = world({0, kHeaderHeight}), br = world({float(w), float(h)});
    d.world_grid(tl, br, kGrid);
  }
  if (grading && solved && celebration >= 0) {
    d.transform(0, 0, 1);
    draw_celebration(d, celebration);
    d.transform(cam.x, cam.y + kHeaderHeight, cam.z);
  }
  std::map<std::pair<NodeId, int>, int> fan;
  EdgeId hover_edge = 0;
  std::vector<std::pair<Box, std::string>> wire_values;
  std::vector<Segment> guide_wires;
  auto keep_wire = [&](const Route& r) {
    if (teaching && !capturing && !playback && (!armed || s.puzzle.id == "2-2") && s.puzzle.id != "1-1")
      guide_wires.insert(guide_wires.end(), r.segments.begin(), r.segments.end());
  };
  auto keyboard_pin = keyboard_focus && focus == "board" ? board_pin() : std::nullopt;
  auto interaction = key_drop.value_or(mouse);
  auto q = armed ? placement_point(interaction) : world(interaction);
  const auto tray = tray_box();
  const Node* above_tray = nullptr;
  const auto top = std::find_if(g.nodes.rbegin(), g.nodes.rend(), [&](const Node& n) { return body_hit(n, q); });
  const bool over_node = top != g.nodes.rend();
  const bool over_control =
      std::any_of(controls.begin(), controls.end(), [&](auto& c) { return c.box.has(mouse); });
  const bool can_hover = animate && !playback && !draft && !armed && !paste && !editing &&
                         (!keyboard_focus || mouse_after_focus) && gesture == Gesture::None && !over_control &&
                         on_board(mouse);
  auto draw_piece = [&](const Node& n) {
    const auto view = n.id == editing && !capturing ? GateView::EditingConstant : GateView::Board;
    const bool selected = node_id == n.id || selection.contains(n.id);
    const bool held = gesture == Gesture::Move && selected;
    const bool hot = can_hover && !selected && over_node && top->id == n.id;
    auto motion = piece_motion.find(n.id);
    if (hot && motion == piece_motion.end())
      motion = piece_motion.emplace(n.id, PieceMotion{now_ns, PieceMotion::Hover, {}}).first;
    else if (motion != piece_motion.end()) {
      auto& m = motion->second;
      if (hot && m.phase == PieceMotion::Release) m = {now_ns, PieceMotion::Hover, m.sample(now_ns)};
      else if (!hot && m.phase == PieceMotion::Hover)
        m = {now_ns, PieceMotion::Release, m.sample(now_ns)};
    }
    PiecePose pose{.shadow = held ? 1.f : 0.f};
    if (motion != piece_motion.end() && view == GateView::Board)
      pose = motion->second.sample(now_ns, n.id == node_id ? grip.tilt : 0);
    const auto& printed = printed_values(tr, n.id);
    const bool active = (!capturing || crop_values) && printed.node.contains(n.id) && printed.node.at(n.id) > 0;
    // 집기/놓기 그림자: 같은 실루엣에서, 화면 기준 offset·blur를 1/z로 보정해 그린다.
    if (!capturing) draw_gate_shadow(d, n, anchor(n), active, cam.z, pose.shadow, pose.opacity);
    if (animate && view == GateView::Board) {
      float hit = tr.node.contains(n.id) || n.circuit ? bounce(signal(n.id)) : 0;
      pose.stretch.x += (n.kind == Kind::Sub ? -.13f : .10f) * hit;
      pose.stretch.y += .12f * hit;
    }
    draw_gate(d, n, anchor(n), 1, active, pose.opacity, view, !capturing || crop_labels, pose.stretch, pose.tilt);
    if (!playback && !capturing && selected) corners(d, body_box(n));
  };
  const bool from_keyboard = draft && keyboard_pin && (draft->replace || keyboard_pin->side == draft->seeking());
  std::optional<PortRef> candidate;
  std::optional<WirePreview> trial;
  if (draft && !capturing) {
    if (from_keyboard) candidate = keyboard_pin;
    else if (on_board(mouse)) candidate = snap_port(q);
    if (!from_keyboard && draft->replace && (candidate == draft->fixed || candidate == draft->socket))
      candidate.reset();
  }
  const Edge* swapping = candidate ? swap_partner(*candidate) : nullptr;
  if (!capturing && !over_control && !over_node && !draft && !armed && !paste &&
      (gesture == Gesture::None || holding_socket()) && on_board(mouse)) {
    // An output can feed several wires. Only an input has an unambiguous value
    // under the pointer, even when the two squares are close at low zoom.
    const auto pin = wire_handle(q);
    // Keep the small line pointing to a repair clear. A click still
    // reads the value in the middle of the wire.
    const auto* repair = pin && teaching && current_verdict && !passed ? tutorial_cue(tr).change : nullptr;
    if (!pin || (pin->side == Side::In && !showing_hint && (!repair || repair->to != *pin)))
      for (const auto& e : g.edges)
        if ((!pin || e.to == *pin) && closest(displayed_cable(g, e), q).distance < 8 / cam.z)
          hover_edge = e.id;
  }
  if (s.folded.empty()) {
    for (auto& e : g.edges) {
      auto r = displayed_cable(g, e);
      keep_wire(r);
      bool selected = !capturing && e.id == (playback ? playback->wire : edge_id);
      bool known = tr.wire.contains(e.id);
      Color ink = known ? kCableInk : Color{.682f, .694f, .659f};
      if (playback && playback->node && !playback->upstream.contains(e.id) && playback->wire != e.id) ink.a = .25;
      if (draft && (draft->replace == e.id || (swapping && swapping->id == e.id))) ink.a = .25f;
      float width = selected ? 4.8f : known ? kCableWidth : 3.2f;
      CableStyle style = known ? CableStyle::Woven : CableStyle::Waiting;
      if (selected) style = known ? CableStyle::Selected : CableStyle::SelectedWaiting;
      // Only the first wire clears the shared lead. Later branches must leave the join intact.
      const bool shared = ++fan[{e.from.node, e.from.index}] > 1;
      const float clearance = width + 4;
      d.cable(r.points, clearance, kBoard, CableStyle::Clearance, shared ? kSocketLead + 2 * clearance : 0);
      float phase = -1;
      float duration = period;
      if (animate && known) {
        if (cascade) {
          const int start_layer = cascade->layer.at(e.from.node);
          // The two long leads meet the branches from ReLU at their own gates.
          if (exchange || sorting) duration *= cascade->layer.at(e.to.node) - start_layer;
          phase = (elapsed - start_layer * period) / duration;
        } else if (playback && (playback->playing || playback->progress() > 0) && playback->trace.layer.at(e.from.node) == playback->step)
          phase = playback->progress();
      }
      const auto connected = connections.find(e.id);
      const bool echo = connected != connections.end();
      const bool from_input = echo && connected->second.side == Side::In;
      const float contact = echo ? 1 - age(connected->second.time) / 205 : 0;
      if (echo) phase = from_input ? contact : 1 - contact;
      // Let the dot meet the rim, still opaque. Ease the last few frames of
      // a long, fast lead without changing the arrival time of its layer.
      const bool tracing = ((grading && solved) || exchange || sorting) && known && !echo;
      const auto* end = tracing && phase >= 0 && phase < 1 ? g.find(e.to.node) : nullptr;
      const bool arriving = end && (exchange || sorting || end->kind == Kind::Output) && !r.segments.empty();
      if (arriving) {
        const float t = std::max(0.f, 1 - (1 - phase) * duration / std::min(duration, float(kPassLiftMs)));
        phase += (1 - phase) * t * t;
        phase *= 1 - std::min(.5f, pin_radius(*end) / r.segments.back().end_distance);
      }
      // The ink follows each packet, then fades back into the original weave.
      if (tracing && phase >= 1) {
        const float t = smooth((phase - 1) * duration / 320);
        ink = {std::lerp(accent.r, ink.r, t), std::lerp(accent.g, ink.g, t), std::lerp(accent.b, ink.b, t)};
      }
      d.cable(r.points, width, ink, style);
      if (tracing && phase > 0 && phase < 1 && !r.segments.empty()) {
        // Both spans start at the socket. Moving the origin also moves the weave.
        std::vector<Pt> wet;
        for (const auto& segment : r.segments) {
          wet.push_back(segment.a);
          if (segment.end_distance >= phase * r.segments.back().end_distance) break;
        }
        wet.push_back(r.at(phase));
        d.cable(wet, width, accent, style);
      }
      if (phase >= 0 && phase <= 1) {
        // A click ripples from the released terminal. Computation always travels forward.
        Color core = kInk, trail = kPaper;
        core.a = trail.a = ink.a * smooth(8 * (arriving ? phase : std::min(phase, 1 - phase)));
        for (int j = 5; j >= 0; --j) {
          auto at = r.at(phase + (from_input ? j : -j) * .015f);
          d.disc(at.x, at.y, 1.65f - .2f * j, trail);
        }
        auto at = r.at(phase);
        if (arriving || (teaching && !echo)) {
          d.disc(at.x, at.y, 7.5f, trail);
          d.disc(at.x, at.y, 5.5f, {accent.r, accent.g, accent.b, core.a});
        } else {
          d.disc(at.x, at.y, 3.9f, core);
          d.disc(at.x, at.y, 2.5f, trail);
        }
        if (echo) {
          auto pin = r.at(from_input ? 1 : 0);
          d.ring(pin.x, pin.y, 11 + 12 * (1 - contact), 2 * contact, kInk);
        }
      }
      bool read_wire = capturing ? crop_values && e.id == edge_id : (selected || hover_edge == e.id) && keyboard_pin != e.to;
      // Values stay with the active layer while paused and when stepping by hand.
      if (teaching && playback && known && playback->trace.layer.at(e.from.node) == playback->step)
        read_wire = true;
      if (read_wire) {
        const auto& printed = printed_values(tr, e.from.node);
        auto val = known ? number(printed.ports.at({e.from.node, e.from.index}))
                         : playback && playback->trace.values.wire.contains(e.id) ? "…" : "—";
        // A long wire can have its midpoint offscreen. Keep the readout near the pointer.
        const bool at_grip = selected && teaching && !capturing && wire_handle(q) == e.to;
        Pt at = screen(hover_edge == e.id && !at_grip ? closest(r, q).point : r.mid);
        if (at.x >= 0 && at.x <= w && at.y >= kHeaderHeight && at.y <= h) {
          float width = d.text_width(val, Font::Mono) + 14;
          wire_values.emplace_back(wire_label(*this, r, at, width, wire_values), val);
        }
      }
      if (selected && !playback)
        for (size_t i = 0; i < e.bends.size(); ++i) {
          auto p = e.bends[i];
          d.disc(p.x, p.y, 4 / cam.z, kInk);
          if (int(i) != bend)
            d.disc(p.x, p.y, 2.8 / cam.z, kPaper);
        }
    }
    for (auto [f, n] : fan)
      if (n > 1) {
        auto p = port(*g.find(f.first), Side::Out, f.second);
        d.disc(p.x + kSocketLead, p.y, 3, kInk);
      }
    // Route the preview underneath the same artwork as a connected wire.
    bool blocked = false;
    if (draft && !capturing) {
      const auto fixed = draft->grip();
      auto from = port(*g.find(fixed.node), fixed.side, fixed.index);
      Pt end = q;
      blocked = candidate && wire_rejection(*candidate);
      // A pencil value is for this input only. It never writes a check or a history entry.
      if (candidate && !blocked && !definition_edit &&
          !(draft->replace && (*candidate == draft->fixed || *candidate == draft->socket)))
        trial.emplace(connected_graph(*candidate), cs.inputs);
      if (candidate != snap_target) {
        snap_target = candidate;
        snap_at = now_ns;
      }
      if (candidate && (!blocked || from_keyboard))
        end = port(*g.find(candidate->node), candidate->side, candidate->index);
      if (swapping) {
        for (int i = 0; i < 2; ++i) {
          Edge rerouted = *g.edge_into({swapping->to.node, Side::In, i});
          rerouted.to.index = 1 - i;
          d.cable(path(g, rerouted).points, 3.1f, kMute, CableStyle::Draft);
        }
      } else {
        const bool ready = candidate && !blocked;
        const bool repatch = ready && draft->new_source(*candidate);
        const auto preview = ready && candidate->side != draft->seeking() ? path(g, draft->connection(*candidate, shift))
                                                                        : draft_cable(from, end, !ready);
        keep_wire(preview);
        d.cable(preview.points, ready ? 3.1f : 2.6f, kMute, CableStyle::Draft);
        if (!candidate && !from_keyboard && on_board(mouse) && (moved || !draft->bends.empty())) {
          d.disc(end.x, end.y, 5 / cam.z, kBoard);
          d.disc(end.x, end.y, 3.2f / cam.z, kMute);
        }
        if (ready && !definition_edit && !preview.segments.empty() && preview.segments.back().end_distance * cam.z > 84) {
          // Guided arithmetic puts the held value in the equation instead.
          const auto [source, target] = draft->pins(*candidate);
          const auto kind = g.find(target.node)->kind;
          const bool equation = teaching && (!draft->replace || repatch) && (kind == Kind::Add || kind == Kind::Sub);
          if (auto v = tr.ports.find({source.node, source.index}); kind != Kind::Output && !equation && v != tr.ports.end()) {
            const auto text = number(v->second);
            const auto at = screen(preview.mid);
            if (at.x > 0 && at.x < w && at.y > kHeaderHeight && at.y < h) {
              const auto box = wire_label(*this, preview, at, d.text_width(text, Font::Mono) + 14, wire_values);
              if (box.w) wire_values.emplace_back(box, text);
            }
          }
        }
      }
      for (auto& b : draft->bends) d.disc(b.x, b.y, 3 / cam.z, kMute);
    }
    std::erase_if(removed,
                  [&](const auto& p) { return !animate || p.second.motion.finished(now_ns) || g.find(p.first); });
    for (const auto& [id, copy] : removed) {
      auto pose = copy.motion.sample(now_ns);
      const auto& n = copy.node;
      draw_gate_shadow(d, n, anchor(n), copy.active, cam.z, pose.shadow, pose.opacity);
      draw_gate(d, n, anchor(n), 1, copy.active, pose.opacity, GateView::Ghost, 1, pose.stretch, pose.tilt);
    }
    for (auto& n : g.nodes) {
      bool inspecting = playback && playback->node == n.id;
      bool current = playback && playback->trace.layer.at(n.id) == playback->step;
      if (inspecting && n.kind != Kind::Output && n.kind != Kind::Input) corners(d, body_box(n));
      const float phase = signal(n.id);
      const bool marked = n.kind == Kind::Output ? inspecting : current;
      // A spring crosses zero more than once. The socket should emit just one fading ring.
      const float wave = phase >= 0 ? smooth(phase * 1.4f) : 1;
      const bool closing = grading && n.kind == Kind::Output;
      if (marked || (cascade && wave < 1 && !closing)) {
        const float radius = marked ? 12 + 7 * bounce(phase) : 11 + 8 * wave;
        Color ink = kInk;
        if (!marked) ink.a = (solved ? .55f : 1.f) * (1 - wave);
        for (int i = 0; i < std::max(1, output_count(n)); ++i) {
          auto pt = port(n, n.kind == Kind::Output ? Side::In : Side::Out, i);
          bool known = n.kind == Kind::Output ? tr.node.contains(n.id) : tr.ports.contains({n.id, i});
          if (known) d.ring(pt.x, pt.y, radius, 1.5, ink);
        }
      }
      if (board_entry && now_ns < guide_started &&
          (n.kind == Kind::Input || (n.kind == Kind::Relu && board_entry->sort_start >= 0))) continue;
      if (n.kind == Kind::Input || n.kind == Kind::Output) {
        bool labels = !capturing || crop_labels;
        if (definition_edit)
          definition_io(d, s, n, labels);
        else {
          const auto& printed = printed_values(tr, n.id);
          const bool travelling = exchange && elapsed < 0 && n.kind == Kind::Input;
          if (!capturing && !armed && !draft && !paste && !over_control && on_board(mouse) &&
              !travelling && gesture == Gesture::None && body_hit(n, q)) {
            under = "value-" + std::to_string(n.id);
            hint_node = &n;
            std::string value = printed.node.contains(n.id) ? exact_number(printed.node.at(n.id))
                                : playback && playback->trace.values.node.contains(n.id) ? "…" : s.text("Not wired", "연결 대기");
            tooltip = n.port_label() + "  " + value;
            if (n.kind == Kind::Output)
              tooltip += s.text("   Target ", "   목표 ") + number(cs.target.at(n.name)) + (current_verdict && !playback ? s.text("   ·   Inspect", "   ·   계산 보기") : "");
            hint = screen(anchor(n));
          }
          const bool changes = compare && n.kind == Kind::Input && cs.inputs.contains(n.name) &&
                               cs.inputs.at(n.name) != compare->inputs.at(n.name);
          const bool tentative = trial && n.kind == Kind::Output && trial->values.output.at(n.name) != tr.output.at(n.name);
          const bool pending = n.kind == Kind::Output && awaiting_signal(n.id);
          const bool arrived = (!grading || celebration >= 0) && !pending;
          node_io(d, n, tentative ? trial->values : printed, s, cs, checked && arrived ? &*s.verdict : nullptr,
                  labels, !travelling && (!capturing || crop_values),
                  playback && playback->trace.values.node.contains(n.id) && !tr.node.contains(n.id),
                  bounce(phase), celebration, pass_impact, changes && !travelling,
                  tentative ? Readout::Preview : pending ? Readout::Previous : Readout::Live);
        }
        continue;
      }
      const bool at_tray = n.id == node_id && selection.size() == 1 && !s.drawer && !capturing && !playback &&
                           !editing && !armed && !paste && !draft && node_bounds(n).overlaps(tray);
      const bool just_placed = piece_motion.contains(n.id);
      if (at_tray && (gesture == Gesture::Move || (!tray.has(mouse) && (body_hit(n, q) || just_placed))))
        above_tray = &n;
      else
        draw_piece(n);
      if (n.circuit && !editing && !capturing && !armed && !draft && gesture == Gesture::None) {
        int input = 0, output = 0;
        for (const auto& pin : n.circuit->nodes) {
          if (pin.kind != Kind::Input && pin.kind != Kind::Output) continue;
          bool is_input = pin.kind == Kind::Input;
          Pt at = screen(port(n, is_input ? Side::In : Side::Out, is_input ? input++ : output++));
          if (std::abs(at.x - mouse.x) <= 14 && std::abs(at.y - mouse.y) <= 14) {
            under = "port-" + std::to_string(n.id) + "-" + std::to_string(pin.id);
            hint_node = &n;
            tooltip = pin.port_label();
            hint = at;
          }
        }
      }
      if (!editing && !capturing && (n.kind == Kind::AddConst || n.kind == Kind::MulConst) &&
          constant_slot(n).has(q)) {
        under = "constant-" + std::to_string(n.id);
        hint_node = &n;
        tooltip = exact_number(n.constant);
        hint = screen(constant_slot(n).center());
      }
    }
    if (exchange && elapsed < 0) exchange_inputs(d, *this, cs);
    if (age(rejected_at) < 145) d.ring(rejected.x, rejected.y, 11 + 8 * bounce(age(rejected_at) / 145), 2, kRed);
    if (snap_target && draft && !capturing) {
      const auto& node = *g.find(snap_target->node);
      Pt target = port(node, snap_target->side, snap_target->index);
      if (blocked) {
        float r = 7 / cam.z;
        d.stroke({{target.x - r, target.y + r}, {target.x + r, target.y - r}}, 2 / cam.z, kRed);
      } else if (!keyboard_pin) {
        float radius = pin_radius(node) + (5 + 4 * bounce(age(snap_at) / 105)) / cam.z;
        if (snap_target->side == Side::Out)
          d.ring(target.x, target.y, radius, 1.8f / cam.z, accent);
        else {
          draw_input_focus(d, target, radius, 1.8f / cam.z, accent);
          if (g.edge_into(*snap_target))
            draw_input_focus(d, target, radius + 3 / cam.z, 1 / cam.z, kMute);
        }
      }
    }
    if (editing && !capturing) {
      auto r = constant_field;
      d.round_rect(r.x - 1.5f, r.y - 1.5f, r.w + 3, r.h + 3, r.h / 2 + 1.5f, invalid_constant ? kRed : kInk);
      d.round_rect(r.x, r.y, r.w, r.h, r.h / 2, kPaper);
    }
    if (paste && !capturing && placement_area(screen(paste->at))) draw_paste(d);
    if (marquee && !capturing) {  // 사각 선택: 가는 잉크 + 아주 옅은 채움
      Box m = *marquee;
      d.rect(m.x, m.y, m.w, m.h, {20 / 255.f, 21 / 255.f, 25 / 255.f, 6 / 255.f});
      d.frame(m.x, m.y, m.w, m.h, 1 / float(cam.z), kInk);
    }
  } else {
    Node chip;
    chip.kind = Kind::Circuit;
    chip.name = s.folded;
    chip.x = w / 2.f;
    chip.y = (h - kHeaderHeight) / 2.f;
    chip.circuit = std::shared_ptr<const Graph>(std::shared_ptr<const Graph>{}, &g);
    int in = 0, out = 0;
    for (auto& n : g.nodes) {
      if (n.kind == Kind::Input)
        d.cable(route(port(n, Side::Out), port(chip, Side::In, in++)).points, kCableWidth, kCableInk);
      if (n.kind == Kind::Output)
        d.cable(route(port(chip, Side::Out, out++), port(n, Side::In)).points, kCableWidth, kCableInk);
    }
    for (auto& n : g.nodes)
      if (n.kind == Kind::Input || n.kind == Kind::Output)
        node_io(d, n, tr, s, cs, nullptr, !capturing || crop_labels, !capturing || crop_values);
    draw_gate(d, chip, anchor(chip), 1, false, 1, GateView::Board, !capturing || crop_labels);
  }
  d.transform(0, 0, 1);
  // A lifted piece passes in front of its tray but stays behind the fixed tools.
  const bool crosses_tray =
      armed && (returning || over_tray_or_margin(interaction) || preview_bounds(q).overlaps(dock_box()));
  Box pickup;
  auto draw_raised = [&] {
    auto paint = [&] {
      if (returning) draw_return(d, now_ns);
      if (armed) {
        pickup = draw_pickup(d, interaction, q, grip);
      } else if (above_tray) {
        dim_tray(d, node_bounds(*above_tray), 1);
        d.transform(cam.x, cam.y + kHeaderHeight, cam.z);
        draw_piece(*above_tray);
        d.transform(0, 0, 1);
      }
    };
    // At high zoom a lead can reach the history or case row even with the cursor outside both.
    const auto left = history_box(), right = inspection_box();
    const auto bounds = returning ? Box{0, 0, float(w), float(h)}
                        : armed   ? preview_bounds(q)
                                  : node_bounds(*above_tray);
    if (bounds.y + bounds.h + 24 < left.y ||
        (bounds.x - 12 > left.x + left.w && bounds.x + bounds.w + 12 < right.x)) {
      paint();
      return;
    }
    d.clip({0, kHeaderHeight}, {float(w), left.y});
    paint();
    d.clip({left.x + left.w, left.y}, {right.x, float(h)});
    paint();
    d.clip({0, 0}, {float(w), float(h)});
  };
  if (armed && !capturing && !crosses_tray) draw_raised();
  if (swapping && !from_keyboard) {
    const auto& n = *g.find(swapping->to.node);
    auto box = detail_box(n, screen(anchor(n)).x, 130, 28);
    d.round_rect(box.x, box.y, box.w, box.h, 6, kInk);
    d.centered(s.text("Release to swap", "놓으면 입력 맞바꾸기"), box.center(), Font::Small, kPaper);
  }
  for (const auto& [box, value] : wire_values) {
    d.round_rect(box.x, box.y, box.w, box.h, 6, kPaper);
    d.centered(value, box.center(), Font::Mono, kInk);
  }
  if (crop_save && crop) {
    // 범위 안만 PNG로. 조작 UI는 capturing=true 동안 그려지지 않았다.
    d.capture_board(capture_file.string(), crop->x, crop->y, crop->w, crop->h);
    crop_save = false;
    show_capture = true;  // 저장 성공 처리(파일 선택창)는 present 뒤 workbench에서
  }
  Box keyboard_hint{};
  if (playback)
    draw_probe(d);
  else if (!capturing)
    keyboard_hint = draw_board_focus(d, tr);
  d.rect(0, 0, w, kHeaderHeight, kBoard);
  d.rect(0, kHeaderHeight - 1, w, 1, hair);
  if (!capturing) d.rect(w - 158, kHeaderCenter - 13, 1, 26, hair);
  if (definition_edit) {
    auto name = d.fitted_text(s.library[definition_edit->index].name, Font::Title, w - 350);
    d.fixed_label(name, {168 + d.text_width(name, Font::Title) / 2, kHeaderCenter}, Font::Title, kInk);
  } else if (capturing) {
    d.fixed_label(s.text("Capture area", "범위 캡처"), {62, kHeaderCenter}, Font::Body, secondary);
  }
  const bool suggest_compare = !capturing && !definition_edit &&
                               draw_tutorial(d, tr, trial ? &*trial : nullptr, keyboard_hint, guide_wires, now_ns, elapsed);
  if (crop) {
    draw_capture(*this, d);
    if (!banner.empty()) {
      d.round_rect((w - notice_width) / 2, kHeaderHeight + 16, notice_width, 30, 5, kInk);
      d.centered(banner, {w / 2.f, kHeaderHeight + 31}, Font::Body, kPaper);
    }
    return;
  }
  auto b = dock_box();
  if (playback) paper_tools(d, b);
  else if (tray.w) {
    d.round_rect(tray.x, tray.y + 8, tray.w, tray.h - 6, 15, kBoard);
    if (tray.y - b.y > 1) paper_tools(d, {b.x, b.y, b.w, tray.y - b.y});
  }
  if (b.w && !playback && !definition_edit && b.y + 30 < tray.y) {
    auto ink = kMute;
    ink.a = dock_motion.opacity * smooth((tray.y - b.y - 30) / 18);
    d.centered(s.text("My circuits", "내가 만든 회로"), {b.x + 28 + d.text_width(s.text("My circuits", "내가 만든 회로"), Font::Body) / 2, b.y + 23}, Font::Body, ink);
    // Keep the ink on the sheet while it closes, independently of keyboard and pointer ownership.
    if (const auto r = library_search_box(); r.w && !searching) {
      auto paper = light;
      auto text = ink;
      paper.a = text.a = ink.a * smooth((tray.y - b.y - 38) / 14) * smooth((b.w - 390) / 18);
      d.round_rect(r.x, r.y, r.w, r.h, 5, paper);
      auto label =
          library_query.empty() ? s.text("Search circuits or pins", "회로 또는 단자 검색") : d.fitted_text(library_query, Font::Body, r.w - 20);
      d.centered(label, {r.x + 10 + d.text_width(label, Font::Body) / 2, r.center().y}, Font::Body, text);
    }
    const float content_top = b.y + 38, content_bottom = tray.y;
    if (content_bottom - content_top >= 26 && library_matches().empty()) {
      auto text = library_query.empty() ? s.text("Select parts and press ⌘G to save a circuit", "조각을 선택하고 ⌘G로 회로를 보관하세요") : s.text("No circuits found", "검색 결과가 없습니다");
      d.centered(text, {w / 2.f, (content_top + content_bottom) / 2}, Font::Body, ink);
    }
  }
  auto used = tray_usage(g);
  float lift_step = !animate || !tray_frame || now_ns < tray_frame
                        ? 1.f
                        : std::min(1.f, float(now_ns - tray_frame) / 105000000.f);
  tray_frame = now_ns;
  if (playback) tray_lift.clear();
  const auto held = held_parts();
  auto requested = [&](Kind kind) { return held.contains(kind) ? held.at(kind) : 0; };
  for (auto& c : controls) {
    auto r = c.box;
    auto p = r.center();
    bool over = !key_hint && r.has(mouse) && (pressed_control.empty() || pressed_control == c.id);
    Color ink = c.enabled ? kInk : hair;
    if (over || (key_hint && focus == c.id)) {
      under = c.id;
      number_key = c.number_key;
      hint_node = nullptr;
      tooltip = c.label;
      hint = p;
    }
    auto& id = c.id;
    if (id.starts_with("capture-thumbnail")) continue;
    const bool highlighted = over || (key_hint && focus == id);
    if (id.starts_with("trace")) draw_transport(d, c, over);
    else if (id == "lobby") {
      if (highlighted) d.round_rect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, 8, light);
      if (pressed_control == id && over && animate) p.y += 1;
      icon(d, p, "house", 20, highlighted ? accent : secondary);
    } else if (id == "puzzles") {
      if (over) d.round_rect(r.x, r.y + 2, r.w, r.h - 4, 8, light);
      d.fixed_label(s.puzzle.id, {r.x + 23, p.y}, Font::Mono, kInk);
      d.disc(r.x + 47, p.y, 2.6f, kVermilion);
      d.fixed_label(slot_label(s), {r.x + 80, p.y}, Font::Body, kInk);
      icon(d, {r.x + 118, p.y}, "chevron.down", 12, secondary);
    } else if (id.starts_with("guide-")) {
      if (highlighted && id != "guide-close") tooltip.clear();
      if (id != "guide-close" && id != "guide-open") {
        draw_guide_button(d, *this, c, over, suggest_compare);
        continue;
      }
      const Color text = highlighted ? kInk : secondary;
      if (over) d.round_rect(r.x, r.y + 2, r.w, r.h - 4, 8, {.08f, .09f, .06f, .065f});
      icon(d, {r.x + r.w - 18, p.y}, id == "guide-close" ? "chevron.up" : "chevron.down", 14, text);
      if (id == "guide-open") d.fixed_label(c.label, {p.x - 12, p.y}, Font::Body, text);
    } else if (id == "reuse-chip") {
      if (auto index = saved_sorter()) {
        const auto& saved = s.library[*index];
        Node chip;
        chip.kind = Kind::Circuit;
        chip.name = saved.name;
        chip.circuit = std::shared_ptr<const Graph>(std::shared_ptr<const Graph>{}, &saved.graph);
        draw_tray_piece(d, c, chip, s.puzzle.sorters, used[Kind::Circuit], requested(Kind::Circuit), highlighted,
                        lift_step);
      }
    } else if (id.starts_with("part-")) {
      Node n;
      n.kind = tray_kinds()[id.back() - '0'];
      n.constant = n.kind == Kind::MulConst;
      int limit = definition_edit ? 0 : tray_limit(s.puzzle, n.kind);
      draw_tray_piece(d, c, n, limit, used[n.kind], requested(n.kind), highlighted, lift_step);
    } else if (id == "dock") {
      d.round_rect(r.x, r.y, r.w, r.h, 12, highlighted && !armed ? light : kBoard);
      if (r.x > tray.x + 10) d.rect(r.x - 8, r.y + 12, 1, 44, hair);
      icon(d, {p.x, p.y - 5}, dock_motion.open ? "folder.fill" : "folder", 28, dock_motion.open ? accent : kInk);
      d.centered(s.text("Library", "내 회로"), {p.x - 8, p.y + 20}, Font::Small, kInk);
      icon(d, {p.x + 22, p.y + 20}, dock_motion.open ? "chevron.down" : "chevron.up", 11, kInk);
    } else if (id.starts_with("chip-")) {
      if (highlighted)
        d.round_rect(r.x, r.y, r.w, r.h, 8, {light.r, light.g, light.b, .45f});
    } else if (id == "cost") {
      int cost = wire_cost(g);
      for (int i = 0; i < s.puzzle.max_edges; ++i) {
        float a = 2 * M_PI * i / s.puzzle.max_edges - M_PI / 2;
        d.stroke({{p.x + 15 * cosf(a), p.y + 15 * sinf(a)}, {p.x + 20 * cosf(a), p.y + 20 * sinf(a)}}, 2,
                 i < cost ? kInk : hair);
      }
      icon(d, p, "cable.connector", 14, kInk);
    } else if (id.starts_with("case-")) {
      int i = std::stoi(id.substr(5));
      const bool pass = current_verdict && s.verdict->cases[i].pass;
      const float delay = passed ? std::lerp(float(kPassLiftMs), float(kPassResolveMs),
                                             float(i) / std::max(1, int(s.puzzle.cases.size()) - 1))
                                 : i * 40.f;
      float r = (over ? 5.f : 4.f) + 3 * bounce((celebration - delay) / 220);
      if (pass) {
        d.disc(p.x, p.y, r + .65f, passed ? accent : kInk);
      } else if (current_verdict && !s.verdict->cases[i].waiting) {
        // A tick on the selected input can coexist with a failed inspection.
        // Keep the first counterexample visible in its existing control.
        if (s.guide && !playback && s.verdict->cases[s.sample].pass && s.verdict->first_counterexample == i)
          d.ring(p.x, p.y, 9.5f, 1.5f, kRed);
        d.disc(p.x, p.y, r + 2, kRed);
        for (int side : {-1, 1})
          d.stroke({{p.x - 2.6f, p.y - side * 2.6f}, {p.x + 2.6f, p.y + side * 2.6f}}, 1.6f, kPaper);
      } else {
        d.ring(p.x, p.y, r, 1.45f, kMute);
        if (current_verdict) d.rect(p.x - 2, p.y - .6, 4, 1.2, kMute);
      }
      if (i == s.sample) d.rect(p.x - 6, p.y + 13, 12, 2, kInk);
      if (checked && i == 0)
        draw_case_total(d, {p.x + (s.puzzle.cases.size() - 1) * kCasePitch / 2, p.y + 31});
    } else if (id == "check") {
      // Keep the complete result in the accessibility label. A stationary pointer
      // should not put a second tally beside the save or next-puzzle action.
      if (highlighted && !definition_edit && s.folded.empty()) {
        const bool resting = passed && last_check && hover == "check" && hover_start <= *last_check;
        if (grading || resting || (passed && tutorial_check_at(check_tag().center())))
          tooltip.clear();
        else if (current_verdict)
          tooltip = check_action(s, current_verdict, passed);
        else if (tutorial_check_at(check_tag().center()))
          tooltip = s.text("Check all ", "") + std::to_string(s.puzzle.cases.size()) +
                    s.text(" cases · Space", "개 모두 검사 · Space");
      }
      if (passed) d.ring(p.x, p.y, 31, 1.5, accent);
      const float press = grading ? 3 * bounce(since_start / 170) : 0;
      d.disc(p.x, p.y, 26 + press, ink);
      icon(d, p,
           definition_edit                      ? "square.and.arrow.down"
           : !s.folded.empty()                  ? "arrow.up.left.and.arrow.down.right"
           : passed && !s.puzzle.introductory() ? "square.and.arrow.down"
                                                : "play.fill",
           19, kPaper);
    } else if (id == "remove") {
      d.disc(p.x, p.y, 8, highlighted ? kRed : hair);
      d.disc(p.x, p.y, 7, highlighted ? Color{.94, .42, .38} : light);
      icon(d, p, "xmark", 9, highlighted ? kInk : kMute);
    } else if (id == "next-puzzle") {
      if (highlighted) tooltip.clear();
      draw_check_tag(d, c.label, true);
    } else if (id == "open-2-2" || id == "exit-definition" || id == "save-circuit" ||
               id == "apply-revision" || id == "capture-save" || id == "capture-close") {
      bool primary = id == "capture-save";
      d.round_rect(r.x, r.y, r.w, r.h, primary ? 6 : 9, primary ? kInk : hair);
      if (!primary) d.round_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 8, highlighted ? light : kPaper);
      d.centered(c.label, p, Font::Small, primary ? kPaper : kInk);
    } else if (id != "restore" && id != "search") {
      if (over && c.enabled) d.round_rect(r.x, r.y, r.w, r.h, 5, light);
      std::string sym = id == "capture"           ? "camera"
                        : id == "fullscreen"      ? (win && (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN)
                                                         ? "arrow.down.right.and.arrow.up.left"
                                                         : "arrow.up.left.and.arrow.down.right")
                        : id == "settings"        ? "gearshape"
                        : id == "undo"            ? "arrow.uturn.backward"
                        : id == "redo"            ? "arrow.uturn.forward"
                        : id == "previous"        ? "chevron.left"
                        : id == "next"            ? "chevron.right"
                        : id.starts_with("edit-") ? "pencil"
                                                  : "xmark";
      // SF Symbols include different amounts of whitespace around their visible strokes.
      const float size = id == "capture"                                       ? 21
                         : id == "fullscreen"                                  ? 22
                         : id == "settings"                                    ? 19
                         : id.starts_with("edit-") || id.starts_with("forget") ? 12
                                                                               : 17;
      const bool tool = id == "capture" || id == "fullscreen" || id == "settings";
      icon(d, p, sym, size, tool && !highlighted ? secondary : ink);
    }
    if (key_hint && focus == id && !c.number_key) {
      if (id == "check")  // 원형 검사 버튼: 원형 초점 윤곽
        d.ring(p.x, p.y, r.w / 2 + 3, 1, kMute);
      else if (id == "remove")
        d.ring(p.x, p.y, 11, 1, kRed);
      else if (id == "next-puzzle")
        d.frame(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 1.5, accent, 12);
      else
        d.frame(r.x, r.y, r.w, r.h, 1.5, accent, 8);
    }
  }
  displayed_sorter.reset();
  if (!playback) draw_library_cards(d, now_ns);
  if (returning && !returning->destination) returning.reset();
  if (crosses_tray || above_tray || returning) draw_raised();
  bool show_notice = !(armed || paste) || !can_restore;
  if ((armed || paste) && !definition_edit) {
    auto reason = paste ? paste_shortfall() : place_shortfall();
    if (notice == reason) show_notice = false;
    std::string text = reason;
    if (text.empty()) {
      for (const auto& [kind, count] : held) {
        if (!text.empty()) text += " · ";
        text += kind == Kind::Circuit ? s.text("Sorter", "정렬기") : part_name(kind, s.settings.language);
        if (count > 1) text += " × " + std::to_string(count);
      }
    }
    auto cursor = paste ? screen(paste->at) : interaction;
    const float speed = drag_speed * std::exp(-age(drag_at) / drag_settle_ms);
    // Let the part lift before showing its name. Shortages are visible even in flight.
    const float alpha = animate && armed && !key_drop && reason.empty()
                            ? smooth((age(pick_at) - 95) / 80) * (1 - smooth((speed - .13f) / .31f))
                            : 1;
    if (alpha > 0 && !text.empty() && (pickup.w || placement_area(cursor) || !reason.empty())) {
      const float width = d.text_width(text, Font::Small) + 18;
      auto box = pickup.w ? pickup : preview_bounds(paste ? paste->at : q);
      const auto label = stock_tip(box, width);
      Color paper = kPaper, ink = !reason.empty() ? kRed : armed ? accent : kMute;
      paper.a = ink.a = alpha;
      d.round_rect(label.x, label.y, label.w, label.h, 5, paper);
      d.centered(text, label.center(), Font::Small, ink);
    }
  }
  const bool from_piece = hover.starts_with("part-") || hover == "reuse-chip";
  if (under != hover && !(from_piece && under.empty() && tray.has(mouse))) {
    const bool adjacent =
        !under.empty() && !hover.empty() && now_ms - hover_start >= (from_piece && number_key ? 180 : 500);
    hover = under;
    hover_start = now_ms - (adjacent ? 260 : 0);
  }
  const bool piece_tip = number_key != 0;
  if (!tooltip.empty() &&
      !(hint_node && ((playback && playback->node) || (keyboard_focus && focus == "board"))) &&
      page == Page::None && gesture == Gesture::None && !armed && !draft && !paste &&
      !(playback && playback->scrubbing) && now_ms - hover_start >= (piece_tip ? (key_hint ? 0 : 180) : 500)) {
    auto split = tooltip.find('\n');
    auto title = d.fitted_text(tooltip.substr(0, split), Font::Small, w - (piece_tip ? 60 : 48));
    auto row = split == std::string::npos ? "" : d.fitted_text(tooltip.substr(split + 1), Font::Mono, w - 48);
    float width = std::max(d.text_width(title, Font::Small), row.empty() ? 0.f : d.text_width(row, Font::Mono)) +
                  (piece_tip ? 50 : 22);
    float height = piece_tip ? 32 : row.empty() ? 25 : 46;
    Box tip{std::clamp(hint.x - width / 2, 5.f, w - width - 5),
            std::clamp(hint.y < kHeaderHeight ? hint.y + 27 : hint.y - 48, 5.f, h - height - 5), width, height};
    if (hint_node) tip = detail_box(*hint_node, hint.x, width, height);
    else if (under == "check" || under == "trace" || under.starts_with("case-"))
      tip = result_tip(*this, hint, width, height);
    else if (piece_tip || under == "dock" || under.starts_with("trace-") || under.starts_with("chip-") ||
             under.starts_with("edit-") || under.starts_with("forget-") || under == "previous" ||
             under == "next" || under == "search")
      tip.y = b.y - height - 7;
    else if (hint.y < kHeaderHeight)
      tip.y = kHeaderHeight - 8;
    d.round_rect(tip.x, tip.y, width, height, 5, kInk);
    if (piece_tip) {
      d.centered(title, {tip.center().x - 13, tip.center().y}, Font::Small, kPaper);
      d.round_rect(tip.x + tip.w - 26, tip.y + 6, 20, 20, 4, kPaper);
      d.centered(std::to_string(number_key), {tip.x + tip.w - 16, tip.center().y}, Font::Mono, kInk);
    } else
      d.centered(title, {tip.center().x, tip.y + 12.5f}, Font::Small, row.empty() ? kPaper : kFaint);
    if (!row.empty()) d.centered(row, {tip.center().x, tip.y + 32}, Font::Mono, kPaper);
  }
  if (show_notice && !banner.empty()) {
    auto button = restore_button(*this);
    float width = notice_width + (can_restore ? button.w : 0);
    float left = w / 2.f - width / 2;
    d.round_rect(left, button.y, width, button.h, 7, kInk);
    d.centered(banner, {left + notice_width / 2, button.center().y}, Font::Body, kPaper);
    if (can_restore) {
      d.rect(button.x, button.y + 7, 1, button.h - 14, kMute);
      if (button.has(mouse) || (keyboard_focus && focus == "restore"))
        d.round_rect(button.x + 3, button.y + 3, button.w - 6, button.h - 6, 5, {.24, .24, .24});
      d.centered(s.text("Undo", "되돌리기"), button.center(), Font::Body, kPaper);
    }
  }
  draw_thumbnail(*this, d, now_ms);
  if (!intro) draw_backdrop(d, now_ms);
}
void Editor::draw_backdrop(Draw& d, Uint64 now_ms) {
  float opacity = backdrop_opacity(now_ms);
  if (opacity > 0 && backdrop_page != Page::None) {
    bool settings = backdrop_page >= Page::Settings && backdrop_page <= Page::Controls;
    bool composing = backdrop_page == Page::Name || backdrop_page == Page::Rename;
    d.frost(0, 0, w, h, 0, composing ? 4 : settings ? 5 : 3,
            composing ? Color{kPaper.r, kPaper.g, kPaper.b, 184 / 255.f} :
            settings ? Color{kPaper.r, kPaper.g, kPaper.b, 222/255.f} : Color{kInk.r, kInk.g, kInk.b, .45f}, opacity);
  }
}
}  // namespace nnc
