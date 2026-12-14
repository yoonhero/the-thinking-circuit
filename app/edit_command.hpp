#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <string_view>

namespace nnc {
// A menu choice joins the same FIFO as board clicks and keys. No responder or editor owns this payload.
inline constexpr std::array<const char*, 7> edit_commands{
    "undo", "redo", "cut", "copy", "paste", "duplicate", "selectAll"};
inline Uint32 edit_event_type() {
  static const Uint32 type = SDL_RegisterEvents(1);
  return type;
}
inline bool post_edit_command(std::string_view command) {
  for (size_t i = 0; i < edit_commands.size(); ++i) {
    if (command != edit_commands[i]) continue;
    SDL_Event event{};
    event.type = edit_event_type();
    event.user.code = static_cast<Sint32>(i);
    return event.type && SDL_PushEvent(&event);
  }
  return false;
}
}  // namespace nnc
