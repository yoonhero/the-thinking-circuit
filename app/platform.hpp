#pragma once
#include "revision.hpp"
#include "gates.hpp"
#include <functional>
struct SDL_Window;
union SDL_Event;
namespace nnc {
inline constexpr int kHeaderHeight = 64;
inline constexpr float kHeaderCenter = kHeaderHeight / 2.f;

struct Control {
  Box box;
  std::string id, label;
  bool enabled = true;
  int number_key = 0;
  bool operator==(const Control&) const = default;
};
enum class Page { None, Settings, Display, Sound, Controls, Puzzles, Restart, Name, Rename, Revision, Delete, LeaveDefinition, Capture };
struct CircuitDraft {
  std::string name;
  Graph graph;
  std::optional<Graph> other_scope;
  bool all = true;
  bool fold_after = false;
  bool operator==(const CircuitDraft&) const = default;
};
struct PanelModel {
  Page page = Page::None;
  std::string name, error;
  std::optional<NodeId> invalid_field;  // Composer field tags: 0 for name, node ID for a pin.
  Settings settings;
  bool can_go_home = false;
  bool can_reuse = false;
  const Session* campaign = nullptr;
  const RevisionReview* revision = nullptr;
  CircuitDraft* draft = nullptr;  // Owned by Editor until the sheet is dismissed.
};
// Platform adapters own text composition, focus traversal and the system file chooser.
class Platform {
 public:
  using Action = std::function<void(std::string, std::string)>;
  static Platform* create(SDL_Window*, Action);
  virtual ~Platform() = default;
  // Native Cocoa views receive input directly. SDL overlays consume events before the board.
  virtual bool handle(const SDL_Event&, Draw&) { return false; }
  virtual void overlay(Draw&, int, int, const std::string& = {}) {}
  virtual void set_language(Language) {}
  virtual void panel(const PanelModel&) = 0;
  // 인라인 숫자 필드는 화면 숫자(Menlo 16 × 카메라 배율)와 같은 글꼴·배율로 그린다
  virtual void field(Box, const std::string&, float scale) = 0;
  // Position the existing search field; focus is requested only when editing begins.
  virtual void move_field(Box, float scale) = 0;
  virtual void search_field(Box, const std::string&, bool) {}
  virtual void edit_commands(bool, bool, bool, bool) {}
  virtual void end_search() {}
  virtual bool copy_selection(const Graph&, const std::string&) { return false; }
  virtual std::optional<CopiedSelection> paste_selection() { return {}; }
  virtual std::optional<Pt> composer_origin() const { return {}; }
  virtual void blur_field() = 0;
  virtual void dismiss() = 0;
  virtual void export_png(const std::string&) = 0;
  virtual void play(const std::string&, int volume) = 0;
  virtual void stop_sounds() {}
  virtual bool reduce_motion() = 0;
  virtual void accessibility(const std::vector<Control>&) = 0;
};
}  // namespace nnc
