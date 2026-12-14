// The same native controls can be hosted in a game window or a detached view.
#pragma once
#import <AppKit/AppKit.h>
#include "platform.hpp"
#include <SDL3/SDL_events.h>
namespace nnc {
// Reconcile SDL's synthetic button-up with the AppKit release from the same drag.
class CocoaLeftButton {
  std::optional<SDL_MouseButtonEvent> pending;
  NSTimeInterval pressed_at = -1, released_at = -1;
 public:
  bool filter(SDL_MouseButtonEvent&, NSEvent*, NSView*);
  std::optional<SDL_MouseButtonEvent> release(NSEvent*, NSView*);
  void cancel();
};
bool write_selection(NSPasteboard*, const Graph&, const std::string& source);
std::optional<CopiedSelection> read_selection(NSPasteboard*);
Platform* create_cocoa_platform(NSView* host, Platform::Action);
}
