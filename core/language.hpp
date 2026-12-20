#pragma once

namespace nnc {
enum class Language { English, Korean };

// Only select authored text. Names and labels entered by players stay in the graph.
template <typename T>
constexpr T localized(Language language, T english, T korean) {
  return language == Language::Korean ? korean : english;
}
}  // namespace nnc
