#pragma once
#import <AppKit/AppKit.h>
#include "graph.hpp"

namespace nnc {
// Geometry is in flipped (y-down) logical points, including the shared slot for the chip inscription.
inline constexpr CGFloat chip_trace_width = 2;
NSRect chip_name_slot(NSRect body);

struct ChipEngraving {
  NSArray<NSBezierPath*>* nets;
  NSBezierPath* contacts;
};

ChipEngraving chip_engraving(const Graph& graph, NSRect body, NSRect name_slot,
                             const std::map<NodeId, CGFloat>& pin_y, bool compact = false);
void draw_chip_engraving(const ChipEngraving& engraving, bool compact = false);
// The board, library and graph preview use the same socket pitch. Body width is 230 design points.
void draw_packaged_engraving(const Graph& graph, NSRect body, bool compact);
}  // namespace nnc
