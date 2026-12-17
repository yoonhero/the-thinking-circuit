# Windows에서 같은 회로를 풀려면?

2026-12-16 시작 · 데모 0.1.17 (빌드 20) · [이식 전 코드](https://github.com/yoonhero/the-thinking-circuit/tree/5f78af81224a8261be3a005fef5bccc755f7ff4d) · [Windows 이식 PR #1](https://github.com/yoonhero/the-thinking-circuit/pull/1) · [최초 기술 선택](tech-stack.md)

**[문서·소스]** Mac에서 이름을 붙여 둔 정렬기를 Windows의 다음 문제에서도 꺼내 쓰려면 무엇이 같아야 할까? 회로 정의, 배치본과 정의 사이의 연결, 퍼즐 판정, 저장 형식을 공유했다. 창에 그리는 일과 운영체제에 입력을 요청하는 일은 플랫폼별로 나눴다. [실행과 빌드](../development.md#windows-x64-데모) · [저장본 이동](../development.md#저장본-옮기기) · [실기기에서 남은 확인](#공개-전-확인할-항목)

## Objective-C++는 어디까지 가져갈 수 있나?

- **[문서·소스]** [이식 전 빌드](https://github.com/yoonhero/the-thinking-circuit/blob/5f78af81224a8261be3a005fef5bccc755f7ff4d/app/CMakeLists.txt)에서 `core`의 판정, `workbench_model`의 진행·소리, `editor.cpp`의 편집은 이미 C++였다. Objective-C++ 파일에도 C++가 많다. [library.mm](../../app/library.mm)의 정렬기 인증과 [replay.mm](../../app/replay.mm)의 입력 시나리오가 예다.
- **[문서·소스]** [GNUstep on Windows](https://www.gnustep.org/windows/index.html)는 MinGW에서 Objective-C 앱을 구동하는 경로와 네이티브 컨트롤, Unix API 차이를 설명한다. [Apple Metal](https://developer.apple.com/metal/)과 [원래 렌더러](../../app/draw_metal.mm)를 대조했다. 셰이더 외에도 CAMetalLayer, MPS blur, NSImage에 의존한다.
  - **[설계자 해석]** 컴파일러가 .mm를 읽으면 화면도 돌아올까? GNUstep을 붙여도 Metal을 대신할 렌더러와 SDL 창 위의 입력 처리 검증이 남는다. **공유할 단위는 파일 확장자보다 상태 전이**다. 복사 -> 붙여넣기 미리 보기 -> 확정에서 운영체제에 요청해야 하는 것은 클립보드 전송과 ID 생성뿐이다.
  - **[문서·소스]** [CMake enable_language](https://cmake.org/cmake/help/latest/command/enable_language.html)를 따라 Apple 빌드에서만 OBJCXX를 켜고, Windows에서는 공통 소스를 C++로 컴파일한다. 두 경로가 같은 Editor와 JSON을 사용한다.

## 픽셀과 글자는 각각 무엇을 세나?

- **[문서·소스]** [SDL high DPI](https://wiki.libsdl.org/SDL3/README-highdpi)에서 같은 200%라도 Windows의 창 좌표와 Mac의 포인트가 다르다. [LunaSVG](https://github.com/sammycage/lunasvg/tree/v3.5.0)는 SVG를 bitmap으로, [PlutoVG](https://github.com/sammycage/plutovg)는 path를 premultiplied ARGB로 그린다.
  - **[설계자 해석]** 원화 -> 캐시 -> 같은 Draw 호출 -> SDL 표시 / 무창 캡처. 표시 장치가 없어도 지도, 게이트와 배선을 같은 경로로 검증할 수 있다. 소프트웨어 래스터화 비용은 실기기에서 별도로 볼 것.
- **[문서·소스]** [NormalizeString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-normalizestring)은 정규화 형식을 지정한다. 이름 길이에는 [UAX #29](https://www.unicode.org/reports/tr29/)의 grapheme 경계도 필요하다. [utf8proc](https://github.com/JuliaStrings/utf8proc/tree/v2.10.0)로 NFC, 검색용 case folding과 문자 경계를 같이 처리한다.
  - **[설계자 해석]** ᄀ + ᅡ -> 가. 검색용으로만 대소문자를 접고 표시 이름을 보존한다. [SDL_StartTextInput](https://wiki.libsdl.org/SDL3/SDL_StartTextInput)과 [SDL_SetTextInputArea](https://wiki.libsdl.org/SDL3/SDL_SetTextInputArea)로 조합 중 문자열과 확정 내용을 나눈다.
- **[문서·소스]** [SDL_GetPrefPath](https://wiki.libsdl.org/SDL3/SDL_GetPrefPath)는 UTF-8을 돌려준다. Windows의 filesystem::path는 wide 문자열을 쓴다. 한글 계정에서는 임시 파일을 경유하는 저장과 [PNG 쓰기](https://wiki.libsdl.org/SDL3/SDL_SavePNG)까지 왕복시켜야 한다.

## 운영체제에 넘기는 데이터의 경계

2026-12-17

- **[문서·소스]** [SDL 3.4.20의 WIN_SetClipboardData](https://github.com/libsdl-org/SDL/blob/release-3.4.20/src/video/windows/SDL_windowsclipboard.c)는 text, BMP, PNG를 처리한다. [원본 선택 로직](../../app/clipboard.mm)의 payload에는 원본 보관함과 정의 버전이 들어간다.
  - **[설계자 해석]** JSON을 일반 텍스트로 복사하면 검색창에도 회로 전체가 붙는다. [RegisterClipboardFormatW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclipboardformatw)로 선택 전용 형식을 등록한다. [SetClipboardData](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclipboarddata)가 성공하면 메모리 소유권이 Windows로 넘어간다. 실패할 때만 해제한다.
  - **[문서·소스]** [CoCreateGuid](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cocreateguid) -> 보관함 ID. 같은 보관함의 정의만 수정본을 연결하는 규칙은 두 플랫폼이 공유한다.
- **[문서·소스]** [SDL_ShowSaveFileDialog](https://wiki.libsdl.org/SDL3/SDL_ShowSaveFileDialog)는 비동기 callback이다. [GetSaveFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/nf-commdlg-getsavefilenamew)는 선택 직후 같은 호출 경로로 돌아오며 [CommDlgExtendedError](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/nf-commdlg-commdlgextendederror)로 취소와 실패를 구별한다.
  - **[설계자 해석]** 현재 편집기는 캡처 중 내보내기를 잠근다. Windows의 modal dialog를 선택했다. 취소 -> 같은 crop으로 복귀, 성공 -> 썸네일 교체. 파일 창이 열려 있는 동안 게임 루프도 기다린다.
- **[문서·소스]** [SDL_OpenAudioDeviceStream](https://wiki.libsdl.org/SDL3/SDL_OpenAudioDeviceStream)을 쓰던 MacPlatform의 코드는 OS에 의존하지 않는다. [AudioPlatform](../../app/audio_platform.hpp)으로 이동해 사운드 생성, 겹침, 중단까지 공유한다.
- **[문서·소스]** [SDL_UpdateWindowSurface](https://wiki.libsdl.org/SDL3/SDL_UpdateWindowSurface)는 갱신 성공 여부를 반환한다. Metal의 drawablePresentedTime 같은 실제 표시 시각을 주지 않는다. 이 경로에서는 측정값을 0으로 남긴다. 렌더 완료 시간을 입력 지연으로 읽으면 안 된다.
- **[문서·소스]** [CMake LANGUAGE](https://cmake.org/cmake/help/latest/prop_sf/LANGUAGE.html)는 소스별 컴파일 언어를 고정한다. Windows의 library.mm, replay.mm, clipboard.mm에서 Apple 문법을 전처리로 제외하고 CXX로 빌드한다. [MSYS2 환경 구분](https://www.msys2.org/docs/environments/)에 맞춰 Windows 빌드 도구를 UCRT64 한 환경에서 고른다.
- **[문서·소스]** [Noto Sans KR](https://github.com/google/fonts/tree/214da10a99e5a6d390cb7465c4bd217f4d3f41ce/ofl/notosanskr)과 [JetBrains Mono](https://github.com/google/fonts/tree/214da10a99e5a6d390cb7465c4bd217f4d3f41ce/ofl/jetbrainsmono)의 글꼴과 OFL 원문을 같은 revision에 고정한다. Apple 시스템 글꼴 설치 여부와 무관하게 글꼴 파일을 찾아야 한다.
  - **[문서·소스] 실측(고정한 TTF 두 파일, fontTools로 fvar 확인)** Noto Sans KR의 기본 weight는 100이고 JetBrains Mono는 400이다. 둘 다 네 번째 named instance가 400, 여섯 번째가 600, 일곱 번째가 700이다. [SDL_ttf의 FT_Open_Face 호출](https://github.com/libsdl-org/SDL_ttf/blob/release-3.2.2/src/SDL_ttf.c#L2087)과 [FreeType face_index 규약](https://freetype.org/freetype2/docs/reference/ft2-face_creation.html)을 대조했다. 고정한 글꼴의 face index 상위 비트로 본문·강조·제목 굵기를 지정한다. 글꼴을 바꾸면 인스턴스 순서도 다시 확인한다.

## 2026-12-17 · 같은 화면까지 왔다는 근거

- **[문서·소스]** [Apple용 정적 참조](../../app/results/release-0.1.17/map-ko.png)와 [Windows에서 다시 그린 과제 지도](../../app/results/windows-0.1.17/map-ko.png)를 대조했다. 두 쪽 모두 주 과제 다섯 개와 선택 연습 두 개가 있다. 지도 위의 전선·숫자는 같은 [stage_map.cpp](../../app/stage_map.cpp)가 배치한다.
  - **[문서·소스] 실측(Linux x86-64 / Wine 10)** 처음에 로비는 열렸지만 지도, 캠페인, 제스처 검사가 모두 `map::at`에서 끊어졌다. 원인은 [지도](../../app/stage_map.cpp)의 `lock`, `arrow.left`와 [예제](../../app/intro.cpp)의 `arrow.counterclockwise`에 해당하는 Windows 그림 누락이었다.
  - **[설계자 해석]** 앱 실행만 확인하면 이 오류를 놓친다. [직접 그린 경로](../../app/windows/icons.hpp)를 채우고 이름이 추가될 때 게임이 종료되지 않도록 대체 그림도 뒀다. ZIP을 만든 뒤에도 압축을 풀어 지도 진입과 키보드로 한 문제 풀기를 다시 실행한다.
- **[문서·소스]** [Microsoft의 DPI 권고](https://learn.microsoft.com/en-us/windows/win32/hidpi/setting-the-default-dpi-awareness-for-a-process)와 [SDL 3.4.20의 초기화](https://github.com/libsdl-org/SDL/blob/release-3.4.20/src/video/windows/SDL_windowsvideo.c#L580)를 확인했다. SDL은 `permonitorv2`를 먼저 시도한다. [실행 파일의 manifest](../../app/windows/demo.manifest.in)도 모니터별 DPI와 일반 사용자 권한을 선언한다.
  - **[설계자 해석]** 운영체제가 확대하는 창 픽셀과 게임이 배치하는 논리 좌표를 구분한다. [화면 배율](../../app/windows/display.hpp)을 포인터·스크롤 중심·조합 창 좌표에도 사용한다. **목표**는 작은 노트북에서도 작업대의 논리 영역 1100 × 720을 확보하는 것이다.
- **[문서·소스]** [SDL_TextEditingEvent](https://wiki.libsdl.org/SDL3/SDL_TextEditingEvent)의 조합 텍스트와 입력 확정을 구별했다. SDL 이벤트를 직접 주입해 이름이 확정되기 전 Enter가 회로를 저장하지 않는지 검사한다. 운영체제의 한글 변환 후보 창은 이 경로에 없다.
- **[문서·소스]** [PE 형식](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)의 AMD64 식별자는 `0x8664`다. [VERSIONINFO](https://learn.microsoft.com/en-us/windows/win32/menurc/versioninfo-resource)의 파일 버전에는 16비트 정수 네 개가 들어간다.
  - **[문서·소스]** [Microsoft 애플리케이션 매니페스트](https://learn.microsoft.com/en-us/windows/win32/sbscs/application-manifests)의 assemblyIdentity 규칙에 맞춰 앱 식별자, amd64 아키텍처와 네 자리 버전을 선언한다.
  - **[설계자 해석]** [기존 데모 버전](../../app/DemoInfo.plist.in)에서 제품 버전과 빌드 번호를 읽고 [Windows 리소스](../../app/windows/demo.rc.in)에 넣는다. [배포 스크립트](../../app/windows/package.py)는 게임, 필요한 원화·글꼴, 안내와 라이선스만 넣는다. 이전 플레이어나 개발자의 저장 파일은 포함하지 않는다.

## 2026-12-17 · 빌드와 재현 결과

- **[문서·소스] 실측(Linux x86-64 / MinGW-w64 GCC 14 POSIX / CMake 4.5.1)** 소스 키트를 새 폴더에 풀고 [공개한 도구 설정](../../app/windows/mingw-x64.cmake)으로 구성했다. 외부 빌드 캐시 경로를 넘기지 않고 SDL 3.4.20, SDL_ttf 3.2.2, LunaSVG 3.5.0과 utf8proc 2.10.0을 받았다. 코드와 글꼴은 [CMake 구성](../../app/CMakeLists.txt)과 [배포 설정](../../app/windows/demo.cmake)에 명시했다.
  - **[문서·소스]** 첫 빌드는 설치된 nlohmann/json 3.11.3을 이용했다. 두 번째는 `-DCMAKE_DISABLE_FIND_PACKAGE_nlohmann_json=ON`으로 설치된 패키지 검색을 끄고 CMake가 v3.11.3 소스를 받는 경로로 빌드했다. 양쪽 모두 CTest와 ZIP 실행 검사를 통과했다.
  - **[문서·소스]** `objdump -p`에서 PE32+와 Windows GUI 서브시스템, 아이콘·버전·manifest, Windows 기본 DLL만 참조하는 것을 확인했다. MinGW 런타임과 SDL DLL을 옆에 따로 설치하지 않았다. ZIP은 서명하지 않았다.
  - **[문서·소스] 실측(Wine 10 / Xvfb)** 내부 검사를 통과한 ZIP을 한글과 공백이 있는 다른 경로에 풀었다. 원본 소스나 빌드 폴더를 작업 경로로 쓰지 않고 배포 EXE의 작업대 창(1440 × 900)을 띄웠다. `--state-dir`로 분리한 경로에 campaign.json을 생성하고 종료했다. 무창 검사와 구분한다.

**[문서·소스] 실측(Wine 10에서 Windows 실행 검사 17개 + Linux 호스트의 Python 집계 1개)** CTest 18/18 통과. 저장·보관함 검사까지 포함해 `--repeat until-fail:3 -j 3`으로 각 항목을 세 번씩 실행해 총 54회 통과했다. SDL 화면을 검사하는 무창 테스트는 `SDL_VIDEO_DRIVER=no-video-allowed`를 사용한다.

| 항목 | 결과 | 근거 |
| --- | --- | --- |
| 코어와 편집 | 5/5 | graph_test, judge_test, gates_test, editor_test, [clipboard_test](../../app/clipboard_test.mm) |
| 저장과 보관함 | 2/2 | [session_test](../../app/session_test.cpp), [library_test](../../app/library_test.mm). 손상 파일, 잠금과 재시도, 한글 검색, 수정본과 정렬기 재사용 |
| 화면과 진행 | 5/5 | [campaign_test](../../app/campaign_test.mm), [gesture_test](../../app/gesture_test.mm), [capture_test](../../app/capture_test.mm), [gate_art_test](../../app/gate_art_test.mm), [windows_platform_test](../../app/windows/platform_test.cpp) |
| 자동 플레이 | 4/4 | [lobby, keyboard, trace, fix](../../app/replay.mm). 빈 판 → 4/6 → 반례 5 선택 → 배선 수정 → 6/6을 확인했다. |
| 계측 코드 | 2/2 | timing_test, latency_summary_test. 표시 지연 실측은 포함하지 않는다. |

- **[문서·소스] 실측(Wine 10)** 영어·한국어 × 마우스·키보드의 캠페인을 재생해 PNG 448장을 출력했다. 아래는 선별 대조한 예다. 전체 PNG를 사람이 한 장씩 판독했다는 뜻은 아니다.
  - [두 칸 정렬기 6/6](../../app/results/windows-0.1.17/sort-ko.png) → [보관한 회로의 계산 추적](../../app/results/windows-0.1.17/replay-ko.png) → [튜토리얼 5/5](../../app/results/windows-0.1.17/finish-ko.png)
  - [한국어 설정](../../app/results/windows-0.1.17/settings-ko.png)과 [두 배치본의 수정 전후 비교](../../app/results/windows-0.1.17/revision-ko.png). 확인 전에 그래프가 바뀌지 않고, 확인 후 한 번의 실행 취소로 두 배치본이 돌아왔다.
- **[문서·소스] 실측(Linux / Wine 10)** Windows에서 만든 진행 기록을 기준 커밋 [5f78af8의 변경 전 session.cpp](https://github.com/yoonhero/the-thinking-circuit/blob/5f78af8/app/session.cpp)로 읽고 다시 썼다. 이식 전 코드는 Linux에서 빌드했다. 과제 다섯 개와 ‘차곡차곡’ 회로 한 개를 포함한 campaign.json을 파싱해 모든 값의 일치를 확인했다. Windows에서 그 폴더를 열자 [XOR · 작업본 A의 이어하기](../../app/results/windows-0.1.17/resume-ko.png)가 나타났다.
- **[문서·소스] 실측(Wine 10 / 전용 Xvfb 화면)** [숨긴 창에서의 통합 검사](../../app/windows/window_test.cpp)는 [WM_GETOBJECT](https://learn.microsoft.com/en-us/windows/win32/winauto/how-to-handle-wm-getobject)와 [LresultFromObject](https://learn.microsoft.com/en-us/windows/win32/api/oleacc/nf-oleacc-lresultfromobject)를 통해 노출한 한글 버튼의 이름·위치·잠금 상태·실행을 확인했다. 별도 세션의 빈 클립보드에서 한글을 잘라 내고 다시 붙였다. 회로와 출처도 왕복시켰다. 텍스트는 회로로 붙지 않고, 회로는 선택한 글자를 덮어쓰지 않았다. 오디오에는 SDL dummy를 사용해 초기화와 중단을 확인했다. 실사용 클립보드에 접근하지 않도록 이 대상은 기본 빌드와 CTest에서 제외한다.
- **[문서·소스] 실측(Linux)** 그래프·판정·저장 검사에 AddressSanitizer와 UndefinedBehaviorSanitizer를 적용해 각각 세 번 통과했다. 기존 Mac 배포 준비 스크립트의 Python 단위 테스트 5개도 통과했다. Xcode, 실제 macOS 앱과 공증 과정은 실행하지 않았다.

### 검증 도중 추가로 고친 두 가지

- **[문서·소스]** 게임은 한글 캡처에 성공했지만 별도 테스트 도구가 명령줄의 `한국어 테스트`를 `??? ???`로 읽었다. [SDL의 Windows 인수 처리](https://github.com/libsdl-org/SDL/blob/release-3.4.20/src/core/windows/SDL_windows.c#L685)에서 wide 문자열을 UTF-8로 변환한다. 출력 경로 인수가 있는 테스트에도 같은 진입점을 사용했다. 수정 후 해당 폴더에 설정과 수정 화면 등 BMP 7장을 저장했다. 배포 검사에서도 `회로 캡처.png`의 이름과 크기(800 × 420)를 확인한다.
- **[문서·소스]** 병렬 검사에서 로비 프로세스가 종료돼도 Wine의 explorer.exe가 CTest 출력 파이프를 열고 있었다. Linux의 프로세스별 파일 디스크립터를 대조해 같은 파이프를 확인했다. [Wine 실행 스크립트](../../app/windows/wine_test.py)에서 임시 파일로 출력을 받고 게임 종료 코드를 반환하도록 했다. 순차·병렬 검사를 모두 다시 통과했다.

### 2026-12-17 · 코드 검토에서 재현한 두 가지 오류

- **[문서·소스] 실측(Wine 10 / SDL 이벤트)** 회로 이름에 `ㅎ`을 조합하는 동안 Enter는 저장을 보류했지만, 마우스로 저장을 누르면 이전 이름이 저장됐다. [SDL의 Windows 입력기](https://github.com/libsdl-org/SDL/blob/release-3.4.20/src/video/windows/SDL_windowskeyboard.c#L785-L803)는 입력을 중단하면 미확정 조합을 취소한다. [입력 처리](../../app/windows/platform.cpp)에서 조합이 끝나기 전에는 클릭과 접근성 버튼이 포커스를 바꾸지 않도록 했다. [회귀 검사](../../app/windows/platform_test.cpp)는 저장과 단자 모양 변경을 막은 뒤 확정된 문자열을 편집해 다시 저장한다. 실제 두벌식 입력은 별도 확인이 필요하다.
- **[문서·소스] 실측(Wine 10 / 무창 렌더링)** 402 × 210 영역이 75% 화면 배율에서 805 × 421 PNG로 저장됐다. 화면 픽셀로 반올림한 결과를 다시 확대해서 생긴 오차다. [출력 크기](../../app/windows/draw.cpp)를 선택 영역의 논리 좌표로 계산하고 화면의 픽셀은 한 번만 변환한다. [캡처 검사](../../app/capture_test.mm)에서 75%, 100%, 125%, 150%, 175%, 200% 모두 804 × 420을 확인했다.
- **[문서·소스]** [복사·붙여넣기 검사](../../app/clipboard_test.mm)에서는 macOS의 전용 페이스트보드와 Windows 검사용 메모리 버퍼에 같은 회로를 기록한다. Windows에서는 Ctrl 단축키로 중첩 회로, 다른 보관함으로의 붙여넣기, 복사 실패 시 원본 보존, 잘라내기와 실행 취소를 검사한다. 실제 Win32 클립보드를 여는 검사는 별도 세션에서만 실행한다.

### 2026-12-17 · 추가 검토와 재현

- **[문서·소스] 실측(Wine 10)** 정상 저장본의 카메라 가로 위치만 `1e10`으로 바꾸자 화면을 그리는 동안 멈췄다. 이 크기의 단정도 좌표에서는 격자 간격 20을 더해도 값이 그대로였다. 또한 회로 목록이나 배선이 `null`이어도 빈 배열로 읽혔다. [저장 코드](../../app/session.cpp)에서 좌표가 한 점 단위로 구분되는 범위인지, 목록이 배열인지, 정수 필드가 범위 안의 정수인지 확인한다. 정상 파일과 별도로 만든 손상 파일 12개를 무창 실행에 넣어 정상 파일만 열리고 파일 내용은 모두 그대로인 것을 확인했다. 클립보드에서도 같은 회로 검사를 쓴다.
- **[문서·소스] 실측(Wine 10)** [저장 검사](../../app/session_test.cpp)에서 Windows 파일을 읽기 공유만 허용한 채로 열어 교체를 막았다. 수정 전에는 쓰다 남은 임시 파일이 있었다. 이제 저장 실패 시 이번에 연 임시 파일만 정리한다. 기존 기록이 유지되고 잠금을 풀면 재시도에 성공했다.
- **[문서·소스]** SDL 이벤트를 직접 넣는 무창 검사만으로는 입력기 초기화 누락을 찾을 수 없었다. [SDL 3.4.20의 초기화](https://github.com/libsdl-org/SDL/blob/release-3.4.20/src/video/windows/SDL_windowskeyboard.c#L394-L401)와 [조합 메시지 처리](https://github.com/libsdl-org/SDL/blob/release-3.4.20/src/video/windows/SDL_windowskeyboard.c#L1113-L1132)를 따라 [영상 초기화 전](../../app/workbench.cpp)에 [조합 표시 설정](https://wiki.libsdl.org/SDL3/SDL_HINT_IME_IMPLEMENTED_UI)을 켰다. 조합 문자열은 게임이, 후보 목록은 Windows가 표시한다. [숨긴 창](../../app/windows/window_test.cpp)에서 설정값, 입력 영역과 입력 종료를 확인했다. 실제 두벌식 입력은 미확인이다.
- **[문서·소스] 실측(Wine 10 / SDL 이벤트)** `가나`에서 Backspace → Ctrl+Z → `다`를 입력하면 복구한 글자가 선택돼 `가다`가 됐다. [텍스트 편집](../../app/windows/platform.cpp)에서 지울 범위와 실행 취소로 복구할 커서 위치를 분리했다. [입력 검사](../../app/windows/platform_test.cpp)에서 `가나다`로 이어지고 Delete 뒤에도 커서가 복구됨을 확인했다.
- **[문서·소스] 실측(Wine 10 / Xvfb)** 별도 시험 프로그램에서 게임의 `export_png`를 호출하고 같은 프로세스의 저장 대화상자에만 명령을 보냈다. 취소, 한글·공백 경로 저장, 덮어쓰기 거절과 승인, 확장자 자동 추가를 확인했다. 덮어쓰기 거절 시 기존 파일이 유지됐고 승인 시 원본 PNG와 저장한 바이트가 같았다. 이 검사는 CTest에 포함하지 않는다.
- **[문서·소스] 실측(Wine 10)** 테스트 실행 파일에서만 SDL 시각을 고정 간격으로 진행해 최초 이식본과 이번 수정본을 같은 시점에 비교했다. 영어와 한국어에서 각각 마우스 100장, 키보드 124장으로 총 PNG 448쌍의 SHA-256이 일치했다. 배포 EXE는 실제 SDL 시계를 사용한다.
- **[문서·소스] 실측(MinGW-w64 GCC 14)** 한글과 공백을 포함한 새 빌드 폴더에서 게임과 테스트의 C++ 컴파일에 `-Wall -Wextra -Werror -D_GLIBCXX_ASSERTIONS`를 적용했다. 18개 검사가 모두 통과했다. SDL_ttf가 가져온 HarfBuzz 8.5.0에서는 서식 특성 제안 2건과 Uniscribe 배열 경계 경고 1건이 남았다. `HB_SHAPER_LIST=uniscribe`로 우선순위를 바꿔 보관함·Windows 입력·로비 검사 3개를 통과했다. 외부 라이브러리의 경고는 숨기지 않았다.
  - **[문서·소스] 실측(Wine 10)** 실제로 어떤 경로가 글자를 배치했을까? [HarfBuzz의 처리 순서](https://github.com/libsdl-org/harfbuzz/blob/564bf9818a18709776856533829c0c04950773d6/src/hb-shaper-list.hh#L46-L52)를 보고 배포 빌드의 SDL_ttf와 `art/Korean.ttf`를 사용한 별도 프로그램에서 `hb_shape_plan_get_shaper`를 확인했다. 기본값은 OpenType(`ot`)이었다. 기본 경로와 `uniscribe`를 명시한 경로에 각각 한글 완성형 11,172자(U+AC00∼U+D7A3)를 넣었다. 두 경로 모두 누락이 없고 글리프 번호가 FreeType 문자표와 일치했다. 조합 중인 입력이나 경고의 원인까지 검증한 것은 아니다.

### 병합 전 재검사

- **[문서·소스] 실측(Linux x86-64 / Wine 10)** [검사한 소스 b2a1abc](https://github.com/yoonhero/the-thinking-circuit/tree/b2a1abcde8283ffe266b66d7fa231425dd560381)를 별도 폴더에 풀어 고정된 태그의 라이브러리로 다시 빌드했다. CTest 18개를 각각 세 번 실행했다. ZIP을 푼 뒤 자동 플레이와 PNG 저장을 확인했고, 전용 세션에서 접근성·조합 설정·클립보드 검사를 통과했다.
  - **[문서·소스] 실측** 이전에 검증한 ZIP과 새 ZIP의 파일 18개를 비교했다. 실행 파일 외 17개는 바이트가 일치했다. 두 EXE의 [PE 헤더](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)에서 빌드 시각과 체크섬만 달랐다. 코드, 데이터, 리소스를 포함한 모든 섹션의 SHA-256이 같았다.
  - **[문서·소스] 실측** 기존 한국어 진행 기록을 보통 크기의 창에서 열고 닫자 설정과 진행 기록의 모든 JSON 값이 같았다. 창 크기를 네 번 바꾸면 현재 작업본의 카메라 값만 바뀌었다. 이전 Windows 빌드도 같은 크기에서 같은 값으로 바뀌었다. [창이 작아질 때 회로를 맞추는 조건](../../app/input.cpp)과 대조했다.

## 공개 전 확인할 항목

- **[설계자 해석] 사용자 확인 필요** Windows 10·11 x64에서 ZIP을 새 계정에 풀고 실행 → 언어 전환 → 첫 과제 통과 → 종료 → 이어하기 순서로 확인한다. 이름·단자 입력 도중 한/영 전환, 두벌식 받침 조합, Enter·Tab·Esc와 포커스 이동을 본다.
- **[설계자 해석] 사용자 확인 필요** 배율이 다른 두 모니터 사이로 옮겨 핀·선·편집기 위치를 대조한다. 전체 화면 복귀, 실제 사운드 장치, PNG 저장 창의 취소와 덮어쓰기, 다른 앱을 거쳐 돌아오는 클립보드, 화면 읽기 프로그램은 별도로 확인한다.
- **[설계자 해석]** Apple Silicon의 Metal과 Windows의 소프트웨어 렌더링 비용을 같은 값으로 보지 않는다. 실제 프레임 간격과 지연, Steam 오버레이, 배포 서명, macOS 재빌드는 이 환경에서 **미확인**이다.
