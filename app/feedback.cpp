#include "editor.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
// Repeatable trajectories in screen points. The confetti is cut from the same
// strips, punched dots and hollow rings as the printed circuits.
void punch(Draw& d, Pt origin, float ms, unsigned seed, int count, float bias, bool lateral) {
  if (ms < 0 || ms > 1450) return;
  auto random = [&] {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) / 16777216.f;
  };
  constexpr Color inks[] = {kTeal, {.94f, .46f, .105f}, kInk, {.16f, .66f, .53f}, {.87f, .64f, .12f}};
  for (int i = 0; i < count; ++i) {
    const float t = (ms - random() * 94) / 1000.f;
    const float life = (.8f + random() * .54f) * (lateral ? .6f : 1.f);
    const float angle = random() * 6.283f;
    const float spin = (5 + random() * 9) * (i % 2 ? -1 : 1);
    const float speed = 125 + random() * 490;
    const float rise = random();
    const float size = (2.5f + random() * 2.6f) * (lateral ? .73f : 1.f);
    if (t <= 0 || t >= life) continue;
    // Give a terminal near an edge more inward throws.
    const float side = std::abs(bias) < .5f ? (i % 2 ? 1 : -1) : (i % 3 ? 1 : -1) * std::copysign(1.f, bias);
    const float vx = lateral ? bias * speed * .54f : side * speed + bias * 160;
    const float vy = lateral ? -5 + 98 * rise : -575 + 482 * rise;
    const float drift = (1 - std::exp(-1.5f * t)) / 1.5f;
    const float x = origin.x + vx * drift + 13 * t * std::sin(angle + 11 * t);
    const float y = origin.y + vy * t + 452 * t * t;
    Color ink = lateral ? (i % 3 ? kTeal : kInk) : inks[i % std::size(inks)];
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

void Editor::draw_celebration(Draw& d, float elapsed, float finish) const {
  for (int side : {-1, 1})
    punch(d, {result_x + side * 15, 86}, elapsed - 90, 361 + side, 12, side, true);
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

// A checked output and the total at the top share the same ink and geometry.
void draw_result_brackets(Draw& d, Pt center, Pt half, float width, Color ink) {
  for (int sign : {-1, 1}) {
    const float x = center.x + sign * half.x;
    const float top = center.y - half.y, bottom = center.y + half.y;
    d.stroke({{x - sign * 6, top}, {x, top}, {x, bottom}, {x - sign * 6, bottom}}, width, ink);
  }
}

void draw_result_mark(Draw& d, Pt p, float r, bool pass) {
  d.disc(p.x, p.y, r, pass ? kTeal : kRed);
  if (pass)
    d.stroke({{p.x - 4.6f, p.y}, {p.x - 1.4f, p.y + 3.2f}, {p.x + 4.5f, p.y - 3.6f}}, 2, kBoard);
  else
    for (int side : {-1, 1})
      d.stroke({{p.x - 3.6f, p.y + side * 3.6f}, {p.x + 3.6f, p.y - side * 3.6f}}, 2, kBoard);
}

void Editor::draw_verdict(Draw& d, float elapsed, bool checked) const {
  // Keep the denominator and both baselines fixed while the player edits.
  const auto total = std::to_string(s.puzzle.cases.size());
  if (!checked) {
    constexpr Color idle{.37f, .39f, .37f};
    const auto* state = !s.verdict ? "검사 전"
                        : armed || paste || draft || editing || preview ? "수정 중"
                                                                       : "재검사 필요";
    draw_result_brackets(d, {result_x, 28}, {36, 12}, 1.5f, kMute);
    d.centered("— / " + total, {result_x, 28}, Font::Constant, idle, 1.1f);
    d.centered(state, {result_x, 60}, Font::Body, idle);
    return;
  }
  const auto& v = *s.verdict;
  const bool limit = !v.limit_errors.empty();
  const bool waiting = !limit && !v.pass && !v.first_counterexample;
  std::string detail;
  if (limit) {
    const auto [error, kind] = v.limit_errors.front();
    detail = error == LimitError::TooManyEdges ? "배선" : kind == Kind::Circuit ? "회로" : part_name(kind);
  } else if (waiting) {
    const auto& outputs = v.cases[s.sample].outputs;
    const auto missing = std::count_if(outputs.begin(), outputs.end(), [](const auto& p) { return !p.second.actual; });
    detail = "출력 " + std::to_string(missing) + "개";
  } else {
    detail = std::to_string(v.passed) + " / " + total;
  }

  // Keep the score readable from frame one. Only the brackets and mark move.
  const float gap = 36 + 6 * (1 - smooth(elapsed / 180)) - 2 * bounce((elapsed - 98) / 310);
  draw_result_brackets(d, {result_x, 28}, {gap, 12}, 1.6f, kInk);
  const auto font = limit || waiting ? Font::Goal : Font::Constant;
  const float scale = std::min(limit || waiting ? 1.f : 1.1f, 54.f / d.text_width(detail, font));
  d.centered(detail, {result_x, 28}, font, kInk, scale);

  const auto* label = verdict_label(v);
  const Color status = waiting ? Color{.31f, .33f, .34f} : v.pass ? kTeal : kRed;
  const Pt mark{result_x - (d.text_width(label, Font::Body) + 6) / 2, 60};
  const float radius = 8.5f + 2.4f * bounce((elapsed - 110) / 325);
  if (waiting) {
    d.disc(mark.x, mark.y, radius, status);
    d.stroke({{mark.x - 4, mark.y}, {mark.x + 4, mark.y}}, 2, kPaper);
  } else
    draw_result_mark(d, mark, radius, v.pass);
  d.centered(label, {result_x + 11.5f, 60}, Font::Body, status);
}
}  // namespace nnc
