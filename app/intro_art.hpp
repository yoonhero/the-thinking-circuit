#pragma once
#include "draw.hpp"

namespace nnc::intro_art {
inline constexpr Color paper{.976f, .969f, .937f}, ink{.149f, .153f, .133f}, rust{.886f, .278f, .086f};
inline constexpr Color grey{.34f, .35f, .32f}, hair{.79f, .79f, .74f}, green{.03f, .38f, .31f};
// The source on the first wire becomes the input on the example sheet.
inline constexpr float pitch = 192, rail = -42;
inline constexpr Pt wire_source{-2 * pitch - 25, rail};
inline Color fade(Color c, float a) {
  c.a *= a;
  return c;
}
inline void left(Draw& d, float x, float y, const std::string& text, Font f, Color c, float z = 1) {
  d.centered(text, {x + d.text_width(text, f) * z / 2, y}, f, c, z);
}
inline void symbol(Draw& d, Pt p, const char* name, float size, Color c) {
  d.image(std::string("sf:") + name, p.x - size / 2, p.y - size / 2, size, size, c);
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
