#pragma once
#include <SDL3/SDL.h>
#include <lunasvg.h>
#include <memory>
#include <stdexcept>
#include <string>

namespace nnc {
// Load bundled data through SDL's UTF-8 file API, including on non-English Windows accounts.
inline std::string art(const std::string& name) {
  auto* base = SDL_GetBasePath();
  if (!base) throw std::runtime_error(SDL_GetError());
  return std::string(base) + "art/" + name;
}

inline lunasvg::Bitmap raster(const std::string& name, float scale, const std::string& source = {}) {
  std::unique_ptr<lunasvg::Document> doc;
  if (source.empty()) {
    size_t size = 0;
    std::unique_ptr<void, decltype(&SDL_free)> file(SDL_LoadFile(art(name).c_str(), &size), SDL_free);
    if (!file) throw std::runtime_error(SDL_GetError());
    doc = lunasvg::Document::loadFromData(static_cast<const char*>(file.get()), size);
  } else {
    doc = lunasvg::Document::loadFromData(source);
  }
  if (!doc) throw std::runtime_error("Invalid SVG: " + name);
  auto pixels = doc->renderToBitmap(int(doc->width() * scale + .5f), int(doc->height() * scale + .5f));
  if (pixels.isNull()) throw std::runtime_error("Unable to render " + name);
  pixels.convertToRGBA();
  return pixels;
}
}  // namespace nnc
