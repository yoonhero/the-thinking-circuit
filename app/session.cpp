#include "session.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <algorithm>
#include <set>
#include <cmath>
#include <limits>
#include <utility>
#include <unistd.h>
using J = nlohmann::json;
namespace nnc {
static Workspace initial_board(Puzzle puzzle, double w, double h) {
  Workspace board;
  auto& camera = board.camera;
  // Keep both socket leads clear on the pre-wired board even at minimum width.
  camera.z = puzzle.id == "2-1" ? std::min(1.35, w / 1040.) : 1.35;
  auto g = make_board(puzzle);
  for (auto side : {Kind::Input, Kind::Output}) {
    const auto count = side == Kind::Input ? puzzle.input_names.size() : puzzle.output_names.size();
    int i = 0;
    for (auto& n : g.nodes)
      if (n.kind == side) {
        n.x = (side == Kind::Input ? 64 : w - 64) / camera.z;
        n.y = h * (count == 1 ? .48 : std::lerp(.29, .72, double(i++) / (count - 1))) / camera.z;
      }
  }
  if (puzzle.id == "1-1") {
    g.nodes[0].x = .23 * w / camera.z;
    g.nodes[1].x = .77 * w / camera.z;
  }
  if (puzzle.id == "2-1") {
    // Leave the direct path from subtraction to addition clear of the ReLU.
    const double height = (h - 116) / camera.z;
    auto a = io_node(g, "a"), b = io_node(g, "b"), hi = io_node(g, "hi");
    g.nodes[0].y = height * .2;
    g.nodes[1].y = height * .83;
    g.nodes[2].y = height * .65;
    auto put = [&](Kind kind, double x, double y) {
      auto result = add_node(g, kind, x * w / camera.z, y * height);
      g = std::move(result.graph);
      return result.id;
    };
    auto sub = put(Kind::Sub, .26, .48), relu = put(Kind::Relu, .50, .36), add = put(Kind::Add, .74, .65);
    auto wire = [&](NodeId src, NodeId dest, int i = 0) {
      g = connect(g, {src, Side::Out, 0}, {dest, Side::In, i}).graph;
    };
    wire(a, sub);
    wire(b, sub, 1);
    wire(sub, relu);
    wire(b, add, 1);
    wire(add, hi);
  }
  if (puzzle.id == "3-1") board.sample = 1;
  board.history = History(std::move(g));
  board.puzzle = std::move(puzzle);
  return board;
}
bool Saved::is_sorter() const {
  return puzzle == "2-2" && io_node(graph, "a") && io_node(graph, "b") && io_node(graph, "lo") &&
         io_node(graph, "hi") && is_compare_swap(graph);
}

void Session::inspect() {
  checked = history.now();
  verdict = check(*checked, puzzle);
  if (verdict->pass) books[puzzle.id].cleared = true;
  if (verdict->first_counterexample)
    sample = *verdict->first_counterexample;
}
void Session::start(Puzzle p, double w, double h) {
  static_cast<Workspace&>(*this) = initial_board(std::move(p), w, h);
  books.clear();
  books.try_emplace(puzzle.id);
}
int Session::last_slot(const std::string& id) const {
  auto it = books.find(id);
  return it == books.end() ? 0 : it->second.last;
}
const Workspace* Session::workspace(const std::string& id, int slot) const {
  auto it = books.find(id);
  if (it == books.end() || slot < 0 || slot >= kSlots) return nullptr;
  if (id == puzzle.id && slot == it->second.last) return this;
  const auto& other = it->second.inactive[slot];
  return other ? &*other : nullptr;
}
int Session::completed_slot(const std::string& id) const {
  for (int i = 0; i < kSlots; ++i) {
    const int slot = (last_slot(id) + i) % kSlots;
    if (auto* work = workspace(id, slot); work && work->passed()) return slot;
  }
  return -1;
}
const Workspace* Session::completed(const std::string& id) const {
  return workspace(id, completed_slot(id));
}
bool Session::cleared(const std::string& id) const {
  auto it = books.find(id);
  return it != books.end() && it->second.cleared;
}

std::string Session::lock_reason(const Puzzle& p, bool has_sorter) const {
  // An existing board owns a snapshot of its parts, even if the original was removed.
  if (books.contains(p.id)) return {};
  const Puzzle* prerequisite = nullptr;
  if (p.id == "1-3") prerequisite = &puzzle_for("2-1");
  else if (p.id == "2-3") prerequisite = &puzzle_for("2-2");
  else
    for (const auto& previous : campaign())
      if (previous.next == p.id) prerequisite = &previous;
  if (p.sorters && !has_sorter) return text("Save a sorter first", "두 칸 정렬기 저장 후");
  if (prerequisite && !cleared(prerequisite->id))
    return text("Finish ", "") + prerequisite->title(settings.language) + text(" first", " 통과 후");
  return {};
}

bool Session::tutorial_complete() const {
  for (const auto& p : campaign())
    if (p.in_tutorial() && !cleared(p.id)) return false;
  return true;
}
int Session::unused_tutorial_slot() const {
  for (int slot = 0; slot < kSlots; ++slot)
    if (std::none_of(campaign().begin(), campaign().end(),
                     [&](const Puzzle& p) { return p.in_tutorial() && workspace(p.id, slot); }))
      return slot;
  return -1;
}
int Session::next_slot() const {
  // Keep the run's letter on new boards. Existing work still resumes in its last slot.
  const int here = last_slot(puzzle.id);
  return workspace("1-1", here) && !workspace(puzzle.next, here) ? here : last_slot(puzzle.next);
}
int Session::empty_slot(const std::string& id) const {
  for (int i = 0; i < kSlots; ++i)
    if (!workspace(id, i)) return i;
  return -1;
}
bool Session::open(std::string id, int slot, OpenMode mode, double w, double h, std::uint32_t sorter) {
  if (slot < 0 || slot >= kSlots) return false;
  const auto& target = puzzle_for(id);
  if (!lock_reason(target, sorter != 0).empty()) return false;
  const bool here = puzzle.id == id && slot == last_slot(id);
  if (mode == OpenMode::Restart && !here) return false;
  if (mode == OpenMode::Resume && here) return true;
  Workspace next;
  if (mode == OpenMode::Resume && workspace(id, slot)) {
    auto& stored = books.at(id).inactive[slot];
    next = std::move(*stored);
    stored.reset();
  } else if (mode == OpenMode::Duplicate) {
    if (id != puzzle.id || workspace(id, slot)) return false;
    next = *this;
    next.history = History(history.now());
  } else if (mode == OpenMode::Extend) {
    auto* source = completed("2-1");
    if (id != "2-2" || !source || workspace(id, slot)) return false;
    next.puzzle = sort2();
    next.sample = source->sample;
    next.camera = source->camera;
    const auto& g = source->history.now();
    auto hi = g.find(io_node(g, "hi"));
    double y = std::min(g.find(io_node(g, "a"))->y, hi->y - 125);
    auto extended = add_node(g, Kind::Output, hi->x, y, "lo").graph;
    // Public slots follow node order. Moving the new terminal leaves all old IDs intact.
    auto at = std::find_if(extended.nodes.begin(), extended.nodes.end(),
                           [&](const Node& n) { return n.id == hi->id; });
    std::rotate(at, extended.nodes.end() - 1, extended.nodes.end());
    next.history = History(std::move(extended));
  } else {
    if (mode != OpenMode::Restart && workspace(id, slot)) return false;
    if (target.sorters && std::none_of(library.begin(), library.end(), [&](const Saved& piece) {
          return piece.id == sorter && piece.is_sorter();
        })) return false;
    next = initial_board(target, w, h);
    next.tray_sorter_id = target.sorters ? sorter : 0;
    next.drawer = id == "2-3";
  }
  auto& active = static_cast<Workspace&>(*this);
  if (auto previous = books.find(puzzle.id); !here && previous != books.end()) {
    auto& from = previous->second;
    from.inactive[from.last] = std::move(active);
  }
  books[id].last = slot;
  active = std::move(next);
  return true;
}
static J encode(const Graph& g) {
  J n = J::array(), e = J::array();
  for (const auto& x : g.nodes) {
    J v = {x.id, x.kind, x.name, x.x, x.y, x.constant, x.color, x.shape};
    if (x.circuit) {
      v.push_back(encode(*x.circuit));
      v.push_back(x.definition);  // index 9,10: 배치본이 가리키는 정의 id·revision
      v.push_back(x.revision);
    } else if (x.label && (x.kind == Kind::Input || x.kind == Kind::Output))
      v.push_back(*x.label);
    n.push_back(v);
  }
  for (const auto& x : g.edges) {
    J bends = J::array();
    for (const auto& b : x.bends)
      bends.push_back({b.x, b.y, b.axis});
    e.push_back({x.id, x.from.node, x.from.index, x.to.node, x.to.index, x.axis, bends});
  }
  return {{"nodes", n}, {"edges", e}, {"next", {g.next_node, g.next_edge}}};
}
// JSON's implicit numeric conversions can truncate fractions or wrap a negative ID.
template <class T = int>
static T integer(const J& v) {
  if (v.is_number_unsigned()) {
    auto n = v.get<std::uint64_t>();
    if (std::in_range<T>(n)) return static_cast<T>(n);
  } else if (v.is_number_integer()) {
    auto n = v.get<std::int64_t>();
    if (std::in_range<T>(n)) return static_cast<T>(n);
  }
  throw std::runtime_error("잘못된 정수");
}
static std::uint32_t next_id(const J& v) {
  auto id = integer<std::uint32_t>(v);
  if (!id || id == UINT32_MAX) throw std::runtime_error("잘못된 다음 번호");
  return id;
}
static double coordinate(const J& v) {
  // The renderer uses float points. Beyond this range even adjacent whole points
  // can coincide, and stepping through a grid may no longer advance at all.
  constexpr double limit = 1u << std::numeric_limits<float>::digits;
  auto x = v.get<double>();
  if (!std::isfinite(x) || std::abs(x) >= limit) throw std::runtime_error("잘못된 좌표");
  return x;
}
static Graph decode(const J& j, int depth = 0) {
  if (depth > 64)
    throw std::runtime_error("회로 중첩이 너무 깊습니다");
  Graph g;
  std::set<NodeId> ids;
  std::set<EdgeId> edge_ids;
  for (const auto& v : j.at("nodes").get_ref<const J::array_t&>()) {
    Node n{integer<NodeId>(v.at(0)), Kind(integer(v.at(1))), v.at(2),
           coordinate(v.at(3)), coordinate(v.at(4)), v.at(5)};
    n.color = integer(v.at(6));
    n.shape = integer(v.at(7));
    if (v.size() == 9 && (n.kind == Kind::Input || n.kind == Kind::Output))
      n.label = v.at(8).get<std::string>();
    if (n.id == 0 || !ids.insert(n.id).second || n.kind < Kind::Input || n.kind > Kind::Circuit ||
        !std::isfinite(n.constant))
      throw std::runtime_error("잘못된 조각");
    if (n.kind == Kind::Circuit) {
      n.circuit = std::make_shared<Graph>(decode(v.at(8), depth + 1));
      n.definition = integer<std::uint32_t>(v.at(9));
      n.revision = integer<std::uint32_t>(v.at(10));
    }
    g.nodes.push_back(n);
  }
  for (const auto& v : j.at("edges").get_ref<const J::array_t&>()) {
    Edge e{integer<EdgeId>(v.at(0)), {integer<NodeId>(v.at(1)), Side::Out, integer(v.at(2))},
           {integer<NodeId>(v.at(3)), Side::In, integer(v.at(4))}};
    if (!e.id || !edge_ids.insert(e.id).second || check_connect(g, e.from, e.to) != Error::None)
      throw std::runtime_error("잘못된 연결");
    e.axis = v.at(5);
    for (const auto& b : v.at(6).get_ref<const J::array_t&>())
      e.bends.push_back({coordinate(b.at(0)), coordinate(b.at(1)), b.at(2)});
    g.edges.push_back(e);
  }
  g.next_node = next_id(j.at("next").at(0));
  g.next_edge = next_id(j.at("next").at(1));
  if ((!ids.empty() && *ids.rbegin() >= g.next_node) ||
      (!edge_ids.empty() && *edge_ids.rbegin() >= g.next_edge))
    throw std::runtime_error("잘못된 회로 번호");
  return g;
}
std::string encode_selection(const Graph& g, const std::string& source) {
  return J{{"source", source}, {"selection", encode(g)}}.dump();
}
std::optional<CopiedSelection> decode_selection(const std::string& data) {
  try {
    const auto payload = J::parse(data);
    Graph g = decode(payload.at("selection"));
    if (g.nodes.empty() || std::any_of(g.nodes.begin(),g.nodes.end(),[](const Node& n){
      return n.kind==Kind::Input || n.kind==Kind::Output;
    })) return {};
    return CopiedSelection{payload.at("source").get<std::string>(), std::move(g)};
  } catch (const std::exception&) { return {}; }
}
static void validate_board(const Graph& g, const Puzzle& p) {
  std::vector<std::string> ins, outs;
  for (const auto& n : g.nodes) {
    if (n.kind == Kind::Input)
      ins.push_back(n.name);
    if (n.kind == Kind::Output)
      outs.push_back(n.name);
  }
  if (ins != p.input_names || outs != p.output_names)
    throw std::runtime_error("잘못된 입출력");
}
// 저장된 회로는 재사용 가능한 부분/전체 회로다. 퍼즐 입출력 이름과 일치할 필요는 없고,
// 구조만 유효하면 된다(공개 출력이 하나 이상, decode에서 연결·순환은 이미 검증됨).
static void validate_circuit(const Graph& g) {
  bool has_output = false;
  for (const auto& n : g.nodes)
    if (n.kind == Kind::Output)
      has_output = true;
  if (!has_output)
    throw std::runtime_error("회로에 출력이 없습니다");
}
static J encode_workspace(const Workspace& b) {
  J out = {{"graph", encode(b.history.now())}, {"case", b.sample},
           {"camera", {b.camera.x, b.camera.y, b.camera.z}}, {"drawer", b.drawer},
           {"folded", b.folded}, {"traySorterId", b.tray_sorter_id}, {"guide", b.guide}};
  if (b.checked) out["checked"] = encode(*b.checked);
  if (b.first_example) out["firstExample"] = *b.first_example;
  return out;
}
static Workspace decode_workspace(const J& j, const Puzzle& p) {
  Workspace b;
  b.puzzle = p;
  auto g = decode(j.at("graph"));
  validate_board(g, p);
  b.history = History(std::move(g));
  if (j.contains("checked")) {
    b.checked = decode(j.at("checked"));
    validate_board(*b.checked, p);
    b.verdict = check(*b.checked, p);
  }
  b.tray_sorter_id = integer<std::uint32_t>(j.at("traySorterId"));
  b.sample = std::clamp(integer(j.at("case")), 0, int(p.cases.size()) - 1);
  if (j.contains("firstExample"))
    b.first_example = std::clamp(integer(j.at("firstExample")), 0, int(p.cases.size()) - 1);
  const auto& c = j.at("camera");
  b.camera = {coordinate(c.at(0)), coordinate(c.at(1)), std::clamp(c.at(2).get<double>(), .55, 1.8)};
  b.drawer = j.at("drawer");
  b.guide = j.at("guide");
  if (b.passed()) b.folded = j.at("folded");
  return b;
}
bool write_session(const std::filesystem::path& dir, const Session& s, bool prefs, std::string& error) {
  if (dir.empty())
    return true;
  std::filesystem::path temp;
  bool opened = false;
  try {
    std::filesystem::create_directories(dir);
    J j;
    if (prefs)
      j = {{"grid", s.settings.grid},
           {"reduced", s.settings.reduced},
           {"sound", s.settings.sound},
           {"volume", s.settings.volume},
           {"language", s.text("en", "ko")}};
    else {
      J lib = J::array();
      for (const auto& c : s.library)
        lib.push_back({c.name, c.puzzle, encode(c.graph), c.id, c.revision});
      J books = J::object();
      for (const auto& [id, book] : s.books) {
        J slots = J::array();
        for (int i = 0; i < kSlots; ++i) {
          auto b = s.workspace(id, i);
          slots.push_back(b ? encode_workspace(*b) : J(nullptr));
        }
        books[id] = {{"last", book.last}, {"slots", std::move(slots)}};
        if (book.cleared) books[id]["cleared"] = true;
      }
      j = {{"puzzle", s.puzzle.id}, {"books", std::move(books)}, {"library", std::move(lib)},
           {"nextDefinition", s.next_definition}, {"libraryId", s.library_id}};
    }
    auto path = dir / (prefs ? "settings.json" : "campaign.json");
    temp = path;
    temp += "." + std::to_string(getpid()) + ".tmp";
    std::ofstream f;
    f.exceptions(std::ios::failbit | std::ios::badbit);
    f.open(temp, std::ios::binary);
    opened = true;
    f << j.dump();
    f.close();
    std::filesystem::rename(temp, path);
    return true;
  } catch (const std::exception& ex) {
    if (opened) {
      std::error_code ignored;
      std::filesystem::remove(temp, ignored);
    }
    error = ex.what();
    return false;
  }
}
bool read_session(const std::filesystem::path& dir, Session& s, bool prefs, std::string& error) {
  try {
    auto path = dir / (prefs ? "settings.json" : "campaign.json");
    if (dir.empty() || !std::filesystem::exists(path))
      return true;
    std::ifstream f(path, std::ios::binary);
    J j = J::parse(f);
    if (prefs) {
      Settings settings{j.at("grid"), j.at("reduced"), j.at("sound"), integer(j.at("volume"))};
      settings.volume = std::clamp(settings.volume, 0, 100);
      auto language = j.value("language", "en");
      if (language != "en" && language != "ko") throw std::runtime_error("Unknown interface language");
      settings.language = language == "ko" ? Language::Korean : Language::English;
      s.settings = settings;
      return true;
    }
    Session next;
    next.settings = s.settings;
    next.library_id = j.at("libraryId");
    const auto active = j.at("puzzle").get<std::string>();
    for (const auto& [id, data] : j.at("books").get_ref<const J::object_t&>()) {
      auto p = puzzle_for(id);
      auto& book = next.books[id];
      book.cleared = data.value("cleared", false);
      book.last = integer(data.at("last"));
      const auto& slots = data.at("slots");
      if (!slots.is_array() || slots.size() != kSlots || book.last < 0 || book.last >= kSlots ||
          slots.at(book.last).is_null()) throw std::runtime_error("잘못된 작업본");
      for (int i = 0; i < kSlots; ++i) {
        const auto& entry = slots.at(i);
        if (entry.is_null()) continue;
        auto board = decode_workspace(entry, p);
        if (board.passed()) book.cleared = true;
        if (id == active && i == book.last) static_cast<Workspace&>(next) = std::move(board);
        else book.inactive[i] = std::move(board);
      }
    }
    if (!next.books.contains(active)) throw std::runtime_error("현재 작업본이 없습니다");
    next.next_definition = next_id(j.at("nextDefinition"));
    std::set<std::uint32_t> ids;
    for (const auto& v : j.at("library").get_ref<const J::array_t&>()) {
      Saved entry{v.at(0), v.at(1), decode(v.at(2)), integer<std::uint32_t>(v.at(3)),
                  integer<std::uint32_t>(v.at(4))};
      validate_circuit(entry.graph);
      if (!entry.id || !entry.revision || entry.id >= next.next_definition || !ids.insert(entry.id).second)
        throw std::runtime_error("잘못된 보관 회로 번호");
      next.library.push_back(std::move(entry));
    }
    s = std::move(next);
    return true;
  } catch (const std::exception& ex) {
    error = ex.what();
    return false;
  }
}
}  // namespace nnc
