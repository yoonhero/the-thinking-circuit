#pragma once
#include "editor.hpp"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <ostream>
#include <vector>

namespace nnc {
struct FrameTiming {
  Uint64 input_last_ns = 0, begin_ns = 0, presented_ns = 0;
  Uint64 drag_id = 0, check_id = 0, check_input_ns = 0;
  int sample = 0, first_counterexample = 0, passed = -1, total = 0;
  bool board_visible = false;
};

// Only used during a CSV run. Input still passes through the normal workbench handlers.
class TimingInputs {
 public:
  bool dispatch(Editor&, const SDL_Event&, SDL_Keymod);
  FrameTiming submitted(const Editor&, Uint64 begin, SDL_WindowFlags);

 private:
  Uint64 last_drag_id = 0, active_drag_id = 0, check_id = 0, check_input_ns = 0;
  struct Motion { Uint64 id, ns; NodeId node; double x, y; };
  std::optional<Motion> motion;
};

// Metal's presented handlers can finish off-thread and out of submission order.
class PresentationLog {
 public:
  size_t submit(FrameTiming);
  void complete(size_t slot, Uint64 presented_ns);
  bool drain(std::chrono::milliseconds timeout);
  void write(std::ostream&);

 private:
  std::mutex lock;
  std::condition_variable changed;
  std::vector<FrameTiming> frames;
  size_t pending = 0;
};
}  // namespace nnc
