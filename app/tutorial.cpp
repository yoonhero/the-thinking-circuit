#include "editor.hpp"
#include "shortcuts.hpp"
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
  const Node *start, *base, *difference, *amount, *sum;
};
// Keep a negative second operand distinct from the subtraction sign.
std::string operand(double x) { return x < 0 ? "(" + number(x) + ")" : number(x); }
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
  return Increase{a, base, sub, amount, plus};
}
const Node* unused_difference(const Graph& g, const Trace& tr) {
  for (const auto& n : g.nodes)
    if (n.kind == Kind::Sub && tr.node.contains(n.id) &&
        std::none_of(g.edges.begin(), g.edges.end(), [&](const Edge& edge) { return edge.from.node == n.id; }))
      return &n;
  return nullptr;
}
// Order matters for subtraction. The two pins on a sorter belong to the
// same node, so comparing nodes (or just the current values) is insufficient.
std::optional<TutorialCue> repair_difference(const Graph& g, const Node& sub, PortRef upper, PortRef lower) {
  const PortRef expected[] = {upper, lower};
  const Edge* wires[] = {g.edge_into({sub.id, Side::In, 0}), g.edge_into({sub.id, Side::In, 1})};
  for (int i : {0, 1}) {
    const auto* wire = wires[i];
    if (!wire || wire->from == expected[i]) continue;
    const auto* other = wires[1 - i];
    if (wire->from == expected[1 - i] && (!other || other->from == expected[i]))
      return TutorialCue{.to = &sub, .input = 1 - i, .change = wire};
    if (other && other->from == wire->from)
      return TutorialCue{.change = wire};
  }
  return {};
}
}  // namespace

TutorialCue Editor::tutorial_cue(const Trace& tr) const {
  const auto& g = graph();
  const auto& id = s.puzzle.id;
  if (!s.puzzle.in_tutorial() || !s.folded.empty() || paste) return {};
  auto io = [&](const char* name) { return g.find(io_node(g, name)); };
  auto point = [](std::string action, std::string control, Pt drop = {}) {
    return TutorialCue{.action = action, .control = control, .drop = drop};
  };
  auto sub = find_kind(g, Kind::Sub), chip = find_kind(g, Kind::Circuit);
  if (s.verdict && current_result() && s.verdict->pass) {
    if (id == "2-2" && !saved_sorter(true)) return point("", "check");
    return {};
  }
  if (auto out = bypassed_output(*this, sub)) return {"", nullptr, out};
  const bool complete = std::all_of(s.puzzle.output_names.begin(), s.puzzle.output_names.end(),
                                    [&](const auto& name) { return tr.output.at(name).has_value(); });
  // Always allow a finished experiment to be checked before offering a repair.
  const bool assist = !complete || showing_hint;
  // The sorter accepts either order. A player who starts with y on top still needs x below.
  if (assist && chip && id == "3-1") {
    auto first = source(g, chip, 0);
    if (first && first == source(g, chip, 1))
      return TutorialCue{.change = g.edge_into({chip->id, Side::In, first == io("x") ? 1 : 0})};
  }
  const auto path = id == "2-2" ? increase(g) : std::nullopt;
  const Node* small = nullptr;
  if (path)
    for (const auto& n : g.nodes)
      if (n.kind == Kind::Sub && &n != path->difference) small = &n;
  if (assist && sub) {
    auto pin = [](const Node* n, int i = 0) { return PortRef{n->id, Side::Out, i}; };
    std::optional<TutorialCue> fix;
    if (id == "1-2") fix = repair_difference(g, *sub, pin(io("a")), pin(io("b")));
    if (small) fix = repair_difference(g, *small, pin(path->start), pin(path->amount));
    if (id == "3-1" && chip) fix = repair_difference(g, *sub, pin(chip, 1), pin(chip));
    if (fix) return *fix;
  }
  if (complete) {
    if (showing_hint && id == "3-1" && source(g, io("out"), 0)->kind == Kind::Input)
      return {s.text("Select the direct wire to the output and press Delete.",
                     "출력에 바로 이은 선을 선택해 Delete로 지우세요."),
              nullptr, io("out")};
    if (current_result()) return {};
    return point("", "check");
  }
  if (id == "1-1")
    return {s.text("Drag from the small circle to the square.", "작은 원에서 네모까지 드래그하세요."), io("x"),
            io("y")};
  if (id == "1-2") {
    if (!sub)
      return point(s.text("Drag the minus sign up from the tray.", "아래에서 빼기 조각을 끌어오세요."), "part-0",
                   {w * .5f, h * .49f});
    auto a = source(g, sub, 0), b = source(g, sub, 1);
    if (!a) return {s.text("Connect a to the top square on Subtract.", "a를 빼기의 위 칸에 이으세요."), io("a"), sub};
    if (!b)
      return {s.text("Connect b to the bottom square on Subtract.", "b를 빼기의 아래 칸에 이으세요."), io("b"), sub,
              1};
    return {s.text("Connect the circle on Subtract to the output.", "빼기의 오른쪽 원을 출력에 연결하세요."), sub,
            io("d")};
  }
  // A player can remove a pre-wired part or start sorting from an empty slot.
  if (id == "2-1" || (id == "2-2" && !tr.output.at("hi"))) {
    auto relu = find_kind(g, Kind::Relu), plus = find_kind(g, Kind::Add);
    if (!sub) return point(s.text("Place Subtract on the left.", "왼쪽에 빼기 조각을 놓으세요."), "part-0");
    auto top = source(g, sub, 0), bottom = source(g, sub, 1);
    if (!top)
      return {s.text("Wire the highlighted input to the top square.", "왼쪽 입력을 위 칸에 이으세요."),
              bottom == io("a") ? io("b") : io("a"), sub};
    if (!bottom)
      return {s.text("Wire the other input to the bottom square.", "남은 입력을 아래 칸에 이으세요."),
              top == io("b") ? io("a") : io("b"), sub, 1};
    if (top == bottom) return TutorialCue{.change = g.edge_into({sub->id, Side::In, 1})};
    if (!relu) return point(s.text("Place ReLU next to Subtract.", "빼기 옆에 ReLU를 놓으세요."), "part-2");
    if (!source(g, relu, 0)) return {s.text("Connect Subtract to ReLU.", "빼기와 ReLU를 이으세요."), sub, relu};
    if (!plus) return point(s.text("Place Add on the right.", "오른쪽에 더하기 조각을 놓으세요."), "part-1");
    const auto upper = source(g, plus, 0), lower = source(g, plus, 1);
    if ((!lower && upper != bottom) || (!upper && lower == relu))
      return {s.text("Run another wire from the same input to Add.", "빼기의 아래 입력을 더하기에도 이으세요."),
              bottom, plus, lower ? 0 : 1};
    if (!upper || !lower) {
      if (id == "2-1" && s.sample == 0 && !draft && !showing_hint) return point("", "guide-compare");
      return {s.text("Connect ReLU to the empty square on Add.", "ReLU의 출력을 더하기의 빈 칸에 이으세요."), relu,
              plus, upper ? 1 : 0};
    }
    if (!source(g, io("hi"), 0))
      return {s.text("Connect Add to the output on the right.", "더하기를 오른쪽 출력에 이으세요."), plus, io("hi")};
    return {s.text("Connect a wire to the empty square.", "비어 있는 네모에 선을 이으세요.")};
  }
  if (id == "2-2") {
    auto lo = io("lo");
    if (path && (!source(g, lo, 0) || source(g, lo, 0) == small)) {
      if (!small) {
        auto at = screen(anchor(*lo));
        return point(s.text("Place a second Subtract above Add.", "위쪽에 빼기 조각을 하나 더 놓으세요."), "part-0",
                     {w * .74f, at.y});
      }
      if (!source(g, small, 0))
        return {s.text("Run a second wire from ", "") + path->start->name +
                    s.text(" to the top square.", "에서 선을 하나 더 뽑아 위 칸에 이으세요."),
                path->start, small};
      if (!source(g, small, 1))
        return {s.text("Run a second wire from ReLU to the bottom square.",
                       "ReLU에서 선을 하나 더 뽑아 아래 칸에 이으세요."),
                path->amount, small, 1};
      if (!source(g, lo, 0) && tr.node.contains(small->id))
        return {s.text("Connect Subtract to the top output.", "빼기를 위쪽 출력에 이으세요."), small, lo};
    }
    if (auto result = unused_difference(g, tr); result && !source(g, lo, 0))
      return {s.text("Send the difference to the top output.", "차이를 위쪽 출력에 이으세요."), result, lo};
    return {s.text("You can draw several wires from one circle.", "같은 원에서 선을 여러 가닥 뽑을 수 있습니다.")};
  }
  if (!chip) return point("", "reuse-chip", {w * .32f, h * .49f});
  const auto first = source(g, chip, 0), second = source(g, chip, 1);
  if (!first) {
    const auto n = second == io("x") ? io("y") : io("x");
    return {
        s.text("Connect ", "") + n->name + s.text(" to the sorter’s top square.", "를 정렬기의 위 칸에 이으세요."), n,
        chip};
  }
  if (!second) {
    const auto n = first == io("y") ? io("x") : io("y");
    return {s.text("Connect ", "") + n->name +
                s.text(" to the sorter’s bottom square.", "를 정렬기의 아래 칸에 이으세요."),
            n, chip, 1};
  }
  if (!sub) {
    if (s.sample == 1 && !showing_hint) return point("", "guide-compare");
    return point(s.text("Place Subtract beside the sorter.", "정렬기 옆에 빼기 조각을 놓으세요."), "part-0",
                 {w * .68f, h * .49f});
  }
  if (!source(g, sub, 0))
    return {s.text("Wire the larger number to the top square on Subtract.", "큰 수를 빼기의 위 칸에 이으세요."), chip,
            sub, 0, 1};
  if (!source(g, sub, 1))
    return {s.text("Wire the smaller number to the bottom square.", "작은 수를 아래 칸에 이으세요."), chip, sub, 1,
            0};
  if (!source(g, io("out"), 0))
    return {s.text("Connect Subtract to the output on the right.", "빼기를 오른쪽 출력에 이으세요."), sub, io("out")};
  return {};
}

namespace {
std::string prompt(const TutorialCue& cue, const Editor& e, const Trace& tr, Draw& d, std::string& calculation) {
  const auto& s = e.s;
  const auto& g = e.graph();
  const auto& id = s.puzzle.id;
  const auto& cs = s.puzzle.cases[s.sample];
  auto sub = find_kind(g, Kind::Sub);
  auto plus = find_kind(g, Kind::Add), chip = find_kind(g, Kind::Circuit);
  auto value = [&](const Node* n) { return n && tr.node.contains(n->id) ? number(tr.node.at(n->id)) : "—"; };
  const bool keys = e.keyboard_focus && e.focus == "board";
  const char* inspect =
      e.keyboard_focus && !e.focus.empty() && !keys && e.focus != "check"
          ? s.text("Press W to return to the board, then Space to check.", "W로 회로에 돌아가 Space로 검사하세요.")
          : s.text("Press Space to check all cases.", "Space로 모든 경우를 검사하세요.");
  if (e.armed && s.puzzle.in_tutorial())
    return e.keyboard_focus ? s.text("Arrow keys to move · Enter to place", "방향키로 이동 · Enter로 놓기")
                            : s.text("Place it on an empty spot.", "빈 곳에 놓으세요.");
  if (e.draft && e.snap_target && e.swap_partner(*e.snap_target))
    return e.keyboard_focus
               ? s.text("Enter to swap · Esc to cancel", "Enter로 맞바꾸기 · Esc로 취소")
               : s.text("Release to swap inputs · Esc to cancel", "놓으면 두 입력을 맞바꿉니다. Esc로 취소");
  if (s.verdict && e.current_result() && s.verdict->pass) {
    if (id == "2-2" && !e.saved_sorter(true))
      return s.text("Name your sorter and save it.", "정렬기에 이름을 붙여 저장하세요.");
    return {};
  }
  if (cue.change) {
    const bool top = cue.change->to.index == 0;
    if (e.draft && (e.draft->replace != cue.change->id || !cue.to))
      return s.text("Press Esc to see which wire to change.", "Esc로 취소하면 고칠 선을 볼 수 있습니다.");
    if (!e.draft && e.keyboard_focus && !keys)
      return s.text("Press W, then select the highlighted input.", "W로 회로에 돌아가 표시된 입력을 고르세요.");
    if (!cue.to) {
      if (e.edge_id == cue.change->id)
        return s.text("Press Delete to remove this wire.", "Delete로 이 선만 지우세요.");
      if (keys)
        return top ? s.text("Select the top input and press Delete.", "위 입력을 골라 Delete를 누르세요.")
                   : s.text("Select the bottom input and press Delete.", "아래 입력을 골라 Delete를 누르세요.");
      return top ? s.text("Both wires start at the same circle. Delete the top one.",
                          "같은 원에서 온 위쪽 선을 선택해 Delete로 지우세요.")
                 : s.text("Both wires start at the same circle. Delete the bottom one.",
                          "같은 원에서 온 아래쪽 선을 선택해 Delete로 지우세요.");
    }
    const bool swap = g.edge_into({cue.to->id, Side::In, cue.input});
    if (e.draft)
      return keys  ? s.text("Enter to move · Esc to cancel", "Enter로 옮기기 · Esc로 취소")
             : top ? s.text("Drop it on the bottom square.", "아래 네모에 놓으세요.")
                   : s.text("Drop it on the top square.", "위 네모에 놓으세요.");
    if (keys)
      return top ? s.text("Select the top input and press Enter twice.", "위 입력에서 Enter를 두 번 누르세요.")
                 : s.text("Select the bottom input and press Enter twice.", "아래 입력에서 Enter를 두 번 누르세요.");
    if (swap)
      return s.text("Drag from the top square to the bottom one to swap wires.",
                    "위 네모를 아래로 끌어 두 선을 맞바꾸세요.");
    return top ? s.text("Move the top wire to the bottom square.", "위 칸에 꽂힌 선을 아래 네모로 옮기세요.")
               : s.text("Move the bottom wire to the top square.", "아래 칸에 꽂힌 선을 위 네모로 옮기세요.");
  }
  if (e.draft && !e.draft->replace && cue.from && e.draft->from != PortRef{cue.from->id, Side::Out, cue.output})
    return s.text("Connect to an empty square or press Esc to cancel.", "빈 네모에 연결하거나 Esc로 취소하세요.");
  if (e.draft && !e.draft->replace && cue.to) {
    if (e.snap_target == PortRef{cue.to->id, Side::In, cue.input} && !e.wire_rejection(*e.snap_target)) {
      if (keys) return s.text("Press Enter to connect.", "Enter로 연결하세요.");
      return e.gesture == Gesture::Draft ? s.text("Release to connect.", "손을 놓으면 연결됩니다.")
                                         : s.text("Click the square to connect.", "네모를 눌러 연결하세요.");
    }
    if (keys)
      return s.text("Choose an input with the arrow keys. Press Enter to connect.",
                    "방향키로 입력을 고르고 Enter로 연결하세요.");
    return e.gesture == Gesture::Draft
               ? s.text("Release over the highlighted square.", "밝게 표시된 네모 위에서 손을 놓으세요.")
               : s.text("Click the highlighted square.", "밝게 표시된 네모를 누르세요.");
  }
  if (bypassed_output(e, sub)) {
    if (source(g, sub, 0) && source(g, sub, 1))
      return s.text("Select the wire at the right square and press Delete.",
                    "오른쪽 네모의 선을 선택해 Delete로 지우세요.");
    if (e.draft && e.draft->replace)
      return s.text("Connect it to the empty square on Subtract.", "빼기 조각의 빈 네모에 이으세요.");
    return keys ? s.text("Press Enter at the right square to move the wire to Subtract.",
                         "오른쪽 입력에서 Enter로 선을 빼기로 옮기세요.")
                : s.text("Move the right end to an empty square on Subtract.",
                         "오른쪽 선을 빼기의 빈 칸으로 옮기세요.");
  }
  if (cue.to && cue.to->kind == Kind::Output && !cue.from) return cue.action;
  if (s.verdict && e.current_result()) {
    const auto& result = s.verdict->cases[s.sample];
    auto out = find_kind(g, Kind::Output);
    auto last = source(g, out, 0);
    if (id == "3-1" && chip && last == chip && !result.waiting &&
        g.edge_into({out->id, Side::In, 0})->from.index == 1) {
      if (s.sample == 3)
        return s.text("Compare the smaller numbers in (0, 1) and (1, 1).", "(0, 1)과 (1, 1)의 작은 수를 비교하세요.");
      if (s.sample == 1)
        return s.text("The larger value is also 1 for (1, 1).", "큰 수만으로는 (1, 1)과 구별되지 않습니다.");
    }
    if (result.pass) return s.text("Select a × in the lower right.", "오른쪽 아래에서 × 표시를 고르세요.");
    if (!result.waiting) {
      if (id == "1-2" && last && last->kind == Kind::Input)
        return s.text("Place Subtract, then move the wire to it.", "빼기 조각을 놓고 선을 옮기세요.");
      if (id == "2-1" && plus && last == plus && sub && source(g, plus, 0) == sub) {
        auto edge = g.edge_into({plus->id, Side::In, 0});
        calculation = value(source(g, plus, 1)) + " + (" + value(sub) + ") = " + value(plus) +
                      s.text("   Target ", "   목표 ") + number(cs.target.at("hi"));
        return edge->id == e.plugged && s.history.can_undo()
                   ? s.text(NNC_COMMAND "Z to undo the wire", NNC_COMMAND "Z로 선 되돌리기")
                   : s.text("Select the wire and press Delete", "선 선택 후 Delete");
      }
      if (id == "2-2" && result.outputs.at("hi").pass && last && last->kind == Kind::Input)
        return s.text("Select the wire to the top output and press Delete.",
                      "위쪽 출력의 선을 선택해 Delete로 지우세요.");
      return s.text("Click the value marked × to trace the result.", "×가 표시된 값을 눌러 계산을 확인하세요.");
    }
  }
  if (id == "1-1" && g.edges.empty() && keys)
    return e.board_pin() && e.board_pin()->side == Side::Out
               ? s.text("Press Enter to start a wire from the circle.", "Enter로 작은 원에서 선을 시작하세요.")
               : s.text("Press W to select the small circle on the left.", "W로 왼쪽 작은 원을 선택하세요.");
  if (cue.control == "reuse-chip" || (s.puzzle.sorters && !chip && !s.puzzle.in_tutorial())) {
    auto index = e.saved_sorter();
    if (!index) return s.text("Save your circuit in Sort Two.", "두 칸 정렬기에서 회로를 저장하세요.");
    auto name = d.fitted_text(s.library[*index].name, Font::Body, 150);
    if (s.settings.language == Language::English)
      return e.keyboard_focus ? "Press 1 to pick up “" + name + "”." : "Drag “" + name + "” from the tray.";
    return (e.keyboard_focus ? "1을 눌러 ‘" : "아래의 ‘") + name + "’ 조각을 꺼내세요.";
  }
  if (id == "2-2" && cue.control == "part-0")
    if (auto path = increase(g)) {
      if (s.settings.language == Language::English)
        return "You added ReLU’s output to " + path->base->name + ". Subtract it from " + path->start->name +
               (e.keyboard_focus ? ".   Press 1 for Subtract." : ".");
      return path->base->name + "에 더한 만큼을 " + path->start->name + "에서 빼 보세요." +
             (e.keyboard_focus ? "   1로 빼기 집기" : "");
    }
  if (cue.control == "part-0" && e.keyboard_focus)
    return id == "3-1" ? s.text("Press 2 for Subtract. Place it to the right of the sorter.",
                                "2를 눌러 빼기를 집고 정렬기 오른쪽에 놓으세요.")
                       : s.text("Press 1 to pick up Subtract.", "1을 눌러 빼기 조각을 집으세요.");
  if (cue.control == "check") return inspect;
  if (id == "1-1" && g.edges.empty())
    return s.text("Drag from the small circle to the square, or press W then Enter twice.",
                  "작은 원을 네모까지 끌어 보세요. 키보드로는 W, Enter, Enter.");
  if (id == "2-1" && cue.from && cue.from->kind == Kind::Relu)
    return s.text("ReLU turns negatives into 0. Connect its output to Add.",
                  "ReLU는 음수를 0으로 바꿉니다. 오른쪽 원을 더하기에 연결하세요.");
  if (id == "1-3")
    return s.text("Click the numbers to change the multiplier and offset.",
                  "상수 칸을 눌러 곱할 수와 더할 수를 바꾸세요.");
  if (id == "2-3")
    return s.text("Sort two numbers, then compare the larger one with the third.",
                  "먼저 두 수를 정렬하고 큰 쪽을 남은 수와 비교하세요.");
  if (!cue.action.empty()) return cue.action;
  if (s.puzzle.sorters)
    return s.text("You can use the same sorter more than once.", "같은 정렬기를 여러 번 놓을 수 있어요.");
  if (std::all_of(s.puzzle.output_names.begin(), s.puzzle.output_names.end(),
                  [&](const auto& name) { return tr.output.at(name).has_value(); }))
    return inspect;
  return s.text("Click a number to change its value.", "숫자 칸을 눌러 값을 바꾸세요.");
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
  return tutorial_cue(evaluate(graph(), s.puzzle.cases[s.sample].inputs)).control == "check";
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
  // An example can start on an equal, negative or fractional pair. Contrast
  // it with a case on the other side of the bend.
  if (s.sample >= 2 && (id == "2-1" || id == "2-2")) {
    const auto& p = s.puzzle.cases[s.sample].inputs;
    return p.at("a") < p.at("b") ? 0 : 1;
  }
  const int a = id == "3-1" ? 1 : 0, b = id == "3-1" ? 3 : 1;
  if (b >= int(s.puzzle.cases.size())) return -1;
  return s.sample == a ? b : a;
}
void Editor::tutorial_controls() {
  constexpr float top = kHeaderCenter - 19;
  const float fold = w - 210.f;
  if (!s.guide) {
    controls.push_back({{fold - 62, top, 98, 38}, "guide-open", s.text("Guide", "안내 보기")});
    return;
  }
  // The input action lives beside the draft. Example and Hint stay fixed on the right.
  const float example_width = s.settings.language == Language::English ? 76 : 60;
  const float hint = fold - 78, example = hint - example_width - 8;
  const bool xor_puzzle = s.puzzle.id == "3-1";
  const bool passed = s.passed();
  const bool review = xor_puzzle && passed;
  if (int i = comparison_case(); i >= 0) {
    const auto& input = s.puzzle.cases[i].inputs;
    const auto& pins = s.puzzle.input_names;
    std::string text = number(input.at(pins.front()));
    if (pins.size() == 2) text = "(" + text + ", " + number(input.at(pins.back())) + ")";
    const float width = pins.size() == 1 ? 88 : 120;
    const auto label = s.settings.language == Language::English ? "Try " + text : text + " 보기";
    controls.push_back({{204, top, width, 38}, "guide-compare", label});
  }
  controls.push_back({{example, top, example_width, 38}, "guide-example",
                      review ? s.text("My XOR", "내 XOR") : s.text("Example", "예시")});
  const char* label = review ? (showing_hint ? s.text("Close", "식 닫기") : s.text("Formula", "선형식"))
                             : (showing_hint ? s.text("Hide hint", "힌트 닫기") : s.text("Hint", "힌트"));
  controls.push_back({{hint, top, 72, 38}, "guide-hint", label, !passed || xor_puzzle});
  controls.push_back({{fold, top, 36, 38}, "guide-close", s.text("Hide guide", "안내 접기")});
}

bool Editor::draw_tutorial(Draw& d, const Trace& tr, Box keyboard_hint, std::span<const Segment> wires,
                           Uint64 now, float flow_ms) {
  float left = 0;
  const auto& g = graph();
  const auto& id = s.puzzle.id;
  float right = w - 174.f;
  for (const auto& c : controls) {
    if (c.id == "puzzles" || c.id == "guide-compare")
      left = c.box.x + c.box.w + 18;
    else if (c.id.starts_with("guide-"))
      right = std::min(right, c.box.x - 16);
  }
  auto line = [&](const std::string& text, float y, Color ink, Font font, const std::string& formula = "") {
    if (text.find("−") != std::string::npos) font = Font::Mono;
    float math = d.text_width(formula, Font::Mono);
    float offset = formula.empty() ? 0.f : math + 14;
    float width = d.text_width(text, font);
    float scale = std::min(1.f, (right - left) / std::max(1.f, offset + width));
    if (!formula.empty()) d.fixed_label(formula, {left + math * scale / 2, y}, Font::Mono, kInk, scale);
    d.fixed_label(text, {left + (offset + width / 2) * scale, y}, font, ink, scale);
  };
  if (playback) {
    std::string state = s.text("Case ", "사례 ") + std::to_string(s.sample + 1) + "  /  ";
    state += playback->step == 0                      ? s.text("Input", "입력")
             : playback->step == playback->trace.last ? s.text("Output", "출력")
                                                      : s.text("Step ", "계산 ") + std::to_string(playback->step);
    line(state, kHeaderCenter, kInk, Font::Body);
    return false;
  }
  if (!s.guide) return false;
  auto cue = tutorial_cue(tr);
  if (showing_hint && id == "3-1" && s.passed() && !armed && !draft) {
    // Read down each column to compare the same pair of inputs.
    const float relation = left + 248, gap = 62;
    constexpr float top = kHeaderCenter - 12, bottom = kHeaderCenter + 12;
    line("f(x,y) = ax + by + c", top, kInk, Font::Goal);
    line("f(x,y) = XOR(x,y)", bottom, accent, Font::Body);
    d.fixed_label("f(0,0) + f(1,1)", {relation - gap, top}, Font::Goal, kInk);
    d.fixed_label("=", {relation, top}, Font::Goal, kInk);
    d.fixed_label("f(0,1) + f(1,0)", {relation + gap, top}, Font::Goal, kInk);
    d.fixed_label("0 + 0 = 0", {relation - gap, bottom}, Font::Body, accent);
    d.fixed_label("≠", {relation, bottom}, Font::Goal, accent);
    d.fixed_label("1 + 1 = 2", {relation + gap, bottom}, Font::Body, accent);
  } else if (showing_hint) {
    std::string calculation;
    auto help = prompt(cue, *this, tr, d, calculation);
    if (!help.empty()) line(help, kHeaderCenter, accent, Font::Body, calculation);
  }
  if (paste || s.drawer || !s.folded.empty() || page != Page::None) return false;
  const bool guide_actions = showing_hint || s.puzzle.introductory();
  const bool quiet = !armed && !draft && gesture == Gesture::None && !preview;
  const bool reduced = s.settings.reduced;
  const float wave = reduced ? 0 : .5f - .5f * std::cos((now % 2500000000ull) * 6.283185f / 2500000000.f);
  const bool compare = quiet && cue.control == "guide-compare";
  if (!compare && (quiet || armed) && !cue.control.empty()) {
    if (quiet)
      for (const auto& c : controls) {
        if (c.id != cue.control || !c.enabled) continue;
        auto p = c.box.center();
        if (c.id == "check") {
          const bool store = s.passed() && id == "2-2";
          if (!store) d.ring(p.x, p.y, 32 + 2 * wave, 1.5f, accent);
          draw_check_tag(d,
                         store         ? s.text("Save sorter", "정렬기 저장")
                         : id == "1-1" ? s.text("Check 3 inputs", "3가지 입력 검사")
                                       : s.text("Check  ·  Space", "검사  ·  Space"),
                         false);
        } else if ((guide_actions || (c.id == "reuse-chip" && !returning)) && !keyboard_focus &&
                   !tray_box().has(mouse)) {
          const auto kind = c.id == "reuse-chip" ? Kind::Circuit : tray_kinds()[c.id.back() - '0'];
          const auto pick = kind == Kind::Circuit ? s.text("Drag your sorter", "정렬기 집기")
                          : kind == Kind::Sub     ? s.text("Drag the minus sign", "빼기 집기")
                          : kind == Kind::Add     ? s.text("Drag the plus sign", "더하기 집기")
                                                  : s.text("Drag ReLU", "ReLU 집기");
          d.centered(pick, {p.x, c.box.y - 18 - 3 * wave}, Font::Body, accent);
          d.frame(c.box.x - 2, c.box.y - 2, c.box.w + 4, c.box.h + 4, 1.5f, accent, 10);
        }
      }
    if (guide_actions && cue.drop.x > 0 && !(id == "1-2" && !g.edges.empty())) {
      // Find a free patch after resizing, panning or resuming a moved circuit.
      for (Pt offset : {Pt{0, 0}, Pt{0, -110}, Pt{-140, 0}, Pt{0, 110}, Pt{140, 0}, Pt{-240, 0}}) {
        auto p = Pt{cue.drop.x + offset.x, cue.drop.y + offset.y};
        Box r{p.x - 106, p.y - 44, 212, 88};
        if (r.x < 5 || r.x + r.w > w - 5 || r.y < kHeaderHeight + 19 || r.y + r.h > h - 120 ||
            std::any_of(g.nodes.begin(), g.nodes.end(),
                        [&](const Node& n) { return node_bounds(n).overlaps(r); }))
          continue;
        d.round_rect(r.x, r.y, r.w, r.h, 10, {.04f, .39f, .33f, .045f});
        for (int dx : {-1, 1})
          for (int dy : {-1, 1}) {
            Pt corner{p.x + dx * 106, p.y + dy * 44};
            d.stroke({{corner.x - dx * 16, corner.y}, corner, {corner.x, corner.y - dy * 16}}, 1.8f, accent);
          }
        if (!armed && !returning) d.centered(s.text("Drop here", "여기에 놓기"), p, Font::Goal, accent);
        break;
      }
    }
  }
  if (armed) return false;
  auto mark = [&](const Node& n, Side side, int index = 0) {
    auto at = screen(port(n, side, index));
    if (at.y < kHeaderHeight + 21 || at.y > h - 18 || dock_box().has(at)) return;
    const float r = std::max(13.f, float(pin_radius(n) * s.camera.z + 7));
    if (side == Side::Out) {
      d.ring(at.x, at.y, r, 2.2f, accent);
      if (!reduced && quiet) d.ring(at.x, at.y, r + 5 + 5 * wave, 2, {.04f, .39f, .33f, .45f - .28f * wave});
    } else
      draw_input_focus(d, at, r, 1.8f, accent);
  };
  if (guide_actions && cue.change) {
    const auto pin = cue.change->to;
    const auto& start = *g.find(pin.node);
    if (!draft) {
      mark(start, Side::In, pin.index);
      if (cue.to && quiet) {
        const auto a = screen(port(start, Side::In, pin.index));
        const auto b = screen(port(*cue.to, Side::In, cue.input));
        const float dir = b.y > a.y ? 1.f : -1.f;
        const float x = a.x - 21, y = (a.y + b.y) / 2 + dir * (3 + 2 * wave);
        if (x > 8 && y > kHeaderHeight + 14 && y < h - 14 && !dock_box().has({x, y})) {
          d.stroke({{x, y - 10 * dir}, {x, y}}, 1.8f, accent);
          d.stroke({{x - 4, y - 4 * dir}, {x, y}, {x + 4, y - 4 * dir}}, 1.8f, accent);
        }
      }
    } else if (draft->replace == cue.change->id && cue.to && !snap_target)
      mark(*cue.to, Side::In, cue.input);
  } else if (guide_actions && !(draft && draft->replace)) {
    if (cue.from && !draft) mark(*cue.from, Side::Out, cue.output);
    if (cue.to && !snap_target) mark(*cue.to, Side::In, cue.input);
  }
  if (draft && draft->replace) return false;
  if (id == "1-1" && cue.from && cue.to && quiet) {
    auto a = screen(port(*cue.from, Side::Out)), b = screen(port(*cue.to, Side::In));
    if (a.x > 50 && b.x < w - 50 && b.x - a.x > 270 && std::abs(b.y - a.y) < 1 && a.y > 170 && a.y < h - 165 &&
        !(keyboard_focus && focus == "board")) {
      d.centered(s.text("Drag", "잡기"), {a.x, a.y - 60}, Font::Goal, accent);
      d.centered(s.text("Drop", "놓기"), {b.x, b.y - 60}, Font::Goal, accent);
      for (float x = a.x + 35; x < b.x - 41; x += 13) d.disc(x, a.y, 1.65f, {.04f, .39f, .33f, .46f});
      d.stroke({{b.x - 42, b.y - 6}, {b.x - 34, b.y}, {b.x - 42, b.y + 6}}, 2, accent);
      if (!reduced) {
        const float t = std::fmod(elapsed_ms(now, guide_started), 4300.f) / 4300.f;
        const float x = std::lerp(a.x, b.x, smooth((t - .15f) / .55f));
        const float alpha = smooth(t / .08f) * smooth((.87f - t) / .1f);
        d.image("sf:hand.point.up.left.fill", x - 4, a.y + 3, 30, 30, {.04f, .39f, .33f, alpha});
      }
    }
    return false;
  }
  std::optional<Increase> path;
  if (id == "2-1" || id == "2-2") path = increase(g);
  if (id == "2-2" && !path) return false;
  // Follow the split through both outputs, then leave the finished sorter
  // clean for saving and export. Reduced motion goes straight to settled ink.
  float opacity = 1;
  if (id == "2-2" && s.passed()) {
    if (!cascade) return false;
    if (sounded_layer == cascade->last) {
      const float since = last_check ? elapsed_ms(now, pass_hit_ns) : flow_ms - layer_ms * cascade->last;
      opacity = 1 - smooth((since - (last_check ? 480.f : 100.f)) / 420);
    }
  }
  auto label = [&](Pt pt, const std::string& text, Font font, NodeId beside = 0, Color ink = accent) {
    float width = d.text_width(text, font) + 14;
    Box box{pt.x - width / 2, pt.y - 13, width, 26};
    if (box.overlaps(keyboard_hint)) box.y = keyboard_hint.y + (pt.y < keyboard_hint.center().y ? -30 : 30);
    if (box.y < kHeaderHeight + 3 || box.x < 0 || box.x + width > w || box.y + box.h > h || box.overlaps(dock_box())) return false;
    for (const auto& c : controls)
      if (c.box.overlaps(box)) return false;
    for (const auto& n : g.nodes)
      if (n.id != beside && box.overlaps(node_bounds(n))) return false;
    // A new top branch in 2-2 often runs exactly through the old ReLU caption.
    const SDL_FRect area{box.x - 2, box.y - 2, box.w + 4, box.h + 4};
    for (const auto& segment : wires) {
      auto a = screen(segment.a), b = screen(segment.b);
      if (SDL_GetRectAndLineIntersectionFloat(&area, &a.x, &a.y, &b.x, &b.y)) return false;
    }
    ink.a *= opacity;
    d.round_rect(box.x, box.y, width, box.h, 6, {kPaper.r, kPaper.g, kPaper.b, ink.a});
    d.fixed_label(text, box.center(), font, ink);
    return true;
  };
  // Follow the actual signal. Comparing two cases never changes the selected inputs.
  auto arrival = [&](const Node& n) {
    if (!cascade) return 1.f;
    return smooth((flow_ms - layer_ms * cascade->layer.at(n.id) + 45) / 210);
  };
  auto signal_ink = [&](const Node& n) {
    const float t = arrival(n);
    return Color{std::lerp(kMute.r, accent.r, t), std::lerp(kMute.g, accent.g, t), std::lerp(kMute.b, accent.b, t)};
  };
  auto value = [&](const Node* n) { return number(tr.node.at(n->id)); };
  auto input = [&](const Node& n, int i) {
    const auto* edge = g.edge_into({n.id, Side::In, i});
    if (!edge || !tr.wire.contains(edge->id)) return std::string("□");
    const double v = tr.wire.at(edge->id);
    return i == 0 ? number(v) : operand(v);
  };
  for (const Node& n : g.nodes) {
    auto b = node_bounds(n);
    const Pt above{b.center().x, b.y - 22};
    if (n.kind == Kind::Sub && (id == "1-2" || (id == "2-2" && &n != path->difference) ||
                               (id == "3-1" && showing_hint))) {
      std::string formula = s.text("Top − bottom", "위 − 아래");
      if (tr.node.contains(n.id))
        formula = input(n, 0) + " − " + input(n, 1) + " = " + value(&n);
      else if (id == "2-2" && showing_hint && cue.to == &n && !cue.change &&
               (source(g, &n, 0) == path->start || source(g, &n, 1) == path->amount))
        formula = input(n, 0) + " − " + input(n, 1) + " = " + number(s.puzzle.cases[s.sample].target.at("lo"));
      label(above, formula, Font::Mono, 0, id == "2-2" && tr.node.contains(n.id) ? signal_ink(n) : accent);
    } else if (id == "2-1" || id == "2-2") {
      if (n.kind == Kind::Relu && (id == "2-1" || &n == path->amount)) {
        const bool branch = id == "2-2" && showing_hint && cue.control == "part-0";
        const auto name = branch ? s.text("Added ", "더한 양 ") + value(&n) : "ReLU";
        const auto font = branch ? Font::Body : Font::Mono;
        if (!label(above, name, font)) label({above.x, b.y + b.h + 22}, name, font);
        if (branch && quiet) mark(n, Side::Out);
        // Keep the two rows in place during inspection and case changes.
        if (id == "2-1" && path) {
          const auto connected = connection_times.find(plugged);
          std::array<int, 2> cases{s.sample, comparison_case()};
          std::sort(cases.begin(), cases.end());
          for (int i : {0, 1}) {
            const auto& operands = s.puzzle.cases[cases[i]].inputs;
            const double first = operands.at(path->start->name), second = operands.at(path->base->name);
            const double delta = first - second;
            const auto row = number(first) + " − " + operand(second) + " = " + (delta < 0 ? "" : " ") +
                             number(delta) + " → " + number(std::max(0., delta));
            auto ink = cases[i] == s.sample ? accent : kMute;
            if (connected != connection_times.end()) ink.a = smooth(elapsed_ms(now, connected->second) / 180);
            label({above.x, above.y - 55 + 25 * i}, row, Font::Mono, 0, ink);
          }
        }
      }
      if ((n.kind == Kind::Sub || n.kind == Kind::Relu) && tr.node.contains(n.id) &&
          (id == "2-1" || &n == path->amount || &n == path->difference)) {
        auto p = screen(port(n, Side::Out));
        label({p.x, p.y - 36}, value(&n), Font::Constant, n.id, signal_ink(n));
      }
      if (path && &n == path->sum) {
        label(above, value(path->base) + " + " + value(path->amount) + " = " + value(&n), Font::Mono, 0, signal_ink(n));
      } else if (id == "2-1" && n.kind == Kind::Add && !source(g, &n, 0)) {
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
          auto title = pin.label ? pin.port_label() : i ? s.text("Larger", "큰 값") : s.text("Smaller", "작은 값");
          label({p.x, i ? b.y + b.h + 21 : b.y - 21},
                d.fitted_text(title, Font::Body, 105) + "  " + number(it->second), Font::Body);
        }
        ++i;
      }
    }
  }
  return compare;
}
}  // namespace nnc
