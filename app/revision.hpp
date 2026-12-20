#pragma once
#include "session.hpp"
#include <set>

namespace nnc {
// Immutable inputs shown for review and the candidate they produced. No graph is applied on open.
struct RevisionReview {
  std::set<NodeId> selected;
  Graph before;
  std::map<std::uint32_t, Saved> definitions;
  std::map<NodeId, RevisionIssue> issues;
  int wire_limit;
  std::map<Kind, int> part_limits;
  std::optional<Graph> candidate;
  std::string cost, parts, error;
};
bool has_revisions(const Session&, const std::set<NodeId>& selected);
std::optional<RevisionReview> review_revision(const Session&, const std::set<NodeId>& selected);
}  // namespace nnc
