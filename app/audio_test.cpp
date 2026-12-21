#include "audio.hpp"
#include "editor.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unistd.h>

using namespace nnc;
namespace fs = std::filesystem;
namespace {
void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}
std::vector<float> render(GameMix& mix, int frames) {
  std::vector<float> out(2 * frames);
  mix.render(out);
  return out;
}
bool silent(std::span<const float> out) {
  return std::all_of(out.begin(), out.end(), [](float x) { return x == 0; });
}
void routing() {
  Editor e;
  e.s.start(puzzle_for("2-1"), e.w, e.h);
  auto current = [&] { return audio_scene(e, true); };
  const auto board = current();
  check(board.program == Program{Track::Relu, Track::Add} && board.music == 30 && board.effects == 70,
        "Music defaults or ReLU pair");
  e.open_intro(Intro::Example);
  check(current() == board, "Example restarted the track");
  e.open_intro(Intro::Lobby);
  check(current().program == Program{}, "Title played a lesson");
  e.open_intro(Intro::Map);
  check(current().program == Program{}, "First trip to the map interrupted the title");
  e.intro.reset();
  e.open_intro(Intro::Map);
  check(current() == board, "A map detour restarted the track");
  e.intro.reset();
  e.s.settings.sound = false;
  check(current().music == 30 && !current().effects, "Effects mute");
  e.s.settings.music = false;
  e.s.settings.sound = true;
  check(!current().music && current().effects == 70, "Music mute");
  e.s.settings.music = true;
  check(!audio_scene(e, false).music && !audio_scene(e, false).effects, "Unfocused window");
  e.s.start(neuron(), e.w, e.h);
  check(current().program == Program{Track::Gain, Track::Bias}, "Constant pieces");
  e.s.start(sort2(), e.w, e.h);
  check(current().program.first == Track::Sort, "Sorter theme");
  e.s.start(puzzle_for("3-1"), e.w, e.h);
  check(current().program.first == Track::Xor, "XOR theme");
  e.s.start(puzzle_for("1-2"), e.w, e.h);
  check(current().program.first == Track::Sub, "Subtraction theme");
  for (int i = 0; i < int(songs.size()); ++i) {
    e.s.settings.music_track = i + 1;
    check(current().program == Program{Track(i), Track(i)}, "Fixed song switched or failed to repeat");
  }
}

void music() {
  // Tiny loops make every test cross many seams, including in the middle of a callback.
  GameMix mix;
  Album a;
  a[size_t(Track::Theme)] = {4096, 0, 4096, 8192, 4096, 0};
  a[size_t(Track::Sub)] = {0, 8192, 0};
  a[size_t(Track::Add)] = {4096, 0, 0};
  mix.install(std::move(a));
  AudioScene scene{.music = 100, .effects = 70};
  mix.update(scene);
  render(mix, 4800);
  // Each sample is 0.25, 0.125. Pulling down only the melody exposes the left/right alternation.
  auto idle = render(mix, 5443);
  for (size_t i = 0; i < idle.size(); i += 2)
    check(idle[i] == .25f && idle[i + 1] == .125f, "Gap, channel swap or downmix failure");
  scene.listening = true;
  mix.update(scene);
  render(mix, 1001);
  auto bed = render(mix, 2);
  check(std::abs(bed[0] - .125f * .61f) < 1e-5f && bed[1] == 0 && bed[2] == bed[0] * 2 && bed[3] == bed[0],
        "Inspection lost the rhythm or leaked the lead");
  scene.effects = 0;
  mix.update(scene);
  mix.play("pass");
  auto unaffected = render(mix, 4000);
  check(std::equal(unaffected.begin(), unaffected.end(), idle.begin()), "Muted verdict ducked the score");
  scene.music = 0;
  mix.update(scene);
  render(mix, 3200);
  check(silent(render(mix, 100)), "Music did not fade out");
  scene = {{Track::Sub, Track::Sub}, 100, 0};
  mix.update(scene);
  render(mix, 4500);
  scene.program = {Track::Add, Track::Add};
  mix.update(scene);
  auto change = render(mix, 12000);
  for (size_t i = 0; i < change.size(); i += 2)
    check(!change[i] || !change[i + 1], "Two tracks audible during a change");
  check(change[1] > .24f && change[change.size() - 2] == .125f, "Fade did not reach the other song");
  scene.program = {Track::Add, Track::Sub};
  mix.update(scene);
  render(mix, 12000);
  auto answer = render(mix, 2);
  check(answer[0] + answer[2] == .125f && answer[1] + answer[3] == .25f, "Missing second phrase");
}

void album_playback() {
  // Cross the actual seam inside a callback. Check the native decoder's channel
  // order against the samples the mixer emits after both a repeat and a segue.
  auto songs_pcm = load_album();
  float peak = 0;
  for (size_t i = 0; i < songs.size(); ++i) {
    const auto& pcm = songs_pcm[i];
    check(pcm.size() == songs[i].frames * 3, "Missing album frames");
    check(std::all_of(pcm.begin(), pcm.begin() + 3, [](auto v) { return v == 0; }) &&
          std::all_of(pcm.end() - 3, pcm.end(), [](auto v) { return v == 0; }), "Nonzero seam");
    std::vector<size_t> next{i};
    for (const auto& lesson : campaign()) {
      Editor e;
      e.s.start(lesson, e.w, e.h);
      const auto [first, second] = audio_scene(e, true).program;
      if (size_t(first) == i && first != second) next.push_back(size_t(second));
      if (size_t(second) == i && first != second) next.push_back(size_t(first));
    }
    for (size_t j : next) {
      Album a;
      a[i] = pcm;
      if (i != j) a[j] = songs_pcm[j];
      GameMix mix;
      mix.install(std::move(a));
      mix.update({{Track(i), Track(j)}, 100, 100});
      std::array<float, 2 * 512> block;
      size_t frames = songs[i].frames - 53;
      for (int k = 0; frames; ++k) {
        const auto n = std::min<size_t>(frames, 512);
        if (k % 137 == 5 && frames > 48000) {
          constexpr const char* names[] = {"swap", "layer2", "blocked", "pass", "output", "connect"};
          mix.play(names[k % 6]);
        }
        mix.render({block.data(), n * 2});
        for (size_t p = 0; p < n * 2; ++p) {
          check(std::isfinite(block[p]) && std::abs(block[p]) < .96f, "Game mix hit its clamp");
          peak = std::max(peak, std::abs(block[p]));
        }
        frames -= n;
      }
      mix.render(block);
      for (int k = 0; k < 512; ++k) {
        const auto* at = k < 53 ? pcm.data() + 3 * (songs[i].frames - 53 + k)
                                : songs_pcm[j].data() + 3 * (k - 53);
        for (int ch = 0; ch < 2; ++ch)
          check(block[2 * k + ch] == (at[ch] + at[2]) / 32768.f, "Skip or gap at music boundary");
      }
    }
  }
  std::printf("Full album repeats and transitions, 100/100 stress peak %.4f\n", peak);
}

void cues() {
  GameMix mix;
  mix.update({.effects = 100});
  render(mix, 500);
  mix.play("pass");
  auto hit = render(mix, 48000);
  auto source = cue_samples("pass", 100);
  for (size_t i = 0; i < hit.size(); ++i)
    check(hit[i] == (i / 2 < source.size() ? source[i / 2] : 0), "Late or altered output contact");
  mix.play("pass");
  render(mix, 2400);
  mix.play("cancel");
  render(mix, 5000);
  check(silent(render(mix, 48000)), "A cancelled chord came back");
  mix.play("pass");
  render(mix, 7750);
  mix.update({});
  render(mix, 900);
  mix.update({.effects = 70});
  check(silent(render(mix, 32000)), "Unmuting replayed a stale result");
  for (int i = 0; i < 150; ++i) {
    mix.play(i % 2 ? "place" : "swap");
    for (float v : render(mix, 15 + i * 5))
      check(std::isfinite(v) && std::abs(v) < .96f, "Saturated a burst of contacts");
  }
}

void device() {
  // Exercise the shipping callback and background decoder without opening system audio.
  char dir[] = "/tmp/ttc-audio.XXXXXX";
  check(mkdtemp(dir), "No private recording directory");
  const auto path = fs::path(dir) / "device.raw";
  check(SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "disk", SDL_HINT_OVERRIDE) &&
            SDL_SetHintWithPriority(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, path.c_str(), SDL_HINT_OVERRIDE),
        "Could not isolate device");
  {
    AudioOutput output;
    output.update({});
    check(!SDL_WasInit(SDL_INIT_AUDIO), "Opened a device on a muted start");
    AudioScene scene{.music = 30};
    output.update(scene);
    check(SDL_GetCurrentAudioDriver() && std::string(SDL_GetCurrentAudioDriver()) == "disk", "Disk audio");
    bool playing = false;
    auto limit = SDL_GetTicks() + 6000;
    while (!playing && SDL_GetTicks() < limit) {
      SDL_Delay(20);
      output.update(scene);
      std::ifstream f(path, std::ios::binary | std::ios::ate);
      if (f.tellg() < 8192) continue;
      f.seekg(-8192, std::ios::end);
      char buf[8192];
      playing = f.read(buf, sizeof(buf)) && std::any_of(std::begin(buf), std::end(buf), [](char x) { return x; });
    }
    check(playing, "Native music did not reach SDL");
    output.update({});
    const auto size = fs::file_size(path);
    while (fs::file_size(path) < size + 65536 && SDL_GetTicks() < limit) SDL_Delay(10);
    check(fs::file_size(path) >= size + 65536, "Missing output after backgrounding");
  }
  check(!SDL_WasInit(SDL_INIT_AUDIO), "Leaked the audio device");
  std::ifstream f(path, std::ios::binary);
  f.seekg(-16384, std::ios::end);
  char tail[16384];
  check(f.read(tail, sizeof(tail)) && std::all_of(std::begin(tail), std::end(tail), [](char x) { return !x; }),
        "Background playback");
  fs::remove(path);
  fs::remove(dir);
}
}  // namespace

int main() try {
  check(SDL_Init(SDL_INIT_EVENTS), "SDL events");
  routing();
  music();
  album_playback();
  cues();
  device();
  SDL_Quit();
  puts("audio_test: routing, matched loops, lead handoff, rapid edits, mute and SDL disk playback passed");
} catch (const std::exception& ex) {
  std::fprintf(stderr, "audio_test: %s\n", ex.what());
  return 1;
}
