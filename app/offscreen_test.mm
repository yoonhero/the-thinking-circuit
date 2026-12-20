// Exercise the public CLI, observe activation, then compare its actual GPU pixels.
#import <AppKit/AppKit.h>
#include <SDL3/SDL.h>
#include "audio.hpp"
#include "platform_cocoa.hpp"
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>

static void check(bool ok, const char* message) {
  if (!ok)
    throw std::runtime_error(message);
}

using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
static Surface pixels(SDL_Surface* raw) {
  Surface source(raw, SDL_DestroySurface);
  check(raw, SDL_GetError());
  Surface result(SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
  check(bool(result), SDL_GetError());
  return result;
}

// Inspect the shipping AppKit controls without ordering a window or acquiring first responder.
@interface NNCTestFlippedFieldHost : NSView
@end
@implementation NNCTestFlippedFieldHost
- (BOOL)isFlipped { return YES; }
@end

// The end of a drag can land between logical points without a matching SDL motion event.
static void check_mouse_release() {
  NSView* view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 1440, 900)];
  auto mouse = [&](NSEventType type, NSTimeInterval time, CGFloat x, CGFloat y) {
    return [NSEvent mouseEventWithType:type location:NSMakePoint(x, 900-y) modifierFlags:0
                            timestamp:time windowNumber:0 context:nil eventNumber:4 clickCount:1 pressure:0];
  };
  NSEvent* press = mouse(NSEventTypeLeftMouseDown, 1, 277.9961, 315);
  NSEvent* drag = mouse(NSEventTypeLeftMouseDragged, 2, 677, 524);
  NSEvent* up = mouse(NSEventTypeLeftMouseUp, 3, 677.984375, 524.9921875);
  SDL_MouseButtonEvent button{};
  button.button = SDL_BUTTON_LEFT;
  nnc::CocoaLeftButton sequence;
  auto press_and_drag = [&] {
    button.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    check(sequence.filter(button, press, view) && std::abs(button.x - 277.9961) < .001, "Incorrect press location");
    button.type = SDL_EVENT_MOUSE_BUTTON_UP;
    button.x = 677; button.y = 524;
    check(!sequence.filter(button, drag, view), "Premature SDL release reached editor");
  };
  press_and_drag();
  auto released = sequence.release(up, view);
  check(released && std::abs(released->x - 677.984375) < .001 && std::abs(released->y - 524.9921875) < .001,
        "Deferred release did not use actual AppKit coordinates");
  check(!sequence.release(up, view) && !sequence.filter(button, up, view), "Delivered a duplicate release");
  press_and_drag();
  sequence.cancel();
  check(!sequence.release(up, view), "Replayed a drag across focus loss");
  button.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  sequence.filter(button, press, view);
  button.type = SDL_EVENT_MOUSE_BUTTON_UP;
  check(sequence.filter(button, up, view) && std::abs(button.x - 677.984375) < .001 &&
        !sequence.release(up, view), "Ordinary release was delayed");
}
static void check_field_resize(NSView* host) {
  std::unique_ptr<nnc::Platform> platform(nnc::create_cocoa_platform(host, [](auto, auto) {}));
  platform->field({320, 275, 144, 38}, "−12.5", 1.35f);
  NSTextField* field = (NSTextField*)host.subviews.lastObject;
  field.stringValue = @"−12.";
  auto top = [&] { return host.isFlipped ? NSMinY(field.frame) : NSHeight(host.bounds) - NSMaxY(field.frame); };
  CGFloat before = top(), left = NSMinX(field.frame);
  for (auto size : {NSMakeSize(1100, 720), NSMakeSize(1728, 1117)}) {
    [host setFrameSize:size];
    // Cocoa snaps an autoresized field to the nearest point.
    check(std::abs(top() - before) <= .5 && NSMinX(field.frame) == left, "Resize detached constant from its gate");
    check(host.subviews.lastObject == field && [field.stringValue isEqualToString:@"−12."],
          "Resize replaced the field or discarded the draft");
  }
}
static void check_sound() {
  check(!SDL_WasInit(SDL_INIT_AUDIO) &&
            SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE),
        "Cannot isolate the sound test");
  std::unique_ptr<nnc::Platform> platform(nnc::create_cocoa_platform(nil, [](auto, auto) {}));
  platform->update_audio({});
  platform->play("pass");
  check(!SDL_WasInit(SDL_INIT_AUDIO), "Muted pass opened an audio device");
  platform->update_audio({.effects = 95});
  platform->play("pass");
  SDL_AudioSpec spec{};
  int frames = 0;
  check(SDL_GetCurrentAudioDriver() && !std::strcmp(SDL_GetCurrentAudioDriver(), "dummy") &&
            SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &frames) &&
            frames > 0 && frames * 120 < spec.freq,
        "The mixer block exceeds a 120 Hz frame");
  platform.reset();
  check(!SDL_WasInit(SDL_INIT_AUDIO), "Audio subsystem survived the window");
}
static void check_controls() {
  NSView* host = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 1440, 900)];
  std::unique_ptr<nnc::Platform> platform(nnc::create_cocoa_platform(host, [](auto, auto) {}));
  for (float scale : {0.55f, 1.f, 1.8f}) {
    platform->field({200, 200, 94 * scale, 27 * scale}, "−12.5", scale);
    NSTextField* field = (NSTextField*)host.subviews.lastObject;
    check([field isKindOfClass:NSTextField.class] && !field.window, "Expected detached constant field");
    check(field.focusRingType == NSFocusRingTypeNone && field.cell.focusRingType == NSFocusRingTypeNone &&
              !field.isBezeled && !field.drawsBackground, "System chrome in constant field");
    check([field.stringValue isEqualToString:@"−12.5"] && field.font.pointSize == 16 * scale &&
              field.alignment == NSTextAlignmentCenter, "Constant value, font size or alignment changed");
  }
  check(NSApp.windows.count == 0 && !NSRunningApplication.currentApplication.active,
        "Detached AppKit test created a window or became active");
}

static int run(NSString* executable, NSString* dir, NSArray<NSString*>* args) {
  NSTask* task = [NSTask new];
  task.executableURL = [NSURL fileURLWithPath:executable];
  task.currentDirectoryURL = [NSURL fileURLWithPath:dir];
  task.arguments = args;
  // Observe only whether this child was activated. Users can freely switch between their own apps.
  __block bool activated = false;
  auto center = NSWorkspace.sharedWorkspace.notificationCenter;
  auto token = [center addObserverForName:NSWorkspaceDidActivateApplicationNotification object:nil
                                    queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* n) {
    NSRunningApplication* app = n.userInfo[NSWorkspaceApplicationKey];
    if (app.processIdentifier == task.processIdentifier) activated = true;
  }];
  NSError* error = nil;
  if (![task launchAndReturnError:&error])
    throw std::runtime_error(error.localizedDescription.UTF8String);
  while (task.running)
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
  [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
  [center removeObserver:token];
  check(!activated, "Workbench took desktop focus");
  return task.terminationStatus;
}

int main(int argc, char** argv) {
  @autoreleasepool {
    if (argc != 2) return 2;
    NSString* dir = [NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    try {
      check_mouse_release();
      check_field_resize([[NSView alloc] initWithFrame:NSMakeRect(0,0,1440,900)]);
      check_field_resize([[NNCTestFlippedFieldHost alloc] initWithFrame:NSMakeRect(0,0,1440,900)]);
      check_controls();
      check_sound();
      auto files = NSFileManager.defaultManager;
      check([files createDirectoryAtPath:dir withIntermediateDirectories:NO attributes:nil error:nil],
            "Could not create temporary directory");
      auto file = [&](NSString* name) { return [dir stringByAppendingPathComponent:name]; };
      NSString* exe = @(argv[1]);
      check(run(exe, dir, @[@"--seconds", @"1", @"--csv", @"s1.csv"]) == 2, "Implicit timing opened a window");
      check(run(exe, dir, @[@"--interactive", @"--shot", @"frame.bmp"]) == 2, "Mixed modes accepted");
      check(run(exe, dir, @[@"--shot", @"single.bmp"]) == 0 && [files fileExistsAtPath:file(@"single.bmp")],
            "Standalone screenshot failed");
      check(run(exe, dir, @[@"--script", @"lobby", @"--shots", @"3:example.bmp,4:first.bmp,5:resume.bmp"]) == 0 &&
                [files fileExistsAtPath:file(@"example.bmp")] && [files fileExistsAtPath:file(@"first.bmp")] &&
                [files fileExistsAtPath:file(@"resume.bmp")], "Incomplete first-visit replay");
      check(run(exe, dir, @[@"--check", @"--shot", @"waiting.bmp"]) == 0, "Empty circuit check failed");
      auto unchecked = pixels(SDL_LoadBMP(file(@"single.bmp").fileSystemRepresentation));
      auto checked = pixels(SDL_LoadBMP(file(@"waiting.bmp").fileSystemRepresentation));
      check(checked->w == 2880 && checked->h == 1800 && unchecked->w == checked->w && unchecked->h == checked->h,
            "Wrong dimensions for the empty board");
      // Only inspect the waiting label below the first signal's output.
      const int center = int(checked->w * .77);
      const int top = int((nnc::kHeaderHeight + .48 * (900 - nnc::kHeaderHeight) + 46 * 1.35) * 2);
      bool label_changed = false;
      for (int y = top; y < top + 42; ++y) {
        auto row = static_cast<const Uint8*>(checked->pixels) + y * checked->pitch + (center - 80) * 4;
        auto ref = static_cast<const Uint8*>(unchecked->pixels) + y * unchecked->pitch + (center - 80) * 4;
        label_changed |= std::memcmp(row, ref, 160 * 4) != 0;
      }
      check(label_changed, "Reduced motion hid the waiting label on an unconnected output");
      check(run(exe, dir, @[@"--preset", @"wrong", @"--script", @"fix", @"--state-dir", dir, @"--shots",
                         [NSString stringWithFormat:@"0:%@,4:%@", file(@"wrong.bmp"), file(@"pass.bmp")],
                         @"--crop-png", file(@"crop.png")]) == 0, "Offscreen replay failed");
      for (NSString* name in @[@"campaign.json", @"settings.json"])
        check(![files fileExistsAtPath:file(name)], "Replay wrote session data");
      auto wrong = pixels(SDL_LoadBMP(file(@"wrong.bmp").fileSystemRepresentation));
      auto pass = pixels(SDL_LoadBMP(file(@"pass.bmp").fileSystemRepresentation));
      auto crop = pixels(SDL_LoadPNG(file(@"crop.png").fileSystemRepresentation));
      check(pass->w == 2880 && pass->h == 1800 && wrong->w == pass->w && wrong->h == pass->h,
            "Wrong board dimensions at 2x");
      check(std::memcmp(wrong->pixels, pass->pixels, size_t(pass->pitch) * pass->h) != 0,
            "Failed and repaired frames are identical");
      check(crop->w == 800 && crop->h == 420, "Wrong PNG dimensions at 2x");
      int ink = 0;
      for (int y = 0; y < crop->h; ++y) {
        auto row = static_cast<const Uint8*>(crop->pixels) + y * crop->pitch;
        auto ref = static_cast<const Uint8*>(pass->pixels) + (360 + y) * pass->pitch + 240 * 4;
        check(!std::memcmp(row, ref, crop->w * 4), "Crop differs from its board pixels");
        for (int x = 0; x < crop->w; ++x)
          if (row[x * 4] < 64) ++ink;
      }
      check(ink > 0, "Expected visible wire in crop");
      [files removeItemAtPath:dir error:nil];
      puts("No workbench activation observed. Crop matches all 336000 source pixels.");
      return 0;
    } catch (const std::exception& e) {
      fprintf(stderr, "%s (artifacts %s)\n", e.what(), dir.fileSystemRepresentation);
      return 1;
    }
  }
}
