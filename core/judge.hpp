// 회로 평가와 퍼즐 판정. 정답 기준은 CPU double이다.
//   evaluate: 한 사례에서 모든 노드·선의 값. 입력이 빈 단자가 있으면 그 아래는 값 없음(연결 대기).
//   check:    공개 사례 전부와 부품·선 한도를 본다. 실패하면 첫 반례를 알려 준다.
// 첫 반례 = 값이 모두 도착했는데 목표와 다른 첫 사례 (이전 MVP와 같다). 연결 대기 사례는 반례가 아니다.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "graph.hpp"

namespace nnc {

using Inputs = std::map<std::string, double>;

struct Case {
  Inputs inputs;                         // 입력 이름 → 값
  std::map<std::string, double> target;  // 출력 이름 → 목표
};

struct Puzzle {
  std::string id, next;
  struct {
    const char* english = "";
    const char* korean = "";
  } titles;
  std::string title(Language language) const { return localized(language, titles.english, titles.korean); }
  std::vector<Kind> tray;
  int sorters = 0;
  std::vector<std::string> input_names;
  std::vector<std::string> output_names;
  std::vector<Case> cases;
  std::map<Kind, int> part_limit;  // 부품 종류별 최대 수 (없는 종류는 0개)
  int max_edges = 0;
  double tolerance = 0.001;  // 절대 오차
  bool matches(double actual, double target) const;
  bool in_tutorial() const { return !next.empty() || id == "3-1"; }
  bool introductory() const { return id == "1-1" || id == "1-2" || id == "2-1"; }
};

struct Trace {
  std::map<std::pair<NodeId, int>, double> ports;
  std::map<NodeId, double> node;                        // 값이 도착한 노드의 출력
  std::map<EdgeId, double> wire;                        // 값이 도착한 선
  std::map<std::string, std::optional<double>> output;  // 퍼즐 출력 이름 → 값 (없으면 연결 대기)
};

Trace evaluate(const Graph& g, const Inputs& inputs);

struct OutputResult {
  std::optional<double> actual;
  double target = 0;
  bool pass = false;
};

struct CaseResult {
  std::map<std::string, OutputResult> outputs;
  bool pass = false;
  bool waiting = false;  // 값이 도착하지 않은 출력이 있음
};

enum class LimitError { None, TooManyParts, TooManyEdges, ForbiddenPart };

struct Verdict {
  std::vector<CaseResult> cases;
  int passed = 0;
  std::optional<int> first_counterexample;  // 0부터 센 사례 번호
  std::vector<std::pair<LimitError, Kind>> limit_errors;
  int edges = 0;
  bool pass = false;
};

class BatchJudge;
Verdict check(const Graph& g, const Puzzle& p, BatchJudge* batch = nullptr);

// 퍼즐의 빈 작업대: 입력·출력 노드만 있는 그래프
Graph make_board(const Puzzle& p);
NodeId io_node(const Graph& g, const std::string& name);  // 이름으로 입출력 노드 찾기 (없으면 0)

// 퍼즐 2-2 두 수 정렬 (docs/design/campaign.md, plans/first-playable.md §1)
Puzzle sort2();
Puzzle sort3();
Puzzle neuron();
const std::vector<Puzzle>& campaign();
const Puzzle& puzzle_for(const std::string& id);

// 2-3 reuses saved two-input, two-output comparators. Slots are in their public
// order; display names and the name chosen by the player do not affect eligibility.
inline constexpr int kSort3Comparators = 3;
bool is_compare_swap(const Graph& definition);
std::string stock_error(const Puzzle&, const Graph& board, Language language);

}  // namespace nnc
