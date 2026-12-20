#pragma once
#include <array>

#include "judge.hpp"

namespace nnc::exhibit {
using Rows = std::array<int, 5>;
inline constexpr std::array<Rows, 10> glyphs{{{7, 5, 5, 5, 7},
                                              {2, 6, 2, 2, 7},
                                              {7, 1, 7, 4, 7},
                                              {7, 1, 7, 1, 7},
                                              {5, 5, 7, 1, 1},
                                              {7, 4, 7, 1, 7},
                                              {7, 4, 7, 5, 7},
                                              {7, 1, 1, 1, 1},
                                              {7, 5, 7, 5, 7},
                                              {7, 5, 7, 1, 7}}};
inline constexpr Rows bridge{5, 5, 7, 5, 5};
inline bool active(const std::string& id) { return id == "S-1" || id == "S-2"; }
inline bool lit(const Rows& r, int i) { return r[i / 3] & (4 >> (i % 3)); }
Rows rows(const Case&);
Case example(const std::string& id, const Rows&);
const Puzzle& level(const std::string& id);
Graph board(const std::string& id);
}  // namespace nnc::exhibit
