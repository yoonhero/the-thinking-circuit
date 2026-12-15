#include "editor.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace nnc {
namespace {
constexpr Color paper{.976f, .969f, .937f}, ink{.149f, .153f, .133f}, rust{.886f, .278f, .086f};
constexpr Color grey{.34f, .35f, .32f}, hair{.79f, .79f, .74f}, green{.03f, .38f, .31f};
float scale(const Editor& e) { return std::min({1.3f, e.w / 1100.f, e.h / 720.f}); }
Pt cell(int i) { return {-264.f + (i % 2) * 128.f, -58.f + (i / 2) * 128.f}; }
Color fade(Color c, float a) {
  c.a *= a;
  return c;
}
void left(Draw& d, float x, float y, const std::string& label, Font f, Color c, float z = 1) {
  d.centered(label, {x + d.text_width(label, f) * z / 2, y}, f, c, z);
}
void dot(Draw& d, Pt p, bool on, float r) {
  if (on)
    d.disc(p.x, p.y, r, rust);
  else
    d.ring(p.x, p.y, r * .75f, r / 3, ink);
}
void symbol(Draw& d, Pt p, const char* name, float size, Color c) {
  d.image(std::string("sf:") + name, p.x - size / 2, p.y - size / 2, size, size, c);
}
}  // namespace

void Editor::open_intro(Intro::View view) {
  // The default graph is only a preview until the first board is actually opened.
  if (view == Intro::Lobby && !has_session) s.books.erase(s.puzzle.id);
  cancel();
  clear_board_motion();
  reset_selection();
  hover.clear();
  focus = "intro-go";
  mouse_after_focus = false;
  int sample = view == Intro::Review ? s.sample : view == Intro::Mission ? 1 : 0;
  if (view == Intro::Example) {
    // Start with a crossing, a positive activation, or two different bits.
    if (s.puzzle.id == "2-3" || s.puzzle.id == "1-3") sample = 3;
    if (s.puzzle.id == "3-1") sample = 1;
  }
  const float spread = intro && intro->view == Intro::Lobby ? intro->spread : 0;
  intro = Intro{view, SDL_GetTicksNS(), sample, view == Intro::Mission && !s.settings.reduced, spread};
}
void Editor::enter_board() {
  intro.reset();
  if (!has_session) s.books.try_emplace(s.puzzle.id);
  has_session = true;
  guide_started = SDL_GetTicksNS();
  if (returning) returning->start = guide_started;
  focus.clear();
  hover.clear();
  if (keyboard_focus && s.puzzle.sorters && saved_sorter()) focus = "reuse-chip";
}
void Editor::intro_controls() {
  const float z = scale(*this);
  auto add = [&](Pt p, float width, float height, std::string id, std::string label) {
    Box b{w / 2.f + (p.x - width / 2) * z, h / 2.f + (p.y - height / 2) * z, width * z, height * z};
    controls.push_back({b, id, label});
  };
  if (intro->view == Intro::Lobby) {
    add({0, 161}, 266, 60, "intro-go", has_session ? "이어하기" : "튜토리얼 시작");
    if (has_session)
      add({-149, 237}, 150, 44, "intro-about", s.unused_tutorial_slot() < 0 ? "게임 소개" : "튜토리얼 다시 하기");
    add({has_session ? 0.f : -68.f, 237}, 124, 44, "puzzles", "문제 목록");
    add({has_session ? 136.f : 68.f, 237}, 124, 44, "settings", "설정");
    add({0, -102}, 550, 280, "intro-logo", "로고의 네 점 살펴보기");
  } else if (intro->view == Intro::Mission || intro->view == Intro::Review) {
    const bool review = intro->view == Intro::Review;
    const int slot = has_session && !review ? s.unused_tutorial_slot() : -1;
    std::string label = review ? "계산 보기" : has_session ? "이어하기" : campaign().front().title;
    if (slot >= 0) label = std::string("작업본 ") + char('A' + slot) + "로 처음부터";
    add({232, 140}, 256, 56, "intro-go", label);
    for (int i = 0; i < 4; ++i)
      add(cell(i), 108, 108, "intro-dot-" + std::to_string(i),
          "입력 " + std::to_string(i / 2) + ", " + std::to_string(i % 2) +
              (i == 1 || i == 2 ? " 켜짐" : " 꺼짐"));
    add({-405, -271}, 140, 40, "intro-back", review ? "작업대" : "시작 화면");
  } else {
    const auto& row = s.puzzle.cases.at(intro->sample);
    auto describe = [](const auto& names, const auto& values) {
      std::string text;
      for (const auto& name : names) text += (text.empty() ? "" : ", ") + number(values.at(name));
      return text;
    };
    // Make the visual example readable from the primary accessibility action as well.
    add({118, 169}, 210, 52, "intro-go",
        "작업대로 · " + s.puzzle.title + " · 입력 " + describe(s.puzzle.input_names, row.inputs) +
            " · 출력 " + describe(s.puzzle.output_names, row.target));
    add({-118, 169}, 210, 52, "intro-swap", "다른 입력");
  }
}
void Editor::intro_action(std::string id) {
  if (id == "puzzles")
    menu(Page::Puzzles);
  else if (id == "settings")
    menu(Page::Settings);
  else if (id == "intro-back") {
    if (intro->view == Intro::Review)
      enter_board();
    else
      open_intro(Intro::Lobby);
  } else if (intro->revealing) {
    // A second click or Enter during the transition reveals the table, never skips the lesson.
    intro->revealing = false;
  } else if (id == "intro-logo" || id == "intro-about" ||
             (id == "intro-go" && intro->view == Intro::Lobby && !has_session))
    open_intro(Intro::Mission);
  else if (id == "intro-go") {
    if (intro->view == Intro::Mission) {
      if (!has_session) {
        open_intro(Intro::Example);
        return;
      }
      if (int slot = s.unused_tutorial_slot(); slot >= 0) {
        switch_workspace("1-1", slot);
        return;
      }
    }
    const bool review = intro->view == Intro::Review;
    const int selected = intro->sample;
    enter_board();
    if (review) {
      sample(selected);
      playback_action("trace");
    }
  } else if (id == "intro-swap" || id == "intro-prev") {
    const int step = id == "intro-prev" ? -1 : 1;
    const int count = int(s.puzzle.cases.size());
    // XOR changes one bit at a time, so the result changes on every press.
    auto order = [&](int i) { return s.puzzle.id == "3-1" ? i ^ (i >> 1) : i; };
    intro->sample = order((order(intro->sample) + step + count) % count);
    intro->started = SDL_GetTicksNS();
    intro->arrived = 0;
    sound("connect");
  } else if (id.starts_with("intro-dot-")) {
    intro->sample = id.back() - '0';
    sound("connect");
  }
}
void Editor::intro_key(SDL_Keycode k, SDL_Keymod mod) {
  if (mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL | SDL_KMOD_ALT)) return;
  keyboard_focus = true;
  mouse_after_focus = false;
  pressed_control.clear();
  if (k == SDLK_ESCAPE) {
    if (intro->view == Intro::Example || intro->view == Intro::Review)
      enter_board();
    else if (intro->view == Intro::Mission)
      open_intro(Intro::Lobby);
    else
      menu(Page::Settings);
  } else if (k == SDLK_TAB)
    tab_focus(mod & SDL_KMOD_SHIFT ? -1 : 1);
  else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE)
    intro_action(focus);
  else if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_DOWN || k == SDLK_UP) {
    if (intro->view == Intro::Mission || intro->view == Intro::Review) {
      const int index = intro->sample ^ (k == SDLK_LEFT || k == SDLK_RIGHT ? 1 : 2);
      intro_action("intro-dot-" + std::to_string(index));
    } else if (intro->view == Intro::Example)
      intro_action(k == SDLK_LEFT || k == SDLK_UP ? "intro-prev" : "intro-swap");
    else
      tab_focus(k == SDLK_UP || k == SDLK_LEFT ? -1 : 1);
  }
}

namespace {
// Each i is a live point in the 07 Trace artwork. Move those same four points into the table.
void logo(Draw& d, float ms, bool mission, bool hot, float spread) {
  const float reveal = std::max(smooth(spread * 2), mission ? smooth(ms / 480) : 0.f);
  if (reveal < 1) d.image("trace", -275, -242, 550, 332.f * 550 / 655, {1, 1, 1, 1 - reveal});
  for (int i = 0; i != 4; ++i) {
    const float t = mission ? smooth((ms - 220 - 55 * i) / 930) : 0;
    const float x = std::lerp(-275 + (216 + 231 * (i % 2)) * 550.f / 655, i % 2 ? 73.f : -73.f, spread);
    const float y = std::lerp(-242 + (101 + 128 * (i / 2)) * 550.f / 655, i / 2 ? -28.f : -174.f, spread);
    const auto end = cell(i);
    Pt p{std::lerp(x, end.x, t), std::lerp(y, end.y, t) + (i / 2 ? 1 : -1) * 20 * std::sin(t * 3.14159f)};
    const bool on = i == 1 || i == 2;
    float r = std::lerp(std::lerp(12.f * 550 / 655, 48.f, spread), 27.f, t);
    if (!mission && on) {
      float pulse = std::sin(3.14159f * std::clamp((ms - (i == 1 ? 300 : 850)) / 920, 0.f, 1.f));
      if (pulse > .01f || hot) d.ring(x, y, r + 9 + pulse * 5, 1.8f, fade(rust, hot ? .62f : pulse * .58f));
    }
    dot(d, p, on, r);
  }
}
void mission(Draw& d, const Editor& e, float a) {
  const auto index = e.intro->sample;
  const bool review = e.intro->view == Intro::Review;
  int x = index / 2, y = index % 2;
  auto dark = fade(ink, a), soft = fade(grey, a), active = fade(green, a);
  d.rect(-392, -122, 320, 1.4f, fade(hair, a));
  d.rect(-328, -183, 1.4f, 314, fade(hair, a));
  for (int i = 0; i < 2; ++i) {
    d.centered(std::to_string(i), {-360, cell(i * 2).y}, Font::Value, x == i ? active : soft);
    d.centered(std::to_string(i), {cell(i).x, -153}, Font::Value, y == i ? active : soft);
  }
  auto p = cell(index);
  d.frame(p.x - 48, p.y - 48, 96, 96, 2.5f, active, 15);
  d.centered("입력 선택", {-224, 173}, Font::Body, soft);
  const auto result = review ? *e.s.verdict->cases.at(index).outputs.at("out").actual : double(x ^ y);
  d.centered("XOR", {232, -129}, Font::Constant, dark, 1.24f);
  // The operands are the axes of the table. Keep the chosen lamp and the numeric result together.
  d.centered(std::to_string(x), {106, -41}, Font::Value, dark, 2.2f);
  d.ring(169, -41, 17, 3, dark);
  d.stroke({{157, -41}, {181, -41}}, 3, dark);
  d.stroke({{169, -53}, {169, -29}}, 3, dark);
  d.centered(std::to_string(y), {232, -41}, Font::Value, dark, 2.2f);
  for (int sign : {-1, 1}) d.rect(282, -43 + sign * 6, 26, 4, dark);
  d.centered(number(result), {358, -41}, Font::Value, x == y ? dark : fade(rust, a), 2.2f);
  d.centered(review ? "내 회로" : "다르면 1, 같으면 0", {232, 42}, Font::Goal, soft);
  if (!review && e.has_session && e.s.unused_tutorial_slot() >= 0)
    d.centered("기존 작업본 유지", {232, 197}, Font::Body, soft);
}

// Render only the relation between the puzzle's own inputs and targets, never a solution graph.
void example(Draw& d, Editor& e, float ms) {
  const auto& puzzle = e.s.puzzle;
  const auto& sample = puzzle.cases.at(e.intro->sample);
  const int inputs = int(puzzle.input_names.size()), outputs = int(puzzle.output_names.size());
  constexpr float mid = -36, side = 286;
  auto row = [](int i, int n) { return mid + (i - (n - 1) / 2.f) * (n == 3 ? 96 : 124); };
  auto value = [&](int i) { return sample.inputs.at(puzzle.input_names[i]); };
  auto digit = [&](Pt at, double v, Color c, float size = 1.f) {
    const auto label = number(v);
    d.centered(label, at, Font::Value, c, size * std::min(1.65f, 48.f / d.text_width(label, Font::Value)));
  };
  auto travel = [](Pt a, Pt b, float t) {
    return Pt{std::lerp(a.x, b.x, t), std::lerp(a.y, b.y, smooth(t))};
  };
  auto trail = [&](Pt a, Pt b, float t) {
    const int n = std::max(1, int((b.x - a.x) / 13));
    for (int i = 0; i <= n; ++i) {
      const float u = float(i) / n;
      auto p = travel(a, b, u);
      d.disc(p.x, p.y, 1.6f, u < t ? fade(green, .48f) : hair);
    }
  };

  d.centered("입력", {-side, -192}, Font::Goal, grey);
  d.centered("출력", {side, -192}, Font::Goal, grey);
  for (int i = 0; i < inputs; ++i) {
    const float y = row(i, inputs);
    d.centered(puzzle.input_names[i], {-side - 60, y}, Font::Constant, grey);
    d.ring(-side, y, 34, 2, ink);
    d.ring(-side, y, 30, 1, hair);
    digit({-side, y}, value(i), ink);
  }

  const bool neuron = puzzle.id == "1-3", maximum = puzzle.id == "2-1";
  const bool expression = neuron || maximum || puzzle.id == "1-2" || puzzle.id == "3-1";
  if (neuron) {
    const float t = smooth((ms - 420) / 850);
    trail({-side + 52, mid}, {-53, mid}, t);
    d.centered("ReLU(1.5x − 2)", {0, mid - 37}, Font::Constant, ink, 1.22f);
    d.centered("x = " + number(value(0)), {0, mid}, Font::Constant, fade(green, t), 1.2f);
  } else if (expression) {
    for (int i = 0; i < 2; ++i) {
      const int sign = i ? 1 : -1;
      const Pt start{-side + 52, row(i, 2)};
      const float t = smooth((ms - 420 - 110 * i) / 940);
      // Keep each number on its own row until it has passed the operator.
      trail(start, {-108, mid + sign * 37}, t);
      const Pt p{std::lerp(start.x, sign * 54.f, smooth(t * 1.22f)),
                 std::lerp(start.y, mid, smooth((t - .53f) / .47f))};
      const bool winner = maximum && value(i) == sample.target.at("hi") && ms >= 1550;
      d.disc(p.x, p.y, 28, fade(paper, smooth(t * 6)));
      digit(p, value(i), fade(winner ? green : ink, smooth(t * 6)), .88f);
    }
    if (maximum) {
      auto sign = value(0) == value(1) ? "=" : value(0) > value(1) ? ">" : "<";
      d.centered(sign, {0, mid}, Font::Value, fade(ink, smooth((ms - 1190) / 240)), 1.45f);
    } else if (puzzle.id == "1-2")
      d.rect(-12, mid - 1.6f, 24, 3.2f, ink);
    else {
      d.ring(0, mid, 14, 2.4f, ink);
      d.rect(-13, mid - 1.2f, 26, 2.4f, ink);
      d.rect(-1.2f, mid - 13, 2.4f, 26, ink);
    }
  }

  // Equal numbers retain their order. Paint all paths before moving any values across them.
  std::vector<int> order(outputs);
  std::iota(order.begin(), order.end(), 0);
  if (outputs > 1)
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return value(a) < value(b); });
  auto start = [&](int i) {
    return expression ? Pt{neuron ? 53.f : 108.f, mid} : Pt{-side + 52, row(order[i], inputs)};
  };
  const float duration = expression ? 820 : 1260;
  auto age = [&](int i) { return ms - (expression ? 1880 : 480 + 440 * i); };
  for (int i = 0; i < outputs; ++i)
    trail(start(i), {side - 52, row(i, outputs)}, smooth(age(i) / duration) * 1.1f);
  for (int i = 0; i < outputs; ++i) {
    const auto& pin = puzzle.output_names[i];
    const float y = row(i, outputs);
    const float t = smooth(age(i) / duration);
    const float hit = std::clamp((age(i) - duration) / 320, 0.f, 1.f);
    const float settle = std::sin(hit * 6.283185f) * (1 - hit);
    auto p = travel(start(i), {side, y}, t);
    const float alpha = smooth(t * 7);
    d.disc(p.x, p.y, 29, fade(paper, alpha));
    const bool inside = p.x >= side - 36;
    const auto color = inside ? green : grey;
    d.centered(pin, {side + 64, y}, Font::Constant, grey);
    for (int sign : {-1, 1}) {
      const float x = side + sign * (36 + 3 * settle);
      const float opening = 23 * smooth((36 - std::abs(x - p.x)) / 14);
      for (int half : {-1, 1}) {
        const float end = y + half * 31;
        d.stroke({{x - sign * 9, end}, {x, end}, {x, y + half * opening}}, 2.2f, color);
      }
    }
    if (t > 0) digit(p, sample.target.at(pin), fade(inside ? green : rust, alpha), 1 + .11f * settle);
    if (age(i) >= duration && i >= e.intro->arrived) {
      e.intro->arrived = i + 1;
      if (!e.s.settings.reduced && age(i) - duration < 120) e.sound("layer" + std::to_string(i));
    }
  }
}
}  // namespace

void Editor::draw_intro(Draw& d, Uint64 now) {
  const auto view = intro->view;
  const bool home = view == Intro::Lobby, mission_view = view == Intro::Mission || view == Intro::Review;
  const float z = scale(*this);
  const float ms = s.settings.reduced ? 10000.f : elapsed_ms(now, intro->started);
  if (ms >= 1350) intro->revealing = false;
  const float arrive = intro->revealing ? smooth((ms - 850) / 500) : 1;
  const auto hot = [&](const Control& c) {
    return keyboard_focus && !mouse_after_focus ? focus == c.id : c.box.has(mouse);
  };
  d.rect(0, 0, w, h, paper);
  d.transform(w / 2.f, h / 2.f, z);
  if (home) {
    const bool over = hot(controls.front()) || hot(controls.back());
    // Returning players can resume immediately, even while the icon settles into the lettering.
    intro->spread = has_session ? 1 - smooth((ms - 390) / 1320) : 0;
    logo(d, ms, false, over, intro->spread);
    if (has_session)
      d.centered(s.puzzle.title + "    ·    작업본 " + char('A' + s.last_slot(s.puzzle.id)), {0, 86}, Font::Goal, grey);
    d.rect(has_session ? 68 : 0, 228, 1, 18, hair);
    if (has_session) d.rect(-68, 228, 1, 18, hair);
  } else {
    d.rect(-470, -238, 940, 1, fade(hair, arrive));
    d.rect(-470, 233, 940, 1, fade(hair, arrive));
    if (mission_view) {
      d.rect(6, -181, 1, 362, fade(hair, arrive));
      mission(d, *this, arrive);
      logo(d, intro->revealing ? ms : 1350, true, false, intro->spread);
    } else {
      left(d, -468, -272, s.puzzle.id, Font::Constant, grey);
      left(d, -407, -272, s.puzzle.title, Font::Title, ink, 1.15f);
      example(d, *this, ms);
    }
    if (view == Intro::Review) d.centered("내 XOR", {444, -272}, Font::Body, grey);
  }
  d.transform(0, 0, 1);
  for (const auto& c : controls) {
    auto r = c.box;
    auto p = r.center();
    bool over = hot(c);
    const bool primary = c.id == "intro-go";
    const bool back = c.id == "intro-back";
    if (c.id == "intro-logo" || c.id.starts_with("intro-dot-")) {
      if (over && (keyboard_focus || c.id != "intro-logo") &&
          (c.id == "intro-logo" || c.id.back() - '0' != intro->sample))
        d.frame(r.x, r.y, r.w, r.h, 1.6f, fade(green, arrive), 12);
      continue;
    }
    Color color = fade(primary ? paper : ink, arrive);
    if (primary || c.id == "intro-swap") {
      if (c.id == pressed_control && over) p.y += 2;
      if (primary)
        d.round_rect(r.x, p.y - r.h / 2, r.w, r.h, 10, fade(over ? green : ink, arrive));
      else
        d.frame(r.x, r.y, r.w, r.h, 1.5f, over ? green : grey, 10);
      d.centered(primary && view == Intro::Example ? "작업대로" : c.label,
                 {p.x - 13 * z, p.y}, Font::Goal, color, z * 1.06f);
      symbol(d, {p.x + (primary ? r.w / 2 - 31 * z : 71 * z), p.y},
             primary ? "arrow.right" : "arrow.clockwise", 19 * z, color);
    } else {
      if (over) color = fade(green, arrive);
      d.centered(c.label, p, Font::Goal, color, z);
      if (back) symbol(d, {p.x - 52 * z, p.y}, "arrow.left", 17 * z, color);
    }
    if (over && keyboard_focus && !mouse_after_focus)
      d.frame(r.x - 5, r.y - 5, r.w + 10, r.h + 10, 2, fade(green, arrive), 13);
  }
  if (!notice.empty() && now / 1000000 < notice_end) d.centered(notice, {w / 2.f, h - 36.f}, Font::Body, kRed);
}
}  // namespace nnc
