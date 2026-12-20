// 작업대가 쓰는 그리기 인터페이스. 좌표는 모두 창 포인트(pt). 구현은 draw_metal.mm (CAMetalLayer 직접 사용).
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct SDL_Window;

namespace nnc {

struct Graph;

struct Color {
  float r, g, b, a = 1;
};
inline constexpr Color kBoard{249 / 255.f, 247 / 255.f, 239 / 255.f};
inline constexpr Color kGrid{215 / 255.f, 214 / 255.f, 201 / 255.f};
inline constexpr Color kPaper{252 / 255.f, 250 / 255.f, 243 / 255.f};
inline constexpr Color kInk{38 / 255.f, 39 / 255.f, 34 / 255.f};
inline constexpr Color kVermilion{226 / 255.f, 71 / 255.f, 22 / 255.f};
inline constexpr Color kMute{119 / 255.f, 122 / 255.f, 116 / 255.f};
inline constexpr Color kFaint{0.85f, 0.85f, 0.82f};
inline constexpr Color kRed{201 / 255.f, 71 / 255.f, 53 / 255.f};
inline constexpr Color kTeal{.04f, .39f, .33f};
inline constexpr Color kGuidePaper{.89f, .935f, .91f};

inline constexpr Color kCableInk{.25f, .25f, .235f};
inline constexpr float kCableWidth = 3.6f;
enum class CableStyle { Woven, Selected, Waiting, SelectedWaiting, Draft, Clearance };

struct Pt {
  float x, y;
};

enum class Font { Small, Body, Goal, Title, Micro, Value, Mono, Constant };

class Draw {
 public:
  // drawables: CAMetalLayer.maximumDrawableCount (실측으로 2를 기본으로 정함)
  static Draw* create(SDL_Window* window, int drawables);
  // GPU texture in physical pixels = logical dimensions × density. Creates no window.
  static Draw* offscreen(int width, int height, int density);
  virtual ~Draw() = default;

  // 드로어블을 받는다. 받을 때까지 기다린다. false면 이번 프레임은 건너뛴다.
  virtual bool acquire() = 0;
  // Resize between frames. Dimensions are backing pixels, density is pixels per logical point.
  virtual void resize_target(int pixel_width, int pixel_height, float density) = 0;
  // 실제 drawable의 표시 시각(SDL_GetTicksNS 기준 ns). Metal이 표시하지 않은 경우 0.
  virtual void present(std::function<void(uint64_t presented_ns)> on_presented) = 0;

  // 다음 present 때 그린 화면을 BMP로 저장한다 (검증용 스크린샷, 창이 가려져도 동작)
  virtual void save_next(const std::string& bmp_path) = 0;

  virtual void world_grid(Pt top_left, Pt bottom_right, Color color) = 0;
  virtual void transform(float x, float y, float zoom) = 0;
  virtual void clip(Pt top_left, Pt bottom_right) = 0;  // Logical window coordinates.
  virtual void image(const std::string& name, float x, float y, float w, float h, Color tint, Pt stretch = {1,1}, float tilt = 0) = 0;
  virtual void chip_engraving(const Graph&, float x, float y, float w, float h, bool compact, float opacity) = 0;
  // 게이트 실루엣(이미지)에서 만든 소프트 그림자. dy는 아래 offset, spread는 번짐 폭(모두 호출자가 줌 보정).
  virtual void shadow(const std::string& name, float x, float y, float w, float h, float dy,
                      float spread, Color tint) = 0;
  virtual void capture_board(const std::string& png, float x, float y, float w, float h) = 0;
  virtual bool capture_written() const = 0;  // Result of the most recent capture after present.
  virtual void thumbnail(const std::string& png, uint64_t version, float x, float y, float w, float h,
                         float opacity) = 0;
  virtual void frost(float x, float y, float w, float h, float radius, float blur, Color tint, float opacity = 1) = 0;
  virtual void clear(Color c) = 0;
  virtual void rect(float x, float y, float w, float h, Color c) = 0;
  virtual void frame(float x, float y, float w, float h, float t, Color c, float radius = 0) = 0;  // 테두리
  virtual void disc(float cx, float cy, float r, Color c) = 0;
  virtual void ring(float cx, float cy, float r, float t, Color c) = 0;
  virtual void polyline(const std::vector<Pt>& pts, float t, Color c) = 0;
  // 끝은 자르고(butt) 꺾이는 곳은 둥글게(round join). 게이트 몸체·끌선용
  virtual void cable(const std::vector<Pt>& points, float width, Color color,
                     CableStyle style = CableStyle::Woven, float start = 0) = 0;
  virtual void stroke(const std::vector<Pt>& pts, float t, Color c) = 0;
  virtual void round_rect(float x, float y, float w, float h, float r, Color c) = 0;
  virtual float text(const std::string& s, float x, float y, Font f, Color c,
                     float scale = 1) = 0;  // 그린 폭(pt)
  virtual void centered(const std::string&, Pt center, Font, Color, float scale = 1) = 0;
  // Stationary screen labels align the texture origin to a backing pixel.
  virtual void fixed_label(const std::string&, Pt center, Font, Color, float scale = 1) = 0;
  virtual float ascent(Font f) = 0;
  virtual float text_width(const std::string& s, Font f) = 0;
  virtual std::string fitted_text(const std::string& s, Font f, float width) = 0;
};

}  // namespace nnc
