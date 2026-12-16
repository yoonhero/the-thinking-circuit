// Exercise native first responders in a never-ordered, background-only window.
// Commands are delivered directly to the shipping handlers, never to the OS input stream.
#import "composer.hpp"
#import "settings_view.hpp"
#import <QuartzCore/QuartzCore.h>
#include "editor.hpp"
#include "platform_cocoa.hpp"
#include <set>
#include <stdexcept>

using namespace nnc;

@interface NNCFocusHost : NSView
@end
@implementation NNCFocusHost
- (BOOL)acceptsFirstResponder { return YES; }
@end

namespace {
const char* phase = "initialization";
void check(bool value, const char* detail) {
  if (!value) throw std::runtime_error(detail);
}
NSControl* find(NSView* root, NSString* identifier, NSInteger tag = -1) {
  if ([root isKindOfClass:NSControl.class] && [root.identifier isEqual:identifier] &&
      (tag < 0 || root.tag == tag))
    return (NSControl*)root;
  for (NSView* child in root.subviews)
    if (auto* found = find(child, identifier, tag)) return found;
  return nil;
}
NSTextView* editing(NSWindow* window, NSTextField* field) {
  check(field && [field isKindOfClass:NSTextField.class], "Missing native text field");
  check(field.focusRingType == NSFocusRingTypeNone && field.cell.focusRingType == NSFocusRingTypeNone &&
            !field.isBezeled && !field.isBordered,
        "Native field acquired system chrome");
  auto* text = field.currentEditor;
  if (![text isKindOfClass:NSTextView.class] || window.firstResponder != text)
    fprintf(stderr, "%s: field=%s label=%s tag=%ld currentEditor=%s firstResponder=%s value=%s\n", phase,
            (field.identifier ?: @"<inline>").UTF8String,
            (field.accessibilityLabel ?: @"<none>").UTF8String, (long)field.tag,
            (text ? NSStringFromClass(text.class) : @"<nil>").UTF8String,
            (window.firstResponder ? NSStringFromClass(window.firstResponder.class) : @"<nil>").UTF8String,
            field.stringValue.UTF8String);
  check([text isKindOfClass:NSTextView.class] && window.firstResponder == text,
        "Native field did not own the shared field editor");
  return (NSTextView*)text;
}
NSTextField* constant(NSView* host) {
  auto* field = host.subviews.lastObject;
  check([field isKindOfClass:NSTextField.class], "Missing constant editor");
  return (NSTextField*)field;
}
void value(NSTextField* field, NSString* text) {
  [(NSTextView*)field.currentEditor setString:text];
  field.stringValue = text;
  [field.delegate controlTextDidChange:
      [NSNotification notificationWithName:NSControlTextDidChangeNotification object:field]];
}
BOOL command(NSWindow* window, NSTextField* field, SEL selector) {
  auto* text = editing(window, field);
  return [field.delegate control:field textView:text doCommandBySelector:selector];
}
NSEvent* key(NSWindow* window, unsigned short code, NSEventModifierFlags flags = 0) {
  return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:flags
                       timestamp:0 windowNumber:window.windowNumber context:nil
                      characters:code == 48 ? @"\t" : @"" charactersIgnoringModifiers:@""
                       isARepeat:NO keyCode:code];
}
void tab(NNCComposer* composer, bool backwards = false) {
  check([composer handleKey:key(composer.window, 48, backwards ? NSEventModifierFlagShift : 0)],
        "Composer did not own Tab");
}
void press(NSControl* control) {
  check(control && control.enabled && [control sendAction:control.action to:control.target],
        "Missing enabled native action");
}
void checkButtonWidths(NSView* panel) {
  for (NSView* child in panel.subviews) {
    if (![child isKindOfClass:NNCButton.class]) continue;
    auto button = (NNCButton*)child;
    check(button.attributedTitle.size.width + 12 <= NSWidth(button.frame),
          [@"Clipped button: " stringByAppendingString:button.title].UTF8String);
  }
}
void shot(NSView* view, const std::filesystem::path& directory, const char* name) {
  if (directory.empty()) return;
  [view layoutSubtreeIfNeeded];
  auto* image = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
  [view cacheDisplayInRect:view.bounds toBitmapImageRep:image];
  auto* data = [image representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
  check([data writeToFile:ns((directory / name).string()) atomically:YES], "Could not save native focus image");
}
void check_constants(NSWindow* window, NSView* host) {
  Editor a;
  a.workspace_writable = a.prefs_writable = false;
  a.s.start(neuron(), a.w, a.h - kHeaderHeight);
  a.s.settings.reduced = true;
  auto g = add_node(a.graph(), Kind::AddConst, 180, 320).graph;
  const auto second = g.nodes.back().id;
  g = add_node(g, Kind::MulConst, 400, 160).graph;
  const auto first = g.nodes.back().id;
  for (auto& node : g.nodes) {
    if (node.id == first) node.constant = 1.5;
    if (node.id == second) node.constant = -2;
  }
  a.s.history = History(g);
  auto platform = std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) { a.action(k, v); }));
  a.platform = platform.get();
  check([window makeFirstResponder:host], "Could not establish native board responder");
  a.edit_constant(*a.graph().find(first));
  auto* field = constant(host);
  auto* shared = editing(window, field);
  check(shared.selectedRange.length == field.stringValue.length, "Constant was not selected on entry");
  value(field, @"1.23456789");
  check(command(window, field, @selector(insertTab:)), "Constant Tab was left to the default key-view chain");
  check(a.editing == second && a.s.history.now().find(first)->constant == 1.23456789,
        "Constant Tab did not commit and advance in screen order");
  field = constant(host);
  check(editing(window, field) == shared, "Constant traversal replaced the shared native field editor");
  value(field, @"−");
  check(command(window, field, @selector(insertBacktab:)) && a.editing == first &&
            a.s.history.now().find(second)->constant == -2,
        "Reverse Tab did not restore an incomplete number and move backwards");
  field = constant(host);
  auto* text = editing(window, field);
  [text setMarkedText:@"ㄱ" selectedRange:NSMakeRange(1, 0) replacementRange:NSMakeRange(NSNotFound, 0)];
  for (SEL selector : {@selector(insertTab:), @selector(insertBacktab:), @selector(insertNewline:),
                       @selector(cancelOperation:)})
    check(!command(window, field, selector) && a.editing == first && constant(host) == field && text.hasMarkedText,
          "Constant command intercepted a composition");
  [text unmarkText];
  check(command(window, field, @selector(cancelOperation:)) && !a.editing &&
            a.graph().find(first)->constant == 1.23456789,
        "Native Escape did not restore the constant");
  a.edit_constant(*a.graph().find(first));
  check(command(window, constant(host), @selector(insertBacktab:)) && !a.editing &&
            a.focus == "board" && window.firstResponder == host,
        "Reverse traversal did not leave the first constant at the board");
  a.edit_constant(*a.graph().find(second));
  check(command(window, constant(host), @selector(insertTab:)) && !a.editing &&
            a.focus == "board" && window.firstResponder == host,
        "Forward traversal did not leave the last constant at the board");
  a.undo();
  check(a.graph().find(first)->constant == 1.5 && a.graph().find(second)->constant == -2,
        "Constant traversal created extra history entries");
  a.undo(true);
  check(a.graph().find(first)->constant == 1.23456789 && a.graph().find(second)->constant == -2,
        "Constant traversal redo did not restore its one committed edit");

  // Shrink the window while the selection belongs to the shared AppKit editor.
  auto mid = constant_slot(*a.graph().find(first)).center();
  a.s.camera = {1250 - mid.x * 1.8, 740 - kHeaderHeight - mid.y * 1.8, 1.8};
  a.edit_constant(*a.graph().find(first));
  field = constant(host);
  text = editing(window, field);
  value(field, @"−1.23456789");
  NSRange range = NSMakeRange(2, 4);
  text.selectedRange = range;
  NSSize original = host.bounds.size;
  [window setContentSize:NSMakeSize(1100, 720)];
  SDL_Event resize{};
  resize.type = SDL_EVENT_WINDOW_RESIZED;
  resize.window.data1 = 1100;
  resize.window.data2 = 720;
  dispatch_input(a, resize, SDL_KMOD_NONE);
  check(constant(host) == field && editing(window, field) == text && [text.string isEqual:@"−1.23456789"] &&
            NSEqualRanges(range, text.selectedRange), "Resize lost the constant field, selection or text");
  check(NSContainsRect(host.bounds, field.frame) && std::abs(NSMidX(field.frame) - a.screen(mid).x) < 1,
        "Resize clipped or detached the inline editor");
  check(command(window, field, @selector(cancelOperation:)) && !a.editing, "Escape after resize");
  [window setContentSize:original];
}
void check_accessibility(NSView* host) {
  Editor a;
  a.workspace_writable = false;
  a.s.start(sort2(), a.w, a.h - kHeaderHeight);
  a.s.settings.reduced = true;
  a.s.settings.language = Language::Korean;
  auto platform = std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) { a.action(k, v); }));
  a.platform = platform.get();
  a.platform->set_language(a.s.settings.language);
  auto publish = [&] {
    a.setup_controls();
    platform->accessibility(a.controls);
  };
  auto button = [&](const char* id) -> NSAccessibilityElement* {
    for (size_t i = 0; i < a.controls.size(); ++i)
      if (a.controls[i].id == id) return host.accessibilityChildren[i];
    throw std::runtime_error("Missing accessible button");
  };
  publish();
  auto* disabled = button("undo");
  check(!disabled.isAccessibilityEnabled && ![disabled accessibilityPerformPress], "Disabled undo was actionable");
  auto* old = button("case-1");
  a.s.drawer = true;
  publish();
  check(![old accessibilityPerformPress] && !a.s.sample, "Replaced button still dispatched");
  auto* second = button("case-1");
  a.s.drawer = false;  // Changes control order before the next frame.
  check([second accessibilityPerformPress] && a.s.sample == 1, "Accessible action used the old list index");
  a.menu(Page::Puzzles);
  a.action("accessible", "case-0");
  check(a.page == Page::Puzzles && a.s.sample == 1, "Modal let a board action through");
  a.menu(Page::None);
  a.action("guide-example");
  publish();
  check([button("intro-go").accessibilityLabel containsString:@"두 칸 정렬기 · 입력 1, 3 · 출력 1, 3"],
        "The task preview has no accessible input or target");
  check([button("intro-prev") accessibilityPerformPress] && a.intro->sample == 0,
        "Cannot go back to the previous example via accessibility");
  if (!a.s.settings.reduced)
    check([button("intro-replay") accessibilityPerformPress] && a.intro->sample == 0,
          "Replaying the example changed its input");
  check([button("intro-swap") accessibilityPerformPress] && a.intro->sample == 1,
        "Cannot go forward to the original example");
  check([button("intro-swap") accessibilityPerformPress], "Cannot change the sample via accessibility");
  publish();
  check([button("intro-go").accessibilityLabel containsString:@"입력 2, 2 · 출력 2, 2"] &&
            [button("intro-go") accessibilityPerformPress] && !a.intro && a.s.sample == 1,
        "Accessible example return changed the player's case");
  a.s.start(campaign().front(), a.w, a.h - kHeaderHeight);
  a.has_session = false;
  a.open_intro(Intro::Lobby);
  publish();
  check([button("intro-go") accessibilityPerformPress], "Could not enter the map");
  publish();
  auto* locked = button("open-1-2");
  check(!locked.isAccessibilityEnabled && ![locked accessibilityPerformPress] &&
            [locked.accessibilityLabel containsString:@"전선 한 가닥 통과 후"], "Map lock has no prerequisite");
  check([button("open-1-1") accessibilityPerformPress] && a.intro && a.intro->view == Intro::Example,
        "First tutorial task was not accessible");
}
void check_settings_motion(NSWindow* window, NSView* host, const std::filesystem::path& shots) {
  Editor a;
  a.workspace_writable = a.prefs_writable = false;
  a.s.start(sort2(), a.w, a.h - kHeaderHeight);
  a.s.settings.reduced = false;
  auto platform = std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) { a.action(k, v); }));
  a.platform = platform.get();
  [window makeFirstResponder:host];
  a.action("settings");
  auto* pane = (NNCSettings*)find(host, @"display").superview.superview;
  check([pane.layer animationForKey:@"paper-entrance"], "Missing settings entrance");
  for (NSString* name in @[ @"display", @"sound-page", @"controls", @"language" ])
    check([pane handleKey:key(window, 48)] && window.firstResponder == find(host, name),
          "Settings keyboard order skipped a control");
  check([pane handleKey:key(window, 36)] && a.s.settings.language == Language::Korean &&
            window.firstResponder == find(host, @"language"), "Return lost the language row");
  check([pane handleKey:key(window, 49)] && a.s.settings.language == Language::English &&
            window.firstResponder == find(host, @"language"), "Space lost the language row");
  press(find(host, @"display"));
  auto* grid = find(host, @"grid");
  auto knob = [&] { return [[grid valueForKey:@"knobProgress"] doubleValue]; };
  check([grid.superview.layer animationForKey:@"paper-entrance"], "Missing page transition");
  // Reverse before AppKit delivers the first animation sample, then let both transactions complete.
  press(grid);
  press(grid);
  [CATransaction flush];
  [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.26]];
  check(a.s.settings.grid && grid.integerValue == 1 && knob() == 1,
        "Interrupted toggle left the knob on the wrong side");
  shot(pane, shots, "settings-double-toggle.png");
  press(grid);
  press(find(host, @"motion"));
  check(a.s.settings.reduced && !a.s.settings.grid && knob() == 0 && !a.backdrop_started &&
            ![pane.layer animationForKey:@"paper-entrance"] &&
            ![grid.superview.layer animationForKey:@"paper-entrance"],
        "Reduced motion did not end the active transition");
  a.action("back");
  check(![find(host, @"display").superview.layer animationForKey:@"paper-entrance"],
        "Reduced motion replayed the settings transition");
  a.action("close");
  check(host.subviews.count == 0 && window.firstResponder == host, "Reduced close retained the outgoing sheet");
}
void check_dialogs(NSView* host, const std::filesystem::path& shots) {
  Editor a;
  a.workspace_writable = a.prefs_writable = false;
  a.s.start(sort2(), a.w, a.h - kHeaderHeight);
  a.s.settings.reduced = true;
  auto platform = std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) { a.action(k, v); }));
  a.platform = platform.get();
  a.s.books["2-1"].cleared = true;
  a.arm(0, false);
  a.place({360, 330});
  auto original = a.graph();
  a.action("puzzles");
  auto* row = find(host, @"open-2-2");
  check(row && !find(host, @"open-2-3").enabled, "Chooser unlocked three-sort without a comparator");
  check([row.accessibilityLabel containsString:@"Current"] && [row.accessibilityLabel containsString:@"Sort Two"] &&
            ![find(host, @"open-1-3").accessibilityLabel containsString:@"Current"], "Missing current puzzle");
  checkButtonWidths(row.superview);
  shot(row.superview, shots, "puzzles.png");
  press(find(host, @"close"));
  a.action("settings");
  press(find(host, @"language"));
  press(find(host, @"close"));
  a.action("puzzles");
  row = find(host, @"open-2-2");
  check([row.accessibilityLabel containsString:@"두 칸 정렬기"] &&
            [row.accessibilityLabel containsString:@"현재 문제"] &&
            [find(host, @"slot-2-2-A").accessibilityLabel containsString:@"작업본"] &&
            a.graph() == original, "Switching language lost the active draft or its labels");
  checkButtonWidths(row.superview);
  shot(row.superview, shots, "puzzles-ko.png");
  press(find(host, @"lobby"));
  check(a.intro && a.page == Page::None, "Lobby did not dismiss the puzzle panel");
  a.action("settings");
  check(a.page == Page::Settings, "Settings unavailable from lobby");
  press(find(host, @"language"));
  press(find(host, @"close"));
  check(a.s.settings.language == Language::English && a.intro && a.page == Page::None,
        "Changing language left the lobby");
  a.action("map");
  a.action("open-2-2");
  check(!a.intro && a.page == Page::None && a.graph() == original, "Reopening active board changed it");
  a.action("puzzles");
  press(find(host, @"open-1-3"));
  check(a.page == Page::Puzzles && a.graph() == original, "Failed save discarded current workspace");
  a.workspace_writable = true;
  press(find(host, @"copy-to-B"));
  check(a.page == Page::None && a.s.last_slot("2-2") == 1 && a.graph() == original &&
        !a.s.history.can_undo(), "copy from selection panel");
  a.action("puzzles");
  press(find(host, @"slot-1-3-C"));
  check(a.page == Page::None && a.s.puzzle.id == "1-3" && a.s.last_slot("1-3") == 2 &&
            a.intro && a.intro->view == Intro::Example, "open neuron C");
  a.action("intro-go");
  a.action("puzzles");
  checkButtonWidths(find(host, @"open-1-3").superview);
  shot(find(host, @"open-1-3").superview, shots, "switch.png");
  press(find(host, @"open-2-2"));
  check(a.s.last_slot("2-2") == 1 && a.graph() == original, "title did not restore B");
  a.action("puzzles");
  press(find(host, @"restart"));
  check([find(host, @"confirm-restart").accessibilityLabel isEqual:@"Restart"], "Restart looks like a switch");
  shot(find(host, @"confirm-restart").superview, shots, "restart.png");
  press(find(host, @"back"));
  press(find(host, @"close"));
  check(a.graph() == original && a.page == Page::None, "Cancelled restart changed the puzzle");
  a.s.library.push_back({"하나둘셋넷다섯여섯일곱여덟아홉열하나둘셋넷다섯", "2-2", original, 1, 1});
  a.action("forget-0");
  auto* button = find(host, @"delete");
  check(button && a.page == Page::Delete, "Missing delete confirmation");
  auto* name = find(host, @"delete-name");
  check([name.stringValue isEqual:ns(a.s.library.front().name)] &&
            [button.superview.accessibilityChildren containsObject:name] && NSMaxY(name.frame) < NSMinY(button.frame),
        "Delete prompt hid the circuit name");
  shot(button.superview, shots, "delete.png");
  press(find(host, @"back"));
  check(a.s.library.size() == 1 && a.graph() == original, "Delete cancellation lost data");

  a.s.start(campaign().front(), a.w, a.h - kHeaderHeight);
  a.has_session = false;
  a.open_intro(Intro::Lobby);
  a.action("intro-go");
  a.action("open-1-2");
  check(a.intro && a.intro->view == Intro::Map && a.s.books.empty(), "Map skipped the first task");
  a.action("open-1-1");
  check(a.intro && a.intro->view == Intro::Example && !a.has_session, "First preview created a workspace");
  a.action("intro-go");
  a.action("puzzles");
  check(!find(host, @"open-1-2").enabled && !find(host, @"slot-1-2-B").enabled &&
            [find(host, @"slot-1-2-B").toolTip containsString:@"One Wire"], "Locked slots opened early");
  press(find(host, @"map"));
  check(a.intro && a.intro->view == Intro::Map && a.page == Page::None, "Missing map from workspaces");
  a.action("intro-back");
  check(!a.intro && a.s.puzzle.id == "1-1", "Map did not return to the workbench");
}
void check_search(NSWindow* window, NSView* host) {
  Editor a;
  a.workspace_writable = a.prefs_writable = false;
  a.s.start(neuron(), a.w, a.h - kHeaderHeight);
  a.s.settings.reduced = true;
  a.s.library.push_back({"Alpha", "1-3", a.graph(), 1, 1});
  a.s.library.push_back({"Beta", "1-3", a.graph(), 2, 1});
  auto platform = std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) { a.action(k, v); }));
  a.platform = platform.get();
  [window makeFirstResponder:host];
  a.action("search");
  auto* field = (NSTextField*)find(host, @"library-search");
  check([field.placeholderString isEqual:@"Search circuits or ports"], "Library search is not localized");
  auto* text = editing(window, field);
  value(field, @"Alpha");
  [text setMarkedText:@"ㄱ" selectedRange:NSMakeRange(1, 0) replacementRange:NSMakeRange(NSNotFound, 0)];
  for (SEL selector : {@selector(insertTab:), @selector(insertBacktab:), @selector(insertNewline:),
                       @selector(cancelOperation:)})
    check(!command(window, field, selector) && a.searching && field.superview && text.hasMarkedText,
          "Search command intercepted a composition");
  [text unmarkText];
  value(field, @"Alpha");
  check(command(window, field, @selector(insertTab:)) && !a.searching && !field.superview &&
            a.library_query == "Alpha" && a.library_matches().size() == 1 && a.library_matches()[0] == 0 &&
            a.keyboard_focus && a.focus == "chip-0" && window.firstResponder == host,
        "Search Tab did not preserve results and enter the first result");
  SDL_Event repeated{};
  repeated.type = SDL_EVENT_KEY_DOWN;
  repeated.key.timestamp = a.field_closed_at;
  repeated.key.key = SDLK_TAB;
  check(dispatch_input(a, repeated, SDL_KMOD_NONE) && a.focus == "chip-0" && !a.searching,
        "The same Tab reached SDL and advanced focus twice");
  a.action("search");
  field = (NSTextField*)find(host, @"library-search");
  check(command(window, field, @selector(insertBacktab:)) && !a.searching &&
            a.library_query == "Alpha" && a.keyboard_focus && a.focus == "dock" && window.firstResponder == host,
        "Search reverse Tab did not reach the preceding dock action");
}
void check_validation(NSWindow* window, NSView* host, const std::filesystem::path& shots) {
  Editor e;
  e.workspace_writable = e.prefs_writable = false;
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = true;
  auto platform = std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) { e.action(k, v); }));
  e.platform = platform.get();
  auto& draft = e.composer.emplace();
  draft.name = "　";
  draft.graph = e.graph();
  for (int i = 1; i <= 9; ++i)
    draft.graph.nodes.push_back({NodeId(100 + i), Kind::Input, "x" + std::to_string(i), 100., 100. + i * 48});
  draft.graph.nodes.back().label = "a";
  e.menu(Page::Name);
  press(find(host, @"graph-view"));
  press(find(host, @"save"));
  auto* name = (NSTextField*)find(host, @"circuit-name");
  check(!find(host, @"port-label") && editing(window, name).selectedRange.length == 1,
        "Invalid circuit name did not stay selected in graph view");
  NSString* longName = @"입력 신호를 그대로 전달하는 직결 회로";
  value(name, longName);
  check(command(window, name, @selector(insertNewline:)) && [name.toolTip isEqual:longName] &&
            name.lineBreakMode == NSLineBreakByTruncatingTail, "Long name lost its complete tooltip");
  [window makeFirstResponder:name];
  check([editing(window, name).string isEqual:longName], "Editing the ellipsis lost the original name");
  value(name, @"필터");
  press(find(host, @"save"));
  auto* last = (NSTextField*)find(host, @"port-label", 109);
  check(editing(window, last).selectedRange.length == 1 && NSContainsRect(last.visibleRect, last.bounds) &&
            draft.name == "필터", "Duplicate label was not selected and scrolled into view");
  shot(host.subviews.lastObject.subviews.lastObject, shots, "04-duplicate.png");
  press(find(host, @"chip-view"));
  check(last == find(host, @"port-label", 109) && editing(window, last).selectedRange.length == 1,
        "Re-selecting the current view rebuilt a focused field");
  value(last, @"다른 입력");
  press(find(host, @"save"));
  check(e.page == Page::Name && window.firstResponder != last.currentEditor &&
            draft.graph.nodes.back().port_label() == "다른 입력" && draft.name == "필터",
        "Write failure focused a valid field or lost corrected input");
  e.menu(Page::None);
}
void check_composer(NSWindow* window, NSView* host, const std::filesystem::path& shots) {
  Session session;
  session.start(sort2(), 1440, 812);
  CircuitDraft draft;
  draft.name = "비교";
  draft.graph = session.history.now();
  __block int saves = 0, closes = 0;
  auto* composer = [[NNCComposer alloc] initWithFrame:NSMakeRect(50, 50, 900, 500)
      draft:draft editing:NO language:Language::Korean action:^(NSString* action, NSString*) {
        if ([action isEqual:@"save"]) ++saves;
        if ([action isEqual:@"close"]) ++closes;
      }];
  composer.reducedMotion = YES;
  [host addSubview:composer];
  [window makeFirstResponder:composer];
  auto* name = (NSTextField*)find(composer, @"circuit-name");
  check([name.accessibilityLabel isEqual:@"회로 이름"] && [find(composer, @"save").accessibilityLabel isEqual:@"저장"],
        "Korean composer labels missing");
  std::vector<NSTextField*> fields{name};
  for (Kind kind : {Kind::Input, Kind::Output})
    for (const auto& node : draft.graph.nodes)
      if (node.kind == kind) fields.push_back((NSTextField*)find(composer, @"port-label", node.id));
  for (size_t i = 0; i < fields.size(); ++i) {
    tab(composer);
    editing(window, fields[i]);
    if (i == 0) shot(composer, shots, "01-name-focus.png");
    if (i == 1) shot(composer, shots, "02-input-label-focus.png");
    if (i) check(fields[i - 1].nextKeyView == fields[i], "Native key-view order differs from Tab order");
  }
  tab(composer, true);
  editing(window, fields[fields.size() - 2]);
  [window makeFirstResponder:name];
  auto* text = editing(window, name);
  [text setMarkedText:@"ㄱ" selectedRange:NSMakeRange(1, 0) replacementRange:NSMakeRange(NSNotFound, 0)];
  press(find(composer, @"pin"));
  check(!find(composer, @"shape") && text.hasMarkedText, "Port picker interrupted composition");
  for (auto code : {48, 36, 53})
    check(![composer handleKey:key(window, code)] && window.firstResponder == text && text.hasMarkedText,
          "Composer key handler intercepted a composition");
  check(![composer handleKey:key(window, 48, NSEventModifierFlagShift)],
        "Composer intercepted reverse Tab during composition");
  for (SEL selector : {@selector(insertTab:), @selector(insertBacktab:), @selector(insertNewline:),
                       @selector(cancelOperation:)})
    check(!command(window, name, selector) && !saves && !closes && text.hasMarkedText,
          "Composer delegate intercepted a composition");
  [text unmarkText];
  check(command(window, name, @selector(cancelOperation:)) && [name.stringValue isEqual:@"비교"] && !saves && !closes,
        "Composer Escape did not restore only the active field");
  [window makeFirstResponder:name];
  value(name, @"비교 회로");
  check(command(window, name, @selector(insertNewline:)) && draft.name == "비교 회로" && !saves,
        "Ordinary field Return saved the circuit");
  auto* pin = find(composer, @"pin", io_node(draft.graph, "a"));
  press(pin);
  shot(composer, shots, "03-pin-picker.png");
  auto* first = (NSControl*)window.firstResponder;
  std::set<std::pair<std::string, NSInteger>> choices;
  for (int i = 0; i < 9; ++i) {
    auto* choice = (NSControl*)window.firstResponder;
    check([choice isKindOfClass:NSControl.class] && choice.focusRingType == NSFocusRingTypeNone &&
              ([choice.identifier isEqual:@"shape"] || [choice.identifier isEqual:@"color"]),
          "Pin picker focus escaped its choices or acquired a system ring");
    choices.emplace(choice.identifier.UTF8String, choice.tag);
    tab(composer);
  }
  check(choices.size() == 9 && window.firstResponder == first, "Pin picker did not cycle nine unique choices");
  tab(composer, true);
  check([((NSControl*)window.firstResponder).identifier isEqual:@"color"] &&
            ((NSControl*)window.firstResponder).tag == 5,
        "Pin picker reverse Tab did not wrap");
  auto* colorChoice = window.firstResponder;
  check([composer handleKey:key(window, 36, NSEventModifierFlagCommand)] &&
            window.firstResponder == colorChoice && !saves,
        "Command-Return selected a color while the picker owned the keyboard");
  check([composer handleKey:key(window, 53)] && window.firstResponder == pin && !closes,
        "Picker Escape did not return to its pin");
  press(pin);
  press(find(composer, @"shape", 2));
  press(pin);
  check(window.firstResponder == find(composer, @"shape", 2),
        "Reopening the picker lost the current terminal shape");
  check([composer handleKey:key(window, 36)] && window.firstResponder == pin &&
            draft.graph.find(pin.tag)->shape == 2, "Return changed the selected terminal shape");
  press(find(composer, @"close"));
  tab(composer);
  check([((NSControl*)window.firstResponder).identifier isEqual:@"keep"], "Discard did not begin at Keep");
  tab(composer, true);
  check([((NSControl*)window.firstResponder).identifier isEqual:@"discard"], "Discard reverse Tab escaped confirmation");
  check([composer handleKey:key(window, 36, NSEventModifierFlagCommand)] &&
            !closes && !saves && [((NSControl*)window.firstResponder).identifier isEqual:@"discard"],
        "Save shortcut discarded the draft in the confirmation");
  tab(composer);
  check([((NSControl*)window.firstResponder).identifier isEqual:@"keep"] && !saves && !closes,
        "Discard confirmation did not cycle only its two actions");
  press((NSControl*)window.firstResponder);
  tab(composer);
  editing(window, (NSTextField*)find(composer, @"circuit-name"));
  [window makeFirstResponder:host];
  [composer removeFromSuperview];
}
}  // namespace

int main(int argc, char** argv) {
  @autoreleasepool {
    id activation = nil;
    NSWindow* window = nil;
    try {
      if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--shots")) return 2;
      const auto shots = argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{};
      if (!shots.empty()) std::filesystem::create_directories(shots);
      auto* app = NSApplication.sharedApplication;
      if (app.activationPolicy != NSApplicationActivationPolicyProhibited)
        [app setActivationPolicy:NSApplicationActivationPolicyProhibited];
      check(app.activationPolicy == NSApplicationActivationPolicyProhibited && !app.active,
            "Native focus test must remain a background-only process");
      __block bool activated = false;
      activation = [NSWorkspace.sharedWorkspace.notificationCenter
          addObserverForName:NSWorkspaceDidActivateApplicationNotification object:nil queue:NSOperationQueue.mainQueue
          usingBlock:^(NSNotification* note) {
            NSRunningApplication* active = note.userInfo[NSWorkspaceApplicationKey];
            if (active.processIdentifier == NSProcessInfo.processInfo.processIdentifier) activated = true;
          }];
      check(SDL_Init(SDL_INIT_EVENTS), SDL_GetError());
      window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1440, 900)
          styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      window.releasedWhenClosed = NO;
      window.animationBehavior = NSWindowAnimationBehaviorNone;
      auto* host = [[NNCFocusHost alloc] initWithFrame:NSMakeRect(0, 0, 1440, 900)];
      window.contentView = host;
      check(!window.visible && !window.keyWindow && !app.active, "Native focus fixture exposed a window");
      phase = "constants"; check_constants(window, host);
      phase = "accessibility"; check_accessibility(host);
      phase = "settings animation";
      check_settings_motion(window, host, shots);
      phase = "dialogs"; check_dialogs(host, shots);
      phase = "search"; check_search(window, host);
      phase = "composer"; check_composer(window, host, shots);
      phase = "validation"; check_validation(window, host, shots);
      [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.05]];
      check(!window.visible && !window.keyWindow && !app.active && !activated && !SDL_WasInit(SDL_INIT_VIDEO),
            "Native focus test showed a window, activated, or initialized video");
      [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:activation];
      [window close];
      SDL_Quit();
      puts("Focus: native shared field editor, constant/search traversal, composition delegation, composer Tab loops; no visible window or system input");
      return 0;
    } catch (const std::exception& error) {
      if (activation) [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:activation];
      [window close];
      SDL_Quit();
      fprintf(stderr, "%s\n", error.what());
      return 1;
    }
  }
}
