#include "editor.hpp"
#include <algorithm>

namespace nnc {
namespace {
constexpr Color accent{.04, .39, .33};
const Node* find_kind(const Graph& g, Kind kind) {
  for (const auto& n : g.nodes)
    if (n.kind == kind) return &n;
  return nullptr;
}
const Node* source(const Graph& g, const Node* n, int slot) {
  const auto* edge = n ? g.edge_into({n->id, Side::In, slot}) : nullptr;
  return edge ? g.find(edge->from.node) : nullptr;
}
// The player tried a direct wire, then added a subtraction without moving that wire.
const Node* bypassed_output(const Editor& e, const Node* sub) {
  const auto& id = e.s.puzzle.id;
  if (!sub || (id != "1-2" && id != "3-1")) return nullptr;
  auto out = find_kind(e.graph(), Kind::Output);
  auto last = source(e.graph(), out, 0);
  return last && last->kind == (id == "1-2" ? Kind::Input : Kind::Circuit) ? out : nullptr;
}
// The max circuit may use the opposite input order. Offer a numeric hint only when its structure matches.
struct Increase {
  const Node *start, *base, *amount;
};
std::optional<Increase> increase(const Graph& g) {
  auto plus = source(g, g.find(io_node(g, "hi")), 0);
  if (!plus || plus->kind != Kind::Add) return {};
  auto amount = source(g, plus, 0), base = source(g, plus, 1);
  if (!amount || !base) return {};
  if (base->kind == Kind::Relu) std::swap(amount, base);
  if (amount->kind != Kind::Relu || base->kind != Kind::Input) return {};
  auto sub = source(g, amount, 0);
  if (!sub || sub->kind != Kind::Sub || source(g, sub, 1) != base) return {};
  auto a = source(g, sub, 0);
  if (!a || a == base || a->kind != Kind::Input) return {};
  return Increase{a, base, amount};
}
const Node* unused_difference(const Graph& g, const Trace& tr) {
  for (const auto& n : g.nodes)
    if (n.kind == Kind::Sub && tr.node.contains(n.id) &&
        std::none_of(g.edges.begin(), g.edges.end(), [&](const Edge& edge) { return edge.from.node == n.id; }))
      return &n;
  return nullptr;
}
std::string goal(const std::string& id) {
  if (id == "1-1") return "왼쪽 수를 그대로 보내세요.";
  if (id == "1-2") return "위의 수에서 아래 수를 빼세요.";
  if (id == "2-1") return "둘 중 큰 수를 보내세요.";
  if (id == "2-2") return "작은 수는 위로, 큰 수는 아래로 보내세요.";
  if (id == "3-1") return "두 수가 다르면 1, 같으면 0을 보내세요.";
  if (id == "1-3") return "y = ReLU(1.5x − 2)를 만드세요.";
  return "세 수를 작은 수부터 차례로 보내세요.";
}

std::string prompt(const Editor& e, const Trace& tr, Draw& d, std::string& calculation) {
  const auto& s = e.s;
  const auto& g = e.graph();
  const auto& id = s.puzzle.id;
  const auto& cs = s.puzzle.cases[s.sample];
  auto sub = find_kind(g, Kind::Sub), relu = find_kind(g, Kind::Relu);
  auto plus = find_kind(g, Kind::Add), chip = find_kind(g, Kind::Circuit);
  auto value = [&](const Node* n) { return n && tr.node.contains(n->id) ? number(tr.node.at(n->id)) : "—"; };
  const bool keys = e.keyboard_focus && e.focus == "board";
  if (e.armed && (id == "1-2" || id == "3-1"))
    return e.keyboard_focus ? "방향키로 옮기고 Enter로 놓으세요." : "가운데 빈 곳에 놓으세요.";
  if (e.draft && e.snap_target && e.swap_partner(*e.snap_target))
    return e.keyboard_focus ? "Enter로 맞바꾸거나 Esc로 취소하세요."
                            : "두 선의 자리가 바뀝니다. Esc로 취소할 수 있어요.";
  if (s.verdict && e.current_result() && s.verdict->pass) {
    if (id == "1-1")
      return s.sample == 1 ? "0도 도착한 값이에요. 연결 전에는 —가 보였죠."
                           : "모두 통과했어요. 0도 보내 볼 수 있어요.";
    if (id == "1-2")
      return s.sample == 2 ? "두 수가 같으면 차이는 0이에요." : "두 수의 순서를 바꾸면 차이의 부호가 바뀌어요.";
    if (id == "2-1") return "음수만 0으로 바꾼 조각이 ReLU예요.";
    if (id == "2-2")
      return e.saved_sorter(true) ? "보관한 정렬기를 다음 문제에서 꺼내 보세요."
                                  : "오른쪽 아래 저장 아이콘을 눌러 정렬기에 이름을 붙이세요.";
    if (id == "3-1")
      return e.showing_hint ? "XOR은 왼쪽이 0 + 0, 오른쪽이 1 + 1이라 두 합이 달라요."
                            : "큰 값에서 작은 값을 빼서 XOR을 만들었어요.";
    return "모든 사례를 통과했습니다.";
  }
  if (e.showing_hint) {
    if (id == "1-1") {
      if (!g.edges.empty()) return "모든 수가 도착하는지 Space로 검사하세요.";
      return "원에서 네모까지 끌거나 W를 누르고 Enter를 두 번 누르세요.";
    }
    if (id == "1-2") return "빼기 조각은 위쪽 네모의 수에서 아래쪽 네모의 수를 뺍니다.";
    if (id == "2-1") return "꺾인 조각은 음수만 0으로 바꿔요. 아래 수가 더 크면 얼마를 더할까요?";
    if (id == "2-2") {
      if (auto path = increase(g))
        return path->base->name + "에 더한 만큼을 " + path->start->name + "에서 빼면 어떻게 될까요?";
      return "큰 수를 만들 때 더한 양을 어디에 다시 쓸 수 있을까요?";
    }
    if (id == "3-1") {
      if (!chip || !tr.ports.contains({chip->id, 1})) return "정렬기에 왼쪽의 두 수를 각각 연결하세요.";
      return "두 값이 다를 때 1이 되려면 어느 값에서 어느 값을 빼야 할까요?";
    }
    if (id == "1-3") return "상수 창을 눌러 값을 바꿀 수 있어요.";
    return "먼저 두 수를 정렬하고 큰 쪽을 남은 수와 비교하세요.";
  }
  if (bypassed_output(e, sub)) {
    if (source(g, sub, 0) && source(g, sub, 1)) return "오른쪽 네모의 선을 선택해 Delete로 지우세요.";
    if (e.draft && e.draft->replace) return "빼기 조각의 빈 네모에 이으세요.";
    return keys ? "오른쪽 입력에서 Enter로 선을 빼기로 옮기세요."
                : "오른쪽 네모의 선을 빼기의 빈 네모로 옮겨 보세요.";
  }
  if (s.verdict && e.current_result()) {
    const auto& result = s.verdict->cases[s.sample];
    auto out = find_kind(g, Kind::Output);
    auto last = source(g, out, 0);
    if (id == "3-1" && chip && last == chip && !result.waiting &&
        g.edge_into({out->id, Side::In, 0})->from.index == 1) {
      if (s.sample == 3) return "큰 값은 1이에요. (0, 1)에서 작은 값은 어떨까요?";
      if (s.sample == 1) return "큰 값은 1 그대로예요. 두 값을 함께 써 보세요.";
    }
    if (result.pass) return "이 사례는 맞아요. 다른 사례의 결과도 살펴보세요.";
    if (!result.waiting) {
      if (id == "1-2" && sub && last == sub) {
        if (source(g, sub, 0) == source(g, sub, 1))
          return "두 칸에 같은 수가 들어갔어요. 선 하나를 선택하고 Delete로 지우세요.";
        calculation = value(source(g, sub, 0)) + " − " + value(source(g, sub, 1)) + " = " + value(sub);
        return keys ? "빼기 입력에서 Enter를 두 번 누르세요." : "위 네모를 아래 네모로 끌어 보세요.";
      }
      if (id == "1-2" && last && last->kind == Kind::Input)
        return "한 수만 도착했어요. 빼기를 놓고 이 선을 옮겨 보세요.";
      if (id == "2-1" && plus && last == plus && sub && source(g, plus, 0) == sub) {
        auto edge = g.edge_into({plus->id, Side::In, 0});
        calculation = value(source(g, plus, 1)) + " + (" + value(sub) + ") = " + value(plus) + "   목표 " +
                      number(cs.target.at("hi"));
        return edge->id == e.plugged && s.history.can_undo() ? "⌘Z로 선 되돌리기" : "선 선택 후 Delete";
      }
      if (id == "2-2" && result.outputs.at("hi").pass && last && last->kind == Kind::Input)
        return "작은 수만 틀렸어요. 위쪽 선을 선택해 Delete로 지우고 다시 만드세요.";
      if (id == "3-1" && sub && chip && last == sub && source(g, sub, 0) == chip && source(g, sub, 1) == chip &&
          g.edge_into({sub->id, Side::In, 0})->from.index == 0 &&
          g.edge_into({sub->id, Side::In, 1})->from.index == 1)
        return keys ? "빼기의 입력에서 Enter를 두 번 눌러 순서를 바꾸세요."
                    : "목표는 1이에요. 빼기의 위 네모를 아래로 끌어 보세요.";
      return "현재 값과 목표를 비교하세요. 출력을 누르면 계산을 볼 수 있어요.";
    }
  }
  bool ready = std::all_of(s.puzzle.output_names.begin(), s.puzzle.output_names.end(),
                           [&](const auto& name) { return tr.output.at(name).has_value(); });
  if (ready) return "오른쪽 아래 검사 버튼이나 Space로 모든 입력을 확인하세요.";
  if (id == "1-1") {
    if (keys) {
      if (e.draft) return "Enter로 오른쪽 네모에 연결하세요.";
      return e.board_pin() && e.board_pin()->side == Side::Out ? "Enter로 작은 원에서 선을 시작하세요."
                                                               : "W로 왼쪽 작은 원을 선택하세요.";
    }
    return e.draft ? "오른쪽 네모에 놓으세요." : "숫자 옆 작은 원에서 오른쪽 네모까지 끌어 보세요.";
  }
  if (id == "1-2") {
    if (!sub)
      return e.keyboard_focus ? "1을 눌러 아래의 빼기 조각을 집으세요."
                              : "아래의 빼기 조각을 가운데로 끌어 놓으세요.";
    if (!source(g, sub, 0) && !source(g, sub, 1)) return "a에서 빼기 조각의 위쪽 네모까지 이으세요.";
    if (!source(g, sub, 0) || !source(g, sub, 1)) return "나머지 수도 빼기 조각의 빈 네모에 이으세요.";
    return "빼기 조각의 작은 원에서 오른쪽 출력까지 이으세요.";
  }
  if (id == "2-1") {
    if (!plus || !relu || !sub || !tr.node.contains(relu->id)) return "비어 있는 네모에 필요한 선을 이으세요.";
    if (e.node_id == relu->id)
      return value(source(g, relu, 0)) + " → " + value(relu) + "    이 조각은 음수만 0으로 바꿉니다.";
    return s.sample == 0 ? "입력을 (1, 3)으로 바꿔 두 조각에서 나오는 값을 비교해 보세요."
                         : "더하기의 빈 네모에 어떤 값을 보내면 될까요?";
  }
  if (id == "2-2") {
    if (!g.operation_count()) return "먼저 빼기로 두 수의 차이를 만들어 보세요.";
    if (increase(g) && !source(g, g.find(io_node(g, "lo")), 0)) {
      if (unused_difference(g, tr)) return "새로 만든 차이를 위쪽 출력에 보내 보세요.";
      if (g.operation_count() == 3 && !e.draft)
        return "큰 수는 완성됐어요. 같은 작은 원에서 선을 더 뽑을 수 있어요.";
    }
    return "이미 선이 나온 작은 원에서 새 선을 시작할 수 있어요.";
  }
  if (s.puzzle.sorters) {
    if (!chip) {
      auto index = e.saved_sorter();
      if (!index) return "두 수 정렬로 돌아가 전체 회로를 보관하세요.";
      auto name = d.fitted_text(s.library[*index].name, Font::Body, 188);
      return (e.keyboard_focus ? "1을 눌러 ‘" : "아래의 ‘") + name + "’ 조각을 꺼내세요.";
    }
    if (id == "3-1") {
      if (!tr.ports.contains({chip->id, 1})) return "두 수를 정렬기의 왼쪽 단자에 하나씩 이으세요.";
      if (unused_difference(g, tr)) return "빼기 조각에서 나온 값을 오른쪽 출력으로 보내세요.";
      if (sub) return "정렬기의 두 값을 어떤 순서로 빼면 될까요?";
      if (s.sample == 3) return "두 값이 같아요. 두 값을 써서 0을 만들어 보세요.";
      return "(1, 1)에서도 두 출력의 값이 다를까요?";
    }
    return "같은 정렬기를 여러 번 놓을 수 있어요.";
  }
  return "조각의 상수 창을 눌러 값을 바꿔 보세요.";
}
}  // namespace

int Editor::comparison_case() const {
  const auto& g = graph();
  const auto& id = s.puzzle.id;
  if (id == "1-1") {
    if (g.edges.empty()) return -1;
  } else if (id == "2-2") {
    if (s.passed() || !increase(g)) return -1;
  } else if (id == "1-2" || id == "3-1") {
    auto* n = find_kind(g, id == "1-2" ? Kind::Sub : Kind::Circuit);
    if (!source(g, n, 0) || !source(g, n, 1)) return -1;
    if (id == "3-1" && s.passed() && showing_hint) return -1;
  } else if (id != "2-1")
    return -1;
  const int a = id == "3-1" ? 1 : 0, b = id == "3-1" ? 3 : 1;
  if (b >= int(s.puzzle.cases.size())) return -1;
  return s.sample == a ? b : a;
}
void Editor::tutorial_controls() {
  const auto& id = s.puzzle.id;
  controls.push_back({{16, 12, 148, 32}, "guide-title", s.guide ? "안내 접기" : "안내 보기"});
  float x = w - 174.f;
  if (!s.guide) {
    controls.push_back({{x - 102, 25, 102, 38}, "guide-open", "안내 보기"});
    return;
  }
  // Pack from the right, then keep Tab traversal in the same order as the printed controls.
  const auto actions = controls.size();
  controls.push_back({{x - 36, 25, 36, 38}, "guide-close", "안내 접기"});
  x -= 42;
  if (!s.passed() || id == "3-1") {
    const float width = s.passed() ? 106 : 78;
    controls.push_back({{x - width, 25, width, 38},
                        "guide-hint",
                        showing_hint ? "닫기"
                        : s.passed() ? "선형식은?"
                                     : "힌트"});
    x -= width + 8;
  }
  if (int i = comparison_case(); i >= 0) {
    const auto& input = s.puzzle.cases[i].inputs;
    const auto& pins = s.puzzle.input_names;
    std::string text = number(input.at(pins.front()));
    if (pins.size() == 2) text = "(" + text + ", " + number(input.at(pins.back())) + ")";
    const float width = pins.size() == 1 ? 90 : 112;
    controls.push_back({{x - width, 25, width, 38}, "guide-compare", text + " 보기"});
  }
  std::reverse(controls.begin() + actions, controls.end());
}

void Editor::draw_tutorial(Draw& d, const Trace& tr, Box keyboard_hint) {
  const auto& g = graph();
  const auto& id = s.puzzle.id;
  constexpr float left = 198;
  float right = w - 174.f;
  for (const auto& c : controls)
    if (c.id.starts_with("guide-") && c.id != "guide-title") right = std::min(right, c.box.x - 16);
  auto line = [&](const std::string& text, float y, Color ink, Font font, const std::string& formula = "") {
    if (text.find("−") != std::string::npos) font = Font::Mono;
    float math = d.text_width(formula, Font::Mono);
    float offset = formula.empty() ? 0.f : math + 14;
    float width = d.text_width(text, font);
    float scale = std::min(1.f, (right - left) / std::max(1.f, offset + width));
    if (!formula.empty()) d.centered(formula, {left + math * scale / 2, y}, Font::Mono, kInk, scale);
    d.centered(text, {left + (offset + width / 2) * scale, y}, font, ink, scale);
  };
  const bool finished = id == "3-1" && s.passed() && s.tutorial_complete();
  const auto heading = finished ? "튜토리얼 완료" : goal(id);
  if (!s.guide) {
    line(heading, 44, kInk, Font::Goal);
    return;
  }
  const bool proof = showing_hint && id == "3-1" && s.passed();
  line(proof ? "f(x,y) = ax + by + c 이면 f(0,0) + f(1,1) = f(0,1) + f(1,0)" : heading, 28, kInk, Font::Goal);
  std::string calculation;
  auto help = prompt(*this, tr, d, calculation);
  line(help, 60, s.passed() || showing_hint ? accent : Color{.33, .35, .33}, Font::Body, calculation);
  if ((s.passed() && id != "2-1" && id != "3-1") || armed || paste || s.drawer || !s.folded.empty()) return;
  if (draft && draft->replace) return;
  auto mark = [&](const Node& n, Side side, int index = 0) {
    auto at = screen(port(n, side, index));
    if (at.y < 109 || at.y > h - 18 || dock_box().has(at)) return;
    const float r = std::max(13.f, float(pin_radius(n) * s.camera.z + 7));
    if (side == Side::Out) d.ring(at.x, at.y, r, 1.8f, accent);
    else
      draw_input_focus(d, at, r, 1.8f, accent);
  };
  if (id == "1-1" && g.edges.empty()) {
    for (const auto& n : g.nodes) {
      if (!draft && n.kind == Kind::Input) mark(n, Side::Out);
      if (n.kind == Kind::Output && !snap_target) mark(n, Side::In);
    }
    return;
  }
  if (id != "1-2" && id != "2-1" && id != "2-2" && id != "3-1") return;
  if (!draft) {
    if (auto out = bypassed_output(*this, find_kind(g, Kind::Sub))) mark(*out, Side::In);
  }
  auto label = [&](Pt pt, const std::string& text, Font font, NodeId beside = 0) {
    float width = d.text_width(text, font) + 14;
    Box box{pt.x - width / 2, pt.y - 13, width, 26};
    if (box.overlaps(keyboard_hint)) box.y = keyboard_hint.y + (pt.y < keyboard_hint.center().y ? -30 : 30);
    if (box.y < 91 || box.x < 0 || box.x + width > w || box.y + box.h > h || box.overlaps(dock_box())) return;
    for (const auto& c : controls)
      if (c.box.overlaps(box)) return;
    for (const auto& n : g.nodes)
      if (n.id != beside && box.overlaps(node_bounds(n))) return;
    d.round_rect(box.x, box.y, width, box.h, 6, kPaper);
    d.centered(text, box.center(), font, accent);
  };
  if (id == "2-2") {
    auto lo = g.find(io_node(g, "lo"));
    if (lo && !source(g, lo, 0) && tr.output.at("hi")) {
      if (!snap_target) mark(*lo, Side::In);
      if (auto result = unused_difference(g, tr); result && !draft) mark(*result, Side::Out);
    }
    if (showing_hint) {
      if (auto path = increase(g)) {
        const auto& values = tr.node;
        auto p = screen(port(*path->amount, Side::Out));
        auto hi = node_bounds(*g.find(io_node(g, "hi")));
        auto element = [&](const Node* n) { return number(values.at(n->id)); };
        label({p.x, p.y - 36}, element(path->amount), Font::Constant, path->amount->id);
        mark(*path->amount, Side::Out);
        const auto formula =
            element(path->base) + " + " + element(path->amount) + " = " + number(*tr.output.at("hi"));
        label({std::min(hi.center().x, w - 104.f), hi.y - 24}, formula, Font::Mono);
      }
    }
    return;
  }
  for (const Node& n : g.nodes) {
    auto b = node_bounds(n);
    if (id == "1-2" && n.kind == Kind::Sub) {
      label({screen(anchor(n)).x, b.y - 22}, "위 − 아래", Font::Mono);
      if (snap_target || tr.output.at("d")) continue;
      if (!source(g, &n, 0)) mark(n, Side::In);
      else if (!source(g, &n, 1))
        mark(n, Side::In, 1);
      else {
        if (!draft) mark(n, Side::Out);
        mark(*g.find(io_node(g, "d")), Side::In);
      }
    } else if (id == "2-1") {
      if ((n.kind == Kind::Sub || n.kind == Kind::Relu) && tr.node.contains(n.id)) {
        auto p = screen(port(n, Side::Out));
        label({p.x, p.y - 36}, number(tr.node.at(n.id)), Font::Constant, n.id);
      }
      if (n.kind == Kind::Add && !source(g, &n, 0)) {
        auto base = source(g, &n, 1);
        if (!base || !tr.node.contains(base->id)) continue;
        mark(n, Side::In);
        label({screen(anchor(n)).x, b.y - 24},
              number(tr.node.at(base->id)) + " + □ = " + number(s.puzzle.cases[s.sample].target.at("hi")),
              Font::Mono);
      }
    } else if (id == "3-1" && n.circuit) {
      int i = 0;
      for (const auto& pin : n.circuit->nodes) {
        if (pin.kind != Kind::Output) continue;
        auto p = screen(port(n, Side::Out, i));
        auto it = tr.ports.find({n.id, i});
        if (it != tr.ports.end()) {
          auto title = pin.label ? pin.port_label() : i ? "큰 값" : "작은 값";
          label({p.x, i ? b.y + b.h + 21 : b.y - 21},
                d.fitted_text(title, Font::Body, 105) + "  " + number(it->second), Font::Body);
        }
        ++i;
      }
    }
  }
}
}  // namespace nnc
