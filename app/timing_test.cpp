// Synthetic timestamps exercise attribution and CSV rules; this test creates no display measurements.
#include "timing.hpp"
#include <algorithm>
#include <cstdio>
#include <sstream>
#include <stdexcept>

using namespace nnc;
namespace {
void require(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}
void input_frames() {
  Editor a;
  auto puzzle = neuron();
  puzzle.cases = {{{{"x", 1}}, {{"y", 1}}}, {{{"x", -2}}, {{"y", 0}}}};
  a.s.start(puzzle, a.w, a.h);
  a.s.camera = {0, 0, 1};
  a.workspace_writable = false;
  Graph g = a.graph();
  auto wire = connect(g, {io_node(g, "x"), Side::Out, 0}, {io_node(g, "y"), Side::In, 0});
  require(wire.ok(), "timing fixture wire");
  auto gate = add_node(wire.graph, Kind::Relu, 400, 250);
  a.s.history = History(gate.graph);

  TimingInputs timing;
  Uint64 clock = 1000;
  auto frame = [&](SDL_WindowFlags flags = SDL_WINDOW_INPUT_FOCUS) {
    return timing.submitted(a, ++clock, flags);
  };
  auto key = [&](SDL_Keycode k, bool repeat = false) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.timestamp = ++clock;
    e.key.key = k;
    e.key.repeat = repeat;
    require(timing.dispatch(a, e, SDL_KMOD_NONE), "key dispatch failed");
    return clock;
  };
  auto pointer = [&](SDL_EventType type, Pt p) {
    SDL_Event e{};
    e.type = type;
    e.common.timestamp = ++clock;
    if (type == SDL_EVENT_MOUSE_MOTION) {
      e.motion.x = p.x;
      e.motion.y = p.y;
    } else {
      e.button.button = SDL_BUTTON_LEFT;
      e.button.x = p.x;
      e.button.y = p.y;
    }
    require(timing.dispatch(a, e, SDL_KMOD_NONE), "pointer dispatch failed");
    return clock;
  };
  auto row = frame();
  require(!row.check_id && !row.check_input_ns && row.board_visible && row.passed == -1, "initial verdict");
  Pt body = a.screen(anchor(*a.graph().find(gate.id)));
  pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, body);
  pointer(SDL_EVENT_MOUSE_MOTION, {body.x + 1, body.y});
  require(frame().input_last_ns == 0, "sub-threshold motion counted");
  pointer(SDL_EVENT_MOUSE_MOTION, {body.x + 12, body.y});
  auto last = pointer(SDL_EVENT_MOUSE_MOTION, {body.x + 21, body.y});
  pointer(SDL_EVENT_MOUSE_MOTION, {body.x + 21, body.y});
  row = frame();
  require(row.drag_id == 1 && row.input_last_ns == last, "motion did not match final changed position");
  require(!frame().input_last_ns, "drag timestamp reused on idle frame");
  pointer(SDL_EVENT_MOUSE_MOTION, {body.x + 45, body.y});
  key(SDLK_ESCAPE);
  require(!frame().input_last_ns && a.graph() == gate.graph, "cancelled preview was timed");
  pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, body);
  last = pointer(SDL_EVENT_MOUSE_MOTION, {body.x + 27, body.y});
  pointer(SDL_EVENT_MOUSE_BUTTON_UP, {body.x + 27, body.y});
  row = frame();
  require(row.drag_id == 2 && row.input_last_ns == last, "committed position lost drag timestamp");

  last = key(SDLK_SPACE);
  row = frame();
  require(row.check_id == 1 && row.check_input_ns == last && row.sample == 2 &&
              row.first_counterexample == 2 && row.passed == 1 && row.total == 2, "wrong inspected frame");
  key(SDLK_SPACE, true);
  require(frame().check_id == 1, "repeated key counted");
  row = frame(SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_OCCLUDED);
  require(!row.board_visible, "occluded window was counted");
  require(!frame(0).board_visible, "unfocused window was counted");
  a.s.settings.reduced = true;
  a.page = Page::Settings;
  key(SDLK_SPACE);
  row = frame();
  require(!row.board_visible && row.check_id == 1, "covered input counted");
  a.page = Page::None;
  a.sample(0);
  require(frame().sample == 1, "reset frame did not expose its displayed case");
  a.setup_controls();
  auto it = std::find_if(a.controls.begin(), a.controls.end(), [](const Control& c) { return c.id == "check"; });
  require(it != a.controls.end(), "missing check button");
  last = pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, it->box.center());
  row = frame();
  require(row.check_id == 2 && row.check_input_ns == last && row.sample == 2 && row.board_visible,
          "check button not attributed to source event");
  auto follow = frame();
  require(follow.check_id == row.check_id && follow.check_input_ns == row.check_input_ns,
          "next frame lost inspection on dropped drawable");

  for (auto cancellation : {SDL_EVENT_KEY_DOWN, SDL_EVENT_WINDOW_FOCUS_LOST}) {
    const auto before = a.s.history.now();
    const auto home = a.screen(anchor(*before.find(gate.id)));
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, home);
    pointer(SDL_EVENT_MOUSE_MOTION, {home.x + 20, home.y});
    pointer(SDL_EVENT_MOUSE_MOTION, home);
    SDL_Event event{};
    event.type = cancellation;
    event.common.timestamp = ++clock;
    if (cancellation == SDL_EVENT_KEY_DOWN) event.key.key = SDLK_ESCAPE;
    require(timing.dispatch(a, event, SDL_KMOD_NONE), "cancellation dispatch failed");
    require(a.s.history.now() == before && !frame().input_last_ns,
            "cancelled return-to-origin drag was timed");
  }
}
void callbacks() {
  PresentationLog log;
  FrameTiming f;
  f.begin_ns = 12;
  auto a = log.submit(f);
  f.begin_ns = 20;
  auto b = log.submit(f);
  f.begin_ns = 27;
  auto c = log.submit(f);
  log.complete(b, 52);
  log.complete(c, 0);  // Metal reported a drawable without a positive presentedTime.
  require(!log.drain(std::chrono::milliseconds(0)), "missing handler reported complete");
  std::ostringstream partial;
  log.write(partial);
  require(partial.str().find("\n0,0,12,0,") != std::string::npos, "timed-out submission lost");
  log.complete(a, 37);
  require(log.drain(std::chrono::milliseconds(0)), "completed handlers timed out");
  std::ostringstream complete;
  log.write(complete);
  auto csv = complete.str();
  require(csv.find("\n0,0,12,37,") < csv.find("\n1,0,20,52,") &&
              csv.find("\n2,0,27,0,") != std::string::npos, "presentation paired with wrong frame");
}
}  // namespace
int main() {
  try {
    require(SDL_Init(SDL_INIT_EVENTS), SDL_GetError());
    input_frames();
    callbacks();
    require(!SDL_WasInit(SDL_INIT_VIDEO), "timing regression initialized video");
    SDL_Quit();
    return 0;
  } catch (const std::exception& e) {
    fprintf(stderr, "%s\n", e.what());
    return 1;
  }
}
