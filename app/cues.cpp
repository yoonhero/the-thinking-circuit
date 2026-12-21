#include "cues.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <string>

namespace nnc {
namespace {
constexpr int ms = kSampleRate / 1000;
constexpr double tau = 2 * std::numbers::pi;
using Samples = std::vector<float>;

// A short resonating key and a trace of filtered paper friction. The bend dies
// away first, so the pitched end can settle on the same scale as the music.
void strike(Samples& dst, int start, int length, double hz, double bend, double grain, double level) {
  const int offset = start * ms, count = length * ms;
  if (int(dst.size()) < offset + count) dst.resize(offset + count);
  std::uint32_t seed = 1729 + offset + int(hz);
  double low = 0, high = 0;
  for (int i = 0; i < count; ++i) {
    const double t = double(i) / kSampleRate, x = double(i) / count;
    const double phase = tau * (hz * t + bend * .010 * (1 - std::exp(-t * 100)));
    const double key = std::sin(phase) + .16 * std::sin(phase * 3) + .055 * std::sin(phase * 5);
    seed = seed * 1664525u + 1013904223u;
    const double noise = seed / 2147483648. - 1;
    high += .53 * (noise - high);
    low += .11 * (high - low);
    const double tap = grain * (2.6 * (high - low) + .38 * std::sin(phase * 2.71)) * std::exp(-19 * x);
    const double attack = std::min(1., i / (grain ? 22. : 120.));
    dst[offset + i] += float(level * attack * (1 - x) * (tap + key * std::exp(-3.6 * x)));
  }
}

// A soft scrape swells between the two edges of a lifted or returned piece.
void brush(Samples& dst, int start, int length, float gain, bool lifting) {
  std::uint32_t seed = 59;
  float band = 0, low = 0;
  for (int i = 0; i < length * ms; ++i) {
    const float x = float(i) / (length * ms), rise = lifting ? x : 1 - x;
    seed = 1664525u * seed + 1013904223u;
    band += (.11f + .34f * rise) * (float(seed / 2147483648. - 1) - band);
    low += .092f * (band - low);
    dst[start * ms + i] += gain * (band - low) * (4 * x * (1 - x)) * (1 - .6f * x);
  }
}

// Build once on the main thread. Neither the callback nor a pickup synthesizes a waveform.
auto build_cues() {
  std::map<std::string, Samples, std::less<>> bank;
  auto hit = [&](const char* name, int start, int length, double hz, double bend, double grain, double gain) {
    strike(bank[name], start, length, hz, bend, grain, gain);
  };

  // The tray has a hollow key underneath the part. Letting go seats it with a short rebound.
  hit("pick", 0, 36, 530, 470, 1.04, .087);
  hit("pick", 7, 90, 535, -355, .12, .082);
  brush(bank["pick"], 0, 59, .088f, true);
  hit("place", 0, 43, 415, 440, .84, .130);
  hit("place", 0, 112, 156, 134, .17, .206);
  hit("place", 27, 49, 296, 20, .68, .067);
  hit("cancel", 0, 89, 248, 403, .31, .093);
  hit("cancel", 52, 46, 176, 37, .77, .050);
  brush(bank["cancel"], 0, 77, .082f, false);
  hit("remove", 0, 64, 310, 545, .70, .113);
  hit("remove", 21, 91, 144, 101, .48, .122);
  brush(bank["remove"], 5, 93, .116f, false);
  hit("restore", 0, 65, 221, -42, .60, .112);
  hit("restore", 39, 109, 436, -94, .13, .099);

  // A cable tip makes one dry tick. A latched socket adds a lower, spring-loaded click.
  hit("plug", 0, 42, 886, -240, .83, .096);
  hit("plug", 0, 76, 372, 115, .13, .075);
  hit("connect", 0, 39, 1284, 410, .92, .119);
  hit("connect", 8, 102, 285, 180, .37, .155);
  hit("connect", 14, 91, 647, -76, .21, .096);
  hit("swap", 0, 47, 704, -89, .71, .128);
  hit("swap", 38, 42, 1272, 325, .82, .108);
  hit("swap", 40, 125, 323, 165, .37, .169);
  hit("reject", 0, 92, 173, 80, .92, .140);
  hit("reject", 19, 70, 124, 23, .53, .092);
  hit("save", 0, 73, 204, 338, .83, .186);
  hit("save", 44, 66, 441, 31, .55, .132);
  hit("save", 78, 186, 659.26, 0, .05, .095);
  brush(bank["save"], 0, 75, .130f, true);
  hit("page", 0, 112, 313, 47, .35, .053);
  brush(bank["page"], 0, 103, .104f, true);

  // A whole layer speaks once. A closed ReLU damps the key instead of playing a wrong note.
  constexpr double hz[] = {329.63, 392, 440, 523.25, 659.26, 784, 880, 1046.50};
  for (int i = 0; i < 8; ++i) {
    auto& tone = bank["layer" + std::to_string(i)];
    strike(tone, 0, 144, hz[i], 0, .06, .156 - i * .005);
    strike(tone, 0, 38, hz[i] / 2, 114, .40, .061);
  }
  // A stopped key needs a short wooden edge above the bass.
  hit("blocked", 0, 79, 196, 35, .35, .175);
  hit("blocked", 0, 41, 918, -176, .58, .078);
  hit("output", 0, 166, 783.99, 0, .12, .116);
  hit("output", 0, 83, 392, 0, .13, .095);
  hit("waiting", 0, 85, 391, 50, .55, .116);
  hit("waiting", 106, 76, 391, 50, .37, .089);
  hit("miss", 0, 153, 392, 10, .22, .154);
  hit("miss", 123, 240, 293.66, 16, .12, .164);
  hit("miss", 123, 106, 147, 42, .38, .086);

  // The output lands before the three notes. C, E, G answer on a lower C as the ink settles.
  hit("pass", 0, 42, 790, 397, .75, .099);
  hit("pass", 0, 105, 158, 119, .12, .195);
  hit("pass", kPassLiftMs, 149, 523.25, 0, .055, .166);
  hit("pass", 139, 151, 659.26, 0, .025, .147);
  hit("pass", 212, 153, 783.99, 0, .025, .131);
  hit("pass", kPassResolveMs, 487, 523.25, 0, 0, .158);
  hit("pass", kPassResolveMs, 352, 261.63, 0, 0, .091);
  return bank;
}

const auto bank = build_cues();
std::span<const float> samples(std::string_view name) {
  auto it = bank.find(name);
  if (it == bank.end()) return {};
  return it->second;
}
}  // namespace

void CueVoice::stop() {
  if (!current.empty()) {
    releasing = current;
    release = 1;
    current = {};
  }
}
void CueVoice::play(std::string_view name) {
  stop();
  current = samples(name);
}
float CueVoice::next() {
  float y = 0;
  if (!current.empty()) {
    y = current.front();
    current = current.subspan(1);
  }
  if (!releasing.empty() && release > 0) {
    y += release * releasing.front();
    releasing = releasing.subspan(1);
    release -= 1.f / (4 * ms);
  }
  return y;
}
std::vector<float> cue_samples(std::string_view name, int volume) {
  if (volume <= 0) return {};
  const auto pcm = samples(name);
  std::vector<float> result(pcm.begin(), pcm.end());
  for (auto& v : result) v *= std::min(volume, 100) / 100.f;
  return result;
}
}  // namespace nnc
