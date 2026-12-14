#include "timing.hpp"

namespace nnc {
bool TimingInputs::dispatch(Editor& a, const SDL_Event& event, SDL_Keymod mods) {
  const auto checks_before = a.inspection_count;
  const bool moving_before = a.gesture == Gesture::Move;
  const Node* previous = event.type == SDL_EVENT_MOUSE_MOTION && moving_before
                             ? a.graph().find(a.node_id) : nullptr;
  const double previous_x = previous ? previous->x : 0;
  const double previous_y = previous ? previous->y : 0;
  const bool was_drag = previous != nullptr;
  const bool keep_running = dispatch_input(a, event, mods);

  if (a.inspection_count != checks_before) {
    ++check_id;
    check_input_ns = event.common.timestamp;
  }
  if (a.gesture != Gesture::Move) {
    active_drag_id = 0;
    if (moving_before && !(event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT))
      motion.reset();  // Cancellation can restore the same coordinates as the last pending motion.
  } else if (was_drag && a.preview) {
    const Node* n = a.preview->find(a.node_id);
    if (n && (n->x != previous_x || n->y != previous_y)) {
      if (!active_drag_id) active_drag_id = ++last_drag_id;
      motion = Motion{active_drag_id, event.motion.timestamp, n->id, n->x, n->y};
    }
  }
  return keep_running;
}

FrameTiming TimingInputs::submitted(const Editor& a, Uint64 begin, SDL_WindowFlags flags) {
  FrameTiming row;
  row.begin_ns = begin;
  row.board_visible = (flags & SDL_WINDOW_INPUT_FOCUS) &&
                      !(flags & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)) &&
                      a.page == Page::None && !a.crop && !a.definition_edit && !a.export_busy &&
                      !a.editing && !a.searching && a.s.folded.empty() && a.backdrop_opacity(SDL_GetTicks()) == 0;
  if (motion) {
    // A release can commit this position, while Esc or an undo in the same poll can discard it.
    const auto* n = a.graph().find(motion->node);
    if (n && n->x == motion->x && n->y == motion->y) {
      row.input_last_ns = motion->ns;
      row.drag_id = motion->id;
    }
    motion.reset();
  }
  row.check_id = check_id;
  row.check_input_ns = check_input_ns;
  row.sample = a.s.sample + 1;
  row.total = int(a.s.puzzle.cases.size());
  if (a.s.verdict && a.s.current()) {
    row.passed = a.s.verdict->passed;
    if (auto first = a.s.verdict->first_counterexample) row.first_counterexample = int(*first + 1);
  }
  return row;
}

size_t PresentationLog::submit(FrameTiming row) {
  std::lock_guard guard(lock);
  frames.push_back(row);
  ++pending;
  return frames.size() - 1;
}

void PresentationLog::complete(size_t slot, Uint64 presented_ns) {
  std::lock_guard guard(lock);
  frames.at(slot).presented_ns = presented_ns;
  if (!--pending) changed.notify_all();
}

bool PresentationLog::drain(std::chrono::milliseconds timeout) {
  std::unique_lock guard(lock);
  return changed.wait_for(guard, timeout, [&] { return pending == 0; });
}

void PresentationLog::write(std::ostream& stream) {
  std::lock_guard guard(lock);
  stream << "frame,input_last_ns,begin_ns,presented_ns,drag_id,check_id,check_input_ns,case,"
            "first_cx,passed,total,board_visible\n";
  for (size_t i = 0; i < frames.size(); ++i) {
    const auto& f = frames[i];
    stream << i << ',' << f.input_last_ns << ',' << f.begin_ns << ',' << f.presented_ns << ','
           << f.drag_id << ',' << f.check_id << ',' << f.check_input_ns << ',' << f.sample << ','
           << f.first_counterexample << ',' << f.passed << ',' << f.total << ',' << f.board_visible << '\n';
  }
}
}  // namespace nnc
