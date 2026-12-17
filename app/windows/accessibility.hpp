#pragma once
#include "platform.hpp"

namespace nnc {
// The OS may hold a reference after the SDL window closes. Only the attached
// object knows the HWND. Actions cross into the game through local SDL events.
class AccessibleControls {
  struct Provider;
  Provider* provider = nullptr;

 public:
  explicit AccessibleControls(SDL_Window*);
  ~AccessibleControls();
  AccessibleControls(const AccessibleControls&) = delete;
  AccessibleControls& operator=(const AccessibleControls&) = delete;
  void update(const std::vector<Control>& controls, const std::string& focus, Language, int w, int h);
  std::string take(const SDL_Event& event);
};
}  // namespace nnc
