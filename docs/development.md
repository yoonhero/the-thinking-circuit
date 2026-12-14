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

## 코드와 기록

- [회로 계산](../core/graph.cpp)과 [판정](../core/judge.cpp)
- [문제별 작업본과 저장](../app/session.cpp), [튜토리얼](../app/tutorial.cpp), [계산 재생](../app/playback.cpp)
- [진행 상태와 다음 작업](../plans/redesign.md#다음-작업), [설계·검증 기록](README.md)
