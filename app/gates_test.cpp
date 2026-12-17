#include <algorithm>
#include "cable_motion.hpp"
#include "gates.hpp"
#include "session.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace nnc;
#define REQUIRE(x)                  \
  do {                              \
    if (!(x))                       \
      throw std::runtime_error(#x); \
  } while (false)
static void cable_response() {
  auto distance = [](Pt a, Pt b) { return std::hypot(a.x - b.x, a.y - b.y); };
  auto sample = [](CableMotion& cable, Pt socket, uint64_t ns) {
    std::array<Pt, 2> pins{{{kSocketLead, 0}, {socket.x - kSocketLead, socket.y}}};
    return cable.sample(route({0, 0}, socket), pins, ns);
  };
  constexpr uint64_t second = 1000000000;
  constexpr Pt end{320, 140};
  const auto rest = route({0, 0}, end);
  Pt reference_drag{}, reference_release{};
  for (int hz : {30, 60, 120}) {
    CableMotion cable;
    sample(cable, {320, 0}, second);
    Route dragged;
    for (int i = 1; i <= hz / 2; ++i) {
      const double t = double(i) / hz;
      dragged = sample(cable, {320, float(280 * t)}, second + std::llround(second * t));
    }
    const uint64_t stopped = second + second / 2;
    const auto duplicate = sample(cable, end, stopped);
    REQUIRE(duplicate.points.size() == dragged.points.size());
    for (size_t i = 0; i < dragged.points.size(); ++i)
      REQUIRE(distance(duplicate.points[i], dragged.points[i]) == 0);
    for (Pt pin : {Pt{0, 0}, Pt{kSocketLead, 0}, Pt{end.x - kSocketLead, end.y}, end})
      REQUIRE(closest(dragged, pin).distance < .001f);
    const auto releasing = sample(cable, end, stopped + second / 10);
    REQUIRE(distance(dragged.mid, rest.mid) > 2);
    REQUIRE(distance(releasing.mid, rest.mid) < distance(dragged.mid, rest.mid));
    if (hz == 30) {
      reference_drag = dragged.mid;
      reference_release = releasing.mid;
    }
    REQUIRE(distance(dragged.mid, reference_drag) < .001f);
    REQUIRE(distance(releasing.mid, reference_release) < .001f);
    for (int i = 2; i <= 8; ++i) sample(cable, end, stopped + i * second / 10);
    REQUIRE(cable.settled() && distance(sample(cable, end, stopped + second).mid, rest.mid) == 0);
  }

  CableMotion cable;
  sample(cable, {1000, 0}, second);
  REQUIRE(sample(cable, {900, 0}, second + second / 60).mid.y > 3);  // Pushing creates slack.
  REQUIRE(std::abs(sample(cable, {1100, 0}, second + second / 30).mid.y) < .01f);  // Pull taut.
  const Pt distant{2200, 700};
  auto resumed = sample(cable, distant, second * 2);
  REQUIRE(cable.settled() && distance(resumed.mid, route({0, 0}, distant).mid) == 0);
}

int main() {
  cable_response();
  for (auto k : {Kind::Add, Kind::Sub, Kind::Relu, Kind::MulConst, Kind::AddConst}) {
    Node n{1, k, "", 300, 420};
    for (int i = 0; i < input_count(n); ++i) {
      auto p = port(n, Side::In, i);
      REQUIRE(std::abs(p.x - (300 - 62 * kPrimitiveScale)) < .001f);
      REQUIRE(std::abs(p.y - (420 + (input_count(n) == 1 ? 0 : i == 0 ? -16 : 16) * kPrimitiveScale)) < .001f);
      REQUIRE(!body_hit(n, p));
    }
    REQUIRE(std::abs(port(n, Side::Out).x - (300 + 62 * kPrimitiveScale)) < .001f);
    if (k == Kind::AddConst || k == Kind::MulConst) {
      REQUIRE(constant_slot(n).w >= 34);  // Three Menlo 16 glyphs and four points of padding.
      REQUIRE(constant_slot(n).h >= 16);
    }
  }
  auto r = route({0, 10}, {200, 180}, {{60, 84, true}, {140, 110, false}}, true);
  REQUIRE(r.segments.front().b.x == 20 && r.segments.back().a.x == 180);
  for (Pt p : {Pt{60, 84}, Pt{140, 110}}) {
    REQUIRE(closest(r, p).distance == 0);
    REQUIRE(std::any_of(r.points.begin(), r.points.end(), [&](auto q) { return q.x == p.x && q.y == p.y; }));
  }
  // The cable, hit target, and travelling pulse share the rounded centerline.
  REQUIRE(r.points.size() == r.segments.size() + 1);
  for (size_t i = 0; i < r.segments.size(); ++i) {
    const auto& segment = r.segments[i];
    Pt a = r.points[i], b = r.points[i + 1];
    REQUIRE(segment.a.x == a.x && segment.a.y == a.y && segment.b.x == b.x && segment.b.y == b.y);
    auto hit = closest(r, {(a.x + b.x) / 2, (a.y + b.y) / 2});
    REQUIRE(hit.distance < .001f && hit.bend == segment.bend);
  }
  auto free = route({0, 10}, {200, 135});
  REQUIRE(free.points[1].x == 20 && free.points[1].y == 10);
  REQUIRE(free.points[2].x > 20 && free.points[2].y > 10);
  REQUIRE((free.points[2].y - 10) / (free.points[2].x - 20) < .4f);
  auto quarter = route({0, 0}, {200, 0}, {{40, 0, false}}).at(.25f);
  REQUIRE(quarter.x == 50 && quarter.y == 0);  // Distance rather than segment count.
  for (float t : {0.f, .1f, .25f, .5f, .8f, 1.f})
    REQUIRE(closest(r, r.at(t)).distance < .001f);
  // A Shift elbow can coincide with a manually clicked waypoint on the same axis.
  auto aligned = route({0, 10}, {170, 110}, {{75, 10, true}, {105, 70, false}}, false);
  REQUIRE(closest(aligned, {75, 10}).distance < .001f);
  std::puts("gates_test: PASS");
}
