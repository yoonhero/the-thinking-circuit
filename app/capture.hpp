#pragma once
#include "editor.hpp"

namespace nnc {
void capture_action(Editor&, const std::string& id, const std::string& value);
void capture_controls(Editor&, Uint64 now_ms);
void present_capture(Editor&, Draw&);
void draw_capture(Editor&, Draw&);
void draw_thumbnail(Editor&, Draw&, Uint64 now_ms);
void capture_context(Editor&, Pt);
void capture_down(Editor&, Pt);
void capture_move(Editor&, Pt);
void capture_interrupt(Editor&);
void capture_resize(Editor&, int width, int height);
bool capture_key(Editor&, SDL_Keycode, SDL_Keymod);
}  // namespace nnc
