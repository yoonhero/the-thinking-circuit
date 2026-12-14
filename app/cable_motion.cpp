#include "cable_motion.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
float length(Pt v) { return std::hypot(v.x, v.y); }
Pt minus(Pt a, Pt b) { return {a.x - b.x, a.y - b.y}; }
float dot(Pt a, Pt b) { return a.x * b.x + a.y * b.y; }

// Exact critically damped tracking of a support moving linearly between samples.
// Updating the relative displacement keeps a grabbed point free to move immediately.
void follow(Pt move, Pt& lag, Pt& velocity, double seconds) {
  if (seconds == 0) {
    lag = minus(lag, move);
    return;
  }
  constexpr double frequency = 21.;
  const double t = frequency * seconds, decay = std::exp(-t), change = std::expm1(-t);
  const double position_gain = decay + 2 * change / t;
  const double velocity_gain = (-change - t * decay) / seconds;
  auto update = [&](float dx, float& offset, float& speed) {
    const double x = offset, v = speed;
    offset = float(decay * ((1 + t) * x + seconds * v) + position_gain * dx);
    speed = float(decay * ((1 - t) * v - frequency * t * x) + velocity_gain * dx);
  };
  update(move.x, lag.x, velocity.x);
  update(move.y, lag.y, velocity.y);
}
}  // namespace

Route CableMotion::sample(const Route& rest, std::span<const Pt> pins, uint64_t now_ns) {
  const bool reset = pins.size() != supports_.size() || now_ns < last_ns_ || now_ns - last_ns_ > 500000000;
  const double seconds = reset ? 0. : double(now_ns - last_ns_) * 1e-9;
  last_ns_ = now_ns;
  settled_ = true;
  supports_.resize(pins.size());
  for (size_t i = 0; i < pins.size(); ++i) {
    auto& s = supports_[i];
    if (reset) {
      s = {pins[i]};
      continue;
    }
    follow(minus(pins[i], s.target), s.lag, s.velocity, seconds);
    s.target = pins[i];
    if (length(s.lag) < .025f && length(s.velocity) < .6f) {
      s.lag = s.velocity = {};
    } else {
      settled_ = false;
    }
  }
  if (settled_ || pins.size() < 2 || rest.segments.empty()) return rest;

  // Route already passes through every bend and lead. Keep those exact points,
  // and retain the original segment's insertion index for every new hit target.
  std::vector<size_t> boundaries;
  size_t cursor = 0;
  for (Pt pin : pins) {
    while (cursor < rest.points.size() && length(minus(rest.points[cursor], pin)) > .011f) ++cursor;
    if (cursor == rest.points.size()) return rest;
    boundaries.push_back(cursor);
  }
  Route result;
  result.points.push_back(rest.points.front());
  float distance = 0;
  auto append = [&](Pt p, size_t bend) {
    const Pt prev = result.points.back();
    const float end = distance + length(minus(p, prev));
    if (end <= distance) return;
    distance = end;
    result.segments.push_back({prev, p, bend, distance});
    result.points.push_back(p);
  };
  auto copy = [&](size_t first, size_t last) {
    for (size_t j = first; j < last; ++j) append(rest.points[j + 1], rest.segments[j].bend);
  };
  copy(0, boundaries.front());
  for (size_t i = 1; i < pins.size(); ++i) {
    const size_t start = boundaries[i - 1], end = boundaries[i];
    if (start == end) continue;
    const Pt chord = minus(pins[i], pins[i - 1]);
    const float reach = length(chord);
    const Pt a = supports_[i - 1].lag, b = supports_[i].lag;
    if (reach < 1 || (length(a) == 0 && length(b) == 0)) {
      copy(start, end);
      continue;
    }
    const Pt tangent{chord.x / reach, chord.y / reach}, normal{-tangent.y, tangent.x};
    const float compression = dot(minus(b, a), tangent);
    const float limit = std::min(20.f, .14f * reach);
    // Compressing the sheath leaves excess length; pulling the ends apart
    // increases tension and suppresses transverse travel.
    const float tension = 1.f + std::max(0.f, -compression) / std::max(12.f, .1f * reach);
    const float slack = .48f * std::max(0.f, compression);
    const float left = dot(a, normal), right = dot(b, normal);
    const float begin = start == 0 ? 0 : rest.segments[start - 1].end_distance;
    const float span = rest.segments[end - 1].end_distance - begin;
    if (span <= 0) { copy(start, end); continue; }
    for (size_t j = start; j < end; ++j) {
      const auto& seg = rest.segments[j];
      const float seg_start = j == 0 ? 0 : rest.segments[j - 1].end_distance;
      const float seg_length = seg.end_distance - seg_start;
      const int steps = std::max(1, int(std::ceil(16.f * seg_length / span)));
      for (int k = 1; k <= steps; ++k) {
        if (j + 1 == end && k == steps) { append(seg.b, seg.bend); continue; }
        const float f = float(k) / steps, t = (seg_start - begin + f * seg_length) / span;
        const float envelope = 4 * t * (1 - t);
        const float bend = limit * std::tanh((.86f * std::lerp(left, right, t) + slack) / (tension * limit));
        const float offset = bend * envelope * envelope;  // Zero displacement and slope at both grips.
        append({std::lerp(seg.a.x, seg.b.x, f) + normal.x * offset,
                std::lerp(seg.a.y, seg.b.y, f) + normal.y * offset}, seg.bend);
      }
    }
  }
  copy(boundaries.back(), rest.segments.size());
  result.mid = result.at(.5f);
  return result;
}
}  // namespace nnc
