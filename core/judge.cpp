#include "judge.hpp"
#include "batch.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

namespace nnc {

Trace evaluate(const Graph& g, const Inputs& inputs) {
  Trace t;
  auto order = topo_order(g);
  if (!order)
    return t;  // 편집 규칙상 생기지 않는다

  std::unordered_map<NodeId, const Node*> by_id;
  for (const auto& n : g.nodes)
    by_id[n.id] = &n;
  // 입력 단자 → 들어오는 선
  std::unordered_map<NodeId, std::vector<const Edge*>> into;
  for (const auto& e : g.edges)
    into[e.to.node].push_back(&e);

  auto arg = [&](NodeId id, int port) -> std::optional<double> {
    for (const Edge* e : into[id])
      if (e->to.index == port) {
        auto it = t.ports.find({e->from.node, e->from.index});
        if (it == t.ports.end())
          return std::nullopt;
        return it->second;
      }
    return std::nullopt;
  };

  for (NodeId id : *order) {
    const Node& n = *by_id[id];
    std::optional<double> v;
    switch (n.kind) {
      case Kind::Input: {
        auto it = inputs.find(n.name);
        if (it != inputs.end())
          v = it->second;
        break;
      }
      case Kind::MulConst:
        if (auto x = arg(id, 0))
          v = *x * n.constant;
        break;
      case Kind::AddConst:
        if (auto x = arg(id, 0))
          v = *x + n.constant;
        break;
      case Kind::Circuit: {
        if (!n.circuit)
          break;
        Inputs values;
        int i = 0;
        for (const auto& child : n.circuit->nodes)
          if (child.kind == Kind::Input) {
            if (auto x = arg(id, i++))
              values[child.name] = *x;
          }
        auto inner = evaluate(*n.circuit, values);
        i = 0;
        for (const auto& child : n.circuit->nodes)
          if (child.kind == Kind::Output) {
            if (auto x = inner.output[child.name])
              t.ports[{id, i}] = *x;
            ++i;
          }
        break;
      }
      case Kind::Output:
        v = arg(id, 0);
        break;
      case Kind::Relu:
        if (auto x = arg(id, 0))
          v = std::max(0.0, *x);
        break;
      case Kind::Add:
        if (auto x = arg(id, 0), y = arg(id, 1); x && y)
          v = *x + *y;
        break;
      case Kind::Sub:
        if (auto x = arg(id, 0), y = arg(id, 1); x && y)
          v = *x - *y;
        break;
    }
    if (v) {
      t.node[id] = *v;
      t.ports[{id, 0}] = *v;
    }
    if (n.kind == Kind::Output)
      t.output[n.name] = v;
  }
  for (const auto& e : g.edges)
    if (auto it = t.ports.find({e.from.node, e.from.index}); it != t.ports.end())
      t.wire[e.id] = it->second;
  return t;
}

static LimitError stock(const Puzzle& p, const Graph& board) {
  int comparators = 0, subtractors = 0;
  for (const Node& n : board.nodes) {
    if (n.kind == Kind::Input || n.kind == Kind::Output) continue;
    if (!p.sorters) {
      if (n.kind == Kind::Circuit && p.introductory())
        return LimitError::ForbiddenPart;
      continue;
    }
    if (p.id == "3-1" && n.kind == Kind::Sub) {
      if (++subtractors > 1) return LimitError::TooManyParts;
      continue;
    }
    if (n.kind != Kind::Circuit || !n.circuit || !is_compare_swap(*n.circuit))
      return LimitError::ForbiddenPart;
    if (++comparators > p.sorters) return LimitError::TooManyParts;
  }
  return LimitError::None;
}

std::string stock_error(const Puzzle& p, const Graph& board, Language language) {
  auto error = stock(p, board);
  if (error == LimitError::None) return {};
  if (!p.sorters) return localized(language, "Use only the parts in the tray.", "이 문제에서는 기본 조각만 사용할 수 있어요.");
  if (p.id == "3-1") return localized(language, "Use one saved sorter and one subtractor.", "보관한 정렬기와 빼기를 하나씩만 쓸 수 있어요.");
  switch (error) {
    case LimitError::ForbiddenPart: return localized(language, "Use a circuit that puts the smaller number first.", "두 수를 작은 값·큰 값 순서로 내보내는 회로만 쓸 수 있어요.");
    case LimitError::TooManyParts: return localized(language, "You can use up to three sorters.", "비교 회로는 세 개까지 놓을 수 있어요.");
    default: return {};
  }
}

bool Puzzle::matches(double actual, double target) const {
  return std::isfinite(actual) && std::fabs(actual - target) <= tolerance;
}

Verdict check(const Graph& g, const Puzzle& p, BatchJudge* batch) {
  Verdict v;
  v.edges = wire_cost(g);
  const auto used = part_counts(g);
  for (auto [kind, count] : used) {
    auto it = p.part_limit.find(kind);
    if (it == p.part_limit.end())
      v.limit_errors.push_back({LimitError::ForbiddenPart, kind});
    else if (count > it->second)
      v.limit_errors.push_back({LimitError::TooManyParts, kind});
  }
  if (v.edges > p.max_edges)
    v.limit_errors.push_back({LimitError::TooManyEdges, Kind::Input});
  if (auto error = stock(p, g); error != LimitError::None)
    v.limit_errors.push_back({error, Kind::Circuit});

  auto grade = [&](const Trace& t) {
    const auto i = v.cases.size();
    const Case& c = p.cases[i];
    CaseResult r;
    r.pass = true;
    for (const auto& name : p.output_names) {
      OutputResult o;
      o.target = c.target.at(name);
      auto it = t.output.find(name);
      if (it != t.output.end())
        o.actual = it->second;
      o.pass = o.actual && p.matches(*o.actual, o.target);
      if (!o.actual)
        r.waiting = true;
      r.pass = r.pass && o.pass;
      r.outputs[name] = o;
    }
    if (r.pass)
      ++v.passed;
    else if (!r.waiting && !v.first_counterexample)
      v.first_counterexample = static_cast<int>(i);
    v.cases.push_back(std::move(r));
  };
  if (batch && BatchJudge::eligible(p.cases.size()))
    batch->run(g, p.cases, false, grade);
  else
    for (const auto& c : p.cases) grade(evaluate(g, c.inputs));
  v.pass = v.passed == static_cast<int>(p.cases.size()) && v.limit_errors.empty();
  return v;
}

Graph make_board(const Puzzle& p) {
  Graph g;
  double y = 0;
  for (const auto& n : p.input_names) {
    g = add_node(g, Kind::Input, 0, y, n).graph;
    y += 250;
  }
  y = 0;
  for (const auto& n : p.output_names) {
    g = add_node(g, Kind::Output, 1100, y, n).graph;
    y += 190;
  }
  return g;
}

NodeId io_node(const Graph& g, const std::string& name) {
  for (const auto& n : g.nodes)
    if ((n.kind == Kind::Input || n.kind == Kind::Output) && n.name == name)
      return n.id;
  return 0;
}

Puzzle sort2() {
  Puzzle p;
  p.id = "2-2";
  p.titles = {"Sort Two", "두 칸 정렬기"};
  p.next = "3-1";
  p.tray = {Kind::Sub, Kind::Add, Kind::Relu};
  p.input_names = {"a", "b"};
  p.output_names = {"lo", "hi"};
  const double rows[6][4] = {{3, 1, 1, 3},   {1, 3, 1, 3},     {2, 2, 2, 2},
                             {-1, 4, -1, 4}, {-3, -1, -3, -1}, {0.5, -2, -2, 0.5}};
  for (const auto& r : rows)
    p.cases.push_back({{{"a", r[0]}, {"b", r[1]}}, {{"lo", r[2]}, {"hi", r[3]}}});
  p.part_limit = {{Kind::Sub, 2}, {Kind::Add, 1}, {Kind::Relu, 2}};
  p.max_edges = 10;
  return p;
}

bool is_compare_swap(const Graph& definition) {
  std::vector<std::string> inputs, outputs;
  for (const Node& n : definition.nodes) {
    if (n.kind == Kind::Input) inputs.push_back(n.name);
    if (n.kind == Kind::Output) outputs.push_back(n.name);
  }
  if (inputs.size() != 2 || outputs.size() != 2 || inputs[0] == inputs[1] || outputs[0] == outputs[1])
    return false;
  auto spec = sort2();
  for (Case& c : spec.cases) {
    c.inputs = {{inputs[0], c.inputs.at("a")}, {inputs[1], c.inputs.at("b")}};
    c.target = {{outputs[0], c.target.at("lo")}, {outputs[1], c.target.at("hi")}};
  }
  spec.input_names = std::move(inputs);
  spec.output_names = std::move(outputs);
  return check(definition, spec).pass;
}

Puzzle sort3() {
  Puzzle p;
  p.id = "2-3";
  p.titles = {"Sort Three", "세 칸 정렬기"};
  p.sorters = kSort3Comparators;
  p.input_names = {"a", "b", "c"};
  p.output_names = {"x1", "x2", "x3"};
  // Keep a tie, but also let b be the unique minimum. Otherwise comparing
  // a with c first and sending their minimum straight to x1 passes every case.
  const double inputs[][3] = {{1, 2, 3}, {1, 3, 2}, {3, 2, 1}, {2, 3, 1}, {2, 1, 2}, {-1, .5, -4}};
  for (const auto& row : inputs) {
    std::array<double, 3> sorted{row[0], row[1], row[2]};
    std::sort(sorted.begin(), sorted.end());
    p.cases.push_back({{{"a", row[0]}, {"b", row[1]}, {"c", row[2]}},
                       {{"x1", sorted[0]}, {"x2", sorted[1]}, {"x3", sorted[2]}}});
  }
  auto comparator = sort2();
  for (auto [kind, limit] : comparator.part_limit) p.part_limit[kind] = kSort3Comparators * limit;
  // Expanded cost: each snapshot contributes its internal wires and input fan-outs.
  // Its two terminal output leads are replaced by the three final board output leads.
  p.max_edges = kSort3Comparators * (comparator.max_edges - int(comparator.output_names.size())) +
                int(p.output_names.size());
  return p;
}

Puzzle neuron() {
  Puzzle p;
  p.id = "1-3";
  p.titles = {"Slope and Cutoff", "문턱과 기울기"};
  p.tray = {Kind::MulConst, Kind::AddConst, Kind::Relu};
  p.input_names = {"x"};
  p.output_names = {"y"};
  // Two points above the cutoff distinguish the slope from a shifted ReLU.
  for (double x : {-1., 0., 1., 2., 3.})
    p.cases.push_back({{{"x", x}}, {{"y", std::max(0., 1.5 * x - 2.)}}});
  p.part_limit = {{Kind::MulConst, 1}, {Kind::AddConst, 1}, {Kind::Relu, 1}};
  p.max_edges = 4;
  return p;
}

static Puzzle signal() {
  Puzzle p;
  p.id = "1-1";
  p.titles = {"One Wire", "전선 한 가닥"};
  p.next = "1-2";
  p.input_names = {"x"};
  p.output_names = {"y"};
  for (double x : {3., 0., -2.}) p.cases.push_back({{{"x", x}}, {{"y", x}}});
  p.max_edges = 1;
  return p;
}
static Puzzle difference() {
  Puzzle p;
  p.id = "1-2";
  p.titles = {"Subtraction", "빼는 순서"};
  p.next = "2-1";
  p.input_names = {"a", "b"};
  p.output_names = {"d"};
  for (auto [a, b] : {std::pair{3., 1.}, std::pair{1., 3.}, std::pair{2., 2.}})
    p.cases.push_back({{{"a", a}, {"b", b}}, {{"d", a - b}}});
  p.tray = {Kind::Sub};
  p.part_limit = {{Kind::Sub, 1}};
  p.max_edges = 3;
  return p;
}
static Puzzle maximum() {
  Puzzle p = sort2();
  p.id = "2-1";
  p.titles = {"Larger of Two", "큰 수 고르기"};
  p.next = "2-2";
  p.output_names = {"hi"};
  for (auto& c : p.cases) c.target.erase("lo");
  p.part_limit[Kind::Sub] = p.part_limit[Kind::Relu] = 1;
  p.max_edges = 6;
  return p;
}
static Puzzle unequal() {
  Puzzle p;
  p.id = "3-1";
  p.titles = {"XOR", "XOR"};
  p.sorters = 1;
  p.tray = {Kind::Sub};
  p.input_names = {"x", "y"};
  p.output_names = {"out"};
  for (int x : {0, 1})
    for (int y : {0, 1})
      p.cases.push_back({{{"x", double(x)}, {"y", double(y)}}, {{"out", double(x ^ y)}}});
  auto sorter = sort2();
  p.part_limit = sorter.part_limit;
  ++p.part_limit[Kind::Sub];
  p.max_edges = sorter.max_edges - 2 + 3;
  return p;
}
const std::vector<Puzzle>& campaign() {
  static const std::vector<Puzzle> puzzles = {signal(), difference(), maximum(), sort2(), unequal(), neuron(), sort3()};
  return puzzles;
}
const Puzzle& puzzle_for(const std::string& id) {
  for (const auto& p : campaign()) if (p.id == id) return p;
  throw std::runtime_error("Unknown stage");
}
}  // namespace nnc
