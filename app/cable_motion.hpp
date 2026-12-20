#pragma once

#include "gates.hpp"
#include <cstdint>
#include <span>

namespace nnc {

// Pins bound the flexible runs, starting at the end of the rigid output lead.
// The final pin is the input lead's start, or the held tip of a loose cable.
// Positions, velocities and returned geometry are in board units.
class CableMotion {
 public:
  Route sample(const Route& rest, std::span<const Pt> pins, uint64_t now_ns);
  bool settled() const { return settled_; }

 private:
  struct Support {
    Pt target;
    Pt lag{};       // Displacement of the following mass relative to this support.
    Pt velocity{};  // Velocity of the mass, in board units per second.
  };
  std::vector<Support> supports_;
  uint64_t last_ns_ = 0;
  bool settled_ = true;
};
}  // namespace nnc
