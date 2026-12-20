// CAMetalLayer에 직접 그린다. 스파이크(present_latency.mm)에서 표시 시각을 잰 경로와 같다.
// 도형은 삼각형으로, 글자는 SDL_ttf로 만든 흰 글자 텍스처를 색으로 물들여 그린다.
#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>
#include <SDL3_ttf/SDL_ttf.h>
#import <Metal/Metal.h>
#import <AppKit/AppKit.h>
#import <MetalPerformanceShaders/MetalPerformanceShaders.h>
#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <tuple>
#include <stdexcept>
#include <unordered_map>

#include "draw.hpp"
#include "gates.hpp"
#import "chip_engraving.hpp"

namespace nnc {
namespace {

struct Vertex {
  float x, y, u, v, r, g, b, a;
  float radius, cable_length, cable_style;
};

const char* kShader = R"(
#include <metal_stdlib>
using namespace metal;
struct VIn { packed_float2 pos; packed_float2 uv; packed_float4 color; packed_float3 cable; };
struct VOut { float4 pos [[position]]; float2 uv; float4 color; float3 cable [[flat]]; };
vertex VOut vs(uint vid [[vertex_id]], const device VIn* v [[buffer(0)]], constant float2& size [[buffer(1)]]) {
  VOut o;
  float2 p = v[vid].pos / size * 2.0 - 1.0;
  o.pos = float4(p.x, -p.y, 0, 1);
  o.uv = v[vid].uv; o.color = v[vid].color; o.cable = v[vid].cable;
  return o;
}
// UV is continuous arc length and signed distance across the cord, in board units.
float4 cable_ink(VOut in) {
  const int selected = 1, waiting = 2, selectedWaiting = 3, draft = 4, clearance = 5;
  float radius = in.cable.x, run = in.uv.x, across = in.uv.y;
  int style = int(in.cable.z);
  float beyond = max(max(-run, run - in.cable.y), 0.0);
  float distance = length(float2(beyond, across));
  float pixel = max(length(float2(dfdx(across), dfdy(across))), 0.0001);
  float coverage = saturate(0.5 + (radius - distance) / pixel);
  if (style == clearance) return float4(in.color.rgb, in.color.a * coverage);
  bool dashed = style == waiting || style == selectedWaiting || style == draft;
  if (dashed) {
    float on = style == draft ? 4.0 : 3.0;
    float period = 9.0;
    float endDistance = abs(fract((run - on * 0.5) / period + 0.5) - 0.5) * period - on * 0.5;
    // The specified dash length includes its two small, rounded ends.
    float roundness = min(radius, on * 0.33);
    float2 q = float2(endDistance + roundness, abs(across) - radius + roundness);
    float sd = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - roundness;
    coverage = min(coverage, saturate(0.5 - sd / pixel));
  }
  float side = clamp(across / radius, -1.0, 1.0);
  float crown = sqrt(max(0.0, 1.0 - side * side));
  float diffuse = 0.65 + 0.58 * crown - 0.07 * side;
  // Two alternating sets of diagonal yarns. Suppress the weave as it approaches pixel frequency.
  float wrap = across * (1.0 + 0.20 * side * side) / 2.5;
  float2 phase = float2(run / 2.9 + wrap, run / 2.9 - wrap + 0.32);
  float fade = 1.0 - smoothstep(0.18, 0.48, max(fwidth(phase.x), fwidth(phase.y)));
  float2 yarn = cos(6.2831853 * phase);
  float2 crossing = cos(3.14159265 * phase);
  float weave = mix(yarn.x, yarn.y, smoothstep(-0.36, 0.36, crossing.x * crossing.y));
  float3 rgb = in.color.rgb * (dashed ? 1.0 : diffuse * (1.0 + 0.24 * fade * weave));
  if (style == selected || style == selectedWaiting) {
    float stripe = saturate(0.5 + (0.43 - abs(across)) / pixel);
    rgb = mix(rgb, float3(0.969, 0.969, 0.953), stripe);
  }
  return float4(rgb, in.color.a * coverage);
}
fragment float4 fs(VOut in [[stage_in]], texture2d<float> tex [[texture(0)]], sampler s [[sampler(0)]]) {
  if (in.cable.x > 0.0) return cable_ink(in);
  float4 t = tex.sample(s, in.uv);
  return float4(t.rgb * in.color.rgb, in.color.a * t.a);
}
// UV carries world coordinates for this pass. One antialiased circle per 20-unit cell.
fragment float4 fs_grid(VOut in [[stage_in]]) {
  float2 offset = (fract(in.uv / 20.0) - 0.5) * 20.0;
  float pixel = max(length(dfdx(in.uv)), 0.001);
  float coverage = saturate(0.5 + (1.0 - length(offset)) / pixel);
  return float4(in.color.rgb, in.color.a * coverage);
}
)";

struct TextTex {
  id<MTLTexture> tex;
  float w, h;  // pt
  Pt ink_center;
};

class MetalDraw final : public Draw {
 public:
  MetalDraw(SDL_Window* window, int drawables) : MetalDraw(SDL_GetWindowPixelDensity(window)) {
    win_ = window;
    view_ = SDL_Metal_CreateView(window);
    layer_ = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(view_);
    layer_.device = dev_;
    layer_.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer_.displaySyncEnabled = YES;
    layer_.maximumDrawableCount = drawables;
    layer_.framebufferOnly = NO;
  }

  MetalDraw(int width, int height, int density) : MetalDraw(float(density)) {
    resize_target(width*density,height*density,float(density));
  }

 private:
  explicit MetalDraw(float density) : density_(density) {
    engravings_.totalCostLimit = 32 * 1024 * 1024;
    dev_ = MTLCreateSystemDefaultDevice();
    if (!dev_)
      throw std::runtime_error("Metal device unavailable");
    queue_ = [dev_ newCommandQueue];
    NSError* err = nil;
    id<MTLLibrary> lib = [dev_ newLibraryWithSource:@(kShader) options:nil error:&err];
    MTLRenderPipelineDescriptor* pd = [MTLRenderPipelineDescriptor new];
    pd.vertexFunction = [lib newFunctionWithName:@"vs"];
    pd.fragmentFunction = [lib newFunctionWithName:@"fs"];
    auto* ca = pd.colorAttachments[0];
    ca.pixelFormat = MTLPixelFormatBGRA8Unorm;
    ca.blendingEnabled = YES;
    ca.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
    ca.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    ca.sourceAlphaBlendFactor = MTLBlendFactorOne;
    ca.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    pso_ = [dev_ newRenderPipelineStateWithDescriptor:pd error:&err];
    if (!pso_)
      throw std::runtime_error(err ? err.localizedDescription.UTF8String : "Metal pipeline unavailable");
    pd.fragmentFunction = [lib newFunctionWithName:@"fs_grid"];
    grid_pso_ = [dev_ newRenderPipelineStateWithDescriptor:pd error:&err];
    if (!grid_pso_)
      throw std::runtime_error(err ? err.localizedDescription.UTF8String : "Metal grid pipeline unavailable");
    MTLSamplerDescriptor* sd = [MTLSamplerDescriptor new];
    sd.minFilter = sd.magFilter = MTLSamplerMinMagFilterLinear;
    sampler_ = [dev_ newSamplerStateWithDescriptor:sd];
    MTLTextureDescriptor* td =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                           width:1
                                                          height:1
                                                       mipmapped:NO];
    white_ = [dev_ newTextureWithDescriptor:td];
    uint32_t px = 0xFFFFFFFF;
    [white_ replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:&px bytesPerRow:4];

    // These appear mid-gesture, on the verdict or together on the first playback frame.
    // Rasterize them into the same cache as the tray before the player starts editing.
    for (const char* name :
         {"relu-on", "sf:xmark", "sf:waveform.path", "sf:square.and.arrow.down", "sf:backward.end.fill",
          "sf:chevron.left", "sf:play.fill", "sf:pause.fill", "sf:chevron.right", "sf:forward.end.fill"})
      texture(name);

    // Use real faces. Synthetic emboldening fills the counters in 빼 and shifts tabular numerals.
    const auto face = [this](const char* path, float size, int index) {
      auto props = SDL_CreateProperties();
      SDL_SetStringProperty(props, TTF_PROP_FONT_CREATE_FILENAME_STRING, path);
      SDL_SetFloatProperty(props, TTF_PROP_FONT_CREATE_SIZE_FLOAT, size * density_);
      SDL_SetNumberProperty(props, TTF_PROP_FONT_CREATE_FACE_NUMBER, index);
      auto* font = TTF_OpenFontWithProperties(props);
      SDL_DestroyProperties(props);
      if (!font) throw std::runtime_error(SDL_GetError());
      return font;
    };
    constexpr auto gothic = "/System/Library/Fonts/AppleSDGothicNeo.ttc", menlo = "/System/Library/Fonts/Menlo.ttc";
    fonts_[Font::Small] = face(gothic, 12, 2);
    fonts_[Font::Body] = face(gothic, 14, 2);
    fonts_[Font::Goal] = face(gothic, 16, 4);
    fonts_[Font::Title] = face(gothic, 21, 6);  // AppleSDGothicNeo-Bold
    fonts_[Font::Mono] = face(menlo, 13, 0);
    fonts_[Font::Constant] = face(menlo, 16, 1);  // Menlo-Bold
    fonts_[Font::Value] = face("/System/Library/Fonts/Avenir Next.ttc", 24, 0);
    TTF_AddFallbackFont(fonts_[Font::Value], fonts_[Font::Mono]);
    fonts_[Font::Micro] = face(menlo, 10, 0);
    TTF_AddFallbackFont(fonts_[Font::Mono], fonts_[Font::Body]);
    // The Korean UI face lacks the mathematical minus used in pin and constant values.
    TTF_AddFallbackFont(fonts_[Font::Small], fonts_[Font::Mono]);

    // SDL 시계와 CoreAnimation 시계 맞추기
    uint64_t a = SDL_GetTicksNS();
    ca0_ = CACurrentMediaTime();
    uint64_t b = SDL_GetTicksNS();
    sdl_mid_ = (a + b) / 2.0;
  }

 public:
  ~MetalDraw() override {
    for (auto& [k, f] : fonts_)
      if (f)
        TTF_CloseFont(f);
    if (view_)
      SDL_Metal_DestroyView(view_);
  }

  void resize_target(int pw, int ph, float density) override {
    if (pw <= 0 || ph <= 0 || !(density > 0))
      throw std::runtime_error("Invalid Metal backing size");
    if (density != density_) {
      cache_.clear();
      for (auto& [kind,font] : fonts_)
        if (font && !TTF_SetFontSize(font, TTF_GetFontSize(font)*density/density_))
          throw std::runtime_error(SDL_GetError());
      density_ = density;
    }
    if (win_) {
      if (layer_.drawableSize.width != pw || layer_.drawableSize.height != ph)
        layer_.drawableSize = CGSizeMake(pw, ph);
      return;
    }
    if (target_ && target_.width == NSUInteger(pw) && target_.height == NSUInteger(ph)) return;
    auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                  width:pw
                                                                 height:ph
                                                              mipmapped:NO];
    desc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    desc.storageMode = MTLStorageModePrivate;
    target_ = [dev_ newTextureWithDescriptor:desc];
    if (!target_)
      throw std::runtime_error("Metal could not allocate offscreen texture");
  }

  bool acquire() override {
    if (win_) {
      int pw, ph;
      float density=SDL_GetWindowPixelDensity(win_);
      if (!SDL_GetWindowSizeInPixels(win_, &pw, &ph) || pw<1 || ph<1 || !(density>0)) return false;
      resize_target(pw,ph,density);
      drawable_ = [layer_ nextDrawable];
      if (!drawable_)
        return false;
      target_ = drawable_.texture;
    }
    size_ = {(float)target_.width, (float)target_.height};
    cb_ = [queue_ commandBuffer];
    MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.colorAttachments[0].texture = target_;
    rp.colorAttachments[0].loadAction = MTLLoadActionClear;
    rp.colorAttachments[0].clearColor = MTLClearColorMake(clear_.r, clear_.g, clear_.b, 1);
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    enc_ = [cb_ renderCommandEncoderWithDescriptor:rp];
    [enc_ setRenderPipelineState:pso_];
    [enc_ setFragmentSamplerState:sampler_ atIndex:0];
    tex_ = white_;
    return true;
  }

  void present(std::function<void(uint64_t)> on_presented) override {
    flush();
    [enc_ endEncoding];
    if (drawable_ && on_presented) {
      double mid = sdl_mid_, c0 = ca0_;
      [drawable_ addPresentedHandler:^(id<MTLDrawable> d) {
        const auto t = d.presentedTime;
        on_presented(t > 0 ? uint64_t(mid + (t - c0) * 1e9) : 0);
      }];
    }
    id<MTLBuffer> shot = nil;
    NSUInteger w = target_.width, h = target_.height;
    if (!shot_path_.empty()) {
      shot = [dev_ newBufferWithLength:w * h * 4 options:MTLResourceStorageModeShared];
      id<MTLBlitCommandEncoder> blit = [cb_ blitCommandEncoder];
      [blit copyFromTexture:target_
                       sourceSlice:0
                       sourceLevel:0
                      sourceOrigin:MTLOriginMake(0, 0, 0)
                        sourceSize:MTLSizeMake(w, h, 1)
                          toBuffer:shot
                 destinationOffset:0
            destinationBytesPerRow:w * 4
          destinationBytesPerImage:w * h * 4];
      [blit endEncoding];
    }
    if (drawable_)
      [cb_ presentDrawable:drawable_];
    [cb_ commit];
    if (!win_ || board_pixels_ || shot) {
      [cb_ waitUntilCompleted];
      if (!win_ && cb_.status != MTLCommandBufferStatusCompleted)
        throw std::runtime_error(cb_.error ? cb_.error.localizedDescription.UTF8String : "Metal frame failed");
    }
    if (board_pixels_) {
      auto* surf = SDL_CreateSurfaceFrom((int)crop_w_, (int)crop_h_, SDL_PIXELFORMAT_ARGB8888,
                                         board_pixels_.contents, (int)crop_w_ * 4);
      if (surf && density_ != 2) {
        auto* scaled = SDL_ScaleSurface(surf, int(crop_w_ * 2 / density_), int(crop_h_ * 2 / density_),
                                        SDL_SCALEMODE_LINEAR);
        SDL_DestroySurface(surf);
        surf = scaled;
      }
      capture_written_ = cb_.status == MTLCommandBufferStatusCompleted && surf && SDL_SavePNG(surf, board_path_.c_str());
      SDL_DestroySurface(surf);
      board_pixels_ = nil;
    }
    if (shot) {
      SDL_Surface* s =
          SDL_CreateSurfaceFrom((int)w, (int)h, SDL_PIXELFORMAT_ARGB8888, shot.contents, (int)(w * 4));
      bool saved = s && SDL_SaveBMP(s, shot_path_.c_str());
      SDL_DestroySurface(s);
      if (!saved)
        throw std::runtime_error("Screenshot " + shot_path_ + ": " + SDL_GetError());
      shot_path_.clear();
    }
    enc_ = nil;
    cb_ = nil;
    drawable_ = nil;
    if (win_)
      target_ = nil;
  }

  void save_next(const std::string& p) override { shot_path_ = p; }

  void world_grid(Pt a, Pt b, Color color) override {
    flush();
    [enc_ setRenderPipelineState:grid_pso_];
    push(a.x,a.y,a.x,a.y,color); push(b.x,a.y,b.x,a.y,color); push(b.x,b.y,b.x,b.y,color);
    push(a.x,a.y,a.x,a.y,color); push(b.x,b.y,b.x,b.y,color); push(a.x,b.y,a.x,b.y,color);
    flush();
    [enc_ setRenderPipelineState:pso_];
  }
  void clip(Pt top_left, Pt bottom_right) override {
    flush();
    const auto x = (NSUInteger)std::clamp(std::floor(top_left.x * density_), 0.f, size_.w);
    const auto y = (NSUInteger)std::clamp(std::floor(top_left.y * density_), 0.f, size_.h);
    const auto right = (NSUInteger)std::clamp(std::ceil(bottom_right.x * density_), float(x), size_.w);
    const auto bottom = (NSUInteger)std::clamp(std::ceil(bottom_right.y * density_), float(y), size_.h);
    [enc_ setScissorRect:MTLScissorRect{x, y, right - x, bottom - y}];
  }
  void transform(float x, float y, float z) override {
    offset_ = {x, y};
    zoom_ = z;
  }
  id<MTLTexture> texture(const std::string& name) {
    auto it = images_.find(name);
    if (it == images_.end()) {
      NSString* key = @(name.c_str());
      const bool symbol = name.rfind("sf:", 0) == 0;
      NSImage* img =
          symbol ? [NSImage imageWithSystemSymbolName:[key substringFromIndex:3] accessibilityDescription:nil]
                 : [[NSImage alloc]
                       initWithContentsOfFile:
                           [[@(SDL_GetBasePath()) stringByAppendingPathComponent:@"art"]
                               stringByAppendingPathComponent:[key stringByAppendingString:@".svg"]]];
      if (!img) {
        images_[name] = nil;
        return nil;
      }
      int pw = symbol ? 96 : int(std::ceil(img.size.width * 4));
      int ph = symbol ? 96 : int(std::ceil(img.size.height * 4));
      NSRect proposed = NSMakeRect(0, 0, pw, ph);
      CGImageRef bitmap = [img CGImageForProposedRect:&proposed context:nil hints:nil];
      if (!bitmap) {
        images_[name] = nil;
        return nil;
      }
      std::vector<uint8_t> storage(pw * ph * 4);
      auto* pixels = storage.data();
      CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
      CGContextRef ctx =
          CGBitmapContextCreate(pixels, pw, ph, 8, pw * 4, colors,
                                CGBitmapInfo(kCGImageAlphaPremultipliedLast) | kCGBitmapByteOrder32Big);
      CGRect rect = CGRectMake(0, 0, pw, ph);
      if (symbol) {
        double ratio = std::min(pw / img.size.width, ph / img.size.height);
        rect.size = CGSizeMake(img.size.width * ratio, img.size.height * ratio);
        rect.origin = CGPointMake((pw - rect.size.width) / 2, (ph - rect.size.height) / 2);
      }
      CGContextDrawImage(ctx, rect, bitmap);
      CGContextRelease(ctx);
      CGColorSpaceRelease(colors);
      if (symbol)
        for (int i = 0; i < pw * ph; ++i)
          pixels[4 * i] = pixels[4 * i + 1] = pixels[4 * i + 2] = 255;
      auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                     width:pw
                                                                    height:ph
                                                                 mipmapped:NO];
      id<MTLTexture> tex = [dev_ newTextureWithDescriptor:desc];
      [tex replaceRegion:MTLRegionMake2D(0, 0, pw, ph) mipmapLevel:0 withBytes:pixels bytesPerRow:pw * 4];
      it = images_.emplace(name, tex).first;
    }
    return it->second;
  }
  void image(const std::string& name, float x, float y, float w, float h, Color tint, Pt stretch, float tilt) override {
    id<MTLTexture> tex = texture(name);
    if (!tex) return;
    if (stretch.x == 1 && stretch.y == 1 && tilt == 0) {
      draw_texture(tex, x, y, w, h, tint);
      return;
    }
    // Keep the socket columns at ±62 stationary. Only the short leads bend.
    use(tex);
    auto vertex = [&](float column, float v) {
      float u = .5f + column / 208;
      float amount = std::abs(column) <= 45 ? 1 : 0;
      float dx = (u-.5f)*w, dy = (v-.5f)*h;
      push(x+w/2+dx*(1+amount*(stretch.x-1)), y+h/2+dy*(1+amount*(stretch.y-1))+amount*tilt*dx, u, v, tint);
    };
    float left = -104;
    for (float right : {-62.f,-45.f,45.f,62.f,104.f}) {
      vertex(left,0); vertex(right,0); vertex(right,1);
      vertex(left,0); vertex(right,1); vertex(left,1);
      left = right;
    }
  }
  void draw_texture(id<MTLTexture> tex, float x, float y, float w, float h, Color tint) {
    use(tex);
    push(x, y, 0, 0, tint);
    push(x + w, y, 1, 0, tint);
    push(x + w, y + h, 1, 1, tint);
    push(x, y, 0, 0, tint);
    push(x + w, y + h, 1, 1, tint);
    push(x, y + h, 0, 1, tint);
  }
  void chip_engraving(const Graph& graph, float x, float y, float w, float h, bool compact, float opacity) override {
    if (opacity <= 0 || graph.nodes.empty()) return;
    // The library and the board may hold different snapshots of the same named revision.
    // Key the texture by the geometry it depicts, including the public slot order.
    std::vector<uint64_t> key{uint64_t(compact), graph.nodes.size()};
    key.reserve(2 + 6 * graph.nodes.size() + 4 * graph.edges.size());
    int inputs = 0, outputs = 0;
    for (const auto& n : graph.nodes) {
      key.insert(key.end(), {n.id, uint64_t(n.kind), std::bit_cast<uint64_t>(n.x), std::bit_cast<uint64_t>(n.y),
                             uint64_t(input_count(n)), uint64_t(output_count(n))});
      inputs += n.kind == Kind::Input;
      outputs += n.kind == Kind::Output;
    }
    for (const auto& edge : graph.edges)
      key.insert(key.end(), {edge.from.node, uint64_t(edge.from.index), edge.to.node, uint64_t(edge.to.index)});
    NSData* signature = [[NSData alloc] initWithBytes:key.data() length:key.size() * sizeof(key.front())];
    id<MTLTexture> tex = [engravings_ objectForKey:signature];
    if (!tex) {
      tex = make_engraving(graph, inputs, outputs, compact);
      [engravings_ setObject:tex forKey:signature cost:tex.width * tex.height * 4];
    }
    draw_texture(tex, x, y, w, h, {1, 1, 1, opacity});
  }
  // 게이트 실루엣에서 만든 소프트 그림자. 같은 이미지 알파를 아래로 offset하고 여러 겹으로 번지게 그린다.
  void shadow(const std::string& name, float x, float y, float w, float h, float dy, float spread,
              Color tint) override {
    id<MTLTexture> tex = texture(name);
    if (!tex)
      return;
    use(tex);
    // 번짐: 중심을 유지한 채 조금씩 키운 복사본을 낮은 알파로 겹쳐 가장자리를 부드럽게 한다.
    const int rings = 5;
    for (int k = 0; k < rings; ++k) {
      float t = rings == 1 ? 0 : k / float(rings - 1);  // 0(선명) → 1(가장 번짐)
      float grow = spread * t;
      Color c = tint;
      c.a = tint.a / rings;  // 겹쳐서 누적
      float x0 = x - grow, y0 = y + dy - grow, x1 = x + w + grow, y1 = y + h + dy + grow;
      push(x0, y0, 0, 0, c);
      push(x1, y0, 1, 0, c);
      push(x1, y1, 1, 1, c);
      push(x0, y0, 0, 0, c);
      push(x1, y1, 1, 1, c);
      push(x0, y1, 0, 1, c);
    }
  }
  void resume() {
    auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
    auto ca = pass.colorAttachments[0];
    ca.texture = target_;
    ca.loadAction = MTLLoadActionLoad;
    ca.storeAction = MTLStoreActionStore;
    enc_ = [cb_ renderCommandEncoderWithDescriptor:pass];
    [enc_ setRenderPipelineState:pso_];
    [enc_ setFragmentSamplerState:sampler_ atIndex:0];
    tex_ = white_;
  }
  void capture_board(const std::string& path, float cx, float cy, float cw, float ch) override {
    capture_written_ = false;
    flush();
    [enc_ endEncoding];
    board_path_ = path;
    NSUInteger px = std::max<NSInteger>(0, std::lround(cx * density_)),
               py = std::max<NSInteger>(0, std::lround(cy * density_));
    NSUInteger w = std::min<NSUInteger>(std::lround(cw * density_), target_.width - px),
               h = std::min<NSUInteger>(std::lround(ch * density_), target_.height - py);
    if (w < 1 || h < 1 || px >= target_.width || py >= target_.height) {
      resume();  // 퇴화한 범위는 저장하지 않는다(크래시 방지)
      return;
    }
    crop_x_ = px;
    crop_y_ = py;
    crop_w_ = w;
    crop_h_ = h;
    board_pixels_ = [dev_ newBufferWithLength:w * h * 4 options:MTLResourceStorageModeShared];
    if (!board_pixels_) {
      resume();
      return;
    }
    auto b = [cb_ blitCommandEncoder];
    [b copyFromTexture:target_
                     sourceSlice:0
                     sourceLevel:0
                    sourceOrigin:MTLOriginMake(px, py, 0)
                      sourceSize:MTLSizeMake(w, h, 1)
                        toBuffer:board_pixels_
               destinationOffset:0
          destinationBytesPerRow:w * 4
        destinationBytesPerImage:w * h * 4];
    [b endEncoding];
    resume();
  }
  bool capture_written() const override { return capture_written_; }
  void thumbnail(const std::string& png, uint64_t version, float x, float y, float w, float h,
                 float opacity) override {
    if (version != thumb_version_) {
      thumb_version_ = version;
      thumb_ = nil;
      SDL_Surface* loaded = SDL_LoadPNG(png.c_str());
      if (!loaded) return;
      const double scale = std::min({1., 320./loaded->w, 194./loaded->h});
      int pw = std::max(1, int(std::round(loaded->w * scale)));
      int ph = std::max(1, int(std::round(loaded->h * scale)));
      SDL_Surface* scaled = SDL_ScaleSurface(loaded, pw, ph, SDL_SCALEMODE_LINEAR);
      SDL_DestroySurface(loaded);
      if (!scaled) return;
      SDL_Surface* pixels = SDL_ConvertSurface(scaled, SDL_PIXELFORMAT_RGBA32);
      SDL_DestroySurface(scaled);
      if (!pixels) return;
      auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                     width:pw height:ph mipmapped:NO];
      thumb_ = [dev_ newTextureWithDescriptor:desc];
      [thumb_ replaceRegion:MTLRegionMake2D(0,0,pw,ph) mipmapLevel:0
                  withBytes:pixels->pixels bytesPerRow:pixels->pitch];
      SDL_DestroySurface(pixels);
    }
    if (!thumb_) return;
    float scale = std::min(w / thumb_.width, h / thumb_.height);
    float tw = thumb_.width * scale, th = thumb_.height * scale;
    x += (w-tw)/2; y += (h-th)/2;
    use(thumb_);
    Color color{1,1,1,opacity};
    push(x,y,0,0,color); push(x+tw,y,1,0,color); push(x+tw,y+th,1,1,color);
    push(x,y,0,0,color); push(x+tw,y+th,1,1,color); push(x,y+th,0,1,color);
  }
  void frost(float x, float y, float w, float h, float radius, float blur, Color tint, float opacity) override {
    NSUInteger px = std::max(0, int(x * density_)), py = std::max(0, int(y * density_));
    // A resize event can arrive after this frame's drawable was acquired.
    if (px >= target_.width || py >= target_.height)
      return;
    flush();
    [enc_ endEncoding];
    NSUInteger pw = std::min(NSUInteger(ceil(w * density_)), target_.width - px),
               ph = std::min(NSUInteger(ceil(h * density_)), target_.height - py);
    auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:target_.pixelFormat
                                                                   width:pw
                                                                  height:ph
                                                               mipmapped:NO];
    desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    auto& blurred_ = backdrop_[radius == 0 ? 1 : 0];
    if (!blurred_ || blurred_.width != pw || blurred_.height != ph)
      blurred_ = [dev_ newTextureWithDescriptor:desc];
    auto& filter = filters_[int(blur * density_ * 10)];
    if (!filter)
      filter = [[MPSImageGaussianBlur alloc] initWithDevice:dev_ sigma:blur * density_ * .5];
    filter.offset = (MPSOffset){(NSInteger)px, (NSInteger)py, 0};
    filter.edgeMode = MPSImageEdgeModeClamp;
    [filter encodeToCommandBuffer:cb_ sourceTexture:target_ destinationTexture:blurred_];
    resume();
    use(blurred_);
    // Cross-fade the entire frosted result (blur plus tint) with the untouched board.
    float mix = opacity * (1 - tint.a) / std::max(.0001f, 1 - opacity * tint.a);
    tint.a *= opacity;
    auto vertex = [&](float dx, float dy) { push(x + dx, y + dy, dx / w, dy / h, {1, 1, 1, mix}); };
    auto perimeter = rounded_outline(0, 0, w, h, radius);
    for (size_t i = 0; i < perimeter.size(); ++i) {
      auto a = perimeter[i], b = perimeter[(i + 1) % perimeter.size()];
      vertex(w / 2, h / 2);
      vertex(a.x, a.y);
      vertex(b.x, b.y);
    }
    round_rect(x, y, w, h, radius, tint);
  }
  void clear(Color c) override { clear_ = c; }

  void rect(float x, float y, float w, float h, Color c) override {
    use(white_);
    quad(x, y, x + w, y, x + w, y + h, x, y + h, c);
  }
  void frame(float x, float y, float w, float h, float t, Color c, float radius) override {
    if (radius > 0) {
      auto edge = rounded_outline(x + t / 2, y + t / 2, w - t, h - t, radius - t / 2);
      edge.push_back(edge.front());
      polyline(edge, t, c);
      return;
    }
    rect(x, y, w, t, c);
    rect(x, y + h - t, w, t, c);
    rect(x, y, t, h, c);
    rect(x + w - t, y, t, h, c);
  }
  void disc(float cx, float cy, float r, Color c) override {
    use(white_);
    const int n = r < 1 ? 6 : std::clamp(int(r * 4), 12, 80);
    for (int i = 0; i < n; ++i) {
      float a0 = 2 * M_PI * i / n, a1 = 2 * M_PI * (i + 1) / n;
      tri(cx, cy, cx + r * cosf(a0), cy + r * sinf(a0), cx + r * cosf(a1), cy + r * sinf(a1), c);
    }
  }
  void ring(float cx, float cy, float r, float t, Color c) override {
    std::vector<Pt> pts;
    for (int i = 0; i <= 48; ++i) {
      float a = 2 * M_PI * i / 48;
      pts.push_back({cx + r * cosf(a), cy + r * sinf(a)});
    }
    polyline(pts, t, c);
  }
  void polyline(const std::vector<Pt>& p, float t, Color c) override {
    use(white_);
    for (size_t i = 0; i + 1 < p.size(); ++i) {
      float dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y, len = std::sqrt(dx * dx + dy * dy);
      if (len < 1e-4f)
        continue;
      float nx = -dy / len * t / 2, ny = dx / len * t / 2;
      // 이음새가 비지 않도록 양끝을 반 두께만큼 늘린다
      float ex = dx / len * t / 2, ey = dy / len * t / 2;
      quad(p[i].x - ex + nx, p[i].y - ey + ny, p[i + 1].x + ex + nx, p[i + 1].y + ey + ny,
           p[i + 1].x + ex - nx, p[i + 1].y + ey - ny, p[i].x - ex - nx, p[i].y - ey - ny, c);
    }
  }
  void cable(const std::vector<Pt>& points, float width, Color color, CableStyle style, float start) override {
    if (points.size() < 2 || width <= 0) return;
    struct Station { Pt p, normal; float run; };
    std::vector<Station> line;
    line.reserve(points.size());
    line.push_back({points.front(), {}, 0});
    for (auto p : points) {
      const auto& prev = line.back();
      float dx = p.x - prev.p.x, dy = p.y - prev.p.y, len = std::hypot(dx, dy);
      if (len > .0001f) line.push_back({p, {-dy / len, dx / len}, prev.run + len});
    }
    if (line.size() < 2) return;
    use(white_);
    const float radius = width / 2;
    // One extra backing pixel leaves room for the coverage ramp at the silhouette.
    const float outer = radius + 1.f / (zoom_ * density_);
    const float length = line.back().run;
    if (length <= start) return;
    struct Section { Pt left, right; float run; };
    auto section = [&](Pt p, Pt normal, float run) -> Section {
      return {{p.x + outer * normal.x, p.y + outer * normal.y},
              {p.x - outer * normal.x, p.y - outer * normal.y}, run};
    };
    auto offset_end = [](Pt p, Pt normal, float along) -> Pt {
      return {p.x + along * normal.y, p.y - along * normal.x};
    };
    const Pt first = line[1].normal;
    Section previous = section(offset_end(line.front().p, first, -outer), first, -outer);
    auto vertex = [&](Pt p, float run, float side) {
      // The existing round-cap shader measures run from the start of the visible span.
      push(p.x, p.y, run - start, side, color, radius, length - start, float(style));
    };
    auto extend = [&](Section next) {
      vertex(previous.left, previous.run, outer);
      vertex(previous.right, previous.run, -outer);
      vertex(next.left, next.run, outer);
      vertex(next.left, next.run, outer);
      vertex(previous.right, previous.run, -outer);
      vertex(next.right, next.run, -outer);
      previous = next;
    };
    for (size_t i = 1; i + 1 < line.size(); ++i) {
      auto [p, a, run] = line[i];
      Pt b = line[i + 1].normal;
      float dot = std::clamp(a.x * b.x + a.y * b.y, -1.f, 1.f);
      float turn = a.x * b.y - a.y * b.x;
      float divisor = std::max(0.25f, 1.f + dot);
      Pt miter{(a.x + b.x) / divisor, (a.y + b.y) / divisor};
      auto joint = section(p, miter, run);
      if (dot > .85f) { // Smooth samples share one cross-section.
        extend(joint);
        continue;
      }
      // At sharp bends, pivot the outer edge around the waypoint. A single strip
      // prevents the inner side of a translucent cable from being blended twice.
      float angle = std::atan2(turn, dot);
      int steps = std::max(1, int(std::ceil(std::abs(angle) / .26f)));
      for (int j = 0; j <= steps; ++j) {
        float t = angle * float(j) / steps, c = std::cos(t), s = std::sin(t);
        auto rim = section(p, {a.x * c - a.y * s, a.x * s + a.y * c}, run);
        if (turn >= 0) rim.left = joint.left; else rim.right = joint.right;
        extend(rim);
      }
    }
    auto last = line.back();
    extend(section(offset_end(last.p, last.normal, outer), last.normal, length + outer));
  }
  void stroke(const std::vector<Pt>& p, float t, Color c) override {
    use(white_);
    for (size_t i = 0; i + 1 < p.size(); ++i) {
      float dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y, len = std::sqrt(dx * dx + dy * dy);
      if (len < 1e-4f)
        continue;
      float nx = -dy / len * t / 2, ny = dx / len * t / 2;
      quad(p[i].x + nx, p[i].y + ny, p[i + 1].x + nx, p[i + 1].y + ny, p[i + 1].x - nx, p[i + 1].y - ny,
           p[i].x - nx, p[i].y - ny, c);
    }
    for (size_t i = 1; i + 1 < p.size(); ++i)
      disc(p[i].x, p[i].y, t / 2, c);
  }
  static std::vector<Pt> rounded_outline(float x, float y, float w, float h, float r) {
    r = std::min({r, w / 2, h / 2});
    std::vector<Pt> outline;
    outline.reserve(45);
    for (int corner = 0; corner < 4; ++corner) {
      float cx = x + (corner == 0 || corner == 3 ? r : w - r), cy = y + (corner < 2 ? r : h - r);
      for (int j = 0; j <= 10; ++j) {
        float angle = (180 + 90 * corner + j * 9) * M_PI / 180;
        outline.push_back({cx + r * cosf(angle), cy + r * sinf(angle)});
      }
    }
    return outline;
  }
  void round_rect(float x, float y, float w, float h, float r, Color c) override {
    use(white_);
    Pt center{x + w / 2, y + h / 2};
    auto outline = rounded_outline(x, y, w, h, r);
    for (size_t i = 0; i < outline.size(); ++i) {
      auto a = outline[i], b = outline[(i + 1) % outline.size()];
      tri(center.x, center.y, a.x, a.y, b.x, b.y, c);
    }
  }
  float text(const std::string& s, float x, float y, Font f, Color c, float scale) override {
    const TextTex* t = glyphs(s, f);
    if (!t)
      return 0;
    use(t->tex);
    float x1 = x + t->w * scale, y1 = y + t->h * scale;
    push(x, y, 0, 0, c);
    push(x1, y, 1, 0, c);
    push(x1, y1, 1, 1, c);
    push(x, y, 0, 0, c);
    push(x1, y1, 1, 1, c);
    push(x, y1, 0, 1, c);
    return t->w * scale;
  }
  void centered(const std::string& s, Pt center, Font f, Color c, float scale) override {
    if (auto* t = glyphs(s, f))
      text(s, center.x - scale * t->ink_center.x, center.y - scale * t->ink_center.y, f, c, scale);
  }
  void fixed_label(const std::string& s, Pt center, Font f, Color c, float scale) override {
    if (auto* t = glyphs(s, f)) {
      auto pixel = [&](float v) { return std::round(v * density_) / density_; };
      text(s, pixel(center.x - scale * t->ink_center.x), pixel(center.y - scale * t->ink_center.y), f, c, scale);
    }
  }
  float ascent(Font f) override { return TTF_GetFontAscent(fonts_.at(f)) / density_; }
  float text_width(const std::string& s, Font f) override {
    const TextTex* t = glyphs(s, f);
    return t ? t->w : 0;
  }
  std::string fitted_text(const std::string& s, Font f, float width) override {
    // Measure before allocating a texture. A pasted search can be much wider than a Metal texture.
    if (s.empty() || width <= 0) return {};
    size_t bytes = 0;
    if (!TTF_MeasureString(fonts_.at(f), s.data(), s.size(), std::max(1, int(width * density_)), nullptr, &bytes))
      return {};
    if (bytes == s.size()) return s;
    NSString* source = [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding];
    NSString* prefix = [[NSString alloc] initWithBytes:s.data() length:bytes encoding:NSUTF8StringEncoding];
    NSUInteger end = [source rangeOfComposedCharacterSequenceAtIndex:prefix.length].location;
    for (;;) {
      std::string shorter = [[source substringToIndex:end] stringByAppendingString:@"…"].UTF8String;
      if (text_width(shorter, f) <= width)
        return shorter;
      if (!end) return {};
      end = [source rangeOfComposedCharacterSequenceAtIndex:end - 1].location;
    }
  }

 private:
  id<MTLTexture> make_engraving(const Graph& graph, int inputs, int outputs, bool compact) {
    // Lay out the paths at the composer's 230pt design width. Align their ends
    // to the package sockets even when a bank with more ports makes the case taller.
    const CGFloat units = 230. / kChipBodyWidth;
    NSRect body = NSMakeRect(0, 0, 230, units * chip_body_height(std::max(inputs, outputs)));
    const CGFloat scale = std::min(compact ? 1. : 2.6, 4096. / NSHeight(body));
    const size_t pw = std::max(1L, std::lround(NSWidth(body) * scale));
    const size_t ph = std::max(1L, std::lround(NSHeight(body) * scale));
    std::vector<uint8_t> rgba(pw * ph * 4);
    CGColorSpaceRef colors = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(rgba.data(), pw, ph, 8, pw * 4, colors,
                                              CGBitmapInfo(kCGImageAlphaPremultipliedLast) | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(colors);
    if (!ctx) throw std::runtime_error("Could not allocate chip engraving");
    CGContextTranslateCTM(ctx, 0, ph);
    CGContextScaleCTM(ctx, pw / NSWidth(body), -CGFloat(ph) / NSHeight(body));
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
    draw_packaged_engraving(graph, body, compact);
    [NSGraphicsContext restoreGraphicsState];
    CGContextRelease(ctx);
    // Core Graphics writes premultiplied pixels; the sprite shader blends straight alpha.
    for (size_t i = 0; i < rgba.size(); i += 4) {
      int alpha = rgba[i + 3];
      if (alpha && alpha < 255)
        for (size_t ch = 0; ch != 3; ++ch) rgba[i + ch] = (255 * rgba[i + ch] + alpha / 2) / alpha;
    }
    auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                   width:pw height:ph mipmapped:NO];
    id<MTLTexture> tex = [dev_ newTextureWithDescriptor:desc];
    if (!tex) throw std::runtime_error("Metal could not allocate chip engraving");
    [tex replaceRegion:MTLRegionMake2D(0, 0, pw, ph) mipmapLevel:0 withBytes:rgba.data() bytesPerRow:pw * 4];
    return tex;
  }

  const TextTex* glyphs(const std::string& s, Font f) {
    if (s.empty() || !fonts_[f])
      return nullptr;
    auto key = std::make_pair((int)f, s);
    if (auto it = cache_.find(key); it != cache_.end())
      return &it->second;
    SDL_Surface* surf = TTF_RenderText_Blended(fonts_[f], s.c_str(), 0, SDL_Color{255, 255, 255, 255});
    if (!surf)
      return nullptr;
    SDL_Surface* rgba = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_ABGR8888);
    SDL_DestroySurface(surf);
    MTLTextureDescriptor* td =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                           width:rgba->w
                                                          height:rgba->h
                                                       mipmapped:NO];
    id<MTLTexture> tex = [dev_ newTextureWithDescriptor:td];
    [tex replaceRegion:MTLRegionMake2D(0, 0, rgba->w, rgba->h)
           mipmapLevel:0
             withBytes:rgba->pixels
           bytesPerRow:rgba->pitch];
    // Line metrics include leading and bearings. Measure the rendered ink once per cached string,
    // including fallback glyphs and punctuation such as the pending-value ellipsis.
    int left = rgba->w, right = 0, top = rgba->h, bottom = 0;
    for (int y = 0; y < rgba->h; ++y) {
      const auto* row = static_cast<const Uint8*>(rgba->pixels) + y * rgba->pitch;
      for (int x = 0; x < rgba->w; ++x) {
        if (row[4 * x + 3] < 64) continue;
        left = std::min(left, x);
        right = std::max(right, x + 1);
        top = std::min(top, y);
        bottom = y + 1;
      }
    }
    TextTex tt{tex, rgba->w / density_, rgba->h / density_,
               {(left + right) / (2 * density_), (top + bottom) / (2 * density_)}};
    SDL_DestroySurface(rgba);
    return &cache_.emplace(key, tt).first->second;
  }
  void use(id<MTLTexture> t) {
    if (t != tex_) {
      flush();
      tex_ = t;
    }
  }
  void push(float x, float y, float u, float v, Color c, float radius = 0, float run = 0, float style = 0) {
    verts_.push_back(
        {(x * zoom_ + offset_.x) * density_, (y * zoom_ + offset_.y) * density_, u, v, c.r, c.g, c.b, c.a, radius, run, style});
  }
  void tri(float ax, float ay, float bx, float by, float cx, float cy, Color c) {
    push(ax, ay, 0, 0, c);
    push(bx, by, 0, 0, c);
    push(cx, cy, 0, 0, c);
  }
  void quad(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, Color c) {
    tri(ax, ay, bx, by, cx, cy, c);
    tri(ax, ay, cx, cy, dx, dy, c);
  }
  void flush() {
    if (verts_.empty() || !enc_) {
      verts_.clear();
      return;
    }
    id<MTLBuffer> buf = [dev_ newBufferWithBytes:verts_.data()
                                          length:verts_.size() * sizeof(Vertex)
                                         options:MTLResourceStorageModeShared];
    [enc_ setVertexBuffer:buf offset:0 atIndex:0];
    [enc_ setVertexBytes:&size_ length:sizeof(size_) atIndex:1];
    [enc_ setFragmentTexture:tex_ atIndex:0];
    [enc_ drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:verts_.size()];
    verts_.clear();
  }

  SDL_Window* win_ = nullptr;
  SDL_MetalView view_ = nullptr;
  CAMetalLayer* layer_;
  id<MTLDevice> dev_;
  id<MTLCommandQueue> queue_;
  id<MTLRenderPipelineState> pso_, grid_pso_;
  id<MTLSamplerState> sampler_;
  id<MTLTexture> white_, tex_;
  id<CAMetalDrawable> drawable_;
  id<MTLTexture> target_;
  id<MTLCommandBuffer> cb_;
  id<MTLRenderCommandEncoder> enc_;
  struct {
    float w, h;
  } size_{1, 1};
  float density_ = 1, zoom_ = 1;
  Pt offset_{0, 0};
  std::map<std::string, id<MTLTexture>> images_;
  NSCache<NSData*, id<MTLTexture>>* engravings_ = [NSCache new];
  id<MTLTexture> backdrop_[2];
  std::map<int, MPSImageGaussianBlur*> filters_;
  std::string board_path_;
  bool capture_written_ = false;
  id<MTLTexture> thumb_;
  uint64_t thumb_version_ = 0;
  NSUInteger crop_x_ = 0, crop_y_ = 0, crop_w_ = 0, crop_h_ = 0;
  id<MTLBuffer> board_pixels_;
  Color clear_ = kBoard;
  std::vector<Vertex> verts_;
  std::string shot_path_;
  std::map<Font, TTF_Font*> fonts_;
  std::map<std::pair<int, std::string>, TextTex> cache_;
  double ca0_ = 0, sdl_mid_ = 0;
};

}  // namespace

Draw* Draw::create(SDL_Window* window, int drawables) { return new MetalDraw(window, drawables); }

Draw* Draw::offscreen(int width, int height, int density) { return new MetalDraw(width, height, density); }

}  // namespace nnc
