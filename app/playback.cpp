#include "playback.hpp"
#include <algorithm>
namespace nnc {
ExecutionTrace::ExecutionTrace(const Graph& g, const Inputs& inputs) : values(evaluate(g, inputs)) {
  auto order = topo_order(g);
  if (!order) return;
  std::map<NodeId, std::vector<NodeId>> parents;
  for (auto& e : g.edges) parents[e.to.node].push_back(e.from.node);
  for (auto id : *order) {
    int depth = 0;
    for (auto parent : parents[id]) depth = std::max(depth, layer.at(parent) + 1);
    if (g.find(id)->kind != Kind::Input) depth = std::max(1, depth);
    layer[id] = depth;
    last = std::max(last, depth);
  }
}
Trace ExecutionTrace::at(const Graph& g, int step) const {
  Trace result = values;
  for (auto& n : g.nodes)
    if (layer.at(n.id) > step) {
      result.node.erase(n.id);
      if (n.kind == Kind::Output) result.output[n.name].reset();
    }
  std::erase_if(result.ports, [&](auto& item) { return layer.at(item.first.first) > step; });
  for (auto& e : g.edges)
    if (layer.at(e.from.node) > step) result.wire.erase(e.id);
  return result;
}
void Playback::seek(int i) {
  step = std::clamp(i, 0, trace.last);
  playing = false;
  elapsed_ns = reaction_ns = 0;
}
void Playback::toggle(uint64_t now) {
  if (playing) {
    tick(now);
    playing = false;
  } else {
    if (step == trace.last) seek(0);
    updated = now;
    playing = true;
  }
}
void Playback::cycle_speed(uint64_t now) {
  tick(now);
  speed = next_speed();
}
bool Playback::tick(uint64_t now) {
  if (!playing || now <= updated) return false;
  reaction_ns += double(now - updated);
  elapsed_ns += double(now - updated) * speed;
  updated = now;
  int count = int(elapsed_ns / interval_ns);
  if (!count) return false;
  elapsed_ns -= count * interval_ns;
  reaction_ns = elapsed_ns / speed;
  step += count;
  if (step >= trace.last) seek(trace.last);
  return true;
}
void Playback::select(const Graph& g, NodeId id, EdgeId edge) {
  node = id;
  wire = edge;
  upstream.clear();
  if (!id) return;
  seek(trace.layer.at(id));
  std::vector<NodeId> stack{id};
  while (!stack.empty()) {
    auto n = stack.back();
    stack.pop_back();
    for (auto& e : g.edges)
      if (e.to.node == n && upstream.insert(e.id).second) stack.push_back(e.from.node);
  }
}
}  // namespace nnc
