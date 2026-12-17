// Native workbench. Acquire the drawable before sampling input for this frame.
#include <SDL3/SDL_main.h>
#include "paths.hpp"
#ifdef _WIN32
#include "windows/display.hpp"
#endif
#include <SDL3_ttf/SDL_ttf.h>
#include "editor.hpp"
#include "capture.hpp"
#include "replay.hpp"
#include "timing.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <unistd.h>
#include <sstream>
#include <stdexcept>

namespace nnc {
void setup_preset(Editor& a, const std::string& name) {
  if (name.empty() || name == "empty")
    return;
  auto g = a.s.history.now();
  auto put = [&](Kind k, double x, double y) {
    auto p = a.world({float(x * a.w), float(kHeaderHeight + y * (a.h - kHeaderHeight))});
    auto e = add_node(g, k, p.x, p.y);
    g = std::move(e.graph);
    return e.id;
  };
  auto wire = [&](NodeId from, NodeId to, int i) {
    g = connect(g, {from, Side::Out, 0}, {to, Side::In, i}).graph;
  };
  NodeId A = io_node(g, "a"), B = io_node(g, "b"), lo = io_node(g, "lo"), hi = io_node(g, "hi");
  auto sub = put(Kind::Sub, .24, .43), relu = put(Kind::Relu, .43, .43), add = put(Kind::Add, .73, .68),
       small = put(Kind::Sub, .72, .25);
  wire(A, sub, 0);
  wire(B, sub, 1);
  wire(sub, relu, 0);
  wire(relu, add, 1);
  wire(add, hi, 0);
  wire(A, small, 0);
  wire(relu, small, 1);
  wire(small, lo, 0);
  if (name == "right")
    wire(B, add, 0);
  else {
    auto rb = put(Kind::Relu, .41, .76);
    wire(B, rb, 0);
    wire(rb, add, 0);
  }
  a.s.history = History(g);
}
}  // namespace nnc
using namespace nnc;
int main(int argc, char** argv) try {
  std::string preset, shot, csv, script, shots_arg, dir;
  int sample = -1;
  double seconds = 0;
  bool check = false, headless = false, interactive = false;
  std::string crop_png;
  for (int i = 1; i < argc; ++i) {
    std::string k = argv[i];
    auto arg = [&]() {
      if (i + 1 >= argc || !argv[i + 1][0])
        throw std::runtime_error("missing " + k);
      return std::string(argv[++i]);
    };
    if (k == "--headless")
      headless = true;
    else if (k == "--interactive")
      interactive = true;
    else if (k == "--crop-png")
      crop_png = arg();
    else if (k == "--preset")
      preset = arg();
    else if (k == "--case")
      sample = std::stoi(arg()) - 1;
    else if (k == "--check")
      check = true;
    else if (k == "--shot")
      shot = arg();
    else if (k == "--shots")
      shots_arg = arg();
    else if (k == "--csv")
      csv = arg();
    else if (k == "--seconds")
      seconds = std::stod(arg());
    else if (k == "--script")
      script = arg();
    else if (k == "--state-dir")
      dir = arg();
    else {
      fprintf(stderr, "Unknown option %s\n", k.c_str());
      return 2;
    }
  }
  if ((!script.empty() && script != "fix" && script != "keyboard" && script != "trace" && script != "lobby") ||
      (script == "lobby" && (!preset.empty() || check || sample != -1 || !crop_png.empty())) ||
      (!preset.empty() && preset != "empty" && preset != "right" && preset != "wrong"))
    return 2;
  if (interactive && (headless || !script.empty() || !shot.empty() || !shots_arg.empty() || !crop_png.empty())) {
    fprintf(stderr, "Automated replay and snapshots run offscreen.\n");
    return 2;
  }
  // A normal launch opens the game. A command with test arguments is windowless by default.
  if (argc > 1 && !interactive) {
    if (!csv.empty() || seconds != 0) {
      fprintf(stderr, "Display timing requires --interactive and a dedicated display.\n");
      return 2;
    }
    const char last_step = script == "lobby" ? '5' : '4';
    std::map<int, std::string> shots;
    std::stringstream ss(shots_arg);
    std::string item;
    while (std::getline(ss, item, ',')) {
      if (script.empty() || item.size() < 3 || item[0] < '0' || item[0] > last_step || item[1] != ':' ||
          !shots.emplace(item[0] - '0', item.substr(2)).second) {
        fprintf(stderr, "--shots expects distinct replay steps 0..%c and output paths.\n", last_step);
        return 2;
      }
    }
    try {
      return replay(preset, dir, sample, check, script, shot, shots, crop_png);
    } catch (const std::exception& e) {
      fprintf(stderr, "Offscreen run failed: %s\n", e.what());
      return 1;
    }
  }
#ifdef TTC_DEMO
  constexpr auto name = "The Thinking Circuit Demo";
  constexpr auto org = "The Thinking Circuit";
  constexpr auto profile = "Demo";
#else
  constexpr auto name = "The Thinking Circuit";
  constexpr auto org = "NN Complete";
  constexpr auto profile = "Workbench";
#endif
  SDL_SetAppMetadata(name, nullptr, nullptr);
#ifdef _WIN32
  configure_windows_input();
#endif
  if (!SDL_Init(SDL_INIT_VIDEO) || !TTF_Init())
    throw std::runtime_error(SDL_GetError());
  SDL_Rect usable{};
  SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable);
  Editor a;
#ifdef _WIN32
  const float system_scale = std::max(1.f, SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay()));
  a.w = std::min(std::max(800, usable.w - 24), int(1440 * system_scale));
  a.h = std::min(std::max(520, usable.h - 48), int(900 * system_scale));
#else
  a.w = std::clamp(usable.w, 1100, 1440);
  a.h = std::clamp(usable.h - 40, 720, 900);
#endif
  a.win = SDL_CreateWindow(name, a.w, a.h,
#ifdef __APPLE__
                           SDL_WINDOW_METAL |
#endif
                           SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE);
  if (!a.win) throw std::runtime_error(SDL_GetError());
#ifdef _WIN32
  SDL_SetWindowMinimumSize(a.win, 800, 520);
  if (auto* base = SDL_GetBasePath()) {
    if (auto* icon = SDL_LoadPNG((std::string(base) + "art/icon.png").c_str())) {
      SDL_SetWindowIcon(a.win, icon);
      SDL_DestroySurface(icon);
    }
  }
  SDL_GetWindowSize(a.win, &a.w, &a.h);
  float density = display_scale(a.win, a.w, a.h);
  a.w = std::lround(a.w / density);
  a.h = std::lround(a.h / density);
#else
  SDL_SetWindowMinimumSize(a.win, 1100, 720);
  SDL_GetWindowSize(a.win, &a.w, &a.h);
#endif
  SDL_RaiseWindow(a.win);
  std::unique_ptr<Draw> draw(Draw::create(a.win, 2));
  draw->clear(kBoard);
  std::unique_ptr<Platform> platform(Platform::create(a.win, [&](auto k, auto v) { a.action(k, v); }));
  a.platform = platform.get();
  a.s.settings.reduced = platform->reduce_motion();
  a.s.start(preset.empty() ? campaign().front() : sort2(), a.w, a.h - kHeaderHeight);
  if (!dir.empty())
    a.directory = native_path(dir);
  else if (preset.empty() && csv.empty()) {
    char* pref = SDL_GetPrefPath(org, profile);
    if (pref) {
      a.directory = native_path(pref);
      SDL_free(pref);
    }
  }
  if (preset.empty() && (csv.empty() || !a.directory.empty())) {
    auto problem = a.open_profile();
    if (!problem.empty()) {
      if (!a.directory.empty()) problem += a.s.text("\n\nSave folder\n", "\n\n저장 폴더\n") + utf8_path(a.directory);
      SDL_ShowSimpleMessageBox(a.workspace_writable ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_ERROR,
                               name, problem.c_str(), a.win);
      if (!a.workspace_writable) return 1;
    }
  } else if (!preset.empty()) {
    std::string err;
    a.prefs_writable = read_session(a.directory, a.s, true, err);
    setup_preset(a, preset);
  }
  platform->set_language(a.s.settings.language);
  a.capture_file =
      std::filesystem::temp_directory_path() / ("thinking-circuit-" + std::to_string(getpid()) + ".png");
  a.thumbnail_file = a.capture_file;
  a.thumbnail_file += ".last.png";
  if (preset.empty() && csv.empty() && seconds == 0 && sample < 0 && !check)
    a.open_intro(Intro::Lobby);
  else {
    a.has_session = true;
    if (sample >= 0) a.sample(sample);
    if (check) a.inspect();
  }
  auto recording = csv.empty() ? nullptr : std::make_shared<PresentationLog>();
  TimingInputs timing;
  Uint64 start = SDL_GetTicksNS();
  bool quit = false;
  std::vector<Control> accessible;
  auto* hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
  while (!quit) {
    bool drawable = draw->acquire();
    SDL_Event e;
    bool backing_changed = false;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_EVENT_WINDOW_MOVED || e.type == SDL_EVENT_WINDOW_RESIZED)
        accessible.clear();  // AppKit exposes button frames in screen coordinates.
      backing_changed |= e.type == SDL_EVENT_WINDOW_RESIZED || e.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
                         e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED;
#ifdef _WIN32
      if (e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
        e.type = SDL_EVENT_WINDOW_RESIZED;
        SDL_GetWindowSize(a.win, &e.window.data1, &e.window.data2);
      }
      if (e.type == SDL_EVENT_WINDOW_RESIZED && e.window.data1 > 0 && e.window.data2 > 0)
        density = display_scale(a.win, e.window.data1, e.window.data2);
      logical_input(e, density);
#endif
      if (platform->handle(e, *draw)) continue;
      const auto mods = SDL_GetModState();
      if (!(recording ? timing.dispatch(a, e, mods) : dispatch_input(a, e, mods)))
        quit = true;
    }
    if (seconds > 0 && (SDL_GetTicksNS() - start) / 1e9 >= seconds)
      quit = true;
    if (quit && a.editing) a.action("constant-cancel");
    if (quit && a.has_session && !a.directory.empty() && !a.save() && seconds == 0 && csv.empty()) {
      const SDL_MessageBoxButtonData buttons[] = {
          {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, a.s.text("Return to Game", "게임으로 돌아가기")},
          {0, 1, a.s.text("Quit Without Saving", "저장하지 않고 종료")}};
      const SDL_MessageBoxData prompt = {
          SDL_MESSAGEBOX_WARNING, a.win, name,
          a.s.text("Couldn't save the latest changes.\nCheck permissions and free space before quitting.", "최근 변경 사항을 저장하지 못했어요.\n폴더 권한과 디스크 여유 공간을 확인한 뒤 다시 종료해 주세요."),
          2, buttons, nullptr};
      int choice = 0;
      quit = SDL_ShowMessageBox(&prompt, &choice) && choice == 1;
    }
    if (!drawable) {
      SDL_Delay(1);
      continue;
    }
    Uint64 begin = SDL_GetTicksNS();
    // This drawable was acquired before this frame's resize events. Export using the next matching target.
    const bool defer_crop = backing_changed && a.crop_save;
    if (defer_crop) a.crop_save=false;
    a.render(*draw);
    if (hand) {
      if (a.page==Page::None && a.pointing_at_intro()) {
        if (SDL_GetCursor() != hand) SDL_SetCursor(hand);
      } else if (SDL_GetCursor() == hand) SDL_SetCursor(SDL_GetDefaultCursor());
    }
    if (defer_crop) a.crop_save=true;
    platform->edit_commands(!a.intro && a.page==Page::None && a.s.folded.empty() && !a.editing && !a.searching && !a.crop && !a.armed &&
                            !a.draft && !a.paste && !a.export_busy && a.gesture==Gesture::None,
                            !a.selection.empty(),a.s.history.can_undo(),a.s.history.can_redo());
    if (a.searching) platform->search_field(a.library_search_box(), a.library_query, false);
    std::function<void(Uint64)> callback;
    if (recording) {
      auto slot = recording->submit(timing.submitted(a, begin, SDL_GetWindowFlags(a.win)));
      callback = [recording, slot](Uint64 ns) { recording->complete(slot, ns); };
    }
    if (a.page == Page::None && !a.editing && accessible != a.controls) {
      accessible = a.controls;
      platform->accessibility(accessible);
    }
    platform->overlay(*draw, a.w, a.h, a.keyboard_focus ? a.focus : "");
    draw->present(callback);
    present_capture(a, *draw);
  }
  bool recorded = true;
  if (recording) {
    recorded = recording->drain(std::chrono::seconds(2));
    if (!recorded) SDL_Log("Timed out waiting for Metal presentation callbacks; missing timestamps remain zero");
    std::ofstream f(native_path(csv));
    recording->write(f);
    f.close();
    if (!f) {
      SDL_Log("CSV write failed");
      recorded = false;
    }
  }
  std::error_code ec;
  std::filesystem::remove(a.capture_file, ec);
  std::filesystem::remove(a.thumbnail_file, ec);
  if (hand) SDL_DestroyCursor(hand);
  platform.reset();
  draw.reset();
  SDL_DestroyWindow(a.win);
  TTF_Quit();
  SDL_Quit();
  return recorded ? 0 : 1;
} catch (const std::exception& e) {
  fprintf(stderr, "Workbench: %s\n", e.what());
  if (argc == 1)
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING),
                             "Couldn't start the game. Try opening it again. If the problem persists, reinstall the app.", nullptr);
  return 1;
}
