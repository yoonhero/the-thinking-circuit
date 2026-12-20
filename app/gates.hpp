#pragma once
#include "draw.hpp"
#include "graph.hpp"
#include <array>
#include <optional>

namespace nnc {
struct Box {
  float x = 0, y = 0, w = 0, h = 0;
  bool operator==(const Box&) const = default;
  bool has(Pt p) const { return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h; }
  bool overlaps(Box b) const { return x < b.x + b.w && b.x < x + w && y < b.y + b.h && b.y < y + h; }
  Pt center() const { return {x + w / 2, y + h / 2}; }
};
inline constexpr std::array<unsigned, 6> kPortColors{0x54565c, 0x537c82, 0xa17d43, 0x8a6e87, 0x78855e, 0x627d99};
inline constexpr float kPrimitiveScale = 1.4f;
inline constexpr float kChipBodyWidth = 164.f;
inline constexpr float chip_port_y(int count, int index) { return (index - (count - 1) * .5f) * 36; }
float chip_body_height(int max_ports);
Pt anchor(const Node&);
Box gate_image_box(const Node&, Pt center, float scale = 1);
Box body_box(const Node&);
const char* gate_asset(const Node&, bool active);
const char* part_name(Kind, Language);
Box constant_slot(const Node&);
float constant_text_scale(Box slot, float measured_width);
inline constexpr float kConstantBaselineFromTop = 19;
Pt port(const Node&, Side, int index = 0);
float pin_radius(const Node&);
bool body_hit(const Node&, Pt);
void draw_pin(Draw&, Pt, Side, float scale = 1, float opacity = 1);
void draw_input_focus(Draw&, Pt, float radius, float width, Color);
void draw_public_pin(Draw&, Pt, const Node& pin, float scale = 1, float opacity = 1);
enum class GateView { Board, Tray, Ghost, EditingConstant };
void draw_gate_shadow(Draw&, const Node&, Pt center, bool active, float zoom, float lift, float opacity = 1);
void draw_gate(Draw&, const Node&, Pt center, float scale, bool active = false, float opacity = 1,
               GateView view = GateView::Board, float label_opacity = 1, Pt squash = {1,1}, float tilt = 0);
void center_text(Draw&, const std::string&, Pt, Font, Color);
std::string number(double);
// 편집 필드용: 같은 double로 되읽히는 가장 짧은 표기 (화면 표기 number()는 7자리로 줄인다)
std::string exact_number(double);
struct Segment {
  Pt a, b;
  size_t bend;
  float end_distance;  // Arc length at b on the visible centerline.
};
struct Route {
  std::vector<Pt> points;
  std::vector<Segment> segments;
  Pt mid;
  Pt at(float fraction) const;
};
inline constexpr float kSocketLead = 20;
Route route(Pt from, Pt to, const std::vector<Bend>& bends = {}, bool axis = false, std::optional<Side> loose = {});
Route path(const Graph&, const Edge&);
struct Spot {
  Pt point;
  float distance;
  size_t bend;
};
Spot closest(const Route&, Pt);
}  // namespace nnc
