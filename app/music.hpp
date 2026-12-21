#pragma once
#include <array>
#include <cstddef>

namespace nnc {
// Snap Fit 2. Resource IDs stay separate from the titles shown to players.
// Menu numbers are one-based. Zero follows the stage.
enum class Track { Theme, Add, Sub, Relu, Bias, Gain, Sort, Xor, Count };
struct Song {
  const char* title;
  const char* file;
  size_t frames;
};
inline constexpr std::array<Song, size_t(Track::Count)> songs{{
    {"Snap Fit", "01-Crossed-Wires", 3072000},
    {"Plus One", "02-One-More", 1440000},
    {"Cut Here", "03-Now-You-Dont", 1843200},
    {"On or Off", "04-Mind-the-Step", 1440000},
    {"Shift Key", "05-Two-Floors-Down", 1920000},
    {"Stretch Test", "06-Time-and-a-Half", 1536000},
    {"Crossbar", "07-Swap-Meet", 1474560},
    {"Either Side", "08-Just-One", 1536000},
}};
}  // namespace nnc
