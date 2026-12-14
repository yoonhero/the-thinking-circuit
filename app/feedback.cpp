#include "editor.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
// Repeatable trajectories in screen points. The confetti is cut from the same
// strips, punched dots and hollow rings as the printed circuits.
void punch(Draw& d, Pt origin, float ms, unsigned seed, int count, float bias, float scale) {
  if (ms < 0 || ms > 1450) return;
  auto random = [&] {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) / 16777216.f;
  };
  constexpr Color inks[] = {kTeal, {.94f, .46f, .105f}, kInk, {.16f, .66f, .53f}, {.87f, .64f, .12f}};
  for (int i = 0; i < count; ++i) {
    const float t = (ms - random() * 94) / 1000.f;
    const float life = (.8f + random() * .54f) * scale;
    const float angle = random() * 6.283f;
    const float spin = (5 + random() * 9) * (i % 2 ? -1 : 1);
    const float speed = 125 + random() * 490;
    const float rise = random();
    const float size = (2.7f + random() * 2.8f) * scale;
    if (t <= 0 || t >= life) continue;
    // Give a terminal near an edge more inward throws.
    const float side = std::abs(bias) < .5f ? (i % 2 ? 1 : -1) : (i % 3 ? 1 : -1) * std::copysign(1.f, bias);
    const float vx = (side * speed + bias * 180) * scale;
    const float vy = (-655 + 721 * rise) * scale;
    const float drift = (1 - std::exp(-1.5f * t)) / 1.5f;
    const float x = origin.x + vx * drift + 13 * t * std::sin(angle + 11 * t);
    const float y = origin.y + vy * t + 452 * t * t;
    Color ink = inks[i % std::size(inks)];
    ink.a = smooth(t / .05f) * smooth((life - t) / .32f);
    ink.a *= smooth((std::hypot(x - origin.x, y - origin.y) - 35 * scale) / (23 * scale));
    const float turn = angle + t * spin;
    const float tilt = .15f + .85f * std::abs(std::cos(turn * .78f));
    if (i % 6 == 0) {
      // Open and filled dots repeat the title's 0, 1, 1, 0.
      if ((i / 6) % 4 == 1 || (i / 6) % 4 == 2)
        d.disc(x, y, size, {.89f, .28f, .09f, ink.a});
      else
        d.ring(x, y, size, size * .5f, {kInk.r, kInk.g, kInk.b, ink.a});
    } else if (i % 6 == 2)
      d.disc(x, y, size * .7f, ink);
    else {
      const float dx = std::cos(turn) * size * 1.54f, dy = std::sin(turn) * size * 1.54f;
      d.stroke({{x - dx, y - dy}, {x + dx, y + dy}}, size * 1.33f * tilt, ink);
    }
  }
}

}  // namespace

const char* verdict_label(const Verdict& v) {
  if (v.pass) return "모두 통과";
  if (!v.limit_errors.empty()) return "제한 초과";
  if (!v.first_counterexample) return "연결 대기";
  return v.passed ? "부분 통과" : "검사 실패";
}

void Editor::verdict_sound() {
  const auto& v = *s.verdict;
  sound(v.pass ? "pass" : v.first_counterexample || !v.limit_errors.empty() ? "miss" : "waiting");
}

// All outputs close together. Smaller bursts pick out the actual gates and inputs
// on the remaining notes, behind the circuit so the values and wires stay readable.
void Editor::draw_celebration(Draw& d, const ExecutionTrace& trace, float finish) const {
  const bool finale = s.puzzle.id == "3-1";
  for (const auto& n : graph().nodes) {
    const bool output = n.kind == Kind::Output;
    const bool input = n.kind == Kind::Input;
    if (!output && !trace.values.ports.contains({n.id, 0})) continue;
    const auto at = screen(anchor(n));
    if (at.x < 0 || at.x > w || at.y < 88 || at.y > h) continue;
    const float bias = std::clamp((w * .5f - at.x) / (w * .38f), -1.f, 1.f);
    const float beat = output ? 0
                       : input ? kPassResolveMs
                       : trace.layer.at(n.id) * 2 >= trace.last ? kPassNearMs : kPassFarMs;
    const float ms = finish - beat;
    if (ms < 0) continue;
    const float scale = output ? 1.f : .68f;
    punch(d, at, ms, n.id * 107u, output ? (finale ? 96 : 66) : (finale ? 32 : 17), bias, scale);
    if (ms < 395) {
      const float t = 1 - std::pow(1 - ms / 395, 3.f);
      const float r = output ? 40 * float(s.camera.z) + 60 * t : scale * (31 + 70 * t);
      const Color ink{kTeal.r, kTeal.g, kTeal.b, 1 - smooth(ms / 395)};
      if (input) d.ring(at.x, at.y, r, 3.2f * (1 - t) + .8f, ink);
      for (int i = 0; i < 12; ++i) {
        const float angle = (i + .5f) * float(M_PI / 6);
        const Pt delta{std::cos(angle), std::sin(angle)};
        const float end = r + scale * (i % 3 ? 16 : 34) * std::sin(t * float(M_PI));
        d.stroke({{at.x + r * delta.x, at.y + r * delta.y},
                  {at.x + end * delta.x, at.y + end * delta.y}}, 2.6f * scale, ink);
      }
    }
  }
}

// This fraction describes the whole row. A single terminal can be right on the first counterexample.
void Editor::draw_case_total(Draw& d, Pt center) const {
  const auto& v = *s.verdict;
  std::string text;
  Color ink = v.pass ? kTeal : kRed;
  if (!v.limit_errors.empty()) {
    const auto [error, kind] = v.limit_errors.front();
    text = error == LimitError::TooManyEdges ? "배선" : kind == Kind::Circuit ? "회로" : part_name(kind);
    text += error == LimitError::ForbiddenPart ? " 불가" : " 초과";
  } else if (!v.passed) {
    text = verdict_label(v);
    if (!v.first_counterexample) ink = kMute;
  } else {
    text = std::to_string(v.passed) + "/" + std::to_string(v.cases.size()) + " 통과";
  }
  const float width = d.text_width(text, Font::Body);
  d.rect(center.x - width / 2 - 4, center.y - 9, width + 8, 18, kBoard);
  d.centered(text, center, Font::Body, ink);
}
}  // namespace nnc
