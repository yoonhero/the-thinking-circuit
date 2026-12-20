#include "editor.hpp"
#include "intro_art.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
using namespace intro_art;
namespace {
constexpr float practice = 112;
constexpr Pt map_settings{448, -272};
constexpr Color quiet{.45f, .45f, .415f};
struct Stage {
  const char* id;
  int column;
  bool side = false;
  float x() const { return (column - 2) * pitch; }
  float y() const { return side ? practice : rail; }
  int parent() const { return side ? column : column - 1; }
};
// A practice problem hangs from the task that unlocks it. The top line reads just like a circuit.
constexpr Stage stages[] = {{"1-1", 0}, {"1-2", 1}, {"2-1", 2}, {"2-2", 3}, {"3-1", 4},
                            {"1-3", 2, true}, {"2-3", 3, true}};

const char* stage_action(const Session& s, const Intro& scene, const Puzzle& task) {
  if (scene.resume) return s.text(" · Continue", " · 이어하기");
  return task.id == stages[0].id ? s.text(" · Start", " · 시작") : s.text(" · Next", " · 다음");
}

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
float joint_x(const Stage& stage) { return stage.x() + 94; }
float track_start(const Stage& stage) { return stage.x() + radius(stage) + 13; }
float track_end(const Stage& stage) { return stage.x() - radius(stage) - (stage.side ? 10 : 13); }

// Let each branch pick up the signal precisely when it crosses the junction on the main line.
float branch_delay(const Stage& stage) {
  if (!stage.side) return 0;
  const float a = track_start(stages[stage.column]), b = track_end(stages[stage.column + 1]);
  return (joint_x(stage) - a) / (b - a);
}
void track(Draw& d, const Stage& s, float t, Color color) {
  if (t <= 0) return;
  const float x = s.x(), y = s.y();
  const float end = track_end(s);
  const float width = s.side ? 1.8f : 2.3f;
  if (s.side) {
    const float joint = joint_x(s), turn = x - 84;
    wire(d, {{joint, rail}, {joint, 32}, {turn, 32}, {turn, y}, {end, y}}, t, color, width);
    d.disc(joint, rail, 3, color);
  } else {
    const float start = track_start(stages[s.parent()]);
    wire(d, {{start, y}, {end, y}}, t, color, width);
  }
  const float tip = (s.side ? 5 : 6) * smooth((t - .84f) / .16f);
  if (tip > 0) d.stroke({{end - tip, y - tip}, {end, y}, {end - tip, y + tip}}, width, color);
}

// A small illustration of what each problem does. No solution wiring.
void figure(Draw& d, const Stage& stage, float alpha, bool lift_input) {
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
    if (!lift_input) {
      input_ring(d, wire_source, 20, 3.f * 20 / 34, alpha);
      d.centered("3", wire_source, Font::Value, fg, .95f);
    }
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
      d.stroke({{x - 27, yy}, {x - 13, yy}, {x + 13, dest}, {x + 27, dest}}, 2, paper);
    }
  } else {
    for (int i = 0; i < 4; ++i)
      dot(d, {x + (i % 2 ? 16.f : -16.f), y + (i / 2 ? 16.f : -16.f)}, i == 1 || i == 2, 10, alpha);
  }
}
}  // namespace

void Editor::prepare_stage_map() {
  if (gallery) {
    focus = has_session ? "open-" + s.puzzle.id : "open-S-1";
    return;
  }
  // Opening a workspace changes the session before the map has finished fading out.
  // Keep its original "next"/"resume" label and the two paths that were lighting up.
  auto& scene = *intro;
  scene.opening.clear();
  scene.lock.clear();
  const bool sorter = saved_sorter().has_value();
  scene.suggested.clear();
  scene.save_slot = -1;
  const bool forward = s.passed() && !s.puzzle.next.empty() &&
      s.lock_reason(puzzle_for(s.puzzle.next), sorter).empty();
  const bool fresh = forward && !s.workspace(s.puzzle.next, s.next_slot());
  if (forward && (scene.from_board || fresh)) {
    scene.suggested = s.puzzle.next;
    if (scene.from_board)
      for (const auto& stage : stages)
        if (stage.parent() >= 0 && stages[stage.parent()].id == s.puzzle.id && !s.books.contains(stage.id))
          scene.opening.insert(stage.id);
  } else if (has_session && !s.passed() && s.puzzle.in_tutorial()) {
    // Unlocks belong to the whole campaign; Continue belongs to the active slot.
    scene.suggested = s.puzzle.id;
  } else if (s.cleared("2-2") && !sorter && !s.books.contains("3-1")) {
    scene.suggested = "2-2";
  } else {
    for (const auto& p : campaign())
      if (p.in_tutorial() && !s.cleared(p.id) && s.lock_reason(p, sorter).empty()) {
        scene.suggested = p.id;
        break;
      }
  }
  const bool resume = has_session && !s.passed() && scene.suggested == s.puzzle.id;
  if (scene.suggested == "2-2" && !sorter && !fresh && (scene.from_board || !resume))
    scene.save_slot = s.completed_slot("2-2");
  focus = scene.suggested.empty() ? "intro-back" : "open-" + scene.suggested;
  scene.resume = scene.save_slot < 0 && resume;
}

void Editor::stage_key(SDL_Keycode key) {
  if (gallery) {
    focus = key == SDLK_LEFT || key == SDLK_UP ? "open-S-1" : "open-S-2";
    return;
  }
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
    auto label = p.title(s.settings.language);
    if (p.id == "2-2" && intro->save_slot >= 0)
      label += std::string(s.text(" · Save sorter · Draft ", " · 정렬기 저장 · 작업본 ")) + char('A' + intro->save_slot);
    if (c.side) label += s.text(" · Optional practice", " · 선택 연습");
    if (!reason.empty()) label += " · " + reason;
    else if (intro->suggested == p.id && intro->save_slot < 0) {
      label += stage_action(s, *intro, p);
      if (intro->resume)
        label += std::string(s.text(" · Draft ", " · 작업본 ")) + char('A' + s.last_slot(p.id));
    } else if (s.cleared(c.id)) label += s.text(" · Passed", " · 통과");
    else if (s.books.contains(c.id)) label += s.text(" · Continue", " · 이어하기");
    intro_button({c.x(), c.y() + (c.side ? 28 : -55)}, 170, c.side ? 120 : 174,
                 "open-" + p.id, label, reason.empty());
  }
  intro_button({-406, 271}, 144, 46, "intro-back",
               intro->from_board ? s.text("Back to board", "작업대로") : s.text("Main menu", "시작 화면"));
  if (intro->from_board)
    intro_button({407, 271}, 134, 46, "lobby", s.text("Main menu", "시작 화면"));
  if (const int slot = s.unused_tutorial_slot(); has_session && !intro->from_board && slot >= 0)
    intro_button({371, 271}, 210, 46, "intro-restart",
                 std::string(s.text("Start over   ·   New draft ", "처음부터   ·   빈 작업본 ")) + char('A' + slot));
  intro_button(map_settings, 44, 44, "settings", s.text("Settings", "설정"));
}

void Editor::draw_stage_map(Draw& d, Intro& scene, float ms, float opacity, const std::vector<Control>& buttons) {
  if (gallery) { draw_gallery(d,opacity,buttons); return; }
  const bool live = intro && scene.view == Intro::Map;
  const float z = intro_scale();
  d.transform(w / 2.f, h / 2.f, z);
  const bool complete = s.tutorial_complete() && scene.suggested.empty();
  int count = 0, total = 0;
  for (const auto& p : campaign())
    if (p.in_tutorial()) {
      ++total;
      count += s.cleared(p.id);
    }
  for (int i = 0; i < 4; ++i) {
    const float scale = s.settings.reduced ? 1 : dot_scale(i, ms - 135);
    dot(d, {-461.f + 14 * (i % 2), -279.f + 14 * (i / 2)}, i == 1 || i == 2, 5 * scale, opacity);
  }
  left(d, -407, -272, complete ? s.text("Tutorial complete", "튜토리얼 완료") : s.text("Tutorial", "튜토리얼"),
       Font::Title, fade(ink, opacity), 1.15f);
  const auto score = std::to_string(count) + " / " + std::to_string(total);
  d.centered(score, {392 - d.text_width(score, Font::Constant) / 2, -272}, Font::Constant, fade(green, opacity));
  d.rect(412, -282, 1, 20, fade(hair, opacity));
  d.rect(-470, -238, 940, 1, fade(hair, opacity));
  d.rect(-470, 233, 940, 1, fade(hair, opacity));

  if (live) {
    // Crossing a locked exercise on the way to the next task shouldn't flash a message.
    const auto it = std::find_if(buttons.begin(), buttons.end(), [&](const auto& b) {
      return !b.enabled && intro_hot(b);
    });
    const std::string lock = it == buttons.end() ? "" : it->id;
    if (scene.lock != lock) {
      scene.lock = lock;
      scene.lock_since = ms;
    }
  }
  const float dwell = ms - scene.lock_since - 140;
  const float hint_alpha = scene.lock_since < 0 ? 1 : s.settings.reduced ? float(dwell >= 0) : smooth(dwell / 90);
  if (s.settings.reduced) ms = 10000;
  constexpr float start = 142, run = 426;
  const float unlock_ms = ms - start;
  for (size_t i = 0; i < std::size(stages); ++i) {
    const auto& c = stages[i];
    const auto& ctl = buttons[i];
    const auto& task = puzzle_for(c.id);
    const bool done = s.cleared(c.id);
    const bool over = live ? intro_hot(ctl) : scene.previous_hot == ctl.id;
    const bool suggested = scene.suggested == task.id;
    const bool selected = ctl.enabled && over;
    const float x = c.x(), y = c.y();
    const int parent = c.parent();
    const bool release = ctl.enabled && scene.opening.contains(task.id);
    const float delay = branch_delay(c);
    const float head = (ms - 140) / 225.f - parent - delay;
    const float advance = (unlock_ms - run * delay) / (c.side ? 512 : run);
    const float t = has_session ? 1 : head;
    if (parent >= 0) {
      const Color color = ctl.enabled && !release ? green : hair;
      track(d, c, t, fade(color, opacity));
      if (release) track(d, c, advance, fade(green, opacity));
    }
    const float reveal = has_session || suggested || selected ? 1 : smooth((t - .58f) / .68f);
    const float a = opacity * reveal;
    if (a <= 0) continue;
    const float lit = release ? smooth((advance - .84f) / .26f) : 1;
    const float arrival = release ? unlock_ms - run : -1;
    if (live && release && suggested && !scene.arrived && arrival >= 0) {
      scene.arrived = 1;
      if (arrival < 100) sound("connect");
    }
    figure(d, c, a * (ctl.enabled ? .42f + lit * .58f : .32f), lifting_input());
    const bool pressed = selected && pressed_control == ctl.id && !s.settings.reduced;
    float caption = y + (c.side ? 49 : -80);
    const float number_y = caption + (c.side ? 31 : -44);
    const float hint = scene.lock == ctl.id ? hint_alpha : 0;
    const Color text = fade(ctl.enabled ? selected ? green : ink : hint > 0 ? grey : quiet, a);
    const bool saving = task.id == "2-2" && scene.save_slot >= 0;
    std::string info = c.side ? s.text("Practice", "선택 연습") : task.id;
    if (saving) info += std::string(s.text(" · Draft ", " · 작업본 ")) + char('A' + scene.save_slot);
    if (suggested && !saving) info += stage_action(s, scene, task);
    const float group = d.text_width(info, Font::Mono);
    const bool status = (done && (!suggested || saving)) || !ctl.enabled;
    const auto tone = fade(suggested || done ? green : quiet, a);
    if (status) symbol(d, {x - group / 2 - 5, number_y}, done ? "checkmark" : "lock", 15, tone);
    d.centered(info, {x + (status ? 10 : 0), number_y}, Font::Mono, tone);
    const auto title = saving ? s.text("Save sorter", "정렬기 저장") : task.title(s.settings.language);
    if (suggested && !c.side) {
      const float stretch = 1 + .06f * bounce(arrival / 360);
      const float width = 160 * stretch, height = 48;
      if (pressed) caption += 2;
      d.round_rect(x - width / 2, caption - height / 2, width, height, 9,
                   fade(selected ? green : ink, a));
      const float scale = std::min(.96f, 114.f / d.text_width(title, Font::Title));
      d.centered(title, {x - 11, caption}, Font::Title, fade(paper, a), scale);
      forward_arrow(d, {x + 60, caption}, .73f, fade(paper, a));
      if (selected && live && keyboard_focus && !mouse_after_focus)
        d.frame(x - width / 2 - 4, caption - height / 2 - 4, width + 8, height + 8, 1.8f, fade(green, a), 11);
    } else {
      const auto font = c.side ? Font::Goal : Font::Title;
      const float width = d.text_width(title, font);
      const float scale = std::min(1.f, 126.f / width);
      d.centered(title, {x, caption}, font, text, scale);
      if (selected && live && keyboard_focus && !mouse_after_focus)
        d.frame(x - 80, caption - 21, 160, 42, 1.8f, text, 9);
      else if (selected)
        symbol(d, {x + width * scale / 2 + 14, caption}, "arrow.right", 15, text);
    }
    // The pointer can be over the label or over the part. Keep the text outside both targets.
    if (!ctl.enabled && hint > 0)
      d.centered(s.lock_reason(task, saved_sorter().has_value()), {x, c.side ? y - 48 : number_y - 39},
                 Font::Body, fade(grey, a * hint));
  }
  for (const auto& c : buttons) {
    if (c.id.starts_with("open-")) continue;
    const bool back = c.id == "intro-back";
    const auto color = fade(live && intro_hot(c) ? green : grey, opacity);
    if (live && keyboard_focus && !mouse_after_focus && focus == c.id)
      d.frame((c.box.x - w / 2.f) / z + 2, (c.box.y - h / 2.f) / z + 2,
              c.box.w / z - 4, c.box.h / z - 4, 1.8f, fade(green, opacity), 8);
    if (c.id == "settings") {
      symbol(d, map_settings, "gearshape", 20, color);
      continue;
    }
    if (back) symbol(d, {-458, 271}, "arrow.left", 18, color);
    if (c.id == "lobby") symbol(d, {448 - d.text_width(c.label, Font::Goal), 271}, "house", 18, color);
    left(d, back ? -434 : 468 - d.text_width(c.label, Font::Goal), 271, c.label, Font::Goal, color);
  }
  d.transform(0, 0, 1);
}
}  // namespace nnc
