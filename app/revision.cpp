#include "revision.hpp"
#include "gates.hpp"
#include <algorithm>

namespace nnc {
static std::string difference(int before, int after) {
  int delta = after - before;
  return delta > 0 ? "+" + std::to_string(delta) : std::to_string(delta);
}

static const Saved* newer_definition(const Session& s, NodeId id) {
  const Node* chip = s.history.now().find(id);
  if (!chip || !chip->circuit || !chip->definition) return nullptr;
  auto it = std::find_if(s.library.begin(), s.library.end(), [&](const Saved& d) {
    return d.id == chip->definition && d.revision > chip->revision;
  });
  return it == s.library.end() ? nullptr : &*it;
}
bool has_revisions(const Session& s, const std::set<NodeId>& selected) {
  return !selected.empty() &&
         std::all_of(selected.begin(), selected.end(), [&](NodeId id) { return newer_definition(s, id); });
}

std::optional<RevisionReview> review_revision(const Session& s, const std::set<NodeId>& selected) {
  if (selected.empty()) return {};
  const auto& graph = s.history.now();
  RevisionReview r{selected, graph, {}, {}, s.puzzle.max_edges, s.puzzle.part_limit, {}, {}, {}, {}};
  Graph working = graph;
  for (NodeId id : selected) {
    const auto* def = newer_definition(s, id);
    if (!def) return {};  // Never silently skip a selected instance.
    r.definitions.try_emplace(def->id, *def);
    RevisionIssue issue;
    auto updated = apply_revision(working, id, def->graph, def->revision, &issue);
    if (!updated) {
      r.issues[id] = issue;
      if (r.error.empty()) {
        if (selected.size() > 1) r.error = def->name + " #" + std::to_string(id) + " · ";
        switch (issue) {
          case RevisionIssue::RemovedPort:
            r.error += s.text("A connected pin is missing in this revision.", "연결 중인 단자가 수정본에서 사라졌어요.");
            break;
          case RevisionIssue::InvalidDefinition:
            r.error += s.text("The revised circuit is invalid.", "수정본의 내부 회로가 유효하지 않아요.");
            break;
          default:
            r.error += s.text("Existing wires don't fit this revision.", "현재 연결을 수정본에 이어 붙일 수 없어요.");
            break;
        }
      }
      continue;  // Assess the remaining definitions for safe previews, discard the entire working copy below.
    }
    for (auto& node : updated->nodes)
      if (node.id == id) {
        node.name = def->name;
        break;
      }
    working = std::move(*updated);
  }
  if (!r.issues.empty()) return r;
  r.candidate = std::move(working);
  int before = wire_cost(graph), after = wire_cost(*r.candidate);
  r.cost = s.text("Wires  ", "작업대 선  ") + std::to_string(before) + " → " + std::to_string(after) + "  (" +
           difference(before, after) + s.text(")   /   Limit ", ")   /   한도 ") + std::to_string(r.wire_limit);
  if (after > r.wire_limit) r.error = s.text("Wires +", "선 ") + std::to_string(after - r.wire_limit) + s.text(" over", "개 초과");
  auto previous = part_counts(graph), next = part_counts(*r.candidate);
  for (Kind k : {Kind::Add, Kind::Sub, Kind::Relu, Kind::MulConst, Kind::AddConst}) {
    int n = next[k], old = previous[k];
    int available = r.part_limits.contains(k) ? r.part_limits.at(k) : 0;
    if (!n && !old) continue;
    if (!r.parts.empty()) r.parts += "   ·   ";
    r.parts += std::string(part_name(k, s.settings.language)) + " " + std::to_string(old) + " → " + std::to_string(n);
    if (old != n) r.parts += " (" + difference(old, n) + ")";
    if (n > available) {
      if (!r.error.empty()) r.error += " · ";
      r.error += std::string(part_name(k, s.settings.language)) + " " + std::to_string(n - available) + s.text(" over", "개 초과");
    }
  }
  if (!r.error.empty()) r.error += s.text(". Can't apply this revision.", "로 적용할 수 없어요.");
  if (r.error.empty()) r.error = stock_error(s.puzzle, *r.candidate, s.settings.language);
  return r;
}

}  // namespace nnc
