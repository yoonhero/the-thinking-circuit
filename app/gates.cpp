#include "gates.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
namespace nnc {
Pt anchor(const Node& n) { return {float(n.x), float(n.y)}; }
static float geometry_scale(const Node& n) {
  return n.kind == Kind::Circuit || n.kind == Kind::Input || n.kind == Kind::Output ? 1.f : kPrimitiveScale;
}
static Box placed(Box local, Pt center, float scale) {
  return {center.x + scale * local.x, center.y + scale * local.y, scale * local.w, scale * local.h};
}
float chip_body_height(int max_ports) {
  // Allow the highest output to meet the vertical edge below the clipped corner.
  return std::max(76.f, 60.f * (max_ports - 1));
}
Box gate_image_box(const Node& n, Pt center, float scale) {
  const float height = n.kind == Kind::Circuit ? body_box(n).h * (160.f / 76.f) : 160.f;
  return placed({-104, -height / 2, 208, height}, center, scale * geometry_scale(n));
}
Box body_box(const Node& n) {
  Box b;
  switch (n.kind) {
    case Kind::Add:
      b = {-41, -43, 82, 84};
      break;
    case Kind::Sub:
      b = {-44, -11, 88, 22};
      break;
    case Kind::Relu:
      b = {-37, -41, 74, 54};
      break;
    case Kind::AddConst:
      b = {-41, -43, 82, 90};
      break;
    case Kind::MulConst:
      b = {-40, -41, 89, 83};
      break;
    case Kind::Circuit: {
      float h = chip_body_height(std::max(input_count(n), output_count(n)));
      b = {-kChipBodyWidth / 2, -h / 2, kChipBodyWidth, h};
      break;
    }
    default:
      b = {-25, -26, 50, 52};
      break;
  }
  return placed(b, anchor(n), geometry_scale(n));
}
Box constant_slot(const Node& n) {
  Box slot = n.kind == Kind::MulConst ? Box{15, 25.5f, 28, 12.5f} : Box{-13.5f, 30, 27, 12.5f};
  return placed(slot, anchor(n), kPrimitiveScale);
}
float constant_text_scale(Box slot, float measured_width) {
  return std::min(1.f, (slot.w - 4) / std::max(1.f, measured_width));
}
float pin_radius(const Node& n) {
  return 5.5f * geometry_scale(n);  // Outer ink of pin-in.svg and pin-out.svg.
}
Pt port(const Node& n, Side side, int i) {
  if (n.kind == Kind::Input || n.kind == Kind::Output)
    return {float(n.x + (n.kind == Kind::Input ? 45 : -45)), float(n.y)};
  const bool out = side == Side::Out, chip = n.kind == Kind::Circuit;
  int count = out ? output_count(n) : input_count(n);
  float scale = geometry_scale(n);
  return {float(n.x + (out ? 1 : -1) * (chip ? 98 : 62) * scale),
          float(n.y + (chip ? chip_port_y(count, i) : (i - (count - 1) / 2.f) * 32) * scale)};
}
bool body_hit(const Node& n, Pt p) {
  auto b = body_box(n);
  return Box{b.x - 4, b.y - 4, b.w + 8, b.h + 8}.has(p);
}
std::string number(double v) {
  if (!std::isfinite(v))
    return "!";
  char b[40];
  std::snprintf(b, sizeof b, "%.7g", v == 0 ? 0 : v);
  std::string s = b;
  if (s.starts_with('-'))
    s.replace(0, 1, "−");
  return s;
}
std::string exact_number(double v) {
  if (!std::isfinite(v))
    return "!";
  char b[40];
  // 1~17자리 중 같은 double로 되읽히는 가장 짧은 표기. std::to_chars(double)는 macOS 13.3부터라 배포 대상 13.0에서 쓰지 않는다
  for (int digits = 1; digits <= 17; ++digits) {
    std::snprintf(b, sizeof b, "%.*g", digits, v == 0 ? 0.0 : v);
    if (std::strtod(b, nullptr) == v)
      break;
  }
  std::string s = b;
  if (s.starts_with('-'))
    s.replace(0, 1, "−");
  return s;
}
void center_text(Draw& d, const std::string& s, Pt p, Font f, Color c) {
  d.text(s, p.x - d.text_width(s, f) / 2, p.y, f, c);
}
void draw_input_focus(Draw& d, Pt p, float radius, float width, Color ink) {
  // The open sides leave both the port letter and the incoming wire visible.
  for (int sign : {-1, 1}) {
    float y = p.y + sign * radius;
    d.stroke({{p.x - radius, y - sign * radius * .5f}, {p.x - radius, y},
              {p.x + radius, y}, {p.x + radius, y - sign * radius * .5f}}, width, ink);
  }
}
void draw_pin(Draw& d, Pt p, Side side, float s, float opacity) {
  d.image(side == Side::In ? "pin-in" : "pin-out", p.x - 7 * s, p.y - 7 * s,
          14 * s, 14 * s, {1, 1, 1, opacity});
}
void draw_public_pin(Draw& d, Pt p, const Node& pin, float scale, float opacity) {
  auto rgb = kPortColors.at(std::clamp(pin.color, 0, int(kPortColors.size()) - 1));
  Color ink{((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, opacity};
  Color paper = kPaper;
  paper.a = opacity;
  float r = 5 * scale, stroke = 1.8f * scale;
  if (pin.shape == 1) {
    d.disc(p.x, p.y, r, paper);
    d.ring(p.x, p.y, r, stroke, ink);
  } else if (pin.shape == 2) {
    d.stroke({{p.x, p.y - r}, {p.x + r, p.y}, {p.x, p.y + r}, {p.x - r, p.y}, {p.x, p.y - r}},
             stroke, ink);
  } else {
    d.rect(p.x - r, p.y - r, 2 * r, 2 * r, paper);
    d.frame(p.x - r, p.y - r, 2 * r, 2 * r, stroke, ink);
  }
  d.disc(p.x, p.y, 1.7f * scale, ink);
}
const char* part_name(Kind k, Language language) {
  switch (k) {
    case Kind::Sub:
      return localized(language, "Subtract", "빼기");
    case Kind::Add:
      return localized(language, "Add", "더하기");
    case Kind::Relu:
      return "ReLU";
    case Kind::MulConst:
      return localized(language, "Multiply by a constant", "상수 곱하기");
    case Kind::AddConst:
      return localized(language, "Add a constant", "상수 더하기");
    case Kind::Circuit:
      return localized(language, "Circuit", "회로");
    default:
      return localized(language, "Part", "조각");
  }
}
const char* gate_asset(const Node& n, bool active) {
  switch (n.kind) {
    case Kind::Add:
      return "add";
    case Kind::Sub:
      return "sub";
    case Kind::AddConst:
      return "addc";
    case Kind::MulConst:
      return "mulc";
    case Kind::Relu:
      return active ? "relu-on" : "relu";
    case Kind::Circuit:
      return "chip";
    default:
      return nullptr;
  }
}
void draw_gate_shadow(Draw& d, const Node& n, Pt center, bool active, float zoom, float lift, float opacity) {
  const char* asset = gate_asset(n, active);
  if (!asset) return;
  auto box = gate_image_box(n, center);
  auto layer = [&](float dy, float blur, float alpha) {
    Color ink = kInk;
    ink.a = alpha / 255.f * opacity;
    d.shadow(asset, box.x, box.y, box.w, box.h, dy / zoom, blur / zoom, ink);
  };
  if (lift < 1) layer(1, 1, 20 * (1 - lift));
  if (lift > 0) {
    layer(12, 8, 71 * lift);
    layer(3, 2, 56 * lift);
  }
}
void draw_gate(Draw& d, const Node& n, Pt c, float s, bool active, float opacity, GateView view,
               float label_opacity, Pt squash, float tilt) {
  auto ink = kInk, paper = kPaper;
  ink.a = paper.a = opacity;
  auto loc = [&](float x, float y) { return Pt{c.x + s * x, c.y + s * y}; };
  const char* asset = gate_asset(n, active);
  if (!asset) return;
  auto image = gate_image_box(n, c, s);
  if (n.circuit) {
    // The chip has separate leads. Scale its shell and engraving as one print, keeping the pins fixed.
    const float sx = std::lerp(1.f, squash.x, .5f), sy = std::lerp(1.f, squash.y, .6f);
    const float width = kChipBodyWidth * s * sx, height = body_box(n).h * s * sy;
    const float w = image.w * sx, h = image.h * sy;
    d.image(asset, c.x - w / 2, c.y - h / 2, w, h, {1, 1, 1, opacity});
    d.chip_engraving(*n.circuit, c.x - width / 2, c.y - height / 2, width, height, view == GateView::Tray,
                     opacity);
    int in = 0, out = 0;
    for (const auto& pin : n.circuit->nodes) {
      if (pin.kind != Kind::Input && pin.kind != Kind::Output) continue;
      bool input = pin.kind == Kind::Input;
      auto q = port(n, input ? Side::In : Side::Out, input ? in++ : out++);
      auto at = loc(q.x - n.x, q.y - n.y);
      d.stroke({at, {c.x + (input ? -.5f : .5f) * width, at.y}}, 2 * (kChipBodyWidth * s / 230.f), ink);
      draw_public_pin(d, at, pin, s, opacity);
    }
  } else {
    d.image(asset, image.x, image.y, image.w, image.h, {1, 1, 1, opacity}, squash, tilt);
    for (auto side : {Side::In, Side::Out})
      for (int i = 0; i < (side == Side::In ? input_count(n) : output_count(n)); ++i) {
        auto q = port(n, side, i);
        draw_pin(d, loc(q.x - n.x, q.y - n.y), side, s * geometry_scale(n), opacity);
      }
  }
  auto label = [&](const std::string& text, float x, float baseline, Font font, Color color, bool center) {
    auto p = loc(x, baseline - d.ascent(font));
    d.text(text, p.x - (center ? d.text_width(text, font) * s / 2 : 0), p.y, font, color, s);
  };
  paper.a *= label_opacity;
  if (label_opacity > 0 && (n.kind == Kind::Sub || n.kind == Kind::Add) && view != GateView::Tray) {
    ink.a *= label_opacity;
    // Keep a connected wire visible on either side of the port label.
    for (int i = 0; i < 2; ++i) {
      auto pin = port(n, Side::In, i);
      float x = pin.x - n.x - 16, y = pin.y - n.y;
      auto bg = loc(x - 1, y - 5);
      d.rect(bg.x, bg.y, 8 * s, 10 * s, paper);
      label(i == 0 ? "a" : "b", x, y + 3, Font::Micro, ink, false);
    }
  }
  if (view != GateView::EditingConstant && (n.kind == Kind::MulConst || n.kind == Kind::AddConst)) {
    Box slot = constant_slot(n);
    auto value = number(n.constant);
    auto mid = loc(slot.center().x - n.x, slot.center().y - n.y);
    mid.y = c.y + (mid.y - c.y) * squash.y + (mid.x - c.x) * tilt;
    mid.x = c.x + (mid.x - c.x) * squash.x;
    float width = d.text_width(value, Font::Constant);
    float font_scale = s * constant_text_scale(slot, width) * std::min(1.f, squash.y);
    d.centered(value, mid, Font::Constant, ink, font_scale);
  }
  if (label_opacity > 0 && n.circuit && view != GateView::Tray) {
    // Keep the inscription inside the center lane of the shared engraving.
    label(d.fitted_text(n.name, Font::Mono, kChipBodyWidth * (180.f / 230.f)), 0, 5, Font::Mono, paper, true);
  }
}
static float distance(Pt a, Pt b) { return std::hypot(a.x - b.x, a.y - b.y); }
static Pt mix(Pt a, Pt b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }

Pt Route::at(float fraction) const {
  if (segments.empty()) return points.empty() ? Pt{} : points.front();
  if (fraction <= 0) return points.front();
  if (fraction >= 1) return points.back();
  const float target = fraction * segments.back().end_distance;
  auto it = std::lower_bound(segments.begin(), segments.end(), target,
                             [](const Segment& s, float d) { return s.end_distance < d; });
  const float start = it == segments.begin() ? 0.f : std::prev(it)->end_distance;
  return mix(it->a, it->b, (target - start) / (it->end_distance - start));
}

Route route(Pt a, Pt b, const std::vector<Bend>& bends, bool axis, std::optional<Side> loose) {
  enum class Corner { Fixed, Elbow, Outlet, Inlet };
  struct Knot { Pt p; size_t bend; Corner corner; };
  std::vector<Knot> knots{{a, 0, Corner::Fixed}};
  auto add = [&](Pt p, size_t bend, Corner corner) {
    if (distance(knots.back().p, p) < .01f) {
      // A requested waypoint takes precedence over a coincident automatic elbow.
      if (knots.back().corner == Corner::Elbow) knots.back().corner = corner;
      return;
    }
    knots.push_back({p, bend, corner});
  };
  if (loose != Side::Out) add({a.x + kSocketLead, a.y}, 0, Corner::Outlet);
  for (size_t i = 0; i <= bends.size(); ++i) {
    bool last = i == bends.size();
    Pt p = last ? Pt{b.x - (loose == Side::In ? 0 : kSocketLead), b.y} : Pt{float(bends[i].x), float(bends[i].y)};
    Pt prev = knots.back().p;
    if (last ? axis : bends[i].axis)
      add(std::abs(p.x - prev.x) >= std::abs(p.y - prev.y) ? Pt{p.x, prev.y} : Pt{prev.x, p.y}, i,
          Corner::Elbow);
    add(p, i, last && loose != Side::In ? Corner::Inlet : Corner::Fixed);
  }
  add(b, bends.size(), Corner::Fixed);

  Route result;
  result.points.push_back(a);
  float length = 0;
  auto append = [&](Pt p, size_t bend) {
    Pt prev = result.points.back();
    float step = distance(prev, p);
    if (step == 0) return;
    length += step;
    result.segments.push_back({prev, p, bend, length});
    result.points.push_back(p);
  };
  for (size_t i = 1; i + 1 < knots.size(); ++i) {
    const auto& knot = knots[i];
    Pt p = knot.p, prev = knots[i - 1].p, next = knots[i + 1].p;
    float l = distance(prev, p), r = distance(p, next);
    float cross = (p.x - prev.x) * (next.y - p.y) - (p.y - prev.y) * (next.x - p.x);
    if (knot.corner == Corner::Fixed || std::abs(cross) < 1e-5f * l * r) {
      append(p, knot.bend);
      continue;
    }
    float radius = std::min({11.f, l / 2, r / 2});
    Pt start = mix(p, prev, radius / l), end = mix(p, next, radius / r);
    Pt c1 = mix(start, p, 2.f / 3), c2 = mix(end, p, 2.f / 3);
    // Keep each 20pt socket lead straight. Start the turn on the actual
    // branch point, or finish there when entering a socket.
    if (knot.corner == Corner::Outlet) {
      start = p;
      c1 = {p.x + radius / 2, p.y};
    } else if (knot.corner == Corner::Inlet) {
      end = p;
      c2 = {p.x - radius / 2, p.y};
    }
    append(start, knot.bend);
    for (int j = 1; j <= 6; ++j) {
      float t = j / 6.f;
      Pt left = mix(mix(start, c1, t), mix(c1, c2, t), t);
      Pt right = mix(mix(c1, c2, t), mix(c2, end, t), t);
      append(j == 6 ? end : mix(left, right, t), knot.bend);
    }
  }
  append(b, bends.size());
  result.mid = result.at(.5f);
  return result;
}
Route path(const Graph& g, const Edge& e) {
  return route(port(*g.find(e.from.node), Side::Out, e.from.index),
               port(*g.find(e.to.node), Side::In, e.to.index), e.bends, e.axis);
}
Spot closest(const Route& r, Pt p) {
  Spot best{{}, 1e10f, 0};
  for (auto s : r.segments) {
    float x = s.b.x - s.a.x, y = s.b.y - s.a.y;
    float t = std::clamp(((p.x - s.a.x) * x + (p.y - s.a.y) * y) / (x * x + y * y), 0.f, 1.f);
    Pt q{s.a.x + t * x, s.a.y + t * y};
    float d = distance(q, p);
    if (d < best.distance)
      best = {q, d, s.bend};
  }
  return best;
}
}  // namespace nnc
