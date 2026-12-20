#pragma once
#include "draw.hpp"
#include "motion.hpp"

namespace nnc::intro_art {
inline constexpr Color paper = kBoard, ink = kInk, rust = kVermilion;
inline constexpr Color grey{.34f, .35f, .32f}, hair{.79f, .79f, .74f}, green{.03f, .38f, .31f};
// The source on the first wire becomes the input on the example sheet.
inline constexpr float pitch = 192, rail = -42;
inline constexpr Pt wire_source{-2 * pitch - 25, rail};
inline Color fade(Color c, float a) {
  c.a *= a;
  return c;
}
inline void input_ring(Draw& d, Pt p, float outer, float weight, float alpha) {
  d.disc(p.x, p.y, outer, fade(paper, alpha));
  d.ring(p.x, p.y, outer - weight / 2, weight, fade(ink, alpha));
}
inline void left(Draw& d, float x, float y, const std::string& text, Font f, Color c, float z = 1) {
  d.centered(text, {x + d.text_width(text, f) * z / 2, y}, f, c, z);
}
inline void symbol(Draw& d, Pt p, const char* name, float size, Color c) {
  d.image(std::string("sf:") + name, p.x - size / 2, p.y - size / 2, size, size, c);
}
inline void forward_arrow(Draw& d, Pt p, float scale, Color c) {
  const float start = p.x - 9 * scale, tip = p.x + 11 * scale, head = 7 * scale;
  d.disc(start, p.y, 3.6f * scale, c);
  d.stroke({{start, p.y}, {tip, p.y}}, 2 * scale, c);
  d.stroke({{tip - head, p.y - head}, {tip, p.y}, {tip - head, p.y + head}}, 2 * scale, c);
}
// The mark and the map share a single four-beat accent. Its anchors never move.
inline float dot_scale(int index, float ms) {
  return 1 + .34f * bounce((ms - 70 - 94 * index) / 360);
}
inline void dot(Draw& d, Pt p, bool on, float r, float alpha = 1) {
  if (on) d.disc(p.x, p.y, r, fade(rust, alpha));
  else {
    // A translucent polyline would darken wherever the ring's segments overlap.
    d.disc(p.x, p.y, r * 11 / 12, fade(ink, alpha));
    d.disc(p.x, p.y, r * 7 / 12, paper);
  }
}
}  // namespace nnc::intro_art
