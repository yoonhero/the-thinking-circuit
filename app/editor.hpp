#pragma once
#include "platform.hpp"
#include "playback.hpp"
#include "library.hpp"
#include "motion.hpp"
#include "cable_motion.hpp"
#include <span>
#include <SDL3/SDL.h>
#include <memory>
#include <set>
#include <utility>
namespace nnc {
const char* verdict_label(const Verdict&, Language);
enum class Gesture { None, Place, Move, Constant, Pan, Bend, WireShape, Reconnect, Draft, Marquee };
struct Draft {
  explicit Draft(PortRef pin) : fixed(pin) {}
  explicit Draft(const Edge& e) : fixed(e.from), replace(e.id), bends(e.bends), socket(e.to), axis(e.axis) {}
  PortRef fixed;
  EdgeId replace = 0;
  std::vector<Bend> bends;  // Click order, so Backspace always removes the last point.
  PortRef socket;  // An existing cable can move to another square or choose a different source.
  bool axis = false;
  bool keep_socket = false;
  std::optional<PortRef> suggested_source;
  PortRef grip() const { return keep_socket ? socket : fixed; }
  Side seeking() const { return grip().side == Side::In ? Side::Out : Side::In; }
  bool new_source(PortRef tip) const { return replace && tip.side == Side::Out; }
  std::pair<PortRef, PortRef> pins(PortRef tip) const {
    if (new_source(tip)) return {tip, socket};
    return fixed.side == Side::In ? std::pair{tip, fixed} : std::pair{fixed, tip};
  }
  Edge connection(PortRef tip, bool shift) const;
};
// One input case, evaluated locally for this frame. No verdict or history.
struct WirePreview {
  WirePreview(Graph g, const Inputs& inputs) : graph(std::move(g)), values(evaluate(graph, inputs)) {}
  Graph graph;
  Trace values;
};
// A cue references the board being drawn. When changing a wire, start at its
// existing input instead of pulling another wire from the same output.
struct TutorialCue {
  std::string action;
  const Node* from = nullptr;
  const Node* to = nullptr;
  int input = 0, output = 0;
  std::string control{};
  Pt drop{};
  const Edge* change = nullptr;
  bool reuses_relu() const {
    return from && from->kind == Kind::Relu && to && to->kind == Kind::Sub && input == 1;
  }
  std::optional<PortRef> other_end(PortRef pin) const {
    if (!from || !to || change) return {};
    const PortRef a{from->id, Side::Out, output}, b{to->id, Side::In, input};
    if (pin == a) return b;
    if (pin == b) return a;
    return {};
  }
};
// Index of the input that supplies the minuend in a recognised maximum circuit.
int sorter_start(const Graph&);
struct Intro {
  enum View { Lobby, Map, Example, Xor, Review };
  View view;
  Uint64 started;
  int sample = 0;
  bool revealing = false;
  int arrived = 0;
  bool first_visit = false;
  bool from_board = false;
  std::string suggested;
  int save_slot = -1;
  bool resume = false;
  std::set<std::string> opening;
  std::string lock;
  float lock_since = 0;
  // Keep only the fading page's drawing data. The new page owns all input.
  std::vector<Control> departing;
  View previous_view = Lobby;
  std::string previous_hot;
  float previous_ms = 0;
  float swap_ms = 0;
  int sort_start = -1;
  bool carries_minus() const { return first_visit && sort_start >= 0 && arrived == 2; }
  float turn_ms() const { return sort_start < 0 ? 370.f : 520.f; }
  bool take_visible_input(int current, Uint64 now);
  void change_input(const Puzzle&, int direction, Uint64 now, bool reduced);
  bool skip_logo();
  // Keep some ink on the paper while crossing between the board and its menus.
  static float menu_fade(float ms) { return smooth(ms / 170); }
  static float menu_reveal(float ms) { return menu_fade(ms - 54); }
  float handoff_delay() const { return std::max(0.f, swap_ms - previous_ms - 110); }
  float input_travel_ms() const {
    if (view == Xor) return 460.f;
    return (sort_start >= 0 ? 520.f : 300.f) + handoff_delay();
  }
};
struct Editor {
  std::optional<Intro> intro;
  bool has_session = true;
  Uint64 guide_started = 0;
  std::optional<Intro> board_entry;
  Uint64 board_frame = 0;
  void open_intro(Intro::View, bool first_visit = false);
  bool can_go_home() const;
  void go_home();
  float intro_scale() const;
  void intro_button(Pt, float, float, std::string id, std::string label, bool enabled = true);
  bool intro_hot(const Control& c) const;
  bool pointing_at_control() const;
  bool lifting_input() const;
  void prepare_stage_map();
  void stage_controls();
  void stage_key(SDL_Keycode);
  void draw_stage_map(Draw&, Intro&, float ms, float opacity, const std::vector<Control>&);
  void pick_stage(const std::string& id);
  void hold_intro(Uint64 now);
  void enter_board();
  void intro_controls();
  void intro_action(std::string);
  void intro_key(SDL_Keycode, SDL_Keymod);
  void draw_intro(Draw&, Uint64, float enter);
  void draw_lesson(Draw&, Intro&, float ms, const std::vector<Control>&);
  void finish_board_entry();
  void draw_board_entry(Draw&, Uint64);
  void board_controls(Uint64);
  void draw_workbench(Draw&, Uint64);
  void draw_backdrop(Draw&, Uint64);
  Session s;
  std::optional<Playback> playback;
  std::optional<ExecutionTrace> cascade;
  // Only the ink on the board lags behind a case change. Inspection,
  // replay and saving always use the newly selected input.
  struct InputExchange {
    static constexpr float travel = 520;
    Trace before;
    float lead = travel;
    float remaining = travel;
  };
  std::optional<InputExchange> exchange;
  bool awaiting_signal(NodeId id) const {
    return exchange && cascade && cascade->layer.at(id) > sounded_layer;
  }
  const Trace& printed_values(const Trace& live, NodeId id) const {
    return awaiting_signal(id) ? exchange->before : live;
  }
  int sounded_layer = -1;
  Uint64 pass_hit_ns = 0;  // First frame that actually delivered the last layer and its sound.
  float layer_ms = 0;  // Hold the inspection tempo until the last signal arrives.
  Uint64 pick_at = 0, rejected_at = 0;
  float drag_tilt = 0, drag_speed = 0;
  Uint64 drag_at = 0;
  static constexpr float drag_settle_ms = 95;
  EdgeId plugged = 0;  // Last edit for the tutorial, even after its pulse has ended.
  struct Contact { Uint64 time; Side side = Side::In; };
  std::map<EdgeId, Contact> connections;
  Pt rejected{};
  std::optional<PortRef> snap_target;
  Uint64 snap_at = 0;
  struct RemovedPiece {
    Node node;
    PieceMotion motion;
    bool active;
  };
  std::map<NodeId, RemovedPiece> removed;
  void animate_node_changes(const Graph& before, const Graph& after, Uint64 now);
  void clear_board_motion();
  void playback_controls();
  void playback_action(std::string);
  bool playback_key(SDL_Keycode, SDL_Keymod);
  void playback_hit(Pt);
  std::string probe_formula(const Node&) const;
  void draw_probe(Draw&);
  Box node_bounds(const Node&) const;  // Screen space, including pins and terminal captions.
  Box detail_box(const Node&, float center_x, float width, float height) const;
  void draw_transport(Draw&, const Control&, bool over);
  void verdict_sound();
  void draw_celebration(Draw&, float finish) const;
  void draw_case_total(Draw&, Pt center) const;
  void layer_sound(const ExecutionTrace&, int);
  void scrub(float);
  void close_playback();
  void pick();
  PiecePose pickup_pose(Uint64 now) const;
  void release_moving(bool moved);

  SDL_Window* win = nullptr;
  Platform* platform = nullptr;
  std::filesystem::path directory;
  int w = 1440, h = 900;
  Pt mouse{}, start{}, original{};
  Pt grab_world{};  // Board point under the initial press, independent of subsequent camera movement.
  Camera prior_camera;
  Box constant_field;  // World bounds of the open AppKit editor.
  bool invalid_constant = false;
  NodeId board_node = 0;  // Keyboard cursor. Slot -1 is the body; inputs precede outputs.
  int board_slot = -1;
  std::optional<Pt> key_drop;
  std::optional<Node> armed;
  std::optional<Box> pickup_slot;  // Pointer-selected tray slot, independent of the current tab stop.
  bool picked_from_shelf = false;
  struct PickupImage {
    Pt center;
    float scale, expansion;
    PiecePose pose;
  };
  struct TrayReturn {
    Node piece;
    PickupImage from;
    Uint64 start;
    float duration;
    bool shelf;
    std::optional<PickupImage> destination;
    float progress(Uint64 now) const {
      return motion_ease(elapsed_ms(now, start) / duration, {.25f, 0}, {.24f, 1});
    }
  };
  std::optional<PickupImage> displayed_pickup, pickup_start;
  std::optional<TrayReturn> returning;
  void put_back();
  void draw_return(Draw&, Uint64 now);
  std::optional<Draft> draft;
  // Only cables in a pointer gesture or still relaxing have presentation state.
  struct MovingCable { CableMotion motion; Route visible; };
  std::map<EdgeId, MovingCable> moving_cables;
  std::optional<CableMotion> moving_draft;
  Uint64 cable_frame_ns = 0;
  void prime_cable_motion();
  void clear_cable_motion();
  void attach_draft_motion(EdgeId);
  void update_cable_motion(Uint64 now_ns);
  Route displayed_cable(const Graph&, const Edge&) const;
  Route draft_cable(Pt from, Pt end, bool loose);

  NodeId node_id = 0, editing = 0;
  std::set<NodeId> selection;   // 다중 선택. 비어 있지 않으면 node_id도 포함
  std::optional<Box> marquee;   // Shift+빈 곳 드래그 사각 선택 (world 좌표)
  EdgeId edge_id = 0;
  int bend = -1;
  Gesture gesture = Gesture::None;
  PortRef pressed_socket;  // From mouse-down to the first pull or click release.
  bool holding_socket() const { return gesture == Gesture::Reconnect && !draft; }
  bool keyboard_focus = false, moved = false, shift = false, placed_on_down = false;
  bool mouse_after_focus = false;  // Moving the pointer can change the hint without moving the Tab stop.
  std::optional<Graph> preview;
  std::string error, notice, focus, modal_origin, hover;
  std::string pressed_control;  // Button that activates on release.
  std::optional<DefinitionEdit> definition_edit;
  std::string library_query;
  bool searching = false;
  std::span<const Kind> tray_kinds() const;
  std::span<const size_t> library_matches() const;
  std::optional<size_t> saved_sorter(bool current_board = false) const;
  mutable std::vector<size_t> filtered_library;
  mutable std::vector<size_t> certified_sorters;
  mutable std::string filtered_query;
  mutable size_t filtered_count = SIZE_MAX;
  Box library_search_box() const;
  Box library_card(size_t position) const;
  void scroll_library(int direction);
  void draw_library_cards(Draw&, Uint64 now_ns);
  static constexpr float tray_gate_scale = 61.f / (135 * kPrimitiveScale);
  void draw_tray_piece(Draw&, const Control&, const Node&, int limit, int used, int requested, bool hot,
                       float step);
  Box draw_pickup(Draw&, Pt cursor, Pt target, PiecePose);
  void dim_tray(Draw&, Box bounds, float amount) const;
  Box stock_tip(Box piece, float width) const;
  std::map<Kind, int> held_parts() const;
  void enter_definition(size_t index);
  void restore_puzzle(Session restored);
  void edit_definition_ports();
  void end_search();
  struct PastePreview { Graph fragment; Pt origin, at; };
  std::optional<PastePreview> paste;
  bool clipboard_key(SDL_Keycode, SDL_Keymod);
  std::string paste_shortfall() const;
  void commit_paste();
  void draw_paste(Draw&) const;
  DockMotion dock_motion;
  std::map<Kind, float> tray_lift;
  Uint64 tray_frame = 0;
  Box history_box() const;
  Box inspection_box() const;
  Box tray_box() const;
  bool over_tray_or_margin(Pt) const;
  Box dock_box(bool settled = false) const;
  Uint64 saved_at = 0;
  std::uint32_t saved_definition = 0;
  Pt saved_origin{};
  std::optional<PickupImage> displayed_sorter;  // Last visible copy, including a save still in flight.
  std::map<Kind, std::vector<Uint64>> stock_times;  // Most recently consumed tick first.
  std::map<Kind, int> tray_usage(const Graph&) const;
  size_t library_index = 0, library_first = 0;
  Page page = Page::None, backdrop_page = Page::None;
  Uint64 backdrop_started = 0;
  float backdrop_from = 0;
  float backdrop_opacity(Uint64 now) const;
  bool workspace_writable = true, prefs_writable = true;
  bool show_capture = false, export_busy = false, can_restore = false;
  std::optional<Box> crop;      // 캡처 범위 (화면 좌표). 설정되면 캡처 모드
  bool crop_save = false;       // 다음 프레임에 범위를 PNG로 저장(조작 UI 제외)
  std::optional<Box> crop_drag_origin;
  std::optional<Pt> crop_menu;
  int crop_handle = -1;         // 리사이즈 중인 모서리 (-1 없음, 0~3)
  bool crop_grid = true, crop_labels = true, crop_values = true;  // 범위 우클릭 표시 옵션
  std::optional<CircuitDraft> composer;
  std::optional<RevisionReview> revision_review;
  std::filesystem::path capture_file, thumbnail_file;
  Uint64 thumbnail_until = 0, thumbnail_version = 0;
  float notice_width = 0;
  Uint64 ignore_before = 0, field_closed_at = 0, notice_end = 0, hover_start = 0;
  std::optional<Uint64> last_check;
  Uint64 inspection_count = 0;
  std::map<NodeId, PieceMotion> piece_motion;
  bool dock_restore = false;     // 집기 전 독이 펼쳐져 있어 취소 시 재확장할지
  std::vector<Control> controls;
  const Graph& graph() const { return preview ? *preview : s.history.now(); }
  Pt world(Pt p) const {
    return {float((p.x - s.camera.x) / s.camera.z), float((p.y - kHeaderHeight - s.camera.y) / s.camera.z)};
  }
  Pt screen(Pt p) const {
    return {float(s.camera.x + p.x * s.camera.z), float(kHeaderHeight + s.camera.y + p.y * s.camera.z)};
  }
  bool current_result() const {
    return s.checked && !(editing && invalid_constant) && same_circuit(graph(), *s.checked);
  }
  // A held edit has no verdict. Esc can reveal the original check without rerunning it.
  bool showing_result() const {
    return !draft && !armed && !paste && !editing && current_result() && s.verdict;
  }
  bool on_board(Pt) const;
  bool placement_area(Pt) const;
  Pt placement_point(Pt screen_pt) const;
  Box preview_bounds(Pt world_center) const;
  Pt fit_preview(Pt at) const;
  void position_paste();
  bool showing_hint = false;
  void switch_workspace(std::string id, int slot, OpenMode mode = OpenMode::Resume);
  void tutorial_controls();
  TutorialCue tutorial_cue(const Trace&) const;
  std::optional<Box> tutorial_drop(Pt suggested) const;
  std::string gate_formula(const Node&, const Trace&, const WirePreview*, std::optional<double> goal) const;
  Box check_tag() const;
  void draw_check_tag(Draw&, const std::string&, bool next) const;
  bool tutorial_check_at(Pt) const;
  int comparison_case() const;
  std::string input_label(int sample) const;
  bool draw_tutorial(Draw&, const Trace&, const WirePreview*, Box keyboard_hint, std::span<const Segment> wires,
                     Uint64 now, float flow_ms);
  std::string open_profile();
  bool save(bool prefs = false);
  void say(std::string, bool undo = false);
  void sound(const std::string&);
  void reset_selection();
  void cancel();
  Box circuit_bounds(const Graph&) const;
  void fit_restored_terminals();
  void fit(bool persist = true);
  void zoom(Pt, double);
  void apply(Graph, bool clear_fold = true);
  void inspect();
  void begin_signal(int previous);
  void clear_signal();
  void show_input_flow(int previous = -1);
  void sync_case_focus();
  void focus_after_pass();
  void sample(int, bool trace_change = false);
  void undo(bool redo = false);
  void remove();
  void arm(int index, bool saved);
  std::string place_shortfall() const;
  void place(Pt);
  void open_composer(bool all);
  void menu(Page, const std::string& error = {}, std::optional<NodeId> invalid_field = {});
  void action(const std::string&, const std::string& value = {});
  void down(Pt, int clicks = 1, SDL_Keymod mod = SDL_KMOD_NONE);
  void move(Pt, Uint64 at = SDL_GetTicksNS());
  void up(Pt, Uint64 at = SDL_GetTicksNS());
  void key(SDL_Keycode, SDL_Keymod);
  void edit_constant(const Node&);
  Box reveal_constant();
  void tab_focus(int direction);
  void tab_constant(NodeId from, int direction);
  void focus_board();
  bool board_key(SDL_Keycode, SDL_Keymod);
  std::optional<PortRef> board_pin() const;
  std::optional<PortRef> wire_handle(Pt world_pt) const;
  std::optional<PortRef> snap_port(Pt world_pt) const;
  void start_wire(PortRef);
  void drop_wire(Pt world_pt, bool dragged);
  const Edge* swap_partner(PortRef to) const;
  const char* wire_rejection(PortRef tip) const;  // Active draft; nullptr if it can be dropped here.
  Graph connected_graph(PortRef tip) const;       // Same validated edit for preview and release.
  std::optional<Pt> board_point() const;
  Pt drop_point() const;
  Pt keyboard_drop(Pt preferred) const;
  Box draw_board_focus(Draw&, const Trace&) const;
  void wheel(Pt, float, float, SDL_Keymod);
  bool finish_wire(PortRef);
  void setup_controls(Uint64 now_ns = SDL_GetTicksNS());
  void render(Draw&, Uint64 now_ns = SDL_GetTicksNS());
};
void setup_preset(Editor&, const std::string&);
bool dispatch_input(Editor&, const SDL_Event&, SDL_Keymod);
}  // namespace nnc
