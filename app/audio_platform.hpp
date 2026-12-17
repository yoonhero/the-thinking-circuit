#pragma once
#include "platform.hpp"
#include "cues.hpp"
#include <SDL3/SDL.h>
#include <algorithm>

namespace nnc {
class AudioPlatform : public Platform {
  SDL_AudioStream* audio = nullptr;
  CueMix mix;
  static void SDLCALL fill_audio(void* context, SDL_AudioStream* stream, int bytes, int) {
    auto& mixer = *static_cast<CueMix*>(context);
    float buffer[1024];
    while (bytes > 0) {
      int n = std::min(1024, (bytes + 3) / 4);
      mixer.read({buffer, size_t(n)});
      if (!SDL_PutAudioStreamData(stream, buffer, n * sizeof(float))) break;
      bytes -= n * int(sizeof(float));
    }
  }

 public:
  ~AudioPlatform() override {
    if (audio) SDL_DestroyAudioStream(audio);
  }
  void stop_sounds() override {
    if (audio && SDL_LockAudioStream(audio)) {
      mix.clear();
      SDL_ClearAudioStream(audio);
      SDL_UnlockAudioStream(audio);
    }
  }
  void play(const std::string& kind, int volume) override {
    if (!volume)
      return;
    if (!audio) {
      // Request 5.3 ms blocks at 48 kHz so a hit needn't wait a whole frame for the mixer.
      SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "256", SDL_HINT_DEFAULT);
      if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        return;
      SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 48000};
      audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, fill_audio, &mix);
      if (!audio)
        return;
      SDL_ResumeAudioStreamDevice(audio);
    }
    auto samples = cue_samples(kind, volume);
    if (SDL_LockAudioStream(audio)) {
      mix.add(samples);
      SDL_UnlockAudioStream(audio);
    }
  }
};
}  // namespace nnc
