// Inspect the rasterized gate assets that ship beside the executable.
#ifdef _WIN32
#include "windows/art.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <cstring>
#else
#import <AppKit/AppKit.h>
#endif
#include "gates.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <vector>
struct Raster {
  static constexpr int scale = 8, w = 208 * scale, h = 160 * scale;
  std::vector<unsigned char> rgba = std::vector<unsigned char>(w * h * 4);
  explicit Raster(const std::filesystem::path& file) {
#ifdef _WIN32
    auto pixels = nnc::raster(file.filename().string(), scale);
    if (pixels.width() != w || pixels.height() != h) throw std::runtime_error("Unexpected gate dimensions");
    for (int y = 0; y < h; ++y)
      std::memcpy(rgba.data() + y * w * 4, pixels.data() + y * pixels.stride(), w * 4);
#else
    NSImage* image = [[NSImage alloc] initWithContentsOfFile:[NSString stringWithUTF8String:file.c_str()]];
    if (!image)
      throw std::runtime_error("missing gate artwork");
    NSRect size = NSMakeRect(0, 0, w, h);
    auto cg = [image CGImageForProposedRect:&size context:nil hints:nil];
    auto colors = CGColorSpaceCreateDeviceRGB();
    auto ctx = CGBitmapContextCreate(rgba.data(), w, h, 8, w * 4, colors,
                                     CGBitmapInfo(kCGImageAlphaPremultipliedLast) | kCGBitmapByteOrder32Big);
    CGContextDrawImage(ctx, size, cg);
    CGContextRelease(ctx);
    CGColorSpaceRelease(colors);
#endif
  }
  int value(double x, double y) const {
    return rgba[4 * (int((y + 80) * scale) * w + int((x + 104) * scale))];
  }
  int alpha(double x, double y) const {
    return rgba[4 * (int((y + 80) * scale) * w + int((x + 104) * scale)) + 3];
  }
};
static void check_constant_outline(const std::filesystem::path& file, nnc::Kind kind) {
  Raster art(file);
  nnc::Node node{1, kind, "", 0, 0};
  auto slot = nnc::constant_slot(node);
  auto bounds = nnc::body_box(node);
#ifdef _WIN32
  std::unique_ptr<nnc::Draw> draw(nnc::Draw::offscreen(208, 160, 1));
  for (auto* value : {"1.5", "−12", "999"}) {
    auto width = draw->text_width(value, nnc::Font::Constant);
#else
  auto attrs = @{ NSFontAttributeName : [NSFont fontWithName:@"Menlo-Bold" size:16] };
  for (NSString* value in @[@"1.5", @"−12", @"999"]) {
    auto width = [value sizeWithAttributes:attrs].width;
#endif
    if (nnc::constant_text_scale(slot, width) != 1.f || width + 4 > slot.w)
      throw std::runtime_error("three-character constant scaled below 16 pt");
  }
  double slot_x = slot.x / nnc::kPrimitiveScale, slot_y = slot.y / nnc::kPrimitiveScale;
  double slot_w = slot.w / nnc::kPrimitiveScale, slot_h = slot.h / nnc::kPrimitiveScale;
  double body_bottom = (bounds.y + bounds.h) / nnc::kPrimitiveScale;
  if (art.value(slot_x + slot_w / 2, slot_y + slot_h / 2) < 220 ||
      art.alpha(slot_x + slot_w + 9, slot_y + slot_h / 2) > 16)
    throw std::runtime_error(file.filename().string() + ": reference window and short foot");
  // One unit outside the slot_w × slot_h capsule, on both straight sides and around each end.
  const double radius = slot_h / 2;
  const double left = slot_x + radius, right = slot_x + slot_w - radius, cy = slot_y + radius;
  auto ink = [&](double x, double y) {
    if (art.alpha(x, y) < 240 || art.value(x, y) > 160)
      throw std::runtime_error(file.filename().string() + ": exposed constant slot");
  };
  for (double x = left; x <= right; x += .5) {
    ink(x, slot_y - 1);
    ink(x, slot_y + slot_h + 1);
  }
  for (int degrees = -90; degrees <= 90; degrees += 3) {
    double radians = degrees * std::acos(-1.) / 180.;
    ink(right + (radius + 1) * std::cos(radians), cy + (radius + 1) * std::sin(radians));
    ink(left - (radius + 1) * std::cos(radians), cy + (radius + 1) * std::sin(radians));
  }
  for (double x = -64; x <= 98; x += .5)
    if (art.alpha(x, body_bottom + .5) > 16)
      throw std::runtime_error(file.filename().string() + ": exceeds the selection bounds");
}
int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
#ifdef _WIN32
  {
    if (!SDL_Init(SDL_INIT_EVENTS) || !TTF_Init()) throw std::runtime_error(SDL_GetError());
    const std::filesystem::path dir = "art";
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> icon(
        SDL_LoadPNG(nnc::art("icon.png").c_str()), SDL_DestroySurface);
    if (!icon || icon->w != 1024 || icon->h != 1024)
#else
  @autoreleasepool {
    auto dir = std::filesystem::canonical(argv[0]).parent_path() / "art";
    NSImage* icon = [[NSImage alloc] initWithContentsOfFile:@((dir / "icon.png").c_str())];
    if (!icon.valid || icon.size.width != 1024 || icon.size.height != 1024)
#endif
      throw std::runtime_error("Missing or invalid The Thinking Circuit application icon");
    check_constant_outline(dir / "addc.svg", nnc::Kind::AddConst);
    check_constant_outline(dir / "mulc.svg", nnc::Kind::MulConst);
    Raster off(dir / "relu.svg"), on(dir / "relu-on.svg");
    constexpr double diagonal = 64 * 1.4142135623730951;
    for (double distance = 0; distance <= 64 + diagonal; distance += .5) {
      double along = std::max(0., distance - 64) / std::sqrt(2.);
      double x = -36.8 + .504 * (std::min(distance, 64.) + along), y = -.504 * along;
      bool lit = on.value(x, y) - off.value(x, y) > 100;
      if (std::abs(distance - 12) < 1 || std::abs(64 + diagonal - 12 - distance) < 1)
        continue;
      if (lit != (distance >= 12 && distance <= 64 + diagonal - 12)) {
        std::fprintf(stderr, "ReLU activation differs at path distance %.1f\n", distance);
        return 1;
      }
    }
    // Changing state must not alter the silhouette at any pixel.
    for (size_t i = 3; i < on.rgba.size(); i += 4)
      if (on.rgba[i] != off.rgba[i])
        return 1;
    std::puts("gate_art_test: PASS");
  }
#ifdef _WIN32
  TTF_Quit();
  SDL_Quit();
#endif
}
