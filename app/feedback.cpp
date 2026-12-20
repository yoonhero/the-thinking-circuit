#include "editor.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
// Repeatable trajectories in screen points. The confetti is cut from the same
// strips, punched dots and hollow rings as the printed circuits.
void punch(Draw& d, Pt origin, float ms, unsigned seed, int count, float bias, float clearance) {
  if (ms < 0 || ms > 1450) return;
  auto random = [&] {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) / 16777216.f;
  };
  constexpr Color inks[] = {kTeal, {.78f, .57f, .25f}, {.44f, .63f, .53f}, {.24f, .47f, .46f}};
  for (int i = 0; i < count; ++i) {
    const float t = (ms - random() * 94) / 1000.f;
    const float life = .69f + random() * .38f;
    const float angle = random() * 6.283f;
    const float spin = (3 + random() * 6) * (i % 2 ? -1 : 1);
    const float speed = 100 + random() * 260;
    const float rise = random();
    const float size = 2.2f + random() * 2;
    if (t <= 0 || t >= life) continue;
    // Give a terminal near an edge more inward throws.
    const float side = std::abs(bias) < .5f ? (i % 2 ? 1 : -1) : (i % 3 ? 1 : -1) * std::copysign(1.f, bias);
    const float vx = side * speed + bias * 80;
    const float vy = -425 + 300 * rise;
    const float drift = (1 - std::exp(-1.5f * t)) / 1.5f;
    const float x = origin.x + vx * drift + 13 * t * std::sin(angle + 11 * t);
    const float y = origin.y + vy * t + 370 * t * t;
    Color ink = inks[i % std::size(inks)];
    ink.a = smooth((std::hypot(x - origin.x, y - origin.y) - clearance) / 22) * smooth((life - t) / .37f);
    const float turn = angle + t * spin;
    const float tilt = .15f + .85f * std::abs(std::cos(turn * .78f));
    if (i % 6 == 0) {
      // Open and filled dots repeat the title's 0, 1, 1, 0.
      if ((i / 6) % 4 == 1 || (i / 6) % 4 == 2)
        d.disc(x, y, size, ink);
      else
        d.ring(x, y, size, size * .5f, ink);
    } else if (i % 6 == 2)
      d.disc(x, y, size * .7f, ink);
    else {
      const float dx = std::cos(turn) * size * 1.54f, dy = std::sin(turn) * size * 1.54f;
      d.stroke({{x - dx, y - dy}, {x + dx, y + dy}}, size * 1.33f * tilt, ink);
    }
  }
}

}  // namespace

const char* verdict_label(const Verdict& v, Language language) {
  if (v.pass) return localized(language, "All passed", "모두 통과");
  if (!v.limit_errors.empty()) return localized(language, "Over limit", "제한 초과");
  if (!v.first_counterexample) return localized(language, "Not wired", "연결 대기");
  return v.passed ? localized(language, "Partial", "부분 통과") : localized(language, "Failed", "검사 실패");
}

void Editor::verdict_sound() {
  const auto& v = *s.verdict;
  sound(v.pass ? "pass" : v.first_counterexample || !v.limit_errors.empty() ? "miss" : "waiting");
}

// Keep the paper close to the outputs and clear of the printed values.
void Editor::draw_celebration(Draw& d, float finish) const {
  for (const auto& n : graph().nodes) {
    if (n.kind != Kind::Output) continue;
    const auto at = screen(anchor(n));
    if (at.x < 0 || at.x > w || at.y < kHeaderHeight || at.y > h) continue;
    const float bias = std::clamp((w * .5f - at.x) / (w * .38f), -1.f, 1.f);
    punch(d, at, finish, n.id * 107u, s.puzzle.id == "3-1" ? 32 : 20, bias, 36 * s.camera.z);
  }
}

// Name the input currently on the board when only some of the cases pass.
// The count below the dots always describes the whole row.
void Editor::draw_case_total(Draw& d, Pt center) const {
  const auto& v = *s.verdict;
  if (s.guide && s.puzzle.in_tutorial() && v.passed && v.first_counterexample && v.limit_errors.empty()) {
    const auto input = input_label(s.sample);
    const auto label = v.cases[s.sample].pass ? s.text("Passes on ", "") + input + s.text("", " 통과")
                                               : s.text("Fails on ", "") + input + s.text("", " 실패");
    const float width = d.text_width(label, Font::Small);
    d.rect(center.x - width / 2 - 4, center.y - 69, width + 8, 18, kBoard);
    d.centered(label, {center.x, center.y - 60}, Font::Small, kInk);
  }
  std::string text;
  Color ink = v.pass ? kTeal : kRed;
  if (!v.limit_errors.empty()) {
    const auto [error, kind] = v.limit_errors.front();
    text = error == LimitError::TooManyEdges ? s.text("Wires", "배선") : kind == Kind::Circuit ? s.text("Circuit", "회로") : part_name(kind, s.settings.language);
    text += error == LimitError::ForbiddenPart ? s.text(" blocked", " 불가") : s.text(" over limit", " 초과");
  } else if (!v.passed) {
    text = verdict_label(v, s.settings.language);
    if (!v.first_counterexample) ink = kMute;
  } else {
    text = std::to_string(v.passed) + "/" + std::to_string(v.cases.size()) + s.text(" passed", " 통과");
  }
  const float width = d.text_width(text, Font::Body);
  d.rect(center.x - width / 2 - 4, center.y - 9, width + 8, 18, kBoard);
  d.centered(text, center, Font::Body, ink);
}
}  // namespace nnc
