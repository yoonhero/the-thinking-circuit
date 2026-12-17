#include "paths.hpp"
#include "capture.hpp"
#include <algorithm>
#include <cmath>

namespace nnc {
namespace {
Box screen_area(const Editor& e) { return {0, kHeaderHeight, float(e.w), float(e.h - kHeaderHeight)}; }
Box constrain(Box box, Box area) {
  box.w = std::clamp(box.w, std::min(40.f, area.w), area.w);
  box.h = std::clamp(box.h, std::min(40.f, area.h), area.h);
  box.x = std::clamp(box.x, area.x, area.x + area.w - box.w);
  box.y = std::clamp(box.y, area.y, area.y + area.h - box.h);
  return box;
}
void end_capture(Editor& e) {
  e.crop.reset();
  e.crop_drag_origin.reset();
  e.crop_menu.reset();
  e.crop_save = false;
  e.show_capture = false;
  e.notice.clear();
  e.focus = "capture";
}
void start_capture(Editor& e) {
  e.end_search();
  e.cancel();
  e.notice.clear();
  Box area = screen_area(e);
  std::optional<Box> selected;
  auto include = [&](Pt point) {
    auto p = e.screen(point);
    if (!selected) selected = Box{p.x, p.y, 0, 0};
    auto& b = *selected;
    float right = std::max(b.x + b.w, p.x + 48), bottom = std::max(b.y + b.h, p.y + 48);
    b.x = std::min(b.x, p.x - 48);
    b.y = std::min(b.y, p.y - 48);
    b.w = right - b.x;
    b.h = bottom - b.y;
  };
  const auto& g = e.graph();
  for (auto id : e.selection) {
    const auto* n = g.find(id);
    if (!n) continue;
    auto b = body_box(*n);
    include({b.x, b.y});
    include({b.x + b.w, b.y + b.h});
    for (int i = 0; i < input_count(*n); ++i) include(port(*n, Side::In, i));
    for (int i = 0; i < output_count(*n); ++i) include(port(*n, Side::Out, i));
  }
  for (const auto& edge : g.edges)
    if (e.selection.contains(edge.from.node) && e.selection.contains(edge.to.node))
      for (auto p : path(g, edge).points) include(p);
  e.crop = constrain(selected.value_or(area), area);
  e.crop_grid = e.s.settings.grid;
  e.crop_labels = e.crop_values = true;
  e.crop_menu.reset();
  // Keep the graph selection intact for return from capture.
  e.focus = "capture-save";
}
Box menu_box(const Editor& e) {
  return {std::clamp(e.crop_menu->x, 6.f, e.w - 166.f), std::clamp(e.crop_menu->y, kHeaderHeight + 4.f, e.h - 152.f), 160,
          146};
}
float thumb_progress(const Editor& e, Uint64 now) {
  if (e.s.settings.reduced) return 1;
  float t = now + 5000 <= e.thumbnail_until ? 0 : std::min(float(now + 5000 - e.thumbnail_until) / 180.f, 1.f);
  return 1 - (1 - t) * (1 - t) * (1 - t);
}
bool has_thumb(const Editor& e, Uint64 now) {
  return now < e.thumbnail_until && !e.crop && e.page == Page::None && !e.armed && !e.draft && !e.paste;
}
Box thumbnail_box(const Editor& e, Uint64 now) {
  float transition = thumb_progress(e, now), scale = .98f + .02f * transition;
  // Leave room for both the close button and the full entrance motion.
  constexpr float width = 160, height = 97, slide = 14;
  const float right = e.w - 24.f;
  float bottom = e.h - 24.f;
  for (const auto& c : e.controls)
    if (c.box.y >= kHeaderHeight && c.box.x + c.box.w > right - width)
      bottom = std::min(bottom, c.box.y - 24);

  // Moving above one output can put the thumbnail on another. Recheck the entire bank.
  for (;;) {
    Box sweep{right - width, bottom - height - 6, width + 7, height + slide + 6};
    float next = bottom;
    for (const auto& n : e.graph().nodes) {
      if (n.kind != Kind::Output) continue;
      auto terminal = e.node_bounds(n);
      if (sweep.overlaps(terminal)) next = std::min(next, terminal.y - slide - 2);
    }
    if (next == bottom || next - height < kHeaderHeight + 8) break;
    bottom = next;
  }
  return {right - width * scale, bottom - height * scale + slide * (1 - transition), width * scale, height * scale};
}
void focus_frame(const Editor& e, Draw& d, const Control& control) {
  if (e.keyboard_focus && e.focus == control.id)
    d.frame(control.box.x - 2, control.box.y - 2, control.box.w + 4, control.box.h + 4, 1, kInk);
}
}  // namespace

void present_capture(Editor& e, Draw& d) {
  if (!e.show_capture) return;
  e.show_capture = false;
  if (d.capture_written())
    e.platform->export_png(utf8_path(e.capture_file));
  else
    e.action("capture-failed", e.s.text("Couldn't capture the image.", "캡처 이미지를 만들지 못했어요."));
}
void capture_resize(Editor& e, int width, int height) {
  e.pressed_control.clear();
  if (width <= 0 || height <= kHeaderHeight) return;
  Box old = screen_area(e);
  const bool full =
      e.crop && e.crop->x == old.x && e.crop->y == old.y && e.crop->w == old.w && e.crop->h == old.h;
  e.w = width;
  e.h = height;
  if (e.crop) {
    e.crop_drag_origin.reset();
    *e.crop = full ? screen_area(e) : constrain(*e.crop, screen_area(e));
  }
}
void capture_interrupt(Editor& e) {
  e.pressed_control.clear();
  if (e.crop_drag_origin) e.crop = e.crop_drag_origin;
  e.crop_drag_origin.reset();
  if (e.crop_menu) e.focus = "capture-save";
  e.crop_menu.reset();
}
void capture_context(Editor& e, Pt p) {
  if (!e.crop || e.export_busy) return;
  capture_interrupt(e);
  if (!e.crop->has(p)) return;
  e.crop_menu = p;
  e.focus = "capture-screen";
  e.setup_controls();
}
void capture_action(Editor& e, const std::string& id, const std::string& value) {
  e.pressed_control.clear();
  if (id == "capture-saved" || id == "capture-cancelled" || id == "capture-failed") {
    e.export_busy = false;
    if (id == "capture-failed") {
      e.say(value.empty() ? e.s.text("Couldn't save the image.", "이미지를 저장하지 못했어요") : value);
    } else if (id == "capture-saved" && e.crop) {
      std::swap(e.thumbnail_file, e.capture_file);
      ++e.thumbnail_version;
      e.thumbnail_until = SDL_GetTicks() + 5000;
      end_capture(e);
    } else if (id == "capture-saved") {
      e.thumbnail_until = 0;
      e.focus = "capture";
    }
    return;
  }
  if (e.export_busy) return;
  if (id == "capture") {
    if (!e.crop) start_capture(e);
    return;
  }
  if (id == "capture-thumbnail-close") {
    e.thumbnail_until = 0;
    e.focus = "capture";
    return;
  }
  if (id == "capture-thumbnail") {
    if (has_thumb(e, SDL_GetTicks()) && e.platform) {
      e.notice.clear();
      e.export_busy = true;
      e.platform->export_png(utf8_path(e.thumbnail_file));
    }
    return;
  }
  if (!e.crop) return;
  if (id == "capture-close") {
    end_capture(e);
    return;
  }
  if (id == "capture-save") {
    e.notice.clear();
    e.focus = id;
    e.crop_menu.reset();
    e.crop_drag_origin.reset();
    e.crop_save = true;
    e.export_busy = true;
    return;
  }
  if (id == "capture-screen")
    e.crop = screen_area(e);
  else if (id == "capture-grid")
    e.crop_grid = !e.crop_grid;
  else if (id == "capture-labels")
    e.crop_labels = !e.crop_labels;
  else if (id == "capture-values")
    e.crop_values = !e.crop_values;
  else
    return;
  e.crop_menu.reset();
  e.focus = "capture-save";
}
void capture_controls(Editor& e, Uint64 now) {
  auto add = [&](Box b, std::string id, std::string label) {
    e.controls.push_back({b, std::move(id), std::move(label), !e.export_busy});
  };
  if (!e.crop) {
    if (e.thumbnail_until && now >= e.thumbnail_until) {
      e.thumbnail_until = 0;
      if (e.focus.starts_with("capture-thumbnail")) e.focus = "capture";
    }
    if (has_thumb(e, now)) {
      Box b = thumbnail_box(e, now);
      add(b, "capture-thumbnail", e.s.text("Save capture again", "캡처 이미지 다시 저장"));
      add({b.x + b.w - 17, b.y - 6, 24, 24}, "capture-thumbnail-close", e.s.text("Close preview", "캡처 미리보기 닫기"));
    }
    return;
  }
  if (e.crop_menu) {
    auto b = menu_box(e);
    float y = b.y + 5;
    auto item = [&](const char* id, const std::string& label) {
      add({b.x + 5, y, b.w - 10, 32}, id, label);
      y += 33;
    };
    item("capture-screen", e.s.text("Full screen", "화면 전체"));
    y += 4;
    item("capture-grid", e.crop_grid ? e.s.text("Grid · On", "격자 · 켜짐") : e.s.text("Grid · Off", "격자 · 꺼짐"));
    item("capture-labels", e.crop_labels ? e.s.text("Labels · On", "라벨 · 켜짐") : e.s.text("Labels · Off", "라벨 · 꺼짐"));
    item("capture-values", e.crop_values ? e.s.text("Values · On", "값 · 켜짐") : e.s.text("Values · Off", "값 · 꺼짐"));
    return;
  }
  Box b = *e.crop;
  float right = std::clamp(b.x + b.w - 16, 153.f, float(e.w - 6));
  float y = b.h >= 76 && b.w >= 178 ? b.y + b.h - 44 : b.y + b.h + 8;
  if (y + 36 > e.h - 4) y = std::max(kHeaderHeight + 4.f, b.y - 44);
  add({right - 147, y, 36, 36}, "capture-close", e.s.text("Close capture", "캡처 닫기"));
  add({right - 104, y, 104, 36}, "capture-save", e.export_busy ? e.s.text("Saving…", "저장 중") : e.s.text("Save image", "이미지 저장"));
}
void capture_down(Editor& e, Pt p) {
  if (!e.crop || e.export_busy) return;
  if (e.crop_menu) {
    e.crop_menu.reset();
    e.focus = "capture-save";
    return;
  }
  if (!screen_area(e).has(p)) return;
  e.focus = "capture-save";
  e.crop_drag_origin = e.crop;
  e.crop_handle = -1;
  const auto b = *e.crop;
  for (int i = 0; i < 4; ++i) {
    float x = (i == 0 || i == 3) ? b.x : b.x + b.w;
    float y = i < 2 ? b.y : b.y + b.h;
    if (std::abs(p.x - x) <= 12 && std::abs(p.y - y) <= 12) {
      e.crop_handle = i;
      return;
    }
  }
  if (!b.has(p)) e.crop_handle = 4;
}
void capture_move(Editor& e, Pt point) {
  if (!e.crop_drag_origin || e.export_busy) return;
  Box area = screen_area(e), b = *e.crop_drag_origin;
  Pt p{std::clamp(point.x, 0.f, float(e.w)), std::clamp(point.y, float(kHeaderHeight), float(e.h))};
  float dx = p.x - e.start.x, dy = p.y - e.start.y;
  if (!e.moved && std::hypot(dx, dy) <= 3) return;
  e.moved = true;
  if (e.crop_handle == -1) {
    b.x += dx;
    b.y += dy;
  } else if (e.crop_handle == 4) {
    b = {std::min(e.start.x, p.x), std::min(e.start.y, p.y), std::abs(dx), std::abs(dy)};
  } else {
    float right = b.x + b.w, end = b.y + b.h;
    if (e.crop_handle == 0 || e.crop_handle == 3)
      b.x = std::clamp(b.x + dx, 0.f, right - 40);
    else
      right = std::clamp(right + dx, b.x + 40, float(e.w));
    if (e.crop_handle < 2)
      b.y = std::clamp(b.y + dy, float(kHeaderHeight), end - 40);
    else
      end = std::clamp(end + dy, b.y + 40, float(e.h));
    b.w = right - b.x;
    b.h = end - b.y;
  }
  e.crop = constrain(b, area);
}
bool capture_key(Editor& e, SDL_Keycode key, SDL_Keymod mods) {
  if (!e.crop) return false;
  if (e.export_busy) return true;
  if (key == SDLK_APPLICATION || (key == SDLK_F10 && (mods & SDL_KMOD_SHIFT))) {
    e.keyboard_focus = true;
    e.mouse_after_focus = false;
    capture_context(e, e.crop->center());
  } else if (key == SDLK_ESCAPE) {
    if (e.crop_menu) {
      e.crop_menu.reset();
      e.focus = "capture-save";
    } else
      end_capture(e);
  } else if (key == SDLK_TAB || (e.crop_menu && (key == SDLK_UP || key == SDLK_DOWN))) {
    e.keyboard_focus = true;
    e.mouse_after_focus = false;
    e.setup_controls();
    int direction = key == SDLK_UP || (key == SDLK_TAB && (mods & SDL_KMOD_SHIFT)) ? -1 : 1;
    auto it = std::find_if(e.controls.begin(), e.controls.end(), [&](auto& c) { return c.id == e.focus; });
    int count = int(e.controls.size()),
        index = it == e.controls.end() ? (direction == 1 ? -1 : 0) : int(it - e.controls.begin());
    if (count) e.focus = e.controls[(index + direction + count) % count].id;
  } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
    e.setup_controls();
    auto it = std::find_if(e.controls.begin(), e.controls.end(), [&](auto& c) { return c.id == e.focus; });
    if (it != e.controls.end())
      e.action(it->id);
    else if (key != SDLK_SPACE)
      e.action("capture-save");
  }
  return true;
}
void draw_capture(Editor& e, Draw& d) {
  auto c = *e.crop;
  Color dim{kInk.r, kInk.g, kInk.b, .32f};
  d.rect(0, kHeaderHeight, e.w, c.y - kHeaderHeight, dim);
  d.rect(0, c.y + c.h, e.w, e.h - c.y - c.h, dim);
  d.rect(0, c.y, c.x, c.h, dim);
  d.rect(c.x + c.w, c.y, e.w - c.x - c.w, c.h, dim);
  d.frame(c.x, c.y, c.w, c.h, 1.5, kInk);
  for (int i = 0; i < 4; ++i) {
    float x = (i == 0 || i == 3) ? c.x : c.x + c.w, y = i < 2 ? c.y : c.y + c.h;
    d.rect(x - 5, y - 5, 10, 10, kPaper);
    d.rect(x - 3, y - 3, 6, 6, kInk);
  }
  if (e.crop_menu) {
    Box b = menu_box(e);
    d.round_rect(b.x, b.y, b.w, b.h, 6, kInk);
    d.round_rect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, 5, kPaper);
    d.rect(b.x + 8, b.y + 39, b.w - 16, 1, kFaint);
  }
  for (const auto& control : e.controls) {
    Box b = control.box;
    if (e.crop_menu) {
      bool selected = e.keyboard_focus && !e.mouse_after_focus ? control.id == e.focus : b.has(e.mouse);
      if (selected) d.round_rect(b.x, b.y, b.w, b.h, 4, kFaint);
      auto label = control.label.substr(0, control.label.find(" ·"));
      d.centered(label, {b.x + 9 + d.text_width(label, Font::Body) / 2, b.center().y}, Font::Body, kInk);
      if ((control.id == "capture-grid" && e.crop_grid) || (control.id == "capture-labels" && e.crop_labels) ||
          (control.id == "capture-values" && e.crop_values))
        d.image("sf:checkmark", b.x + b.w - 23, b.y + 9, 14, 14, kInk);
    } else if (control.id == "capture-save") {
      d.round_rect(b.x, b.y, b.w, b.h, 5, kInk);
      d.centered(control.label, b.center(), Font::Body, kPaper);
    } else {
      d.round_rect(b.x, b.y, b.w, b.h, 5, kPaper);
      d.image("sf:xmark", b.center().x - 7, b.center().y - 7, 14, 14, kInk);
    }
    if (!e.crop_menu || !e.mouse_after_focus) focus_frame(e, d, control);
  }
}
void draw_thumbnail(Editor& e, Draw& d, Uint64 now) {
  if (!has_thumb(e, now)) return;
  auto it =
      std::find_if(e.controls.begin(), e.controls.end(), [](auto& c) { return c.id == "capture-thumbnail"; });
  if (it == e.controls.end()) return;
  Box b = it->box;
  float alpha = .3f + .7f * thumb_progress(e, now);
  auto paper = kPaper;
  paper.a = alpha;
  auto ink = kInk;
  ink.a = alpha;
  // A solid ink backing shows through the paper when both layers fade in.
  d.round_rect(b.x, b.y, b.w, b.h, 6, paper);
  d.frame(b.x, b.y, b.w, b.h, 1, ink, 6);
  d.thumbnail(utf8_path(e.thumbnail_file), e.thumbnail_version, b.x + 5, b.y + 5, b.w - 10, b.h - 10, alpha);
  focus_frame(e, d, *it);
  auto close = std::find_if(e.controls.begin(), e.controls.end(),
                            [](auto& c) { return c.id == "capture-thumbnail-close"; });
  if (close != e.controls.end()) {
    auto p = close->box.center();
    d.disc(p.x, p.y, 11, paper);
    d.ring(p.x, p.y, 10.5f, 1, ink);
    d.image("sf:xmark", p.x - 5, p.y - 5, 10, 10, ink);
    focus_frame(e, d, *close);
  }
}
}  // namespace nnc
