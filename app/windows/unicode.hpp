#pragma once
#include <utf8proc.h>
#include <cstdlib>
#include <string>
#include <vector>

namespace nnc {
inline std::string normalized(const std::string& text, bool fold = false) {
  utf8proc_uint8_t* data = nullptr;
  auto options = utf8proc_option_t(UTF8PROC_STABLE | UTF8PROC_COMPOSE | (fold ? UTF8PROC_CASEFOLD : 0));
  auto size =
      utf8proc_map(reinterpret_cast<const utf8proc_uint8_t*>(text.data()), text.size(), &data, options);
  if (size < 0) return {};
  std::string result(reinterpret_cast<char*>(data), size);
  std::free(data);
  return result;
}
// Byte positions, including the end, for selection, truncation and backspace.
inline std::vector<size_t> boundaries(const std::string& text) {
  std::vector<size_t> offsets;
  int32_t previous = 0, state = 0;
  for (size_t i = 0; i < text.size();) {
    int32_t cp;
    auto n = utf8proc_iterate(reinterpret_cast<const uint8_t*>(text.data() + i), text.size() - i, &cp);
    if (!i || utf8proc_grapheme_break_stateful(previous, cp, &state)) offsets.push_back(i);
    previous = cp;
    i += n > 0 ? n : 1;
  }
  offsets.push_back(text.size());
  return offsets;
}
inline std::string trimmed_name(const std::string& text) {
  auto value = normalized(text);
  size_t first = value.size(), end = 0;
  for (size_t i = 0; i < value.size();) {
    int32_t cp;
    auto n = utf8proc_iterate(reinterpret_cast<const uint8_t*>(value.data() + i), value.size() - i, &cp);
    if (n < 0 || !cp) return {};
    auto cat = utf8proc_category(cp);
    if (!(cat >= UTF8PROC_CATEGORY_ZS && cat <= UTF8PROC_CATEGORY_ZP) && !(cp >= 9 && cp <= 13) &&
        cp != 0x85) {
      if (first == value.size()) first = i;
      end = i + n;
    }
    i += n;
  }
  return end ? value.substr(first, end - first) : std::string{};
}
}  // namespace nnc
