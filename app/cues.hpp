#pragma once
#include <string>
#include <array>
#include <span>
#include <vector>
namespace nnc {
// Offsets from the output contact, shared by the chord and the ink reactions.
inline constexpr int kPassLiftMs = 66, kPassNearMs = 133, kPassFarMs = 208, kPassResolveMs = 300;
class CueMix {
  std::array<float, 48000> samples{};
  size_t head = 0;

 public:
  void add(std::span<const float>);
  void clear() { samples.fill(0); head = 0; }
  void read(std::span<float>);
};
std::vector<float> cue_samples(const std::string&, int volume);
}  // namespace nnc
