#include "editor.hpp"
#include <algorithm>

namespace nnc {
namespace {
constexpr Color accent = kTeal;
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
  if (id == "1-1") return "입력과 같은 수를 출력하세요.";
  if (id == "1-2") return "위의 수에서 아래 수를 빼세요.";
  if (id == "2-1") return "두 수 중 큰 쪽을 출력하세요.";
  if (id == "2-2") return "작은 수는 위에, 큰 수는 아래에.";
  if (id == "3-1") return "두 입력이 다르면 1, 같으면 0.";
  if (id == "1-3") return "y = ReLU(1.5x − 2)를 만드세요.";
  return "위에서부터 오름차순으로 정렬하세요.";
}

// Derive the next action from actual connections. Undo, switching cases and
// resuming a saved board must give the same cue as arriving here by hand.
struct Cue {
  std::string action;
  const Node* from = nullptr;
  const Node* to = nullptr;
  int input = 0, output = 0;
  std::string control{};
  Pt drop{};
};
Cue next_action(const Editor& e, const Trace& tr) {
  const auto& s = e.s;
  const auto& g = e.graph();
  const auto& id = s.puzzle.id;
  if (!s.puzzle.in_tutorial() || !s.folded.empty() || e.paste) return {};
  auto io = [&](const char* name) { return g.find(io_node(g, name)); };
  auto point = [](std::string action, std::string control, Pt drop = {}) {
    return Cue{action, nullptr, nullptr, 0, 0, control, drop};
  };
  auto sub = find_kind(g, Kind::Sub), chip = find_kind(g, Kind::Circuit);
  if (s.verdict && e.current_result() && s.verdict->pass) {
    if (id == "2-2" && !e.saved_sorter(true)) return point("", "check");
    return {};
  }
  if (auto out = bypassed_output(e, sub)) return {"", nullptr, out};
  if (std::all_of(s.puzzle.output_names.begin(), s.puzzle.output_names.end(),
                  [&](const auto& name) { return tr.output.at(name).has_value(); })) {
    if (e.current_result()) return {};
    return point("", "check");
  }
  if (id == "1-1") return {"작은 원에서 네모까지 드래그하세요.", io("x"), io("y")};
  if (id == "1-2") {
    if (!sub) return point("아래에서 빼기 조각을 끌어오세요.", "part-0", {e.w * .5f, e.h * .49f});
    auto a = source(g, sub, 0), b = source(g, sub, 1);
    if (!a && b == io("a")) return {"남은 입력을 위 칸에 이으세요.", io("b"), sub};
    if (!a) return {"a를 빼기의 위 칸에 이으세요.", io("a"), sub};
    if (!b) return {"남은 입력을 아래 칸에 이으세요.", a == io("a") ? io("b") : io("a"), sub, 1};
    return {"빼기의 오른쪽 원을 출력에 연결하세요.", sub, io("d")};
  }
  // A player can remove a pre-wired part or start sorting from an empty slot.
  if (id == "2-1" || (id == "2-2" && !tr.output.at("hi"))) {
    auto relu = find_kind(g, Kind::Relu), plus = find_kind(g, Kind::Add);
    if (!sub) return point("왼쪽에 빼기 조각을 놓으세요.", "part-0");
    if (!source(g, sub, 0)) return {"a를 빼기의 위 칸에 이으세요.", io("a"), sub};
    if (!source(g, sub, 1)) return {"b를 빼기의 아래 칸에 이으세요.", io("b"), sub, 1};
    if (!relu) return point("빼기 옆에 ReLU를 놓으세요.", "part-2");
    if (!source(g, relu, 0)) return {"빼기와 ReLU를 이으세요.", sub, relu};
    if (!plus) return point("오른쪽에 더하기 조각을 놓으세요.", "part-1");
    if (!source(g, plus, 1))
      return {"빼기의 아래 입력을 더하기에도 이으세요.", source(g, sub, 1), plus, 1};
    if (!source(g, plus, 0)) {
      if (id == "2-1" && s.sample == 0 && !e.draft && !e.showing_hint)
        return point("‘(1, 3) 보기’를 눌러 두 수를 바꿔 보세요.", "guide-compare");
      return {"ReLU의 출력을 더하기의 빈 칸에 이으세요.", relu, plus};
    }
    if (!source(g, io("hi"), 0)) return {"더하기를 오른쪽 출력에 이으세요.", plus, io("hi")};
    return {"비어 있는 네모에 선을 이으세요."};
  }
  if (id == "2-2") {
    auto lo = io("lo");
    if (auto path = increase(g); path && !source(g, lo, 0)) {
      auto first = source(g, path->amount, 0);
      const Node* small = nullptr;
      for (const auto& n : g.nodes)
        if (n.kind == Kind::Sub && &n != first) small = &n;
      if (!small) {
        auto at = e.screen(anchor(*lo));
        return point("위쪽에 빼기 조각을 하나 더 놓으세요.", "part-0",
                     {e.w * .74f, at.y});
      }
      if (!source(g, small, 0))
        return {path->start->name + "에서 선을 하나 더 뽑아 위 칸에 이으세요.", path->start,
                small};
      if (!source(g, small, 1))
        return {"ReLU에서 선을 하나 더 뽑아 아래 칸에 이으세요.", path->amount, small,
                1};
      if (tr.node.contains(small->id)) return {"빼기를 위쪽 출력에 이으세요.", small, lo};
    }
    if (auto result = unused_difference(g, tr); result && !source(g, lo, 0))
      return {"차이를 위쪽 출력에 이으세요.", result, lo};
    return {"같은 원에서 선을 여러 가닥 뽑을 수 있습니다."};
  }
  if (!chip) return point("", "reuse-chip", {e.w * .32f, e.h * .49f});
  if (!source(g, chip, 0)) return {"x를 정렬기의 위 칸에 이으세요.", io("x"), chip};
  if (!source(g, chip, 1)) return {"y를 정렬기의 아래 칸에 이으세요.", io("y"), chip, 1};
  if (!sub) {
    if (source(g, chip, 0) == source(g, chip, 1))
      return {"한 선을 Delete로 지우고 다른 입력을 이으세요."};
    if (s.sample == 1 && !e.showing_hint)
      return point("‘(1, 1) 보기’로 두 출력을 비교하세요.", "guide-compare");
    return point("정렬기 옆에 빼기 조각을 놓으세요.", "part-0",
                 {e.w * .68f, e.h * .49f});
  }
  if (!source(g, sub, 0)) return {"큰 수를 빼기의 위 칸에 이으세요.", chip, sub, 0, 1};
  if (!source(g, sub, 1)) return {"작은 수를 아래 칸에 이으세요.", chip, sub, 1, 0};
  if (!source(g, io("out"), 0)) return {"빼기를 오른쪽 출력에 이으세요.", sub, io("out")};
  return {};
}

std::string prompt(const Cue& cue, const Editor& e, const Trace& tr, Draw& d, std::string& calculation) {
  const auto& s = e.s;
  const auto& g = e.graph();
  const auto& id = s.puzzle.id;
  const auto& cs = s.puzzle.cases[s.sample];
  auto sub = find_kind(g, Kind::Sub);
  auto plus = find_kind(g, Kind::Add), chip = find_kind(g, Kind::Circuit);
  auto value = [&](const Node* n) { return n && tr.node.contains(n->id) ? number(tr.node.at(n->id)) : "—"; };
  const bool keys = e.keyboard_focus && e.focus == "board";
  const char* inspect = e.keyboard_focus && !e.focus.empty() && !keys && e.focus != "check"
                            ? "W로 회로에 돌아가 Space로 검사하세요."
                            : "Space로 모든 경우를 검사하세요.";
  if (e.armed && s.puzzle.in_tutorial())
    return e.keyboard_focus ? "방향키로 이동 · Enter로 놓기"
                            : "빈 곳에 놓으세요.";
  if (e.draft && e.snap_target && e.swap_partner(*e.snap_target))
    return e.keyboard_focus ? "Enter로 맞바꾸기 · Esc로 취소"
                            : "놓으면 두 입력을 맞바꿉니다. Esc로 취소";
  if (s.verdict && e.current_result() && s.verdict->pass) {
    if (id == "2-2" && !e.saved_sorter(true)) return "정렬기에 이름을 붙여 저장하세요.";
    return {};
  }
  if (e.draft && !e.draft->replace && cue.from && e.draft->from != PortRef{cue.from->id, Side::Out, cue.output})
    return "빈 네모에 연결하거나 Esc로 취소하세요.";
  if (e.draft && !e.draft->replace && cue.to) {
    if (e.snap_target == PortRef{cue.to->id, Side::In, cue.input} && !e.wire_rejection(*e.snap_target)) {
      if (keys) return "Enter로 연결하세요.";
      return e.gesture == Gesture::Draft ? "손을 놓으면 연결됩니다." : "네모를 눌러 연결하세요.";
    }
    if (keys) return "방향키로 입력을 고르고 Enter로 연결하세요.";
    return e.gesture == Gesture::Draft ? "밝게 표시된 네모 위에서 손을 놓으세요." : "밝게 표시된 네모를 누르세요.";
  }
  if (e.showing_hint) {
    if (id == "1-1") {
      if (!g.edges.empty()) return inspect;
      return "마우스로 원에서 네모까지 끌거나 W, Enter, Enter를 누르세요.";
    }
    if (id == "1-2") return "빼기 조각은 위쪽 네모의 수에서 아래쪽 네모의 수를 뺍니다.";
    if (id == "2-1") return "ReLU는 음수를 0으로 바꿉니다. 양수는 그대로 둡니다.";
    if (id == "2-2") {
      if (auto path = increase(g))
        return path->base->name + "에 더한 만큼을 " + path->start->name + "에서 빼면 어떻게 될까요?";
      return "한쪽에 더한 만큼 다른 쪽에서 빼세요.";
    }
    if (id == "3-1") {
      if (!chip || !tr.ports.contains({chip->id, 1})) return "정렬기에 왼쪽의 두 수를 각각 연결하세요.";
      return "작은 수와 큰 수의 차이를 구하세요.";
    }
    if (id == "1-3") return "상수 창을 눌러 값을 바꿀 수 있어요.";
    return "먼저 두 수를 정렬하고 큰 쪽을 남은 수와 비교하세요.";
  }
  if (bypassed_output(e, sub)) {
    if (source(g, sub, 0) && source(g, sub, 1)) return "오른쪽 네모의 선을 선택해 Delete로 지우세요.";
    if (e.draft && e.draft->replace) return "빼기 조각의 빈 네모에 이으세요.";
    return keys ? "오른쪽 입력에서 Enter로 선을 빼기로 옮기세요."
                : "오른쪽 선을 빼기의 빈 칸으로 옮기세요.";
  }
  if (s.verdict && e.current_result()) {
    const auto& result = s.verdict->cases[s.sample];
    auto out = find_kind(g, Kind::Output);
    auto last = source(g, out, 0);
    if (id == "3-1" && chip && last == chip && !result.waiting &&
        g.edge_into({out->id, Side::In, 0})->from.index == 1) {
      if (s.sample == 3) return "(0, 1)과 (1, 1)의 작은 수를 비교하세요.";
      if (s.sample == 1) return "큰 수만으로는 (1, 1)과 구별되지 않습니다.";
    }
    if (result.pass) return "오른쪽 아래에서 × 표시를 고르세요.";
    if (!result.waiting) {
      if (id == "1-2" && sub && last == sub) {
        if (source(g, sub, 0) == source(g, sub, 1))
          return "입력이 중복됩니다. 한 선을 선택하고 Delete로 지우세요.";
        calculation = value(source(g, sub, 0)) + " − " + value(source(g, sub, 1)) + " = " + value(sub);
        return keys ? "입력에서 Enter를 두 번 누르세요." : "위 네모를 아래로 끌어 보세요.";
      }
      if (id == "1-2" && last && last->kind == Kind::Input)
        return "빼기 조각을 놓고 선을 옮기세요.";
      if (id == "2-1" && plus && last == plus && sub && source(g, plus, 0) == sub) {
        auto edge = g.edge_into({plus->id, Side::In, 0});
        calculation = value(source(g, plus, 1)) + " + (" + value(sub) + ") = " + value(plus) + "   목표 " +
                      number(cs.target.at("hi"));
        return edge->id == e.plugged && s.history.can_undo() ? "⌘Z로 선 되돌리기" : "선 선택 후 Delete";
      }
      if (id == "2-2" && result.outputs.at("hi").pass && last && last->kind == Kind::Input)
        return "위쪽 출력의 선을 선택해 Delete로 지우세요.";
      if (id == "3-1" && sub && chip && last == sub && source(g, sub, 0) == chip && source(g, sub, 1) == chip &&
          g.edge_into({sub->id, Side::In, 0})->from.index == 0 &&
          g.edge_into({sub->id, Side::In, 1})->from.index == 1)
        return keys ? "빼기의 입력에서 Enter를 두 번 눌러 순서를 바꾸세요."
                    : "빼기의 위 네모를 아래로 끌어 보세요.";
      return "×가 표시된 값을 눌러 계산을 확인하세요.";
    }
  }
  if (id == "1-1" && g.edges.empty() && keys)
    return e.board_pin() && e.board_pin()->side == Side::Out ? "Enter로 작은 원에서 선을 시작하세요."
                                                             : "W로 왼쪽 작은 원을 선택하세요.";
  if (cue.control == "reuse-chip" || (s.puzzle.sorters && !chip && !s.puzzle.in_tutorial())) {
    auto index = e.saved_sorter();
    if (!index) return "두 칸 정렬기에서 회로를 저장하세요.";
    auto name = d.fitted_text(s.library[*index].name, Font::Body, 150);
    return (e.keyboard_focus ? "1을 눌러 ‘" : "아래의 ‘") + name + "’ 조각을 꺼내세요.";
  }
  if (cue.control == "part-0" && e.keyboard_focus)
    return id == "3-1" ? "2를 눌러 빼기를 집고 정렬기 오른쪽에 놓으세요." : "1을 눌러 빼기 조각을 집으세요.";
  if (cue.control == "check") return inspect;
  if (!cue.action.empty()) return cue.action;
  if (s.puzzle.sorters) return "같은 정렬기를 여러 번 놓을 수 있어요.";
  if (std::all_of(s.puzzle.output_names.begin(), s.puzzle.output_names.end(),
                  [&](const auto& name) { return tr.output.at(name).has_value(); }))
    return inspect;
  return "숫자 칸을 눌러 값을 바꾸세요.";
}
}  // namespace

Box Editor::check_tag() const { return {w - 133.f, h - 134.f, 116, 32}; }
void Editor::draw_check_tag(Draw& d, const std::string& label, bool next) const {
  const auto box = check_tag();
  const auto p = box.center();
  const bool keys = keyboard_focus && !mouse_after_focus;
  const bool hot = !keys && box.has(mouse);
  const Color paper = hot ? Color{.82f, .9f, .86f} : kGuidePaper;
  d.round_rect(box.x, box.y, box.w, box.h, 8, paper);
  if (next) {
    const float half = d.text_width(label, Font::Body) / 2;
    d.centered(label, {p.x - 10, p.y}, Font::Body, accent);
    d.image(keys && focus == "next-puzzle" ? "sf:return" : "sf:arrow.right",
            p.x + half - 2, p.y - 7, 14, 14, accent);
  } else {
    d.centered(label, p, Font::Body, accent);
    const float bottom = box.y + box.h;
    d.stroke({{w - 58.f, bottom - 2}, {w - 54.f, bottom + 3}, {w - 50.f, bottom - 2}}, 4, paper);
  }
}
bool Editor::tutorial_check_at(Pt p) const {
  if (!check_tag().has(p) || !s.guide || !s.puzzle.in_tutorial() || definition_edit || s.drawer ||
      playback || crop || draft || armed || paste || preview || gesture != Gesture::None)
    return false;
  return next_action(*this, evaluate(graph(), s.puzzle.cases[s.sample].inputs)).control == "check";
}

int Editor::comparison_case() const {
  const auto& g = graph();
  const auto& id = s.puzzle.id;
  if (id == "1-1") {
    if (g.edges.empty()) return -1;
  } else if (id == "2-2") {
    if (!increase(g)) return -1;
  } else if (id == "1-2" || id == "3-1") {
    auto* n = find_kind(g, id == "1-2" ? Kind::Sub : Kind::Circuit);
    if (!source(g, n, 0) || !source(g, n, 1)) return -1;
  } else if (id != "2-1")
    return -1;
  const int a = id == "3-1" ? 1 : 0, b = id == "3-1" ? 3 : 1;
  if (b >= int(s.puzzle.cases.size())) return -1;
  return s.sample == a ? b : a;
}
void Editor::tutorial_controls() {
  controls.push_back({{16, 13, 144, 30}, "guide-title", s.guide ? "안내 접기" : "안내 보기"});
  const float fold = w - 210.f;
  if (!s.guide) {
    controls.push_back({{fold - 62, 25, 98, 38}, "guide-open", "안내 보기"});
    return;
  }
  // Leave the optional case switch to the left so wiring never moves the help controls.
  const float hint = fold - 78, example = hint - 68;
  const bool xor_puzzle = s.puzzle.id == "3-1";
  const bool passed = s.passed();
  const bool review = xor_puzzle && passed;
  if (int i = comparison_case(); i >= 0) {
    const auto& input = s.puzzle.cases[i].inputs;
    const auto& pins = s.puzzle.input_names;
    std::string text = number(input.at(pins.front()));
    if (pins.size() == 2) text = "(" + text + ", " + number(input.at(pins.back())) + ")";
    const float width = pins.size() == 1 ? 84 : 108;
    controls.push_back({{example - 10 - width, 25, width, 38}, "guide-compare", text + " 보기"});
  }
  if (s.puzzle.in_tutorial() && (!xor_puzzle || passed || saved_sorter()))
    controls.push_back({{example, 25, 60, 38}, "guide-example", review ? "내 XOR" : "예시"});
  const char* label = review ? (showing_hint ? "식 닫기" : "선형식") : (showing_hint ? "힌트 닫기" : "힌트");
  controls.push_back({{hint, 25, 72, 38}, "guide-hint", label, !passed || xor_puzzle});
  controls.push_back({{fold, 25, 36, 38}, "guide-close", "안내 접기"});
}

void Editor::draw_tutorial(Draw& d, const Trace& tr, Box keyboard_hint, Uint64 now) {
  constexpr float left = 193;
  const auto& g = graph();
  const auto& id = s.puzzle.id;
  float right = w - 174.f;
  for (const auto& c : controls)
    if (c.id.starts_with("guide-") && c.id != "guide-title") right = std::min(right, c.box.x - 16);
  auto line = [&](const std::string& text, float y, Color ink, Font font, const std::string& formula = "") {
    // The Korean UI face lacks the mathematical minus in the ReLU formula.
    if (text.find("−") != std::string::npos) font = Font::Mono;
    float math = d.text_width(formula, Font::Mono);
    float offset = formula.empty() ? 0.f : math + 14;
    float width = d.text_width(text, font);
    float scale = std::min(1.f, (right - left) / std::max(1.f, offset + width));
    if (!formula.empty()) d.fixed_label(formula, {left + math * scale / 2, y}, Font::Mono, kInk, scale);
    d.fixed_label(text, {left + (offset + width / 2) * scale, y}, font, ink, scale);
  };
  if (playback) {
    std::string state = "사례 " + std::to_string(s.sample + 1) + "  /  ";
    state += playback->step == 0                      ? "입력"
             : playback->step == playback->trace.last ? "출력"
                                                      : "계산 " + std::to_string(playback->step);
    if (s.guide && s.puzzle.in_tutorial()) {
      line(state, 28, kInk, Font::Goal);
      const char* action = playback->playing ? "Space로 멈추고 숫자가 어디까지 왔는지 확인하세요."
                          : playback->step == 0 ? "오른쪽 화살표로 한 단계씩, Space로 천천히 재생하세요."
                          : playback->step == playback->trace.last ? "왼쪽 화살표로 되감거나 Esc로 회로에 돌아가세요."
                                                                 : "좌우 화살표로 앞뒤 단계를 비교하세요. Esc로 돌아가요.";
      line(action, 60, accent, Font::Body);
    } else line(state, 44, kInk, Font::Goal);
    return;
  }
  const bool finished = id == "3-1" && s.passed() && s.tutorial_complete();
  if (!s.guide) {
    line(finished ? "튜토리얼 완료" : goal(id), 44, kInk, Font::Goal);
    return;
  }
  auto cue = next_action(*this, tr);
  if (showing_hint && id == "3-1" && s.passed() && !armed && !draft) {
    // Read down each column to compare the same pair of inputs.
    constexpr float relation = left + 277, gap = 65;
    line("f(x,y) = ax + by + c", 28, kInk, Font::Goal);
    line("f(x,y) = XOR(x,y)", 60, accent, Font::Body);
    d.fixed_label("f(0,0) + f(1,1)", {relation - gap, 28}, Font::Goal, kInk);
    d.fixed_label("=", {relation, 28}, Font::Goal, kInk);
    d.fixed_label("f(0,1) + f(1,0)", {relation + gap, 28}, Font::Goal, kInk);
    d.fixed_label("0 + 0 = 0", {relation - gap, 60}, Font::Body, accent);
    d.fixed_label("≠", {relation, 60}, Font::Goal, accent);
    d.fixed_label("1 + 1 = 2", {relation + gap, 60}, Font::Body, accent);
  } else {
    std::string calculation;
    auto help = prompt(cue, *this, tr, d, calculation);
    if (finished && help.empty()) help = "튜토리얼 완료";
    line(goal(id), 28, kInk, Font::Goal);
    if (!help.empty()) line(help, 60, accent, Font::Body, calculation);
  }
  if (paste || s.drawer || !s.folded.empty() || page != Page::None) return;
  const bool quiet = !armed && !draft && gesture == Gesture::None && !preview;
  const bool reduced = s.settings.reduced;
  const float wave = reduced ? 0 : .5f - .5f * std::cos((now % 2500000000ull) * 6.283185f / 2500000000.f);
  if ((quiet || armed) && !cue.control.empty()) {
    if (quiet)
      for (const auto& c : controls) {
        if (c.id != cue.control || !c.enabled) continue;
        auto p = c.box.center();
        if (c.id == "check") {
          const bool store = s.passed() && id == "2-2";
          if (!store) d.ring(p.x, p.y, 32 + 2 * wave, 1.5f, accent);
          draw_check_tag(d, store ? "회로 저장" : "검사  ·  Space", false);
        } else if (c.id == "guide-compare") {
          d.round_rect(c.box.x, c.box.y + 2, c.box.w, c.box.h - 4, 8, kGuidePaper);
        } else if (!keyboard_focus && !tray_box().has(mouse)) {
          std::string name = c.id == "reuse-chip" ? "정렬기" : part_name(tray_kinds()[c.id.back() - '0']);
          d.centered(name + " 집기", {p.x, c.box.y - 18 - 3 * wave}, Font::Body, accent);
          d.frame(c.box.x - 2, c.box.y - 2, c.box.w + 4, c.box.h + 4, 1.5f, accent, 10);
        }
      }
    if (cue.drop.x > 0 && !(id == "1-2" && !g.edges.empty())) {
      // Find a free patch after resizing, panning or resuming a moved circuit.
      for (Pt offset : {Pt{0, 0}, Pt{0, -110}, Pt{-140, 0}, Pt{0, 110}, Pt{140, 0}, Pt{-240, 0}}) {
        auto p = Pt{cue.drop.x + offset.x, cue.drop.y + offset.y};
        Box r{p.x - 106, p.y - 44, 212, 88};
        if (r.x < 5 || r.x + r.w > w - 5 || r.y < 107 || r.y + r.h > h - 120 ||
            std::any_of(g.nodes.begin(), g.nodes.end(),
                        [&](const Node& n) { return node_bounds(n).overlaps(r); }))
          continue;
        d.round_rect(r.x, r.y, r.w, r.h, 10, {.04f, .39f, .33f, .045f});
        for (int dx : {-1, 1})
          for (int dy : {-1, 1}) {
            Pt corner{p.x + dx * 106, p.y + dy * 44};
            d.stroke({{corner.x - dx * 16, corner.y}, corner, {corner.x, corner.y - dy * 16}}, 1.8f, accent);
          }
        if (!armed && !returning) d.centered("여기에 놓기", p, Font::Goal, accent);
        break;
      }
    }
  }
  if (armed || (draft && draft->replace)) return;
  auto mark = [&](const Node& n, Side side, int index = 0) {
    auto at = screen(port(n, side, index));
    if (at.y < 109 || at.y > h - 18 || dock_box().has(at)) return;
    const float r = std::max(13.f, float(pin_radius(n) * s.camera.z + 7));
    if (side == Side::Out) {
      d.ring(at.x, at.y, r, 2.2f, accent);
      if (!reduced && quiet) d.ring(at.x, at.y, r + 5 + 5 * wave, 2, {.04f, .39f, .33f, .45f - .28f * wave});
    } else
      draw_input_focus(d, at, r, 1.8f, accent);
  };
  if (cue.from && !draft) mark(*cue.from, Side::Out, cue.output);
  if (cue.to && !snap_target) mark(*cue.to, Side::In, cue.input);
  if (id == "1-1" && cue.from && cue.to && quiet) {
    auto a = screen(port(*cue.from, Side::Out)), b = screen(port(*cue.to, Side::In));
    if (a.x > 50 && b.x < w - 50 && b.x - a.x > 270 && std::abs(b.y - a.y) < 1 && a.y > 170 && a.y < h - 165 &&
        !(keyboard_focus && focus == "board")) {
      d.centered("잡기", {a.x, a.y - 60}, Font::Goal, accent);
      d.centered("놓기", {b.x, b.y - 60}, Font::Goal, accent);
      for (float x = a.x + 35; x < b.x - 41; x += 13) d.disc(x, a.y, 1.65f, {.04f, .39f, .33f, .46f});
      d.stroke({{b.x - 42, b.y - 6}, {b.x - 34, b.y}, {b.x - 42, b.y + 6}}, 2, accent);
      if (!reduced) {
        const float t = std::fmod(elapsed_ms(now, guide_started), 4300.f) / 4300.f;
        const float x = std::lerp(a.x, b.x, smooth((t - .15f) / .55f));
        const float alpha = smooth(t / .08f) * smooth((.87f - t) / .1f);
        d.image("sf:hand.point.up.left.fill", x - 4, a.y + 3, 30, 30, {.04f, .39f, .33f, alpha});
      }
    }
    return;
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
    if (showing_hint || (!tr.output.at("lo") && tr.output.at("hi"))) {
      if (auto path = increase(g)) {
        const auto& values = tr.node;
        auto p = screen(port(*path->amount, Side::Out));
        auto hi = node_bounds(*g.find(io_node(g, "hi")));
        auto element = [&](const Node* n) { return number(values.at(n->id)); };
        label({p.x + 29, p.y - 36}, "더한 양 " + element(path->amount), Font::Body, path->amount->id);
        if (showing_hint && cue.from != path->amount) mark(*path->amount, Side::Out);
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
      std::string value = "위 − 아래";
      if (tr.node.contains(n.id)) {
        auto a = source(g, &n, 0), btm = source(g, &n, 1);
        if (a && btm && tr.node.contains(a->id) && tr.node.contains(btm->id))
          value =
              number(tr.node.at(a->id)) + " − " + number(tr.node.at(btm->id)) + " = " + number(tr.node.at(n.id));
      }
      label({screen(anchor(n)).x, b.y - 22}, value, Font::Mono);
    } else if (id == "2-1") {
      if (n.kind == Kind::Relu) label({b.center().x, b.y - 20}, "ReLU", Font::Mono);
      if ((n.kind == Kind::Sub || n.kind == Kind::Relu) && tr.node.contains(n.id)) {
        auto p = screen(port(n, Side::Out));
        label({p.x, p.y - 36}, number(tr.node.at(n.id)), Font::Constant, n.id);
      }
      if (n.kind == Kind::Add && !source(g, &n, 0)) {
        auto base = source(g, &n, 1);
        if (!base || !tr.node.contains(base->id)) continue;
        if (!cue.to) mark(n, Side::In);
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
