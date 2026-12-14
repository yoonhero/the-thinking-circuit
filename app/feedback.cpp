#include "editor.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
constexpr Color teal{.035f, .38f, .31f}, vermilion{.74f, .205f, .12f}, graphite{.31f, .33f, .34f};
constexpr float print_y = 136;

// Repeatable trajectories in screen points. The confetti is cut from the same
// strips, punched dots and hollow rings as the printed circuits.
void punch(Draw& d, Pt origin, float ms, unsigned seed, int count, float bias, bool lateral) {
  if (ms < 0 || ms > 1450) return;
  auto random = [&] {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) / 16777216.f;
  };
  constexpr Color inks[] = {teal, {.94f, .46f, .105f}, kInk, {.16f, .66f, .53f}, {.87f, .64f, .12f}};
  for (int i = 0; i < count; ++i) {
    const float t = (ms - random() * 94) / 1000.f;
    const float life = .8f + random() * .54f;
    const float angle = random() * 6.283f;
    const float spin = (5 + random() * 9) * (i % 2 ? -1 : 1);
    const float speed = 125 + random() * 490;
    const float rise = random();
    const float size = 2.5f + random() * 2.6f;
    if (t <= 0 || t >= life) continue;
    // Give a terminal near an edge more inward throws.
    const float side = std::abs(bias) < .5f ? (i % 2 ? 1 : -1) : (i % 3 ? 1 : -1) * std::copysign(1.f, bias);
    const float vx = lateral ? bias * speed : side * speed + bias * 160;
    const float vy = lateral ? -188 + 367 * rise : -575 + 482 * rise;
    const float drift = (1 - std::exp(-1.5f * t)) / 1.5f;
    const float x = origin.x + vx * drift + 13 * t * std::sin(angle + 11 * t);
    const float y = origin.y + vy * t + 452 * t * t;
    Color ink = inks[i % std::size(inks)];
    ink.a = smooth(t / .065f) * smooth((life - t) / .36f);
    if (!lateral) ink.a *= smooth((std::hypot(x - origin.x, y - origin.y) - 40) / 23);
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

// A receipt never covers a wire or a pin. If the upper margin is occupied,
// the same print fits beside the goal in the fixed header.
bool Editor::room_for_verdict() const {
  const auto& g = graph();
  Box area{w / 2.f - 154, print_y - 43, 308, 79};
  for (const auto& n : g.nodes)
    if (area.overlaps(node_bounds(n))) return false;
  for (const auto& edge : g.edges) {
    auto route = displayed_cable(g, edge);
    for (const auto& seg : route.segments) {
      auto a = screen(seg.a), b = screen(seg.b);
      if (area.overlaps({std::min(a.x, b.x) - 4, std::min(a.y, b.y) - 4,
                         std::abs(a.x - b.x) + 8, std::abs(a.y - b.y) + 8})) return false;
    }
  }
  return true;
}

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

void Editor::draw_celebration(Draw& d, float elapsed, float finish, bool on_paper) const {
  if (on_paper)
    for (int side : {-1, 1})
      punch(d, {w * .5f + side * 121, print_y}, elapsed - 88, 361 + side, 24, side, true);
  if (finish < 0) return;
  const bool finale = s.puzzle.id == "3-1";
  for (const auto& n : graph().nodes) {
    if (n.kind != Kind::Output) continue;
    const auto at = screen(anchor(n));
    if (at.x < 0 || at.x > w || at.y < 88 || at.y > h) continue;
    const float bias = std::clamp((w * .5f - at.x) / (w * .38f), -1.f, 1.f);
    punch(d, at, finish, n.id * 107u, finale ? 84 : 48, bias, false);
  }
}

// Print a strip of fanfold paper in the clear margin. The compact reading
// in the header leaves the board available when the player pans a wire up.
float Editor::draw_verdict(Draw& d, float elapsed, bool on_paper) const {
  const auto& v = *s.verdict;
  const bool limit = !v.limit_errors.empty();
  const bool waiting = !limit && !v.pass && !v.first_counterexample;
  const Color pen = v.pass ? teal : waiting ? graphite : vermilion;
  const auto* label = verdict_label(v);
  std::string detail;
  if (limit) {
    auto [error, kind] = v.limit_errors.front();
    detail = error == LimitError::TooManyEdges ? "배선" : kind == Kind::Circuit ? "회로" : part_name(kind);
  } else if (waiting) {
    const auto& outputs = v.cases[s.sample].outputs;
    const auto missing = std::count_if(outputs.begin(), outputs.end(), [](const auto& p) { return !p.second.actual; });
    detail = "출력 " + std::to_string(missing) + "개";
  } else
    detail = std::to_string(v.passed) + " / " + std::to_string(v.cases.size());
  const auto font = limit || waiting ? Font::Goal : Font::Constant;
  if (!on_paper) {
    d.centered(detail, {223, 29}, font, pen);
    d.centered(label, {223, 58}, Font::Body, pen);
    d.rect(270, 20, 1, 48, kFaint);
    return 94;
  }

  constexpr Color card{.973f, .949f, .874f}, edge{.82f, .775f, .678f};
  const float feed = 1 - smooth(elapsed / 174);
  const float kick = bounce((elapsed - 98) / 296);
  const float x = w * .5f, y = print_y - 12 * feed + 2.2f * kick;
  d.transform(x, y, 1);
  d.rect(-123, -24, 246, 58, {.24f, .18f, .10f, .055f});
  d.rect(-123, -26, 246, 58, {.24f, .18f, .10f, .09f});
  d.rect(-123, -29, 246, 58, card);
  d.frame(-123, -29, 246, 58, 1, edge);
  for (int side : {-1, 1}) {
    for (int t = -25; t < 28; t += 5) d.rect(104 * side, t, .85f, 2.4f, edge);
    for (int t : {-20, -10, 0, 10, 20}) {
      d.disc(113.5f * side, t, 3.05f, edge);
      d.disc(113.5f * side, t + .6f, 2.7f, kBoard);
    }
  }
  d.centered(label, {-22, 0}, Font::Title, kInk, .88f);
  d.rect(31, -14, 1, 28, edge);
  d.centered(detail, {66, 0}, font, pen, std::min(1.14f, 58.f / d.text_width(detail, font)));

  // A single pen stroke settles a little later than the strip.
  const float scale = 1 + .32f * bounce((elapsed - 136) / 304);
  d.transform(x - 81, y, scale);
  if (v.pass) {
    d.stroke({{-12, -1}, {-8, 2}, {-4, 10}, {3, 0}, {9, -7}, {15, -12}}, 4.1f, pen);
    d.stroke({{9, -7}, {17, -13}}, 2.4f, pen);
  } else if (waiting) {
    for (int i : {-1, 0, 1}) d.disc(8 * i, 0, 2.5f, pen);
  } else {
    d.stroke({{-9, -9}, {-2, -3}, {10, 9}}, 4, pen);
    d.stroke({{11, -12}, {3, -5}, {-10, 11}}, 4, pen);
  }
  d.transform(0, 0, 1);
  return 0;
}
}  // namespace nnc
