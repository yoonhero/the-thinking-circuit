// 스파이크 1: SDL3 창 + 직접 만든 CAMetalLayer에서 프레임 표시 시각을 잰다.
//   ./present_latency --auto 10        자동 이동 10초 (입력 없음): 표시 간격, 프레임 시작→표시
//   ./present_latency --drag 20        20초 동안 마우스로 사각형을 끌기: 입력→표시
//   --load N                           작업 스레드 N개가 CPU를 계속 씀 (학습 중 편집의 대용)
//   --drawables N                      CAMetalLayer.maximumDrawableCount (2 또는 3, 기본 3)
//   --inflight N                       표시를 기다리지 않고 쌓을 수 있는 프레임 수 (기본 0 = 제한 없음)
//   --poll-before                      예전 순서: 입력을 읽은 뒤 드로어블을 기다린다 (비교용)
//   --csv path                         프레임별 기록 저장
// 시각은 모두 SDL_GetTicksNS() 기준 ns로 맞춘다. presentedTime(CACurrentMediaTime 기준)은 시작 때 잰 차이로 옮긴다.
#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>
#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct Frame {
  uint64_t index = 0;
  uint64_t input_ns = 0;      // 이 프레임 좌표를 만든 마지막 이동 이벤트 시각 (0 = 없음)
  uint64_t input_first_ns = 0;  // 이 프레임에 들어온 첫 이동 이벤트 시각 (가장 오래 기다린 입력)
  uint64_t begin_ns = 0;      // 프레임 작성 시작
  uint64_t presented_ns = 0;  // 화면 표시 시각 (0 = 표시 안 됨)
};

static const char* kShader = R"(
#include <metal_stdlib>
using namespace metal;
struct V { float4 pos [[position]]; };
vertex V vs(uint vid [[vertex_id]], constant float4& rect [[buffer(0)]]) {
  float2 c[6] = {{0,0},{1,0},{0,1},{1,0},{1,1},{0,1}};
  float2 p = rect.xy + c[vid] * rect.zw;   // NDC
  V o; o.pos = float4(p, 0, 1); return o;
}
fragment float4 fs() { return float4(0.071, 0.071, 0.090, 1); }
)";

static double pct(std::vector<double> v, double p) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t i = std::min(v.size() - 1, (size_t)std::llround(p * (v.size() - 1)));
  return v[i];
}

int main(int argc, char** argv) {
  bool drag = false;
  double seconds = 10;
  int load = 0;
  std::string csv;
  int drawables = 3, inflight = 0;
  bool poll_before = false;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--auto") && i + 1 < argc) { drag = false; seconds = atof(argv[++i]); }
    else if (!strcmp(argv[i], "--drag") && i + 1 < argc) { drag = true; seconds = atof(argv[++i]); }
    else if (!strcmp(argv[i], "--load") && i + 1 < argc) load = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--csv") && i + 1 < argc) csv = argv[++i];
    else if (!strcmp(argv[i], "--drawables") && i + 1 < argc) drawables = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--inflight") && i + 1 < argc) inflight = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--poll-before")) poll_before = true;
  }

  if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
  SDL_Window* win = SDL_CreateWindow("present_latency", 1200, 800, SDL_WINDOW_METAL | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }
  SDL_RaiseWindow(win);
  SDL_MetalView view = SDL_Metal_CreateView(win);
  CAMetalLayer* layer = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(view);
  id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
  layer.device = dev;
  layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
  layer.displaySyncEnabled = YES;
  layer.maximumDrawableCount = drawables;
  dispatch_semaphore_t gate = dispatch_semaphore_create(inflight > 0 ? inflight : 1000);
  int pw, ph; SDL_GetWindowSizeInPixels(win, &pw, &ph);
  layer.drawableSize = CGSizeMake(pw, ph);

  NSError* err = nil;
  id<MTLLibrary> lib = [dev newLibraryWithSource:@(kShader) options:nil error:&err];
  if (!lib) { fprintf(stderr, "shader: %s\n", err.localizedDescription.UTF8String); return 1; }
  MTLRenderPipelineDescriptor* pd = [MTLRenderPipelineDescriptor new];
  pd.vertexFunction = [lib newFunctionWithName:@"vs"];
  pd.fragmentFunction = [lib newFunctionWithName:@"fs"];
  pd.colorAttachments[0].pixelFormat = layer.pixelFormat;
  id<MTLRenderPipelineState> pso = [dev newRenderPipelineStateWithDescriptor:pd error:&err];
  id<MTLCommandQueue> queue = [dev newCommandQueue];

  // 두 시계 맞추기
  uint64_t sdl0 = SDL_GetTicksNS();
  double ca0 = CACurrentMediaTime();
  uint64_t sdl1 = SDL_GetTicksNS();
  double sdl_mid = (double)(sdl0 + sdl1) / 2.0;

  NSScreen* screen = [NSScreen mainScreen];
  long maxfps = [screen respondsToSelector:@selector(maximumFramesPerSecond)] ? (long)screen.maximumFramesPerSecond : -1;

  std::atomic<bool> stop{false};
  std::vector<std::thread> burners;
  for (int i = 0; i < load; ++i)
    burners.emplace_back([&stop] { volatile double x = 1; while (!stop) for (int k = 0; k < 100000; ++k) x = std::sin(x) + 1.0001; });

  std::mutex mu;
  std::vector<Frame> frames;
  frames.reserve(20000);
  float px = pw / 2.0f, py = ph / 2.0f;
  bool held = false;
  uint64_t pending_input = 0, pending_first = 0;
  uint64_t start = SDL_GetTicksNS();
  uint64_t idx = 0;
  bool quit = false;
  float density = SDL_GetWindowPixelDensity(win);

  auto poll_events = [&] {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) quit = true;
      if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) held = true;
      if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) held = false;
      if (drag && e.type == SDL_EVENT_MOUSE_MOTION && held) {
        px = e.motion.x * density; py = e.motion.y * density;
        pending_input = e.motion.timestamp;  // 좌표와 같은 이벤트의 시각
        if (!pending_first) pending_first = e.motion.timestamp;
      }
    }
  };
  while (!quit) {
    if (poll_before) poll_events();
    uint64_t now = SDL_GetTicksNS();
    if ((now - start) / 1e9 > seconds) quit = true;
    if (!drag) {
      double t = (now - start) / 1e9;
      px = pw / 2.0f + std::cos(t * 2.0) * pw * 0.3f;
      py = ph / 2.0f + std::sin(t * 2.0) * ph * 0.3f;
    }

    dispatch_semaphore_wait(gate, DISPATCH_TIME_FOREVER);
    @autoreleasepool {
      id<CAMetalDrawable> drawable = [layer nextDrawable];
      if (!drawable) { dispatch_semaphore_signal(gate); continue; }
      // 기본: 드로어블을 받은 뒤(대기 끝난 뒤) 입력을 읽어 가장 새 좌표로 그린다
      if (!poll_before) {
        poll_events();
        if (!drag) { double t = (SDL_GetTicksNS() - start) / 1e9; px = pw / 2.0f + std::cos(t * 2.0) * pw * 0.3f; py = ph / 2.0f + std::sin(t * 2.0) * ph * 0.3f; }
      }
      Frame f; f.index = idx++; f.begin_ns = SDL_GetTicksNS(); f.input_ns = pending_input; f.input_first_ns = pending_first;
      pending_input = 0; pending_first = 0;
      size_t slot;
      { std::lock_guard<std::mutex> g(mu); if (frames.size() == frames.capacity()) { quit = true; dispatch_semaphore_signal(gate); continue; } frames.push_back(f); slot = frames.size() - 1; }

      MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
      rp.colorAttachments[0].texture = drawable.texture;
      rp.colorAttachments[0].loadAction = MTLLoadActionClear;
      rp.colorAttachments[0].clearColor = MTLClearColorMake(0.969, 0.969, 0.953, 1);
      rp.colorAttachments[0].storeAction = MTLStoreActionStore;
      id<MTLCommandBuffer> cb = [queue commandBuffer];
      id<MTLRenderCommandEncoder> enc = [cb renderCommandEncoderWithDescriptor:rp];
      float s = 60.0f;
      float rect[4] = {(px - s / 2) / pw * 2 - 1, 1 - (py + s / 2) / ph * 2, s / pw * 2, s / ph * 2};
      [enc setRenderPipelineState:pso];
      [enc setVertexBytes:rect length:sizeof(rect) atIndex:0];
      [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
      [enc endEncoding];
      std::mutex* mup = &mu;
      std::vector<Frame>* fp = &frames;  // reserve 안에서만 쓰므로 주소가 바뀌지 않는다
      double mid = sdl_mid, c0 = ca0;
      [drawable addPresentedHandler:^(id<MTLDrawable> d) {
        double t = d.presentedTime;
        std::lock_guard<std::mutex> g(*mup);
        if (t > 0) (*fp)[slot].presented_ns = (uint64_t)(mid + (t - c0) * 1e9);
        dispatch_semaphore_signal(gate);
      }];
      [cb presentDrawable:drawable];
      [cb commit];
    }
  }
  SDL_Delay(200);  // 마지막 표시 콜백 대기
  stop = true;
  for (auto& t : burners) t.join();

  std::vector<double> interval, begin_to_present, input_to_present, first_input_to_present;
  {
    std::lock_guard<std::mutex> g(mu);
    uint64_t prev = 0;
    for (auto& f : frames) {
      if (!f.presented_ns) continue;
      if (prev) interval.push_back((f.presented_ns - prev) / 1e6);
      prev = f.presented_ns;
      begin_to_present.push_back((double)(int64_t)(f.presented_ns - f.begin_ns) / 1e6);
      if (f.input_ns) input_to_present.push_back((double)(int64_t)(f.presented_ns - f.input_ns) / 1e6);
      if (f.input_first_ns) first_input_to_present.push_back((double)(int64_t)(f.presented_ns - f.input_first_ns) / 1e6);
    }
    if (!csv.empty()) {
      FILE* fp = fopen(csv.c_str(), "w");
      fprintf(fp, "frame,input_last_ns,input_first_ns,begin_ns,presented_ns\n");
      for (auto& f : frames) fprintf(fp, "%llu,%llu,%llu,%llu,%llu\n", f.index, f.input_ns, f.input_first_ns, f.begin_ns, f.presented_ns);
      fclose(fp);
    }
  }
  size_t presented = interval.size() + (interval.empty() ? 0 : 1);
  printf("drawables=%d inflight=%d poll=%s ", drawables, inflight, poll_before ? "before" : "after");
  printf("mode=%s seconds=%.0f load=%d frames=%zu presented=%zu screen_max_fps=%ld drawable=%dx%d\n",
         drag ? "drag" : "auto", seconds, load, frames.size(), presented, maxfps, pw, ph);
  auto row = [](const char* name, const std::vector<double>& v) {
    printf("%-18s n=%-6zu p50=%7.2f p95=%7.2f p99=%7.2f max=%7.2f ms\n", name, v.size(), pct(v, .5), pct(v, .95), pct(v, .99), pct(v, 1));
  };
  row("present_interval", interval);
  row("begin_to_present", begin_to_present);
  row("input_to_present", input_to_present);  // 화면의 좌표를 만든 이벤트 기준
  row("first_input_to_pr", first_input_to_present);  // 그 프레임의 첫 이벤트 기준

  SDL_Metal_DestroyView(view);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
