# 빌드와 테스트

**[문서·소스]** [회로 코어](../core/CMakeLists.txt)는 C++20으로 회로를 평가하고 입력 사례별로 결과를 판정한다. [macOS 앱](../app/CMakeLists.txt)은 이 코어를 포함하며 SDL3, Metal, AppKit을 사용한다. 모든 명령은 저장소 루트에서 실행한다.

## 회로 코어

CMake 3.24 이상과 C++20 및 UndefinedBehaviorSanitizer를 지원하는 컴파일러가 필요하다. macOS에서 여러 SDK가 설치돼 있다면 먼저 `export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"`로 Xcode의 SDK를 선택한다.

```sh
cmake -S core -B core/build -DCMAKE_BUILD_TYPE=Debug
cmake --build core/build
ctest --test-dir core/build --output-on-failure
```

**[문서·소스]** `graph_test`는 그래프의 연결과 계산을, `judge_test`는 퍼즐 판정을 검사한다. Linux에서 코어만 다룰 때도 이 경로를 사용한다. 작업대 렌더링과 입력은 이 검사 범위에 포함되지 않는다.

## macOS 작업대

[실행 안내](../README.md#macos에서-실행하기)에 따라 앱을 빌드한 뒤 실행한다.

```sh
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

**[문서·소스]** 기본 실행은 [로고와 튜토리얼](local/tutorial-lobby-2026-12-14.md)에서 시작한다. 아래 명령으로 로비, XOR 표, 첫 작업대를 무창으로 확인할 수 있다. 일반 `--shot`은 작업대를 직접 캡처한다.

```sh
SDL_VIDEO_DRIVER=no-video-allowed app/build/workbench --script lobby --shots '0:/tmp/lobby.bmp,1:/tmp/xor.bmp,3:/tmp/board.bmp'
```

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1, 2026-12-15)**　[예시와 힌트 버튼](local/toolbar-2026-12-13.md#예시와-힌트)을 다듬은 데모 0.1.8의 ZIP에서 꺼낸 arm64 Release 앱을 macOS Launch Services와 실행 파일 경로에서 각각 무창으로 열었다. 첫 화면의 BMP가 일치했다. 기존 저장본의 사본을 열어 복원한 화면과 `--preset wrong --script fix`에서 4/6과 6/6을 보여 주는 두 프레임을 개발 빌드와 대조했다. 모두 일치했다. 교체 전후 진행 상황과 설정 파일의 SHA-256도 같았다.

**[문서·소스] 실측(Apple M3 Pro / macOS 27.2.1, 2026-12-14)**　초기 데모의 압축을 푼 arm64 Release 앱을 macOS Launch Services와 실행 파일 경로에서 각각 무창으로 열었다. [첫 화면](../app/results/demo-2026-12-14/start.png)의 원본 BMP가 일치했다. [캠페인 검사](../app/campaign_test.mm)에서 SDL 포인터·키보드 이벤트로 [튜토리얼 완료](../app/results/demo-2026-12-14/finish.png)까지 진행하고 정렬기 입력만 배선한 저장본을 데모에서 다시 열었다. CTest 18개가 통과했다. 실제 시스템 입력과 스피커 청취는 미확인이다.

## 코드와 기록

- [회로 계산](../core/graph.cpp)과 [판정](../core/judge.cpp)
- [문제별 작업본과 저장](../app/session.cpp), [튜토리얼](../app/tutorial.cpp), [계산 재생](../app/playback.cpp)
- [진행 상태와 다음 작업](../plans/redesign.md#다음-작업), [설계·검증 기록](README.md)
