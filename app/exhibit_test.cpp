#include <algorithm>
#include <chrono>
#include <cstdio>
#include <stdexcept>

#include "exhibits.hpp"
#include "session.hpp"
using namespace nnc;
void require(bool ok) {
  if (!ok) throw std::runtime_error("Unexpected result");
}

static void bench(const char* name, const Graph& g, const Inputs& in) {
  using Clock = std::chrono::steady_clock;
  auto measure = [](auto run) {
    double sample[41]{};
    for (int k = -5; k < 41; ++k) {
      auto start = Clock::now();
      run();
      if (k >= 0) sample[k] = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    }
    std::sort(sample, sample + 41);
    printf(" %.2f/%.2f", sample[20], sample[38]);
  };
  printf("%s V=%zu E=%zu", name, g.nodes.size(), g.edges.size());
  measure([&] { require(topo_order(g).has_value()); });
  measure([&] { require(!evaluate(g, in).node.empty()); });
  measure([&] { require(wire_cost(g) > 0); });
  puts("");
}

int main(int argc, char** argv) {
  if (argc > 1 && std::string(argv[1]) == "bench") {
    puts("median/p95 us: topo, evaluate, wire_cost");
    for (int count : {64, 256, 1024, 2048}) {
      Graph g;
      g.nodes.push_back({g.next_node++, Kind::Input, "x"});
      for (int i = 0; i < count; ++i) {
        auto id = g.next_node++;
        g.nodes.push_back({id, Kind::AddConst, "", 0, 0, 1});
        g.edges.push_back({g.next_edge++, {id - 1, Side::Out, 0}, {id, Side::In, 0}});
      }
      require(evaluate(g, {{"x", 1}}).node.at(count + 1) == count + 1);
      bench("chain", g, {{"x", 1}});
    }
    for (auto id : {"S-1", "S-2"}) {
      auto g = exhibit::board(id);
      const auto& p = exhibit::level(id);
      bench(id, g, p.cases[0].inputs);
      bench(g.nodes[5].name.c_str(), *g.nodes[5].circuit, p.cases[0].inputs);
    }
    return 0;
  }
  const bool all = argc > 1 && std::string(argv[1]) == "all";
  for (auto id : {"S-1", "S-2"}) {
    auto g = exhibit::board(id);
    const auto& p = exhibit::level(id);
    require(check(g, p).pass);
    int total = 0;
    for (auto [k, n] : part_counts(g)) {
      printf(" k%d=%d", int(k), n);
      total += n;
    }
    printf(" %s ops=%d wires=%d\n", id, total, wire_cost(g));
    for (auto& c : p.cases) {
      for (auto& n : p.output_names) printf(" %s=%.0f", n.c_str(), c.target.at(n));
      puts("");
    }
    fflush(stdout);
    int runs = all ? 32768 : 128;
    for (int i = 0; i < runs; ++i) {
      exhibit::Rows r;
      int bits = (i * 11579) % 32768;
      for (auto& v : r) {
        v = bits & 7;
        bits >>= 3;
      }
      auto c = exhibit::example(id, r);
      auto tr = evaluate(g, c.inputs);
      for (auto [k, v] : c.target)
        if (tr.output.at(k) != v) {
          printf("%s %d %s expected %f\n", id, i, k.c_str(), v);
          return 1;
        }
    }
    printf("%s %d boards OK\n", id, runs);
    fflush(stdout);
  }
}
