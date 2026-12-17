#pragma once
#include <filesystem>
#include <string>

namespace nnc {
// SDL paths are UTF-8. Never round-trip a Windows path through the system code page.
inline std::filesystem::path native_path(const std::string& bytes) {
  return std::filesystem::path(std::u8string(bytes.begin(), bytes.end()));
}
inline std::string utf8_path(const std::filesystem::path& path) {
  auto bytes = path.u8string();
  return {bytes.begin(), bytes.end()};
}
}  // namespace nnc
