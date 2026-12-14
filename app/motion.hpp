#pragma once
#include "cues.hpp"
#include "draw.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
inline float bezier_component(float t, float p1, float p2) {
  const float u = 1 - t;
  return 3 * u * u * t * p1 + 3 * u * t * t * p2 + t * t * t;
}
// CSS cubic-bezier takes time on its x axis. Invert x before sampling y.
inline float motion_ease(float t, Pt a, Pt b) {
  if (t <= 0 || t >= 1)
    return std::clamp(t, 0.f, 1.f);
  float lo = 0, hi = 1;
  for (int i = 0; i < 14; ++i) {
    float mid = (lo + hi) * .5f;
    if (bezier_component(mid, a.x, b.x) < t)
      lo = mid;
    else
      hi = mid;
  }
  return bezier_component((lo + hi) * .5f, a.y, b.y);
}
inline float workbench_ease(float t) { return motion_ease(t, {.2f, .8f}, {.2f, 1}); }

inline float bounce(float t) { return t < 0 || t > 1 ? 0.f : std::sin(t * 8.f) * (1 - t) * (1 - t); }
inline float elapsed_ms(uint64_t now, uint64_t start) { return now > start ? (now - start) / 1e6f : 0.f; }
inline float smooth(float t) {
  t = std::clamp(t, 0.f, 1.f);
  return t * t * (3 - 2 * t);
}

// An incoming horizontal impulse loads the output before it springs open.
// Keep the number centered and scale it uniformly, independently of the housing.
struct PassImpact {
  float width = 1, height = 1, number = 1, recoil = 0;
  static PassImpact at(float ms) {
    if (ms <= -56 || ms >= 340) return {};
    constexpr float hold = 14;
    const float press = smooth((ms + 56) / 56) * (1 - smooth((ms - hold) / (kPassLiftMs - hold)));
    // The first peak of bounce is at 0.16 of its duration.
    const float kick = bounce(.16f * (ms - hold) / (kPassLiftMs - hold));
    return {1 - .09f * press + .27f * kick, 1 + .04f * press + .18f * kick,
            1 - .025f * press + .14f * kick, kick};
  }
};

// Visual deformation only. The graph, hit area and socket positions never interpolate.
struct PiecePose {
  Pt stretch{1, 1};
  float shadow = 0, tilt = 0, opacity = 1;
};
struct PieceMotion {
  enum Phase { Hover, Lift, Land, Release, Erase };
  uint64_t start;
  Phase phase;
  PiecePose from;
  float strength = 1;

  // Screen distance keeps a small correction light at every zoom, including undo.
  static float landing_strength(Pt from, Pt to) {
    return .12f + .88f * smooth(std::hypot(to.x - from.x, to.y - from.y) / 96);
  }
  bool finished(uint64_t now) const {
    return phase != Hover && phase != Lift && elapsed_ms(now, start) >= (phase == Erase ? 150 : 175);
  }
  PiecePose sample(uint64_t now, float tilt = 0) const {
    const float ms = elapsed_ms(now, start);
    if (phase == Erase) {
      const float t = smooth(ms / 150);
      const float scale = 1 - .25f * t;
      return {{from.stretch.x * scale, from.stretch.y * scale},
              from.shadow * (1 - t),
              from.tilt * (1 - t),
              from.opacity * (1 - t)};
    }
    if (phase == Hover || phase == Lift) {
      const bool hover = phase == Hover;
      const float blend = smooth(ms / (hover ? 80 : 65));
      const float grip = hover ? 1.f : 1.04f + .014f * bounce((ms - 32) / 132);
      return {{std::lerp(from.stretch.x, grip, blend), std::lerp(from.stretch.y, hover ? 1.018f : grip, blend)},
              std::lerp(from.shadow, hover ? 0.f : 1.f, blend),
              std::clamp(from.tilt * (1 - blend) + tilt, -.055f, .055f),
              std::lerp(from.opacity, 1.f, blend)};
    }
    const float blend = smooth(ms / 55);
    const float impact = phase == Land ? strength * bounce(ms / 175) * smooth(ms / 30) : 0;
    const float height = 1 - workbench_ease(ms / 140);
    return {{std::lerp(from.stretch.x, 1.f, blend) + .09f * impact,
             std::lerp(from.stretch.y, 1.f, blend) - .16f * impact},
            from.shadow * height,
            from.tilt * std::exp(-ms / 70) * std::max(0.f, 1 - ms / 175),
            std::lerp(from.opacity, 1.f, workbench_ease(ms / 90))};
  }
};
}  // namespace nnc
