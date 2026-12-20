#include "exhibits.hpp"

#include <algorithm>
#include <bit>
#include <stdexcept>

namespace nnc::exhibit {
namespace {
using Pin = PortRef;
using Pins = std::vector<Pin>;
using Chip = std::shared_ptr<const Graph>;
std::string row(int i) { return "r" + std::to_string(i + 1); }

// Construction only. There are no new evaluator operations or procedural output nodes.
// Append in topological order. Session decoding validates every stored pin and wire.
struct Net {
  Graph g;
  std::vector<int> depth{0};
  std::map<int, int> lane;
  Pin put(Kind k, const Pins& args, std::string name = {}, double value = 0, Chip chip = {}) {
    const auto id = g.next_node++;
    int column = 0, port = 0;
    for (auto p : args) {
      column = std::max(column, depth.at(p.node) + 1);
      g.edges.push_back({g.next_edge++, p, {id, Side::In, port++}});
    }
    depth.push_back(column);
    Node n{id, k, std::move(name), 240. * column, 150. * lane[column]++, value};
    n.circuit = std::move(chip);
    if (input_count(n) != port) throw std::logic_error("Bad chip arity");
    g.nodes.push_back(std::move(n));
    return {id, Side::Out, 0};
  }
  Pin input(std::string name) { return put(Kind::Input, {}, name); }
  void output(Pin p, std::string name) { put(Kind::Output, {p}, name); }
  Pins chip(Chip c, const Pins& args, std::string name) {
    auto p = put(Kind::Circuit, args, name, 0, c);
    Pins result;
    for (int i = 0, n = output_count(g.nodes.back()); i < n; ++i) result.push_back({p.node, Side::Out, i});
    return result;
  }
  Pin add(Pin a, Pin b) { return put(Kind::Add, {a, b}); }
  Pin sub(Pin a, Pin b) { return put(Kind::Sub, {a, b}); }
  Pin bias(Pin a, int b) { return put(Kind::AddConst, {a}, {}, b); }
  Pin mul(Pin a, int b) { return put(Kind::MulConst, {a}, {}, b); }
  Pin relu(Pin a) { return put(Kind::Relu, {a}); }
  Pin any(Pin a) { return sub(a, relu(bias(a, -1))); }  // min(a,1) for a >= 0
  Pin sum(Pins xs) {
    while (xs.size() > 1) {
      Pins next;
      for (size_t i = 0; i < xs.size(); i += 2) next.push_back(i + 1 < xs.size() ? add(xs[i], xs[i + 1]) : xs[i]);
      xs = std::move(next);
    }
    return xs.at(0);
  }
  Pins rows() {
    Pins p;
    for (int i = 0; i < 5; ++i) p.push_back(input(row(i)));
    return p;
  }
  Pins unpack(const Pins& rows) {
    Pins bits;
    for (auto x : rows) {
      for (int weight : {4, 2}) {
        auto b = any(relu(bias(x, 1 - weight)));
        bits.push_back(b);
        x = sub(x, mul(b, weight));
      }
      bits.push_back(x);
    }
    return bits;
  }
  Chip finish() { return std::make_shared<const Graph>(std::move(g)); }
};

std::vector<int> neighbours(int i) {
  std::vector<int> cells;
  if (i >= 3) cells.push_back(i - 3);
  if (i < 12) cells.push_back(i + 3);
  if (i % 3) cells.push_back(i - 1);
  if (i % 3 < 2) cells.push_back(i + 1);
  return cells;
}

Chip step() {
  Net n;
  Pins bits, reached;
  for (int i = 0; i < 15; ++i) bits.push_back(n.input("x" + std::to_string(i)));
  for (int i = 0; i < 15; ++i) reached.push_back(n.input("a" + std::to_string(i)));
  for (int i = 0; i < 15; ++i) {
    Pins near{reached[i]};
    for (int j : neighbours(i)) near.push_back(reached[j]);
    auto both = n.add(bits[i], n.any(n.sum(near)));
    n.output(n.relu(n.bias(both, -1)), "b" + std::to_string(i));
  }
  return n.finish();
}
Chip flood() {
  Net n;
  auto bits = n.unpack(n.rows());
  Pins reached{bits.front()};
  auto count = bits.front();
  for (int i = 1; i < 15; ++i) {
    reached.push_back(n.relu(n.sub(bits[i], count)));  // first lit cell in reading order
    count = n.add(count, bits[i]);
  }
  auto wave = step();
  for (int t = 0; t < 14; ++t) {
    auto args = bits;
    args.insert(args.end(), reached.begin(), reached.end());
    reached = n.chip(wave, args, "Wave " + std::to_string(t + 1));
  }
  n.output(count, "N");
  for (int i = 0; i < 5; ++i)
    n.output(n.sum({n.mul(reached[3 * i], 4), n.mul(reached[3 * i + 1], 2), reached[3 * i + 2]}), row(i));
  return n.finish();
}
Chip predicates() {
  Net n;
  auto count = n.input("N");
  auto reached = n.sum(n.unpack(n.rows()));
  auto x = count;
  // Fold [0,16] into [0,1] at even thresholds, then reflect at one.
  for (int k : {8, 4, 2, 1}) x = n.sub(x, n.mul(n.relu(n.bias(x, -k)), 2));
  n.output(count, "N");
  n.output(x, "Odd");
  n.output(n.relu(n.sub(n.any(count), n.sub(count, reached))), "Link");
  return n.finish();
}
Chip distances() {
  Net n;
  auto pixels = n.unpack(n.rows());
  Pins inverse;
  for (auto x : pixels) inverse.push_back(n.bias(n.mul(x, -1), 1));
  for (int k = 0; k < 10; ++k) {
    Pins terms;
    for (int i = 0; i < 15; ++i) terms.push_back(lit(glyphs[k], i) ? inverse[i] : pixels[i]);
    n.output(n.sum(terms), "d" + std::to_string(k));
  }
  return n.finish();
}
Chip nearest() {
  Net n;
  Pins d;
  for (int i = 0; i < 10; ++i) d.push_back(n.input("d" + std::to_string(i)));
  auto best = d[0];
  Pin runner;
  for (int i = 1; i < 10; ++i) {
    auto delta = n.relu(n.sub(best, d[i]));
    auto hi = n.add(d[i], delta);
    best = n.sub(best, delta);
    runner = i == 1 ? hi : n.sub(hi, n.relu(n.sub(hi, runner)));
  }
  // First exact minimum wins. A shared minimum also makes the margin zero.
  auto seen = n.relu(n.bias(n.sub(best, d[0]), 1));
  Pins terms;
  for (int i = 1; i < 10; ++i) {
    auto match = n.relu(n.sub(n.bias(n.sub(best, d[i]), 1), seen));
    terms.push_back(i == 1 ? match : n.mul(match, i));
    if (i < 9) seen = n.add(seen, match);
  }
  n.output(n.sum(terms), "Digit");
  n.output(best, "Errors");
  n.output(n.sub(runner, best), "Gap");
  return n.finish();
}
Graph layout(bool link) {
  Net n;
  auto inputs = n.rows();
  auto middle = n.chip(link ? flood() : distances(), inputs, link ? "Flood x14" : "Hamming");
  auto outputs = n.chip(link ? predicates() : nearest(), middle, link ? "Odd / Link" : "Top 2");
  int i = 0;
  for (auto name : link ? std::array{"N", "Odd", "Link"} : std::array{"Digit", "Errors", "Gap"}) {
    n.output(outputs.at(i++), name);
  }
  int in = 0, out = 0;
  for (auto& v : n.g.nodes) {
    v.x = v.kind == Kind::Input ? 249 : v.kind == Kind::Output ? 1125 : v.id == middle[0].node ? 485 : 877;
    v.y = (v.kind == Kind::Input ? (in++ - 2) * 86 : v.kind == Kind::Output ? (out++ - 1) * 140 : 0);
  }
  return std::move(n.g);
}
Puzzle make_level(bool link) {
  Puzzle p;
  p.id = link ? "S-1" : "S-2";
  p.titles = link ? decltype(p.titles){"The last bridge", "마지막 다리"}
                  : decltype(p.titles){"Reading the ink", "숫자를 읽는 회로"};
  auto g = board(p.id);
  for (auto& n : g.nodes) {
    if (n.kind == Kind::Input) p.input_names.push_back(n.name);
    if (n.kind == Kind::Output) p.output_names.push_back(n.name);
  }
  p.part_limit = part_counts(g);
  p.max_edges = wire_cost(g);
  p.tolerance = 0;
  const std::array<Rows, 5> a{bridge, Rows{5, 5, 5, 5, 5}, Rows{7, 5, 5, 5, 4}, Rows{4, 2, 1, 2, 4}, Rows{}};
  const std::array<Rows, 5> b{glyphs[8], glyphs[0], Rows{7, 5, 7, 5, 6}, Rows{7, 5, 7, 1, 6}, glyphs[2]};
  for (auto r : link ? a : b) p.cases.push_back(example(p.id, r));
  p.cases.push_back(p.cases.front());  // sixth sample is the player's editable sheet
  return p;
}
}  // namespace
Graph board(const std::string& id) {
  static const Graph bridge_net = layout(true), digit_net = layout(false);
  return id == "S-1" ? bridge_net : digit_net;
}
const Puzzle& level(const std::string& id) {
  if (!active(id)) return puzzle_for(id);
  static const Puzzle a = make_level(true), b = make_level(false);
  return id == a.id ? a : b;
}
Rows rows(const Case& c) {
  Rows r{};
  for (int i = 0; i < 5; ++i) r[i] = int(c.inputs.at(row(i)));
  return r;
}
// Independent grading oracles. Only the input rows are supplied to evaluate().
Case example(const std::string& id, const Rows& r) {
  Case c;
  for (int i = 0; i < 5; ++i) {
    if (r[i] < 0 || r[i] > 7) throw std::runtime_error("Invalid pixel row");
    c.inputs[row(i)] = r[i];
  }
  if (id == "S-1") {
    int count = 0, groups = 0;
    bool seen[15]{};
    for (int i = 0; i < 15; ++i) {
      if (!lit(r, i)) continue;
      ++count;
      if (seen[i]) continue;
      ++groups;
      std::vector<int> q{i};
      seen[i] = true;
      while (!q.empty()) {
        int a = q.back();
        q.pop_back();
        for (int j = 0; j < 15; ++j)
          if (!seen[j] && lit(r, j) && std::abs(a / 3 - j / 3) + std::abs(a % 3 - j % 3) == 1) {
            q.push_back(j);
            seen[j] = true;
          }
      }
    }
    c.target = {{"N", double(count)}, {"Odd", double(count % 2)}, {"Link", double(groups == 1)}};
  } else {
    std::array<std::pair<int, int>, 10> scores;
    for (int i = 0; i < 10; ++i) {
      int dist = 0;
      for (int j = 0; j < 5; ++j) dist += std::popcount(unsigned(r[j] ^ glyphs[i][j]));
      scores[i] = {dist, i};
    }
    std::sort(scores.begin(), scores.end());
    c.target = {{"Digit", double(scores[0].second)},
                {"Errors", double(scores[0].first)},
                {"Gap", double(scores[1].first - scores[0].first)}};
  }
  return c;
}
}  // namespace nnc::exhibit
