#pragma once
#include <map>
#include <string>

namespace nnc {
// The board identifies its controls by SF Symbol name. Draw our own 24-unit paths on Windows.
inline std::string control_svg(const std::string& name) {
  static const std::map<std::string, std::string> paths{
      {"viewfinder", "M3 8V3H8M16 3H21V8M21 16V21H16M8 21H3V16"},
      {"cursor", "M4 2L19 14H12L16 21L13 22L9 15L4 19Z"},
      {"globe", "M22 12A10 10 0 1 0 2 12A10 10 0 1 0 22 12M2 12H22M12 2C5 6 5 18 12 22C19 18 19 6 12 2"},
      {"house", "M2 11L12 2L22 11M5 9V21H10V15H14V21H19V9"},
      {"folder", "M2 6V4H9L12 7H22V20H2Z M2 10H22"},
      {"folder.fill", "M2 6V4H9L12 7H22V20H2Z"},
      {"camera", "M2 7H7L9 4H15L17 7H22V20H2Z M16 13A4 4 0 1 0 8 13A4 4 0 1 0 16 13"},
      {"gearshape",
       "M12 2V5M12 19V22M2 12H5M19 12H22M5 5L7 7M17 17L19 19M5 19L7 17M17 7L19 5M19 12A7 7 0 1 0 5 12A7 7 0 "
       "1 "
       "0 19 12M15 12A3 3 0 1 0 9 12A3 3 0 1 0 15 12"},
      {"arrow.up.left.and.arrow.down.right", "M3 10V3H10M3 3L10 10M14 14L21 21M14 21H21V14"},
      {"arrow.down.right.and.arrow.up.left", "M10 3V10H3M3 3L10 10M14 14L21 21M14 21V14H21"},
      {"arrow.uturn.backward", "M9 3L3 9L9 15M3 9H14Q21 9 21 16V20"},
      {"arrow.uturn.forward", "M15 3L21 9L15 15M21 9H10Q3 9 3 16V20"},
      {"arrow.left.arrow.right", "M3 7H21L16 2M21 17H3L8 22"},
      {"lock", "M5 10H19V21H5ZM8 10V7A4 4 0 1 1 16 7V10M12 14V17"},
      {"arrow.left", "M21 12H3L11 4M3 12L11 20"},
      {"arrow.counterclockwise", "M4 3V9H10M4 9A9 9 0 1 1 4 16"},
      {"arrow.right", "M3 12H21L13 4M21 12L13 20"},
      {"checkmark", "M3 12L9 18L21 5"},
      {"xmark", "M4 4L20 20M20 4L4 20"},
      {"return", "M21 5V14H3L9 8M3 14L9 20"},
      {"chevron.left", "M16 3L7 12L16 21"},
      {"chevron.right", "M8 3L17 12L8 21"},
      {"chevron.up", "M3 16L12 7L21 16"},
      {"chevron.down", "M3 8L12 17L21 8"},
      {"pencil", "M3 21L4 16L17 3L21 7L8 20Z M14 6L18 10"},
      {"square.and.arrow.down", "M3 12V21H21V12M12 2V15L7 10M12 15L17 10"},
      {"cable.connector", "M2 17H6V7H14M14 4H19V10H14ZM19 7H22"},
      {"waveform.path", "M1 12H6L9 3L14 21L17 12H23"},
      {"hand.point.up.left.fill", "M10 21L3 13Q2 10 5 11L8 13L4 4Q4 1 7 3L12 11Q22 8 21 16L19 21Z"},
      {"play.fill", "M6 3V21L21 12Z"},
      {"pause.fill", "M5 3H9V21H5ZM15 3H19V21H15Z"},
      {"backward.end.fill", "M4 3V21M20 3V21L7 12Z"},
      {"forward.end.fill", "M20 3V21M4 3V21L17 12Z"}};
  auto found = paths.find(name);
  // A new macOS control must never prevent opening a Windows board.
  const std::string path = found == paths.end() ? "M3 3H21V21H3ZM7 12H17" : found->second;
  return "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24'><path fill='" +
         std::string(name.ends_with(".fill") ? "white" : "none") +
         "' stroke='white' stroke-width='2' stroke-linecap='round' stroke-linejoin='round' d='" + path +
         "'/></svg>";
}
}  // namespace nnc
