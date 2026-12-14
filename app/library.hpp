#pragma once
#include "session.hpp"
#include <algorithm>
#include <set>
namespace nnc {
inline constexpr float kPiecePitch = 92, kSorterPitch = 196, kLibraryPitch = 100;
// A folded comparator occupies one spot on the board regardless of its internal cost.
inline int placed_part_count(const Graph& board) {
  return int(std::count_if(board.nodes.begin(), board.nodes.end(), [](const Node& n) {
    return n.kind != Kind::Input && n.kind != Kind::Output;
  }));
}
// The puzzle stays intact while a definition has its own graph, camera and undo history.
struct DockMotion {
  bool initialized = false, open = false;
  float from = 0, fraction = 0, opacity_from = 0, opacity = 0;
  std::uint64_t start = 0;
  void sample(bool target, bool reduced, std::uint64_t now);
};
struct DefinitionEdit {
  Session puzzle;
  size_t index;
  std::set<NodeId> selection;
  NodeId node;
  EdgeId edge;
  int bend;
  size_t first;
  std::string query, focus;
  bool keyboard;
  NodeId cursor_node;
  int cursor_slot;
};
}  // namespace nnc
