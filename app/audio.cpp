#include "audio.hpp"
#include "editor.hpp"
#include <algorithm>
#include <cassert>

namespace nnc {
namespace {
constexpr int ms = kSampleRate / 1000;

Program program_for(const Editor& e) {
  if (e.s.settings.music_track) {
    auto fixed = Track(e.s.settings.music_track - 1);
    return {fixed, fixed};
  }
  // Keep the same phrase through an example, a draft change and a detour to the map.
  if (e.intro && (e.intro->view == Intro::Lobby ||
                  (e.intro->view == Intro::Map && !e.intro->from_board))) return {};
  const auto& id = e.s.puzzle.id;
  if (id == "1-2") return {Track::Sub, Track::Theme};
  if (id == "2-1") return {Track::Relu, Track::Add};
  if (id == "2-2") return {Track::Sort, Track::Add};
  if (id == "3-1") return {Track::Xor, Track::Sort};
  if (id == "1-3") return {Track::Gain, Track::Bias};
  if (id == "2-3") return {Track::Sort, Track::Theme};
  return {};
}

float approach(float x, float target, float speed) {
  return x + std::clamp(target - x, -speed, speed);
}
}  // namespace

AudioScene audio_scene(const Editor& e, bool focused) {
  const auto& s = e.s.settings;
  const bool listening = (e.cascade && e.sounded_layer < e.cascade->last) ||
                         (e.playback && e.playback->playing);
  return {program_for(e), focused && s.music ? s.music_volume : 0, focused && s.sound ? s.volume : 0,
          listening && focused && s.sound && s.volume > 0};
}

void GameMix::update(AudioScene next) {
  if (!next.effects && scene.effects) stop_effects();
  // Pinning the song already playing only changes what follows it.
  if (next.program != scene.program && next.program.first == track) program = next.program;
  scene = next;
}

void GameMix::play(std::string_view name) {
  if (!scene.effects) return;
  contact.play(name);
  // Make space for the contact. The quietest part of the music precedes the first pitched note.
  if (name == "pass") {
    accent = 0;
    hold = 540 * ms;
  } else if (name == "miss" || name == "waiting" || name == "save") {
    accent = .03f;
    hold = 252 * ms;
  } else if (name.starts_with("layer") || name == "blocked" || name == "output") {
    accent = .08f;
    hold = 156 * ms;
  } else {
    accent = .68f;
    hold = 64 * ms;
  }
}

void GameMix::stop_effects() {
  contact.stop();
  hold = 0;
}

void GameMix::render(std::span<float> stereo) {
  assert(stereo.size() % 2 == 0);
  const float music_target = scene.music * .01f;
  const float fx_target = scene.effects * .01f;
  const float emphasis = std::min(1.f, fx_target / .55f);
  for (size_t i = 0; i < stereo.size(); i += 2) {
    // A change of stage fades to zero before starting the new melody. A rapid
    // reversal can turn the fade around without seeking or starting two tracks.
    if (program != scene.program) {
      fade = approach(fade, 0, 1.f / (176 * ms));
      if (fade == 0 || level == 0) {
        program = scene.program;
        track = program.first;
        frame = 0;
        fade = 0;
      }
    } else {
      fade = approach(fade, 1, 1.f / (22 * ms));
    }
    level = approach(level, music_target, 1.f / (62 * ms));
    effects = approach(effects, fx_target, 1.f / (6 * ms));
    const float attenuation = scene.listening ? 0 : hold ? accent : 1.f;
    if (hold) --hold;
    duck = approach(duck, attenuation, 1.f / ((attenuation < duck ? 14 : 310) * ms));

    const float sample = contact.next() * effects;
    float l = sample, r = sample;
    const auto& pcm = album[size_t(track)];
    if (level && !pcm.empty()) {
      // Leave the beat in place while the signal takes the melody's seat.
      const float gain = level * fade / 32768.f;
      const float space = (1 - duck) * emphasis;
      const auto* at = &pcm[frame * kSongChannels];
      const float lead = at[2] * (1 - space), bed = 1 - .19f * space;
      l += gain * (at[0] * bed + lead);
      r += gain * (at[1] * bed + lead);
      if (++frame == pcm.size() / kSongChannels) {
        frame = 0;
        const auto next = track == program.first ? program.second : program.first;
        if (!album[size_t(next)].empty()) track = next;
      }
    }
    stereo[i] = std::clamp(l, -.96f, .96f);
    stereo[i + 1] = std::clamp(r, -.96f, .96f);
  }
}
}  // namespace nnc
