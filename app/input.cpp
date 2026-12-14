#include "editor.hpp"
#include "capture.hpp"
#include "edit_command.hpp"

namespace nnc {
bool dispatch_input(Editor& a, const SDL_Event& e, SDL_Keymod mods) {
  if (e.type >= SDL_EVENT_USER && e.type == edit_event_type()) {
    if (e.common.timestamp > a.ignore_before && e.user.code >= 0 && size_t(e.user.code) < edit_commands.size())
      a.action("edit-command", edit_commands[e.user.code]);
    return true;
  }
  // The key that finished text editing belongs to AppKit. A click onto
  // another gate still needs both mouse events to reach the board.
  if (e.type == SDL_EVENT_KEY_DOWN && e.common.timestamp <= a.field_closed_at)
    return true;
  if (e.common.timestamp <= a.ignore_before &&
      (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
       e.type == SDL_EVENT_MOUSE_BUTTON_UP))
    return true;
  if (a.intro && e.type == SDL_EVENT_PINCH_UPDATE) return true;
  if (a.intro && e.type == SDL_EVENT_WINDOW_FOCUS_LOST) a.intro->pressed.clear();
  a.shift = mods & SDL_KMOD_SHIFT;
  switch (e.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      return false;
    case SDL_EVENT_WINDOW_RESIZED: {
      // Only follow a shrinking window when it would cut off an otherwise visible circuit.
      const int width = e.window.data1, height = e.window.data2;
      bool refit = false;
      if ((width < a.w || height < a.h) && width > 0 && height > 88 && !a.crop && !a.editing &&
          a.page == Page::None && a.gesture == Gesture::None && !a.armed && !a.draft && !a.paste) {
        auto b = a.circuit_bounds(a.graph());
        refit = b.x >= 0 && b.y >= 88 && b.x + b.w <= a.w && b.y + b.h <= a.h &&
                (b.x + b.w > width || b.y + b.h > height);
      }
      capture_resize(a, width, height);
      if (a.editing) a.platform->move_field(a.reveal_constant(), float(a.s.camera.z));
      if (refit) a.fit(false);
      break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      if (e.button.button == SDL_BUTTON_LEFT)
        a.down({e.button.x, e.button.y}, e.button.clicks, mods);
      if (e.button.button == SDL_BUTTON_RIGHT && a.page == Page::None && !a.editing) {
        if (a.crop) {
          a.keyboard_focus = false;
          a.mouse = {e.button.x, e.button.y};
          capture_context(a, a.mouse);
        } else if (!a.export_busy)
          a.put_back();
      }
      break;
    case SDL_EVENT_MOUSE_MOTION:
      a.move({e.motion.x, e.motion.y}, e.motion.timestamp);
      break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
      if (e.button.button == SDL_BUTTON_LEFT) a.up({e.button.x, e.button.y}, e.button.timestamp);
      break;
    case SDL_EVENT_MOUSE_WHEEL:
      a.wheel({e.wheel.mouse_x, e.wheel.mouse_y}, e.wheel.x, e.wheel.y, mods);
      break;
    case SDL_EVENT_PINCH_UPDATE:
      if (a.page == Page::None && !a.editing && !a.crop && !a.export_busy && a.on_board(a.mouse))
        a.zoom(a.mouse, e.pinch.scale);
      break;
    case SDL_EVENT_KEY_DOWN:
      if (!e.key.repeat)
        a.key(e.key.key, e.key.mod);
      break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
      if (a.crop) capture_interrupt(a);
      else if (!a.editing && a.page == Page::None) a.cancel();
      break;
  }
  return true;
}
}  // namespace nnc
