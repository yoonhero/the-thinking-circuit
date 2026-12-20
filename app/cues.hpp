#pragma once
#include <span>
#include <string_view>
#include <vector>

namespace nnc {
inline constexpr int kSampleRate = 48000;
// Shared with the output bracket and the little paper burst.
inline constexpr int kPassLiftMs = 66, kPassResolveMs = 300;

// A new contact releases the previous one in 4 ms, even if its tune had more notes queued.
class CueVoice {
  std::span<const float> current, releasing;
  float release = 0;

 public:
  void play(std::string_view name);
  void stop();
  float next();
};
// Full-resolution mono export for the motion graphics recorder.
std::vector<float> cue_samples(std::string_view name, int volume);
}  // namespace nnc
