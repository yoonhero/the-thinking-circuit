#include "graph.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <span>
#include <unordered_map>

namespace nnc {

int input_count(Kind k) {
  switch (k) {
    case Kind::Input:
      return 0;
    case Kind::Output:
      return 1;
    case Kind::Add:
    case Kind::Sub:
      return 2;
    case Kind::Relu:
    case Kind::AddConst:
    case Kind::MulConst:
      return 1;
    case Kind::Circuit:
      return 0;
  }
  return 0;
}

int output_count(Kind k) { return k == Kind::Output ? 0 : 1; }

static int io_count(const Graph& g, Kind k) {
  return std::count_if(g.nodes.begin(), g.nodes.end(), [k](const Node& n) { return n.kind == k; });
}
int input_count(const Node& n) { return n.circuit ? io_count(*n.circuit, Kind::Input) : input_count(n.kind); }
int output_count(const Node& n) {
  return n.circuit ? io_count(*n.circuit, Kind::Output) : output_count(n.kind);
}

std::map<Kind, int> part_counts(const Graph& g) {
  std::map<Kind, int> result;
  for (const auto& n : g.nodes) {
    if (n.circuit)
      for (auto [k, count] : part_counts(*n.circuit))
        result[k] += count;
    else if (n.kind != Kind::Input && n.kind != Kind::Output)
      ++result[n.kind];
  }
  return result;
}

int input_wire_cost(const Node& n, int port) {
  if (!n.circuit)
    return 1;
  const Graph& g = *n.circuit;
  for (const Node& input : g.nodes)
    if (input.kind == Kind::Input && port-- == 0) {
      int total = 0;
      for (const auto& e : g.edges)
        if (e.from.node == input.id)
          total += input_wire_cost(*g.find(e.to.node), e.to.index);
      return total;
    }
  return 0;
}
static int wires(const Graph& g, bool nested) {
  int total = 0;
  for (const auto& n : g.nodes)
    if (n.circuit)
      total += wires(*n.circuit, true);
  for (const auto& e : g.edges) {
    const auto& dest = *g.find(e.to.node);
    if (nested && (g.find(e.from.node)->kind == Kind::Input || dest.kind == Kind::Output))
      continue;
    total += input_wire_cost(dest, e.to.index);
  }
  return total;
}
int wire_cost(const Graph& g) { return wires(g, false); }
bool same_circuit(const Graph& a, const Graph& b) {
  if (a.nodes.size() != b.nodes.size() || a.edges.size() != b.edges.size())
    return false;
  for (size_t i = 0; i < a.nodes.size(); ++i) {
    const Node &x = a.nodes[i], &y = b.nodes[i];
    if (x.id != y.id || x.kind != y.kind || x.constant != y.constant ||
        ((x.kind == Kind::Input || x.kind == Kind::Output) && x.name != y.name))
      return false;
    if (x.circuit != y.circuit && (!x.circuit || !y.circuit || !same_circuit(*x.circuit, *y.circuit)))
      return false;
  }
  const auto same_wire = [](const Edge& x, const Edge& y) {
    return x.id == y.id && x.from == y.from && x.to == y.to;
  };
  auto [left, right] = std::mismatch(a.edges.begin(), a.edges.end(), b.edges.begin(), same_wire);
  if (left == a.edges.end()) return true;
  if (left->id == right->id) return false;
  // Reconnecting can move a wire to the end of the draw order without changing its identity.
  std::unordered_map<EdgeId, const Edge*> by_id;
  for (; right != b.edges.end(); ++right) by_id.emplace(right->id, &*right);
  return std::all_of(left, a.edges.end(), [&](const Edge& edge) {
    auto it = by_id.find(edge.id);
    return it != by_id.end() && same_wire(edge, *it->second);
  });
}

std::optional<Extraction> extract_detail(const Graph& g, const std::vector<NodeId>& selection) {
  std::vector<NodeId> ops;  // 선택된 연산/회로 노드 (입출력 제외), 안정 순서
  for (NodeId id : selection) {
    const Node* n = g.find(id);
    if (n && n->kind != Kind::Input && n->kind != Kind::Output &&
        std::find(ops.begin(), ops.end(), id) == ops.end())
      ops.push_back(id);
  }
  if (ops.empty())
    return std::nullopt;
  auto selected = [&](NodeId id) { return std::find(ops.begin(), ops.end(), id) != ops.end(); };

  Extraction ex;
  Graph& out = ex.circuit;
  std::map<NodeId, NodeId> remap;  // 원본 노드 → 추출 노드
  std::vector<Node> inputs, body, outputs;
  std::vector<Edge> internal, in_edges, out_edges;
  NodeId next = 1;
  for (NodeId id : ops) {  // 연산 노드 복사(ID 재발급)
    Node copy = *g.find(id);
    copy.id = next++;
    remap[id] = copy.id;
    body.push_back(copy);
  }
  EdgeId ne = 1;
  for (const auto& e : g.edges)
    if (selected(e.from.node) && selected(e.to.node)) {
      Edge c = e;
      c.id = ne++;
      c.from.node = remap[e.from.node];
      c.to.node = remap[e.to.node];
      internal.push_back(c);
    }
  // 공개 입력: 외부에서 들어오거나 미연결인 필수 입력. 같은 외부 출력 포트는 하나로 합치고 내부 fanout.
  std::map<std::pair<NodeId, int>, size_t> ext_to_input;  // 외부 출력 포트 → 공개 입력 index
  for (NodeId id : ops) {
    const Node* n = g.find(id);
    for (int i = 0; i < input_count(*n); ++i) {
      const Edge* in = g.edge_into({id, Side::In, i});
      size_t slot;
      if (in && selected(in->from.node))
        continue;  // 내부 연결: 이미 처리됨
      if (in) {    // 외부 출력에서 옴 → 공개 입력(같은 외부 포트는 공유)
        std::pair<NodeId, int> key{in->from.node, in->from.index};
        auto it = ext_to_input.find(key);
        if (it != ext_to_input.end())
          slot = it->second;
        else {
          slot = inputs.size();
          Node pub;
          pub.kind = Kind::Input;
          pub.id = next++;
          pub.name = "in" + std::to_string(slot + 1);
          inputs.push_back(pub);
          ex.input_source.push_back(PortRef{in->from.node, Side::Out, in->from.index});
          ext_to_input[key] = slot;
        }
      } else {  // 미연결 필수 입력 → 공개 입력 하나 노출(임의 값 삽입 안 함)
        slot = inputs.size();
        Node pub;
        pub.kind = Kind::Input;
        pub.id = next++;
        pub.name = "in" + std::to_string(slot + 1);
        inputs.push_back(pub);
        ex.input_source.push_back(std::nullopt);
      }
      Edge c;
      c.id = ne++;
      c.from = {inputs[slot].id, Side::Out, 0};
      c.to = {remap[id], Side::In, i};
      in_edges.push_back(c);
    }
  }
  // 공개 출력: 선택 밖에서 쓰는 내부 출력. 외부 fanout 유지, 미연결 종단 출력도 노출.
  std::map<std::pair<NodeId, int>, size_t> src_to_output;
  auto expose_output = [&](NodeId op, int index) {
    std::pair<NodeId, int> key{op, index};
    if (src_to_output.count(key))
      return;
    size_t slot = outputs.size();
    Node pub;
    pub.kind = Kind::Output;
    pub.shape = 1;
    pub.id = next++;
    pub.name = "out" + std::to_string(slot + 1);
    outputs.push_back(pub);
    ex.output_source.push_back(PortRef{op, Side::Out, index});
    src_to_output[key] = slot;
    Edge c;
    c.id = ne++;
    c.from = {remap[op], Side::Out, index};
    c.to = {pub.id, Side::In, 0};
    out_edges.push_back(c);
  };
  for (NodeId id : ops) {
    const Node* n = g.find(id);
    for (int i = 0; i < output_count(*n); ++i) {
      bool external = false, used_internally = false;
      for (const auto& e : g.edges)
        if (e.from.node == id && e.from.index == i) {
          if (selected(e.to.node))
            used_internally = true;
          else
            external = true;
        }
      if (external || !used_internally)  // 외부에서 쓰거나, 아무데도 안 쓰는 종단 출력
        expose_output(id, i);
    }
  }
  if (outputs.empty())
    return std::nullopt;

  // Place the new public pins on the two sides of the extracted circuit preview.
  auto [left, right] = std::minmax_element(body.begin(), body.end(), [](auto& a, auto& b) { return a.x < b.x; });
  auto [top, bottom] = std::minmax_element(body.begin(), body.end(), [](auto& a, auto& b) { return a.y < b.y; });
  auto layout = [&](std::vector<Node>& pins, double x) {
    for (size_t i = 0; i < pins.size(); ++i) {
      pins[i].x = x;
      pins[i].y = (top->y + bottom->y) / 2 + (i - (pins.size() - 1) / 2.) * 80;
    }
  };
  layout(inputs, left->x - 180);
  layout(outputs, right->x + 180);
  // 노드 순서: 공개 입력 → 연산 → 공개 출력 (단자 index = 이 순서)
  out.nodes.insert(out.nodes.end(), inputs.begin(), inputs.end());
  out.nodes.insert(out.nodes.end(), body.begin(), body.end());
  out.nodes.insert(out.nodes.end(), outputs.begin(), outputs.end());
  out.edges.insert(out.edges.end(), internal.begin(), internal.end());
  out.edges.insert(out.edges.end(), in_edges.begin(), in_edges.end());
  out.edges.insert(out.edges.end(), out_edges.begin(), out_edges.end());
  out.next_node = next;
  out.next_edge = ne;
  if (!topo_order(out))  // 순환이면 거부
    return std::nullopt;
  return ex;
}

std::optional<Graph> extract(const Graph& g, const std::vector<NodeId>& selection) {
  auto ex = extract_detail(g, selection);
  if (!ex)
    return std::nullopt;
  return std::move(ex->circuit);
}

std::optional<Graph> fold(const Graph& g, const std::vector<NodeId>& selection) {
  auto ex = extract_detail(g, selection);
  if (!ex)
    return std::nullopt;
  std::vector<NodeId> ops;
  for (NodeId id : selection) {
    const Node* n = g.find(id);
    if (n && n->kind != Kind::Input && n->kind != Kind::Output &&
        std::find(ops.begin(), ops.end(), id) == ops.end())
      ops.push_back(id);
  }
  auto selected = [&](NodeId id) { return std::find(ops.begin(), ops.end(), id) != ops.end(); };

  Graph out;
  out.next_node = g.next_node;
  out.next_edge = g.next_edge;
  // 선택 밖 노드는 그대로 유지
  double cx = 0, cy = 0;
  int n_ops = 0;
  for (const auto& n : g.nodes) {
    if (selected(n.id)) {
      cx += n.x;
      cy += n.y;
      ++n_ops;
    } else
      out.nodes.push_back(n);
  }
  // 칩 노드: 선택 노드들의 평균 위치
  Node chip;
  chip.kind = Kind::Circuit;
  chip.id = out.next_node++;
  chip.x = n_ops ? cx / n_ops : 0;
  chip.y = n_ops ? cy / n_ops : 0;
  chip.circuit = std::make_shared<Graph>(ex->circuit);
  out.nodes.push_back(chip);
  // 선택 밖 선은 그대로, 경계 선은 칩 단자로 다시 잇는다
  for (const auto& e : g.edges) {
    bool from_sel = selected(e.from.node), to_sel = selected(e.to.node);
    if (from_sel && to_sel)
      continue;  // 내부 선: 칩 안으로 흡수됨
    if (!from_sel && !to_sel) {
      out.edges.push_back(e);
      continue;
    }
    Edge c = e;
    if (to_sel) {  // 외부 소스 → 선택 노드 입력: 칩의 해당 공개 입력으로
      for (size_t i = 0; i < ex->input_source.size(); ++i)
        if (ex->input_source[i] && *ex->input_source[i] == e.from) {
          // 공개 입력 i는 외부 포트 e.from을 먹인다. 그 포트에서 온 모든 경계 선을 칩 In[i]로.
          c.to = {chip.id, Side::In, int(i)};
          break;
        }
    } else {  // 선택 노드 출력 → 외부 입력: 칩의 해당 공개 출력에서
      for (size_t j = 0; j < ex->output_source.size(); ++j)
        if (ex->output_source[j] == e.from) {
          c.from = {chip.id, Side::Out, int(j)};
          break;
        }
    }
    // External fanout to multiple selected inputs is already wired inside the chip.
    if (!to_sel || !out.edge_into(c.to))
      out.edges.push_back(c);
  }
  if (!topo_order(out))  // 접기로 순환이 생기면 거부
    return std::nullopt;
  return out;
}

// The public IO node's ID survives label edits, reordering and interior circuit edits.
static std::vector<NodeId> port_ids(const Graph& def, Side side) {
  std::vector<NodeId> result;
  for (const auto& n : def.nodes)
    if (n.kind == (side == Side::In ? Kind::Input : Kind::Output))
      result.push_back(n.id);
  return result;
}

static bool valid_definition(const Graph& graph, unsigned depth) {
  if (depth > 64)
    return false;
  Graph checked;
  std::set<NodeId> ids;
  std::set<EdgeId> edges;
  std::set<std::pair<Kind, std::string>> bindings;
  bool has_output = false;
  for (const auto& n : graph.nodes) {
    if (!n.id || !ids.insert(n.id).second || n.kind < Kind::Input || n.kind > Kind::Circuit ||
        !std::isfinite(n.constant) || !std::isfinite(n.x) || !std::isfinite(n.y) ||
        (n.kind == Kind::Circuit) != bool(n.circuit))
      return false;
    if (n.circuit && !valid_definition(*n.circuit, depth + 1))
      return false;
    if ((n.kind == Kind::Input || n.kind == Kind::Output) &&
        (n.name.empty() || !bindings.emplace(n.kind, n.name).second))
      return false;
    has_output |= n.kind == Kind::Output;
  }
  if (!has_output || graph.next_node <= *ids.rbegin())
    return false;
  checked.nodes = graph.nodes;
  for (const auto& e : graph.edges) {
    if (!e.id || !edges.insert(e.id).second || check_connect(checked, e.from, e.to) != Error::None)
      return false;
    for (const auto& b : e.bends)
      if (!std::isfinite(b.x) || !std::isfinite(b.y))
        return false;
    checked.edges.push_back(e);
  }
  return edges.empty() || graph.next_edge > *edges.rbegin();
}

std::optional<Graph> apply_revision(const Graph& board, NodeId chip_id, const Graph& definition,
                                    std::uint32_t revision, RevisionIssue* issue) {
  auto reject = [&](RevisionIssue reason) -> std::optional<Graph> {
    if (issue)
      *issue = reason;
    return std::nullopt;
  };
  if (issue)
    *issue = RevisionIssue::None;
  const Node* chip = board.find(chip_id);
  if (!chip || !chip->circuit || !valid_definition(definition, 0))
    return reject(RevisionIssue::InvalidDefinition);

  Graph out = board;
  for (auto& n : out.nodes)
    if (n.id == chip_id) {
      n.circuit = std::make_shared<Graph>(definition);
      n.revision = revision;
      break;
    }
  for (Side side : {Side::In, Side::Out}) {
    auto old = port_ids(*chip->circuit, side), next = port_ids(definition, side);
    for (auto& e : out.edges) {
      auto& ref = side == Side::In ? e.to : e.from;
      if (ref.node != chip_id)
        continue;
      if (ref.index < 0 || ref.index >= int(old.size()))
        return reject(RevisionIssue::InvalidWiring);
      auto slot = std::find(next.begin(), next.end(), old[ref.index]);
      if (slot == next.end())
        return reject(RevisionIssue::RemovedPort);
      ref.index = int(slot - next.begin());
    }
  }
  // Validate the combined graph, including the externally reconnected ports, before committing.
  Graph checked;
  checked.nodes = out.nodes;
  for (const auto& e : out.edges) {
    if (check_connect(checked, e.from, e.to) != Error::None)
      return reject(RevisionIssue::InvalidWiring);
    checked.edges.push_back(e);
  }
  return out;
}

const char* message(Error e, Language language) {
  switch (e) {
    case Error::None:
      return "";
    case Error::UnknownNode:
      return localized(language, "That part is gone.", "없는 부품이에요.");
    case Error::UnknownEdge:
      return localized(language, "That wire is gone.", "없는 선이에요.");
    case Error::BadPort:
      return localized(language, "This part has no such pin.", "이 부품에는 그런 단자가 없어요.");
    case Error::Direction:
      return localized(language, "Connect a circle to a square.", "원과 네모를 서로 이으세요.");
    case Error::InputOccupied:
      return localized(language, "This square already has a wire.", "이미 선이 꽂힌 네모예요.");
    case Error::Cycle:
      return localized(language, "That wire would loop back to its source.", "이 선을 이으면 신호가 제자리로 돌아와요. 순환은 만들 수 없어요.");
    case Error::Protected:
      return localized(language, "The stage inputs and outputs are fixed.", "퍼즐의 입력과 출력은 지울 수 없어요.");
  }
  return "";
}

const Node* Graph::find(NodeId id) const {
  for (const auto& n : nodes)
    if (n.id == id)
      return &n;
  return nullptr;
}

const Edge* Graph::edge_into(PortRef to) const {
  for (const auto& e : edges)
    if (e.to == to)
      return &e;
  return nullptr;
}

std::size_t Graph::operation_count() const {
  std::size_t total = 0;
  for (const auto& n : nodes)
    if (n.circuit)
      total += n.circuit->operation_count();
    else if (n.kind != Kind::Input && n.kind != Kind::Output)
      ++total;
  return total;
}

static Edit fail(const Graph& g, Error e) { return {g, e, 0}; }

Edit add_node(const Graph& g, Kind kind, double x, double y, std::string name) {
  Graph out = g;
  NodeId id = out.next_node++;
  out.nodes.push_back({id, kind, std::move(name), x, y, kind == Kind::MulConst ? 1.0 : 0.0});
  if (kind == Kind::Output) out.nodes.back().shape = 1;
  return {std::move(out), Error::None, id};
}

Edit remove_node(const Graph& g, NodeId id) {
  const Node* n = g.find(id);
  if (!n)
    return fail(g, Error::UnknownNode);
  if (n->kind == Kind::Input || n->kind == Kind::Output)
    return fail(g, Error::Protected);
  Graph out = g;
  std::erase_if(out.nodes, [&](const Node& m) { return m.id == id; });
  std::erase_if(out.edges, [&](const Edge& e) { return e.from.node == id || e.to.node == id; });
  return {std::move(out), Error::None, id};
}

bool reaches(const Graph& g, NodeId from, NodeId to) {
  std::vector<NodeId> stack{from}, seen;
  while (!stack.empty()) {
    NodeId cur = stack.back();
    stack.pop_back();
    if (cur == to)
      return true;
    if (std::find(seen.begin(), seen.end(), cur) != seen.end())
      continue;
    seen.push_back(cur);
    for (const auto& e : g.edges)
      if (e.from.node == cur)
        stack.push_back(e.to.node);
  }
  return false;
}

Error check_connect(const Graph& g, PortRef from, PortRef to, EdgeId moving) {
  if (from.side != Side::Out || to.side != Side::In)
    return Error::Direction;
  const Node* a = g.find(from.node);
  const Node* b = g.find(to.node);
  if (!a || !b)
    return Error::UnknownNode;
  if (from.index < 0 || from.index >= output_count(*a))
    return Error::BadPort;
  if (to.index < 0 || to.index >= input_count(*b))
    return Error::BadPort;
  if (const auto* occupied = g.edge_into(to); occupied && occupied->id != moving)
    return Error::InputOccupied;
  // The old edge enters 'to' or leaves 'from'. Neither can be an
  // intermediate step on a simple path from 'to' back to 'from'.
  if (reaches(g, to.node, from.node))
    return Error::Cycle;  // 자기 자신에게 잇는 경우 포함
  return Error::None;
}

Edit connect(const Graph& g, PortRef from, PortRef to) {
  if (Error e = check_connect(g, from, to); e != Error::None)
    return fail(g, e);
  Graph out = g;
  EdgeId id = out.next_edge++;
  out.edges.push_back({id, from, to});
  return {std::move(out), Error::None, id};
}

Edit disconnect(const Graph& g, EdgeId id) {
  auto it = std::find_if(g.edges.begin(), g.edges.end(), [&](const Edge& e) { return e.id == id; });
  if (it == g.edges.end())
    return fail(g, Error::UnknownEdge);
  Graph out = g;
  out.edges.erase(out.edges.begin() + (it - g.edges.begin()));
  return {std::move(out), Error::None, id};
}

Edit move_node(const Graph& g, NodeId id, double x, double y) {
  if (!g.find(id))
    return fail(g, Error::UnknownNode);
  Graph out = g;
  for (auto& n : out.nodes)
    if (n.id == id) {
      n.x = x;
      n.y = y;
    }
  return {std::move(out), Error::None, id};
}

std::optional<std::vector<NodeId>> topo_order(const Graph& g) {
  const auto count = g.nodes.size(), end = g.edges.size();
  struct State { std::size_t pending, first; };
  struct Link { std::size_t to, next; };

  // A single FIFO rule for every board. Prepending in reverse preserves the
  // original wire order when a gate releases several successors at once.
  auto sort = [&](auto position, std::span<State> nodes, std::span<Link> links,
                  std::span<std::size_t> ready) -> std::optional<std::vector<NodeId>> {
    std::fill_n(nodes.begin(), count, State{0, end});
    for (std::size_t i = end; i > 0; --i) {
      const auto& edge = g.edges[i - 1];
      const auto from = position(edge.from.node), to = position(edge.to.node);
      if (from == count || to == count) return std::nullopt;
      ++nodes[to].pending;
      links[i - 1] = {to, nodes[from].first};
      nodes[from].first = i - 1;
    }
    std::size_t tail = 0;
    for (std::size_t i = 0; i < count; ++i)
      if (!nodes[i].pending) ready[tail++] = i;
    std::vector<NodeId> order;
    order.reserve(count);
    for (std::size_t head = 0; head < tail; ++head) {
      const auto i = ready[head];
      order.push_back(g.nodes[i].id);
      for (auto j = nodes[i].first; j != end; j = links[j].next)
        if (--nodes[links[j].to].pending == 0) ready[tail++] = links[j].to;
    }
    if (order.size() != count) return std::nullopt;
    return order;
  };

  // Tutorial boards fit in a short ID list even after many deletes. Only
  // the returned order needs heap storage. Chips can have more than two pins.
  constexpr std::size_t small = 32;
  if (count <= small && end <= small * 2) {
    std::array<NodeId, small> ids;
    auto last = ids.begin();
    for (const auto& n : g.nodes) {
      if (std::find(ids.begin(), last, n.id) != last) return std::nullopt;
      *last++ = n.id;
    }
    auto position = [&](NodeId id) -> std::size_t {
      return std::find(ids.begin(), last, id) - ids.begin();
    };
    std::array<State, small> nodes;
    std::array<Link, small * 2> links;
    std::array<std::size_t, small> ready;
    return sort(position, nodes, links, ready);
  }

  std::vector<State> nodes(count);
  std::vector<Link> links(end);
  std::vector<std::size_t> ready(count);
  // A newly built chain already has an index. Check it before using it.
  std::size_t prefix = 0;
  while (prefix < count && g.nodes[prefix].id == prefix + 1) ++prefix;
  if (prefix == count) {
    auto position = [&](NodeId id) { return id && id <= count ? id - 1 : count; };
    return sort(position, nodes, links, ready);
  }

  std::unordered_map<NodeId, std::size_t> index;
  index.reserve(count);
  for (std::size_t i = 0; i < count; ++i)
    if (!index.emplace(g.nodes[i].id, i).second) return std::nullopt;
  auto position = [&](NodeId id) {
    const auto it = index.find(id);
    return it == index.end() ? count : it->second;
  };
  return sort(position, nodes, links, ready);
}

Error History::apply(const Edit& e) {
  if (!e.ok())
    return e.error;
  if (e.graph == now_)
    return Error::None;  // 바뀐 것이 없으면 기록하지 않는다
  undo_.push_back(std::move(now_));
  if (undo_.size() > limit_)
    undo_.erase(undo_.begin());
  now_ = e.graph;
  redo_.clear();
  return Error::None;
}

bool History::undo() {
  if (undo_.empty())
    return false;
  redo_.push_back(std::move(now_));
  now_ = std::move(undo_.back());
  undo_.pop_back();
  return true;
}

bool History::redo() {
  if (redo_.empty())
    return false;
  undo_.push_back(std::move(now_));
  now_ = std::move(redo_.back());
  redo_.pop_back();
  return true;
}

}  // namespace nnc
