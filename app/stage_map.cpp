#include "editor.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
constexpr Color cover{.213f, .248f, .19f}, amber{.975f, .746f, .27f}, ivory{.977f, .947f, .83f};
constexpr Color muted{.705f, .728f, .63f}, unlit{.39f, .445f, .34f};
constexpr float pitch = 14, spine = 112, margin = -440, utilities = 210;

// One continuous drawing. Each route ends at the contact that selects the task.
// Coordinates are in pitches, so the small returns and crossbars stay in register.
using Line = std::vector<Pt>;
struct Course {
  const char* id;
  float beat;
  Line path;
  std::vector<Line> spurs;
};
const Course courses[] = {
    {"1-1", 0, {{0, 17}}, {}},
    {"1-2", 1,
     {{0, 17}, {0, 15}, {-1, 15}, {-1, 14}, {1, 14}, {1, 13}, {0, 13}, {0, 12}, {-2, 12},
      {-2, 11}, {-3, 11}, {-3, 12}, {-4, 12}, {-4, 9}},
     {{{0, 12}, {0, 11}, {1, 11}}, {{-2, 12}, {-2, 13}, {-5, 13}, {-5, 12}}, {{-4, 12}, {-4, 14}}}},
    {"2-1", 2,
     {{-4, 9}, {-4, 7}, {-6, 7}, {-6, 6}, {-3, 6}, {-3, 5}, {-2, 5}, {-2, 4}, {0, 4},
      {0, 5}, {1, 5}, {1, 3}, {2, 3}, {2, 2}, {3, 2}, {3, 0}},
     {{{-4, 6}, {-4, 4}, {-5, 4}, {-5, 5}, {-2, 5}},
      {{0, 4}, {0, 3}, {3, 3}, {3, 4}}, {{1, 3}, {1, 2}, {2, 2}, {2, 4}}}},
    {"2-2", 3,
     {{3, 0}, {3, -2}, {1, -2}, {1, -3}, {2, -3}, {2, -4}, {0, -4}, {0, -6},
      {-2, -6}, {-2, -7}, {-1, -7}, {-1, -9}},
     {{{2, -3}, {4, -3}, {4, -4}, {3, -4}, {3, -2}},
      {{1, -4}, {1, -5}, {-1, -5}, {-1, -4}}, {{0, -6}, {0, -7}, {1, -7}}}},
    {"3-1", 4,
     {{-1, -9}, {-1, -11}, {0, -11}, {0, -12}, {2, -12}, {2, -13}, {1, -13},
      {1, -14}, {3, -14}, {3, -15}, {4, -15}, {4, -17}},
     {{{-1, -11}, {-2, -11}, {-2, -12}, {-1, -12}, {-1, -13}},
      {{0, -12}, {0, -14}, {1, -14}}, {{2, -12}, {3, -12}, {3, -11}, {1, -11}, {1, -13}}}},
    {"1-3", 3,
     {{3, 0}, {0, 0}, {0, 1}, {-2, 1}, {-2, 0}, {-3, 0}, {-3, 2}, {-6, 2},
      {-6, 1}, {-8, 1}, {-8, 3}, {-11, 3}},
     {{{-4, 2}, {-4, 1}, {-5, 1}, {-5, 3}}, {{-8, 2}, {-9, 2}, {-9, 1}}}},
    {"2-3", 4,
     {{-1, -9}, {-4, -9}, {-4, -8}, {-3, -8}, {-3, -7}, {-5, -7}, {-5, -5}, {-9, -5}},
     {{{-4, -8}, {-5, -8}, {-5, -7}}, {{-5, -6}, {-7, -6}, {-7, -4}, {-6, -4}}}},
};

Color fade(Color c, float alpha) {
  c.a *= alpha;
  return c;
}
Color mix(Color a, Color b, float t) {
  return {std::lerp(a.r, b.r, t), std::lerp(a.g, b.g, t), std::lerp(a.b, b.b, t)};
}
void label(Draw& d, float x, float y, const std::string& text, Font face, Color color, float size = 1) {
  d.centered(text, {x + d.text_width(text, face) * size / 2, y}, face, color, size);
}
void wordmark(Draw& d, float x, float y, float width) {
  const float z = width / 655;
  d.image("trace", x, y, width, 332 * z, ivory);
  for (int i = 0; i < 4; ++i) {
    const float cx = x + (216 + 231 * (i % 2)) * z;
    const float cy = y + (101 + 128 * (i / 2)) * z;
    if (i == 1 || i == 2) d.disc(cx, cy, 12 * z, amber);
    else d.ring(cx, cy, 9 * z, 4 * z, ivory);
  }
}
float distance(Pt a, Pt b) {
  return std::abs(b.x - a.x) + std::abs(b.y - a.y);
}
// All paths are orthogonal. A spur starts only when the pen has reached its junction.
float length(const Line& path, Pt end) {
  float total = 0;
  for (size_t i = 1; i < path.size(); ++i) {
    const auto a = path[i - 1], b = path[i];
    const float span = distance(a, b);
    if (distance(a, end) + distance(end, b) == span) return total + distance(a, end);
    total += span;
  }
  return total;
}
void stroke(Draw& d, const Line& path, float left, Color color, float thickness) {
  if (left <= 0) return;
  Line part{path.front()};
  for (size_t i = 1; i < path.size(); ++i) {
    const Pt a = path[i - 1], b = path[i];
    const float span = distance(a, b);
    if (left < span) {
      const float t = left / span;
      part.push_back({std::lerp(a.x, b.x, t), std::lerp(a.y, b.y, t)});
      d.disc(part.back().x, part.back().y, thickness / pitch, color);
      break;
    }
    left -= span;
    part.push_back(b);
  }
  d.stroke(part, thickness / pitch, color);
}
void trace(Draw& d, const Course& c, float fraction, Color color, float thickness) {
  if (fraction <= 0) return;
  if (fraction >= 1) {
    d.stroke(c.path, thickness / pitch, color);
    for (const auto& branch : c.spurs) d.stroke(branch, thickness / pitch, color);
    return;
  }
  const float total = length(c.path, c.path.back());
  stroke(d, c.path, fraction * total, color, thickness);
  for (const auto& branch : c.spurs) {
    const float start = length(c.path, branch.front());
    const float speed = std::max(1.f, length(branch, branch.back()) / (total - start));
    stroke(d, branch, (fraction * total - start) * speed, color, thickness);
  }
}
float unfold_map(const Intro& scene, float ms) {
  if (scene.view == Intro::Lobby)
    return scene.departing_map.empty() ? 0 : smooth((std::min(660.f, scene.map_age) - ms * 1.5f) / 660);
  return scene.from_board ? 1 : smooth(ms / 660);
}
float origin(float unfold) { return std::lerp(250.f, spine, unfold); }
Pt contact(const Course& c, float unfold) {
  return {origin(unfold) + pitch * c.path.back().x, pitch * c.path.back().y};
}
bool hot(const Editor& e, const Control& c) {
  return e.keyboard_focus && !e.mouse_after_focus ? e.focus == c.id : c.box.has(e.mouse);
}
}  // namespace

void Editor::stage_key(SDL_Keycode key) {
  // Vertical movement stays on the same path. Left and right cross to a nearby branch.
  setup_controls();
  const auto it = std::find_if(controls.begin(), controls.end(), [&](const Control& c) { return c.id == focus; });
  if (it == controls.end() || !it->id.starts_with("open-")) {
    focus = "open-" + intro->suggested;
    return;
  }
  const bool branch = !puzzle_for(focus.substr(5)).in_tutorial();
  const bool vertical = key == SDLK_UP || key == SDLK_DOWN;
  const float y = it->box.center().y;
  float best = h + 1;
  for (const auto& c : controls) {
    if (!c.enabled || !c.id.starts_with("open-") || c.id == it->id) continue;
    const bool side = !puzzle_for(c.id.substr(5)).in_tutorial();
    const float dy = c.box.center().y - y;
    if (vertical ? side != branch || ((dy < 0) != (key == SDLK_UP))
                 : side == branch || side != (key == SDLK_LEFT)) continue;
    if (std::abs(dy) < best) {
      best = std::abs(dy);
      focus = c.id;
    }
  }
}

void Editor::stage_controls(float ms) {
  if (intro->view == Intro::Lobby) {
    intro_button({margin + 108, 133}, 234, 58, "intro-go", has_session ? "이어하기" : "튜토리얼 시작");
    if (has_session) intro_button({margin + 40, utilities}, 100, 46, "map", "과제 지도");
    intro_button({margin + (has_session ? 138.f : 18.f), utilities}, 76, 46, "settings", "설정");
    return;
  }
  const bool sorter = saved_sorter().has_value();
  for (const auto& c : courses) {
    const auto& p = puzzle_for(c.id);
    auto reason = s.lock_reason(p, sorter);
    auto at = contact(c, unfold_map(*intro, ms));
    std::string label = p.title;
    if (!p.in_tutorial()) label += " · 선택 연습";
    if (!reason.empty()) label += " · " + reason;
    else if (s.cleared(c.id)) label += " · 통과";
    else if (s.books.contains(c.id)) label += " · 이어하기";
    intro_button({at.x + (p.in_tutorial() ? 91 : -91), at.y}, 236, 64,
                 "open-" + p.id, label, reason.empty());
  }
  intro_button({margin + 58, 261}, 144, 48, "intro-back", intro->from_board ? "작업대로" : "시작 화면");
  if (const int slot = s.unused_tutorial_slot(); has_session && !intro->from_board && slot >= 0)
    intro_button({margin + 243, 261}, 188, 48, "intro-restart", std::string("처음부터   ·   작업본 ") + char('A' + slot));
}

void Editor::draw_stage_map(Draw& d, float ms) {
  const bool home = intro->view == Intro::Lobby;
  const float unfold = unfold_map(*intro, ms);
  if (home && unfold == 0) intro->departing_map.clear();
  const bool leaving = !intro->departing_map.empty();
  const auto& buttons = leaving ? intro->departing_map : controls;
  const bool motion = !s.settings.reduced;
  const float z = intro_scale();
  const float x = origin(unfold);
  d.rect(0, 0, w, h, cover);
  d.transform(w / 2.f + x * z, h / 2.f, pitch * z);
  const float grow = (ms + intro->cover_ms - 80) / 470;
  const float pulse = ((leaving ? intro->map_age : ms) - 100) / 360;
  // On returning from a solved board only its outgoing connections are drawn in gold.
  const Course* source = nullptr;
  if (!leaving && intro->from_board && !s.puzzle.next.empty() && s.passed())
    for (const auto& c : courses)
      if (s.puzzle.id == c.id) source = &c;
  const auto release = [&](size_t i) {
    return source && buttons[i].enabled && !s.books.contains(courses[i].id) &&
           distance(source->path.back(), courses[i].path.front()) == 0;
  };
  const float advance = (ms - 110) / 650;
  for (size_t i = 1; i < std::size(courses); ++i) {
    const auto& c = courses[i];
    const bool can_play = (!home || leaving) && buttons[i].enabled;
    const float fraction = intro->from_board ? 1 : (home ? grow : std::max(grow, pulse)) + 1 - c.beat;
    const bool opening = release(i);
    const auto color = mix(amber, can_play && !opening ? amber : unlit, unfold);
    const float thickness = std::lerp(2.5f, can_play && !opening ? 3.f : 1.9f, unfold);
    if (!opening || advance < 1) trace(d, c, fraction, color, thickness);
    if (opening) trace(d, c, advance, amber, 3);
    if (!home && !intro->from_board) {
      const float head = pulse + 1 - c.beat;
      const float a = (1 - smooth((head - 1) / .65f)) * unfold;
      if (a > 0 && head > 0)
        stroke(d, c.path, head * length(c.path, c.path.back()), fade(can_play ? ivory : muted, a), 2.5f);
    }
  }
  d.transform(w / 2.f, h / 2.f, z);
  const float lead = 1 - unfold;
  if (lead > 0) {
    d.disc(x, pitch * 17, 7.5f, fade(amber, lead));
    const Pt end{x + 4 * pitch, -17 * pitch};
    for (int sign : {-1, 1})
      d.stroke({{end.x - 7, end.y - 7 * sign}, {end.x + 7, end.y + 7 * sign}},
               2.6f, fade(amber, lead * smooth((grow - 3.95f) / .25f)));
  }
  wordmark(d, margin - 7, std::lerp(-224.f, -263.f, unfold), std::lerp(436.f, 238.f, unfold));

  if (home || lead > .001f) {
    const bool over = home && hot(*this, controls.front());
    const bool down = over && pressed_control == "intro-go";
    const float reach = down ? 4 : over ? 16 : 0;
    const float dy = down && motion ? 1.5f : 0;
    const float y = 133 + dy;
    const std::string text = has_session ? "이어하기" : "튜토리얼 시작";
    const float arrow = margin + d.text_width(text, Font::Title) + 76 + reach;
    auto color = fade(over ? ivory : amber, lead);
    label(d, margin, y, text, Font::Title, color);
    d.stroke({{arrow - 48 - reach, y}, {arrow, y}}, 2, color);
    d.stroke({{arrow - 8, y - 8}, {arrow, y}, {arrow - 8, y + 8}}, 2, color);
    if (has_session) {
      auto slot = char('A' + s.last_slot(s.puzzle.id));
      label(d, margin, 87, s.puzzle.title + "   ·   작업본 " + slot, Font::Goal, fade(muted, lead));
    }
    if (home) {
      for (const auto& c : controls) {
        if (c.id == "intro-go") continue;
        const float left = c.id == "map" || !has_session ? margin : margin + 120;
        const bool over = hot(*this, c);
        label(d, left, utilities, c.label, Font::Goal, fade(over ? amber : ivory, lead));
        if (over) d.rect(left, utilities + 15, d.text_width(c.label, Font::Goal), 1, amber);
      }
      if (has_session) d.disc(margin + 89, utilities, 1.6f, fade(muted, lead));
    }
  }

  if (!home || leaving) {
    const float caption = smooth((unfold - .67f) / .33f);
    const auto title = s.tutorial_complete() ? "튜토리얼 완료" : "튜토리얼";
    label(d, margin, -84, title, Font::Title, fade(amber, caption), 1.25f);
    int solved = 0, total = 0;
    for (const auto& task : campaign())
      if (task.in_tutorial()) {
        ++total;
        solved += s.cleared(task.id);
      }
    label(d, margin, -44, std::to_string(solved) + " / " + std::to_string(total),
          Font::Constant, fade(muted, caption));

    const auto active = std::find_if(buttons.begin(), buttons.end(), [&](const auto& ctl) {
      return ctl.id.starts_with("open-") && ctl.enabled && hot(*this, ctl);
    });
    for (size_t i = 0; i < std::size(courses); ++i) {
      const auto& c = courses[i];
      const auto& ctl = buttons[i];
      const auto& task = puzzle_for(c.id);
      const bool branch = !task.in_tutorial();
      const bool selected = !leaving && hot(*this, ctl);
      const bool pressed = selected && pressed_control == ctl.id;
      const bool done = s.cleared(c.id);
      const bool primary = intro->suggested == task.id;
      const bool highlight = selected || (primary && (leaving || active == buttons.end()));
      float t = smooth((pulse - c.beat + .18f) / .5f);
      if (intro->from_board) t = 1;
      if (ctl.enabled && (primary || selected)) t = 1;
      float a = t * unfold;
      if (a <= 0) continue;
      const Pt p = contact(c, unfold);
      const bool opening = release(i);
      const float arrival = intro->from_board ? opening ? ms - 760 : -1 : (pulse - c.beat) * 360;
      const float spring = bounce(arrival / 440);
      const float lit = opening ? smooth((advance - .84f) / .26f) : 1;
      if (opening && primary && !intro->arrived && arrival >= 0) {
        intro->arrived = 1;
        if (arrival < 100) sound("connect");
      }
      const float r = 1 + spring * .14f - (pressed && motion ? .13f : 0);
      const auto color = !ctl.enabled ? selected ? ivory : muted : highlight ? amber : ivory;
      const auto ink = fade(mix(muted, color, lit), a);
      d.disc(p.x, p.y, 17 * r, fade(cover, a));
      if (!ctl.enabled) {
        d.image("sf:lock", p.x - 9, p.y - 9, 18, 18, ink);
      } else if (done) {
        d.disc(p.x, p.y, 11 * r, fade(amber, a));
        d.stroke({{p.x - 5, p.y}, {p.x - 1, p.y + 4}, {p.x + 6, p.y - 4}}, 2.3f, fade(cover, a));
      } else {
        d.ring(p.x, p.y, (selected ? 14 : 12) * r, selected ? 2.5f : 2, ink);
        if (highlight && lit > 0) d.disc(p.x, p.y, 7 * r * lit, ink);
      }
      if (done && selected) d.ring(p.x, p.y, 16 * r, 1.5f, fade(amber, a));
      const auto font = branch ? Font::Goal : Font::Title;
      const float width = d.text_width(task.title, font);
      const float edge = p.x + (branch ? -32 - width : 32);
      const float y = p.y + (motion && pressed ? 1.5f : 0);
      label(d, edge, y, task.title, font, ink);
      if (ctl.enabled && highlight) {
        const float reach = selected && motion ? 5.f : 0.f;
        const float tx = edge + (branch ? -22 - reach : width + 22 + reach);
        d.image(branch ? "sf:arrow.left" : "sf:arrow.right", tx - 9, y - 9, 18, 18, ink);
      }
      std::string note;
      if (selected && !ctl.enabled) note = s.lock_reason(task, saved_sorter().has_value());
      else if (selected && branch) note = "선택 연습";
      else if (primary && task.id == "2-2" && done && !saved_sorter()) note = "정렬기 보관";
      if (!note.empty()) {
        label(d, branch ? p.x - 32 - d.text_width(note, Font::Body) : edge,
              y + 23, note, Font::Body, fade(ivory, a));
      }
    }
    for (const auto& c : buttons) {
      if (c.id.starts_with("open-")) continue;
      const bool back = c.id == "intro-back";
      auto color = fade(hot(*this, c) ? amber : ivory, caption);
      if (back) d.image("sf:arrow.left", margin, 252, 18, 18, color);
      label(d, margin + (back ? 30 : 158), 261, c.label, Font::Goal, color);
    }
  }
  d.transform(0, 0, 1);
  if (!notice.empty() && SDL_GetTicks() < notice_end) d.centered(notice, {w / 2.f, h - 36.f}, Font::Body, ivory);
}

// Open the paper at the selected line. Keep the backdrop out of hit testing.
void Editor::open_example_sheet(Draw& d, float ms) {
  draw_stage_map(d, intro->map_age);
  const float across = smooth(ms / 135);
  const float t = motion_ease(ms / 410, {.28f, 0}, {.3f, 1});
  const float unfold = unfold_map(*intro, intro->map_age);
  Pt start{};
  for (const auto& c : courses)
    if (s.puzzle.id == c.id) start = contact(c, unfold);
  const float x = w / 2.f + start.x * intro_scale(), y = h / 2.f + start.y * intro_scale();
  const float left = x * (1 - across), right = std::lerp(x, float(w), across);
  const float top = y * (1 - t), bottom = std::lerp(y, float(h), t);
  for (float edge : {top, bottom})
    d.rect(left, edge - 1.5f, right - left, 3, fade(amber, 1 - smooth(t)));
  d.clip({left, top}, {right, bottom});
}
}  // namespace nnc
