#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

namespace nnc {
inline void configure_windows_input() {
  // Request SDL_EVENT_TEXT_EDITING before initializing video. Windows still owns the candidate list.
  SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
}
// Windows reports pointer coordinates in pixels. Reserve at least the original
// 1100 x 720 logical play area, even on a small monitor with large system text.
inline float display_scale(SDL_Window* window, int w, int h) {
  return std::max(.25f, std::min({SDL_GetWindowDisplayScale(window), w / 1100.f, h / 720.f}));
}
inline void logical_input(SDL_Event& e, float density) {
  // Windows convention for redo. Keep Ctrl+Shift+Z working as well.
  if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_Y && (e.key.mod & SDL_KMOD_CTRL)) {
    e.key.key = SDLK_Z;
    e.key.mod |= SDL_KMOD_SHIFT;
  } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
    e.button.x /= density;
    e.button.y /= density;
  } else if (e.type == SDL_EVENT_MOUSE_MOTION) {
    e.motion.x /= density;
    e.motion.y /= density;
  } else if (e.type == SDL_EVENT_MOUSE_WHEEL) {
    e.wheel.mouse_x /= density;
    e.wheel.mouse_y /= density;
  } else if (e.type == SDL_EVENT_WINDOW_RESIZED) {
    e.window.data1 = std::lround(e.window.data1 / density);
    e.window.data2 = std::lround(e.window.data2 / density);
  }
}
}  // namespace nnc
