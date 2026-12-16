// Exercise settings through the production AppKit targets and persist preferences into a private fixture.
#import "settings_view.hpp"
#include "editor.hpp"
#include "platform_cocoa.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <filesystem>
#include <stdexcept>

using namespace nnc;
namespace {
void check(bool value, const char* detail) {
  if (!value)
    throw std::runtime_error(detail);
}
NSControl* find(NSView* root, NSString* id) {
  if ([root isKindOfClass:NSControl.class] && [root.identifier isEqual:id])
    return (NSControl*)root;
  for (NSView* child in root.subviews)
    if (auto c = find(child, id))
      return c;
  return nil;
}
NSControl* control(NSView* root, NSString* id) {
  NSControl* c = find(root, id);
  check(c && c.focusRingType == NSFocusRingTypeNone && !c.window, "Detached settings control or ring");
  return c;
}
void press(NSControl* c) {
  check(c.enabled && [c sendAction:c.action to:c.target], "Settings target action");
}
void checkShortcutLabels(NSView* view) {
  for (NSView* child in view.subviews) {
    if ([child isKindOfClass:NSTextField.class]) {
      auto* text = (NSTextField*)child;
      check(text.intrinsicContentSize.width <= NSWidth(text.bounds) + 1,
            [@"Shortcut too wide: " stringByAppendingString:text.stringValue].UTF8String);
    }
    checkShortcutLabels(child);
  }
}
bool exposesText(id<NSAccessibility> element, NSString* value) {
  if ([element.accessibilityRole isEqual:NSAccessibilityStaticTextRole] &&
      [element.accessibilityValue isEqual:value])
    return true;
  for (id child in element.accessibilityChildren)
    if (exposesText(child, value))
      return true;
  return false;
}
void capture(Editor& a, NSView* host, Draw& draw, const std::filesystem::path& dir, const char* stem) {
  if (dir.empty())
    return;
  std::filesystem::create_directories(dir);
  auto bmp = dir / "backdrop.bmp";
  check(draw.acquire(), "GPU frame unavailable");
  a.render(draw);
  draw.save_next(bmp.string());
  draw.present({});
  auto backing = [[NSImage alloc] initWithContentsOfFile:ns(bmp.string())];
  auto overlay = host.subviews.lastObject;
  [host layoutSubtreeIfNeeded];
  auto ui = [overlay bitmapImageRepForCachingDisplayInRect:overlay.bounds];
  [overlay cacheDisplayInRect:overlay.bounds toBitmapImageRep:ui];
  auto bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                        pixelsWide:a.w * 2
                                                        pixelsHigh:a.h * 2
                                                     bitsPerSample:8
                                                   samplesPerPixel:4
                                                          hasAlpha:YES
                                                          isPlanar:NO
                                                    colorSpaceName:NSDeviceRGBColorSpace
                                                       bytesPerRow:0
                                                      bitsPerPixel:0];
  bitmap.size = NSMakeSize(a.w, a.h);
  [NSGraphicsContext saveGraphicsState];
  NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
  CGContextRef ctx = NSGraphicsContext.currentContext.CGContext;
  CGContextDrawImage(ctx, CGRectMake(0, 0, a.w, a.h),
                     [backing CGImageForProposedRect:nil context:nil hints:nil]);
  CGContextDrawImage(ctx, CGRectMake(0, 0, a.w, a.h), ui.CGImage);
  [NSGraphicsContext restoreGraphicsState];
  auto png = [bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
  check([png writeToFile:ns((dir / (std::string(stem) + ".png")).string()) atomically:YES],
        "Settings screenshot");
  std::filesystem::remove(bmp);
}
}  // namespace

int main(int argc, char** argv) {
  @autoreleasepool {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--shots"))
      return 2;
    auto shots = argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{};
    char tmp[] = "/tmp/nnc-settings.XXXXXX";
    if (!mkdtemp(tmp))
      return 1;
    try {
      NSApplication* app = [NSApplication sharedApplication];
      if (app.activationPolicy != NSApplicationActivationPolicyProhibited)
        [app setActivationPolicy:NSApplicationActivationPolicyProhibited];
      check(app.activationPolicy == NSApplicationActivationPolicyProhibited, "Background policy");
      check(SDL_Init(SDL_INIT_EVENTS) && TTF_Init(), "Input/font init");
      Editor a;
      a.w = 1100;
      a.h = 720;
      a.s.start(sort2(), a.w, a.h - kHeaderHeight);
      a.directory = tmp;
      auto original = a.graph();
      NSView* host = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, a.w, a.h)];
      int samples = 0;
      auto platform = std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) {
        if (k == "sample")
          ++samples;
        else
          a.action(k, v);
      }));
      a.platform = platform.get();
      auto draw = std::unique_ptr<Draw>(Draw::offscreen(a.w, a.h, 2));
      a.focus = "settings";
      a.action("settings");
      check(a.page == Page::Settings, "Open settings");
      auto pane = host.subviews.lastObject.subviews.lastObject;
      auto display = control(host, @"display"), sound = control(host, @"sound-page"),
           controls = control(host, @"controls"), language = control(host, @"language");
      check([pane isKindOfClass:NNCSettings.class] && NSWidth(pane.frame) == 580 &&
                NSHeight(display.frame) == 78 && NSMinY(sound.frame) - NSMaxY(display.frame) == 12 &&
                NSMinY(controls.frame) - NSMaxY(sound.frame) == 12 &&
                NSMinY(language.frame) - NSMaxY(controls.frame) == 12 &&
                NSContainsRect(language.superview.bounds, language.frame) && NSContainsRect(host.bounds, pane.frame),
            "Category size and spacing");
      check(a.s.settings.language == Language::English && [display.accessibilityLabel isEqual:@"Display"] &&
                [control(host, @"lobby").accessibilityLabel isEqual:@"Main menu"] &&
                [language.accessibilityLabel containsString:@"한국어"], "Missing English default or Korean action");
      control(host, @"close");
      control(host, @"back");
      check(a.backdrop_opacity(a.backdrop_started + 200) == 1, "Settings entrance endpoint");
      // Sample a fully entered backdrop without waiting on the user's desktop.
      if (!shots.empty())
        SDL_Delay(201);
      capture(a, host, *draw, shots, "home");
      press(controls);
      check(exposesText(pane, @"Edit constant") && exposesText(pane, @"Play / Pause") &&
                exposesText(pane, @"Check all cases"), "English keyboard guide missing");
      checkShortcutLabels(pane);
      capture(a, host, *draw, shots, "controls");
      press(control(host, @"back"));
      press(control(host, @"language"));
      check(a.s.settings.language == Language::Korean && [pane.accessibilityLabel isEqual:@"설정"] &&
                [control(host, @"lobby").accessibilityLabel isEqual:@"시작 화면"] &&
                [control(host, @"display").accessibilityLabel isEqual:@"화면"] &&
                [control(host, @"language").accessibilityLabel containsString:@"English"] &&
                ![pane.layer animationForKey:@"paper-entrance"] && a.graph() == original,
            "Language change lost settings or mutated the board");
      capture(a, host, *draw, shots, "home-ko");
      press(control(host, @"display"));
      auto grid = control(host, @"grid"), motion = control(host, @"motion");
      capture(a, host, *draw, shots, "display-ko");
      press(grid);
      check(!a.s.settings.grid && control(host, @"grid") == grid &&
                host.subviews.lastObject.subviews.lastObject == pane,
            "Toggle rebuilt settings instead of updating the existing controls");
      press(motion);
      check(a.s.settings.reduced && a.graph() == original, "Reduced motion mutated board");
      press(control(host, @"back"));
      check(a.page == Page::Settings, "Display back");
      press(control(host, @"sound-page"));
      auto toggle = control(host, @"sound");
      auto sample = control(host, @"sample");
      check(!sample.enabled, "Muted test control");
      press(toggle);
      check(a.s.settings.sound && sample.enabled && control(host, @"sample") == sample, "Sound toggle");
      auto slider = (NSSlider*)control(host, @"volume");
      check(slider.continuous, "Slider must update while tracking");
      slider.integerValue = 70;
      press(slider);
      check(a.s.settings.volume == 70 && control(host, @"volume") == slider, "Slider lost tracking identity");
      press(sample);
      check(samples == 1, "Sound audition action");
      capture(a, host, *draw, shots, "sound-ko");
      Session reopened;
      std::string error;
      check(read_session(tmp, reopened, true, error) && reopened.settings.reduced &&
                !reopened.settings.grid && reopened.settings.volume == 70 && reopened.settings.sound &&
                reopened.settings.language == Language::Korean,
            "Live settings disk readback");
      press(control(host, @"defaults"));
      check(!a.s.settings.sound && a.s.settings.volume == 35 && !a.s.settings.grid && a.s.settings.reduced,
            "Sound reset scope");
      press(control(host, @"back"));
      press(control(host, @"display"));
      press(control(host, @"defaults"));
      check(a.s.settings.grid && a.s.settings.reduced == platform->reduce_motion() &&
                a.s.settings.language == Language::Korean, "Display reset scope");
      press(control(host, @"back"));
      press(control(host, @"controls"));
      check(exposesText(pane, @"상수 편집") && exposesText(pane, @"F2"),
            "Accessibility tree omits the shortcut instructions on Controls");
      check(exposesText(pane, @"전체 검사") && exposesText(pane, @"계산 보기") &&
                exposesText(pane, @"재생 / 일시정지") && exposesText(pane, @"Home / End") &&
                exposesText(pane, @"조립으로 돌아가기"), "Missing replay controls in the keyboard guide");
      checkShortcutLabels(pane);
      capture(a, host, *draw, shots, "controls-ko");
      press(control(host, @"back"));
      press(control(host, @"language"));
      check(a.s.settings.language == Language::English && read_session(tmp, reopened, true, error) &&
                reopened.settings.language == Language::English, "English selection not persisted");
      press(control(host, @"display"));
      check([control(host, @"grid").accessibilityValue isEqual:@"On"], "Grid state not translated");
      capture(a, host, *draw, shots, "display");
      press(control(host, @"back"));
      press(control(host, @"sound-page"));
      check([control(host, @"sound").accessibilityLabel isEqual:@"Sound effects"], "Sound label not translated");
      capture(a, host, *draw, shots, "sound");
      press(control(host, @"close"));
      check(a.page == Page::None && a.focus == "settings" && host.subviews.count == 0,
            "Close and restore origin");
      check(a.backdrop_opacity(a.backdrop_started + 120) == 0 && a.graph() == original,
            "Exit endpoint and intact board");
      a.key(SDLK_ESCAPE, SDL_KMOD_NONE);
      press(control(host, @"lobby"));
      check(a.page == Page::None && a.intro && a.intro->view == Intro::Lobby && !host.subviews.count,
            "Main menu left settings in front of the title");
      a.action("settings");
      check(!find(host, @"lobby"), "The title offered a return to itself");
      press(control(host, @"back"));
      a.action("intro-go");
      check(!a.intro && a.graph() == original && a.page == Page::None, "Resume failed after Esc / Main menu");
      for (NSWindow* w in app.windows)
        check(!w.visible && !w.keyWindow && !w.mainWindow, "Unexpected window");
      check(!NSRunningApplication.currentApplication.active && !SDL_WasInit(SDL_INIT_VIDEO),
            "Unexpected activation");
      draw.reset();
      platform.reset();
      TTF_Quit();
      SDL_Quit();
      std::filesystem::remove_all(tmp);
      puts("settings_test: category geometry, persistent controls, live sliders, display/audio independent "
           "reset, modal navigation and isolated preferences passed");
      return 0;
    } catch (const std::exception& ex) {
      fprintf(stderr, "%s (fixture %s)\n", ex.what(), tmp);
      return 1;
    }
  }
}
