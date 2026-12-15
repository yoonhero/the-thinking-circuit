// Dedicated physical Mac only. Run from its unlocked GUI login with AC power and a 120 Hz display.
// clang++ -std=c++20 -O2 -fobjc-arc drive_s1.mm -framework AppKit -framework IOKit -o drive_s1
// drive_s1 PROTECTED_MAC_UUID EXPECTED_RUNNER_UUID /absolute/path/to/workbench NEW_OUTPUT_DIRECTORY
// Obtain each Mac's IOPlatformUUID locally. Never use the work Mac as the expected runner.
#import <AppKit/AppKit.h>
#import <CommonCrypto/CommonDigest.h>
#import <IOKit/IOKitLib.h>
#import <IOKit/ps/IOPowerSources.h>
#import <IOKit/ps/IOPSKeys.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <sys/sysctl.h>
#include <thread>

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
static constexpr int repetitions = 30;
static constexpr int input_hz = 120;

static void require(bool ok, const char* why) {
  if (!ok) throw std::runtime_error(why);
}
static NSString* hardwareUUID() {
  io_service_t service =
      IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOPlatformExpertDevice"));
  if (!service) return nil;
  NSString* uuid =
      CFBridgingRelease(IORegistryEntryCreateCFProperty(service, CFSTR("IOPlatformUUID"), nullptr, 0));
  IOObjectRelease(service);
  return uuid.uppercaseString;
}
static NSString* sysString(const char* key) {
  size_t n = 0;
  if (sysctlbyname(key, nullptr, &n, nullptr, 0) || !n) return nil;
  std::string result(n, '\0');
  if (sysctlbyname(key, result.data(), &n, nullptr, 0)) return nil;
  return @(result.c_str());
}
static NSString* powerSource() {
  CFTypeRef info = IOPSCopyPowerSourcesInfo();
  require(info, "Could not read power source");
  NSString* source = [(__bridge NSString*)IOPSGetProvidingPowerSourceType(info) copy];
  CFRelease(info);
  return source;
}
static NSString* fileHash(NSString* path) {
  NSData* bytes = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
  require(bytes && bytes.length <= UINT_MAX, "Cannot hash measurement file");
  unsigned char digest[CC_SHA256_DIGEST_LENGTH];
  CC_SHA256(bytes.bytes, static_cast<CC_LONG>(bytes.length), digest);
  NSMutableString* hex = [NSMutableString string];
  for (auto b : digest) [hex appendFormat:@"%02x", b];
  return hex;
}
static double configuredHz(CGDirectDisplayID display) {
  CGDisplayModeRef mode = CGDisplayCopyDisplayMode(display);
  require(mode, "Cannot read display mode");
  double hz = CGDisplayModeGetRefreshRate(mode);
  CGDisplayModeRelease(mode);
  return hz;
}
// system_profiler reports physical connector type alongside virtual and wireless display links.
static NSString* connector(CGDirectDisplayID display) {
  if (CGDisplayIsBuiltin(display)) return @"built-in";
  NSTask* t = [NSTask new];
  NSPipe* pipe = [NSPipe pipe];
  t.executableURL = [NSURL fileURLWithPath:@"/usr/sbin/system_profiler"];
  t.arguments = @[ @"SPDisplaysDataType", @"-json" ];
  t.standardOutput = pipe;
  require([t launchAndReturnError:nil], "Cannot inspect physical display link");
  NSData* data = [pipe.fileHandleForReading readDataToEndOfFile];
  [t waitUntilExit];
  NSDictionary* hardware = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
  for (NSDictionary* gpu in hardware[@"SPDisplaysDataType"])
    for (NSDictionary* entry in gpu[@"spdisplays_ndrvs"]) {
      if ([entry[@"_spdisplays_displayID"] longLongValue] != display) continue;
      NSString* link = [entry[@"spdisplays_connection_type"] lowercaseString];
      for (NSString* physical in @[ @"displayport", @"hdmi", @"thunderbolt", @"dvi", @"vga", @"usb" ])
        if ([link containsString:physical]) return link;
    }
  throw std::runtime_error("Cannot confirm a wired physical main display");
}
static id attribute(id node, CFStringRef key) {
  if (!node) return nil;
  CFTypeRef result = nullptr;
  AXUIElementCopyAttributeValue((__bridge AXUIElementRef)node, key, &result);
  return CFBridgingRelease(result);
}
static id button(id node, NSString* name) {
  if (!node) return nil;
  if ([attribute(node, kAXRoleAttribute) isEqual:@"AXButton"] &&
      [attribute(node, kAXDescriptionAttribute) isEqual:name])
    return node;
  for (id child in attribute(node, kAXChildrenAttribute)) {
    if (id match = button(child, name)) return match;
  }
  return nil;
}
static CGRect frame(id element) {
  CGPoint pos{};
  CGSize sz{};
  id point = attribute(element, kAXPositionAttribute), size = attribute(element, kAXSizeAttribute);
  require(point && size && AXValueGetValue((__bridge AXValueRef)point, kAXValueTypeCGPoint, &pos) &&
              AXValueGetValue((__bridge AXValueRef)size, kAXValueTypeCGSize, &sz),
          "Cannot read workbench geometry");
  return {pos, sz};
}
static CGPoint middle(id control) {
  auto r = frame(control);
  return {CGRectGetMidX(r), CGRectGetMidY(r)};
}
class Run {
 public:
  NSTask* game = [NSTask new];
  CGEventSourceRef source = CGEventSourceCreate(kCGEventSourceStateHIDSystemState);
  std::ofstream trials;
  bool held = false;
  CGPoint last_position{};
  ~Run() {
    // If focus changes during a drag, finish the press we already posted.
    // Cleanup posts only the matching release; it never retries the press.
    if (held && source) {
      CGEventRef release = CGEventCreateMouseEvent(source, kCGEventLeftMouseUp, last_position,
                                                 kCGMouseButtonLeft);
      if (release) {
        CGEventPost(kCGHIDEventTap, release);
        CFRelease(release);
      }
    }
    if (game.running) {
      [game terminate];
      [game waitUntilExit];
    }
    if (source) CFRelease(source);
  }
  void mouse(CGEventType type, CGPoint p) {
    require(game.running &&
                NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier == game.processIdentifier,
            "Workbench lost focus; stopping input");
    CGEventRef event = CGEventCreateMouseEvent(source, type, p, kCGMouseButtonLeft);
    require(event, "Failed to create mouse event");
    CGEventPost(kCGHIDEventTap, event);
    CFRelease(event);
    last_position = p;
    if (type == kCGEventLeftMouseDown) held = true;
    else if (type == kCGEventLeftMouseUp) held = false;
  }
  void click(CGPoint p) {
    mouse(kCGEventMouseMoved, p);
    mouse(kCGEventLeftMouseDown, p);
    std::this_thread::sleep_for(55ms);
    mouse(kCGEventLeftMouseUp, p);
  }
  static uint64_t ns() { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
  void trial(const char* kind, int id, uint64_t start) {
    trials << kind << ',' << id << ',' << start << ',' << ns() << std::endl;
  }
  // Each trajectory starts and ends at the same preset gate center. Only real OS events drive the game.
  void drag(CGPoint p, int id) {
    mouse(kCGEventMouseMoved, p);
    uint64_t before = ns();
    auto t0 = Clock::now();
    mouse(kCGEventLeftMouseDown, p);
    constexpr int steps = 3 * input_hz;
    for (int i = 1; i <= steps; i++) {
      @autoreleasepool {
        std::this_thread::sleep_until(t0 + 3000000000ns * i / steps);
        double phase = 2 * M_PI * i / steps;
        mouse(kCGEventLeftMouseDragged, {p.x + 64 * std::sin(phase), p.y + 20 * std::sin(2 * phase)});
      }
    }
    std::this_thread::sleep_until(t0 + 3s);
    mouse(kCGEventLeftMouseUp, p);
    trial("drag", id, before);
  }
};
static void measure(NSString* protectedID, NSString* expectedID, NSString* exe, NSString* output) {
  auto own = hardwareUUID();
  auto protectedUUID = [[NSUUID alloc] initWithUUIDString:protectedID],
       expected = [[NSUUID alloc] initWithUUIDString:expectedID];
  require(own && protectedUUID && expected, "Two valid, independently obtained machine UUIDs are required");
  require(![own isEqual:protectedUUID.UUIDString] && [own isEqual:expected.UUIDString],
          "Refused protected workstation or unexpected runner; no GUI launched and no input sent");
  int guest = 0;
  size_t n = sizeof(guest);
  NSString* model = sysString("hw.model");
  require(model && ![model hasPrefix:@"VirtualMac"] &&
              !sysctlbyname("kern.hv_vmm_present", &guest, &n, nullptr, 0) && !guest,
          "Runner must be a physical Mac");
  NSDictionary* session = CFBridgingRelease(CGSessionCopyCurrentDictionary());
  require([session[@"kCGSSessionOnConsoleKey"] boolValue] && [session[@"kCGSessionLoginDoneKey"] boolValue] &&
              ![session[@"CGSSessionScreenIsLocked"] boolValue],
          "Dedicated physical console must be logged in and unlocked");
  auto display = CGMainDisplayID();
  auto link = connector(display);
  double hz = configuredHz(display);
  NSScreen* screen = nil;
  for (NSScreen* s in NSScreen.screens)
    if ([s.deviceDescription[@"NSScreenNumber"] unsignedIntValue] == display) screen = s;
  require(screen && CGDisplayIsActive(display) && !CGDisplayIsInMirrorSet(display) &&
              (std::abs(hz - 120) < 1 || (hz == 0 && screen.maximumFramesPerSecond == 120)),
          "Select 120 Hz on an active unmirrored physical display");
  NSString* power = powerSource();
  require([power isEqual:(__bridge NSString*)CFSTR(kIOPSACPowerValue)], "AC power is required");
  require(AXIsProcessTrusted() && CGPreflightPostEventAccess(),
          "Runner driver needs accessibility and Quartz post-event access");
  require(exe.isAbsolutePath && [exe.lastPathComponent isEqual:@"workbench"] &&
              [NSFileManager.defaultManager isExecutableFileAtPath:exe],
          "Provide the absolute path to the Release workbench");
  require(output.isAbsolutePath && ![NSFileManager.defaultManager fileExistsAtPath:output] &&
              [NSFileManager.defaultManager createDirectoryAtPath:output
                                      withIntermediateDirectories:YES
                                                       attributes:nil
                                                            error:nil],
          "Use a new absolute output directory");
  NSString* hash = fileHash(exe);
  auto file = [&](NSString* name) { return [output stringByAppendingPathComponent:name]; };
  Run r;
  require(r.source, "No Quartz event source");
  r.trials.exceptions(std::ios::badbit | std::ios::failbit);
  r.trials.open(file(@"trials.csv").fileSystemRepresentation);
  r.trials << "kind,id,start_ns,end_ns\n";
  [NSFileManager.defaultManager createFileAtPath:file(@"workbench.log") contents:nil attributes:nil];
  NSFileHandle* log = [NSFileHandle fileHandleForWritingAtPath:file(@"workbench.log")];
  r.game.executableURL = [NSURL fileURLWithPath:exe];
  r.game.arguments =
      @[ @"--interactive", @"--preset", @"wrong", @"--seconds", @"180", @"--csv", file(@"frames.csv") ];
  r.game.standardOutput = log;
  r.game.standardError = log;
  require([r.game launchAndReturnError:nil], "Cannot launch workbench");
  id app = CFBridgingRelease(AXUIElementCreateApplication(r.game.processIdentifier));
  id window = nil, puzzles = nil, first = nil, inspect = nil;
  auto deadline = Clock::now() + 12s;
  while (Clock::now() < deadline && r.game.running) {
    window = attribute(app, kAXMainWindowAttribute);
    puzzles = button(window, @"문제 목록");
    first = button(window, @"사례 1");
    inspect = button(window, @"전체 검사 · Space");
    if (puzzles && first && inspect) break;
    std::this_thread::sleep_for(100ms);
  }
  require(puzzles && first && inspect, "Could not locate the sorting workbench controls");
  CGRect wr = frame(window);
  require(CGRectContainsRect(CGDisplayBounds(display), wr), "Window must fit the physical 120 Hz display");
  CGPoint head = middle(puzzles), inspectAt = middle(inspect), firstAt = middle(first);
  double x = head.x - 47, y = head.y - 43, w = inspectAt.x + 54 - x, h = inspectAt.y + 54 - y;
  constexpr int header = 64;
  CGPoint held{x + .41 * w, y + header + .76 * (h - header)};
  NSDictionary* meta = @{
    @"hardwareModel" : model,
    @"chip" : sysString("machdep.cpu.brand_string") ?: @"",
    @"macOS" : NSProcessInfo.processInfo.operatingSystemVersionString,
    @"displayName" : screen.localizedName,
    @"physicalConnector" : link,
    @"displayModeHz" : @(hz),
    @"displayMaximumHz" : @(screen.maximumFramesPerSecond),
    @"backingScale" : @(screen.backingScaleFactor),
    @"windowContentPt" : @[ @(w), @(h) ],
    @"windowContentPx" : @[ @(llround(w * screen.backingScaleFactor)), @(llround(h * screen.backingScaleFactor)) ],
    @"power" : power,
    @"workbenchSHA256" : hash,
    @"scene" : @"sort2 wrong preset",
    @"dragNode" : @"ReLU(b)",
    @"input" : @"Quartz HID-level pointer",
    @"stimulusHz" : @(input_hz)
  };
  auto writeMetadata = [&](BOOL complete) {
    NSMutableDictionary* record = [meta mutableCopy];
    record[@"completed"] = @(complete);
    if (complete) {
      record[@"framesSHA256"] = fileHash(file(@"frames.csv"));
      record[@"trialsSHA256"] = fileHash(file(@"trials.csv"));
    }
    NSData* data = [NSJSONSerialization dataWithJSONObject:record options:NSJSONWritingPrettyPrinted error:nil];
    require([data writeToFile:file(@"metadata.json") atomically:YES], "Cannot write run metadata");
  };
  writeMetadata(NO);
  std::this_thread::sleep_for(1s);
  for (int i = 1; i <= repetitions; i++) {
    r.drag(held, i);
    std::this_thread::sleep_for(200ms);
  }
  for (int i = 1; i <= repetitions; i++) {
    r.click(firstAt);
    std::this_thread::sleep_for(300ms);
    auto before = Run::ns();
    r.click(inspectAt);
    r.trial("check", i, before);
    std::this_thread::sleep_for(350ms);
  }
  require(r.game.running, "Workbench stopped before completing trials");
  [r.game terminate];
  [r.game waitUntilExit];
  require(r.game.terminationReason == NSTaskTerminationReasonExit && r.game.terminationStatus == 0 &&
              [NSFileManager.defaultManager fileExistsAtPath:file(@"frames.csv")],
          "Workbench did not finish its frame CSV");
  [log closeFile];
  r.trials.close();
  require(CGMainDisplayID() == display && CGDisplayIsActive(display) && !CGDisplayIsInMirrorSet(display) &&
              std::abs(configuredHz(display) - hz) < .01 && [powerSource() isEqual:power],
          "Display or power configuration changed; run is incomplete");
  writeMetadata(YES);
}
int main(int argc, const char** argv) {
  @autoreleasepool {
    if (argc != 5) {
      fprintf(
          stderr,
          "usage: drive_s1 PROTECTED_MAC_UUID EXPECTED_RUNNER_UUID /absolute/workbench /absolute/new-results\n");
      return 2;
    }
    try {
      measure(@(argv[1]), @(argv[2]), @(argv[3]), @(argv[4]));
    } catch (const std::exception& e) {
      fprintf(stderr, "%s\n", e.what());
      return 1;
    }
    puts("Completed 30 drag and 30 check stimuli. Analyze frames.csv with trials.csv to evaluate the latency "
         "targets.");
    return 0;
  }
}
