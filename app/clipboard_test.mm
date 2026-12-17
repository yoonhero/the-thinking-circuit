// Private clipboard round trips and application-local SDL key events. Never use the player's clipboard.
#ifdef _WIN32
#include <SDL3/SDL_main.h>
#else
#import "platform_cocoa.hpp"
#import "edit_menu.hpp"
#endif
#include "editor.hpp"
#include "paths.hpp"
#include "test_directory.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
using namespace nnc;
namespace {
void expect(bool x, const char* why) {
  if (!x)
    throw std::runtime_error(why);
}
class ClipboardHost final : public Platform {
 public:
  int reads = 0, writes = 0;
  bool fail_write = false;
#ifdef _WIN32
  // Win32 has one clipboard per interactive session. Exercise the real serializer
  // here and reserve OpenClipboard for the isolated windows_window_test.
  std::string board;
  auto snapshot() const { return board; }
  void set_text() { board = "텍스트"; }
  bool copy_selection(const Graph& g, const std::string& origin) override {
    ++writes;
    if (fail_write) return false;
    board = encode_selection(g, origin);
    return true;
  }
  std::optional<CopiedSelection> paste_selection() override {
    ++reads;
    return decode_selection(board);
  }
#else
  NSPasteboard* const board = [NSPasteboard pasteboardWithUniqueName];
  ClipboardHost() { expect(board != nil, "No private pasteboard"); }
  ~ClipboardHost() override { [board releaseGlobally]; }
  auto snapshot() const { return board.changeCount; }
  void set_text() {
    [board clearContents];
    [board setString:@"텍스트" forType:NSPasteboardTypeString];
  }
  bool copy_selection(const Graph& g, const std::string& origin) override {
    ++writes;
    return !fail_write && write_selection(board, g, origin);
  }
  std::optional<CopiedSelection> paste_selection() override {
    ++reads;
    return read_selection(board);
  }
#endif
  void panel(const PanelModel&) override {}
  void field(Box, const std::string&, float) override {}
  void move_field(Box, float) override {}
  void blur_field() override {}
  void dismiss() override {}
  void export_png(const std::string&) override {}
  void play(const std::string&, int) override {}
  bool reduce_motion() override { return true; }
  void accessibility(const std::vector<Control>&) override {}
};
void deliver(Editor& a, SDL_Event e) {
  expect(SDL_PushEvent(&e), SDL_GetError());

  SDL_Event in{};
  int count;
  while ((count = SDL_PeepEvents(&in, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST)) > 0)
    expect(dispatch_input(a, in, SDL_KMOD_NONE), "Unexpected quit");
  expect(!count, SDL_GetError());
}
void key(Editor& a, SDL_Keycode code, SDL_Keymod mods = SDL_KMOD_NONE) {
  SDL_Event e{};
  e.type = SDL_EVENT_KEY_DOWN;
  e.key.down = true;
  e.key.key = code;
  e.key.mod = mods;
  deliver(a, e);
}
void cmd(Editor& a, SDL_Keycode k) {
#ifdef _WIN32
  key(a, k, SDL_KMOD_CTRL);
#else
  key(a, k, SDL_KMOD_GUI);
#endif
}
void right_click(Editor& a) {
  SDL_Event e{};
  e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  e.button.button = SDL_BUTTON_RIGHT;
  e.button.x = 750;
  e.button.y = 440;
  deliver(a, e);
}
void lost_focus(Editor& a) {
  SDL_Event e{};
  e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  deliver(a, e);
}
NodeId add(Graph& g, Kind kind, Pt pos, const char* name = "") {
  auto r = add_node(g, kind, pos.x, pos.y, name);
  g = std::move(r.graph);
  return r.id;
}
void wire(Graph& g, NodeId a, NodeId b, int port = 0) {
  auto result = connect(g, {a, Side::Out, 0}, {b, Side::In, port});
  expect(result.ok(), "Fixture wire");
  g = std::move(result.graph);
}
void screenshot(Editor& a, const std::filesystem::path& path) {
  if (path.empty())
    return;
  auto draw = std::unique_ptr<Draw>(Draw::offscreen(a.w, a.h, 2));
  auto bmp = utf8_path(path) + ".tmp.bmp";
  expect(draw->acquire(), "No offscreen target");
  a.render(*draw);
  draw->save_next(bmp);
  draw->present({});
  auto* loaded = SDL_LoadBMP(bmp.c_str());
  expect(loaded, "Snapshot not readable");
  bool saved = SDL_SavePNG(loaded, utf8_path(path).c_str());
  SDL_DestroySurface(loaded);
  std::filesystem::remove(native_path(bmp));
  expect(saved, "PNG write failed");
}
}  // namespace
int main(int argc, char** argv) {
#ifndef _WIN32
  @autoreleasepool
#endif
  {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--shot"))
      return 2;
    try {
      expect(SDL_Init(SDL_INIT_EVENTS) && TTF_Init(), "SDL/font initialization");
      ClipboardHost host;
      Editor a;
      a.platform = &host;
      a.workspace_writable = a.prefs_writable = false;
      a.s.start(neuron(), a.w, a.h - kHeaderHeight);
      a.s.settings.reduced = true;
      a.s.puzzle.max_edges = 60;
      a.s.puzzle.part_limit[Kind::AddConst] = 8;
      a.s.puzzle.part_limit[Kind::MulConst] = 8;
      Graph leaf;
      auto li = add(leaf, Kind::Input, {0, 80}, "x");
      auto lm = add(leaf, Kind::MulConst, {200, 80});
      leaf.nodes.back().constant = 1.23456789;
      auto lo = add(leaf, Kind::Output, {390, 80}, "y");
      wire(leaf, li, lm);
      wire(leaf, lm, lo);
      Graph inner;
      auto ii = add(inner, Kind::Input, {0, 80}, "signal");
      auto nested = add(inner, Kind::Circuit, {240, 80}, "내부");
      inner.nodes.back().circuit = std::make_shared<Graph>(leaf);
      auto io = add(inner, Kind::Output, {470, 80}, "result");
      wire(inner, ii, nested);
      wire(inner, nested, io);
      inner.nodes.front().label = "신호";
      inner.nodes.front().color = 3;
      inner.nodes.front().shape = 2;
      Graph original = a.graph();
      auto c = add(original, Kind::AddConst, {300, 270});
      original.nodes.back().constant = -12.5;
      auto chip = add(original, Kind::Circuit, {570, 270}, "묶음");
      original.nodes.back().circuit = std::make_shared<Graph>(inner);
      original.nodes.back().definition = 41;
      original.nodes.back().revision = 3;
      a.s.library.push_back({"묶음", "1-3", inner, 41, 3});
      a.s.next_definition = 42;
      auto x = io_node(original, "x"), y = io_node(original, "y");
      wire(original, x, c);
      wire(original, c, chip);
      original.edges.back().bends = {{400, 230, false}, {460, 230, true}};
      wire(original, chip, y);
      a.s.history = History(original);
      a.selection = {x, c, chip, y};
      a.node_id = c;
      a.directory = test_directory();
      a.workspace_writable = true;
      cmd(a, SDLK_C);
      Session reopened;
      std::string load_error;
      expect(read_session(a.directory, reopened, false, load_error) &&
                 !a.s.library_id.empty() && reopened.library_id == a.s.library_id,
             "Copy did not persist the library origin across a restart");
      a.workspace_writable = false;

      auto payload = host.paste_selection();
      expect(payload && !payload->source.empty() && payload->source == a.s.library_id, "Library origin missing");
      const Graph* saved = &payload->graph;
      expect(host.writes == 1 && saved && saved->nodes.size() == 2 && saved->edges.size() == 1,
             "Copy selection boundary");
      expect(saved->find(c)->constant == -12.5 && saved->find(chip)->circuit &&
                 saved->find(chip)->revision == 3 &&
                 saved->find(chip)->circuit->find(ii)->port_label() == "신호" &&
                 saved->find(chip)->circuit->find(ii)->shape == 2 &&
                 saved->find(chip)->circuit->find(nested)->circuit->find(lm)->constant == 1.23456789 &&
                 saved->edges.front().bends == original.edges[1].bends,
             "Copy lost nested content, paths or constants");
      expect(a.graph() == original && !a.s.history.can_undo(), "Copy mutated history");
      a.selection = {c, chip};
      auto selected = a.selection;
      for (auto code : {SDLK_D, SDLK_V}) {
        auto reads = host.reads;
        auto writes = host.writes;
        cmd(a, code);
        expect(a.paste && a.graph() == original && selected == a.selection && !a.s.history.can_undo(),
               "Preview moved original");
        auto box = a.preview_bounds(a.paste->at);
        expect(!box.overlaps(a.preview_bounds(a.paste->origin)) && box.y >= kHeaderHeight &&
                   box.y + box.h <= a.dock_box(true).y,
               "Initial paste hides the source despite room alongside it");
        expect(host.writes == writes && host.reads == reads + (code == SDLK_V),
               "Duplicate touched pasteboard");
        key(a, SDLK_ESCAPE);
        expect(!a.paste && a.graph() == original && !a.s.history.can_undo(), "Escape committed preview");
      }
      cmd(a, SDLK_D);
      right_click(a);
      expect(!a.paste && a.graph() == original, "Right click changed board");
      cmd(a, SDLK_V);
      lost_focus(a);
      expect(!a.paste && !a.s.history.can_undo(), "Focus loss changed history");
      cmd(a, SDLK_V);
      auto start = a.paste->at;
      key(a, SDLK_RIGHT, SDL_KMOD_SHIFT);
      key(a, SDLK_DOWN);
      key(a, SDLK_DOWN, SDL_KMOD_SHIFT);
      Pt delta{a.paste->at.x - a.paste->origin.x, a.paste->at.y - a.paste->origin.y};
      expect(a.paste->at.x == start.x + 10 && a.paste->at.y == start.y + 11, "Keyboard preview coordinates");
      const auto preview = argc == 3 ? native_path(argv[2]) : a.directory / "preview.png";
      screenshot(a, preview);
      // This neuron produces a long fractional output at the right edge of the workspace.
      using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
      Surface raw(SDL_LoadPNG(utf8_path(preview).c_str()), SDL_DestroySurface);
      expect(bool(raw), "Cannot read the rendered output terminal");
      Surface rgba(SDL_ConvertSurface(raw.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
      expect(bool(rgba), "Cannot inspect the output pixels");
      auto at=a.screen(anchor(*a.graph().find(y)));
      int inside=0, outside=0;
      for(int py=int(2*at.y)-20;py<=int(2*at.y)+20;++py) {
        const auto* row=static_cast<const Uint8*>(rgba->pixels)+py*rgba->pitch;
        for(int px=int(2*at.x)-170;px<std::min(int(2*at.x)+170,rgba->w);++px) {
          auto* pixel=row+px*4;
          if(pixel[0]>145 && pixel[1]<125 && pixel[2]<115) {
            float dx=std::abs(px/2.f-at.x)/a.s.camera.z;
            if(dx<24) ++inside;
            if(dx>30) ++outside;
          }
        }
      }
      expect(inside>20 && !outside,"Fractional output crossed its brackets");
      {
        ClipboardHost isolated;
        Editor failed;
        failed.s = a.s;
        failed.s.history = History(original);
        failed.platform = &isolated;
        failed.workspace_writable = true;
        failed.directory = a.directory / "campaign.json" / "invalid";
        failed.selection = {c};
        failed.node_id = c;
        cmd(failed, SDLK_X);
        expect(!failed.graph().find(c) && failed.notice.starts_with("Can't save"),
               "Cut hid its autosave error");
        cmd(failed, SDLK_Z);
        expect(failed.graph() == original, "Cut after failed autosave was not reversible");
      }
      std::filesystem::remove_all(a.directory);
      a.directory.clear();
      key(a, SDLK_RETURN);
      expect(!a.paste && a.selection.size() == 2 && a.graph().nodes.size() == original.nodes.size() + 2 &&
                 a.graph().edges.size() == 4 && a.s.history.can_undo(),
             "Paste atomic commit");
      auto nc = original.next_node, ng = nc + 1;
      expect(a.selection == std::set<NodeId>{nc, ng} && a.piece_motion.size() == 2 &&
                 a.piece_motion.at(nc).phase == PieceMotion::Land &&
                 a.piece_motion.at(ng).phase == PieceMotion::Land &&
                 a.piece_motion.at(nc).start == a.piece_motion.at(ng).start &&
                 a.graph().find(nc)->x == original.find(c)->x + delta.x &&
                 a.graph().find(ng)->y == original.find(chip)->y + delta.y &&
                 a.graph().find(ng)->definition == 41,
             "Fresh IDs or translation");
      const auto& newedge = a.graph().edges.back();
      expect(newedge.id == original.next_edge && newedge.from.node == nc && newedge.to.node == ng &&
                 newedge.bends.size() == 2 && newedge.bends[0].x == 400 + delta.x &&
                 newedge.bends[1].y == 230 + delta.y && newedge.bends[1].axis &&
                 a.graph().edges[1].bends == original.edges[1].bends,
             "Bend/edge remapping");
      cmd(a, SDLK_Z);
      expect(a.graph() == original && !a.s.history.can_undo() && a.s.history.can_redo(), "Paste undo count");
      a.selection = {c, chip};
      a.node_id = c;
      a.s.puzzle.part_limit[Kind::MulConst] = 0;
      cmd(a, SDLK_V);
      key(a, SDLK_RETURN);
      expect(a.paste && a.notice.find("2 over limit") != std::string::npos && a.graph() == original &&
                 a.s.history.can_redo() && a.selection == std::set<NodeId>{c, chip},
             "Zero-stock nested family partially committed");
      key(a, SDLK_ESCAPE);
      a.s.puzzle.part_limit[Kind::MulConst] = 8;
      a.s.puzzle.max_edges = wire_cost(original) + wire_cost(*saved) - 1;
      cmd(a, SDLK_D);
      key(a, SDLK_RETURN);
      expect(a.paste && a.notice == "Wires · 1 over limit" && a.graph() == original && !a.s.history.can_undo(),
             "Wire overage partially committed");
      key(a, SDLK_ESCAPE);
      a.s.puzzle.max_edges = 60;
      const auto pasteboardVersion = host.snapshot();
      host.fail_write = true;
      for (auto code : {SDLK_C, SDLK_X}) {
        cmd(a, code);
        expect(host.snapshot() == pasteboardVersion && a.graph() == original &&
                   a.selection == std::set<NodeId>{c, chip} && !a.s.history.can_undo(),
               "Failed write cut or cleared source");
      }
      host.fail_write = false;
      // Menu and SDL shortcuts respect AppKit text fields, modal pages, crop, and library search.
      auto writes = host.writes, reads = host.reads;
      auto excluded = [&]() {
        for (auto k : {SDLK_C, SDLK_X, SDLK_V, SDLK_D})
          cmd(a, k);
        a.action("edit-command", "cut");
      };
      a.editing = c;
      excluded();
      a.editing = 0;
      a.page = Page::Settings;
      excluded();
      a.page = Page::None;
      a.searching = true;
      excluded();
      a.searching = false;
      a.action("capture");
      excluded();
      key(a, SDLK_ESCAPE);
      expect(host.writes == writes && host.reads == reads && !a.paste && a.graph() == original,
             "Edit command stole text/control input");
      a.selection = {c, chip};
      a.node_id = c;
      a.action("edit-command", "cut");
      expect(a.graph().nodes.size() == 2 && a.graph().edges.empty(),
             "Menu cut did not remove incident edges");
      cmd(a, SDLK_Z);
      expect(a.graph() == original && !a.s.history.can_undo(), "Cut undo count");
      a.selection = {c, chip};
      a.node_id = c;
      cmd(a, SDLK_X);
      expect(a.graph().nodes.size() == 2 && a.graph().edges.empty(), "Shortcut cut");
      cmd(a, SDLK_V);
      key(a, SDLK_RETURN);
      expect(a.graph().nodes.size() == 4 && a.graph().edges.size() == 1,
             "Paste after cut created external wires");
      cmd(a, SDLK_Z);
      expect(a.graph().nodes.size() == 2 && a.graph().edges.empty(), "Undo paste after cut");
      cmd(a, SDLK_Z);
      expect(a.graph() == original && !a.s.history.can_undo(), "Undo cut after paste");
      ++a.s.library.front().revision;
      cmd(a, SDLK_V);
      expect(a.paste && a.paste->fragment.find(chip)->definition == 41 &&
             a.paste->fragment.find(chip)->revision == 3, "Linked older snapshot lost its update path");
      key(a, SDLK_ESCAPE);
      auto local_source = a.s.library_id;
      a.s.library_id = "independent-library";
      --a.s.library.front().revision;
      cmd(a, SDLK_V);
      expect(a.paste && !a.paste->fragment.find(chip)->definition &&
             a.paste->fragment.find(chip)->circuit, "Foreign library with same numeric ID silently linked");
      key(a, SDLK_ESCAPE);
      a.s.library_id = local_source;
      a.s.library.clear();
      cmd(a, SDLK_V);
      expect(
          a.paste && a.paste->fragment.find(chip)->definition == 0 &&
              a.paste->fragment.find(chip)->revision == 0 &&
              a.paste->fragment.find(chip)->circuit->find(nested)->circuit->find(lm)->constant == 1.23456789,
          "Unknown library binding lost semantic snapshot");
      key(a, SDLK_ESCAPE);
      host.set_text();
      cmd(a, SDLK_V);
      expect(!a.paste && a.graph() == original && !a.s.history.can_undo(), "Text paste changed circuit");
      expect(!SDL_WasInit(SDL_INIT_VIDEO), "Clipboard test initialized video");
#ifndef _WIN32
      auto menu = [NSMenu new];
      __block int invocations = 0;
      auto native = [[NNCEditMenu alloc] initWithWindow:nil
                                                menuBar:menu
                                                 invoke:^(NSString*) {
                                                   ++invocations;
                                                 }];
      native.idle = NO;
      native.selected = YES;
      expect(menu.itemArray.count == 1, "Native Edit menu missing");
      for (NSMenuItem* item in menu.itemArray[0].submenu.itemArray)
        if (!item.separatorItem)
          expect(![native validateMenuItem:item], "Inactive workbench menu intercepted text command");
      [native uninstall];
      expect(!menu.itemArray.count && invocations == 0, "Menu did not release ownership");
      expect(!NSRunningApplication.currentApplication.active, "Clipboard test took focus");
      for (NSWindow* w in NSApp.windows)
        expect(!w.visible && !w.keyWindow, "Clipboard test opened window");
#endif
      TTF_Quit();
      SDL_Quit();
      puts("clipboard_test: private pasteboard, copy/cut/paste/duplicate, nested metadata, budgets, undo, "
           "cancellation and text ownership passed");
      return 0;
    } catch (const std::exception& e) {
      fprintf(stderr, "%s\n", e.what());
      return 1;
    }
  }
}
