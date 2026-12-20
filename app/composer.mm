// Native circuit naming surface. Text controls stay installed while their contents change.
#import "composer.hpp"
#import "chip_engraving.hpp"
#import "settings_view.hpp"
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <SDL3/SDL.h>
using namespace nnc;

namespace {
constexpr CGFloat header = 64, footer = 90;
NSArray<NSString*>* colors(Language language) {
  return localized(language, @[ @"Ink", @"Teal", @"Ochre", @"Plum", @"Olive", @"Slate" ],
                   @[ @"잉크", @"청록", @"황토", @"자주", @"올리브", @"청회" ]);
}
NSArray<NSString*>* shapes(Language language) {
  return localized(language, @[ @"Square", @"Circle", @"Diamond" ], @[ @"사각형", @"원형", @"마름모" ]);
}
NSString* headingForPin(const Node& pin, Language language) {
  return pin.kind == Kind::Input ? localized(language, @"Input", @"입력") : localized(language, @"Output", @"출력");
}
NSString* appearanceLabel(const Node& pin, Language language) {
  return [NSString stringWithFormat:localized(language, @"%@ %@ shape and color", @"%@ %@ 모양과 색"),
                                    headingForPin(pin, language), ns(pin.port_label())];
}
NSColor* portPaint(int i) { return rgb(kPortColors[std::clamp(i, 0, 5)]); }
NSTextField* caption(NSString* text, NSRect frame, CGFloat size) {
  auto f = [NSTextField labelWithString:text];
  f.frame = frame;
  f.font = [NSFont systemFontOfSize:size];
  f.textColor = rgb(panelMuted);
  return f;
}
NSBezierPath* chipPath(NSRect r) {
  NSBezierPath* p = [NSBezierPath bezierPath];
  [p moveToPoint:NSMakePoint(NSMinX(r), NSMinY(r))];
  [p lineToPoint:NSMakePoint(NSMaxX(r) - 14, NSMinY(r))];
  [p lineToPoint:NSMakePoint(NSMaxX(r), NSMinY(r) + 14)];
  [p lineToPoint:NSMakePoint(NSMaxX(r), NSMaxY(r))];
  [p lineToPoint:NSMakePoint(NSMinX(r), NSMaxY(r))];
  [p closePath];
  return p;
}
NSBezierPath* symbolPath(NSRect r, NSInteger shape) {
  if (shape == 1)
    return [NSBezierPath bezierPathWithOvalInRect:r];
  if (shape != 2)
    return [NSBezierPath bezierPathWithRect:r];
  auto p = [NSBezierPath bezierPath];
  [p moveToPoint:NSMakePoint(NSMidX(r), NSMinY(r))];
  [p lineToPoint:NSMakePoint(NSMaxX(r), NSMidY(r))];
  [p lineToPoint:NSMakePoint(NSMidX(r), NSMaxY(r))];
  [p lineToPoint:NSMakePoint(NSMinX(r), NSMidY(r))];
  [p closePath];
  return p;
}
}  // namespace

@implementation NNCPreview
- (void)drawRect:(NSRect)dirty {
  [rgb(0xedece4) setFill];
  [[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:7 yRadius:7] fill];
  if (graph.nodes.empty())
    return;
  double l = 1e9, r = -l, t = l, b = -l;
  for (auto& n : graph.nodes) {
    // The package grows with its socket banks. Keep even the last socket inside the preview.
    auto box = body_box(n);
    double half_width = n.circuit ? 104 : 80;
    l = std::min(l, n.x - half_width);
    r = std::max(r, n.x + half_width);
    t = std::min(t, std::min(n.y - 75, double(box.y)));
    b = std::max(b, std::max(n.y + 80, double(box.y + box.h)));
  }
  std::vector<Route> routes;
  for (const auto& edge : graph.edges) {
    auto& route = routes.emplace_back(path(graph, edge));
    for (auto p : route.points) {
      l = std::min(l, double(p.x));
      r = std::max(r, double(p.x));
      t = std::min(t, double(p.y));
      b = std::max(b, double(p.y));
    }
  }
  auto size = self.bounds.size;
  double scale = std::min((size.width - 36) / (r - l), (size.height - 32) / (b - t));
  auto pos = [&](Pt p) {
    return NSMakePoint(size.width / 2 + (p.x - (r + l) / 2) * scale,
                       size.height / 2 + (p.y - (t + b) / 2) * scale);
  };
  [[NSColor colorWithSRGBRed:kCableInk.r green:kCableInk.g blue:kCableInk.b alpha:1] setStroke];
  for (const auto& route : routes) {
    NSBezierPath* line = [NSBezierPath bezierPath];
    bool first = true;
    for (auto p : route.points) {
      if (first)
        [line moveToPoint:pos(p)];
      else
        [line lineToPoint:pos(p)];
      first = false;
    }
    line.lineWidth = std::max(.7, kCableWidth * scale);
    line.lineJoinStyle = NSLineJoinStyleRound;
    line.lineCapStyle = NSLineCapStyleRound;
    [line stroke];
  }
  for (const auto& n : graph.nodes) {
    if (n.kind == Kind::Input || n.kind == Kind::Output) {
      auto pin = pos(port(n, n.kind == Kind::Input ? Side::Out : Side::In));
      CGFloat radius = std::max(4., 7 * scale);
      auto path = symbolPath(NSMakeRect(pin.x - radius, pin.y - radius, 2 * radius, 2 * radius), n.shape);
      [rgb(0xfbfbf7) setFill];
      [path fill];
      [portPaint(n.color) setStroke];
      path.lineWidth = 2;
      [path stroke];
      [portPaint(n.color) setFill];
      [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(pin.x - 1.6, pin.y - 1.6, 3.2, 3.2)] fill];
      auto style = [NSMutableParagraphStyle new];
      style.alignment = NSTextAlignmentCenter;
      style.lineBreakMode = NSLineBreakByTruncatingTail;
      [ns(n.port_label()) drawInRect:NSMakeRect(pin.x - 60, pin.y - radius - 20, 120, 18)
                      withAttributes:@{
                        NSFontAttributeName : [NSFont monospacedSystemFontOfSize:11
                                                                          weight:NSFontWeightRegular],
                        NSForegroundColorAttributeName : portPaint(n.color),
                        NSParagraphStyleAttributeName : style
                      }];
      continue;
    }
    NSString* asset = ns(gate_asset(n, false));
    NSString* file = [[@(SDL_GetBasePath()) stringByAppendingPathComponent:@"art"]
        stringByAppendingPathComponent:[asset stringByAppendingString:@".svg"]];
    NSImage* img = [[NSImage alloc] initWithContentsOfFile:file];
    auto art = gate_image_box(n, anchor(n));
    auto origin = pos({art.x, art.y});
    [img drawInRect:NSMakeRect(origin.x, origin.y, art.w * scale, art.h * scale)
              fromRect:NSZeroRect
             operation:NSCompositingOperationSourceOver
              fraction:1
        respectFlipped:YES
                 hints:nil];
    if (n.circuit) {
      Box box = body_box(n);
      NSPoint origin = pos({box.x, box.y});
      CGFloat unit = box.w * scale / 230.;
      [NSGraphicsContext saveGraphicsState];
      auto transform = [NSAffineTransform transform];
      [transform translateXBy:origin.x yBy:origin.y];
      [transform scaleBy:unit];
      [transform concat];
      draw_packaged_engraving(*n.circuit, NSMakeRect(0, 0, 230, box.h * scale / unit), scale < .7);
      [NSGraphicsContext restoreGraphicsState];
      int in = 0, out = 0;
      for (const Node& pin : n.circuit->nodes) {
        if (pin.kind != Kind::Input && pin.kind != Kind::Output) continue;
        bool input = pin.kind == Kind::Input;
        auto at = pos(port(n, input ? Side::In : Side::Out, input ? in++ : out++));
        CGFloat edge_x = input ? origin.x : origin.x + box.w * scale;
        [rgb(0x141519) setFill];
        NSRectFill(NSMakeRect(std::min(at.x, edge_x), at.y - unit, std::abs(at.x - edge_x), 2 * unit));
        CGFloat r = 5 * scale;
        auto socket = symbolPath(NSMakeRect(at.x - r, at.y - r, 2 * r, 2 * r), pin.shape);
        [rgb(0xfbfbf7) setFill];
        [socket fill];
        [portPaint(pin.color) setStroke];
        socket.lineWidth = 1.8 * scale;
        [socket stroke];
        [portPaint(pin.color) setFill];
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(at.x - 1.7 * scale, at.y - 1.7 * scale,
                                                            3.4 * scale, 3.4 * scale)] fill];
      }
    }
    if (n.kind == Kind::AddConst || n.kind == Kind::MulConst || n.circuit) {
      bool constant = !n.circuit;
      Box b = constant ? constant_slot(n) : body_box(n);
      auto at = pos(b.center());
      NSString* value = ns(constant ? number(n.constant) : n.name);
      CGFloat fontSize = std::max<CGFloat>(2, (constant ? 11 : 13) * scale);
      auto font = [NSFont monospacedSystemFontOfSize:fontSize weight:NSFontWeightMedium];
      NSDictionary* attrs = @{ NSFontAttributeName:font,
                               NSForegroundColorAttributeName:rgb(constant ? 0x141519 : 0xfbfbf7) };
      auto width = [value sizeWithAttributes:attrs].width;
      CGFloat name_width = b.w * scale * (constant ? 1 : 180. / 230.);
      if (width > name_width) {
        font = [NSFont monospacedSystemFontOfSize:fontSize*name_width/width weight:NSFontWeightMedium];
        attrs = @{ NSFontAttributeName:font, NSForegroundColorAttributeName:attrs[NSForegroundColorAttributeName] };
      }
      auto size = [value sizeWithAttributes:attrs];
      [value drawAtPoint:NSMakePoint(at.x-size.width/2,at.y-size.height/2) withAttributes:attrs];
    }
    if (n.circuit) continue;  // Public pins drawn above retain their saved color and shape.
    // 단자 핀을 작업대와 같은 좌표(port())에 그려 선 끝과 게이트가 붙어 보이게 한다.
    [rgb(0x141519) setFill];
    for (int i = 0; i < input_count(n); ++i) {
      auto q = pos(port(n, Side::In, i));
      NSRectFill(NSMakeRect(q.x - 4 * scale, q.y - 4 * scale, 8 * scale, 8 * scale));
    }
    for (int i = 0; i < output_count(n); ++i) {
      auto q = pos(port(n, Side::Out, i));
      [[NSBezierPath
          bezierPathWithOvalInRect:NSMakeRect(q.x - 4 * scale, q.y - 4 * scale, 8 * scale, 8 * scale)] fill];
    }
  }
}
@end

// The glyph and its hit target share a center. AppKit supplies keyboard and AX button actions.
@interface NNCPinButton : NSButton
@property NSInteger shape;
@property NSInteger colorIndex;
@property BOOL swatch;
@end
@implementation NNCPinButton
- (void)drawRect:(NSRect)dirty {
  CGFloat size = self.swatch ? 14 : 12;
  NSRect box = NSMakeRect((NSWidth(self.bounds) - size) / 2, (NSHeight(self.bounds) - size) / 2, size, size);
  auto path = symbolPath(box, self.shape);
  auto ink = portPaint(int(self.colorIndex));
  [ink setStroke];
  [ink setFill];
  if (self.swatch)
    [path fill];
  else {
    path.lineWidth = 2;
    [path stroke];
    [[NSBezierPath bezierPathWithOvalInRect:NSInsetRect(box, 4, 4)] fill];
  }
  if (self.state == NSControlStateValueOn || self.window.firstResponder == self) {
    [[NSColor darkGrayColor] setStroke];
    [[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds, 2, 2) xRadius:4 yRadius:4] stroke];
  }
}
@end

@interface NNCChipPaper : NNCFlipped
@property NSRect body;
- (void)engraveCircuit:(const Graph&)graph;
@end
@implementation NNCChipPaper {
  ChipEngraving _engraving;
}
- (void)engraveCircuit:(const Graph&)graph {
  std::map<NodeId, CGFloat> pinY;
  for (NNCPinButton* pin in self.subviews)
    if ([pin isKindOfClass:NNCPinButton.class])
      pinY.emplace(pin.tag, NSMidY(pin.frame));
  _engraving = chip_engraving(graph, self.body, chip_name_slot(self.body), pinY);
}
- (void)drawRect:(NSRect)dirty {
  [rgb(0xfbfbf7) setFill];
  NSRectFill(dirty);
  [rgb(0xcdd1c6) setFill];
  for (CGFloat y = 8; y < NSHeight(self.bounds); y += 20)
    for (CGFloat x = 8; x < NSWidth(self.bounds); x += 20)
      NSRectFill(NSMakeRect(x, y, 1.5, 1.5));
  if (NSIsEmptyRect(self.body))
    return;
  [rgb(0x141519) setFill];
  [chipPath(self.body) fill];
  NSBezierPath* face = chipPath(NSInsetRect(self.body, 2, 2));
  [rgb(0x1f201d) setFill];
  [face fill];
  [rgb(0x414347) setStroke];
  [chipPath(NSInsetRect(self.body, 5, 5)) stroke];
  draw_chip_engraving(_engraving);
  for (NSView* v in self.subviews) {
    if (![v isKindOfClass:NNCPinButton.class])
      continue;
    BOOL left = NSMidX(v.frame) < NSMidX(self.body);
    [rgb(0x141519) setFill];
    CGFloat start = left ? NSMidX(v.frame) + 6 : NSMaxX(self.body);
    CGFloat end = left ? NSMinX(self.body) : NSMidX(v.frame) - 6;
    NSRectFill(NSMakeRect(start, NSMidY(v.frame) - chip_trace_width / 2, end - start, chip_trace_width));
  }
}
@end

@interface NNCPickerShield : NNCFlipped
@property(copy) void (^closePicker)(void);
@end
@implementation NNCPickerShield
- (void)mouseDown:(NSEvent*)e {
  self.closePicker();
}
@end

@interface NNCInlineTextField : NSTextField
@end
@implementation NNCInlineTextField
- (void)drawRect:(NSRect)dirty {
  [super drawRect:dirty];
  if (self.currentEditor) {
    CGFloat width = std::min(NSWidth(self.bounds) - 8,
        std::max<CGFloat>(20, [self.stringValue sizeWithAttributes:@{NSFontAttributeName:self.font}].width + 6));
    CGFloat x = self.alignment == NSTextAlignmentCenter ? (NSWidth(self.bounds) - width) / 2 :
                self.alignment == NSTextAlignmentRight ? NSWidth(self.bounds) - width - 4 : 4;
    CGFloat y = NSHeight(self.bounds) - 1;
    auto marks = [NSBezierPath bezierPath];
    [marks moveToPoint:NSMakePoint(x, y - 3)];
    [marks lineToPoint:NSMakePoint(x, y)];
    [marks lineToPoint:NSMakePoint(x + 4, y)];
    [marks moveToPoint:NSMakePoint(x + width - 4, y)];
    [marks lineToPoint:NSMakePoint(x + width, y)];
    [marks lineToPoint:NSMakePoint(x + width, y - 3)];
    [[self.textColor colorWithAlphaComponent:.65] setStroke];
    [marks stroke];
  }
}
@end

@implementation NNCComposer {
  CircuitDraft* _draft;
  CircuitDraft _original;
  Language _language;
  void (^_action)(NSString*, NSString*);
  BOOL _editingDefinition, _circuitView, _discard;
  NSScrollView* _scroll;
  NNCChipPaper* _paper;
  NNCFlipped* _tools;
  NNCPickerShield* _shield;
  NSMutableArray<NSControl*>* _order;
  NSMutableArray<NSControl*>* _choices;
  NNCPinButton* _anchor;
  NSTextField* _message;
  NSTextField* _active;
  NSString* _startValue;
}
- (instancetype)initWithFrame:(NSRect)r
                        draft:(CircuitDraft&)draft
                      editing:(BOOL)editing
                     language:(Language)language
                       action:(void (^)(NSString*, NSString*))action {
  if ((self = [super initWithFrame:r])) {
    _draft = &draft;
    _original = draft;
    _language = language;
    _editingDefinition = editing;
    _action = [action copy];
    self.wantsLayer = YES;
    self.layer.cornerRadius = 9;
    self.layer.masksToBounds = YES;
    self.layer.borderWidth = 1;
    self.layer.borderColor = rgb(panelLine).CGColor;
    self.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
    [self setAccessibilityElement:YES];
    [self setAccessibilityRole:NSAccessibilityGroupRole];
    [self setAccessibilityLabel:editing ? localized(language, @"Edit name and ports", @"회로 이름·단자 편집")
                                        : localized(language, @"Save circuit", @"회로 저장")];
    [self build];
  }
  return self;
}
- (BOOL)acceptsFirstResponder {
  return YES;
}
- (void)drawRect:(NSRect)dirty {
  [rgb(panelPaper) setFill];
  NSRectFill(dirty);
  [rgb(panelLine) setFill];
  NSRectFill(NSMakeRect(0, header - 1, NSWidth(self.bounds), 1));
  NSRectFill(NSMakeRect(0, NSHeight(self.bounds) - footer, NSWidth(self.bounds), 1));
}
- (NNCButton*)button:(NSString*)title
                  id:(NSString*)key
                 box:(NSRect)r
                  in:(NSView*)parent
             primary:(BOOL)primary {
  auto b = [NNCButton buttonWithTitle:title target:self action:@selector(press:)];
  b.identifier = key;
  b.frame = r;
  b.bordered = NO;
  b.focusRingType = NSFocusRingTypeNone;
  BOOL save = [key isEqual:@"save"] || [key isEqual:@"discard"];
  b.wantsLayer = YES;
  b.layer.cornerRadius = 5;
  b.layer.backgroundColor = rgb(primary ? (save ? panelInk : 0xddeae3) : 0xedece4).CGColor;
  b.attributedTitle = [[NSAttributedString alloc]
      initWithString:title
          attributes:@{
            NSFontAttributeName : [NSFont systemFontOfSize:13 weight:NSFontWeightMedium],
            NSForegroundColorAttributeName : rgb(primary ? (save ? panelPaper : panelTeal) : panelInk)
          }];
  [b setAccessibilityLabel:title];
  [parent addSubview:b];
  [_order addObject:b];
  return b;
}
- (NSTextField*)field:(NSString*)text
                  box:(NSRect)r
                   id:(NSString*)key
                  tag:(NodeId)tag
                label:(NSString*)label
                align:(NSTextAlignment)align
                color:(NSColor*)color {
  auto f = [NNCInlineTextField textFieldWithString:text];
  f.frame = r;
  f.identifier = key;
  f.toolTip = text;
  f.tag = tag;
  f.bordered = NO;
  f.bezeled = NO;
  f.drawsBackground = NO;
  f.focusRingType = f.cell.focusRingType = NSFocusRingTypeNone;
  f.cell.usesSingleLineMode = YES;
  f.cell.scrollable = YES;
  f.lineBreakMode = NSLineBreakByTruncatingTail;
  f.font = [NSFont monospacedSystemFontOfSize:tag ? 15 : 18 weight:NSFontWeightMedium];
  f.alignment = align;
  f.textColor = color;
  f.delegate = (id<NSTextFieldDelegate>)self;
  [f setAccessibilityLabel:label];
  [_paper addSubview:f];
  [_order addObject:f];
  return f;
}
- (NNCPinButton*)symbol:(NSRect)r
                  shape:(int)shape
                  color:(int)color
                  label:(NSString*)label
                     id:(NSString*)key
                    tag:(NSInteger)tag
                 parent:(NSView*)parent {
  auto b = [[NNCPinButton alloc] initWithFrame:r];
  b.bordered = NO;
  b.title = @"";
  b.focusRingType = NSFocusRingTypeNone;
  b.shape = shape;
  b.colorIndex = color;
  b.tag = tag;
  b.identifier = key;
  b.target = self;
  b.action = @selector(press:);
  [b setAccessibilityLabel:label];
  [parent addSubview:b];
  return b;
}
- (void)build {
  [self.window makeFirstResponder:self];
  for (NSView* v in [self.subviews copy])
    [v removeFromSuperview];
  _active = nil;
  _startValue = nil;
  _shield = nil;
  _anchor = nil;
  _choices = nil;
  _order = [NSMutableArray array];
  CGFloat w = NSWidth(self.bounds), h = NSHeight(self.bounds), stageH = h - header - footer;
  auto word = [&](NSString* en, NSString* ko) { return localized(_language, en, ko); };
  auto title = caption(_editingDefinition ? word(@"Edit circuit", @"회로 편집") : word(@"Save circuit", @"회로 저장"),
                       NSMakeRect(28, 20, 240, 28), 18);
  title.font = [NSFont systemFontOfSize:18 weight:NSFontWeightSemibold];
  title.textColor = rgb(panelInk);
  [self addSubview:title];
  auto close = [self button:@"×" id:@"close" box:NSMakeRect(w - 60, 14, 35, 32) in:self primary:NO];
  [close setAccessibilityLabel:word(@"Close", @"닫기")];
  int ins = 0, outs = 0;
  for (const auto& p : _draft->graph.nodes) {
    ins += p.kind == Kind::Input;
    outs += p.kind == Kind::Output;
  }
  _scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, header, w, stageH)];
  _scroll.drawsBackground = NO;
  _scroll.hasVerticalScroller = YES;
  _scroll.autohidesScrollers = YES;
  _scroll.scrollerStyle = NSScrollerStyleOverlay;
  CGFloat bodyH = std::max<CGFloat>(116, (std::max(ins, outs) - 1) * 58 + 40);
  CGFloat paperH = _circuitView ? stageH : std::max(stageH, bodyH + 126);
  _paper = [[NNCChipPaper alloc] initWithFrame:NSMakeRect(0, 0, w, paperH)];
  _scroll.documentView = _paper;
  [self addSubview:_scroll];
  CGFloat cx = w / 2, cy = paperH / 2;
  if (_circuitView) {
    auto preview = [[NNCPreview alloc] initWithFrame:NSMakeRect(52, 66, w - 104, paperH - 112)];
    preview->graph = _draft->graph;
    [_paper addSubview:preview];
  } else {
    _paper.body = NSMakeRect(cx - 115, cy - bodyH / 2, 230, bodyH);
    for (int side = 0; side < 2; ++side) {
      bool input = side == 0;
      CGFloat x = cx + (input ? -146 : 146);
      auto heading = caption(input ? word(@"Input", @"입력") : word(@"Output", @"출력"),
                             NSMakeRect(x - 34, cy - bodyH / 2 - 36, 68, 21), 12);
      heading.alignment = NSTextAlignmentCenter;
      [_paper addSubview:heading];
      int index = 0;
      for (const auto& pin : _draft->graph.nodes) {
        if (pin.kind != (input ? Kind::Input : Kind::Output))
          continue;
        CGFloat y = cy + (index++ - ((input ? ins : outs) - 1) / 2.) * 58;
        auto symbol = [self
            symbol:NSMakeRect(x - 15, y - 15, 30, 30)
             shape:pin.shape
             color:pin.color
             label:appearanceLabel(pin, _language)
                id:@"pin"
               tag:pin.id
            parent:_paper];
        [_order addObject:symbol];
        [self field:ns(pin.port_label())
                box:NSMakeRect(input ? x - 169 : x + 20, y - 12, 149, 25)
                 id:@"port-label"
                tag:pin.id
              label:[NSString stringWithFormat:word(@"%@ %d label", @"%@ %d 라벨"), heading.stringValue, index]
              align:input ? NSTextAlignmentRight : NSTextAlignmentLeft
              color:portPaint(pin.color)];
      }
    }
    [_paper engraveCircuit:_draft->graph];
  }
  auto name = [self field:ns(_draft->name)
          box:(_circuitView ? NSMakeRect(cx - 104, 17, 208, 29) : chip_name_slot(_paper.body))
           id:@"circuit-name"
          tag:0
        label:word(@"Circuit name", @"회로 이름")
        align:NSTextAlignmentCenter
        color:rgb(_circuitView ? 0x141519 : 0xfbfbf7)];
  if (!_circuitView) {
    NSRect line = name.frame;
    line.size.height = ceil([name.cell cellSizeForBounds:line].height);
    line.origin.y = NSMidY(_paper.body) - NSHeight(line) / 2;
    name.frame = line;
  }
  [self button:word(@"Part", @"조각")
            id:@"chip-view"
           box:NSMakeRect(w - 153, header + 8, 59, 28)
            in:self
       primary:!_circuitView];
  [self button:word(@"Circuit", @"회로")
            id:@"graph-view"
           box:NSMakeRect(w - 92, header + 8, 66, 28)
            in:self
       primary:_circuitView];
  if (!_editingDefinition && _draft->other_scope) {
    [self button:word(@"Selection", @"선택")
              id:@"selection"
             box:NSMakeRect(20, h - footer - 36, 80, 26)
              in:self
         primary:!_draft->all];
    [self button:word(@"All", @"전체") id:@"all" box:NSMakeRect(102, h - footer - 36, 48, 26) in:self primary:_draft->all];
  }
  _message = caption(@"", NSMakeRect(24, h - footer + 5, w - 48, 20), 12);
  _message.textColor = rgb(0xc94735);
  [self addSubview:_message];
  _tools = [[NNCFlipped alloc] initWithFrame:NSMakeRect(0, h - 63, w, 60)];
  [self addSubview:_tools];
  if (_discard) {
    for (NSControl* c in _order)
      c.enabled = NO;
    [_tools addSubview:caption(word(@"Discard your changes?", @"변경 내용을 버릴까요?"),
                               NSMakeRect(24, 18, w - 270, 26), 15)];
    [self button:word(@"Keep editing", @"계속 편집") id:@"keep" box:NSMakeRect(w - 234, 10, 110, 36) in:_tools primary:NO];
    [self button:word(@"Discard", @"버리기") id:@"discard" box:NSMakeRect(w - 112, 10, 84, 36) in:_tools primary:YES];
  } else {
    NSMutableArray* parts = [NSMutableArray array];
    for (auto [kind, count] : part_counts(_draft->graph))
      if (count)
        [parts addObject:[NSString stringWithFormat:@"%@ × %d", ns(part_name(kind, _language)), count]];
    [_tools addSubview:caption([parts componentsJoinedByString:@"　"], NSMakeRect(24, 0, w - 290, 20), 12)];
    if (!_editingDefinition) {
      auto b = [self button:_draft->fold_after ? word(@"☑ Fold after saving", @"☑ 저장 후 접기")
                                              : word(@"☐ Fold after saving", @"☐ 저장 후 접기")
                         id:@"fold-toggle"
                        box:NSMakeRect(22, 24, 152, 28)
                         in:_tools
                    primary:NO];
      b.font = [NSFont systemFontOfSize:12];
    }
    [self button:word(@"Cancel", @"취소") id:@"close" box:NSMakeRect(w - 198, 10, 70, 36) in:_tools primary:NO];
    [self button:word(@"Save", @"저장") id:@"save" box:NSMakeRect(w - 116, 10, 88, 36) in:_tools primary:YES];
  }
  // Keep consecutive text edits together, then visit the port pickers and actions.
  NSMutableArray<NSControl*>* ordered = [NSMutableArray array];
  for (NSString* key in @[@"circuit-name", @"port-label"])
    for (NSControl* c in _order)
      if ([c.identifier isEqual:key]) [ordered addObject:c];
  for (NSControl* c in _order)
    if (![ordered containsObject:c]) [ordered addObject:c];
  _order = ordered;
  NSMutableArray<NSControl*>* enabled = [NSMutableArray array];
  for (NSControl* c in _order)
    if (c.enabled) [enabled addObject:c];
  for (NSUInteger i = 0; i < enabled.count; ++i)
    enabled[i].nextKeyView = enabled[(i + 1) % enabled.count];
}
- (Node*)port:(NSInteger)tag {
  for (auto& pin : _draft->graph.nodes)
    if (pin.id == tag && (pin.kind == Kind::Input || pin.kind == Kind::Output))
      return &pin;
  return nullptr;
}
- (void)record:(NSTextField*)f {
  if (!f.tag)
    _draft->name = f.stringValue.UTF8String;
  else if (auto* p = [self port:f.tag]) {
    p->label = f.stringValue.UTF8String;
    if (*p->label == p->name)
      p->label.reset();
  }
}
- (void)controlTextDidBeginEditing:(NSNotification*)note {
  _active = note.object;
  _startValue = ns(_active.tag ? [self port:_active.tag]->port_label() : _draft->name);
  [(NSTextView*)_active.currentEditor setInsertionPointColor:_active.textColor];
  _active.needsDisplay = YES;
}
- (void)controlTextDidChange:(NSNotification*)note {
  auto f = (NSTextField*)note.object;
  [self record:f];
  f.needsDisplay = YES;
  _message.stringValue = @"";
}
- (void)controlTextDidEndEditing:(NSNotification*)note {
  auto f = (NSTextField*)note.object;
  [self record:f];
  f.needsDisplay = YES;
  _active = nil;
  _startValue = nil;
  f.toolTip = f.stringValue;
  if (f.tag) {
    for (NSControl* c in _order)
      if ([c.identifier isEqual:@"pin"] && c.tag == f.tag) {
        Node* p = [self port:f.tag];
        [c setAccessibilityLabel:appearanceLabel(*p, _language)];
      }
  }
}
- (BOOL)control:(NSControl*)ctrl textView:(NSTextView*)view doCommandBySelector:(SEL)cmd {
  if (view.hasMarkedText)
    return NO;
  if (cmd == @selector(insertTab:) || cmd == @selector(insertBacktab:)) {
    [self moveFocusFrom:ctrl direction:cmd == @selector(insertTab:) ? 1 : -1];
    return YES;
  }
  if (cmd == @selector(cancelOperation:)) {
    if (_startValue) {
      view.string = _startValue;
      [(NSTextField*)ctrl setStringValue:_startValue];
    }
    [self record:(NSTextField*)ctrl];
    [self.window makeFirstResponder:self];
    return YES;
  }
  if (cmd == @selector(insertNewline:)) {
    [self record:(NSTextField*)ctrl];
    [self.window makeFirstResponder:self];
    return YES;
  }
  return NO;
}
- (void)showError:(NSString*)message field:(std::optional<NodeId>)tag {
  if (tag.value_or(0) && _circuitView) {
    _circuitView = NO;
    [self build];
  }
  _message.stringValue = message;
  if (!tag) return;
  for (NSControl* field in _order) {
    if (![field isKindOfClass:NSTextField.class] || field.tag != *tag) continue;
    [field scrollRectToVisible:NSInsetRect(field.bounds, 0, -12)];
    if ([self.window makeFirstResponder:field])
      [(NSTextField*)field selectText:nil];
    break;
  }
}
- (NSPoint)flightOriginIn:(NSView*)host {
  NSRect r=NSIsEmptyRect(_paper.body)?_paper.visibleRect:_paper.body;
  return [_paper convertPoint:NSMakePoint(NSMidX(r),NSMidY(r)) toView:host];
}
- (void)dismissPicker {
  if (_shield)
    [self closePicker];
}
- (void)closePicker {
  [_shield removeFromSuperview];
  _shield = nil;
  _choices = nil;
  [_anchor scrollRectToVisible:_anchor.bounds];
  [self.window makeFirstResponder:_anchor];
  _anchor = nil;
}
- (void)picker:(NNCPinButton*)anchor {
  Node* pin = [self port:anchor.tag];
  if (!pin)
    return;
  _anchor = anchor;
  _choices = [NSMutableArray array];
  _shield = [[NNCPickerShield alloc] initWithFrame:self.bounds];
  __weak NNCComposer* owner = self;
  _shield.closePicker = ^{
    [owner closePicker];
  };
  [self addSubview:_shield];
  NSRect r = [anchor convertRect:anchor.bounds toView:self];
  CGFloat x = std::clamp<CGFloat>(NSMidX(r) - 93, 8, NSWidth(self.bounds) - 194);
  CGFloat y = NSMaxY(r) + 4;
  if (y + 88 > NSHeight(self.bounds) - 8)
    y = NSMinY(r) - 92;
  auto pop = [[NNCFlipped alloc] initWithFrame:NSMakeRect(x, y, 186, 88)];
  pop.wantsLayer = YES;
  pop.layer.backgroundColor = rgb(panelPaper).CGColor;
  pop.layer.cornerRadius = 7;
  pop.layer.borderColor = rgb(0xb5b8af).CGColor;
  pop.layer.borderWidth = 1;
  [_shield addSubview:pop];
  for (int i = 0; i < 3; ++i) {
    auto b = [self symbol:NSMakeRect(10 + 55 * i, 8, 52, 32)
                    shape:i
                    color:pin->color
                    label:shapes(_language)[i]
                       id:@"shape"
                      tag:i
                   parent:pop];
    b.state = pin->shape == i;
    [_choices addObject:b];
  }
  for (int i = 0; i < 6; ++i) {
    auto b = [self symbol:NSMakeRect(9 + 28 * i, 46, 28, 32)
                    shape:1
                    color:i
                    label:colors(_language)[i]
                       id:@"color"
                      tag:i
                   parent:pop];
    b.swatch = YES;
    b.state = pin->color == i;
    [_choices addObject:b];
  }
  paperEntrance(pop,self.reducedMotion,0,5,1,.12);
  [self.window makeFirstResponder:_choices[std::clamp(pin->shape, 0, 2)]];
}
- (void)press:(NSControl*)sender {
  NSString* k = sender.identifier;
  if (_discard && ![k isEqual:@"keep"] && ![k isEqual:@"discard"])
    return;
  if ([(NSTextView*)_active.currentEditor hasMarkedText]) return;
  if ((_circuitView && [k isEqual:@"graph-view"]) || (!_circuitView && [k isEqual:@"chip-view"]) ||
      (_draft->all && [k isEqual:@"all"]) || (!_draft->all && [k isEqual:@"selection"])) return;
  if ([k isEqual:@"pin"]) {
    [self picker:(NNCPinButton*)sender];
    return;
  }
  if ([k isEqual:@"color"] || [k isEqual:@"shape"]) {
    Node* p = [self port:_anchor.tag];
    if (!p)
      return;
    if ([k isEqual:@"color"])
      p->color = (int)sender.tag;
    else
      p->shape = (int)sender.tag;
    _anchor.colorIndex = p->color;
    _anchor.shape = p->shape;
    _anchor.needsDisplay = YES;
    for (NSControl* c in _order)
      if ([c.identifier isEqual:@"port-label"] && c.tag == p->id)
        [(NSTextField*)c setTextColor:portPaint(p->color)];
    [self closePicker];
    return;
  }
  if (_active)
    [self record:_active];
  [self.window makeFirstResponder:self];
  if ([k isEqual:@"save"]) {
    _action(@"save", ns(_draft->name));
    return;
  }
  if ([k isEqual:@"discard"]) {
    _action(@"close", @"");
    return;
  }
  if ([k isEqual:@"close"]) {
    if (*_draft == _original) {
      _action(@"close", @"");
      return;
    }
    _discard = YES;
  } else if ([k isEqual:@"keep"])
    _discard = NO;
  else if ([k isEqual:@"fold-toggle"])
    _action(@"fold-toggle", @"");
  else if ([k isEqual:@"chip-view"] || [k isEqual:@"graph-view"])
    _circuitView = [k isEqual:@"graph-view"];
  else if (([k isEqual:@"all"] || [k isEqual:@"selection"]) && _draft->all != [k isEqual:@"all"] &&
           _draft->other_scope) {
    std::swap(_draft->graph, *_draft->other_scope);
    _draft->all = !_draft->all;
  }
  [self build];
}
- (BOOL)handleKey:(NSEvent*)event {
  BOOL text = [self.window.firstResponder isKindOfClass:NSTextView.class];
  if (text && [(NSTextView*)self.window.firstResponder hasMarkedText])
    return NO;
  if (event.keyCode == 53) {
    if (_shield) {
      [self closePicker];
      return YES;
    }
    if (text)
      return NO;
    if (_discard) {
      _discard = NO;
      [self build];
      return YES;
    }
    if (*_draft == _original)
      _action(@"close", @"");
    else {
      _discard = YES;
      [self build];
    }
    return YES;
  }
  if (event.keyCode == 48) {
    NSControl* current = text ? nil : (NSControl*)self.window.firstResponder;
    if (text)
      for (NSControl* c in _order)
        if ([c isKindOfClass:NSTextField.class] && [(NSTextField*)c currentEditor] == self.window.firstResponder) {
          current = c;
          break;
        }
    [self moveFocusFrom:current
             direction:(event.modifierFlags & NSEventModifierFlagShift) ? -1 : 1];
    return YES;
  }
  BOOL enter = event.keyCode == 36 || event.keyCode == 76;
  if (enter && (event.modifierFlags & NSEventModifierFlagCommand)) {
    // The save shortcut belongs to the draft, never to a focused choice or discard button.
    if (_discard || _shield)
      return YES;
    if (_active)
      [self record:_active];
    [self.window makeFirstResponder:self];
    _action(@"save", ns(_draft->name));
    return YES;
  }
  if (!text && (enter || event.keyCode == 49) && [self.window.firstResponder isKindOfClass:NSButton.class]) {
    [(NSButton*)self.window.firstResponder performClick:nil];
    return YES;
  }
  return NO;
}
- (void)moveFocusFrom:(NSControl*)current direction:(NSInteger)direction {
  NSArray<NSControl*>* items = _shield ? _choices : _order;
  NSInteger i = [items indexOfObject:current];
  if (i == NSNotFound) i = direction > 0 ? -1 : 0;
  for (NSUInteger visited = 0; visited < items.count; ++visited) {
    i = (i + direction + (NSInteger)items.count) % (NSInteger)items.count;
    NSControl* next = items[i];
    if (!next.enabled || next.hidden) continue;
    [next scrollRectToVisible:next.bounds];
    [self.window makeFirstResponder:next];
    break;
  }
}
@end
