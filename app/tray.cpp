#include "editor.hpp"
#include "motion.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
constexpr Color accent{.04, .39, .33};
constexpr Color empty{.80, .81, .78};

struct TrayArt {
  Pt center;
  float scale;
};

TrayArt artwork(Draw& d, const Node& n, Pt axis, float amount) {
  const bool chip = n.kind == Kind::Circuit;
  float scale = (chip ? .42f : Editor::tray_gate_scale) * (1 + .075f * amount);
  if (chip) {
    auto name = d.fitted_text(n.name, Font::Small, 72);
    axis.x -= (d.text_width(name, Font::Small) + 14) / 2;
  }
  axis.y -= body_box(n).center().y * scale + 4 * amount;
  return {axis, scale};
}

Editor::PickupImage interpolate(const Editor::PickupImage& a, const Editor::PickupImage& b, float t) {
  auto mix = [&](float x, float y) { return std::lerp(x, y, t); };
  auto pt = [&](Pt x, Pt y) { return Pt{mix(x.x, y.x), mix(x.y, y.y)}; };
  return {pt(a.center, b.center),
          mix(a.scale, b.scale),
          mix(a.expansion, b.expansion),
          {pt(a.pose.stretch, b.pose.stretch), mix(a.pose.shadow, b.pose.shadow), mix(a.pose.tilt, b.pose.tilt),
           mix(a.pose.opacity, b.pose.opacity)}};
}

Box floating_piece(Draw& d, const Editor& e, const Node& n, const Editor::PickupImage& image, float opacity = 1) {
  const auto& [center, scale, amount, pose] = image;
  auto bounds = e.node_bounds(n);
  const auto base = e.screen(anchor(n));
  const float ratio = scale / e.s.camera.z;
  bounds = {center.x + (bounds.x - base.x) * ratio, center.y + (bounds.y - base.y) * ratio, bounds.w * ratio,
            bounds.h * ratio};
  e.dim_tray(d, bounds, smooth(amount * 2.5f) * pose.shadow * opacity);
  d.transform(center.x, center.y, scale);
  draw_gate_shadow(d, n, {}, false, scale / std::lerp(.51f, 1.f, amount), pose.shadow, pose.opacity * opacity);
  draw_gate(d, n, {}, 1, false, pose.opacity * opacity, amount < .5f ? GateView::Tray : GateView::Ghost,
            smooth(2 * amount - 1), pose.stretch, n.circuit ? 0 : pose.tilt);
  d.transform(0, 0, 1);
  return bounds;
}

float flash(Uint64 now, std::span<const Uint64> times, int tick) {
  if (tick < 0 || tick >= int(times.size())) return 0;
  return 1 - motion_ease(elapsed_ms(now, times[tick]) / 180, {0, 0}, {.58f, 1});
}

void stock(Draw& d, Pt center, int limit, int left, int requested, Uint64 now, std::span<const Uint64> times) {
  for (int i = 0; i < limit; ++i) {
    float x = center.x + (i - (limit - 1) * .5f) * 16, y = center.y + 23;
    bool reserved = i < left && i >= left - requested;
    bool deficit = i >= left && i < requested;
    float kick = flash(now, times, i - left);
    float width = 11 + 4 * kick;
    Color ink = deficit ? kRed : reserved ? accent : i < left ? kInk : empty;
    if (kick > 0 && !deficit)
      ink = {std::lerp(empty.r, kInk.r, kick), std::lerp(empty.g, kInk.g, kick),
             std::lerp(empty.b, kInk.b, kick)};
    d.round_rect(x - width / 2, y - 1.5f, width, 3, 1.5f, ink);
    if (reserved || deficit)
      for (float dx : {-2.f, 2.f}) d.stroke({{x + dx - 1, y + 1.5f}, {x + dx + 1, y - 1.5f}}, 1.3, kBoard);
  }
}
}  // namespace

PiecePose Editor::pickup_pose(Uint64 now) const {
  const float stretch = s.settings.reduced ? 1 : 1 + .065f * bounce(elapsed_ms(now, pick_at) / 160);
  const float tilt = s.settings.reduced ? 0 : drag_tilt * std::exp(-elapsed_ms(now, drag_at) / 70);
  return {{stretch, stretch}, 1, tilt, .92f};
}

void Editor::pick() {
  pick_at = drag_at = SDL_GetTicksNS();
  drag_tilt = drag_speed = 0;
  if (gesture == Gesture::Move && !s.settings.reduced) {
    for (auto id : selection) {
      PiecePose from{.shadow = 1};
      auto old = piece_motion.find(id);
      if (old != piece_motion.end() && !old->second.finished(pick_at)) {
        from = old->second.sample(pick_at);
        if (old->second.phase == PieceMotion::Hover) from.shadow = 1;
      }
      piece_motion[id] = {pick_at, PieceMotion::Lift, from};
    }
  }
  sound("pick");
}

void Editor::release_moving(bool moved) {
  const auto now = SDL_GetTicksNS();
  const float strength = PieceMotion::landing_strength(start, mouse);
  for (auto& [id, motion] : piece_motion) {
    if (motion.phase != PieceMotion::Lift) continue;
    const auto from = motion.sample(now, id == node_id ? pickup_pose(now).tilt : 0);
    motion = {now, moved ? PieceMotion::Land : PieceMotion::Release, from, strength};
  }
}

std::map<Kind, int> Editor::tray_usage(const Graph& g) const {
  if (!s.puzzle.sorters || definition_edit) return part_counts(g);
  std::map<Kind, int> counts;
  for (const auto& n : g.nodes) ++counts[n.kind];
  return counts;
}

void Editor::draw_tray_piece(Draw& d, const Control& c, const Node& n, int limit, int used, int reserved,
                             bool highlighted, float step) {
  const auto r = c.box;
  const auto p = r.center();
  const bool available = !armed && !paste && !draft && gesture == Gesture::None && page == Page::None;
  const bool hot = highlighted && available;
  const bool keys = keyboard_focus && !mouse_after_focus;
  const bool hinted = s.guide && available && !definition_edit && c.enabled && hot && s.puzzle.in_tutorial();
  const bool picked = armed && armed->kind == n.kind;
  const bool lift = (hot || (picked && !key_drop && tray_box().has(mouse))) && c.enabled && !s.settings.reduced;
  float& t = tray_lift[n.kind];
  t = std::clamp(t + (lift ? step : -step), 0.f, 1.f);
  const float amount = smooth(t);
  if (hinted || picked || hot) {
    const Color cue = !c.enabled ? (picked ? kRed : kMute) : hinted || picked || keys ? accent : kInk;
    for (int x : {-1, 1})
      for (int y : {-1, 1}) {
        Pt corner{p.x + x * (r.w / 2 - 1), p.y + y * (r.h / 2 - 1)};
        d.stroke({{corner.x - x * 9, corner.y}, corner, {corner.x, corner.y - y * 9}}, 1.6, cue);
      }
  }
  const Pt axis{p.x, p.y - (definition_edit ? 0 : 4)};
  auto art = artwork(d, n, axis, picked ? 0 : amount);
  if (n.circuit) {
    auto name = d.fitted_text(n.name, Font::Small, 72);
    d.centered(name, {p.x + port(n, Side::Out).x * .42f + 7, axis.y}, Font::Small, c.enabled ? kInk : kMute);
  }
  if (!picked && amount > 0) {
    auto b = gate_image_box(n, art.center, art.scale);
    d.shadow(gate_asset(n, false), b.x, b.y, b.w, b.h, 6 * amount, 3, {.08, .09, .07, .20f * amount});
  }
  std::span<const Uint64> times;
  if (auto it = stock_times.find(n.kind); it != stock_times.end()) times = it->second;
  float opacity =
      picked ? .16f : std::lerp(c.enabled ? 1.f : .33f, .16f, (1 - amount) * flash(tray_frame, times, 0));
  if (returning && !returning->shelf && returning->piece.kind == n.kind) {
    returning->destination = PickupImage{art.center, art.scale, 0, {.opacity = opacity}};
    auto from = returning->from.center;
    float gap = std::hypot(art.center.x - from.x, art.center.y - from.y) * (1 - returning->progress(tray_frame));
    const float refill = armed ? workbench_ease(elapsed_ms(tray_frame, pick_at) / 50) : 0;
    opacity = std::lerp(.16f * smooth((gap - 12) / 42), opacity, refill);
  }
  if (picked && !key_drop && pickup_slot == c.box)
    opacity *= smooth(std::hypot(mouse.x - start.x, mouse.y - start.y) / 48);
  if (n.kind == Kind::Sub && board_entry && board_entry->carries_minus() && tray_frame < guide_started)
    opacity = 0;
  if (opacity > 0) draw_gate(d, n, art.center, art.scale, false, opacity, GateView::Tray);
  stock(d, p, limit, limit - used, reserved, tray_frame, times);
}

Box Editor::stock_tip(Box piece, float width) const {
  const auto dock = dock_box();
  const float x = std::clamp(piece.center().x - width / 2, 6.f, w - width - 6);
  constexpr float top = kHeaderHeight + 6;
  const float y = std::clamp(piece.center().y - 12, top, dock.y - 30);
  Box above{x, std::min(piece.y - 36, dock.y - 31), width, 24};
  Box below{x, piece.y + piece.h + 18, width, 24};
  Box left{piece.x - width - 12, y, width, 24}, right{piece.x + piece.w + 12, y, width, 24};
  // A neighbouring number or a socket may occupy the only space between the piece and the tray.
  for (Box b : {paste ? below : above, paste ? above : below, right, left, Box{x, top + 2, width, 24}}) {
    if (b.x < 6 || b.x + width > w - 6 || b.y < top || b.y + 30 > h || b.overlaps(dock) || b.overlaps(piece) ||
        b.overlaps(history_box()) || b.overlaps(inspection_box()))
      continue;
    if (std::any_of(controls.begin(), controls.end(), [&](const Control& c) { return c.box.overlaps(b); }))
      continue;
    Box clear{b.x - 4, b.y - 4, width + 8, 32};
    if (std::none_of(graph().nodes.begin(), graph().nodes.end(),
                     [&](const Node& n) { return node_bounds(n).overlaps(clear); }))
      return b;
  }
  return {x, std::clamp(above.y, top, dock.y - 30), width, 24};
}

// Keep the targets fixed. Only fade ink the moving piece would obscure.
void Editor::dim_tray(Draw& d, Box bounds, float amount) const {
  const float cover = smooth((bounds.y + bounds.h - tray_box().y - 10) / 34.f) * amount;
  if (cover == 0) return;
  for (const auto& c : controls) {
    if (!c.number_key && c.id != "dock") continue;
    const auto b = c.box;
    float fade = smooth(((bounds.w + b.w) / 2 + 9 - std::abs(bounds.center().x - b.center().x)) / 28.f);
    if (fade > 0) d.rect(b.x, b.y, b.w, b.h, {kBoard.r, kBoard.g, kBoard.b, .88f * cover * fade});
  }
}

Box Editor::draw_pickup(Draw& d, Pt cursor, Pt target, PiecePose pose) {
  const bool over_tray = over_tray_or_margin(cursor);
  if (!over_tray && !placement_area(cursor)) return {};
  const PickupImage board{screen(target), float(s.camera.z), 1, pose};
  displayed_pickup = board;
  if (over_tray) {
    // Progress is the distance along the pointer's ray to the edge, independent of the drag speed.
    const auto tray = tray_box();
    const Pt origin = pickup_slot ? start : tray.center();
    const Pt p = pickup_slot ? pickup_slot->center() : origin;
    auto art = artwork(d, *armed, {p.x, p.y - (definition_edit ? 0 : 4)},
                       pickup_slot ? smooth(tray_lift.at(armed->kind)) : 0);
    if (!pickup_slot) art.center.x = p.x;
    auto fraction = [](float delta, float distance) { return delta / std::max(1.f, distance); };
    const float distance = std::max({fraction(origin.y - cursor.y, origin.y - tray.y),
                                     fraction(origin.x - cursor.x, origin.x - tray.x),
                                     fraction(cursor.x - origin.x, tray.x + tray.w - origin.x)});
    // Start expanding before the pointer accelerates through the last few pixels of the tray.
    const float amount = s.settings.reduced ? 0.f : motion_ease(distance, {.15f, .05f}, {.58f, .95f});
    // Keep the small silhouette on screen through the non-droppable margin below the tray.
    const float y = std::min(art.center.y + cursor.y - origin.y, tray.y + tray.h - 8);
    PickupImage source{{art.center.x + cursor.x - origin.x, y}, art.scale, 0, pose};
    // A re-grab changes the start of the pull. Going straight back to the board
    // need never shrink the piece all the way to the size of the tray icon.
    if (pickup_start && pickup_slot) {
      const float t = smooth(elapsed_ms(tray_frame, pick_at) / 65);
      source = interpolate(*pickup_start, source, t);
      if (t >= 1 || amount >= 1) pickup_start.reset();
    }
    displayed_pickup = interpolate(source, board, amount);
  } else
    pickup_start.reset();
  return floating_piece(d, *this, *armed, *displayed_pickup);
}

// Only explicit cancellation returns the last visible image. Clearing the editor for a
// commit, a focus change or a modal should never manufacture a second piece.
void Editor::put_back() {
  if (armed || draft || (gesture == Gesture::Move && moved)) sound("cancel");
  std::optional<TrayReturn> back;
  if (armed && displayed_pickup && !s.settings.reduced) {
    const Pt p = pickup_slot.value_or(tray_box()).center();
    const auto from = displayed_pickup->center;
    const float duration = 86 + std::min(60.f, std::hypot(p.x - from.x, p.y - from.y) * .32f);
    back = TrayReturn{*armed, *displayed_pickup, SDL_GetTicksNS(), duration, picked_from_shelf, {}};
  }
  cancel();
  returning = std::move(back);
  if (returning) displayed_pickup = returning->from;
}

void Editor::draw_return(Draw& d, Uint64 now) {
  const auto& a = returning->from;
  const auto& b = *returning->destination;
  const float distance = std::hypot(b.center.x - a.center.x, b.center.y - a.center.y);
  const float t = returning->progress(now);
  auto image = interpolate(a, b, t);
  image.center.y -= 4 * t * (1 - t) * std::min(14.f, distance * .08f);
  if (!armed) displayed_pickup = image;
  const float opacity = armed ? 1 - workbench_ease(elapsed_ms(now, pick_at) / 50) : 1;
  floating_piece(d, *this, returning->piece, image, opacity);
}
}  // namespace nnc
