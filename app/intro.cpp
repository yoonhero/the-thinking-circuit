#include "editor.hpp"
#include "intro_art.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace nnc {
using namespace intro_art;
static constexpr float table_start_ms = 1090;
static Pt cell(int i) { return {-264.f + (i % 2) * 128.f, -58.f + (i / 2) * 128.f}; }

float Editor::intro_scale() const { return std::min({1.3f, w / 1100.f, h / 720.f}); }

void Editor::open_intro(Intro::View view, bool first_visit) {
  // The default first circuit is just a preview until the player enters the board.
  if (view == Intro::Lobby && !has_session) s.books.erase(s.puzzle.id);
  const auto now = SDL_GetTicksNS();
  const bool home = intro && intro->view == Intro::Lobby;
  cancel();
  clear_board_motion();
  reset_selection();
  hover.clear();
  mouse_after_focus = false;
  focus = "intro-go";

  if (view == Intro::Example && s.puzzle.id == "3-1") view = Intro::Xor;
  const bool leaving = !s.settings.reduced && intro &&
      ((intro->view == Intro::Map && (first_visit || view == Intro::Lobby)) || (home && view == Intro::Map));
  if (leaving) {
    setup_controls();
    intro->departing = std::move(controls);
    intro->previous_ms = elapsed_ms(now, intro->started);
    if (first_visit) intro->suggested = s.puzzle.id;
  } else intro.emplace();
  auto& scene = *intro;
  scene.view = view;
  scene.started = now;
  scene.arrived = 0;
  scene.first_visit = first_visit;
  scene.sample = s.sample;
  // A previously sorted pair from the maximum task would hide the change of order.
  if (first_visit && s.puzzle.id == "2-2") scene.sample = 0;
  if (first_visit && (s.puzzle.id == "1-3" || s.puzzle.id == "2-3")) scene.sample = 3;
  scene.revealing = view == Intro::Xor && !s.settings.reduced;
  if (view == Intro::Map) {
    scene.from_board = !home && has_session;
    const bool sorter = saved_sorter().has_value();
    scene.suggested.clear();
    scene.save_slot = -1;
    if (scene.from_board && s.passed() && !s.puzzle.next.empty() &&
        s.lock_reason(puzzle_for(s.puzzle.next), sorter).empty()) {
      scene.suggested = s.puzzle.next;
    } else if (scene.from_board && !s.passed() && s.puzzle.in_tutorial()) {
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
    if (scene.suggested == "2-2" && !sorter) scene.save_slot = s.completed_slot("2-2");
    focus = scene.suggested.empty() ? "intro-back" : "open-" + scene.suggested;
  }
}
void Editor::enter_board() {
  const bool first = intro->first_visit;
  const int selected = intro->sample;
  const auto now = SDL_GetTicksNS();
  if (first && !s.settings.reduced && !intro->revealing && intro->departing.empty()) {
    setup_controls();
    input_arrival = std::move(intro);
    input_arrival->departing = std::move(controls);
    input_arrival->previous_ms = elapsed_ms(now, input_arrival->started);
    input_arrival->started = now;
  }
  intro.reset();
  if (!has_session) s.books.try_emplace(s.puzzle.id);
  has_session = true;
  if (first && selected != s.sample) {
    sample(selected);
    show_input_flow();
  }
  guide_started = now;
  if (input_arrival) guide_started += Uint64(input_arrival->input_travel_ms() * 1e6);
  if (returning) returning->start = guide_started;
  focus.clear();
  hover.clear();
  if (keyboard_focus && s.puzzle.sorters && saved_sorter()) focus = "reuse-chip";
}
void Editor::intro_button(Pt p, float width, float height, std::string id, std::string label, bool enabled) {
  const float z = intro_scale();
  Box b{w / 2.f + (p.x - width / 2) * z, h / 2.f + (p.y - height / 2) * z, width * z, height * z};
  controls.push_back({b, std::move(id), std::move(label), enabled});
}
bool Editor::intro_hot(const Control& c) const {
  // A stationary pointer still belongs to the page that sent us here.
  return mouse_after_focus ? c.box.has(mouse) : keyboard_focus && focus == c.id;
}
void Editor::intro_controls() {
  if (intro->view == Intro::Lobby) {
    intro_button({0, 161}, 266, 60, "intro-go", has_session ? "이어하기" : "튜토리얼 시작");
    if (has_session) intro_button({-68, 237}, 124, 44, "map", "과제 지도");
    intro_button({has_session ? 68.f : 0.f, 237}, 124, 44, "settings", "설정");
    return;
  }
  if (intro->view == Intro::Map) {
    stage_controls();
    return;
  }
  if (intro->view == Intro::Xor || intro->view == Intro::Review) {
    const bool review = intro->view == Intro::Review;
    intro_button({232, 140}, 256, 56, "intro-go", review ? "계산 보기" : "작업대로");
    for (int i = 0; i < 4; ++i)
      intro_button(cell(i), 108, 108, "intro-dot-" + std::to_string(i),
                   "입력 " + std::to_string(i / 2) + ", " + std::to_string(i % 2) +
                       (i == 1 || i == 2 ? " 켜짐" : " 꺼짐"));
    if (review) intro_button({-405, -271}, 140, 40, "intro-back", "작업대");
  } else {
    const auto& row = s.puzzle.cases.at(intro->sample);
    auto describe = [](const auto& names, const auto& values) {
      std::string text;
      for (const auto& name : names) text += (text.empty() ? "" : ", ") + number(values.at(name));
      return text;
    };
    intro_button({118, 169}, 210, 52, "intro-go",
                 "작업대로 · " + s.puzzle.title + " · 입력 " + describe(s.puzzle.input_names, row.inputs) +
                     " · 출력 " + describe(s.puzzle.output_names, row.target));
    intro_button({-118, 169}, 210, 52, "intro-swap", "다른 입력");
  }
}

void Editor::intro_action(std::string id) {
  const auto view = intro->view;
  if (view == Intro::Lobby) {
    if (id == "settings") menu(Page::Settings);
    else if (id == "map" || (id == "intro-go" && !has_session)) {
      open_intro(Intro::Map);
      sound("plug");
    } else if (id == "intro-go") enter_board();
    return;
  }
  if (view == Intro::Map) {
    if (id == "intro-back") {
      if (intro->from_board) enter_board();
      else open_intro(Intro::Lobby);
    } else if (id == "intro-restart") {
      if (const int slot = s.unused_tutorial_slot(); has_session && !intro->from_board && slot >= 0)
        switch_workspace("1-1", slot);
    } else if (id == "open-2-2" && intro->save_slot >= 0) {
      // Enter the named passing slot before opening its normal save sheet. Never auto-save a chip.
      const int slot = intro->save_slot;
      switch_workspace("2-2", slot);
      if (!intro && s.puzzle.id == "2-2" && s.last_slot("2-2") == slot && s.passed()) open_composer(true);
    } else if (id.starts_with("open-")) {
      for (const auto& p : campaign())
        if (p.id == id.substr(5)) {
          pick_stage(p.id);
          break;
        }
    }
    return;
  }
  if (id == "intro-back") {
    enter_board();
  } else if (id == "intro-go") {
    if (intro->revealing && elapsed_ms(SDL_GetTicksNS(), intro->started) < table_start_ms) {
      intro->departing.clear();
      intro->revealing = false;
      return;
    }
    const int selected = intro->sample;
    enter_board();
    if (view == Intro::Review) {
      sample(selected);
      playback_action("trace");
    }
  } else if (id == "intro-swap" || id == "intro-prev") {
    const int step = id == "intro-prev" ? -1 : 1;
    const int count = int(s.puzzle.cases.size());
    intro->departing.clear();
    intro->sample = (intro->sample + step + count) % count;
    intro->started = SDL_GetTicksNS();
    intro->arrived = 0;
    sound("connect");
  } else if (id.starts_with("intro-dot-")) {
    intro->departing.clear();
    intro->revealing = false;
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
    if (intro->view == Intro::Lobby) menu(Page::Settings);
    else intro_action("intro-back");
  } else if (k == SDLK_TAB)
    tab_focus(mod & SDL_KMOD_SHIFT ? -1 : 1);
  else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE)
    intro_action(focus);
  else if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_DOWN || k == SDLK_UP) {
    if (intro->view == Intro::Xor || intro->view == Intro::Review) {
      const int index = intro->sample ^ (k == SDLK_LEFT || k == SDLK_RIGHT ? 1 : 2);
      const auto id = "intro-dot-" + std::to_string(index);
      if (focus.starts_with("intro-dot-")) focus = id;
      intro_action(id);
    } else if (intro->view == Intro::Example)
      intro_action(k == SDLK_LEFT || k == SDLK_UP ? "intro-prev" : "intro-swap");
    else if (intro->view == Intro::Map)
      stage_key(k);
    else
      tab_focus(k == SDLK_UP || k == SDLK_LEFT ? -1 : 1);
  }
}

namespace {
// Both the title and the XOR lesson use the same lettering and the original four dot anchors.
void wordmark(Draw& d, float ms, bool home, float alpha) {
  const float top = home ? -242.f : -191.f;
  const float lettering = home ? 1.f : 1 - smooth((ms - 310) / 550);
  constexpr float z = 550.f / 655;
  if (lettering > 0) d.image("trace", -275, top, 550, 332 * z, fade(ink, alpha * lettering));
  for (int i = 0; i != 4; ++i) {
    const float t = home ? 0 : smooth((ms - 420 - 60 * i) / 940);
    const float x = -275 + (216 + 231 * (i % 2)) * z;
    const float y = top + (101 + 128 * (i / 2)) * z;
    auto to = cell(i);
    Pt p{std::lerp(x, to.x, t), std::lerp(y, to.y, t) + (i / 2 ? 1 : -1) * 20 * std::sin(t * 3.14159f)};
    dot(d, p, i == 1 || i == 2, std::lerp(12 * z, 27.f, t), alpha);
  }
}
void lobby(Draw& d, const Editor& e, const std::vector<Control>& buttons, float alpha) {
  const float z = e.intro_scale();
  d.transform(e.w / 2.f, e.h / 2.f, z);
  wordmark(d, 0, true, alpha);
  if (e.has_session) {
    d.centered(e.s.puzzle.title + "    ·    작업본 " + char('A' + e.s.last_slot(e.s.puzzle.id)),
               {0, 86}, Font::Goal, fade(grey, alpha));
    d.rect(0, 228, 1, 18, fade(hair, alpha));
  }
  d.transform(0, 0, 1);
  for (const auto& c : buttons) {
    const bool keys = e.keyboard_focus && !e.mouse_after_focus;
    const bool hot = e.intro->view == Intro::Lobby && e.intro_hot(c);
    const auto color = fade(hot ? green : ink, alpha);
    auto r = c.box;
    auto p = r.center();
    if (hot && e.pressed_control == c.id && !e.s.settings.reduced) p.y += 2 * z;
    if (c.id == "intro-go") {
      d.round_rect(r.x, p.y - r.h / 2, r.w, r.h, 10 * z, color);
      d.centered(c.label, {p.x - 13 * z, p.y}, Font::Goal, fade(paper, alpha), z * 1.06f);
      symbol(d, {p.x + 102 * z, p.y}, "arrow.right", 19 * z, fade(paper, alpha));
    } else d.centered(c.label, p, Font::Goal, color, z);
    if (hot && keys) d.frame(r.x - 5, r.y - 5, r.w + 10, r.h + 10, 2, fade(green, alpha), 13 * z);
  }
}
constexpr Pt operands[] = {{106, -41}, {232, -41}};
void xor_table(Draw& d, const Editor& e, const Intro& scene, float a) {
  const auto index = scene.sample;
  const bool review = scene.view == Intro::Review;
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
  d.centered(review ? "내 회로" : "출력", {232, -129}, Font::Goal, soft);
  // The operands are the axes of the table. Keep the chosen lamp and the numeric result together.
  if (e.intro) {
    d.centered(std::to_string(x), operands[0], Font::Value, dark, 2.2f);
    d.centered(std::to_string(y), operands[1], Font::Value, dark, 2.2f);
  }
  d.ring(169, -41, 17, 3, dark);
  d.stroke({{157, -41}, {181, -41}}, 3, dark);
  d.stroke({{169, -53}, {169, -29}}, 3, dark);
  for (int sign : {-1, 1}) d.rect(282, -43 + sign * 6, 26, 4, dark);
  d.centered(number(result), {358, -41}, Font::Value, x == y ? dark : fade(rust, a), 2.2f);
  d.centered("다르면 1, 같으면 0", {232, 42}, Font::Goal, soft);
}

constexpr float mid = -36, side = 286;
float row(int i, int n) { return mid + (i - (n - 1) / 2.f) * (n == 3 ? 96 : 124); }
void input_value(Draw& d, Pt center, double value, float z = 1, float zoom = 1, float t = 0, float a = 1,
                 bool from_equation = false) {
  const auto text = number(value);
  const float width = d.text_width(text, Font::Value);
  const float scale = std::lerp(z, zoom * 25 / 34, t);
  const float type = std::lerp(z * (from_equation ? 2.2f : std::min(1.65f, 48 / width)),
                               zoom * std::min(1.f, 34 / width), t);
  const float ring = from_equation ? a * smooth(t * 4) : a;
  d.disc(center.x, center.y, 35 * scale, fade(paper, ring));
  d.ring(center.x, center.y, 34 * scale, 2 * scale, fade(ink, ring));
  d.ring(center.x, center.y, 30 * scale, scale, fade(hair, ring));
  d.centered(text, center, Font::Value, fade(ink, a), type);
}

// Render only the relation between the puzzle's own inputs and targets, never a solution graph.
void example(Draw& d, Editor& e, Intro& scene, float ms) {
  const auto& puzzle = e.s.puzzle;
  const auto& sample = puzzle.cases.at(scene.sample);
  const int inputs = int(puzzle.input_names.size()), outputs = int(puzzle.output_names.size());
  auto value = [&](int i) { return sample.inputs.at(puzzle.input_names[i]); };
  auto digit = [&](Pt at, double v, Color c, float size = 1.f) {
    const auto label = number(v);
    d.centered(label, at, Font::Value, c, size * std::min(1.65f, 48.f / d.text_width(label, Font::Value)));
  };
  auto travel = [](Pt a, Pt b, float t) {
    return Pt{std::lerp(a.x, b.x, t), std::lerp(a.y, b.y, smooth(t))};
  };
  auto trail = [&](Pt a, Pt b, float t) {
    // Traces in a sorting example follow the moving number. They are not wiring instructions.
    const int n = std::max(1, int((b.x - a.x) / 13));
    for (int i = 0; i <= n; ++i) {
      const float u = float(i) / n;
      auto p = travel(a, b, u);
      if (outputs > 1) {
        const float tail = t - u;
        if (tail > 0 && tail < .22f && t < 1)
          d.disc(p.x, p.y, 1.8f, fade(rust, .6f * (1 - tail / .22f) * smooth((1 - t) / .2f)));
      } else d.disc(p.x, p.y, 1.6f, u < t ? fade(green, .48f) : hair);
    }
  };

  d.centered("입력", {-side, -192}, Font::Goal, grey);
  d.centered("출력", {side, -192}, Font::Goal, grey);
  for (int i = 0; i < inputs; ++i) {
    const float y = row(i, inputs);
    d.centered(puzzle.input_names[i], {-side - 60, y}, Font::Constant, grey);
    if (e.intro) input_value(d, {-side, y}, value(i));
  }

  const bool neuron = puzzle.id == "1-3", maximum = puzzle.id == "2-1";
  const bool expression = neuron || maximum || puzzle.id == "1-2";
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
    } else
      d.rect(-12, mid - 1.6f, 24, 3.2f, ink);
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
    if (e.intro && age(i) >= duration && i >= scene.arrived) {
      scene.arrived = i + 1;
      if (!e.s.settings.reduced && age(i) - duration < 120) e.sound("layer" + std::to_string(i));
    }
  }
}
}  // namespace

void Editor::finish_input_arrival() {
  if (!input_arrival) return;
  input_arrival.reset();
  // An early click hands control to the live board, including any waiting signal or sorter.
  guide_started = std::min(guide_started, SDL_GetTicksNS());
  if (returning) returning->start = guide_started;
}

// Move only the example's inputs. Wires, operations and outputs belong to the live board.
void Editor::draw_input_arrival(Draw& d, Uint64 now) {
  auto& lesson = *input_arrival;
  const float elapsed = elapsed_ms(now, lesson.started);
  const float travel = lesson.input_travel_ms();
  constexpr float dissolve = 120, settle = 95;
  if (elapsed >= travel + settle || s.settings.reduced || page != Page::None) {
    input_arrival.reset();
    return;
  }
  // The outgoing ink dissolves in place. The two operands leave XOR together, then split to x and y.
  const bool equation = lesson.view == Intro::Xor;
  const float z = intro_scale();
  const float t = motion_ease((elapsed - 40) / (travel - 40), {.35f, 0}, {.24f, 1});
  const float reveal = smooth((elapsed - dissolve) / (travel + settle - dissolve));
  d.rect(0, 0, w, h, fade(paper, 1 - reveal));
  if (elapsed < dissolve) {
    draw_lesson(d, lesson, lesson.previous_ms, lesson.departing);
    d.rect(0, 0, w, h, fade(paper, smooth(elapsed / dissolve)));
  }
  const auto& inputs = s.puzzle.input_names;
  const float a = 1 - smooth((elapsed - travel) / settle);
  for (size_t i = 0; i < inputs.size(); ++i) {
    const auto* node = graph().find(io_node(graph(), inputs[i]));
    const auto to = screen(anchor(*node));
    const Pt from = equation ? operands[i] : Pt{-side, row(i, inputs.size())};
    const Pt center{std::lerp(w / 2.f + from.x * z, to.x, t), std::lerp(h / 2.f + from.y * z, to.y, t)};
    input_value(d, center, s.puzzle.cases.at(s.sample).inputs.at(inputs[i]), z, s.camera.z, t, a, equation);
  }
}

void Editor::draw_intro(Draw& d, Uint64 now, float enter) {
  const auto view = intro->view;
  const float ms = s.settings.reduced ? 10000.f : elapsed_ms(now, intro->started);
  d.rect(0, 0, w, h, fade(paper, enter));
  const auto transition = [&] {
    if (intro->departing.empty()) return;
    if (ms >= 260) {
      intro->departing.clear();
      return;
    }
    // Lose the previous ink before the new labels are legible. The paper stays in place.
    d.rect(0, 0, w, h, fade(paper, 1 - smooth((ms - 80) / 180)));
    const float old = 1 - smooth(ms / 170);
    if (old <= 0) return;
    if (view == Intro::Map) lobby(d, *this, intro->departing, old);
    else draw_stage_map(d, intro->previous_ms, old, intro->departing);
  };
  if (view == Intro::Lobby || view == Intro::Map) {
    if (view == Intro::Lobby) lobby(d, *this, controls, 1);
    else draw_stage_map(d, ms, intro->from_board ? smooth((ms - 74) / 166) : 1, controls);
  } else draw_lesson(d, *intro, ms, controls);
  transition();
  if (!notice.empty() && now / 1000000 < notice_end) d.centered(notice, {w / 2.f, h - 36.f}, Font::Body, kRed);
}

void Editor::draw_lesson(Draw& d, Intro& scene, float ms, const std::vector<Control>& buttons) {
  const auto view = scene.view;
  const float z = intro_scale();
  if (ms >= table_start_ms + 500) scene.revealing = false;
  const float arrive = scene.revealing ? smooth((ms - table_start_ms) / 500) : 1;
  d.transform(w / 2.f, h / 2.f, z);
  d.rect(-470, -238, 940, 1, fade(hair, arrive));
  d.rect(-470, 233, 940, 1, fade(hair, arrive));
  if (view == Intro::Xor || view == Intro::Review) {
    d.rect(6, -181, 1, 362, fade(hair, arrive));
    xor_table(d, *this, scene, arrive);
    wordmark(d, scene.revealing ? ms : table_start_ms + 500, false, 1);
    if (view == Intro::Review) d.centered("내 XOR", {444, -272}, Font::Body, grey);
    else {
      left(d, -468, -272, s.puzzle.id, Font::Constant, fade(grey, arrive));
      left(d, -407, -272, s.puzzle.title, Font::Title, fade(ink, arrive), 1.15f);
    }
  } else {
    left(d, -468, -272, s.puzzle.id, Font::Constant, grey);
    left(d, -407, -272, s.puzzle.title, Font::Title, ink, 1.15f);
    example(d, *this, scene, ms);
  }
  d.transform(0, 0, 1);
  for (const auto& c : buttons) {
    auto r = c.box;
    auto p = r.center();
    const bool over = intro && intro_hot(c);
    const bool primary = c.id == "intro-go";
    const bool back = c.id == "intro-back";
    if (c.id.starts_with("intro-dot-")) {
      if (over && c.id.back() - '0' != scene.sample)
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
}
}  // namespace nnc
