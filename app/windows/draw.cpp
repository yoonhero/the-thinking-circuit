// Windows software backend. Interactive and offscreen rendering share one opaque ARGB canvas.
#include "gates.hpp"
#include "icons.hpp"
#include "art.hpp"
#include "display.hpp"
#include "unicode.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <plutovg.h>
#include <memory>
#include <stdexcept>
#include <tuple>

namespace nnc {
namespace {
struct FreeSurface {
  void operator()(SDL_Surface* p) const { SDL_DestroySurface(p); }
};
using Surface = std::unique_ptr<SDL_Surface, FreeSurface>;
struct CloseFont {
  void operator()(TTF_Font* p) const { TTF_CloseFont(p); }
};
struct Label {
  Surface pixels;
  Pt center;
};
int px(float x) {
  return int(std::round(x));
}
Uint8 byte(float x) {
  return Uint8(px(255 * std::clamp(x, 0.f, 1.f)));
}

class WindowsDraw final : public Draw {
  SDL_Window* window;
  Surface target, thumb;
  std::unique_ptr<plutovg_canvas_t, decltype(&plutovg_canvas_destroy)> canvas{nullptr,
                                                                              plutovg_canvas_destroy};
  std::map<Font, std::unique_ptr<TTF_Font, CloseFont>> fonts;
  std::map<std::pair<Font, std::string>, Label> labels;
  std::map<std::string, Surface> images;
  std::map<std::tuple<std::string, int, int>, Surface> shadows;
  uint64_t thumb_version = 0, start_ns = 0;
  std::string shot;
  bool written = false;
  Color background = kBoard;
  Pt offset{};
  float density = 0, zoom = 1;
  auto* vg() const { return canvas.get(); }
  void paint(Color color) {
    plutovg_canvas_set_rgba(vg(), color.r, color.g, color.b, std::clamp(color.a, 0.f, 1.f));
  }
  void line(float t, Color c, plutovg_line_cap_t cap) {
    paint(c);
    plutovg_canvas_set_line_width(vg(), t);
    plutovg_canvas_set_line_cap(vg(), cap);
    plutovg_canvas_stroke(vg());
  }
  SDL_Rect area(float x, float y, float w, float h) const {
    int l = px((offset.x + x * zoom) * density), t = px((offset.y + y * zoom) * density);
    return {l, t, px((offset.x + (x + w) * zoom) * density) - l,
            px((offset.y + (y + h) * zoom) * density) - t};
  }
  void blit(SDL_Surface* src, SDL_Rect dst, Color tint, const SDL_Rect* part = nullptr) {
    if (!src || dst.w <= 0 || dst.h <= 0 || tint.a <= 0) return;
    SDL_SetSurfaceColorMod(src, byte(tint.r), byte(tint.g), byte(tint.b));
    SDL_SetSurfaceAlphaMod(src, byte(tint.a));
    SDL_BlitSurfaceScaled(src, part, target.get(), &dst, SDL_SCALEMODE_LINEAR);
  }
  SDL_Surface* bitmap(const std::string& name) {
    auto& cached = images[name];
    if (cached) return cached.get();
    auto pixels =
        name.starts_with("sf:") ? raster(name, 4, control_svg(name.substr(3))) : raster(name + ".svg", 4);
    Surface src(SDL_CreateSurfaceFrom(pixels.width(), pixels.height(), SDL_PIXELFORMAT_RGBA32, pixels.data(),
                                      pixels.stride()));
    if (!src) throw std::runtime_error(SDL_GetError());
    cached.reset(SDL_ConvertSurface(src.get(), SDL_PIXELFORMAT_ARGB8888));
    if (!cached) throw std::runtime_error(SDL_GetError());
    SDL_SetSurfaceBlendMode(cached.get(), SDL_BLENDMODE_BLEND);
    return cached.get();
  }
  void load_fonts() {
    labels.clear();
    fonts.clear();
    const int sizes[] = {12, 14, 16, 21, 10, 24, 13, 16};
    for (int i = 0; i < 8; ++i) {
      auto f = Font(i);
      bool mono = f == Font::Mono || f == Font::Constant || f == Font::Micro;
      // Both pinned variable fonts have named instances 4/6/7 for Regular/Semibold/Bold.
      // The default coordinates in Noto Sans KR select Thin (100).
      int instance = f == Font::Title || f == Font::Constant ? 7 : f == Font::Goal ? 6 : 4;
      auto props = SDL_CreateProperties();
      SDL_SetStringProperty(props, TTF_PROP_FONT_CREATE_FILENAME_STRING,
                            art(mono ? "Mono.ttf" : "Korean.ttf").c_str());
      SDL_SetFloatProperty(props, TTF_PROP_FONT_CREATE_SIZE_FLOAT, sizes[i] * density);
      SDL_SetNumberProperty(props, TTF_PROP_FONT_CREATE_FACE_NUMBER, instance << 16);
      auto* face = TTF_OpenFontWithProperties(props);
      SDL_DestroyProperties(props);
      if (!face) throw std::runtime_error(SDL_GetError());
      fonts[f].reset(face);
      if (mono) TTF_AddFallbackFont(face, fonts.at(Font::Body).get());
    }
  }
  const Label* glyphs(const std::string& s, Font f) {
    if (s.empty()) return nullptr;
    auto key = std::make_pair(f, s);
    if (auto it = labels.find(key); it != labels.end()) return &it->second;
    Surface raw(TTF_RenderText_Blended(fonts.at(f).get(), s.data(), s.size(), {255, 255, 255, 255}));
    if (!raw) return nullptr;
    Surface img(SDL_ConvertSurface(raw.get(), SDL_PIXELFORMAT_ARGB8888));
    if (!img) return nullptr;
    int l = img->w, r = 0, t = img->h, b = 0;
    for (int y = 0; y < img->h; ++y) {
      auto* row = reinterpret_cast<Uint32*>(static_cast<Uint8*>(img->pixels) + y * img->pitch);
      for (int x = 0; x < img->w; ++x) {
        if ((row[x] >> 24) < 64) continue;
        l = std::min(l, x);
        r = std::max(r, x + 1);
        t = std::min(t, y);
        b = y + 1;
      }
    }
    SDL_SetSurfaceBlendMode(img.get(), SDL_BLENDMODE_BLEND);
    Label value{std::move(img), {(l + r) / (2 * density), (t + b) / (2 * density)}};
    if (labels.size() >= 1024) labels.clear();
    return &labels.emplace(std::move(key), std::move(value)).first->second;
  }

 public:
  explicit WindowsDraw(SDL_Window* w) : window(w) {}
  void resize_target(int w, int h, float scale) override {
    if (w < 1 || h < 1 || scale <= 0) return;
    if (!target || w != target->w || h != target->h) {
      canvas.reset();
      target.reset(SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ARGB8888));
      if (!target) throw std::runtime_error(SDL_GetError());
      SDL_SetSurfaceBlendMode(target.get(), SDL_BLENDMODE_NONE);
      auto* surface =
          plutovg_surface_create_for_data(static_cast<unsigned char*>(target->pixels), w, h, target->pitch);
      canvas.reset(plutovg_canvas_create(surface));
      plutovg_surface_destroy(surface);
      plutovg_canvas_set_line_join(vg(), PLUTOVG_LINE_JOIN_ROUND);
      plutovg_canvas_save(vg());
    }
    if (scale != density) {
      density = scale;
      load_fonts();
    }
  }
  bool acquire() override {
    if (window) {
      int w, h;
      SDL_GetWindowSizeInPixels(window, &w, &h);
      if (w < 1 || h < 1 || (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)) {
        SDL_Delay(30);
        return false;
      }
      resize_target(w, h, display_scale(window, w, h));
    }
    start_ns = SDL_GetTicksNS();
    transform(0, 0, 1);
    clip({0, 0}, {target->w / density, target->h / density});
    SDL_FillSurfaceRect(
        target.get(), nullptr,
        SDL_MapSurfaceRGB(target.get(), byte(background.r), byte(background.g), byte(background.b)));
    return true;
  }
  void present(std::function<void(uint64_t)> done) override {
    if (!shot.empty()) {
      if (!SDL_SaveBMP(target.get(), shot.c_str())) throw std::runtime_error(SDL_GetError());
      shot.clear();
    }
    if (window) {
      auto* screen = SDL_GetWindowSurface(window);
      if (!screen || !SDL_BlitSurface(target.get(), nullptr, screen, nullptr) ||
          !SDL_UpdateWindowSurface(window))
        throw std::runtime_error(SDL_GetError());
      const auto elapsed = SDL_GetTicksNS() - start_ns;
      if (elapsed < 16666667) SDL_DelayNS(16666667 - elapsed);
    }
    if (done) done(0);  // No compositor timestamp from SDL_UpdateWindowSurface.
  }
  void save_next(const std::string& p) override { shot = p; }
  void clear(Color c) override { background = c; }
  void transform(float x, float y, float z) override {
    offset = {x, y};
    zoom = z;
    const plutovg_matrix_t matrix{z * density, 0, 0, z * density, x * density, y * density};
    plutovg_canvas_set_matrix(vg(), &matrix);
  }
  void clip(Pt a, Pt b) override {
    plutovg_canvas_restore(vg());
    plutovg_canvas_save(vg());
    plutovg_canvas_reset_matrix(vg());
    SDL_Rect box{px(a.x * density), px(a.y * density), px(b.x * density) - px(a.x * density),
                 px(b.y * density) - px(a.y * density)};
    SDL_SetSurfaceClipRect(target.get(), &box);
    plutovg_canvas_clip_rect(vg(), box.x, box.y, box.w, box.h);
    transform(offset.x, offset.y, zoom);
  }
  void rect(float x, float y, float w, float h, Color c) override {
    paint(c);
    plutovg_canvas_fill_rect(vg(), x, y, w, h);
  }
  void round_rect(float x, float y, float w, float h, float r, Color c) override {
    if (w <= 0 || h <= 0) return;
    paint(c);
    plutovg_canvas_round_rect(vg(), x, y, w, h, r, r);
    plutovg_canvas_fill(vg());
  }
  void frame(float x, float y, float w, float h, float t, Color c, float r) override {
    r = std::max(0.f, r - t / 2);
    plutovg_canvas_round_rect(vg(), x + t / 2, y + t / 2, w - t, h - t, r, r);
    line(t, c, PLUTOVG_LINE_CAP_BUTT);
  }
  void disc(float x, float y, float r, Color c) override {
    if (r <= 0) return;
    paint(c);
    plutovg_canvas_circle(vg(), x, y, r);
    plutovg_canvas_fill(vg());
  }
  void ring(float x, float y, float r, float t, Color c) override {
    if (r <= 0) return;
    plutovg_canvas_circle(vg(), x, y, r);
    line(t, c, PLUTOVG_LINE_CAP_ROUND);
  }
  void world_grid(Pt a, Pt b, Color c) override {
    paint(c);
    for (float y = 10 + 20 * std::ceil((a.y - 11) / 20); y <= b.y + 1; y += 20) {
      for (float x = 10 + 20 * std::ceil((a.x - 11) / 20); x <= b.x + 1; x += 20)
        plutovg_canvas_circle(vg(), x, y, 1);
      plutovg_canvas_fill(vg());
    }
  }
  void path(const std::vector<Pt>& p) {
    if (p.size() < 2) return;
    plutovg_canvas_move_to(vg(), p[0].x, p[0].y);
    for (size_t i = 1; i < p.size(); ++i) plutovg_canvas_line_to(vg(), p[i].x, p[i].y);
  }
  void polyline(const std::vector<Pt>& p, float t, Color c) override {
    path(p);
    line(t, c, PLUTOVG_LINE_CAP_SQUARE);
  }
  void stroke(const std::vector<Pt>& p, float t, Color c) override {
    path(p);
    line(t, c, PLUTOVG_LINE_CAP_BUTT);
  }
  void cable(const std::vector<Pt>& pts, float t, Color c, CableStyle style, float start) override {
    if (pts.size() < 2 || t <= 0 || c.a <= 0) return;
    const bool dashed =
        style == CableStyle::Waiting || style == CableStyle::SelectedWaiting || style == CableStyle::Draft;
    const bool selected = style == CableStyle::Selected || style == CableStyle::SelectedWaiting;
    const float scale = zoom * density, radius = t * scale / 2;
    if (scale <= 0) return;
    SDL_Rect clip{};
    SDL_GetSurfaceClipRect(target.get(), &clip);
    auto clamp = [](float v) { return std::clamp(v, 0.f, 1.f); };
    auto smooth = [&](float u) {
      u = clamp(u);
      return u * u * (3 - 2 * u);
    };
    auto point = [&](Pt p) {
      return Pt{(offset.x + zoom * p.x) * density, (offset.y + zoom * p.y) * density};
    };
    float run = -start * scale;
    for (size_t i = 1; i < pts.size(); ++i) {
      auto a = point(pts[i - 1]), b = point(pts[i]);
      float dx = b.x - a.x, dy = b.y - a.y, len = std::hypot(dx, dy);
      if (len < .0001f) continue;
      float base = run;
      run += len;
      if (run <= 0) continue;
      // Scan the long axis. Work is proportional to the painted cable, even on a long diagonal.
      bool vertical = std::abs(dy) > std::abs(dx);
      if (vertical) {
        std::swap(a.x, a.y);
        std::swap(b.x, b.y);
        std::swap(dx, dy);
      }
      int left = vertical ? clip.y : clip.x, top = vertical ? clip.x : clip.y;
      int right = left + (vertical ? clip.h : clip.w), bottom = top + (vertical ? clip.w : clip.h);
      float reach = radius + 1;
      int begin = std::max(left, int(std::floor(std::min(a.x, b.x) - reach)));
      int end = std::min(right, int(std::ceil(std::max(a.x, b.x) + reach)));
      dx /= len;
      dy /= len;
      for (int u = begin; u < end; ++u) {
        float du = u + .5f - a.x, center = a.y + du * dy / dx;
        int low = std::max(top, int(std::floor(center - reach * 1.42f)));
        int high = std::min(bottom, int(std::ceil(center + reach * 1.42f)));
        for (int v = low; v < high; ++v) {
          float dv = v + .5f - a.y;
          float along = du * dx + dv * dy;
          float across = (dv * dx - du * dy) * (vertical ? -1.f : 1.f);
          float beyond = std::max({-along, along - len, -base - along, 0.f});
          float coverage = clamp(radius + .5f - std::sqrt(beyond * beyond + across * across));
          if (coverage <= 0) continue;
          float dist = (base + along) / scale;
          float light = 1;
          if (dashed) {
            float on = style == CableStyle::Draft ? 4.f : 3.f;
            float edge = std::abs(std::remainder(dist - on / 2, 9.f)) - on / 2;
            coverage = std::min(coverage, clamp(.5f - edge * scale));
          } else if (style != CableStyle::Clearance) {
            // The original Metal cable_ink formula in pixel coordinates, with analytic frequency fade.
            float side = std::clamp(across / radius, -1.f, 1.f);
            float crown = std::sqrt(1 - side * side);
            light = .65f + .58f * crown - .07f * side;
            float fade = 1 - smooth(((.74f + .24f * side * side) / scale - .18f) / .30f);
            if (fade > 0) {
              float wrap = across * (1 + .2f * side * side) / (2.5f * scale);
              float p = 3.14159265f * (dist / 2.9f + wrap), q = 3.14159265f * (dist / 2.9f - wrap + .32f);
              float cross = std::cos(p) * std::cos(q);
              light *= 1 + .24f * fade *
                               std::lerp(std::cos(2 * p), std::cos(2 * q), smooth((cross + .36f) / .72f));
            }
          }
          float stripe = selected ? clamp(.5f + .43f * scale - std::abs(across)) : 0;
          int x = vertical ? v : u, y = vertical ? u : v;
          auto& pixel = reinterpret_cast<Uint32*>(static_cast<Uint8*>(target->pixels) + y * target->pitch)[x];
          auto channel = [&](int shift, float ink, float bright) {
            float original = ((pixel >> shift) & 255) / 255.f;
            return Uint32(byte(
                       std::lerp(original, std::lerp(ink * light, bright, stripe), clamp(coverage * c.a))))
                   << shift;
          };
          pixel = 0xff000000 | channel(16, c.r, .969f) | channel(8, c.g, .969f) | channel(0, c.b, .953f);
        }
      }
    }
  }
  void image(const std::string& name, float x, float y, float w, float h, Color tint, Pt stretch,
             float tilt) override {
    auto* src = bitmap(name);
    if (stretch.x == 1 && stretch.y == 1 && tilt == 0) {
      blit(src, area(x, y, w, h), tint);
      return;
    }
    // Keep the two socket columns still while the center compresses on impact.
    int left = 0;
    auto pos = [&](float u) {
      float weight = std::clamp((62.f - std::abs(u - .5f) * 208) / 17, 0.f, 1.f);
      return x + w * (.5f + (u - .5f) * std::lerp(1.f, stretch.x, weight));
    };
    for (int i = 1; i <= 52; ++i) {
      int right = px(src->w * i / 52.f);
      SDL_Rect part{left, 0, right - left, src->h};
      float u = (i - .5f) / 52, weight = std::clamp((62.f - std::abs(u - .5f) * 208) / 17, 0.f, 1.f);
      float dh = h * (stretch.y - 1) * weight;
      float l = pos((i - 1) / 52.f), r = pos(i / 52.f);
      blit(src, area(l, y - dh / 2 + weight * tilt * (u - .5f) * w, r - l, h + dh), tint, &part);
      left = right;
    }
  }
  void chip_engraving(const Graph& g, float x, float y, float w, float h, bool compact,
                      float opacity) override {
    if (g.nodes.empty()) return;
    std::map<NodeId, Pt> points;
    auto count = [&](Kind k) {
      return int(std::count_if(g.nodes.begin(), g.nodes.end(), [&](const Node& n) { return n.kind == k; }));
    };
    int inputs = count(Kind::Input), outputs = count(Kind::Output), in = 0, out = 0;
    const float mid = y + h / 2, scale = w / kChipBodyWidth;
    auto [l, r] =
        std::minmax_element(g.nodes.begin(), g.nodes.end(), [](auto& a, auto& b) { return a.x < b.x; });
    auto [t, b] =
        std::minmax_element(g.nodes.begin(), g.nodes.end(), [](auto& a, auto& b) { return a.y < b.y; });
    Color ink{.42f, .46f, .48f, opacity * .7f};
    for (auto& n : g.nodes) {
      Pt p;
      if (n.kind == Kind::Input)
        p = {x, mid + scale * chip_port_y(inputs, in++)};
      else if (n.kind == Kind::Output)
        p = {x + w, mid + scale * chip_port_y(outputs, out++)};
      else {
        float u = (n.x - l->x) / std::max(1., r->x - l->x), v = (n.y - t->y) / std::max(1., b->y - t->y);
        p = {x + w * (.15f + .7f * u), y + h * (v < .5f ? .15f : .85f)};
        round_rect(p.x - 4 * scale, p.y - 2 * scale, 8 * scale, 4 * scale, scale, ink);
      }
      points[n.id] = p;
    }
    for (auto& e : g.edges) {
      auto a = points.at(e.from.node), b = points.at(e.to.node);
      float lane = a.x == x ? b.y : a.y;
      if (a.x == x && b.x == x + w) {
        // Keep the slot clear and give a crossed net a different path from a straight one.
        lane = mid + (a.y <= mid ? -1 : 1) * h * (a.y == b.y ? .32f : .21f);
      }
      float shoulder = std::min(w * .09f, std::abs(b.x - a.x) / 3);
      stroke({a,
              {a.x + shoulder, a.y},
              {a.x + shoulder, lane},
              {b.x - shoulder, lane},
              {b.x - shoulder, b.y},
              b},
             (compact ? 1.4f : 1.f) * scale, ink);
    }
  }
  // Blur the silhouette once per asset and spread, not once per gate per frame.
  // The original bitmaps are 4x. Average each 2x2 block and keep a 2x alpha mask.
  SDL_Surface* shadow_mask(const std::string& name, float width, float height, float spread) {
    auto* src = bitmap(name);
    int w = src->w / 2, h = src->h / 2;
    int rx = std::clamp(px(.4f * spread * w / width), 0, w - 1);
    int ry = std::clamp(px(.4f * spread * h / height), 0, h - 1);
    auto key = std::make_tuple(name, rx, ry);
    if (auto it = shadows.find(key); it != shadows.end()) return it->second.get();
    Surface mask(SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ARGB8888));
    if (!mask) throw std::runtime_error(SDL_GetError());
    auto row = [](SDL_Surface* surface, int y) {
      return reinterpret_cast<Uint32*>(static_cast<Uint8*>(surface->pixels) + y * surface->pitch);
    };
    std::vector<Uint8> a(w * h), b(w * h);
    for (int y = 0; y < h; ++y) {
      auto* top = row(src, 2 * y);
      auto* bottom = row(src, 2 * y + 1);
      for (int x = 0; x < w; ++x) {
        int i = 2 * x;
        a[y * w + x] =
            ((top[i] >> 24) + (top[i + 1] >> 24) + (bottom[i] >> 24) + (bottom[i + 1] >> 24) + 2) / 4;
      }
    }
    // Two separable box passes. Outside the padded SVG the shadow is transparent.
    auto blur = [&](int length, int stride, int lines, int step, int radius) {
      if (!radius) return;
      for (int i = 0; i < lines; ++i) {
        int offset = i * step, sum = 0;
        for (int j = 0; j < radius; ++j) sum += a[offset + j * stride];
        for (int j = 0; j < length; ++j) {
          if (j + radius < length) sum += a[offset + (j + radius) * stride];
          if (j > radius) sum -= a[offset + (j - radius - 1) * stride];
          b[offset + j * stride] = (sum + radius) / (radius * 2 + 1);
        }
      }
      a.swap(b);
    };
    for (int pass = 0; pass < 2; ++pass) {
      blur(w, 1, h, w, rx);
      blur(h, w, w, 1, ry);
    }
    for (int y = 0; y < h; ++y) {
      auto* dest = row(mask.get(), y);
      for (int x = 0; x < w; ++x) dest[x] = 0xffffff | (Uint32(a[y * w + x]) << 24);
    }
    SDL_SetSurfaceBlendMode(mask.get(), SDL_BLENDMODE_BLEND);
    if (shadows.size() >= 32) shadows.clear();
    return shadows.emplace(std::move(key), std::move(mask)).first->second.get();
  }
  void shadow(const std::string& name, float x, float y, float w, float h, float dy, float spread,
              Color tint) override {
    if (w <= 0 || h <= 0 || tint.a <= 0) return;
    blit(shadow_mask(name, w, h, spread), area(x, y + dy, w, h), tint);
  }
  void frost(float x, float y, float w, float h, float radius, float blur, Color tint,
             float opacity) override {
    auto box = area(x, y, w, h);
    if (box.w <= 0 || box.h <= 0 || opacity <= 0) return;
    if (blur > 0 && box.x >= 0 && box.y >= 0 && box.x + box.w <= target->w && box.y + box.h <= target->h) {
      // Successive half-size averages avoid aliasing thin circuit lines into the backdrop.
      Surface small;
      int width = box.w, height = box.h;
      for (float step = blur * density; step >= 1.5f; step *= .5f) {
        width = std::max(1, width / 2);
        height = std::max(1, height / 2);
        Surface next(SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888));
        if (!next || !SDL_BlitSurfaceScaled(small ? small.get() : target.get(), small ? nullptr : &box,
                                            next.get(), nullptr, SDL_SCALEMODE_LINEAR))
          break;
        SDL_SetSurfaceBlendMode(next.get(), SDL_BLENDMODE_NONE);
        small.swap(next);
      }
      if (small) {
        SDL_SetSurfaceBlendMode(small.get(), SDL_BLENDMODE_BLEND);
        const float mix = opacity * (1 - tint.a) / std::max(.0001f, 1 - opacity * tint.a);
        blit(small.get(), box, {1, 1, 1, mix});
      }
    }
    tint.a *= opacity;
    round_rect(x, y, w, h, radius, tint);
  }
  void capture_board(const std::string& file, float x, float y, float w, float h) override {
    written = false;
    // Derive the 2x file size from logical points. Rounding the screen pixels
    // first would change the exported dimensions at fractional display scales.
    SDL_FRect bounds{0, 0, std::round(target->w / density), std::round(target->h / density)};
    SDL_FRect requested{x, y, w, h}, crop;
    if (!SDL_GetRectIntersectionFloat(&requested, &bounds, &crop)) return;
    SDL_Rect pixels{px(crop.x * density), px(crop.y * density), px(crop.w * density), px(crop.h * density)};
    pixels.w = std::min(pixels.w, target->w - pixels.x);
    pixels.h = std::min(pixels.h, target->h - pixels.y);
    if (pixels.w < 1 || pixels.h < 1) return;
    Surface out(SDL_CreateSurface(px(crop.w * 2), px(crop.h * 2), SDL_PIXELFORMAT_ARGB8888));
    written = out && SDL_BlitSurfaceScaled(target.get(), &pixels, out.get(), nullptr, SDL_SCALEMODE_LINEAR) &&
              SDL_SavePNG(out.get(), file.c_str());
  }
  bool capture_written() const override { return written; }
  void thumbnail(const std::string& file, uint64_t version, float x, float y, float w, float h,
                 float opacity) override {
    if (!thumb || version != thumb_version) {
      thumb.reset(SDL_LoadPNG(file.c_str()));
      thumb_version = version;
    }
    if (!thumb) return;
    float s = std::min(w / thumb->w, h / thumb->h);
    blit(thumb.get(),
         area(x + (w - thumb->w * s) / 2, y + (h - thumb->h * s) / 2, thumb->w * s, thumb->h * s),
         {1, 1, 1, opacity});
  }
  float text(const std::string& s, float x, float y, Font f, Color c, float scale) override {
    auto* label = glyphs(s, f);
    if (!label) return 0;
    float w = label->pixels->w * scale / density;
    blit(label->pixels.get(), area(x, y, w, label->pixels->h * scale / density), c);
    return w;
  }
  void centered(const std::string& s, Pt p, Font f, Color c, float scale) override {
    if (auto* label = glyphs(s, f))
      text(s, p.x - label->center.x * scale, p.y - label->center.y * scale, f, c, scale);
  }
  void fixed_label(const std::string& s, Pt p, Font f, Color c, float scale) override {
    centered(s, p, f, c, scale);
  }
  float ascent(Font f) override { return TTF_GetFontAscent(fonts.at(f).get()) / density; }
  float text_width(const std::string& s, Font f) override {
    int w = 0;
    if (!s.empty()) TTF_GetStringSize(fonts.at(f).get(), s.data(), s.size(), &w, nullptr);
    return w / density;
  }
  std::string fitted_text(const std::string& s, Font f, float width) override {
    if (s.empty() || width <= 0) return {};
    if (text_width(s, f) <= width) return s;
    if (text_width("…", f) > width) return {};
    auto offsets = boundaries(s);
    size_t lo = 0, hi = offsets.size() - 1;
    while (lo + 1 < hi) {
      auto mid = (lo + hi) / 2;
      if (text_width(s.substr(0, offsets[mid]) + "…", f) <= width)
        lo = mid;
      else
        hi = mid;
    }
    return s.substr(0, offsets[lo]) + "…";
  }
};
}  // namespace
Draw* Draw::create(SDL_Window* window, int) {
  return new WindowsDraw(window);
}
Draw* Draw::offscreen(int w, int h, int density) {
  auto result = std::make_unique<WindowsDraw>(nullptr);
  result->resize_target(w * density, h * density, density);
  return result.release();
}
}  // namespace nnc
