#pragma once
#include "cues.hpp"
#include "music.hpp"
#include <array>
#include <cstdint>
#include <future>

struct SDL_AudioStream;
namespace nnc {
struct Editor;
// Left and right backing, then the centred lead. One FLAC keeps them sample-locked.
inline constexpr size_t kSongChannels = 3;
using Album = std::array<std::vector<int16_t>, songs.size()>;
Album load_album();

struct Program {
  Track first = Track::Theme, second = Track::Theme;
  bool operator==(const Program&) const = default;
};
struct AudioScene {
  Program program;
  int music = 0, effects = 0;
  bool listening = false;
  bool operator==(const AudioScene&) const = default;
};
AudioScene audio_scene(const Editor&, bool focused);

// One stereo transport and one mono contact voice, driven by the same sample clock.
class GameMix {
  Album album;
  AudioScene scene;
  Program program;
  Track track = Track::Theme;
  size_t frame = 0;
  CueVoice contact;
  float level = 0, effects = 0, fade = 1, duck = 1;
  float accent = 1;
  int hold = 0;

 public:
  void install(Album tracks) {
    album = std::move(tracks);
    frame = 0;
  }
  void update(AudioScene);
  void play(std::string_view name);
  void stop_effects();
  void render(std::span<float> stereo);
};

// Owned by the window. Offline replays can exercise GameMix without a device.
class AudioOutput {
  SDL_AudioStream* stream = nullptr;
  GameMix mix;
  AudioScene previous;
  std::future<Album> loading;
  bool requested = false;

 public:
  ~AudioOutput();
  void update(AudioScene);
  void play(std::string_view name);
  void stop_effects();
};
}  // namespace nnc
