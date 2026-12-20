#import <AppKit/AppKit.h>
#include "editor.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace nnc;
namespace fs = std::filesystem;
namespace {
void require(bool condition, const char* reason) {
  if (!condition) throw std::runtime_error(reason);
}
void complete_maximum(Session& s, int w, int h) {
  s.start(puzzle_for("2-1"), w, h);
  const auto& g = s.history.now();
  auto wire = connect(g, {g.edges[2].to.node, Side::Out, 0}, {g.edges[3].to.node, Side::In, 0});
  require(wire.ok(), "fixture wire");
  s.history.apply(wire);
  s.inspect();
  require(s.passed() && s.open("2-2", 0, OpenMode::Resume, w, h), "open sort after maximum");
}

void player_profile(const fs::path& root) {
  Editor e;
  e.s.start(campaign().front(), e.w, e.h - kHeaderHeight);
  require(e.open_profile().find("save folder") != std::string::npos &&
              !e.workspace_writable && !e.prefs_writable,
          "missing player path was treated as a successful memory-only save");
  e.directory = root;
  require(e.open_profile().empty() && !e.has_session && e.workspace_writable && e.prefs_writable,
          "empty profile did not start at the first lesson");
  const auto campaign_file = root / "campaign.json";
  const auto settings_file = root / "settings.json";
  const auto intact = [](const fs::path& path) {
    std::ifstream file(path);
    std::string line;
    return std::getline(file, line) && line == "{unfinished";
  };
  std::ofstream(campaign_file) << "{unfinished";
  require(e.open_profile().find("campaign.json") != std::string::npos && !e.workspace_writable,
          "unreadable campaign did not block startup");
  e.has_session = true;
  require(!e.save() && intact(campaign_file), "bad campaign overwritten on exit");
  e.directory = campaign_file;
  require(e.open_profile().find("save folder") != std::string::npos && intact(campaign_file),
          "regular file used as profile directory");

  e.directory = root;
  complete_maximum(e.s, e.w, e.h - kHeaderHeight);
  std::string error;
  require(write_session(root, e.s, false, error), "profile fixture");
  std::ofstream(settings_file) << "{unfinished";
  Editor resumed;
  resumed.directory = root;
  resumed.s.settings.reduced = true;
  require(resumed.open_profile().find("settings.json") != std::string::npos &&
              resumed.has_session && resumed.workspace_writable && !resumed.prefs_writable &&
              resumed.s.puzzle.id == "2-2" && resumed.s.cleared("2-1") && resumed.s.settings.reduced,
          "unreadable settings lost progress or system motion preference");
  require(!resumed.save(true) && resumed.save() && intact(settings_file), "bad settings overwritten");
  fs::rename(settings_file, root / "settings-backup");
  require(resumed.open_profile().empty() && resumed.save(true) && intact(root / "settings-backup"),
          "settings remained disabled after recovery");
}

void resume_in_smaller_window(const fs::path& root) {
  std::string error;
  Editor e;
  e.directory = root;
  e.w = 1100;
  e.h = 720;
  auto visible = [&] {
    const auto box = e.circuit_bounds(e.graph());
    return box.x >= 0 && box.y >= kHeaderHeight && box.x + box.w <= e.w && box.y + box.h <= e.h;
  };
  for (const auto& puzzle : campaign()) {
    Session wide;
    wide.start(puzzle, 1440, 900 - kHeaderHeight);
    require(write_session(root, wide, false, error) && e.open_profile().empty(), "restore wide board");
    require(visible() && e.graph() == wide.history.now(), "restored terminal outside smaller window");
    for (const auto& n : e.graph().nodes)
      if (n.kind == Kind::Input || n.kind == Kind::Output)
        require(!e.node_bounds(n).overlaps(e.inspection_box()) && !e.node_bounds(n).overlaps(e.history_box()),
                "terminal behind bottom controls");
  }
  Session slots;
  slots.start(puzzle_for("1-2"), 1440, 900 - kHeaderHeight);
  require(slots.open("1-2", 1, OpenMode::Duplicate, 1440, 900 - kHeaderHeight), "copy wide board");
  slots.camera = {-700, 9, 1.8};
  require(write_session(root, slots, false, error) && e.open_profile().empty() &&
              e.s.camera.x == -700 && e.s.camera.y == 9 && e.s.camera.z == 1.8,
          "lost deliberate close-up on resume");
  e.action("puzzles");
  e.action("slot-1-2-A");
  require(e.s.last_slot("1-2") == 0 && visible(), "inactive slot lost its output on a smaller screen");
  e.action("puzzles");
  e.action("slot-1-2-B");
  require(e.s.camera.x == -700 && e.s.camera.y == 9 && e.s.camera.z == 1.8, "slot switch reset a manual view");
}

void progression(const fs::path& root) {
  Session s;
  s.start(campaign().front(), 1100, 656);
  for (const auto& p : campaign()) {
    if (p.id == s.puzzle.id) continue;
    for (int i = 0; i < kSlots; ++i)
      require(!s.open(p.id, i, OpenMode::Resume, 1100, 656), "a slot bypassed its prerequisite");
  }
  const auto empty = s.history.now();
  s.history.apply(connect(empty, {io_node(empty, "x"), Side::Out, 0},
                                {io_node(empty, "y"), Side::In, 0}));
  s.inspect();
  require(s.passed() && s.cleared("1-1"), "first check did not unlock subtraction");
  require(s.history.undo(), "cannot undo the first wire");
  s.inspect();
  require(!s.passed() && !s.completed("1-1") && s.cleared("1-1"), "a later edit revoked the first pass");
  std::string error;
  Session back;
  require(write_session(root, s, false, error) && read_session(root, back, false, error) &&
              back.cleared("1-1") && !back.passed() &&
              back.open("1-2", 0, OpenMode::Resume, 1100, 656) &&
              !back.open("2-1", 0, OpenMode::Resume, 1100, 656), "reloaded the wrong map");
  complete_maximum(s, 1100, 656);
  s.library.push_back({"미완성", "2-2", s.history.now(), 1, 1});
  for (const auto* id : {"3-1", "2-3"}) {
    s.books["2-2"].cleared = false;
    require(!s.lock_reason(puzzle_for(id), true).empty(), "a library item skipped sorting");
    s.books["2-2"].cleared = true;
    require(!s.lock_reason(puzzle_for(id), false).empty() && !s.open(id, 0, OpenMode::Resume, 1100, 656, 1),
            "missing or invalid comparator unlocked a task");
  }
}

void slots(const fs::path& root) {
  Session s;
  complete_maximum(s, 1440, 812);
  auto g = s.history.now();
  auto add = add_node(g, Kind::Sub, 330, 170);
  s.history.apply(add);
  s.inspect();
  s.camera = {23, 41, .84};
  s.sample = 3;
  s.drawer = true;
  s.guide = false;
  auto visit = [&](std::string id, int i, OpenMode mode = OpenMode::Resume) {
    require(s.open(id, i, mode, 1440, 812), "slot transition");
  };
  visit("2-2", 1, OpenMode::Duplicate);
  require(!s.history.can_undo() && s.current() && s.sample == 3 && s.drawer && !s.guide, "copy lost state");
  s.history.apply(move_node(s.history.now(), add.id, 400, 270));
  s.sample = 2;
  s.drawer = false;
  require(!s.open("2-2", 0, OpenMode::Duplicate, 1440, 812), "copy overwrote A");
  visit("1-3", 2);
  s.history.apply(add_node(s.history.now(), Kind::Relu, 190, 90));
  visit("2-2", 0);
  require(s.history.now() == add.graph && s.history.undo() && s.history.now() == g, "undo A");
  visit("2-2", 1);
  require(s.history.now().find(add.id)->x == 400 && s.history.can_undo() && s.sample == 2 && !s.drawer,
          "A changed B");
  visit("2-2", 0);
  require(s.history.redo() && s.current() && s.camera.x == 23 && s.camera.z == .84, "redo A");
  visit("1-3", 2);
  std::string error;
  require(write_session(root, s, false, error), "campaign write");
  Session back;
  require(read_session(root, back, false, error), "campaign read");
  require(back.puzzle.id == "1-3" && back.last_slot("1-3") == 2 && back.history.now() == s.history.now() &&
              !back.history.can_undo() && back.last_slot("2-2") == 0,
          "wrong restored board");
  auto* a = back.workspace("2-2", 0);
  auto* b = back.workspace("2-2", 1);
  require(a && b && a->current() && b->current() && !b->history.can_undo() && !a->history.can_undo() &&
              a->sample == 3 && b->sample == 2 && a->drawer && !b->drawer && !a->guide &&
              back.empty_slot("2-2") == 2 && !back.workspace("2-2", 2),
          "bad inactive slots");
  require(back.open("2-2", 1, OpenMode::Resume, 1440, 812) && back.open("2-2", 1, OpenMode::Restart, 1440, 812) &&
              !back.current() && back.history.now() == g && back.workspace("2-2", 0)->current(),
          "restart leaked");
  require(back.open("2-2", 2, OpenMode::Duplicate, 1440, 812) && back.empty_slot("2-2") < 0 &&
              !back.open("2-2", 3, OpenMode::Resume, 1440, 812),
          "fourth slot");

  Editor e;
  e.directory = root;
  e.s = s;
  e.s.history.apply(add_node(e.graph(), Kind::MulConst, 240, 100));
  // A file cannot be used as a save directory. The pending edit must survive a retry.
  e.directory /= "campaign.json";
  e.action("puzzles");
  e.action("slot-2-2-A");
  require(e.page == Page::Puzzles && e.s.puzzle.id == "1-3" && e.graph().operation_count() == 2,
          "failed write lost active edit");
  require(read_session(root, back, false, error) && back.history.now() == s.history.now() &&
              back.workspace("2-2", 1)->history.now() == s.workspace("2-2", 1)->history.now(),
          "disk changed after failure");
  e.directory = root;
  e.action("slot-2-2-A");
  require(e.page == Page::None && e.graph() == add.graph &&
              e.s.workspace("1-3", 2)->history.now().operation_count() == 2,
          "retry failed");

  e.directory /= "campaign.json";
  e.open_intro(Intro::Map);
  const auto clicked = SDL_GetTicks();
  e.action("open-1-3");
  require(e.intro && e.intro->view == Intro::Map && e.s.puzzle.id == "2-2" && e.graph() == add.graph &&
              e.notice.find("save") != std::string::npos && e.notice.find("permissions") != std::string::npos &&
              e.notice.find(root.string()) == std::string::npos && e.notice_end >= clicked + 5000,
          "failed map save lost the board or hid the recovery instructions");
  e.directory = root;
  e.action("open-1-3");
  require(!e.intro && e.notice.empty() && e.s.puzzle.id == "1-3" && e.graph().operation_count() == 2,
          "retry from map did not resume the saved edit");
}

void reroute_subtraction() {
  Editor e;
  e.workspace_writable = false;
  e.s.start(puzzle_for("2-1"), e.w, e.h - kHeaderHeight);
  auto graph = e.graph();
  auto& a = graph.edges[0];
  auto& b = graph.edges[1];
  a.bends = {{120, 180, true}, {150, 205}};
  b.bends = {{210, 375}};
  b.axis = true;
  e.s.history = History(graph);
  e.draft = Draft{a.from};
  require(e.wire_rejection(b.to), "new wire overwrote occupied input");
  e.draft = Draft{a};
  require(e.wire_rejection(graph.edges[3].to), "accepted swap with a different gate");
  require(e.finish_wire(b.to), "cannot reroute subtractor");
  std::swap(a.to, b.to);
  require(e.graph() == graph, "swapping changed routes or edge identities");
  // Carry the symmetric a + ReLU(b − a) solution into sorting.
  graph.edges[3].from = a.from;
  auto relu = graph.edges[2].to.node, add = graph.edges[3].to.node;
  auto wire = connect(graph, {relu, Side::Out, 0}, {add, Side::In, 0});
  require(wire.ok(), "symmetric maximum");
  e.s.history = History(wire.graph);
  e.s.inspect();
  require(e.s.passed() && e.s.open("2-2", 0, OpenMode::Extend, e.w, e.h - kHeaderHeight) && e.comparison_case() == 1,
          "symmetric maximum lost the comparison");
  auto changed = e.graph();
  changed.edges[3].from = b.from;
  e.s.history = History(changed);
  require(e.comparison_case() == -1 && sorter_start(e.graph()) < 0, "unrelated wiring claimed the maximum hint");
}

void sorter_handoff(const fs::path& dir) {
  for (int start : {0, 1}) {
    for (int input = 0; input < 6; ++input) {
      Editor e;
      e.directory = dir;
      e.workspace_writable = true;
      e.s.start(puzzle_for("2-1"), e.w, e.h - kHeaderHeight);
      auto g = e.graph();
      g.edges[0].bends = {{146, 191}};
      if (start) {
        std::swap(g.edges[0].to, g.edges[1].to);
        g.edges[3].from = g.edges[0].from;
        g.edges[3].to.index = 0;
      }
      auto wire = connect(g, {g.edges[2].to.node, Side::Out, 0}, {g.edges[3].to.node, Side::In, start});
      require(wire.ok(), "invalid maximum");
      e.s.history = History(wire.graph);
      e.s.sample = input;
      e.s.inspect();
      require(e.s.passed(), "maximum did not pass");
      e.switch_workspace("2-2", 0, OpenMode::Extend);
      const auto* source = e.s.workspace("2-1", 0);
      const bool turn = input < 2 && input != start;
      require(e.intro && e.intro->sort_start == start && e.intro->sample == (turn ? start : input) &&
                  (e.intro->swap_ms > e.intro->turn_ms()) == turn && e.s.sample == input &&
                  e.graph().edges == wire.graph.edges && source && source->passed() && source->sample == input,
              "changed the maximum, its orientation or an unpaired example");
      if (turn) {
        // Interrupt the held zero. Both controls should count from the visible pair.
        auto original = *e.intro;
        e.action("intro-swap");
        require(e.intro->sample == input + 1, "Next counted from the invisible pair");
        e.intro = original;
        e.action("intro-prev");
        require(e.intro->sample == (input + 5) % 6, "Previous counted from the invisible pair");
        e.intro = original;
      }
      e.action("intro-go");
      e.finish_board_entry();
      require(!e.intro && !e.board_entry && e.s.sample == input && !e.s.first_example && !e.s.checked &&
                  e.graph().edges == wire.graph.edges && !e.graph().edge_into({io_node(e.graph(), "lo"), Side::In, 0}),
              "early entry changed the input or filled in the answer");
      if (turn) {
        e.s.start(puzzle_for("2-1"), e.w, e.h - kHeaderHeight);
        e.s.history = History(wire.graph);
        e.s.sample = input;
        e.s.inspect();
        e.s.settings.reduced = true;
        e.switch_workspace("2-2", 0, OpenMode::Extend);
        require(e.intro && e.intro->sample == input && !e.intro->swap_ms, "reduced motion changed the input");
        e.action("intro-go");
        require(!e.board_entry && e.s.sample == input, "reduced motion flew to a different pair");
      }
    }
  }
}

void rewire_addition() {
  Editor e;
  e.workspace_writable = false;
  e.s.start(puzzle_for("2-1"), e.w, e.h - kHeaderHeight);
  const auto seed = e.graph();
  const auto add = seed.edges[3].to.node;
  const PortRef relu{seed.edges[2].to.node, Side::Out, 0};
  for (int slot : {0, 1}) {
    auto full = connect(seed, relu, {add, Side::In, 0});
    require(full.ok(), "Maximum needs the ReLU output");
    const auto expected = seed.edges[slot].from;
    full.graph.edges[slot].from = seed.edges[1 - slot].from;
    e.s.history = History(full.graph);
    e.s.inspect();
    const auto fix = e.tutorial_cue(evaluate(e.graph(), e.s.puzzle.cases[e.s.sample].inputs));
    require(!e.s.passed() && fix.change && fix.from && fix.from->id == expected.node &&
                fix.change->to == seed.edges[slot].to, "The duplicated input should be repaired at Subtract");
    e.start_wire(fix.change->to);
    require(e.finish_wire(expected) && check(e.graph(), e.s.puzzle).pass &&
                e.s.history.undo() && e.graph() == full.graph, "Duplicate repair did not undo in one step");
  }
  // Either operand can carry the base. Neither order should need a deletion.
  for (int slot : {0, 1})
    for (auto from : {seed.edges[0].from, seed.edges[1].from, seed.edges[2].from}) {
      auto g = seed;
      g.edges[3].to.index = 1 - slot;
      auto wrong = connect(g, from, {add, Side::In, slot});
      require(wrong.ok(), "bad alternate adder fixture");
      e.s.history = History(wrong.graph);
      e.s.inspect();
      const auto fix = e.tutorial_cue(evaluate(e.graph(), e.s.puzzle.cases[e.s.sample].inputs));
      require(!e.s.passed() && fix.change && fix.from && fix.from->id == relu.node,
              "Missed a correction with a valid base operand");
      e.start_wire(fix.change->to);
      require(e.draft->suggested_source == relu && e.finish_wire(relu) &&
                  check(e.graph(), e.s.puzzle).pass && e.s.history.undo() && e.graph() == wrong.graph,
              "Rewiring the marked square did not solve and undo in one gesture");
    }
}

// Hold the rest of a real solution fixed. Try either signal in either socket,
// before and after wiring the output, then follow the game's actual hints.
void difference_hints(const Editor& solved, NodeId sub, const char* result, bool keyboard) {
  const auto& original = solved.graph();
  const PortRef inputs[] = {original.edge_into({sub, Side::In, 0})->from, original.edge_into({sub, Side::In, 1})->from};
  const PortRef end{io_node(original, result), Side::In, 0};
  Graph base = original;
  std::erase_if(base.edges, [=](const Edge& edge) { return edge.from.node == sub || edge.to.node == sub; });
  for (bool output_first : {false, true})
    for (int source : {0, 1})
      for (int socket : {0, 1}) {
        Editor e;
        e.workspace_writable = false;
        e.w = solved.w;
        e.h = solved.h;
        e.s.start(solved.s.puzzle, e.w, e.h - kHeaderHeight);
        e.s.camera = solved.s.camera;
        if (keyboard && e.s.puzzle.id == "3-1") e.s.sample = 3;  // Both sorter pins read 1.
        e.s.history = History(base);
        auto hint = [&] {
          e.showing_hint = true;
          return e.tutorial_cue(evaluate(e.graph(), e.s.puzzle.cases[e.s.sample].inputs));
        };
        auto attach = [&](PortRef from, PortRef to) {
          e.draft = Draft{from};
          require(e.finish_wire(to), "invalid connection in hint route");
        };
        if (output_first) attach({sub, Side::Out, 0}, end);
        e.start_wire({sub, Side::In, socket});
        const auto reverse = hint();
        require(reverse.from && PortRef{reverse.from->id, Side::Out, reverse.output} == inputs[socket] &&
                    reverse.to && reverse.to->id == sub && reverse.input == socket,
                "square-first hint pointed to the other operand");
        e.cancel();
        if (keyboard) {
          e.focus = "board";
          e.keyboard_focus = true;
          e.board_node = sub;
          e.board_slot = socket;
          require(e.board_key(SDLK_RETURN, SDL_KMOD_NONE) && e.board_pin() == inputs[socket],
                  "Hint and keyboard disagree on the square's source");
          require(e.board_key(SDLK_ESCAPE, SDL_KMOD_NONE) && !e.draft && e.board_pin() == PortRef{sub, Side::In, socket},
                  "Cancelling a hint changed the selected operand");
        }
        attach(inputs[source], {sub, Side::In, socket});
        if (source != socket) {
          auto cue = hint();
          require(cue.change && cue.change->from == inputs[source] && cue.change->to.index == socket &&
                      cue.to && cue.to->id == sub && cue.input == source, "hint repeated the first signal");
          if (keyboard) {
            e.focus = "board";
            e.keyboard_focus = true;
            e.board_node = sub;
            e.board_slot = socket;
            require(e.board_key(SDLK_RETURN, SDL_KMOD_NONE) && e.draft &&
                        e.board_pin() == PortRef{sub, Side::In, source} && e.board_key(SDLK_RETURN, SDL_KMOD_NONE),
                    "Enter missed the other subtraction socket");
          } else {
            auto at = [&](int i) { return e.screen(port(*e.graph().find(sub), Side::In, i)); };
            e.down(at(socket));
            e.move(at(source));
            e.up(at(source));
          }
          require(!e.draft && !e.graph().edge_into({sub, Side::In, socket}), "hint could not move first lead");
        }
        auto next = hint();
        require(!next.change && next.from && next.to && next.to->id == sub && next.input == 1 - source &&
                    PortRef{next.from->id, Side::Out, next.output} == inputs[1 - source], "lost empty input");
        attach({next.from->id, Side::Out, next.output}, {sub, Side::In, next.input});
        if (!output_first) {
          auto out = hint();
          require(out.from && out.from->id == sub && out.to && out.to->id == end.node, "lost output after inputs");
          attach({sub, Side::Out, out.output}, end);
        }
        require(hint().control == "check" && check(e.graph(), e.s.puzzle).pass, "following the hint failed");
        if (output_first) {
          require(e.s.history.undo(), "cannot revisit the partial subtraction");
          attach(inputs[source], {sub, Side::In, 1 - source});
          e.s.inspect();
          const auto duplicate = hint();
          require(!e.s.passed() && duplicate.change && duplicate.from && !duplicate.to &&
                      duplicate.change->to.index == 1 - source &&
                      PortRef{duplicate.from->id, Side::Out, duplicate.output} == inputs[1 - source],
                  "duplicate hint did not identify the missing source");
          const auto original_id = duplicate.change->id;
          if (keyboard) {
            e.focus = "board";
            e.keyboard_focus = true;
            e.board_node = sub;
            e.board_slot = 1 - source;
            require(e.board_key(SDLK_RETURN, SDL_KMOD_NONE) && e.board_pin() == inputs[1 - source] &&
                        e.board_key(SDLK_RETURN, SDL_KMOD_NONE), "keyboard source repair missed the other circle");
          } else {
            e.down(e.screen(port(*e.graph().find(sub), Side::In, 1 - source)));
            e.up(e.screen(port(*duplicate.from, Side::Out, duplicate.output)));
          }
          require(!e.draft && e.graph().edge_into({sub, Side::In, 1 - source})->id == original_id &&
                      check(e.graph(), e.s.puzzle).pass, "source repair lost its wire or connected the wrong pin");
        }
      }
}

void journey(const fs::path& dir, const fs::path& shots, bool keyboard, Language language) {
  Editor e;
  e.directory = dir;
  require(e.s.settings.language == Language::English, "new players must start in English");
  e.action("settings");
  e.action("language", localized(language, "en", "ko"));
  e.action("back");
  require(e.s.settings.language == language, "settings did not apply language");
  e.w = keyboard ? 1440 : 1100;
  e.h = keyboard ? 900 : 720;
  e.s.start(campaign().front(), e.w, e.h - kHeaderHeight);
  require(e.s.puzzle.id == "1-1" && e.s.guide && !e.s.tutorial_complete(), "first launch");
  e.s.settings.reduced = !keyboard;
  std::unique_ptr<Draw> draw(Draw::offscreen(e.w, e.h, 2));
  auto pointer = [&](SDL_EventType type, Pt pos, int clicks = 1) {
    SDL_Event ev{};
    ev.type = type;
    ev.common.timestamp = SDL_GetTicksNS();
    if (type == SDL_EVENT_MOUSE_MOTION) {
      ev.motion.x = pos.x;
      ev.motion.y = pos.y;
    } else {
      ev.button.button = SDL_BUTTON_LEFT;
      ev.button.clicks = clicks;
      ev.button.x = pos.x;
      ev.button.y = pos.y;
    }
    require(dispatch_input(e, ev, SDL_KMOD_NONE), "pointer quit");
  };
  auto drag = [&](Pt from, Pt to) {
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, from);
    pointer(SDL_EVENT_MOUSE_MOTION, to);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, to);
  };
  auto click = [&](Pt p, int clicks = 1) {
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, p, clicks);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, p, clicks);
  };
  auto key = [&](SDL_Keycode k, SDL_Keymod mods = SDL_KMOD_NONE) {
    SDL_Event ev{};
    ev.type = SDL_EVENT_KEY_DOWN;
    ev.key.timestamp = SDL_GetTicksNS();
    ev.key.key = k;
    ev.key.mod = mods;
    require(dispatch_input(e, ev, mods), "key quit");
  };
  auto control_box = [&](const std::string& name) {
    e.setup_controls();
    for (auto& c : e.controls)
      if (c.id == name && c.enabled) return c.box;
    throw std::runtime_error("Missing " + name + " in " + e.s.puzzle.id);
  };
  auto ctrl = [&](const std::string& name) { return control_box(name).center(); };
  auto press = [&](std::string name) {
    auto p = ctrl(name);
    if (!keyboard) {
      click(p);
      return;
    }
    for (size_t i = 0; i <= e.controls.size() + 1 && e.focus != name; ++i) key(SDLK_TAB);
    require(e.focus == name, "missing keyboard target");
    key(SDLK_RETURN);
  };
  auto frame = [&](std::string name, Uint64 at = 0) {
    @autoreleasepool {
      require(draw->acquire(), "no draw");
      e.render(*draw, at ? at : SDL_GetTicksNS());
      for (const auto& c : e.controls) {
        if (c.id == "guide-close" || !c.id.starts_with("guide-")) continue;
        const int icon = c.id == "guide-open" ? 24 : 0;
        const auto face = c.id == "guide-compare" ? Font::Mono : Font::Body;
        require(draw->text_width(c.label, face) + icon + 12 <= c.box.w, "crowded guide label");
      }
      if (!shots.empty()) {
        auto file = shots / ((keyboard ? "keys-" : "") + name + ".png");
        draw->capture_board(file.string(), 0, 0, e.w, e.h);
      }
      draw->present({});
      if (!shots.empty()) require(draw->capture_written(), "frame missing");
    }
  };
  auto place = [&](std::string control, Pt pos, SDL_Keycode shortcut, int dx, int dy) {
    auto id = e.graph().next_node;
    if (keyboard) {
      key(shortcut);
      for (int i = 0; i < std::abs(dx); ++i) key(dx < 0 ? SDLK_LEFT : SDLK_RIGHT, SDL_KMOD_SHIFT);
      for (int i = 0; i < std::abs(dy); ++i) key(dy < 0 ? SDLK_UP : SDLK_DOWN, SDL_KMOD_SHIFT);
      key(SDLK_RETURN);
    } else
      drag(ctrl(control), pos);
    if (!e.graph().find(id)) throw std::runtime_error("placement " + control + " " + e.notice);
    return id;
  };
  auto pin = [&](PortRef port) {
    for (size_t i = 0; i <= e.graph().nodes.size() && e.board_node != port.node; ++i) key(SDLK_RIGHT);
    for (int i = 0; i < 6 && e.board_pin() != port; ++i) key(SDLK_DOWN);
    require(e.board_pin() == port, "unreachable keyboard pin");
    key(SDLK_RETURN);
  };
  auto wire = [&](NodeId a, NodeId b, int input = 0, int output = 0) {
    if (keyboard) {
      key(SDLK_W);
      pin({a, Side::Out, output});
      pin({b, Side::In, input});
    } else
      drag(e.screen(port(*e.graph().find(a), Side::Out, output)),
           e.screen(port(*e.graph().find(b), Side::In, input)));
    auto edge = e.graph().edge_into({b, Side::In, input});
    if (!edge || edge->from != PortRef{a, Side::Out, output})
      throw std::runtime_error("wire " + std::to_string(a) + " to " + std::to_string(b) + " " + e.notice);
  };
  auto check = [&](int passed) {
    e.setup_controls();
    const auto before = e.controls;
    if (keyboard) key(SDLK_SPACE);
    else
      press("check");
    require(e.s.current() && e.s.verdict->passed == passed && e.s.verdict->limit_errors.empty(), "bad check");
    if (!e.s.passed()) return;
    e.setup_controls();
    for (const auto& button : before) {
      if (!button.id.starts_with("guide-") && button.id != "check" && !button.id.starts_with("case-")) continue;
      require(std::any_of(e.controls.begin(), e.controls.end(), [&](const Control& c) {
                return c.id == button.id && c.box == button.box;
              }), "Completing a circuit moved a control");
    }
  };
  auto io = [&](std::string name) { return io_node(e.graph(), name); };
  auto gate = [&](Kind k) {
    for (auto& n : e.graph().nodes)
      if (n.kind == k) return n.id;
    throw std::runtime_error("missing gate");
  };
  auto undo = [&] { key(SDLK_Z, SDL_KMOD_GUI); };
  auto has = [&](const std::string& name) {
    e.setup_controls();
    return std::any_of(e.controls.begin(), e.controls.end(), [&](const auto& c) { return c.id == name; });
  };
  auto socket = [&](NodeId n, int i) { return e.screen(port(*e.graph().find(n), Side::In, i)); };
  auto next_step = [&] { return e.tutorial_cue(evaluate(e.graph(), e.s.puzzle.cases[e.s.sample].inputs)); };
  auto ungraded = [&] {
    e.setup_controls();
    require(!e.showing_result(), "An edit borrowed the last inspection");
    for (const auto& c : e.controls) {
      require(c.id != "trace" && c.id != "next-puzzle", "A stale result was actionable");
      if (c.id.starts_with("case-"))
        require(c.label.find(e.s.text("Not checked", "미검사")) != std::string::npos &&
                    c.label.find('\n') == std::string::npos, "A case advertised a previous result");
      if (c.id == "check") require(c.enabled == !e.draft, "Check can run before release");
    }
  };
  e.has_session = false;
  e.open_intro(Intro::Lobby);
  frame("00-lobby");
  require(!has("check") && !has("part-0"), "board actions leaked to lobby");
  key(SDLK_W);
  key(SDLK_1);
  require(e.intro && !e.draft && !e.armed && e.graph().edges.empty(), "shortcut escaped the lobby");
  frame("00-cover", e.intro->started + 2400000000);
  press("intro-go");
  require(e.intro && e.intro->view == Intro::Map && e.focus == "open-1-1" && !has("intro-dot-0"),
          "the first action must open the map, not XOR");
  frame("00-motion", e.intro->started + 360000000);
  frame("00-map", e.intro->started + 2300000000);
  for (const auto& c : e.controls)
    if (c.id.starts_with("open-"))
      require(c.enabled == (c.id == "open-1-1"), "map unlocked the wrong first task");
  const auto locked = e.controls[1];
  require(!e.intro_hot(e.controls[5]), "the start button hovered an exercise on the next page");
  if (!keyboard) {
    click(e.mouse, 2);
    require(e.intro && e.intro->view == Intro::Map && !e.has_session, "double click skipped the map");
  }
  for (size_t i = 0; i < e.controls.size(); ++i) {
    const auto& box = e.controls[i].box;
    require(box.x >= 0 && box.y >= 0 && box.x + box.w <= e.w && box.y + box.h <= e.h,
            "map control outside the page");
    for (size_t j = i + 1; j < e.controls.size(); ++j)
      require(!box.overlaps(e.controls[j].box), "overlapping map targets");
    if (i > 0 && i < 5)
      require(e.controls[i-1].box.center().x < box.center().x &&
                  e.controls[i-1].box.center().y == box.center().y, "out-of-order tutorial");
  }
  require(e.controls[5].box.y > e.controls[2].box.y && e.controls[6].box.y > e.controls[3].box.y,
          "practice tasks are not below the lessons");
  pointer(SDL_EVENT_MOUSE_MOTION, e.controls[0].box.center());
  require(e.pointing_at_control(), "an open map task was not clickable by its illustration");
  pointer(SDL_EVENT_MOUSE_MOTION, locked.box.center());
  require(e.intro_hot(locked) && !e.pointing_at_control(), "the map gave a locked task a hand cursor");
  frame("00-cross", e.intro->started + 2500000000);
  frame("00-locked", e.intro->started + 2800000000);
  click(locked.box.center());
  require(e.intro->lock == locked.id && e.intro->lock_since < 0, "a deliberate click hid a lock's hint");
  e.action("accessible", locked.id);
  e.action(locked.id);
  require(e.intro && e.intro->view == Intro::Map && e.s.books.empty(), "locked stage was actionable");
  key(SDLK_TAB);
  require(e.focus == "intro-back", "Tab reached a locked stage");
  key(SDLK_ESCAPE);
  require(e.intro && e.intro->view == Intro::Lobby && !e.has_session, "cancel started a save");
  press("intro-go");
  press("open-1-1");
  require(!e.has_session && e.graph().edges.empty(), "first preview created a save");
  press("lobby");
  require(e.intro && e.intro->view == Intro::Lobby && !e.has_session && !has("map") &&
              !fs::exists(dir / "campaign.json"), "leaving the first example created a phantom draft");
  press("intro-go");
  press("open-1-1");
  auto advance = [&](std::string next) {
    const auto previous = e.s.puzzle.id;
    press("next-puzzle");
    const auto id = "open-" + next;
    require(e.intro && e.intro->view == Intro::Map && e.intro->from_board && e.focus == id &&
                e.s.puzzle.id == previous && e.s.cleared(previous), "incorrect map target");
    if (keyboard) frame("return-" + next, e.intro->started + 80000000);
    frame("unlock-" + next, e.intro->started + 380000000);
    frame("map-" + next, e.intro->started + 1500000000);
    if (next == "1-2") {
      require(!control_box("intro-back").overlaps(control_box("lobby")), "Back and Main menu overlap");
      press("lobby");
      require(e.intro && e.intro->view == Intro::Lobby && !e.intro->from_board && e.s.passed(),
              "leaving the map flashed the board or lost the solved draft");
      press("intro-go");
      require(!e.intro && e.s.puzzle.id == previous && e.s.passed(), "resume skipped the solved draft");
      press("next-puzzle");
      require(e.intro && e.intro->view == Intro::Map && e.focus == id, "lost the newly opened stage");
    }
    for (const auto& c : e.controls) {
      if (!c.id.starts_with("open-")) continue;
      auto name = c.id.substr(5);
      const bool unlocked = e.s.cleared(name) || name == next ||
          (name == "1-3" && e.s.cleared("2-1")) || (name == "2-3" && next == "3-1");
      require(c.enabled == unlocked, "unexpected open or locked branch");
    }
    if (keyboard && next == "3-1") {
      key(SDLK_LEFT);
      require(e.focus == "open-2-2", "left did not return to sorting");
      key(SDLK_DOWN);
      require(e.focus == "open-2-3", "no path to three-sort");
      frame("practice-focus", e.intro->started + 1800000000);
      key(SDLK_LEFT);
      require(e.focus == "open-1-3", "no path across the optional row");
      key(SDLK_UP);
      require(e.focus == "open-2-1", "branch did not lead back to maximum");
      key(SDLK_RIGHT);
      key(SDLK_RIGHT);
      require(e.focus == id, "cannot return to the suggested stage");
    }
    const auto suggestion = e.intro->suggested;
    const auto resume = e.intro->resume;
    press(id);
    if (keyboard && e.intro && !e.intro->departing.empty())
      require(e.intro->suggested == suggestion && e.intro->resume == resume, "map label changed during exit");
  };
  auto experiment = [&] {
    const auto id = e.s.puzzle.id;
    const bool is_xor = id == "3-1";
    require(e.intro && e.intro->view == (is_xor ? Intro::Xor : Intro::Example) && !has("check") &&
                e.intro->first_visit, "missing first visit preview");
    const auto original = e.graph();
    const auto sample = e.s.sample;
    const auto start = e.intro->sample;
    auto resume_example = [&] {
      Editor resumed;
      std::string error;
      require(read_session(dir, resumed.s, false, error) && resumed.s.puzzle.id == id &&
                  resumed.s.first_example == e.intro->sample && resumed.s.sample == sample,
              "autosave lost the unfinished example or changed the board");
      resumed.s.settings = e.s.settings;
      resumed.directory = dir / "interrupted";
      resumed.open_intro(Intro::Lobby);
      if (!keyboard && e.s.puzzle.in_tutorial()) {
        resumed.action("map");
        require(resumed.intro->resume && resumed.intro->suggested == id, "map lost the pending example");
        resumed.action("open-" + id);
      } else resumed.action("intro-go");
      require(resumed.intro && resumed.intro->first_visit && resumed.intro->view == e.intro->view &&
                  resumed.intro->sample == e.intro->sample, "resume skipped or reset the example");
      if (resumed.intro->revealing) resumed.action("intro-go");
      resumed.action("intro-go");
      Session entered;
      require(!resumed.intro && read_session(resumed.directory, entered, false, error) &&
                  !entered.first_example && entered.sample == e.intro->sample &&
                  encode_selection(entered.history.now(), "") == encode_selection(original, ""),
              "entering the board kept a stale preview or lost its selected input");
    };
    if (id == "2-2") resume_example();
    frame("begin-" + id, e.intro->started);
    if (e.intro->from_board || id == "1-1") {
      require(e.intro->departing.empty() != keyboard, "paper transition ignored motion setting");
      if (id == "1-1") {
        require(e.lifting_input() == keyboard, "the first input did not follow the motion setting");
        frame("lead-" + id, e.intro->started + 116000000);
      }
      frame("sheet-" + id, e.intro->started + 198000000);
    }
    if (is_xor) {
      require(e.intro->revealing == keyboard && !has("intro-swap"), "XOR motion ignored preferences");
      frame("logo-" + id, e.intro->started + 770000000);
    }
    frame("motion-" + id, e.intro->started + 1120000000);
    frame("example-" + id, e.intro->started + 3600000000);
    require(has("intro-replay") == !e.s.settings.reduced, "replay availability ignored motion setting");
    if (keyboard) {
      press("intro-replay");
      require(e.intro->sample == start && e.intro->arrived == 0 && e.intro->revealing == is_xor &&
                  e.s.sample == sample && e.graph() == original, "example replay changed the selected input or circuit");
      frame("replay-" + id, e.intro->started + 3600000000);
    }
    require(!e.intro->revealing && !e.lifting_input(), "animation did not finish");
    press(is_xor ? "intro-dot-3" : "intro-swap");
    require(e.intro->sample != start && e.graph() == original && e.s.sample == sample,
            "example altered the workspace");
    resume_example();
    if (is_xor) require(start == 1 && e.intro->sample == 3, "XOR should change one bit");
    if (id == "1-2" || id == "2-2") {
      require((e.intro->swap_ms > 0) == keyboard, "input exchange ignored motion preference");
      frame("turn-" + id, e.intro->started + 185000000);
    }
    frame("swap-" + id, e.intro->started + 3600000000);
    if (is_xor || keyboard) key(is_xor ? SDLK_UP : SDLK_LEFT);
    else press("intro-prev");
    require(e.intro->sample == start, "example was not reversible");
    std::set<int> seen;
    for (size_t i = 0; i < e.s.puzzle.cases.size(); ++i) {
      seen.insert(e.intro->sample);
      key(is_xor && i % 2 ? SDLK_DOWN : SDLK_RIGHT);
    }
    require(seen.size() == e.s.puzzle.cases.size() && e.intro->sample == start, "skipped example cases");
    press("intro-go");
    require(e.has_session && !e.intro && e.graph() == original && e.s.sample == start, "example exit");
    require(bool(e.board_entry) == keyboard, "input motion ignored preference");
    if (e.board_entry) {
      const auto begin = e.board_entry->started;
      require(e.board_entry->sample == start && (e.board_entry->view == Intro::Xor) == is_xor,
              "leaving inputs do not match the selected example");
      if (e.returning) require(e.returning->start == e.guide_started, "sorter left before operands arrived");
      frame("depart-" + id, begin + 58000000);
      frame("carry-" + id, begin + (e.guide_started - begin) / 2);
      if (e.cascade) require(e.sounded_layer == -1, "the signal sounded before the input landed");
      frame("ready-" + id, e.guide_started + 110000000);
      if (e.cascade) require(e.sounded_layer == 0, "the first layer did not start after landing");
      require(!e.board_entry && e.graph() == original && e.s.sample == start, "input landing changed the task");
    }
  };
  experiment();
  press("guide-example");
  require(e.intro && e.intro->view == Intro::Example, "example is unavailable for replay");
  key(SDLK_ESCAPE);
  require(!e.intro && e.graph().edges.empty(), "Escape did not return immediately");
  frame("01-start");
  require(!has("guide-compare"), "comparison before the signal arrives");
  const auto example = control_box("guide-example"), hint = control_box("guide-hint");
  const auto slots = control_box("puzzles");
  require(slots.center().y == kHeaderCenter && example.center().y == slots.center().y &&
              hint.center().y == slots.center().y, "tools and slot need a shared baseline");
  if (!keyboard) {
    Graph clean = e.graph();
    const Pt help = hint.center();
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, help);
    require(!e.showing_hint, "Hint toggled before release");
    pointer(SDL_EVENT_MOUSE_MOTION, {help.x, 104});
    pointer(SDL_EVENT_MOUSE_MOTION, help);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, help);
    require(e.showing_hint && control_box("guide-hint") == hint, "Returning to hint failed");
    frame("01-hint");
    key(SDLK_ESCAPE);
    require(!e.showing_hint && e.page == Page::None, "Escape opened settings under a hint");
    click(help);
    click(help);
    require(!e.showing_hint, "Quick hint click was ignored");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, help);
    key(SDLK_ESCAPE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, help);
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, example.center());
    SDL_Event lost{};
    lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    dispatch_input(e, lost, SDL_KMOD_NONE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, example.center());
    require(!e.showing_hint && !e.intro && e.page == Page::None && e.graph() == clean,
            "Cancelled help press outlived Escape or focus loss");
    const Pt start = e.screen(anchor(*clean.find(io("x")))), end = e.screen(anchor(*clean.find(io("y"))));
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, start);
    pointer(SDL_EVENT_MOUSE_MOTION, end);
    frame("01-snap");
    require(e.snap_target == PortRef{io("y"), Side::In, 0}, "first wire missed the highlighted square");
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, end);
    require(e.graph().edges.size() == 1 && e.graph().nodes == clean.nodes, "large first drag missed the pins");
    undo();
    require(e.graph() == clean, "first connection did not undo cleanly");
    frame("01-recover");
    const PortRef src{io("x"), Side::Out, 0}, dst{io("y"), Side::In, 0};
    pointer(SDL_EVENT_MOUSE_MOTION, end);
    frame("01-other-end");
    require(e.pointing_at_control(), "result did not offer a grip");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, end);
    pointer(SDL_EVENT_MOUSE_MOTION, {e.w / 2.f, start.y - 48});
    frame("01-backwards");
    require(e.draft && e.draft->fixed == dst && !e.snap_target && !e.pointing_at_control(),
            "result field missed its square or kept the pointing hand after pickup");
    pointer(SDL_EVENT_MOUSE_MOTION, start);
    frame("01-ready");
    require(e.snap_target == src && e.graph() == clean, "number did not preview its uncommitted signal");
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, start);
    require(!e.draft && e.graph().edge_into(dst) && e.graph().edge_into(dst)->from == src &&
                e.connections.at(e.graph().edges.back().id).side == Side::Out, "reverse wire or contact direction");
    undo();
    require(e.graph() == clean, "reverse wire did not undo cleanly");
    click(socket(io("y"), 0));
    click(e.screen(port(*clean.find(io("x")), Side::Out)));
    require(!e.draft && e.graph().edge_into(dst) && e.graph().edge_into(dst)->from == src, "reverse click-click");
    undo();
    press("guide-close");
    require(!e.s.guide && has("guide-open") && !has("guide-hint"), "hide guide");
    frame("01-closed");
    press("guide-open");
    require(e.s.guide && slots == control_box("puzzles"), "reopening the guide moved the slot");
    check(0);
    drag(e.screen(port(*clean.find(io("x")), Side::Out)), e.screen(anchor(*clean.find(io("y")))));
    require(!e.draft && e.graph().edges.size() == 1, "drop on the result field missed");
    undo();
    require(e.graph() == clean, "field drop cannot undo");
    wire(io("x"), io("y"));
  } else {
    key(SDLK_W);
    require(e.board_pin() == PortRef{io("x"), Side::Out, 0}, "W missed first signal");
    key(SDLK_RIGHT);
    key(SDLK_DOWN);
    key(SDLK_RETURN);
    require(e.draft && e.board_pin() == PortRef{io("x"), Side::Out, 0}, "square-first keyboard target");
    frame("01-backwards");
    key(SDLK_ESCAPE);
    require(!e.draft && e.board_pin() == PortRef{io("y"), Side::In, 0}, "cancel did not restore square focus");
    key(SDLK_RETURN);
    key(SDLK_RETURN);
    require(e.graph().edges.size() == 1 && e.graph().edges.front().from.node == io("x"), "reverse keyboard commit");
    undo();
    key(SDLK_W);
    key(SDLK_RETURN);
    require(e.draft && e.board_pin() == PortRef{io("y"), Side::In, 0}, "missing first keyboard target");
    frame("01-enter");
    key(SDLK_RETURN);
  }
  frame("01-wired");
  const auto input_switch = control_box("guide-compare");
  require(control_box("lobby").x + control_box("lobby").w <= slots.x && slots.x + slots.w < input_switch.x &&
              input_switch.x + input_switch.w < e.w / 3 && input_switch.center().y == slots.center().y &&
              control_box("guide-example") == example &&
              control_box("guide-hint") == hint,
          "input switch must stay by the draft without moving Example or Hint");
  {
    const Graph wired = e.graph();
    if (!keyboard) {
      const auto home = ctrl("lobby");
      pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, home);
      pointer(SDL_EVENT_MOUSE_BUTTON_UP, slots.center());
      require(!e.intro && e.page == Page::None, "dragged off Home but navigated");
      pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, home);
      key(SDLK_ESCAPE);
      pointer(SDL_EVENT_MOUSE_BUTTON_UP, home);
      require(!e.intro && e.page == Page::None, "cancelled Home still navigated");
    }
    e.workspace_writable = false;
    press("lobby");
    require(!e.intro && e.graph() == wired && !e.notice.empty(), "unsaved board lost on leaving");
    e.workspace_writable = true;
    press("lobby");
    require(e.intro && e.intro->view == Intro::Lobby && e.has_session && has("map"),
            "no resume after direct return to title");
    frame("01-home", e.intro->started + 1050000000);
    Session reopened;
    std::string error;
    require(read_session(dir, reopened, false, error) && reopened.history.now() == wired,
            "home button did not save the live draft");
    press("intro-go");
    require(!e.intro && e.graph() == wired && e.s.history.can_undo(), "returning lost board history");
  }
  if (keyboard) {
    press("guide-hint");
    require(e.showing_hint && e.focus == "guide-hint", "keyboard hint lost focus");
    frame("01-focused-hint");
    key(SDLK_SPACE);
    require(!e.showing_hint && !e.s.verdict, "Space skipped the focused header action");
    key(SDLK_W);
    check(3);
    const auto t = *e.last_check * 1000000;
    frame("01-in-flight", t + 320000000);
    require(e.s.passed() && e.sounded_layer == 0, "inspection skipped the first signal");
    frame("01-arrived", t + 640000000);
    require(e.sounded_layer == 1, "inspection did not reach the output");
  } else {
    const Pt tag{e.w - 75.f, e.h - 118.f};
    require(e.tutorial_check_at(tag), "visible check tag is inert");
    click(tag);
    require(e.s.passed() && !e.tutorial_check_at(tag), "check label survived the verdict");
    click(hint.center());
    require(!e.showing_hint && e.s.passed(), "Disabled hint handled a click");
    click(tag, 2);
    require(e.s.puzzle.id == "1-1" && e.s.passed(), "Double-clicking inspection skipped the next exercise");
  }
  key(SDLK_SPACE);
  require(e.page == Page::None && e.s.puzzle.id == "1-1" && e.s.passed(), "second Space opened a dialog");
  frame("02-signal");
  if (keyboard) require(e.focus == "next-puzzle", "Enter should reach the next exercise");
  else {
    press("guide-compare");
    require(e.s.sample == 1 && e.s.passed(), "zero example lost the result");
    frame("02-zero");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, socket(io("y"), 0));
    require(!e.draft && e.showing_result(), "merely touching a socket unplugged it");
    pointer(SDL_EVENT_MOUSE_MOTION, {e.mouse.x - 36, e.mouse.y + 24});
    ungraded();
    key(SDLK_ESCAPE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, e.mouse);
    require(e.showing_result() && has("next-puzzle"), "Esc lost the completed stage");
  }
  advance("1-2");
  require(e.s.puzzle.id == "1-2" && !e.last_check && !e.cascade, "first switch");
  experiment();
  require(!has("guide-compare"), "comparison before placing minus");
  frame("03-tray");
  if (!keyboard) {
    wire(io("a"), io("d"));
    check(0);
    frame("03-bypass");
  }
  auto sub = place("part-0", {520, 360}, SDLK_1, 0, 0);
  frame("03-difference");
  if (!keyboard) {
    auto direct = e.graph().edge_into({io("d"), Side::In, 0})->id;
    auto reuse = next_step();
    require(reuse.change && reuse.change->id == direct && reuse.to && reuse.to->id == sub && reuse.input == 0,
            "Direct wire was discarded or sent to the wrong square");
    drag(socket(io("d"), 0), socket(sub, 1));
    require(e.graph().edges.size() == 1 && e.graph().edge_into({sub, Side::In, 1}) &&
                e.graph().edge_into({sub, Side::In, 1})->id == direct,
            "lost bypass wire");
    require(!next_step().change, "Reversed first input was corrected before an experiment");
    wire(io("b"), sub);
    auto experiment = next_step();
    require(!experiment.change && experiment.from && experiment.from->id == sub &&
                experiment.to && experiment.to->id == io("d"), "Let subtraction reach the output first");
    e.showing_hint = true;
    require(next_step().change, "An explicitly requested repair was hidden");
    e.showing_hint = false;
    wire(sub, io("d"));
    frame("04-unchecked");
    require(!next_step().change && next_step().control == "check", "A first attempt was corrected before checking");
    check(1);
    require(std::string(verdict_label(*e.s.verdict, language)) == e.s.text("Partial", "부분 통과"), "Partial credit looked like a full miss");
    frame("04-reversed");
    const auto correction = next_step();
    require(!e.showing_hint && correction.change && correction.to && correction.to->id == sub && correction.input == 1,
            "No first repair without Hint");
    auto crossed = e.graph();
    auto swap = [&] {
      pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, socket(sub, 0));
      pointer(SDL_EVENT_MOUSE_MOTION, socket(sub, 1));
    };
    swap();
    frame("04-preview");
    ungraded();
    require(e.swap_partner({sub, Side::In, 1}) && e.graph() == crossed, "destructive swap preview");
    key(SDLK_ESCAPE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, socket(sub, 1));
    require(e.graph() == crossed && !e.draft && e.s.current(), "swap cancellation changed the circuit");
    frame("04-cancel");
    require(e.showing_result() && has("trace"), "Cancelled swap did not restore inspection");
    drag(socket(sub, 1), e.screen(anchor(*crossed.find(sub))));
    require(e.graph() == crossed && !e.draft && e.showing_result(), "Dropping on the minus sign swapped two wires");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, socket(sub, 1));
    pointer(SDL_EVENT_MOUSE_MOTION, {e.mouse.x - 12, e.mouse.y});
    const auto reverse = next_step();
    require(e.draft && reverse.change && reverse.change->id == e.draft->replace && reverse.to && reverse.input == 0,
            "Bottom-first swap asked the player to cancel");
    pointer(SDL_EVENT_MOUSE_MOTION, socket(sub, 0));
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, socket(sub, 0));
    ungraded();
    frame("04-rewired");
    require(!e.s.current() && !e.draft && e.graph().edges.size() == 3, "swap did not invalidate the check");
    auto corrected = e.graph();
    undo();
    require(e.graph() == crossed && e.s.current(), "swap must undo in one edit");
    key(SDLK_Z, SDL_KMOD_GUI | SDL_KMOD_SHIFT);
    require(e.graph() == corrected, "swap redo");
  } else {
    wire(io("a"), sub);
    wire(io("b"), sub, 1);
    frame("04-last-wire");
    wire(sub, io("d"));
  }
  check(3);
  difference_hints(e, sub, "d", keyboard);
  require(has("guide-compare"), "lost sign comparison after success");
  if (!keyboard) {
    press("guide-compare");
    require(e.s.sample == 1 && e.s.passed() && e.s.verdict->cases[1].outputs.at("d").actual == -2,
            "sign comparison");
    frame("04-sign");
    press("check");
    require(e.page == Page::None && e.s.passed(), "repeat check opened a save dialog");
  }
  advance("2-1");
  require(e.s.puzzle.id == "2-1" && e.graph().edges.size() == 5 && !e.s.history.can_undo(), "maximum seed");
  experiment();
  if (keyboard) {
    require(e.cascade && !e.last_check && !e.s.verdict, "incoming wires were judged");
    frame("05-incoming", e.guide_started + 990000000);
    frame("05-still", e.guide_started + 4000000000);
    require(!e.cascade && !e.s.verdict, "ungraded flow did not settle");
  }
  sub = gate(Kind::Sub);
  auto relu = gate(Kind::Relu), add = gate(Kind::Add);
  if (!keyboard) {
    for (int i = 2; i < int(e.s.puzzle.cases.size()); ++i) {
      e.sample(i);
      const auto& a = e.s.puzzle.cases[i].inputs;
      const auto& b = e.s.puzzle.cases.at(e.comparison_case()).inputs;
      require((a.at("a") < a.at("b")) != (b.at("a") < b.at("b")), "comparison missed the sign change");
    }
    e.sample(0);
  }
  frame("05-positive");
  if (!keyboard) {
    const auto before = e.graph();
    key(SDLK_TAB);
    for (size_t i = 0; i < e.controls.size() && e.focus != "guide-compare"; ++i) key(SDLK_TAB);
    require(e.focus == "guide-compare", "compare is not reachable");
    const auto button = control_box("guide-compare");
    frame("05-compare-focus");
    key(SDLK_SPACE);
    require(e.s.sample == 1 && !e.s.verdict && e.focus == "guide-compare", "Space inspected instead of comparing");
    key(SDLK_RETURN);
    require(e.s.sample == 0 && control_box("guide-compare") == button, "input switch moved on return");
    key(SDLK_TAB);
    require(e.focus == "guide-example", "example is out of tab order");
    key(SDLK_TAB);
    require(e.focus == "guide-hint", "hint is out of tab order");
    key(SDLK_TAB);
    require(e.focus == "guide-close", "guide fold is out of tab order");
    key(SDLK_RETURN);
    require(!e.s.guide && e.focus == "guide-open", "focus lost on guide collapse");
    frame("05-closed");
    key(SDLK_RETURN);
    require(e.s.guide && e.focus == "guide-close" && e.graph() == before, "focus lost on guide reopen");
    const Pt target = button.center();
    pointer(SDL_EVENT_MOUSE_MOTION, target);
    frame("05-compare-hover");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, target);
    require(e.s.sample == 0, "changed inputs before release");
    frame("05-compare-down");
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, example.center());
    require(!e.intro && e.s.sample == 0, "releasing over Example changed the input or opened a page");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, target);
    key(SDLK_ESCAPE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, target);
    require(e.page == Page::None && e.s.sample == 0, "Escape did not cancel input switch");
    click(target);
    require(e.s.sample == 1 && e.graph() == before && control_box("guide-compare") == button &&
                control_box("guide-example") == example && control_box("guide-hint") == hint,
            "comparing inputs moved a button or edited the graph");
    auto tr = evaluate(e.graph(), e.s.puzzle.cases.at(e.s.sample).inputs);
    require(tr.node.at(sub) == -2 && tr.node.at(relu) == 0 && !tr.output.at("hi"),
            "switch examples before check");
    frame("06-compare");
    press("guide-hint");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, socket(add, 0));
    const auto formula = [&] {
      std::optional<WirePreview> trial;
      if (e.draft && e.snap_target) trial.emplace(e.connected_graph(*e.snap_target), e.s.puzzle.cases[e.s.sample].inputs);
      return e.gate_formula(*e.graph().find(add), tr, trial ? &*trial : nullptr, 3);
    };
    require(formula() == "3 + □ = 3", "adder no longer has an empty socket");
    pointer(SDL_EVENT_MOUSE_MOTION, e.screen(port(*e.graph().find(sub), Side::Out)));
    frame("06-preview-negative");
    require(formula() == "3 + (−2) = 1" && !e.s.current(), "a preview implied the target was already met");
    pointer(SDL_EVENT_MOUSE_MOTION, e.screen(port(*e.graph().find(relu), Side::Out)));
    frame("06-preview-zero");
    require(e.snap_target == PortRef{relu, Side::Out, 0} && e.graph() == before && formula() == "3 + 0 = 3",
            "zero preview changed the circuit or hid the zero");
    key(SDLK_ESCAPE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, e.mouse);
    require(!e.draft && e.graph() == before && formula() == "3 + □ = 3", "cancelled preview left a wire or a value");
    if (e.showing_hint) press("guide-hint");
    wire(sub, add);
    frame("07-unchecked");
    require(next_step().control == "check", "The complete trial skipped Check");
    const auto lead = *e.graph().edge_into({add, Side::In, 0});
    click(e.screen(path(e.graph(), lead).mid));
    require(e.edge_id == lead.id && !e.draft, "A click on a cable should select it");
    frame("07-selected");
    press("guide-compare");
    require(e.s.sample == 0 && evaluate(e.graph(), e.s.puzzle.cases[0].inputs).output.at("hi") == 3,
            "Expected a plausible answer on (3, 1)");
    frame("07-one-match");
    check(3);
    require(e.s.sample == 1 && e.s.verdict->cases[0].pass && e.input_label(1) == "(1, 3)",
            "A matching example hid the first counterexample");
    frame("07-direct");
    const auto wrong = e.graph();
    const auto wire_id = wrong.edge_into({add, Side::In, 0})->id;
    const auto repair = next_step();
    require(!e.showing_hint && repair.change && repair.change->id == wire_id && repair.from && repair.from->id == relu,
            "No rewire gesture on the first counterexample");
    press("guide-compare");
    require(e.s.verdict->cases[e.s.sample].pass && !next_step().change, "Repair asked to fix a passing case");
    frame("07-one-passed");
    press("guide-compare");
    const auto last = int(e.s.verdict->cases.size()) - 1;
    int failing = last;
    while (failing > 1 && e.s.verdict->cases[failing].pass) --failing;
    e.sample(failing);
    check(3);
    require(failing > 1 && e.s.sample == failing && e.s.verdict->first_counterexample == 1,
            "Rechecking a failing input replaced it with a different one");
    e.sample(1);
    key(SDLK_W);
    require(e.board_pin() == PortRef{add, Side::In, 0}, "W missed the marked square");
    frame("07-focus");
    key(SDLK_RETURN);
    require(e.draft && e.draft->replace == wire_id && e.board_pin() == PortRef{relu, Side::Out, 0},
            "Enter did not offer the same replacement as the mouse");
    frame("07-key-preview");
    key(SDLK_ESCAPE);
    require(!e.draft && e.graph() == wrong && e.showing_result() && e.board_pin() == PortRef{add, Side::In, 0},
            "Cancelling keyboard repair lost the grip or inspection");
    key(SDLK_ESCAPE);
    drag(e.screen(port(*wrong.find(relu), Side::Out)), socket(add, 0));
    require(!e.draft && e.edge_id == wire_id && e.graph() == wrong && e.showing_result(),
            "An occupied square trapped a fresh wire or overwrote a connection");
    frame("07-occupied");
    const auto start = socket(add, 0);
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, start);
    pointer(SDL_EVENT_MOUSE_MOTION, {start.x - 29, start.y - 41});
    require(e.draft && e.draft->replace == wire_id && e.draft->suggested_source == PortRef{relu, Side::Out, 0},
            "A refused wire could not be picked up immediately at the same square");
    frame("07-lift");
    pointer(SDL_EVENT_MOUSE_MOTION, e.screen(port(*wrong.find(relu), Side::Out)));
    frame("07-preview");
    ungraded();
    key(SDLK_ESCAPE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, e.mouse);
    require(e.showing_result() && e.graph() == wrong, "Esc replaced a lead");
    press("guide-hint");
    frame("07-repair");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, socket(add, 0));
    pointer(SDL_EVENT_MOUSE_MOTION, {start.x - 11, start.y});
    require(e.draft && e.draft->grip() == PortRef{add, Side::In, 0} && formula() == "3 + □ = 3",
            "the guided repair dragged the wrong end");
    pointer(SDL_EVENT_MOUSE_MOTION, e.screen(port(*wrong.find(relu), Side::Out)));
    frame("07-repatch");
    require(e.graph() == wrong && e.s.current() && e.s.verdict->passed == 3 &&
                formula() == "3 + 0 = 3", "source preview disturbed the previous inspection");
    const auto preview = e.connected_graph(*e.snap_target);
    require(evaluate(preview, e.s.puzzle.cases[e.s.sample].inputs).output.at("hi") == 3, "preview showed stale output");
    key(SDLK_ESCAPE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, e.mouse);
    require(e.graph() == wrong && e.s.current() && e.s.verdict->passed == 3, "cancel lost a checked connection");
    press("guide-hint");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, socket(add, 0));
    pointer(SDL_EVENT_MOUSE_MOTION, e.screen(port(*wrong.find(relu), Side::Out)));
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, e.mouse);
    require(!e.draft && e.graph().edge_into({add, Side::In, 0})->id == wire_id && !e.s.current() &&
                e.graph() == preview, "repair changed the preview or added a new wire");
    frame("07-repaired");
    ungraded();
    undo();
    require(e.graph() == wrong && e.s.current() && e.s.verdict->passed == 3, "undo lost the previous check");
    key(SDLK_Z, SDL_Keymod(SDL_KMOD_SHIFT | SDL_KMOD_GUI));
    require(e.graph() == preview && !e.s.current(), "redo left the previous check attached to the repair");
    check(6);
    undo();
    require(e.graph() == wrong, "source repair did not undo in a single edit");
    undo();
    require(e.graph().edges.size() == 5, "one undo");
  }
  wire(relu, add);
  check(6);
  if (keyboard) {
    const auto tick = *e.last_check * 1000000;
    frame("08-max-before", tick + 1000000000);
    frame("08-max-pair", tick + 1850000000);
    require(e.s.sample == 0 && e.s.passed(), "ReLU comparison changed the checked input");
  }
  auto solved = e.graph();
  if (keyboard) require(e.focus == "next-puzzle", "maximum lost keyboard progression");
  if (keyboard) {
    press("guide-compare");
    require(e.s.sample == 1 && e.s.passed(), "cannot leave maximum on the sorted pair");
  }
  const auto from_input = e.s.sample;
  frame("08-max");
  advance("2-2");
  require(e.s.puzzle.id == "2-2" && !e.s.checked && e.graph().edges == solved.edges &&
              e.s.workspace("2-1", 0)->passed(),
          "extension lost the source");
  require(e.intro && e.intro->sample == (e.s.settings.reduced ? from_input : 0) &&
              e.s.workspace("2-1", 0)->sample == from_input,
          "sorter changed the maximum or silently exchanged inputs");
  experiment();
  frame("09-extend");
  if (!keyboard) {
    // A is still on sorting. Starting over in B must not let A's progress redirect Continue.
    Editor run;
    run.s = e.s;
    run.directory = dir / "fresh-run";
    run.open_intro(Intro::Lobby);
    run.action("map");
    run.action("intro-restart");
    run.action("intro-go");
    const auto& g = run.graph();
    run.s.history.apply(connect(g, {io_node(g, "x"), Side::Out, 0}, {io_node(g, "y"), Side::In, 0}));
    run.inspect();
    run.action("puzzles");
    run.action("lobby");
    run.action("map");
    require(run.intro && run.intro->suggested == "1-2" && !run.intro->resume, "map skipped B's next stage");
    run.action("open-1-2");
    run.action("intro-go");
    run.action("puzzles");
    run.action("lobby");
    run.action("map");
    require(run.intro && run.intro->resume && run.focus == "open-1-2" && run.s.cleared("1-2"),
            "the map ignored an unfinished slot of a previously solved task");
    run.action("open-1-2");
    require(!run.intro && run.s.puzzle.id == "1-2" && run.s.last_slot("1-2") == 1 &&
                run.s.workspace("2-2", 0)->history.now() == e.graph(),
            "the map's Continue reopened A or changed it");
  }
  press("guide-hint");
  frame("09-assist");
  key(SDLK_ESCAPE);
  require(!e.showing_hint && e.page == Page::None && e.graph().edges == solved.edges, "hint closed the workspace");
  if (!keyboard) {
    pointer(SDL_EVENT_MOUSE_MOTION, ctrl("part-0"));
    frame("09-hover");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, ctrl("part-0"));
    pointer(SDL_EVENT_MOUSE_MOTION, {805, 195});
    frame("09-lift");
    key(SDLK_ESCAPE);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, {805, 195});
    require(!e.armed && e.graph().operation_count() == 3, "cancel changed the parts on the bench");
    wire(io("a"), io("lo"));
    check(4);
    frame("09-almost");
    require(next_step().control == "part-0", "Direct wire in Sort Two still required a deletion");
    auto branch = place("part-0", {810, 190}, SDLK_1, 6, -4);
    auto redirect = next_step();
    require(redirect.change && redirect.change->to.node == io("lo") && redirect.to &&
                redirect.to->id == branch && redirect.input == 0, "Could not reuse the wire to the smaller output");
    frame("09-move-lead");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, socket(io("lo"), 0));
    pointer(SDL_EVENT_MOUSE_MOTION, socket(branch, 0));
    frame("09-move-target");
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, e.mouse);
    require(!e.draft && !e.graph().edge_into({io("lo"), Side::In, 0}) &&
                e.graph().edge_into({branch, Side::In, 0}), "The highlighted route was not usable");
    undo();
    undo();
    undo();
    press("guide-hint");
    frame("09-branch");
    press("guide-compare");
    require(e.s.sample == 1 && e.showing_hint && e.graph().edges == solved.edges, "lost branch exploration");
    frame("09-branch-zero");
    press("guide-compare");
    press("guide-hint");
  }
  auto small = place("part-0", {810, 190}, SDLK_1, 0, 0);
  if (keyboard) {
    const auto minus = e.screen(anchor(*e.graph().find(small)));
    require(std::abs(minus.x - e.screen(anchor(*e.graph().find(add))).x) < 8 &&
                std::abs(minus.y - socket(io("lo"), 0).y) < 8, "keyboard missed the free upper row");
  }
  wire(io("a"), small);
  if (keyboard) {
    key(SDLK_W);
    require(e.board_pin() == PortRef{relu, Side::Out, 0}, "W missed the reusable output");
    key(SDLK_RETURN);
    require(e.draft && e.board_pin() == PortRef{small, Side::In, 1}, "no preview at the second minus");
    const auto& gate = *e.graph().find(small);
    const auto box = e.node_bounds(gate);
    require(!e.detail_box(gate, e.screen(*e.board_point()).x, 320, 26)
                 .overlaps({box.center().x - 65, box.y - 35, 130, 26}), "keyboard covered the split equation");
    frame("09-share");
    key(SDLK_ESCAPE);
    require(!e.draft && e.graph().edges.size() == 7 && e.board_pin() == PortRef{relu, Side::Out, 0},
            "cancelling the new branch disturbed the first one");
    key(SDLK_RETURN);
    key(SDLK_RETURN);
  } else wire(relu, small, 1);
  frame("09-last-wire");
  wire(small, io("lo"));
  check(6);
  difference_hints(e, small, "lo", keyboard);
  require(is_compare_swap(e.graph()), "sorter bindings");
  frame("10-sort");
  require(!has("next-puzzle") && (!keyboard || e.focus == "check"), "save before proceeding");
  auto inspection = ctrl("check");
  auto trace = ctrl("trace");
  if (!keyboard) {
    click(inspection, 2);
    click(e.check_tag().center(), 2);
    require(!e.composer && e.page == Page::None, "Double-clicking inspection opened the save sheet");
    const int sample = e.s.sample;
    press("guide-compare");
    require(e.s.passed() && e.s.sample != sample && e.tutorial_check_at(e.check_tag().center()),
            "Comparing inputs after passing lost the save action");
    press("guide-compare");
  }
  e.action("puzzles");
  e.action("map");
  require(e.intro && e.intro->view == Intro::Map && e.focus == "open-2-2", "no way to return and save");
  frame("10-before-save");
  for (const auto& c : e.controls)
    if (c.id == "open-3-1" || c.id == "open-2-3") require(!c.enabled, "reuse before storage");
  e.action("open-3-1");
  require(e.intro && e.intro->view == Intro::Map, "opened XOR without a stored chip");
  const auto verdict_graph = e.graph();
  if (keyboard) {
    Editor other;
    other.s = e.s;
    other.directory = dir / "another-run";
    require(other.s.open("2-2", 1, OpenMode::Resume, e.w, e.h - kHeaderHeight), "cannot try a blank slot");
    other.s.history.apply(connect(other.graph(), {io_node(other.graph(), "a"), Side::Out, 0},
                                               {io_node(other.graph(), "lo"), Side::In, 0}));
    const auto unfinished = other.graph();
    require(unfinished.edges.size() == 1, "missing in-progress wire");
    other.open_intro(Intro::Map);
    other.action("open-2-2");
    require(other.page == Page::Name && other.composer && other.composer->graph == verdict_graph &&
                other.s.workspace("2-2", 1)->history.now() == unfinished && !other.saved_sorter(),
            "save from map must select a passing slot and preserve a different unfinished slot");
  }
  if (!keyboard) {
    press("intro-back");
    press("check");
  } else {
    require(e.intro->save_slot == e.s.last_slot("2-2"), "save shortcut selected a different sorter");
    press("open-2-2");
    require(!e.intro && e.page == Page::Name && e.composer && e.composer->all,
            "save action from map did not open the composer");
    e.action("close");
    require(!e.composer && e.page == Page::None && e.graph() == verdict_graph &&
                !e.saved_sorter() && e.s.passed(), "cancel destroyed or silently stored the solution");
    e.action("puzzles");
    e.action("map");
    press("open-2-2");
  }
  require(e.composer && e.composer->all, "whole save");
  require(e.composer->name == e.s.text("Sorter 1", "정렬기 1"), "unrecognizable default sorter");
  e.action("save", "차곡차곡");
  require(e.saved_sorter(true).has_value(), "stored sorter");
  require(ctrl("check").x == inspection.x && ctrl("check").y == inspection.y &&
              ctrl("trace").x == trace.x && ctrl("trace").y == trace.y, "drawer moved the inspection tools");
  frame("10-stored");
  auto shelf = e.displayed_sorter;
  advance("3-1");
  require(e.s.puzzle.id == "3-1" && e.s.sample == 1 && e.tray_kinds().size() == 1, "xor start");
  experiment();
  if (keyboard) {
    require(e.returning && e.returning->piece.name == "차곡차곡" && shelf &&
                e.returning->from.center.x == shelf->center.x && e.returning->from.center.y == shelf->center.y &&
                e.returning->from.scale == shelf->scale, "saved sorter jumped on entry");
    frame("11-arrive", e.returning->start + 240000000);
    require(e.returning && e.returning->destination, "no tray slot for the sorter");
    frame("11-placed", e.returning->start + 1100000000);
  }
  require(!e.returning, "reduced motion or finished arrival left a floating sorter");
  frame("11-reuse");
  require(!has("guide-compare"), "comparison before using the sorter");
  auto chip = place("reuse-chip", {345, 385}, SDLK_1, 0, 0);
  require(e.graph().find(chip)->name == "차곡차곡", "wrong definition");
  if (!keyboard) {
    wire(io("y"), chip);
    press("guide-hint");
    const auto cue = e.tutorial_cue(evaluate(e.graph(), e.s.puzzle.cases[e.s.sample].inputs));
    require(cue.from && cue.from->id == io("x") && cue.to && cue.to->id == chip && cue.input == 1,
            "the sorter repeated y after starting in the opposite order");
    undo();
  }
  wire(io("x"), chip);
  require(!has("guide-compare"), "comparison before both inputs arrived");
  wire(io("y"), chip, 1);
  frame("12-pair");
  const auto before_example = e.graph();
  press("guide-example");
  require(e.intro && e.intro->view == Intro::Xor && !e.intro->revealing, "reopening XOR replayed the title");
  frame("12-revisit", e.intro->started + 300000000);
  if (keyboard) {
    press("intro-replay");
    const int selected = e.intro->sample;
    click(ctrl("intro-dot-3"));
    require(e.intro && !e.intro->revealing && e.intro->sample == selected,
            "a click on the logo triggered an invisible input");
  }
  press("intro-dot-0");
  press("intro-go");
  require(e.s.sample == 1 && e.graph() == before_example && e.focus != "reuse-chip",
          "returning from the example changed the case or focused the empty sorter slot");
  if (keyboard) {
    require(e.board_entry && !e.board_entry->first_visit, "revisit carried a different input onto the board");
    frame("12-return", e.board_entry->started + 60000000);
    frame("12-back", e.board_entry->started + 350000000);
    // Use the autosave itself, with the output still missing. Resume in a fresh editor.
    Editor resumed;
    resumed.w = e.w;
    resumed.h = e.h;
    resumed.directory = dir;
    std::string error;
    require(resumed.open_profile().empty() && resumed.s.settings.language == language &&
                resumed.s.puzzle.id == "3-1" &&
                encode_selection(resumed.graph(), "") == encode_selection(e.graph(), "") &&
                !resumed.s.history.can_undo() && !resumed.s.checked && !resumed.s.first_example && resumed.s.sample == 1 &&
                resumed.s.tray_sorter_id == e.s.tray_sorter_id,
            "unfinished XOR did not survive reload");
    e = std::move(resumed);
    if (!shots.empty()) {
      fs::create_directories(shots / "resume");
      fs::copy_file(dir / "campaign.json", shots / "resume" / "campaign.json",
                    fs::copy_options::overwrite_existing);
    }
  }
  if (!keyboard) {
    press("guide-compare");
    require(e.s.sample == 3 && !e.s.checked, "compare before checking");
    frame("13-equal");
    wire(chip, io("out"), 0, 1);
    check(3);
    frame("13-one-output");
    // Both circles print 1. Dropping on the sorter itself is ambiguous.
    const auto partial = e.graph();
    drag(socket(io("out"), 0), e.screen(anchor(*partial.find(chip))));
    require(!e.draft && e.graph() == partial && e.showing_result(),
            "The sorter body chose between its two circles");
    drag(socket(io("out"), 0), e.screen(port(*partial.find(chip), Side::Out, 0)));
    const auto* changed = e.graph().edge_into({io("out"), Side::In, 0});
    require(changed && changed->from == PortRef{chip, Side::Out, 0} && !e.s.current(),
            "Explicitly choosing the equal-valued circle did not reconnect");
    undo();
    require(e.graph() == partial && e.showing_result(), "Undo lost the previous sorter output");
    press("guide-compare");
    require(e.s.sample == 1 && e.s.current(), "could not compare a partial XOR solution");
    frame("13-contrast");
    press("guide-compare");
    press("trace");
    require(e.playback && e.playback->interval_ns == 1100000000, "guided layer timing");
    e.playback->toggle(100);
    require(!e.playback->tick(1100000099) && e.playback->tick(1100000100), "guided layer boundary");
    e.playback->seek(0);
    click(e.screen(anchor(*e.graph().find(chip))));
    require(e.playback && e.playback->step == 1 && e.playback->node == chip, "chip layer");
    frame("14-probe");
    key(SDLK_LEFT);
    require(e.probe_formula(*e.graph().find(chip)).find("…") != std::string::npos, "future value");
    frame("15-rewind");
    key(SDLK_ESCAPE);
  }
  sub = place("part-0", {724, 385}, SDLK_2, 0, 0);
  require(!e.node_bounds(*e.graph().find(chip)).overlaps(e.node_bounds(*e.graph().find(sub))),
          "The subtractor covered the saved sorter");
  if (!keyboard) {
    frame("15-reroute");
    drag(socket(io("out"), 0), socket(sub, 1));
    require(!e.graph().edge_into({io("out"), Side::In, 0}) && e.graph().edge_into({sub, Side::In, 1}),
            "output wire did not move to subtraction");
    wire(chip, sub);
    wire(sub, io("out"));
    check(2);
    frame("15-reversed");
    drag(socket(sub, 1), socket(sub, 0));
  } else {
    wire(chip, sub, 0, 1);
    wire(chip, sub, 1);
    wire(sub, io("out"));
  }
  require(!e.s.tutorial_complete(), "unfinished XOR counted as a pass");
  check(4);
  difference_hints(e, sub, "out", keyboard);
  require(e.s.passed() && e.s.verdict->edges == 10, "xor cost");
  require(e.s.tutorial_complete() && has("next-puzzle"), "tutorial did not finish at XOR");
  require(!keyboard || e.focus == "next-puzzle", "keyboard did not reach the puzzle list");
  frame("16-xor");
  press("next-puzzle");
  require(e.intro && e.intro->view == Intro::Map && e.intro->suggested.empty() && e.focus == "intro-back",
          "a practice task looked mandatory after finishing XOR");
  frame("16-finish", e.intro->started + 1500000000);
  press("intro-back");
  require(e.s.passed() && !e.intro, "leaving the finished map reset XOR");
  if (keyboard) {
    require(e.board_entry && e.board_entry->view == Intro::Map, "map exit skipped its transition");
    frame("16-return", e.board_entry->started + 60000000);
  }
  press("guide-example");
  require(e.intro && e.intro->view == Intro::Review, "missing XOR review");
  for (int i = 0; i < 4; ++i) {
    press("intro-dot-" + std::to_string(i));
    require(e.intro->sample == i, "incorrect case from logo");
    frame("review-" + std::to_string(i));
  }
  const auto previous = e.s.sample;
  press("intro-go");
  require(!e.intro && e.s.sample == 3 && e.playback && e.playback->step == 0, "selected case did not open");
  key(SDLK_ESCAPE);
  e.sample(previous);
  const auto finished = e.graph();
  for (auto id : {"1-3", "2-3"}) {
    e.action("puzzles");
    e.action(std::string("open-") + id);
    experiment();
    press("guide-example");
    key(SDLK_ESCAPE);
    require(!e.intro, "optional task example could not be dismissed");
    e.action("puzzles");
    e.action("open-3-1");
    require(!e.intro && e.graph() == finished && e.s.passed(), "returning task replayed a lesson");
  }
  press("guide-hint");
  require(e.showing_hint && control_box("guide-hint") == hint && control_box("guide-example") == example,
          "opening the XOR proof shifted the help controls");
  frame("17-why");
  if (!keyboard) {
    auto solved_xor = e.graph();
    press("check");
    e.action("fold-toggle");
    e.action("save", "다름");
    require(e.page == Page::Name && e.graph() == solved_xor, "XOR folded despite stock restrictions");
    e.action("fold-toggle");
    e.action("save", "다름");
    require(e.s.library.size() == 2 && e.s.passed(), "save without folding");
    press("puzzles");
    e.action("copy-to-B");
    require(e.s.passed() && !e.s.history.can_undo(), "did not copy a passed slot");
    e.action("restart");
    e.action("confirm-restart");
    e.arm(1, true);
    require(e.armed && !e.place_shortfall().empty(), "finished XOR chip allowed");
    e.cancel();
    Graph fragment;
    fragment = add_node(fragment, Kind::Relu, 100, 100).graph;
    e.paste = Editor::PastePreview{fragment, {}, {}};
    require(!e.paste_shortfall().empty(), "paste bypassed XOR stock");
    e.cancel();
    press("puzzles");
    e.action("slot-3-1-A");
    require(e.s.passed() && e.graph() == solved_xor && e.s.history.can_undo(), "other slot changed A");
    auto changed = e.s;
    changed.library[0].graph = make_board(sort2());
    ++changed.library[0].revision;
    auto review = review_revision(changed, {chip});
    require(review && !review->error.empty(), "broken sorter revision accepted");
    e.action("forget-0");
    e.action("delete");
    e.action("open-2-2");
    e.action("open-3-1");
    require(!e.saved_sorter() && e.s.passed() && e.graph() == solved_xor, "deleted definition damaged snapshot");
  } else {
    const auto solved_xor = e.graph();
    key(SDLK_W);
    pin({sub, Side::In, 0});
    require(e.draft && e.board_pin() == PortRef{sub, Side::In, 1}, "keyboard missed second socket");
    frame("16-swap");
    key(SDLK_ESCAPE);
    require(!e.draft && e.board_pin() == PortRef{sub, Side::In, 0} && e.graph() == solved_xor,
            "cancel did not return to original socket");
    key(SDLK_RETURN);
    key(SDLK_RETURN);
    require(!e.s.current() && e.graph().edge_into({sub, Side::In, 0})->from.index == 0, "keyboard swap");
    undo();
    require(e.s.passed() && e.graph() == solved_xor, "keyboard swap undo");
  }
  e.action("puzzles");
  e.action("lobby");
  require(e.intro && e.intro->view == Intro::Lobby, "could not return to lobby");
  frame("18-resume", e.intro->started + 2400000000);
  require(!has("intro-dot-0") && has("map"), "resume still teaches XOR");
  press("intro-go");
  require(!e.intro && e.graph() == finished && e.s.passed(), "resume changed the solved board");
  require(bool(e.board_entry) == keyboard, "resume ignored motion setting");
  if (e.board_entry) {
    const auto at = e.board_entry->started;
    frame("18-resuming", at + 60000000);
    for (int ms = 0; ms <= 250; ++ms)
      require(1 - Intro::menu_fade(ms) + Intro::menu_reveal(ms) > .50f, "blank paper during menu change");
    frame("18-crossfade", at + 112000000);
    frame("18-restored", at + 270000000);
    require(e.focus == "next-puzzle", "resuming a completed task focused an unavailable part");
    require(!e.board_entry && e.graph() == finished && e.s.passed(), "resume wiped the solved circuit");
  }
  Session reopened;
  std::string error;
  require(read_session(dir, reopened, false, error) && reopened.puzzle.id == "3-1" && reopened.passed(),
          "reload");
  require(reopened.tutorial_complete(), "lost tutorial progress on reload");
  // Restart from the lobby into a common unused letter, preserving every prior solution.
  e.action("puzzles");
  e.action("lobby");
  const int fresh = e.s.unused_tutorial_slot();
  require(fresh == (keyboard ? 1 : 2), "occupied tutorial slot offered");
  const Box launch_map = control_box("map");
  press("map");
  require(!control_box("intro-back").overlaps(launch_map) && !control_box("intro-restart").overlaps(launch_map),
          "a second click on the map shortcut navigates away");
  if (!keyboard) click(launch_map.center(), 2);
  require(e.intro && e.intro->view == Intro::Map, "double click closed the map");
  frame("19-restart", e.intro->started + 1800000000);
  press("intro-restart");
  require(e.intro && e.intro->view == Intro::Example && e.intro->first_visit, "restart skipped the first example");
  press("intro-swap");
  press("intro-go");
  require(e.s.sample == 1 && e.s.cleared("1-1"), "the board lost the chosen input or prior progress");
  require(!e.intro && e.s.puzzle.id == "1-1" && e.s.last_slot("1-1") == fresh && e.graph().edges.empty(),
          "replay did not start with a fresh wire");
  if (keyboard) {
    for (const auto& puzzle : campaign()) {
      if (!puzzle.in_tutorial()) continue;
      require(e.s.puzzle.id == puzzle.id && e.s.last_slot(puzzle.id) == fresh && !e.s.passed(),
              "replay used a previous puzzle");
      const auto* kept = e.s.workspace(puzzle.id, 0);
      require(kept && kept->passed(), "replay lost original work");
      if (puzzle.next.empty()) break;
      e.s.history = History(kept->history.now());
      e.s.inspect();
      e.action("next-puzzle");
      require(e.intro && e.intro->suggested == puzzle.next, "completed profile hid replay navigation");
      e.action("open-" + puzzle.next);
      require(e.intro && e.intro->first_visit, "a fresh run missed its example");
      if (puzzle.next == "3-1") {
        press("intro-dot-2");
        press("intro-go");
        require(e.board_entry && e.board_entry->sample == 2 && e.s.sample == 2, "lost selected XOR operands");
        key(SDLK_1);
        require(!e.board_entry && e.armed && e.guide_started <= SDL_GetTicksNS(),
                "quick sorter pickup waited for the example to finish");
        key(SDLK_ESCAPE);
      } else key(SDLK_ESCAPE);
      require(!e.intro, "the replay example could not be skipped");
    }
    require(e.s.workspace("3-1", 0)->history.now() == finished, "replay altered stored XOR");
  }
  reopened.books.erase("1-2");
  require(!reopened.tutorial_complete(), "skipping a puzzle completed the tutorial");
}
}  // namespace
int main(int argc, char** argv) {
  @autoreleasepool {
    try {
      fs::path root = fs::temp_directory_path() / NSUUID.UUID.UUIDString.UTF8String;
      fs::path shots = argc == 3 && std::string(argv[1]) == "--shots" ? argv[2] : "";
      if (!shots.empty()) fs::create_directories(shots);
      require(SDL_Init(SDL_INIT_EVENTS) && TTF_Init(), "SDL init");
      player_profile(root / "한글 저장 폴더");
      resume_in_smaller_window(root / "narrow");
      progression(root / "progress");
      slots(root);
      reroute_subtraction();
      sorter_handoff(root / "handoff");
      rewire_addition();
      for (auto language : {Language::English, Language::Korean}) {
        auto locale = localized(language, "en", "ko");
        auto pictures = shots.empty() || language == Language::English ? shots : shots / locale;
        if (!pictures.empty()) fs::create_directories(pictures);
        @autoreleasepool {
          journey(root / locale / "mouse", pictures, false, language);
        }
        @autoreleasepool {
          journey(root / locale / "keys", pictures, true, language);
        }
      }
      require(
          !SDL_WasInit(SDL_INIT_VIDEO) && !NSApp.windows.count && !NSRunningApplication.currentApplication.active,
          "unwanted UI");
      TTF_Quit();
      SDL_Quit();
      fs::remove_all(root);
      return 0;
    } catch (const std::exception& e) {
      std::cerr << e.what() << '\n';
      return 1;
    }
  }
}
