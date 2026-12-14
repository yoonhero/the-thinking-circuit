// 전체 검사 벤치마크: 퍼즐 2-2 정답(노드 8: 입출력 4, 부품 4)과 노드 200 회로에서 check() 한 번의 시간.
// 목표: 첫 반례 표시 ≤ 50 ms (docs/research/tech-stack.md §4). 이 벤치는 그중 코어 판정 몫만 잰다.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

#include "judge.hpp"

using namespace nnc;

static Graph sort2_right(const Puzzle& p) {
  Graph g = make_board(p);
  NodeId a = io_node(g, "a"), b = io_node(g, "b"), lo = io_node(g, "lo"), hi = io_node(g, "hi");
  auto put = [&](Kind k) { auto e = add_node(g, k, 0, 0); g = e.graph; return e.id; };
  auto w = [&](NodeId f, NodeId t, int i) { g = connect(g, {f, Side::Out, 0}, {t, Side::In, i}).graph; };
  NodeId s1 = put(Kind::Sub), r1 = put(Kind::Relu), add = put(Kind::Add), s2 = put(Kind::Sub);
  w(a, s1, 0); w(b, s1, 1); w(s1, r1, 0); w(b, add, 0); w(r1, add, 1); w(add, hi, 0); w(a, s2, 0); w(r1, s2, 1); w(s2, lo, 0);
  return g;
}

// 노드 200: 입력 2, 출력 2, 연산 196. 앞의 두 값을 더하거나 빼고 ReLU를 섞은 사슬
static Graph chain200(const Puzzle& p) {
  Graph g = make_board(p);
  std::vector<NodeId> v{io_node(g, "a"), io_node(g, "b")};
  for (int i = 0; i < 196; ++i) {
    Kind k = i % 3 == 0 ? Kind::Add : i % 3 == 1 ? Kind::Sub : Kind::Relu;
    auto e = add_node(g, k, 0, 0);
    g = e.graph;
    NodeId n = e.id;
    g = connect(g, {v[v.size() - 1], Side::Out, 0}, {n, Side::In, 0}).graph;
    if (k != Kind::Relu) g = connect(g, {v[v.size() - 2], Side::Out, 0}, {n, Side::In, 1}).graph;
    v.push_back(n);
  }
  g = connect(g, {v[v.size() - 1], Side::Out, 0}, {io_node(g, "lo"), Side::In, 0}).graph;
  g = connect(g, {v[v.size() - 2], Side::Out, 0}, {io_node(g, "hi"), Side::In, 0}).graph;
  return g;
}

static void run(const char* name, const Graph& g, Puzzle p) {
  p.part_limit = {{Kind::Add, 1000}, {Kind::Sub, 1000}, {Kind::Relu, 1000}};
  p.max_edges = 1000;
  std::vector<double> us;
  volatile int sink = 0;
  for (int i = 0; i < 2000; ++i) {
    auto t0 = std::chrono::steady_clock::now();
    Verdict v = check(g, p);
    auto t1 = std::chrono::steady_clock::now();
    sink = sink + v.passed;
    us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
  }
  std::sort(us.begin(), us.end());
  std::printf("%-12s nodes=%zu edges=%zu cases=%zu  p50=%.1f us  p99=%.1f us  max=%.1f us\n", name, g.nodes.size(),
              g.edges.size(), p.cases.size(), us[us.size() / 2], us[us.size() * 99 / 100], us.back());
}

int main() {
  Puzzle p = sort2();
  run("sort2", sort2_right(p), p);
  run("chain200", chain200(p), p);
}
