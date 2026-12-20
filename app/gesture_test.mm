// Local SDL pointer events and Metal snapshots. This executable never creates a window.
#import <AppKit/AppKit.h>
#include <SDL3_ttf/SDL_ttf.h>
#include "editor.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unistd.h>

using namespace nnc;
namespace fs = std::filesystem;
namespace {
void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}
void pointer(Editor& e, SDL_EventType kind, Pt p, SDL_Keymod mods = SDL_KMOD_NONE, int clicks = 1) {
  SDL_Event event{};
  event.type = kind;
  event.common.timestamp = SDL_GetTicksNS();
  if (kind == SDL_EVENT_MOUSE_MOTION) {
    event.motion.x = p.x;
    event.motion.y = p.y;
  } else {
    event.button.button = SDL_BUTTON_LEFT;
    event.button.clicks = clicks;
    event.button.x = p.x;
    event.button.y = p.y;
  }

  check(dispatch_input(e, event, mods), "Pointer event unexpectedly quit");
}
void click(Editor& e, Pt p, SDL_Keymod mod = SDL_KMOD_NONE, int clicks = 1) {
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, p, mod, clicks);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, p, mod, clicks);
}
void drag(Editor& e, Pt from, Pt to, SDL_Keymod mod = SDL_KMOD_NONE) {
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, from, mod);
  pointer(e, SDL_EVENT_MOUSE_MOTION, to, mod);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, to, mod);
}
Editor board() {
  Editor e;
  e.workspace_writable = e.prefs_writable = false;
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.s.camera = {0, 0, 1};
  e.s.settings.grid = false;
  return e;
}
NodeId part(Graph& g, Kind kind, int x, int y) {
  auto edit = add_node(g, kind, x, y);
  check(edit.ok(), "Fixture gate");
  g = std::move(edit.graph);
  return edit.id;
}
void inspection_during_edit() {
  auto e = board();
  Graph g = e.graph();
  auto a = part(g, Kind::Sub, 360, 300), b = part(g, Kind::Add, 690, 300);
  auto connected = connect(g, {a, Side::Out, 0}, {b, Side::In, 0});
  check(connected.ok(), "Inspection fixture wire");
  g = std::move(connected.graph);
  g.edges.back().bends = {{540, 240, false}};
  e.s.history = History(g);
  auto key = [&](SDL_Keycode code) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.timestamp = SDL_GetTicksNS();
    event.key.key = code;
    check(dispatch_input(e, event, SDL_KMOD_NONE), "Key event unexpectedly quit");
  };
  auto deny_check = [&] {
    const auto before = e.graph();
    const auto gesture = e.gesture;
    const auto node = e.node_id;
    const auto edge = e.edge_id;
    const auto selected = e.selection;
    const auto checks = e.inspection_count;
    key(SDLK_SPACE);
    e.key(SDLK_A, SDL_KMOD_GUI);
    e.key(SDLK_G, SDL_KMOD_GUI);
    e.action("check");
    check(e.page == Page::None && e.inspection_count == checks && !e.s.verdict && e.graph() == before &&
              e.gesture == gesture && e.node_id == node && e.edge_id == edge && e.selection == selected,
          "Inspection interrupted an unfinished edit");
  };
  const auto body = e.screen(anchor(*g.find(a)));
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, body);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {body.x + 30, body.y + 20});
  check(e.gesture == Gesture::Move && e.preview.has_value(), "Node drag fixture");
  deny_check();
  pointer(e, SDL_EVENT_MOUSE_MOTION, {body.x + 60, body.y + 40});
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {body.x + 60, body.y + 40});
  check(e.graph().find(a)->x == g.find(a)->x + 60 && e.graph().find(a)->y == g.find(a)->y + 40,
        "Node drag did not continue after inspection key");
  e.undo();
  check(e.graph() == g, "Node drag lost its single undo");

  auto span = e.screen(path(g, g.edges.front()).at(.25f));
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, span);
  check(e.gesture == Gesture::WireShape, "Wire span fixture");
  deny_check();
  pointer(e, SDL_EVENT_MOUSE_MOTION, {span.x, span.y + 22});
  key(SDLK_ESCAPE);
  check(!e.preview && e.graph() == g && e.s.history.can_redo(), "Wire cancellation disturbed redo");

  const auto bend = e.screen({540, 240});
  click(e, bend);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, bend);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {bend.x + 20, bend.y + 10});
  check(e.gesture == Gesture::Bend && e.preview.has_value(), "Bend drag fixture");
  deny_check();
  pointer(e, SDL_EVENT_MOUSE_MOTION, {bend.x + 40, bend.y + 20});
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {bend.x + 40, bend.y + 20});
  check(e.graph().edges.back().bends.front().x == 580 && e.graph().edges.back().bends.front().y == 260,
        "Bend drag did not continue after inspection key");
  e.undo();
  check(e.graph() == g, "Bend drag lost its single undo");

  // Keyboard placement and wiring keep ownership until Enter or Esc.
  e.arm(0, false);
  deny_check();
  key(SDLK_ESCAPE);
  check(!e.armed && e.graph() == g, "Inspection key broke placement cancellation");
  e.arm(0, false);
  deny_check();
  e.mouse = {950, 350};
  key(SDLK_RETURN);
  check(!e.armed && e.graph().operation_count() == g.operation_count() + 1,
        "Inspection key broke placement confirmation");
  e.undo();
  check(e.graph() == g, "Placement lost its single undo");

  e.focus_board();
  e.board_node = a;
  e.board_slot = input_count(*g.find(a));
  key(SDLK_RETURN);
  check(e.draft.has_value() && e.gesture == Gesture::None, "Keyboard wire fixture");
  deny_check();
  key(SDLK_ESCAPE);
  check(!e.draft && e.graph() == g, "Inspection key broke wire cancellation");
  e.board_node = a;
  e.board_slot = input_count(*g.find(a));
  key(SDLK_RETURN);
  deny_check();
  e.board_node = b;
  e.board_slot = 1;
  key(SDLK_RETURN);
  check(!e.draft && e.graph().edges.size() == g.edges.size() + 1,
        "Inspection key broke wire confirmation");
  e.undo();
  check(e.graph() == g, "Wire lost its single undo");
  key(SDLK_SPACE);
  check(e.inspection_count == 1 && e.s.verdict.has_value(), "Inspection stayed blocked after editing");
}
bool landed_together(const Editor& e, const std::set<NodeId>& group) {
  if (group.empty() || group.size() != e.piece_motion.size()) return false;
  auto start = e.piece_motion.begin()->second.start;
  for (auto id : group) {
    const auto it = e.piece_motion.find(id);
    if (it == e.piece_motion.end() || it->second.start != start || it->second.phase != PieceMotion::Land)
      return false;
  }
  return true;
}
void wire_and_group() {
  auto e = board();
  Graph g = e.graph();
  auto a = part(g, Kind::Sub, 360, 300), b = part(g, Kind::Add, 690, 300);
  auto c = part(g, Kind::Sub, 1020, 300);
  e.s.history = History(g);
  auto point = [&](NodeId id, Side side) { return e.screen(port(*e.graph().find(id), side)); };
  auto wire = [&](NodeId from, NodeId to, Pt waypoint, SDL_Keymod mod) {
    click(e, point(from, Side::Out));
    click(e, e.screen(waypoint), mod);
    click(e, point(to, Side::In));
    auto* line = e.graph().edge_into({to, Side::In, 0});
    check(!e.draft && line && line->from.node == from && line->bends.size() == 1 &&
              line->bends.front().axis == bool(mod & SDL_KMOD_SHIFT),
          "Free/Shift waypoint failed");
  };
  wire(a, b, {525, 245}, SDL_KMOD_SHIFT);
  wire(b, c, {870, 370}, SDL_KMOD_NONE);
  e.inspect();
  auto original = point(b, Side::In);
  auto alternate = e.screen(port(*e.graph().find(b), Side::In, 1));
  const EdgeId checked_wire = e.graph().edge_into({b, Side::In, 0})->id;
  drag(e, original, alternate);
  check(!e.s.current(), "Moving a wire endpoint did not invalidate inspection");
  drag(e, alternate, original);
  auto restored = e.graph().edge_into({b, Side::In, 0});
  check(restored && restored->id == checked_wire && e.s.current() && e.inspection_count == 1,
        "Restoring the inspected endpoint did not restore the original result");
  e.undo();
  e.undo();
  auto base = e.graph();
  auto segments = path(base, base.edges.back()).segments;
  auto length = [](const Segment& s) { return std::hypot(s.b.x - s.a.x, s.b.y - s.a.y); };
  auto external = *std::max_element(segments.begin(), segments.end(),
                                    [&](auto& l, auto& r) { return length(l) < length(r); });
  Pt mid = e.screen({(external.a.x + external.b.x) / 2, (external.a.y + external.b.y) / 2});
  click(e, mid, SDL_KMOD_NONE, 2);
  check(e.graph().edges.back().bends.size() == 2 && wire_cost(e.graph()) == wire_cost(base),
        "Double click changed wire cost or failed to add exactly one point");
  drag(e, mid, {mid.x - 30, mid.y + 10}, SDL_KMOD_SHIFT);
  auto new_point = e.graph().edges.back().bends.at(e.bend);
  check(new_point.x == std::round(e.world(mid).x - 30) && new_point.y == std::round(e.world(mid).y),
        "Shift dragging a waypoint did not constrain the minor axis");
  click(e, e.screen({float(new_point.x), float(new_point.y)}), SDL_KMOD_ALT);
  check(e.graph().edges == base.edges, "Alt-click on point deleted its wire");
  click(e, mid, SDL_KMOD_ALT);
  check(e.graph().edges.size() == 1, "Alt-click on segment did not delete only the wire");
  e.undo();
  check(e.graph() == base, "Undo did not restore wire and bends");

  auto from = e.screen({230, 180}), to = e.screen({780, 405});
  drag(e, from, to, SDL_KMOD_SHIFT);
  check(e.selection == std::set<NodeId>{a, b}, "Marquee selected unexpected gates");
  auto src = e.screen(anchor(*e.graph().find(a)));
  auto move_group = [&] {
    pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, src);
    pointer(e, SDL_EVENT_MOUSE_MOTION, {src.x + 80, src.y + 40});
    const auto& inner = e.graph().edges.front().bends.front();
    check(e.graph().find(a)->x == 440 && e.graph().find(b)->x == 770 && e.graph().find(c)->x == 1020 &&
              inner.x == 605 && inner.y == 285 && e.graph().edges.back().bends == base.edges.back().bends,
          "Moved external bend, left internal bend, or separated group");
  };
  move_group();
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  check(e.graph() == base, "Cancelled group move changed graph");
  move_group();
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {src.x + 80, src.y + 40});
  check(e.graph().edges.front().bends.front().x == 605, "Group move not committed");
  e.undo();
  check(e.graph() == base, "Group move was not a single undo");
  e.selection = {a, b};
  e.node_id = a;
  drag(e, src, {src.x + 37, src.y - 13});
  const auto shifted = e.graph();
  check(shifted.find(a)->x == base.find(a)->x + 37 && shifted.find(b)->y == base.find(b)->y - 13 &&
            shifted.edges.front().bends.front().x == base.edges.front().bends.front().x + 37 &&
            shifted.edges.back().bends == base.edges.back().bends && landed_together(e, e.selection),
        "Group snapped, moved an external bend, or only one gate settled");
  auto moved = e.selection;
  e.undo();
  check(e.graph() == base && landed_together(e, moved), "Undo did not settle the whole group");
  e.undo(true);
  check(e.graph() == shifted && landed_together(e, moved), "Redo lost the group or the exact translation");
}
void release_and_snap() {
  auto e = board();
  Graph g = e.graph();
  auto a = part(g, Kind::Sub, 360, 300), b = part(g, Kind::Add, 690, 300);
  e.s.history = History(g);
  auto pin = [&](NodeId id, Side side) { return e.screen(port(*e.graph().find(id), side)); };
  Pt input = pin(b, Side::In);
  click(e, pin(a, Side::Out));
  click(e, {input.x - 20, input.y});
  const auto* line = e.graph().edge_into({b, Side::In, 0});
  check(!e.draft && line && line->from.node == a && line->bends.empty(),
        "Click at the previewed snap point added a waypoint instead of connecting");
  e.undo();
  const auto grab = pin(a, Side::Out);
  click(e, grab);
  click(e, pin(b, Side::Out));
  check(e.draft && e.draft->bends.empty() && e.graph() == g, "A same-side pin hid a waypoint");
  click(e, grab);
  check(!e.draft && e.graph() == g && e.s.history.can_redo(), "Returning the lead altered history");
  click(e, input);
  click(e, input);
  check(!e.draft && e.graph() == g, "Returning a square-first lead left a draft");

  const auto from = e.screen(anchor(*g.find(a)));
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, from);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {from.x + 20, from.y});
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {from.x + 60, from.y});
  check(e.graph().find(a)->x == g.find(a)->x + 60, "Node drop ignored mouse-up position");
  e.undo();
  check(e.graph() == g && !e.s.history.can_undo(), "Node drop added extra history");

  auto camera = e.s.camera;
  Pt grabbed{from.x + 10, from.y}, cursor{from.x + 110, from.y + 40};
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, grabbed);
  pointer(e, SDL_EVENT_MOUSE_MOTION, cursor);
  auto anchored = [&] {
    auto pos = anchor(*e.graph().find(a));
    auto held = e.screen({pos.x + 10, pos.y});
    return std::hypot(held.x - cursor.x, held.y - cursor.y) < .01;
  };
  e.wheel(cursor, 0, 6, SDL_KMOD_GUI);
  cursor.x += 2;
  pointer(e, SDL_EVENT_MOUSE_MOTION, cursor);
  check(anchored(), "Zoom changed the grabbed point on the first motion");
  e.wheel(cursor, 1, -2, SDL_KMOD_NONE);
  check(anchored(), "Scrolling pulled the gate out of the player's hand");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, cursor);
  check(anchored(), "Zoomed drop lost the original grab offset");
  e.undo();
  e.s.camera = camera;
  check(e.graph() == g && !e.s.history.can_undo(), "Camera changes split the drag into multiple edits");

  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, pin(a, Side::Out));
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, input);
  check(!e.draft && e.graph().edge_into({b, Side::In, 0}),
        "A port-to-port drag without an intermediate motion was treated as a click");
}
void mac_pan() {
  auto e = board();
  Pt start{510, 250}, end{548, 225};
  auto wheel = [&](float x, float y, SDL_MouseWheelDirection direction) {
    SDL_Event ev{};
    ev.type = SDL_EVENT_MOUSE_WHEEL;
    ev.wheel.mouse_x = start.x;
    ev.wheel.mouse_y = start.y;
    ev.wheel.direction = direction;
    ev.wheel.x = x;
    ev.wheel.y = y;
    dispatch_input(e, ev, SDL_KMOD_NONE);
  };
  const auto camera = e.s.camera;
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, start);
  pointer(e, SDL_EVENT_MOUSE_MOTION, end);
  wheel(1, 1, SDL_MOUSEWHEEL_FLIPPED);
  check(e.s.camera.x == camera.x + 38 && e.s.camera.y == camera.y - 25, "Scroll inertia moved a held board");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, end);
  const auto dragged = e.s.camera;
  e.s.camera = camera;
  wheel(-3.8f, -2.5f, SDL_MOUSEWHEEL_FLIPPED);
  check(e.s.camera.x == dragged.x && e.s.camera.y == dragged.y, "Natural trackpad pan disagrees with dragging");
  wheel(3.8f, 2.5f, SDL_MOUSEWHEEL_NORMAL);
  check(e.s.camera.x == camera.x && e.s.camera.y == camera.y, "Applied the system scroll preference twice");
}
void capture_handles() {
  auto e = board();
  Graph g = e.graph();
  auto id = part(g, Kind::Add, 550, 345);
  e.s.history = History(g);
  e.selection = {id};
  e.action("capture");
  check(e.crop.has_value(), "No capture frame");
  auto equals = [&](Box b) {
    auto c = *e.crop;
    return std::abs(b.x - c.x) < .01 && std::abs(b.y - c.y) < .01 && std::abs(b.w - c.w) < .01 &&
           std::abs(b.h - c.h) < .01;
  };
  for (int i = 0; i < 4; ++i) {
    auto b = *e.crop;
    bool left = i == 0 || i == 3, top = i < 2;
    Pt handle{left ? b.x : b.x + b.w, top ? b.y : b.y + b.h};
    drag(e, handle, {handle.x + (left ? -20 : 20), handle.y + (top ? -12 : 12)});
    check(equals({b.x - (left ? 20 : 0), b.y - (top ? 12 : 0), b.w + 20, b.h + 12}),
          "Corner resize moved opposite edge");
  }
  auto b = *e.crop;
  auto mid = b.center();
  drag(e, mid, {mid.x + 40, mid.y - 35});
  check(equals({b.x + 40, b.y - 35, b.w, b.h}), "Translation changed capture size");
  drag(e, {190, 165}, {298, 247});
  check(equals({190, 165, 108, 82}), "Drawing outside didn't replace frame");
  drag(e, {298, 247}, {194, 170});
  check(equals({190, 165, 40, 40}), "Frame minimum changed opposite corner");
  mid = e.crop->center();
  drag(e, mid, {-80, -80});
  check(equals({0, kHeaderHeight, 40, 40}), "Moving beyond workbench edges failed to clamp");
  // Mouse-up can carry a newer coordinate than the last delivered motion.
  Pt origin{200, 180};
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, origin);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {599, 389});
  check(equals({200, 180, 399, 209}), "Wrong pre-release crop");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {600, 390});
  check(equals({200, 180, 400, 210}), "Crop ignored final mouse-up coordinate");
  const auto finished = *e.crop;
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, {40, 350});
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {42, 351});
  check(equals(finished), "Click below drag threshold replaced the crop");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, {40, 350});
  pointer(e, SDL_EVENT_MOUSE_MOTION, {144, 450});
  SDL_Event lost{};
  lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;

  dispatch_input(e, lost, SDL_KMOD_NONE);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {150, 460});
  check(equals(finished), "Late mouse-up committed a cancelled drag");
  check(e.graph() == g && !e.s.history.can_undo(), "Capture gestures changed circuit");
}

using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
Surface read_frame(const fs::path& file) {
  Surface png(SDL_LoadPNG(file.c_str()), SDL_DestroySurface);
  check(bool(png), "Cannot decode Metal frame");
  Surface pixels(SDL_ConvertSurface(png.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
  check(bool(pixels), "Cannot convert Metal frame to RGBA");
  return pixels;
}
Surface frame_at(Editor& e, Draw& draw, fs::path file, Pt center, Uint64 now) {
  @autoreleasepool {
    check(draw.acquire(), "No Metal target");
    e.render(draw, now);
    draw.capture_board(file.string(), center.x - 218, center.y - 90, 436, 180);
    draw.present({});
    check(draw.capture_written(), "Failed to capture Metal frame");
  }
  return read_frame(file);
}
Surface frame(Editor& e, Draw& draw, fs::path file, Pt center, int age_ms = -1) {
  auto now = SDL_GetTicksNS();
  if (age_ms >= 0)
    for (auto& [id, motion] : e.piece_motion) motion.start = now - Uint64(age_ms) * 1000000;
  return frame_at(e, draw, file, center, now);
}
int channel(SDL_Surface& s, int x, int y) { return static_cast<const Uint8*>(s.pixels)[y * s.pitch + x * 4]; }

// Read the same wire on the actual board at three camera scales. Its left run is horizontal,
// followed by a diagonal into the second waypoint, so fiber contrast and edge coverage can be
// measured independently of one another.
void woven_cables(const fs::path& out) {
  auto e = board();
  e.s.settings.reduced = true;
  Graph g = e.graph();
  for (auto& node : g.nodes)
    if (node.name == "hi") {
      node.x = 850;
      node.y = 284;
    }
  const auto relu = part(g, Kind::Relu, 260, 334);
  g = connect(g, {io_node(g, "a"), Side::Out, 0}, {relu, Side::In, 0}).graph;
  auto supply = g.edges.back().id;
  g = connect(g, {relu, Side::Out, 0}, {io_node(g, "hi"), Side::In, 0}).graph;
  g.edges.back().bends = {{560, 334, false}, {630, 284, false}};
  e.s.history = History(g);
  const Pt center{680, 445};
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto place_camera = [&](double zoom) {
    e.s.camera = {center.x - 560 * zoom, center.y - kHeaderHeight - 310 * zoom, zoom};
  };
  auto run = [&](const Surface& image, double zoom, int dy) {
    std::vector<int> samples;
    int y = int(image->h / 2 + 2 * zoom * 24) + dy;
    for (int x = int(image->w / 2 - 2 * zoom * 90); x < image->w / 2 - 2 * zoom * 30; ++x)
      samples.push_back(channel(*image, x, y));
    return samples;
  };
  int small_contrast = 0;
  for (auto [zoom, file] : {std::pair{.55, "cable-055.png"}, {1.35, "cable-135.png"}, {1.8, "cable-180.png"}}) {
    place_camera(zoom);
    auto image = frame(e, *draw, out / file, center);
    int contrast = 0;
    for (int dy = -int(1.2 * zoom); dy <= int(1.2 * zoom); ++dy) {
      auto samples = run(image, zoom, dy);
      auto [lo, hi] = std::minmax_element(samples.begin(), samples.end());
      contrast = std::max(contrast, *hi - *lo);
    }
    if (zoom == .55) small_contrast = contrast;
    if (zoom == 1.8)
      check(contrast >= small_contrast + 3, "Cable weave must resolve at high zoom and fade at low zoom");
    int blended = 0, columns = 0;
    for (int x = int(image->w / 2 + 2 * zoom * 15); x < image->w / 2 + 2 * zoom * 55; ++x) {
      double axis = image->h / 2 + 2 * zoom * 24 - (x + .5 - image->w / 2) * 5. / 7.;
      int first = -1, last = -1, darkest = 255;
      for (int y = int(axis - 12 * zoom) - 2; y <= int(axis + 12 * zoom) + 2; ++y) {
        int v = channel(*image, x, y);
        if (v < 249) {
          if (first == -1) first = y;
          last = y;
          darkest = std::min(darkest, v);
        }
      }
      check(first >= 0 && darkest < 155, "Diagonal cable has a visible break");
      for (int y : {first, last}) {
        int v = channel(*image, x, y);
        blended += v > darkest + 15 && v < 245;
      }
      ++columns;
    }
    check(blended >= columns / 2, "Diagonal cable edges are hard pixel steps");
  }
  place_camera(1.35);
  auto normal = frame(e, *draw, out / "cable-135.png", center);
  auto normal_run = run(normal, 1.35, 0);
  e.s.camera.x += 8;
  e.s.camera.y += 6;
  auto shifted = frame(e, *draw, out / "cable-pan.png", {center.x + 8, center.y + 6});
  auto shifted_run = run(shifted, 1.35, 0);
  check(std::equal(normal_run.begin(), normal_run.end(), shifted_run.begin(),
                   [](int a, int b) { return std::abs(a - b) <= 1; }),
        "Cable texture slid during an integer-pixel pan");
  place_camera(1.35);
  e.edge_id = g.edges.back().id;
  auto selected = frame(e, *draw, out / "cable-selected.png", center);
  auto selected_run = run(selected, 1.35, 0);
  check(*std::min_element(selected_run.begin(), selected_run.end()) >
            *std::max_element(normal_run.begin(), normal_run.end()) + 10,
        "Selecting a cable lost its light center");
  e.edge_id = 0;
  e.s.history = History(disconnect(g, supply).graph);
  auto waiting = frame(e, *draw, out / "cable-waiting.png", center);
  auto waiting_run = run(waiting, 1.35, 0);
  int paper = std::count_if(waiting_run.begin(), waiting_run.end(), [](int v) { return v > 247; });
  int ink = std::count_if(waiting_run.begin(), waiting_run.end(), [](int v) { return v < 215; });
  check(paper > int(waiting_run.size()) / 4 && ink > int(waiting_run.size()) / 8,
        "An unpowered cable lost its separated dashes");
}

// Replay the board's pointer path on a fixed 60 Hz timeline. Optional frame exports are
// windowless product renders, including selection and the actual circuit's port values.
void moving_cable(const fs::path& out, bool film) {
  auto e = board();
  e.w = 1120;
  e.h = 780;
  e.s.sample = 3;  // This case gives b + ReLU(a) = hi, so the motion shot carries a valid signal.
  Graph g = e.graph();
  for (auto& n : g.nodes) {
    if (n.name == "a") { n.x = 202; n.y = 310; }
    if (n.name == "b") { n.x = 202; n.y = 465; }
    if (n.name == "hi") { n.x = 1040; n.y = 332; }
    if (n.name == "lo") n.y = 65;
  }
  const auto relu = part(g, Kind::Relu, 380, 310), add = part(g, Kind::Add, 846, 332);
  auto wire = [&](NodeId from, NodeId to, int input) {
    auto change = connect(g, {from, Side::Out, 0}, {to, Side::In, input});
    check(change.ok(), "Cable movement fixture");
    g = std::move(change.graph);
  };
  wire(io_node(g, "a"), relu, 0);
  wire(io_node(g, "b"), add, 1);
  wire(add, io_node(g, "hi"), 0);
  wire(relu, add, 0);
  e.s.history = History(g);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  const auto start = SDL_GetTicksNS();
  const Box crop{145, 183, 942, 420};
  const auto frames = out / "cable-motion";
  if (film) fs::create_directories(frames);
  auto render = [&](int tick, const fs::path& file = {}) {
    check(draw->acquire(), "No Metal cable target");
    e.render(*draw, start + Uint64(tick) * 1000000000 / 60);
    if (!file.empty()) draw->capture_board(file.string(), crop.x, crop.y, crop.w, crop.h);
    draw->present({});
    if (!file.empty()) check(draw->capture_written(), "Failed to export cable motion");
  };
  auto gap = [&] {
    const Graph& model = e.graph();
    const Edge& edge = model.edges.back();
    auto rest = path(model, edge), visible = e.displayed_cable(model, edge);
    for (auto p : {rest.points.front(), rest.points[1], rest.points[rest.points.size()-2], rest.points.back()})
      check(closest(visible, p).distance < .02f, "Cable moved off a socket or rigid lead");
    for (auto bend : edge.bends)
      check(closest(visible, {float(bend.x), float(bend.y)}).distance < .02f, "Held bend left the pointer");
    float displacement = 0;
    for (auto p : visible.points)
      displacement = std::max(displacement, closest(rest, p).distance);
    return displacement;
  };

  Pt gate = e.screen(anchor(*g.find(relu))), grab{}, finger{};
  float gate_lag = 0, bend_lag = 0;
  for (int i = 0; i < 126; ++i) {
    if (i == 8) pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, gate);
    if (i >= 9 && i <= 24) {
      const float t = (i - 8) / 16.f;
      finger = {gate.x + 32*t, gate.y - 80*t};
      pointer(e, SDL_EVENT_MOUSE_MOTION, finger);
    }
    if (i == 25 || i == 74) pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, finger);
    if (i == 56) {
      grab = e.screen(path(e.graph(), e.graph().edges.back()).at(.52f));
      pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, grab);
      check(e.gesture == Gesture::WireShape, "Could not pick the visible cable");
    }
    if (i >= 57 && i <= 73) {
      const float t = (i - 56) / 17.f;
      finger = {grab.x + 18*t, grab.y + 104*t};
      pointer(e, SDL_EVENT_MOUSE_MOTION, finger);
    }
    char filename[16];
    std::snprintf(filename, sizeof(filename), "%03d.png", i);
    fs::path shot = film ? frames / filename : i == 24 ? out / "cable-moving.png" : fs::path{};
    render(i, shot);
    float d = gap();
    if (i >= 9 && i <= 24) gate_lag = std::max(gate_lag, d);
    if (i >= 57 && i <= 73) bend_lag = std::max(bend_lag, d);
    if (i == 24) {
      auto at = e.screen(anchor(*e.graph().find(relu)));
      check(std::hypot(at.x - finger.x, at.y - finger.y) < .1f, "Cable inertia delayed the grabbed gate");
      auto pixels = read_frame(shot);
      const auto& edge = e.graph().edges.back();
      auto visible = e.displayed_cable(e.graph(), edge), rest = path(e.graph(), edge);
      auto red = [&](Pt p) {
        p = e.screen(p);
        return channel(*pixels, int((p.x - crop.x) * 2), int((p.y - crop.y) * 2));
      };
      bool rendered_deflection = false;
      for (int j = 3; j <= 17; ++j) {
        Pt p = visible.at(j / 20.f);
        auto rigid = closest(rest, p);
        if (rigid.distance > 2.4f && red(p) < 130 && red(rigid.point) > 185)
          rendered_deflection = true;
      }
      check(rendered_deflection, "Rendered pixels did not follow the flexed wire");
    }
    if (i == 25 || i == 74) check(d > .25f, "Cable snapped straight on the release frame");
    if (i == 73) {
      const auto bend = e.graph().edges.back().bends.at(0);
      auto held = e.screen({float(bend.x), float(bend.y)});
      check(std::hypot(held.x - finger.x, held.y - finger.y) < 1.1f, "Cable inertia delayed the grabbed waypoint");
    }
    if (i == 55 || i == 125) check(d < .4f, "Woven cable kept oscillating at rest");
  }
  check(gate_lag > 1.f && bend_lag > 1.f, "Dragging the gate or cable produced no visible compliance");
  e.undo();
  e.undo();
  check(e.graph() == g && !e.s.history.can_undo(), "Spring motion entered edit history");
  render(127);
  check(gap() < .01f, "Undo left stale cable motion");

  // SDL can coalesce an entire drag into a down/up pair between display frames.
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, gate);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {gate.x, gate.y - 65});
  render(128);
  check(gap() > .25f, "Coalesced gate drag lost the release tail");
  {
    const auto& edge = e.graph().edges.back();
    auto shown = e.displayed_cable(e.graph(), edge), rigid = path(e.graph(), edge);
    Pt catch_point{};
    float farthest = 0;
    for (auto p : shown.points) {
      float distance = closest(rigid, p).distance;
      if (distance > farthest) { farthest = distance; catch_point = p; }
    }
    check(farthest > 8.5f, "Repick fixture did not leave the rigid line's hit radius");
    pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, e.screen(catch_point));
    check(e.gesture == Gesture::WireShape && e.edge_id == edge.id,
          "Could not grab the visible cable while it was settling");
    pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, e.screen(catch_point));
  }
  e.undo();
  render(129);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, gate);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {gate.x, gate.y + 60});
  render(130);
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  render(131);
  check(e.graph() == g && gap() < .01f, "Escape retained a transient cable shape");
  e.s.settings.reduced = true;
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, gate);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {gate.x + 30, gate.y - 60});
  render(132);
  check(gap() < .01f, "Reduced motion retained cable inertia");
  e.cancel();
  e.s.settings.reduced = false;
  int tick = 133;
  render(tick);
  const PortRef source{relu, Side::Out, 0}, lo{io_node(g, "lo"), Side::In, 0}, alternate{add, Side::In, 1};
  auto pin = [&](PortRef ref) { return port(*e.graph().find(ref.node), ref.side, ref.index); };
  auto pull_to_socket = [&](PortRef picked, PortRef destination) {
    pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, e.screen(pin(picked)));
    render(++tick);
    const Pt target = pin(destination), from = pin(source);
    for (int i = 0; i <= 8; ++i) {
      float t = 1 - i / 8.f;
      Pt tip{target.x + 82*t, target.y + 110*t};
      pointer(e, SDL_EVENT_MOUSE_MOTION, e.screen(tip));
      check(e.draft && e.draft->fixed == source, "Picking a cable lost the connected end");
      render(++tick);
      if (i == 4) {
        const auto visible = e.draft_cable(from, tip, true);
        const auto rest = route(from, tip, e.draft->bends, false, Side::In);
        check(std::hypot(visible.points.back().x-tip.x, visible.points.back().y-tip.y) < .02f &&
              closest(rest, visible.at(.5)).distance > .5f,
              "Loose tip or midspan did not follow the pull");
      }
    }
    auto snapped = e.draft_cable(from, target, false);
    check(closest(snapped, target).distance < .02f, "Pulled wire did not snap to the receiving socket");
    pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, e.screen(target));
    render(++tick);
    auto edge = e.graph().edge_into(destination);
    check(!e.draft && edge && edge->from == source, "Dropped draft did not commit to the socket");
    auto visible = e.displayed_cable(e.graph(), *edge);
    const auto rest = path(e.graph(), *edge);
    check(closest(visible, target).distance < .02f && closest(rest, visible.at(.5)).distance > .25f,
          "Connecting a moving lead lost its release tail");
    return edge->id;
  };
  const EdgeId connection = pull_to_socket(source, lo);
  // Make a second socket available on the same board, then try cancelling and accepting a reconnection.
  e.apply(disconnect(e.graph(), g.edge_into(alternate)->id).graph);
  auto before = e.graph();
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, e.screen(pin(lo)));
  pointer(e, SDL_EVENT_MOUSE_MOTION, e.screen({690, 420}));
  render(++tick);
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  render(++tick);
  check(e.graph() == before && !e.draft && gap() < .01f, "Cancelling a moving reconnection changed its wire");
  check(pull_to_socket(lo, alternate) == connection && !e.graph().edge_into(lo),
        "Reconnect replaced the wire identity or retained the old endpoint");
  e.undo();
  check(e.graph() == before, "Reconnect motion created extra undo history");
}

// Compare registered crops in logical points relative to the same center. Each is a native 2x render.
int changed_pixels(const Surface& a, const Surface& b, Box region) {
  check(a && b && a->w == b->w && a->h == b->h, "Mismatched Metal crops");
  int changed = 0;
  for (int j = 0; j < int(2 * region.h); ++j) {
    int y = a->h / 2 + int(2 * region.y) + j;
    for (int i = 0; i < int(2 * region.w); ++i) {
      int x = a->w / 2 + int(2 * region.x) + i;
      if (std::abs(channel(*a, x, y) - channel(*b, x, y)) >= 5) ++changed;
    }
  }
  return changed;
}
void saved_chip_engraving(const fs::path& out) {
  auto e = board();
  e.workspace_writable = true;  // All changes stay in this in-memory session.
  e.s.settings.reduced = true;
  const auto pins = make_board(sort3());
  e.s.library.push_back({"세 갈래", "2-3", pins, 1, 1});
  e.arm(0, true);
  e.place({600, 388});
  const auto chip = e.node_id;
  check(chip && e.graph().find(chip)->circuit, "Could not place three-port test block");
  e.reset_selection();
  e.s.drawer = true;
  e.setup_controls();
  const Pt center = e.screen(anchor(*e.graph().find(chip)));
  const auto card = e.library_card(0);
  const Pt thumbnail = {card.center().x, card.y + 33};
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto shot = [&](const char* name, Pt at) { return frame(e, *draw, out / name, at); };
  auto update = [&](std::uint32_t revision, bool reversed, int connections = 3) {
    Graph g = pins;
    const char* input[] = {"a", "b", "c"};
    const char* output[] = {"x1", "x2", "x3"};
    for (int i = 0; i < connections; ++i) {
      auto edge = connect(g, {io_node(g, input[i]), Side::Out, 0},
                          {io_node(g, output[reversed ? 2 - i : i]), Side::In, 0});
      check(edge.ok(), "Invalid three-port fixture");
      g = std::move(edge.graph);
    }
    e.s.library[0].graph = std::move(g);
    e.s.library[0].revision = revision;
  };
  auto apply = [&] {
    e.node_id = chip;
    e.selection = {chip};
    e.action("apply-revision");
    e.action("confirm-revision");
    check(e.graph().find(chip)->revision == e.s.library[0].revision, "Revision did not apply");
    e.reset_selection();
  };
  e.s.settings.reduced = false;
  auto impact = frame(e, *draw, out / "chip-landing.png", center, 29);
  e.s.settings.reduced = true;
  auto empty = shot("chip-empty.png", center);
  auto top_edge = [](const Surface& image, int x) {
    int y = 0;
    while (y < image->h && channel(*image, image->w / 2 + 2 * x, y) > 110) ++y;
    return y;
  };
  check(top_edge(impact, 0) > top_edge(empty, 0) + 2, "Chip did not compress on landing");
  for (int x : {-74, -56, 56})
    check(std::abs(top_edge(impact, x) - top_edge(impact, 0)) <= 1, "Landing folded the rim of a saved chip");
  for (int x : {-98, 98})
    check(!changed_pixels(empty, impact, {x - 6.f, -43, 12, 86}), "Landing displaced a chip socket");
  auto lead = [&](Side side, int index) {
    auto p = e.screen(port(*e.graph().find(chip), side, index));
    return Box{side == Side::In ? -78.f : 73.f, p.y - center.y - 2, 5, 4};
  };
  update(2, false, 1);
  apply();
  auto top = shot("chip-top-wire.png", center);
  for (auto side : {Side::In, Side::Out}) {
    check(changed_pixels(empty, top, lead(side, 0)) >= 5, "Upper pin missed its groove");
    check(!changed_pixels(empty, top, lead(side, 2)), "Upper trace appeared on the unconnected bottom pin");
  }
  update(3, false);
  apply();
  auto straight = shot("chip-straight.png", center);
  auto first_card = shot("card-straight.png", thumbnail);
  // Every inlet and outlet should actually meet a groove in the face, including the outermost pins.
  for (auto side : {Side::In, Side::Out})
    for (int i = 0; i < 3; ++i)
      check(changed_pixels(empty, straight, lead(side, i)) >= 5, "Chip trace misses a public pin");
  const Box face{-74, -48, 148, 96}, inscription{-48, -9, 96, 18}, miniature{-35, -15, 70, 30};
  update(4, true);  // Identical caption, pin names, pin positions and IDs. Only the wiring differs.
  auto latest_card = shot("card-rewired.png", thumbnail);
  check(changed_pixels(first_card, latest_card, miniature) > 12, "Compact chip engraving ignored rewiring");
  e.s.settings.reduced = false;
  e.saved_definition = e.s.library.front().id;
  e.saved_at = SDL_GetTicksNS();
  e.saved_origin = center;
  const auto end = e.saved_at + 360000000;
  auto arriving = frame_at(e, *draw, out / "card-arriving.png", thumbnail, end - 1000000);
  auto arrived = frame_at(e, *draw, out / "card-arrived.png", thumbnail, end);
  check(changed_pixels(arriving, arrived, miniature) < 80 && !e.saved_at,
        "The arriving chip blinked out before handing off to the saved preview");
  e.s.settings.reduced = true;
  check(!changed_pixels(straight, shot("chip-before-apply.png", center), face),
        "Changing the saved revision silently changed the placed engraving");
  apply();
  auto latest = shot("chip-rewired.png", center);
  check(changed_pixels(straight, latest, face) > 80, "Placed chip engraving ignored revision");
  check(!changed_pixels(straight, latest, inscription), "Rewired traces crossed the centered inscription");
  e.undo();
  check(!changed_pixels(straight, shot("chip-undo.png", center), face), "Undo did not restore engraving");
  e.crop = Box{0, kHeaderHeight, float(e.w), float(e.h - kHeaderHeight)};
  e.crop_labels = false;
  e.crop_grid = false;
  auto hidden = shot("chip-no-label.png", center);
  check(changed_pixels(straight, hidden, inscription) > 50, "Capture retained the chip name with labels off");
  check(!changed_pixels(straight, hidden, {-60, -42, 120, 14}),
        "Hiding capture labels also removed the chip engraving");
}
void wire_backwards() {
  auto e = board();
  auto g = e.graph();
  const auto a = part(g, Kind::Sub, 360, 300), b = part(g, Kind::Add, 800, 300);
  const PortRef src{a, Side::Out, 0}, dst{b, Side::In, 1};
  const auto tap = e.screen(port(*g.find(b), Side::In, 1)), supply = e.screen(port(*g.find(a), Side::Out));
  e.s.history = History(g);
  click(e, tap);
  click(e, e.screen({625, 215}), SDL_KMOD_SHIFT);
  click(e, e.screen({520, 246}));
  e.key(SDLK_BACKSPACE, SDL_KMOD_NONE);
  check(e.draft && e.draft->bends.size() == 1 && e.draft->bends[0] == Bend{625, 215, true},
        "Backspace removed the wrong end of a reverse route");
  click(e, e.screen({506, 210}));
  check(e.draft && e.snap_port(e.world(supply)) == src, "Reverse candidate did not resolve the source");
  e.s.settings.reduced = true;
  const auto preview = e.draft_cable(e.world(tap), e.world(supply), false);
  click(e, supply);
  const auto* wire = e.graph().edge_into(dst);
  check(wire && wire->from == src && wire->axis && wire->bends == std::vector<Bend>{{506, 210, false}, {625, 215, false}},
        "Waypoint order or the Shift constraint changed");
  const auto path_after = path(e.graph(), *wire);
  check(path_after.points.size() == preview.points.size(), "Attaching from a square added a new elbow");
  for (size_t i = 0; i < preview.points.size(); ++i)
    check(std::hypot(preview.points[i].x - path_after.points[i].x, preview.points[i].y - path_after.points[i].y) < .01f,
          "Preview and actual cable do not coincide");
  const auto wired = e.graph();
  e.undo();
  check(e.graph() == g, "A reverse connection with bends didn't undo as one wire");
  e.undo(true);
  check(e.graph() == wired, "Redo changed a reverse connection");
  // Reuse a paid input without dropping its route or overwriting a different cable.
  const PortRef other{io_node(g, "a"), Side::Out, 0};
  const auto other_pin = e.screen(port(*g.find(other.node), other.side));
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, tap);
  check(e.holding_socket() && e.pressed_socket == wired.edges.back().to, "A click unplugged a cable before pulling");
  pointer(e, SDL_EVENT_MOUSE_MOTION, {tap.x - 16, tap.y});
  check(e.draft && e.snap_port(e.world(other_pin)) == other, "A new source didn't catch the held wire");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, other_pin);
  auto changed = wired;
  changed.edges.back().from = other;
  check(e.graph() == changed && e.connections.at(e.plugged).side == Side::Out,
        "Changing a source lost the route, identity, or contact");
  e.undo();
  check(e.graph() == wired, "Undo lost an existing cable");
  drag(e, tap, e.screen(port(*g.find(b), Side::Out)));
  check(e.graph() == wired && !e.draft, "An existing input could be driven by its own output");
  click(e, e.screen(port(*g.find(a), Side::In)));
  check(e.wire_rejection({b, Side::Out, 0}) == std::string(message(Error::Cycle, e.s.settings.language)),
        "Backwards connection bypassed cycle check");
  e.cancel();
  e.s.puzzle.max_edges = wire_cost(wired);
  click(e, e.screen(port(*g.find(b), Side::In)));
  check(e.wire_rejection(src) && !e.finish_wire(src) && e.graph() == wired, "Backwards wiring bypassed the budget");
  e.cancel();
}
void wire_candidates(const fs::path& out) {
  auto e = board();
  Graph g = e.graph();
  auto a = part(g, Kind::Sub, 390, 310), b = part(g, Kind::Add, 760, 340);
  auto source = io_node(g, "a");
  PortRef occupied{b, Side::In, 0}, open{b, Side::In, 1}, upstream{a, Side::In, 0};
  g = connect(g, {a, Side::Out, 0}, occupied).graph;
  g.edges.back().bends = {{525, 280, false}};
  e.s.history = History(g);
  auto pin = [&](PortRef p) { return e.screen(port(*e.graph().find(p.node), p.side, p.index)); };
  auto start = [&](NodeId from) { click(e, pin({from, Side::Out, 0})); };
  auto aim = [&](PortRef to) {
    auto p = pin(to);
    pointer(e, SDL_EVENT_MOUSE_MOTION, {p.x - 16, p.y});
    check(e.draft.has_value() && e.snap_port(e.world(e.mouse)) == to, "Approach missed candidate");
  };
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto red_at_pin = [&](PortRef to, const char* name) {
    auto pixels = frame(e, *draw, out / name, pin(to));
    check(bool(pixels), "Missing candidate preview");
    int red = 0;
    for (int y = pixels->h / 2 - 18; y < pixels->h / 2 + 18; ++y)
      for (int x = pixels->w / 2 - 18; x < pixels->w / 2 + 18; ++x) {
        auto p = static_cast<const Uint8*>(pixels->pixels) + y * pixels->pitch + x * 4;
        if (p[0] > p[1] + 65) ++red;
      }
    return red;
  };
  auto refuse = [&](PortRef to, const char* reason) {
    aim(to);
    const char* hint = e.wire_rejection(to);
    check(hint && std::string(hint) == reason, "Preview reason disagrees with wire rules");
    click(e, e.mouse);
    check(e.notice == reason && e.graph() == g && !e.s.history.can_undo(),
          "Invalid drop changed circuit or lost the reason");
    e.cancel();
  };
  start(source);
  aim(occupied);
  check(red_at_pin(occupied, "wire-occupied.png") > 25, "Occupied input looked available");
  refuse(occupied, message(Error::InputOccupied, e.s.settings.language));
  start(b);
  refuse(upstream, message(Error::Cycle, e.s.settings.language));
  start(a);
  refuse(upstream, message(Error::Cycle, e.s.settings.language));
  // Release the pointer after a missed drag. Click-to-route still owns its waypoints.
  const auto grab = pin({source, Side::Out, 0});
  for (const auto p : {Pt{552, 170}, Pt{12, 15}, pin({a, Side::Out, 0}), e.screen(anchor(*g.find(a)))}) {
    drag(e, grab, p);
    check(!e.draft && !e.s.history.can_undo() && e.graph() == g, "A missed or ambiguous drop captured the pointer");
  }
  // Body targets work in both directions only when there is a unique socket.
  drag(e, grab, e.screen(anchor(*g.find(b))));
  check(!e.draft && e.graph().edge_into(open) && e.graph().edge_into(open)->from.node == source &&
            e.graph().edge_into(occupied)->id == g.edges.front().id, "Body drop replaced a filled square");
  e.undo();
  drag(e, pin(open), e.screen(anchor(*g.find(a))));
  check(!e.draft && e.graph().edge_into(open) && e.graph().edge_into(open)->from.node == a,
        "Reverse body drop missed the only circle");
  e.undo();
  // At the smallest zoom the two hit areas overlap. Crossing the bisector
  // by a pixel should keep the preview, aiming at the other square should not.
  e.s.camera = {305, 54, .55};
  const PortRef bottom{a, Side::In, 1};
  const auto top = pin(upstream), low = pin(bottom);
  const Pt between{top.x, (top.y + low.y) * .5f + 1};
  check(e.wire_handle(e.world({top.x - 13.8f, between.y})) == bottom,
        "A press near two squares chose the farther input");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, pin({source, Side::Out, 0}));
  pointer(e, SDL_EVENT_MOUSE_MOTION, top);
  frame(e, *draw, out / "wire-dense-top.png", top);
  check(e.snap_target == upstream && e.snap_port(e.world(between)) == upstream &&
            e.snap_port(e.world(low)) == bottom, "Snap flickered or blocked an explicit change of target");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, between);
  check(!e.draft && e.graph().edge_into(upstream) && !e.graph().edge_into(bottom),
        "Release differed from the displayed snap");
  e.undo();
  e.s.camera = {0, 0, 1};
  e.s.puzzle.max_edges = 1;
  start(source);
  refuse(open, "No wires left");

  // The held wire already paid for one input. Reconnection at the limit stays legal.
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, pin(occupied));
  aim(occupied);
  check(!e.wire_rejection(occupied), "Original input rejected its own held wire");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, pin(occupied));
  check(!e.draft && !e.s.history.can_undo() && e.graph() == g, "Returning a wire altered history");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, pin(occupied));
  aim(open);
  check(!e.wire_rejection(open) && red_at_pin(open, "wire-available.png") == 0,
        "Valid reconnection looked blocked at the wire limit");
  const Pt drift{pin(open).x - 29, pin(open).y};
  check(e.snap_port(e.world(drift)) == open && e.snap_port(e.world(pin(occupied))) == occupied &&
            !e.snap_port(e.world({drift.x - 6, drift.y})), "Snap stuck to the wrong socket or lost a small release drift");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, drift);
  const auto* updated = e.graph().edge_into(open);
  check(!e.draft && updated && updated->id == g.edges.front().id && updated->bends == g.edges.front().bends,
        "Valid drop lost the reconnected wire or its bends");
  e.undo();
  check(e.graph() == g, "Undo did not restore original wire");
  drag(e, pin(occupied), pin(upstream));
  check(e.graph() == g && !e.draft && e.edge_id == g.edges.front().id &&
            e.notice == message(Error::Cycle, e.s.settings.language) && !e.s.history.can_undo(),
        "Rejected reconnection did not retain the old wire, bends and refusal message");
}
void selected_gate_close(const fs::path& out) {
  auto e = board();
  Graph g = e.graph();
  const auto id = part(g, Kind::Add, 550, 345);
  e.node_id = id;
  e.selection = {e.node_id};
  e.s.history = History(g);
  const auto close = [&] {
    return std::find_if(e.controls.begin(), e.controls.end(), [](auto& c) { return c.id == "remove"; });
  };
  e.s.camera.x = -2000;
  e.setup_controls();
  check(close() == e.controls.end(), "Invisible gate left a clickable close button at the window edge");
  e.s.camera.x = 0;
  e.setup_controls();
  check(close() != e.controls.end(), "Visible selected gate lost its close button");

  // Pan the selected gate so its close hotspot would land exactly on the check button.
  auto initial_close = close()->box.center();
  Pt inspect{e.w - 54.f, e.h - 54.f};
  e.s.camera.x = inspect.x - initial_close.x;
  e.s.camera.y = inspect.y - initial_close.y;
  e.setup_controls();
  check(close() == e.controls.end(), "Close control covered the check action");
  click(e, inspect);
  check(e.s.verdict && e.graph() == g && !e.s.history.can_undo(), "Checking deleted a selected gate");
  e.node_id = id;
  e.selection = {id};
  e.s.camera = {0, 0, 1};
  e.setup_controls();
  check(close() != e.controls.end(), "Close did not return after panning");
  e.keyboard_focus = true;
  e.focus = "remove";
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto pixels = frame(e, *draw, out / "gate-close-focus.png", close()->box.center());
  check(bool(pixels), "Cannot read focused close button");
  int red = 0;
  for (int y = pixels->h / 2 - 16; y <= pixels->h / 2 + 16; ++y)
    for (int x = pixels->w / 2 - 16; x <= pixels->w / 2 + 16; ++x) {
      auto pixel = static_cast<const Uint8*>(pixels->pixels) + y * pixels->pitch + x * 4;
      if (pixel[0] > pixel[1] + 75) ++red;
    }
  check(red > 80, "Keyboard focus did not highlight the gate close button in red");
  click(e, close()->box.center());
  check(!e.graph().find(id) && e.can_restore, "Close action did not remove the gate");
  e.setup_controls();
  auto restore = std::find_if(e.controls.begin(), e.controls.end(), [](auto& c) { return c.id == "restore"; });
  check(restore != e.controls.end(), "Undo action missing from deletion notice");
  click(e, restore->box.center());
  check(e.graph() == g, "Undo notice did not restore the gate");
}
// Measure the actual raster, excluding the circular rim and the terminal label.
void terminal_alignment(const fs::path& out) {
  auto e = board();
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto g = e.graph();
  auto a = io_node(g, "a"), hi = io_node(g, "hi");
  g = connect(g, {a, Side::Out, 0}, {hi, Side::In, 0}).graph;
  e.s.history = History(g);
  e.s.settings.reduced = true;
  e.s.puzzle.cases[0].inputs["a"] = .5;
  e.s.puzzle.cases[0].target["hi"] = .5;
  e.s.inspect();
  e.sample(0);
  e.action("trace");
  check(e.playback.has_value(), "Trace unavailable for alignment test");
  Pt center{650, 430};
  for (double zoom : {.55, 1., 1.8}) {
    for (auto id : {a, hi}) {
      auto pt = anchor(*g.find(id));
      auto socket = port(*g.find(id), id == a ? Side::Out : Side::In);
      float gap = std::abs(socket.x - pt.x) - (id == a ? 25 : 28);
      check(gap * zoom > pin_radius(*g.find(id)) * zoom + 5,
            "Keyboard pin outline intersects the terminal body");
      e.s.camera = {center.x - zoom * pt.x, center.y - kHeaderHeight - zoom * pt.y, zoom};
      auto pixels = frame(e, *draw, out / ("align-" + std::to_string(id) + "-" + std::to_string(zoom) + ".png"), center);
      int left = 100, right = -100, top = 100, bottom = -100;
      int radius = int(37 * zoom);
      for (int y = -radius; y < radius; ++y)
        for (int x = -radius; x < radius; ++x) {
          if (x*x+y*y >= radius*radius || channel(*pixels, pixels->w/2+x, pixels->h/2+y) > 150) continue;
          left = std::min(x, left);
          right = std::max(x, right);
          top = std::min(y, top);
          bottom = std::max(y, bottom);
        }
      check(right > left && bottom > top && std::abs(left+right+1) <= 3 && std::abs(top+bottom+1) <= 3,
            "Decimal input or pending ellipsis drifted from terminal center");
    }
  }
}
// Compare the ink, not the font's em box or the nominal SF Symbol canvas.
void toolbar_ink(const fs::path& out) {
  auto e = board();
  e.w = 1100;
  e.h = 720;
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto bounds = [](const Surface& pixels, Box box) {
    int left = pixels->w, right = -1, top = pixels->h, bottom = -1;
    for (int y = int(box.y * 2); y < (box.y + box.h) * 2; ++y)
      for (int x = int(box.x * 2); x < (box.x + box.w) * 2; ++x) {
        if (channel(*pixels, x, y) >= 164) continue;
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
      }
    check(top <= bottom && left <= right, "Missing toolbar ink");
    return Box{left / 2.f, top / 2.f, (right - left + 1) / 2.f, (bottom - top + 1) / 2.f};
  };
  auto header = frame(e, *draw, out / "header-left.png", {218, 90});
  for (auto [x, width] : {std::pair{14.f, 34.f}, std::pair{57.f, 40.f}, std::pair{108.f, 51.f}, std::pair{162.f, 22.f}}) {
    check(std::abs(bounds(header, {x, 10, width, 42}).center().y - kHeaderCenter) <= 1, "Slot label off center");
  }
  // The middle stays completely clear until a hint is requested.
  for (int y = 2; y < (kHeaderHeight - 1) * 2; ++y)
    for (int x = 196 * 2; x < header->w; ++x)
      check(channel(*header, x, y) == channel(*header, 0, y), "Text or divider leaked into the workspace header");
  e.action("guide-hint");
  auto hint_open = frame(e, *draw, out / "header-hint.png", {218, 90});
  e.action("guide-hint");
  auto closed = frame(e, *draw, out / "header-closed.png", {218, 90});
  constexpr Box middle{-58, -90, 276, kHeaderHeight - 1};
  check(changed_pixels(header, hint_open, middle) > 100 && !changed_pixels(header, closed, middle),
        "Help did not appear on demand or failed to retract");
  const Pt tools{e.w - 218.f, 90};
  auto icons = frame(e, *draw, out / "header-tools.png", tools);
  Pt example{}, hint{};
  for (const auto& c : e.controls) {
    if (c.id != "guide-example" && c.id != "guide-hint") continue;
    const float x = c.box.center().x - tools.x + 218;
    const auto label = bounds(icons, {x - 25, kHeaderCenter - 19, 50, 38});
    check(std::abs(label.center().x - x) <= 1 && std::abs(label.center().y - kHeaderCenter) <= 1,
          "Guide text is off the control center");
    constexpr int edge = (kHeaderCenter - 15) * 2;
    const int paper = channel(*icons, 0, edge);
    check(channel(*icons, int(x * 2), edge + 4) == paper && channel(*icons, int(x * 2), edge) < paper - 20,
          "Guide button needs an ink edge and a paper center");
    (c.id == "guide-example" ? example : hint) = c.box.center();
  }
  check(example.x && hint.x, "Missing help buttons");
  pointer(e, SDL_EVENT_MOUSE_MOTION, example);
  auto hovering = frame(e, *draw, out / "example-hover.png", tools);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, example);
  check(!e.intro, "Example opened before release");
  auto held = frame(e, *draw, out / "example-down.png", tools);
  const Box button{example.x - tools.x - 30, example.y - tools.y - 19, 60, 38};
  check(changed_pixels(icons, hovering, button) > 100 && changed_pixels(hovering, held, button) > 100,
        "Help button did not distinguish hover and press");
  pointer(e, SDL_EVENT_MOUSE_MOTION, hint);
  auto away = frame(e, *draw, out / "example-outside.png", tools);
  check(!changed_pixels(icons, away, {button.x, button.y, hint.x - example.x + 66, 38}),
        "Dragging out left a pressed button or lit up its neighbour");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, hint);
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  check(!e.intro && !e.showing_hint && e.focus.empty(), "Cancelled help click left an activation target");
  for (float x : {313.f, 355.f, 397.f}) {
    auto mark = bounds(icons, {x - 19, kHeaderCenter - 19, 38, 38});
    check(
        mark.w >= 15 && mark.w <= 21 && std::abs(mark.center().x - x) <= 1 && std::abs(mark.center().y - kHeaderCenter) <= 1,
        "Header icon too small or displaced");
  }
  Pt center{e.w / 2.f, e.h - 90.f};
  auto rest = frame(e, *draw, out / "parts-rest.png", center);
  auto check_row = [&](const Surface& pixels) {
    for (const auto& c : e.controls) {
      if (!c.number_key) continue;
      const float x = c.box.center().x - center.x + 218;
      auto icon = bounds(pixels, {x - 34, 92, 68, 51});
      auto marks = bounds(pixels, {x - 20, 143, 40, 8});
      check(std::abs(icon.center().x - x) <= .5 && std::abs(icon.center().y - 120) <= .5 &&
                std::abs(icon.w - 61) <= 1 && std::abs(marks.center().x - x) <= .5 &&
                marks.y - icon.y - icon.h >= 5,
            "Tray ink is off center or touching its stock");
    }
  };
  check_row(rest);
  auto part = [&] {
    for (const auto& c : e.controls)
      if (c.id == "part-0") return c.box;
    throw std::runtime_error("Missing subtraction");
  };
  const auto target = part();
  e.move(target.center());
  e.tray_frame = SDL_GetTicksNS() - 120000000;
  auto lifted = frame(e, *draw, out / "parts-lift.png", center);
  const float x = target.center().x - center.x;
  Box artwork{x - 36, 8, 72, 38}, marks{x - 24, 50, 48, 12};
  check(changed_pixels(rest, lifted, artwork) > 100 && !changed_pixels(rest, lifted, marks) && part() == target,
        "Lifting moved the stock or the click target");
  e.s.settings.reduced = true;
  auto reduced = frame(e, *draw, out / "parts-reduced.png", center);
  check(!changed_pixels(rest, reduced, artwork) && changed_pixels(rest, reduced, {x - 42, 0, 84, 68}) > 0,
        "Reduced motion should keep only the selection corners");
  e.move({0, 0});
  e.s.start(neuron(), e.w, e.h - kHeaderHeight);
  check_row(frame(e, *draw, out / "part-constants.png", center));
  e.open_intro(Intro::Example);
  const auto formula = frame(e, *draw, out / "example-relu.png", {e.w / 2.f, e.h / 2.f - 73});
  const float minus = 218 + (draw->text_width("ReLU(1.5x ", Font::Constant) -
                             draw->text_width("ReLU(1.5x − 2)", Font::Constant) / 2) * 1.22f;
  const auto sign = bounds(formula, {minus, 79, draw->text_width("−", Font::Constant) * 1.22f, 22});
  check(sign.w >= 5 && sign.h <= 3 && std::abs(sign.center().y - 90) <= 2, "ReLU example lost its minus");
  e.action("intro-go");

  // Changing x=0 to x=3 should move no surrounding text.
  e.s.settings.reduced = true;
  e.s.start(puzzle_for("1-1"), e.w, e.h - kHeaderHeight);
  const auto& g = e.graph();
  e.apply(connect(g, {io_node(g, "x"), Side::Out, 0}, {io_node(g, "y"), Side::In, 0}).graph);
  const Pt input_tools{218, 90};
  auto zero = frame(e, *draw, out / "compare-zero.png", input_tools);
  auto compare = std::find_if(e.controls.begin(), e.controls.end(), [](const auto& c) { return c.id == "guide-compare"; });
  check(compare != e.controls.end() && compare->label == "Try x=0", "Missing comparison input");
  const auto switch_center = compare->box.center();
  const float cx = switch_center.x - input_tools.x;
  e.action("guide-compare");
  auto three = frame(e, *draw, out / "compare-three.png", input_tools);
  check(changed_pixels(zero, three, {cx + 20, kHeaderCenter - input_tools.y - 16, 18, 32}) > 10 &&
            !changed_pixels(zero, three, {cx - 43, kHeaderCenter - input_tools.y - 19, 63, 38}),
        "Switching inputs shifted the text next to the digit");
  const auto pin = e.screen(anchor(*e.graph().find(io_node(e.graph(), "x"))));
  const int at = e.s.sample;
  auto base = frame(e, *draw, out / "try-idle.png", pin);
  e.keyboard_focus = true;
  e.mouse_after_focus = false;
  e.focus = "guide-close";
  auto folded = frame(e, *draw, out / "try-focus.png", tools);
  pointer(e, SDL_EVENT_MOUSE_MOTION, switch_center);
  auto preview = frame(e, *draw, out / "try-preview.png", pin);
  auto hovering_switch = frame(e, *draw, out / "try-mouse.png", tools);
  e.keyboard_focus = false;
  auto mouse_only = frame(e, *draw, out / "try-only.png", tools);
  const Box help{-208, -88, 414, 60};
  check(changed_pixels(folded, hovering_switch, help) > 50 && !changed_pixels(hovering_switch, mouse_only, help),
        "Keyboard outline remained on the guide while previewing other inputs with the mouse");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, switch_center);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {470, 32});
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {470, 32});
  auto cancel = frame(e, *draw, out / "try-cancel.png", pin);
  check(e.s.sample == at && changed_pixels(base, preview, {-36,-36,72,72}) > 100 &&
            !changed_pixels(base, preview, {-11,-11,22,22}) &&
            !changed_pixels(base, cancel, {-36,-36,72,72}),
        "Preview must only tint the input rim, then release without changing the value");

  // A fractional text measurement must not blend the same label into adjacent pixels.
  for (int density : {1, 2}) {
    draw->resize_target(96 * density, 48 * density, density);
    draw->clear(kPaper);
    check(draw->acquire(), "No label target");
    draw->fixed_label("예시", {24, 24}, Font::Body, kInk);
    draw->fixed_label("예시", {72.125f, 24.125f}, Font::Body, kInk);
    const auto file = out / ("guide-label-" + std::to_string(density) + ".png");
    draw->capture_board(file.string(), 0, 0, 96, 48);
    draw->present({});
    check(draw->capture_written(), "Missing guide labels");
    const auto labels = read_frame(file);
    check(labels->w == 192 && labels->h == 96, "Unexpected label crop size");
    bounds(labels, {0, 0, 48, 48});
    for (int y = 0; y < labels->h; ++y)
      for (int x = 0; x < 96; ++x)
        check(std::abs(channel(*labels, x, y) - channel(*labels, x + 96, y)) <= 1, "Blurred guide label");
  }
}
void pickup_and_landing(const fs::path& out) {
  auto e = board();
  e.w = 1100;
  e.h = 720;
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto tool = [&](const std::string& id) {
    e.setup_controls();
    for (const auto& c : e.controls)
      if (c.id == id) return c;
    throw std::runtime_error("Missing " + id);
  };
  const auto initial = e.graph();
  const auto add = tool("part-1");
  const auto p = add.box.center();
  const Pt center{p.x, e.h - 90.f};
  check(add.number_key == 2, "Wrong shortcut for addition");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, p);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {p.x + 4, p.y});
  check(e.armed && e.pickup_slot == add.box && e.graph() == initial, "Minor click wobble cancelled pickup");
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  check(e.armed && e.graph() == initial, "Enter placed a hidden preview at screen center");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, p);
  auto sample = [&](float y, const char* name) {
    pointer(e, SDL_EVENT_MOUSE_MOTION, {p.x, y});
    e.tray_frame = SDL_GetTicksNS() - 120000000;
    e.pick_at = SDL_GetTicksNS() - 200000000;
    return frame(e, *draw, out / name, center);
  };
  // The same plus should grow continuously through the edge of the tray.
  float edge = e.tray_box().y;
  auto press = sample(p.y, "part-press.png");
  sample(std::lerp(p.y, edge, .25f), "part-early.png");
  check(e.displayed_pickup && e.displayed_pickup->expansion > .24f && e.displayed_pickup->expansion < .4f,
        "Expansion bunched up at the tray edge");
  auto rising = sample((p.y + edge) / 2, "part-rising.png");
  auto lip = sample(edge, "part-edge.png");
  auto held = sample(edge - 1, "part-held.png");
  auto ink = [](const Surface& pixels) {
    int total = 0;
    for (int y = 0; y < pixels->h; ++y)
      for (int x = pixels->w / 2 - 80; x < pixels->w / 2 + 80; ++x) total += channel(*pixels, x, y) < 100;
    return total;
  };
  check(ink(press) > 2000 && ink(rising) > ink(press) * 2 && ink(lip) > ink(rising),
        "Pickup disappeared or jumped to full size inside the tray");
  check(!changed_pixels(lip, held, {-64, -62, 128, 134}), "Pickup jumped at the tray boundary");
  check(e.graph() == initial && tool("part-1") == add, "Pickup changed inventory or target");
  auto expected = e.placement_point(e.mouse);
  check(e.on_board(e.screen(expected)), "Grid snapped a valid drop under the toolbar");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, e.mouse);
  auto id = e.node_id;
  const auto* placed = e.graph().find(id);
  check(placed && placed->x == expected.x && placed->y == expected.y && !tool("part-1").enabled,
        "Drop missed its preview or did not consume exactly one piece");
  auto landed = frame(e, *draw, out / "part-landed.png", center, 29);
  check(channel(*landed, landed->w / 2, landed->h / 2 + 70) < 100, "Tray cut off the landing");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, e.screen(expected));
  check(e.gesture == Gesture::Move && e.piece_motion.at(id).phase == PieceMotion::Lift,
        "Re-grab retained old landing");
  e.cancel();
  e.undo();
  check(e.graph() == initial && e.s.history.can_redo() && tool("part-1") == add, "Pickup undo lost stock");
  drag(e, p, {p.x, e.h - 8.f});
  check(!e.armed && e.graph() == initial && e.s.history.can_redo(), "Placed under the bottom of the tray");
  const auto camera = e.s.camera;
  e.zoom({550, 360}, 1.8 / camera.z);
  for (bool right : {false, true}) {
    const auto tools = right ? e.inspection_box() : e.history_box();
    const Pt crop{right ? e.w - 218.f : 218.f, center.y};
    const Box area{tools.x - crop.x, tools.y - crop.y, tools.w, tools.h};
    auto before = frame(e, *draw, out / (right ? "cases-rest.png" : "undo-rest.png"), crop);
    pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, p);
    pointer(e, SDL_EVENT_MOUSE_MOTION, {right ? tools.x - 32 : tools.x + tools.w + 32, tools.center().y});
    auto carrying = frame(e, *draw, out / (right ? "cases-drag.png" : "undo-drag.png"), crop);
    check(e.armed && !changed_pixels(before, carrying, area), "Oversize pickup obscured a fixed control");
    e.key(SDLK_Z, SDL_KMOD_GUI);
    check(!e.armed && e.returning && e.graph() == initial && e.s.history.can_redo(),
          "Undo while carrying changed history");
    auto back = frame_at(e, *draw, out / (right ? "cases-return.png" : "undo-return.png"), crop,
                         e.returning->start + 16000000);
    check(!changed_pixels(before, back, area), "A returning piece covered a fixed control");
    e.cancel();
  }
  e.s.camera = camera;
  e.key(SDLK_2, SDL_KMOD_NONE);
  check(e.key_drop && e.armed && e.armed->kind == Kind::Add, "Number key disagreed with picker");
  pointer(e, SDL_EVENT_MOUSE_MOTION, p);
  check(!e.key_drop && !e.keyboard_focus && e.armed, "Mouse failed to take over from keyboard placement");
  e.key(SDLK_LEFT, SDL_KMOD_NONE);
  check(e.key_drop && e.keyboard_focus, "Arrows did not resume placement");
  click(e, tool("dock").box.center());
  check(!e.armed && e.s.drawer && e.s.history.can_redo(), "Folder click left an invisible pickup");

  e.s.library.push_back({"연결", "1-3", make_board(neuron()), 1, 1});
  e.dock_motion.sample(true, true, SDL_GetTicksNS());
  auto card = tool("chip-0").box.center();
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, card);
  e.setup_controls();
  Pt quick{card.x, card.y - 30};
  check(e.dock_box().has(quick) && e.placement_area(quick), "A folding drawer blocked the drop");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, quick);
  check(!e.armed && !e.s.drawer && e.graph().nodes.back().circuit, "Fast library drop was discarded");

  e.s.start(neuron(), e.w, e.h - kHeaderHeight);
  e.arm(0, false);
  e.place({383, 387});
  auto number = e.node_bounds(*e.graph().find(e.node_id));
  e.arm(0, false);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {445, 555});
  auto preview = e.preview_bounds(e.placement_point(e.mouse));
  auto tip = e.stock_tip(preview, draw->text_width(e.place_shortfall(), Font::Small) + 18);
  check(!e.place_shortfall().empty() && !tip.overlaps(number) && !tip.overlaps(preview) &&
            !tip.overlaps(e.tray_box()),
        "Shortage covered a constant or the tray");
  e.cancel();
  e.s.settings.reduced = true;
  drag(e, tool("part-1").box.center(), {676, 388});
  check(!e.armed && e.graph().find(e.node_id), "Reduced-motion drop failed");
  auto at = e.screen(anchor(*e.graph().find(e.node_id)));
  auto immediate = frame(e, *draw, out / "drop-reduced.png", at, 0);
  auto still = frame(e, *draw, out / "drop-reduced-rest.png", at, 200);
  check(!changed_pixels(immediate, still, {-155, -90, 310, 180}), "Reduced motion kept a landing effect");
}
void moving_stock_label(const fs::path& out) {
  auto e = board();
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  const Pt target{600, 462};
  for (bool shortage : {false, true}) {
    e.mouse = {600, 712};
    e.arm(1, false);
    e.move(target, e.pick_at + 80000000);
    const auto reason = e.place_shortfall();
    check(shortage == !reason.empty(), "Stock label fixture has wrong inventory");
    auto text = shortage ? reason : std::string(part_name(Kind::Add, e.s.settings.language));
    auto tip = e.stock_tip(e.preview_bounds(e.placement_point(target)), draw->text_width(text, Font::Small) + 18);
    auto shot = [&](const char* name, Uint64 ms) {
      return frame_at(e, *draw, out / ((shortage ? "warning-" : "stock-") + std::string(name) + ".png"),
                      tip.center(), e.drag_at + ms * 1000000);
    };
    const auto speed = e.drag_speed;
    e.drag_speed = 0;
    auto lifting = shot("lift", 0);
    // Keep travelling after the pickup delay so speed and age are tested independently.
    e.drag_at = e.pick_at + 200000000;
    e.drag_speed = speed;
    auto fast = shot("fast", 0);
    e.s.settings.reduced = true;
    auto reduced = shot("reduced", 1);
    e.s.settings.reduced = false;
    auto still = shot("still", 220);
    e.cancel();
    auto empty = shot("empty", 240);
    const Box label{-tip.w / 2, -12, tip.w, 24};
    check(changed_pixels(still, empty, label) > 50 && !changed_pixels(still, reduced, label) &&
              !changed_pixels(fast, shortage ? still : empty, label) && !changed_pixels(lifting, fast, label),
          "Fast travel flashed a reservation or hid a warning, stationary or reduced-motion label");
    if (!shortage) {
      e.arm(1, false);
      e.place({930, 340});
    }
  }
}
void board_motion(const fs::path& out) {
  auto e = board();
  auto g = e.graph();
  auto id = part(g, Kind::Add, 620, 350);
  e.s.history = History(g);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  const Pt at = e.screen(anchor(*g.find(id)));
  const auto start = SDL_GetTicksNS() - 200000000;
  auto shot = [&](const char* name, Uint64 ms) {
    return frame_at(e, *draw, out / name, at, start + ms * 1000000);
  };
  auto rest = shot("hover-rest.png", 0);
  pointer(e, SDL_EVENT_MOUSE_MOTION, at);
  auto enter = shot("hover-start.png", 10);
  auto over = shot("hover-held.png", 100);
  const Box body{-52, -68, 104, 136};
  check(!changed_pixels(rest, enter, body) && changed_pixels(rest, over, body) > 50,
        "Hover jumped on entry or never lifted");
  const auto hover = e.piece_motion.at(id);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {at.x - 160, at.y});
  shot("hover-leave.png", 110);
  const auto leaving = e.piece_motion.at(id);
  pointer(e, SDL_EVENT_MOUSE_MOTION, at);
  shot("hover-return.png", 130);
  const auto back = e.piece_motion.at(id);
  check(leaving.from.stretch.y == hover.sample(leaving.start).stretch.y && back.from.stretch.y > 1 &&
            back.from.stretch.y == leaving.sample(back.start).stretch.y,
        "Crossing the edge of a gate restarted its hover");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, at);
  auto& held = e.piece_motion.at(id);
  check(held.phase == PieceMotion::Lift && held.from.stretch.y == back.sample(held.start).stretch.y &&
            held.sample(held.start + 16000000).stretch.y >= held.from.stretch.y,
        "Pressing the gate shrank the hovered body");
  held.start -= 160000000;
  const Pt nearby{at.x + 12, at.y};
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, nearby);
  const auto small = e.piece_motion.at(id);
  e.undo();
  check(e.piece_motion.at(id).strength == small.strength, "Undo exaggerated a small correction");
  e.undo(true);
  check(e.piece_motion.at(id).strength == small.strength, "Redo exaggerated a small correction");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, nearby);
  e.piece_motion.at(id).start -= 160000000;
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {nearby.x + 190, at.y});
  const auto large = e.piece_motion.at(id);
  auto height = [](const PieceMotion& m, Uint64 ms) { return m.sample(m.start + ms * 1000000).stretch.y; };
  check(height(small, 16) > 1.01f && height(small, 40) > .98f && height(small, 40) < 1 &&
            height(large, 16) > .96f && height(large, 36) < .93f && height(large, 96) > 1.02f &&
            height(large, 175) == 1 && height(small, 175) == 1,
        "Landing lost its two-frame compression, travel sensitivity or rebound");
  e.s.settings.reduced = true;
  e.reset_selection();
  shot("hover-reduced.png", 250);
  check(e.piece_motion.empty(), "Reduced motion retained the moving gate or its hover");
}
void drag_timing() {
  auto tilt = [](int interval) {
    auto e = board();
    auto g = e.graph();
    auto id = part(g, Kind::Add, 620, 350);
    e.s.history = History(g);
    const Pt at = e.screen(anchor(*g.find(id)));
    pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, at);
    const auto start = e.drag_at;
    for (int ms = interval; ms <= 48; ms += interval) {
      SDL_Event event{};
      event.type = SDL_EVENT_MOUSE_MOTION;
      event.motion.timestamp = start + ms * 1000000;
      event.motion.x = at.x + ms;
      event.motion.y = at.y;
      dispatch_input(e, event, SDL_KMOD_NONE);
    }
    return e.pickup_pose(start + 48000000).tilt;
  };
  const auto slow = tilt(16);
  check(slow > .02f && std::abs(tilt(8) - slow) < .00001f && std::abs(tilt(1) - slow) < .00001f,
        "Batching identical mouse travel changed the lean of the piece");
}
void interrupted_pickups(const fs::path& out) {
  auto e = board();
  e.w = 1100;
  e.h = 720;
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto button = [&](int key) {
    e.setup_controls();
    for (auto& c : e.controls)
      if (c.number_key == key) return c.box.center();
    throw std::runtime_error("Missing piece shortcut");
  };
  const auto initial = e.graph();
  const Pt plus = button(2), sub = button(1), spot{519, 391};
  const auto center = e.screen(e.placement_point(spot));
  auto escape = [&] { e.key(SDLK_ESCAPE, SDL_KMOD_NONE); };
  // Never invent an image for a press that was cancelled before a frame could be presented.
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, plus);
  escape();
  check(!e.armed && !e.returning && e.graph() == initial, "Same-frame cancellation left a phantom");
  drag(e, plus, spot);
  e.undo();
  // A fast downward flick can overshoot the visible tray without reaching the window edge.
  const Pt margin{plus.x, e.h - 3.f};
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, plus);
  pointer(e, SDL_EVENT_MOUSE_MOTION, margin);
  frame(e, *draw, out / "cancel-margin.png", {plus.x, e.h - 90.f});
  check(!e.placement_area(margin) && e.displayed_pickup && e.displayed_pickup->center.y < margin.y,
        "The pickup vanished in the bottom margin");
  const auto edge = *e.displayed_pickup;
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, margin);
  check(e.returning && !e.armed && e.graph() == initial && e.s.history.can_redo(),
        "Dropping below the tray lost the return or committed a node");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, plus);
  escape();
  check(e.returning && e.returning->from.center.y == edge.center.y && e.returning->from.scale == edge.scale,
        "A second cancellation between frames erased the last visible pickup");
  frame_at(e, *draw, out / "cancel-margin-home.png", {plus.x, e.h - 90.f}, e.returning->start + 200000000);
  check(!e.returning && !e.displayed_pickup && e.s.history.can_redo(), "The margin retained a ghost");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, plus);
  pointer(e, SDL_EVENT_MOUSE_MOTION, spot);
  auto held = frame(e, *draw, out / "cancel-held.png", center);
  escape();
  check(!e.armed && e.returning && e.held_parts().empty() && e.graph() == initial && e.s.history.can_redo(),
        "Escape delayed cancellation until the piece returned");
  const auto start = e.returning->start;
  auto first = frame_at(e, *draw, out / "cancel-start.png", center, start);
  check(!changed_pixels(held, first, {-134, -86, 268, 172}), "Returned piece did not start where it was held");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, spot);
  const Pt midway{center.x, center.y + 126};
  auto flying = frame_at(e, *draw, out / "cancel-return.png", midway, start + 50000000);
  check(e.returning && e.displayed_pickup && e.displayed_pickup->center.y > center.y &&
            e.displayed_pickup->scale < e.s.camera.z && e.graph() == initial && e.s.history.can_redo(),
        "Late mouse-up placed the returning piece or its return did not advance");
  const auto caught = *e.displayed_pickup;
  // Keep the test independent of the time to read pixels back from Metal.
  e.returning->start = SDL_GetTicksNS() - 50000000;
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, plus);
  auto caught_frame = frame_at(e, *draw, out / "cancel-catch.png", midway, e.pick_at);
  check(e.armed && !e.returning && e.displayed_pickup && e.displayed_pickup->scale == caught.scale &&
            e.displayed_pickup->center.x == caught.center.x && e.displayed_pickup->center.y == caught.center.y,
        "Catching a returning piece reset the image");
  check(!changed_pixels(flying, caught_frame, {-75, -28, 130, 56}), "Re-grab skipped a visible pose");
  pointer(e, SDL_EVENT_MOUSE_MOTION, {plus.x, plus.y - 15});
  frame_at(e, *draw, out / "cancel-lift.png", midway, e.pick_at + 16666667);
  check(e.displayed_pickup && e.displayed_pickup->scale > .9f * caught.scale,
        "Fast re-grab collapsed to the tray icon before expanding");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, spot);
  auto id = e.node_id;
  check(!e.armed && e.graph().find(id) && e.graph().operation_count() == 1 && !e.returning,
        "Immediate placement while returning lost the release");
  // Grab at the deepest part of the landing and compare both sides at exactly the input time.
  e.piece_motion.at(id).start = SDL_GetTicksNS() - 33000000;
  const auto landed = e.piece_motion.at(id);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, center);
  const auto lift = e.piece_motion.at(id);
  auto a = landed.sample(lift.start), b = lift.sample(lift.start);
  check(lift.phase == PieceMotion::Lift && a.stretch.x == b.stretch.x && a.stretch.y == b.stretch.y &&
            a.shadow == b.shadow && a.tilt == b.tilt && a.opacity == b.opacity,
        "Immediate re-grab reset the body's stretch, tilt, ink or shadow");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, {center.x + 32, center.y});
  const auto second = e.piece_motion.at(id);
  a = lift.sample(second.start, e.pickup_pose(second.start).tilt);
  b = second.sample(second.start);
  check(second.phase == PieceMotion::Land && a.stretch.x == b.stretch.x && a.stretch.y == b.stretch.y &&
            a.shadow == b.shadow && a.tilt == b.tilt && a.opacity == b.opacity,
        "Dropping a moving piece snapped its shape");

  drag(e, sub, {331, 289});
  auto first_sub = e.node_id;
  drag(e, sub, {736, 479});
  check(e.piece_motion.size() == 3 && e.piece_motion.at(id).start == second.start &&
            e.piece_motion.at(first_sub).phase == PieceMotion::Land && e.stock_times.at(Kind::Sub).size() == 2,
        "A fast placement replaced another piece's landing or stock flash");
  const auto last = e.piece_motion.at(e.node_id).start;
  e.stock_times.at(Kind::Sub)[1] = last - 90000000;
  auto ticks = frame_at(e, *draw, out / "rapid-stock.png", {sub.x, e.h - 90.f}, last + 45000000);
  check(channel(*ticks, ticks->w / 2 - 16, ticks->h / 2 + 114) + 50 <
            channel(*ticks, ticks->w / 2 + 16, ticks->h / 2 + 114),
        "Two stock marks spent at different times faded together");
  const auto kept = e.stock_times.at(Kind::Sub)[1];
  e.undo();
  check(e.stock_times.at(Kind::Sub) == std::vector<Uint64>{kept} &&
            e.piece_motion.at(first_sub).phase == PieceMotion::Land,
        "Undo interrupted the earlier placement");
  e.undo(true);
  check(e.stock_times.at(Kind::Sub).size() == 2 && e.stock_times.at(Kind::Sub).back() == kept,
        "Redo spent the wrong stock mark");
  pointer(e, SDL_EVENT_MOUSE_MOTION, {300, 150});  // Do not hover the restored gate.
  frame_at(e, *draw, out / "rapid-rest.png", center, e.stock_times.at(Kind::Sub).front() + 200000000);
  check(e.piece_motion.empty() && e.stock_times.at(Kind::Sub).empty(), "Completed animations kept running");

  // A second, different piece must have exclusive input even while the first is fading.
  e.undo();
  e.undo();
  auto before = e.graph();
  click(e, sub);
  pointer(e, SDL_EVENT_MOUSE_MOTION, spot);
  frame(e, *draw, out / "cancel-click.png", center);
  SDL_Event event{};
  event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  event.button.button = SDL_BUTTON_RIGHT;
  event.button.timestamp = SDL_GetTicksNS();
  event.button.x = spot.x;
  event.button.y = spot.y;
  dispatch_input(e, event, SDL_KMOD_NONE);
  check(!e.armed && e.returning && e.graph() == before, "Right click retained the pickup");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, button(3));
  check(e.armed && e.armed->kind == Kind::Relu && e.returning && !e.pickup_start,
        "Switching pieces inherited the previous grip");
  frame_at(e, *draw, out / "cancel-switch.png", center, e.pick_at + 50000000);
  check(!e.returning && e.armed && e.held_parts() == std::map<Kind, int>{{Kind::Relu, 1}},
        "The first return outlived the next pickup");
  event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  dispatch_input(e, event, SDL_KMOD_NONE);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, spot);
  check(!e.armed && !e.returning && !e.displayed_pickup && e.graph() == before && e.s.history.can_redo(),
        "Focus loss retained a stale pickup");
  e.s.settings.reduced = true;
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, sub);
  pointer(e, SDL_EVENT_MOUSE_MOTION, spot);
  frame(e, *draw, out / "cancel-reduced-hold.png", center);
  escape();
  check(!e.returning && !e.armed && e.graph() == before, "Reduced motion replayed cancellation");
}
void layout_and_fit() {
  for (int width : {1100, 1130, 1200, 1280, 1366, 1440, 1600, 1920})
    for (int height : {720, 800, 900, 1080})
      for (const auto& puzzle : campaign())
        for (int stage : {0, 1, 2})
          for (bool open : {false, true})
            for (bool guide : {false, true}) {
              auto e = board();
              e.w = width;
              e.h = height;
              e.s.start(puzzle, width, height - kHeaderHeight);
              e.s.settings.reduced = true;
              e.s.drawer = open;
              e.s.guide = guide;
              for (int i = 0; i < 5; ++i)
                e.s.library.push_back({std::to_string(i), "1-3", make_board(neuron()), e.s.next_definition++, 1});
              if (puzzle.id == "1-3" || puzzle.id == "2-2") {
                auto g = e.graph();
                e.node_id = part(g, Kind::Relu, 420, 210);
                e.selection = {e.node_id};
                e.s.history = History(g);
              }
              if (stage) e.s.inspect();
              if (stage == 2) e.action("trace");
              e.setup_controls();
              auto left = e.history_box(), mid = e.dock_box(), right = e.inspection_box();
              check(!left.overlaps(mid) && !right.overlaps(mid) && left.center().y == right.center().y &&
                        mid.center().x == width / 2.f,
                    "Toolbar groups overlap or lost their anchors");
              check(!e.on_board(left.center()) && !e.on_board(right.center()) && !e.on_board(mid.center()),
                    "Toolbar padding leaked into the editable board");
              for (size_t i = 0; i < e.controls.size(); ++i) {
                auto b = e.controls[i].box;
                check(b.x >= 0 && b.y >= 0 && b.x + b.w <= width && b.y + b.h <= height,
                      "Control outside the viewport");
                for (size_t j = 0; j < i; ++j) check(!b.overlaps(e.controls[j].box), "Overlapping controls");
              }
            }

  auto e = board();
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  auto g = e.graph();
  auto n = part(g, Kind::Add, 770, 500);
  e.s.history = History(g);
  e.s.library.push_back({"회로", "1-3", make_board(neuron()), 1, 1});
  e.s.drawer = true;
  SDL_Event resize{};
  resize.type = SDL_EVENT_WINDOW_RESIZED;
  resize.window.data1 = 1100;
  resize.window.data2 = 720;
  dispatch_input(e, resize, SDL_KMOD_NONE);
  auto visible = [&] {
    auto b = e.circuit_bounds(e.graph());
    return b.x >= 0 && b.y >= kHeaderHeight && b.x + b.w <= e.w && b.y + b.h <= e.dock_box(true).y;
  };
  check(visible(), "Shrinking the window lost an output or hid a gate under the library");
  e.s.camera = {-700, -80, 1.8};
  resize.window.data2 = 800;
  dispatch_input(e, resize, SDL_KMOD_NONE);
  resize.window.data2 = 720;
  dispatch_input(e, resize, SDL_KMOD_NONE);
  check(e.s.camera.x == -700 && e.s.camera.z == 1.8, "Resize displaced an intentional close-up");
  e.key(SDLK_F, SDL_KMOD_NONE);
  check(visible(), "Fit ignored the expanded drawer");
  e.s.inspect();
  e.action("trace");
  e.playback->select(e.graph(), n);
  int step = e.playback->step;
  e.s.camera.x += 1000;
  e.key(SDLK_F, SDL_KMOD_NONE);
  check(visible() && e.playback && e.playback->step == step && e.playback->node == n, "Fit lost the probe");
  e.close_playback();
  e.mouse = {44, 204};
  e.key(SDLK_1, SDL_KMOD_NONE);
  auto at = e.placement_point(e.drop_point());
  auto preview = e.preview_bounds(at);
  check(preview.x >= 11 && preview.y >= kHeaderHeight + 11, "Initial keyboard ghost already clipped");
  pointer(e, SDL_EVENT_MOUSE_MOTION, e.mouse);
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  check(!e.armed && e.graph().nodes.back().x == at.x, "First Return disagreed with the fitted preview");
}
void stacked_pins() {
  auto e = board();
  auto g = e.graph();
  part(g, Kind::Relu, 510, 300);
  auto top = part(g, Kind::Relu, 510, 300);
  e.s.history = History(g);
  auto p = [&](Side side) { return port(*g.find(top), side); };
  click(e, e.screen(p(Side::Out)));
  check(e.draft && e.draft->fixed.node == top, "Picked the covered output");
  e.cancel();
  click(e, e.screen(port(*g.find(io_node(g, "a")), Side::Out)));
  auto target = e.snap_port(p(Side::In));
  check(target && target->node == top, "Preview targeted the covered input");
  click(e, e.screen(p(Side::In)));
  check(!e.draft && e.graph().edges.back().to.node == top, "Wire attached under the visible gate");
}
void concurrent_edits(const fs::path& out) {
  auto e = board();
  auto g = e.graph();
  const auto a = part(g, Kind::Add, 590, 355), b = part(g, Kind::Relu, 930, 355);
  e.s.history = History(g);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto connect_pin = [&](const char* input, int slot) {
    drag(e, e.screen(port(*g.find(io_node(g, input)), Side::Out)), e.screen(port(*g.find(a), Side::In, slot)));
    return e.plugged;
  };
  auto top = connect_pin("a", 0), bottom = connect_pin("b", 1);
  check(top && bottom && top != bottom && e.connections.contains(top) && e.connections.contains(bottom),
        "Second connection cancelled the first pulse");
  e.clear_cable_motion();
  auto start = SDL_GetTicksNS();
  e.connections[top] = {start};
  e.connections[bottom] = {start + 75000000};
  auto mid = e.screen(path(e.graph(), e.graph().edges.front()).mid);
  auto pulse = frame_at(e, *draw, out / "two-wires.png", mid, start + 102500000);
  auto after = frame_at(e, *draw, out / "wire-tail.png", mid, start + 220000000);
  check(changed_pixels(pulse, after, {-6, -6, 12, 12}) > 12 && !e.connections.contains(top) &&
            e.connections.contains(bottom),
        "Wire pulses did not finish independently");
  e.inspect();
  check(e.connections.empty() && e.plugged == bottom,
        "Check mixed the echo and signal or forgot the last edit");

  auto erase = [&](NodeId id) {
    e.node_id = id;
    e.selection = {id};
    e.remove();
  };
  erase(a);
  erase(b);
  check(e.removed.size() == 2 && !e.graph().operation_count(), "Deleting another gate cut off the previous one");
  start = SDL_GetTicksNS();
  e.removed.at(a).motion.start = start - 60000000;
  e.removed.at(b).motion.start = start;
  const Pt center = e.screen(anchor(*g.find(a)));
  auto both = frame_at(e, *draw, out / "two-removals.png", center, start + 10000000);
  auto first_gone = frame_at(e, *draw, out / "first-removal-end.png", center, start + 100000000);
  check(!e.removed.contains(a) && e.removed.contains(b) &&
            changed_pixels(both, first_gone, {-60, -60, 120, 120}) > 1000,
        "Deletion snapshots did not finish independently");
  auto& fading = e.removed.at(b).motion;
  fading.start = SDL_GetTicksNS() - 70000000;
  const auto previous = fading;
  e.undo();
  const auto landing = e.piece_motion.at(b);
  const auto old = previous.sample(landing.start), restored = landing.sample(landing.start);
  check(e.graph().find(b) && !e.removed.contains(b) && old.opacity == restored.opacity &&
            old.stretch.x == restored.stretch.x,
        "Undo restarted an interrupted deletion at full size");
  e.undo();
  check(e.graph().find(a) && e.piece_motion.at(b).start == landing.start, "Undo reset an unrelated landing");
  e.undo(true);
  check(e.removed.contains(a) && !e.graph().find(a), "Redo skipped the removal");
  e.inspect();
  e.action("trace");
  check(e.playback && e.removed.empty() && e.piece_motion.empty() && e.moving_cables.empty(),
        "A paused trace kept animations from a previous edit");
}
void signal_motion(const fs::path& out) {
  auto e = board();
  e.s.guide = false;  // Standard inspection and playback timing.
  auto g = e.graph();
  const auto relu = part(g, Kind::Relu, 620, 350);
  g = connect(g, {io_node(g, "a"), Side::Out, 0}, {relu, Side::In, 0}).graph;
  g = connect(g, {relu, Side::Out, 0}, {io_node(g, "hi"), Side::In, 0}).graph;
  e.s.history = History(g);
  const auto begin = SDL_GetTicksNS();
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  const Pt at = e.screen(port(*g.find(relu), Side::Out));
  // Compare the first and next activation on a fresh renderer without image writes.
  // Offscreen presentation waits for Metal. These are diagnostics, not display latency.
  auto render_ms = [&] {
    check(draw->acquire(), "No Metal target for ReLU activation");
    const auto t = SDL_GetTicksNS();
    e.render(*draw, t);
    draw->present({});
    return (SDL_GetTicksNS() - t) / 1e6;
  };
  e.sample(3);  // a < 0
  render_ms();
  const double ready = (SDL_GetTicksNS() - begin) / 1e6;
  e.sample(0);  // a > 0
  const double first = render_ms();
  e.sample(3);
  render_ms();
  e.sample(0);
  const double next = render_ms();
  std::printf("ReLU offscreen activation (ms) ready=%.3f first=%.3f next=%.3f\n", ready, first, next);
  e.inspect();
  const auto start = *e.last_check * 1000000;
  auto shot = [&](const char* name, Uint64 ms) {
    return frame_at(e, *draw, out / name, at, start + ms * 1000000);
  };
  // Look above and below the wire. The spring's second positive lobe must not re-light the socket.
  auto lit = shot("signal-on.png", 120 + 43);
  auto late = shot("signal-tail.png", 120 + 196);
  auto rest = shot("signal-end.png", 900);
  for (float top : {-22.f, 7.f}) {
    const Box arc{-7, top, 14, 15};
    check(changed_pixels(lit, rest, arc) > 10 && !changed_pixels(late, rest, arc),
          "Socket flashed again during the gate's recoil");
  }
  e.action("trace");
  check(e.playback.has_value(), "Cannot open trace during motion test");
  const double transport = render_ms();
  std::printf("Playback controls offscreen (ms) first=%.3f next=%.3f\n", transport, render_ms());
  auto& trace = *e.playback;
  trace.toggle(start + 1000000000);
  auto live = shot("trace-live.png", 1500);
  trace.toggle(start + 1500000000);
  auto paused = shot("trace-paused.png", 1900);
  trace.toggle(start + 2000000000);
  auto resumed = shot("trace-resumed.png", 2000);
  auto later = shot("trace-advanced.png", 2190);
  const Box gate{-175, -68, 355, 118};
  check(!changed_pixels(live, paused, gate) && !changed_pixels(paused, resumed, gate) &&
            changed_pixels(live, later, gate) > 100,
        "Pausing changed the visible gate, socket pulse or wire packet");
  // At the same age the ink should match, while the packet travels at the selected speed.
  auto pulse = [&](float speed, Uint64 ms, const char* name) {
    trace.seek(1);
    trace.speed = speed;
    trace.toggle(start + ms * 1000000);
    return shot(name, ms + 35);
  };
  auto fast = pulse(2, 2500, "trace-fast.png");
  auto normal = pulse(1, 2800, "trace-normal.png");
  auto slow = pulse(.5f, 3100, "trace-slow.png");
  auto settled = shot("trace-settled.png", 3340);
  const Box body{-112, -68, 106, 118};
  check(!changed_pixels(fast, normal, body) && !changed_pixels(normal, slow, body) &&
            changed_pixels(slow, settled, body) > 100 && changed_pixels(slow, fast, {20, -65, 190, 125}) > 5,
        "Playback speed stretched the spring or stopped affecting the travelling signal");
}
// Count success calls from the render loop without opening an audio device.
struct PassMonitor final : Platform {
  int strikes = 0, misses = 0, lifts = 0;
  std::vector<std::string> layers;
  void play(const std::string& name) override {
    if (name == "pass") ++strikes;
    if (name == "miss") ++misses;
    if (name == "plug") ++lifts;
    if (name.starts_with("layer")) layers.push_back(name);
  }
  void panel(const PanelModel&) override {}
  void field(Box, const std::string&, float) override {}
  void move_field(Box, float) override {}
  void blur_field() override {}
  void dismiss() override {}
  void export_png(const std::string&) override {}
  bool reduce_motion() override { return false; }
  void accessibility(const std::vector<Control>&) override {}
};

void first_counterexample(const fs::path& out) {
  PassMonitor monitor;
  auto e = board();
  e.s.start(puzzle_for("2-1"), e.w, e.h - kHeaderHeight);
  e.platform = &monitor;
  e.s.settings.sound = true;
  const auto minus = e.graph().edges[2].from.node, relu = e.graph().edges[2].to.node;
  const auto add = e.graph().edges[3].to.node, hi = io_node(e.graph(), "hi");
  const PortRef socket{add, Side::In, 0};
  e.apply(connect(e.graph(), {minus, Side::Out, 0}, socket).graph);
  const auto wrong = e.graph();
  const auto wire = wrong.edge_into(socket)->id;
  auto d = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto now = [&] { return e.last_check ? *e.last_check * 1000000 : e.guide_started; };
  const auto plus = e.screen(anchor(*wrong.find(add)));
  auto shot = [&](int ms, const char* name, Pt center) {
    return frame_at(e, *d, out / name, center, now() + Uint64(ms) * 1000000);
  };
  auto printed = [&](NodeId id) {
    const auto live = evaluate(e.graph(), e.s.puzzle.cases[e.s.sample].inputs);
    return e.printed_values(live, id).node.at(id);
  };
  auto sum = [&] {
    const auto live = evaluate(e.graph(), e.s.puzzle.cases[e.s.sample].inputs);
    return e.gate_formula(*wrong.find(add), e.printed_values(live, add), nullptr, 3);
  };
  e.focus = "board";
  e.keyboard_focus = true;
  e.board_node = relu;
  e.board_slot = input_count(*wrong.find(relu));
  const auto key_at = e.detail_box(*wrong.find(relu), e.screen(*e.board_point()).x, 240, 26).center();
  auto focus = frame(e, *d, out / "exchange-key-initial.png", key_at);
  e.inspect();
  check(e.s.verdict && e.s.verdict->passed == 3 && e.s.sample == 1 && e.s.current() &&
            e.exchange && e.cascade && e.cascade->values.node.at(hi) == 1, "Inspection waited for the animation");
  const Pt inputs{218, e.screen(anchor(*wrong.find(io_node(wrong, "a")))).y + 85};
  auto start = shot(0, "exchange-start.png", inputs);
  auto crossing = shot(260, "exchange-crossing.png", inputs);
  check(changed_pixels(start, crossing, {-202,-87,92,168}) > 200 &&
            monitor.layers.empty() && printed(minus) == 2 && printed(relu) == 2 && printed(hi) == 3,
        "The case jumped straight to the failing circuit");
  e.inspect();
  shot(519, "exchange-landing.png", inputs);
  check(e.exchange && monitor.layers.empty() && e.sounded_layer == -1, "Checking twice restarted or skipped the handoff");
  shot(520, "exchange-inputs.png", inputs);
  check(monitor.layers.size() == 1 && printed(minus) == 2 && sum() == "1 + 2 = 3", "Subtraction fired with the inputs");
  auto upstream = shot(1160, "exchange-minus.png", key_at);
  check(monitor.layers.size() == 2 && printed(minus) == -2 && printed(relu) == 2 &&
            sum() == "1 + 2 = 3" && printed(hi) == 3, "Subtraction and ReLU changed on the same frame");
  auto split = shot(1800, "exchange-split.png", key_at);
  const Box key_label{-125,-13,250,26};
  check(!changed_pixels(focus, upstream, key_label) && changed_pixels(upstream, split, key_label) > 20,
        "Keyboard focus revealed ReLU before the signal arrived");
  e.keyboard_focus = false;
  e.focus.clear();
  check(monitor.layers.size() == 3 && printed(relu) == 0 && sum() == "3 + (−2) = 1" &&
            printed(hi) == 3 && !monitor.misses, "The sum changed early or the ReLU branch disappeared");
  const Pt result{e.w - 218.f, e.screen(anchor(*wrong.find(hi))).y};
  auto waiting = shot(2439, "exchange-before-hit.png", result);
  check(!monitor.misses && printed(hi) == 3, "The miss led the signal");
  auto hit = shot(2440, "exchange-hit.png", result);
  shot(2500, "exchange-steady.png", result);
  check(monitor.misses == 1 && !monitor.strikes && printed(hi) == 1 &&
            changed_pixels(waiting, hit, {113,-44,84,88}) > 100, "The output and the miss lost contact");

  // A short press can read the original wire, even while the error is settling.
  const Pt tap = e.screen(port(*wrong.find(add), Side::In));
  auto idle = shot(2820, "socket-idle.png", tap);
  pointer(e, SDL_EVENT_MOUSE_MOTION, tap);
  auto hover = shot(2820, "socket-hover.png", tap);
  check(!changed_pixels(idle, hover, {-54,-42,81,48}), "A hover value obscured the highlighted square");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, tap);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {tap.x - 4, tap.y + 2});
  auto press = shot(2820, "socket-press.png", tap);
  check(!changed_pixels(hover, press, {-209,-83,265,126}) && !e.edge_id && e.holding_socket() &&
            e.showing_result() && !monitor.lifts, "A slight wobble unplugged a wire or blinked the cue");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, tap);
  check(e.graph() == wrong && e.edge_id == wire && !monitor.lifts, "Reading a wire played the pickup sound");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, tap);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {tap.x - 8, tap.y});
  shot(2836, "socket-pull.png", plus);
  check(monitor.lifts == 1 && e.draft && e.draft->grip() == socket && !e.showing_result() &&
            !e.exchange && !e.cascade, "A real pull did not stop the previous wave");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, tap);
  check(e.showing_result() && e.graph() == wrong, "Escape lost the previous result");
  e.inspect();
  check(!e.exchange && e.s.sample == 1, "An already failing input swapped places");
  e.sample(0);
  e.action("guide-compare");
  auto forward = shot(170, "exchange-forward.png", inputs);
  e.action("guide-compare");
  auto reverse = shot(0, "exchange-reverse.png", inputs);
  check(e.exchange && e.s.sample == 0 && std::abs(e.exchange->remaining - 170) < 1 &&
            changed_pixels(forward, reverse, {-202,-87,92,168}) < 15, "Quick reversal teleported the digits");
  shot(171, "exchange-reversed.png", inputs);
  e.action("guide-compare");
  shot(1370, "exchange-promote.png", plus);
  e.inspect();
  check(e.exchange && printed(minus) == -2 && printed(relu) == 2 && printed(hi) == 3,
        "Checking during Try fast-forwarded the rest of the board");
  e.action("guide-compare");
  shot(0, "exchange-half-turn.png", plus);
  check(printed(minus) == -2 && printed(relu) == 2 && sum() == "1 + 2 = 3" && printed(hi) == 3,
        "Reversing mid-calculation jumped to a result that was never shown");
  e.sample(2);
  check(!e.cascade && !e.exchange, "Selecting a different example kept a stale wave");
  e.action("guide-compare");
  check(!e.exchange, "Unequal inputs were invented by exchanging equal digits");
  e.sample(0);
  e.s.settings.reduced = true;
  e.inspect();
  check(!e.cascade && !e.exchange && e.s.sample == 1 && printed(hi) == 1 && monitor.misses == 2,
        "Reduced motion still waited for the signal");
  // Mouse-up can carry the whole drag on a fast pull. The ReLU body has only one legal end.
  e.s.guide = false;
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, tap);
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, e.screen(anchor(*wrong.find(relu))));
  const auto* repaired = e.graph().edge_into(socket);
  check(!e.draft && repaired && repaired->id == wire && repaired->from.node == relu && !e.s.current(),
        "Fast body drop lost the cable, chose a different pin or kept the old verdict");
  e.undo();
  check(e.graph() == wrong && e.showing_result(), "A repair created more than one edit");
}

void relu_comparison(const fs::path& out) {
  auto e = board();
  e.s.start(puzzle_for("2-1"), e.w, e.h - kHeaderHeight);
  const auto& g = e.graph();
  auto relu = g.edges[2].to.node, plus = g.edges[3].to.node;
  auto bend = e.node_bounds(*g.find(relu));
  const Pt center{bend.center().x, bend.y - 52};
  const Box upper{-86, -36, 172, 22}, lower{-86, -11, 172, 22};
  auto d = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto blank = frame(e, *d, out / "difference-empty.png", center);
  e.s.history.apply(connect(g, {relu, Side::Out, 0}, {plus, Side::In, 0}));
  e.inspect();
  auto first = frame_at(e, *d, out / "difference-positive.png", center, (*e.last_check + 1550) * 1000000);
  check(changed_pixels(blank, first, upper) > 120 && changed_pixels(blank, first, lower) > 120,
        "a straight solve skipped the two signs at ReLU");
  e.action("guide-compare");
  auto swapped = frame_at(e, *d, out / "difference-switched.png", center, e.guide_started);
  auto passing = frame_at(e, *d, out / "difference-en-route.png", center, e.guide_started + 1799000000);
  auto arrived = frame_at(e, *d, out / "difference-negative.png", center, e.guide_started + 2090000000);
  check(e.s.sample == 1 && e.s.passed() && !changed_pixels(first, swapped, upper) &&
            !changed_pixels(first, swapped, lower) && !changed_pixels(swapped, passing, upper) &&
            !changed_pixels(swapped, passing, lower) && changed_pixels(swapped, arrived, upper) > 80 &&
            changed_pixels(swapped, arrived, lower) > 80, "the comparison changed before the signal reached ReLU");
  e.action("guide-close");
  auto hidden = frame(e, *d, out / "difference-hidden.png", center);
  check(!changed_pixels(blank, hidden, upper) && !changed_pixels(blank, hidden, lower),
        "folding the tutorial left a formula on the board");

  check(e.s.open("2-2", 0, OpenMode::Extend, e.w, e.h - kHeaderHeight), "cannot carry ReLU into sorting");
  auto sorted = e.graph();
  const auto lo = io_node(sorted, "lo");
  const auto minus = part(sorted, Kind::Sub, sorted.find(plus)->x, sorted.find(lo)->y);
  sorted = connect(sorted, {io_node(sorted, "a"), Side::Out, 0}, {minus, Side::In, 0}).graph;
  sorted = connect(sorted, {relu, Side::Out, 0}, {minus, Side::In, 1}).graph;
  sorted = connect(sorted, {minus, Side::Out, 0}, {lo, Side::In, 0}).graph;
  e.s.history = History(sorted);
  e.inspect();
  check(e.s.passed() && e.cascade, "missing split signal");
  const auto bounds = e.node_bounds(*sorted.find(minus));
  const Pt formula{bounds.center().x, bounds.y - 22};
  const Box line{-70, -12, 140, 24};
  const auto hit = (*e.last_check + Uint64(e.layer_ms * e.cascade->last)) * 1000000;
  auto arrival = frame_at(e, *d, out / "split-contact.png", formula, hit);
  auto hold = frame_at(e, *d, out / "split-hold.png", formula, hit + 350000000);
  auto clear = frame_at(e, *d, out / "split-settled.png", formula, hit + 1100000000);
  check(!changed_pixels(arrival, hold, line) && changed_pixels(hold, clear, line) > 100,
        "sort arithmetic should hold through contact and clear after the pulse");
}
void shared_output(const fs::path& out) {
  PassMonitor monitor;
  auto e = board();
  e.w = 1100;
  e.h = 720;
  e.platform = &monitor;
  e.s.settings.sound = true;
  e.s.start(puzzle_for("2-1"), e.w, e.h - kHeaderHeight);
  const auto& g = e.graph();
  e.s.history.apply(connect(g, {g.edges[2].to.node, Side::Out, 0}, {g.edges[3].to.node, Side::In, 0}));
  e.s.inspect();
  check(e.s.open("2-2", 0, OpenMode::Extend, e.w, e.h - kHeaderHeight), "open maximum");
  e.open_intro(Intro::Example, true);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto at = [&](int ms) {
    return frame_at(e, *draw, out / ("branch-" + std::to_string(ms) + ".png"), {570, 324},
                    e.intro->started + Uint64(ms) * 1000000);
  };
  const Box top{-30, -90, 60, 36}, bottom{-30, 54, 60, 36};
  auto empty = at(260);
  at(889);
  check(monitor.layers.empty(), "sounded the sum before contact");
  at(890);
  auto sum = at(1260);
  check(monitor.layers == std::vector<std::string>{"layer0"} && changed_pixels(empty, sum, bottom) > 100 &&
            !changed_pixels(empty, sum, top), "the copy appeared before the sum settled");
  at(1929);
  check(monitor.layers.size() == 1, "sounded the copy before contact");
  at(1930);
  auto both = at(2480);
  check(monitor.layers == std::vector<std::string>{"layer0", "layer1"} && !changed_pixels(sum, both, bottom) &&
            changed_pixels(sum, both, top) > 100 && e.intro->carries_minus() && !e.s.verdict,
        "the copy replaced the lower value or graded the example");
  e.s.settings.reduced = true;
  e.open_intro(Intro::Example, true);
  auto still = at(0);
  check(!changed_pixels(both, still, top) && !changed_pixels(both, still, bottom) && monitor.layers.size() == 2,
        "reduced motion did not show both copies immediately and silently");
}

void task_preview(const fs::path& out) {
  PassMonitor monitor;
  auto e = board();
  e.w = 1100;
  e.h = 720;
  e.platform = &monitor;
  e.s.settings.sound = true;
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.open_intro(Intro::Example);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto outputs = [&](int ms) {
    return frame_at(e, *draw, out / ("preview-" + std::to_string(ms) + ".png"), {836, 324},
                    e.intro->started + Uint64(ms) * 1000000);
  };
  const auto empty = outputs(350);
  outputs(1739);
  check(monitor.layers.empty(), "Example played a note before the value arrived");
  const auto first = outputs(1740);
  const Box top{-20, -81, 40, 38}, bottom{-20, 43, 40, 38};
  check(monitor.layers == std::vector<std::string>{"layer0"} &&
            changed_pixels(empty, first, top) > 100 && !changed_pixels(empty, first, bottom),
        "Sorting did not settle the small value first");
  outputs(2180);
  const auto both = outputs(3000);
  const auto still = outputs(12000);
  const Box pair{-43, -90, 86, 180};
  check(monitor.layers == std::vector<std::string>{"layer0", "layer1"} &&
            changed_pixels(first, both, bottom) > 100 && !changed_pixels(both, still, pair),
        "Example repeated or advanced without input");
  e.action("intro-swap");
  outputs(820);
  e.action("intro-swap");
  outputs(3400);
  check(monitor.layers.size() == 2 && !monitor.strikes && !e.s.verdict, "Late preview sounds or false pass");
  e.s.settings.reduced = true;
  e.open_intro(Intro::Example);
  const auto reduced = outputs(0);
  check(!changed_pixels(still, reduced, pair) && monitor.layers.size() == 2,
        "Reduced motion must show both outputs immediately and silently");

  // The title is on the example page now. Synthetic bold used to fill the vertical strokes of 빼.
  e.s.settings.language = Language::Korean;
  e.s.start(puzzle_for("1-2"), e.w, e.h - kHeaderHeight);
  e.open_intro(Intro::Example);
  const auto title = frame(e, *draw, out / "subtract-title.png", {218, 90});
  int open_rows = 0;
  for (int y = 152; y < 196; ++y) {
    int strokes = 0;
    for (int x = 286; x < 329; ++x)
      if (channel(*title, x - 1, y) > 144 && channel(*title, x, y) <= 144) ++strokes;
    if (strokes >= 4) ++open_rows;
  }
  check(open_rows >= 6, "The title's Korean strokes filled in");

  // Both inputs must retrace their actual arcs if the player immediately steps back.
  e.s.settings.reduced = false;
  e.open_intro(Intro::Example);
  const auto start = e.intro->started;
  auto inputs = [&](int ms) {
    return frame_at(e, *draw, out / ("exchange-" + std::to_string(ms) + ".png"), {264, 324},
                    start + Uint64(ms) * 1000000);
  };
  const auto original = inputs(0);
  e.intro->change_input(e.s.puzzle, 1, start, false);
  const auto turning = inputs(185);
  const Box area{-85, -90, 170, 180};
  check(changed_pixels(original, turning, area) > 400, "the reversed pair never left its sockets");
  e.intro->change_input(e.s.puzzle, -1, start + 185000000, false);
  const auto reversing = inputs(185);
  const auto restored = inputs(370);
  check(!changed_pixels(turning, reversing, area) && !changed_pixels(original, restored, area),
        "reversing the exchange moved a digit discontinuously");
  e.intro->change_input(e.s.puzzle, 0, start + 370000000, false);
  check(e.intro->sample == 0 && !e.intro->swap_ms && e.intro->arrived == 0,
        "replaying the same input changed the pair");
}

void map_feedback(const fs::path& out) {
  auto e = board();
  e.w = 1100;
  e.h = 720;
  e.has_session = false;
  e.s.settings.reduced = false;
  e.s.start(campaign().front(), e.w, e.h - kHeaderHeight);
  e.open_intro(Intro::Lobby);
  e.action("intro-go");
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto shot = [&](int ms) {
    return frame_at(e, *draw, out / ("lock-" + std::to_string(ms) + ".png"), {358, 212},
                    e.intro->started + Uint64(ms) * 1000000);
  };
  const auto before = shot(1500);
  const Box target = e.controls[1].box;
  pointer(e, SDL_EVENT_MOUSE_MOTION, target.center());
  const auto crossing = shot(1510);
  const auto passing = shot(1610);
  const auto reading = shot(1810);
  const Box above{-87, -80, 174, 40};
  check(!changed_pixels(before, crossing, above) && !changed_pixels(before, passing, above) &&
            changed_pixels(before, reading, above) > 100,
        "a lock hint flickered on flyby or failed to appear above the pointer");
  pointer(e, SDL_EVENT_MOUSE_MOTION, {50, 500});
  const auto clear = shot(1850);
  click(e, target.center());
  const auto pressed = shot(1860);
  check(!changed_pixels(before, clear, above) && !changed_pixels(reading, pressed, above) &&
            e.intro->view == Intro::Map && !e.has_session, "clicking a lock did not immediately explain it");
  e.s.settings.reduced = true;
  pointer(e, SDL_EVENT_MOUSE_MOTION, {50, 500});
  shot(1900);
  pointer(e, SDL_EVENT_MOUSE_MOTION, target.center());
  const auto brief = shot(1950);
  const auto stopped = shot(2150);
  check(!changed_pixels(before, brief, above) && !changed_pixels(reading, stopped, above),
        "reduced motion broke the lock dwell or left a fading hint");

  e.s.start(puzzle_for("3-1"), e.w, e.h - kHeaderHeight);
  e.open_intro(Intro::Example);
  const Pt first{286, 302};
  auto lamp = [&] { return frame(e, *draw, out / "xor-hover.png", first); };
  auto idle = lamp();
  pointer(e, SDL_EVENT_MOUSE_MOTION, first);
  auto over = lamp();
  check(e.intro->sample == 1 && changed_pixels(idle, over, {-38, -38, 76, 76}) > 100 &&
            !changed_pixels(idle, over, {-56, -56, 112, 16}), "hover looked like a second XOR selection");
  click(e, first);
  auto active = lamp();
  check(e.intro->sample == 0 && changed_pixels(idle, active, {-56, -56, 112, 16}) > 100,
        "clicking an XOR lamp did not move the selection");
}

void pass_sound() {
  const auto start = SDL_GetTicksNS();
  auto full = cue_samples("pass", 100);
  const auto first = SDL_GetTicksNS();
  for (int i = 0; i < 20; ++i)
    check(cue_samples("pass", 35).size() == full.size(), "Volume changed the chord length");
  std::printf("Success cue preparation (ms) first=%.3f mean=%.3f\n",
              (first - start) / 1e6, (SDL_GetTicksNS() - first) / 20e6);
  auto pcm = cue_samples("pass", 50);
  check(full.size() > kPassResolveMs * 48 && full.size() <= 48000 && cue_samples("pass", 0).empty(),
        "Missing release, truncated tail or unmuted chord");
  for (size_t i = 0; i < pcm.size(); ++i)
    check(std::abs(pcm[i] * 2 - full[i]) < .00001f, "Success cue changed at half volume");
  auto energy = [&](int ms) {
    float sum = 0;
    for (int i = 48 * ms; i < 48 * (ms + 10); ++i) sum += pcm[i] * pcm[i];
    return sum;
  };
  const float quiet = energy(kPassLiftMs - 18);
  check(energy(0) > .2f && energy(0) > 4 * quiet && energy(kPassLiftMs) > 4 * quiet,
        "The contact and pitched release merged");
}

// The aggregate belongs to the case row. The output and the wire show the inspection itself.
void verdict_marks(const fs::path& out) {
  PassMonitor monitor;
  auto e = board();
  e.platform = &monitor;
  e.s.start(puzzle_for("1-1"), e.w, e.h - kHeaderHeight);
  e.s.settings.sound = true;
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  const Pt header{e.w / 2.f, 90}, cases{e.w - 218.f, e.h - 90.f};
  auto shot = [&](const char* name, int ms, Pt center) {
    return frame_at(e, *draw, out / name, center, (e.last_check.value_or(SDL_GetTicks()) + ms) * 1000000);
  };
  const Box dots{54, 25, 70, 22}, readout{54, 57, 70, 21}, middle_header{-166, -90, 332, kHeaderHeight - 1};
  auto ink = [](const Surface& image, Box area, bool green) {
    int count = 0;
    for (int j = 0; j < int(area.h * 2); ++j) {
      const auto y = image->h / 2 + int(area.y * 2) + j;
      for (int i = 0; i < int(area.w * 2); ++i) {
        const auto x = image->w / 2 + int(area.x * 2) + i;
        const auto* p = static_cast<const Uint8*>(image->pixels) + y * image->pitch + x * 4;
        if ((green ? p[1] - p[0] : p[0] - p[1]) > 55) ++count;
      }
    }
    return count;
  };
  auto green = [&](const Surface& s) { return ink(s, readout, true); };
  auto red = [&](const Surface& s) { return ink(s, readout, false); };
  e.s.settings.reduced = false;
  auto fresh = shot("result-fresh.png", 0, header);
  auto empty_row = shot("cases-fresh.png", 0, cases);
  e.inspect();
  auto waiting = shot("result-wait.png", 305, cases);
  auto pending = shot("goal-wait.png", 340, header);
  check(e.s.verdict->cases[0].waiting && !green(waiting) && !red(waiting) &&
            changed_pixels(empty_row, waiting, readout) > 150,
        "Missing output lost its neutral status");
  auto empty = e.graph();
  auto from = PortRef{io_node(empty, "x"), Side::Out, 0}, to = PortRef{io_node(empty, "y"), Side::In, 0};
  e.apply(connect(empty, from, to).graph);
  auto unchecked = shot("result-clear.png", 0, cases);
  check(!changed_pixels(empty_row, unchecked, dots), "Old waiting marks followed a finished edit");
  auto wired = shot("goal-wired.png", 0, header);
  check(!changed_pixels(empty_row, unchecked, readout) && !changed_pixels(fresh, pending, middle_header) &&
            !changed_pixels(fresh, wired, middle_header), "An inspection or edit added header text");

  const auto p = e.screen(anchor(*e.graph().find(to.node)));
  const Pt output{p.x - 158, p.y}, middle{e.w / 2.f, p.y};
  const Box face{134, -23, 48, 46}, spray{15, -88, 197, 44};
  auto printed = [&](const Surface& s) {
    // The digit is teal, but the paper either side of it stays unpainted.
    const int pixels = ink(s, face, true);
    return pixels > 200 && pixels < 1000;
  };
  const Box left{-160, -6, 90, 12}, right{70, -6, 90, 12};
  const Pt top{e.w / 2.f, 181};
  auto clear = shot("grid-before-check.png", 0, top);
  e.inspect();
  auto instant = shot("result-pass.png", 0, cases);
  check(e.s.passed() && green(instant) > 100 && !red(instant) && e.sounded_layer == 0,
        "Case count waited for the signal to reach the output");
  e.s.guide = false;
  auto before_wave = shot("ink-start.png", 0, middle);
  auto travelling = shot("ink-travelling.png", 320, middle);
  check(!changed_pixels(before_wave, travelling, right), "The weave moved ahead of the signal");
  auto plain = shot("no-tooltip.png", 545, cases);
  e.move({e.w - 54.f, e.h - 54.f});
  e.hover = "check";
  e.hover_start = *e.last_check;
  auto hovered = shot("check-while-grading.png", 545, cases);
  check(!changed_pixels(plain, hovered, {-215, -88, 425, 76}),
        "Hovering the check button repeated the tally during the inspection");
  e.move({0, 0});
  auto before = shot("before-arrival.png", 620, output);
  check(e.sounded_layer == 0 && ink(travelling, left, true) > 500 && !ink(travelling, right, true) &&
            !ink(before, face, true) && !ink(before, spray, true),
        "Ink ran ahead of the signal or the output celebrated too soon");
  auto rim = shot("terminal-rim.png", 639, output);
  const float pin_x = e.screen(port(*e.graph().find(to.node), Side::In)).x - output.x;
  check(!monitor.strikes && ink(rim, {pin_x - 18, -9, 13, 5}, true) > 12,
        "The last packet vanished before touching the socket or the cue started early");
  auto contact = shot("terminal-contact.png", 640, output);
  check(printed(contact) && ink(contact, {pin_x - 3, -3, 6, 6}, true) > 100 &&
            monitor.strikes == 1 && e.sounded_layer == 1,
        "Output and success cue did not strike on the same frame");
  auto peak = shot("terminal-lift.png", 640 + kPassLiftMs, output);
  auto recoil = shot("terminal-recoil.png", 830, output);
  const Box shoulder{198, -14, 5, 28};
  check(ink(peak, shoulder, true) > 200 && !ink(contact, shoulder, true) && !ink(recoil, shoulder, true) &&
            !changed_pixels(contact, peak, face) && !changed_pixels(peak, recoil, face),
        "The bracket lost its spring or moved the printed value");
  auto impact = shot("terminal-spray.png", 955, output);
  auto last = shot("last-particle.png", 2089, output);
  auto cleared = shot("effect-end.png", 2091, output);
  auto still = shot("terminal-steady.png", 2400, output);
  auto line = shot("ink-steady.png", 2400, middle);
  check(!e.cascade && e.sounded_layer == 1 && printed(still) &&
            !changed_pixels(before_wave, line, {-160, -6, 320, 12}) && changed_pixels(impact, still, spray) > 60 &&
            !changed_pixels(last, still, face) && !changed_pixels(cleared, still, {-216, -88, 432, 176}),
        "Missing paper, changed cable weave or lingering celebration");
  auto settled = shot("result-steady.png", 2500, cases);
  auto board_after = shot("grid-after-check.png", 2500, top);
  check(!changed_pixels(clear, board_after, {-210, -80, 420, 150}) && !changed_pixels(instant, settled, readout),
        "A receipt covered the grid or the case count moved");
  check(monitor.strikes == 1, "Success replayed during the settling frames");
  // Neither the shorter trip outside the guide nor muting should alter the impact.
  e.s.settings.sound = false;
  e.inspect();
  auto fast_rim = shot("fast-rim.png", 119, output);
  auto muted = shot("fast-muted.png", 120, output);
  auto spring = shot("fast-lift.png", 120 + kPassLiftMs, output);
  check(monitor.strikes == 1 && ink(fast_rim, {pin_x - 18, -9, 13, 5}, true) > 12 &&
            !changed_pixels(contact, muted, face) && !changed_pixels(peak, spring, face),
        "Fast or silent check lost the signal, changed the spring or played a chord");
  e.s.settings.sound = true;
  e.s.guide = true;
  // A late frame must still get the compression pose and ring only once.
  for (int lag : {8, 16, 31}) {
    const auto count = monitor.strikes;
    e.inspect();
    auto late = shot("late-contact.png", 640 + lag, output);
    auto lift = shot("late-lift.png", 640 + lag + kPassLiftMs, output);
    check(monitor.strikes == count + 1 && !changed_pixels(contact, late, face) &&
              !changed_pixels(peak, lift, face) && ink(lift, shoulder, true) > 200,
          "Frame cadence separated the impact sound from the output spring");
  }
  // Rechecking while the paper is airborne starts one fresh wave. A wire edit
  // interrupts it, and cancelling restores the steady result, without a second burst.
  e.inspect();
  shot("recheck-contact.png", 640, output);
  auto flying = shot("recheck-impact.png", 820, output);
  e.key(SDLK_SPACE, SDL_KMOD_NONE);
  auto restart = shot("recheck-start.png", 40, output);
  check(e.sounded_layer == 0 && !ink(restart, face, true) &&
            changed_pixels(flying, restart, spray) > 30 && !changed_pixels(before, restart, spray),
        "Repeated inspection kept the previous burst");
  shot("recheck-arrival.png", 735, output);
  const auto socket = e.screen(port(*e.graph().find(to.node), Side::In));
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, socket);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {socket.x - 60, socket.y + 20});
  auto editing = shot("interrupt.png", 855, output);
  check(e.draft && !e.cascade && !ink(editing, face, true) && !changed_pixels(still, editing, spray),
        "Moving a wire left the previous completion in place");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  auto cancel = shot("interrupt-cancel.png", 890, output);
  check(!e.draft && !e.cascade && !changed_pixels(still, cancel, face) && !changed_pixels(still, cancel, spray),
        "Escape restarted the celebration or lost the completed output");
  const int prior = monitor.strikes;
  e.action("guide-compare");
  auto comparing = frame_at(e, *draw, out / "result-compare.png", cases, e.guide_started + 340000000);
  auto compare_output = frame_at(e, *draw, out / "output-compare.png", output, e.guide_started + 930000000);
  check(e.cascade && !e.last_check && e.s.sample == 1 && e.s.passed() && monitor.strikes == prior &&
            !changed_pixels(settled, comparing, readout) && !changed_pixels(still, compare_output, spray),
        "Changing the example ran a new inspection or replayed confetti");
  e.s.guide = false;
  e.s.settings.reduced = true;
  e.inspect();
  auto reduced = shot("result-reduced.png", 340, cases);
  auto reduced_output = shot("output-reduced.png", 340, output);
  check(!e.cascade && monitor.strikes == prior + 1 &&
            !changed_pixels(settled, reduced, readout) && !changed_pixels(still, reduced_output, spray) &&
            printed(reduced_output), "Reduced motion lost the verdict or replayed decoration");
  e.action("capture");
  auto preview = shot("capture-solved.png", 350, output);
  auto preview_line = shot("capture-line.png", 350, middle);
  e.action("capture-values");
  auto blank = shot("capture-no-values.png", 350, output);
  auto blank_line = shot("capture-no-ink.png", 350, middle);
  check(e.crop && !e.crop_values && !changed_pixels(preview, reduced_output, face) &&
            !changed_pixels(line, preview_line, left) && !ink(blank, face, true) && !ink(blank_line, left, true),
        "Capture dropped the printed result or retained ink with values hidden");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  e.s.camera.y += 136 - p.y;
  auto high = shot("result-high-wire.png", 0, cases);
  check(!changed_pixels(settled, high, readout), "Panning the cable moved the case total");
  e.s.camera.y -= 136 - p.y;
  e.s.puzzle.max_edges = 0;
  e.inspect();
  auto limit = shot("result-limit.png", 0, cases);
  auto limited_output = shot("terminal-limit.png", 0, output);
  check(e.s.verdict->passed == 3 && !e.s.passed() && red(limit) > 100 && !green(limit) &&
            ink(limited_output, face, true) < 1500, "Matching values concealed a budget violation");
  e.s.start(puzzle_for("1-2"), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = false;
  auto g = e.graph();
  e.apply(connect(g, {io_node(g, "b"), Side::Out, 0}, {io_node(g, "d"), Side::In, 0}).graph);
  const auto at = e.screen(anchor(*g.find(io_node(g, "d"))));
  const Pt terminal{at.x - 158, at.y};
  auto live = shot("wrong-unchecked.png", 0, terminal);
  check(!ink(live, face, false) && !ink(live, face, true), "Unchecked output had a verdict");
  e.inspect();
  auto error_header = shot("subtract-header.png", 0, header);
  check(!changed_pixels(fresh, error_header, middle_header), "A failed check added unsolicited instructions");
  auto miss = shot("result-miss.png", 460, cases);
  auto graded = shot("wrong-checked.png", 1000, terminal);
  check(ink(miss, dots, false) > 100 && ink(graded, face, false) > 100, "Missing actual check marks");
  check(std::string(verdict_label(*e.s.verdict, e.s.settings.language)) == "Failed", "A complete miss was labeled partial");
  check(e.s.verdict->first_counterexample && red(miss) > 100 && !green(miss),
        "Wrong case missing its red cross or showing a pass");
  auto pin = e.screen(port(*e.graph().find(io_node(g, "d")), Side::In));
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, pin);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {pin.x - 46, pin.y + 22});
  auto lifted = shot("result-lift.png", 470, cases);
  check(!red(lifted) && !e.cascade && changed_pixels(miss, lifted, readout) > 150 &&
            !changed_pixels(empty_row, lifted, dots),
        "Old result followed a wire being corrected");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  auto restored = shot("result-cancel.png", 520, cases);
  check(!changed_pixels(miss, restored, readout) && !changed_pixels(miss, restored, dots),
        "Cancelled edit did not restore the result");
  e.action("trace");
  auto playback = shot("result-playback.png", 0, cases);
  check(e.playback && !red(playback) && !green(playback), "Replay leaked the case count");
  e.close_playback();

  // An equal pair is the only correct case when the subtraction is reversed.
  const auto sub = part(g, Kind::Sub, 470, 240);
  g = connect(g, {io_node(g, "b"), Side::Out, 0}, {sub, Side::In, 0}).graph;
  g = connect(g, {io_node(g, "a"), Side::Out, 0}, {sub, Side::In, 1}).graph;
  g = connect(g, {sub, Side::Out, 0}, {io_node(g, "d"), Side::In, 0}).graph;
  e.apply(g);
  e.inspect();
  auto partial = shot("result-partial.png", 500, cases);
  const auto result = e.screen(anchor(*g.find(io_node(g, "d"))));
  const Pt compare{result.x - 158, result.y};
  const int arrival = int(e.layer_ms * e.cascade->last);
  auto in_flight = shot("miss-travel.png", arrival - 1, compare);
  auto failed = shot("miss-contact.png", arrival, compare);
  auto nudged = shot("miss-reaction.png", arrival + 52, compare);
  auto rested = shot("miss-steady.png", arrival + 360, compare);
  check(!ink(in_flight, face, false) && ink(failed, face, false) > 100 &&
            !changed_pixels(failed, nudged, face) && !changed_pixels(failed, nudged, {118, 38, 80, 24}) &&
            changed_pixels(failed, nudged, {191, -12, 12, 24}) > 100 &&
            !changed_pixels(failed, rested, {124, -29, 80, 58}),
        "Failed output shifted its digits or target, or its bracket did not return");
  e.sample(2);
  auto equal = shot("result-equal.png", 0, cases);
  check(e.s.verdict->passed == 1 && e.s.verdict->cases[e.s.sample].pass &&
            red(equal) > 100 && !green(equal) &&
            changed_pixels(miss, partial, readout) > 20 && !changed_pixels(partial, equal, readout),
        "A single passing case replaced the aggregate result");
  // Both orders produce zero. The wire and inspection state still change.
  auto old_zero = shot("equal-checked.png", 0, terminal);
  auto operand = [&](int i) { return e.screen(port(*g.find(sub), Side::In, i)); };
  pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, operand(0));
  pointer(e, SDL_EVENT_MOUSE_MOTION, operand(1));
  auto pencil = shot("equal-preview.png", 0, terminal);
  auto tentative = shot("equal-cases.png", 0, cases);
  check(e.s.current() && !e.showing_result() && !changed_pixels(empty_row, tentative, dots) &&
            ink(old_zero, face, true) > 100 && !ink(pencil, face, true),
        "An equal-valued preview kept a pass mark");
  pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, operand(1));
  auto committed = shot("equal-wired.png", 0, terminal);
  const float z = e.s.camera.z;
  check(!e.s.current() && !ink(committed, face, true) && !ink(committed, face, false) &&
            changed_pixels(pencil, committed, {158 - 38*z, -45*z, 76*z, 16*z}) > 100 &&
            changed_pixels(pencil, committed, {158 + 25*z, -20*z, 6*z, 40*z}) > 60,
        "Unchanged value lost the preview caption or broken brackets");
  e.undo();
  check(e.showing_result(), "Undo did not restore the checked zero");
  e.action("capture");
  auto capture = shot("result-capture.png", 0, cases);
  check(e.crop && !red(capture) && !green(capture), "Capture showed the inspection result");
}
void verdict_feedback(const fs::path& out) {
  auto e = board();
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = true;
  e.s.puzzle.cases.resize(1);
  e.s.puzzle.cases[0].target["lo"] = 1.005;
  auto g = e.graph();
  auto connect_to = [&](const char* from, const char* to) {
    g = connect(g, {io_node(g, from), Side::Out, 0}, {io_node(g, to), Side::In, 0}).graph;
  };
  connect_to("a", "hi");
  connect_to("b", "lo");
  e.s.history = History(g);
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto control = [&](const char* id) {
    e.setup_controls();
    for (const auto& c : e.controls)
      if (c.id == id) return c.box;
    throw std::runtime_error(std::string("Missing result control ") + id);
  };
  auto lo = e.screen(anchor(*g.find(io_node(g, "lo"))));
  Pt region{e.w - 218.f, lo.y};
  e.inspect();
  check(!e.s.passed(), "Expected a mismatch at the default tolerance");
  auto wrong = frame(e, *draw, out / "outside-tolerance.png", region);
  e.s.puzzle.tolerance = .01;
  e.inspect();
  check(e.s.passed(), "Expected a pass at the wider tolerance");
  auto right = frame(e, *draw, out / "inside-tolerance.png", region);
  check(changed_pixels(wrong, right, {lo.x - region.x - 45, -40, 90, 105}) > 100,
        "Live output ignored the judge's tolerance");
  e.s.start(puzzle_for("1-1"), e.w, e.h - kHeaderHeight);
  auto signal = e.graph();
  e.s.history = History(connect(signal, {io_node(signal, "x"), Side::Out, 0},
                               {io_node(signal, "y"), Side::In, 0}).graph);
  Pt bottom{e.w - 218.f, e.h - 90.f};
  const auto tag = e.check_tag();
  check(e.tutorial_check_at(tag.center()), "Missing check prompt");
  e.move({0, 0});
  auto ready = frame(e, *draw, out / "check-ready.png", bottom);
  e.move(control("check").center());
  e.hover = "check";
  e.hover_start = SDL_GetTicks() - 510;
  auto hint = frame(e, *draw, out / "check-hover.png", bottom);
  check(changed_pixels(ready, hint, {-218, -90, 436, 86}) > 200 &&
            !changed_pixels(ready, hint, {tag.x - bottom.x, tag.y - bottom.y, tag.w, tag.h}),
        "Check tooltip covered the tutorial action");
  click(e, tag.center());
  e.move({0, 0});
  auto button = control("next-puzzle");
  Box area{button.x - bottom.x, button.y - bottom.y, button.w, button.h};
  check(button == tag, "The next action jumped away from the inspection prompt");
  auto plain = frame(e, *draw, out / "pass-plain.png", bottom);
  click(e, control("check").center());
  const Uint64 settled = (*e.last_check + 2400) * 1000000;
  frame_at(e, *draw, out / "pass-click.png", bottom, settled - 2300000000);
  auto resting = frame_at(e, *draw, out / "pass-resting.png", bottom, settled);
  check(!changed_pixels(plain, resting, {-218, -90, 436, 86}),
        "A stationary pointer put another prompt beside the next exercise");
  e.move({0, 0});
  frame_at(e, *draw, out / "pass-leave.png", bottom, settled + 100000000);
  Uint64 now = settled + 200000000;
  for (auto id : {"check", "case-0"}) {
    e.move(control(id).center());
    frame_at(e, *draw, out / (std::string(id) + "-enter.png"), bottom, now);
    now += 600000000;
    auto tip = frame_at(e, *draw, out / (std::string(id) + "-tip.png"), bottom, now);
    check(changed_pixels(plain, tip, {-218, -90, 436, 86}) > 200 &&
              !changed_pixels(plain, tip, area), "Result tooltip missing or covering the post-check action");
  }
}
void junction(const fs::path& out) {
  auto e = board();
  e.s.settings.reduced = true;
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto g = e.graph();
  auto a = io_node(g, "a"), hi = io_node(g, "hi"), lo = io_node(g, "lo");
  for (auto& n : g.nodes) {
    if (n.id == a) { n.x = 270; n.y = 350; }
    if (n.id == hi) { n.x = 400; n.y = 135; }
    if (n.id == lo) { n.x = 660; n.y = 350; }
  }
  for (auto output : {hi, lo})
    g = connect(g, {a, Side::Out, 0}, {output, Side::In, 0}).graph;
  e.s.history = History(g);
  auto first = path(g, g.edges.front());
  auto pin = port(*g.find(a), Side::Out);
  Pt branch{pin.x + kSocketLead, pin.y}, center{640, 370};
  for (double zoom : {.55, 1.35, 1.8}) {
    e.s.camera = {center.x - zoom * branch.x, center.y - kHeaderHeight - zoom * branch.y, zoom};
    auto pixels = frame(e, *draw, out / ("branch-" + std::to_string(zoom) + ".png"), center);
    for (float run = 0; run <= 16; run += .25f) {
      Pt p = e.screen(first.at((kSocketLead + run) / first.segments.back().end_distance));
      int x = pixels->w / 2 + int(std::floor((p.x - center.x) * 2));
      int y = pixels->h / 2 + int(std::floor((p.y - center.y) * 2));
      check(channel(*pixels, x, y) < 165, "Crossing clearance severed a wire at its own branch");
    }
  }
}
void placement_scale(const fs::path& out, Draw& draw) {
  for (double zoom : {.55, 1.35, 1.8}) {
    auto e = board();
    e.s.start(neuron(), e.w, e.h - kHeaderHeight);
    e.s.settings.reduced = true;
    e.s.camera = {620 - 400 * zoom, 320 - 240 * zoom, zoom};
    e.mouse = e.screen({404.8f, 244.8f});
    e.key(SDLK_1, SDL_KMOD_NONE);
    for (int i = 1; i <= 6; ++i) {
      e.key(SDLK_RIGHT, SDL_KMOD_NONE);
      check(e.placement_point(e.drop_point()).x == 400 + 10 * i, "Arrow skipped or repeated a placement cell");
    }
    e.key(SDLK_LEFT, SDL_KMOD_SHIFT);
    auto at = e.placement_point(e.drop_point());
    check(at.x == 420 && at.y == 240, "Large keyboard step changed with zoom");
    Node expected = *e.armed;
    expected.x = at.x;
    expected.y = at.y;
    auto slot = e.screen(constant_slot(expected).center());
    auto label = std::to_string(zoom);
    auto held = frame(e, draw, out / ("value-held-" + label + ".png"), slot);
    e.key(SDLK_RETURN, SDL_KMOD_NONE);
    auto placed = frame(e, draw, out / ("value-down-" + label + ".png"), slot);
    auto ink = [&](const Surface& pixels) {
      std::array<int, 4> box{100, 100, -100, -100};
      for (int y = -int(12 * zoom); y <= int(12 * zoom); ++y)
        for (int x = -int(9 * zoom); x <= int(9 * zoom); ++x) {
          if (channel(*pixels, pixels->w / 2 + x, pixels->h / 2 + y) > 145) continue;
          box = {std::min(box[0], x), std::min(box[1], y), std::max(box[2], x), std::max(box[3], y)};
        }
      check(box[2] > box[0] && box[3] > box[1], "Placement hint hid the constant");
      return box;
    };
    auto before = ink(held), after = ink(placed);
    for (size_t i = 0; i < before.size(); ++i)
      check(std::abs(before[i] - after[i]) <= 1, "Constant shifted at drop");
  }
}
void placement(const fs::path& out) {
  auto e = board();
  e.s.start(neuron(), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = true;
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  placement_scale(out, *draw);
  auto shot = [&](const char* name) {
    check(draw->acquire(), "Placement frame");
    e.render(*draw);
    draw->save_next((out / name).string());
    draw->present({});
  };
  auto cursor = e.screen({404.6f, 244.7f});
  e.arm(0, false);
  pointer(e, SDL_EVENT_MOUSE_MOTION, cursor);
  shot("held.bmp");
  check(e.held_parts() == std::map<Kind, int>{{Kind::MulConst, 1}}, "Hint acquired zero-count items");
  click(e, cursor);
  shot("placed.bmp");
  auto id = e.node_id;
  const auto initial = e.graph();
  auto at = e.screen(anchor(*initial.find(id)));
  auto destination = e.placement_point(cursor);
  check(destination.x == 400 && destination.y == 240 && initial.find(id)->x == destination.x &&
            initial.find(id)->y == destination.y, "Dropped gate diverged from its grid preview");
  check(part_counts(e.graph()) == std::map<Kind, int>{{Kind::MulConst, 1}} && e.stock_times.empty(),
        "Incorrect stock or unwanted animation with reduced motion");
  auto slot = e.screen(constant_slot(*initial.find(id)).center());
  drag(e, slot, {slot.x + 55, slot.y + 25});
  check(std::abs(e.screen(anchor(*e.graph().find(id))).x - at.x - 55) < .01 &&
            std::abs(e.screen(anchor(*e.graph().find(id))).y - at.y - 25) < .01 && !e.editing,
        "Dragging a constant slot swallowed the gate move");
  e.undo();
  check(e.graph() == initial, "Dragging a constant changed the value or took more than one undo");

  e.s.library.push_back({"첫 회로", "1-3", initial, 1, 1});
  e.s.drawer = true;
  e.s.camera = {0, 280, 1.35};
  e.setup_controls();
  e.node_id = id;
  e.selection = {id};
  e.s.puzzle.part_limit[Kind::MulConst] = 3;
  e.key(SDLK_D, SDL_KMOD_GUI);
  shot("duplicate.bmp");
  check(e.paste && !e.dock_motion.open && !e.preview_bounds(e.paste->at).overlaps(e.dock_box()) &&
            !e.preview_bounds(e.paste->at).overlaps(e.node_bounds(*e.graph().find(id))),
        "Duplicate concealed by library or source");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  e.setup_controls();
  check(!e.paste && e.s.drawer && e.dock_motion.open && e.s.history.can_redo() && e.graph() == initial,
        "Cancelling a duplicate changed the drawer or history");
  e.key(SDLK_D, SDL_KMOD_GUI);
  e.setup_controls();
  auto undo = std::find_if(e.controls.begin(), e.controls.end(), [](const auto& c) { return c.id == "undo"; });
  check(undo != e.controls.end(), "No pointer undo during preview");
  click(e, undo->box.center());
  check(!e.paste && e.graph() == initial && e.s.history.can_redo(), "Preview undo also undid a committed edit");
  e.s.drawer = false;
  e.s.camera = {-2300, -1350, 1.8};
  e.key(SDLK_D, SDL_KMOD_GUI);
  check(e.paste && e.placement_area(e.screen(e.paste->at)), "Offscreen duplicate has no usable starting point");
  for (int i = 0; i < 90; ++i) e.key(SDLK_UP, SDL_KMOD_SHIFT);
  check(e.preview_bounds(e.paste->at).y >= kHeaderHeight + 11.9f, "Keyboard paste vanished behind the header");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  e.s.camera = {0, 0, 1.35};
  e.setup_controls();
  e.node_id = id;
  e.selection = {id};
  auto close = std::find_if(e.controls.begin(), e.controls.end(), [](const auto& c) { return c.id == "remove"; });
  check(close != e.controls.end(), "Missing source close button");
  auto target = close->box.center();
  e.key(SDLK_D, SDL_KMOD_GUI);
  pointer(e, SDL_EVENT_MOUSE_MOTION, target);
  shot("duplicate-near.bmp");
  check(e.paste && std::none_of(e.controls.begin(), e.controls.end(), [](const auto& c) { return c.id == "remove"; }),
        "Destructive button remained active under the duplicate");
  click(e, target);
  check(e.graph().find(id) && e.graph().operation_count() == 2 && !e.paste && e.node_id != id,
        "Placing a duplicate near the source deleted it");
  e.undo();
  check(e.graph() == initial, "Duplicate was not one undo");
  e.s.puzzle.part_limit[Kind::MulConst] = 1;
  e.arm(0, false);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {825, 405});
  shot("shortfall.bmp");
  click(e, e.mouse);
  check(e.armed && e.graph() == initial && e.s.history.can_redo(), "Shortage consumed the redo branch");
  e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  check(!e.armed && e.notice.empty(), "Cancelling a refused drop left a stale shortage message");
}
void mixed_input(const fs::path& out) {
  auto e = board();
  e.s.settings.reduced = true;
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  auto g = e.graph();
  auto a = io_node(g, "a");
  for (auto& n : g.nodes)
    if (n.id == a) {
      n.x = 310;
      n.y = 322.4;
    }
  auto sub = part(g, Kind::Sub, 600, 300);
  e.s.history = History(g);
  e.board_node = a;
  e.key(SDLK_W, SDL_KMOD_NONE);
  e.key(SDLK_DOWN, SDL_KMOD_NONE);
  e.key(SDLK_RETURN, SDL_KMOD_NONE);
  PortRef top{sub, Side::In, 0}, bottom{sub, Side::In, 1};
  check(e.draft && e.board_pin() == top, "Keyboard draft did not start on the upper input");
  Pt aim = e.screen(port(*g.find(sub), Side::In, 1));
  pointer(e, SDL_EVENT_MOUSE_MOTION, aim);
  auto hovering = frame(e, *draw, out / "mixed-wire.png", {464, 385});
  check(!e.keyboard_focus && e.snap_target == bottom, "A stale keyboard target overrode the mouse preview");
  e.key(SDLK_DOWN, SDL_KMOD_NONE);
  check(e.keyboard_focus && e.board_pin() == bottom, "Arrows did not resume keyboard wiring");
  e.key(SDLK_UP, SDL_KMOD_NONE);
  check(e.board_pin() == top, "Upper input unreachable after switching devices");
  pointer(e, SDL_EVENT_MOUSE_MOTION, {aim.x - 1, aim.y});
  click(e, aim);
  check(e.graph().edge_into(bottom) && !e.graph().edge_into(top), "Click did not connect to the lower input");

  pointer(e, SDL_EVENT_MOUSE_MOTION, {25, 150});
  auto connected = frame(e, *draw, out / "mixed-wired.png", {464, 385});
  // The small exposed span between letter and socket changes from dotted to solid.
  auto x = aim.x - 464, y = aim.y - 385;
  check(!changed_pixels(hovering, connected, {x - 16, y - 4, 6, 8}) &&
            !changed_pixels(hovering, connected, {x - 6, y - 6, 12, 12}),
        "Snapping drew the draft over the input letter or socket");

  // At low zoom the old fixed offset put the lower wire's number right on the upper socket.
  e.s.camera = {220, 80, .55};
  auto pin = e.screen(port(*g.find(sub), Side::In, 1));
  pointer(e, SDL_EVENT_MOUSE_MOTION, {pin.x - 4, pin.y});
  auto labeled = frame(e, *draw, out / "wire-number.png", pin);
  pointer(e, SDL_EVENT_MOUSE_MOTION, {25, 150});
  auto plain = frame(e, *draw, out / "wire-plain.png", pin);
  check(!changed_pixels(labeled, plain, {-12, -31, 19, 13}) &&
            changed_pixels(labeled, plain, {-16, 10, 25, 22}) > 10,
        "Wire number disappeared or covered the adjacent input");

  // Reveal the keyboard destination with the expanded library covering the lower board.
  auto id = part(g, Kind::MulConst, 720, 660);
  e.s.history = History(g);
  e.s.library.push_back({"차이", "2-2", g, 1, 1});
  e.s.drawer = true;
  e.s.camera = {0, 0, 1.35};
  e.s.camera.x = e.w / 2 - 720 * e.s.camera.z;
  e.board_node = id;
  e.setup_controls();
  e.key(SDLK_W, SDL_KMOD_NONE);
  frame(e, *draw, out / "drawer-focus.png", {720, 605});
  frame(e, *draw, out / "drawer-target.png", e.screen(anchor(*g.find(id))));
  for (auto z : {.55, 1.35, 1.8}) {
    e.s.camera = {e.w / 2 - 720 * z, e.h - 660 * z, z};
    e.key(SDLK_W, SDL_KMOD_NONE);
    auto box = e.node_bounds(*e.graph().find(id));
    check(box.y >= kHeaderHeight && box.y + box.h <= e.dock_box().y - 8, "Keyboard destination behind the library");
  }
}
void pin_focus(const fs::path& out) {
  auto e = board();
  auto g = e.graph();
  auto id = part(g, Kind::MulConst, 420, 300);
  e.s.history = History(g);
  e.s.settings.reduced = true;
  e.board_node = id;
  e.focus_board();
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  Pt center{640, 360};
  for (double zoom : {.55, 1.35, 1.8}) {
    for (int slot : {0, 1}) {
      e.board_slot = slot;
      auto pin = *e.board_point();
      e.s.camera = {center.x - pin.x * zoom, center.y - kHeaderHeight - pin.y * zoom, zoom};
      auto file = out / ("pin-focus-" + std::to_string(zoom) + "-" + std::to_string(slot) + ".png");
      auto pixels = frame(e, *draw, file, center);
      int x = pixels->w / 2, y = pixels->h / 2;
      int rim = std::lround(2 * zoom * pin_radius(*g.find(id)));
      check(channel(*pixels, x, y - rim - 5) > 210, "Focus stroke obscures the socket rim");
      check(channel(*pixels, x, y - rim - 10) < 120, "No visible keyboard focus outside socket");
      auto hint = e.detail_box(*g.find(id), center.x, 295, 26);
      auto body = body_box(*g.find(id));
      auto corner = e.screen({body.x, body.y});
      check(!hint.overlaps({corner.x, corner.y, float(body.w * zoom), float(body.h * zoom)}),
            "Keyboard help covered the selected gate");
    }
  }
}
void shadows(const fs::path& out) {
  auto e = board();
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(e.w, e.h, 2));
  int min_depth = 1000, max_depth = 0;
  for (auto [scale, tag] : {std::pair{.55, "055"}, {1., "100"}, {1.8, "180"}}) {
    Graph g = make_board(sort2());
    auto id = part(g, Kind::Sub, 500, 300);
    e.s.history = History(g);
    e.reset_selection();
    e.piece_motion.clear();
    e.s.settings.reduced = false;
    Pt at{680, 445};
    e.s.camera = {at.x - 550 * scale, at.y - kHeaderHeight - 340 * scale, scale};
    auto start = e.screen(anchor(*e.graph().find(id)));
    pointer(e, SDL_EVENT_MOUSE_BUTTON_DOWN, start);
    pointer(e, SDL_EVENT_MOUSE_MOTION, at);
    auto moved = e.screen(anchor(*e.graph().find(id)));
    check(e.gesture == Gesture::Move && std::hypot(moved.x - at.x, moved.y - at.y) < .1,
          "Gate detached from cursor");
    auto file = [&](const char* suffix) { return out / (std::string("sub-") + tag + "-" + suffix + ".png"); };
    auto lifted = frame(e, *draw, file("lift"), at);
    pointer(e, SDL_EVENT_MOUSE_BUTTON_UP, at);
    check(landed_together(e, {id}), "Drop did not start settling");
    auto middle = frame(e, *draw, file("settle"), at, 70);
    auto rest = frame(e, *draw, file("rest"), at, 180);
    check(lifted && middle && rest, "Pixel format");
    int x = rest->w / 2, bottom = rest->h / 2;
    for (int y = bottom; y < rest->h; ++y)
      if (channel(*rest, x, y) < 60) bottom = y;
    int full = 0, half = 0, depth = 0;
    auto lift_darkening = [&](int offset) {
      return channel(*rest, x, bottom + offset) - channel(*lifted, x, bottom + offset);
    };
    check(lift_darkening(5) > lift_darkening(16) + 18 && lift_darkening(16) > 32,
          "Picked gate lacks visibly separate near and far shadow layers");
    for (int y = bottom + 1; y < rest->h; ++y) {
      int base = channel(*rest, x, y);
      int dark = base - channel(*lifted, x, y);
      full += dark;
      half += base - channel(*middle, x, y);
      if (dark > 5) depth = y - bottom;
    }
    check(full > half && half > 20 && depth >= 18 && depth <= 38,
          "Expected full, settling and resting shadow below the body");
    min_depth = std::min(depth, min_depth);
    max_depth = std::max(depth, max_depth);
  }
  check(max_depth - min_depth <= 4, "Shadow offset changed with camera zoom");
}
}  // namespace

int main(int argc, char** argv) {
  @autoreleasepool {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--shots")) return 2;
    char tmp[] = "/tmp/nnc-gesture.XXXXXX";
    if (!mkdtemp(tmp)) return 1;
    try {
      check(SDL_Init(SDL_INIT_EVENTS) && TTF_Init(), SDL_GetError());
      fs::path out = argc == 3 ? argv[2] : tmp;
      fs::create_directories(out);
      inspection_during_edit();
      stacked_pins();
      drag_timing();
      layout_and_fit();
      wire_and_group();
      release_and_snap();
      wire_backwards();
      mac_pan();
      capture_handles();
      pass_sound();
      // Each scene owns a separate Metal target. Release temporary objects
      // before creating the next one, just as the recorder does between takes.
      for (auto scene : {selected_gate_close, toolbar_ink, pickup_and_landing, moving_stock_label, board_motion,
                         interrupted_pickups, wire_candidates, woven_cables, saved_chip_engraving, terminal_alignment,
                         concurrent_edits, signal_motion, first_counterexample, relu_comparison, shared_output,
                         task_preview, map_feedback, verdict_marks,
                         verdict_feedback, junction, placement, mixed_input, pin_focus, shadows}) {
        @autoreleasepool {
          scene(out);
        }
      }
      @autoreleasepool {
        moving_cable(out, argc == 3);
      }
      check(!SDL_WasInit(SDL_INIT_VIDEO) && !NSRunningApplication.currentApplication.active &&
                !NSApp.windows.count,
            "Gesture test activated desktop");
      TTF_Quit();
      SDL_Quit();
      fs::remove_all(tmp);
      puts("Gestures: routing, group edits, capture handles, lift shadows and saved-circuit engraving passed.");
      return 0;
    } catch (const std::exception& ex) {
      fprintf(stderr, "%s (fixture %s)\n", ex.what(), tmp);
      return 1;
    }
  }
}
