// Side-by-side revision proof. The miniature circuits use the same representation as the naming surface.
#import "composer.hpp"

namespace {
NSTextField* label(NSString* value, NSRect r, CGFloat size, NSFontWeight weight) {
  auto text = [NSTextField wrappingLabelWithString:value];
  text.frame = r;
  text.font = [NSFont systemFontOfSize:size weight:weight];
  text.textColor = rgb(0x141519);
  return text;
}

NSString* ports(const nnc::Graph& graph) {
  NSMutableArray* inputs = [NSMutableArray array];
  NSMutableArray* outputs = [NSMutableArray array];
  for (const auto& n : graph.nodes) {
    if (n.kind == nnc::Kind::Input) [inputs addObject:ns(n.port_label())];
    if (n.kind == nnc::Kind::Output) [outputs addObject:ns(n.port_label())];
  }
  return [NSString stringWithFormat:@"입력  %@\n출력  %@",
                                    inputs.count ? [inputs componentsJoinedByString:@" · "] : @"—",
                                    outputs.count ? [outputs componentsJoinedByString:@" · "] : @"—"];
}

void column(NSView* view, CGFloat x, CGFloat w, CGFloat graphHeight, NSString* title, const nnc::Graph& graph,
            BOOL render) {
  [view addSubview:label(title, NSMakeRect(x, 0, w, 26), 16, NSFontWeightSemibold)];
  if (render) {
    auto mini = [[NNCPreview alloc] initWithFrame:NSMakeRect(x, 32, w, graphHeight)];
    mini->graph = graph;
    [view addSubview:mini];
    auto portText = ports(graph);
    // Preserve every public label even in definitions with many ports.
    auto scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(x, 42 + graphHeight, w, 58)];
    scroll.drawsBackground = NO;
    scroll.hasVerticalScroller = YES;
    scroll.autohidesScrollers = YES;
    scroll.scrollerStyle = NSScrollerStyleOverlay;
    auto text = label(portText, NSMakeRect(0, 0, w - 12, 58), 13, NSFontWeightRegular);
    auto measured = [text.cell cellSizeForBounds:NSMakeRect(0, 0, w - 12, CGFLOAT_MAX)];
    text.frame = NSMakeRect(0, 0, w - 12, std::max<CGFloat>(58, ceil(measured.height)));
    text.toolTip = portText;
    scroll.documentView = text;
    [view addSubview:scroll];
  } else {
    [view addSubview:label(@"회로 구조를 확인할 수 없어요.", NSMakeRect(x, 44, w, 32), 14,
                           NSFontWeightRegular)];
  }
}
}  // namespace

NSView* revisionComparison(const nnc::RevisionReview& review, NSRect frame) {
  auto view = [[NNCFlipped alloc] initWithFrame:frame];
  CGFloat width = frame.size.width, h = frame.size.height, half = (width - 26) / 2;
  bool group = review.selected.size() > 1;
  // Costs stay pinned while arbitrarily long selections are reviewed. Each row identifies its board instance.
  auto scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, width, h - 84)];
  scroll.drawsBackground = NO;
  scroll.hasVerticalScroller = group;
  scroll.autohidesScrollers = YES;
  scroll.scrollerStyle = NSScrollerStyleOverlay;
  CGFloat rowHeight = group ? 174 : NSHeight(scroll.frame);
  auto listing =
      [[NNCFlipped alloc] initWithFrame:NSMakeRect(0, 0, width, rowHeight * review.selected.size())];
  CGFloat y = 0;
  for (auto id : review.selected) {
    const auto& old = *review.before.find(id);
    const auto& next = review.definitions.at(old.definition);
    auto it = review.issues.find(id);
    bool drawable = it == review.issues.end() || it->second != nnc::RevisionIssue::InvalidDefinition;
    auto row = [[NNCFlipped alloc] initWithFrame:NSMakeRect(0, y, width, rowHeight)];
    NSString* identity = group ? [NSString stringWithFormat:@" · #%u", id] : @"";
    column(row, 0, half, rowHeight - 102,
           [NSString stringWithFormat:@"현재 · %@%@   r%u", ns(old.name), identity, old.revision],
           *old.circuit, YES);
    column(row, half + 26, half, rowHeight - 102,
           [NSString stringWithFormat:@"수정본 · %@   r%u", ns(next.name), next.revision], next.graph,
           drawable);
    [row setAccessibilityElement:YES];
    [row setAccessibilityRole:NSAccessibilityGroupRole];
    [row setAccessibilityLabel:[NSString stringWithFormat:@"배치본 #%u %@ r%u, %@. 수정본 %@ r%u, %@", id,
                                                          ns(old.name), old.revision, ports(*old.circuit),
                                                          ns(next.name), next.revision, ports(next.graph)]];
    [listing addSubview:row];
    y += rowHeight;
  }
  scroll.documentView = listing;
  [view addSubview:scroll];
  if (review.candidate) {
    [view addSubview:label(ns(review.cost), NSMakeRect(0, h - 76, width, 26), 15, NSFontWeightSemibold)];
    [view addSubview:label(ns(review.parts), NSMakeRect(0, h - 47, width, 44), 13, NSFontWeightRegular)];
  }
  return view;
}
