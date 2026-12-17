// Windowless rendered pixels and editor input; the OS save sheet's result is supplied by the test.
#ifdef _WIN32
#include <SDL3/SDL_main.h>  // UTF-8 argv for --shots paths.
#else
#import <AppKit/AppKit.h>
#endif
#include "paths.hpp"
#include "test_directory.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include "capture.hpp"
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <unistd.h>
using namespace nnc;
namespace fs = std::filesystem;

namespace {
void check(bool ok, const char* reason) {
  if (!ok) throw std::runtime_error(reason);
}

class SaveSheet final : public Platform {
 public:
  explicit SaveSheet(Editor& editor) : editor(editor) {}
  Editor& editor;
  fs::path destination;
  std::string result = "capture-cancelled";
  std::string lastSource;
  int calls = 0;
  void export_png(const std::string& file) override {
    ++calls;
    lastSource = file;
    if (result == "capture-saved") fs::copy_file(native_path(file), destination, fs::copy_options::overwrite_existing);
    editor.action(result, result == "capture-failed" ? "테스트 쓰기 실패" : "");
  }
  void panel(const PanelModel&) override {}
  void field(Box, const std::string&, float) override {}
  void move_field(Box, float) override {}
  void blur_field() override {}
  void dismiss() override {}
  void play(const std::string&, int) override {}
  bool reduce_motion() override { return true; }
  void accessibility(const std::vector<Control>&) override {}
};
using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
Surface load(const fs::path& file) {
  Surface raw(file.extension() == ".bmp" ? SDL_LoadBMP(utf8_path(file).c_str()) : SDL_LoadPNG(utf8_path(file).c_str()),
              SDL_DestroySurface);
  check(bool(raw), "Missing rendered image");
  Surface result(SDL_ConvertSurface(raw.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
  check(bool(result), "Pixel conversion failed");
  return result;
}
int differences(const SDL_Surface* a, const SDL_Surface* b, int x, int y, int width, int height) {
  check(a->w == b->w && a->h == b->h, "Image dimensions differ");
  int count = 0;
  for (int j = y; j < y + height; ++j) {
    auto l = (const Uint8*)a->pixels + j * a->pitch + 4 * x,
         r = (const Uint8*)b->pixels + j * b->pitch + 4 * x;
    for (int i = 0; i < width; ++i)
      if (std::memcmp(l + 4 * i, r + 4 * i, 4)) ++count;
  }
  return count;
}
Box ctl(Editor& e, const char* id) {
  e.setup_controls();
  for (auto& c : e.controls)
    if (c.id == id) return c.box;
  throw std::runtime_error(std::string("Missing control ") + id);
}
void click(Editor& e, const char* id) {
  auto p = ctl(e, id).center();
  e.down(p);
  e.up(p);
}
void context(Editor& e, Pt p) {
  SDL_Event event{};
  event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  event.button.button = SDL_BUTTON_RIGHT;
  event.button.x = p.x;
  event.button.y = p.y;
  event.button.timestamp = SDL_GetTicksNS();

  check(dispatch_input(e, event, SDL_KMOD_NONE), "Right click quit");
}
// Exercise the same target/TTF density transition used by a live window moving between displays.
void backing_scale_test(const fs::path& dir) {
  auto transitioned = std::unique_ptr<Draw>(Draw::offscreen(320, 180, 1));
  auto paint = [&](Draw& d, const char* name) {
    auto file = dir / name;
    check(d.acquire(), "Missing scale target");
    d.transform(0, 0, 1);
    d.text("−12.5", 24, 37, Font::Constant, kInk);
    d.text("한글", 180, 44, Font::Body, kInk);
    d.save_next(utf8_path(file));
    d.present({});
    return load(file);
  };
  paint(*transitioned, "at-1x.bmp");  // Populate the initial 1x glyph cache.
  for (int density : {2, 1}) {
    transitioned->resize_target(320 * density, 180 * density, density);
    auto fresh = std::unique_ptr<Draw>(Draw::offscreen(320, 180, density));
    auto actual = paint(*transitioned, "resized.bmp"), expected = paint(*fresh, "fresh.bmp");
    check(differences(actual.get(), expected.get(), 0, 0, actual->w, actual->h) == 0,
          "Display change kept glyphs rasterized at the old scale");
  }
#ifdef _WIN32
  // A 2x export must not inherit rounding from the window's intermediate pixel grid.
  auto file = dir / u8"배율 검사.png";
  for (float density : {.75f, 1.f, 1.25f, 1.5f, 1.75f, 2.f}) {
    transitioned->resize_target(int(480 * density), int(300 * density), density);
    check(transitioned->acquire(), "Missing fractional-scale target");
    transitioned->capture_board(utf8_path(file), 12, 22, 402, 210);
    transitioned->present({});
    check(transitioned->capture_written(), "Could not export fractional-scale crop");
    auto crop = load(file);
    check(crop->w == 804 && crop->h == 420, "Display scale changed exported PNG dimensions");
  }
#endif
}
void grid_test(const fs::path& dir) {
  Editor e;
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = true;
  e.workspace_writable = e.prefs_writable = false;
  e.capture_file = dir / "grid.png";
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  draw->clear(kBoard);
  e.s.camera = {110, 400 - kHeaderHeight - 170, 1};
  for (float z : {.55f, 1.f, 1.8f}) {
    // Exercise the actual pointer-centered zoom; the world dot (210,170) stays fixed.
    e.zoom({320, 400}, z / e.s.camera.z);
    Pt world = e.world({320, 400});
    check(std::abs(world.x - 210) < .001 && std::abs(world.y - 170) < .001, "Zoom moved the pointer anchor");
    check(draw->acquire(), "No board target");
    e.render(*draw);
    draw->save_next(utf8_path(dir / "grid.bmp"));
    draw->present({});
    auto board = load(dir / "grid.bmp");
    e.action("capture");
    e.crop = Box{290, 370, 60, 60};
    e.action("capture-save");
    check(draw->acquire(), "No capture target");
    e.render(*draw);
    draw->present({});
    auto png = load(e.capture_file);
    check(png->w == 120 && png->h == 120, "Grid crop dimensions");
    for (int y = 0; y < 120; ++y) {
      auto source = (const Uint8*)board->pixels + (740 + y) * board->pitch + 580 * 4;
      auto saved = (const Uint8*)png->pixels + y * png->pitch;
      check(!std::memcmp(source, saved, 120 * 4), "World grid phase differs in the PNG");
    }
    std::string error;
    Editor reopened;
    auto fixture = dir / "camera";
    check(write_session(fixture, e.s, false, error) && read_session(fixture, reopened.s, false, error),
          "Could not restore zoomed grid camera");
    reopened.s.settings.reduced = true;
    check(draw->acquire(), "No restored camera target");
    reopened.render(*draw);
    draw->save_next(utf8_path(dir / "restored-grid.bmp"));
    draw->present({});
    auto restored = load(dir / "restored-grid.bmp");
    check(!differences(board.get(), restored.get(), 580, 740, 120, 120), "Restart changed grid phase");
    auto red = [&](int x, int y) { return ((const Uint8*)png->pixels)[y * png->pitch + 4 * x]; };
    const double paper = std::round(255 * kBoard.r), grid = std::round(255 * kGrid.r);
    double area = 0;
    for (int y = 54; y < 66; ++y)
      for (int x = 54; x < 66; ++x) area += (paper - red(x, y)) / (paper - grid);
    double expected = 3.14159265 * 4 * z * z;
    check(std::abs(area - expected) < expected * .22, "Grid marks have the wrong world-space radius");
    if (z > 1.5f) check(red(63, 60) < 240 && red(63, 63) == paper, "Grid mark is not circular");
    e.action("capture-cancelled");
    e.action("capture-close");
  }
}
void test(const fs::path& dir, const fs::path& evidence) {
  backing_scale_test(dir);
  grid_test(dir);
  Editor e;
  SaveSheet sheet(e);
  e.platform = &sheet;
  e.workspace_writable = e.prefs_writable = false;
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = true;
  e.capture_file = dir / "pending.png";
  e.thumbnail_file = dir / "last.png";
  sheet.destination = dir / "export.png";
  std::unique_ptr<Draw> draw(Draw::offscreen(e.w, e.h, 2));
  draw->clear(kBoard);
  auto frame = [&](const fs::path& shot = {}, Uint64 now = SDL_GetTicksNS()) {
    check(draw->acquire(), "No offscreen render target");
    e.render(*draw, now);
    if (!shot.empty()) draw->save_next(utf8_path(shot));
    draw->present({});
    present_capture(e, *draw);
  };
  {
    e.s.camera = {0, 0, 1};
    auto sub = add_node(e.graph(), Kind::Sub, 480, 280);
    auto relu = add_node(sub.graph, Kind::Relu, 870, 280);
    auto g = relu.graph;
    auto wire = [&](NodeId from, NodeId to, int input = 0) {
      auto edit = connect(g, {from, Side::Out, 0}, {to, Side::In, input});
      check(edit.ok(), "Routed capture fixture");
      g = std::move(edit.graph);
    };
    auto a = io_node(g, "a");
    wire(a, sub.id);
    wire(io_node(g, "b"), sub.id, 1);
    wire(a, io_node(g, "hi"));
    g.edges.back().bends = {{1100, 710, false}};
    wire(sub.id, relu.id);
    g.edges.back().bends = {{620, 540, false}, {720, 540, false}};
    e.apply(g);
    e.selection = {sub.id, relu.id};
    click(e, "capture");
    auto area = *e.crop;
    auto capture = [&](const char* name) {
      click(e, "capture-save");
      frame();
      if (!evidence.empty())
        fs::copy_file(e.capture_file, evidence / name, fs::copy_options::overwrite_existing);
      return load(e.capture_file);
    };
    auto cropped = capture("detour.png");
    Pt turn = e.screen({670, 540});
    check(area.has(turn) && !area.has(e.screen({1100, 710})),
          "Crop missed a selected wire or followed an external wire");
    int x = int(2 * (turn.x - area.x)), y = int(2 * (turn.y - area.y));
    check(x >= 0 && x < cropped->w && y >= 0 && y < cropped->h &&
              ((const Uint8*)cropped->pixels)[y * cropped->pitch + x * 4] < 150,
          "Cropped PNG lost the detour");
    e.action("capture-screen");
    auto visible = capture("visible-positive.png");
    e.action("capture-values");
    auto hidden = capture("hidden-positive.png");
    e.s.sample = 3;
    auto other = capture("hidden-negative.png");
    check(!differences(hidden.get(), other.get(), 0, 0, hidden->w, hidden->h),
          "Hidden values leaked the active ReLU or the incorrect output");
    e.action("capture-values");
    auto negative = capture("visible-negative.png");
    auto gate = anchor(*g.find(relu.id));
    check(differences(visible.get(), negative.get(), int(gate.x * 2 - 100), int(gate.y * 2 - 120), 200, 170) > 0,
          "Restoring values did not restore the ReLU activation");
    e.action("capture-close");
    e.s.start(sort2(), e.w, e.h - kHeaderHeight);
    e.s.settings.reduced = true;
  }
  e.say("변경 내용을 적용했어요 · 선 +2", true);
  frame(evidence.empty() ? fs::path{} : evidence / "applied.bmp");
  auto restore = ctl(e, "restore");
  check(2 * restore.x + restore.w - e.w >= draw->text_width(e.notice, Font::Body) + 22,
        "Revision notice and undo overlap");
  std::string problem = "저장할 수 없어요 · ";
  for (int i = 0; i < 80; ++i) problem += "경로/";
  e.say(problem, true);
  frame();
  auto undo = ctl(e, "restore");
  check(e.notice == problem && undo.x + undo.w <= e.w - 11, "Long notice pushed Undo outside the window");
  e.arm(2, false);
  e.place({410, 380});
  auto node = e.node_id;
  // Preserve selection on success and cancellation. The selected gate defines the initial crop.
  e.selection = {node};
  e.node_id = node;
  click(e, "capture");
  check(e.crop && e.crop->w < e.w && e.crop->has(e.screen(anchor(*e.graph().find(node)))),
        "Selected framing");
  auto initial = *e.crop;
  e.say(problem);
  frame();
  check(e.notice_width <= e.w - 23 && e.notice == problem, "Long capture error was wider than the board");
  e.notice.clear();
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  check(e.crop && e.crop_save, "Default Return closed capture");
  frame();
  e.key(SDLK_TAB, SDL_KMOD_NONE);
  check(e.focus == "capture-close", "Keyboard cannot reach capture close");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  auto gate = *e.graph().find(node);
  auto gateCenter = e.screen(anchor(gate));
  auto originalCamera = e.s.camera;
  e.zoom(gateCenter, 1.8 / originalCamera.z);
  click(e, "capture");
  for (auto side : {Side::In, Side::Out}) {
    auto pin = port(gate, side);
    check(e.crop->has(e.screen({pin.x - 7 * kPrimitiveScale, pin.y})) &&
              e.crop->has(e.screen({pin.x + 7 * kPrimitiveScale, pin.y})),
          "Selected gate's terminal is clipped in the initial zoomed capture");
  }
  if (!evidence.empty()) {
    click(e, "capture-save");
    frame();
    fs::copy_file(e.capture_file, evidence / "selected-relu-180.png", fs::copy_options::overwrite_existing);
  }
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  e.s.camera = originalCamera;
  click(e, "capture");
  context(e, initial.center());
  e.down({5, 95});
  e.up({5, 95});
  check(!e.crop_menu && e.crop && e.crop->x == initial.x && e.crop->w == initial.w, "Outside click leaked");
  context(e, initial.center());
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  check(!e.crop_menu && e.crop && e.focus == "capture-save", "First Escape should restore the save action");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  check(!e.crop && e.selection.contains(node) && e.focus == "capture", "Lost selection/focus on cancel");
  click(e, "capture");
  e.key(SDLK_F10, SDL_KMOD_SHIFT);
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  check(e.crop && e.crop->x == 0 && e.crop->y == kHeaderHeight && e.crop->w == e.w && e.crop->h == e.h - kHeaderHeight,
        "Full board option");
  auto resize = [&](int width, int height) {
    SDL_Event event{};
    event.type = SDL_EVENT_WINDOW_RESIZED;
    event.window.data1 = width;
    event.window.data2 = height;

    dispatch_input(e, event, SDL_KMOD_NONE);
    draw->resize_target(2 * width, 2 * height, 2);
    check(e.crop->w == width && e.crop->h == height - kHeaderHeight, "Full capture failed to track resized board");
  };
  resize(1100, 720);
  resize(1440, 900);
  context(e, {float(e.w - 1), float(e.h - 1)});
  auto last = ctl(e, "capture-values");
  check(last.x + last.w <= e.w && last.y + last.h <= e.h, "Menu out of bounds");
  if (!evidence.empty()) frame(evidence / "capture-options.bmp");
  e.move(last.center());
  e.key(SDLK_DOWN, SDL_KMOD_NONE);
  auto menu_dir = evidence.empty() ? dir : evidence;
  frame(menu_dir / "options-key.bmp");
  auto key_menu = load(menu_dir / "options-key.bmp");
  e.move({400, 300});
  frame(dir / "options-away.bmp");
  auto away = load(dir / "options-away.bmp");
  e.key(SDLK_UP, SDL_KMOD_NONE);
  e.key(SDLK_DOWN, SDL_KMOD_NONE);
  e.move(last.center());
  frame(menu_dir / "options-pointer.bmp");
  auto pointer_menu = load(menu_dir / "options-pointer.bmp");
  const auto grid = ctl(e, "capture-grid");
  auto changed = [&](const auto& shot, Box row) {
    return differences(shot.get(), away.get(), 2 * row.x, 2 * row.y, 2 * row.w, 2 * row.h);
  };
  check(e.focus == "capture-grid" && changed(key_menu, grid) > 1000 && !changed(key_menu, last) &&
            changed(pointer_menu, last) > 1000 && !changed(pointer_menu, grid),
        "Keyboard and pointer highlighted two menu rows at once");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);

  auto save = [&] {
    auto p = ctl(e, "capture-save").center();
    auto calls = sheet.calls;
    e.down(p);
    check(!e.export_busy && !e.crop_save, "Pressed capture button started a save before mouse-up");
    frame();
    check(sheet.calls == calls, "Save panel took the opening mouse-up");
    e.up(p);
    check(e.export_busy, "Save must lock input");
    frame();
    e.up(p);
    check(!e.export_busy && !e.crop_save && sheet.calls == calls + 1, "Save click did not open exactly one sheet");
  };
  auto option = [&](const char* id) {
    context(e, e.crop->center());
    click(e, id);
  };
  auto cancel_press = [&](const char* control, Pt button) {
    auto calls = sheet.calls;
    e.down(button);
    e.move({5, 95});
    e.up({5, 95});
    e.down(button);
    e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
    e.up(button);
    e.down(button);
    SDL_Event lost{};
    lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;

    dispatch_input(e, lost, SDL_KMOD_NONE);
    e.up(button);
    e.down(button);
    capture_resize(e, e.w - 1, e.h);
    e.up(button);
    capture_resize(e, e.w + 1, e.h);
    frame();
    check(!e.export_busy && !e.crop_save && sheet.calls == calls, "Cancelled pointer press opened a sheet");
    check(ctl(e, control).has(button), "Cancelling a pending press dismissed its control");
  };
  cancel_press("capture-save", ctl(e, "capture-save").center());
  // Clicking immediately after cancellation must reopen without requiring a spare click.
  save();
  save();
  auto direct_calls = sheet.calls;
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  check(e.export_busy, "Keyboard activation waited for a pointer release");
  SDL_Event lostToSheet{};
  lostToSheet.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  dispatch_input(e, lostToSheet, SDL_KMOD_NONE);
  frame();
  check(e.crop && e.focus == "capture-save", "Cancelling the save sheet focused Close");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  check(e.export_busy && e.crop, "Enter after cancelling the sheet closed the capture instead of retrying");
  frame();
  e.setup_controls();
  auto accessible_save = std::find_if(e.controls.begin(), e.controls.end(),
                                      [](const Control& c) { return c.id == "capture-save"; });
  check(accessible_save != e.controls.end(), "Save action missing from accessibility controls");
  e.action("accessible", accessible_save->id);
  check(e.export_busy, "Accessibility activation waited for a pointer release");
  frame();
  check(sheet.calls == direct_calls + 3, "Non-pointer activation did not export once per command");
  check(e.crop && !e.thumbnail_until, "Cancelled save claimed success");
  auto full = load(e.capture_file);
  check(full->w == e.w * 2 && full->h == (e.h - kHeaderHeight) * 2, "Wrong 2x output");
  option("capture-grid");
  save();
  auto noGrid = load(e.capture_file);
  check(differences(full.get(), noGrid.get(), 300, 0, 350, 250) > 0, "Grid toggle did not change background");
  option("capture-labels");
  save();
  auto noLabels = load(e.capture_file);
  const auto* input = e.graph().find(io_node(e.graph(), "a"));
  auto q = e.screen(anchor(*input));
  int cx = int(q.x * 2), cy = int((q.y - kHeaderHeight) * 2);
  int label_y = cy - int(std::lround(2 * e.s.camera.z * 37));
  check(differences(noGrid.get(), noLabels.get(), cx - 32, label_y - 18, 64, 36) > 0, "Input name still visible");
  check(differences(noGrid.get(), noLabels.get(), cx - 45, cy - 34, 90, 68) == 0,
        "Label toggle changed signal number");
  option("capture-values");
  save();
  auto noValues = load(e.capture_file);
  check(differences(noLabels.get(), noValues.get(), cx - 45, cy - 34, 90, 68) > 0,
        "Value toggle did not hide input value");
  sheet.result = "capture-failed";
  save();
  check(e.crop && !e.crop_grid && !e.crop_labels && !e.crop_values && !e.thumbnail_until,
        "Write failure lost options");

  // Make a cropped image containing mostly the actual gate; its thumbnail must contain source ink.
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  click(e, "capture");
  if (!evidence.empty()) frame(evidence / "capture-frame.bmp");
  sheet.result = "capture-saved";
  save();
  check(!e.crop && e.selection.contains(node) && e.thumbnail_until && fs::exists(sheet.destination),
        "Save did not finish");
  auto exported = load(sheet.destination);
  fs::copy_file(sheet.destination, dir / "original.png");
  e.s.settings.reduced = false;
  const auto appeared = (e.thumbnail_until - 5000) * 1000000;
  frame(dir / "appearing.bmp", appeared);
  auto start = std::find_if(e.controls.begin(), e.controls.end(),
                            [](const Control& c) { return c.id == "capture-thumbnail"; });
  check(start != e.controls.end(), "Missing first thumbnail frame");
  const Box first = start->box;
  auto preview = load(dir / "appearing.bmp");
  int light = 0;
  for (int y = int(2 * (first.y + 10)); y < int(2 * (first.y + first.h - 10)); ++y) {
    auto row = (const Uint8*)preview->pixels + y * preview->pitch;
    light += row[4 * int((first.x + 3) * 2)] > 230;
  }
  check(light > 72, "An opaque black backing flashed through the entering thumbnail");
  e.s.settings.reduced = true;
  auto thumb = ctl(e, "capture-thumbnail");
  check(first.w < thumb.w && first.y > thumb.y && first.x + first.w == thumb.x + thumb.w,
        "Reduced motion did not place the thumbnail at its final right anchor");
  for (const auto& item : e.controls)
    if (!item.id.starts_with("capture-thumbnail"))
      check(!thumb.overlaps(item.box), "Post-save thumbnail covered a board control");
  frame(dir / "shown.bmp");
  if (!evidence.empty()) {
    fs::copy_file(dir / "shown.bmp", evidence / "capture-thumbnail.bmp",
                  fs::copy_options::overwrite_existing);
    fs::copy_file(sheet.destination, evidence / "saved-crop.png", fs::copy_options::overwrite_existing);
  }
  auto shown = load(dir / "shown.bmp");
  int ink = 0;
  for (int y = int((thumb.y + 18) * 2); y < int((thumb.y + thumb.h - 18) * 2); ++y) {
    auto row = (const Uint8*)shown->pixels + y * shown->pitch;
    for (int x = int((thumb.x + 20) * 2); x < int((thumb.x + thumb.w - 20) * 2); ++x)
      if (row[4 * x] < 70) ++ink;
  }
  check(ink > 100, "Thumbnail did not contain captured gate pixels");
  // Another cancelled capture writes new staging bytes; the still-live thumbnail must export its original
  // PNG.
  click(e, "capture");
  option("capture-screen");
  sheet.result = "capture-cancelled";
  save();
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  sheet.result = "capture-saved";
  sheet.destination = dir / "again.png";
  auto replay_button = ctl(e, "capture-thumbnail").center();
  cancel_press("capture-thumbnail", replay_button);
  auto calls_before_thumbnail = sheet.calls;
  e.down(replay_button);
  frame();
  check(sheet.calls == calls_before_thumbnail && e.thumbnail_until, "Thumbnail opened on mouse-down");
  e.up(replay_button);
  e.up(replay_button);
  check(sheet.calls == calls_before_thumbnail + 1, "Thumbnail click opened an incorrect number of sheets");
  check(!e.thumbnail_until && sheet.lastSource == utf8_path(e.thumbnail_file) && e.focus == "capture",
        "Re-save used staging file or left focus on the removed thumbnail");
  auto again = load(sheet.destination);
  check(differences(exported.get(), again.get(), 0, 0, again->w, again->h) == 0, "Re-save changed pixels");
  click(e, "capture");
  save();
  click(e, "capture-thumbnail-close");
  check(!e.thumbnail_until, "Close did not dismiss thumbnail");
  click(e, "capture");
  save();
  int before_expiry = sheet.calls;
  auto expiring = ctl(e, "capture-thumbnail").center();
  e.down(expiring);
  e.thumbnail_until = SDL_GetTicks();
  e.up(expiring);
  check(sheet.calls == before_expiry, "Expired thumbnail opened a sheet on release");
  e.setup_controls();
  check(
      std::none_of(e.controls.begin(), e.controls.end(), [](auto& c) { return c.id == "capture-thumbnail"; }),
      "Expired thumbnail still receives input");

  click(e, "capture");
  auto before = e.capture_file;
  e.capture_file = dir / "missing" / "bad.png";
  int calls = sheet.calls;
  click(e, "capture-save");
  frame();
  check(!e.export_busy && e.crop && !draw->capture_written() && calls == sheet.calls,
        "Broken staging path reached export");
  e.capture_file = before;
  save();
  check(!e.crop && calls + 1 == sheet.calls && e.notice.empty(),
        "Failed PNG retry or stale failure message on success");
  auto inspected = e.inspection_count;
  click(e, "check");
  check(sheet.calls == calls + 1 && e.inspection_count == inspected + 1,
        "Clicking Check after saving re-opened the save sheet");
  e.arm(1, false);
  e.setup_controls();
  check(std::none_of(e.controls.begin(), e.controls.end(), [](const auto& c) {
          return c.id.starts_with("capture-thumbnail");
        }), "Thumbnail steals placement clicks");
  e.cancel();
  capture_resize(e, 1100, 720);
  draw->resize_target(2 * e.w, 2 * e.h, 2);
  for (const auto& puzzle : {neuron(), sort2(), sort3()}) {
    e.s.start(puzzle, e.w, e.h - kHeaderHeight);
    e.s.drawer = true;
    auto box = ctl(e, "capture-thumbnail");
    if (puzzle.id == "2-3" && !evidence.empty()) frame(evidence / "three-outputs.bmp");
    check(box.y >= kHeaderHeight + 6 && !box.overlaps(e.dock_box()), "Thumbnail outside board or on dock");
    for (const auto& n : e.graph().nodes) {
      if (n.kind != Kind::Output) continue;
      auto p = e.screen(anchor(n));
      check(!box.overlaps({p.x - 54, p.y - 61, 108, 122}), "Thumbnail covered an output label or value");
    }
  }
  check(!SDL_WasInit(SDL_INIT_VIDEO), "Capture test initialized SDL video");
#ifndef _WIN32
  check(!NSRunningApplication.currentApplication.active && !NSApp.windows.count,
        "Capture test activated desktop");
#endif
}
}  // namespace
int main(int argc, char** argv) {
#ifndef _WIN32
  @autoreleasepool
#endif
  {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--shots")) return 2;
    auto path = test_directory();
    try {
      if (!SDL_Init(SDL_INIT_EVENTS) || !TTF_Init()) throw std::runtime_error(SDL_GetError());
      fs::path evidence = argc == 3 ? native_path(argv[2]) : fs::path{};
      if (!evidence.empty()) fs::create_directories(evidence);
      test(path, evidence);
      TTF_Quit();
      SDL_Quit();
      fs::remove_all(path);
      puts("Capture: context, options, cropped pixels, failure, cancellation, thumbnail and re-export "
           "passed.");
      return 0;
    } catch (const std::exception& e) {
      fprintf(stderr, "%s (fixture %s)\n", e.what(), utf8_path(path).c_str());
      return 1;
    }
  }
}
