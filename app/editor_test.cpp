// Regression of the native editor input handlers. OS text composition is checked separately.
#include "editor.hpp"
#include <stdexcept>
#include <cstdio>
#include <unistd.h>
using namespace nnc;
#define REQUIRE(x)                                                                         \
  do {                                                                                     \
    if (!(x))                                                                              \
      throw std::runtime_error(std::string("line ") + std::to_string(__LINE__) + ": " #x); \
  } while (false)
struct TextHost final : Platform {
  std::string text;  // 편집 필드가 받은 시작 문자열
  float scale = 0;
  Box field_bounds;
  std::function<void()> on_blur;
  void blur_field() override { on_blur(); }
  void panel(const PanelModel&) override {}
  void field(Box b, const std::string& t, float s) override {
    field_bounds = b;
    text = t;
    scale = s;
  }
  void move_field(Box b, float) override { field_bounds = b; }
  void dismiss() override {}
  void export_png(const std::string&) override {}
  std::vector<std::string> cues;
  void play(const std::string& name) override { cues.push_back(name); }
  void stop_sounds() override { cues.clear(); }
  bool reduce_motion() override { return false; }
  void accessibility(const std::vector<Control>&) override {}
};
int main() {
  SDL_Init(0);
  TextHost platform;
  {
    Editor e;
    e.workspace_writable = false;
    e.s.start(sort2(), e.w, e.h - kHeaderHeight);
    e.platform = &platform;
    e.s.settings.sound = true;
    e.key(SDLK_2, SDL_KMOD_NONE);
    REQUIRE(platform.cues == std::vector<std::string>{"pick"});
    e.key(SDLK_RETURN, SDL_KMOD_NONE);
    REQUIRE(platform.cues == std::vector<std::string>({"pick", "place"}));
    e.key(SDLK_2, SDL_KMOD_NONE);
    e.key(SDLK_RETURN, SDL_KMOD_NONE);
    e.key(SDLK_ESCAPE, SDL_KMOD_NONE);
    REQUIRE(platform.cues == std::vector<std::string>({"pick", "place", "pick", "cancel"}));
    platform.cues.clear();
  }
  {
    Editor e;
    e.platform = &platform;
    e.workspace_writable = false;
    e.s.start(puzzle_for("1-2"), e.w, e.h - kHeaderHeight);
    e.key(SDLK_1, SDL_KMOD_NONE);
    e.key(SDLK_RETURN, SDL_KMOD_NONE);
    const auto sub = e.node_id;
    const PortRef a{io_node(e.graph(), "a"), Side::Out, 0}, b{io_node(e.graph(), "b"), Side::Out, 0};
    platform.cues.clear();
    e.draft = Draft{a};
    REQUIRE(e.finish_wire({sub, Side::In, 0}));
    e.draft = Draft{b};
    REQUIRE(e.finish_wire({sub, Side::In, 1}));
    e.draft = Draft{e.graph().edges.front()};
    REQUIRE(e.finish_wire({sub, Side::In, 1}));
    REQUIRE(platform.cues == std::vector<std::string>({"connect", "connect", "swap"}));
    e.s.start(puzzle_for("3-1"), e.w, e.h - kHeaderHeight);
    e.open_intro(Intro::Xor);
    platform.cues.clear();
    REQUIRE(e.intro->sample == 1);
    for (auto dot : {"intro-dot-1", "intro-dot-3", "intro-dot-3", "intro-dot-2", "intro-dot-0", "intro-dot-1"})
      e.action(dot);
    REQUIRE(platform.cues == std::vector<std::string>({"blocked", "output", "blocked", "output"}));
    platform.cues.clear();
  }
  {
    Editor e;
    e.s.start(campaign().front(), e.w, e.h - kHeaderHeight);
    e.platform = &platform;
    e.s.settings.sound = true;
    e.s.settings.reduced = true;
    e.inspect();
    REQUIRE(!platform.cues.empty());
    e.action("trace");
    e.action("puzzles");
    e.action("slot-1-2-C");
    REQUIRE(!e.intro && e.page == Page::Puzzles && e.s.puzzle.id == "1-1" && !e.s.workspace("1-2", 2));
    e.menu(Page::None);
    e.apply(connect(e.graph(), {io_node(e.graph(), "x"), Side::Out, 0},
                               {io_node(e.graph(), "y"), Side::In, 0}).graph);
    e.inspect();
    e.action("trace");
    e.action("puzzles");
    e.action("slot-1-2-C");
    REQUIRE(e.intro && e.intro->view == Intro::Example);
    e.action("intro-go");
    REQUIRE(platform.cues.empty() && !e.playback && !e.last_check && !e.cascade);
    e.arm(0, false);
    e.action("puzzles");
    e.action("open-1-1");
    REQUIRE(!e.intro && !e.armed && !e.s.workspace("1-2", 2)->history.now().operation_count());
  }
  {
    Editor e;
    e.workspace_writable = false;
    e.s.start(neuron(), e.w, e.h - kHeaderHeight);
    e.platform = &platform;
    e.s.settings.sound = true;
    e.s.settings.reduced = true;
    e.inspect();
    REQUIRE(platform.cues == std::vector<std::string>{"waiting"});
    e.action("trace");
    REQUIRE(e.playback);
    e.playback_action("trace-play");
    REQUIRE(e.playback->playing);
    e.action("settings");
    REQUIRE(!e.playback && e.page == Page::Settings);
    e.menu(Page::None);
    e.apply(connect(e.graph(), {io_node(e.graph(), "x"), Side::Out, 0},
                    {io_node(e.graph(), "y"), Side::In, 0}).graph);
    platform.cues.clear();
    e.inspect();
    REQUIRE(e.s.verdict->first_counterexample && platform.cues == std::vector<std::string>{"miss"});
    e.action("trace");
    for (const auto* command : {"trace-rate", "trace-play"}) {
      auto& player = *e.playback;
      player.seek(0);
      player.toggle(SDL_GetTicksNS() - 1);
      player.elapsed_ns = Playback::layer_ns - 1;
      platform.cues.clear();
      e.action(command);
      REQUIRE(!player.playing && player.step == player.trace.last);
      REQUIRE(platform.cues == std::vector<std::string>{"output"});
    }
    e.close_playback();
    e.s.settings.sound = false;
    platform.cues.clear();
    e.inspect();
    REQUIRE(platform.cues.empty());
    e.action("trace");
    e.key(SDLK_1, SDL_KMOD_NONE);
    REQUIRE(!e.playback && e.armed);
  }
  Editor a;
  a.platform = &platform;
  platform.on_blur = [&] { a.action("constant-done", platform.text); };
  a.s.start(neuron(), a.w, a.h - kHeaderHeight);
  a.key(SDLK_1, SDL_KMOD_GUI);
  a.key(SDLK_2, SDL_KMOD_ALT);
  a.key(SDLK_RIGHTBRACKET, SDL_KMOD_GUI);
  REQUIRE(!a.armed && a.s.sample == 0);
  REQUIRE(a.s.camera.z == 1.35);
  for (auto& n : a.graph().nodes) {
    auto at = a.screen(anchor(n));
    REQUIRE(at.x >= 60 && at.x <= a.w - 60 && at.y >= kHeaderHeight && at.y < a.h - 100);
  }
  auto point = [&](NodeId i, Side side, int index = 0) {
    return a.screen(port(*a.graph().find(i), side, index));
  };
  auto drag = [&](Pt start, Pt end) {
    a.down(start);
    a.move(end);
    a.up(end);
  };
  auto click = [&](Pt p) {
    a.down(p);
    a.up(p);
  };
  auto wire = [&](NodeId from, NodeId to) { drag(point(from, Side::Out), point(to, Side::In)); };
  for (int i = 0; i < 3; ++i) {
    a.key(SDLK_1 + i, SDL_KMOD_NONE);
    a.mouse = {float(320 + i * 285), 410};
    a.key(SDLK_RETURN, SDL_KMOD_NONE);
  }
  REQUIRE(a.graph().operation_count() == 3);
  wire(1, 3);
  wire(3, 4);
  wire(4, 5);
  wire(5, 2);
  REQUIRE(a.graph().edges.size() == 4);
  auto edit = [&](NodeId id, const std::string& value) {
    click(a.screen(constant_slot(*a.graph().find(id)).center()));
    REQUIRE(a.editing == id);
    auto slot = constant_slot(*a.graph().find(id));
    REQUIRE(platform.field_bounds.w >= float(90 * a.s.camera.z));
    REQUIRE(std::abs(platform.field_bounds.h - 27 * a.s.camera.z) < .001);
    REQUIRE(std::abs(platform.field_bounds.center().x - a.screen(slot.center()).x) < .01f);
    a.action("constant-live", value);
    a.action("constant-done", value);
  };
  edit(3, " \t−1.5 \n");
  REQUIRE(a.graph().find(3)->constant == -1.5);
  edit(3, "1.5");
  // 상수를 열었다 고치지 않고 닫아도 값이 바뀌지 않는다 (인수인계 1순위: 화면 표기 1.234568로 저장되던 결함)
  auto reopen = [&](NodeId id) {
    click(a.screen(constant_slot(*a.graph().find(id)).center()));
    REQUIRE(a.editing == id);
    return platform.text;
  };
  edit(3, "1.23456789");
  REQUIRE(a.graph().find(3)->constant == 1.23456789);
  REQUIRE(reopen(3) == "1.23456789");
  REQUIRE(platform.scale == float(a.s.camera.z));
  a.action("constant-done", platform.text);  // Enter
  REQUIRE(a.graph().find(3)->constant == 1.23456789);
  REQUIRE(reopen(3) == "1.23456789");
  a.action("constant-live", platform.text);
  click({620, 650});  // Leave the field by clicking the Metal canvas.
  REQUIRE(!a.editing);
  REQUIRE(a.graph().find(3)->constant == 1.23456789);
  a.undo();  // 같은 값의 확정은 이력에 없으므로 마지막 실제 변경(1.5)으로 돌아간다
  REQUIRE(a.graph().find(3)->constant == 1.5);
  REQUIRE(reopen(3) == "1.5");
  platform.text = "1.23456789";
  a.action("constant-live", platform.text);
  click(a.screen(constant_slot(*a.graph().find(4)).center()));
  REQUIRE(a.editing == 4 && a.graph().find(3)->constant == 1.23456789);
  platform.text = "−";
  a.action("constant-live", platform.text);
  click({620, 650});
  REQUIRE(!a.editing && a.graph().find(4)->constant == 0);
  a.undo();
  REQUIRE(a.graph().find(3)->constant == 1.5);
  edit(4, "-2");
  REQUIRE(reopen(4) == "−2");  // 음수도 되읽을 수 있는 표기
  a.action("constant-live", "−");
  a.action("constant-cancel");  // `−`만 남기고 Esc: 시작값 복원
  REQUIRE(a.graph().find(4)->constant == -2);
  a.inspect();
  REQUIRE(a.s.passed() && a.s.verdict->passed == 5);
  reopen(4);
  a.action("constant-live", "-7");
  REQUIRE(!a.current_result() && a.graph().find(4)->constant == -7);
  a.action("constant-live", "-7e");
  REQUIRE(a.invalid_constant && !a.preview && !a.current_result() && a.graph().find(4)->constant == -2);
  a.action("constant-live", "-2");
  REQUIRE(!a.invalid_constant && a.current_result());
  a.action("constant-cancel");
  REQUIRE(a.s.passed());
  for (NodeId id : {NodeId(3), NodeId(4)}) {  // 두 상수형: 열고 그대로 Enter해도 통과 유지
    a.action("constant-done", reopen(id));
    REQUIRE(a.s.passed());
  }
  a.undo();  // 검사 뒤 의미 있는 변경이 없었으므로 undo는 -2 편집 이전으로
  REQUIRE(a.graph().find(4)->constant == 0);
  a.undo(true);
  REQUIRE(a.graph().find(4)->constant == -2 && a.s.passed());
  edit(4, "-");
  REQUIRE(a.s.passed() && a.notice.find("previous value") != std::string::npos);
  edit(4, "-1");
  REQUIRE(!a.s.passed());
  a.undo();
  REQUIRE(a.s.passed());
  a.action("check");
  REQUIRE(a.page == Page::Name);
  a.action("save", "뉴런");
  // 기본 저장은 접지 않고 작업대 원본을 유지한다 (명세 §7)
  REQUIRE(a.s.drawer && a.s.folded.empty() && a.s.library.size() == 1 &&
          a.s.library.back().name == "뉴런" && a.s.passed());
  a.action("restart");
  a.action("confirm-restart");
  REQUIRE(a.graph().nodes.size() == 2);
  a.arm(0, true);
  a.place({680, 430});
  REQUIRE(a.graph().find(3)->circuit);
  wire(1, 3);
  wire(3, 2);
  a.inspect();
  REQUIRE(a.s.passed() && a.s.verdict->edges == 4 && a.graph().edges.size() == 2);
  a.action("edit-0");
      a.action("save-circuit");
  a.action("save", "다른 이름");
  REQUIRE(a.graph().find(3)->name == "뉴런");
  a.action("forget-0");
  a.action("delete");
  REQUIRE(a.s.library.empty() && a.s.passed());
  auto e = a.graph().edges[0];
  drag(point(3, Side::In), point(2, Side::In));
  REQUIRE(a.graph().edges[0] == e);
  drag(point(3, Side::In), {450, 650});
  REQUIRE(a.graph().edges[0] == e);
  auto mid = a.screen(path(a.graph(), e).mid);
  a.down(mid);
  a.up(mid);
  REQUIRE(a.edge_id == e.id && a.graph().edges[0].bends.empty());
  a.down(mid, 2);
  a.up(mid);
  REQUIRE(a.bend == 0 && a.s.passed());
  auto current = a.graph();
  auto pos = a.screen({float(current.edges[0].bends[0].x), float(current.edges[0].bends[0].y)});
  a.down(pos);
  a.move({pos.x + 45, pos.y - 20});
  a.key(SDLK_ESCAPE, SDL_KMOD_NONE);
  REQUIRE(a.graph() == current);
  a.remove();
  REQUIRE(a.graph().edges[0].bends.empty());
  a.undo();
  REQUIRE(a.graph() == current);
  a.action("check");
  a.action("save", "중첩");   // 기본 저장(접기 없음): 작업대 원본 유지, 보관함에 추가
  REQUIRE(a.s.folded.empty() && a.graph() == current && a.s.library.back().name == "중첩");
  char tmp[] = "/tmp/nnc-editor-test.XXXXXX";
  a.directory = mkdtemp(tmp);
  a.save();
  a.s.settings.sound = true;
  a.save(true);
  Session restored;
  std::string error;
  REQUIRE(read_session(a.directory, restored, false, error));
  REQUIRE(read_session(a.directory, restored, true, error));
  REQUIRE(restored.settings.sound && restored.passed());
  REQUIRE(same_circuit(restored.history.now(), a.graph()) &&
          restored.history.now().edges[0].bends == a.graph().edges[0].bends);
  REQUIRE(restored.library.size() == 1 && restored.library.back().name == "중첩");
  std::filesystem::remove_all(a.directory);

  // Stage B 재고 transaction: 부족해도 집을 수 있고, 부족 이유 표시, 놓기는 거부(부분 배치/차감 없음)
  Editor b;
  b.platform = &platform;
  b.s.start(sort2(), b.w, b.h - kHeaderHeight);  // 한도: 빼기 2 · 더하기 1 · ReLU 2
  auto before = b.graph();
  for (int k = 0; k < 2; ++k) {  // ReLU 2개를 한도까지 배치
    b.arm(2, false);
    REQUIRE(b.armed && b.place_shortfall().empty());
    b.place({float(400 + k * 120), 300});
  }
  REQUIRE(part_counts(b.graph())[Kind::Relu] == 2);
  b.arm(2, false);  // 세 번째 ReLU: 집히되 부족
  REQUIRE(b.armed);
  REQUIRE(b.place_shortfall() == "ReLU · 1 over limit");
  auto snapshot = b.graph();
  b.place({600, 300});  // 부족한 drop: 거부, 여전히 집은 상태, 그래프 불변
  REQUIRE(b.graph() == snapshot && b.armed);
  b.cancel();
  REQUIRE(!b.armed && b.graph() == snapshot);
  // 정상 배치 → undo → redo 환원
  b.arm(0, false);  // 빼기 1개 (한도 2)
  REQUIRE(b.armed && b.place_shortfall().empty());
  b.place({300, 500});
  REQUIRE(part_counts(b.graph())[Kind::Sub] == 1);
  b.undo();
  REQUIRE(part_counts(b.graph())[Kind::Sub] == 0);
  b.undo(true);  // redo
  REQUIRE(part_counts(b.graph())[Kind::Sub] == 1);

  // Stage B 다중 선택: Shift 토글 · 그룹 이동 1 undo · 그룹 삭제 1 undo
  Editor c;
  c.platform = &platform;
  c.s.start(sort2(), c.w, c.h - kHeaderHeight);
  auto body = [&](NodeId id) { return c.screen(anchor(*c.graph().find(id))); };
  c.arm(0, false);
  c.place({300, 300});
  NodeId n1 = c.node_id;
  c.arm(2, false);
  c.place({500, 300});
  NodeId n2 = c.node_id;
  c.reset_selection();
  c.down(body(n1));            // 단일 선택
  c.up(body(n1));
  REQUIRE(c.selection.size() == 1 && c.selection.count(n1));
  c.down(body(n2), 1, SDL_KMOD_SHIFT);  // Shift 추가
  c.up(body(n2));
  REQUIRE(c.selection.size() == 2 && c.selection.count(n2));
  c.down(body(n2), 1, SDL_KMOD_SHIFT);  // Shift 제거
  c.up(body(n2));
  REQUIRE(c.selection.size() == 1 && !c.selection.count(n2));
  // ⌘A 모두 선택 후 그룹 이동 = undo 1회
  c.key(SDLK_A, SDL_KMOD_GUI);
  REQUIRE(c.selection.size() == 2);
  double x1 = c.graph().find(n1)->x, x2 = c.graph().find(n2)->x;
  c.down(body(n1));           // 선택 묶음 안의 조각을 끌기
  c.move({body(n1).x + 100, body(n1).y});
  c.up({body(n1).x + 100, body(n1).y});
  double mv1 = c.graph().find(n1)->x - x1, mv2 = c.graph().find(n2)->x - x2;
  REQUIRE(mv1 > 0 && mv1 == mv2);  // 강체 그룹: 둘 다 같은 Δ만큼 이동
  c.undo();                   // 한 번의 undo로 둘 다 복귀
  REQUIRE(c.graph().find(n1)->x == x1 && c.graph().find(n2)->x == x2);
  // 그룹 삭제 = undo 1회
  c.key(SDLK_A, SDL_KMOD_GUI);
  c.remove();
  REQUIRE(part_counts(c.graph())[Kind::Sub] == 0 && part_counts(c.graph())[Kind::Relu] == 0);
  c.undo();
  REQUIRE(part_counts(c.graph())[Kind::Sub] == 1 && part_counts(c.graph())[Kind::Relu] == 1);

  // 수정 1: 사례 점을 마우스로 누른 직후 Space 한 번으로 전체 검사 (focus가 Space를 가로채지 않음)
  Editor sp;
  sp.platform = &platform;
  sp.s.start(sort2(), sp.w, sp.h - kHeaderHeight);
  {  // 오답 정렬 회로를 직접 조립: 4/6·첫 반례 사례 5
    Graph g = sp.s.history.now();
    auto putp = [&](Kind k, double x, double y) {
      auto e = add_node(g, k, x, y);
      g = std::move(e.graph);
      return e.id;
    };
    auto wirep = [&](NodeId from, NodeId to, int i) {
      g = connect(g, {from, Side::Out, 0}, {to, Side::In, i}).graph;
    };
    NodeId A = 0, B = 0, lo = 0, hi = 0;
    for (auto& n : g.nodes) {
      if (n.name == "a") A = n.id;
      else if (n.name == "b") B = n.id;
      else if (n.name == "lo") lo = n.id;
      else if (n.name == "hi") hi = n.id;
    }
    auto sub = putp(Kind::Sub, 300, 300), relu = putp(Kind::Relu, 500, 300),
         add = putp(Kind::Add, 800, 500), small = putp(Kind::Sub, 780, 200),
         rb = putp(Kind::Relu, 480, 600);
    wirep(A, sub, 0); wirep(B, sub, 1); wirep(sub, relu, 0); wirep(relu, add, 1);
    wirep(add, hi, 0); wirep(A, small, 0); wirep(relu, small, 1); wirep(small, lo, 0);
    wirep(B, rb, 0); wirep(rb, add, 0);
    sp.apply(std::move(g));
  }
  sp.setup_controls();
  Box case1{};
  for (auto& ctl : sp.controls)
    if (ctl.id == "case-1")
      case1 = ctl.box;
  REQUIRE(case1.w > 0);
  sp.down({case1.x + case1.w / 2, case1.y + case1.h / 2});  // 마우스로 사례 2 클릭
  sp.up({case1.x + case1.w / 2, case1.y + case1.h / 2});
  REQUIRE(sp.focus == "case-1" && !sp.keyboard_focus && sp.s.sample == 1);
  sp.key(SDLK_SPACE, SDL_KMOD_NONE);  // Space 한 번으로 전체 검사
  REQUIRE(sp.s.checked && sp.s.verdict && sp.s.verdict->passed == 4 && sp.s.sample == 4);
  REQUIRE(sp.focus == "case-4" && !sp.keyboard_focus);
  sp.key(SDLK_RETURN, SDL_KMOD_NONE);
  REQUIRE(sp.s.sample == 4 && sp.cascade);  // 첫 반례와 검사 애니메이션 유지

  // 수정 2: 재고를 모두 쓴 트레이를 마우스로 눌러도(비활성) 부족 이유가 뜨고 집힌다
  Editor sh;
  sh.platform = &platform;
  sh.s.start(sort2(), sh.w, sh.h - kHeaderHeight);
  for (int k = 0; k < 2; ++k) {       // ReLU 한도까지
    sh.arm(2, false);
    sh.place({float(400 + k * 120), 300});
  }
  sh.notice.clear();
  sh.setup_controls();
  Box relu_tray{};
  for (auto& ctl : sh.controls)
    if (ctl.id == "part-2")
      relu_tray = ctl.box;
  REQUIRE(relu_tray.w > 0);
  sh.down({relu_tray.x + relu_tray.w / 2, relu_tray.y + relu_tray.h / 2});  // 비활성 트레이 클릭
  REQUIRE(sh.armed && sh.place_shortfall() == "ReLU · 1 over limit");

  // Stage C 부분 저장: 선택한 두 연산을 추출해 저장. 통과 불필요, 원본 유지.
  Editor pc;
  pc.platform = &platform;
  pc.s.start(sort2(), pc.w, pc.h - kHeaderHeight);
  NodeId A2 = 0, B2 = 0;
  for (auto& n : pc.graph().nodes) {
    if (n.name == "a") A2 = n.id;
    else if (n.name == "b") B2 = n.id;
  }
  pc.arm(0, false); pc.place({300, 300}); NodeId psub = pc.node_id;
  pc.arm(2, false); pc.place({500, 300}); NodeId prelu = pc.node_id;
  {  // a,b → sub → relu (relu 출력은 미연결 종단)
    Graph g = pc.graph();
    g = connect(g, {A2, Side::Out, 0}, {psub, Side::In, 0}).graph;
    g = connect(g, {B2, Side::Out, 0}, {psub, Side::In, 1}).graph;
    g = connect(g, {psub, Side::Out, 0}, {prelu, Side::In, 0}).graph;
    pc.apply(std::move(g));
  }
  REQUIRE(!pc.s.passed());  // 통과하지 않은 상태
  pc.selection = {psub, prelu};
  pc.node_id = psub;
  char tmp2[] = "/tmp/nnc-editor-test2.XXXXXX";
  pc.directory = mkdtemp(tmp2);
  auto board_before = pc.graph();
  pc.action("save-circuit");
  REQUIRE(pc.page == Page::Name);       // 통과 전에도 부분 저장 화면이 열린다
  pc.action("save", "반쪽");
  REQUIRE(pc.s.library.size() == 1 && pc.s.library.back().name == "반쪽");
  REQUIRE(pc.graph() == board_before && pc.s.folded.empty());  // 원본 작업대 유지
  {  // 저장된 정의: 공개 입력 2(a,b) · 공개 출력 1(relu 종단) · 연산 2
    const Graph& def = pc.s.library.back().graph;
    int ins = 0, outs = 0, ops2 = 0;
    for (auto& n : def.nodes) {
      if (n.kind == Kind::Input) ++ins;
      else if (n.kind == Kind::Output) ++outs;
      else ++ops2;
    }
    REQUIRE(ins == 2 && outs == 1 && ops2 == 2);
  }
  // 부분 회로가 디스크 왕복으로 복원된다 (이전 버그: 라이브러리도 퍼즐 입출력으로 검증해 실패)
  {
    std::string werr;
    REQUIRE(write_session(pc.directory, pc.s, false, werr));
    Session back;
    std::string rerr;
    REQUIRE(read_session(pc.directory, back, false, rerr));
    REQUIRE(rerr.empty() && back.library.size() == 1 && back.library.back().name == "반쪽");
    REQUIRE(same_circuit(back.history.now(), pc.graph()));  // 작업대 그래프도 보존
  }
  // 공개 단자 color·shape 메타가 디스크 왕복으로 보존된다
  {
    pc.s.library.back().graph.nodes[0].color = 3;
    pc.s.library.back().graph.nodes[0].shape = 2;
    std::string werr;
    REQUIRE(write_session(pc.directory, pc.s, false, werr));
    Session back;
    std::string rerr;
    REQUIRE(read_session(pc.directory, back, false, rerr));
    REQUIRE(rerr.empty() && back.library.size() == 1);
    REQUIRE(back.library.back().graph.nodes[0].color == 3 &&
            back.library.back().graph.nodes[0].shape == 2);
  }
  std::filesystem::remove_all(pc.directory);

  // 수정 1: 부분 접기 후 undo 한 번으로 접기 직전 회로 복원 (데이터 손실 버그)
  Editor fo;
  fo.platform = &platform;
  fo.s.start(sort2(), fo.w, fo.h - kHeaderHeight);
  NodeId A3 = 0, B3 = 0;
  for (auto& n : fo.graph().nodes) {
    if (n.name == "a") A3 = n.id;
    else if (n.name == "b") B3 = n.id;
  }
  fo.arm(0, false); fo.place({300, 300}); NodeId fsub = fo.node_id;
  fo.arm(2, false); fo.place({500, 300}); NodeId frelu = fo.node_id;
  {  // a,b→sub→relu
    Graph g = fo.graph();
    g = connect(g, {A3, Side::Out, 0}, {fsub, Side::In, 0}).graph;
    g = connect(g, {B3, Side::Out, 0}, {fsub, Side::In, 1}).graph;
    g = connect(g, {fsub, Side::Out, 0}, {frelu, Side::In, 0}).graph;
    fo.apply(std::move(g));
  }
  auto board_pre_fold = fo.graph();
  int edges_pre = fo.graph().edges.size();
  char tmp3[] = "/tmp/nnc-editor-test3.XXXXXX";
  fo.directory = mkdtemp(tmp3);
  fo.selection = {frelu};  // ReLU만 선택
  fo.node_id = frelu;
  fo.action("save-circuit");
  fo.action("fold-toggle");   // 저장 후 접기 켜기
  fo.action("save", "relu-only");
  int chips = 0, ops_left = 0;
  for (auto& n : fo.graph().nodes) {
    if (n.circuit) ++chips;
    else if (n.kind != Kind::Input && n.kind != Kind::Output) ++ops_left;
  }
  REQUIRE(chips == 1 && ops_left == 1);  // 칩 1 + 남은 Sub 1 (선택 밖 부품 보존)
  fo.undo();                             // 한 번의 undo로 접기 직전 복원
  REQUIRE(fo.graph() == board_pre_fold && int(fo.graph().edges.size()) == edges_pre);
  std::filesystem::remove_all(fo.directory);

  Editor cap;
  cap.platform = &platform;
  cap.s.start(sort2(), cap.w, cap.h - kHeaderHeight);
  cap.action("capture");
  REQUIRE(cap.crop && cap.crop->w >= 40 && cap.crop->h >= 40);
  cap.down({10, 500});            // 프레임 밖 클릭 (드래그 없음)
  cap.up({10, 500});
  REQUIRE(cap.crop && cap.crop->w >= 40 && cap.crop->h >= 40);  // 0×0로 줄지 않음
  REQUIRE(cap.crop->x >= 0 && cap.crop->y >= kHeaderHeight &&
          cap.crop->x + cap.crop->w <= cap.w && cap.crop->y + cap.crop->h <= cap.h);  // 창 안
  cap.action("capture-saved");   // 성공 시 캡처 모드 종료
  REQUIRE(!cap.crop);
  // 수정 4: 왼쪽 가장자리 작은 범위에서도 저장·닫기 버튼이 창 안에 있다
  cap.action("capture");
  cap.crop = Box{8, 120, 40, 40};  // 왼쪽 위 최소 범위
  cap.setup_controls();
  int found = 0;
  for (auto& ctl : cap.controls)
    if (ctl.id == "capture-save" || ctl.id == "capture-close") {
      ++found;
      REQUIRE(ctl.box.x >= 0 && ctl.box.x + ctl.box.w <= cap.w);  // 창 안
    }
  REQUIRE(found == 2);

  // 수정 6: 캡처 중 Esc가 카메라를 움직이지 않는다 (범위 드래그가 gesture=Pan을 남겨도)
  Editor ce;
  ce.platform = &platform;
  ce.s.start(sort2(), ce.w, ce.h - kHeaderHeight);
  Camera cam0 = ce.s.camera;
  ce.action("capture");
  ce.down({10, 500});           // 프레임 밖에서 새 범위 드래그 시작 (gesture=Pan)
  ce.move({200, 600});
  ce.key(SDLK_ESCAPE, SDL_KMOD_NONE);  // 드래그 도중 Esc
  REQUIRE(!ce.crop && ce.gesture == Gesture::None);
  ce.key(SDLK_ESCAPE, SDL_KMOD_NONE);  // 두 번째 Esc는 설정을 열 뿐 카메라 불변
  REQUIRE(ce.s.camera.x == cam0.x && ce.s.camera.y == cam0.y && ce.s.camera.z == cam0.z);

  // 수정 5: 저장 쓰기 실패 시 선택·보관함 위치 유지
  Editor sf;
  sf.platform = &platform;
  sf.s.start(sort2(), sf.w, sf.h - kHeaderHeight);
  NodeId A4 = 0, B4 = 0;
  for (auto& n : sf.graph().nodes) { if (n.name == "a") A4 = n.id; else if (n.name == "b") B4 = n.id; }
  sf.arm(0, false); sf.place({300, 300}); NodeId s4sub = sf.node_id;
  sf.arm(2, false); sf.place({500, 300}); NodeId s4relu = sf.node_id;
  {
    Graph g = sf.graph();
    g = connect(g, {A4, Side::Out, 0}, {s4sub, Side::In, 0}).graph;
    g = connect(g, {B4, Side::Out, 0}, {s4sub, Side::In, 1}).graph;
    g = connect(g, {s4sub, Side::Out, 0}, {s4relu, Side::In, 0}).graph;
    sf.apply(std::move(g));
  }
  // 쓰기 실패 유도: directory를 일반 파일로 만들어 create_directories 실패
  char tmp4[] = "/tmp/nnc-editor-test4.XXXXXX";
  int fd = mkstemp(tmp4);
  if (fd >= 0) ::close(fd);
  sf.directory = std::string(tmp4) + "/sub";  // 파일 하위 경로 → 쓰기 실패
  sf.selection = {s4relu};
  sf.node_id = s4relu;
  sf.action("save-circuit");
  sf.action("save", "실패회로");
  REQUIRE(sf.page == Page::Name);                 // 실패로 저장 화면 유지
  REQUIRE(sf.selection.count(s4relu) == 1);       // 선택 복원
  REQUIRE(sf.s.library.empty());                  // 보관함 변화 없음
  sf.action("close");
  auto before_delete = sf.graph();
  sf.remove();
  REQUIRE(!sf.graph().find(s4relu) && sf.notice.starts_with("Can't save"));
  sf.action("undo");
  REQUIRE(sf.graph() == before_delete && sf.notice.starts_with("Can't save"));
  std::filesystem::remove(tmp4);

  {
    Editor selects;
    selects.platform = &platform;
    selects.s.start(neuron(), selects.w, selects.h - kHeaderHeight);
    selects.arm(0, false);
    selects.place({330, 340});
    auto left = selects.node_id;
    selects.arm(1, false);
    selects.place({780, 360});
    auto right = selects.node_id;
    REQUIRE(selects.selection == std::set<NodeId>{right});
    auto clickBody = [&](NodeId id) {
      auto pt = selects.screen(anchor(*selects.graph().find(id)));
      selects.down(pt);
      selects.up(pt);
    };
    clickBody(left);
    auto slot = selects.screen(constant_slot(*selects.graph().find(right)).center());
    selects.down(slot);
    selects.up(slot);
    REQUIRE(selects.editing == right && selects.selection == std::set<NodeId>{right});
    selects.action("constant-cancel");
    selects.action("save-circuit");
    REQUIRE(selects.composer && selects.composer->graph.operation_count() == 1 &&
            part_counts(selects.composer->graph).contains(Kind::AddConst));
    selects.action("close");
    clickBody(left);
    Box box = body_box(*selects.graph().find(right));
    auto start = selects.screen({box.x - 25, box.y - 25}),
         end = selects.screen({box.x + box.w + 25, box.y + box.h + 25});
    selects.down(start, 1, SDL_KMOD_SHIFT);
    selects.move(end);
    REQUIRE(selects.marquee && selects.selection == std::set<NodeId>{left});
    selects.key(SDLK_ESCAPE, SDL_KMOD_NONE);
    selects.up(end);
    REQUIRE(!selects.marquee && selects.selection == std::set<NodeId>{left});
    selects.down(start, 1, SDL_KMOD_SHIFT);
    selects.move(end);
    selects.up(end);
    REQUIRE(selects.selection.size() == 2 && selects.selection.contains(left) &&
            selects.selection.contains(right));
    auto fixed = selects.screen(anchor(*selects.graph().find(io_node(selects.graph(), "x"))));
    selects.down(fixed, 1, SDL_KMOD_SHIFT);
    selects.up(fixed);
    REQUIRE(selects.selection.size() == 2 && !selects.selection.contains(io_node(selects.graph(), "x")));
  }
  // 변경 적용(D): 정의 수정 후 배치본은 그대로, 명시적 적용으로만 갱신 (한 번의 undo)
  Editor rv;
  rv.platform = &platform;
  rv.s.start(sort2(), rv.w, rv.h - kHeaderHeight);
  // 보관함에 간단한 정의(입력 in1 → ReLU → 출력 out1) 수동 등록
  {
    Graph def;
    auto a0 = add_node(def, Kind::Input, 0, 0, "in1"); def = a0.graph;
    auto r0 = add_node(def, Kind::Relu, 100, 0); def = r0.graph;
    auto o0 = add_node(def, Kind::Output, 200, 0, "out1"); def = o0.graph;
    def = connect(def, {a0.id, Side::Out, 0}, {r0.id, Side::In, 0}).graph;
    def = connect(def, {r0.id, Side::Out, 0}, {o0.id, Side::In, 0}).graph;
    Saved entry{"relu1", "2-2", def};
    entry.id = rv.s.next_definition++;
    entry.revision = 1;
    rv.s.library.push_back(entry);
  }
  rv.s.drawer = true;
  rv.arm(0, true);                    // 보관함에서 꺼내
  rv.place({500, 300});               // 작업대에 배치 (definition=id, revision=1)
  NodeId placed = rv.node_id;
  REQUIRE(rv.graph().find(placed)->circuit && rv.graph().find(placed)->revision == 1);
  auto snapshot_before = *rv.graph().find(placed)->circuit;
  // 정의 수정: 같은 단자 이름 유지, 연산만 하나 더(ReLU→ReLU 체인). revision 2로.
  {
    Graph def2 = rv.s.library[0].graph;
    rv.s.library[0].revision = 2;      // 정의 수정(revision 증가)
    rv.s.library[0].graph = def2;      // (여기선 그래프 동일해도 revision만 올려 적용 경로 확인)
  }
  // 적용 전: 배치본 revision·스냅샷 불변 (명시적 적용 전까지 유지)
  REQUIRE(rv.graph().find(placed)->revision == 1);
  rv.reset_selection();
  rv.selection = {placed};
  rv.node_id = placed;
  rv.setup_controls();
  bool offered = false;
  for (auto& c : rv.controls) if (c.id == "apply-revision") offered = true;
  REQUIRE(offered);                    // 새 revision 배치본에만 제안
  rv.w = 1100; rv.s.drawer = true; rv.s.settings.reduced = true; rv.setup_controls();
  auto dockRect = rv.dock_box();
  for (const auto& c : rv.controls)
    if (c.id == "apply-revision" || c.id == "save-circuit") REQUIRE(c.box.x + c.box.w <= dockRect.x);
  rv.s.inspect();
  rv.action("confirm-revision");
  REQUIRE(rv.graph().find(placed)->revision == 1);  // no confirmation outside the comparison
  rv.action("apply-revision");
  REQUIRE(rv.page == Page::Revision && rv.revision_review && rv.revision_review->candidate);
  REQUIRE(rv.graph().find(placed)->revision == 1);
  rv.action("back");
  REQUIRE(rv.page == Page::None && !rv.revision_review && rv.graph().find(placed)->revision == 1);
  rv.action("apply-revision");
  rv.s.library[0].revision = 3;
  rv.s.library[0].name = "새 이름";
  rv.action("confirm-revision");
  REQUIRE(rv.page == Page::Revision && rv.revision_review->definitions.at(rv.s.library[0].id).revision == 3);
  REQUIRE(rv.graph().find(placed)->revision == 1);  // changed after opening: refreshed, not applied
  rv.action("confirm-revision");
  REQUIRE(rv.graph().find(placed)->name == "새 이름" && rv.s.current());  // renaming alone preserves the check
  REQUIRE(rv.graph().find(placed)->revision == 3);  // 적용됨
  rv.undo();
  REQUIRE(rv.graph().find(placed)->revision == 1);  // 한 번의 undo로 복원

  // 예산 초과 수정본은 거부(board·revision 불변). 선 한도(sort2 max_edges=10)를 넘기는 정의로 revision 3.
  {
    Graph big;
    auto gin = add_node(big, Kind::Input, 0, 0, "in1"); big = gin.graph;
    NodeId prev = gin.id;
    for (int i = 0; i < 12; ++i) {  // 긴 ReLU 사슬 → 펼친 선 비용이 한도 초과
      auto r = add_node(big, Kind::Relu, 100.0 + i * 40, 0); big = r.graph;
      big = connect(big, {prev, Side::Out, 0}, {r.id, Side::In, 0}).graph;
      prev = r.id;
    }
    auto gout = add_node(big, Kind::Output, 600, 0, "out1"); big = gout.graph;
    big = connect(big, {prev, Side::Out, 0}, {gout.id, Side::In, 0}).graph;
    rv.s.library[0].graph = big;
    rv.s.library[0].revision = 3;
  }
  auto board_before_big = rv.graph();
  rv.reset_selection();
  rv.selection = {placed};
  rv.node_id = placed;
  rv.action("apply-revision");
  REQUIRE(rv.revision_review && rv.revision_review->candidate && !rv.revision_review->error.empty());
  rv.action("confirm-revision");
  REQUIRE(rv.graph() == board_before_big);                // 전체 거부: 작업대 불변
  REQUIRE(rv.graph().find(placed)->revision == 1);         // revision도 그대로

  rv.action("back");
  // Puzzle part limits omit forbidden kinds. Adding one cannot be approved even with spare wire budget.
  rv.s.library.front().graph = snapshot_before;
  for (auto& n : rv.s.library.front().graph.nodes)
    if (n.kind == Kind::Relu) n.kind = Kind::MulConst;
  rv.action("apply-revision");
  REQUIRE(rv.revision_review && rv.revision_review->error.find("1 over") != std::string::npos);
  rv.action("confirm-revision");
  REQUIRE(rv.graph() == board_before_big);
  rv.action("back");
  rv.s.library.front().graph = snapshot_before;
  rv.action("apply-revision");
  rv.s.library.clear();  // source disappears between preview and confirmation
  rv.action("confirm-revision");
  REQUIRE(rv.page == Page::None && rv.graph() == board_before_big);

  for (bool reverse : {false, true}) {
    Editor e;
    e.workspace_writable = false;
    e.w = 1100;
    e.h = 720;
    e.s.start(neuron(), e.w, e.h - kHeaderHeight);
    auto mul = add_node(e.graph(), Kind::MulConst, 200, 200);
    auto bias = add_node(mul.graph, Kind::AddConst, 370, 200);
    e.s.history = History(bias.graph);
    auto p = e.screen(port(*e.graph().find(mul.id), Side::Out));
    auto q = e.screen(port(*e.graph().find(bias.id), Side::In));
    if (reverse) std::swap(p, q);
    REQUIRE(std::abs(p.x - q.x) > 3 && std::abs(p.x - q.x) < 5);
    e.down(p);
    e.up({p.x + 1, p.y});
    REQUIRE(e.draft && e.graph().edges.empty());
    e.cancel();
    e.down(p);
    e.move(q);
    e.up(q);
    REQUIRE(!e.draft && e.graph().edges.size() == 1);
    REQUIRE(e.graph().edges[0].from.node == mul.id && e.graph().edges[0].to.node == bias.id);
    REQUIRE(e.s.history.undo() && e.graph().edges.empty());
  }
  {
    Editor e;
    e.workspace_writable = false;
    e.w = 1100;
    e.h = 720;
    e.s.start(neuron(), e.w, e.h - kHeaderHeight);
    REQUIRE(e.comparison_case() < 0);
    e.setup_controls();
    Box last{};
    for (const auto& c : e.controls) {
      if (!c.id.starts_with("case-")) continue;
      if (last.w) REQUIRE(last.x + last.w == c.box.x);
      last = c.box;
    }
    REQUIRE(last.w > 0);
    for (int i = 0; i < 3; ++i) {
      e.key(SDLK_1 + i, SDL_KMOD_NONE);
      e.key(SDLK_RETURN, SDL_KMOD_NONE);
      const auto& part = *e.graph().find(e.node_id);
      for (const auto& n : e.graph().nodes)
        if (n.id != part.id) REQUIRE(!e.node_bounds(n).overlaps(e.node_bounds(part)));
    }
    REQUIRE(e.graph().operation_count() == 3);
    e.draft = Draft{PortRef{io_node(e.graph(), "x"), Side::Out, 0}};
    REQUIRE(e.finish_wire({3, Side::In, 0}));
    for (int i = 0; i < int(e.s.puzzle.cases.size()); ++i) {
      e.s.sample = i;
      auto x = [&](int sample) { return e.s.puzzle.cases.at(sample).inputs.at("x"); };
      REQUIRE(x(e.comparison_case()) == (x(i) == 2 ? 3 : 2));
    }
  }

  // Port hit areas remain 28 screen points across zoom levels.
  Editor hit;
  hit.s.start(sort2(),hit.w,hit.h-kHeaderHeight);
  hit.arm(2,false); hit.place({580,400});
  NodeId hit_gate=hit.node_id;
  for (double zoom : {.55,1.,1.8}) {
    hit.s.camera={0,0,zoom};
    Pt out=hit.screen(port(*hit.graph().find(hit_gate),Side::Out));
    hit.down({out.x+13,out.y}); REQUIRE(hit.draft && hit.draft->fixed.node==hit_gate);
    hit.cancel();
    hit.down({out.x+15,out.y}); REQUIRE(!hit.draft);
    hit.cancel();
  }
  Editor edge;
  edge.platform = &platform;
  edge.workspace_writable = edge.prefs_writable = false;
  edge.w = 1100;
  edge.h = 720;
  edge.s.start(neuron(), edge.w, edge.h - kHeaderHeight);
  edge.s.drawer = edge.s.settings.reduced = true;
  auto number_gate = add_node(edge.graph(), Kind::MulConst, 300, 160);
  number_gate.graph.nodes.back().constant = -1.234567891234567;
  edge.s.history = History(number_gate.graph);
  auto& gate = *edge.graph().find(number_gate.id);
  auto slot_center = constant_slot(gate).center();
  for (double zoom : {.55, 1., 1.8}) {
    for (Pt near : {Pt{20, 100}, Pt{1090, 670}, Pt{500, 600}}) {
      edge.s.camera = {near.x - slot_center.x * zoom, near.y - kHeaderHeight - slot_center.y * zoom, zoom};
      edge.edit_constant(gate);
      auto b = platform.field_bounds;
      REQUIRE(b.x >= 9 && b.x + b.w < edge.w && b.y >= kHeaderHeight + 10 && b.y + b.h < edge.h);
      REQUIRE(b.y + b.h < edge.dock_box().y || b.x + b.w < edge.dock_box().x || b.x > edge.dock_box().x + edge.dock_box().w);
      REQUIRE(std::abs(b.center().x - edge.screen(slot_center).x) < .01 && std::abs(b.center().y - edge.screen(slot_center).y) < .01);
      edge.action("constant-cancel");
    }
  }
  REQUIRE(!edge.s.history.can_undo());
  SDL_Quit();
  std::puts("editor_test: PASS");
}
