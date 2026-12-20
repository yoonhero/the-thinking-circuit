// 평가·판정 고정 테스트: 퍼즐 2-2의 정답, 오답, 수정 (plans/first-playable.md §1, §5 조건 1~4).
#include <cmath>
#include <cstdio>
#include <limits>

#include "judge.hpp"

using namespace nnc;

static int g_fail = 0;
#define CHECK(cond)                                               \
  do {                                                            \
    if (!(cond)) {                                                \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
      ++g_fail;                                                   \
    }                                                             \
  } while (0)

static PortRef out(NodeId n) { return {n, Side::Out, 0}; }
static PortRef in(NodeId n, int i = 0) { return {n, Side::In, i}; }
static NodeId put(Graph& g, Kind k) {
  auto e = add_node(g, k, 0, 0);
  g = e.graph;
  return e.id;
}
static void wire(Graph& g, PortRef f, PortRef t) {
  auto e = connect(g, f, t);
  CHECK(e.ok());
  g = e.graph;
}
static bool near(std::optional<double> v, double x) { return v && std::fabs(*v - x) < 1e-12; }

struct Built {
  Graph g;
  NodeId a, b, lo, hi, s1, r1, add, s2, rb = 0;
};

// lo = a − R(a − b) 와 hi 의 오른쪽 입력 R(a − b) 까지는 정답·오답이 같다
static Built common() {
  Puzzle p = sort2();
  Built x;
  x.g = make_board(p);
  x.a = io_node(x.g, "a");
  x.b = io_node(x.g, "b");
  x.lo = io_node(x.g, "lo");
  x.hi = io_node(x.g, "hi");
  x.s1 = put(x.g, Kind::Sub);
  x.r1 = put(x.g, Kind::Relu);
  x.add = put(x.g, Kind::Add);
  x.s2 = put(x.g, Kind::Sub);
  wire(x.g, out(x.a), in(x.s1, 0));
  wire(x.g, out(x.b), in(x.s1, 1));
  wire(x.g, out(x.s1), in(x.r1));
  wire(x.g, out(x.r1), in(x.add, 1));
  wire(x.g, out(x.add), in(x.hi));
  wire(x.g, out(x.a), in(x.s2, 0));
  wire(x.g, out(x.r1), in(x.s2, 1));
  wire(x.g, out(x.s2), in(x.lo));
  return x;
}
static Built right() {
  Built x = common();
  wire(x.g, out(x.b), in(x.add, 0));
  return x;
}
static Built wrong() {
  Built x = common();
  x.rb = put(x.g, Kind::Relu);
  wire(x.g, out(x.b), in(x.rb));
  wire(x.g, out(x.rb), in(x.add, 0));
  return x;
}

static void test_empty_board_waits() {
  Puzzle p = sort2();
  Verdict v = check(make_board(p), p);
  CHECK(!v.pass);
  CHECK(v.passed == 0);
  CHECK(!v.first_counterexample);  // 연결 대기는 반례가 아니다
  CHECK(v.cases[0].waiting);
}

static void test_right() {
  Puzzle p = sort2();
  Built x = right();
  Verdict v = check(x.g, p);
  CHECK(v.pass);
  CHECK(v.passed == 6);
  CHECK(v.edges == 9);
  CHECK(!v.first_counterexample);
  CHECK(v.limit_errors.empty());
}

static void test_wrong() {
  Puzzle p = sort2();
  Built x = wrong();
  Verdict v = check(x.g, p);
  CHECK(!v.pass);
  CHECK(v.passed == 4);
  CHECK(v.edges == 10);
  CHECK(v.limit_errors.empty());                                  // 한도 안의 오답
  CHECK(v.first_counterexample && *v.first_counterexample == 4);  // 사례 5
  CHECK(near(v.cases[4].outputs["hi"].actual, 0));
  CHECK(v.cases[4].outputs["hi"].target == -1);
  CHECK(v.cases[4].outputs["lo"].pass);  // lo는 맞다
  CHECK(near(v.cases[5].outputs["hi"].actual, 2.5));
  CHECK(!v.cases[5].pass);
  for (int i = 0; i < 4; ++i)
    CHECK(v.cases[i].pass);

  // 사례 5에서 탐침할 선 값: R(b) 출력선은 0, b → R(b) 선은 −1
  Trace t = evaluate(x.g, p.cases[4].inputs);
  const Edge* rb_out = x.g.edge_into(in(x.add, 0));
  const Edge* b_in = x.g.edge_into(in(x.rb));
  CHECK(rb_out && near(t.wire[rb_out->id], 0));
  CHECK(b_in && near(t.wire[b_in->id], -1));
  CHECK(near(t.node[x.r1], 0));  // R(a − b) = R(−2) = 0
}

static void test_fix() {
  Puzzle p = sort2();
  Built x = wrong();
  auto removed = remove_node(x.g, x.rb);
  CHECK(removed.ok());
  Verdict mid = check(removed.graph, p);
  CHECK(mid.edges == 8);
  CHECK(mid.passed == 0);  // hi가 연결 대기
  CHECK(!mid.first_counterexample);
  auto fixed = connect(removed.graph, out(x.b), in(x.add, 0));
  CHECK(fixed.ok());
  Verdict v = check(fixed.graph, p);
  CHECK(v.pass);
  CHECK(v.passed == 6);
  CHECK(v.edges == 9);
  CHECK(near(v.cases[4].outputs["hi"].actual, -1));
  CHECK(near(v.cases[5].outputs["hi"].actual, 0.5));
}

static void test_limits() {
  Puzzle p = sort2();
  Built x = right();
  put(x.g, Kind::Relu);
  put(x.g, Kind::Relu);  // ReLU 3개 > 2
  Verdict v = check(x.g, p);
  CHECK(!v.pass);
  CHECK(v.passed == 6);  // 사례는 다 맞아도 한도 때문에 실패
  CHECK(v.limit_errors.size() == 1 && v.limit_errors[0].first == LimitError::TooManyParts);
  Puzzle q = p;
  q.part_limit.erase(Kind::Add);
  CHECK(check(right().g, q).limit_errors[0].first == LimitError::ForbiddenPart);
  q = p;
  q.max_edges = 8;
  CHECK(check(right().g, q).limit_errors[0].first == LimitError::TooManyEdges);
}

static void test_tolerance() {
  Puzzle p = sort2();
  p.cases = {{{{"a", 1}, {"b", 0}}, {{"lo", 0.0005}, {"hi", 1.001}}}};
  CHECK(check(right().g, p).pass);  // 0.0005, 0.001 차이는 통과
  p.cases[0].target["hi"] = 1.0011;
  CHECK(!check(right().g, p).pass);
  p.tolerance = 0.002;
  CHECK(check(right().g, p).pass);
  CHECK(!p.matches(std::numeric_limits<double>::infinity(), 1.0));
}

static Graph wrap(const Graph& inner) {
  Graph g = make_board(sort2());
  auto id = put(g, Kind::Circuit);
  g.nodes.back().circuit = std::make_shared<const Graph>(inner);
  wire(g, out(1), in(id, 0));
  wire(g, out(2), in(id, 1));
  wire(g, {id, Side::Out, 0}, in(3));
  wire(g, {id, Side::Out, 1}, in(4));
  return g;
}
static void test_saved_circuits() {
  auto g = right().g;
  for (int depth = 0; depth < 3; ++depth) {
    auto folded = wrap(g);
    CHECK(folded.edges.size() == 4);
    CHECK(wire_cost(folded) == 9);
    CHECK(part_counts(g) == part_counts(folded));
    CHECK(check(folded, sort2()).passed == 6);
    auto t = evaluate(folded, {{"a", -3}, {"b", -1}});
    CHECK(t.output.at("lo") == -3);
    CHECK(t.output.at("hi") == -1);
    g = std::move(folded);
  }
  g.edges.back().bends.push_back({30, 52, true});
  auto moved = move_node(g, g.nodes.back().id, 800, 200).graph;
  moved.edges.back().axis = true;
  CHECK(same_circuit(g, moved));
  CHECK(!same_circuit(g, disconnect(moved, moved.edges.front().id).graph));
}

static void test_sort3_reuse() {
  const Puzzle p = puzzle_for("2-3");
  CHECK(p.input_names == std::vector<std::string>({"a", "b", "c"}));
  CHECK(p.output_names == std::vector<std::string>({"x1", "x2", "x3"}));
  auto saved = right().g;
  // Extracted circuits can have different evaluator bindings; placement uses slot order.
  for (Node& n : saved.nodes) {
    if (n.kind == Kind::Input || n.kind == Kind::Output) n.name = "단자" + std::to_string(n.id);
  }
  saved.nodes[2].label = "작은 값";
  CHECK(is_compare_swap(saved));
  CHECK(!is_compare_swap(wrong().g));
  CHECK(!is_compare_swap(make_board(neuron())));
  auto reversed = saved;
  std::swap(reversed.nodes[2], reversed.nodes[3]);
  CHECK(!is_compare_swap(reversed));
  auto expensive = saved;
  put(expensive, Kind::MulConst);
  CHECK(!is_compare_swap(expensive));

  auto g = make_board(p);
  auto compare = [&](PortRef lhs, PortRef rhs) {
    auto id = put(g, Kind::Circuit);
    auto& chip = g.nodes.back();
    chip.name = "앞뒤 고르기";
    chip.circuit = std::make_shared<const Graph>(saved);
    wire(g, lhs, in(id, 0));
    wire(g, rhs, in(id, 1));
    return std::pair{out(id), PortRef{id, Side::Out, 1}};
  };
  auto [lo, hi] = compare(out(io_node(g, "a")), out(io_node(g, "b")));
  auto [middle, largest] = compare(hi, out(io_node(g, "c")));
  PortRef x1 = in(io_node(g, "x1")), x2 = in(io_node(g, "x2")), x3 = in(io_node(g, "x3"));
  wire(g, largest, x3);
  Graph partial = g;
  wire(partial, lo, x1);
  wire(partial, middle, x2);
  auto attempt = check(partial, p);
  CHECK(!attempt.pass && attempt.passed == 3 && attempt.first_counterexample == 2);
  CHECK(near(attempt.cases.at(2).outputs.at("x1").actual, 2));
  CHECK(near(attempt.cases.at(2).outputs.at("x2").actual, 1));
  // Skipping the last comparison must fail no matter which pair goes first.
  auto other = partial;
  auto b = io_node(other, "b"), c = io_node(other, "c");
  for (auto& edge : other.edges) {
    if (edge.from.node == b) edge.from.node = c;
    else if (edge.from.node == c) edge.from.node = b;
  }
  const auto missed = check(other, p);
  CHECK(!missed.pass && missed.passed == 5 && missed.first_counterexample == 4);
  CHECK(near(missed.cases.at(4).outputs.at("x1").actual, 2));
  CHECK(missed.cases.at(4).outputs.at("x1").target == 1);

  auto [smallest, second] = compare(lo, middle);
  wire(g, smallest, x1);
  wire(g, second, x2);
  auto v = check(g, p);
  CHECK(v.pass && v.passed == 6 && v.limit_errors.empty());
  CHECK(g.edges.size() == 9 && v.edges == 24);
  CHECK(near(v.cases.at(4).outputs.at("x3").actual, 2));
  CHECK(near(v.cases.at(5).outputs.at("x1").actual, -4));
  CHECK(near(v.cases.at(5).outputs.at("x3").actual, .5));

  // An idempotent second ReLU uses all ten legal wires. Nesting does not change its cost.
  auto full = right();
  EdgeId before_relu = full.g.edge_into(in(full.r1))->id;
  full.g = disconnect(full.g, before_relu).graph;
  auto second_relu = put(full.g, Kind::Relu);
  wire(full.g, out(full.s1), in(second_relu));
  wire(full.g, out(second_relu), in(full.r1));
  auto nested = std::make_shared<const Graph>(wrap(full.g));
  CHECK(wire_cost(*nested) == sort2().max_edges && is_compare_swap(*nested));
  auto at_limit = g;
  for (Node& n : at_limit.nodes)
    if (n.kind == Kind::Circuit) n.circuit = nested;
  auto full_verdict = check(at_limit, p);
  CHECK(at_limit.edges.size() == 9 && p.max_edges == 27);
  CHECK(full_verdict.edges == p.max_edges && full_verdict.pass);

  auto loose = g;
  put(loose, Kind::Relu); // Spare expanded ReLU budget cannot buy a loose primitive.
  CHECK(!check(loose, p).pass && !stock_error(p, loose, Language::English).empty());
  auto fourth = put(g, Kind::Circuit);
  CHECK(fourth != 0);
  g.nodes.back().circuit = std::make_shared<const Graph>(saved);
  CHECK(!check(g, p).pass && !stock_error(p, g, Language::English).empty());
  CHECK(stock_error(p, partial, Language::English).empty());
}
static void test_campaign() {
  CHECK(campaign().size() == 7 && campaign().front().id == "1-1");
  for (const auto& puzzle : campaign()) {
    CHECK(!puzzle.title(Language::English).empty() && !puzzle.title(Language::Korean).empty() && !check(make_board(puzzle), puzzle).pass);
    if (!puzzle.next.empty()) CHECK(!puzzle_for(puzzle.next).cases.empty());
  }
  auto spec = puzzle_for("3-1");
  auto g = make_board(spec);
  auto sorter = put(g, Kind::Circuit);
  auto full = right();
  full.g = disconnect(full.g, full.g.edge_into(in(full.r1))->id).graph;
  auto extra = put(full.g, Kind::Relu);
  wire(full.g, out(full.s1), in(extra));
  wire(full.g, out(extra), in(full.r1));
  CHECK(is_compare_swap(full.g) && wire_cost(full.g) == 10);
  g.nodes.back().circuit = std::make_shared<const Graph>(full.g);
  wire(g, out(io_node(g, "x")), in(sorter));
  wire(g, out(io_node(g, "y")), in(sorter, 1));
  auto diff = put(g, Kind::Sub);
  wire(g, {sorter, Side::Out, 1}, in(diff));
  wire(g, out(sorter), in(diff, 1));
  wire(g, out(diff), in(io_node(g, "out")));
  auto v = check(g, spec);
  CHECK(v.pass && v.edges == 11 && v.passed == 4);
  auto bypass = make_board(spec);
  auto packaged = put(bypass, Kind::Circuit);
  bypass.nodes.back().circuit = std::make_shared<const Graph>(g);
  wire(bypass, out(io_node(bypass, "x")), in(packaged));
  wire(bypass, out(io_node(bypass, "y")), in(packaged, 1));
  wire(bypass, out(packaged), in(io_node(bypass, "out")));
  auto invalid = check(bypass, spec);
  CHECK(!invalid.pass && invalid.passed == 4 && !invalid.limit_errors.empty());
  for (auto k : {Kind::Sub, Kind::Add, Kind::Relu, Kind::Circuit}) {
    auto trial = g;
    put(trial, k);
    if (k == Kind::Circuit) trial.nodes.back().circuit = std::make_shared<const Graph>(full.g);
    CHECK(!stock_error(spec, trial, Language::English).empty() && !check(trial, spec).pass);
  }
  auto first = puzzle_for("1-1");
  auto pass = make_board(first);
  wire(pass, out(io_node(pass, "x")), in(io_node(pass, "y")));
  CHECK(check(pass, first).pass);
  auto copied = make_board(first);
  auto duplicate = put(copied, Kind::Circuit);
  copied.nodes.back().circuit = std::make_shared<const Graph>(pass);
  wire(copied, out(io_node(copied, "x")), in(duplicate));
  wire(copied, out(duplicate), in(io_node(copied, "y")));
  CHECK(!check(copied, first).pass);
}
static void test_constants() {
  auto p = neuron();
  auto g = make_board(p);
  auto mul = put(g, Kind::MulConst), add = put(g, Kind::AddConst), relu = put(g, Kind::Relu);
  CHECK(g.find(mul)->constant == 1 && g.find(add)->constant == 0);
  wire(g, out(1), in(mul));
  wire(g, out(mul), in(add));
  wire(g, out(add), in(relu));
  wire(g, out(relu), in(2));
  auto edited = g;
  edited.nodes[2].constant = 1.5;
  edited.nodes[3].constant = -2;
  CHECK(!same_circuit(g, edited));
  CHECK(check(edited, p).pass);
  CHECK(check(edited, p).passed == 5);
  auto shifted = remove_node(edited, mul).graph;
  wire(shifted, out(1), in(add));
  for (Node& n : shifted.nodes)
    if (n.id == add) n.constant = -1;
  const auto missed = check(shifted, p);
  CHECK(!missed.pass && missed.passed == 4 && missed.first_counterexample == 4);
  CHECK(near(missed.cases.at(4).outputs.at("y").actual, 2));
  CHECK(missed.cases.at(4).outputs.at("y").target == 2.5);
}

int main() {
  test_campaign();
  test_sort3_reuse();
  test_saved_circuits();
  test_constants();
  test_empty_board_waits();
  test_right();
  test_wrong();
  test_fix();
  test_limits();
  test_tolerance();
  std::printf("judge_test: %s\n", g_fail ? "FAIL" : "PASS");
  return g_fail ? 1 : 0;
}
