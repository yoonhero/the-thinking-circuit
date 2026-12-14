#import "chip_engraving.hpp"
#import "composer.hpp"  // Shared AppKit sRGB paint.
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
// Curves leave and enter each contact horizontally, like the leads on the case.
void engraveTo(NSBezierPath* net, NSPoint to) {
  NSPoint from = net.currentPoint;
  CGFloat shoulder = std::clamp((to.x - from.x) * .36, -15., 15.);
  [net curveToPoint:to controlPoint1:NSMakePoint(from.x + shoulder, from.y)
                         controlPoint2:NSMakePoint(to.x - shoulder, to.y)];
}
// A dark floor sits towards the light; only the opposite lip catches it.
void strokeEngraving(NSBezierPath* path, bool compact = false) {
  path.lineWidth = compact ? 3.2 : chip_trace_width;
  [rgb(0x62615c) setStroke];
  [path stroke];
  [NSGraphicsContext saveGraphicsState];
  auto offset = [NSAffineTransform transform];
  [offset translateXBy:-.125 yBy:-.24];
  [offset concat];
  path.lineWidth = 1.45;
  [rgb(0x090a0c) setStroke];
  [path stroke];
  [NSGraphicsContext restoreGraphicsState];
}
}  // namespace

NSRect chip_name_slot(NSRect body) {
  return NSMakeRect(NSMinX(body) + 25, NSMidY(body) - 14.5, NSWidth(body) - 50, 29);
}

ChipEngraving chip_engraving(const Graph& graph, NSRect body, NSRect slot,
                             const std::map<NodeId, CGFloat>& pinY, bool compact) {
  if (graph.nodes.empty())
    return {};
  // The caller supplies the public port centers. Only the internal operators are fitted.
  NSRect band = NSInsetRect(body, 32, 14);
  const CGFloat mid = NSMidY(slot), clearance = NSHeight(slot) / 2 + 10;
  const CGFloat leftRail = NSMinX(slot) - 5, rightRail = NSMaxX(slot) + 5;
  auto [left, right] = std::minmax_element(graph.nodes.begin(), graph.nodes.end(),
                                           [](const Node& a, const Node& b) { return a.x < b.x; });
  auto [top, bottom] = std::minmax_element(graph.nodes.begin(), graph.nodes.end(),
                                           [](const Node& a, const Node& b) { return a.y < b.y; });
  size_t inputs = std::count_if(graph.nodes.begin(), graph.nodes.end(),
                                [](const Node& n) { return n.kind == Kind::Input; });
  size_t outputs = std::count_if(graph.nodes.begin(), graph.nodes.end(),
                                 [](const Node& n) { return n.kind == Kind::Output; });
  auto center = [&](const Node& n) {
    // On a simple fan-in or fan-out the contact can sit right at the single terminal.
    if (graph.nodes.size() == inputs + outputs + 1) {
      if (inputs > 1 && outputs == 1)
        return NSMakePoint(rightRail + 5, mid);
      if (outputs > 1 && inputs == 1)
        return NSMakePoint(leftRail - 5, mid);
    }
    double y = std::clamp((n.y - (top->y + bottom->y) / 2) /
                              std::max(50., (bottom->y - top->y) / 2), -1., 1.);
    CGFloat offset = std::lerp(clearance, NSHeight(band) / 2, std::abs(y));
    return NSMakePoint(NSMidX(band) + (n.x - (left->x + right->x) / 2) * NSWidth(band) /
                                          std::max(180., right->x - left->x),
                       mid + (y <= 0 ? -offset : offset));
  };
  auto terminal = [&](const PortRef& ref) {
    const Node& n = *graph.find(ref.node);
    if (n.kind == Kind::Input || n.kind == Kind::Output)
      return NSMakePoint(n.kind == Kind::Input ? NSMinX(body) : NSMaxX(body), pinY.at(n.id));
    NSPoint p = center(n);
    // In the small silhouette the contact becomes a single junction.
    if (compact) return p;
    int count = ref.side == Side::In ? input_count(n) : output_count(n);
    p.x += ref.side == Side::In ? -5 : 5;
    if (count > 1)
      p.y += 4. * ref.index / (count - 1) - 2.;
    return p;
  };
  // Keep each output's branches together so crossover gaps never break a true fan-out.
  using Source = std::pair<NodeId, int>;
  std::map<Source, size_t> fanout;
  if (compact)
    for (const auto& edge : graph.edges)
      ++fanout[{edge.from.node, edge.from.index}];
  std::map<Source, NSBezierPath*> nets;
  for (const auto& edge : graph.edges) {
    Source source{edge.from.node, edge.from.index};
    bool inlet = pinY.contains(edge.from.node), outlet = pinY.contains(edge.to.node);
    // At card size the ports and their major branches identify the circuit.
    // Leave out individual internal runs; never draw a shortcut between unconnected pins.
    if (compact && !inlet && !outlet && fanout.at(source) == 1)
      continue;
    auto& net = nets[source];
    if (!net) {
      net = [NSBezierPath bezierPath];
      net.lineJoinStyle = NSLineJoinStyleRound;
    }
    NSPoint from = terminal(edge.from), to = terminal(edge.to);
    [net moveToPoint:from];
    if ((from.x <= leftRail && to.x <= leftRail) || (from.x >= rightRail && to.x >= rightRail)) {
      engraveTo(net, to);
      continue;
    }
    CGFloat outLead = inlet ? 10 : from.x <= leftRail ? 0 : 3;
    CGFloat inLead = outlet ? 10 : to.x >= rightRail ? 0 : 3;
    NSPoint first = NSMakePoint(from.x + outLead, from.y);
    NSPoint last = NSMakePoint(to.x - inLead, to.y);
    [net lineToPoint:first];
    // Keep the whole editable name clear, including the caret of a long name.
    // A centered public port turns in the side margin before entering the face.
    if ((inlet || from.x <= leftRail) &&
        (std::abs(first.y - mid) < clearance || (first.y - mid) * (last.y - mid) < 0)) {
      CGFloat lane = last.y > mid ? mid + clearance : mid - clearance;
      [net curveToPoint:NSMakePoint(leftRail + 15, lane)
          controlPoint1:NSMakePoint(leftRail, first.y)
          controlPoint2:NSMakePoint(leftRail - 5, lane)];
    }
    NSPoint start = net.currentPoint;
    if ((outlet || to.x >= rightRail) &&
        (std::abs(last.y - mid) < clearance || (start.y - mid) * (last.y - mid) < 0)) {
      CGFloat lane = start.y > mid ? mid + clearance : mid - clearance;
      engraveTo(net, NSMakePoint(rightRail - 15, lane));
      [net curveToPoint:last controlPoint1:NSMakePoint(rightRail + 5, lane)
                             controlPoint2:NSMakePoint(rightRail, last.y)];
    } else if ((start.y - mid) * (last.y - mid) < 0) {
      // Internal connection crossing between halves: follow the nearer end of the inscription.
      CGFloat side = (start.x + last.x) / 2 < NSMidX(slot) ? leftRail : rightRail;
      CGFloat turn = side == leftRail ? -4 : 4;
      engraveTo(net, NSMakePoint(side, start.y));
      [net curveToPoint:NSMakePoint(side, last.y)
          controlPoint1:NSMakePoint(side + 2 * turn, start.y)
          controlPoint2:NSMakePoint(side + 2 * turn, last.y)];
      engraveTo(net, last);
    } else {
      engraveTo(net, last);
    }
    [net lineToPoint:to];
  }
  NSMutableArray* traces = [NSMutableArray arrayWithCapacity:nets.size()];
  for (auto& [source, net] : nets)
    [traces addObject:net];
  if (compact) return {traces, nil};
  NSBezierPath* contacts = [NSBezierPath bezierPath];
  for (const Node& n : graph.nodes) {
    if (n.kind == Kind::Input || n.kind == Kind::Output)
      continue;
    NSPoint p = center(n);
    // Each operator leaves one machined land. Its sides meet the actual input/output slots.
    CGFloat halfHeight = input_count(n) > 1 || output_count(n) > 1 ? 3.5 : 2.3;
    [contacts appendBezierPathWithRoundedRect:NSMakeRect(p.x - 5, p.y - halfHeight, 10, 2 * halfHeight)
                                       xRadius:1.8 yRadius:1.8];
  }
  return {traces, contacts};
}

void draw_chip_engraving(const ChipEngraving& engraving, bool compact) {
  for (NSBezierPath* net in engraving.nets) {
    [rgb(0x1b1d20) setStroke];
    net.lineWidth = 3.5;
    [net stroke];
    strokeEngraving(net, compact);
  }
  strokeEngraving(engraving.contacts);
}
void draw_packaged_engraving(const Graph& graph, NSRect body, bool compact) {
  const auto inputs = std::count_if(graph.nodes.begin(), graph.nodes.end(),
                                    [](const Node& n) { return n.kind == Kind::Input; });
  const auto outputs = std::count_if(graph.nodes.begin(), graph.nodes.end(),
                                     [](const Node& n) { return n.kind == Kind::Output; });
  const CGFloat units = NSWidth(body) / kChipBodyWidth;
  std::map<NodeId, CGFloat> pins;
  int in = 0, out = 0;
  for (const auto& n : graph.nodes) {
    if (n.kind == Kind::Input) pins[n.id] = NSMidY(body) + units * chip_port_y(int(inputs), in++);
    if (n.kind == Kind::Output) pins[n.id] = NSMidY(body) + units * chip_port_y(int(outputs), out++);
  }
  draw_chip_engraving(chip_engraving(graph, body, chip_name_slot(body), pins, compact), compact);
}
}  // namespace nnc
