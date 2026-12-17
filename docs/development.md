# 빌드와 테스트

**[문서·소스]** Windows와 macOS에서 같은 회로를 열면 [공용 C++20 코어](../core/CMakeLists.txt)가 입력별로 같은 규칙을 적용한다. [앱 빌드](../app/CMakeLists.txt)는 Windows에서 SDL3·Win32를, Mac에서 SDL3·Metal·AppKit을 선택한다. 아래 명령은 `app`과 `core`가 있는 저장소 루트에서 실행한다.

| 하려는 일 | 시작할 곳 |
| --- | --- |
| Windows에서 첫 문제 풀기 | [실행과 단축키](#플레이) |
| Windows x64 실행용 ZIP 만들기 | [MSYS2 UCRT64](#소스-빌드) · [Linux 교차 빌드](#linux에서-windows용으로-빌드) |
| Mac에서 앱을 만들거나 검사하기 | [튜토리얼 데모](#튜토리얼-데모) · [전체 테스트](#macos-작업대) |
| 다른 컴퓨터에서 이어 하기 | [저장본 옮기기](#저장본-옮기기) |
| 화면 없이 회로 계산과 판정만 검사하기 | [회로 코어](#회로-코어) |

## 회로 코어

CMake 3.24 이상과 C++20 컴파일러가 필요하다. macOS와 Linux의 코어 테스트는 UndefinedBehaviorSanitizer를 사용한다. macOS에서 여러 SDK가 설치돼 있다면 먼저 `export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"`로 Xcode의 SDK를 선택한다.

```sh
cmake -S core -B core/build -DCMAKE_BUILD_TYPE=Debug
cmake --build core/build
ctest --test-dir core/build --output-on-failure
```

**[문서·소스]** `graph_test`는 그래프의 연결과 계산을, `judge_test`는 퍼즐 판정을 검사한다. Linux에서 코어만 다룰 때도 이 경로를 사용한다. 작업대 렌더링과 입력은 이 검사 범위에 포함되지 않는다.

## Windows x64 데모

**[문서·소스]** [Windows 이식 조사와 검증 기록](research/windows-port.md). 튜토리얼, 작업본, 회로 이름과 단자, 검사·재생을 macOS판과 같은 C++ 코드로 처리한다. Windows판은 [SDL 화면](../app/windows/draw.cpp)과 [입력·패널](../app/windows/platform.cpp)을 사용한다.

### 플레이

1. `The-Thinking-Circuit-Windows-x64.zip`을 폴더째 푼다. `art`와 `The Thinking Circuit Demo.exe`를 같은 위치에 둔다. 압축을 푼 폴더에 `app`과 `core`가 보이면 [소스 빌드](#소스-빌드)부터 진행한다.
2. EXE를 실행한다. **Settings → Language → 한국어로 전환**을 선택한다.
3. **튜토리얼 시작 → 전선 한 가닥 → 작업대로**를 누른다. 동그라미에서 네모까지 선을 끌고 Space로 검사한다.
4. 집 아이콘으로 돌아가서 **이어하기**를 선택하면 이전 작업본이 열린다.

| 동작 | Windows |
| --- | --- |
| 가로·세로 배선 | Shift를 누르고 연결 |
| 확대·축소 / 화면 맞춤 | Ctrl + 휠 / F |
| 실행 취소 / 다시 실행 | Ctrl + Z / Ctrl + Y 또는 Ctrl + Shift + Z |
| 잘라내기 / 복사 / 붙여넣기 / 복제 | Ctrl + X / C / V / D |
| 회로 보관 / 보관함 검색 | Ctrl + G / Ctrl + F |
| 이름·상수 확정 / 필드 이동 | Enter / Tab 또는 Shift + Tab |
| 취소 / 뒤로 | Esc |

**[문서·소스]** Ctrl + G로 이름을 붙인 회로는 다른 문제에서도 꺼내 쓸 수 있다. 작업본과 보관함은 [같은 진행 파일](#저장본-옮기기)에 들어간다. 실행용 ZIP에 동봉된 [Play.txt](../app/windows/Play.txt)에서도 조작법을 확인할 수 있다.

### 소스 빌드

**[문서·소스]** GitHub의 **Code → Download ZIP**으로 받은 소스를 푼 뒤 [MSYS2 UCRT64](https://www.msys2.org/docs/environments/) 셸에서 연다. [패키지 관리자](https://www.msys2.org/docs/package-management/)로 아래 도구를 준비한다. 각 링크의 **Installation** 항목에 설치 명령이 있다.

| 도구 | MSYS2 패키지 |
| --- | --- |
| C++20 컴파일러와 리소스 컴파일러 `windres` | [mingw-w64-ucrt-x86_64-toolchain](https://packages.msys2.org/groups/mingw-w64-ucrt-x86_64-toolchain) |
| CMake 3.24 이상과 Ninja | [mingw-w64-ucrt-x86_64-cmake](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-cmake) · [mingw-w64-ucrt-x86_64-ninja](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-ninja) |
| 테스트와 ZIP 생성 | [mingw-w64-ucrt-x86_64-python](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-python) |
| 외부 소스 다운로드 | [git](https://packages.msys2.org/packages/git) |

**[문서·소스]** 첫 구성에서 CMake가 GitHub에서 SDL3, SDL3_ttf, FreeType, HarfBuzz, LunaSVG, PlutoVG, utf8proc과 글꼴을 받는다. 두 OS 모두 nlohmann_json 3.10 이상을 찾지 못하면 3.11.3 소스를 받는다. `gcc`, `g++`, `windres`, `cmake`, `ninja`, `python`은 UCRT64 도구를 사용한다. 아래 순서는 Windows용이다. 실제 빌드와 검사는 Linux에서 진행했으며 Windows에서의 직접 빌드는 미확인이다.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --parallel 4
ctest --test-dir build-win --output-on-failure
cmake --build build-win --target demo
```

실행용 ZIP만 필요하면 첫 명령과 마지막 명령을 사용한다. CTest를 실행하려면 두 번째 명령으로 테스트용 실행 파일까지 빌드해야 한다.

### Linux에서 Windows용으로 빌드

**[문서·소스]** CMake 3.24 이상, Ninja, Git, Python 3과 POSIX 스레드 모델의 MinGW-w64 GCC가 필요하다. [툴체인 파일](../app/windows/mingw-x64.cmake)은 `x86_64-w64-mingw32-gcc-posix`, `x86_64-w64-mingw32-g++-posix`, `x86_64-w64-mingw32-windres`를 사용한다. 첫 구성 전에 `wine64` 또는 `wine`을 설치하면 CTest와 ZIP 검사에서 EXE를 실행한다. 다른 운영체제나 컴파일러로 구성한 빌드 폴더는 재사용하지 않는다.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$PWD/app/windows/mingw-x64.cmake"
cmake --build build-win --parallel 4
ctest --test-dir build-win --output-on-failure
cmake --build build-win --target demo
```

Wine이 없다면 위 순서에서 `ctest`를 건너뛴다. ZIP 생성은 가능하지만 EXE 실행 검사는 생략된다.

### Windows 빌드 결과 확인

**[문서·소스]** `demo` 대상은 `build-win/The-Thinking-Circuit-Windows-x64.zip`을 만든다. [패키지 생성기](../app/windows/package.py)는 x64 GUI 실행 파일인지와 ZIP의 CRC를 확인한다. Windows 또는 Wine에서는 한글·공백이 있는 경로에 다시 풀어 제목 화면 진입, 키보드로 오답 수정(4/6 → 6/6), 한글 파일명으로 PNG 생성(800 × 420)을 검사한다. [실측 결과](research/windows-port.md#2026-12-17--빌드와-재현-결과)와 [실기기에서 남은 확인](research/windows-port.md#공개-전-확인할-항목)을 구분한다. 이 과정에 Windows 코드 서명이나 Steam 업로드는 포함되지 않는다.

**[문서·소스]** [windows_window_test](../app/windows/window_test.cpp)는 숨긴 창에서 접근성 API와 실제 클립보드를 사용한다. 기본 빌드와 CTest에서 제외했다. **클립보드가 비어 있는 전용 세션에서만** 실행한다. 아래는 전용 Xvfb와 Wine 10을 사용한 예다.

```sh
cmake --build build-win --target windows_window_test --parallel 4
wine64 build-win/windows_window_test.exe --isolated
```

## 저장본 옮기기

**[문서·소스]** [데모와 개발용 작업대](../app/workbench.cpp)는 같은 컴퓨터에서도 별도 폴더를 쓴다. Windows는 파일 탐색기 주소 표시줄에, Mac은 Finder의 **이동 → 폴더로 이동**에 아래 경로를 넣는다. 새 컴퓨터에 폴더가 없으면 해당 프로그램을 한 번 열었다가 종료한다.

| 실행한 프로그램 | Windows | macOS |
| --- | --- | --- |
| The Thinking Circuit Demo | `%APPDATA%\The Thinking Circuit\Demo` | `~/Library/Application Support/The Thinking Circuit/Demo/` |
| 개발용 workbench | `%APPDATA%\NN Complete\Workbench` | `~/Library/Application Support/NN Complete/Workbench/` |

1. 양쪽 컴퓨터에서 게임을 종료한다. 옮길 곳의 기존 저장 폴더를 먼저 백업한다. 두 진행 기록이 자동으로 합쳐지지 않는다.
2. 원래 컴퓨터에서 문제별 작업본과 보관함이 든 `campaign.json`을 복사한다. 언어·음량 등 설정도 옮기려면 `settings.json`이 있을 때 함께 복사한다.
3. 대상 컴퓨터에서 같은 프로그램의 폴더에 넣고 **이어하기**를 누른다. 마지막 문제와 보관함을 확인할 때까지 원본과 백업을 보관한다.

**[문서·소스]** [저장본을 읽을 때](../app/editor.cpp) 진행 파일에 오류가 있으면 게임 시작을 중단한다. 설정 파일에만 오류가 있으면 게임을 계속할 수 있지만 이번 실행에서는 설정을 저장하지 않는다. 원본을 보존한 채 폴더 권한과 백업을 확인한다. 저장에 실패하면 디스크 여유 공간과 파일을 잠근 프로그램이 있는지도 확인한다.

## macOS 작업대

**[문서·소스]** [튜토리얼 데모](../README.ko.md#mac에서-시작하기)의 `demo` 대상은 실행용 앱과 ZIP을 만든다. 전체 검사를 실행하려면 테스트 대상도 함께 빌드한다. 아래 명령을 저장소 루트에서 실행한다.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release
cmake --build app/build --parallel 8
ctest --test-dir app/build --output-on-failure
```

**[문서·소스]** 앱의 테스트에는 코어 검사도 포함된다. [창을 열지 않는 검증 방법](local/focus-free-testing.md)에서 자동 입력과 화면 캡처의 범위를 확인할 수 있다. 실제 키보드 입력기와 표시 지연은 별도 실기기 검증이 필요하다.

## 튜토리얼 데모

**[문서·소스]** 저장소 루트에서 아래 명령을 실행하면 일반 작업대와 동일한 게임 코드를 macOS 앱으로 묶는다.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release
cmake --build app/build --target demo --parallel 10
```

[패키징 스크립트](../app/scripts/package_demo.sh)는 `app/build/The Thinking Circuit Demo.app`에 아이콘과 라이브러리 고지를 넣고 로컬용 임시 서명을 한다. ZIP을 임시 폴더에 다시 풀어 서명을 확인하고 시작 화면과 Metal 무창 키보드 검사를 통과하면 `app/build/The Thinking Circuit Demo.zip`을 남긴다. Developer ID 서명과 공증은 포함하지 않는다.

**[문서·소스]** Mac에서 쓰던 작업본을 Windows에서도 이어 하려면 [저장본 옮기기](#저장본-옮기기)를 참고한다.

**[문서·소스]** 기본 실행은 [시작 화면과 과제 지도](local/tutorial-lobby-2026-12-14.md)에서 시작한다. `--script lobby`는 표지, 지도, 잠금 안내, 첫 과제 예시, 작업대, 복귀한 표지를 기록한다. 저장본이 있으면 지도를 열고 키보드로 초점을 옮긴 뒤 표지에서 마지막 작업을 이어 연다. 첫 예시가 남아 있으면 3번에서 그 예시, 4번에서 같은 입력의 작업대를 기록한다. 일반 `--shot`은 작업대를 직접 캡처한다.

```sh
SDL_VIDEO_DRIVER=no-video-allowed app/build/workbench --script lobby --shots '0:/tmp/lobby.bmp,1:/tmp/map.bmp,2:/tmp/lock.bmp,3:/tmp/preview.bmp,4:/tmp/board.bmp,5:/tmp/return.bmp'
```

**[문서·소스] 실측(Apple M3 Pro / macOS 27.3, 2026-12-15)**　데모 0.1.13 빌드 14의 arm64 Release ZIP을 풀어 임시 서명과 실행 파일을 확인했다. 새 게임, 기존 저장 사본, 두 칸 정렬기와 XOR 첫 예시에서 멈춘 저장본, 다른 작업본에서 다시 시작한 상태, 반례 수정까지 개발판과 데모의 BMP 24쌍이 일치했다. Launch Services로 실행한 데모의 시작 화면, 지도, 작업대도 일치했다. CTest 18개를 각각 3회 통과했고 기존 진행과 설정의 SHA-256은 전후 동일했다. [ReLU와 정렬기](local/tutorial-lobby-2026-12-14.md#relu와-정렬기)에 시연과 조작 검증 범위를 기록했다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.3, 2026-12-15)**　데모 0.1.12 빌드 13의 arm64 Release ZIP에서 임시 서명과 실행 파일을 확인했다. 개발판과 압축을 푼 데모에서 새 게임, 기존 진행의 사본, 오답 수정을 포함한 BMP 12쌍이 일치했다. Launch Services로 무창 실행한 시작 화면, [과제 지도](../app/results/examples-2026-12-15/map.png), 작업대도 대조했다. CTest 18개를 각각 3회 통과했다. 작업 전후 진행과 설정 파일의 SHA-256이 같았다. [예시 전환과 재생](local/tutorial-lobby-2026-12-14.md#입력을-바꿔-다시-보기)에 시연과 검증 범위를 기록했다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.3, 2026-12-15)**　데모 0.1.11 빌드 12의 arm64 Release ZIP을 임시 위치에 풀고 임시 서명과 실행 파일을 확인했다. 새 진행과 기존 저장 사본, 반례 수정까지 무창 개발 빌드와 데모의 BMP 12쌍이 일치했다. Launch Services로도 무창 실행해 [시작 화면](../app/results/paper-2026-12-15/title.png), [과제 지도](../app/results/paper-2026-12-15/map.png), 첫 작업대의 BMP를 대조했다. CTest 18개가 3회씩 통과했다. 기존 진행 파일과 설정 파일의 SHA-256은 변경 전후 동일했다. [첫 플레이 점검과 시연 범위](local/tutorial-lobby-2026-12-14.md#첫-플레이-점검)에 입력 경로를 기록했다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.3, 2026-12-15)**　데모 0.1.10 빌드 11의 arm64 Release ZIP을 풀어 임시 서명을 확인했다. 새 진행, 기존 진행의 사본, 반례와 수정까지 개발 빌드와 데모의 BMP 12쌍이 같았다. Launch Services로도 무창 실행해 [표지](../app/results/map-2026-12-15/cover.png), [지도](../app/results/map-2026-12-15/map.png), 첫 작업대의 BMP가 일치했다. CTest 18개를 각각 3회 실행해 모두 통과했다. 기존 저장과 설정의 SHA-256은 작업 전후 같았다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1, 2026-12-15)**　데모 0.1.9 빌드 10의 arm64 Release ZIP을 풀어 임시 서명과 실행 파일을 확인했다. macOS Launch Services와 직접 실행한 앱의 로비가 일치했다. [첫 과제 소개](local/tutorial-lobby-2026-12-14.md#처음-여는-과제), 작업대, 로비 복귀, 기존 진행 상황의 사본으로 이어하기, `--preset wrong --script fix`의 4/6과 6/6 화면을 개발 빌드와 바이트 단위로 대조했다. 원본 진행 상황과 설정 파일의 SHA-256은 교체 전후 동일했다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1, 2026-12-14)**　초기 데모의 압축을 푼 arm64 Release 앱을 macOS Launch Services와 실행 파일 경로에서 각각 무창으로 열었다. [첫 화면](../app/results/demo-2026-12-14/start.png)의 원본 BMP가 일치했다. [캠페인 검사](../app/campaign_test.mm)에서 SDL 포인터·키보드 이벤트로 [튜토리얼 완료](../app/results/demo-2026-12-14/finish.png)까지 진행하고 정렬기 입력만 배선한 저장본을 데모에서 다시 열었다. CTest 18개가 통과했다. 실제 시스템 입력과 스피커 청취는 미확인이다.

## 출시 후보 만들기

**[문서·소스]** Apple Silicon Mac에서 Rosetta가 설치된 상태로 두 아키텍처를 함께 검사한다. 상점 자료를 다시 만들 때는 librsvg의 `rsvg-convert`와 libx264를 지원하는 FFmpeg가 필요하다. 앱 사용자에게는 이 도구가 필요 없다. 아래 명령은 기존 빌드를 그대로 두고 새 폴더에 결과를 만든다.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
release="$(mktemp -d)"
cmake -S app -B "$release/build" -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'
cmake --build "$release/build" --parallel 10
ctest --test-dir "$release/build" --output-on-failure --repeat until-fail:3 -j 3
cmake --build "$release/build" --target demo --parallel 10
python3 app/release/prepare.py mac-test "$release/build/The Thinking Circuit Demo.app" "$release/Mac"
sh app/release/steam_kit.sh "$release"
sh app/release/source_kit.sh "$release/Developer"
printf '%s\n' "$release"
```

**[문서·소스]** `Mac/`의 TEST ZIP에는 임시 서명한 앱과 영어·한국어 안내가 들어 있다. `Developer/`에는 [별도 Mac에서 직접 빌드](../app/release/source-build.ko.md)할 수 있는 소스를 보관한다. Steam 키트에는 [게임 화면과 편집 원본](../app/results/release-0.1.17/), [상점 이미지 생성기](../app/release/steam_art.py), [등록 안내](../app/release/steam/README.md)를 바탕으로 구성한 상점 자료와 준비 도구가 들어 있다. 게임이 바뀌면 해당 영상과 캡처가 여전히 맞는지 확인한다. `steam-preview`는 실제 ID와 공증된 Steam용 앱이 준비됐을 때 로컬 미리보기용 VDF를 만든다. [출시 전 검증과 미확인 항목](local/tutorial-release-2026-12-16.md)

## 코드와 기록

- [회로 계산](../core/graph.cpp)과 [판정](../core/judge.cpp)
- [과제 지도](../app/stage_map.cpp), [시작 화면과 이어하기](../app/intro.cpp), [문제별 작업본과 저장](../app/session.cpp), [튜토리얼](../app/tutorial.cpp), [계산 재생](../app/playback.cpp)
- [Windows의 그리기와 입력](../app/windows/) · [Mac의 Metal 렌더러](../app/draw_metal.mm) · [공유한 코드와 검증 기록](research/windows-port.md)
- [공개 영상과 UI](media/README.md), [네이티브 녹화·모션 그래픽·음악 빌드](../film/README.md)
- [진행 상태와 다음 작업](../plans/redesign.md#다음-작업), [설계·검증 기록](README.md)
