// 회로 그래프: 노드·단자·선과 편집 규칙. 창·시간·그리기와 무관한 순수 값 타입.
// 규칙(이전 MVP graph 규칙을 사양으로 옮김):
//   - 선은 출력 단자에서 입력 단자로만 잇는다.
//   - 입력 단자 하나에는 선 하나만. 출력 단자는 여러 곳으로 나갈 수 있다.
//   - 순환을 만드는 선은 거부한다.
//   - 퍼즐의 입력·출력 노드는 지울 수 없다.
//   - 지운 노드·선의 id는 다시 쓰지 않는다.
// 모든 편집은 새 Graph를 돌려준다. 실패하면 원래 그래프와 이유를 돌려준다. 실행 취소 단위는 편집 하나다.
#pragma once
#include "language.hpp"
#include <cstdint>
#include <memory>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace nnc {

enum class Kind { Input, Output, Add, Sub, Relu, MulConst, AddConst, Circuit };

int input_count(Kind k);
int output_count(Kind k);

using NodeId = std::uint32_t;
using EdgeId = std::uint32_t;

enum class Side { In, Out };

struct PortRef {
  NodeId node = 0;
  Side side = Side::Out;
  int index = 0;
  bool operator==(const PortRef&) const = default;
};

struct Graph;

struct Node {
  NodeId id = 0;
  Kind kind = Kind::Add;
  std::string name;  // 퍼즐 입출력 이름(a, b, lo, hi). 연산 노드는 비어 있다. 공개 단자의 라벨이기도 하다
  double x = 0, y = 0;
  double constant = 0;
  int color = 0;  // 공개 단자 색 (0=잉크 기본, 1~ 팔레트). 식별용이며 방향·계산과 무관
  int shape = 0;  // 공개 단자 모양 (0=사각, 1=원, 2=마름모). 연결 식별자가 아님
  std::shared_ptr<const Graph> circuit{};
  std::optional<std::string> label{};  // Public port caption. name remains the evaluator binding.
  std::uint32_t definition = 0;  // 배치된 칩이 가리키는 보관함 정의 id (0=없음). 스냅샷은 circuit에 유지
  std::uint32_t revision = 0;    // 그 칩이 복사해 온 정의 revision
  const std::string& port_label() const { return label ? *label : name; }
  bool operator==(const Node&) const = default;
};

int input_count(const Node& n);
int output_count(const Node& n);

struct Bend {
  double x = 0, y = 0;
  bool axis = false;
  bool operator==(const Bend&) const = default;
};

struct Edge {
  EdgeId id = 0;
  PortRef from;  // 출력 단자
  PortRef to;    // 입력 단자
  std::vector<Bend> bends{};
  bool axis = false;
  bool operator==(const Edge&) const = default;
};

enum class Error {
  None,
  UnknownNode,
  UnknownEdge,
  BadPort,        // 그 노드에 없는 단자 번호
  Direction,      // 출력→입력 방향이 아님
  InputOccupied,  // 입력 단자에 이미 선이 있음
  Cycle,          // 순환이 생김(자기 자신 포함)
  Protected,      // 퍼즐 입출력 노드는 지울 수 없음
};

const char* message(Error e, Language language);

struct Graph {
  std::vector<Node> nodes;
  std::vector<Edge> edges;
  NodeId next_node = 1;
  EdgeId next_edge = 1;
  bool operator==(const Graph&) const = default;

  const Node* find(NodeId id) const;
  const Edge* edge_into(PortRef to) const;  // 입력 단자에 들어오는 선
  std::size_t operation_count() const;      // 입력·출력을 뺀 부품 수
};

std::map<Kind, int> part_counts(const Graph&);
int input_wire_cost(const Node&, int port);  // Expanded destinations fed by one external input wire.
int wire_cost(const Graph&);
bool same_circuit(const Graph&, const Graph&);
// 선택한 연산 노드들을 하나의 회로 정의로 추출한다(명세 §8 경계 규칙).
// 외부에서 들어오는 입력/미연결 필수 입력은 공개 Input으로, 외부에서 쓰는 출력은 공개 Output으로 노출한다.
// 같은 외부 출력 포트가 여러 내부 입력으로 가면 공개 입력 하나 + 내부 fanout. 출력이 없으면 nullopt.
std::optional<Graph> extract(const Graph& g, const std::vector<NodeId>& selection);
// 추출 결과 + 경계 매핑. fold가 외부 연결을 칩 단자에 다시 잇는 데 쓴다.
struct Extraction {
  Graph circuit;
  std::vector<std::optional<PortRef>> input_source;  // 공개 입력 i를 먹이는 외부 출력(없으면 미연결)
  std::vector<PortRef> output_source;                // 공개 출력 j의 내부 소스(원본 노드 포트)
};
std::optional<Extraction> extract_detail(const Graph& g, const std::vector<NodeId>& selection);
// 선택한 부분을 하나의 Circuit 노드로 치환한 새 작업대 그래프(외부 연결 유지, 한 번의 편집).
// 접었을 때 순환이 생기거나 추출이 불가능하면 nullopt(원본 유지).
std::optional<Graph> fold(const Graph& g, const std::vector<NodeId>& selection);
enum class RevisionIssue { None, InvalidDefinition, RemovedPort, InvalidWiring };
// Update one chip. Its public IO node IDs identify the connected ports across revisions.
// 연결된 단자가 새 정의에 없거나, 재매핑이 순환을 만들면 nullopt(전체 거부).
std::optional<Graph> apply_revision(const Graph& board, NodeId chip, const Graph& definition,
                                    std::uint32_t revision, RevisionIssue* issue = nullptr);

struct Edit {
  Graph graph;
  Error error = Error::None;
  std::uint32_t id = 0;  // 새로 만든 노드나 선의 id
  bool ok() const { return error == Error::None; }
};

Edit add_node(const Graph& g, Kind kind, double x, double y, std::string name = {});
Edit remove_node(const Graph& g, NodeId id);  // 닿은 선도 함께 지운다
Edit connect(const Graph& g, PortRef from, PortRef to);
Edit disconnect(const Graph& g, EdgeId id);
Edit move_node(const Graph& g, NodeId id, double x, double y);

Error check_connect(const Graph& g, PortRef from, PortRef to, EdgeId moving = 0);
bool reaches(const Graph& g, NodeId from, NodeId to);  // from의 출력을 따라 to에 닿는가
// 입력에서 출력 쪽으로의 순서. 순환이 있으면 nullopt(편집 규칙상 생기지 않는다).
std::optional<std::vector<NodeId>> topo_order(const Graph& g);

// 실행 취소: 편집 하나가 한 단계. 끌어 옮기기는 놓을 때 한 번만 commit한다.
class History {
 public:
  explicit History(Graph start, std::size_t limit = 100) : now_(std::move(start)), limit_(limit) {}
  const Graph& now() const { return now_; }
  Error apply(const Edit& e);  // 성공한 편집만 기록한다
  bool undo();
  bool redo();
  bool can_undo() const { return !undo_.empty(); }
  bool can_redo() const { return !redo_.empty(); }

 private:
  Graph now_;
  std::vector<Graph> undo_, redo_;
  std::size_t limit_;
};

}  // namespace nnc
