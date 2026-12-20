#include "editor.hpp"
#include "intro_art.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace nnc {
using namespace intro_art;
static constexpr float table_start_ms = 1090;
static constexpr float branch_ms = 1310;
static Pt cell(int i) { return {-264.f + (i % 2) * 128.f, -58.f + (i / 2) * 128.f}; }
static const char* board_label(const Session& s, const Intro& scene) {
  return s.text(scene.first_visit ? "Build circuit" : "Back to board", "작업대로");
}

float Editor::intro_scale() const { return std::min({1.3f, w / 1100.f, h / 720.f}); }

void Editor::hold_intro(Uint64 now) {
  setup_controls();
  intro->previous_view = intro->view;
  intro->previous_hot.clear();
  for (const auto& c : controls)
    if (intro_hot(c)) intro->previous_hot = c.id;
  intro->departing = std::move(controls);
  intro->previous_ms = elapsed_ms(now, intro->started);
}

bool Editor::can_go_home() const {
  return !definition_edit && !crop && !editing && !export_busy && (!intro || intro->view != Intro::Lobby) &&
         (page == Page::None || page == Page::Settings || page == Page::Puzzles);
}

void Editor::go_home() {
  if (!can_go_home()) return;
  if (page != Page::None) menu(Page::None);
  end_search();
  cancel();
  // Resolve a drag before saving its camera and drawer. Never leave a draft on a failed write.
  if (has_session && !directory.empty() && !save()) {
    if (!workspace_writable)
      say(s.text("Couldn’t save. Your draft is still open.", "저장하지 못해 현재 작업본을 유지했어요."));
    return;
  }
  if (platform) platform->stop_sounds();
  clear_signal();
  showing_hint = false;
  notice.clear();
  open_intro(Intro::Lobby);
}

void Editor::open_intro(Intro::View view, bool first_visit) {
  // The default first circuit is just a preview until the player enters the board.
  if (view == Intro::Lobby && !has_session) s.books.erase(s.puzzle.id);
  const auto now = SDL_GetTicksNS();
  const bool home = intro && intro->view == Intro::Lobby;
  const bool revisit = board_frame && !intro && !first_visit && (view == Intro::Example || view == Intro::Lobby);
  cancel();
  clear_board_motion();
  reset_selection();
  hover.clear();
  if (view == Intro::Example && s.puzzle.id == "3-1") view = Intro::Xor;
  const bool leaving = !s.settings.reduced && intro &&
      ((intro->view == Intro::Map && (first_visit || view == Intro::Lobby)) ||
       (home && (view == Intro::Map || first_visit)));
  if (leaving) hold_intro(now);
  else intro.emplace();
  mouse_after_focus = false;
  focus = "intro-go";
  auto& scene = *intro;
  scene.view = view;
  scene.from_board = revisit;
  scene.started = now;
  scene.arrived = 0;
  scene.first_visit = first_visit;
  scene.sample = first_visit ? s.first_example.value_or(s.sample) : s.sample;
  if (view == Intro::Example && s.puzzle.id == "2-2")
    scene.sort_start = sorter_start(graph());
  scene.revealing = view == Intro::Xor && first_visit && !s.settings.reduced;
  if (view == Intro::Map) {
    scene.from_board = !home && has_session;
    prepare_stage_map();
  }
}
// Before the opening exchange the player is still looking at the last
// checked input. Both navigation and a quick exit must start from that pair.
bool Intro::take_visible_input(int current, Uint64 now) {
  if (arrived || elapsed_ms(now, started) >= swap_ms - turn_ms()) return false;
  sample = current;
  swap_ms = 0;
  return true;
}
void Editor::enter_board() {
  const bool first = intro->first_visit;
  const auto now = SDL_GetTicksNS();
  const bool held = intro->take_visible_input(s.sample, now);
  const int selected = intro->sample;
  if (!s.settings.reduced && !intro->revealing && intro->departing.empty() && intro->view != Intro::Review) {
    hold_intro(now);
    if (held) intro->previous_ms = branch_ms;
    board_entry = std::move(intro);
    board_entry->started = now;
  }
  intro.reset();
  if (!has_session) s.books.try_emplace(s.puzzle.id);
  has_session = true;
  if (first) {
    s.first_example.reset();
    sample(selected);
    show_input_flow();
  }
  guide_started = now;
  if (first && board_entry) guide_started += Uint64(board_entry->input_travel_ms() * 1e6);
  if (returning) returning->start = guide_started;
  focus.clear();
  hover.clear();
  if (keyboard_focus && !s.passed() && s.puzzle.sorters && saved_sorter() &&
      tray_usage(graph())[Kind::Circuit] < s.puzzle.sorters)
    focus = "reuse-chip";
  focus_after_pass();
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
bool Editor::lifting_input() const {
  return intro && intro->view == Intro::Example && !intro->departing.empty() &&
         intro->previous_view == Intro::Map && s.puzzle.id == "1-1" && intro->sample == 0;
}
void Editor::intro_controls() {
  if (intro->view == Intro::Lobby) {
    intro_button({0, 161}, 266, 60, "intro-go",
                 has_session ? s.text("Continue", "이어하기") : s.text("Start tutorial", "튜토리얼 시작"));
    if (has_session) intro_button({-68, 237}, 124, 44, "map", s.text("Map", "과제 지도"));
    intro_button({has_session ? 68.f : 0.f, 237}, 124, 44, "settings", s.text("Settings", "설정"));
    return;
  }
  if (intro->view == Intro::Map) {
    stage_controls();
    return;
  }
  if (intro->view == Intro::Xor || intro->view == Intro::Review) {
    const bool review = intro->view == Intro::Review;
    intro_button({232, 140}, 256, 56, "intro-go",
                 review ? s.text("Play circuit", "계산 보기") : board_label(s, *intro));
    for (int i = 0; i < 4; ++i)
      intro_button(cell(i), 108, 108, "intro-dot-" + std::to_string(i),
                   s.text("Inputs ", "입력 ") + std::to_string(i / 2) + ", " + std::to_string(i % 2) +
                       (i == 1 || i == 2 ? s.text(" · On", " 켜짐") : s.text(" · Off", " 꺼짐")));
    if (review) intro_button({-405, -271}, 140, 40, "intro-back", s.text("Board", "작업대"));
  } else {
    const auto& row = s.puzzle.cases.at(intro->sample);
    auto describe = [](const auto& names, const auto& values) {
      std::string text;
      for (const auto& name : names) text += (text.empty() ? "" : ", ") + number(values.at(name));
      return text;
    };
    intro_button({118, 169}, 210, 52, "intro-go",
                 std::string(board_label(s, *intro)) + " · " + s.puzzle.title(s.settings.language) +
                     s.text(" · Input ", " · 입력 ") + describe(s.puzzle.input_names, row.inputs) +
                     s.text(" · Output ", " · 출력 ") + describe(s.puzzle.output_names, row.target));
    intro_button({-92, 169}, 158, 52, "intro-swap", s.text("Next input", "다음 입력"));
    intro_button({-197, 169}, 52, 52, "intro-prev", s.text("Previous input", "이전 입력"));
  }
  if (!s.settings.reduced && intro->view != Intro::Review)
    intro_button({409, -272}, 130, 44, "intro-replay", s.text("Replay", "다시 보기"));
  intro_button({-406, 271}, 144, 46, "lobby", s.text("Main menu", "시작 화면"));
}

// Reversing a pair in mid-flight retraces the portion already travelled.
void Intro::change_input(const Puzzle& puzzle, int direction, Uint64 now, bool reduced) {
  const int count = int(puzzle.cases.size());
  const int next = (sample + direction + count) % count;
  const auto& names = puzzle.input_names;
  const auto& before = puzzle.cases[sample].inputs;
  const auto& after = puzzle.cases[next].inputs;
  const float remaining = arrived ? 0.f : std::max(0.f, swap_ms - elapsed_ms(now, started));
  if (direction) swap_ms = 0;
  else if (swap_ms <= turn_ms()) swap_ms = remaining;
  if (!reduced && names.size() == 2 && before != after &&
      before.at(names[0]) == after.at(names[1]) && before.at(names[1]) == after.at(names[0]))
    swap_ms = std::max(0.f, turn_ms() - remaining);
  departing.clear();
  from_board = false;
  sample = next;
  started = now;
  arrived = 0;
}

bool Intro::skip_logo() {
  if (!revealing || elapsed_ms(SDL_GetTicksNS(), started) >= table_start_ms) return false;
  departing.clear();
  revealing = false;
  return true;
}

void Editor::intro_action(std::string id) {
  const auto view = intro->view;
  if (id == "lobby") {
    go_home();
    return;
  }
  if (id == "settings" && (view == Intro::Lobby || view == Intro::Map)) {
    menu(Page::Settings);
    return;
  }
  if (view == Intro::Lobby) {
    if (id == "map" || (id == "intro-go" && !has_session)) {
      open_intro(Intro::Map);
      sound("plug");
    } else if (id == "intro-go") {
      if (s.first_example) open_intro(Intro::Example, true);
      else enter_board();
    }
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
    if (intro->skip_logo()) return;
    const int selected = intro->sample;
    enter_board();
    if (view == Intro::Review) {
      sample(selected);
      playback_action("trace");
    }
  } else if (id == "intro-swap" || id == "intro-prev" || id == "intro-replay") {
    const int direction = (id == "intro-swap") - (id == "intro-prev");
    const auto now = SDL_GetTicksNS();
    if (direction) intro->take_visible_input(s.sample, now);
    intro->change_input(s.puzzle, direction, now, s.settings.reduced);
    intro->revealing = view == Intro::Xor && !s.settings.reduced;
    sound("page");
  } else if (id.starts_with("intro-dot-")) {
    intro->departing.clear();
    intro->revealing = false;
    intro->from_board = false;
    const int index = id.back() - '0';
    if (index == intro->sample) return;
    intro->sample = index;
    intro->started = SDL_GetTicksNS();
    sound(index == 1 || index == 2 ? "output" : "blocked");
  }
  if (intro && intro->first_visit && intro->sample != s.first_example.value_or(s.sample)) {
    // Looking at the first lesson alone doesn't start a run. Picking an input does.
    if (!has_session) {
      s.books.try_emplace(s.puzzle.id);
      has_session = true;
    }
    s.first_example = intro->sample;
    save();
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
    if (!intro) finish_board_entry();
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
    const float radius = home ? 12 * z * dot_scale(i, ms) : std::lerp(12 * z, 27.f, t);
    dot(d, p, i == 1 || i == 2, radius, alpha);
  }
}
void primary_button(Draw& d, Pt p, const Box& r, const std::string& label, float z, Color color) {
  const auto foreground = fade(paper, color.a);
  d.round_rect(r.x, p.y - r.h / 2, r.w, r.h, 9 * z, color);
  d.centered(label, {p.x - 13 * z, p.y}, Font::Title, foreground, z * .9f);
  forward_arrow(d, {p.x + r.w / 2 - 31 * z, p.y}, z, foreground);
}
void lobby(Draw& d, const Editor& e, const Intro& scene, float ms, const std::vector<Control>& buttons, float alpha) {
  const float z = e.intro_scale();
  d.transform(e.w / 2.f, e.h / 2.f, z);
  wordmark(d, ms, true, alpha);
  if (e.has_session) {
    d.centered(e.s.puzzle.title(e.s.settings.language) + e.s.text("    ·    Draft ", "    ·    작업본 ") +
                   char('A' + e.s.last_slot(e.s.puzzle.id)),
               {0, 86}, Font::Goal, fade(grey, alpha));
    d.rect(0, 228, 1, 18, fade(hair, alpha));
  }
  d.transform(0, 0, 1);
  for (const auto& c : buttons) {
    const bool keys = e.keyboard_focus && !e.mouse_after_focus;
    const bool hot = e.intro && scene.view == Intro::Lobby ? e.intro_hot(c) : scene.previous_hot == c.id;
    const auto color = fade(hot ? green : ink, alpha);
    auto r = c.box;
    auto p = r.center();
    if (hot && e.pressed_control == c.id && !e.s.settings.reduced) p.y += 2 * z;
    if (c.id == "intro-go") {
      primary_button(d, p, r, c.label, z, color);
    } else if (c.id == "settings") {
      const float x = p.x - (d.text_width(c.label, Font::Goal) + 24) * z / 2;
      symbol(d, {x + 9 * z, p.y}, "gearshape", 18 * z, color);
      left(d, x + 24 * z, p.y, c.label, Font::Goal, color, z);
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
  d.centered(e.s.text("Choose inputs", "입력 선택"), {-232, 173}, Font::Body, soft);
  const auto result = review ? *e.s.verdict->cases.at(index).outputs.at("out").actual : double(x ^ y);
  d.centered(review ? e.s.text("My circuit", "내 회로") : e.s.text("Output", "출력"),
             {232, -129}, Font::Goal, soft);
  // The operands are the axes of the table. Keep the chosen lamp and the numeric result together.
  if (e.intro || !scene.first_visit) {
    d.centered(std::to_string(x), operands[0], Font::Value, dark, 2.2f);
    d.centered(std::to_string(y), operands[1], Font::Value, dark, 2.2f);
  }
  d.ring(169, -41, 17, 3, dark);
  d.stroke({{157, -41}, {181, -41}}, 3, dark);
  d.stroke({{169, -53}, {169, -29}}, 3, dark);
  for (int sign : {-1, 1}) d.rect(282, -43 + sign * 6, 26, 4, dark);
  d.centered(number(result), {358, -41}, Font::Value, x == y ? dark : fade(rust, a), 2.2f);
  d.centered(e.s.text("1 if the inputs differ, 0 if they match.", "다르면 1, 같으면 0"),
             {232, 42}, Font::Goal, soft);
}

constexpr float mid = -36, side = 286;
float row(int i, int n) { return mid + (i - (n - 1) / 2.f) * (n == 3 ? 96 : 124); }
float input_row(const Intro& scene, int i, int count) {
  if (scene.sort_start >= 0) return mid + (i == scene.sort_start ? -80.f : 80.f);
  return row(i, count);
}
Pt input_position(const Intro& scene, const Puzzle& puzzle, int i, float ms) {
  const auto& names = puzzle.input_names;
  const float y = input_row(scene, i, names.size());
  if (ms >= scene.swap_ms) return {-side, y};
  const auto& values = puzzle.cases[scene.sample].inputs;
  const float arc = values.at(names[i]) < values.at(names[1 - i]) ? -42.f : 42.f;
  const float t = smooth((scene.swap_ms - ms) / scene.turn_ms());
  return {-side + arc * std::sin(t * 3.141593f), std::lerp(y, input_row(scene, 1 - i, 2), t)};
}
void input_value(Draw& d, Pt center, double value, float z = 1, float zoom = 1, float t = 0, float a = 1,
                 bool from_equation = false) {
  const auto text = number(value);
  const float width = d.text_width(text, Font::Value);
  const float type = std::lerp(z * (from_equation ? 2.2f : std::min(1.65f, 48 / width)),
                               zoom * std::min(1.f, 34 / width), t);
  const float ring = from_equation ? a * smooth(t * 4) : a;
  input_ring(d, center, std::lerp(34 * z, 24.85f * zoom, t), std::lerp(3 * z, 2.8f * zoom, t), ring);
  d.centered(text, center, Font::Value, fade(ink, a), type);
}

// The lower row is the sum the player just made. Keep that row in place
// while a second impression of the same number travels up to the other row.
constexpr Pt bend_center{-79, mid + 9};
constexpr float bend_scale = .65f;
constexpr Pt minus_center{-138, mid - 80};
void split_example(Draw& d, Editor& e, Intro& scene, float ms) {
  const auto& item = e.s.puzzle.cases.at(scene.sample);
  const auto& names = e.s.puzzle.input_names;
  const double diff = item.inputs.at(names[scene.sort_start]) - item.inputs.at(names[1 - scene.sort_start]);
  const double amount = std::max(0., diff);
  const float age = ms - scene.swap_ms;
  const float recall = scene.swap_ms > scene.turn_ms() ? smooth((-age / scene.turn_ms() - .5f) * 2) : 0;
  const Node relu{.kind = Kind::Relu};
  // Read the difference on the way into the bend. During the opening
  // exchange it belongs to the earlier pair until that pair leaves.
  const float inlet = bend_center.x + port(relu, Side::In).x * bend_scale;
  const float ready = recall > 0 ? recall : smooth((age + 100) / 210);
  const auto delta = number(recall > 0 ? -diff : diff);
  const float width = d.text_width(delta, Font::Constant) * 1.2f;
  d.centered(delta, {inlet - 30 - width / 2, bend_center.y}, Font::Constant, fade(grey, ready), 1.2f);
  d.stroke({{inlet - 22, bend_center.y}, {inlet - 5, bend_center.y}}, 2.3f, fade(grey, ready));
  const float socket = bend_center.x + port(relu, Side::Out).x * bend_scale;
  constexpr float fork = 20;
  const float push = bounce((age - 270) / 270) + bounce((age - branch_ms) / 270);
  if (e.intro || !scene.first_visit)
    draw_gate(d, relu, bend_center, bend_scale, age >= -100 && amount > 0, 1, GateView::Board, 1,
              {1 + .08f * push, 1 + .11f * push});
  d.stroke({{socket + 5, bend_center.y}, {fork, bend_center.y}}, 2.3f, green);
  d.disc(fork, bend_center.y, 3.8f + 2 * push, green);
  auto numeral = [&](double n, Pt p, Color ink, float scale) {
    const auto text = number(n);
    d.centered(text, p, Font::Value, ink, scale * std::min(1.6f, 62 / d.text_width(text, Font::Value)));
  };
  for (int i : {0, 1}) {
    const bool top = i == 1;
    const char* name = top ? "lo" : "hi";
    const float y = mid + (top ? -80.f : 80.f);
    const float elapsed = age - (top ? branch_ms : 270);
    const float t = smooth(elapsed / 620);
    const float hit = bounce((elapsed - 620) / 330);
    const float stamp = top ? smooth((elapsed - 330) / 260) : 1;
    const float answer = top ? smooth((elapsed - 555) / 112) : 1;
    if (!top || e.intro || !scene.carries_minus())
      d.rect(minus_center.x - 14, y - 2, 28, 4, fade(ink, stamp));
    if (!top) d.rect(-140, y - 14, 4, 28, ink);
    for (int dir : {-1, 1}) {
      d.rect(142, y + dir * 5 - 1.75f, 23, 3.5f, fade(ink, stamp));
      const float x = side + dir * (36 + 4 * hit);
      d.stroke({{x - dir * 9, y - 31}, {x, y - 31}, {x, y + 31}, {x - dir * 9, y + 31}},
               2.2f, top && !answer ? grey : green);
    }
    d.centered(name, {side + 70, y}, Font::Constant, grey);
    numeral(item.target.at(name), {side, y}, fade(green, answer), 1 + .1f * hit);
    const float before = top ? 0 : recall;
    if (!top && before < 1 && t < .6f)
      d.frame(fork - 11, y - 11, 22, 22, 2, fade(grey, .6f * (1 - before) * (1 - smooth(t / .6f))), 2);
    const float branch = before > 0 ? 1 : t;
    if (branch > 0) {
      const float end = y + (top ? 28 : -28);
      d.stroke({{fork, bend_center.y}, {fork, std::lerp(bend_center.y, end, branch)}}, 2.3f,
               fade(green, before > 0 ? .48f * before : 1 - .52f * t));
      const Pt p{fork, std::lerp(bend_center.y, y, branch)};
      const float alpha = std::max(before, smooth(t * 5));
      d.disc(p.x, p.y, 21, fade(paper, alpha));
      numeral(before > 0 ? 0 : amount, p, fade(green, alpha), .65f + .35f * branch + .12f * hit);
    }
    if (e.intro && elapsed >= 620 && scene.arrived <= i) {
      scene.arrived = i + 1;
      if (!e.s.settings.reduced && elapsed < 740) e.sound(top ? "layer1" : "layer0");
    }
  }
}

// Show the relationship between inputs and targets without drawing a solution graph.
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

  d.centered(e.s.text("Input", "입력"), {-side, -192}, Font::Goal, grey);
  d.centered(e.s.text("Output", "출력"), {side, -192}, Font::Goal, grey);
  for (int i = 0; i < inputs; ++i) {
    const float y = input_row(scene, i, inputs);
    d.centered(puzzle.input_names[i], {-side - 70, y}, Font::Constant, grey);
    if ((e.intro || !scene.first_visit) && !e.lifting_input())
      input_value(d, input_position(scene, puzzle, i, ms), value(i));
  }

  if (scene.sort_start >= 0) return split_example(d, e, scene, ms);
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
    d.centered(pin, {side + 70, y}, Font::Constant, grey);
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

void Editor::finish_board_entry() {
  if (!board_entry) return;
  const bool waiting = board_entry->first_visit;
  board_entry.reset();
  if (!waiting) return;
  // An early click hands control to the live board, including any waiting signal or sorter.
  guide_started = std::min(guide_started, SDL_GetTicksNS());
  if (returning) returning->start = guide_started;
}

// Keep the incoming values and the reused bend on the same sheet of paper.
void Editor::draw_board_entry(Draw& d, Uint64 now) {
  auto& lesson = *board_entry;
  const float elapsed = elapsed_ms(now, lesson.started);
  const bool menu = lesson.view == Intro::Lobby || lesson.view == Intro::Map;
  constexpr float dissolve = 120, settle = 95;
  const float travel = lesson.first_visit ? lesson.input_travel_ms() : dissolve;
  // On the sorter, wait for the moving terminals to line up before the
  // original wires become visible underneath them.
  const bool sorting = lesson.first_visit && lesson.sort_start >= 0;
  const float show_board = sorting ? travel - 230 : dissolve;
  const float reveal = menu ? Intro::menu_reveal(elapsed)
                            : smooth((elapsed - show_board) / (travel + settle - show_board));
  if (reveal >= 1 || s.settings.reduced || page != Page::None) {
    board_entry.reset();
    return;
  }
  d.rect(0, 0, w, h, fade(paper, 1 - reveal));
  if (menu) {
    const float old = 1 - Intro::menu_fade(elapsed);
    if (old <= 0) return;
    if (lesson.view == Intro::Lobby) lobby(d, *this, lesson, lesson.previous_ms, lesson.departing, old);
    else draw_stage_map(d, lesson, lesson.previous_ms, old, lesson.departing);
    return;
  }
  if (elapsed < dissolve) {
    draw_lesson(d, lesson, lesson.previous_ms, lesson.departing);
    d.rect(0, 0, w, h, fade(paper, smooth(elapsed / dissolve)));
  }
  // Keep the player's actual inputs when returning to an existing circuit.
  if (!lesson.first_visit) return;
  const bool equation = lesson.view == Intro::Xor;
  const float z = intro_scale();
  const float takeoff = lesson.handoff_delay() + 40;
  const float align = sorting ? travel - 125 : travel;
  const float t = motion_ease((elapsed - takeoff) / (align - takeoff), {.35f, 0}, {.24f, 1});
  const auto& inputs = s.puzzle.input_names;
  const float a = 1 - smooth((elapsed - travel) / settle);
  if (sorting) {
    for (const auto& gate : graph().nodes) {
      if (gate.kind != Kind::Relu) continue;
      const auto to = screen(anchor(gate));
      const Pt at{std::lerp(w / 2.f + bend_center.x * z, to.x, t),
                  std::lerp(h / 2.f + bend_center.y * z, to.y, t)};
      const auto& pair = s.puzzle.cases[s.sample].inputs;
      const bool active = pair.at(inputs[lesson.sort_start]) > pair.at(inputs[1 - lesson.sort_start]);
      draw_gate(d, gate, at, std::lerp(bend_scale * z, float(s.camera.z), t), active, a);
      break;
    }
    if (lesson.carries_minus()) {
      for (const auto& c : controls) {
        if (c.id != "part-0" || !c.enabled) continue;
        const float u = motion_ease((elapsed - 100) / (travel - 100), {.38f, 0}, {.36f, 1});
        const auto p = c.box.center();
        const float x = std::lerp(w / 2.f + minus_center.x * z, p.x, u) - 64 * z * std::sin(std::sqrt(u) * 3.141593f);
        const float y = std::lerp(h / 2.f + minus_center.y * z, p.y - 4, u);
        const float unfold = smooth((u - .06f) / .30f);
        const Node minus{.kind = Kind::Sub};
        const float scale = std::lerp(28 * z / body_box(minus).w, tray_gate_scale, u);
        d.rect(x - 14 * z, y - 2 * z, 28 * z, 4 * z, fade(ink, 1 - unfold));
        draw_gate(d, minus, {x, y}, scale, false, unfold * a, GateView::Tray);
        break;
      }
    }
  }
  for (size_t i = 0; i < inputs.size(); ++i) {
    const auto* node = graph().find(io_node(graph(), inputs[i]));
    const auto to = screen(anchor(*node));
    const Pt from = equation ? operands[i] : input_position(lesson, s.puzzle, i, lesson.previous_ms + elapsed);
    Pt center{std::lerp(w / 2.f + from.x * z, to.x, t), std::lerp(h / 2.f + from.y * z, to.y, t)};
    if (lesson.sort_start == 1) center.x += (i ? 46 : -46) * z * std::sin(t * 3.141593f);
    input_value(d, center, s.puzzle.cases.at(s.sample).inputs.at(inputs[i]), z, s.camera.z, t, a, equation);
  }
}

void Editor::draw_intro(Draw& d, Uint64 now, float enter) {
  const auto view = intro->view;
  const float ms = s.settings.reduced ? 10000.f : elapsed_ms(now, intro->started);
  constexpr float lift_ms = 314;
  if (ms >= (lifting_input() ? lift_ms : 260)) intro->departing.clear();
  d.rect(0, 0, w, h, fade(paper, enter));
  if (view != Intro::Map && view != Intro::Lobby && enter < 1) return;
  const auto transition = [&] {
    if (intro->departing.empty()) return;
    const bool sheet = view == Intro::Example && intro->previous_view == Intro::Map;
    const float reveal = smooth((ms - (sheet ? 112 : 80)) / (sheet ? 148 : 180));
    const float old = 1 - smooth(ms / (sheet ? 132 : 170));
    d.rect(0, 0, w, h, fade(paper, 1 - reveal));
    if (old > 0) {
      if (intro->previous_view == Intro::Lobby) lobby(d, *this, *intro, intro->previous_ms, intro->departing, old);
      else draw_stage_map(d, *intro, intro->previous_ms, old, intro->departing);
    }
    if (!sheet) return;
    // Leave the two paper rules and the first input in place as the captions change.
    d.transform(w / 2.f, h / 2.f, intro_scale());
    d.rect(-470, -238, 940, 1, hair);
    d.rect(-470, 233, 940, 1, hair);
    if (lifting_input()) {
      const float t = motion_ease(ms / lift_ms, {.32f, 0}, {.24f, 1});
      const Pt center{std::lerp(wire_source.x, -side, t), std::lerp(wire_source.y, mid, t)};
      const auto& sample = s.puzzle.cases[intro->sample];
      input_value(d, center, sample.inputs.at("x"), std::lerp(20.f / 34, 1.f, t));
    }
    d.transform(0, 0, 1);
  };
  if (view == Intro::Lobby || view == Intro::Map) {
    const float opacity = intro->from_board ? Intro::menu_reveal(ms) : 1;
    if (view == Intro::Lobby) lobby(d, *this, *intro, ms, controls, opacity);
    else draw_stage_map(d, *intro, elapsed_ms(now, intro->started), opacity, controls);
  } else {
    draw_lesson(d, *intro, ms, controls);
    if (intro->from_board && !intro->first_visit && ms < 215)
      d.rect(0, 0, w, h, fade(paper, 1 - smooth((ms - 120) / 95)));
  }
  transition();
  if (!notice.empty() && now / 1000000 < notice_end)
    d.centered(d.fitted_text(notice, Font::Body, w - 48), {w / 2.f, h - 36.f}, Font::Body, kRed);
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
    if (scene.revealing) wordmark(d, ms, false, 1);
    if (view == Intro::Review) d.centered(s.text("My XOR", "내 XOR"), {444, -272}, Font::Body, grey);
    else {
      left(d, -468, -272, s.puzzle.id, Font::Constant, fade(grey, arrive));
      left(d, -407, -272, s.puzzle.title(s.settings.language), Font::Title, fade(ink, arrive), 1.15f);
    }
  } else {
    left(d, -468, -272, s.puzzle.id, Font::Constant, grey);
    left(d, -407, -272, s.puzzle.title(s.settings.language), Font::Title, ink, 1.15f);
    example(d, *this, scene, ms);
  }
  d.transform(0, 0, 1);
  for (const auto& c : buttons) {
    auto r = c.box;
    auto p = r.center();
    const bool over = intro ? intro_hot(c) : scene.previous_hot == c.id;
    const bool primary = c.id == "intro-go";
    const bool back = c.id == "intro-back";
    const bool pressed = over && c.id == pressed_control && !s.settings.reduced;
    if (c.id.starts_with("intro-dot-")) {
      if (scene.revealing) continue;  // The wordmark is still carrying these dots.
      const int index = c.id.back() - '0';
      const bool selected = index == scene.sample;
      // Only the selected cell has a square. Hover and keyboard focus follow the lamp.
      if (over && (!selected || pressed || keyboard_focus)) {
        d.disc(p.x, p.y, 38 * z, kGuidePaper);
        if (keyboard_focus && !mouse_after_focus) d.ring(p.x, p.y, 38 * z, 1.6f * z, green);
      }
      const float pop = selected && !s.settings.reduced ? 2.4f * bounce(ms / 240) : 0;
      dot(d, p, index == 1 || index == 2, (pressed ? 24 : 27 + pop) * z);
      continue;
    }
    if (pressed) p.y += 2 * z;
    const Color color = fade(over ? green : ink, arrive);
    if (primary) {
      primary_button(d, p, r, view == Intro::Example ? board_label(s, scene) : c.label, z, color);
    } else if (c.id == "intro-prev" || c.id == "intro-swap") {
      const bool prev = c.id == "intro-prev";
      if (over) {
        d.round_rect(r.x + 3 * z, r.y + 3 * z, r.w - 6 * z, r.h - 6 * z, 7 * z, kGuidePaper);
        if (keyboard_focus && !mouse_after_focus)
          d.frame(r.x + 3 * z, r.y + 3 * z, r.w - 6 * z, r.h - 6 * z, 1.5f * z, green, 7 * z);
      }
      if (prev) {
        d.frame(r.x, r.y, 210 * z, r.h, 1.5f * z, grey, 10 * z);
        d.rect(r.x + r.w, r.y + 10 * z, z, 32 * z, hair);
      } else d.centered(c.label, {p.x - 12 * z, p.y}, Font::Goal, color, z * 1.06f);
      symbol(d, {p.x + (prev ? 0 : 51) * z, p.y}, prev ? "chevron.left" : "chevron.right", 17 * z, color);
      continue;
    } else if (c.id == "intro-replay") {
      const auto tint = fade(over ? green : grey, arrive);
      const float start = p.x + (58 - d.text_width(c.label, Font::Goal)) * z;
      left(d, start, p.y, c.label, Font::Goal, tint, z);
      symbol(d, {start - 19 * z, p.y}, "arrow.counterclockwise", 19 * z, tint);
    } else if (c.id == "lobby") {
      const auto tint = fade(over ? green : grey, arrive);
      symbol(d, {p.x - 52 * z, p.y}, "house", 18 * z, tint);
      left(d, p.x - 28 * z, p.y, c.label, Font::Goal, tint, z);
    } else {
      d.centered(c.label, p, Font::Goal, color, z);
      if (back) symbol(d, {p.x - 52 * z, p.y}, "arrow.left", 17 * z, color);
    }
    if (over && keyboard_focus && !mouse_after_focus)
      d.frame(r.x - 5, r.y - 5, r.w + 10, r.h + 10, 2, fade(green, arrive), 13);
  }
}
}  // namespace nnc
