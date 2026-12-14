#include "editor.hpp"
#include <algorithm>
#include <cmath>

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
  cancel();
  clear_board_motion();
  reset_selection();
  hover.clear();
  focus = "intro-go";
  mouse_after_focus = false;
  const int sample = view == Intro::Review ? s.sample : view == Intro::Mission ? 1 : 0;
  const float spread = intro && intro->view == Intro::Lobby ? intro->spread : 0;
  intro = Intro{view, SDL_GetTicksNS(), sample, {}, view == Intro::Mission && !s.settings.reduced, spread};
}
void Editor::enter_board() {
  intro.reset();
  has_session = true;
  guide_started = SDL_GetTicksNS();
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
    add({121, 163}, 218, 52, "intro-go", "작업대로");
    add({-121, 163}, 218, 52, "intro-swap",
        s.puzzle.id == "1-1" || s.puzzle.id == "3-1" ? "입력 바꾸기" : "두 수 바꾸기");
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
    if (has_session && intro->view == Intro::Mission) {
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
  } else if (id == "intro-swap") {
    intro->sample ^= 1;
    intro->started = SDL_GetTicksNS();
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
  intro->pressed.clear();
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
      intro_action("intro-swap");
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

// A small, reversible experiment before the new part is used on the workbench.
// These numbers are examples only. No wires, history or selected cases are changed.
void example(Draw& d, const Editor& e, float ms) {
  const auto& id = e.s.puzzle.id;
  const bool flipped = e.intro->sample;
  const int a = flipped ? 1 : 3, b = 4 - a, amount = std::max(0, a - b);
  const float phase = std::clamp((ms - 240) / 1850.f, 0.f, 1.f);
  auto outlet = [](Pt center) { return Pt{center.x + 38, center.y}; };
  auto inlet = [](Pt center) { return Pt{center.x - 36, center.y}; };
  auto wire = [&](Pt from, Pt to, float t) {
    auto r = route(from, to);
    d.cable(r.points, 3, kCableInk);
    if (t > 0 && t < 1) {
      auto p = r.at(t);
      d.disc(p.x, p.y, 7, paper);
      d.disc(p.x, p.y, 5, rust);
    }
  };
  auto input = [&](Pt at, int v) {
    d.stroke({at, outlet(at)}, 3, kCableInk);
    d.disc(at.x, at.y, 25, paper);
    d.ring(at.x, at.y, 25, 2, ink);
    d.centered(number(v), at, Font::Value, ink);
    draw_pin(d, outlet(at), Side::Out, 1.35f);
  };
  auto output = [&](Pt at, int v) {
    d.stroke({inlet(at), at}, 3, kCableInk);
    d.round_rect(at.x - 23, at.y - 24, 46, 48, 5, green);
    d.centered(number(v), at, Font::Value, paper);
    draw_pin(d, inlet(at), Side::In, 1.35f);
  };
  std::string result;
  if (id == "1-1") {
    int n = flipped ? 0 : 3;
    wire(outlet({-409, -51}), inlet({-55, -51}), phase);
    input({-409, -51}, n);
    output({-55, -51}, n);
    result = number(n) + "  →  " + number(n);
  } else if (id == "1-2") {
    Node sub{1, Kind::Sub, "", -232, -52};
    for (int i = 0; i < 2; ++i) {
      Pt p{-409, -52.f + (i ? 49 : -49)};
      wire(outlet(p), port(sub, Side::In, i), 2 * phase);
      input(p, i ? b : a);
    }
    wire(port(sub, Side::Out), inlet({-55, -52}), 2 * phase - 1);
    draw_gate(d, sub, anchor(sub), 1);
    output({-55, -52}, a - b);
    result = number(a) + " − " + number(b) + " = " + number(a - b);
  } else if (id == "2-1") {
    Node relu{1, Kind::Relu, "", -232, -42};
    wire(outlet({-409, -42}), port(relu, Side::In), 2 * phase);
    wire(port(relu, Side::Out), inlet({-55, -42}), 2 * phase - 1);
    input({-409, -42}, a - b);
    output({-55, -42}, amount);
    draw_gate(d, relu, anchor(relu), 1, amount > 0);
    d.centered(number(a) + " − " + number(b), {-409, -113}, Font::Constant, grey);
    d.centered("ReLU", {-232, -136}, Font::Constant, grey);
    d.centered("더할 양", {-55, -113}, Font::Body, grey);
    result = number(b) + " + " + number(amount) + " = " + number(b + amount);
  } else if (id == "2-2") {
    for (int i = 0; i < 2; ++i) {
      const float y = -94 + i * 100;
      wire(outlet({-410, y}), inlet({-55, y}), phase);
      input({-410, y}, i ? b : a);
      output({-55, y}, i ? b + amount : a - amount);
      d.round_rect(-277, y - 22, 92, 44, 6, paper);
      d.frame(-277, y - 22, 92, 44, 1.7f, i ? hair : green, 6);
      d.centered(std::string(i ? "+ " : "− ") + number(amount), {-231, y}, Font::Value, i ? ink : green);
    }
    d.centered("작은 수", {-55, -143}, Font::Body, green);
    d.centered("큰 수", {-55, 55}, Font::Body, grey);
    result = number(a) + " − " + number(amount) + " = " + number(a - amount) + "       " +
             number(b) + " + " + number(amount) + " = " + number(b + amount);
  } else {
    const int x = flipped ? 1 : 0;
    Node chip{1, Kind::Circuit, "", -232, -50};
    if (auto saved = e.saved_sorter()) {
      const auto& piece = e.s.library[*saved];
      chip.circuit = std::shared_ptr<const Graph>(std::shared_ptr<const Graph>{}, &piece.graph);
      chip.name = piece.name;
    }
    if (chip.circuit) {
      for (int i = 0; i < 2; ++i) {
        Pt from{-409, -50.f + (i ? 48 : -48)}, to{-55, from.y};
        wire(outlet(from), port(chip, Side::In, i), 2 * phase);
        wire(port(chip, Side::Out, i), inlet(to), 2 * phase - 1);
        input(from, i ? 1 : x);
        output(to, i ? 1 : x);
      }
      draw_gate(d, chip, anchor(chip), 1);
      d.centered("작은 값", {-55, -146}, Font::Body, green);
      d.centered("큰 값", {-55, 48}, Font::Body, grey);
    }
    result = x ? "(1, 1)  →  0" : "(0, 1)  →  1";
  }
  d.centered(result, {-231, 81}, Font::Value, ink, .94f);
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
      left(d, -468, -272, s.puzzle.title, Font::Title, ink);
      d.transform(w / 2.f + 231 * z * 1.27f, h / 2.f - 16 * z, z * 1.27f);
      example(d, *this, ms);
      d.transform(w / 2.f, h / 2.f, z);
    }
    std::string label = view == Intro::Review ? "내 XOR" : "";
    if (!mission_view) {
      int n = 0, count = 0;
      for (const auto& puzzle : campaign()) {
        if (puzzle.in_tutorial()) ++count;
        if (s.puzzle.id == puzzle.id) n = count;
      }
      label = "예시     " + std::to_string(n) + "   /   " + std::to_string(count);
    }
    d.centered(label, {470 - d.text_width(label, Font::Body) / 2, -272}, Font::Body, fade(grey, arrive));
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
      if (c.id == intro->pressed && over) p.y += 2;
      if (primary)
        d.round_rect(r.x, p.y - r.h / 2, r.w, r.h, 10, fade(over ? green : ink, arrive));
      else
        d.frame(r.x, r.y, r.w, r.h, 1.5f, over ? green : grey, 10);
      d.centered(c.label, {p.x - 13 * z, p.y}, Font::Goal, color, z * 1.06f);
      symbol(d, {p.x + (primary ? r.w / 2 - 31 * z : 71 * z), p.y},
             primary ? "arrow.right" : "arrow.left.arrow.right", 19 * z, color);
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
