#import <AppKit/AppKit.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include "cues.hpp"
#include "editor.hpp"
using namespace nnc;
Uint64 film_time = 100000000000ULL;
float film_x = 0, film_y = 0;
static int frameNo = -1;
static FILE* stream;
void film_emit(const void* data, int w, int h) {
  if (stream && std::fwrite(data, 4 * w, h, stream) != size_t(h)) throw std::runtime_error("Frame IO");
}
struct Monitor : Platform {
  void panel(const PanelModel&) override {}
  void field(Box, const std::string&, float) override {}
  void move_field(Box, float) override {}
  void blur_field() override {}
  void dismiss() override {}
  void export_png(const std::string&) override {}
  void play(const std::string& name, int) override {
    std::cout << "cue " << frameNo << " " << name << std::endl;
  }
  bool reduce_motion() override { return false; }
  void accessibility(const std::vector<Control>&) override {}
};
void check(bool ok, std::string msg) {
  if (!ok) throw std::runtime_error(msg);
}
int main(int argc, char** argv) {
  @autoreleasepool {
    try {
      if (argc == 2 && std::string(argv[1]) == "--cues") {
        for (std::string name : {"blocked", "connect", "layer0", "layer1", "layer2", "layer3", "miss",
                                 "output", "pass", "pick", "place", "plug", "save"}) {
          const auto wave = cue_samples(name, 100);
          std::ofstream file("cues/" + name + ".f32", std::ios::binary);
          file.write(reinterpret_cast<const char*>(wave.data()), wave.size() * sizeof(float));
          file.close();
          check(!wave.empty() && file.good(), "writing " + name);
        }
        return 0;
      }
      check(argc == 9, "Expected shot density x y width height first last");
      int shot = atoi(argv[1]), density = atoi(argv[2]), width = atoi(argv[5]), height = atoi(argv[6]),
          in_frame = atoi(argv[7]), last_frame = atoi(argv[8]);
      film_x = atoi(argv[3]);
      film_y = atoi(argv[4]);
      check(shot >= 1 && shot <= 11 && width > 0 && height > 0 && density > 0, "invalid shot");
      [NSApplication.sharedApplication setActivationPolicy:NSApplicationActivationPolicyProhibited];
      check(SDL_Init(SDL_INIT_EVENTS) && TTF_Init(), "init");
      Editor e;
      Monitor fx;
      e.w = 1280;
      e.h = 720;
      e.mouse = {1157.f, 495.f};
      e.platform = &fx;
      e.s.settings.sound = true;
      e.s.settings.volume = 90;
      e.s.settings.reduced = false;
      e.prefs_writable = e.workspace_writable = false;
      e.s.start(puzzle_for(shot == 1 || shot == 4   ? "1-2"
                           : shot == 7 || shot == 6 ? "1-1"
                           : shot == 8              ? "1-3"
                                                    : "2-1"),
                e.w, e.h - kHeaderHeight);
      auto add = [&](Kind kind, float x, float y) {
        auto pt = e.world({x, y});
        auto r = add_node(e.graph(), kind, pt.x, pt.y);
        check(r.ok(), "add");
        auto n = r.id;
        e.s.history.apply(r);
        return n;
      };
      auto wire = [&](NodeId a, NodeId b, int i = 0, int j = 0) {
        auto r = connect(e.graph(), {a, Side::Out, j}, {b, Side::In, i});
        check(r.ok(), "wire");
        e.s.history.apply(r);
      };
      auto gate = [&](Kind k) {
        for (auto& n : e.graph().nodes)
          if (n.kind == k) return n.id;
        throw std::runtime_error("gate");
      };
      auto io = [&](std::string id) { return io_node(e.graph(), id); };
      auto src = [&](NodeId n, int i = 0) { return e.screen(port(*e.graph().find(n), Side::Out, i)); };
      auto dst = [&](NodeId n, int i = 0) { return e.screen(port(*e.graph().find(n), Side::In, i)); };
      auto ctrl = [&](std::string name) {
        e.setup_controls();
        for (auto& c : e.controls)
          if (c.id == name && c.enabled) return c.box.center();
        throw std::runtime_error("Missing " + name);
      };
      NodeId sub = 0;
      auto open = [&](const std::string& name) {
        check(e.s.open(name, 0, OpenMode::Resume, e.w, e.h - kHeaderHeight), "open " + name);
      };
      if (shot == 6) {
        e.has_session = true;
        e.directory = "stage6-test-profile";
        e.workspace_writable = true;
        wire(io("x"), io("y"));
        e.s.inspect();
        check(e.s.passed(), "first");
        open("1-2");
        sub = add(Kind::Sub, 640, 379);
        wire(io("a"), sub);
        wire(io("b"), sub, 1);
        wire(sub, io("d"));
        e.s.inspect();
        check(e.s.passed(), "subtract");
        open("2-1");
      }
      if (shot == 1) {
        sub = add(Kind::Sub, 640, 379);
        wire(io("a"), sub, 1);
        wire(io("b"), sub);
        wire(sub, io("d"));
        e.s.inspect();
        check(e.s.verdict->passed == 1, "wrong");
      } else if (shot == 10 || shot == 11) {
        e.s.settings.language = shot == 11 ? Language::Korean : Language::English;
        e.mouse = {439.f, 293.f};
        e.has_session = true;
        e.directory = "home-navigation-" + std::to_string(shot);
        e.workspace_writable = true;
      } else if (shot == 4) {
        e.mouse = {528, 530};
      } else if (shot == 5) {
        e.mouse = {589, 451};
      } else if (shot == 7) {
        e.has_session = false;
        e.mouse = {-30, -30};
        e.open_intro(Intro::Lobby);
      } else if (shot == 8) {
        auto mul = add(Kind::MulConst, 338, 363), acc = add(Kind::AddConst, 640, 363),
             relu = add(Kind::Relu, 952, 363);
        auto g = e.graph();
        for (auto& n : g.nodes) {
          if (n.id == mul) n.constant = 1.5;
          if (n.id == acc) n.constant = -2;
        }
        e.s.history = History(g);
        e.s.sample = 3;
        wire(io("x"), mul);
        wire(mul, acc);
        wire(acc, relu);
        wire(relu, io("y"));
        e.mouse = {975, 516};
      } else {
        wire(gate(Kind::Relu), gate(Kind::Add));
        e.s.inspect();
        check(e.s.passed(), "maximum");
        check(e.s.open("2-2", 0, OpenMode::Extend, e.w, e.h - kHeaderHeight), "extend");
        e.mouse = {864.f, 479.f};
        if (shot == 3 || shot == 6 || shot == 9) {
          sub = add(Kind::Sub, 947, 171);
          wire(io("a"), sub);
          wire(gate(Kind::Relu), sub, 1);
          wire(sub, io("lo"));
          e.s.inspect();
          check(e.s.passed(), "sort");
          e.s.library.push_back({"Sorter", "2-2", e.graph(), e.s.next_definition++, 1});
          if (shot == 6) {
            e.mouse = {965, 602};
            e.open_intro(Intro::Map);
          } else if (shot == 9) {
            check(e.s.open("2-3", 0, OpenMode::Resume, e.w, e.h - kHeaderHeight, e.s.library[0].id),
                  "sort three");
            e.s.sample = 2;
            e.s.drawer = false;
            auto chip = [&](float x, float y) {
              auto id = e.graph().next_node;
              e.action("reuse-chip");
              e.place({x, y});
              check(e.graph().find(id), "no chip");
              return id;
            };
            auto ab = chip(348, 288), big = chip(648, 477), pair = chip(947, 288);
            wire(io("a"), ab);
            wire(io("b"), ab, 1);
            wire(ab, big, 0, 1);
            wire(io("c"), big, 1);
            wire(ab, pair);
            wire(big, pair, 1);
            wire(pair, io("x1"));
            wire(pair, io("x2"), 0, 1);
            wire(big, io("x3"), 0, 1);
            e.mouse = {785, 548};
          } else
            check(e.s.open("3-1", 0, OpenMode::Resume, e.w, e.h - kHeaderHeight, e.s.library[0].id),
                  "open xor");
        }
      }
      auto send = [&](SDL_EventType kind, Pt p) {
        SDL_Event ev{};
        ev.type = kind;
        ev.common.timestamp = film_time;
        if (kind == SDL_EVENT_MOUSE_MOTION) {
          ev.motion.x = p.x;
          ev.motion.y = p.y;
        } else {
          ev.button.button = SDL_BUTTON_LEFT;
          ev.button.x = p.x;
          ev.button.y = p.y;
          ev.button.clicks = 1;
          ev.button.down = kind == SDL_EVENT_MOUSE_BUTTON_DOWN;
        }
        check(dispatch_input(e, ev, SDL_KMOD_NONE), "dispatch");
      };
      auto move = [&](Pt p) { send(SDL_EVENT_MOUSE_MOTION, p); };
      auto down = [&]() { send(SDL_EVENT_MOUSE_BUTTON_DOWN, e.mouse); };
      auto up = [&]() { send(SDL_EVENT_MOUSE_BUTTON_UP, e.mouse); };
      auto space = [&]() {
        SDL_Event ev{};
        ev.type = SDL_EVENT_KEY_DOWN;
        ev.common.timestamp = film_time;
        ev.key.key = SDLK_SPACE;
        ev.key.down = true;
        check(dispatch_input(e, ev, SDL_KMOD_NONE), "key");
        ev.type = SDL_EVENT_KEY_UP;
        ev.key.down = false;
        dispatch_input(e, ev, SDL_KMOD_NONE);
      };
      const int totals[] = {0, 244, 364, 244, 660, 960, 390, 150, 240, 430, 540, 540};
      int frames = totals[shot];
      if (density) {
        stream = fdopen(3, "wb");
        check(stream, "no stream");
      }
      auto draw = std::unique_ptr<Draw>(Draw::offscreen(width, height, density ? density : 1));
      draw->clear(kBoard);
      NodeId placed = e.graph().next_node;
      auto tracker = [&](int a, int b, Pt p, float curl) {
        static Pt from;
        if (frameNo < a || frameNo > b) return;
        if (frameNo == a) from = e.mouse;
        float t = float(frameNo - a + 1) / (b - a + 1);
        t = t * t * (3 - 2 * t);
        move({std::lerp(from.x, p.x, t), std::lerp(from.y, p.y, t) - float(std::sin(t * 3.141593f)) * curl});
      };
      auto sendDrag = [&](int start, int grab, int release, Pt p, Pt q, float curl = 9) {
        tracker(start, grab - 1, p, curl * .55f);
        if (frameNo == grab) down();
        tracker(grab + 3, release - 2, q, curl);
        if (frameNo == release) up();
      };
      auto click = [&](int start, int press, std::string name, float curl = 0) {
        if (frameNo >= start && frameNo < press) tracker(start, press - 1, ctrl(name), curl);
        if (frameNo == press) down();
        if (frameNo == press + 5) up();
      };
      for (frameNo = 0; frameNo < frames; ++frameNo) {
        @autoreleasepool {
          film_time = 100000000000ULL + frameNo * 1000000000ULL / 60;
          if (shot == 10 || shot == 11) {
            if (frameNo >= 14 && frameNo <= 46) tracker(14,46,ctrl("guide-compare"),18);
            if (frameNo == 75) down();
            if (frameNo == 81) up();
            if (frameNo == 83) check(e.s.sample == 1, "swapped input");
            tracker(85,105,{287,106},-4);
            if (frameNo >= 159 && frameNo <= 192) tracker(159,192,ctrl("lobby"),16);
            if (frameNo == 215) down();
            if (frameNo == 221) up();
            if (frameNo == 233) check(e.intro && e.intro->view == Intro::Lobby, "main menu");
            if (frameNo >= 268 && frameNo <= 313) tracker(268,313,ctrl("intro-go"),-44);
            if (frameNo == 342) down();
            if (frameNo == 348) up();
            if (frameNo == 354) check(!e.intro && e.s.sample == 1, "didn't resume input");
            if (frameNo >= 385 && frameNo <= 425) tracker(385,425,ctrl("guide-compare"),24);
            if (frameNo == 445) down();
            if (frameNo == 451) up();
            tracker(462,500,{439.f,293.f},-23);
          } else if (shot == 1) {
            sendDrag(27, 60, 90, dst(sub), dst(sub, 1), 8);
            tracker(94, 125, ctrl("check"), 96);
            if (frameNo == 133) down();
            if (frameNo == 138) up();
            tracker(141, 162, {1161, 517}, 0);
          } else if (shot == 2) {
            if (frameNo < 32) tracker(9, 28, ctrl("part-0"), -18);
            if (frameNo == 30) down();
            tracker(34, 58, {947, 171}, 16);
            if (frameNo == 60) up();
            if (frameNo > 60) {
              sendDrag(62, 71, 90, src(placed), dst(io("lo")), 5);
              sendDrag(91, 109, 135, src(io("a")), dst(placed), 18);
              sendDrag(136, 148, 168, src(gate(Kind::Relu)), dst(placed, 1), -12);
            }
            if (frameNo == 176) space();
            tracker(177, 203, {790, 516}, -20);
          } else if (shot == 4) {
            if (frameNo < 13) tracker(0, 12, ctrl("part-0"), -19);
            if (frameNo == 13) down();
            tracker(17, 54, {640, 379}, 24);
            if (frameNo == 56) up();
            if (frameNo > 56) {
              sendDrag(64, 99, 137, src(io("a")), dst(placed, 1), 23);
              sendDrag(146, 176, 215, src(io("b")), dst(placed), -19);
              sendDrag(221, 244, 281, src(placed), dst(io("d")), 18);
              tracker(285, 326, {1157, 495}, 14);
              if (frameNo == 304) space();
              sendDrag(415, 458, 494, dst(placed), dst(placed, 1), 11);
              click(495, 537, "check", 57);
              tracker(545, 571, {1157, 495}, 0);
            }
          } else if (shot == 5) {
            sendDrag(9, 30, 65, src(gate(Kind::Relu)), dst(gate(Kind::Add)), 14);
            if (frameNo == 87) space();
            tracker(77, 106, {1096, 541}, -12);
            click(271, 306, "guide-compare", 27);
            click(333, 380, "trace", 38);
            click(389, 435, "trace-play", 22);
            click(574, 598, "trace-play");
            click(611, 644, "trace-prev");
            click(659, 683, "trace-play");
            tracker(703, 735, {520, 565}, -34);
            click(902, 932, "trace-close");
          } else if (shot == 6) {
            click(63, 105, "open-3-1", 41);
            click(203, 241, "intro-dot-3", 41);
            click(261, 289, "intro-dot-1", -4);
            click(314, 354, "intro-go", 22);
          } else if (shot == 8 || shot == 9) {
            if (frameNo == 7) space();
            if (shot == 9) {
              click(213, 245, "trace", 22);
              click(251, 289, "trace-play", 26);
              tracker(307, 336, {832, 577}, 11);
            }
          } else if (shot == 3) {
            if (frameNo < 31) tracker(6, 27, ctrl("reuse-chip"), -18);
            if (frameNo == 30) down();
            tracker(34, 58, {426, 377}, 28);
            if (frameNo == 60) up();
            if (frameNo > 60) {
              sendDrag(62, 84, 105, src(io("x")), dst(placed), 12);
              sendDrag(106, 129, 150, src(io("y")), dst(placed, 1), -14);
              tracker(151, 186, {737, 527}, -16);
            }
          }
          check(draw->acquire(), "no frame");
          e.render(*draw, film_time);
          auto m = e.mouse;
          auto icon = NSCursor.arrowCursor;
          auto size = icon.image.size;
          auto pt = icon.hotSpot;
          draw->image("recording-pointer", m.x - pt.x, m.y - pt.y, size.width, size.height, {1, 1, 1, 1});
          if (stream && frameNo >= in_frame && frameNo <= last_frame) draw->save_next("frame");
          draw->present({});
        }
      }
      if (shot == 3)
        check(e.graph().edges.size() == 2, "wire xor");
      else if (shot == 6)
        check(e.s.puzzle.id == "3-1" && !e.intro, "XOR");
      else if (shot>=10) check(!e.intro && e.s.sample == 0 && e.s.puzzle.id == "2-1", "did not loop");
      else if (shot != 7)
        check(e.s.passed(), "didn't pass");
      check(!NSApp.windows.count && !NSRunningApplication.currentApplication.active, "foreground");
      draw.reset();
      if (stream) fclose(stream);
      TTF_Quit();
      SDL_Quit();
      return 0;
    } catch (std::exception& ex) {
      std::cerr << "Capture error " << ex.what() << std::endl;
      return 1;
    }
  }
}
