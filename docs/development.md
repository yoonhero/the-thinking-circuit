# 빌드와 테스트

**[문서·소스]** [회로 코어](../core/CMakeLists.txt)는 C++20으로 회로를 평가하고 입력 사례별로 결과를 판정한다. [macOS 앱](../app/CMakeLists.txt)은 이 코어를 포함하며 SDL3, Metal, AppKit을 사용한다. 모든 명령은 저장소 루트에서 실행한다.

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

1. `The-Thinking-Circuit-Windows-x64.zip`을 폴더째 푼다. `art`와 `The Thinking Circuit Demo.exe`를 같은 위치에 둔다.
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

**[문서·소스]** 데모는 `%APPDATA%\The Thinking Circuit\Demo\`에 `campaign.json`과 `settings.json`을 저장한다. 개발용 `workbench.exe`는 `%APPDATA%\NN Complete\Workbench\`를 사용한다. 두 OS의 저장 형식은 같다. 다른 컴퓨터로 옮길 때는 양쪽 게임을 종료하고 도착지의 두 파일을 먼저 백업한다. 두 저장본을 자동으로 병합하는 기능은 없다.

### 소스 빌드

**[문서·소스]** Windows에서는 [MSYS2 UCRT64](https://www.msys2.org/docs/environments/)의 x86-64 GCC, CMake 3.24 이상, Ninja, Git, Python 3을 사용한다. Visual Studio 솔루션은 제공하지 않는다. 첫 구성 시 CMake가 SDL3, SDL3_ttf, FreeType, HarfBuzz, LunaSVG, PlutoVG, utf8proc과 글꼴을 받는다. nlohmann_json 3.10 이상을 찾지 못하면 3.11.3 소스를 받는다. 네트워크 연결과 GitHub 접근이 필요하다.

MSYS2 UCRT64 셸에서 저장소 루트를 연다. `gcc`, `g++`, `windres`, `cmake`, `ninja`, `python`은 같은 UCRT64 환경의 도구를 사용한다. 아래 명령의 대상은 Windows다. 여기서 검증한 빌드 호스트는 Linux이며 MSYS2에서의 로컬 실행은 미확인이다.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --parallel 4
ctest --test-dir build-win --output-on-failure
cmake --build build-win --target demo
```

실행용 ZIP만 필요하면 첫 명령과 마지막 명령을 사용한다. 전체 빌드는 CTest용 실행 파일도 만든다.

**[문서·소스]** Linux에서 교차 빌드하려면 POSIX 스레드 모델의 MinGW-w64 GCC와 windres를 사용한다. [툴체인 파일](../app/windows/mingw-x64.cmake)이 `wine64` 또는 `wine`을 찾으면 CTest와 패키지 검증에서 Windows 실행 파일을 구동한다.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$PWD/app/windows/mingw-x64.cmake"
cmake --build build-win --parallel 4
ctest --test-dir build-win --output-on-failure
cmake --build build-win --target demo
```

**[문서·소스]** 완성품은 `build-win/The-Thinking-Circuit-Windows-x64.zip`이다. [패키지 생성기](../app/windows/package.py)는 x64 GUI 실행 파일인지와 ZIP의 CRC를 확인한다. Windows 또는 Wine이 있는 환경에서는 한글·공백이 든 임시 폴더로 다시 풀어 제목 화면, 키보드 자동 플레이와 한글 파일명의 PNG 캡처를 검사한다. Wine이 없는 교차 빌드에서는 실행 검사가 생략된다. 실기기에서 확인할 항목은 [검증 기록](research/windows-port.md)에 따로 적었다.

**[문서·소스]** 전용 Windows 테스트 세션에서만 `windows_window_test`를 별도로 빌드한다. 이 대상은 화면에 보이지 않는 창에서 OS 접근성 API와 클립보드를 사용하므로 개인 데스크톱이나 기존 클립보드에 데이터가 있는 환경에서 실행하지 않는다. [분리한 검사와 확인 결과](research/windows-port.md#2026-12-17--빌드와-재현-결과)

## macOS 작업대

**[문서·소스]** [튜토리얼 데모](../README.ko.md#mac에서-시작하기)는 실행용 앱만 빌드한다. 전체 검사를 실행할 때는 테스트 대상도 함께 빌드한다. 아래 명령을 저장소 루트에서 실행한다.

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

**[문서·소스]** [실행 진입점](../app/workbench.cpp)에서 데모는 `~/Library/Application Support/The Thinking Circuit/Demo/`, 일반 작업대는 `~/Library/Application Support/NN Complete/Workbench/`를 사용한다. 문제별 작업본과 보관함은 `campaign.json`, 환경 설정은 `settings.json`에 기록한다.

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
- [과제 지도](../app/stage_map.cpp), [시작 화면과 과제 예시](../app/intro.cpp)
- [시작 화면과 이어하기](../app/intro.cpp), [문제별 작업본과 저장](../app/session.cpp), [튜토리얼](../app/tutorial.cpp), [계산 재생](../app/playback.cpp)
- [공개 영상과 UI](media/README.md), [네이티브 녹화·모션 그래픽·음악 빌드](../film/README.md)
- [진행 상태와 다음 작업](../plans/redesign.md#다음-작업), [설계·검증 기록](README.md)
