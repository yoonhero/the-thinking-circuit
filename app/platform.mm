#include "cues.hpp"
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <SDL3/SDL.h>
#include "platform_cocoa.hpp"
#import "composer.hpp"
#import "edit_menu.hpp"
#include "edit_command.hpp"
#import "settings_view.hpp"
#include <algorithm>
#include <cmath>
using namespace nnc;

@implementation NNCFlipped
- (BOOL)isFlipped {
  return YES;
}
@end
@interface NNCBlocker : NNCFlipped
@property(copy) void (^outsideClick)(void);
@property BOOL fading;
@end
@implementation NNCBlocker
- (NSView*)hitTest:(NSPoint)p { return self.fading ? nil : [super hitTest:p]; }
- (BOOL)acceptsFirstResponder {
  return YES;
}
- (void)mouseDown:(NSEvent*)event {
  if (self.outsideClick) self.outsideClick();
}
- (void)scrollWheel:(NSEvent*)event {
}
@end
// 패널 버튼. OS 파란 포커스 링 대신 키보드 초점을 잉크 테두리로 표시한다(마우스 hover와 구별).
@implementation NNCButton
- (BOOL)becomeFirstResponder {
  BOOL ok = [super becomeFirstResponder];
  if (ok) {
    self.layer.borderWidth = 2;
    self.layer.borderColor = rgb(panelTeal).CGColor;
  }
  return ok;
}
- (BOOL)resignFirstResponder {
  self.layer.borderWidth = 1;
  self.layer.borderColor = rgb(panelLine).CGColor;
  return [super resignFirstResponder];
}
@end
@interface NNCActionElement : NSAccessibilityElement
@property(nonatomic, copy) void (^press)(void);
@end
@implementation NNCActionElement
- (BOOL)accessibilityPerformPress {
  if (!self.press)
    return NO;
  self.press();
  return YES;
}
@end

@interface NNCController : NSObject <NSTextFieldDelegate>
@property(nonatomic, strong) NSWindow* window;
@property(nonatomic, strong) NSView* host;
@property(nonatomic, strong) NNCBlocker* overlay;
@property(nonatomic, strong) NNCFlipped* panel;
@property(nonatomic, strong) NSTextField* editor;
@property(nonatomic, strong) NNCComposer* composer;
@property(nonatomic, strong) NNCSettings* settingsPane;
@property(nonatomic, strong) NNCBlocker* outgoing;
@property(nonatomic) BOOL reduced;

@property(nonatomic, strong) NSTextField* error;
@property(nonatomic, strong) NSMutableArray<NSView*>* focus;
@property(nonatomic, strong) id keys;
@property(nonatomic, strong) NSArray* boardElements;
@property(nonatomic, strong) NSResponder* previous;
@property(nonatomic, copy) void (^action)(NSString*, NSString*);
@property(nonatomic) BOOL inlineEdit, searchEdit;
@property(nonatomic) Page page;
@property(nonatomic) Language language;
@end
@implementation NNCController
- (void)invoke:(NSControl*)sender {
  NSString* value = self.editor.stringValue ?: @"";
  if ([sender isKindOfClass:NSSlider.class])
    value = [NSString stringWithFormat:@"%d", (int)(5 * round(sender.doubleValue / 5))];
  self.action(sender.identifier, value);
}
- (void)controlTextDidChange:(NSNotification*)n {
  if (self.searchEdit)
    self.action(@"search-change", self.editor.stringValue);
  else if (self.inlineEdit)
    self.action(@"constant-live", self.editor.stringValue);
}
- (void)controlTextDidEndEditing:(NSNotification*)n {
  if (self.searchEdit && self.editor) {
    self.action(@"search-change",self.editor.stringValue);
    self.action(@"search-finish",@"");
    return;
  }
  if (self.inlineEdit && self.editor) {
    NSString* v = self.editor.stringValue;
    self.inlineEdit = NO;
    self.action(@"constant-done", v);
  }
}
- (BOOL)control:(NSControl*)ctrl textView:(NSTextView*)view doCommandBySelector:(SEL)selector {
  if (view.hasMarkedText) return NO;
  if (self.searchEdit) {
    if (selector==@selector(cancelOperation:) || selector==@selector(insertNewline:) ||
        selector==@selector(insertTab:) || selector==@selector(insertBacktab:)) {
      self.action(@"search-change",self.editor.stringValue);
      self.action(@"search-finish", selector==@selector(insertTab:) ? @"next" :
                                    selector==@selector(insertBacktab:) ? @"previous" : @"");
      return YES;
    }
    return NO;
  }
  if (selector == @selector(insertTab:) || selector == @selector(insertBacktab:)) {
    self.action(selector == @selector(insertTab:) ? @"constant-next" : @"constant-previous",
                self.editor.stringValue);
    return YES;
  }
  if (selector == @selector(cancelOperation:)) {
    self.action(@"constant-cancel", @"");
    return YES;
  }
  if (selector == @selector(insertNewline:)) {
    self.action(@"constant-done", self.editor.stringValue);
    return YES;
  }
  return NO;
}
- (void)cycle:(int)dir {
  NSArray* items = self.focus;
  if (!items.count)
    return;
  NSInteger at = [items indexOfObject:self.window.firstResponder];
  if ([self.window.firstResponder isKindOfClass:NSTextView.class] && self.editor)
    at = [items indexOfObject:self.editor];
  if (at == NSNotFound)
    at = dir > 0 ? -1 : 0;
  NSView* next = nil;
  for (NSUInteger i = 0; i < items.count; ++i) {
    at = (at + dir + (NSInteger)items.count) % items.count;
    next = items[at];
    if (![next isKindOfClass:NSControl.class] || [(NSControl*)next isEnabled])
      break;
  }
  [self.window makeFirstResponder:next];
}
- (void)watch {
  if (self.keys || !self.window)
    return;
  __weak NNCController* weak = self;
  self.keys = [NSEvent
      addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                   handler:^NSEvent*(NSEvent* e) {
                                     NNCController* c = weak;
                                     if (!c || e.window != c.window || (!c.overlay && !c.editor))
                                       return e;
                                     if (c.searchEdit) return e;
                                     if (c.settingsPane)
                                       return [c.settingsPane handleKey:e] ? nil : e;
                                     if (c.composer)
                                       return [c.composer handleKey:e] ? nil : e;
                                     BOOL text = [c.window.firstResponder isKindOfClass:NSTextView.class];
                                     if (text && [(NSTextView*)c.window.firstResponder hasMarkedText])
                                       return e;
                                     if (e.keyCode == 53) {
                                       c.action(c.inlineEdit ? @"constant-cancel" : @"back", @"");
                                       return nil;
                                     }
                                     if (c.inlineEdit)
                                       return e;
                                     if (e.keyCode == 48) {
                                       [c cycle:e.modifierFlags & NSEventModifierFlagShift ? -1 : 1];
                                       return nil;
                                     }
                                     if (!text && (e.keyCode == 125 || e.keyCode == 126)) {
                                       [c cycle:e.keyCode == 125 ? 1 : -1];
                                       return nil;
                                     }
                                     if (!text && (e.keyCode == 36 || e.keyCode == 49 || e.keyCode == 76) &&
                                         [c.window.firstResponder isKindOfClass:NSButton.class]) {
                                       [(NSButton*)c.window.firstResponder performClick:nil];
                                       return nil;
                                     }
                                     return e;
                                   }];
}
- (void)clear {
  [self.outgoing removeFromSuperview]; self.outgoing=nil;
  self.settingsPane=nil;
  self.searchEdit = NO;
  self.inlineEdit = NO;
  self.editor.delegate = nil;
  [self.editor removeFromSuperview];
  self.editor = nil;
  [self.overlay removeFromSuperview];
  self.overlay = nil;
  self.panel = nil;
  self.composer = nil;
  self.error = nil;
  self.focus = nil;
  if (self.keys) {
    [NSEvent removeMonitor:self.keys];
    self.keys = nil;
  }
  if (self.previous) {
    [self.window makeFirstResponder:self.previous];
    self.previous = nil;
  }
  self.host.accessibilityChildren = self.boardElements;
}
- (void)dismissPanel {
  if (!self.window || self.reduced || (!self.settingsPane && !self.composer)) {
    [self clear];
    return;
  }
  // CA retains the outgoing presentation for its fade. Release controls and keyboard ownership now.
  NNCBlocker* exiting=self.overlay;
  exiting.fading=YES;
  self.overlay=nil;
  [CATransaction begin];
  [CATransaction setCompletionBlock:^{ [exiting removeFromSuperview]; }];
  CATransition* fade=[CATransition animation];
  fade.type=kCATransitionFade;fade.duration=.12;
  [exiting.layer addAnimation:fade forKey:@"paper-close"];
  for (NSView* child in [exiting.subviews copy]) [child removeFromSuperview];
  [CATransaction commit];
  [self clear];
  self.outgoing=exiting;
}
- (NSTextField*)label:(NSString*)title frame:(NSRect)frame size:(CGFloat)size bold:(BOOL)bold {
  NSTextField* field = [NSTextField labelWithString:title];
  field.frame = frame;
  field.font = [NSFont systemFontOfSize:size weight:bold ? NSFontWeightSemibold : NSFontWeightRegular];
  field.textColor = rgb(panelInk);
  [self.panel addSubview:field];
  return field;
}
- (NSButton*)button:(NSString*)label id:(NSString*)name frame:(NSRect)frame primary:(BOOL)primary {
  NSButton* b = [NNCButton buttonWithTitle:label target:self action:@selector(invoke:)];
  b.identifier = name;
  b.frame = frame;
  b.bordered = NO;
  b.focusRingType = NSFocusRingTypeNone;  // OS 파란 포커스 링을 쓰지 않는다(종이 테마 유지)
  b.wantsLayer = YES;
  b.layer.cornerRadius = 5;
  b.layer.borderWidth = 1;
  b.layer.borderColor = rgb(panelLine).CGColor;
  b.layer.backgroundColor =
      (primary ? rgb([name isEqual:@"delete"] ? 0xb33216 : panelInk) : rgb(panelPaper, .88)).CGColor;
  b.contentTintColor = primary ? rgb(panelPaper) : rgb(panelInk);
  b.attributedTitle = [[NSAttributedString alloc]
      initWithString:label
          attributes:@{
            NSForegroundColorAttributeName : b.contentTintColor,
            NSFontAttributeName : [NSFont systemFontOfSize:14 weight:NSFontWeightMedium]
          }];
  [b setAccessibilityLabel:label];
  [self.panel addSubview:b];
  [self.focus addObject:b];
  return b;
}
- (void)positionConstant:(NSRect)r scale:(CGFloat)scale {
  NSFont* font = self.editor.font;
  NSRect line = r;
  line.size.height =
      std::min(r.size.height, CGFloat(ceil(font.ascender - font.descender + font.leading) + 2));
  CGFloat top = std::clamp(kConstantBaselineFromTop * scale - self.editor.firstBaselineOffsetFromTop,
                           CGFloat(0), r.size.height - line.size.height);
  line.origin.y = self.host.isFlipped ? NSMinY(r) + top : NSMaxY(r) - top - line.size.height;
  self.editor.frame = line;
}
- (void)edit:(NSString*)value frame:(NSRect)r scale:(CGFloat)scale {
  self.inlineEdit = YES;
  // 인라인 상수: Metal이 그리는 숫자(Menlo 16pt × 카메라 배율, 가운데 정렬)와 같은 글꼴로 이어 보이게 한다.
  NSFont* font = [NSFont fontWithName:@"Menlo" size:16 * scale]
                     ?: [NSFont monospacedSystemFontOfSize:16 * scale weight:NSFontWeightRegular];
  self.editor = [NSTextField textFieldWithString:value];
  self.editor.frame = r;
  self.editor.editable = YES;
  self.editor.selectable = YES;
  self.editor.bordered = NO;
  self.editor.bezeled = NO;
  self.editor.drawsBackground = NO;
  self.editor.backgroundColor = rgb(panelPaper);
  self.editor.textColor = rgb(panelInk);
  self.editor.font = font;
  self.editor.focusRingType = NSFocusRingTypeNone;  // OS 파란 외곽을 쓰지 않는다(상수칸과 같은 규칙)
  self.editor.cell.focusRingType = NSFocusRingTypeNone;
  self.editor.cell.lineBreakMode = NSLineBreakByClipping;
  self.editor.cell.usesSingleLineMode = YES;
  self.editor.cell.scrollable = YES;
  [self positionConstant:r scale:scale];
  // The camera origin stays relative to the top-left even when the Cocoa host is not flipped.
  self.editor.autoresizingMask = self.host.isFlipped ? NSViewMaxYMargin : NSViewMinYMargin;
  self.editor.alignment = NSTextAlignmentCenter;
  self.editor.delegate = self;
  [self.editor setAccessibilityLabel:localized(self.language, @"Constant", @"상수")];
  [self.host addSubview:self.editor];
  // AppKit's insertion point and selection have screen-space thickness even
  // when zoomed out. Keep them inside the gate's rounded paper recess.
  self.editor.wantsLayer = YES;
  CGRect slot = [self.editor convertRect:r fromView:self.host];
  CAShapeLayer* mask = [CAShapeLayer layer];
  mask.frame = self.editor.bounds;
  CGPathRef path = CGPathCreateWithRoundedRect(slot, r.size.height / 2, r.size.height / 2, nullptr);
  mask.path = path;
  CGPathRelease(path);
  self.editor.layer.mask = mask;
  [self.focus addObject:self.editor];
  [self.window makeFirstResponder:self.editor];
  NSText* text = self.editor.currentEditor;
  [text setSelectedRange:NSMakeRange(0, text.string.length)];
  [self watch];
}
- (void)show:(const PanelModel&)m {
  self.reduced=m.settings.reduced;
  const auto language=m.settings.language;
  auto word = [&](NSString* en, NSString* ko) { return localized(language, en, ko); };
  BOOL settings=m.page>=Page::Settings && m.page<=Page::Controls;
  if (settings && self.settingsPane) {
    self.page=m.page;[self.settingsPane show:m.page values:m.settings canGoHome:m.can_go_home];return;
  }
  if (self.composer && self.page == m.page) {
    [self.composer showError:ns(m.error) field:m.invalid_field];
    return;
  }
  if (m.page != Page::Revision && self.page == m.page && m.error.size() && self.error) {
    self.error.stringValue = ns(m.error);
    return;
  }
  NSString* restore = nil;
  if (self.page == m.page && [self.window.firstResponder isKindOfClass:NSControl.class])
    restore = [(NSControl*)self.window.firstResponder identifier];
  NSResponder* previous = self.previous ?: self.window.firstResponder;
  [self clear];
  self.previous = previous;
  self.page = m.page;
  self.focus = [NSMutableArray array];
  self.overlay = [[NNCBlocker alloc] initWithFrame:self.host.bounds];
  self.overlay.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
  [self.host addSubview:self.overlay positioned:NSWindowAbove relativeTo:nil];
  if (settings || m.draft) self.overlay.wantsLayer=YES;
  if (settings) {
    auto bounds=self.overlay.bounds;
    CGFloat w=std::min<CGFloat>(580,NSWidth(bounds)-56),h=418;
    self.settingsPane=[[NNCSettings alloc] initWithFrame:NSMakeRect((NSWidth(bounds)-w)/2,(NSHeight(bounds)-h)/2,w,h)
                                                 action:self.action];
    [self.overlay addSubview:self.settingsPane];
    self.host.accessibilityChildren=@[self.settingsPane];
    [self.settingsPane show:m.page values:m.settings canGoHome:m.can_go_home];
    [self watch];return;
  }
  if (m.draft) {
    auto bounds = self.overlay.bounds;
    CGFloat w = std::min<CGFloat>(900, bounds.size.width - 56);
    CGFloat h = std::min<CGFloat>(500, bounds.size.height - 56);
    self.composer = [[NNCComposer alloc] initWithFrame:NSMakeRect((bounds.size.width-w)/2,(bounds.size.height-h)/2,w,h)
                                                 draft:*m.draft editing:m.page == Page::Rename
                                              language:language action:self.action];
    self.composer.autoresizingMask = NSViewMinXMargin | NSViewMaxXMargin | NSViewMinYMargin | NSViewMaxYMargin;
    [self.overlay addSubview:self.composer];
    self.composer.reducedMotion=m.settings.reduced;
    paperEntrance(self.composer,self.reduced,0,14,.98,.2);
    __weak NNCComposer* composer = self.composer;
    self.overlay.outsideClick = ^{ [composer dismissPicker]; };
    self.host.accessibilityChildren = @[self.composer];
    [self.window makeFirstResponder:self.composer];
    [self watch];
    return;
  }
  BOOL small = m.page == Page::Delete || m.page == Page::Restart || m.page == Page::LeaveDefinition;
  CGFloat w = small ? 480 : 640;
  CGFloat h = small ? 220 : 370;
  if (m.page == Page::Puzzles) { w = 840; h = 576; }
  auto bounds = self.overlay.bounds;
  if (m.page == Page::Revision) {
    w = std::min<CGFloat>(900, NSWidth(bounds)-56);
    h = std::min<CGFloat>(m.revision->selected.size()>1 ? 650 : 510, NSHeight(bounds)-56);
  }
  self.panel = [[NNCFlipped alloc]
      initWithFrame:NSMakeRect((bounds.size.width - w) / 2, (bounds.size.height - h) / 2, w, h)];
  self.panel.autoresizingMask = NSViewMinXMargin | NSViewMaxXMargin | NSViewMinYMargin | NSViewMaxYMargin;
  [self.overlay addSubview:self.panel];
  {
    self.panel.wantsLayer = YES;
    self.panel.layer.backgroundColor = rgb(panelPaper).CGColor;
    self.panel.layer.cornerRadius = 9;
    self.panel.layer.borderWidth = 1;
    self.panel.layer.borderColor = rgb(panelLine).CGColor;
  }
  auto title = [&](NSString* text) {
    [self label:text frame:NSMakeRect(26,19,w-80,40) size:20 bold:YES];
  };
  auto btn = [&](NSString* text, NSString* key, NSRect r, BOOL main = NO) {
    return [self button:text id:key frame:r primary:main];
  };
  auto foot = [&](NSString* primary, NSString* key) {
    btn(word(@"Cancel", @"취소"), @"back", NSMakeRect(w - 206, h - 56, 80, 36));
    btn(primary, key, NSMakeRect(w - 116, h - 56, 90, 36), YES);
  };
  {
    NSView* footer = [[NSView alloc] initWithFrame:NSMakeRect(0, h - 70, w, 70)];
    footer.wantsLayer = YES;
    footer.layer.backgroundColor = rgb(0xedece4).CGColor;
    [self.panel addSubview:footer];
    btn(@"×", @"close", NSMakeRect(w - 54, 16, 30, 30)).accessibilityLabel = word(@"Close", @"닫기");
    for (CGFloat y : {CGFloat(60), h - 70}) {
      NSBox* line = [[NSBox alloc] initWithFrame:NSMakeRect(0, y, w, 1)];
      line.boxType = NSBoxSeparator;
      [self.panel addSubview:line];
    }
  }
  switch (m.page) {
    case Page::Puzzles: {
      const auto& session = *m.campaign;
      title(word(@"Stages & drafts", @"문제와 작업본"));
      const int active = session.last_slot(session.puzzle.id);
      const bool started = !session.books.empty();
      btn(word(@"Map", @"과제 지도"), @"map", NSMakeRect(208, 13, 90, 36));
      auto caption = [&](NSString* text, CGFloat x, CGFloat y) {
        auto label = [self label:text frame:NSMakeRect(x, y, w - x - 25, 20) size:12 bold:YES];
        label.textColor = rgb(panelMuted);
      };
      caption(session.tutorial_complete() ? word(@"Tutorial complete", @"튜토리얼 완료")
                                          : word(@"Tutorial", @"튜토리얼"), 26, 72);
      caption(word(@"Optional practice", @"선택 연습"), 26, 341);
      int index = 0;
      for (const auto& p : campaign()) {
        const bool current = started && p.id == session.puzzle.id;
        auto reason = session.lock_reason(p, m.can_reuse);
        const bool locked = !reason.empty();
        const CGFloat y = index < 5 ? 98 + index * 48 : 367 + (index - 5) * 48;
        ++index;
        auto name = ns(p.title(language));
        NSString* status = current ? word(@"   Current", @"   현재 문제") : locked ? word(@"   Locked", @"   잠김") : @"";
        NSString* text = [NSString stringWithFormat:@"%@   %@%@%@", ns(p.id), name,
                                    session.cleared(p.id) ? @"   ✓" : @"", status];
        auto row = btn(text, ns("open-" + p.id), NSMakeRect(26, y, 250, 40));
        row.enabled = !locked;
        if (locked) row.toolTip = ns(reason);
        if (!row.enabled) row.alphaValue = .52;
        for (int i = 0; i < kSlots; ++i) {
          const auto* board = session.workspace(p.id, i);
          const bool here = current && active == i;
          NSString* state = !board ? word(@"Empty", @"비어 있음") : board->passed() ? word(@"✓ Passed", @"✓ 통과")
                                                                                    : word(@"• In progress", @"• 작업 중");
          NSString* label = [NSString stringWithFormat:@"%c   %@", 'A' + i, state];
          auto button = btn(label, ns("slot-" + p.id + "-" + char('A' + i)),
                            NSMakeRect(286 + i * 179, y, 170, 40), here);
          button.accessibilityLabel = [NSString stringWithFormat:word(@"%@ draft %@%@", @"%@ 작업본 %@%@"), name,
                                        label, here ? word(@", current", @", 현재") : @""];
          button.enabled = !locked && (board || !p.sorters || m.can_reuse);
          if (locked) button.toolTip = ns(reason);
          if (!button.enabled) button.alphaValue = .45;
        }
      }
      NSString* message = session.cleared("2-2") && !m.can_reuse ?
          word(@"Save a sorter to unlock XOR and Sort Three.", @"정렬기를 저장하면 XOR과 세 칸 정렬기가 열립니다.") : @"";
      self.error = [self label:m.error.empty() ? message : ns(m.error) frame:NSMakeRect(26, 466, w-52, 26)
                        size:13 bold:NO];
      self.error.textColor = m.error.empty() ? rgb(0x64695e) : rgb(0xc94735);
      if (started) {
        auto restart = btn([NSString stringWithFormat:word(@"Restart %c", @"%c 다시 시작"), 'A'+active], @"restart",
                           NSMakeRect(26, h-54, 115, 36));
        restart.enabled = !session.puzzle.sorters || m.can_reuse;
        if (!restart.enabled) restart.alphaValue = .45;
        CGFloat x = 152;
        for (int i = 0; i < kSlots; ++i) {
          if (session.workspace(session.puzzle.id, i)) continue;
          btn([NSString stringWithFormat:word(@"Copy %c → %c", @"%c → %c 복제"), 'A'+active, 'A'+i],
              [NSString stringWithFormat:@"copy-to-%c", 'A'+i], NSMakeRect(x, h-54, 108, 36));
          x += 118;
        }
        int slot = session.empty_slot("2-2");
        if (slot >= 0 && session.completed("2-1"))
          btn([NSString stringWithFormat:word(@"Build Sort Two · %c", @"두 칸 정렬기 %c 이어 만들기"), 'A'+slot], @"extend",
              NSMakeRect(x, h-54, 190, 36));
        btn(word(@"Main menu", @"시작 화면"), @"lobby", NSMakeRect(w-212, h-54, 92, 36));
      }
      btn(word(@"Close", @"닫기"), @"close", NSMakeRect(w-110, h-54, 84, 36));
      break;
    }
    case Page::Revision: {
      const auto& review = *m.revision;
      title(review.selected.size() == 1
                ? word(@"Apply revision", @"새 수정본 적용")
                : [NSString stringWithFormat:word(@"Review %zu parts", @"선택한 %zu곳의 수정본"), review.selected.size()]);
      NSView* comparison = revisionComparison(review, NSMakeRect(26, 79, w - 52, h - 178), language);
      [self.panel addSubview:comparison];
      std::string message = m.error;
      if (!message.empty() && !review.error.empty())
        message += " ";
      message += review.error;
      self.error = [self label:ns(message) frame:NSMakeRect(26, h - 93, w - 52, 23) size:12 bold:NO];
      self.error.textColor = rgb(0xc94735);
      btn(word(@"Cancel", @"취소"), @"back", NSMakeRect(w - 224, h - 56, 80, 36));
      auto apply = btn(review.selected.size() == 1
                           ? word(@"Apply", @"한 곳에 적용")
                           : [NSString stringWithFormat:word(@"Apply to %zu", @"%zu곳에 적용"), review.selected.size()],
                       @"confirm-revision", NSMakeRect(w - 132, h - 56, 106, 36), YES);
      apply.enabled = review.candidate.has_value() && review.error.empty();
      if (!apply.enabled)
        apply.alphaValue = .45;
      break;
    }
    case Page::Restart: {
      const auto& session = *m.campaign;
      title([NSString stringWithFormat:word(@"Restart %@ · %c?", @"%@ · %c 다시 시작"),
                                        ns(session.puzzle.title(language)), 'A'+session.last_slot(session.puzzle.id)]);
      auto detail = [self label:word(@"This clears the parts and wires in this draft. Your other drafts and library stay intact.",
                                     @"이 작업본의 배치와 배선만 지워집니다. 다른 작업본과 보관함은 유지됩니다.")
                         frame:NSMakeRect(26, 70, w - 52, 48) size:14 bold:NO];
      detail.lineBreakMode = NSLineBreakByWordWrapping;
      detail.maximumNumberOfLines = 2;
      self.error = [self label:ns(m.error) frame:NSMakeRect(26, 120, w - 52, 22) size:12 bold:NO];
      self.error.textColor = rgb(0xc94735);
      foot(word(@"Restart", @"다시 시작"), @"confirm-restart");
      break;
    }
    case Page::LeaveDefinition:
      title(word(@"Finish editing", @"회로 편집 끝내기"));
      [self label:word(@"Discard unsaved changes?", @"저장하지 않은 변경 내용을 버릴까요?")
            frame:NSMakeRect(26,88,w-52,34) size:15 bold:NO];
      btn(word(@"Keep editing", @"계속 편집"), @"back", NSMakeRect(w-246,h-56,112,36));
      btn(word(@"Discard", @"버리기"), @"discard-definition", NSMakeRect(w-116,h-56,90,36),YES);
      break;
    case Page::Delete: {
      title(word(@"Delete from library", @"보관함에서 삭제"));
      auto name = [self label:ns(m.name) frame:NSMakeRect(26, 70, w - 52, 22) size:15 bold:YES];
      name.identifier = @"delete-name";
      name.lineBreakMode = NSLineBreakByTruncatingMiddle;
      name.toolTip = name.stringValue;
      [self label:word(@"Parts already on the board will stay there.", @"보관함에서 삭제해도 이미 배치한 조각은 남습니다.")
            frame:NSMakeRect(26, 96, w - 52, 22) size:14 bold:NO];
      self.error = [self label:@"" frame:NSMakeRect(26, 122, w - 52, 25) size:12 bold:NO];
      self.error.textColor = rgb(0xc94735);
      foot(word(@"Delete", @"삭제"), @"delete");
      break;
    }
    default:
      break;
  }
  // 마우스로 열 때는 버튼에 초점을 주지 않는다(초점 표시 없음). Tab을 눌러야 잉크 초점이 생긴다.
  // 텍스트 필드가 있는 화면만 바로 편집 초점을 준다.
  if (!self.editor)
    [self.window makeFirstResponder:self.overlay];
  for (NSView* entry in self.focus)
    if (restore && [entry.identifier isEqual:restore])
      [self.window makeFirstResponder:entry];
  self.overlay.accessibilityElement = YES;
  self.overlay.accessibilityRole = NSAccessibilityGroupRole;
  self.overlay.accessibilityChildren = @[ self.panel ];
  self.panel.accessibilityChildren = self.panel.subviews;
  self.host.accessibilityChildren = @[ self.overlay ];
  [self watch];
}
@end
namespace nnc {
// SDL 3.4 attaches its last mouse-motion position to button events in the focused Cocoa window.
// Use the coordinates of the AppKit button being dispatched, before SDL queues its copy.
static void button_position(SDL_MouseButtonEvent& button, NSEvent* native, NSView* content) {
  NSPoint p = [content convertPoint:native.locationInWindow fromView:nil];
  button.x = p.x - NSMinX(content.bounds);
  button.y = content.isFlipped ? p.y - NSMinY(content.bounds) : NSMaxY(content.bounds) - p.y;
}

void CocoaLeftButton::cancel() {
  pending.reset();
  pressed_at = released_at = -1;
}

bool CocoaLeftButton::filter(SDL_MouseButtonEvent& button, NSEvent* native, NSView* content) {
  bool same_window = native && native.window == content.window;
  if (button.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    cancel();
    if (same_window && native.type == NSEventTypeLeftMouseDown) {
      pressed_at = native.timestamp;
      button_position(button, native, content);
    }
    return true;
  }
  if (same_window && native.type == NSEventTypeLeftMouseUp && native.timestamp >= pressed_at) {
    if (native.timestamp == released_at)
      return false;
    cancel();
    button_position(button, native, content);
    return true;
  }
  if (pressed_at >= 0) {
    // SDL can notice the physical button is up while draining an earlier drag event.
    // Its bookkeeping is already updated and the later AppKit release may produce no SDL event.
    pending = button;
    return false;
  }
  return true;
}

std::optional<SDL_MouseButtonEvent> CocoaLeftButton::release(NSEvent* native, NSView* content) {
  if (!pending || native.type != NSEventTypeLeftMouseUp || native.window != content.window ||
      native.timestamp < pressed_at)
    return {};
  auto button = *pending;
  cancel();
  released_at = native.timestamp;
  button.timestamp = SDL_GetTicksNS();
  button_position(button, native, content);
  return button;
}

class MacPlatform final : public Platform {
  NNCController* c;
  NNCEditMenu* editMenu;

  SDL_AudioStream* audio = nullptr;
  CueMix mix;
  static void SDLCALL fill_audio(void* context, SDL_AudioStream* stream, int bytes, int) {
    auto& mixer = *static_cast<CueMix*>(context);
    float buffer[1024];
    while (bytes > 0) {
      int n = std::min(1024, (bytes + 3) / 4);
      mixer.read({buffer, size_t(n)});
      if (!SDL_PutAudioStreamData(stream, buffer, n * sizeof(float))) break;
      bytes -= n * int(sizeof(float));
    }
  }
  SDL_WindowID window_id;
  CocoaLeftButton left_button;
  id release_monitor;

  static bool SDLCALL button_filter(void* userdata, SDL_Event* event) {
    if (!SDL_IsMainThread())
      return true;
    auto& platform = *static_cast<MacPlatform*>(userdata);
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST && event->window.windowID == platform.window_id)
      platform.left_button.cancel();
    if ((event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_MOUSE_BUTTON_UP) &&
        event->button.button == SDL_BUTTON_LEFT && event->button.windowID == platform.window_id &&
        event->button.which != SDL_TOUCH_MOUSEID && event->button.which != SDL_PEN_MOUSEID)
      return platform.left_button.filter(event->button, NSApp.currentEvent, platform.c.host);
    return true;
  }

 public:
  MacPlatform(NSView* host, Action f, SDL_WindowID id = 0) : window_id(id) {
    c = [NNCController new];
    c.window = host.window;
    c.host = host;
    c.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
    c.action = ^(NSString* k, NSString* v) {
      f(k.UTF8String, v.UTF8String);
    };
    if (host.window && NSApp.mainMenu) {
      editMenu=[[NNCEditMenu alloc] initWithWindow:host.window menuBar:NSApp.mainMenu
             invoke:^(NSString* command){ post_edit_command(command.UTF8String); }];
    }
    if (window_id) {
      release_monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskLeftMouseUp
          handler:^NSEvent*(NSEvent* native) {
            if (auto released = left_button.release(native, c.host)) {
              SDL_Event event{};
              event.button = *released;
              // Already filtered at the early release. Add once without re-entering button_filter.
              SDL_PeepEvents(&event, 1, SDL_ADDEVENT, 0, 0);
            }
            return native;
          }];
      SDL_SetEventFilter(button_filter, this);
    }
  }
  ~MacPlatform() {
    if (window_id) {
      SDL_SetEventFilter(nullptr, nullptr);
      [NSEvent removeMonitor:release_monitor];
    }
    [editMenu uninstall];
    [c clear];
    if (audio)
      SDL_DestroyAudioStream(audio);
  }
  void dismiss() override { [c dismissPanel]; }
  void set_language(Language language) override {
    c.language=language;
    [editMenu setLanguage:language];
  }
  std::optional<Pt> composer_origin() const override {
    if (!c.composer) return {};
    NSPoint p=[c.composer flightOriginIn:c.host];
    return Pt{float(p.x),float(c.host.isFlipped?p.y:c.host.bounds.size.height-p.y)};
  }
  void search_field(Box b, const std::string& text, bool focus) override {
    if (!c.searchEdit) {
      [c clear]; c.previous=c.window.firstResponder; c.searchEdit=YES;
      c.editor=[NSTextField textFieldWithString:ns(text)];
      c.editor.identifier=@"library-search";
      c.editor.placeholderString=localized(c.language, @"Search circuits or ports", @"회로 또는 단자 검색");
      c.editor.drawsBackground=YES; c.editor.backgroundColor=rgb(0xf5f5ee);
      c.editor.bordered=NO; c.editor.bezeled=NO;
      c.editor.focusRingType=c.editor.cell.focusRingType=NSFocusRingTypeNone;
      c.editor.cell.usesSingleLineMode=YES; c.editor.cell.scrollable=YES;
      [c.editor setAccessibilityLabel:localized(c.language, @"Search library", @"내 회로 검색")]; c.editor.delegate=c;
      [c.host addSubview:c.editor]; [c watch];
      c.host.accessibilityChildren=[(c.boardElements ?: @[]) arrayByAddingObject:c.editor];
    }
    CGFloat y=c.host.isFlipped?b.y:c.host.bounds.size.height-b.y-b.h;
    NSRect rect=NSMakeRect(b.x,y,b.w,b.h);
    if (!NSEqualRects(rect,c.editor.frame)) c.editor.frame=rect;
    if (focus) [c.window makeFirstResponder:c.editor];
  }
  void edit_commands(bool idle,bool selected,bool undo,bool redo) override {
    editMenu.idle=idle;editMenu.selected=selected;editMenu.undoable=undo;editMenu.redoable=redo;
  }
  bool copy_selection(const Graph& graph, const std::string& source) override {
    return write_selection(NSPasteboard.generalPasteboard, graph, source);
  }
  std::optional<CopiedSelection> paste_selection() override { return read_selection(NSPasteboard.generalPasteboard); }
  void end_search() override { if(c.searchEdit) [c clear]; }
  void blur_field() override {
    // Leaving the AppKit field through the Metal surface must also finish IME editing.
    [c.window makeFirstResponder:c.previous ?: c.window];
  }
  void panel(const PanelModel& m) override { [c show:m]; }
  void field(Box b, const std::string& text, float scale) override {
    auto y = c.host.isFlipped ? b.y : c.host.bounds.size.height - b.y - b.h;
    NSRect frame = NSMakeRect(b.x, y, b.w, b.h);
    [c clear];
    c.previous = c.window.firstResponder;
    [c edit:ns(text) frame:frame scale:scale];
  }
  void move_field(Box b, float scale) override {
    // Preserve the field editor, selection and in-progress input on resize.
    CGFloat y = c.host.isFlipped ? b.y : c.host.bounds.size.height - b.y - b.h;
    [c positionConstant:NSMakeRect(b.x, y, b.w, b.h) scale:scale];
  }
  void export_png(const std::string& filename) override {
    NSError* readError = nil;
    NSData* data = [NSData dataWithContentsOfFile:ns(filename) options:0 error:&readError];
    if (!data.length) {
      c.action(@"capture-failed", readError.localizedDescription ?: localized(c.language, @"Couldn’t read PNG", @"PNG 파일을 읽지 못했어요"));
      return;
    }
    NSWindow* presenter = c.window;
    const BOOL restoreKey = NSApp.isActive && presenter.isKeyWindow;
    NSSavePanel* save = [NSSavePanel savePanel];
    save.nameFieldStringValue = @"the-thinking-circuit.png";
    save.allowedContentTypes = @[ UTTypePNG ];
    [save beginSheetModalForWindow:presenter
                 completionHandler:^(NSModalResponse result) {
                   // AppKit can still be displaying the sheet when this block runs.
                   [save orderOut:nil];
                   if (restoreKey) {
                     dispatch_async(dispatch_get_main_queue(), ^{
                       if (!NSApp.isActive || !presenter.isVisible || !presenter.isOnActiveSpace ||
                           presenter.isMiniaturized || presenter.isKeyWindow)
                         return;
                       NSWindow* key = NSApp.keyWindow;
                       NSWindow* main = NSApp.mainWindow;
                       if ((key && key != save) || (main && main != presenter && main != save) ||
                           (presenter.attachedSheet && presenter.attachedSheet != save))
                         return;
                       [presenter makeKeyWindow];
                     });
                   }
                   if (result == NSModalResponseOK) {
                     NSError* error = nil;
                     if (![data writeToURL:save.URL options:NSDataWritingAtomic error:&error])
                       c.action(@"capture-failed", error.localizedDescription ?: localized(c.language, @"Couldn’t save PNG", @"PNG 저장 실패"));
                     else
                       c.action(@"capture-saved", @"");  // 성공: 캡처 모드 종료
                   } else {
                     c.action(@"capture-cancelled", @"");
                   }
                 }];
  }
  bool reduce_motion() override { return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion; }
  void stop_sounds() override {
    if (audio && SDL_LockAudioStream(audio)) {
      mix.clear();
      SDL_ClearAudioStream(audio);
      SDL_UnlockAudioStream(audio);
    }
  }
  void play(const std::string& kind, int volume) override {
    if (!volume)
      return;
    if (!audio) {
      // Request 5.3 ms blocks at 48 kHz so a hit needn't wait a whole frame for the mixer.
      SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "256", SDL_HINT_DEFAULT);
      if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        return;
      SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 48000};
      audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, fill_audio, &mix);
      if (!audio)
        return;
      SDL_ResumeAudioStreamDevice(audio);
    }
    auto samples = cue_samples(kind, volume);
    if (SDL_LockAudioStream(audio)) {
      mix.add(samples);
      SDL_UnlockAudioStream(audio);
    }
  }
  void accessibility(const std::vector<Control>& items) override {
    for (NNCActionElement* old in c.boardElements) old.press = nil;
    NSMutableArray* children = [NSMutableArray array];
    for (const auto& [b, key, label, enabled, number_key] : items) {
      NSRect r = NSMakeRect(b.x, c.host.isFlipped ? b.y : c.host.bounds.size.height - b.y - b.h, b.w, b.h);
      NNCActionElement* element = [NNCActionElement
          accessibilityElementWithRole:NSAccessibilityButtonRole
                                 frame:[c.window convertRectToScreen:[c.host convertRect:r toView:nil]]
                                 label:ns(number_key ? label + localized(c.language, "  ·  Shortcut ", "  ·  단축키 ") +
                                                        std::to_string(number_key) : label)
                                parent:c.host];
      element.accessibilityEnabled = enabled;
      if (enabled) {
        __weak NNCController* owner = c;
        NSString* command = ns(key);
        element.press = ^{
          NNCController* controller = owner;
          if (controller) controller.action(@"accessible", command);
        };
      }
      [children addObject:element];
    }
    c.boardElements = children;
    c.host.accessibilityChildren = c.searchEdit ? [children arrayByAddingObject:c.editor] : children;
  }
};
Platform* create_cocoa_platform(NSView* host, Platform::Action f) {
  return new MacPlatform(host, std::move(f));
}
Platform* Platform::create(SDL_Window* window, Action f) {
  NSString* iconPath = [@(SDL_GetBasePath()) stringByAppendingPathComponent:@"art/icon.png"];
  NSApp.applicationIconImage = [[NSImage alloc] initWithContentsOfFile:iconPath];
  NSWindow* cocoa = (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                                SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
  return new MacPlatform(cocoa.contentView, std::move(f), SDL_GetWindowID(window));
}
}  // namespace nnc
