// Automated entry point. No SDL video, Cocoa platform, user preferences or system input.
#import <AppKit/AppKit.h>
#include <SDL3_ttf/SDL_ttf.h>
#include "editor.hpp"
#include "audio.hpp"
#include "replay.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace nnc {
namespace {
void require(bool condition, const std::string& message) {
  if (!condition)
    throw std::runtime_error(message);
}

void check_background() {
  require(!SDL_WasInit(SDL_INIT_VIDEO) && NSApp.windows.count == 0 &&
              !NSRunningApplication.currentApplication.active,
          "Replay created a window, initialized SDL video or took focus");
}

void deliver(Editor& a, SDL_Event event) {
  if (!SDL_PushEvent(&event))
    throw std::runtime_error(SDL_GetError());

  SDL_Event queued;
  int count;
  while ((count = SDL_PeepEvents(&queued, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST)) > 0)
    require(dispatch_input(a, queued, SDL_KMOD_NONE), "Replay unexpectedly quit");
  require(count == 0, SDL_GetError());
}

void key(Editor& a, SDL_Keycode code, SDL_Keymod mod = SDL_KMOD_NONE) {
  SDL_Event e{};
  e.type = SDL_EVENT_KEY_DOWN;
  e.key.key = code;
  e.key.mod = mod;
  e.key.down = true;
  deliver(a, e);
}

void pointer(Editor& a, SDL_EventType type, Pt p) {
  SDL_Event e{};
  e.type = type;
  if (type == SDL_EVENT_MOUSE_MOTION) {
    e.motion.x = p.x;
    e.motion.y = p.y;
  } else {
    e.button.x = p.x;
    e.button.y = p.y;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.clicks = 1;
    e.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
  }
  deliver(a, e);
}

void click(Editor& a, Pt p) {
  pointer(a, SDL_EVENT_MOUSE_BUTTON_DOWN, p);
  pointer(a, SDL_EVENT_MOUSE_BUTTON_UP, p);
}

void drag(Editor& a, Pt from, Pt to) {
  pointer(a, SDL_EVENT_MOUSE_BUTTON_DOWN, from);
  pointer(a, SDL_EVENT_MOUSE_MOTION, to);
  pointer(a, SDL_EVENT_MOUSE_BUTTON_UP, to);
}

void click_control(Editor& a, const std::string& id) {
  a.setup_controls();
  for (const auto& c : a.controls)
    if (c.id == id && c.enabled) {
      click(a, c.box.center());
      return;
    }
  throw std::runtime_error("Missing control: " + id);
}

void frame(Editor& a, Draw& draw, const std::string& bmp = {}) {
  @autoreleasepool {
    require(draw.acquire(), "Could not acquire offscreen target");
    a.render(draw);
    if (!bmp.empty())
      draw.save_next(bmp);
    draw.present({});
    check_background();
  }
}

void fix(Editor& a, Draw& draw, const std::map<int, std::string>& shots) {
  auto step = [&](int i) { frame(a, draw, shots.contains(i) ? shots.at(i) : ""); };
  key(a, SDLK_SPACE);
  require(a.s.verdict && a.s.verdict->passed == 4 && a.s.sample == 4 && a.s.verdict->edges == 10,
          "Expected 4/6 and first counterexample 5");
  step(0);

  const auto& g = a.graph();
  auto add = std::find_if(g.nodes.begin(), g.nodes.end(), [](const Node& n) { return n.kind == Kind::Add; });
  require(add != g.nodes.end(), "Missing adder");
  auto add_id = add->id;
  auto edge = g.edge_into({add_id, Side::In, 0});
  require(edge != nullptr, "Missing R(b) wire");
  auto relu_id = edge->from.node;
  auto wire_id = edge->id;
  click(a, a.screen(path(g, *edge).mid));
  require(a.edge_id == wire_id, "Click did not select R(b) wire");
  a.sample(a.s.sample);
  step(1);
  key(a, SDLK_LEFTBRACKET);
  require(a.s.sample == 3 && evaluate(g, a.s.puzzle.cases[3].inputs).wire.at(wire_id) == 4,
          "Expected case 4 wire value 4");
  key(a, SDLK_RIGHTBRACKET);
  require(a.s.sample == 4 && evaluate(g, a.s.puzzle.cases[4].inputs).wire.at(wire_id) == 0,
          "Expected case 5 wire value 0");
  step(2);

  click(a, a.screen(anchor(*g.find(relu_id))));
  key(a, SDLK_DELETE);
  require(!a.graph().find(relu_id) && a.graph().edges.size() == 8, "Delete did not remove R(b)");
  step(3);
  const auto& changed = a.graph();
  drag(a, a.screen(port(*changed.find(io_node(changed, "b")), Side::Out)),
       a.screen(port(*changed.find(add_id), Side::In, 0)));
  key(a, SDLK_SPACE);
  require(a.s.passed() && a.s.verdict->passed == 6 && a.s.verdict->edges == 9, "Repair did not pass");
  step(4);
}

// Build the complete puzzle through SDL key events. Model reads identify targets and check outcomes.
void keyboard_journey(Editor& a, Draw& draw, const std::map<int, std::string>& shots) {
  auto snapshot = [&](int i) { frame(a, draw, shots.contains(i) ? shots.at(i) : ""); };
  require(a.graph().operation_count() == 0 && a.graph().edges.empty(), "Keyboard journey must start empty");
  key(a, SDLK_TAB, SDL_KMOD_SHIFT);
  require(a.focus == "board", "Canvas missing from Tab order");
  key(a, SDLK_TAB);
  require(a.focus == "lobby", "Main menu missing from Tab order");
  key(a, SDLK_TAB);
  require(a.focus == "puzzles", "Canvas trapped Tab");
  auto place = [&](SDL_Keycode part, int dx, int dy) {
    // The route is relative to board centre. A new preview may start on
    // either side of it when the previous part occupies that space.
    const auto centre = a.placement_point({a.w * .5f, a.h * .5f});
    key(a, part);
    const auto preview = a.placement_point(a.drop_point());
    dx += std::lround((centre.x - preview.x) / 40);
    dy += std::lround((centre.y - preview.y) / 40);
    for (int i = 0; i < std::abs(dx); ++i)
      key(a, dx < 0 ? SDLK_LEFT : SDLK_RIGHT, SDL_KMOD_SHIFT);
    for (int i = 0; i < std::abs(dy); ++i)
      key(a, dy < 0 ? SDLK_UP : SDLK_DOWN, SDL_KMOD_SHIFT);
    auto id = a.graph().next_node;
    key(a, SDLK_RETURN);
    require(a.node_id == id && a.board_node == id && !a.armed, "Keyboard placement failed");
    return id;
  };
  auto sub = place(SDLK_1, -6, 0), relu = place(SDLK_3, -1, 0);
  auto add = place(SDLK_2, 6, 2), small = place(SDLK_1, 6, -3), rb = place(SDLK_3, -1, 3);
  require(a.graph().find(rb)->y > a.graph().find(relu)->y, "Keyboard placement cursor did not move");
  NodeId A = io_node(a.graph(), "a"), B = io_node(a.graph(), "b");
  NodeId lo = io_node(a.graph(), "lo"), hi = io_node(a.graph(), "hi");
  auto visit = [&](NodeId id) {
    for (size_t i = 0; a.board_node != id && i <= a.graph().nodes.size(); ++i)
      key(a, SDLK_RIGHT);
    require(a.board_node == id, "Node not reachable by keyboard");
  };
  auto pin = [&](PortRef port) {
    visit(port.node);
    const auto* n = a.graph().find(port.node);
    for (int i = 0; a.board_pin() != port && i <= input_count(*n) + output_count(*n); ++i)
      key(a, SDLK_DOWN);
    require(a.board_pin() == port, "Port not reachable by keyboard");
  };
  auto start = [&](NodeId source) {
    key(a, SDLK_W);
    pin({source, Side::Out, 0});
    key(a, SDLK_RETURN);
    require(a.draft && a.draft->fixed.node == source, "Output did not start wire");
  };
  auto connect_to = [&](NodeId dest, int slot) {
    pin({dest, Side::In, slot});
    key(a, SDLK_RETURN);
  };
  auto wire = [&](NodeId source, NodeId dest, int slot) {
    start(source);
    connect_to(dest, slot);
    const auto* e = a.graph().edge_into({dest, Side::In, slot});
    require(!a.draft && e && e->from.node == source, "Keyboard wire did not commit");
  };
  start(A);
  pin({sub, Side::In, 0});
  snapshot(0);
  key(a, SDLK_ESCAPE);
  require(!a.draft && a.graph().edges.empty(), "Cancel committed wire");
  wire(A, sub, 0);
  start(B); connect_to(sub, 0);
  require(a.draft && a.graph().edges.size() == 1 && a.graph().edges.front().from.node == A,
          "Occupied input overwritten");
  key(a, SDLK_ESCAPE);
  wire(B, sub, 1); wire(sub, relu, 0); wire(relu, add, 1); wire(add, hi, 0);
  wire(A, small, 0); wire(relu, small, 1); wire(small, lo, 0); wire(B, rb, 0); wire(rb, add, 0);
  key(a, SDLK_SPACE);
  require(a.s.verdict && a.s.verdict->passed == 4 && a.s.sample == 4 && a.s.verdict->edges == 10,
          "Keyboard check should reach first counterexample 5");
  require(a.notice.empty() && !a.can_restore, "Stale wire rejection obscures the inspection result");
  snapshot(1);
  pin({add, Side::In, 0});
  auto bad_wire = a.graph().edge_into(*a.board_pin())->id;
  key(a, SDLK_LEFTBRACKET);
  require(a.s.sample == 3 && evaluate(a.graph(), a.s.puzzle.cases[3].inputs).wire.at(bad_wire) == 4,
          "Keyboard case 4 signal");
  key(a, SDLK_RIGHTBRACKET);
  require(a.s.sample == 4 && evaluate(a.graph(), a.s.puzzle.cases[4].inputs).wire.at(bad_wire) == 0,
          "Keyboard case 5 signal");
  snapshot(2);
  key(a, SDLK_DELETE);
  require(a.graph().edges.size() == 9 && !a.graph().edge_into({add, Side::In, 0}),
          "Delete on input should disconnect only that wire");
  key(a, SDLK_Z, SDL_KMOD_GUI);
  require(a.graph().edge_into({add, Side::In, 0})->id == bad_wire, "Wire undo did not restore identity");
  visit(rb);
  require(!a.board_pin(), "Node body expected");
  key(a, SDLK_RETURN);
  require(a.selection.contains(rb), "Enter did not select focused body");
  for (NodeId fixed : {A, hi}) {
    visit(fixed);
    key(a, SDLK_RETURN, SDL_KMOD_SHIFT);
    require(a.node_id == rb && a.selection.size() == 1 && a.selection.contains(rb),
            "Shift-Enter on a fixed terminal changed the edit selection");
  }
  visit(rb);
  key(a, SDLK_DELETE);
  require(!a.graph().find(rb) && a.graph().edges.size() == 8, "Keyboard deletion failed");
  start(B); pin({add, Side::In, 0}); snapshot(3); key(a, SDLK_RETURN);
  key(a, SDLK_SPACE);
  require(a.s.passed() && a.s.verdict->edges == 9 && a.graph().operation_count() == 4,
          "Keyboard-only repair did not pass 6/6");
  require(a.notice.empty() && !a.can_restore, "Stale deletion undo action obscures the repaired board");
  snapshot(4);
  printf("[keyboard] empty → 4/6 case 5 → 6/6, 9 wires; SDL key events only\n");
}
void trace_journey(Editor& a, Draw& draw, const std::map<int, std::string>& shots) {
  // Exercise the decoder relative to the relocated executable in both slices of the ZIP.
  for (const auto& song : load_album())
    require(!song.empty(), "Missing or truncated music in the game bundle");
  a.s.guide = false;  // Exercise normal playback. campaign_test covers the slower guided clock.
  auto snapshot = [&](int i) { frame(a, draw, shots.contains(i) ? shots.at(i) : ""); };
  const auto g = a.graph();
  for (auto& c : a.s.puzzle.cases) {
    ExecutionTrace t(g, c.inputs);
    auto full = t.at(g, t.last);
    auto reference = evaluate(g, c.inputs);
    require(t.last == 4 && full.node == reference.node && full.ports == reference.ports &&
                full.wire == reference.wire && full.output == reference.output,
            "Trace changed verdict");
    require(t.at(g, 0).node.size() == 2 && t.at(g, 1).node.size() == 4, "Independent layer order");
  }
  for (auto name : {"place", "plug", "pick", "cancel", "remove", "connect", "swap", "reject", "restore", "layer1", "blocked", "waiting", "miss",
                    "output", "pass", "save"}) {
    auto samples = cue_samples(name, 100);
    require(!samples.empty() && cue_samples(name, 0).empty(), "Missing cue or mute");
    for (auto v : samples) require(std::isfinite(v) && std::abs(v) < 1, "Clipped cue");
  }
  require(cue_samples("waiting", 100) != cue_samples("miss", 100) &&
              cue_samples("waiting", 100) != cue_samples("blocked", 100),
          "Missing connections sounded like wrong answers or inactive gates");
  key(a, SDLK_SPACE);
  snapshot(0);
  auto hi = io_node(g, "hi");
  click(a, a.screen(anchor(*g.find(hi))));
  require(a.playback && a.playback->step == 4 && a.playback->node == hi && a.playback->upstream.size() == 7,
          "Output path");
  snapshot(1);
  key(a, SDLK_LEFT);
  require(a.playback->step == 3 && !a.playback->trace.at(g, 3).output.at("hi"), "Rewind output");
  auto rb = g.nodes.back().id;
  click(a, a.screen(anchor(*g.find(rb))));
  require(a.playback->step == 1 && a.playback->trace.at(g, 1).node.at(rb) == 0, "Blocked ReLU");
  snapshot(2);
  // Command and Control are both zoom modifiers. Key-down arrives before the wheel event.
  auto camera = a.s.camera;
  Pt zoom_at = a.screen(anchor(*g.find(rb)));
  for (auto modifier : {SDLK_LGUI, SDLK_RGUI, SDLK_LCTRL, SDLK_RCTRL}) {
    const auto mod = modifier == SDLK_LGUI || modifier == SDLK_RGUI ? SDL_KMOD_GUI : SDL_KMOD_CTRL;
    key(a, modifier, mod);
    a.wheel(zoom_at, 0, 1, mod);
    auto after = a.screen(anchor(*g.find(rb)));
    require(a.playback && a.playback->node == rb && a.playback->step == 1 &&
                a.s.camera.z > camera.z && std::hypot(after.x - zoom_at.x, after.y - zoom_at.y) < .01,
            "Modified zoom closed the calculation or lost the cursor anchor");
    a.s.camera = camera;
  }
  key(a, SDLK_LEFTBRACKET);
  require(a.playback->node == rb && a.playback->trace.at(g, 1).node.at(rb) == 4, "Lost probe on case change");
  snapshot(3);
  key(a, SDLK_RIGHTBRACKET);
  auto b = a.dock_box();
  drag(a, {b.x + 28, b.y + 64}, {b.x + b.w + 80, b.y + 64});
  require(!a.playback->scrubbing && a.playback->step == 4, "Scrub release");
  drag(a, {b.x + b.w - 14, b.y + 63}, {b.x + 20, b.y + 63});
  require(!a.playback->scrubbing && a.playback->step == 0, "Right half of the last knob was inert");
  drag(a, {b.x + 14, b.y + 63}, {b.x + b.w - 20, b.y + 63});
  require(!a.playback->scrubbing && a.playback->step == 4, "Left half of the first knob was inert");
  click(a, a.screen(path(g, g.edges.back()).mid));
  require(a.playback->wire == g.edges.back().id, "Wire probe");
  key(a, SDLK_HOME);
  key(a, SDLK_SPACE);
  auto& v = *a.playback;
  auto start = v.updated;
  require(!v.tick(start + 419999999) && v.tick(start + 420000000) && v.step == 1, "Playback boundary");
  require(v.tick(start + 1680000000) && !v.playing && v.step == 4, "Playback completion");
  v.toggle(start);
  v.toggle(start + 210000000);
  require(!v.playing && v.progress() == .5f && v.step == 0, "Pause reset the playhead");
  auto inspected = v.wire;
  key(a, SDLK_LEFTBRACKET);
  require(a.s.sample == 3 && !v.playing && v.progress() == .5f && v.step == 0 && v.wire == inspected &&
              v.trace.values.wire.at(inspected) == 4, "Case switch rewound the wire or retained the prior value");
  key(a, SDLK_RIGHTBRACKET);
  require(v.trace.values.wire.at(inspected) == 0, "Returning to case five left a stale wire value");
  v.toggle(start + 1000000000);
  click_control(a, "case-4");
  require(v.playing && v.progress() == .5f, "Selecting the current case interrupted replay");
  v.cycle_speed(start + 1105000000);
  require(v.speed == 2 && v.progress() == .75f, "Speed change jumped backward");
  require(v.tick(start + 1157500000) && v.step == 1 && v.progress() == 0, "Resume lost fractional time");
  v.tick(start + 1262500000);
  key(a, SDLK_LEFTBRACKET);
  require(!v.playing && v.step == 1 && v.progress() == .5f && v.speed == 2 && v.wire == inspected &&
              v.trace.values.wire.at(inspected) == 4, "Changing case during replay failed to pause in place");
  key(a, SDLK_RIGHTBRACKET);
  v.cycle_speed(start + 1300000000);
  require(v.speed == .5f && v.reaction() == .5f, "Changing speed while paused moved the gate");
  v.toggle(start + 1400000000);
  v.cycle_speed(start + 1452500000);
  require(v.speed == 1 && v.reaction() == .75f, "Changing speed rescaled the pulse already in flight");
  v.seek(0);
  v.toggle(start + 1600000000);
  require(v.tick(start + 2492500000) && v.step == 2 && v.reaction() == .25f && v.progress() == .125f,
          "A late frame restarted the gate instead of using the time since the layer boundary");
  v.seek(1);
  require(v.reaction() == 0 && !v.playing, "Seeking retained the old gate pulse");
  key(a, SDLK_ESCAPE);
  require(!a.playback && g == a.graph() && !a.s.history.can_undo(), "Playback mutated circuit");
  a.board_node = hi;
  key(a, SDLK_W);
  key(a, SDLK_RETURN);
  require(a.playback && a.playback->node == hi, "Enter on a checked output did not open the probe");
  key(a, SDLK_ESCAPE);
  require(!a.playback && a.keyboard_focus && a.focus == "board" && a.board_node == hi, "Lost output focus");
  click(a, a.screen(anchor(*g.find(rb))));
  click_control(a, "trace");
  auto enabled = [&](const std::string& id) {
    a.setup_controls();
    return std::any_of(a.controls.begin(), a.controls.end(), [&](const Control& c) { return c.id == id && c.enabled; });
  };
  require(!enabled("trace-prev") && enabled("trace-next"), "Unexpected start controls");
  key(a, SDLK_UP);
  require(a.playback->node == rb, "Up did not begin at the last node");
  key(a, SDLK_ESCAPE);
  require(a.focus == "board" && a.keyboard_focus && a.board_node == rb, "Mouse-opened trace lost keyboard inspection");
  click_control(a, "trace");
  a.keyboard_focus = true;
  key(a, SDLK_KP_ENTER);
  require(a.playback->playing, "Keypad Enter ignored the focused replay button");
  a.playback->updated = SDL_GetTicksNS();
  require(draw.acquire(), "Offscreen replay target");
  a.render(draw, a.playback->updated + 4 * uint64_t(Playback::layer_ns));
  draw.present({});
  require(!a.playback->playing && a.playback->step == 4 &&
              std::any_of(a.controls.begin(), a.controls.end(), [](const Control& c) {
                return c.id == "trace-next" && !c.enabled;
              }), "Last frame retained stale transport controls");
  key(a, SDLK_END);
  require(enabled("trace-prev") && !enabled("trace-next"), "Unexpected end controls");
  key(a, SDLK_HOME);
  click_control(a, "trace-rate");
  click_control(a, "trace-next");
  require(a.playback->speed == 2 && a.playback->step == 1, "Playback controls");
  a.setup_controls();
  auto label_is = [&](const char* id, const char* label) {
    return std::any_of(a.controls.begin(), a.controls.end(), [&](const Control& c) {
      return c.id == id && c.label == label;
    });
  };
  require(label_is("trace-rate", a.s.text("Speed 2×  →  0.5×", "재생 속도 2×  →  0.5×")) &&
              label_is("trace-seek", a.s.text("Step  1 / 4  ·  ← →", "단계 이동  1 / 4  ·  ← →")),
          "Playback hints disagree with the selected layer or next rate");
  click(a, a.screen(anchor(*g.find(rb))));
  drag(a, {220, 160}, {250, 180});
  drag(a, {250, 180}, {220, 160});
  require(a.playback && a.playback->node == rb, "Panning cleared probe");
  click_control(a, "cost");
  require(a.playback && a.playback->step == 1 && a.playback->node == rb, "Wire count closed probe");
  key(a, SDLK_ESCAPE);
  require(a.selection.contains(rb) && a.node_id == rb, "Opening replay lost editing selection");
  click_control(a, "trace");
  SDL_Event lost{};
  lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  deliver(a, lost);
  require(!a.playback, "Focus loss");
  fix(a, draw, {});
  click_control(a, "trace");
  key(a, SDLK_END);
  snapshot(4);
  require(a.playback && a.s.passed(), "Inspect solved circuit");
  a.undo();
  require(!a.playback && !a.s.current(), "Stale replay after undo");
  a.inspect();
  require(a.s.verdict->cases[a.s.sample].waiting, "Missing input");
  click_control(a, "trace");
  key(a, SDLK_END);
  require(!a.playback->trace.values.output.at("hi"), "Missing signal became zero");
  a.focus="capture";
  a.keyboard_focus=true;
  key(a,SDLK_RETURN);
  require(a.crop && !a.playback, "Capture included replay");
}
}  // namespace

int replay(const std::string& preset, const std::string& fixture_dir, int sample, bool check,
           const std::string& script, const std::string& shot, const std::map<int, std::string>& shots,
           const std::string& crop_png) {
  @autoreleasepool {
    check_background();
    if (!SDL_Init(SDL_INIT_EVENTS) || !TTF_Init())
      throw std::runtime_error(SDL_GetError());
    struct Shutdown {
      ~Shutdown() { TTF_Quit(); SDL_Quit(); }
    } shutdown;
    Editor a;
    a.prefs_writable = a.workspace_writable = false;
    const bool campaign_board = preset.empty() && (script.empty() || script == "lobby");
    a.s.start(campaign_board ? campaign().front() : sort2(), a.w, a.h - kHeaderHeight);
    std::string err;
    if (!fixture_dir.empty()) {
      if (!read_session(fixture_dir, a.s, true, err) ||
          (campaign_board && !read_session(fixture_dir, a.s, false, err)))
        throw std::runtime_error("Fixture: " + err);
    }
    require(script != "fix" || preset.empty() || preset == "wrong", "fix requires the wrong preset");
    require(script != "keyboard" || preset.empty() || preset == "empty", "keyboard requires an empty board");
    require(script!="trace"||preset.empty()||preset=="wrong","trace requires the wrong preset");
    setup_preset(a, script == "fix" || script=="trace" ? "wrong" : preset);
    a.s.settings.reduced = true;
    if (sample >= 0)
      a.sample(sample);
    std::unique_ptr<Draw> draw(Draw::offscreen(a.w, a.h, 2));
    if (check)
      key(a, SDLK_SPACE);
    if (script == "lobby") {
      a.has_session = !fixture_dir.empty() && std::filesystem::exists(std::filesystem::path(fixture_dir) / "campaign.json");
      a.open_intro(Intro::Lobby);
    }
    frame(a, *draw, shot);
    if (script == "lobby") {
      auto step = [&](int i) { frame(a, *draw, shots.contains(i) ? shots.at(i) : ""); };
      step(0);
      click_control(a, a.has_session ? "map" : "intro-go");
      require(a.intro && a.intro->view == Intro::Map, "Missing course map");
      step(1);
      if (a.has_session) key(a, SDLK_TAB);
      else {
        // Ask for the hint explicitly instead of relying on the pointer's dwell time.
        const auto locked = std::find_if(a.controls.begin(), a.controls.end(),
                                         [](const auto& c) { return c.id == "open-1-2"; });
        require(locked != a.controls.end() && !locked->enabled, "Second lesson was not locked");
        click(a, locked->box.center());
      }
      step(2);
      click_control(a, a.has_session ? "intro-back" : "open-1-1");
      require(a.intro && a.intro->view == (a.has_session ? Intro::Lobby : Intro::Example),
              "Wrong task preview or resume screen");
      if (a.s.first_example) {
        click_control(a, "intro-go");
        require(a.intro && a.intro->first_visit && a.intro->sample == a.s.first_example,
                "Lost the pending task preview");
      }
      step(3);
      click_control(a, "intro-go");
      require(!a.intro && a.has_session, "Could not enter board");
      step(4);
      click_control(a, "puzzles");
      a.action("lobby");
      require(a.intro && a.intro->view == Intro::Lobby, "Could not return to lobby");
      step(5);
    }
    if(script=="trace")trace_journey(a,*draw,shots);
    if (script == "fix")
      fix(a, *draw, shots);
    if (script == "keyboard")
      keyboard_journey(a, *draw, shots);
    if (!crop_png.empty()) {
      click_control(a, "capture");
      require(a.crop.has_value(), "Capture did not open");
      Box initial=*a.crop;
      drag(a,{initial.x,initial.y},{120,180});
      drag(a,{a.crop->x+a.crop->w,a.crop->y+a.crop->h},{520,390});
      require(a.crop && a.crop->x == 120 && a.crop->y == 180 && a.crop->w == 400 && a.crop->h == 210,
              "Drag did not set the expected crop");
      a.capture_file = crop_png;
      click_control(a, "capture-save");
      require(a.crop_save, "Save button did not request PNG");
      frame(a, *draw);
      require(a.show_capture && draw->capture_written(), "PNG was not ready for export");
    }
    printf("[offscreen] %dx%d pt @2x · SDL video off · AppKit windows 0 · process inactive\n", a.w, a.h);
    return 0;
  }
}
}  // namespace nnc
