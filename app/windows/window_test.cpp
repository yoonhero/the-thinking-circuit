// Opt-in integration test for an isolated login session. Never run by CTest.
// The window stays hidden. No system pointer or keyboard events are sent.
#include "platform.hpp"
#include "display.hpp"
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <windows.h>
#include <oleacc.h>
#include <iostream>
#include <memory>
#include <stdexcept>

using namespace nnc;
namespace {
void require(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}
void test(SDL_Window* w) {
  auto hwnd = static_cast<HWND>(
      SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
  require(hwnd && !IsWindowVisible(hwnd), "expected a hidden Win32 window");
  std::string requested;
  std::unique_ptr<Platform> host(Platform::create(w, [&](const auto& action, const auto& id) {
    if (action == "accessible") requested = id;
  }));
  std::unique_ptr<Draw> drawer(Draw::offscreen(1100, 720, 1));
  host->set_language(Language::Korean);
  host->accessibility({{{100, 100, 150, 40}, "start", "튜토리얼 시작", true, 3},
                       {{100, 160, 150, 40}, "locked", "잠김", false}});
  require(drawer->acquire(), "acquire");
  host->overlay(*drawer, 1100, 720, "start");
  drawer->present({});

  IAccessible* raw = nullptr;
  require(SUCCEEDED(AccessibleObjectFromWindow(hwnd, OBJID_CLIENT, IID_IAccessible,
                                               reinterpret_cast<void**>(&raw))) &&
              raw,
          "WM_GETOBJECT");
  auto release = [](IAccessible* p) { p->Release(); };
  std::unique_ptr<IAccessible, decltype(release)> object(raw, release);
  long count = -1;
  require(object->get_accChildCount(&count) == S_OK && count == 2, "accessible child count");
  VARIANT child{}, state{};
  child.vt = VT_I4;
  child.lVal = 1;
  BSTR name = nullptr;
  require(object->get_accName(child, &name) == S_OK && std::wstring(name) == L"튜토리얼 시작", "Korean name");
  SysFreeString(name);
  require(object->get_accRole(child, &state) == S_OK && state.lVal == ROLE_SYSTEM_PUSHBUTTON, "button role");
  long x, y, width, height;
  require(object->accLocation(&x, &y, &width, &height, child) == S_OK && width == 150 && height == 40,
          "button bounds");
  require(object->accHitTest(x + 20, y + 20, &state) == S_OK && state.lVal == 1, "button hit testing");
  child.lVal = 2;
  require(object->get_accState(child, &state) == S_OK && (state.lVal & STATE_SYSTEM_UNAVAILABLE) &&
              object->accDoDefaultAction(child) == S_FALSE,
          "locked button activated");
  child.lVal = 1;
  require(object->accDoDefaultAction(child) == S_OK && requested.empty(), "reentrant callback");
  SDL_Event event;
  while (SDL_PollEvent(&event)) host->handle(event, *drawer);
  require(requested == "start", "button action did not reach the game");
  std::cout << "Win32 accessible buttons passed.\n";

  CircuitDraft draft;
  draft.name = "한글";
  PanelModel panel;
  panel.page = Page::Name;
  panel.draft = &draft;
  host->panel(panel);
  require(drawer->acquire(), "composition field acquire");
  host->overlay(*drawer, 1100, 720);
  drawer->present({});
  SDL_Rect input{};
  int cursor = -1;
  require(SDL_TextInputActive(w) && SDL_GetTextInputArea(w, &input, &cursor) &&
              input.w > 0 && input.h > 0 && cursor > 0 && cursor < input.w, "IME placement");

  require(!CountClipboardFormats(), "test requires an empty private clipboard");
  auto shortcut = [&](SDL_Keycode code) {
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = code;
    key.key.mod = SDL_KMOD_CTRL;
    require(host->handle(key, *drawer), "field shortcut reached the board");
  };
  shortcut(SDLK_X);
  require(draft.name.empty() && !host->paste_selection(), "cut text was treated as a circuit");
  shortcut(SDLK_V);
  require(draft.name == "한글", "Korean clipboard round trip");
  auto graph = add_node({}, Kind::Relu, 50, 50).graph;
  require(host->copy_selection(graph, "회로 보관함"), "copy selection");
  shortcut(SDLK_A);
  shortcut(SDLK_V);
  require(draft.name == "한글", "circuit paste replaced selected text");
  host->dismiss();
  require(!SDL_TextInputActive(w), "text input remained active after dismiss");
  std::cout << "SDL composition mode and input area passed.\n";
  auto pasted = host->paste_selection();
  require(pasted && pasted->graph == graph && pasted->source == "회로 보관함", "paste selection");
  if (OpenClipboard(hwnd)) {
    if (GetClipboardOwner() == hwnd) EmptyClipboard();
    CloseClipboard();
  }
  std::cout << "Win32 clipboard passed.\n";

  host->play("pass", 35);
  require(SDL_GetCurrentAudioDriver() && std::string(SDL_GetCurrentAudioDriver()) == "dummy", "audio driver");
  host->stop_sounds();
  host.reset();
  require(object->get_accChildCount(&count) == S_OK && !count, "detached accessibility object");
  require(!IsWindowVisible(hwnd), "window became visible");
}
}  // namespace

int main(int argc, char** argv) try {
  if (argc != 2 || std::string(argv[1]) != "--isolated") {
    std::cerr << "Use --isolated only on a private desktop with an empty clipboard.\n";
    return 2;
  }
  SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
  configure_windows_input();
  require(SDL_Init(SDL_INIT_VIDEO) && TTF_Init(), "init");
  const auto* ime = SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI);
  require(ime && std::string(ime) == "composition", "SDL preedit events disabled");
  auto* window = SDL_CreateWindow("Private service test", 1100, 720, SDL_WINDOW_HIDDEN);
  require(window, "window creation");
  test(window);
  SDL_DestroyWindow(window);
  TTF_Quit();
  SDL_Quit();
  std::cout << "Hidden window, dummy audio and cleanup passed.\n";
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << " (" << SDL_GetError() << ")\n";
  return 1;
}
