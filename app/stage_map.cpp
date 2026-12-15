#include "editor.hpp"
#include "intro_art.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
using namespace intro_art;
namespace {
constexpr float pitch = 192, rail = -42, practice = 112;
constexpr Color quiet{.45f, .45f, .415f};
struct Stage {
  const char* id;
  int column;
  bool side = false;
  float x() const { return (column - 2) * pitch; }
  float y() const { return side ? practice : rail; }
};
// A practice problem hangs from the task that unlocks it. The top line reads just like a circuit.
constexpr Stage stages[] = {{"1-1", 0}, {"1-2", 1}, {"2-1", 2}, {"2-2", 3}, {"3-1", 4},
                            {"1-3", 2, true}, {"2-3", 3, true}};

void wire(Draw& d, const std::vector<Pt>& path, float t, Color color, float width) {
  if (t <= 0) return;
  if (t >= 1) {
    d.stroke(path, width, color);
    return;
  }
  auto length = [&](size_t i) {
    return std::abs(path[i].x - path[i-1].x) + std::abs(path[i].y - path[i-1].y);
  };
  float left = 0;
  for (size_t i = 1; i < path.size(); ++i) left += length(i) * t;
  std::vector<Pt> part{path.front()};
  for (size_t i = 1; i < path.size(); ++i) {
    const Pt a = path[i-1], b = path[i];
    if (left < length(i)) {
      const float u = left / length(i);
      part.push_back({std::lerp(a.x, b.x, u), std::lerp(a.y, b.y, u)});
      break;
    }
    left -= length(i);
    part.push_back(b);
  }
  d.stroke(part, width, color);
  d.disc(part.back().x, part.back().y, width, color);
}

// Navigation arrows stop before the artwork. In particular a path into the subtraction
// exercise must not look like an instruction to connect its two inputs together.
float radius(const Stage& s) {
  if (s.side) return 44;
  constexpr float edges[] = {50, 55, 43, 45, 27};
  return edges[s.column];
}
void track(Draw& d, const Stage& s, float t, Color color) {
  if (t <= 0) return;
  const float x = s.x(), y = s.y();
  const float end = x - radius(s) - (s.side ? 10 : 13);
  const float width = s.side ? 1.8f : 2.3f;
  if (s.side) {
    const float joint = x + 94, turn = x - 84;
    wire(d, {{joint, rail}, {joint, 32}, {turn, 32}, {turn, y}, {end, y}}, t, color, width);
    d.disc(joint, rail, 3, color);
  } else {
    const auto& previous = stages[s.column - 1];
    const float start = previous.x() + radius(previous) + 13;
    wire(d, {{start, y}, {end, y}}, t, color, width);
  }
  const float tip = (s.side ? 5 : 6) * smooth((t - .94f) / .06f);
  if (tip > 0) d.stroke({{end - tip, y - tip}, {end, y}, {end - tip, y + tip}}, width, color);
}

// A small illustration of what each problem does. No solution wiring.
void figure(Draw& d, const Stage& stage, float alpha) {
  const auto fg = fade(ink, alpha);
  const auto tint = Color{1, 1, 1, alpha};
  const auto x = stage.x(), y = stage.y();
  if (stage.side && stage.column == 2) {
    Node n;
    n.kind = Kind::Relu;
    draw_gate(d, n, {x, y + 5}, .51f, false, alpha, GateView::Tray);
    return;
  }
  if (stage.column == 0) {
    d.ring(x - 25, y, 20, 2, fg);
    d.ring(x - 25, y, 16.6f, 1, fade(quiet, alpha));
    d.centered("3", {x - 25, y}, Font::Value, fg, .95f);
    d.stroke({{x - 5, y}, {x + 45, y}}, 2.6f, fg);
    draw_pin(d, {x + 5, y}, Side::Out, 1, alpha);
    draw_pin(d, {x + 45, y}, Side::In, 1, alpha);
  } else if (stage.column == 1) {
    Node n;
    n.kind = Kind::Sub;
    draw_gate(d, n, {x, y}, .58f, false, alpha, GateView::Tray);
  } else if (stage.column == 2) {
    d.stroke({{x - 33, y - 17}, {x - 10, y - 17}, {x + 12, y}, {x + 34, y}}, 7.5f, fg);
    d.stroke({{x - 33, y + 17}, {x - 10, y + 17}, {x + 12, y}}, 2.5f, fg);
    for (int sign : {-1, 1}) draw_pin(d, {x - 38, y + sign * 17.f}, Side::In, .9f, alpha);
    draw_pin(d, {x + 38, y}, Side::Out, .9f, alpha);
  } else if (stage.column == 3) {
    const int rows = stage.side ? 3 : 2;
    const float gap = stage.side ? 10 : 15;
    d.image("chip", x - 56, y - 43, 112, 86, tint);
    for (int i = 0; i < rows; ++i) {
      const auto yy = y + (i - (rows - 1) * .5f) * gap;
      const auto dest = y + ((i + 1) % rows - (rows - 1) * .5f) * gap;
      d.stroke({{x - 27, yy}, {x - 13, yy}, {x + 13, dest}, {x + 27, dest}}, 2, fade(paper, alpha));
    }
  } else {
    for (int i = 0; i < 4; ++i)
      dot(d, {x + (i % 2 ? 16.f : -16.f), y + (i / 2 ? 16.f : -16.f)}, i == 1 || i == 2, 10, alpha);
  }
}
}  // namespace

void Editor::stage_key(SDL_Keycode key) {
  setup_controls();
  if (!focus.starts_with("open-")) {
    focus = "open-" + (intro->suggested.empty() ? s.puzzle.id : intro->suggested);
    return;
  }
  const int dx = (key == SDLK_RIGHT) - (key == SDLK_LEFT);
  const int dy = (key == SDLK_DOWN) - (key == SDLK_UP);
  for (size_t i = 0; i < std::size(stages); ++i) {
    if (controls[i].id != focus) continue;
    for (size_t j = 0; j < std::size(stages); ++j) {
      if (controls[j].enabled && stages[j].column == stages[i].column + dx &&
          stages[j].side == stages[i].side + dy) {
        focus = controls[j].id;
        return;
      }
    }
  }
}
void Editor::stage_controls() {
  const bool sorter = saved_sorter().has_value();
  for (const auto& c : stages) {
    const auto& p = puzzle_for(c.id);
    auto reason = s.lock_reason(p, sorter);
    std::string label = p.title;
    if (p.id == "2-2" && intro->save_slot >= 0) label += std::string(" · 정렬기 저장 · 작업본 ") + char('A' + intro->save_slot);
    if (c.side) label += " · 선택 연습";
    if (!reason.empty()) label += " · " + reason;
    else if (s.cleared(c.id)) label += " · 통과";
    else if (s.books.contains(c.id)) label += " · 이어하기";
    intro_button({c.x(), c.y() + (c.side ? 28 : -55)}, 170, c.side ? 120 : 174,
                 "open-" + p.id, label, reason.empty());
  }
  intro_button({-406, 271}, 144, 46, "intro-back", intro->from_board ? "작업대로" : "시작 화면");
  if (const int slot = s.unused_tutorial_slot(); has_session && !intro->from_board && slot >= 0)
    intro_button({371, 271}, 210, 46, "intro-restart", std::string("처음부터   ·   빈 작업본 ") + char('A' + slot));
}

void Editor::draw_stage_map(Draw& d, float ms, float opacity, const std::vector<Control>& buttons) {
  const bool live = intro->view == Intro::Map;
  const float z = intro_scale();
  d.transform(w / 2.f, h / 2.f, z);
  const bool complete = s.tutorial_complete();
  int count = 0, total = 0;
  for (const auto& p : campaign())
    if (p.in_tutorial()) {
      ++total;
      count += s.cleared(p.id);
    }
  left(d, -468, -272, complete ? "튜토리얼 완료" : "튜토리얼", Font::Title, fade(ink, opacity), 1.15f);
  const auto score = std::to_string(count) + " / " + std::to_string(total);
  d.centered(score, {468 - d.text_width(score, Font::Constant) / 2, -272}, Font::Constant, fade(green, opacity));
  d.rect(-470, -238, 940, 1, fade(hair, opacity));
  d.rect(-470, 233, 940, 1, fade(hair, opacity));

  const bool returning = intro->from_board;
  const bool signal = returning && live && s.passed() && !s.puzzle.next.empty();
  for (size_t i = 0; i < std::size(stages); ++i) {
    const auto& c = stages[i];
    const auto& ctl = buttons[i];
    const auto& task = puzzle_for(c.id);
    const bool done = s.cleared(c.id);
    const bool over = live && intro_hot(ctl);
    const bool suggested = intro->suggested == task.id;
    const bool selected = ctl.enabled && over;
    const float x = c.x(), y = c.y();
    const int parent = c.column - !c.side;
    const bool release = signal && parent >= 0 && stages[parent].id == s.puzzle.id &&
                         ctl.enabled && !s.books.contains(task.id);
    const float head = (ms - (c.side ? 270.f : 140.f)) / 225.f - parent;
    const float advance = c.side ? (ms - 235.f) / 530.f : (ms - 78.f) / 490.f;
    const float t = returning ? 1 : head;
    if (parent >= 0) {
      const Color color = ctl.enabled && !release ? green : hair;
      track(d, c, t, fade(color, opacity));
      if (release) track(d, c, advance, fade(green, opacity));
    }
    const float reveal = returning || suggested || selected ? 1 : smooth((t - .58f) / .68f);
    const float a = opacity * reveal;
    if (a <= 0) continue;
    const float lit = release ? smooth((advance - .84f) / .26f) : 1;
    const float arrival = release ? ms - 568.f : -1;
    if (release && suggested && !intro->arrived && arrival >= 0) {
      intro->arrived = 1;
      if (arrival < 100) sound("connect");
    }
    figure(d, c, a * (ctl.enabled ? .42f + lit * .58f : .32f));
    const bool pressed = selected && pressed_control == ctl.id && !s.settings.reduced;
    float caption = y + (c.side ? 49 : -80);
    const float number_y = caption + (c.side ? 31 : -44);
    const Color text = fade(ctl.enabled ? selected ? green : ink : over ? grey : quiet, a);
    const bool saving = task.id == "2-2" && intro->save_slot >= 0;
    std::string info = c.side ? "선택 연습" : task.id;
    if (saving) info += std::string(" · 작업본 ") + char('A' + intro->save_slot);
    if (suggested && !saving) {
      if (s.books.contains(task.id) && !done) info += " · 이어하기";
      else info += i == 0 ? " · 시작" : " · 다음";
    }
    const float group = d.text_width(info, Font::Mono);
    const bool status = (done && (!suggested || saving)) || !ctl.enabled;
    const auto tone = fade(suggested || done ? green : quiet, a);
    if (status) symbol(d, {x - group / 2 - 5, number_y}, done ? "checkmark" : "lock", 15, tone);
    d.centered(info, {x + (status ? 10 : 0), number_y}, Font::Mono, tone);
    if (suggested && !c.side) {
      const float stretch = 1 + .06f * bounce(arrival / 360);
      const float width = 160 * stretch, height = 48;
      if (pressed) caption += 2;
      d.round_rect(x - width / 2, caption - height / 2, width, height, 9,
                   fade(selected ? green : ink, a));
      d.centered(saving ? "정렬기 저장" : task.title, {x - 11, caption}, Font::Title, fade(paper, a), .96f);
      symbol(d, {x + 57, caption}, "arrow.right", 16, fade(paper, a));
      if (selected && keyboard_focus && !mouse_after_focus)
        d.frame(x - width / 2 - 4, caption - height / 2 - 4, width + 8, height + 8, 1.8f, fade(green, a), 11);
    } else {
      const auto font = c.side ? Font::Goal : Font::Title;
      d.centered(task.title, {x, caption}, font, text);
      if (selected && keyboard_focus && !mouse_after_focus)
        d.frame(x - 80, caption - 21, 160, 42, 1.8f, text, 9);
      else if (selected)
        symbol(d, {x + d.text_width(task.title, font) / 2 + 18, caption}, "arrow.right", 15, text);
    }
    if (over && !ctl.enabled)
      d.centered(s.lock_reason(task, saved_sorter().has_value()), {x, c.side ? y - 37 : caption + 31},
                 Font::Body, fade(grey, a));
  }
  for (const auto& c : buttons) {
    if (c.id.starts_with("open-")) continue;
    const bool back = c.id == "intro-back";
    const auto color = fade(live && intro_hot(c) ? green : grey, opacity);
    if (live && keyboard_focus && !mouse_after_focus && focus == c.id)
      d.frame(back ? -480 : 278, 251, back ? 132 : 202, 40, 1.8f, fade(green, opacity), 8);
    if (back) symbol(d, {-458, 271}, "arrow.left", 18, color);
    left(d, back ? -434 : 468 - d.text_width(c.label, Font::Goal), 271, c.label, Font::Goal, color);
  }
  d.transform(0, 0, 1);
}
}  // namespace nnc
