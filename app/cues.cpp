#include "cues.hpp"
#include <algorithm>
#include <cmath>
namespace nnc {
void CueMix::add(std::span<const float> cue) {
  for (size_t i = 0; i < std::min(cue.size(), samples.size()); ++i) {
    auto& value = samples[(head + i) % samples.size()];
    value = std::clamp(value + cue[i], -.96f, .96f);
  }
}
void CueMix::read(std::span<float> buffer) {
  for (float& value : buffer) {
    value = samples[head];
    samples[head] = 0;
    head = (head + 1) % samples.size();
  }
}
namespace {
// Mono 48 kHz. Short transients and damped partials share a bounded peak.
std::vector<float> synthesize(const std::string& name, int volume) {
  if (volume <= 0) return {};
  std::vector<float> out;
  auto note = [&](int start, int ms, double hz, double glide, double noise, double gain) {
    int at = start * 48, count = ms * 48;
    if (int(out.size()) < at + count) out.resize(at + count);
    unsigned seed = 153;
    for (int i = 0; i < count; i++) {
      double t = i / 48000., x = double(i) / count;
      double phase = 6.283185307 * (hz * t + glide * t * x * .5);
      seed = seed * 1664525u + 1013904223u;
      double tap = (2. * seed / 4294967296. - 1) * noise * exp(-x * 26);
      double body = sin(phase) + .24 * sin(phase * 2.02) + .1 * sin(phase * 3.07);
      out[at + i] += float(.23 * gain * std::clamp(volume, 0, 100) / 100. * std::min(1., i / 64.) * (1 - x) *
                           (tap + body * exp(-4 * x)));
    }
  };
  if (name == "pass") {
    // A short mechanical attack, a low body, then the pitched release.
    note(0, 46, 1140, -480, 1.45, .67);
    note(0, 118, 193, -137, .34, 1.24);
    note(7, 161, 108, -27, .13, .66);
    note(kPassLiftMs, 436, 262, 0, 0, .5);
    note(kPassLiftMs, 290, 523, 0, .06, .94);
    note(kPassNearMs, 347, 659, 0, 0, .73);
    note(kPassFarMs, 376, 784, 0, 0, .7);
    note(kPassResolveMs, 620, 523, 0, 0, .52);
    note(kPassResolveMs, 514, 1046, 0, 0, .57);
  } else if (name == "save") {
    note(0, 115, 155, -43, 1, .8);
    note(36, 105, 386, -20, .3, .45);
  } else if (name == "pick")
    note(0, 92, 300, 430, .45, .58);
  else if (name == "place")
    note(0, 120, 215, -135, .76, 1);
  else if (name == "plug")
    note(0, 56, 790, -149, .36, .43);
  else if (name == "connect") {
    note(0, 55, 1046, -210, .9, .66);
    note(13, 104, 493, -28, .24, .8);
  } else if (name == "reject")
    note(0, 106, 144, -70, 1.2, .68);
  else if (name == "remove")
    note(0, 105, 435, -338, .38, .62);
  else if (name == "restore")
    note(0, 122, 395, 310, .13, .66);
  else if (name == "miss") {
    note(0, 132, 349, -21, .38, .78);
    note(116, 217, 233, -19, .28, .86);
    note(118, 136, 121, -46, .5, .38);
  } else if (name == "waiting") {
    // Two short taps, without the falling interval of a wrong answer.
    note(0, 78, 370, 0, .34, .46);
    note(94, 82, 370, 0, .24, .31);
  } else if (name == "blocked")
    note(0, 94, 190, -66, .24, .43);
  else if (name == "output")
    note(0, 151, 784, 0, .1, .58);
  else if (name.starts_with("layer")) {
    constexpr int pitches[] = {0, 2, 4, 7, 9, 12, 14, 16};
    note(0, 110, 330 * exp2(pitches[std::min(7, std::stoi(name.substr(5)))] / 12.), 0, .1, .5);
  }
  return out;
}

// Prepare the long chord before play. Its first hit shares a frame with the output.
const auto pass_chord = synthesize("pass", 100);
}  // namespace

std::vector<float> cue_samples(const std::string& name, int volume) {
  if (name != "pass") return synthesize(name, volume);
  if (volume <= 0) return {};
  auto samples = pass_chord;
  if (volume < 100)
    for (auto& sample : samples) sample *= volume / 100.f;
  return samples;
}
}  // namespace nnc
