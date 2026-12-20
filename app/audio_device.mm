#import <AVFAudio/AVFAudio.h>
#include <SDL3/SDL.h>
#include "audio.hpp"
#include <algorithm>
#include <chrono>

namespace nnc {
namespace {
// The SDL stream lock covers this callback. Decode, allocation and AppKit stay off this thread.
void SDLCALL fill(void* context, SDL_AudioStream* stream, int bytes, int) {
  auto& mix = *static_cast<GameMix*>(context);
  float buffer[512 * 2];
  constexpr int stride = 2 * sizeof(float);
  while (bytes > 0) {
    int n = std::min(512, (bytes + stride - 1) / stride);
    mix.render({buffer, size_t(n * 2)});
    if (!SDL_PutAudioStreamData(stream, buffer, n * stride)) break;
    bytes -= n * stride;
  }
}
}  // namespace

Album load_album() {
  Album album;
  for (size_t i = 0; i < songs.size(); ++i) @autoreleasepool {
    // Keep the installation path as an NSURL, including non-ASCII folder names.
    auto url = [NSBundle.mainBundle URLForResource:@(songs[i].file) withExtension:@"flac" subdirectory:@"music"];
    if (!url) {
      SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Missing track: %s", songs[i].file);
      continue;
    }
    NSError* error = nil;
    auto file = [[AVAudioFile alloc] initForReading:url
                                      commonFormat:AVAudioPCMFormatInt16 interleaved:YES error:&error];
    if (!file || file.processingFormat.sampleRate != kSampleRate || file.processingFormat.channelCount != kSongChannels ||
        file.length != AVAudioFramePosition(songs[i].frames)) {
      SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Cannot open %s (%s)", songs[i].file,
                  error ? error.localizedDescription.UTF8String : "unexpected format");
      continue;
    }
    auto buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:file.length];
    if (!buffer || ![file readIntoBuffer:buffer error:&error] || buffer.frameLength != file.length) {
      SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Incomplete soundtrack: %s", songs[i].file);
      continue;
    }
    const auto* pcm = buffer.int16ChannelData[0];
    album[i].assign(pcm, pcm + kSongChannels * file.length);
  }
  return album;
}

AudioOutput::~AudioOutput() {
  if (stream) {
    SDL_DestroyAudioStream(stream);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
  }
}

void AudioOutput::update(AudioScene next) {
  if (next.music && !requested) {
    requested = true;
    loading = std::async(std::launch::async, load_album);
  }
  const bool ready = loading.valid() && loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
  if (previous == next && !ready) return;
  const bool start = !stream && (next.music || next.effects) && !previous.music && !previous.effects;
  previous = next;
  if (start) {
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "256", SDL_HINT_DEFAULT);
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kSampleRate};
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, fill, &mix);
    if (!stream || !SDL_ResumeAudioStreamDevice(stream)) {
      SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Audio unavailable: %s", SDL_GetError());
      if (stream) SDL_DestroyAudioStream(stream);
      stream = nullptr;
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
      return;
    }
  }
  if (stream && !SDL_LockAudioStream(stream)) return;
  if (ready) mix.install(loading.get());
  mix.update(next);
  if (stream) SDL_UnlockAudioStream(stream);
}

void AudioOutput::play(std::string_view name) {
  if (stream && SDL_LockAudioStream(stream)) {
    mix.play(name);
    SDL_UnlockAudioStream(stream);
  }
}
void AudioOutput::stop_effects() {
  if (stream && SDL_LockAudioStream(stream)) {
    mix.stop_effects();
    SDL_UnlockAudioStream(stream);
  }
}
}  // namespace nnc
