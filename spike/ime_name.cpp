// 스파이크 2: 회로 이름 입력란의 한글 IME.
//   ./ime_name               창을 열고 직접 입력한다 (사용자 확인용, 아래 네 항목)
//   ./ime_name --selftest    입력 처리 규칙만 합성 이벤트로 시험한다 (OS IME는 거치지 않음)
// 확인 항목: ① 조합 중인 글자가 입력란 안에 보인다 ② 받침을 고친다(갑→가, 겹받침 닭)
//           ③ Enter로 확정 ④ 저장 후 다시 열면 같은 이름이 보인다
// 이벤트마다 stderr에 기록한다: [edit] 조합 문자열, [commit] 확정 문자열, [key] 키, [save]/[load].
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

struct NameField {
  std::string committed;    // 확정된 글자
  std::string composition;  // IME가 조합 중인 글자 (화면에만, 확정 전에는 저장 안 함)
  bool dirty = false;       // 확정된 글자가 바뀌었고 아직 저장하지 않음

  void on_edit(const char* text) { composition = text ? text : ""; }
  // 2026-11-26 실측: 조합 중 Enter는 IME가 먹고 확정만 보낸다(Return 키 이벤트 없음). 그래서 확정될 때마다 저장한다.
  void on_commit(const char* text) { committed += text; composition.clear(); dirty = true; }
  // 조합 중의 백스페이스는 IME가 처리하고 결과를 on_edit으로 다시 보낸다. 여기서 지우면 두 번 지운다.
  void on_backspace() {
    if (!composition.empty() || committed.empty()) return;
    size_t i = committed.size() - 1;
    while (i > 0 && (static_cast<unsigned char>(committed[i]) & 0xC0) == 0x80) --i;  // UTF-8 한 글자
    committed.erase(i);
    dirty = true;
  }
  bool ready_to_save() const { return dirty && composition.empty(); }
  // 종료할 때는 조합 중인 글자도 이름에 넣는다.
  std::string final_name() const { return committed + composition; }
};

static bool g_selftest = false;
static std::string name_path() {
  char* pref = SDL_GetPrefPath("nncomplete", g_selftest ? "spike-selftest" : "spike");
  std::string p = std::string(pref ? pref : "./") + "circuit_name.txt";
  SDL_free(pref);
  return p;
}
static bool save_name(const std::string& s) {
  std::ofstream f(name_path(), std::ios::binary | std::ios::trunc);
  f << s;
  fprintf(stderr, "[save] \"%s\" -> %s\n", s.c_str(), name_path().c_str());
  return bool(f);
}
static std::string load_name() {
  std::ifstream f(name_path(), std::ios::binary);
  std::stringstream ss; ss << f.rdbuf();
  fprintf(stderr, "[load] \"%s\"\n", ss.str().c_str());
  return ss.str();
}

static int selftest() {
  g_selftest = true;
  int fail = 0;
  auto expect = [&](const std::string& got, const std::string& want, const char* what) {
    bool ok = got == want;
    fprintf(stderr, "%s %-36s got=\"%s\" want=\"%s\"\n", ok ? "PASS" : "FAIL", what, got.c_str(), want.c_str());
    fail += !ok;
  };
  NameField f;
  f.on_edit("ㄱ"); f.on_edit("가"); f.on_edit("갑");
  expect(f.composition, "갑", "조합 중 표시");
  f.on_backspace(); f.on_edit("가");                // IME가 받침을 지우고 다시 보냄
  expect(f.committed + "|" + f.composition, "|가", "조합 중 백스페이스는 IME 몫");
  expect(f.ready_to_save() ? "y" : "n", "n", "조합 중에는 저장하지 않음");
  f.on_commit("가");
  f.on_edit("다"); f.on_edit("달"); f.on_edit("닭");
  expect(f.composition, "닭", "겹받침 조합");
  f.on_commit("닭");                                 // 실측 순서: Enter → [edit] "" → [commit] "닭", Return 키 없음
  expect(f.ready_to_save() ? "y" : "n", "y", "Return 키 없이 확정만으로 저장");
  f.dirty = false;
  f.on_backspace();
  expect(f.committed, "가", "확정 뒤 백스페이스는 한 글자");
  expect(f.ready_to_save() ? "y" : "n", "y", "지운 것도 저장");
  f.on_commit("닭"); f.on_edit("ㅇ");
  expect(f.final_name(), "가닭ㅇ", "종료 때 조합 중 글자 포함");
  save_name(f.final_name());
  expect(load_name(), "가닭ㅇ", "저장 후 다시 읽기");
  fprintf(stderr, "selftest: %s\n", fail ? "FAIL" : "PASS");
  return fail ? 1 : 0;
}

int main(int argc, char** argv) {
  if (argc > 1 && !strcmp(argv[1], "--selftest")) return selftest();

  SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");  // 조합 글자는 앱이 그린다, 후보 창은 OS
  if (!SDL_Init(SDL_INIT_VIDEO) || !TTF_Init()) { fprintf(stderr, "init: %s\n", SDL_GetError()); return 1; }
  SDL_Window* win = SDL_CreateWindow("회로 이름 · IME 스파이크", 900, 360, SDL_WINDOW_HIGH_PIXEL_DENSITY);
  SDL_Renderer* ren = SDL_CreateRenderer(win, nullptr);
  float density = SDL_GetWindowPixelDensity(win);
  SDL_SetRenderScale(ren, density, density);
  const char* fonts[] = {"/System/Library/Fonts/AppleSDGothicNeo.ttc", "/System/Library/Fonts/Supplemental/AppleGothic.ttf"};
  TTF_Font* font = nullptr;
  for (auto p : fonts) if ((font = TTF_OpenFont(p, 28.0f * density))) { fprintf(stderr, "[font] %s\n", p); break; }
  if (!font) { fprintf(stderr, "font: %s\n", SDL_GetError()); return 1; }

  NameField field;
  field.committed = load_name();
  SDL_Rect box{40, 120, 820, 64};
  SDL_SetTextInputArea(win, &box, 0);
  // 가설(첫 음절 분리): 창이 키 창이 되기 전에 시작한 입력 문맥이 첫 키를 놓친다. 초점을 얻을 때 다시 시작한다.
  SDL_StartTextInput(win);
  std::string status = "이름을 입력하면 확정될 때마다 저장 · Esc 종료";
  int last_area_x = -1;

  auto draw_text = [&](const std::string& s, float x, float y, SDL_Color c) -> float {
    if (s.empty()) return 0;
    SDL_Surface* surf = TTF_RenderText_Blended(font, s.c_str(), 0, c);
    if (!surf) return 0;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(ren, surf);
    float w = surf->w / density, h = surf->h / density;
    SDL_FRect dst{x, y, w, h};
    SDL_RenderTexture(ren, tex, nullptr, &dst);
    SDL_DestroyTexture(tex); SDL_DestroySurface(surf);
    return w;
  };

  bool quit = false;
  while (!quit) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      switch (e.type) {
        case SDL_EVENT_QUIT: quit = true; break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
          fprintf(stderr, "[focus] gained, restart text input\n");
          SDL_StopTextInput(win); SDL_StartTextInput(win); last_area_x = -1; break;
        case SDL_EVENT_WINDOW_FOCUS_LOST: fprintf(stderr, "[focus] lost\n"); break;
        case SDL_EVENT_TEXT_EDITING:
          fprintf(stderr, "[edit] \"%s\" start=%d len=%d\n", e.edit.text, e.edit.start, e.edit.length);
          field.on_edit(e.edit.text); break;
        case SDL_EVENT_TEXT_INPUT:
          fprintf(stderr, "[commit] \"%s\"\n", e.text.text);
          field.on_commit(e.text.text); break;
        case SDL_EVENT_KEY_DOWN:
          fprintf(stderr, "[key] %s composing=%d\n", SDL_GetKeyName(e.key.key), !field.composition.empty());
          if (e.key.key == SDLK_ESCAPE) quit = true;
          else if (e.key.key == SDLK_BACKSPACE) field.on_backspace();
          break;
      }
    }
    if (field.ready_to_save()) {
      field.dirty = false;
      status = save_name(field.committed) ? "저장함 · 다시 열면 이 이름이 보여야 함" : "저장 실패";
    }

    SDL_SetRenderDrawColor(ren, 247, 247, 243, 255);
    SDL_RenderClear(ren);
    SDL_Color ink{18, 18, 23, 255}, red{233, 71, 53, 255}, mute{85, 85, 92, 255};
    draw_text("회로 이름", 40, 70, mute);
    SDL_SetRenderDrawColor(ren, 18, 18, 23, 255);
    SDL_FRect fb{(float)box.x, (float)box.y, (float)box.w, (float)box.h};
    SDL_RenderRect(ren, &fb);
    float x = box.x + 14, y = box.y + 12;
    x += draw_text(field.committed, x, y, ink);
    float cw = draw_text(field.composition, x, y, red);
    if (cw > 0) { SDL_SetRenderDrawColor(ren, 233, 71, 53, 255); SDL_FRect u{x, y + 40, cw, 2}; SDL_RenderFillRect(ren, &u); }
    SDL_SetRenderDrawColor(ren, 18, 18, 23, 255);
    SDL_FRect caret{x + cw + 2, y + 4, 2, 36};
    SDL_RenderFillRect(ren, &caret);
    // 가설(첫 음절 분리): 매 프레임 영역을 다시 지정하면 조합이 끊길 수 있다. 커서 위치가 바뀔 때만 지정한다.
    if ((int)(x + cw) != last_area_x) {
      last_area_x = (int)(x + cw);
      SDL_Rect area{last_area_x, box.y, 20, box.h};  // 후보 창이 커서 옆에 오도록
      SDL_SetTextInputArea(win, &area, 0);
    }
    draw_text(status, 40, 230, mute);
    SDL_RenderPresent(ren);
  }
  save_name(field.final_name());  // 종료 때 조합 중 글자까지 저장
  SDL_StopTextInput(win);
  TTF_CloseFont(font);
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  TTF_Quit();
  SDL_Quit();
  return 0;
}
