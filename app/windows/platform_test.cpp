// Exercise the game platform itself through local SDL events. No system input, clipboard or visible window.
#include <SDL3/SDL_main.h>
#include "editor.hpp"
#include "display.hpp"
#include "paths.hpp"
#include "test_directory.hpp"
#include "unicode.hpp"
#include <SDL3_ttf/SDL_ttf.h>
#include <algorithm>
#include <iostream>

using namespace nnc;
namespace {
void require(bool ok, const char* reason) {
  if (!ok) throw std::runtime_error(reason);
}
void run(const std::filesystem::path& root, const std::string& shots) {
  require(normalized("가") == "가" && normalized("AbC", true) == "abc", "Unicode normalization");
  require(boundaries("A가👩‍💻").size() == 4 && trimmed_name("　가  ") == "가",
          "grapheme/space handling");
  SDL_Event pointer{};
  pointer.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  pointer.button.x = 180;
  pointer.button.y = 90;
  logical_input(pointer, 1.5f);
  require(pointer.button.x == 120 && pointer.button.y == 60, "150% hit testing");
  Editor e;
  e.w = 1200;
  e.h = 760;
  e.directory = root / u8"한글 사용자" / u8"저장 폴더";
  require(native_path(utf8_path(e.directory)) == e.directory, "UTF-8 path conversion");
  e.s.start(sort2(), e.w, e.h - kHeaderHeight);
  e.s.settings.reduced = true;
  std::unique_ptr<Platform> host(
      Platform::create(nullptr, [&](auto key, auto text) { e.action(key, text); }));
  e.platform = host.get();
  std::unique_ptr<Draw> d(Draw::offscreen(e.w, e.h, 1));
  auto frame = [&](std::string name = "") {
    require(d->acquire(), "offscreen acquire");
    e.render(*d);
    host->overlay(*d, e.w, e.h);
    if (!shots.empty() && !name.empty()) d->save_next(shots + "/" + name + ".bmp");
    d->present({});
  };
  auto click = [&](float x, float y) {
    SDL_Event ev{};
    ev.button.button = SDL_BUTTON_LEFT;
    ev.button.x = x;
    ev.button.y = y;
    for (auto type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
      ev.type = type;
      require(host->handle(ev, *d), "panel click fell through to board");
    }
  };
  auto key = [&](SDL_Keycode k, SDL_Keymod mod = SDL_KMOD_NONE) {
    SDL_Event ev{};
    ev.type = SDL_EVENT_KEY_DOWN;
    ev.key.key = k;
    ev.key.mod = mod;
    require(host->handle(ev, *d), "field key fell through");
  };
  auto input = [&](const char* value) {
    SDL_Event ev{};
    ev.type = SDL_EVENT_TEXT_INPUT;
    ev.text.text = value;
    require(host->handle(ev, *d), "text event fell through");
  };
  SDL_Event redo{};
  redo.type = SDL_EVENT_KEY_DOWN;
  redo.key.key = SDLK_Y;
  redo.key.mod = SDL_KMOD_CTRL;
  logical_input(redo, 1);
  require(redo.key.key == SDLK_Z && (redo.key.mod & SDL_KMOD_SHIFT), "Ctrl+Y redo");

  e.menu(Page::Settings);
  frame("settings");
  click(600, 457);
  require(e.s.settings.language == Language::Korean, "language switch");
  frame("settings-ko");
  click(600, 267);
  require(e.page == Page::Display, "display navigation");
  frame();
  click(600, 267);
  require(!e.s.settings.grid, "grid toggle");
  key(SDLK_ESCAPE);
  frame();
  key(SDLK_ESCAPE);
  require(e.page == Page::None, "menu did not close");
  e.menu(Page::Puzzles);
  frame("drafts");
  key(SDLK_ESCAPE);
  auto add = add_node(e.graph(), Kind::Sub, 440, 220);
  e.apply(add.graph);
  e.selection = {add.id};
  e.node_id = add.id;
  e.key(SDLK_G, SDL_KMOD_CTRL);
  require(e.page == Page::Name && e.composer, "Ctrl+G");
  frame("composer");
  SDL_Event ev{};
  ev.type = SDL_EVENT_TEXT_EDITING;
  ev.edit.text = "ㅎ";
  auto original = e.composer->name;
  require(host->handle(ev, *d) && e.composer->name == original, "IME preedit mutated the draft");
  key(SDLK_RETURN);
  require(e.page == Page::Name, "IME confirmation saved prematurely");
  click(915, 609);  // Save while the last syllable is still being composed.
  require(e.page == Page::Name && e.composer && e.composer->name == original && e.s.library.empty(),
          "Save discarded the active IME composition");
  const auto before = e.composer->graph;
  click(380, 266);  // Change the first input's shape.
  require(e.composer->graph == before, "pin picker interrupted composition");
  input("가나");
  key(SDLK_BACKSPACE);
  key(SDLK_Z, SDL_KMOD_CTRL);
  input("다");
  require(e.composer->name == "가나다", "undoing Backspace selected the restored character");
  key(SDLK_HOME);
  key(SDLK_DELETE);
  key(SDLK_Z, SDL_KMOD_CTRL);
  input("한");
  require(e.composer->name == "한가나다", "undoing Delete moved the caret");
  key(SDLK_A, SDL_KMOD_CTRL);
  input("  가ABC👩‍💻");
  key(SDLK_BACKSPACE);
  frame("name");
  click(489, 245);
  input("Q");
  require(e.composer->name == "Q  가ABC", "click did not position the caret at the beginning");
  key(SDLK_Z, SDL_KMOD_CTRL);
  require(e.composer->name == "  가ABC", "text undo");
  key(SDLK_Y, SDL_KMOD_CTRL);
  require(e.composer->name == "Q  가ABC", "text redo");
  key(SDLK_Z, SDL_KMOD_CTRL);
  key(SDLK_TAB);
  input("첫 입력");
  key(SDLK_RETURN);
  require(e.page == Page::None && e.s.library.size() == 1 && e.s.library[0].name == "가ABC", "composer save");
  auto& definition = e.s.library.front().graph;
  require(std::any_of(
              definition.nodes.begin(), definition.nodes.end(),
              [](const auto& node) { return node.kind == Kind::Input && node.port_label() == "첫 입력"; }),
          "Tab to editable input label");
  e.key(SDLK_F, SDL_KMOD_CTRL);
  input("가abc");
  require(e.searching && e.library_matches().size() == 1, "Korean case-insensitive search");
  input("X");
  require(e.library_matches().empty(), "search mismatch");
  key(SDLK_ESCAPE);
  require(!e.searching, "search not dismissed");
  Session restored;
  std::string error;
  require(read_session(e.directory, restored, false, error) &&
              read_session(e.directory, restored, true, error) && restored.library.size() == 1 &&
              restored.library[0].name == "가ABC" && restored.settings.language == Language::Korean &&
              !restored.settings.grid,
          "profile round trip");
  // Review the two instances one at a time, then commit both with a single undo step.
  e.selection = {add.id};
  e.node_id = add.id;
  e.remove();
  e.s.drawer = true;
  e.arm(0, true);
  e.place({420, 330});
  auto first = e.node_id;
  e.arm(0, true);
  e.place({830, 330});
  auto second = e.node_id;
  require(
      first && second && first != second && e.graph().find(first)->circuit && e.graph().find(second)->circuit,
      "place saved circuits");
  e.s.library.front().revision++;
  e.s.library.front().name = "새 수정본";
  e.selection = {first, second};
  e.action("apply-revision");
  require(e.page == Page::Revision && e.revision_review && e.revision_review->candidate, "review two parts");
  frame("revision");
  click(950, 142);
  frame("revision-next");
  require(e.graph().find(first)->revision == 1 && e.graph().find(second)->revision == 1,
          "preview changed graph");
  click(916, 610);
  require(
      e.page == Page::None && e.graph().find(first)->revision == 2 && e.graph().find(second)->revision == 2,
      "confirm group");
  e.key(SDLK_Z, SDL_KMOD_CTRL);
  require(e.graph().find(first)->revision == 1 && e.graph().find(second)->revision == 1, "undo group");
  require(!SDL_WasInit(SDL_INIT_VIDEO), "test initialized video");
}
}  // namespace
int main(int argc, char** argv) {
  auto root = test_directory();
  try {
    require(SDL_Init(SDL_INIT_EVENTS) && TTF_Init(), "SDL init");
    if (argc == 2) std::filesystem::create_directories(native_path(argv[1]));
    run(root, argc == 2 ? argv[1] : "");
    std::filesystem::remove_all(root);
    TTF_Quit();
    SDL_Quit();
    std::cout << "Windows panels, text input, Korean paths and profile passed.\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << " (fixture " << utf8_path(root) << ")\n";
    return 1;
  }
}
