// Drive the library through each platform's search field and the same offscreen target as replay.
#ifdef _WIN32
#include <SDL3/SDL_main.h>
#else
#import "platform_cocoa.hpp"
#endif
#include "paths.hpp"
#include "test_directory.hpp"
#include "editor.hpp"
#include "edit_command.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace nnc;
static void expect(bool ok, const char* msg) {
  if (!ok)
    throw std::runtime_error(msg);
}
#ifdef _WIN32
constexpr auto command_key = SDL_KMOD_CTRL;
static std::unique_ptr<Platform> make_platform(Editor& e) {
  return std::unique_ptr<Platform>(Platform::create(nullptr, [&](auto k, auto v) { e.action(k, v); }));
}
#else
constexpr auto command_key = SDL_KMOD_GUI;
static std::unique_ptr<Platform> make_platform(Editor& e, NSView* host = nil) {
  if (!host) host = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, e.w, e.h)];
  return std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) { e.action(k, v); }));
}
#endif
static Graph definition() {
  auto board = make_board(neuron());
  auto gate = add_node(board, Kind::Relu, 360, 250);
  board = connect(gate.graph, {io_node(board, "x"), Side::Out, 0}, {gate.id, Side::In, 0}).graph;
  board = connect(board, {gate.id, Side::Out, 0}, {io_node(board, "y"), Side::In, 0}).graph;
  for (auto& n : board.nodes)
    if (n.kind == Kind::Input)
      n.label = "기준값";
  return board;
}
static Box control(Editor& e, const std::string& id) {
  e.setup_controls();
  for (const auto& c : e.controls)
    if (c.id == id && c.enabled)
      return c.box;
  throw std::runtime_error("Missing " + id);
}
static void click(Editor& e, Pt pt) {
  e.down(pt);
  e.up(pt);
}
static void shot(Editor& e, Draw& d, const std::filesystem::path& dir, const char* name,
                 Uint64 now = SDL_GetTicksNS()) {
  expect(d.acquire(), "Offscreen target");
  e.render(d, now);
  if (!dir.empty())
    d.save_next(utf8_path(dir / (std::string(name) + ".bmp")));
  d.present({});
}
static std::string read(const std::filesystem::path& p) {
  std::ifstream f(p);
  return {std::istreambuf_iterator<char>(f), {}};
}
// Follow the same tray, port, check and save actions available on the board.
static void check_sorting_progression(const std::filesystem::path& directory,
                                      const std::filesystem::path& shots, Draw& draw) {
  Editor e;
  auto platform = make_platform(e);
  e.platform = platform.get();
  e.directory = directory;
  e.s.settings.language = Language::Korean;
  platform->set_language(e.s.settings.language);
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = true;
  auto press = [&](const char* id) { click(e, control(e, id).center()); };
  auto hover = [&](const char* id, const char* name) {
    const auto sample = e.s.sample;
    e.move(control(e, id).center());
    shot(e, draw, {}, name);
    e.hover_start = SDL_GetTicks() - 510;
    shot(e, draw, shots, name);
    expect(e.hover == id && e.s.sample == sample, "Hover changed the case or lost its control");
  };
  auto case_label = [&](const char* status, const char* detail = "") {
    e.setup_controls();
    auto it = std::find_if(e.controls.begin(), e.controls.end(), [&](const auto& c) {
      return c.id == "case-" + std::to_string(e.s.sample);
    });
    expect(it != e.controls.end() && it->label.starts_with(status), "Case control lost its accessible status");
    auto split = it->label.find('\n');
    expect((split == std::string::npos ? "" : it->label.substr(split + 1)) == detail,
           "Case detail mismatched the checked outputs");
  };
  auto drag = [&](Pt from, Pt to) {
    e.down(from);
    e.move(to);
    e.up(to);
  };
  auto place = [&](const char* id, Pt at) {
    auto count = e.graph().nodes.size();
    drag(control(e, id).center(), at);
    if (e.graph().nodes.size() != count + 1)
      throw std::runtime_error(std::string("Tray drop missed: ") + id + " (" + e.notice + ", " +
                               e.place_shortfall() + ")");
    return e.node_id;
  };
  auto pin = [&](NodeId id, Side side, int slot) { return e.screen(port(*e.graph().find(id), side, slot)); };
  auto wire = [&](NodeId from, int out, NodeId to, int in) {
    drag(pin(from, Side::Out, out), pin(to, Side::In, in));
    auto edge = e.graph().edge_into({to, Side::In, in});
    expect(edge && edge->from == PortRef{from, Side::Out, out}, "Wire did not reach its input");
  };
  auto io = [&](const char* name) { return io_node(e.graph(), name); };
  e.action("open-2-3");
  expect(e.s.puzzle.id == "2-2" && !e.saved_sorter(), "An empty library unlocked the next puzzle");
  auto diff = place("part-0", {345, 420});
  auto relu = place("part-2", {625, 420});
  auto small = place("part-0", {1000, 291});
  auto large = place("part-1", {1000, 564});
  wire(io("a"), 0, diff, 0);
  wire(io("b"), 0, diff, 1);
  wire(diff, 0, relu, 0);
  wire(io("a"), 0, small, 0);
  wire(relu, 0, small, 1);
  wire(io("b"), 0, large, 0);
  wire(relu, 0, large, 1);
  wire(small, 0, io("lo"), 0);
  press("check");
  case_label("현재 사례 1 · 연결 대기     a=3   b=1", "hi=— (목표 3)");
  hover("case-0", "waiting");
  wire(large, 0, io("hi"), 0);
  press("check");
  expect(e.s.passed() && !e.saved_sorter(true), "Passing alone must not unlock reuse");
  hover("check", "save-tip");
  hover("case-5", "case-tip");
  e.thumbnail_until = SDL_GetTicks() + 5000;
  auto thumb = control(e, "capture-thumbnail");
  expect(!thumb.overlaps(e.inspection_box()), "Thumbnail intercepted the post-check save action");
  e.thumbnail_until = 0;
  press("check");
  expect(e.page == Page::Name && e.composer->all, "Full pass did not open the whole-circuit composer");
  const std::string name = "비교 교환";
  e.workspace_writable = false;
  e.action("save", name);
  expect(e.page == Page::Name && e.s.library.empty() && !e.saved_sorter(true), "Failed save unlocked reuse");
  e.workspace_writable = true;
  e.keyboard_focus = true;
  e.action("save", name);
  expect(e.focus == "next-puzzle", "Saving the solution lost keyboard focus on progression");
  expect(e.page == Page::None && e.saved_sorter(true).has_value(), "Named comparator did not unlock reuse");
  e.thumbnail_until = SDL_GetTicks() + 5000;
  expect(!control(e, "capture-thumbnail").overlaps(control(e, "next-puzzle")), "Thumbnail intercepted progression");
  e.thumbnail_until = 0;
  auto id = e.s.library.back().id;
  expect(control(e, "chip-0").center().x == e.w / 2.f, "Single saved circuit is not centered");
  std::string error;
  Editor reopened;
  expect(read_session(directory, reopened.s, false, error) && reopened.saved_sorter(true).has_value(),
         "Next puzzle disappeared after restarting");
  reopened.directory = directory / "separate-fold-run";
  click(reopened, control(reopened, "check").center());
  reopened.action("fold-toggle");
  reopened.action("save", "접은 비교기");
  expect(reopened.s.passed() && reopened.graph().nodes.size() == 5 &&
         reopened.saved_sorter(true) == std::optional<size_t>(1),
         "Save-and-fold must preserve the sorted output roles and select the new definition");
  click(reopened, control(reopened, "next-puzzle").center());
  expect(reopened.intro && reopened.intro->view == Intro::Map, "Missing map after saving");
  click(reopened, control(reopened, "open-3-1").center());
  expect(reopened.intro && reopened.intro->view == Intro::Xor, "Missing preview for first XOR");
  if (reopened.intro->revealing) reopened.action("intro-go");
  reopened.action("intro-go");
  expect(reopened.s.puzzle.id == "3-1" && reopened.s.tray_sorter_id == reopened.s.library[1].id,
         "Folded board did not progress with its own chip");
  shot(e, draw, shots, "progression-saved");
  e.workspace_writable = false;
  press("next-puzzle");
  press("open-3-1");
  expect(e.intro && e.intro->view == Intro::Map && e.s.puzzle.id == "2-2" && e.s.passed() &&
             !e.s.books.contains("3-1"), "Failed transition lost the solved board");
  press("intro-back");
  e.workspace_writable = true;
  e.action("puzzles");
  e.action("open-2-3");
  expect(e.intro && e.intro->view == Intro::Example, "Missing preview for first three-way sort");
  press("intro-go");
  expect(e.s.puzzle.id == "2-3" && e.s.drawer && e.tray_kinds().empty() && !e.graph().operation_count(),
         "Next puzzle did not open an empty board with the player's library");
  case_label("현재 사례 4 · 미검사");
  shot(e, draw, shots, "progression-start");
  auto c1 = place("chip-0", {363, 335});
  auto c2 = place("reuse-chip", {708, 523});
  wire(io("a"), 0, c1, 0);
  wire(io("b"), 0, c1, 1);
  wire(c1, 1, c2, 0);
  wire(io("c"), 0, c2, 1);
  auto x1 = io("x1"), x2 = io("x2"), x3 = io("x3");
  wire(c1, 0, x1, 0);
  wire(c2, 0, x2, 0);
  wire(c2, 1, x3, 0);
  press("check");
  expect(e.s.verdict->passed == 2 && e.s.sample == 2, "Expected case three as first counterexample");
  case_label("현재 사례 3 · 실패     a=3   b=2   c=1", "x1=2 (목표 1)    x2=1 (목표 2)");
  const auto& outputs = e.s.verdict->cases[2].outputs;
  expect(outputs.at("x1").actual == 2 && outputs.at("x2").actual == 1 && outputs.at("x3").actual == 3,
         "Unexpected counterexample signals");
  shot(e, draw, shots, "progression-counterexample");
  hover("case-2", "mismatch");
  hover("check", "inspect-tip");
  // Leave the mouse on Check and move the keyboard focus back to case three.
  for (int i = 0; i < 8 && e.focus != "case-2"; ++i) e.key(SDLK_TAB, SDL_KMOD_SHIFT);
  expect(e.focus == "case-2" && e.keyboard_focus, "Cannot tab back from Check to the current case");
  shot(e, draw, {}, "focus");
  e.hover_start = SDL_GetTicks() - 510;
  shot(e, draw, shots, "keyboard-case");
  expect(e.hover == e.focus, "Parked pointer hid the focused case details");
  e.key(SDLK_RIGHTBRACKET, SDL_KMOD_NONE);
  expect(e.s.sample == 3 && e.focus == "case-3", "Case shortcut left focus on the previous sample");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.s.sample == 3, "Enter reverted the sample");
  e.key(SDLK_LEFTBRACKET, SDL_KMOD_NONE);
  hover("case-0", "pointer-case");
  expect(e.focus == "case-2" && e.keyboard_focus, "Moving the mouse stole keyboard focus");
  e.down(control(e, "reuse-chip").center());
  e.move({1050, 325});
  expect(e.held_parts() == std::map<Kind, int>{{Kind::Circuit, 1}} && !e.s.history.can_redo(),
         "Comparator reservation showed internal parts");
  shot(e, draw, shots, "progression-last-pick");
  e.up({1050, 325});
  auto c3 = e.node_id;
  e.setup_controls();
  expect(placed_part_count(e.graph()) == e.s.puzzle.sorters &&
             std::any_of(e.controls.begin(), e.controls.end(),
                         [](const Control& c) { return c.id == "reuse-chip" && !c.enabled; }),
         "Comparator never spent its own mark");
  case_label("현재 사례 3 · 이전 검사 실패 · 재검사 필요");
  drag(pin(x1, Side::In, 0), pin(c3, Side::In, 0));
  drag(pin(x2, Side::In, 0), pin(c3, Side::In, 1));
  wire(c3, 0, x1, 0);
  wire(c3, 1, x2, 0);
  case_label("현재 사례 3 · 이전 검사 실패 · 재검사 필요");
  hover("case-2", "repaired");
  press("check");
  expect(e.s.passed() && e.s.verdict->passed == 6 && e.graph().edges.size() == 9,
         "Repairing both outputs with the third chip should pass all six cases");
  case_label("현재 사례 3 · 통과", "x1=1    x2=2    x3=3");
  for (auto cid : {c1, c2, c3}) {
    auto chip = e.graph().find(cid);
    expect(chip->definition == id && chip->revision == 1 && chip->name == name, "Lost the saved block");
  }
  Session restored;
  expect(read_session(directory, restored, false, error) && restored.puzzle.id == "2-3" &&
         restored.passed() && same_circuit(restored.history.now(), e.graph()) && restored.library == e.s.library &&
         restored.tray_sorter_id == id,
         "Restoring a solved three-sort lost its circuits or result");
  for (auto cid : {c1, c2, c3})
    expect(restored.history.now().find(cid)->definition == id && restored.history.now().find(cid)->revision == 1,
           "Restored block lost the player's definition or revision");
  shot(e, draw, shots, "progression-solved");
  press("trace");
  expect(e.playback && e.playback->trace.last == 4, "Comparator must occupy one layer");
  case_label("현재 사례 3 · 통과");
  hover("case-2", "playback-case");
  for (int i = 0; i < int(e.s.puzzle.cases.size()); ++i) {
    e.sample(i);
    auto& t = e.playback->trace;
    expect(t.layer.at(c1) == 1 && t.layer.at(c2) == 2 && t.layer.at(c3) == 3, "Comparator ordering");
    auto partial = t.at(e.graph(), 2);
    expect(partial.ports.contains({c2, 0}) && partial.ports.contains({c2, 1}) && !partial.ports.contains({c3, 0}),
           "Multi-output exposure");
    expect(t.at(e.graph(), 4).output == evaluate(e.graph(), e.s.puzzle.cases[i].inputs).output, "Sort3 playback");
  }
  click(e, e.screen(anchor(*e.graph().find(c2))));
  expect(e.playback->node == c2 && e.playback->step == 2, "Comparator probe");
  auto& comparator = *e.graph().find(c2);
  expect(e.probe_formula(comparator) == "a=0.5   b=−4  →  lo=−4   hi=0.5", "Comparator lost its public labels");
  shot(e, draw, shots, "progression-trace");
  e.key(SDLK_LEFT, SDL_KMOD_NONE);
  expect(e.probe_formula(comparator) == "a=0.5   b=−4  →  lo=…   hi=…", "Rewound chip leaked future outputs");
  auto* high = e.graph().edge_into({x3, Side::In, 0});
  expect(high && high->from.node == c2, "Wrong comparator fixture");
  click(e, e.screen(path(e.graph(), *high).mid));
  expect(e.playback->wire == high->id && e.probe_formula(comparator) == "a=0.5   b=−4  →  hi=0.5",
         "Wire showed the wrong public port");
  shot(e, draw, shots, "comparator-wire");
}
static void check_input_ownership() {
  Editor e;
  auto platform = make_platform(e);
  e.platform = platform.get();
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = true;
  e.arm(0, false);
  e.place({450, 350});
  auto first = e.node_id;
  e.arm(2, false);
  e.place({780, 380});
  auto selected = e.screen(anchor(*e.graph().find(first)));
  double previous_x = e.graph().find(first)->x;
  // Cocoa dispatches raw board input before it delivers a native menu selection.
  for (auto type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
    SDL_Event click{};
    click.type = type;
    click.button.button = SDL_BUTTON_LEFT;
    click.button.clicks = 1;
    click.button.x = selected.x;
    click.button.y = selected.y;
    expect(SDL_PushEvent(&click), "Queue mouse click");
  }
  SDL_Event nudge{};
  nudge.type = SDL_EVENT_KEY_DOWN;
  nudge.key.key = SDLK_RIGHT;
  expect(SDL_PushEvent(&nudge) && post_edit_command("duplicate"), "Queue board key and menu command");
  SDL_Event event{};

  while (SDL_PollEvent(&event))
    dispatch_input(e, event, SDL_KMOD_NONE);
  expect(e.paste && e.paste->fragment.nodes.front().id == first && e.graph().find(first)->x == previous_x + 1,
         "Native edit command overtook pointer selection or swallowed prior board key");
  auto before = e.graph();
  e.move({750, 45});
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.paste && e.graph() == before, "Return placed a circuit under the header");
  auto save = control(e, "save-circuit").center();
  e.move(save);
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.paste && e.graph() == before, "Return placed a circuit under a board control");
  click(e, save);
  expect(!e.paste && e.page == Page::Name && e.graph() == before,
         "Overlay click missed the visible save action");
  e.action("close");
  e.key(SDLK_D, command_key);
  expect(e.paste.has_value(), "Expected a second duplicate preview");
  e.key(SDLK_F, command_key);
  expect(e.searching && !e.paste && e.graph() == before, "Search left duplicate placement armed");
  click(e, {700, 550});
  expect(!e.searching && e.graph() == before, "Leaving search committed the previous preview");
  e.arm(0, false);
  e.key(SDLK_F, command_key);
  expect(e.searching && !e.armed, "Search left a tray part armed");
  e.end_search();
  const auto& in = *e.graph().find(io_node(e.graph(), "a"));
  click(e, e.screen(port(in, Side::Out)));
  expect(e.draft.has_value(), "Expected a wire draft");
  e.key(SDLK_F, command_key);
  expect(e.searching && !e.draft && e.gesture == Gesture::None, "Search left a wire gesture armed");
  e.end_search();
  e.export_busy = true;
  e.mouse = {720, 450};
  auto camera = e.s.camera;
  e.wheel(e.mouse, 2, 3, SDL_KMOD_NONE);
  SDL_Event pinch{};
  pinch.type = SDL_EVENT_PINCH_UPDATE;
  pinch.pinch.scale = 1.5f;
  dispatch_input(e, pinch, SDL_KMOD_NONE);
  expect(camera.x == e.s.camera.x && camera.y == e.s.camera.y && camera.z == e.s.camera.z,
         "File chooser let wheel or pinch move the board");
}
static void check_card_navigation(const std::filesystem::path& directory) {
  Editor e;
  e.directory = directory;
  auto platform = make_platform(e);
  e.platform = platform.get();
  e.s.start(neuron(), e.w, e.h - kHeaderHeight);
  for (const char* name : {"첫째", "둘째", "셋째", "넷째"})
    e.s.library.push_back({name, "1-3", definition(), e.s.next_definition++, 1});
  e.setup_controls(); // Closed dock, normal motion.
  e.key(SDLK_F, command_key);
  e.action("search-change", "둘째");
  e.action("search-finish", "next");
  expect(e.focus == "chip-1", "Immediate search Tab skipped the matching card during opening");
  e.key(SDLK_TAB, SDL_KMOD_NONE);
  e.key(SDLK_TAB, SDL_KMOD_NONE);
  expect(e.focus == "forget-1", "Could not reach the filtered card's delete action");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.page == Page::Delete, "Return did not open the deletion confirmation");
  e.action("delete");
  expect(e.s.library.size() == 3 && e.library_matches().empty(), "Deleted the wrong card");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.page == Page::None && e.searching, "Return after deletion activated the removed card");
  e.action("search-change", "");
  e.end_search();
  e.s.library.push_back({"다섯째", "1-3", definition(), e.s.next_definition++, 1});
  click(e, control(e, "next").center());
  expect(e.library_first == 1, "Next did not show the last page of cards");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.library_first == 1, "Return activated the hidden Next arrow beyond the last page");
  expect(e.focus.empty() && !e.armed, "Clicking the last arrow left a hidden or armed card");
  e.keyboard_focus = true;
  e.focus = "previous";
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.library_first == 0 && e.focus == "chip-0", "Previous did not focus the newly revealed card");
  e.wheel(e.dock_box().center(), 0, -1, SDL_KMOD_NONE);
  expect(e.library_first == 1 && e.focus == "chip-3", "Wheel left focus on the hidden card");
  e.wheel(e.dock_box().center(), 0, 0, SDL_KMOD_NONE);
  expect(e.library_first == 1, "A zero-delta wheel event paged the library");

  e.key(SDLK_F, command_key);
  e.action("search-change", "다섯째");
  e.action("search-finish", "next");
  e.key(SDLK_TAB, SDL_KMOD_NONE);
  expect(e.focus == "edit-3", "Filtered card edit was not reachable");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  e.action("check");
  e.action("save", "수정본");
  expect(!e.definition_edit && e.library_query.empty() && e.library_first == 1 && e.focus == "chip-3",
         "Renamed card was hidden by its old filter or left focus on Edit");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.armed && e.armed->name == "수정본", "Return did not pick up the updated circuit");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);

  e.s.history = History(definition());
  e.selection = {e.graph().nodes.back().id};
  e.s.drawer = false;
  e.setup_controls();
  e.keyboard_focus = true;
  e.focus = "save-circuit";
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  e.action("save", "선택 저장");
  expect(e.focus == "chip-4", "Saved selection left focus on a missing action");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  expect(e.armed && e.armed->name == "선택 저장", "Immediate Return did not pick up the new card");
}
static void compact_library(const std::filesystem::path& shots) {
  Editor e;
  e.w = 1100;
  e.h = 720;
  e.workspace_writable = e.prefs_writable = false;
  e.s.settings.reduced = true;
  for (auto name : {"첫째", "둘째", "셋째", "넷째"})
    e.s.library.push_back({name, "1-3", definition(), e.s.next_definition++, 1});
  for (const auto& puzzle : {neuron(), sort3(), sort2()}) {
    e.s.start(puzzle, e.w, e.h - kHeaderHeight);
    e.s.settings.reduced = false;
    const Uint64 start = SDL_GetTicksNS();
    e.dock_motion.sample(false, true, start);
    e.s.drawer = true;
    for (int ms = 0; ms <= 250; ms += 2) {
      e.setup_controls(start + ms * 1000000);
      const auto shelf = e.dock_box();
      for (const auto& c : e.controls) {
        if (c.id != "search" && c.id != "next" && !c.id.starts_with("chip-")) continue;
        expect(c.box.x >= shelf.x && c.box.x + c.box.w <= shelf.x + shelf.w && c.box.y >= shelf.y &&
                   c.box.y + c.box.h <= e.tray_box().y,
               "An opening shelf exposed a button outside its paper");
      }
    }
    e.s.settings.reduced = true;
    e.inspect();
    auto first = control(e, "case-0");
    auto dock = control(e, "dock");
    auto trace = control(e, "trace");
    expect(trace.center().y == first.center().y && control(e, "check").center().y == first.center().y &&
               trace.x > e.tray_box().x + e.tray_box().w, "Trace left the unboxed inspection row");
    auto part = control(e, puzzle.sorters ? "open-2-2" : "part-0");
    expect(e.dock_box().x + e.dock_box().w < first.x && dock.x + dock.w < first.x,
           "Cases overlap the expanded dock");
    auto last = control(e, "chip-2");
    expect(control(e, "chip-0").x == e.w - last.x - last.w, "Card row margins are asymmetric");
    expect(last.x + last.w < control(e, "next").x, "Card under paging arrow");
    click(e, control(e, "case-1").center());
    expect(e.s.drawer && e.s.sample == 1, "Case click collapsed the dock");
    click(e, dock.center());
    expect(!e.s.drawer && e.s.sample == 1, "Dock click changed the case");
    expect(control(e, "dock") == dock && control(e, "trace") == trace && control(e, "case-0") == first &&
               control(e, puzzle.sorters ? "open-2-2" : "part-0") == part, "Expanding library moved the toolbar");
    click(e, dock.center());
    expect(e.s.drawer, "Stationary second click did not reopen the drawer");
    click(e, trace.center());
    expect(e.playback && e.s.sample == 1, "Drawer swallowed trace button");
    e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
    expect(!e.playback && control(e, "trace") == trace, "Trace did not return to the same location");
  }
  e.s.drawer = true;
  e.setup_controls();
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  shot(e, *draw, shots, "narrow-library");
  const auto card = control(e, "chip-0");
  e.move(card.center());
  auto pencil = control(e, "edit-0"), remove = control(e, "forget-0");
  Box preview{card.center().x - 50, card.y + 12, 100, 42};
  expect(!pencil.overlaps(preview) && !remove.overlaps(preview) && card.has(pencil.center()) &&
             card.has(remove.center()), "Library artwork covers an action or leaves its card");
  e.move(pencil.center());
  e.hover = "edit-0";
  e.hover_start = SDL_GetTicks() - 510;
  shot(e, *draw, shots, "narrow-edit");
  expect(e.hover == "edit-0", "Preview swallowed the edit target");
  e.move(control(e, "case-0").center());
  shot(e, *draw, {}, "hover");
  e.hover_start = SDL_GetTicks() - 510;
  shot(e, *draw, shots, "narrow-case");
  e.move({10, 120});
  e.library_query = "비교 블록 ";
  for (int i = 0; i < 2048; ++i) e.library_query += "한글";
  auto text = draw->fitted_text(e.library_query, Font::Body, 224);
  expect(text.ends_with("…") && text.starts_with("비교 블록") && draw->text_width(text, Font::Body) <= 224,
         "Long search did not fit its box");
  shot(e, *draw, shots, "narrow-query");
  e.s.library.clear();
  e.library_query.clear();
  shot(e, *draw, shots, "empty-library");
  expect(e.library_matches().empty() && control(e, "search").y + 30 < e.h - 127,
         "Empty library left no room for its save hint");
  e.library_query = "검색";
  shot(e, *draw, shots, "empty-search");
}
int main(int argc, char** argv) {
#ifndef _WIN32
  @autoreleasepool
#endif
  {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--shots"))
      return 2;
    auto tmp = test_directory();
    try {
#ifndef _WIN32
      NSApplication* app = NSApplication.sharedApplication;
      if (app.activationPolicy != NSApplicationActivationPolicyProhibited)
        [app setActivationPolicy:NSApplicationActivationPolicyProhibited];
      expect(app.activationPolicy == NSApplicationActivationPolicyProhibited,
             "Unexpected foreground test policy");
#endif
      expect(SDL_Init(SDL_INIT_EVENTS) && TTF_Init(), SDL_GetError());
      check_input_ownership();
      check_card_navigation(tmp / "card-navigation");
      auto out = native_path(argc == 3 ? argv[2] : "");
      if (!out.empty())
        std::filesystem::create_directories(out);
      compact_library(out);
      Editor e;
#ifdef _WIN32
      auto p = make_platform(e);
#else
      NSView* host = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, e.w, e.h)];
      auto p = make_platform(e, host);
#endif
      e.platform = p.get();
      e.directory = tmp;
      e.s.start(sort2(), e.w, e.h - kHeaderHeight);
      e.s.settings.reduced = true;
      auto defs = definition();
      for (const char* name : {"Alpha", "테스트", "Alpha 2", "Alpha 3", "Final"}) {
        auto graph = defs;
        if (std::string(name) != "테스트")
          for (auto& pin : graph.nodes)
            pin.label.reset();
        e.s.library.push_back({name, "1-3", std::move(graph), e.s.next_definition++, 1});
      }
      e.arm(1, true);
      e.place({500, 375});
      e.s.camera = {34, 87, 1.35};
      auto original = e.s.history.now();
      NodeId placed = e.node_id;
      e.selection = {placed};
      auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
      check_sorting_progression(tmp / "sorting", out, *draw);
      e.key(SDLK_F, command_key);
#ifdef _WIN32
      auto key = [&](SDL_Keycode code, SDL_Keymod mods = SDL_KMOD_NONE) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = code;
        event.key.mod = mods;
        expect(p->handle(event, *draw), "Search key reached the board");
      };
      auto search = [&](const char* query) {
        key(SDLK_A, command_key);
        if (*query) {
          SDL_Event input{};
          input.type = SDL_EVENT_TEXT_INPUT;
          input.text.text = query;
          expect(p->handle(input, *draw), "Search input reached the board");
        } else {
          key(SDLK_BACKSPACE);
        }
        p->search_field({30, 30, 244, 30}, e.library_query, false);
        expect(e.searching && e.library_query == query, "Search lost text");
      };
#else
      auto field = (NSTextField*)host.subviews.lastObject;
      expect(e.searching && [field.identifier isEqual:@"library-search"],
             "Command-F didn't open native search");
      expect([host.accessibilityChildren containsObject:field],
             "Search editor missing from accessibility tree on open");
      auto search = [&](const char* utf8) {
        auto query = [NSString stringWithUTF8String:utf8];
        field.stringValue = query;
        [field.delegate
            controlTextDidChange:[NSNotification notificationWithName:NSControlTextDidChangeNotification
                                                               object:field]];
        e.platform->search_field({30, 30, 244, 30}, e.library_query, false);
        expect(field == host.subviews.lastObject && [field.stringValue isEqual:query],
               "Search recreated field or dropped text");
      };
#endif
      search("ALPHA");
      expect(e.library_matches().size() == 3, "Case fold");
      search("기준값");  // 기준값 in NFD
      expect(e.library_matches().size() == 1 && e.library_matches()[0] == 1, "Decomposed Hangul port search");
#ifdef _WIN32
      SDL_Event ime{};
      ime.type = SDL_EVENT_TEXT_EDITING;
      ime.edit.text = "ㄱ";
      p->handle(ime, *draw);
      key(SDLK_RETURN);
      expect(e.searching, "Search consumed composition Return");
      ime.edit.text = "";
      p->handle(ime, *draw);
#else
      auto inputText = [[NSTextView alloc] initWithFrame:NSZeroRect];
      [inputText setMarkedText:@"ㄱ"
                 selectedRange:NSMakeRange(1, 0)
              replacementRange:NSMakeRange(NSNotFound, 0)];
      expect(![field.delegate control:field
                             textView:inputText
                  doCommandBySelector:@selector(insertNewline:)] &&
                 e.searching,
             "Search consumed composition Return");
      [inputText unmarkText];
#endif
      search("");
      e.library_first = 1;
      search("");
      expect(e.library_first == 1, "Scroll lost");
      search("a");
      expect(e.library_first == 0, "Changed query skipped the first matches");
      search("없는 항목");
      expect(e.library_matches().empty(), "Nonmatching query");
      search("기준값");
#ifdef _WIN32
      key(SDLK_RETURN);
#else
      [field.delegate control:field textView:inputText doCommandBySelector:@selector(insertNewline:)];
      expect(!field.superview, "Search field remained visible after commit");
#endif
      expect(!e.searching && e.library_query == "기준값", "Search commit");
      shot(e, *draw, out, "dock-search");
      e.move(control(e, "chip-1").center());
      auto editButton = control(e, "edit-1");
      click(e, editButton.center());
      expect(e.definition_edit && e.page == Page::None, "Pencil didn't open routing surface");
      expect(e.s.history.now() == defs && e.tray_kinds().size() == 5 && !e.s.history.can_undo(),
             "Definition context");
      auto disk = read(e.directory / "campaign.json");
      shot(e, *draw, out, "internal-board");
      e.arm(4, false);
      expect(e.armed && e.place_shortfall().empty(), "Internal edit inherited puzzle stock");
      e.place({700, 310});
      expect(e.s.history.now().operation_count() == 2 && disk == read(e.directory / "campaign.json"),
             "Draft leaked to puzzle file");
      e.action("exit-definition");
      expect(e.page == Page::LeaveDefinition, "Dirty exit lacks confirmation");
      e.action("back");
      expect(e.definition_edit && e.page == Page::None, "Continue editing failed");
      e.action("save-circuit");
      expect(e.composer && e.composer->graph.operation_count() == 2, "Save dialog lost internal edit");
      e.action("close");
      expect(e.definition_edit && e.graph().operation_count() == 2, "Cancel lost internal work");
      e.action("check");
      auto prev = e.directory;
      e.directory = e.directory / "campaign.json" / "not-directory";
      e.action("save", "테스트 v2");
      expect(e.definition_edit && e.page == Page::Rename && e.s.library[1].revision == 1,
             "Failed edit was published");
      e.directory = prev;
      e.action("save", "테스트 v2");
      expect(
          !e.definition_edit && e.page == Page::None && e.graph() == original && e.selection.contains(placed),
          "Original board or selection lost");
      expect(e.s.camera.x == 34 && e.s.camera.y == 87 && e.s.camera.z == 1.35 && e.s.history.can_undo(),
             "View or history lost");
      expect(e.s.library[1].id == 2 && e.s.library[1].revision == 2 &&
                 e.s.library[1].graph.operation_count() == 2 &&
                 e.s.history.now().find(placed)->revision == 1 &&
                 e.s.history.now().find(placed)->circuit->operation_count() == 1,
             "Snapshot isolation failed");
      Session loaded;
      std::string error;
      expect(read_session(e.directory, loaded, false, error) && loaded.library[1].revision == 2 &&
                 loaded.history.now().find(placed)->revision == 1,
             "Persisted wrong workspace");
      e.action("edit-1");
      e.arm(3, false);
      e.place({600, 400});
      e.action("exit-definition");
      e.action("discard-definition");
      expect(!e.definition_edit && e.graph() == original && e.s.library[1].graph.operation_count() == 2,
             "Discard changed a saved definition");
      // Drive real pick-up, reservation and cancellation through the dock card.
      e.s.drawer = true;
      e.s.settings.reduced = true;
      auto pick = control(e, "chip-1").center();
      auto before_pick = e.graph();
      e.down(pick);
      e.move({560, 390});
      expect(e.armed && e.dock_restore && e.graph() == before_pick,
             "Picking up changed stock or lost capture");
      shot(e, *draw, out, "dock-pickup");
      e.up({-5, 45});
      expect(!e.armed && e.s.drawer && e.library_query == "기준값" && e.graph() == before_pick,
             "Outside drop lost filtered drawer");
      e.down(control(e, "chip-1").center());
      e.move({560, 390});
      e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
      expect(!e.armed && e.s.drawer && e.graph() == before_pick, "Escape consumed a chip");
      e.s.settings.reduced = false;
      click(e, control(e, "chip-1").center());
      e.move({560, 390});
      shot(e, *draw, out, "shelf-grip");
      e.key(SDLK_TAB, SDL_KMOD_NONE);
      e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
      expect(
          e.returning && e.returning->shelf && e.s.drawer && e.returning->piece.definition == e.s.library[1].id,
          "Tab moved the origin of the returning chip");
      shot(e, *draw, out, "shelf-return", e.returning->start + 50000000);
      expect(e.returning && e.returning->destination && e.graph() == before_pick && e.library_query == "기준값",
             "Return missed the original filtered card");
      e.s.settings.reduced = true;
      e.down(control(e, "chip-1").center());
      e.move({560, 390});
      e.up({560, 390});
      expect(e.armed && !e.place_shortfall().empty() && e.graph() == before_pick,
             "Unsupported edited definition partially consumed stock");
      e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
      e.action("search");
      e.action("search-change", "");
      e.end_search();
      e.down(control(e, "chip-0").center());
      e.move({560, 390});
      e.up({560, 390});
      expect(!e.armed && !e.s.drawer && e.graph().operation_count() == before_pick.operation_count() + 1,
             "Valid drop did not consume exactly one chip");
      shot(e, *draw, out, "dock-drop");
      e.action("undo");
      expect(e.graph() == before_pick && e.s.history.can_redo(), "Drop undo");
      e.action("redo");
      expect(e.graph().operation_count() == before_pick.operation_count() + 1, "Drop redo");
      e.node_id = placed;
      e.selection = {placed};
      e.s.settings.reduced = false;
      e.s.drawer = false;
      e.setup_controls();
      e.action("save-circuit");
      e.action("save", "새 회로");
      expect(e.library_query.empty() && e.saved_at && e.saved_definition == e.s.library.back().id,
             "New save flight / clear search");
      const auto saved_time = e.saved_at;
      auto frame = [&](Uint64 ms, const char* name) { shot(e, *draw, out, name, saved_time + ms * 1000000); };
      frame(0, "save-start");
      frame(150, "save-mid");
      frame(385, "save-end");
      expect(!e.saved_at && e.dock_motion.fraction == 1, "Flying overlay left the new card hidden");
      e.saved_at = SDL_GetTicksNS();
      e.action("search");
      expect(!e.saved_at && e.s.library.back().name == "새 회로", "Interrupting flight altered save");
      e.end_search();
      DockMotion motion;
      motion.sample(false, false, 1);
      motion.sample(true, false, 2);
      motion.sample(true, false, 100000002);
      float mid = motion.fraction;
      float alpha = motion.opacity;
      motion.sample(false, false, 100000002);
      expect(mid > 0 && mid < 1 && mid == motion.fraction && alpha == motion.opacity && alpha > mid,
             "Reversing drawer jumped");
      motion.sample(false, false, 350000003);
      expect(motion.fraction == 0, "Drawer did not settle");
      motion.sample(true, true, 350000004);
      expect(motion.fraction == 1, "Reduced-motion drawer didn't snap");
      expect(!SDL_WasInit(SDL_INIT_VIDEO), "Test initialized video");
#ifndef _WIN32
      expect(!host.window && !NSRunningApplication.currentApplication.active,
             "Test activated desktop");
#endif
      draw.reset();
      p.reset();
      TTF_Quit();
      SDL_Quit();
      std::filesystem::remove_all(tmp);
      puts("Library: native search, canonical Hangul, internal editing, discard, save failure/retry, "
           "history, revision persistence and dock interruption passed.");
    } catch (const std::exception& ex) {
      fprintf(stderr, "%s (fixture %s)\n", ex.what(), utf8_path(tmp).c_str());
      return 1;
    }
    return 0;
  }
}
