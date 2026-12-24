#include "batch.hpp"
#include <algorithm>
#include <array>
#include <set>
#include <span>
#include <stdexcept>
#include <unordered_map>

// The plan owns all bindings. No source Graph is consulted in execute().
namespace nnc {
namespace {
struct Unsupported : std::runtime_error {
  using runtime_error::runtime_error;
};
inline void require(bool good) {
  if (!good)
    throw Unsupported("use Judge for this graph");
}

// Exact, ordered structural snapshot. Addresses are only used to number shared
// definitions in a single walk. The key itself contains no addresses or values.
struct Shape {
  struct NodeKey {
    NodeId id;
    Kind kind;
    std::string binding;
    int child;
    uint32_t definition, revision;
    bool operator==(const NodeKey &) const = default;
  };
  struct Wire {
    EdgeId id;
    PortRef from, to;
    bool operator==(const Wire &) const = default;
  };
  std::vector<NodeKey> nodes;
  std::vector<Wire> edges;
  bool operator==(const Shape &) const = default;
};
struct Capture {
  std::vector<Shape> shape;
  std::vector<std::vector<double>> parameters;
  std::vector<const Graph *> source;
  std::unordered_map<const Graph *, int> ids;
  std::vector<int> bottom_up;
  explicit Capture(const Graph &root) { visit(root); }
  int visit(const Graph &g) {
    auto [it, fresh] = ids.emplace(&g, -1);
    if (!fresh) {
      if (it->second < 0)
        throw std::logic_error("recursive definition");
      return it->second;
    }
    int k = int(source.size());
    source.push_back(&g);
    shape.emplace_back();
    parameters.emplace_back();
    Shape s;
    s.nodes.reserve(g.nodes.size());
    s.edges.reserve(g.edges.size());
    std::vector<double> values;
    for (const Node &n : g.nodes) {
      bool io = n.kind == Kind::Input || n.kind == Kind::Output;
      int child = n.kind == Kind::Circuit && n.circuit ? visit(*n.circuit) : -1;
      s.nodes.push_back({n.id, n.kind, io ? n.name : "", child, n.definition, n.revision});
      if (n.kind == Kind::AddConst || n.kind == Kind::MulConst)
        values.push_back(n.constant);
    }
    for (const auto &e : g.edges)
      s.edges.push_back({e.id, e.from, e.to});
    ids.at(&g) = k;
    shape[k] = std::move(s);
    parameters[k] = std::move(values);
    bottom_up.push_back(k);
    return k;
  }
};

} // namespace

class BatchJudge::Program {
  struct Op {
    Kind kind;
    int dst, a, b;
  };
  struct Pin {
    std::string name;
    int slot;
  };
  struct Call {
    int callee;
    std::vector<int> args;
  };
  struct Function {
    int slots = 1, stack = 0; // slot zero always denotes an absent operand
    std::vector<Pin> inputs, outputs;
    std::vector<Call> calls;
    std::vector<Op> ops;
    std::vector<std::pair<std::pair<NodeId, int>, int>> ports;
    std::vector<std::pair<NodeId, int>> nodes;
    std::vector<std::pair<EdgeId, int>> wires;
  };
  std::vector<Shape> key;
  std::vector<Function> funcs;
  std::vector<std::vector<double>> parameters;
  // One contiguous stack shared by sibling calls. A program instance runs serially.
  std::vector<double> val;
  std::vector<unsigned char> present;
  void lower(int k, const Graph &g) {
    const auto &shape = key[k];
    auto order = topo_order(g);
    require(bool(order));
    Function &f = funcs[k];
    struct Layout {
      int index, base, nout, first, nin, param;
    };
    std::unordered_map<NodeId, Layout> layout;
    layout.reserve(shape.nodes.size());
    std::set<std::pair<Kind, std::string>> names;
    int args = 0, param = 0, depth = 0;
    for (size_t j = 0; j < shape.nodes.size(); ++j) {
      const auto &n = shape.nodes[j];
      int nin = input_count(n.kind), nout = 1;
      if (n.kind == Kind::Circuit) {
        require(n.child >= 0);
        const auto &sub = funcs[n.child];
        nin = int(sub.inputs.size());
        nout = int(sub.outputs.size());
        depth = std::max(depth, sub.stack);
      }
      if (n.kind == Kind::Input || n.kind == Kind::Output) {
        require(names.emplace(n.kind, n.binding).second);
        (n.kind == Kind::Input ? f.inputs : f.outputs).push_back({n.binding, f.slots});
      }
      layout.emplace(n.id, Layout{int(j), f.slots, nout, args, nin, param});
      if (n.kind == Kind::AddConst || n.kind == Kind::MulConst)
        ++param;
      if (n.kind != Kind::Circuit)
        f.nodes.emplace_back(n.id, f.slots);
      for (int i = 0; i < nout; ++i)
        f.ports.emplace_back(std::pair{n.id, i}, f.slots + i);
      f.slots += nout;
      args += nin;
    }
    f.stack = f.slots + depth;
    std::vector<int> src(args, 0);
    for (const auto &e : shape.edges) {
      auto a = layout.at(e.from.node), b = layout.at(e.to.node);
      require(e.from.side == Side::Out && e.to.side == Side::In && e.from.index >= 0 &&
              e.from.index < a.nout && e.to.index >= 0 && e.to.index < b.nin);
      int &arg = src[b.first + e.to.index];
      require(arg == 0);
      arg = a.base + e.from.index;
      f.wires.emplace_back(e.id, arg);
    }
    std::sort(f.wires.begin(), f.wires.end());
    for (size_t i = 1; i < f.wires.size(); ++i)
      require(f.wires[i - 1].first != f.wires[i].first);
    std::sort(f.nodes.begin(), f.nodes.end());
    std::sort(f.ports.begin(), f.ports.end());
    f.ops.reserve(order->size());
    for (auto id : *order) {
      const auto l = layout.at(id);
      const auto &n = shape.nodes[l.index];
      if (n.kind == Kind::Input)
        continue;
      if (n.kind == Kind::Circuit) {
        f.ops.push_back({n.kind, l.base, int(f.calls.size()), 0});
        auto from = src.begin() + l.first;
        f.calls.push_back({n.child, {from, from + l.nin}});
      } else {
        f.ops.push_back({n.kind, l.base, src[l.first], l.nin == 2 ? src[l.first + 1] : l.param});
      }
    }
  }
  void reserve(int lanes) {
    size_t count = size_t(funcs.front().stack) * lanes;
    if (val.size() < count) {
      val.resize(count);
      present.resize(count);
    }
  }
  template <int N> void execute(int fn, int base) {
    const auto &f = funcs[fn];
    auto *v = val.data() + size_t(base) * N;
    auto *ok = present.data() + size_t(base) * N;
    std::fill_n(ok, N, 0);
    std::fill_n(v, N, 0.);
    auto transfer = [&](int dst, int src) {
      std::copy_n(v + src * N, N, v + dst * N);
      std::copy_n(ok + src * N, N, ok + dst * N);
    };
    for (const Op &op : f.ops) {
      int d = op.dst * N, a = op.a * N, b = op.b * N;
      switch (op.kind) {
      case Kind::Input:
        break; // bound at the call boundary
      case Kind::Circuit: {
        const Call &call = f.calls[op.a];
        const Function &sub = funcs[call.callee];
        for (size_t i = 0; i < call.args.size(); ++i)
          transfer(f.slots + sub.inputs[i].slot, call.args[i]);
        execute<N>(call.callee, base + f.slots);
        for (size_t i = 0; i < sub.outputs.size(); ++i)
          transfer(op.dst + int(i), f.slots + sub.outputs[i].slot);
        break;
      }
      case Kind::Output:
        transfer(op.dst, op.a);
        break;
      case Kind::Relu:
        for (int i = 0; i < N; ++i) {
          ok[d + i] = ok[a + i];
          v[d + i] = std::max(0., v[a + i]);
        }
        break;
      case Kind::AddConst:
      case Kind::MulConst: {
        double c = parameters[fn][op.b];
        for (int i = 0; i < N; ++i) {
          ok[d + i] = ok[a + i];
          v[d + i] = op.kind == Kind::AddConst ? v[a + i] + c : v[a + i] * c;
        }
        break;
      }
      case Kind::Add:
      case Kind::Sub:
        for (int i = 0; i < N; ++i) {
          ok[d + i] = ok[a + i] & ok[b + i];
          v[d + i] = op.kind == Kind::Add ? v[a + i] + v[b + i] : v[a + i] - v[b + i];
        }
        break;
      }
    }
  }
  template <int N> void bind(int lane, const Inputs &x) {
    for (const auto &pin : funcs.front().inputs) {
      auto it = x.find(pin.name);
      int s = pin.slot * N + lane;
      present[s] = it != x.end();
      val[s] = present[s] ? it->second : 0.;
    }
  }
  template <int N> Trace read(int lane, bool full) const {
    const auto &f = funcs.front();
    Trace t;
    for (const auto &pin : f.outputs) {
      int s = pin.slot * N + lane;
      t.output.emplace(pin.name, present[s] ? std::optional<double>(val[s]) : std::nullopt);
    }
    auto restore = [&](const auto &keys, auto &map) {
      for (const auto &[id, slot] : keys) {
        int s = slot * N + lane;
        if (present[s])
          map.emplace_hint(map.end(), id, val[s]);
      }
    };
    if (full) {
      restore(f.ports, t.ports);
      restore(f.nodes, t.node);
      restore(f.wires, t.wire);
    }
    return t;
  }

public:
  explicit Program(Capture captured) {
    key = std::move(captured.shape);
    parameters = std::move(captured.parameters);
    funcs.resize(key.size());
    for (int i : captured.bottom_up)
      lower(i, *captured.source[i]);
    reserve(1);
  }
  bool rebind(Capture &next) {
    if (next.shape != key)
      return false;
    parameters = std::move(next.parameters);
    return true;
  }
  Trace one(const Inputs &x, bool full) {
    bind<1>(0, x);
    execute<1>(0, 0);
    return read<1>(0, full);
  }
  void batch(std::span<const Case> rows, bool full, const std::function<void(const Trace &)> &consume) {
    constexpr int N = 32;
    if (rows.size() >= N)
      reserve(N);
    while (rows.size() >= N) {
      for (int i = 0; i < N; ++i)
        bind<N>(i, rows[i].inputs);
      execute<N>(0, 0);
      for (int i = 0; i < N; ++i)
        consume(read<N>(i, full));
      rows = rows.subspan(N);
    }
    for (auto &row : rows)
      consume(one(row.inputs, full));
  }
};

BatchJudge::BatchJudge() = default;
BatchJudge::~BatchJudge() = default;
BatchJudge::BatchJudge(BatchJudge &&) noexcept = default;
BatchJudge &BatchJudge::operator=(BatchJudge &&) noexcept = default;
BatchJudge::BatchJudge(const BatchJudge &) {}
BatchJudge &BatchJudge::operator=(const BatchJudge &) {
  program.reset();
  return *this;
}

BatchJudge::Path BatchJudge::run(const Graph &g, std::span<const Case> rows, bool full,
                                 const std::function<void(const Trace &)> &emit) {
  // The first wire puzzle has only three examples. Do not compile a one-off edit.
  Path path = Path::Judge;
  if (eligible(rows.size())) {
    try {
      Capture next(g);
      if (program && program->rebind(next)) {
        path = Path::Reused;
      } else {
        program = std::make_unique<Program>(std::move(next));
        path = Path::Prepared;
      }
    } catch (const Unsupported &) {
      program.reset();
    }
  }
  if (path == Path::Judge) {
    for (const Case &c : rows) {
      auto t = evaluate(g, c.inputs);
      if (!full) {
        t.node.clear();
        t.ports.clear();
        t.wire.clear();
      }
      emit(t);
    }
  } else {
    program->batch(rows, full, emit);
  }
  return path;
}
} // namespace nnc
