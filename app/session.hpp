#pragma once
#include "batch.hpp"
#include "music.hpp"
#include <array>
#include <filesystem>

namespace nnc {
struct Camera {
  double x = 0, y = 0, z = 1;
};
struct Saved {
  std::string name, puzzle;
  Graph graph;
  std::uint32_t id = 0;        // 안정 정의 id (배치본이 참조)
  std::uint32_t revision = 1;  // 정의 수정마다 증가
  bool is_sorter() const;
  bool operator==(const Saved&) const = default;
};
struct Settings {
  bool grid = true, reduced = false;
  bool sound = true, music = true;
  int volume = 70, music_volume = 30;
  int music_track = 0;
  Language language = Language::English;
};
struct Workspace {
  Puzzle puzzle = sort2();
  History history{Graph{}};
  std::optional<Graph> checked;
  std::optional<Verdict> verdict;
  int sample = 0;
  std::optional<int> first_example;  // Set until this slot's first visit reaches the board.
  Camera camera;
  std::uint32_t tray_sorter_id = 0;
  std::string folded;
  bool drawer = false;
  bool guide = true;
  bool current() const { return checked && same_circuit(history.now(), *checked); }
  bool passed() const { return verdict && verdict->pass && current(); }
};
inline constexpr int kSlots = 3;
enum class OpenMode { Resume, Duplicate, Restart, Extend };
struct Session : Workspace {
  Settings settings;
  BatchJudge evaluator;  // Transient. Never stored in a workspace or save file.
  const char* text(const char* english, const char* korean) const {
    return localized(settings.language, english, korean);
  }
  std::vector<Saved> library;
  std::string library_id;
  std::uint32_t next_definition = 1;
  // The active workspace lives here, never in a second copy of its slot.
  struct Book {
    int last = 0;
    bool cleared = false;  // Editing a solution or starting another slot never takes away a stage.
    std::array<std::optional<Workspace>, kSlots> inactive;
  };
  std::map<std::string, Book> books;
  int last_slot(const std::string& id) const;
  const Workspace* workspace(const std::string& id, int slot) const;
  int completed_slot(const std::string& id) const;
  const Workspace* completed(const std::string& id) const;
  void inspect();
  bool cleared(const std::string& id) const;
  std::string lock_reason(const Puzzle&, bool has_sorter) const;
  bool tutorial_complete() const;
  int unused_tutorial_slot() const;
  int next_slot() const;
  int empty_slot(const std::string& id) const;
  void start(Puzzle p, double width, double height);
  bool open(std::string id, int slot, OpenMode mode, double width, double height,
            std::uint32_t sorter = 0);
};
struct CopiedSelection {
  std::string source;
  Graph graph;
};
std::string encode_selection(const Graph&, const std::string& source);
std::optional<CopiedSelection> decode_selection(const std::string&);
bool write_session(const std::filesystem::path&, const Session&, bool preferences, std::string& error);
bool read_session(const std::filesystem::path&, Session&, bool preferences, std::string& error);
}  // namespace nnc
