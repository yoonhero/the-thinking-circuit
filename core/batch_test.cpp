#include "batch.hpp"
#include <bit>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace nnc;
using Path = BatchJudge::Path;
static void insist(bool ok) {
  if (!ok)
    throw std::runtime_error("BatchJudge mismatch");
}
static bool same(double a, double b) { return std::bit_cast<uint64_t>(a) == std::bit_cast<uint64_t>(b); }
static bool same(std::optional<double> a, std::optional<double> b) {
  return a.has_value() == b.has_value() && (!a || same(*a, *b));
}
template <class M> static void compare(const M &a, const M &b) {
  insist(a.size() == b.size());
  auto j = b.begin();
  for (auto &[k, v] : a) {
    insist(j->first == k && same(v, j->second));
    ++j;
  }
}

static void compare_run(BatchJudge &plan, const Graph &g, std::span<const Case> rows, Path expected) {
  for (bool full : {true, false}) {
    size_t i = 0;
    auto path = plan.run(g, rows, full, [&](const Trace &t) {
      auto ref = evaluate(g, rows[i++].inputs);
      compare(ref.output, t.output);
      if (full) {
        compare(ref.node, t.node);
        compare(ref.ports, t.ports);
        compare(ref.wire, t.wire);
      } else
        insist(t.node.empty() && t.ports.empty() && t.wire.empty());
    });
    insist(i == rows.size() && path == expected);
    if (expected == Path::Prepared)
      expected = Path::Reused;
  }
}

int main() {
  auto child = std::make_shared<Graph>();
  child->nodes = {{1, Kind::Input, "x"}, {2, Kind::MulConst, "", 0, 0, 2.}, {3, Kind::Output, "y"}};
  child->edges = {{1, {1, Side::Out, 0}, {2, Side::In, 0}}, {2, {2, Side::Out, 0}, {3, Side::In, 0}}};
  child->next_node = 4;
  child->next_edge = 3;
  Graph g = *child;
  g.nodes[1].kind = Kind::Circuit;
  g.nodes[1].circuit = child;
  std::vector<Case> rows;
  for (int n = 0; n < 7; ++n) {
    for (double x : {-0., 0., 1., -2., 0x1p-1074, 0x1.fffffffffffffp+1023, HUGE_VAL, -HUGE_VAL, std::nan("")})
      rows.push_back({{{"x", x}}, {}});
    rows.emplace_back();
  }
  BatchJudge plan;
  compare_run(plan, g, std::span(rows).first(1), Path::Judge);
  compare_run(plan, g, rows, Path::Prepared);
  g.nodes.front().x = 10;
  g.nodes[0].color = 1;
  g.nodes.back().label = "custom";
  g.edges[0].bends.push_back({1, 2});
  child->nodes[1].constant = -3;
  compare_run(plan, g, rows, Path::Reused);
  child->nodes[1].kind = Kind::AddConst;
  compare_run(plan, g, rows, Path::Prepared);
  auto revision = apply_revision(g, 2, *child, 2);
  insist(revision.has_value());
  compare_run(plan, *revision, rows, Path::Prepared);
  History h(*revision);
  insist(h.apply(disconnect(h.now(), 1)) == Error::None);
  compare_run(plan, h.now(), rows, Path::Prepared);
  insist(h.undo());
  compare_run(plan, h.now(), rows, Path::Prepared);
  insist(h.redo());
  compare_run(plan, h.now(), rows, Path::Prepared);
  auto dup = g;
  dup.nodes[0].id = 2;
  compare_run(plan, dup, rows, Path::Judge);
  auto cycle = g;
  cycle.edges[0].from.node = 2;
  compare_run(plan, cycle, rows, Path::Judge);
  compare_run(plan, g, rows, Path::Prepared);
  auto copy = plan;
  compare_run(copy, g, rows, Path::Prepared);
  compare_run(plan, g, rows, Path::Reused);
  std::cout << "batch reuse, nested inputs, constants, revision, undo, fallback, exact traces OK\n";
}
