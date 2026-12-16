#import "settings_view.hpp"
#import <QuartzCore/QuartzCore.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
using namespace nnc;

namespace {
constexpr unsigned ink = panelInk, paper = panelPaper, mute = panelMuted, line = panelLine;
constexpr unsigned teal = panelTeal, vermilion = 0xe24716;
NSFont* font(CGFloat size, bool mono = false) {
  return mono ? [NSFont monospacedSystemFontOfSize:size weight:NSFontWeightRegular]
              : [NSFont systemFontOfSize:size weight:NSFontWeightMedium];
}
void text(NSString* s, NSRect box, CGFloat size, NSColor* color, NSTextAlignment align = NSTextAlignmentLeft,
          bool mono = false) {
  auto style = [NSMutableParagraphStyle new];
  style.alignment = align;
  style.lineBreakMode = NSLineBreakByTruncatingTail;
  [s drawInRect:box
      withAttributes:@{
        NSFontAttributeName : font(size, mono),
        NSForegroundColorAttributeName : color,
        NSParagraphStyleAttributeName : style
      }];
}
void paint(NSRect box, CGFloat radius, NSColor* fill, NSColor* border = nil, CGFloat thickness = 1) {
  NSBezierPath* path = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(box, .5, .5)
                                                       xRadius:radius
                                                       yRadius:radius];
  [fill setFill];
  [path fill];
  if (border) {
    path.lineWidth = thickness;
    [border setStroke];
    [path stroke];
  }
}
void symbol(NSString* name, NSRect r) {
  NSImage* img = [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
  [img drawInRect:r
            fromRect:NSZeroRect
           operation:NSCompositingOperationSourceOver
            fraction:.85
      respectFlipped:YES
               hints:nil];
}
void grid(NSRect r, int stride) {
  [rgb(0xbab9ad) setFill];
  for (CGFloat y = NSMinY(r) + 4; y < NSMaxY(r); y += stride)
    for (CGFloat x = NSMinX(r) + 4; x < NSMaxX(r); x += stride)
      NSRectFill(NSMakeRect(x, y, 1.4, 1.4));
}
NSString* category(Page page) {
  switch (page) {
    case Page::Display:
      return @"display";
    case Page::Sound:
      return @"sound-page";
    case Page::Controls:
      return @"controls";
    default:
      return @"";
  }
}
}  // namespace

void paperEntrance(NSView* view, bool reduced, CGFloat dx, CGFloat dy, CGFloat scale, double sec) {
  auto layer = view.layer;
  [layer removeAnimationForKey:@"paper-entrance"];
  if (reduced || !view.window || !layer)
    return;
  auto alpha = [CABasicAnimation animationWithKeyPath:@"opacity"];
  alpha.fromValue = @(.25);
  alpha.toValue = @1;
  auto position = [CABasicAnimation animationWithKeyPath:@"transform"];
  position.fromValue = [NSValue
      valueWithCATransform3D:CATransform3DScale(CATransform3DMakeTranslation(dx, dy, 0), scale, scale, 1)];
  position.toValue = [NSValue valueWithCATransform3D:CATransform3DIdentity];
  auto group = [CAAnimationGroup animation];
  group.animations = @[ alpha, position ];
  group.duration = sec;
  group.timingFunction = [CAMediaTimingFunction functionWithControlPoints:.2:.8:.2:1];
  [layer addAnimation:group forKey:@"paper-entrance"];
}

// Keep tracking, keyboard focus, AX press and toggle value on the actual AppKit controls.
@interface NNCPaperRow : NSButton
@property BOOL categoryRow, toggle, primary, reduced, showEscape, gridOn;
@property(copy) NSString* languageAction;
@property(nonatomic) CGFloat knobProgress, hoverProgress;
@property NSInteger volume;
@end
@implementation NNCPaperRow {
  NSTrackingArea* _tracking;
}
- (BOOL)isFlipped {
  return YES;
}
- (void)setKnobProgress:(CGFloat)p {
  _knobProgress = p;
  self.needsDisplay = YES;
}
- (void)setHoverProgress:(CGFloat)p {
  _hoverProgress = p;
  self.needsDisplay = YES;
}
+ (id)defaultAnimationForKey:(NSString*)key {
  if ([key isEqual:@"knobProgress"] || [key isEqual:@"hoverProgress"])
    return [CABasicAnimation animation];
  return [super defaultAnimationForKey:key];
}
- (void)hover:(BOOL)on {
  if (self.reduced || !self.window) {
    self.hoverProgress = on;
    return;
  }
  [NSAnimationContext runAnimationGroup:^(NSAnimationContext* c) {
    c.duration = .14;
    self.animator.hoverProgress = on;
  }];
}
- (void)updateTrackingAreas {
  [super updateTrackingAreas];
  if (_tracking)
    [self removeTrackingArea:_tracking];
  _tracking = [[NSTrackingArea alloc]
      initWithRect:NSZeroRect
           options:NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
             owner:self
          userInfo:nil];
  [self addTrackingArea:_tracking];
}
- (void)mouseEntered:(NSEvent*)e {
  [self hover:YES];
}
- (void)mouseExited:(NSEvent*)e {
  [self hover:NO];
}
- (BOOL)becomeFirstResponder {
  BOOL ok = [super becomeFirstResponder];
  self.needsDisplay = YES;
  return ok;
}
- (BOOL)resignFirstResponder {
  BOOL ok = [super resignFirstResponder];
  self.needsDisplay = YES;
  return ok;
}
- (void)drawRect:(NSRect)dirty {
  NSRect box = self.bounds;
  CGFloat w = NSWidth(box), h = NSHeight(box), cy = NSMidY(box);
  BOOL focused = self.window && self.window.firstResponder == self;
  auto fg = rgb(self.enabled ? ink : 0x9c9e98);
  if (self.categoryRow) {
    CGFloat shift = 3 * std::max<CGFloat>(focused ? 1 : 0, self.hoverProgress);
    box.origin.x += shift;
    box.size.width -= shift;
    paint(box, 5, shift ? rgb(0xeff3eb) : rgb(paper, .82), rgb(shift ? teal : line));
    if (shift) {
      [rgb(teal) setFill];
      NSRectFill(NSMakeRect(NSMinX(box), 3, 3, h - 6));
    }
    auto id = self.identifier;
    NSString* icon = self.languageAction           ? @"globe"
                     : [id isEqual:@"display"]    ? @"viewfinder"
                     : [id isEqual:@"sound-page"] ? @"waveform"
                                                  : @"cursorarrow";
    symbol(icon, NSMakeRect(25 + shift, cy - 9, 18, 18));
    text(self.title, NSMakeRect(66 + shift, cy - 11, w - 245, 24), 16, fg);
    NSRect sample = NSMakeRect(w - 155, cy - 19, 85, 38);
    if (self.languageAction) {
      text(self.languageAction, NSMakeRect(w - 218, cy - 10, 158, 22), 14, rgb(teal), NSTextAlignmentRight);
    } else if ([id isEqual:@"display"]) {
      if (self.gridOn)
        grid(sample, 9);
      [rgb(ink) setFill];
      NSRectFill(NSMakeRect(NSMidX(sample) - 16, cy - 2.5, 32, 5));
    } else if ([id isEqual:@"sound-page"]) {
      for (int i = 0; i < 8; ++i) {
        CGFloat hh = 10 + 2 * i;
        paint(NSMakeRect(NSMidX(sample) - 29 + i * 8, cy - hh / 2, 5, hh), 1,
              rgb(i * 12.5 < self.volume ? teal : line));
      }
    } else {
      for (int i = 0; i < 2; ++i) {
        NSRect cap = NSMakeRect(NSMinX(sample) + 12 + i * 29, cy - 12, 25, 24);
        paint(cap, 3, rgb(paper), rgb(line));
        text(i ? @"⇧" : @"⌘", NSInsetRect(cap, 1, 3), 13, rgb(mute), NSTextAlignmentCenter, true);
      }
    }
    if (self.languageAction)
      symbol(@"arrow.left.arrow.right", NSMakeRect(w - 39, cy - 8, 17, 16));
    else
      symbol(@"chevron.right", NSMakeRect(w - 37, cy - 7, 13, 14));
  } else if (self.toggle) {
    if (focused)
      paint(NSInsetRect(box, 1, 1), 4, rgb(0xf0f2e8), rgb(ink), 1.5);
    [rgb(line) setFill];
    NSRectFill(NSMakeRect(0, h - 1, w, 1));
    text(self.title, NSMakeRect(13, cy - 10, w - 100, 25), 15, fg);
    NSRect track = NSMakeRect(w - 56, cy - 11, 42, 22);
    paint(track, 11, self.state == NSControlStateValueOn ? rgb(teal) : rgb(line));
    paint(NSMakeRect(track.origin.x + 4 + 20 * self.knobProgress, track.origin.y + 4, 14, 14), 7,
          rgb(paper));
  } else {
    if (focused || self.hoverProgress > .1 || self.primary)
      paint(NSInsetRect(box, 1, 1), 4, rgb(0xf2f4e9), rgb(focused ? ink : line), focused ? 1.7 : 1);
    if ([self.identifier isEqual:@"close"]) {
      symbol(@"xmark", NSMakeRect(w/2 - 8, cy - 8, 16, 16));
      return;
    }
    if ([self.identifier isEqual:@"lobby"]) {
      symbol(@"house", NSMakeRect(10, cy - 9, 18, 18));
      text(self.title, NSMakeRect(36, cy - 10, w - 40, 24), 14, fg, NSTextAlignmentLeft);
      return;
    }
    text(self.title, NSMakeRect(self.showEscape ? 4 : 0, cy - 10, self.showEscape ? w - 66 : w, 24), 14, fg,
         self.showEscape ? NSTextAlignmentLeft : NSTextAlignmentCenter);
    if (self.showEscape) {
      paint(NSMakeRect(w - 37, cy - 10, 34, 21), 3, rgb(0xf5f6ed), rgb(line));
      text(@"Esc", NSMakeRect(w - 37, cy - 8, 34, 20), 12, rgb(mute), NSTextAlignmentCenter, true);
    }
  }
}
@end

@interface NNCDisplayDemo : NNCFlipped
@property BOOL gridOn;
@end
@implementation NNCDisplayDemo
- (void)drawRect:(NSRect)dirty {
  paint(self.bounds, 5, rgb(paper), rgb(line));
  if (self.gridOn)
    grid(NSInsetRect(self.bounds, 5, 5), 14);
  NSString* file = [@(SDL_GetBasePath()) stringByAppendingPathComponent:@"art/relu-on.svg"];
  NSImage* img = [[NSImage alloc] initWithContentsOfFile:file];
  auto b = self.bounds;
  auto r = NSMakeRect(NSMidX(b) - 80, NSMidY(b) - 59, 160, 118);
  [img drawInRect:r
            fromRect:NSZeroRect
           operation:NSCompositingOperationSourceOver
            fraction:1
      respectFlipped:YES
               hints:nil];
}
@end
@interface NNCVolumeCell : NSSliderCell
@property BOOL muted;
@end
@implementation NNCVolumeCell
- (void)drawBarInside:(NSRect)r flipped:(BOOL)flipped {
  NSRect b = self.controlView.bounds;
  CGFloat step = (NSWidth(b) - 8) / 24.;
  for (int i = 0; i < 24; ++i)
    paint(NSMakeRect(4 + step * i, NSMidY(b) - 11, std::max(3., step - 4.), 22), 2,
          rgb(i < self.doubleValue * .24 ? (self.muted ? mute : teal) : line));
  if (self.controlView.window.firstResponder == self.controlView)
    [[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(b, 1, 1) xRadius:4 yRadius:4] stroke];
}
- (void)drawKnob:(NSRect)knobRect {
}
@end

@implementation NNCSettings {
  Page _page;
  Settings _values;
  void (^_action)(NSString*, NSString*);
  NNCFlipped* _content;
  NSMutableArray<NSControl*>* _order;
  NNCDisplayDemo* _demo;
  NSTextField* _percent;
  NSSlider* _volume;
  BOOL _keyboard;
}
- (instancetype)initWithFrame:(NSRect)r action:(void (^)(NSString*, NSString*))action {
  if ((self = [super initWithFrame:r])) {
    _action = [action copy];
    _page = Page::None;
    self.wantsLayer = YES;
    self.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
    self.autoresizingMask = NSViewMinXMargin | NSViewMaxXMargin | NSViewMinYMargin | NSViewMaxYMargin;
    self.accessibilityElement = YES;
    self.accessibilityRole = NSAccessibilityGroupRole;
  }
  return self;
}
- (BOOL)acceptsFirstResponder {
  return YES;
}
- (void)drawRect:(NSRect)dirty {
  if (_page != Page::Settings) return;
  // The four dots in the Trace wordmark double as the XOR truth table.
  for (int i = 0; i < 4; ++i) {
    NSRect dot = NSMakeRect(3 + 15 * (i % 2), 3 + 15 * (i / 2), 12, 12);
    auto mark = [NSBezierPath bezierPathWithOvalInRect:dot];
    if (i == 1 || i == 2) {
      [rgb(vermilion) setFill];
      [mark fill];
    } else {
      [rgb(ink) setStroke];
      mark.lineWidth = 2.25;
      [mark stroke];
    }
  }
}
- (NSTextField*)label:(NSString*)title at:(NSRect)r size:(int)size in:(NSView*)parent {
  auto f = [NSTextField labelWithString:title];
  f.frame = r;
  f.font = font(size);
  f.textColor = rgb(ink);
  [parent addSubview:f];
  return f;
}
- (NNCPaperRow*)row:(NSString*)title id:(NSString*)key rect:(NSRect)r in:(NSView*)parent {
  auto b = [[NNCPaperRow alloc] initWithFrame:r];
  b.identifier = key;
  b.title = title;
  b.target = self;
  b.action = @selector(press:);
  b.bordered = NO;
  b.focusRingType = NSFocusRingTypeNone;
  b.reduced = _values.reduced;
  b.accessibilityLabel = title;
  [parent addSubview:b];
  [_order addObject:b];
  return b;
}
- (void)press:(NSControl*)sender {
  if (NSApp.currentEvent.type == NSEventTypeLeftMouseUp ||
      NSApp.currentEvent.type == NSEventTypeLeftMouseDown)
    _keyboard = NO;
  NSString* value = sender == _volume
                        ? [NSString stringWithFormat:@"%d", 5 * int(std::lround(sender.doubleValue / 5.))]
                        : @"";
  if ([sender.identifier isEqual:@"language"])
    value = localized(_values.language, @"ko", @"en");
  _action(sender.identifier, value);
}
- (void)updateValues:(BOOL)animated {
  _demo.gridOn = _values.grid;
  _demo.needsDisplay = YES;
  _percent.stringValue = [NSString stringWithFormat:@"%d%%", _values.volume];
  ((NNCVolumeCell*)_volume.cell).muted = !_values.sound;
  _volume.needsDisplay = YES;
  if (_volume.integerValue != _values.volume)
    _volume.integerValue = _values.volume;
  for (NSControl* c in _order) {
    if (![c isKindOfClass:NNCPaperRow.class])
      continue;
    NNCPaperRow* row = (NNCPaperRow*)c;
    row.reduced = _values.reduced;
    row.volume = _values.sound ? _values.volume : 0;
    row.gridOn = _values.grid;
    row.needsDisplay = YES;
    auto id = row.identifier;
    if ([id isEqual:@"sample"])
      row.enabled = _values.sound;
    if (!row.toggle)
      continue;
    BOOL on = [id isEqual:@"grid"] ? _values.grid : [id isEqual:@"motion"] ? _values.reduced : _values.sound;
    // The knob may still be at its starting position when a second press reverses the target.
    const BOOL changed = (row.state == NSControlStateValueOn) != on;
    row.state = on ? NSControlStateValueOn : NSControlStateValueOff;
    row.accessibilityValue = on ? localized(_values.language, @"On", @"켜짐")
                                : localized(_values.language, @"Off", @"꺼짐");
    if (!animated || _values.reduced || !self.window)
      row.knobProgress = on;
    else if (changed)
      [NSAnimationContext runAnimationGroup:^(NSAnimationContext* ctx) {
        ctx.duration = .16;
        row.animator.knobProgress = on;
      }];
  }
  if (_values.reduced) {
    [self.layer removeAllAnimations];
    [_content.layer removeAllAnimations];
  }
}
- (void)show:(Page)page values:(const Settings&)values canGoHome:(BOOL)canGoHome {
  BOOL switchingLanguage = page == _page && _values.language != values.language;
  _values = values;
  if (page == _page && !switchingLanguage) {
    [self updateValues:YES];
    return;
  }
  Page previous = _page;
  _page = page;
  self.needsDisplay = YES;
  auto word = [&](NSString* en, NSString* ko) { return localized(values.language, en, ko); };
  BOOL home = page == Page::Settings;
  for (NSView* v in [self.subviews copy])
    [v removeFromSuperview];
  _order = [NSMutableArray array];
  _demo = nil;
  _percent = nil;
  _volume = nil;
  CGFloat w = NSWidth(self.bounds);
  CGFloat h = home ? 496 : page == Page::Controls ? 630 : 418;
  NSRect r = self.frame;
  r.origin.y += (NSHeight(r) - h) / 2;
  r.size.height = h;
  self.frame = r;
  auto display = word(@"Display", @"화면");
  auto sound = word(@"Sound", @"소리");
  auto controls = word(@"Controls", @"조작");
  NSString* title = home ? word(@"Settings", @"설정") : page == Page::Display ? display
                                                : page == Page::Sound ? sound : controls;
  self.accessibilityLabel = title;
  auto heading = [self label:title at:NSMakeRect(47, 0, w - 100, 40) size:24 in:self];
  heading.font = [NSFont systemFontOfSize:24 weight:NSFontWeightSemibold];
  if (!home) {
    auto back = [self row:@"←" id:@"back" rect:NSMakeRect(0, 0, 32, 32) in:self];
    back.accessibilityLabel = word(@"Back", @"뒤로");
  }
  auto close = [self row:@"×" id:@"close" rect:NSMakeRect(w - 32, 0, 32, 32) in:self];
  close.accessibilityLabel = word(@"Close settings", @"설정 닫기");
  _content = [[NNCFlipped alloc] initWithFrame:NSMakeRect(0, 62, w, h - 125)];
  _content.wantsLayer = YES;
  [self addSubview:_content];
  if (home) {
    NSArray *keys = @[ @"display", @"sound-page", @"controls", @"language" ];
    NSArray *names = @[ display, sound, controls, word(@"Language  ·  English", @"언어  ·  한국어") ];
    for (NSUInteger i = 0; i < keys.count; ++i) {
      auto b = [self row:names[i] id:keys[i] rect:NSMakeRect(0, i * 90, w, 78) in:_content];
      b.categoryRow = YES;
      if ([b.identifier isEqual:@"language"]) {
        b.languageAction = word(@"한국어로 전환", @"Switch to English");
        b.accessibilityLabel = word(@"Language. English. Switch to Korean. 한국어로 전환",
                                    @"언어. 한국어. 영어로 전환. Switch to English");
      }
    }
    // Start keyboard traversal at the first category.
    [_order removeObject:close];
    [_order addObject:close];
  } else if (page == Page::Display) {
    _demo = [[NNCDisplayDemo alloc] initWithFrame:NSMakeRect(0, 0, w, 114)];
    [_content addSubview:_demo];
    [self row:word(@"Dot grid", @"점 격자") id:@"grid" rect:NSMakeRect(0, 125, w, 64) in:_content].toggle = YES;
    [self row:word(@"Reduce motion", @"모션 줄이기") id:@"motion" rect:NSMakeRect(0, 189, w, 64) in:_content].toggle = YES;
  } else if (page == Page::Sound) {
    [self row:word(@"Sound effects", @"효과음") id:@"sound" rect:NSMakeRect(0, 0, w, 64) in:_content].toggle = YES;
    [self label:word(@"Volume", @"음량") at:NSMakeRect(13, 92, 180, 25) size:14 in:_content];
    _percent = [self label:@"" at:NSMakeRect(w - 90, 92, 76, 25) size:13 in:_content];
    _percent.alignment = NSTextAlignmentRight;
    _percent.textColor = rgb(mute);
    _volume = [[NSSlider alloc] initWithFrame:NSMakeRect(10, 128, w - 20, 38)];
    _volume.cell = [[NNCVolumeCell alloc] init];
    _volume.minValue = 0;
    _volume.maxValue = 100;
    _volume.numberOfTickMarks = 21;
    _volume.allowsTickMarkValuesOnly = YES;
    _volume.continuous = YES;
    _volume.focusRingType = NSFocusRingTypeNone;
    _volume.identifier = @"volume";
    _volume.accessibilityLabel = word(@"Sound effects volume", @"효과음 음량");
    _volume.target = self;
    _volume.action = @selector(press:);
    [_content addSubview:_volume];
    [_order addObject:_volume];
    [self row:word(@"▷  Test sound", @"▷  소리 듣기") id:@"sample" rect:NSMakeRect(13, 188, 120, 34) in:_content].primary = YES;
  } else {
    auto heading = [&](NSString* name, int col, CGFloat y) {
      [self label:name at:NSMakeRect(col * (w / 2 + 12), y, w / 2 - 12, 22) size:12 in:_content].textColor = rgb(mute);
    };
    auto rows = [&](int col, CGFloat y, NSArray<NSArray<NSString*>*>* entries) {
      CGFloat x = col * (w / 2 + 12), width = w / 2 - 12;
      for (NSArray<NSString*>* entry in entries) {
        [self label:entry[0] at:NSMakeRect(x, y, width * .52, 24) size:12 in:_content];
        auto key = [self label:entry[1] at:NSMakeRect(x + width * .52, y, width * .48, 24) size:11 in:_content];
        key.font = font(11, true);
        key.alignment = NSTextAlignmentRight;
        key.textColor = rgb(mute);
        y += 27;
      }
    };
    heading(word(@"Workbench", @"작업대"), 0, 0);
    rows(0, 27, @[
      @[word(@"Select multiple parts", @"여러 조각 선택"), word(@"⇧ + click", @"⇧ + 클릭")],
      @[word(@"Box select", @"범위 선택"), word(@"⇧ + drag", @"⇧ + 드래그")],
      @[word(@"Pan", @"작업대 이동"), word(@"Drag empty space", @"빈 곳 드래그")],
      @[word(@"Zoom", @"확대·축소"), word(@"⌘ + scroll", @"⌘ + 휠")],
      @[word(@"Fit to view", @"화면 맞춤"), @"F"],
      @[word(@"Pick up a part", @"조각 집기"), word(@"1–3 · Edit 1–5", @"1–3 · 편집 1–5")],
      @[word(@"Place part", @"부품 배치"), @"Enter"],
      @[word(@"Check all cases", @"전체 검사"), @"Space"],
      @[word(@"Switch cases", @"사례 이동"), @"[  ]"],
      @[word(@"Save circuit", @"회로 저장"), @"⌘ G"],
      @[word(@"Search library", @"내 회로 검색"), @"⌘ F"],
      @[word(@"Copy / Cut", @"복사 / 잘라내기"), @"⌘ C / ⌘ X"],
      @[word(@"Paste / Duplicate", @"붙여넣기 / 복제"), @"⌘ V / ⌘ D"]
    ]);
    heading(word(@"Editing", @"편집"), 1, 0);
    rows(1, 27, @[
      @[word(@"Navigate board", @"작업대 탐색"), @"W · Tab"],
      @[word(@"Parts / Ports", @"조각 / 단자 탐색"), @"←→ / ↑↓"],
      @[word(@"Wire / Cancel", @"배선 시작·완료"), word(@"Enter / Esc", @"Enter · Esc 취소")],
      @[word(@"Move held part", @"집은 조각 이동"), word(@"Arrows · ⇧ faster", @"방향키 · ⇧ 크게")],
      @[word(@"Move selection", @"선택 조각 이동"), word(@"⌥ + arrows", @"⌥ + 방향키")],
      @[word(@"Edit constant", @"상수 편집"), @"F2"],
      @[word(@"Prev / Next constant", @"이전 / 다음 상수"), @"⇧ Tab / Tab"],
      @[word(@"Delete", @"삭제"), @"Delete"],
      @[word(@"Undo / Redo", @"실행 취소 / 다시 실행"), @"⌘ Z / ⇧ ⌘ Z"],
      @[word(@"Right-angle wires", @"직각 배선"), @"Shift"],
      @[word(@"Add bend", @"경유점 추가"), word(@"Double-click wire", @"선 더블클릭")],
      @[word(@"Disconnect wire", @"선 끊기"), word(@"⌥ + click", @"⌥ + 클릭")],
      @[word(@"Cancel selection", @"선택·놓기 취소"), @"Esc"]
    ]);
    heading(word(@"Replay", @"계산 보기"), 0, 394);
    rows(0, 421, @[
      @[word(@"Open checked output", @"검사한 출력에서 열기"), word(@"Click / Enter", @"클릭 / Enter")],
      @[word(@"Play / Pause", @"재생 / 일시정지"), @"Space"],
      @[word(@"Step back / Forward", @"이전 / 다음 단계"), @"← / →"]
    ]);
    rows(1, 421, @[
      @[word(@"First / Last step", @"처음 / 마지막 단계"), @"Home / End"],
      @[word(@"Inspect parts", @"조각 탐색"), @"↑ / ↓"],
      @[word(@"Return to board", @"조립으로 돌아가기"), @"Esc"]
    ]);
  }
  auto rule = [NSBox new];
  rule.boxType = NSBoxSeparator;
  rule.frame = NSMakeRect(0, h - 60, w, 1);
  [self addSubview:rule];
  if (home) {
    [self row:canGoHome ? word(@"Resume", @"돌아가기") : word(@"Done", @"돌아가기")
           id:@"back" rect:NSMakeRect(0, h - 48, canGoHome ? 130 : w, 36) in:self].showEscape = YES;
    if (canGoHome)
      [self row:word(@"Main menu", @"시작 화면") id:@"lobby" rect:NSMakeRect(w - 120, h - 48, 120, 36) in:self];
  } else {
    [self row:word(@"← Back", @"← 뒤로") id:@"back" rect:NSMakeRect(0, h - 48, 74, 36) in:self];
    if (page != Page::Controls)
      [self row:word(@"Reset defaults", @"기본값 복원") id:@"defaults" rect:NSMakeRect(w - 124, h - 48, 124, 36) in:self];
  }
  [self updateValues:NO];
  if (_keyboard && self.window) {
    NSString* restore = switchingLanguage       ? @"language"
                        : home                  ? category(previous)
                        : page == Page::Display ? @"grid"
                        : page == Page::Sound   ? @"sound"
                                                : @"back";
    for (NSControl* c in _order)
      if ([c.identifier isEqual:restore]) {
        [self.window makeFirstResponder:c];
        break;
      }
  } else
    [self.window makeFirstResponder:self];
  if (switchingLanguage) return;
  if (previous == Page::None)
    paperEntrance(self, _values.reduced, 0, 14, .98, .20);
  else
    paperEntrance(_content, _values.reduced, home ? -16 : 16, 0, 1, .18);
}
- (BOOL)handleKey:(NSEvent*)e {
  if (e.keyCode == 53) {
    _action(@"back", @"");
    return YES;
  }
  if (e.keyCode == 48 || ((e.keyCode == 125 || e.keyCode == 126) && self.window.firstResponder != _volume)) {
    _keyboard = YES;
    int delta =
        e.keyCode == 126 || (e.keyCode == 48 && (e.modifierFlags & NSEventModifierFlagShift)) ? -1 : 1;
    NSInteger count = _order.count, i = [_order indexOfObject:(NSControl*)self.window.firstResponder];
    if (i == NSNotFound)
      i = delta < 0 ? 0 : -1;
    for (int n = 0; n < count; ++n) {
      i = (i + delta + count) % count;
      auto c = _order[i];
      if (c.enabled) {
        [self.window makeFirstResponder:c];
        break;
      }
    }
    return YES;
  }
  if ((e.keyCode == 36 || e.keyCode == 49 || e.keyCode == 76) &&
      [self.window.firstResponder isKindOfClass:NSButton.class]) {
    _keyboard = YES;
    [(NSButton*)self.window.firstResponder performClick:nil];
    return YES;
  }
  return NO;
}
@end
