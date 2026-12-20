#pragma once
#include <array>
#include <cstddef>

namespace nnc {
// Menu numbers are one-based. Zero follows the stage.
enum class Track { Theme, Add, Sub, Relu, Bias, Gain, Sort, Xor, Count };
struct Song {
  const char* title;
  const char* file;
  size_t frames;
};
inline constexpr std::array<Song, size_t(Track::Count)> songs{{
    {"Crossed Wires", "01-Crossed-Wires", 3072000},
    {"One More!", "02-One-More", 1440000},
    {"Now You Don't", "03-Now-You-Dont", 1843200},
    {"Mind the Step", "04-Mind-the-Step", 1440000},
    {"Two Floors Down", "05-Two-Floors-Down", 1920000},
    {"Time and a Half", "06-Time-and-a-Half", 1536000},
    {"Swap Meet", "07-Swap-Meet", 1474560},
    {"Just One", "08-Just-One", 1536000},
}};
}  // namespace nnc
