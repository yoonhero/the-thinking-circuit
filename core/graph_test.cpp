// 회로 그래프 단위 테스트. 외부 의존성 없이 ctest로 돈다.
#include "graph.hpp"

#include <cstdio>

using namespace nnc;

static int g_fail = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++g_fail; } \
  } while (0)

static PortRef out(NodeId n, int i = 0) { return {n, Side::Out, i}; }
static PortRef in(NodeId n, int i = 0) { return {n, Side::In, i}; }

// 퍼즐 2-2의 빈 작업대: 입력 a, b와 출력 lo, hi
struct Board {
  Graph g;
  NodeId a, b, lo, hi;
};
static Board board() {
  Board s;
  auto e = add_node(s.g, Kind::Input, 0, 0, "a"); s.g = e.graph; s.a = e.id;
  e = add_node(s.g, Kind::Input, 0, 100, "b"); s.g = e.graph; s.b = e.id;
  e = add_node(s.g, Kind::Output, 500, 0, "lo"); s.g = e.graph; s.lo = e.id;
  e = add_node(s.g, Kind::Output, 500, 100, "hi"); s.g = e.graph; s.hi = e.id;
  return s;
}
static NodeId put(Graph& g, Kind k) { auto e = add_node(g, k, 0, 0); g = e.graph; return e.id; }
static void wire(Graph& g, PortRef f, PortRef t) { auto e = connect(g, f, t); CHECK(e.ok()); g = e.graph; }

static void test_connect_rules() {
  Board s = board();
  Graph g = s.g;
  NodeId sub = put(g, Kind::Sub), relu = put(g, Kind::Relu);
  wire(g, out(s.a), in(sub, 0));
  wire(g, out(s.b), in(sub, 1));
  wire(g, out(sub), in(relu));

  // 입력 단자에는 선 하나
  auto e = connect(g, out(s.a), in(sub, 1));
  CHECK(e.error == Error::InputOccupied);
  CHECK(e.graph == g);  // 실패해도 그래프는 그대로
  const auto moving = g.edge_into(in(sub, 1))->id;
  CHECK(check_connect(g, out(s.a), in(sub, 1), moving) == Error::None);
  CHECK(check_connect(g, out(s.b), in(sub, 0), moving) == Error::InputOccupied);
  CHECK(check_connect(g, out(relu), in(sub, 1), moving) == Error::Cycle);
  // 방향
  CHECK(connect(g, in(relu), out(sub)).error == Error::Direction);
  CHECK(connect(g, out(relu), out(sub)).error == Error::Direction);
  // 없는 단자
  CHECK(connect(g, out(relu), in(s.hi, 1)).error == Error::BadPort);
  CHECK(connect(g, out(s.hi), in(relu)).error == Error::BadPort);  // 출력 노드에는 출력 단자가 없다
  // 순환: relu → sub의 빈 입력이 있다면 순환. 자리를 비워 순환 검사까지 닿게 한다
  auto freed = disconnect(g, g.edge_into(in(sub, 1))->id);
  CHECK(freed.ok());
  CHECK(connect(freed.graph, out(relu), in(sub, 1)).error == Error::Cycle);
  NodeId r2 = put(g, Kind::Relu);
  CHECK(connect(g, out(r2), in(r2)).error == Error::Cycle);  // 자기 자신
  // 출력 분기 허용
  NodeId add = put(g, Kind::Add);
  wire(g, out(s.b), in(add, 0));  // b는 이미 sub로도 나간다
  CHECK(g.edges.size() == 4);
}

static void test_remove_and_ids() {
  Board s = board();
  Graph g = s.g;
  NodeId relu = put(g, Kind::Relu);
  wire(g, out(s.b), in(relu));
  wire(g, out(relu), in(s.hi));
  CHECK(remove_node(g, s.a).error == Error::Protected);
  CHECK(remove_node(g, s.hi).error == Error::Protected);
  auto e = remove_node(g, relu);
  CHECK(e.ok());
  CHECK(e.graph.edges.empty());  // 닿은 선도 지워짐
  NodeId again = put(e.graph, Kind::Relu);
  CHECK(again != relu);  // 지운 id는 다시 쓰지 않음
  CHECK(remove_node(g, 999).error == Error::UnknownNode);
}

// 퍼즐 2-2: 정답 회로 9선, 오답 회로 10선, 오답에서 R(b)를 지우고 b를 바로 이으면 9선
static void test_sort2_wiring() {
  Board s = board();
  Graph g = s.g;
  NodeId s1 = put(g, Kind::Sub), r1 = put(g, Kind::Relu), add = put(g, Kind::Add), s2 = put(g, Kind::Sub);
  wire(g, out(s.a), in(s1, 0));
  wire(g, out(s.b), in(s1, 1));
  wire(g, out(s1), in(r1));
  wire(g, out(r1), in(add, 1));
  wire(g, out(add), in(s.hi));
  wire(g, out(s.a), in(s2, 0));
  wire(g, out(r1), in(s2, 1));
  wire(g, out(s2), in(s.lo));
  Graph common = g;

  Graph right = common;
  wire(right, out(s.b), in(add, 0));
  CHECK(right.edges.size() == 9);
  CHECK(right.operation_count() == 4);

  Graph wrong = common;
  NodeId rb = put(wrong, Kind::Relu);
  wire(wrong, out(s.b), in(rb));
  wire(wrong, out(rb), in(add, 0));
  CHECK(wrong.edges.size() == 10);
  CHECK(wrong.operation_count() == 5);

  auto fixed = remove_node(wrong, rb);
  CHECK(fixed.ok());
  CHECK(fixed.graph.edges.size() == 8);
  auto done = connect(fixed.graph, out(s.b), in(add, 0));
  CHECK(done.ok());
  CHECK(done.graph.edges.size() == 9);

  auto order = topo_order(done.graph);
  CHECK(order.has_value());
  auto pos = [&](NodeId id) { for (std::size_t i = 0; i < order->size(); ++i) if ((*order)[i] == id) return i; return order->size(); };
  CHECK(pos(s1) < pos(r1));
  CHECK(pos(r1) < pos(add));
  CHECK(pos(add) < pos(s.hi));
  CHECK(pos(r1) < pos(s2));

  // 부분 추출: s1(Sub)+r1(ReLU)만 선택 → 공개 입력 2(a·b), 공개 출력 1(r1)
  auto sub = extract(common, {s1, r1});
  CHECK(sub.has_value());
  if (sub) {
    int ins = 0, outs = 0, body_ops = 0;
    for (auto& n : sub->nodes) {
      if (n.kind == Kind::Input) ++ins;
      else if (n.kind == Kind::Output) ++outs;
      else ++body_ops;
    }
    CHECK(ins == 2);       // a, b 외부 입력
    CHECK(outs == 1);      // r1 출력이 외부(add, s2)에서 쓰임 → 공개 출력 하나
    CHECK(body_ops == 2);  // Sub, ReLU
    CHECK(topo_order(*sub).has_value());
  }
  // 같은 외부 출력 포트가 두 내부 입력으로: add와 s2 둘 다 r1을 받는 상태에서 add+s2 추출 → r1은 공개 입력 하나로 합침
  Graph fan = common;
  wire(fan, out(s.b), in(add, 0));  // add 완성
  auto merged = extract(fan, {add, s2});
  CHECK(merged.has_value());
  if (merged) {
    int ins = 0;
    for (auto& n : merged->nodes) if (n.kind == Kind::Input) ++ins;
    // 공개 입력: r1(add·s2 공유 → 1) + a(s2) + b(add) = 3
    CHECK(ins == 3);
  }
  // 출력이 전혀 없는 선택은 없다(모든 연산은 출력 1개) — 빈 선택은 nullopt
  CHECK(!extract(common, {}).has_value());

  // 부분 접기: common에서 s1(Sub)+r1(ReLU)만 칩으로 치환
  int cost_before = wire_cost(common);
  auto folded = fold(common, {s1, r1});
  CHECK(folded.has_value());
  if (folded) {
    int chips = 0, ops_left = 0;
    for (auto& n : folded->nodes) {
      if (n.circuit) ++chips;
      else if (n.kind != Kind::Input && n.kind != Kind::Output) ++ops_left;
    }
    CHECK(chips == 1);        // 칩 하나로 치환
    CHECK(ops_left == 2);     // 남은 연산: add, s2
    CHECK(topo_order(*folded).has_value());  // 순환 없음
    CHECK(wire_cost(*folded) == cost_before);  // 펼친 비용 보존
    // 칩의 출력이 외부(add, s2)로 이어지는 선이 남아 있다
    int chip_out_edges = 0;
    NodeId chip = 0;
    for (auto& n : folded->nodes) if (n.circuit) chip = n.id;
    for (auto& e : folded->edges) if (e.from.node == chip) ++chip_out_edges;
    CHECK(chip_out_edges >= 1);
  }

  // 변경 적용: 정의 수정 뒤 배치본을 단자 이름으로 재매핑
  if (folded) {
    NodeId chip = 0;
    for (auto& n : folded->nodes) if (n.circuit) chip = n.id;
    // 새 정의: 같은 공개 입력 이름(in1,in2)·출력 이름(out1)을 유지하되 연산만 바꿈(ReLU 추가 없이도 OK)
    const Graph& def = *folded->find(chip)->circuit;
    auto remapped = apply_revision(*folded, chip, def, 2);
    CHECK(remapped.has_value());  // 같은 단자면 그대로 성공
    if (remapped) {
      NodeId c2 = 0;
      for (auto& n : remapped->nodes) if (n.circuit) c2 = n.id;
      CHECK(remapped->find(c2)->revision == 2);
      CHECK(topo_order(*remapped).has_value());
    }
    Graph reordered = def;
    std::vector<size_t> ports;
    for (size_t i = 0; i < reordered.nodes.size(); ++i)
      if (reordered.nodes[i].kind == Kind::Input) ports.push_back(i);
    CHECK(ports.size() == 2);
    std::swap(reordered.nodes[ports[0]], reordered.nodes[ports[1]]);
    auto changed = apply_revision(*folded, chip, reordered, 2);
    CHECK(changed.has_value());
    if (changed)
      for (size_t i = 0; i < folded->edges.size(); ++i)
        if (folded->edges[i].to.node == chip)
          CHECK(changed->edges[i].to.index == 1 - folded->edges[i].to.index);
    // A new port with the same caption and binding name is not the old connected port.
    Graph replaced = def;
    auto& port = replaced.nodes[ports[0]];
    NodeId old_id = port.id;
    port.id = replaced.next_node++;
    for (auto& e : replaced.edges) if (e.from.node == old_id) e.from.node = port.id;
    RevisionIssue reason;
    CHECK(!apply_revision(*folded, chip, replaced, 2, &reason));
    CHECK(reason == RevisionIssue::RemovedPort);
    Graph broken = def;
    broken.edges.front().to.node = broken.next_node;
    CHECK(!apply_revision(*folded, chip, broken, 2, &reason));
    CHECK(reason == RevisionIssue::InvalidDefinition);
    // 연결된 단자가 사라진 정의로는 거부
    Graph stripped = def;
    // out1 출력 노드를 제거해 연결된 출력이 사라지게 한다
    for (size_t i = 0; i < stripped.nodes.size(); ++i)
      if (stripped.nodes[i].kind == Kind::Output) {
        // 그 출력에 닿는 내부 선도 제거
        EdgeId drop = 0;
        for (auto& e : stripped.edges) if (e.to.node == stripped.nodes[i].id) drop = e.id;
        if (drop) stripped = disconnect(stripped, drop).graph;
        stripped.nodes.erase(stripped.nodes.begin() + i);
        break;
      }
    bool chip_has_out = false;
    for (auto& e : folded->edges) if (e.from.node == chip) chip_has_out = true;
    if (chip_has_out)
      CHECK(!apply_revision(*folded, chip, stripped, 2).has_value());  // 연결 단자 제거 → 거부
  }
}

static void test_history() {
  Board s = board();
  History h(s.g);
  CHECK(!h.can_undo());
  auto e = add_node(h.now(), Kind::Relu, 10, 10);
  NodeId relu = e.id;
  CHECK(h.apply(e) == Error::None);
  CHECK(h.apply(connect(h.now(), out(s.a), in(relu))) == Error::None);
  CHECK(h.now().edges.size() == 1);
  // 실패한 편집은 기록하지 않는다
  CHECK(h.apply(connect(h.now(), out(s.b), in(relu))) == Error::InputOccupied);
  CHECK(h.undo());
  CHECK(h.now().edges.empty());
  CHECK(h.undo());
  CHECK(h.now() == s.g);
  CHECK(!h.undo());
  CHECK(h.redo() && h.redo());
  CHECK(h.now().edges.size() == 1);
  // 되돌린 뒤 새 편집을 하면 다시 실행할 것은 사라진다
  CHECK(h.undo());
  CHECK(h.apply(move_node(h.now(), relu, 50, 50)) == Error::None);
  CHECK(!h.can_redo());
  // 바뀌지 않는 편집은 기록하지 않는다
  Graph before = h.now();
  CHECK(h.apply(move_node(h.now(), relu, 50, 50)) == Error::None);
  CHECK(h.undo());
  CHECK(h.now() != before);
}

static void test_topo_order() {
  Graph g;
  CHECK(topo_order(g) == std::vector<NodeId>{});
  // Ready inputs follow node order. Newly ready gates follow the wire that
  // satisfied their last input, even when two pins share a source.
  constexpr NodeId far = 1'000'000'000;
  g.nodes = {{29, Kind::Input, "x"}, {1, Kind::Input, "y"}, {8, Kind::Add, ""},
             {12, Kind::Relu, ""}, {far, Kind::Relu, ""}, {4, Kind::Add, ""}};
  g.edges = {{1, out(29), in(far)}, {2, out(29), in(8)}, {3, out(29), in(12)},
             {4, out(29), in(8, 1)}, {5, out(far), in(4)}, {6, out(8), in(4, 1)}};
  const std::vector<NodeId> expected{29, 1, far, 12, 8, 4};
  CHECK(topo_order(g) == expected);

  // Both a self-loop and a cycle confined to one branch invalidate the order.
  for (NodeId source : {far, NodeId{4}}) {
    auto broken = g;
    broken.edges[0].from.node = source;
    CHECK(!topo_order(broken));
  }
  // Dangling endpoints must fail before indexing the node arrays.
  g.edges.front().from.node = 999;
  CHECK(!topo_order(g));
  g.edges.front().from.node = 29;
  g.edges.front().to.node = 999;
  CHECK(!topo_order(g));
  g.edges.front().to.node = far;
  g.nodes.push_back(g.nodes.front());
  CHECK(!topo_order(g));
}

static void test_topo_workspace_limits() {
  for (NodeId count : {31u, 32u, 33u, 257u}) {
    Graph g;
    std::vector<NodeId> order;
    for (NodeId id = 1; id <= count; ++id) {
      g.nodes.push_back({id, id == 1 ? Kind::Input : Kind::Relu, ""});
      if (id > 1) g.edges.push_back({id - 1, out(id - 1), in(id)});
      order.push_back(id);
    }
    CHECK(topo_order(g) == order);
    g.edges.front().from.node = 0;
    CHECK(!topo_order(g));
    g.edges.front().from.node = 1;
    g.edges.back().to.node = count + 1;
    CHECK(!topo_order(g));
    g.edges.back().to.node = count;
    std::swap(g.nodes[0], g.nodes[1]);
    CHECK(topo_order(g) == order);
    g.nodes.push_back(g.nodes.front());
    CHECK(!topo_order(g));
  }

  // A saved chip can exceed the wire buffer even on a two-node board.
  Graph g;
  g.nodes = {{1, Kind::Input, "x"}, {2, Kind::Circuit, "fan-in"}};
  auto child = std::make_shared<Graph>();
  g.nodes.back().circuit = child;
  const std::vector<NodeId> expected{1, 2};
  for (int i = 0; i < 65; ++i) {
    child->nodes.push_back({child->next_node++, Kind::Input, std::to_string(i)});
    g.edges.push_back({g.next_edge++, out(1), in(2, i)});
    if (i >= 62) CHECK(topo_order(g) == expected);
  }
}

int main() {
  test_topo_order();
  test_topo_workspace_limits();
  test_connect_rules();
  test_remove_and_ids();
  test_sort2_wiring();
  test_history();
  std::printf("graph_test: %s\n", g_fail ? "FAIL" : "PASS");
  return g_fail ? 1 : 0;
}
