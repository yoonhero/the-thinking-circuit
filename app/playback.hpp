#pragma once
#include "judge.hpp"
#include <set>
namespace nnc {
// A logical layer is independent of evaluation order and wall time.
struct ExecutionTrace {
  Trace values;
  std::map<NodeId, int> layer;
  int last = 0;
  ExecutionTrace(const Graph&, const Inputs&);
  Trace at(const Graph&, int step) const;
};
struct Playback {
  Playback(const Graph& g, const Inputs& inputs) : trace(g, inputs) {}
  ExecutionTrace trace;
  int step = 0;
  float speed = 1;
  bool playing = false, scrubbing = false;
  uint64_t updated = 0;
  double elapsed_ns = 0, reaction_ns = 0;
  void toggle(uint64_t now);
  float next_speed() const { return speed == 1 ? 2 : speed == 2 ? .5f : 1; }
  void cycle_speed(uint64_t now);
  NodeId node = 0;
  EdgeId wire = 0;
  std::set<EdgeId> upstream;
  void select(const Graph&, NodeId, EdgeId = 0);
  void seek(int);
  double interval_ns = layer_ns;
  float progress() const { return float(elapsed_ns / interval_ns); }
  // The body and socket spring lasts one fastest layer, regardless of the wire speed.
  float reaction() const { return float(reaction_ns / (layer_ns / 2)); }
  static constexpr double layer_ns = 420000000;
  bool tick(uint64_t now);
};
}  // namespace nnc
